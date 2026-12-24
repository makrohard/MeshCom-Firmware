// Test stand-in: a Wi-Fi that is never connected. The link can only come up through port_radio's own
// externalRadioNetworkReady(), so a lost override makes test_radio fail.
#pragma once
enum { WL_CONNECTED = 3, WL_DISCONNECTED = 6 };
struct WiFiStandIn { int status() { return WL_DISCONNECTED; } };
inline WiFiStandIn WiFi;
