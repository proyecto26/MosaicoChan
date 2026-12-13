// The servo neck: two SCS0009 servos, pan (yaw) and tilt (pitch).
//
// Copied from ServoNeck in xiaozhi-esp32 main/boards/m5stack/stackchan/stackchan.cc
// (MIT). MosaicoChan changes the degree conversion to use the calibration in
// config.h, clamps yaw as well as pitch, turns on the bus echo check, and
// reports how many servos answered at boot.
#pragma once

#include "config.h"
#include "feetech_scs.h"

#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include <cmath>
#include <cstdint>

using ScsBus = FeetechScs;

// The servo neck: two Feetech SCS0009 on a half-duplex serial bus, interpolated on this side.
//
// Non-blocking by design. StartMove stages a request and returns; a task calls Tick() every
// MOTION_TICK_MS to advance it. That matters because this robot moves its head WHILE doing other
// things - it poses before speaking, wanders when idle, and moves to the beat - so a MoveHead
// that blocked for the duration of the move would stall speech and expressions with it.
// Upstream's nearest equivalent, electron-bot's Otto::MoveServos, blocks in a vTaskDelay loop,
// which is fine for a dancing robot and not for this one.
//
// Linear advance with a cubic ease-out, and no spring: the fork's spring mode needs
// smooth_ui_toolkit (110 files, 13570 lines, a git submodule) for one interpolator, and upstream
// has no submodules. The curve below is upstream's own, from electron-bot/movements.cc.
class ServoNeck {
public:
    struct Axis {
        int target_deg = 0;
        int start_deg = 0;
        int current_deg = 0;
        uint32_t move_start_ms = 0;
        uint32_t move_duration_ms = 0;
        bool moving = false;
        // Monotonic request id. Tick() snapshots the axis, drops the mutex to use the bus, then
        // re-checks this before trusting what it computed. move_start_ms has millisecond
        // resolution, which cannot separate two rapid requests; a counter can.
        uint64_t request_token = 0;
    };

    static constexpr uint32_t MOTION_TICK_MS = 20;
    // Each WritePos carries its own small move time, so a dropped tick glides rather than steps.
    static constexpr int MOTION_PER_WRITE_TIME_MS = 30;
    static constexpr int BOOT_READPOS_MAX_ATTEMPTS = 8;
    static constexpr int BOOT_READPOS_RETRY_MS = 40;

    // Upstream's curve, from main/boards/electron-bot/movements.cc. Fast at the start, settling
    // into the target without overshooting it.
    static float EaseOutCubic(float t) {
        float inv = 1.0f - t;
        return 1.0f - inv * inv * inv;
    }

    static int Clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

    // Degrees to a raw position and back, with the calibration in config.h.
    // Both write paths clamp to the safe range again, so interpolation and any
    // future caller cannot drive the head into the dock.
    static int DegToPos(int deg, int centre, int direction) {
        return Clamp(centre + direction * deg * SERVO_STEPS_PER_5_DEG / 5, 0, 1023);
    }
    static int PosToDeg(int pos, int centre, int direction) {
        return direction * (pos - centre) * 5 / SERVO_STEPS_PER_5_DEG;
    }

    static int YawDegToPos(int deg) {
        deg = Clamp(deg, SAFE_YAW_MIN, SAFE_YAW_MAX);
        return DegToPos(deg, SERVO_YAW_CENTER_POS, SERVO_YAW_DIRECTION);
    }

    static int PitchDegToPos(int deg) {
        deg = Clamp(deg, SAFE_PITCH_MIN, SAFE_PITCH_MAX);
        return DegToPos(deg, SERVO_PITCH_CENTER_POS, SERVO_PITCH_DIRECTION);
    }

    bool Begin() {
        bus_mutex_ = xSemaphoreCreateMutex();
        motion_mutex_ = xSemaphoreCreateMutex();
        if (bus_mutex_ == nullptr || motion_mutex_ == nullptr) {
            ESP_LOGE(TAG_NECK, "could not create mutexes");
            return false;
        }
        bus_.begin(SERVO_UART_NUM, SERVO_BAUDRATE, SERVO_TX_PIN, SERVO_RX_PIN, SERVO_BUS_ECHO);
        // ACK reading stays on (SCS::Level defaults to 1): with it off, a WritePos arriving while
        // the servo is still processing the previous one is silently dropped.
        ready_ = true;

        // Hold whatever position the servos are already in, before anything else.
        //
        // The SCS0009 remembers its last commanded set-point across a reset of the ESP32 but not
        // across its own power cycle, so on boot the head can drop or snap into an end stop
        // (upstream StackChan issues 121 and 123). Reading the current position and immediately writing it back with
        // time=0 pins it. Pitch first, because pitch is the axis with a stop to snap into.
        bool pitch_found = HoldCurrent(SERVO_PITCH_ID, pitch_, &ServoNeck::PitchDegToPos, true);
        bool yaw_found = HoldCurrent(SERVO_YAW_ID, yaw_, &ServoNeck::YawDegToPos, false);
        servos_found_ = (pitch_found ? 1 : 0) + (yaw_found ? 1 : 0);
        return true;
    }

    bool ready() const { return ready_; }
    // How many of the two servos answered at boot.
    int servos_found() const { return servos_found_; }

    // Stage a move. Returns immediately; Tick() does the work.
    void StartMove(int yaw_deg, int pitch_deg, uint32_t duration_ms) {
        if (!ready_) {
            return;
        }
        yaw_deg = Clamp(yaw_deg, SAFE_YAW_MIN, SAFE_YAW_MAX);
        pitch_deg = Clamp(pitch_deg, SAFE_PITCH_MIN, SAFE_PITCH_MAX);
        if (duration_ms == 0) duration_ms = MOTION_TICK_MS;
        uint32_t now_ms = NowMs();
        xSemaphoreTake(motion_mutex_, portMAX_DELAY);
        uint64_t token = ++next_token_;
        Stage(yaw_, yaw_deg, now_ms, duration_ms, token);
        Stage(pitch_, pitch_deg, now_ms, duration_ms, token);
        xSemaphoreGive(motion_mutex_);
    }

    // Invalidate in-flight requests without staging a new one - used when torque is dropped or
    // the position is re-synced from the servo, neither of which goes through StartMove.
    void InvalidateRequests() {
        if (motion_mutex_ == nullptr) {
            return;
        }
        xSemaphoreTake(motion_mutex_, portMAX_DELAY);
        ++next_token_;
        yaw_.moving = false;
        pitch_.moving = false;
        xSemaphoreGive(motion_mutex_);
    }

    int yaw_deg() const { return yaw_.current_deg; }
    int pitch_deg() const { return pitch_.current_deg; }
    bool moving() const { return yaw_.moving || pitch_.moving; }

    bool SetTorque(bool on) {
        if (!ready_) {
            return false;
        }
        if (!on) {
            // Anything in flight would fight the release.
            InvalidateRequests();
        }
        xSemaphoreTake(bus_mutex_, portMAX_DELAY);
        // EnableTorque takes uint8_t, not bool - made explicit rather than left to an
        // implicit conversion.
        uint8_t flag = on ? 1 : 0;
        bool ok = bus_.EnableTorque(SERVO_YAW_ID, flag) == 0 &&
                  bus_.EnableTorque(SERVO_PITCH_ID, flag) == 0;
        xSemaphoreGive(bus_mutex_);
        if (ok) {
            torque_on_ = on;
        }
        return ok;
    }

    bool torque_on() const { return torque_on_; }

    // One step of interpolation for both axes. Call every MOTION_TICK_MS from a task.
    void Tick() {
        if (!ready_) {
            return;
        }
        uint32_t now_ms = NowMs();

        Axis yaw_local, pitch_local;
        uint64_t token;
        xSemaphoreTake(motion_mutex_, portMAX_DELAY);
        if (!yaw_.moving && !pitch_.moving) {
            xSemaphoreGive(motion_mutex_);
            return;
        }
        yaw_local = yaw_;
        pitch_local = pitch_;
        token = next_token_;
        int yaw_next = yaw_.current_deg;
        bool yaw_moving = yaw_.moving;
        Advance(yaw_local, now_ms, yaw_next, yaw_moving);
        int pitch_next = pitch_.current_deg;
        bool pitch_moving = pitch_.moving;
        Advance(pitch_local, now_ms, pitch_next, pitch_moving);
        xSemaphoreGive(motion_mutex_);

        // The bus is slow relative to the mutex, so it is used without holding motion_mutex_.
        // A request arriving in this window would make the writes below stale, which is what the
        // token re-check after them is for.
        xSemaphoreTake(bus_mutex_, portMAX_DELAY);
        if (yaw_local.moving) {
            bus_.WritePos(SERVO_YAW_ID, YawDegToPos(yaw_next), MOTION_PER_WRITE_TIME_MS, 0);
        }
        if (pitch_local.moving) {
            bus_.WritePos(SERVO_PITCH_ID, PitchDegToPos(pitch_next), MOTION_PER_WRITE_TIME_MS, 0);
        }
        xSemaphoreGive(bus_mutex_);

        xSemaphoreTake(motion_mutex_, portMAX_DELAY);
        // Only commit if this is still the request we computed from.
        if (next_token_ == token) {
            yaw_.current_deg = yaw_next;
            yaw_.moving = yaw_moving;
            pitch_.current_deg = pitch_next;
            pitch_.moving = pitch_moving;
        }
        xSemaphoreGive(motion_mutex_);
    }

    // Ask a servo where it actually is, rather than where we last told it to go. The only way
    // to tell "the head is at zero" from "the head is not plugged in": every other position
    // report on this board is the commanded value echoed back.
    //
    // Takes the same mutex the motion task does - the bus is half duplex, so a read interleaved
    // with a write returns a corrupted frame rather than an error.
    int Ping(uint8_t id) {
        if (!ready_) {
            return -1;
        }
        xSemaphoreTake(bus_mutex_, portMAX_DELAY);
        int pos = bus_.ReadPos(id);
        xSemaphoreGive(bus_mutex_);
        return pos;
    }

private:
    static uint32_t NowMs() {
        return static_cast<uint32_t>(esp_timer_get_time() / 1000);
    }

    static void Stage(Axis& axis, int target_deg, uint32_t now_ms,
                      uint32_t duration_ms, uint64_t token) {
        axis.start_deg = axis.current_deg;
        axis.target_deg = target_deg;
        axis.move_start_ms = now_ms;
        axis.move_duration_ms = duration_ms;
        axis.moving = (target_deg != axis.current_deg);
        axis.request_token = token;
    }

    // Wall-clock linear progress through the eased curve. Wall clock rather than accumulated
    // ticks so bus latency or mutex contention cannot stretch a move indefinitely.
    static void Advance(const Axis& axis, uint32_t now_ms,
                        int& next_deg, bool& still_moving) {
        if (!axis.moving) {
            return;
        }
        uint32_t elapsed = now_ms - axis.move_start_ms;
        if (axis.move_duration_ms == 0 || elapsed >= axis.move_duration_ms) {
            next_deg = axis.target_deg;
            still_moving = false;
            return;
        }
        float t = static_cast<float>(elapsed) / static_cast<float>(axis.move_duration_ms);
        float eased = EaseOutCubic(t);
        int delta = axis.target_deg - axis.start_deg;
        next_deg = axis.start_deg + static_cast<int>(lroundf(delta * eased));
    }

    // Read where an axis actually is and immediately command it to stay there.
    bool HoldCurrent(uint8_t id, Axis& axis, int (*to_pos)(int), bool clamp_pitch) {
        int pos = -1;
        for (int i = 0; i < BOOT_READPOS_MAX_ATTEMPTS; ++i) {
            xSemaphoreTake(bus_mutex_, portMAX_DELAY);
            pos = bus_.ReadPos(id);
            xSemaphoreGive(bus_mutex_);
            if (pos >= 0) {
                break;
            }
            // The chip needs roughly 200 ms after power-up before it answers (upstream StackChan issue 138).
            vTaskDelay(pdMS_TO_TICKS(BOOT_READPOS_RETRY_MS));
        }
        if (pos < 0) {
            ESP_LOGW(TAG_NECK, "servo %u did not report its position; not holding it", id);
            return false;
        }
        // Convert back to degrees using the same scale the write path uses.
        int deg = clamp_pitch
            ? Clamp(PosToDeg(pos, SERVO_PITCH_CENTER_POS, SERVO_PITCH_DIRECTION),
                    SAFE_PITCH_MIN, SAFE_PITCH_MAX)
            : Clamp(PosToDeg(pos, SERVO_YAW_CENTER_POS, SERVO_YAW_DIRECTION),
                    SAFE_YAW_MIN, SAFE_YAW_MAX);
        xSemaphoreTake(bus_mutex_, portMAX_DELAY);
        // time=0: hold it exactly here, right now.
        bus_.WritePos(id, to_pos(deg), 0, 0);
        xSemaphoreGive(bus_mutex_);
        axis.current_deg = deg;
        axis.target_deg = deg;
        axis.moving = false;
        ESP_LOGI(TAG_NECK, "servo %u held at raw %d (%d deg)", id, pos, deg);
        return true;
    }

    static constexpr const char* TAG_NECK = "ServoNeck";

    ScsBus bus_;
    SemaphoreHandle_t bus_mutex_ = nullptr;
    SemaphoreHandle_t motion_mutex_ = nullptr;
    Axis yaw_;
    Axis pitch_;
    uint64_t next_token_ = 0;
    bool ready_ = false;
    bool torque_on_ = true;
    int servos_found_ = 0;
};
