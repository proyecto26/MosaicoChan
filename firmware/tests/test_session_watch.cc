// Host tests for SessionWatch: when the PC's session ends or its link drops,
// the reflexes take the head back (review on PR #24).
#include "test_main.h"
#include "config.h"
#include "session_watch.h"

TEST(nothing_happens_before_a_session) {
    SessionWatch watch(HEAD_REST_AFTER_SESSION_MS);
    CHECK(!watch.Ended(0, false));
    CHECK(!watch.Ended(60000, false));
}

TEST(a_dropped_link_ends_the_session_after_the_grace_period) {
    SessionWatch watch(HEAD_REST_AFTER_SESSION_MS);
    CHECK(!watch.Ended(0, true));
    CHECK(!watch.Ended(1000, false));  // link dropped at 1 s
    CHECK(!watch.Ended(1000 + HEAD_REST_AFTER_SESSION_MS - 1, false));
    CHECK(watch.Ended(1000 + HEAD_REST_AFTER_SESSION_MS, false));
    // Once only, until the next session.
    CHECK(!watch.Ended(1000 + 2 * HEAD_REST_AFTER_SESSION_MS, false));
}

TEST(a_short_dip_between_turns_does_not_count) {
    SessionWatch watch(HEAD_REST_AFTER_SESSION_MS);
    watch.Ended(0, true);
    watch.Ended(1000, false);
    CHECK(!watch.Ended(2000, true));  // back before the grace period ran out
    CHECK(!watch.Ended(2000 + HEAD_REST_AFTER_SESSION_MS - 1, false));
    CHECK(watch.Ended(2000 + 2 * HEAD_REST_AFTER_SESSION_MS, false));
}

TEST(the_next_session_arms_it_again) {
    SessionWatch watch(HEAD_REST_AFTER_SESSION_MS);
    watch.Ended(0, true);
    watch.Ended(100, false);
    CHECK(watch.Ended(100 + HEAD_REST_AFTER_SESSION_MS, false));
    watch.Ended(20000, true);
    watch.Ended(21000, false);
    CHECK(watch.Ended(21000 + HEAD_REST_AFTER_SESSION_MS, false));
}

TEST(clock_wrap_is_handled) {
    SessionWatch watch(HEAD_REST_AFTER_SESSION_MS);
    const uint32_t near_wrap = 0xFFFFFFFFu - 1000;
    watch.Ended(near_wrap, true);
    watch.Ended(near_wrap + 1, false);
    CHECK(!watch.Ended(near_wrap + 1 + HEAD_REST_AFTER_SESSION_MS - 1, false));
    CHECK(watch.Ended(near_wrap + 1 + HEAD_REST_AFTER_SESSION_MS, false));
}

int main() { return RunAllTests(); }
