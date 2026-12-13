// On-device reflexes for the neck, so the robot keeps moving while the PC thinks.
//
// The behaviour follows StackChan's idle_motion, breath and speaking modifiers
// (m5stack/StackChan, firmware/main/stackchan/modifiers, MIT), rewritten on top
// of ServoNeck because those modifiers drive M5's own servo and avatar classes.
// Blink and idle expressions need the face and come with it.
//
// None of this needs the network: it reads the device state and nothing else.
#pragma once

#include "application.h"
#include "servo_neck.h"
#include "session_watch.h"

#include <esp_log.h>

#include <esp_random.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <atomic>
#include <cstdint>

class NeckReflexes {
public:
    explicit NeckReflexes(ServoNeck* neck) : neck_(neck) {}

    void Start() {
        xTaskCreate([](void* self) { static_cast<NeckReflexes*>(self)->Run(); },
                    "neck_reflexes", 3072, this, 3, nullptr);
    }

    // A deliberate move, such as a tool call from the PC, owns the head for a
    // while. The breath then continues around the new pose.
    void NoteCommandedMove(int yaw_deg, int pitch_deg) {
        base_yaw_.store(yaw_deg);
        base_pitch_.store(pitch_deg);
        hold_until_ms_.store(NowMs() + kHoldAfterCommandMs);
    }

    // Lasts until the PC's session ends (see HEAD_REST_AFTER_SESSION_MS).
    void SetEnabled(bool enabled) { enabled_.store(enabled); }
    bool enabled() const { return enabled_.load(); }

private:
    static constexpr uint32_t kTickMs = 100;
    static constexpr uint32_t kHoldAfterCommandMs = 5000;

    // Idle glance: a small look around every few seconds, as in IdleMotionModifier.
    static constexpr int kGlanceYawSpan = 25;
    static constexpr int kGlancePitchMin = 0;
    static constexpr int kGlancePitchMax = 12;
    static constexpr uint32_t kGlanceMoveMs = 1400;
    static constexpr uint32_t kGlanceGapMinMs = 3000;
    static constexpr uint32_t kGlanceGapMaxMs = 8000;

    // Breath: a slow rise and fall of the head around wherever it rests.
    static constexpr int kBreathDeg = 2;
    static constexpr uint32_t kBreathHalfPeriodMs = 2000;

    // Speaking: small nods while the robot talks.
    static constexpr int kNodDeg = 4;
    static constexpr uint32_t kNodHalfPeriodMs = 350;

    // Listening: face the person, slightly up.
    static constexpr int kListenPitch = 5;

    static uint32_t NowMs() { return static_cast<uint32_t>(esp_timer_get_time() / 1000); }

    static int RandomIn(int lo, int hi) {
        return lo + static_cast<int>(esp_random() % static_cast<uint32_t>(hi - lo + 1));
    }

    void Run() {
        uint32_t next_glance_ms = NowMs() + kGlanceGapMinMs;
        uint32_t next_breath_ms = 0;
        uint32_t next_nod_ms = 0;
        bool breath_up = false;
        bool nod_down = false;
        DeviceState last_state = kDeviceStateUnknown;

        while (true) {
            vTaskDelay(pdMS_TO_TICKS(kTickMs));
            const uint32_t now = NowMs();
            const DeviceState state = Application::GetInstance().GetDeviceState();
            const bool in_session = state == kDeviceStateConnecting ||
                                    state == kDeviceStateListening ||
                                    state == kDeviceStateSpeaking;
            if (session_.Ended(now, in_session)) {
                ReturnToRest(now, next_breath_ms);
            }
            if (!enabled_.load() || !neck_->torque_on() ||
                static_cast<int32_t>(now - hold_until_ms_.load()) < 0) {
                continue;
            }

            const bool state_changed = state != last_state;
            last_state = state;
            const int base_yaw = base_yaw_.load();
            const int base_pitch = base_pitch_.load();

            switch (state) {
                case kDeviceStateSpeaking:
                    if (static_cast<int32_t>(now - next_nod_ms) >= 0) {
                        nod_down = !nod_down;
                        neck_->StartMove(base_yaw, base_pitch + (nod_down ? -kNodDeg : 0),
                                         kNodHalfPeriodMs);
                        next_nod_ms = now + kNodHalfPeriodMs;
                    }
                    break;

                case kDeviceStateListening:
                    if (state_changed) {
                        base_yaw_.store(0);
                        base_pitch_.store(kListenPitch);
                        neck_->StartMove(0, kListenPitch, 600);
                        next_breath_ms = now + 600;
                    } else {
                        Breathe(now, next_breath_ms, breath_up);
                    }
                    break;

                case kDeviceStateIdle:
                    if (static_cast<int32_t>(now - next_glance_ms) >= 0) {
                        const int yaw = RandomIn(-kGlanceYawSpan, kGlanceYawSpan);
                        const int pitch = RandomIn(kGlancePitchMin, kGlancePitchMax);
                        base_yaw_.store(yaw);
                        base_pitch_.store(pitch);
                        neck_->StartMove(yaw, pitch, kGlanceMoveMs);
                        next_breath_ms = now + kGlanceMoveMs;
                        next_glance_ms = now + static_cast<uint32_t>(
                                                   RandomIn(kGlanceGapMinMs, kGlanceGapMaxMs));
                    } else {
                        Breathe(now, next_breath_ms, breath_up);
                    }
                    break;

                default:
                    // Starting, connecting, Wi-Fi setup, upgrades: keep still.
                    break;
            }
        }
    }

    // The session is over: drop what the PC asked the head to hold or skip,
    // ease back to the boot pose and let the reflexes run again. Torque is
    // not touched, so a head the PC released stays released.
    void ReturnToRest(uint32_t now, uint32_t& next_breath_ms) {
        ESP_LOGI("NeckReflexes", "PC session ended: easing the head to rest, reflexes on");
        enabled_.store(true);
        hold_until_ms_.store(0);
        base_yaw_.store(BOOT_INIT_YAW_DEG);
        base_pitch_.store(BOOT_INIT_PITCH_DEG);
        if (neck_->torque_on() &&
            neck_->StartMove(BOOT_INIT_YAW_DEG, BOOT_INIT_PITCH_DEG, HEAD_REST_MOVE_MS)) {
            next_breath_ms = now + HEAD_REST_MOVE_MS;
        }
    }

    void Breathe(uint32_t now, uint32_t& next_breath_ms, bool& breath_up) {
        if (neck_->moving() || static_cast<int32_t>(now - next_breath_ms) < 0) {
            return;
        }
        breath_up = !breath_up;
        neck_->StartMove(base_yaw_.load(), base_pitch_.load() + (breath_up ? kBreathDeg : 0),
                         kBreathHalfPeriodMs);
        next_breath_ms = now + kBreathHalfPeriodMs;
    }

    ServoNeck* neck_;
    std::atomic<bool> enabled_{true};
    std::atomic<int> base_yaw_{BOOT_INIT_YAW_DEG};
    std::atomic<int> base_pitch_{BOOT_INIT_PITCH_DEG};
    std::atomic<uint32_t> hold_until_ms_{0};
    SessionWatch session_{HEAD_REST_AFTER_SESSION_MS};
};
