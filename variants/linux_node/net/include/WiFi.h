// The WiFi object of arduino-esp32 2.x for a node that runs as a Linux program.
//
// On a PC the operating system owns the network, so there is nothing to join: the node is
// "connected" as soon as the firmware asks for it (begin() or esp_wifi_connect(), station or
// access-point mode alike) and reports the node's own address (net_node.h) or the PC's address.
// SSID, password, scan and transmit power are accepted and change nothing (STUBS.md).
// net_off=1 (net_node.h) keeps the node offline: for runs that must not depend on the PC's network.
#pragma once
#include <Arduino.h>
#include <WiFiClient.h>
#include <WiFiServer.h>
#include <WiFiUdp.h>
#include <esp_wifi.h>
#include <functional>
#include <vector>
#include <sys/socket.h>
#include <unistd.h>   // on the board WiFi.h brings the socket calls (close) with it; MeshCom relies on that

typedef enum {
    WL_NO_SHIELD = 255, WL_IDLE_STATUS = 0, WL_NO_SSID_AVAIL = 1, WL_SCAN_COMPLETED = 2, WL_CONNECTED = 3,
    WL_CONNECT_FAILED = 4, WL_CONNECTION_LOST = 5, WL_DISCONNECTED = 6
} wl_status_t;

#define WIFI_OFF    WIFI_MODE_NULL
#define WIFI_STA    WIFI_MODE_STA
#define WIFI_AP     WIFI_MODE_AP
#define WIFI_AP_STA WIFI_MODE_APSTA

#define WIFI_SCAN_RUNNING (-1)
#define WIFI_SCAN_FAILED  (-2)

typedef enum {
    WIFI_POWER_19_5dBm = 78, WIFI_POWER_19dBm = 76, WIFI_POWER_18_5dBm = 74, WIFI_POWER_17dBm = 68,
    WIFI_POWER_15dBm = 60, WIFI_POWER_13dBm = 52, WIFI_POWER_11dBm = 44, WIFI_POWER_8_5dBm = 34,
    WIFI_POWER_7dBm = 28, WIFI_POWER_5dBm = 20, WIFI_POWER_2dBm = 8, WIFI_POWER_MINUS_1dBm = -4
} wifi_power_t;

typedef enum {
    ARDUINO_EVENT_WIFI_READY = 0, ARDUINO_EVENT_WIFI_SCAN_DONE, ARDUINO_EVENT_WIFI_STA_START,
    ARDUINO_EVENT_WIFI_STA_STOP, ARDUINO_EVENT_WIFI_STA_CONNECTED, ARDUINO_EVENT_WIFI_STA_DISCONNECTED,
    ARDUINO_EVENT_WIFI_STA_AUTHMODE_CHANGE, ARDUINO_EVENT_WIFI_STA_GOT_IP, ARDUINO_EVENT_WIFI_STA_LOST_IP,
    ARDUINO_EVENT_WIFI_AP_START, ARDUINO_EVENT_WIFI_AP_STOP, ARDUINO_EVENT_WIFI_AP_STACONNECTED,
    ARDUINO_EVENT_WIFI_AP_STADISCONNECTED, ARDUINO_EVENT_MAX
} arduino_event_id_t;

typedef union {
    struct { uint8_t ssid[32]; uint8_t ssid_len; uint8_t bssid[6]; uint8_t reason; } wifi_sta_disconnected;
    struct { wifi_auth_mode_t old_mode; wifi_auth_mode_t new_mode; } wifi_sta_authmode_change;
    struct { uint8_t mac[6]; uint8_t aid; } wifi_ap_staconnected;
} arduino_event_info_t;

typedef arduino_event_id_t WiFiEvent_t;
typedef arduino_event_info_t WiFiEventInfo_t;
typedef std::function<void(arduino_event_id_t, arduino_event_info_t)> WiFiEventFuncCb;

// The framework's WiFiClient asks the class, not the object, for a name.
class WiFiGenericClass {
public:
    static int hostByName(const char *hostname, IPAddress &result);   // 1 = found; waits for the resolver
};

class WiFiClass : public WiFiGenericClass {
public:
    WiFiClass();

    // Online state. Events reach the callbacks inside the call that causes them (no second thread).
    bool mode(wifi_mode_t m);
    wifi_mode_t getMode() { return _mode; }
    wl_status_t begin(const char *ssid = NULL, const char *passphrase = NULL, int32_t channel = 0,
                      const uint8_t *bssid = NULL, bool connect = true);
    bool disconnect(bool wifioff = false, bool eraseap = false);
    wl_status_t status() { return _status; }
    bool isConnected() { return _status == WL_CONNECTED; }
    void onEvent(WiFiEventFuncCb cb, arduino_event_id_t event = ARDUINO_EVENT_MAX);
    void connectNow();                    // what esp_wifi_connect() does

    // Addresses: the node's own address or the PC's first one; gateway and DNS as the PC has them.
    IPAddress localIP();
    IPAddress subnetMask();
    IPAddress gatewayIP();
    IPAddress dnsIP(uint8_t dns_no = 0);

    // Access-point mode is the same online state: the "access point" is the PC's network.
    bool softAP(const char *, const char * = NULL, int = 1, int = 0, int = 4) { connectNow(); return true; }
    bool softAPConfig(IPAddress, IPAddress, IPAddress) { return true; }
    IPAddress softAPIP() { return localIP(); }

    // Accepted, change nothing.
    bool config(IPAddress, IPAddress, IPAddress, IPAddress = IPAddress(0, 0, 0, 0)) { return true; }
    void persistent(bool) {}
    bool setAutoReconnect(bool) { return true; }
    void setScanMethod(wifi_scan_method_t) {}
    void setSortMethod(wifi_sort_method_t) {}
    bool setHostname(const char *) { return true; }
    bool setTxPower(wifi_power_t) { return true; }
    wifi_power_t getTxPower() { return WIFI_POWER_8_5dBm; }

    // No radio: the scan finds nothing, the link has no signal values.
    int16_t scanNetworks(bool = false, bool = false, bool = false, uint32_t = 300, uint8_t = 0) { return 0; }
    int16_t scanComplete() { return 0; }
    void scanDelete() {}
    String SSID() { return _ssid; }
    String SSID(uint8_t) { return String(); }
    String psk() { return String(); }
    int8_t RSSI() { return 0; }
    int32_t RSSI(uint8_t) { return 0; }
    int32_t channel() { return 0; }
    int32_t channel(uint8_t) { return 0; }
    uint8_t *BSSID() { return _bssid; }
    uint8_t *BSSID(uint8_t) { return _bssid; }
    String BSSIDstr() { return String("00:00:00:00:00:00"); }

private:
    void fire(arduino_event_id_t id);
    wifi_mode_t _mode = WIFI_MODE_NULL;
    wl_status_t _status = WL_DISCONNECTED;
    String _ssid;
    uint8_t _bssid[6] = {0, 0, 0, 0, 0, 0};
    std::vector<std::pair<WiFiEventFuncCb, arduino_event_id_t>> _callbacks;
};

extern WiFiClass WiFi;
