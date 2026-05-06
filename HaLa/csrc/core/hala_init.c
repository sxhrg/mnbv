/**
 * hala_init.c - Library initialization and version
 *
 * Integrates: SIMD detection, memory tracking, unified runtime.
 */
#define HALA_BUILDING
#include "hala_memory.h"
#include "hala_simd.h"
#include "hala_runtime.h"

#define HALA_VERSION "0.3.0-dev"

static int g_initialized = 0;

HALA_EXPORT void hala_init(void) {
    if (g_initialized) return;
    hala_simd_init();
    hala_mem_reset_stats();
    hala_runtime_init();
    g_initialized = 1;
}

HALA_EXPORT void hala_shutdown(void) {
    if (!g_initialized) return;
    hala_runtime_shutdown();
    g_initialized = 0;
}

HALA_EXPORT const char* hala_version(void) {
    return HALA_VERSION;
}
