// Host stub for esp_timer: a clock the tests move by hand.
#pragma once
#include <cstdint>
inline int64_t& fake_now_us() {
    static int64_t now = 0;
    return now;
}
inline int64_t esp_timer_get_time() { return fake_now_us(); }
inline void fake_advance_ms(int64_t ms) { fake_now_us() += ms * 1000; }
