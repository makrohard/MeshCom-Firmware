// I2C on a PC: there is no bus. Every address answers "nobody there", so MeshCom's sensor and display
// probes find nothing and the firmware runs without them.
#pragma once
#include <stdint.h>
#include "Stream.h"

#define I2C_BUFFER_LENGTH 128

class TwoWire : public Stream {
  public:
    explicit TwoWire(uint8_t = 0) {}
    bool setPins(int, int) { return true; }
    bool begin(int = -1, int = -1, uint32_t = 0) { return true; }
    bool end() { return true; }
    bool setClock(uint32_t) { return true; }
    uint32_t getClock() { return 100000; }
    void setTimeOut(uint16_t) {}
    void beginTransmission(int) {}
    uint8_t endTransmission(bool = true) { return 2; }  // 2 = address not acknowledged
    size_t requestFrom(int, size_t, bool = true) { return 0; }
    size_t write(uint8_t) override { return 1; }
    size_t write(const uint8_t *, size_t n) override { return n; }
    size_t write(int n) { return write((uint8_t)n); }
    size_t write(unsigned int n) { return write((uint8_t)n); }
    size_t write(long n) { return write((uint8_t)n); }
    size_t write(unsigned long n) { return write((uint8_t)n); }
    using Print::write;
    int available() override { return 0; }
    int read() override { return -1; }
    int peek() override { return -1; }
    void flush() override {}
};

extern TwoWire Wire;
extern TwoWire Wire1;
