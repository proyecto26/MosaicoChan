// Host stub: only the names config.h and the drivers refer to.
#pragma once
#include "freertos/FreeRTOS.h"
#include <cstddef>
#include <cstring>
#include <vector>
typedef int uart_port_t; typedef int esp_err_t;
#define ESP_OK 0
#define UART_NUM_1 1
enum { UART_DATA_8_BITS, UART_PARITY_DISABLE, UART_STOP_BITS_1, UART_HW_FLOWCTRL_DISABLE, UART_SCLK_DEFAULT, UART_PIN_NO_CHANGE=-1 };
struct uart_config_t { int baud_rate, data_bits, parity, stop_bits, flow_ctrl, source_clk; };
inline esp_err_t uart_param_config(uart_port_t, const uart_config_t*){return 0;}
inline esp_err_t uart_set_pin(uart_port_t,int,int,int,int){return 0;}
inline bool uart_is_driver_installed(uart_port_t){return false;}
inline esp_err_t uart_driver_install(uart_port_t,int,int,int,void*,int){return 0;}
inline esp_err_t uart_flush_input(uart_port_t){return 0;}
// What the driver has sent.
inline std::vector<uint8_t> uart_tx;
inline int uart_write_bytes(uart_port_t,const char* bytes,size_t n){uart_tx.insert(uart_tx.end(),bytes,bytes+n);return (int)n;}
// The shortest time that the driver has waited for anything.
inline TickType_t uart_shortest_wait = portMAX_DELAY;
inline void uart_note_wait(TickType_t ticks){if(ticks<uart_shortest_wait)uart_shortest_wait=ticks;}
inline esp_err_t uart_wait_tx_done(uart_port_t,TickType_t ticks){uart_note_wait(ticks);return 0;}
// Supply complete wire replies to the real driver, including the status byte.
inline std::vector<uint8_t> uart_rx;
inline int uart_read_bytes(uart_port_t, void* out, uint32_t n, TickType_t ticks) {
    uart_note_wait(ticks);
    if (uart_rx.size() < n) return 0;
    std::memcpy(out, uart_rx.data(), n);
    uart_rx.erase(uart_rx.begin(), uart_rx.begin() + n);
    return static_cast<int>(n);
}
#define ESP_ERROR_CHECK(x) (void)(x)
