#define HALA_BUILDING
#include "hala_abi.h"

static int hala_test_plugin_init(void) {
    return 0;
}

static void hala_test_plugin_shutdown(void) {
}

static hala_abi_info_t g_test_plugin_abi = {
    HALA_HANDLE_MAGIC,
    HALA_ABI_VERSION_PACKED,
    sizeof(hala_abi_info_t),
    "phase1-test-plugin",
    HALA_COMPILER,
    sizeof(void*),
    HALA_ALIGNMENT,
};

static hala_plugin_desc_t g_test_plugin_desc = {
    &g_test_plugin_abi,
    "phase1.test.plugin",
    "0.3.0",
    hala_test_plugin_init,
    hala_test_plugin_shutdown,
};

HALA_EXPORT hala_plugin_desc_t* hala_plugin_entry(void) {
    return &g_test_plugin_desc;
}
