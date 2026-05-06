#define HALA_BUILDING
#include "hala_abi.h"

static int hala_test_plugin_init(void) {
    return 0;
}

static void hala_test_plugin_shutdown(void) {
}

static hala_abi_info_t g_test_plugin_bad_abi = {
    HALA_HANDLE_MAGIC,
    (((uint32_t)(HALA_ABI_VERSION_MAJOR + 1) << 24) |
     ((uint32_t)HALA_ABI_VERSION_MINOR << 16) |
     ((uint32_t)HALA_ABI_VERSION_PATCH)),
    sizeof(hala_abi_info_t),
    "phase1-test-plugin-bad-abi",
    HALA_COMPILER,
    sizeof(void*),
    HALA_ALIGNMENT,
};

static hala_plugin_desc_t g_test_plugin_bad_desc = {
    &g_test_plugin_bad_abi,
    "phase1.test.plugin.bad_abi",
    "0.3.0",
    hala_test_plugin_init,
    hala_test_plugin_shutdown,
};

HALA_EXPORT hala_plugin_desc_t* hala_plugin_entry(void) {
    return &g_test_plugin_bad_desc;
}
