// Host stub for ESP-IDF logging: drops every message.
#pragma once
#define ESP_LOGI(tag, ...) ((void)(tag))
#define ESP_LOGW(...) ((void)0)
#define ESP_LOGE(...) ((void)0)
#define ESP_LOGD(...) ((void)0)
