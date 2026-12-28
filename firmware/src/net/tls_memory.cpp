#include "tls_memory.h"

#include <esp_heap_caps.h>
#include <mbedtls/platform.h>

namespace {
void* tls_calloc(size_t n, size_t size) { return heap_caps_calloc(n, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }
void tls_free(void* p) { heap_caps_free(p); }  // also frees what came from malloc
}  // namespace

void tls_memory_in_psram() { mbedtls_platform_set_calloc_free(tls_calloc, tls_free); }
