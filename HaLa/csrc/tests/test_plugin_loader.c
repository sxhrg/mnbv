#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "hala.h"

#include <stdio.h>
#include <string.h>

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) static void test_##name(void)
#define RUN(name) do { \
    printf("  %-50s", #name); \
    test_##name(); \
    printf(" PASS\n"); \
    tests_passed++; \
} while(0)

#define ASSERT_EQ(a, b) do { \
    if ((a) != (b)) { \
        printf(" FAIL (line %d: %lld != %lld)\n", __LINE__, \
               (long long)(a), (long long)(b)); \
        tests_failed++; return; \
    } \
} while(0)

#define ASSERT_TRUE(x) do { \
    if (!(x)) { \
        printf(" FAIL (line %d)\n", __LINE__); \
        tests_failed++; return; \
    } \
} while(0)

#ifndef HALA_TEST_PLUGIN_FIXTURE_PATH
#error "HALA_TEST_PLUGIN_FIXTURE_PATH must be defined"
#endif

#ifndef HALA_TEST_PLUGIN_BAD_ABI_FIXTURE_PATH
#error "HALA_TEST_PLUGIN_BAD_ABI_FIXTURE_PATH must be defined"
#endif

TEST(plugin_loader_accepts_good_fixture) {
    hala_handle_t plugin = hala_plugin_load(HALA_TEST_PLUGIN_FIXTURE_PATH);
    ASSERT_TRUE(!hala_handle_is_null(&plugin));
    ASSERT_EQ(hala_handle_validate(&plugin, HALA_HANDLE_PLUGIN), HALA_OK);
    ASSERT_TRUE(strcmp(hala_handle_type_name((hala_handle_type_t)plugin.type_tag), "plugin") == 0);
    hala_plugin_unload(&plugin);
    ASSERT_TRUE(hala_handle_is_null(&plugin));
}

TEST(plugin_loader_rejects_bad_abi_fixture) {
    hala_handle_t plugin = hala_plugin_load(HALA_TEST_PLUGIN_BAD_ABI_FIXTURE_PATH);
    ASSERT_TRUE(hala_handle_is_null(&plugin));
}

TEST(abi_subsystem_init_shutdown_remains_idempotent_around_plugin_loads) {
    hala_handle_t plugin;

    hala_abi_shutdown();
    hala_abi_init();
    hala_abi_init();

    plugin = hala_plugin_load(HALA_TEST_PLUGIN_FIXTURE_PATH);
    ASSERT_TRUE(!hala_handle_is_null(&plugin));
    hala_plugin_unload(&plugin);
    ASSERT_TRUE(hala_handle_is_null(&plugin));

    hala_abi_shutdown();
    hala_abi_init();
}

int main(void) {
    hala_runtime_init();

    printf("=== HaLa Plugin Loader Tests ===\n");

    RUN(plugin_loader_accepts_good_fixture);
    RUN(plugin_loader_rejects_bad_abi_fixture);
    RUN(abi_subsystem_init_shutdown_remains_idempotent_around_plugin_loads);

    printf("\n=== Results: %d passed, %d failed ===\n",
           tests_passed, tests_failed);

    hala_runtime_shutdown();
    return tests_failed > 0 ? 1 : 0;
}
