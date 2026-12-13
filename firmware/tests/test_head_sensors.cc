// Host tests for HeadSensors against a fake I2C bus: the NFC poll keeps to its
// time budget even when the PN532 stops answering, and aborts the command it
// gave up on. Building this file also checks the latency static_asserts in
// head_sensors.cc against config.h.
#define HEAD_SENSORS_TESTING 1

#include "test_main.h"
#include "head_sensors.h"
#include "../boards/mosaicochan/head_sensors.cc"

#include <cstring>
#include <vector>

struct HeadSensorsTest {
    static void UsePn532(HeadSensors& s) {
        s.pn532_ = reinterpret_cast<i2c_master_dev_handle_t>(uintptr_t{HEAD_PN532_ADDR});
        s.log_mutex_ = xSemaphoreCreateMutex();
    }
    static void PollNfc(HeadSensors& s, int64_t now) { s.PollNfc(now); }
};

namespace {
const uint8_t kAbortFrame[] = {0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00};

struct Pn532Script {
    bool ack_ready = true;
    bool response_ready = false;
    int status_reads = 0;
    int frames_sent = 0;
    bool abort_sent = false;
};

void Install(Pn532Script& script) {
    fake_now_us() = 0;
    fake_i2c().transmit = [&script](uint16_t addr, const uint8_t* b, size_t n) {
        if (addr == HEAD_PN532_ADDR) {
            ++script.frames_sent;
            if (n == sizeof(kAbortFrame) && std::memcmp(b, kAbortFrame, n) == 0) {
                script.abort_sent = true;
            }
        }
        return ESP_OK;
    };
    fake_i2c().receive = [&script](uint16_t addr, uint8_t* b, size_t n) {
        if (addr != HEAD_PN532_ADDR) return ESP_OK;
        std::memset(b, 0, n);
        if (n == 1) {
            ++script.status_reads;
            // Ready for the ACK, then (maybe) never for the response.
            const bool ready = script.status_reads == 1 ? script.ack_ready
                                                        : script.response_ready;
            b[0] = ready ? 0x01 : 0x00;
            return ESP_OK;
        }
        if (n == 7) {
            const uint8_t ack[] = {0x01, 0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00};
            std::memcpy(b, ack, sizeof(ack));
        }
        return ESP_OK;
    };
}
}  // namespace

TEST(nfc_poll_gives_up_inside_its_budget_when_no_response_comes) {
    Pn532Script script;
    Install(script);
    HeadSensors sensors;
    HeadSensorsTest::UsePn532(sensors);
    const int64_t start = NowMs();
    HeadSensorsTest::PollNfc(sensors, start);
    const int64_t took = NowMs() - start;
    // One FreeRTOS tick (10 ms at 100 Hz) of slack past the deadline.
    CHECK(took <= HEAD_NFC_READ_TIMEOUT_MS + 10);
    CHECK(HEAD_NFC_POLL_MS + took <= 100 + 10);
    CHECK(script.abort_sent);
    CHECK_EQ(sensors.timing().nfc_timeouts, 1u);
}

TEST(nfc_poll_aborts_when_the_ack_never_comes) {
    Pn532Script script;
    script.ack_ready = false;
    Install(script);
    HeadSensors sensors;
    HeadSensorsTest::UsePn532(sensors);
    const int64_t start = NowMs();
    HeadSensorsTest::PollNfc(sensors, start);
    CHECK(NowMs() - start <= HEAD_NFC_READ_TIMEOUT_MS + 10);
    CHECK(script.abort_sent);
}

TEST(nfc_wait_sleeps_instead_of_spinning_on_the_bus) {
    Pn532Script script;
    Install(script);
    HeadSensors sensors;
    HeadSensorsTest::UsePn532(sensors);
    HeadSensorsTest::PollNfc(sensors, NowMs());
    // A 40 ms budget polled every tick is a handful of status reads, not
    // thousands: the touch task gets the bus in between.
    CHECK(script.status_reads <= 1 + HEAD_NFC_READ_TIMEOUT_MS / 10 + 1);
}

TEST(no_tag_queues_nothing) {
    Pn532Script script;
    Install(script);
    HeadSensors sensors;
    HeadSensorsTest::UsePn532(sensors);
    HeadSensorsTest::PollNfc(sensors, NowMs());
    CHECK(sensors.EventsAfter(0, 0).events.empty());
}

// Review on PR #25: on board v1.0 NFC stays off until it is measured beside
// touch and audio. With allow_nfc false the PN532 is never addressed.
TEST(nfc_off_never_touches_the_pn532) {
    fake_now_us() = 0;
    std::vector<uint16_t> probed;
    fake_i2c().probe = [&probed](uint16_t addr) {
        probed.push_back(addr);
        return addr == HEAD_PN532_ADDR ? ESP_OK : ESP_FAIL;
    };
    fake_i2c().transmit = [](uint16_t addr, const uint8_t*, size_t) {
        CHECK(addr != HEAD_PN532_ADDR);
        return ESP_OK;
    };
    HeadSensors sensors;
    int dummy = 0;
    auto* bus = reinterpret_cast<i2c_master_bus_handle_t>(&dummy);
    CHECK(!sensors.Begin(bus, false, false, nullptr, nullptr));  // nothing else answered
    CHECK(!sensors.has_nfc());
    CHECK(!sensors.nfc_enabled());
    for (uint16_t addr : probed) {
        CHECK(addr != HEAD_PN532_ADDR);
    }
    CHECK(sensors.Summary().find("off on this board") != std::string::npos);
}

int main() { return RunAllTests(); }
