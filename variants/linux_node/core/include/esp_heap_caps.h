// ESP-IDF heap calls on malloc. Free-memory numbers are fixed (esp.cpp); there is no PSRAM.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define MALLOC_CAP_EXEC (1 << 0)
#define MALLOC_CAP_32BIT (1 << 1)
#define MALLOC_CAP_8BIT (1 << 2)
#define MALLOC_CAP_DMA (1 << 3)
#define MALLOC_CAP_SPIRAM (1 << 10)
#define MALLOC_CAP_INTERNAL (1 << 11)
#define MALLOC_CAP_DEFAULT (1 << 12)

typedef struct {
    size_t total_free_bytes, total_allocated_bytes, largest_free_block, minimum_free_bytes;
    size_t allocated_blocks, free_blocks, total_blocks;
} multi_heap_info_t;
typedef void (*esp_alloc_failed_hook_t)(size_t size, uint32_t caps, const char *function_name);

#ifdef __cplusplus
extern "C" {
#endif
static inline void *heap_caps_malloc(size_t size, uint32_t) { return malloc(size); }
static inline void *heap_caps_calloc(size_t n, size_t size, uint32_t) { return calloc(n, size); }
static inline void *heap_caps_realloc(void *p, size_t size, uint32_t) { return realloc(p, size); }
static inline void heap_caps_free(void *p) { free(p); }
static inline void *ps_malloc(size_t size) { return malloc(size); }
static inline void *ps_calloc(size_t n, size_t size) { return calloc(n, size); }
size_t heap_caps_get_free_size(uint32_t caps);
size_t heap_caps_get_minimum_free_size(uint32_t caps);
size_t heap_caps_get_largest_free_block(uint32_t caps);
size_t heap_caps_get_total_size(uint32_t caps);
size_t heap_caps_get_allocated_size(void *p);
void heap_caps_get_info(multi_heap_info_t *info, uint32_t caps);
static inline int heap_caps_register_failed_alloc_callback(esp_alloc_failed_hook_t) { return 0; }
#ifdef __cplusplus
}
#endif
