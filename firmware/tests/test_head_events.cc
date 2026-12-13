// Host tests for HeadEventLog: the cursor the PC keeps across reconnects and
// robot reboots (review on PR #25).
#include "test_main.h"
#include "head_events.h"

namespace {
HeadEvent Pat() {
    HeadEvent e;
    e.type = "pat";
    return e;
}
}  // namespace

TEST(first_read_returns_everything_and_says_reset) {
    HeadEventLog log(7);
    log.Add(Pat());
    log.Add(Pat());
    auto page = log.After(0, 0);
    CHECK(page.reset);
    CHECK_EQ(page.boot_id, 7u);
    CHECK_EQ(page.missed, 0u);
    CHECK_EQ(page.events.size(), 2u);
    CHECK_EQ(page.events[0].seq, 1u);
}

TEST(a_cursor_returns_only_newer_events) {
    HeadEventLog log(7);
    for (int i = 0; i < 5; ++i) log.Add(Pat());
    auto page = log.After(7, 3);
    CHECK(!page.reset);
    CHECK_EQ(page.missed, 0u);
    CHECK_EQ(page.events.size(), 2u);
    CHECK_EQ(page.events[0].seq, 4u);
    CHECK_EQ(page.last_seq, 5u);
}

TEST(reading_again_with_the_new_cursor_gives_no_duplicates) {
    HeadEventLog log(7);
    for (int i = 0; i < 3; ++i) log.Add(Pat());
    auto first = log.After(7, 0);
    auto again = log.After(first.boot_id, first.last_seq);
    CHECK(again.events.empty());
    log.Add(Pat());
    auto next = log.After(first.boot_id, first.last_seq);
    CHECK_EQ(next.events.size(), 1u);
    CHECK_EQ(next.events[0].seq, 4u);
}

TEST(reconnect_after_a_reboot_resets_the_cursor) {
    // The PC had read up to seq 50 of boot 7. The robot restarts as boot 9
    // and records three events (seq 1..3).
    HeadEventLog log(9);
    for (int i = 0; i < 3; ++i) log.Add(Pat());
    auto page = log.After(7, 50);
    CHECK(page.reset);
    CHECK_EQ(page.boot_id, 9u);
    CHECK_EQ(page.missed, 0u);
    CHECK_EQ(page.events.size(), 3u);
    CHECK_EQ(page.events[0].seq, 1u);
}

TEST(a_cursor_ahead_of_the_log_is_a_reset_even_with_the_same_id) {
    HeadEventLog log(9);
    log.Add(Pat());
    auto page = log.After(9, 50);
    CHECK(page.reset);
    CHECK_EQ(page.events.size(), 1u);
}

TEST(more_than_32_offline_events_report_how_many_were_lost) {
    HeadEventLog log(7);
    for (int i = 0; i < 3; ++i) log.Add(Pat());
    // The PC read up to seq 3, then went away for 40 more events.
    for (int i = 0; i < 40; ++i) log.Add(Pat());
    auto page = log.After(7, 3);
    CHECK(!page.reset);
    CHECK_EQ(page.events.size(), HeadEventLog::kCapacity);
    CHECK_EQ(page.oldest_seq, 12u);
    CHECK_EQ(page.last_seq, 43u);
    // seq 4..11 were dropped before the PC asked.
    CHECK_EQ(page.missed, 8u);
}

TEST(a_reboot_with_more_than_32_events_reports_reset_and_missed) {
    HeadEventLog log(9);
    for (int i = 0; i < 40; ++i) log.Add(Pat());
    auto page = log.After(7, 12);
    CHECK(page.reset);
    CHECK_EQ(page.missed, 8u);
    CHECK_EQ(page.events.front().seq, 9u);
}

TEST(an_empty_log_reports_no_events_and_nothing_missed) {
    HeadEventLog log(7);
    auto page = log.After(7, 0);
    CHECK(!page.reset);
    CHECK_EQ(page.missed, 0u);
    CHECK_EQ(page.oldest_seq, 0u);
    CHECK_EQ(page.last_seq, 0u);
}

TEST(boot_id_is_never_zero) {
    HeadEventLog log(0);
    CHECK(log.boot_id() != 0u);
    // So a first read with boot_id 0 is always a reset.
    CHECK(log.After(0, 0).reset);
}

int main() { return RunAllTests(); }
