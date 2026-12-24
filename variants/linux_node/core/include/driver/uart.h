#pragma once
// UART driver calls of the ESP-IDF: none on a PC.
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
typedef int uart_port_t;
#define UART_NUM_0 0
#define UART_NUM_1 1
#define UART_NUM_2 2
static inline esp_err_t uart_wait_tx_done(uart_port_t, TickType_t) { return ESP_OK; }
static inline esp_err_t uart_set_wakeup_threshold(uart_port_t, int) { return ESP_OK; }
