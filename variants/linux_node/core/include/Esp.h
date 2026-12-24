// The ESP object. Memory numbers are fixed, generous values: a PC does not run out the way a board does.
#pragma once
#include <stdint.h>

class EspClass {
  public:
    void restart();
    uint32_t getHeapSize();
    uint32_t getFreeHeap();
    uint32_t getMinFreeHeap();
    uint32_t getMaxAllocHeap();
    uint32_t getPsramSize() { return 0; }
    uint32_t getFreePsram() { return 0; }
    uint8_t getChipRevision() { return 0; }
    const char *getChipModel() { return "Linux"; }
    uint32_t getCpuFreqMHz() { return 240; }
    uint32_t getFlashChipSize() { return 4 * 1024 * 1024; }
    uint32_t getFreeSketchSpace() { return 0; }
    uint64_t getEfuseMac();
};

extern EspClass ESP;
