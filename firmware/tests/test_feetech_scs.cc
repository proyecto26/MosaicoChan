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

TEST(status_needs_both_answers) {
    FeetechScs bus;
    bus.begin(UART_NUM_1, 1000000, 47, 46);
    FeetechScs::Status status{};
    // Torque on, 7 in register 41, goal 600 and a move time of 30 ms, then position 512.
    const std::vector<uint8_t> both = {0xff, 0xff, 1, 8, 0, 1, 7, 2, 0x58, 0, 30, 0x76,
                                       0xff, 0xff, 1, 4, 0, 2, 0, 0xf8};
    uart_rx = both;
    CHECK_EQ(bus.ReadStatus(1, status), 0);
    CHECK_EQ(status.torque, 1);
    CHECK_EQ(status.reg_41, 7);
    CHECK_EQ(status.goal, 600);
    CHECK_EQ(status.time_ms, 30);
    CHECK_EQ(status.position, 512);
    uart_rx = {both.begin(), both.begin() + 12};
    CHECK_EQ(bus.ReadStatus(1, status), -1);
    uart_rx = both;
    uart_rx[8] ^= 1;
    CHECK_EQ(bus.ReadStatus(1, status), -1);
    uart_rx.clear();
}

// The order that switches the torque on and the goals of a move must not write the
// move time, because that is how the neck sees that a servo has started again.
TEST(no_order_but_the_first_writes_the_move_time) {
    FeetechScs bus;
    bus.begin(UART_NUM_1, 1000000, 47, 46);
    const std::vector<uint8_t> answer = {0xff, 0xff, 1, 2, 0, 0xfc};
    // Goal 600, 30 ms and no speed limit.
    uart_rx = answer;
    uart_tx.clear();
    CHECK_EQ(bus.WritePos(1, 600, 30, 0), 0);
    CHECK((uart_tx ==
           std::vector<uint8_t>{0xff, 0xff, 1, 9, 3, 42, 2, 0x58, 0, 30, 0, 0, 0x50}));
    // Torque on, register 41 as it was, and goal 600.
    uart_rx = answer;
    uart_tx.clear();
    CHECK_EQ(bus.HoldAt(1, 600, 7), 0);
    CHECK((uart_tx == std::vector<uint8_t>{0xff, 0xff, 1, 7, 3, 40, 1, 7, 2, 0x58, 0x6a}));
    // Goal 600.
    uart_rx = answer;
    uart_tx.clear();
    CHECK_EQ(bus.WriteGoal(1, 600), 0);
    CHECK((uart_tx == std::vector<uint8_t>{0xff, 0xff, 1, 5, 3, 42, 2, 0x58, 0x72}));
    uart_rx.clear();
    CHECK_EQ(bus.HoldAt(1, 600, 7), -1);
}

// With a wait of one tick, FreeRTOS may give up at once.
TEST(every_wait_is_at_least_two_ticks) {
    FeetechScs bus;
    bus.begin(UART_NUM_1, 1000000, 47, 46, true);
    uart_shortest_wait = portMAX_DELAY;
    uart_rx = {0xff, 0xff, 1, 4, 2, 56, 2, 0xbe, 0xff, 0xff, 1, 4, 0, 2, 0, 0xf8};
    CHECK_EQ(bus.ReadPos(1), 512);
    CHECK_EQ(uart_shortest_wait, 2u);
    uart_shortest_wait = portMAX_DELAY;
    uart_rx = {0xff, 0xff, 1, 4, 3, 40, 0, 0xcf, 0xff, 0xff, 1, 2, 0, 0xfc};
    CHECK_EQ(bus.EnableTorque(1, 0), 0);
    CHECK_EQ(uart_shortest_wait, 2u);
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
