// The ESP32 log macros. CORE_DEBUG_LEVEL is 0 in MeshCom's builds, so they print nothing there either.
#pragma once
#define log_v(...) do {} while (0)
#define log_d(...) do {} while (0)
#define log_i(...) do {} while (0)
#define log_w(...) do {} while (0)
#define log_e(...) do {} while (0)
#define log_n(...) do {} while (0)
#define ESP_LOGV(tag, ...) do { (void)(tag); } while (0)
#define ESP_LOGD(tag, ...) do { (void)(tag); } while (0)
#define ESP_LOGI(tag, ...) do { (void)(tag); } while (0)
#define ESP_LOGW(tag, ...) do { (void)(tag); } while (0)
#define ESP_LOGE(tag, ...) do { (void)(tag); } while (0)
