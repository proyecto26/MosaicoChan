// SPDX-License-Identifier: MIT
//
// Register sequences follow the public datasheets: NXP MPR121 (with the
// start-up order Adafruit_MPR121 uses), Broadcom APDS-9960 (proximity engine
// only) and the NXP PN532 user manual (I2C framing, SAMConfiguration,
// RFConfiguration and InListPassiveTarget).
#include "head_sensors.h"

#include "config.h"

#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/task.h>

#include <cstdio>
#include <cstring>

#define TAG "HeadSensors"

namespace {

constexpr int kI2cTimeoutMs = 50;

int64_t NowMs() { return esp_timer_get_time() / 1000; }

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

bool HeadSensors::Begin(i2c_master_bus_handle_t bus, bool allow_mpr121_0x5a,
                        ReactionCallback on_reaction, EventCallback on_event) {
    on_reaction_ = std::move(on_reaction);
    on_event_ = std::move(on_event);
    queue_mutex_ = xSemaphoreCreateMutex();
    if (bus == nullptr || queue_mutex_ == nullptr) {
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
    pn532_ = AddDevice(bus, HEAD_PN532_ADDR);
    if (pn532_ == nullptr) {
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

    xTaskCreate([](void* self) { static_cast<HeadSensors*>(self)->Run(); }, "head_sensors",
                4096, this, 4, nullptr);
    return true;
}

std::string HeadSensors::Summary() const {
    char buf[128];
    snprintf(buf, sizeof(buf), "touch MPR121 %s, proximity APDS-9960 %s, NFC PN532 %s",
             mpr121_ ? (mpr121_addr_ == HEAD_MPR121_ADDR_A ? "at 0x5A" : "at 0x5B") : "missing",
             apds_ ? "at 0x39" : "missing", pn532_ ? "at 0x24" : "missing");
    return buf;
}

std::vector<HeadEvent> HeadSensors::EventsAfter(uint32_t after_seq) {
    std::vector<HeadEvent> out;
    xSemaphoreTake(queue_mutex_, portMAX_DELAY);
    for (const auto& event : queue_) {
        if (event.seq > after_seq) {
            out.push_back(event);
        }
    }
    xSemaphoreGive(queue_mutex_);
    return out;
}

void HeadSensors::Queue(HeadEvent event) {
    xSemaphoreTake(queue_mutex_, portMAX_DELAY);
    event.seq = next_seq_++;
    queue_.push_back(event);
    while (queue_.size() > kMaxQueued) {
        queue_.pop_front();
    }
    xSemaphoreGive(queue_mutex_);
    ESP_LOGI(TAG, "event %lu: %s", (unsigned long)event.seq, event.type.c_str());
    if (on_event_) {
        on_event_(event);
    }
}

void HeadSensors::Run() {
    while (true) {
        const int64_t now = NowMs();
        if (mpr121_ != nullptr) PollTouch(now);
        if (apds_ != nullptr) PollProximity(now);
        if (pn532_ != nullptr) PollNfc(now);
        vTaskDelay(pdMS_TO_TICKS(kTickMs));
    }
}

// ---------------------------------------------------------------- pat

void HeadSensors::PollTouch(int64_t now) {
    const int mask = ReadTouchMask();
    if (mask >= 0) {
        const bool touching = mask != 0;
        if (touching && !touching_) {
            touch_start_ms_ = now;
        } else if (!touching && touching_ && now - touch_start_ms_ <= HEAD_PAT_MAX_MS) {
            // React on release, so a hand resting on the head is not a pat.
            ++pending_pats_;
            last_pat_ms_ = now;
            if (on_reaction_) on_reaction_("pat");
        }
        touching_ = touching;
    }

    if (pending_pats_ > 0 && !touching_ && now - last_pat_ms_ > HEAD_PAT_MERGE_MS) {
        HeadEvent event;
        event.type = "pat";
        event.t_ms = last_pat_ms_;
        event.count = pending_pats_;
        pending_pats_ = 0;
        Queue(event);
    }
}

bool HeadSensors::InitMpr121() {
    if (WriteReg(mpr121_, kMprSoftReset, 0x63) != ESP_OK) return false;
    vTaskDelay(pdMS_TO_TICKS(2));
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
    if (proximity < 0) {
        return;
    }
    if (!near_ && proximity >= HEAD_WAVE_ON) {
        near_ = true;
        near_start_ms_ = now;
    } else if (near_ && proximity <= HEAD_WAVE_OFF) {
        near_ = false;
        const int64_t held = now - near_start_ms_;
        // A hand that passes by is a wave. A hand or product held in front of
        // the sensor for longer is not.
        if (held >= HEAD_WAVE_MIN_MS && held <= HEAD_WAVE_MAX_MS) {
            if (on_reaction_) on_reaction_("wave");
            HeadEvent event;
            event.type = "wave";
            event.t_ms = now;
            Queue(event);
        }
    }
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
    if (now < next_nfc_poll_ms_) {
        return;
    }
    next_nfc_poll_ms_ = now + HEAD_NFC_POLL_MS;

    std::string uid;
    if (!Pn532ReadUid(uid)) {
        return;
    }
    if (uid == last_uid_ && now - last_uid_ms_ < HEAD_NFC_REPEAT_MS) {
        last_uid_ms_ = now;  // still on the reader
        return;
    }
    last_uid_ = uid;
    last_uid_ms_ = now;
    if (on_reaction_) on_reaction_("nfc_tap");
    HeadEvent event;
    event.type = "nfc_tap";
    event.t_ms = now;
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
        if (i2c_master_receive(pn532_, &status, 1, kI2cTimeoutMs) == ESP_OK && (status & 0x01)) {
            return true;
        }
        vTaskDelay(pdMS_TO_TICKS(5));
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
    if (i2c_master_transmit(pn532_, frame, n, kI2cTimeoutMs) != ESP_OK) return false;

    // ACK: status, then 00 00 FF 00 FF 00.
    static const uint8_t kAck[] = {0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00};
    uint8_t ack[7];
    if (!Pn532WaitReady(timeout_ms) ||
        i2c_master_receive(pn532_, ack, sizeof(ack), kI2cTimeoutMs) != ESP_OK ||
        std::memcmp(ack + 1, kAck, sizeof(kAck)) != 0) {
        return false;
    }

    // Response: status, 00 00 FF LEN LCS D5 CMD+1 DATA... DCS 00.
    uint8_t buf[40] = {};
    if (!Pn532WaitReady(timeout_ms) ||
        i2c_master_receive(pn532_, buf, sizeof(buf), kI2cTimeoutMs) != ESP_OK) {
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

bool HeadSensors::Pn532ReadUid(std::string& uid_hex) {
    // One ISO14443A target at 106 kbps.
    const uint8_t list[] = {kPnInListPassiveTarget, 0x01, 0x00};
    uint8_t response[24];
    size_t len = sizeof(response);
    if (!Pn532Command(list, sizeof(list), response, len, 100) || len < 6 || response[0] == 0) {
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
