# The net part: licences
- arduino-esp32 2.0.17 (the framework MeshCom builds its board firmware with): WiFiClient, WiFiServer, WiFiUdp (libraries/WiFi/src) and cbuf, Client.h, Server.h, Udp.h (cores/esp32). LGPL-2.1-or-later. Used unchanged, taken from the installed framework at build time (build.py, point 1), no copy in this tree.
- Own code for the rest: WiFi state, the per-node address and port settings, the lwIP and ESP-IDF names. It uses the C library's sockets, `getaddrinfo` and `getifaddrs` (Linux/POSIX). The names follow arduino-esp32 2.x (LGPL-2.1) and ESP-IDF (Apache-2.0) because MeshCom calls them by these names; no code was copied from either.
- Looked at and not taken: Portduino (LGPL-2.1, last pushed 10-14; rejected by the maintainer's word of 12-21), avahi for mDNS (LGPL-2.1, a daemon and D-Bus dependency for a name the PC already has).
- MeshCom's own PC tests (`native_*` environments) carry no stand-ins for Arduino or WiFi classes, so there was none to reuse here.
