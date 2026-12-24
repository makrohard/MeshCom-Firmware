// Test stand-in for the firmware header of the same name: the radio setting the glue reads.
#pragma once
#include <cstdint>
float getFreq();
int8_t getPower();
float getBW();
int getSF();
int getCR();
// esp32_flash.h (real one sits next to the glue; test builds switch it off by its include guard)
struct s_meshcom_settings { int node_preamplebits; };
extern s_meshcom_settings meshcom_settings;
