// ESPmDNS names MeshCom calls. Not announced on Linux (STUBS.md): begin() says yes so the web
// server starts, nothing is sent.
#pragma once
#include <Arduino.h>

class MDNSResponder {
public:
    bool begin(const char *) { return true; }
    void end() {}
    bool addService(const char *, const char *, uint16_t) { return true; }
    bool addServiceTxt(const char *, const char *, const char *, const char *) { return true; }
};
extern MDNSResponder MDNS;
