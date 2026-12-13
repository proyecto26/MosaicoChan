// Host tests for the pat, wave and NFC repeat detectors.
#include "test_main.h"
#include "config.h"
#include "head_gestures.h"

TEST(short_touch_is_a_pat_on_release) {
    PatDetector pats(HEAD_PAT_MAX_MS, HEAD_PAT_MERGE_MS);
    CHECK(!pats.Feed(0, true));
    CHECK(pats.Feed(200, false));
}

TEST(resting_hand_is_not_a_pat) {
    PatDetector pats(HEAD_PAT_MAX_MS, HEAD_PAT_MERGE_MS);
    pats.Feed(0, true);
    CHECK(!pats.Feed(HEAD_PAT_MAX_MS + 100, false));
    int64_t t = 0, started = 0;
    CHECK_EQ(pats.TakeReady(10000, t, started), 0);
}

TEST(double_pat_within_500_ms_is_one_event) {
    PatDetector pats(HEAD_PAT_MAX_MS, HEAD_PAT_MERGE_MS);
    pats.Feed(0, true);
    pats.Feed(100, false);
    pats.Feed(300, true);
    pats.Feed(400, false);
    int64_t t = 0, started = 0;
    CHECK_EQ(pats.TakeReady(800, t, started), 0);  // still inside the merge window
    CHECK_EQ(pats.TakeReady(1000, t, started), 2);
    CHECK_EQ(t, 400);
    CHECK_EQ(started, 0);  // the first touch of the first pat
    CHECK_EQ(pats.TakeReady(2000, t, started), 0);
}

TEST(wave_inside_the_window) {
    WaveDetector waves(HEAD_WAVE_ON, HEAD_WAVE_OFF, HEAD_WAVE_MIN_MS, HEAD_WAVE_MAX_MS);
    CHECK(!waves.Feed(0, HEAD_WAVE_ON));
    CHECK(waves.Feed(200, HEAD_WAVE_OFF));
}

TEST(a_wave_starts_when_the_hand_arrives) {
    WaveDetector waves(HEAD_WAVE_ON, HEAD_WAVE_OFF, HEAD_WAVE_MIN_MS, HEAD_WAVE_MAX_MS);
    waves.Feed(500, HEAD_WAVE_ON);
    CHECK(waves.Feed(700, HEAD_WAVE_OFF));
    CHECK_EQ(waves.started_ms(), 500);
}

TEST(product_held_in_front_is_not_a_wave) {
    WaveDetector waves(HEAD_WAVE_ON, HEAD_WAVE_OFF, HEAD_WAVE_MIN_MS, HEAD_WAVE_MAX_MS);
    waves.Feed(0, 200);
    CHECK(!waves.Feed(HEAD_WAVE_MAX_MS + 1, 0));
}

TEST(flicker_is_not_a_wave) {
    WaveDetector waves(HEAD_WAVE_ON, HEAD_WAVE_OFF, HEAD_WAVE_MIN_MS, HEAD_WAVE_MAX_MS);
    waves.Feed(0, 200);
    CHECK(!waves.Feed(HEAD_WAVE_MIN_MS - 1, 0));
}

TEST(same_tag_left_on_the_reader_is_one_tap) {
    NfcDebounce repeat(HEAD_NFC_REPEAT_MS);
    CHECK(repeat.Accept(0, "04A1"));
    CHECK(!repeat.Accept(HEAD_NFC_POLL_MS, "04A1"));
    CHECK(!repeat.Accept(HEAD_NFC_POLL_MS * 30, "04A1"));  // still there, keeps refreshing
    CHECK(repeat.Accept(HEAD_NFC_POLL_MS * 30 + HEAD_NFC_REPEAT_MS, "04A1"));
    CHECK(repeat.Accept(HEAD_NFC_POLL_MS * 31 + HEAD_NFC_REPEAT_MS, "04B2"));
}

int main() { return RunAllTests(); }
