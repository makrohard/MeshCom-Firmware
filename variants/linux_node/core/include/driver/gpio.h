// ESP-IDF pin calls: no pins on a PC, every call succeeds and does nothing.
#pragma once
#include <stdint.h>
#include "esp_err.h"
typedef int gpio_num_t;
typedef enum { GPIO_INTR_DISABLE, GPIO_INTR_POSEDGE, GPIO_INTR_NEGEDGE, GPIO_INTR_ANYEDGE, GPIO_INTR_LOW_LEVEL, GPIO_INTR_HIGH_LEVEL } gpio_int_type_t;
#define GPIO_NUM_NC (-1)
static inline esp_err_t gpio_hold_en(gpio_num_t) { return ESP_OK; }
static inline esp_err_t gpio_hold_dis(gpio_num_t) { return ESP_OK; }
static inline void gpio_deep_sleep_hold_en(void) {}
static inline void gpio_deep_sleep_hold_dis(void) {}
static inline esp_err_t gpio_wakeup_enable(gpio_num_t, gpio_int_type_t) { return ESP_OK; }
static inline esp_err_t gpio_wakeup_disable(gpio_num_t) { return ESP_OK; }
static inline esp_err_t gpio_set_intr_type(gpio_num_t, gpio_int_type_t) { return ESP_OK; }
static inline esp_err_t gpio_intr_enable(gpio_num_t) { return ESP_OK; }
static inline esp_err_t gpio_intr_disable(gpio_num_t) { return ESP_OK; }
static inline int gpio_get_level(gpio_num_t) { return 0; }
static inline esp_err_t gpio_set_level(gpio_num_t, uint32_t) { return ESP_OK; }
static inline esp_err_t rtc_gpio_pullup_en(gpio_num_t) { return ESP_OK; }
static inline esp_err_t rtc_gpio_pullup_dis(gpio_num_t) { return ESP_OK; }
static inline esp_err_t rtc_gpio_pulldown_en(gpio_num_t) { return ESP_OK; }
static inline esp_err_t rtc_gpio_pulldown_dis(gpio_num_t) { return ESP_OK; }
static inline bool rtc_gpio_is_valid_gpio(gpio_num_t) { return false; }
