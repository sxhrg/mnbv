#include "hala_memory.h"
#include "hala_mempool.h"
#include "hala_test.h"

#include <stdint.h>
#include <string.h>

TEST(global_alloc_stats_track_current_and_peak) {
    hala_mem_stats_t stats;
    void* first;
    void* second;

    hala_mem_reset_stats();
    stats = hala_mem_get_stats();
    ASSERT_EQ_I64(stats.alloc_count, 0);
    ASSERT_EQ_I64(stats.free_count, 0);
    ASSERT_EQ_I64(stats.bytes_allocated, 0);
    ASSERT_EQ_I64(stats.peak_bytes, 0);

    first = hala_alloc(128);
    second = hala_calloc(1, 256);
    ASSERT_NOT_NULL(first);
    ASSERT_NOT_NULL(second);
    ASSERT_TRUE(((uintptr_t)first % HALA_ALIGNMENT) == 0u);
    ASSERT_TRUE(((uintptr_t)second % HALA_ALIGNMENT) == 0u);

    stats = hala_mem_get_stats();
    ASSERT_EQ_I64(stats.alloc_count, 2);
    ASSERT_EQ_I64(stats.free_count, 0);
    ASSERT_EQ_I64(stats.bytes_allocated, 384);
    ASSERT_EQ_I64(stats.peak_bytes, 384);

    hala_free(first);
    stats = hala_mem_get_stats();
    ASSERT_EQ_I64(stats.alloc_count, 2);
    ASSERT_EQ_I64(stats.free_count, 1);
    ASSERT_EQ_I64(stats.bytes_allocated, 256);
    ASSERT_EQ_I64(stats.peak_bytes, 384);

    hala_free(second);
    stats = hala_mem_get_stats();
    ASSERT_EQ_I64(stats.alloc_count, 2);
    ASSERT_EQ_I64(stats.free_count, 2);
    ASSERT_EQ_I64(stats.bytes_allocated, 0);
    ASSERT_EQ_I64(stats.peak_bytes, 384);
    PASS();
}

TEST(page_pool_reuses_pages_and_zeroes_on_acquire) {
    hala_page_pool_config_t config = hala_page_pool_config_default();
    hala_page_pool_t* pool;
    unsigned char* first_page;
    unsigned char* second_page;

    config.page_size = 4096;
    config.initial_pages = 1;
    config.max_pages = 2;
    config.zero_on_alloc = true;

    pool = hala_page_pool_create(&config);
    ASSERT_NOT_NULL(pool);
    ASSERT_EQ((int)hala_page_pool_active_count(pool), 0);
    ASSERT_EQ((int)hala_page_pool_cached_count(pool), 1);
    ASSERT_EQ_I64((int64_t)hala_page_pool_total_bytes(pool), 4096);

    first_page = (unsigned char*)hala_page_pool_acquire(pool);
    ASSERT_NOT_NULL(first_page);
    ASSERT_EQ((int)hala_page_pool_active_count(pool), 1);
    ASSERT_EQ((int)hala_page_pool_cached_count(pool), 0);
    first_page[0] = 0x5A;
    first_page[1] = 0xA5;

    hala_page_pool_release(pool, first_page);
    ASSERT_EQ((int)hala_page_pool_active_count(pool), 0);
    ASSERT_EQ((int)hala_page_pool_cached_count(pool), 1);

    second_page = (unsigned char*)hala_page_pool_acquire(pool);
    ASSERT_TRUE(second_page == first_page);
    ASSERT_EQ(second_page[0], 0);
    ASSERT_EQ(second_page[1], 0);

    hala_page_pool_release(pool, second_page);
    hala_page_pool_destroy(pool);
    PASS();
}

TEST(object_pool_tracks_capacity_and_fragmentation) {
    hala_obj_pool_config_t config;
    hala_obj_pool_t* pool;
    hala_obj_pool_t* pools[1];
    hala_frag_stats_t stats;
    void* objects[5];
    size_t i;

    memset(&config, 0, sizeof(config));
    config.object_size = sizeof(double);
    config.alignment = HALA_ALIGNMENT;
    config.slab_capacity = 4;
    config.zero_on_alloc = true;
    config.name = "mempool-test";

    pool = hala_obj_pool_create(&config);
    ASSERT_NOT_NULL(pool);

    for (i = 0; i < 5; ++i) {
        objects[i] = hala_obj_pool_alloc(pool);
        ASSERT_NOT_NULL(objects[i]);
        ASSERT_TRUE(((uintptr_t)objects[i] % HALA_ALIGNMENT) == 0u);
    }

    ASSERT_EQ((int)hala_obj_pool_active_count(pool), 5);
    ASSERT_EQ((int)hala_obj_pool_capacity(pool), 8);
    ASSERT_EQ_I64((int64_t)hala_obj_pool_object_size(pool), (int64_t)sizeof(double));
    ASSERT_TRUE(strcmp(hala_obj_pool_name(pool), "mempool-test") == 0);

    hala_obj_pool_free(pool, objects[1]);
    ASSERT_EQ((int)hala_obj_pool_active_count(pool), 4);
    objects[1] = hala_obj_pool_alloc(pool);
    ASSERT_NOT_NULL(objects[1]);
    ASSERT_EQ((int)hala_obj_pool_active_count(pool), 5);

    pools[0] = pool;
    hala_frag_stats_capture(&stats, NULL, (const hala_obj_pool_t**)pools, 1, NULL, NULL);
    ASSERT_EQ_I64((int64_t)stats.obj_pool_count, 1);
    ASSERT_EQ_I64((int64_t)stats.obj_pool_total_objects, 8);
    ASSERT_EQ_I64((int64_t)stats.obj_pool_active_objects, 5);
    ASSERT_TRUE(stats.obj_pool_utilization > 0.0);
    ASSERT_TRUE(stats.obj_pool_utilization < 1.0);
    ASSERT_TRUE(stats.fragmentation_ratio >= 0.0);
    ASSERT_TRUE(stats.fragmentation_ratio <= 1.0);

    for (i = 0; i < 5; ++i) {
        hala_obj_pool_free(pool, objects[i]);
    }
    hala_obj_pool_destroy(pool);
    PASS();
}

TEST(device_lease_manager_tracks_active_bytes) {
    hala_lease_mgr_t* manager = hala_lease_mgr_create();
    hala_device_lease_t lease_a;
    hala_device_lease_t lease_b;
    double host_buffer = 0.0;
    double device_buffer = 1.0;

    ASSERT_NOT_NULL(manager);

    lease_a = hala_lease_acquire(
        manager,
        &host_buffer,
        128,
        HALA_DEV_MEM_HOST,
        -1);
    lease_b = hala_lease_acquire(
        manager,
        &device_buffer,
        512,
        HALA_DEV_MEM_DEVICE,
        2);

    ASSERT_TRUE(lease_a.is_active);
    ASSERT_TRUE(lease_b.is_active);
    ASSERT_EQ((int)hala_lease_active_count(manager), 2);
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(manager), 640);
    ASSERT_EQ_I64((int64_t)hala_lease_device_bytes(manager, 2), 512);
    ASSERT_EQ_I64((int64_t)hala_lease_device_bytes(manager, -1), 128);

    hala_lease_release(manager, lease_a.lease_id);
    ASSERT_EQ((int)hala_lease_active_count(manager), 1);
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(manager), 512);

    hala_lease_release(manager, lease_b.lease_id);
    ASSERT_EQ((int)hala_lease_active_count(manager), 0);
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(manager), 0);

    hala_lease_mgr_destroy(manager);
    PASS();
}

TEST(leak_tracker_and_fragmentation_snapshot_cover_formal_objects) {
    hala_page_pool_config_t page_config = hala_page_pool_config_default();
    hala_obj_pool_config_t obj_config;
    hala_page_pool_t* page_pool;
    hala_obj_pool_t* object_pool;
    hala_obj_pool_t* pools[1];
    hala_lease_mgr_t* manager;
    hala_leak_tracker_t* tracker;
    hala_frag_stats_t stats;
    hala_device_lease_t lease;
    void* page;
    void* object_a;
    void* object_b;
    int leak_probe = 7;

    page_config.page_size = 4096;
    page_config.max_pages = 1;
    page_pool = hala_page_pool_create(&page_config);
    ASSERT_NOT_NULL(page_pool);

    memset(&obj_config, 0, sizeof(obj_config));
    obj_config.object_size = sizeof(int64_t);
    obj_config.alignment = HALA_ALIGNMENT;
    obj_config.slab_capacity = 4;
    obj_config.name = "snapshot-pool";
    object_pool = hala_obj_pool_create(&obj_config);
    ASSERT_NOT_NULL(object_pool);

    manager = hala_lease_mgr_create();
    tracker = hala_leak_tracker_create();
    ASSERT_NOT_NULL(manager);
    ASSERT_NOT_NULL(tracker);

    page = hala_page_pool_acquire(page_pool);
    object_a = hala_obj_pool_alloc(object_pool);
    object_b = hala_obj_pool_alloc(object_pool);
    ASSERT_NOT_NULL(page);
    ASSERT_NOT_NULL(object_a);
    ASSERT_NOT_NULL(object_b);

    lease = hala_lease_acquire(manager, page, 4096, HALA_DEV_MEM_STAGING, 0);
    ASSERT_TRUE(lease.is_active);

    hala_leak_tracker_record_alloc(tracker, object_a, sizeof(int64_t), __FILE__, __LINE__, __func__);
    hala_leak_tracker_record_alloc(tracker, object_b, sizeof(int64_t), __FILE__, __LINE__, __func__);
    ASSERT_EQ((int)hala_leak_tracker_leak_count(tracker), 2);
    ASSERT_EQ_I64((int64_t)hala_leak_tracker_leak_bytes(tracker), (int64_t)(2 * sizeof(int64_t)));
    hala_leak_tracker_record_free(tracker, object_a);
    ASSERT_EQ((int)hala_leak_tracker_leak_count(tracker), 1);
    ASSERT_EQ_I64((int64_t)hala_leak_tracker_dump(tracker), 1);
    ASSERT_NOT_NULL(hala_leak_tracker_get(tracker, 0));

    pools[0] = object_pool;
    hala_frag_stats_capture(&stats, page_pool, (const hala_obj_pool_t**)pools, 1, manager, tracker);
    ASSERT_EQ_I64((int64_t)stats.page_pool_active_pages, 1);
    ASSERT_EQ_I64((int64_t)stats.obj_pool_count, 1);
    ASSERT_EQ_I64((int64_t)stats.obj_pool_active_objects, 2);
    ASSERT_EQ_I64((int64_t)stats.lease_active_count, 1);
    ASSERT_EQ_I64((int64_t)stats.leak_count, 1);
    ASSERT_EQ_I64((int64_t)stats.leak_bytes, (int64_t)sizeof(int64_t));
    ASSERT_TRUE(stats.global_alloc_count > 0);
    ASSERT_TRUE(stats.global_peak_bytes >= stats.global_bytes_current);
    ASSERT_TRUE(stats.fragmentation_ratio >= 0.0);
    ASSERT_TRUE(stats.fragmentation_ratio <= 1.0);

    hala_lease_release(manager, lease.lease_id);
    hala_page_pool_release(page_pool, page);
    hala_obj_pool_free(object_pool, object_a);
    hala_obj_pool_free(object_pool, object_b);
    hala_leak_tracker_record_free(tracker, object_b);
    ASSERT_EQ((int)hala_leak_tracker_leak_count(tracker), 0);

    hala_leak_tracker_record_alloc(tracker, &leak_probe, sizeof(leak_probe), __FILE__, __LINE__, __func__);
    ASSERT_EQ((int)hala_leak_tracker_dump(tracker), 1);
    hala_leak_tracker_record_free(tracker, &leak_probe);

    hala_leak_tracker_destroy(tracker);
    hala_lease_mgr_destroy(manager);
    hala_obj_pool_destroy(object_pool);
    hala_page_pool_destroy(page_pool);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("HaLa Unified Memory Allocation & Object Pool Contract");

    RUN_TEST(global_alloc_stats_track_current_and_peak);
    RUN_TEST(page_pool_reuses_pages_and_zeroes_on_acquire);
    RUN_TEST(object_pool_tracks_capacity_and_fragmentation);
    RUN_TEST(device_lease_manager_tracks_active_bytes);
    RUN_TEST(leak_tracker_and_fragmentation_snapshot_cover_formal_objects);

    TEST_SUITE_END();
    return g_tests_failed == 0 ? 0 : 1;
}
