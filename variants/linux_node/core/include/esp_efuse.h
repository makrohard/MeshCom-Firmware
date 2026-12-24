#pragma once
#include <stdint.h>
// The chip package number from the ESP32's fuses, for the firmware's boot line. A PC has none: 0.
#ifdef __cplusplus
extern "C" {
#endif
static inline uint32_t esp_efuse_get_pkg_ver(void) { return 0; }
#ifdef __cplusplus
}
#endif
