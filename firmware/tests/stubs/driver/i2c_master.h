// Host stub for the ESP-IDF I2C master driver. Each device handle encodes its
// 7-bit address, and a test can install handlers to play a chip.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>

typedef int esp_err_t;
#ifndef ESP_OK
#define ESP_OK 0
#endif
#ifndef ESP_FAIL
#define ESP_FAIL -1
#endif

typedef struct i2c_bus_stub* i2c_master_bus_handle_t;
typedef struct i2c_dev_stub* i2c_master_dev_handle_t;
enum i2c_addr_bit_len_t { I2C_ADDR_BIT_LEN_7 };
struct i2c_device_config_t {
    i2c_addr_bit_len_t dev_addr_length;
    uint16_t device_address;
    uint32_t scl_speed_hz;
};

struct FakeI2c {
    // Returning ESP_OK means the device answered.
    std::function<esp_err_t(uint16_t addr)> probe = [](uint16_t) { return ESP_OK; };
    std::function<esp_err_t(uint16_t addr, const uint8_t*, size_t)> transmit =
        [](uint16_t, const uint8_t*, size_t) { return ESP_OK; };
    std::function<esp_err_t(uint16_t addr, uint8_t*, size_t)> receive =
        [](uint16_t, uint8_t*, size_t) { return ESP_OK; };
    std::function<esp_err_t(uint16_t addr, const uint8_t*, size_t, uint8_t*, size_t)>
        transmit_receive = [](uint16_t, const uint8_t*, size_t, uint8_t*, size_t) {
            return ESP_OK;
        };
};
inline FakeI2c& fake_i2c() {
    static FakeI2c f;
    return f;
}

inline uint16_t stub_addr(i2c_master_dev_handle_t d) {
    return static_cast<uint16_t>(reinterpret_cast<uintptr_t>(d));
}
inline esp_err_t i2c_master_probe(i2c_master_bus_handle_t, uint16_t addr, int) {
    return fake_i2c().probe(addr);
}
inline esp_err_t i2c_master_bus_add_device(i2c_master_bus_handle_t, const i2c_device_config_t* c,
                                           i2c_master_dev_handle_t* d) {
    *d = reinterpret_cast<i2c_master_dev_handle_t>(static_cast<uintptr_t>(c->device_address));
    return ESP_OK;
}
inline esp_err_t i2c_master_bus_rm_device(i2c_master_dev_handle_t) { return ESP_OK; }
inline esp_err_t i2c_master_transmit(i2c_master_dev_handle_t d, const uint8_t* b, size_t n, int) {
    return fake_i2c().transmit(stub_addr(d), b, n);
}
inline esp_err_t i2c_master_receive(i2c_master_dev_handle_t d, uint8_t* b, size_t n, int) {
    return fake_i2c().receive(stub_addr(d), b, n);
}
inline esp_err_t i2c_master_transmit_receive(i2c_master_dev_handle_t d, const uint8_t* w,
                                             size_t wn, uint8_t* r, size_t rn, int) {
    return fake_i2c().transmit_receive(stub_addr(d), w, wn, r, rn);
}
