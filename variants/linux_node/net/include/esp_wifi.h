// The part of ESP-IDF's esp_wifi.h that MeshCom names. There is no WiFi radio to drive on a PC:
// the operating system owns the network, so the settings calls succeed and change nothing.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <esp_err.h>

typedef enum { WIFI_MODE_NULL = 0, WIFI_MODE_STA, WIFI_MODE_AP, WIFI_MODE_APSTA, WIFI_MODE_MAX } wifi_mode_t;
typedef enum { WIFI_IF_STA = 0, WIFI_IF_AP } wifi_interface_t;
typedef enum { WIFI_PS_NONE = 0, WIFI_PS_MIN_MODEM, WIFI_PS_MAX_MODEM } wifi_ps_type_t;
typedef enum { WIFI_AUTH_OPEN = 0, WIFI_AUTH_WEP, WIFI_AUTH_WPA_PSK, WIFI_AUTH_WPA2_PSK, WIFI_AUTH_WPA_WPA2_PSK,
               WIFI_AUTH_WPA2_ENTERPRISE, WIFI_AUTH_WPA3_PSK, WIFI_AUTH_WPA2_WPA3_PSK, WIFI_AUTH_MAX } wifi_auth_mode_t;
typedef enum { WIFI_FAST_SCAN = 0, WIFI_ALL_CHANNEL_SCAN } wifi_scan_method_t;
typedef enum { WIFI_CONNECT_AP_BY_SIGNAL = 0, WIFI_CONNECT_AP_BY_SECURITY } wifi_sort_method_t;
typedef enum { WPA3_SAE_PWE_UNSPECIFIED = 0, WPA3_SAE_PWE_HUNT_AND_PECK, WPA3_SAE_PWE_HASH_TO_ELEMENT,
               WPA3_SAE_PWE_BOTH } wifi_sae_pwe_method_t;

typedef struct {
    uint8_t bssid[6];
    uint8_t ssid[33];
    uint8_t primary;
    int8_t rssi;
    wifi_auth_mode_t authmode;
    uint32_t phy_11b : 1, phy_11g : 1, phy_11n : 1, phy_lr : 1;
} wifi_ap_record_t;

typedef struct {
    uint8_t ssid[32];
    uint8_t password[64];
    wifi_sae_pwe_method_t sae_pwe_h2e;
} wifi_sta_config_t;
typedef union { wifi_sta_config_t sta; } wifi_config_t;

#ifdef __cplusplus
extern "C" {
#endif
esp_err_t esp_wifi_connect(void);                              // brings the node "online", see WiFi.h
esp_err_t esp_wifi_sta_get_ap_info(wifi_ap_record_t *ap_info); // always ESP_FAIL: no access point
esp_err_t esp_wifi_set_max_tx_power(int8_t power);
esp_err_t esp_wifi_disable_pmf_config(wifi_interface_t ifx);
esp_err_t esp_wifi_get_config(wifi_interface_t ifx, wifi_config_t *conf);
esp_err_t esp_wifi_set_config(wifi_interface_t ifx, wifi_config_t *conf);
esp_err_t esp_wifi_set_ps(wifi_ps_type_t type);
esp_err_t esp_wifi_get_ps(wifi_ps_type_t *type);
bool esp_wifi_sta_prof_is_wpa3_internal(void);
bool esp_wifi_sta_pmf_enabled(void);
#ifdef __cplusplus
}
#endif
