// esp_ota_ops.h: a PC node is updated like any PC program, not from its own page. No boot partition can be
// set and no image description exists; the firmware handles both answers.
#pragma once
#include <esp_partition.h>

typedef struct {
    char version[32];
    char project_name[32];
    char time[16];
    char date[16];
    char idf_ver[32];
    uint8_t app_elf_sha256[32];
} esp_app_desc_t;

static inline esp_err_t esp_ota_set_boot_partition(const esp_partition_t *) { return ESP_FAIL; }
static inline const esp_app_desc_t *esp_ota_get_app_description(void) { return NULL; }
