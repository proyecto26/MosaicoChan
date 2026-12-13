// The head's sensors as events: pat (MPR121 touch pads), wave (APDS-9960
// proximity) and nfc_tap (PN532).
//
// One task polls the three chips on the right slot's I2C bus. A reaction
// callback runs the moment something happens, so the face and the neck answer
// at once; the event itself goes into a numbered queue that the PC reads with
// a device tool, and is also pushed as an MCP notification when the link is up.
// A queue the PC reads by sequence number survives the PC being offline.
#pragma once

#include <driver/i2c_master.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <cstdint>
#include <deque>
#include <functional>
#include <string>
#include <vector>

struct HeadEvent {
    uint32_t seq = 0;
    int64_t t_ms = 0;  // milliseconds since boot (monotonic)
    std::string type;  // "pat", "wave" or "nfc_tap"
    int count = 1;     // pats merged into this event
    std::string uid;   // NFC tag UID in hex, for nfc_tap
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
    // Returns false only when no sensor answered at all.
    bool Begin(i2c_master_bus_handle_t bus, bool allow_mpr121_0x5a, ReactionCallback on_reaction,
               EventCallback on_event);

    // Events with a sequence number above after_seq, oldest first.
    std::vector<HeadEvent> EventsAfter(uint32_t after_seq);

    bool has_touch() const { return mpr121_ != nullptr; }
    bool has_proximity() const { return apds_ != nullptr; }
    bool has_nfc() const { return pn532_ != nullptr; }
    std::string Summary() const;

private:
    static constexpr size_t kMaxQueued = 32;
    static constexpr uint32_t kTickMs = 20;

    i2c_master_dev_handle_t mpr121_ = nullptr;
    i2c_master_dev_handle_t apds_ = nullptr;
    i2c_master_dev_handle_t pn532_ = nullptr;
    uint8_t mpr121_addr_ = 0;
    ReactionCallback on_reaction_;
    EventCallback on_event_;

    SemaphoreHandle_t queue_mutex_ = nullptr;
    std::deque<HeadEvent> queue_;
    uint32_t next_seq_ = 1;

    // Pat state.
    bool touching_ = false;
    int64_t touch_start_ms_ = 0;
    int pending_pats_ = 0;
    int64_t last_pat_ms_ = 0;

    // Wave state.
    bool near_ = false;
    int64_t near_start_ms_ = 0;

    // NFC state.
    int64_t next_nfc_poll_ms_ = 0;
    std::string last_uid_;
    int64_t last_uid_ms_ = 0;

    i2c_master_dev_handle_t AddDevice(i2c_master_bus_handle_t bus, uint8_t addr);
    void Run();
    void PollTouch(int64_t now);
    void PollProximity(int64_t now);
    void PollNfc(int64_t now);
    void Queue(HeadEvent event);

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
};
