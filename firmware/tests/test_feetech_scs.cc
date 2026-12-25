// Feed valid checksums with both clear and nonzero ERR bytes to the driver.
#include "feetech_scs.h"
#include "test_main.h"

TEST(write_requires_a_successful_status) {
    FeetechScs bus;
    bus.begin(UART_NUM_1, 1000000, 47, 46);
    uart_rx = {0xff, 0xff, 1, 2, 0, 0xfc};
    CHECK_EQ(bus.EnableTorque(1, 1), 0);
    uart_rx = {0xff, 0xff, 1, 2, 4, 0xf8};
    CHECK_EQ(bus.EnableTorque(1, 1), -1);
    uart_rx = {0xff, 0xff, 1, 2, 4, 0xf8};
    CHECK_EQ(bus.WritePos(1, 512, 0, 0), -1);
}

TEST(read_rejects_position_with_error_status) {
    FeetechScs bus;
    bus.begin(UART_NUM_1, 1000000, 47, 46);
    uart_rx = {0xff, 0xff, 1, 4, 0, 2, 0, 0xf8};
    CHECK_EQ(bus.ReadPos(1), 512);
    uart_rx = {0xff, 0xff, 1, 4, 1, 2, 0, 0xf7};
    CHECK_EQ(bus.ReadPos(1), -1);
    uart_rx = {0xff, 0xff, 1, 4, 0, 2, 0, 0xf7};
    CHECK_EQ(bus.ReadPos(1), -1);
}

TEST(echo_must_match_before_processing_status) {
    FeetechScs bus;
    bus.begin(UART_NUM_1, 1000000, 47, 46, true);
    CHECK_EQ(bus.ReadPos(1), -1);  // no echo or reply on a bare board
    const std::vector<uint8_t> frame = {0xff, 0xff, 1, 4, 2, 56, 2, 0xbe,
                                        0xff, 0xff, 1, 4, 0, 2, 0, 0xf8};
    uart_rx = frame;
    CHECK_EQ(bus.ReadPos(1), 512);
    uart_rx = frame;
    uart_rx[5] ^= 1;
    CHECK_EQ(bus.ReadPos(1), -1);
    uart_rx.clear();
}

int main() { return RunAllTests(); }
