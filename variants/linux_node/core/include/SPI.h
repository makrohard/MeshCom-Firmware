// SPI on a PC: no bus in this build. Transfers return zeros. (A radio on Linux SPI comes with port/radio.)
#pragma once
#include <stddef.h>
#include <stdint.h>

#define SPI_MODE0 0
#define SPI_MODE1 1
#define SPI_MODE2 2
#define SPI_MODE3 3
#define SPI_LSBFIRST 0
#define SPI_MSBFIRST 1
#define VSPI 3
#define HSPI 2
#define FSPI 1
#define SPI_HAS_TRANSACTION

class SPISettings {
  public:
    SPISettings(uint32_t = 1000000, uint8_t = 1, uint8_t = SPI_MODE0) {}
};

class SPIClass {
  public:
    explicit SPIClass(uint8_t = VSPI) {}
    void begin(int8_t = -1, int8_t = -1, int8_t = -1, int8_t = -1) {}
    void end() {}
    void setFrequency(uint32_t) {}
    void setDataMode(uint8_t) {}
    void setBitOrder(uint8_t) {}
    void setHwCs(bool) {}
    void beginTransaction(SPISettings) {}
    void endTransaction() {}
    uint8_t transfer(uint8_t) { return 0; }
    uint16_t transfer16(uint16_t) { return 0; }
    uint32_t transfer32(uint32_t) { return 0; }
    void transfer(void *, uint32_t) {}
    void transferBytes(const uint8_t *, uint8_t *, uint32_t) {}
    void write(uint8_t) {}
    void write16(uint16_t) {}
    void write32(uint32_t) {}
    void writeBytes(const uint8_t *, uint32_t) {}
    void writePixels(const void *, uint32_t) {}
};

extern SPIClass SPI;
