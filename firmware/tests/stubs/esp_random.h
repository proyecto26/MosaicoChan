// Host stub for esp_random: a value the tests can set.
#pragma once
#include <cstdint>
inline uint32_t& fake_random_value() {
    static uint32_t v = 0x1234abcd;
    return v;
}
inline uint32_t esp_random() { return fake_random_value(); }
