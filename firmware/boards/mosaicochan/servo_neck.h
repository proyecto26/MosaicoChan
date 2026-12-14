// The servo neck: two SCS0009 servos, pan (yaw) and tilt (pitch).
//
// Copied from ServoNeck in xiaozhi-esp32 main/boards/m5stack/stackchan/stackchan.cc
// (MIT). MosaicoChan changes the degree conversion to use the calibration in
// config.h, clamps yaw as well as pitch, turns on the bus echo check, reports
// how many servos answered at boot, keeps torque state per axis, and only
// counts an angle as reached once the servo acknowledged the write.
//
// The bus is a template parameter so host tests can drive it with a fake bus
// (firmware/tests/). The firmware uses ServoNeck, the FeetechScs version.
#pragma once

#include "config.h"
#include "feetech_scs.h"

#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include <atomic>
#include <cmath>
#include <cstdint>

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
template <typename ScsBus>
class ServoNeckT {
public:
    // What we know about an axis's torque. kUnknown means the servo did not
    // acknowledge the last torque write, so it may or may not be holding.
    enum class Torque : uint8_t { kOff, kOn, kUnknown };

    struct TorqueResult {
        bool yaw_ok = false;
        bool pitch_ok = false;
        bool ok() const { return yaw_ok && pitch_ok; }
    };

    struct Axis {
        int target_deg = 0;
        int start_deg = 0;
        // The last angle the servo acknowledged. A write that was not
        // acknowledged never moves this, so it is never ahead of the servo.
        int current_deg = 0;
        // Writes in a row that the servo did not acknowledge, for this move.
        int failed_writes = 0;
        // The move gave up after too many unacknowledged writes.
        bool stalled = false;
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
    // Unacknowledged writes in a row before a move gives up: 10 ticks, 200 ms.
    static constexpr int MAX_FAILED_WRITES = 10;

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
        const auto pitch = HoldCurrent(SERVO_PITCH_ID, pitch_, &ServoNeckT::PitchDegToPos, true);
        const auto yaw = HoldCurrent(SERVO_YAW_ID, yaw_, &ServoNeckT::YawDegToPos, false);
        // A position reply identifies a servo, but cannot confirm a subsequent hold.
        servos_found_ = static_cast<int>(pitch.found) + static_cast<int>(yaw.found);
        yaw_torque_ = yaw.held ? Torque::kOn : Torque::kUnknown;
        pitch_torque_ = pitch.held ? Torque::kOn : Torque::kUnknown;
        return true;
    }

    bool ready() const { return ready_; }
    // How many of the two servos answered at boot.
    int servos_found() const { return servos_found_; }

    // Stage a move. Returns immediately; Tick() does the work. Refuses, and
    // returns false, unless both servos acknowledged torque on: every caller
    // (boot centring, tools, reflexes, the pat nod) goes through here, so a
    // servo in an unknown state never has its partner moved around it.
    bool StartMove(int yaw_deg, int pitch_deg, uint32_t duration_ms) {
        if (!ready_ || !torque_on()) {
            return false;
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
        return true;
    }

    // Invalidate in-flight requests without staging a new one - used when torque is dropped or
    // the position is re-synced from the servo, neither of which goes through StartMove.
    void InvalidateRequests() {
        if (motion_mutex_ == nullptr) {
            return;
        }
        xSemaphoreTake(motion_mutex_, portMAX_DELAY);
        ++next_token_;
        // A cancelled move has no target any more: the head is where the servo
        // last acknowledged, and the tools should not report the old target.
        yaw_.moving = false;
        yaw_.target_deg = yaw_.current_deg;
        pitch_.moving = false;
        pitch_.target_deg = pitch_.current_deg;
        xSemaphoreGive(motion_mutex_);
    }

    // Last acknowledged angles, and where the current move is going.
    int yaw_deg() const { return yaw_.current_deg; }
    int pitch_deg() const { return pitch_.current_deg; }
    int yaw_target_deg() const { return yaw_.target_deg; }
    int pitch_target_deg() const { return pitch_.target_deg; }
    bool moving() const { return yaw_.moving || pitch_.moving; }
    bool yaw_stalled() const { return yaw_.stalled; }
    bool pitch_stalled() const { return pitch_.stalled; }

    // Where the servos say they are, in degrees. False when a servo did not
    // answer; the angle is then left as it was.
    bool ReadMeasured(int& yaw_deg, int& pitch_deg) {
        bool ok = true;
        int pos = Ping(SERVO_YAW_ID);
        if (pos >= 0) {
            yaw_deg = PosToDeg(pos, SERVO_YAW_CENTER_POS, SERVO_YAW_DIRECTION);
        } else {
            ok = false;
        }
        pos = Ping(SERVO_PITCH_ID);
        if (pos >= 0) {
            pitch_deg = PosToDeg(pos, SERVO_PITCH_CENTER_POS, SERVO_PITCH_DIRECTION);
        } else {
            ok = false;
        }
        return ok;
    }

    // Turn torque on or off on both servos. Both are always tried, so a yaw
    // that does not answer cannot leave pitch holding during a release. An
    // axis that did not acknowledge goes to Torque::kUnknown, and torque_on()
    // stays false until a later call succeeds on both.
    TorqueResult SetTorque(bool on) {
        TorqueResult result;
        if (!ready_) {
            return result;
        }
        if (!on) {
            // Anything in flight would fight the release.
            InvalidateRequests();
        }
        // EnableTorque takes uint8_t, not bool - made explicit rather than left to an
        // implicit conversion.
        const uint8_t flag = on ? 1 : 0;
        xSemaphoreTake(bus_mutex_, portMAX_DELAY);
        result.yaw_ok = bus_.EnableTorque(SERVO_YAW_ID, flag) == 0;
        result.pitch_ok = bus_.EnableTorque(SERVO_PITCH_ID, flag) == 0;
        xSemaphoreGive(bus_mutex_);
        const Torque wanted = on ? Torque::kOn : Torque::kOff;
        yaw_torque_ = result.yaw_ok ? wanted : Torque::kUnknown;
        pitch_torque_ = result.pitch_ok ? wanted : Torque::kUnknown;
        if (!result.ok() || on) {
            // Either a servo is in an unknown state, or torque just came back
            // and should hold where the head is: drop whatever was staged.
            InvalidateRequests();
        }
        return result;
    }

    // True only when both servos acknowledged torque on. Motion and reflexes
    // check this, so they stay still while either axis is off or unknown.
    bool torque_on() const {
        return yaw_torque_ == Torque::kOn && pitch_torque_ == Torque::kOn;
    }
    Torque yaw_torque() const { return yaw_torque_; }
    Torque pitch_torque() const { return pitch_torque_; }

    static const char* TorqueName(Torque t) {
        switch (t) {
            case Torque::kOn: return "on";
            case Torque::kOff: return "off";
            default: return "unknown";
        }
    }

    // One step of interpolation for both axes. Call every MOTION_TICK_MS from a task.
    void Tick() {
        if (!ready_) {
            return;
        }
        // Second guard, for a move staged before torque was lost: write
        // nothing while either axis is off or unknown, and drop the move.
        if (!torque_on()) {
            if (yaw_.moving || pitch_.moving) {
                InvalidateRequests();
            }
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
        bool yaw_ok = true;
        bool pitch_ok = true;
        xSemaphoreTake(bus_mutex_, portMAX_DELAY);
        if (yaw_local.moving) {
            yaw_ok = bus_.WritePos(SERVO_YAW_ID, YawDegToPos(yaw_next),
                                   MOTION_PER_WRITE_TIME_MS, 0) == 0;
        }
        if (pitch_local.moving) {
            pitch_ok = bus_.WritePos(SERVO_PITCH_ID, PitchDegToPos(pitch_next),
                                     MOTION_PER_WRITE_TIME_MS, 0) == 0;
        }
        xSemaphoreGive(bus_mutex_);

        xSemaphoreTake(motion_mutex_, portMAX_DELAY);
        // Only commit if this is still the request we computed from.
        if (next_token_ == token) {
            Commit(yaw_, yaw_local.moving, yaw_ok, yaw_next, yaw_moving);
            Commit(pitch_, pitch_local.moving, pitch_ok, pitch_next, pitch_moving);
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

    // Apply one tick's write to an axis. An acknowledged write moves the angle
    // on; an unacknowledged one leaves it where the servo last confirmed and
    // retries next tick, until MAX_FAILED_WRITES in a row stalls the move.
    static void Commit(Axis& axis, bool wrote, bool ok, int next_deg, bool still_moving) {
        if (!wrote) {
            return;
        }
        if (ok) {
            axis.current_deg = next_deg;
            axis.moving = still_moving;
            axis.failed_writes = 0;
            return;
        }
        if (++axis.failed_writes >= MAX_FAILED_WRITES) {
            axis.moving = false;
            axis.stalled = true;
        }
    }

    static void Stage(Axis& axis, int target_deg, uint32_t now_ms,
                      uint32_t duration_ms, uint64_t token) {
        axis.failed_writes = 0;
        axis.stalled = false;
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

    struct HoldResult {
        bool found;
        bool held;
    };

    // Read where an axis actually is and immediately command it to stay there.
    HoldResult HoldCurrent(uint8_t id, Axis& axis, int (*to_pos)(int), bool clamp_pitch) {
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
            return {false, false};
        }
        // Convert back to degrees using the same scale the write path uses.
        int deg = clamp_pitch
            ? Clamp(PosToDeg(pos, SERVO_PITCH_CENTER_POS, SERVO_PITCH_DIRECTION),
                    SAFE_PITCH_MIN, SAFE_PITCH_MAX)
            : Clamp(PosToDeg(pos, SERVO_YAW_CENTER_POS, SERVO_YAW_DIRECTION),
                    SAFE_YAW_MIN, SAFE_YAW_MAX);
        xSemaphoreTake(bus_mutex_, portMAX_DELAY);
        // time=0: hold it exactly here, right now.
        const bool held = bus_.WritePos(id, to_pos(deg), 0, 0) == 0;
        xSemaphoreGive(bus_mutex_);
        axis.current_deg = deg;
        axis.target_deg = deg;
        axis.moving = false;
        if (held) {
            ESP_LOGI(TAG_NECK, "servo %u held at raw %d (%d deg)", id, pos, deg);
        } else {
            ESP_LOGW(TAG_NECK, "servo %u did not acknowledge the hold", id);
        }
        return {true, held};
    }

    static constexpr const char* TAG_NECK = "ServoNeck";

    ScsBus bus_;
    SemaphoreHandle_t bus_mutex_ = nullptr;
    SemaphoreHandle_t motion_mutex_ = nullptr;
    Axis yaw_;
    Axis pitch_;
    uint64_t next_token_ = 0;
    bool ready_ = false;
    // Written by SetTorque on the tool task, read by Tick on the neck task.
    std::atomic<Torque> yaw_torque_{Torque::kUnknown};
    std::atomic<Torque> pitch_torque_{Torque::kUnknown};
    int servos_found_ = 0;

#ifdef SERVO_NECK_TESTING
public:
    ScsBus& bus_for_test() { return bus_; }
#endif
};

using ServoNeck = ServoNeckT<FeetechScs>;
