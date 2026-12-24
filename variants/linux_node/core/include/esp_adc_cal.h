// ADC calibration: a PC has no ADC. Raw readings are 0 (analogRead), so is every voltage.
#pragma once
#include <stdint.h>
#include "esp_err.h"
typedef enum { ADC_UNIT_1 = 1, ADC_UNIT_2 = 2 } adc_unit_t;
typedef enum { ADC_ATTEN_DB_0, ADC_ATTEN_DB_2_5, ADC_ATTEN_DB_6, ADC_ATTEN_DB_11, ADC_ATTEN_DB_12 = ADC_ATTEN_DB_11 } adc_atten_t;
typedef enum { ADC_WIDTH_BIT_9, ADC_WIDTH_BIT_10, ADC_WIDTH_BIT_11, ADC_WIDTH_BIT_12 } adc_bits_width_t;
typedef enum { ADC_CHANNEL_0, ADC_CHANNEL_1, ADC_CHANNEL_2, ADC_CHANNEL_3, ADC_CHANNEL_4, ADC_CHANNEL_5, ADC_CHANNEL_6, ADC_CHANNEL_7, ADC_CHANNEL_8, ADC_CHANNEL_9 } adc_channel_t;
typedef int adc1_channel_t;
typedef int adc2_channel_t;
static inline esp_err_t adc1_config_width(adc_bits_width_t) { return ESP_OK; }
static inline esp_err_t adc1_config_channel_atten(adc1_channel_t, adc_atten_t) { return ESP_OK; }
static inline int adc1_get_raw(adc1_channel_t) { return 0; }
static inline esp_err_t adc2_config_channel_atten(adc2_channel_t, adc_atten_t) { return ESP_OK; }
static inline esp_err_t adc2_get_raw(adc2_channel_t, adc_bits_width_t, int *raw_out) { *raw_out = 0; return ESP_OK; }
typedef enum { ESP_ADC_CAL_VAL_EFUSE_VREF, ESP_ADC_CAL_VAL_EFUSE_TP, ESP_ADC_CAL_VAL_DEFAULT_VREF } esp_adc_cal_value_t;
typedef struct { adc_unit_t adc_num; adc_atten_t atten; adc_bits_width_t bit_width; uint32_t vref; } esp_adc_cal_characteristics_t;
static inline esp_err_t esp_adc_cal_check_efuse(esp_adc_cal_value_t) { return ESP_ERR_NOT_SUPPORTED; }
static inline esp_adc_cal_value_t esp_adc_cal_characterize(adc_unit_t, adc_atten_t, adc_bits_width_t, uint32_t, esp_adc_cal_characteristics_t *) { return ESP_ADC_CAL_VAL_DEFAULT_VREF; }
static inline uint32_t esp_adc_cal_raw_to_voltage(uint32_t, const esp_adc_cal_characteristics_t *) { return 0; }
