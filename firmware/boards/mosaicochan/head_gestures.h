// Turning raw sensor readings into pat, wave and nfc_tap. Plain C++ with the
// time passed in, so host tests can drive the timing; HeadSensors feeds them
// from its tasks.
#pragma once

#include <cstdint>
#include <string>

// A pat is a touch shorter than max_ms, reacted to on release. Pats closer
// than merge_ms become one event with a count.
class PatDetector {
public:
    PatDetector(int64_t max_ms, int64_t merge_ms) : max_ms_(max_ms), merge_ms_(merge_ms) {}

    // One touch reading. Returns true when a pat just ended, which is the
    // moment to react.
    bool Feed(int64_t now, bool touching) {
        bool pat = false;
        if (touching && !touching_) {
            start_ms_ = now;
        } else if (!touching && touching_ && now - start_ms_ <= max_ms_) {
            if (pending_ == 0) {
                first_start_ms_ = start_ms_;
            }
            ++pending_;
            last_ms_ = now;
            pat = true;
        }
        touching_ = touching;
        return pat;
    }

    // Once no pat has followed for merge_ms, the merged event is ready:
    // returns the count, sets t_ms to the last release and started_ms to the
    // first touch of the first pat, or returns 0.
    int TakeReady(int64_t now, int64_t& t_ms, int64_t& started_ms) {
        if (pending_ == 0 || touching_ || now - last_ms_ <= merge_ms_) {
            return 0;
        }
        const int count = pending_;
        pending_ = 0;
        t_ms = last_ms_;
        started_ms = first_start_ms_;
        return count;
    }

private:
    int64_t max_ms_;
    int64_t merge_ms_;
    bool touching_ = false;
    int64_t start_ms_ = 0;
    int pending_ = 0;
    int64_t first_start_ms_ = 0;
    int64_t last_ms_ = 0;
};

// A wave is the proximity reading rising to on_level and falling back to
// off_level within [min_ms, max_ms]. A hand or a product held in front of the
// sensor for longer is not a wave.
class WaveDetector {
public:
    WaveDetector(int on_level, int off_level, int64_t min_ms, int64_t max_ms)
        : on_(on_level), off_(off_level), min_ms_(min_ms), max_ms_(max_ms) {}

    // When the last wave began (the hand arriving).
    int64_t started_ms() const { return start_ms_; }

    // One proximity reading. Returns true when a wave just ended.
    bool Feed(int64_t now, int proximity) {
        if (!near_ && proximity >= on_) {
            near_ = true;
            start_ms_ = now;
        } else if (near_ && proximity <= off_) {
            near_ = false;
            const int64_t held = now - start_ms_;
            return held >= min_ms_ && held <= max_ms_;
        }
        return false;
    }

private:
    int on_;
    int off_;
    int64_t min_ms_;
    int64_t max_ms_;
    bool near_ = false;
    int64_t start_ms_ = 0;
};

// The same tag seen again within repeat_ms (it is still on the reader) is
// not a new tap.
class NfcDebounce {
public:
    explicit NfcDebounce(int64_t repeat_ms) : repeat_ms_(repeat_ms) {}

    bool Accept(int64_t now, const std::string& uid) {
        const bool repeat = uid == last_uid_ && now - last_ms_ < repeat_ms_;
        last_uid_ = uid;
        last_ms_ = now;
        return !repeat;
    }

private:
    int64_t repeat_ms_;
    std::string last_uid_;
    int64_t last_ms_ = 0;
};
