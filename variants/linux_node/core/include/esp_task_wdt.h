// The task watchdog. A PC node has none: a node that hangs is not restarted by itself (STUBS.md).
#pragma once
#include "freertos/FreeRTOS.h"
#include "esp_err.h"
static inline esp_err_t esp_task_wdt_init(uint32_t, bool) { return ESP_OK; }
static inline esp_err_t esp_task_wdt_deinit(void) { return ESP_OK; }
static inline esp_err_t esp_task_wdt_add(TaskHandle_t) { return ESP_OK; }
static inline esp_err_t esp_task_wdt_delete(TaskHandle_t) { return ESP_OK; }
static inline esp_err_t esp_task_wdt_reset(void) { return ESP_OK; }
static inline esp_err_t esp_task_wdt_status(TaskHandle_t) { return ESP_ERR_NOT_FOUND; }
