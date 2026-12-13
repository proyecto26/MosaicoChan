// Host stub for the FreeRTOS types the board code uses.
#pragma once
#include <cstdint>
typedef uint32_t TickType_t;
typedef void* TaskHandle_t;
typedef void* SemaphoreHandle_t;
typedef int BaseType_t;
#define configTICK_RATE_HZ 100
#define pdMS_TO_TICKS(x) ((TickType_t)(((TickType_t)(x) * (TickType_t)configTICK_RATE_HZ) / (TickType_t)1000U))
#define portMAX_DELAY 0xffffffffu
#define pdTRUE 1
#define pdFALSE 0
