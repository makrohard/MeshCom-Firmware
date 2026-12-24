// The task watchdog. Its place is taken by the core's hang guard (--hang_s): feeding the watchdog is a
// sign of life for it. A node that hangs is ended with exit 70, not restarted by itself (STUBS.md).
#pragma once
#include "freertos/FreeRTOS.h"
#include "esp_err.h"
#include "port.h"
static inline esp_err_t esp_task_wdt_add(TaskHandle_t) { return ESP_OK; }
static inline esp_err_t esp_task_wdt_reset(void) { port_alive(); return ESP_OK; }
static inline esp_err_t esp_task_wdt_status(TaskHandle_t) { return ESP_ERR_NOT_FOUND; }
