// SPDX-License-Identifier: MIT
//
// Register sequences follow the public datasheets: NXP MPR121 (with the
// start-up order Adafruit_MPR121 uses), Broadcom APDS-9960 (proximity engine
// only) and the NXP PN532 user manual (I2C framing, SAMConfiguration,
// RFConfiguration and InListPassiveTarget).
#include "head_sensors.h"

#include "config.h"

#include <esp_log.h>
#include <esp_random.h>
#include <esp_timer.h>
#include <freertos/task.h>

#include <cstdio>
#include <cstring>

#define TAG "HeadSensors"

namespace {

constexpr int kI2cTimeoutMs = 50;
// The PN532 shares the bus with the touch and proximity chips, and a
// transaction holds the bus until it ends. Keep its transactions short so a
// PN532 that stretches the clock or stops answering cannot stall a pat.
constexpr int kPnI2cTimeoutMs = 10;

// Latency budget for the 100 ms face reaction in #8. A pat or a wave is seen
// at the first gesture read after it ends: at most HEAD_TOUCH_TICK_MS, plus
// waiting behind one PN532 transaction for the bus, plus our own read.
static_assert(HEAD_TOUCH_TICK_MS + kPnI2cTimeoutMs + kI2cTimeoutMs <= 100,
              "a pat or wave could take longer than 100 ms to reach the face");
// A tag is seen at the next poll: at most the poll interval plus one poll,
// which gives up after HEAD_NFC_READ_TIMEOUT_MS.
static_assert(HEAD_NFC_POLL_MS + HEAD_NFC_READ_TIMEOUT_MS <= 100,
              "an NFC tap could take longer than 100 ms to reach the face");

int64_t NowMs() { return esp_timer_get_time() / 1000; }

// Sleep at least ms, and at least one tick. The S31 build runs FreeRTOS at
// 100 Hz, where pdMS_TO_TICKS(5) is 0 and would only yield, so the PN532
// wait would spin on the shared bus.
void SleepMs(int64_t ms) {
    TickType_t ticks = pdMS_TO_TICKS(ms);
    vTaskDelay(ticks > 0 ? ticks : 1);
}

// ---- MPR121 registers
constexpr uint8_t kMprTouchStatus = 0x00;
constexpr uint8_t kMprTouchThreshold0 = 0x41;  // then release 0x42, two per electrode
constexpr uint8_t kMprDebounce = 0x5B;
constexpr uint8_t kMprConfig1 = 0x5C;
constexpr uint8_t kMprConfig2 = 0x5D;
constexpr uint8_t kMprEcr = 0x5E;
constexpr uint8_t kMprSoftReset = 0x80;
constexpr uint8_t kMprTouchThreshold = 12;
constexpr uint8_t kMprReleaseThreshold = 6;

// ---- APDS-9960 registers
constexpr uint8_t kApdsEnable = 0x80;
constexpr uint8_t kApdsPpulse = 0x8E;
constexpr uint8_t kApdsControl = 0x8F;
constexpr uint8_t kApdsId = 0x92;
constexpr uint8_t kApdsPdata = 0x9C;

// ---- PN532 commands
constexpr uint8_t kPnGetFirmwareVersion = 0x02;
constexpr uint8_t kPnSamConfiguration = 0x14;
constexpr uint8_t kPnRfConfiguration = 0x32;
constexpr uint8_t kPnInListPassiveTarget = 0x4A;
constexpr uint8_t kPnHostToPn = 0xD4;
constexpr uint8_t kPnPnToHost = 0xD5;

esp_err_t WriteReg(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t value) {
    const uint8_t buf[2] = {reg, value};
    return i2c_master_transmit(dev, buf, sizeof(buf), kI2cTimeoutMs);
}

esp_err_t ReadRegs(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t* out, size_t n) {
    return i2c_master_transmit_receive(dev, &reg, 1, out, n, kI2cTimeoutMs);
}

}  // namespace

i2c_master_dev_handle_t HeadSensors::AddDevice(i2c_master_bus_handle_t bus, uint8_t addr) {
    if (i2c_master_probe(bus, addr, kI2cTimeoutMs) != ESP_OK) {
        return nullptr;
    }
    const i2c_device_config_t config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = addr,
        .scl_speed_hz = HEAD_I2C_SPEED_HZ,
    };
    i2c_master_dev_handle_t dev = nullptr;
    if (i2c_master_bus_add_device(bus, &config, &dev) != ESP_OK) {
        return nullptr;
    }
    return dev;
}

bool HeadSensors::Begin(i2c_master_bus_handle_t bus, bool allow_mpr121_0x5a, bool allow_nfc,
                        ReactionCallback on_reaction, EventCallback on_event) {
    on_reaction_ = std::move(on_reaction);
    on_event_ = std::move(on_event);
    // A new id every boot, so a PC holding a cursor from before a restart
    // can tell that sequence numbers started over.
    // 31 bits, so the PC can pass it back as an MCP integer argument.
    log_.set_boot_id(esp_random() & 0x7FFFFFFFu);
    log_mutex_ = xSemaphoreCreateMutex();
    if (bus == nullptr || log_mutex_ == nullptr) {
        return false;
    }

    // MPR121: the ADDR pin picks 0x5A or 0x5B, and datasheets disagree on
    // which level gives which, so try both where both are allowed.
    for (uint8_t addr : {HEAD_MPR121_ADDR_A, HEAD_MPR121_ADDR_B}) {
        if (addr == HEAD_MPR121_ADDR_A && !allow_mpr121_0x5a) {
            continue;
        }
        mpr121_ = AddDevice(bus, addr);
        if (mpr121_ != nullptr) {
            mpr121_addr_ = addr;
            break;
        }
    }
    if (mpr121_ != nullptr && !InitMpr121()) {
        i2c_master_bus_rm_device(mpr121_);
        mpr121_ = nullptr;
    }

    apds_ = AddDevice(bus, HEAD_APDS9960_ADDR);
    if (apds_ != nullptr && !InitApds9960()) {
        i2c_master_bus_rm_device(apds_);
        apds_ = nullptr;
    }

    // The PN532 may NACK its first address while it wakes up.
    nfc_enabled_ = allow_nfc;
    pn532_ = allow_nfc ? AddDevice(bus, HEAD_PN532_ADDR) : nullptr;
    if (allow_nfc && pn532_ == nullptr) {
        vTaskDelay(pdMS_TO_TICKS(20));
        pn532_ = AddDevice(bus, HEAD_PN532_ADDR);
    }
    if (pn532_ != nullptr && !InitPn532()) {
        i2c_master_bus_rm_device(pn532_);
        pn532_ = nullptr;
    }

    ESP_LOGI(TAG, "%s", Summary().c_str());
    if (mpr121_ == nullptr && apds_ == nullptr && pn532_ == nullptr) {
        return false;
    }

    if (mpr121_ != nullptr || apds_ != nullptr) {
        xTaskCreate([](void* self) { static_cast<HeadSensors*>(self)->RunGestures(); },
                    "head_gestures", 4096, this, 5, nullptr);
    }
    if (pn532_ != nullptr) {
        // Lower priority than the gesture task: if both are ready, the pat wins.
        xTaskCreate([](void* self) { static_cast<HeadSensors*>(self)->RunNfc(); }, "head_nfc",
                    4096, this, 4, nullptr);
    }
    return true;
}

std::string HeadSensors::Summary() const {
    char buf[128];
    snprintf(buf, sizeof(buf), "touch MPR121 %s, proximity APDS-9960 %s, NFC PN532 %s",
             mpr121_ ? (mpr121_addr_ == HEAD_MPR121_ADDR_A ? "at 0x5A" : "at 0x5B") : "missing",
             apds_ ? "at 0x39" : "missing",
             pn532_ ? "at 0x24" : (nfc_enabled_ ? "missing" : "off on this board"));
    return buf;
}

HeadEventPage HeadSensors::EventsAfter(uint32_t boot_id, uint32_t after_seq) {
    xSemaphoreTake(log_mutex_, portMAX_DELAY);
    HeadEventPage page = log_.After(boot_id, after_seq);
    xSemaphoreGive(log_mutex_);
    return page;
}

HeadTiming HeadSensors::timing() const {
    HeadTiming t;
    t.touch_gap_max_ms = touch_gap_max_ms_.load();
    t.nfc_poll_max_ms = nfc_poll_max_ms_.load();
    t.nfc_timeouts = nfc_timeouts_.load();
    return t;
}

void HeadSensors::Queue(HeadEvent event) {
    // Both tasks queue events; the log numbers them under the mutex.
    xSemaphoreTake(log_mutex_, portMAX_DELAY);
    event.seq = log_.Add(event);
    xSemaphoreGive(log_mutex_);
    ESP_LOGI(TAG, "event %lu: %s", (unsigned long)event.seq, event.type.c_str());
    if (on_event_) {
        on_event_(event);
    }
}

namespace {
void KeepMax(std::atomic<int32_t>& slot, int64_t value64) {
    const int32_t value = value64 > INT32_MAX ? INT32_MAX : static_cast<int32_t>(value64);
    int32_t seen = slot.load();
    while (value > seen && !slot.compare_exchange_weak(seen, value)) {
    }
}
}  // namespace

void HeadSensors::RunGestures() {
    int64_t last_read = NowMs();
    while (true) {
        const int64_t now = NowMs();
        KeepMax(touch_gap_max_ms_, now - last_read);
        last_read = now;
        if (mpr121_ != nullptr) PollTouch(now);
        if (apds_ != nullptr) PollProximity(now);
        SleepMs(HEAD_TOUCH_TICK_MS);
    }
}

void HeadSensors::RunNfc() {
    while (true) {
        const int64_t start = NowMs();
        PollNfc(start);
        const int64_t took = NowMs() - start;
        KeepMax(nfc_poll_max_ms_, took);
        const int64_t rest = HEAD_NFC_POLL_MS - took;
        SleepMs(rest > 5 ? rest : 5);
    }
}

// ---------------------------------------------------------------- pat

void HeadSensors::PollTouch(int64_t now) {
    const int mask = ReadTouchMask();
    // React on release, so a hand resting on the head is not a pat.
    if (mask >= 0 && pats_.Feed(now, mask != 0) && on_reaction_) {
        on_reaction_("pat");
    }
    int64_t t_ms = 0;
    int64_t started_ms = 0;
    if (const int count = pats_.TakeReady(now, t_ms, started_ms); count > 0) {
        HeadEvent event;
        event.type = "pat";
        event.t_ms = t_ms;
        event.started_ms = started_ms;
        event.count = count;
        Queue(event);
    }
}

bool HeadSensors::InitMpr121() {
    if (WriteReg(mpr121_, kMprSoftReset, 0x63) != ESP_OK) return false;
    SleepMs(2);
    WriteReg(mpr121_, kMprEcr, 0x00);  // stop mode, needed for configuration

    uint8_t config2 = 0;
    if (ReadRegs(mpr121_, kMprConfig2, &config2, 1) != ESP_OK || config2 != 0x24) {
        ESP_LOGW(TAG, "MPR121 CONFIG2 reads 0x%02X, expected 0x24", config2);
        return false;
    }

    for (int i = 0; i < HEAD_MPR121_PADS; ++i) {
        WriteReg(mpr121_, kMprTouchThreshold0 + 2 * i, kMprTouchThreshold);
        WriteReg(mpr121_, kMprTouchThreshold0 + 2 * i + 1, kMprReleaseThreshold);
    }
    // Baseline filter, as in the datasheet's quick-start values.
    const uint8_t filter[][2] = {
        {0x2B, 0x01}, {0x2C, 0x01}, {0x2D, 0x0E}, {0x2E, 0x00},  // rising
        {0x2F, 0x01}, {0x30, 0x05}, {0x31, 0x01}, {0x32, 0x00},  // falling
        {0x33, 0x00}, {0x34, 0x00}, {0x35, 0x00},                // touched
    };
    for (const auto& reg : filter) {
        WriteReg(mpr121_, reg[0], reg[1]);
    }
    WriteReg(mpr121_, kMprDebounce, 0x00);
    WriteReg(mpr121_, kMprConfig1, 0x10);  // 16 uA charge current
    WriteReg(mpr121_, kMprConfig2, 0x20);  // 0.5 us charge time
    // Run mode with baseline tracking, electrodes 0..HEAD_MPR121_PADS-1.
    return WriteReg(mpr121_, kMprEcr, 0x80 | HEAD_MPR121_PADS) == ESP_OK;
}

int HeadSensors::ReadTouchMask() {
    uint8_t buf[2];
    if (ReadRegs(mpr121_, kMprTouchStatus, buf, sizeof(buf)) != ESP_OK) {
        return -1;
    }
    return ((buf[1] << 8) | buf[0]) & ((1 << HEAD_MPR121_PADS) - 1);
}

// ---------------------------------------------------------------- wave

void HeadSensors::PollProximity(int64_t now) {
    const int proximity = ReadProximity();
    if (proximity < 0 || !waves_.Feed(now, proximity)) {
        return;
    }
    if (on_reaction_) on_reaction_("wave");
    HeadEvent event;
    event.type = "wave";
    event.t_ms = now;
    event.started_ms = waves_.started_ms();
    Queue(event);
}

bool HeadSensors::InitApds9960() {
    uint8_t id = 0;
    if (ReadRegs(apds_, kApdsId, &id, 1) != ESP_OK) return false;
    // 0xAB on genuine parts; some boards report 0xA8 or 0x9C.
    if (id != 0xAB && id != 0xA8 && id != 0x9C) {
        ESP_LOGW(TAG, "APDS-9960 ID reads 0x%02X", id);
        return false;
    }
    WriteReg(apds_, kApdsEnable, 0x00);
    WriteReg(apds_, kApdsPpulse, 0x87);   // 16 us pulses, 8 of them
    WriteReg(apds_, kApdsControl, 0x08);  // LED 100 mA, proximity gain 4x
    return WriteReg(apds_, kApdsEnable, 0x05) == ESP_OK;  // power on, proximity on
}

int HeadSensors::ReadProximity() {
    uint8_t value = 0;
    if (ReadRegs(apds_, kApdsPdata, &value, 1) != ESP_OK) {
        return -1;
    }
    return value;
}

// ---------------------------------------------------------------- nfc_tap

void HeadSensors::PollNfc(int64_t now) {
    std::string uid;
    if (!Pn532ReadUid(uid)) {
        return;
    }
    // The same tag still on the reader is not a new tap.
    if (!nfc_repeat_.Accept(now, uid)) {
        return;
    }
    if (on_reaction_) on_reaction_("nfc_tap");
    HeadEvent event;
    event.type = "nfc_tap";
    event.t_ms = now;
    event.started_ms = now;
    event.uid = uid;
    Queue(event);
}

bool HeadSensors::InitPn532() {
    uint8_t response[16];
    size_t len = sizeof(response);
    const uint8_t version[] = {kPnGetFirmwareVersion};
    if (!Pn532Command(version, sizeof(version), response, len, 200) || len < 4 ||
        response[0] != 0x32) {
        ESP_LOGW(TAG, "PN532 did not report its firmware version");
        return false;
    }
    ESP_LOGI(TAG, "PN532 firmware %u.%u", response[1], response[2]);

    // Normal mode, no virtual card, IRQ unused.
    const uint8_t sam[] = {kPnSamConfiguration, 0x01, 0x14, 0x01};
    len = sizeof(response);
    if (!Pn532Command(sam, sizeof(sam), response, len, 200)) return false;

    // MaxRetries: try passive activation once, so polling returns at once
    // when no tag is there instead of waiting for one.
    const uint8_t retries[] = {kPnRfConfiguration, 0x05, 0xFF, 0x01, 0x01};
    len = sizeof(response);
    return Pn532Command(retries, sizeof(retries), response, len, 200);
}

bool HeadSensors::Pn532WaitReady(int timeout_ms) {
    const int64_t deadline = NowMs() + timeout_ms;
    do {
        uint8_t status = 0;
        if (i2c_master_receive(pn532_, &status, 1, kPnI2cTimeoutMs) == ESP_OK && (status & 0x01)) {
            return true;
        }
        SleepMs(5);
    } while (NowMs() < deadline);
    return false;
}

// Sends one command frame and returns the data after the response code.
// Over I2C every read starts with a status byte, 0x01 when data is ready.
bool HeadSensors::Pn532Command(const uint8_t* cmd, size_t len, uint8_t* response,
                               size_t& response_len, int timeout_ms) {
    uint8_t frame[32];
    if (len + 8 > sizeof(frame)) return false;
    const uint8_t frame_len = static_cast<uint8_t>(len + 1);  // TFI + data
    size_t n = 0;
    frame[n++] = 0x00;
    frame[n++] = 0x00;
    frame[n++] = 0xFF;
    frame[n++] = frame_len;
    frame[n++] = static_cast<uint8_t>(~frame_len + 1);
    frame[n++] = kPnHostToPn;
    uint8_t sum = kPnHostToPn;
    for (size_t i = 0; i < len; ++i) {
        frame[n++] = cmd[i];
        sum += cmd[i];
    }
    frame[n++] = static_cast<uint8_t>(~sum + 1);
    frame[n++] = 0x00;
    // timeout_ms covers the whole command, ACK and response together, so a
    // poll stays inside its budget.
    const int64_t deadline = NowMs() + timeout_ms;
    auto remaining = [deadline]() {
        const int64_t left = deadline - NowMs();
        return static_cast<int>(left > 0 ? left : 0);
    };
    if (i2c_master_transmit(pn532_, frame, n, kPnI2cTimeoutMs) != ESP_OK) return false;

    // ACK: status, then 00 00 FF 00 FF 00.
    static const uint8_t kAck[] = {0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00};
    uint8_t ack[7];
    if (!Pn532WaitReady(remaining())) {
        Pn532Abort();
        nfc_timeouts_.fetch_add(1);
        return false;
    }
    if (i2c_master_receive(pn532_, ack, sizeof(ack), kPnI2cTimeoutMs) != ESP_OK ||
        std::memcmp(ack + 1, kAck, sizeof(kAck)) != 0) {
        return false;
    }

    // Response: status, 00 00 FF LEN LCS D5 CMD+1 DATA... DCS 00.
    uint8_t buf[40] = {};
    if (!Pn532WaitReady(remaining())) {
        // Abort the command, so its late answer is not read as the answer to
        // the next one.
        Pn532Abort();
        nfc_timeouts_.fetch_add(1);
        return false;
    }
    if (i2c_master_receive(pn532_, buf, sizeof(buf), kPnI2cTimeoutMs) != ESP_OK) {
        return false;
    }
    if (buf[1] != 0x00 || buf[2] != 0x00 || buf[3] != 0xFF) return false;
    const uint8_t rlen = buf[4];
    if (static_cast<uint8_t>(rlen + buf[5]) != 0 || rlen < 2 || 6u + rlen + 1 > sizeof(buf)) {
        return false;
    }
    if (buf[6] != kPnPnToHost || buf[7] != static_cast<uint8_t>(cmd[0] + 1)) return false;
    uint8_t check = 0;
    for (size_t i = 0; i < rlen; ++i) check += buf[6 + i];
    if (static_cast<uint8_t>(check + buf[6 + rlen]) != 0) return false;

    const size_t data_len = rlen - 2;
    if (data_len > response_len) return false;
    std::memcpy(response, buf + 8, data_len);
    response_len = data_len;
    return true;
}

// Per the PN532 user manual, an ACK frame from the host aborts the command
// in progress.
void HeadSensors::Pn532Abort() {
    static const uint8_t kAbort[] = {0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00};
    i2c_master_transmit(pn532_, kAbort, sizeof(kAbort), kPnI2cTimeoutMs);
}

bool HeadSensors::Pn532ReadUid(std::string& uid_hex) {
    // One ISO14443A target at 106 kbps.
    const uint8_t list[] = {kPnInListPassiveTarget, 0x01, 0x00};
    uint8_t response[24];
    size_t len = sizeof(response);
    if (!Pn532Command(list, sizeof(list), response, len, HEAD_NFC_READ_TIMEOUT_MS) || len < 6 ||
        response[0] == 0) {
        return false;
    }
    // NbTg, Tg, SENS_RES (2), SEL_RES, NFCID length, NFCID...
    const uint8_t uid_len = response[5];
    if (uid_len == 0 || 6u + uid_len > len) {
        return false;
    }
    uid_hex.clear();
    char byte[3];
    for (uint8_t i = 0; i < uid_len; ++i) {
        snprintf(byte, sizeof(byte), "%02X", response[6 + i]);
        uid_hex += byte;
    }
    return true;
}
