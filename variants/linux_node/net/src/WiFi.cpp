// The WiFi object and the esp_wifi calls, see WiFi.h.
#include "WiFi.h"
#include "ESPmDNS.h"
#include "net_node.h"

#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

WiFiClass WiFi;
MDNSResponder MDNS;

WiFiClass::WiFiClass()
{
    // The firmware sends on its sockets without MSG_NOSIGNAL (lwIP has no signals): a browser
    // that closes early must end that one transfer, not the node.
    signal(SIGPIPE, SIG_IGN);
}

void WiFiClass::fire(arduino_event_id_t id)
{
    arduino_event_info_t info;
    memset(&info, 0, sizeof(info));
    for (auto &cb : _callbacks)
        if (cb.second == ARDUINO_EVENT_MAX || cb.second == id)
            cb.first(id, info);
}

void WiFiClass::onEvent(WiFiEventFuncCb cb, arduino_event_id_t event)
{
    _callbacks.push_back(std::make_pair(cb, event));
}

bool WiFiClass::mode(wifi_mode_t m)
{
    if (m == _mode)
        return true;
    bool hadSta = (_mode == WIFI_MODE_STA || _mode == WIFI_MODE_APSTA);
    bool hasSta = (m == WIFI_MODE_STA || m == WIFI_MODE_APSTA);
    if (m == WIFI_MODE_NULL)
        disconnect();
    _mode = m;
    if (hasSta && !hadSta)
        fire(ARDUINO_EVENT_WIFI_STA_START);
    if (hadSta && !hasSta)
        fire(ARDUINO_EVENT_WIFI_STA_STOP);
    return true;
}

wl_status_t WiFiClass::begin(const char *ssid, const char *, int32_t, const uint8_t *, bool connect)
{
    if (_mode == WIFI_MODE_NULL)
        mode(WIFI_MODE_STA);
    _ssid = (ssid != NULL) ? ssid : "";
    if (connect)
        connectNow();
    return _status;
}

void WiFiClass::connectNow()
{
    if (_status == WL_CONNECTED || net_node_off())
        return;
    _status = WL_CONNECTED;
    fire(ARDUINO_EVENT_WIFI_STA_CONNECTED);
    fire(ARDUINO_EVENT_WIFI_STA_GOT_IP);
}

bool WiFiClass::disconnect(bool wifioff, bool)
{
    if (_status == WL_CONNECTED) {
        _status = WL_DISCONNECTED;
        fire(ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
    }
    if (wifioff)
        mode(WIFI_MODE_NULL);
    return true;
}

// The PC's first IPv4 address that is up and not loopback, with its mask; false = none.
static bool hostAddress(uint32_t want, uint32_t &addr, uint32_t &mask)
{
    struct ifaddrs *list = NULL;
    bool found = false;
    if (getifaddrs(&list) != 0)
        return false;
    for (struct ifaddrs *i = list; i != NULL && !found; i = i->ifa_next) {
        if (i->ifa_addr == NULL || i->ifa_addr->sa_family != AF_INET || !(i->ifa_flags & IFF_UP))
            continue;
        uint32_t a = ((struct sockaddr_in *)i->ifa_addr)->sin_addr.s_addr;
        if (want != 0 ? (a != want) : ((i->ifa_flags & IFF_LOOPBACK) != 0))
            continue;
        addr = a;
        mask = (i->ifa_netmask != NULL) ? ((struct sockaddr_in *)i->ifa_netmask)->sin_addr.s_addr : 0;
        found = true;
    }
    freeifaddrs(list);
    return found;
}

IPAddress WiFiClass::localIP()
{
    uint32_t addr = 0, mask = 0;
    if (net_node_addr() != 0)
        return IPAddress(net_node_addr());
    if (hostAddress(0, addr, mask))
        return IPAddress(addr);
    return IPAddress(127, 0, 0, 1);       // a PC without a network still serves its own browser
}

IPAddress WiFiClass::subnetMask()
{
    uint32_t addr = 0, mask = 0;
    if (hostAddress(net_node_addr(), addr, mask))
        return IPAddress(mask);
    return IPAddress(255, 0, 0, 0);       // loopback
}

IPAddress WiFiClass::gatewayIP()
{
    // /proc/net/route: Iface Destination Gateway ... (hex, as stored); destination 0 = default route.
    char line[256], iface[32];
    unsigned long dest, gw;
    uint32_t found = 0;
    FILE *f = fopen("/proc/net/route", "r");
    if (f == NULL)
        return IPAddress(0, 0, 0, 0);
    while (found == 0 && fgets(line, sizeof(line), f) != NULL)
        if (sscanf(line, "%31s %lx %lx", iface, &dest, &gw) == 3 && dest == 0)
            found = (uint32_t)gw;
    fclose(f);
    return IPAddress(found);
}

IPAddress WiFiClass::dnsIP(uint8_t dns_no)
{
    char line[256], addr[64];
    struct in_addr a;
    uint32_t found = 0;
    FILE *f = fopen("/etc/resolv.conf", "r");
    if (f == NULL)
        return IPAddress(0, 0, 0, 0);
    while (found == 0 && fgets(line, sizeof(line), f) != NULL)
        if (sscanf(line, "nameserver %63s", addr) == 1 && inet_pton(AF_INET, addr, &a) == 1 && dns_no-- == 0)
            found = a.s_addr;
    fclose(f);
    return IPAddress(found);
}

int WiFiGenericClass::hostByName(const char *hostname, IPAddress &result)
{
    result = IPAddress(net_node_lookup(hostname));
    return (uint32_t)result != 0;
}

esp_err_t esp_wifi_connect(void) { WiFi.connectNow(); return ESP_OK; }
esp_err_t esp_wifi_sta_get_ap_info(wifi_ap_record_t *) { return ESP_FAIL; }
esp_err_t esp_wifi_set_max_tx_power(int8_t) { return ESP_OK; }
esp_err_t esp_wifi_disable_pmf_config(wifi_interface_t) { return ESP_OK; }
esp_err_t esp_wifi_get_config(wifi_interface_t, wifi_config_t *conf) { memset(conf, 0, sizeof(*conf)); return ESP_OK; }
esp_err_t esp_wifi_set_config(wifi_interface_t, wifi_config_t *) { return ESP_OK; }
esp_err_t esp_wifi_set_ps(wifi_ps_type_t) { return ESP_OK; }
esp_err_t esp_wifi_get_ps(wifi_ps_type_t *type) { *type = WIFI_PS_NONE; return ESP_OK; }
bool esp_wifi_sta_prof_is_wpa3_internal(void) { return false; }
bool esp_wifi_sta_pmf_enabled(void) { return false; }
