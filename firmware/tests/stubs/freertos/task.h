// Host stub: vTaskDelay moves the fake clock instead of sleeping.
#pragma once
#include "FreeRTOS.h"
#include "esp_timer.h"
inline void vTaskDelay(TickType_t ticks) { fake_advance_ms(static_cast<int64_t>(ticks) * 1000 / configTICK_RATE_HZ); }
inline BaseType_t xTaskCreate(void (*)(void*), const char*, uint32_t, void*, int, TaskHandle_t*) { return pdTRUE; }
