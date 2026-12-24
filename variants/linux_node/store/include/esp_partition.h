// esp_partition.h: a PC node has no flash partitions. The firmware asks for its "safeboot" partition before
// an update from its own page; the answer here is always "there is none", so it refuses the update itself.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <esp_err.h>

typedef enum { ESP_PARTITION_TYPE_APP = 0x00, ESP_PARTITION_TYPE_DATA = 0x01 } esp_partition_type_t;
typedef enum { ESP_PARTITION_SUBTYPE_APP_FACTORY = 0x00 } esp_partition_subtype_t;
typedef struct {
    esp_partition_type_t type;
    esp_partition_subtype_t subtype;
    uint32_t address;
    uint32_t size;
    char label[17];
} esp_partition_t;

static inline const esp_partition_t *esp_partition_find_first(esp_partition_type_t, esp_partition_subtype_t, const char *) {
    return NULL;
}
