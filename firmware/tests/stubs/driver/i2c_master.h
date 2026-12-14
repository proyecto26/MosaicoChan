// Host stub: only the names config.h and the drivers refer to.
#pragma once
#include <cstdint>
#include <cstddef>
typedef int esp_err_t;
#ifndef ESP_OK
#define ESP_OK 0
#endif
typedef struct bus* i2c_master_bus_handle_t; typedef struct dev* i2c_master_dev_handle_t;
enum i2c_addr_bit_len_t { I2C_ADDR_BIT_LEN_7 };
struct i2c_device_config_t { i2c_addr_bit_len_t dev_addr_length; uint16_t device_address; uint32_t scl_speed_hz; };
inline esp_err_t i2c_master_probe(i2c_master_bus_handle_t, uint16_t, int){return 0;}
inline esp_err_t i2c_master_bus_add_device(i2c_master_bus_handle_t, const i2c_device_config_t*, i2c_master_dev_handle_t* d){*d=(i2c_master_dev_handle_t)1;return 0;}
inline esp_err_t i2c_master_bus_rm_device(i2c_master_dev_handle_t){return 0;}
inline esp_err_t i2c_master_transmit(i2c_master_dev_handle_t, const uint8_t*, size_t, int){return 0;}
inline esp_err_t i2c_master_receive(i2c_master_dev_handle_t, uint8_t*, size_t, int){return 0;}
inline esp_err_t i2c_master_transmit_receive(i2c_master_dev_handle_t, const uint8_t*, size_t, uint8_t*, size_t, int){return 0;}
