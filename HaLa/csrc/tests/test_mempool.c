#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "hala.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) static void test_##name(void)
#define RUN(name) do { \
    int failed_before = tests_failed; \
    printf("  %-52s", #name); \
    test_##name(); \
    if (tests_failed == failed_before) { \
        printf(" PASS\n"); \
        tests_passed++; \
    } \
} while (0)

#define ASSERT_TRUE(expr) do { \
    if (!(expr)) { \
        printf(" FAIL (line %d: %s)\n", __LINE__, #expr); \
        tests_failed++; \
        return; \
    } \
} while (0)

#define ASSERT_EQ(lhs, rhs) do { \
    long long lhs_value = (long long)(lhs); \
    long long rhs_value = (long long)(rhs); \
    if (lhs_value != rhs_value) { \
        printf(" FAIL (line %d: %lld != %lld)\n", __LINE__, lhs_value, rhs_value); \
        tests_failed++; \
        return; \
    } \
} while (0)

#define ASSERT_NEAR(lhs, rhs, tol) do { \
    double lhs_value = (double)(lhs); \
    double rhs_value = (double)(rhs); \
    double diff = lhs_value - rhs_value; \
    if (diff < 0.0) diff = -diff; \
    if (diff > (double)(tol)) { \
        printf(" FAIL (line %d: %.17g !~= %.17g)\n", __LINE__, lhs_value, rhs_value); \
        tests_failed++; \
        return; \
    } \
} while (0)

#define ASSERT_NOT_NULL(ptr) ASSERT_TRUE((ptr) != NULL)

static hala_status_t mempool_mock_backend_allocate(
    hala_device_buffer_t* buf,
    size_t                size,
    hala_device_kind_t    device_kind,
    int32_t               device_id,
    void*                 user_data)
{
    (void)device_kind;
    (void)device_id;
    (void)user_data;
    if (!buf) {
        return HALA_ERR_NULL_PTR;
    }
    buf->ptr = hala_alloc(size);
    if (!buf->ptr) {
        return HALA_ERR_ALLOC;
    }
    buf->mem_type = HALA_DEV_MEM_DEVICE;
    buf->flags &= ~(HALA_BFLAG_STAGING | HALA_BFLAG_CPU_FALLBACK | HALA_BFLAG_HOST_VISIBLE);
    return HALA_OK;
}

static void mempool_mock_backend_release(hala_device_buffer_t* buf, void* user_data) {
    (void)user_data;
    if (buf && buf->ptr) {
        hala_free(buf->ptr);
        buf->ptr = NULL;
    }
}

static hala_status_t ensure_mempool_mock_opencl_backend(void) {
    hala_device_backend_ops_t ops;
    if (hala_device_backend_is_registered(HALA_DEVICE_OPENCL)) {
        return HALA_OK;
    }
    memset(&ops, 0, sizeof(ops));
    ops.backend_name = "mempool-mock-opencl";
    ops.allocate = mempool_mock_backend_allocate;
    ops.release = mempool_mock_backend_release;
    return hala_device_backend_register(HALA_DEVICE_OPENCL, &ops, NULL);
}

TEST(global_allocator_tracks_live_bytes) {
    hala_mem_reset_stats();

    void* ptr = hala_alloc(96);
    ASSERT_NOT_NULL(ptr);

    hala_mem_stats_t stats = hala_mem_get_stats();
    ASSERT_EQ(stats.alloc_count, 1);
    ASSERT_EQ(stats.free_count, 0);
    ASSERT_EQ(stats.bytes_allocated, 96);
    ASSERT_EQ(stats.peak_bytes, 96);

    hala_free(ptr);
    stats = hala_mem_get_stats();
    ASSERT_EQ(stats.alloc_count, 1);
    ASSERT_EQ(stats.free_count, 1);
    ASSERT_EQ(stats.bytes_allocated, 0);
    ASSERT_EQ(stats.peak_bytes, 96);
}

TEST(global_reallocator_preserves_payload_and_updates_stats) {
    uint8_t* ptr;
    hala_mem_stats_t stats;
    size_t i;

    hala_mem_reset_stats();

    ptr = (uint8_t*)hala_alloc(16);
    ASSERT_NOT_NULL(ptr);
    for (i = 0u; i < 16u; ++i) {
        ptr[i] = (uint8_t)(0x30u + i);
    }

    ptr = (uint8_t*)hala_realloc(ptr, 64);
    ASSERT_NOT_NULL(ptr);
    for (i = 0u; i < 16u; ++i) {
        ASSERT_EQ(ptr[i], (uint8_t)(0x30u + i));
    }

    stats = hala_mem_get_stats();
    ASSERT_EQ(stats.bytes_allocated, 64);
    ASSERT_TRUE(stats.peak_bytes >= 64);

    ptr = (uint8_t*)hala_realloc(ptr, 8);
    ASSERT_NOT_NULL(ptr);
    for (i = 0u; i < 8u; ++i) {
        ASSERT_EQ(ptr[i], (uint8_t)(0x30u + i));
    }

    stats = hala_mem_get_stats();
    ASSERT_EQ(stats.bytes_allocated, 8);
    ASSERT_TRUE(stats.peak_bytes >= 64);

    ptr = (uint8_t*)hala_realloc(ptr, 0);
    ASSERT_TRUE(ptr == NULL);

    stats = hala_mem_get_stats();
    ASSERT_EQ(stats.bytes_allocated, 0);
    ASSERT_TRUE(stats.alloc_count >= 3);
    ASSERT_TRUE(stats.free_count >= 3);
}

TEST(page_pool_reuses_pages_and_respects_cache_limit) {
    hala_mem_reset_stats();

    hala_page_pool_config_t config = hala_page_pool_config_default();
    config.page_size = 4096;
    config.max_pages = 1;
    config.zero_on_alloc = true;

    hala_page_pool_t* pool = hala_page_pool_create(&config);
    ASSERT_NOT_NULL(pool);
    ASSERT_EQ(hala_page_pool_active_count(pool), 0);
    ASSERT_EQ(hala_page_pool_cached_count(pool), 0);
    ASSERT_EQ(hala_page_pool_total_bytes(pool), 0);

    uint8_t* page_a = (uint8_t*)hala_page_pool_acquire(pool);
    uint8_t* page_b = (uint8_t*)hala_page_pool_acquire(pool);
    ASSERT_NOT_NULL(page_a);
    ASSERT_NOT_NULL(page_b);
    ASSERT_TRUE(page_a != page_b);
    ASSERT_EQ(hala_page_pool_active_count(pool), 2);
    ASSERT_EQ(hala_page_pool_cached_count(pool), 0);
    ASSERT_EQ(hala_page_pool_total_bytes(pool), 8192);

    memset(page_a, 0xAB, 32);
    hala_page_pool_release(pool, page_a);
    ASSERT_EQ(hala_page_pool_active_count(pool), 1);
    ASSERT_EQ(hala_page_pool_cached_count(pool), 1);
    ASSERT_EQ(hala_page_pool_total_bytes(pool), 8192);

    hala_page_pool_release(pool, page_b);
    ASSERT_EQ(hala_page_pool_active_count(pool), 0);
    ASSERT_EQ(hala_page_pool_cached_count(pool), 1);
    ASSERT_EQ(hala_page_pool_total_bytes(pool), 4096);

    uint8_t* page_c = (uint8_t*)hala_page_pool_acquire(pool);
    ASSERT_NOT_NULL(page_c);
    ASSERT_TRUE(page_c == page_a);
    ASSERT_EQ(hala_page_pool_active_count(pool), 1);
    ASSERT_EQ(hala_page_pool_cached_count(pool), 0);
    ASSERT_EQ(hala_page_pool_total_bytes(pool), 4096);
    ASSERT_TRUE(page_c[0] == 0);
    ASSERT_TRUE(page_c[31] == 0);

    hala_page_pool_release(pool, page_c);
    hala_page_pool_destroy(pool);
}

TEST(page_pool_rejects_invalid_and_foreign_pages) {
    hala_page_pool_config_t config = hala_page_pool_config_default();
    config.page_size = 4096;
    config.max_pages = 2;
    config.zero_on_alloc = true;

    hala_page_pool_t* pool_a = hala_page_pool_create(&config);
    hala_page_pool_t* pool_b = hala_page_pool_create(&config);
    ASSERT_NOT_NULL(pool_a);
    ASSERT_NOT_NULL(pool_b);

    void* page_a = hala_page_pool_acquire(pool_a);
    void* foreign_alloc = hala_alloc(128);
    ASSERT_NOT_NULL(page_a);
    ASSERT_NOT_NULL(foreign_alloc);
    ASSERT_EQ(hala_page_pool_active_count(pool_a), 1);
    ASSERT_EQ(hala_page_pool_cached_count(pool_a), 0);

    hala_page_pool_release(pool_a, foreign_alloc);
    ASSERT_EQ(hala_page_pool_active_count(pool_a), 1);
    ASSERT_EQ(hala_page_pool_cached_count(pool_a), 0);
    ASSERT_EQ(hala_page_pool_total_bytes(pool_a), 4096);

    hala_page_pool_release(pool_b, page_a);
    ASSERT_EQ(hala_page_pool_active_count(pool_b), 0);
    ASSERT_EQ(hala_page_pool_cached_count(pool_b), 0);
    ASSERT_EQ(hala_page_pool_total_bytes(pool_b), 0);
    ASSERT_EQ(hala_page_pool_active_count(pool_a), 1);
    ASSERT_EQ(hala_page_pool_cached_count(pool_a), 0);

    hala_page_pool_release(pool_a, page_a);
    ASSERT_EQ(hala_page_pool_active_count(pool_a), 0);
    ASSERT_EQ(hala_page_pool_cached_count(pool_a), 1);
    ASSERT_EQ(hala_page_pool_total_bytes(pool_a), 4096);

    hala_free(foreign_alloc);
    hala_page_pool_destroy(pool_b);
    hala_page_pool_destroy(pool_a);
}

TEST(object_pool_zeroes_and_reuses_objects) {
    hala_mem_reset_stats();

    hala_obj_pool_config_t config;
    memset(&config, 0, sizeof(config));
    config.object_size = 24;
    config.alignment = 64;
    config.slab_capacity = 2;
    config.zero_on_alloc = true;
    config.name = "topic03.objects";

    hala_obj_pool_t* pool = hala_obj_pool_create(&config);
    ASSERT_NOT_NULL(pool);
    ASSERT_EQ(hala_obj_pool_object_size(pool), 24);
    ASSERT_EQ(hala_obj_pool_capacity(pool), 0);
    ASSERT_TRUE(strcmp(hala_obj_pool_name(pool), "topic03.objects") == 0);

    uint8_t* obj_a = (uint8_t*)hala_obj_pool_alloc(pool);
    uint8_t* obj_b = (uint8_t*)hala_obj_pool_alloc(pool);
    ASSERT_NOT_NULL(obj_a);
    ASSERT_NOT_NULL(obj_b);
    ASSERT_EQ(hala_obj_pool_active_count(pool), 2);
    ASSERT_EQ(hala_obj_pool_capacity(pool), 2);
    ASSERT_TRUE(obj_a != obj_b);
    ASSERT_TRUE(obj_a[0] == 0);
    ASSERT_TRUE(obj_b[0] == 0);

    memset(obj_a, 0x7F, 24);
    hala_obj_pool_free(pool, obj_a);
    ASSERT_EQ(hala_obj_pool_active_count(pool), 1);

    uint8_t* obj_c = (uint8_t*)hala_obj_pool_alloc(pool);
    ASSERT_NOT_NULL(obj_c);
    ASSERT_TRUE(obj_c == obj_a);
    ASSERT_EQ(hala_obj_pool_active_count(pool), 2);
    ASSERT_TRUE(obj_c[0] == 0);
    ASSERT_TRUE(obj_c[23] == 0);

    hala_obj_pool_free(pool, obj_b);
    hala_obj_pool_free(pool, obj_c);
    ASSERT_EQ(hala_obj_pool_active_count(pool), 0);
    hala_obj_pool_destroy(pool);
}

TEST(object_pool_reset_releases_all_slots_and_restarts_from_slab_origin) {
    hala_obj_pool_config_t config;
    memset(&config, 0, sizeof(config));
    config.object_size = 32;
    config.alignment = 32;
    config.slab_capacity = 4;
    config.zero_on_alloc = true;
    config.name = "topic03.reset";

    hala_obj_pool_t* pool = hala_obj_pool_create(&config);
    ASSERT_NOT_NULL(pool);

    uint8_t* obj_a = (uint8_t*)hala_obj_pool_alloc(pool);
    uint8_t* obj_b = (uint8_t*)hala_obj_pool_alloc(pool);
    uint8_t* obj_c = (uint8_t*)hala_obj_pool_alloc(pool);
    ASSERT_NOT_NULL(obj_a);
    ASSERT_NOT_NULL(obj_b);
    ASSERT_NOT_NULL(obj_c);
    ASSERT_EQ(hala_obj_pool_active_count(pool), 3);
    ASSERT_EQ(hala_obj_pool_capacity(pool), 4);

    memset(obj_a, 0x11, 32);
    memset(obj_b, 0x22, 32);
    memset(obj_c, 0x33, 32);

    hala_obj_pool_reset(pool);
    ASSERT_EQ(hala_obj_pool_active_count(pool), 0);
    ASSERT_EQ(hala_obj_pool_capacity(pool), 4);

    obj_a = (uint8_t*)hala_obj_pool_alloc(pool);
    obj_b = (uint8_t*)hala_obj_pool_alloc(pool);
    ASSERT_NOT_NULL(obj_a);
    ASSERT_NOT_NULL(obj_b);
    ASSERT_EQ(hala_obj_pool_active_count(pool), 2);
    ASSERT_TRUE(obj_a < obj_b);
    ASSERT_TRUE(obj_a[0] == 0);
    ASSERT_TRUE(obj_a[31] == 0);
    ASSERT_TRUE(obj_b[0] == 0);
    ASSERT_TRUE(obj_b[31] == 0);

    hala_obj_pool_free(pool, obj_b);
    hala_obj_pool_free(pool, obj_a);
    ASSERT_EQ(hala_obj_pool_active_count(pool), 0);
    hala_obj_pool_destroy(pool);
}

TEST(lease_manager_counts_by_device) {
    hala_mem_reset_stats();

    hala_lease_mgr_t* mgr = hala_lease_mgr_create();
    ASSERT_NOT_NULL(mgr);

    char host_a[128];
    char host_b[256];
    hala_device_lease_t lease_a =
        hala_lease_acquire(mgr, host_a, sizeof(host_a), HALA_DEV_MEM_HOST, 0);
    hala_device_lease_t lease_b =
        hala_lease_acquire(mgr, host_b, sizeof(host_b), HALA_DEV_MEM_DEVICE, 2);

    ASSERT_TRUE(lease_a.lease_id != 0);
    ASSERT_TRUE(lease_b.lease_id != 0);
    ASSERT_EQ(hala_lease_active_count(mgr), 2);
    ASSERT_EQ(hala_lease_total_bytes(mgr), sizeof(host_a) + sizeof(host_b));
    ASSERT_EQ(hala_lease_device_bytes(mgr, 0), sizeof(host_a));
    ASSERT_EQ(hala_lease_device_bytes(mgr, 2), sizeof(host_b));

    hala_lease_release(mgr, lease_a.lease_id);
    ASSERT_EQ(hala_lease_active_count(mgr), 1);
    ASSERT_EQ(hala_lease_total_bytes(mgr), sizeof(host_b));
    ASSERT_EQ(hala_lease_device_bytes(mgr, 0), 0);

    hala_lease_release(mgr, lease_b.lease_id);
    ASSERT_EQ(hala_lease_active_count(mgr), 0);
    ASSERT_EQ(hala_lease_total_bytes(mgr), 0);

    hala_lease_mgr_destroy(mgr);
}

TEST(leak_tracker_records_and_clears_entries) {
    hala_mem_reset_stats();

    hala_leak_tracker_t* tracker = hala_leak_tracker_create();
    ASSERT_NOT_NULL(tracker);

    void* ptr_a = hala_alloc(32);
    void* ptr_b = hala_alloc(48);
    ASSERT_NOT_NULL(ptr_a);
    ASSERT_NOT_NULL(ptr_b);

    hala_leak_tracker_record_alloc(tracker, ptr_a, 32, __FILE__, __LINE__, __func__);
    hala_leak_tracker_record_alloc(tracker, ptr_b, 48, __FILE__, __LINE__, __func__);
    ASSERT_EQ(hala_leak_tracker_leak_count(tracker), 2);
    ASSERT_EQ(hala_leak_tracker_leak_bytes(tracker), 80);
    ASSERT_NOT_NULL(hala_leak_tracker_get(tracker, 0));
    ASSERT_NOT_NULL(hala_leak_tracker_get(tracker, 1));

    hala_leak_tracker_record_free(tracker, ptr_a);
    hala_free(ptr_a);
    ASSERT_EQ(hala_leak_tracker_leak_count(tracker), 1);
    ASSERT_EQ(hala_leak_tracker_leak_bytes(tracker), 48);
    ASSERT_TRUE(hala_leak_tracker_get(tracker, 0)->ptr == ptr_b);

    hala_leak_tracker_record_free(tracker, ptr_b);
    hala_free(ptr_b);
    ASSERT_EQ(hala_leak_tracker_leak_count(tracker), 0);
    ASSERT_EQ(hala_leak_tracker_leak_bytes(tracker), 0);
    ASSERT_EQ(hala_leak_tracker_dump(tracker), 0);

    hala_leak_tracker_destroy(tracker);
}

TEST(leak_tracker_preserves_oldest_order_after_free) {
    hala_leak_tracker_t* tracker = hala_leak_tracker_create();
    ASSERT_NOT_NULL(tracker);

    void* ptr_a = hala_alloc(16);
    void* ptr_b = hala_alloc(24);
    void* ptr_c = hala_alloc(32);
    ASSERT_NOT_NULL(ptr_a);
    ASSERT_NOT_NULL(ptr_b);
    ASSERT_NOT_NULL(ptr_c);

    hala_leak_tracker_record_alloc(tracker, ptr_a, 16, __FILE__, __LINE__, __func__);
    hala_leak_tracker_record_alloc(tracker, ptr_b, 24, __FILE__, __LINE__, __func__);
    hala_leak_tracker_record_alloc(tracker, ptr_c, 32, __FILE__, __LINE__, __func__);

    ASSERT_TRUE(hala_leak_tracker_get(tracker, 0)->ptr == ptr_a);
    ASSERT_TRUE(hala_leak_tracker_get(tracker, 1)->ptr == ptr_b);
    ASSERT_TRUE(hala_leak_tracker_get(tracker, 2)->ptr == ptr_c);

    hala_leak_tracker_record_free(tracker, ptr_a);
    hala_free(ptr_a);
    ASSERT_EQ(hala_leak_tracker_leak_count(tracker), 2);
    ASSERT_TRUE(hala_leak_tracker_get(tracker, 0)->ptr == ptr_b);
    ASSERT_TRUE(hala_leak_tracker_get(tracker, 1)->ptr == ptr_c);

    hala_leak_tracker_record_free(tracker, ptr_b);
    hala_leak_tracker_record_free(tracker, ptr_c);
    hala_free(ptr_b);
    hala_free(ptr_c);
    hala_leak_tracker_destroy(tracker);
}

TEST(fragmentation_stats_capture_formal_objects) {
    hala_mem_reset_stats();

    hala_page_pool_config_t page_config = hala_page_pool_config_default();
    page_config.page_size = 4096;
    page_config.max_pages = 2;

    hala_page_pool_t* page_pool = hala_page_pool_create(&page_config);
    ASSERT_NOT_NULL(page_pool);

    hala_obj_pool_config_t obj_config;
    memset(&obj_config, 0, sizeof(obj_config));
    obj_config.object_size = 16;
    obj_config.alignment = 64;
    obj_config.slab_capacity = 4;
    obj_config.zero_on_alloc = true;
    obj_config.name = "topic03.frag";

    hala_obj_pool_t* obj_pool = hala_obj_pool_create(&obj_config);
    hala_lease_mgr_t* lease_mgr = hala_lease_mgr_create();
    hala_leak_tracker_t* tracker = hala_leak_tracker_create();
    ASSERT_NOT_NULL(obj_pool);
    ASSERT_NOT_NULL(lease_mgr);
    ASSERT_NOT_NULL(tracker);

    void* page_a = hala_page_pool_acquire(page_pool);
    void* page_b = hala_page_pool_acquire(page_pool);
    ASSERT_NOT_NULL(page_a);
    ASSERT_NOT_NULL(page_b);
    hala_page_pool_release(page_pool, page_b);

    void* obj_a = hala_obj_pool_alloc(obj_pool);
    void* obj_b = hala_obj_pool_alloc(obj_pool);
    ASSERT_NOT_NULL(obj_a);
    ASSERT_NOT_NULL(obj_b);
    hala_obj_pool_free(obj_pool, obj_b);

    char device_buf[512];
    hala_device_lease_t lease =
        hala_lease_acquire(lease_mgr, device_buf, sizeof(device_buf), HALA_DEV_MEM_STAGING, 1);
    ASSERT_TRUE(lease.lease_id != 0);

    void* leaked = hala_alloc(96);
    ASSERT_NOT_NULL(leaked);
    hala_leak_tracker_record_alloc(tracker, leaked, 96, __FILE__, __LINE__, __func__);

    const hala_obj_pool_t* pools[] = { obj_pool };
    hala_frag_stats_t stats;
    memset(&stats, 0, sizeof(stats));
    hala_frag_stats_capture(&stats, page_pool, pools, 1, lease_mgr, tracker);

    ASSERT_EQ(stats.page_pool_active_pages, 1);
    ASSERT_EQ(stats.page_pool_cached_pages, 1);
    ASSERT_EQ(stats.page_pool_total_pages, 2);
    ASSERT_EQ(stats.page_pool_total_bytes, 8192);
    ASSERT_EQ(stats.obj_pool_count, 1);
    ASSERT_EQ(stats.obj_pool_total_objects, 4);
    ASSERT_EQ(stats.obj_pool_active_objects, 1);
    ASSERT_TRUE(stats.obj_pool_utilization > 0.24 && stats.obj_pool_utilization < 0.26);
    ASSERT_EQ(stats.lease_active_count, 1);
    ASSERT_EQ(stats.lease_total_bytes, sizeof(device_buf));
    ASSERT_EQ(stats.leak_count, 1);
    ASSERT_EQ(stats.leak_bytes, 96);
    ASSERT_TRUE(stats.global_alloc_count > 0);
    ASSERT_TRUE(stats.global_bytes_current >= 96);
    ASSERT_TRUE(stats.global_peak_bytes >= stats.global_bytes_current);
    ASSERT_NEAR(stats.fragmentation_ratio, 0.625, 1e-12);

    {
        char buffer[512];
        int written = hala_frag_stats_format(&stats, buffer, sizeof(buffer));
        ASSERT_TRUE(written > 0);
        ASSERT_TRUE(strstr(buffer, "HaLa Memory Statistics") != NULL);
        ASSERT_TRUE(strstr(buffer, "Object pools") != NULL);
    }

    hala_leak_tracker_record_free(tracker, leaked);
    hala_free(leaked);
    hala_lease_release(lease_mgr, lease.lease_id);
    hala_obj_pool_free(obj_pool, obj_a);
    hala_page_pool_release(page_pool, page_a);

    hala_leak_tracker_destroy(tracker);
    hala_lease_mgr_destroy(lease_mgr);
    hala_obj_pool_destroy(obj_pool);
    hala_page_pool_destroy(page_pool);
}

TEST(global_registry_snapshot_tracks_registered_topic03_objects) {
    hala_page_pool_config_t page_config = hala_page_pool_config_default();
    hala_obj_pool_config_t obj_config;
    hala_page_pool_t* page_pool = NULL;
    hala_obj_pool_t* obj_pool = NULL;
    hala_lease_mgr_t* local_lease_mgr = NULL;
    hala_leak_tracker_t* tracker = NULL;
    hala_lease_mgr_t* global_lease_mgr = NULL;
    hala_frag_stats_t stats;
    hala_device_lease_t global_lease;
    hala_device_lease_t local_lease;
    void* page_a = NULL;
    void* page_b = NULL;
    void* obj = NULL;
    void* leaked = NULL;
    char global_bytes[64];
    char local_bytes[40];

    hala_mem_reset_stats();
    hala_mempool_shutdown();
    ASSERT_TRUE(hala_global_lease_manager() == NULL);

    hala_mempool_init();
    global_lease_mgr = hala_global_lease_manager();
    ASSERT_NOT_NULL(global_lease_mgr);

    page_config.page_size = 2048;
    page_config.max_pages = 2;
    page_pool = hala_page_pool_create(&page_config);
    ASSERT_NOT_NULL(page_pool);

    memset(&obj_config, 0, sizeof(obj_config));
    obj_config.object_size = 32;
    obj_config.alignment = 32;
    obj_config.slab_capacity = 2;
    obj_config.zero_on_alloc = true;
    obj_config.name = "topic03.registry";
    obj_pool = hala_obj_pool_create(&obj_config);
    ASSERT_NOT_NULL(obj_pool);

    local_lease_mgr = hala_lease_mgr_create();
    tracker = hala_leak_tracker_create();
    ASSERT_NOT_NULL(local_lease_mgr);
    ASSERT_NOT_NULL(tracker);

    page_a = hala_page_pool_acquire(page_pool);
    page_b = hala_page_pool_acquire(page_pool);
    ASSERT_NOT_NULL(page_a);
    ASSERT_NOT_NULL(page_b);
    hala_page_pool_release(page_pool, page_b);

    obj = hala_obj_pool_alloc(obj_pool);
    ASSERT_NOT_NULL(obj);

    global_lease = hala_lease_acquire(
        global_lease_mgr,
        global_bytes,
        sizeof(global_bytes),
        HALA_DEV_MEM_STAGING,
        3);
    local_lease = hala_lease_acquire(
        local_lease_mgr,
        local_bytes,
        sizeof(local_bytes),
        HALA_DEV_MEM_HOST,
        0);
    ASSERT_TRUE(global_lease.lease_id != 0);
    ASSERT_TRUE(local_lease.lease_id != 0);

    leaked = hala_alloc(24);
    ASSERT_NOT_NULL(leaked);
    hala_leak_tracker_record_alloc(tracker, leaked, 24, __FILE__, __LINE__, __func__);

    memset(&stats, 0, sizeof(stats));
    hala_mempool_capture_global_stats(&stats);
    ASSERT_EQ(stats.page_pool_total_pages, 2);
    ASSERT_EQ(stats.page_pool_active_pages, 1);
    ASSERT_EQ(stats.page_pool_cached_pages, 1);
    ASSERT_EQ(stats.page_pool_total_bytes, 4096);
    ASSERT_EQ(stats.obj_pool_count, 1);
    ASSERT_EQ(stats.obj_pool_total_objects, 2);
    ASSERT_EQ(stats.obj_pool_active_objects, 1);
    ASSERT_EQ(stats.lease_active_count, 2);
    ASSERT_EQ(stats.lease_total_bytes, sizeof(global_bytes) + sizeof(local_bytes));
    ASSERT_EQ(stats.leak_count, 1);
    ASSERT_EQ(stats.leak_bytes, 24);
    ASSERT_TRUE(stats.global_alloc_count > 0);
    ASSERT_TRUE(stats.global_bytes_current >= 24);
    ASSERT_TRUE(stats.global_peak_bytes >= stats.global_bytes_current);
    ASSERT_NEAR(stats.obj_pool_utilization, 0.5, 1e-12);
    ASSERT_NEAR(stats.fragmentation_ratio, 0.5, 1e-12);

    hala_leak_tracker_record_free(tracker, leaked);
    hala_free(leaked);
    hala_lease_release(local_lease_mgr, local_lease.lease_id);
    hala_lease_release(global_lease_mgr, global_lease.lease_id);
    hala_obj_pool_free(obj_pool, obj);
    hala_page_pool_release(page_pool, page_a);

    hala_leak_tracker_destroy(tracker);
    hala_lease_mgr_destroy(local_lease_mgr);
    hala_obj_pool_destroy(obj_pool);
    hala_page_pool_destroy(page_pool);
    hala_mempool_shutdown();
    ASSERT_TRUE(hala_global_lease_manager() == NULL);

    memset(&stats, 0, sizeof(stats));
    hala_mempool_capture_global_stats(&stats);
    ASSERT_EQ(stats.page_pool_total_pages, 0);
    ASSERT_EQ(stats.page_pool_active_pages, 0);
    ASSERT_EQ(stats.page_pool_cached_pages, 0);
    ASSERT_EQ(stats.obj_pool_count, 0);
    ASSERT_EQ(stats.lease_active_count, 0);
    ASSERT_EQ(stats.leak_count, 0);
}

TEST(global_registry_snapshot_tracks_device_buffer_routes_and_backends) {
    hala_frag_stats_t before;
    hala_frag_stats_t during;
    hala_frag_stats_t draining;
    hala_frag_stats_t after;
    hala_handle_t cpu_handle = HALA_HANDLE_NULL;
    hala_handle_t native_handle = HALA_HANDLE_NULL;
    hala_handle_t staging_handle = HALA_HANDLE_NULL;
    hala_status_t st;

    hala_mempool_init();
    hala_device_backend_unregister(HALA_DEVICE_OPENCL);
    hala_device_backend_unregister(HALA_DEVICE_CUDA);

    memset(&before, 0, sizeof(before));
    hala_mempool_capture_global_stats(&before);

    st = ensure_mempool_mock_opencl_backend();
    ASSERT_EQ(st, HALA_OK);

    cpu_handle = hala_device_buffer_new(24, HALA_DEVICE_CPU, -1);
    native_handle = hala_device_buffer_new_with_policy(
        40,
        HALA_DEVICE_OPENCL,
        0,
        HALA_DEVICE_BUFFER_POLICY_REQUIRE_BACKEND);
    staging_handle = hala_device_buffer_new(32, HALA_DEVICE_CUDA, 0);
    ASSERT_TRUE(!hala_handle_is_null(&cpu_handle));
    ASSERT_TRUE(!hala_handle_is_null(&native_handle));
    ASSERT_TRUE(!hala_handle_is_null(&staging_handle));

    memset(&during, 0, sizeof(during));
    hala_mempool_capture_global_stats(&during);
    ASSERT_EQ(during.device_host_native_buffer_count, before.device_host_native_buffer_count + 1);
    ASSERT_EQ(during.device_host_native_buffer_bytes, before.device_host_native_buffer_bytes + 24);
    ASSERT_EQ(during.device_backend_native_buffer_count, before.device_backend_native_buffer_count + 1);
    ASSERT_EQ(during.device_backend_native_buffer_bytes, before.device_backend_native_buffer_bytes + 40);
    ASSERT_EQ(during.device_staging_fallback_buffer_count, before.device_staging_fallback_buffer_count + 1);
    ASSERT_EQ(during.device_staging_fallback_buffer_bytes, before.device_staging_fallback_buffer_bytes + 32);
    ASSERT_EQ(during.device_registered_backend_count, before.device_registered_backend_count + 1);
    ASSERT_EQ(during.device_draining_backend_count, before.device_draining_backend_count);
    ASSERT_EQ(during.lease_active_count, before.lease_active_count + 3);
    ASSERT_EQ(during.lease_total_bytes, before.lease_total_bytes + 96);

    hala_device_backend_unregister(HALA_DEVICE_OPENCL);
    memset(&draining, 0, sizeof(draining));
    hala_mempool_capture_global_stats(&draining);
    ASSERT_EQ(draining.device_registered_backend_count, before.device_registered_backend_count);
    ASSERT_EQ(draining.device_draining_backend_count, before.device_draining_backend_count + 1);
    ASSERT_EQ(draining.device_backend_native_buffer_count, during.device_backend_native_buffer_count);
    ASSERT_EQ(draining.device_backend_native_buffer_bytes, during.device_backend_native_buffer_bytes);

    hala_handle_release(&native_handle);
    memset(&draining, 0, sizeof(draining));
    hala_mempool_capture_global_stats(&draining);
    ASSERT_EQ(draining.device_draining_backend_count, before.device_draining_backend_count);
    ASSERT_EQ(draining.device_backend_native_buffer_count, before.device_backend_native_buffer_count);
    ASSERT_EQ(draining.device_backend_native_buffer_bytes, before.device_backend_native_buffer_bytes);

    hala_handle_release(&staging_handle);
    hala_handle_release(&cpu_handle);
    hala_device_backend_unregister(HALA_DEVICE_OPENCL);
    hala_device_backend_unregister(HALA_DEVICE_CUDA);

    memset(&after, 0, sizeof(after));
    hala_mempool_capture_global_stats(&after);
    ASSERT_EQ(after.device_host_native_buffer_count, before.device_host_native_buffer_count);
    ASSERT_EQ(after.device_host_native_buffer_bytes, before.device_host_native_buffer_bytes);
    ASSERT_EQ(after.device_backend_native_buffer_count, before.device_backend_native_buffer_count);
    ASSERT_EQ(after.device_backend_native_buffer_bytes, before.device_backend_native_buffer_bytes);
    ASSERT_EQ(after.device_staging_fallback_buffer_count, before.device_staging_fallback_buffer_count);
    ASSERT_EQ(after.device_staging_fallback_buffer_bytes, before.device_staging_fallback_buffer_bytes);
    ASSERT_EQ(after.device_registered_backend_count, before.device_registered_backend_count);
    ASSERT_EQ(after.device_draining_backend_count, before.device_draining_backend_count);
    ASSERT_EQ(after.lease_active_count, before.lease_active_count);
    ASSERT_EQ(after.lease_total_bytes, before.lease_total_bytes);
}

int main(void) {
    printf("=== HaLa Unified Memory Allocation & Object Pool Tests ===\n");

    RUN(global_allocator_tracks_live_bytes);
    RUN(global_reallocator_preserves_payload_and_updates_stats);
    RUN(page_pool_reuses_pages_and_respects_cache_limit);
    RUN(page_pool_rejects_invalid_and_foreign_pages);
    RUN(object_pool_zeroes_and_reuses_objects);
    RUN(object_pool_reset_releases_all_slots_and_restarts_from_slab_origin);
    RUN(lease_manager_counts_by_device);
    RUN(leak_tracker_records_and_clears_entries);
    RUN(leak_tracker_preserves_oldest_order_after_free);
    RUN(fragmentation_stats_capture_formal_objects);
    RUN(global_registry_snapshot_tracks_registered_topic03_objects);
    RUN(global_registry_snapshot_tracks_device_buffer_routes_and_backends);

    printf("\n=== Results: %d passed, %d failed ===\n", tests_passed, tests_failed);
    return tests_failed > 0 ? 1 : 0;
}
