// The head's sensors as events: pat (MPR121 touch pads), wave (APDS-9960
// proximity) and nfc_tap (PN532).
//
// Two tasks share the right slot's I2C bus. The gesture task reads touch and
// proximity every HEAD_TOUCH_TICK_MS; the NFC task polls the PN532 on its own,
// so a slow or failing NFC read never delays a pat or a wave. A reaction
// callback runs the moment something happens, so the face and the neck answer
// at once; the event itself goes into a numbered log (head_events.h) that the
// PC reads with a device tool, and is also pushed as an MCP notification when
// the link is up.
#pragma once

#include <driver/i2c_master.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "config.h"
#include "head_events.h"
#include "head_gestures.h"

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>

// How long the loops took since boot, so latency can be checked on the bench.
struct HeadTiming {
    // Longest gap between two touch reads: the worst case from a pat ending
    // to the face reacting, before the reaction itself.
    int64_t touch_gap_max_ms = 0;
    // Longest NFC poll (one InListPassiveTarget, including a timeout).
    int64_t nfc_poll_max_ms = 0;
    // NFC polls that hit their timeout and were aborted.
    uint32_t nfc_timeouts = 0;
};

class HeadSensors {
public:
    // Runs on the sensor task the moment a pat, wave or tag is seen, before
    // pats are merged. Keep it short: change the face, start a nod.
    using ReactionCallback = std::function<void(const std::string& type)>;
    // Runs on the sensor task when an event is queued for the PC.
    using EventCallback = std::function<void(const HeadEvent&)>;

    // bus: the I2C master bus on GPIO0/GPIO1. allow_mpr121_0x5a is false on
    // board v1.0, where the touch screen already holds 0x5A on that bus.
    // allow_nfc is false on v1.0 unless HEAD_NFC_ON_V1_0 is set (config.h).
    // Returns false only when no sensor answered at all.
    bool Begin(i2c_master_bus_handle_t bus, bool allow_mpr121_0x5a, bool allow_nfc,
               ReactionCallback on_reaction, EventCallback on_event);

    // Events after the reader's cursor (boot_id, after_seq), oldest first,
    // with reset and missed set as head_events.h describes.
    HeadEventPage EventsAfter(uint32_t boot_id, uint32_t after_seq);
    uint32_t boot_id() const { return log_.boot_id(); }
    HeadTiming timing() const;

    bool has_touch() const { return mpr121_ != nullptr; }
    bool has_proximity() const { return apds_ != nullptr; }
    bool has_nfc() const { return pn532_ != nullptr; }
    bool nfc_enabled() const { return nfc_enabled_; }
    std::string Summary() const;

private:

    i2c_master_dev_handle_t mpr121_ = nullptr;
    i2c_master_dev_handle_t apds_ = nullptr;
    i2c_master_dev_handle_t pn532_ = nullptr;
    bool nfc_enabled_ = true;
    uint8_t mpr121_addr_ = 0;
    ReactionCallback on_reaction_;
    EventCallback on_event_;

    SemaphoreHandle_t log_mutex_ = nullptr;
    HeadEventLog log_;

    PatDetector pats_{HEAD_PAT_MAX_MS, HEAD_PAT_MERGE_MS};
    WaveDetector waves_{HEAD_WAVE_ON, HEAD_WAVE_OFF, HEAD_WAVE_MIN_MS, HEAD_WAVE_MAX_MS};
    NfcDebounce nfc_repeat_{HEAD_NFC_REPEAT_MS};

    // 32-bit, so the atomics are lock-free on the RISC-V core.
    std::atomic<int32_t> touch_gap_max_ms_{0};
    std::atomic<int32_t> nfc_poll_max_ms_{0};
    std::atomic<uint32_t> nfc_timeouts_{0};

    i2c_master_dev_handle_t AddDevice(i2c_master_bus_handle_t bus, uint8_t addr);
    void RunGestures();
    void RunNfc();
    void PollTouch(int64_t now);
    void PollProximity(int64_t now);
    void PollNfc(int64_t now);
    void Queue(HeadEvent event);
    void Pn532Abort();

    // MPR121
    bool InitMpr121();
    int ReadTouchMask();
    // APDS-9960
    bool InitApds9960();
    int ReadProximity();
    // PN532
    bool InitPn532();
    bool Pn532Command(const uint8_t* cmd, size_t len, uint8_t* response, size_t& response_len,
                      int timeout_ms);
    bool Pn532WaitReady(int timeout_ms);
    bool Pn532ReadUid(std::string& uid_hex);

#ifdef HEAD_SENSORS_TESTING
    friend struct HeadSensorsTest;
#endif
};
