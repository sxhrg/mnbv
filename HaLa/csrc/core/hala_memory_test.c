/**
 * hala_memory_test.c - Comprehensive Memory Management Test Suite
 */
#include "hala_advanced_memory.h"
#include "hala_mempool.h"
#include <stdio.h>
#include <assert.h>
#include <string.h>

/* ================================================================
 *  Test Utilities
 * ================================================================ */

#define TEST_ASSERT(cond, msg) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL: %s at %s:%d\n", msg, __FILE__, __LINE__); \
        return 0; \
    } \
} while(0)

#define RUN_TEST(test) do { \
    fprintf(stderr, "Running %s...\n", #test); \
    if (test()) { \
        fprintf(stderr, "  PASS\n"); \
        passed++; \
    } else { \
        fprintf(stderr, "  FAIL\n"); \
        failed++; \
    } \
    total++; \
} while(0)

/* ================================================================
 *  Test Cases
 * ================================================================ */

static int test_numa_allocator(void) {
    hala_numa_allocator_t* alloc = hala_numa_allocator_create();
    TEST_ASSERT(alloc != NULL, "NUMA allocator creation failed");

    int32_t node_count = hala_numa_get_node_count();
    TEST_ASSERT(node_count > 0, "Invalid NUMA node count");

    void* ptr = hala_numa_alloc(alloc, 4096, 0, HALA_NUMA_POLICY_DEFAULT);
    TEST_ASSERT(ptr != NULL, "NUMA allocation failed");

    memset(ptr, 0xAB, 4096);

    hala_numa_free(alloc, ptr);
    hala_numa_allocator_destroy(alloc);
    return 1;
}

static int test_refcount(void) {
    void* data = hala_alloc(1024);
    TEST_ASSERT(data != NULL, "Allocation failed");

    hala_refcount_t* rc = hala_refcount_create(data, 1024, NULL, NULL);
    TEST_ASSERT(rc != NULL, "Refcount creation failed");
    TEST_ASSERT(hala_refcount_get(rc) == 1, "Initial refcount should be 1");

    hala_refcount_retain(rc);
    TEST_ASSERT(hala_refcount_get(rc) == 2, "Refcount should be 2 after retain");

    hala_refcount_release(rc);
    TEST_ASSERT(hala_refcount_get(rc) == 1, "Refcount should be 1 after release");

    hala_refcount_release(rc);
    return 1;
}

static int test_shared_ptr(void) {
    hala_shared_ptr_t sp1 = hala_make_shared(1024, NULL, NULL);
    TEST_ASSERT(sp1.ptr != NULL, "Shared pointer creation failed");
    TEST_ASSERT(hala_shared_ptr_use_count(&sp1) == 1, "Initial use count should be 1");

    hala_shared_ptr_t sp2 = hala_shared_ptr_copy(&sp1);
    TEST_ASSERT(sp2.ptr == sp1.ptr, "Copied pointer should be same");
    TEST_ASSERT(hala_shared_ptr_use_count(&sp1) == 2, "Use count should be 2");

    hala_shared_ptr_reset(&sp2);
    TEST_ASSERT(hala_shared_ptr_use_count(&sp1) == 1, "Use count should be 1 after reset");

    hala_shared_ptr_reset(&sp1);
    return 1;
}

static int test_cache_allocator(void) {
    hala_cache_allocator_t* alloc = hala_cache_allocator_create(64);
    TEST_ASSERT(alloc != NULL, "Cache allocator creation failed");

    void* ptr1 = hala_cache_alloc_aligned(alloc, 128);
    TEST_ASSERT(ptr1 != NULL, "Cache allocation failed");
    TEST_ASSERT(((uintptr_t)ptr1 & 63) == 0, "Pointer not cache-aligned");

    void* ptr2 = hala_cache_alloc_aligned(alloc, 256);
    TEST_ASSERT(ptr2 != NULL, "Second cache allocation failed");

    hala_cache_allocator_destroy(alloc);
    return 1;
}

static int test_simd_operations(void) {
    size_t size = 4096;
    void* src = hala_alloc(size);
    void* dst = hala_alloc(size);
    TEST_ASSERT(src != NULL && dst != NULL, "Allocation failed");

    memset(src, 0xAA, size);
    hala_memcpy_simd(dst, src, size);

    TEST_ASSERT(memcmp(src, dst, size) == 0, "SIMD memcpy failed");

    hala_memset_simd(dst, 0x55, size);
    for (size_t i = 0; i < size; i++) {
        TEST_ASSERT(((uint8_t*)dst)[i] == 0x55, "SIMD memset failed");
    }

    hala_memzero_simd(dst, size);
    for (size_t i = 0; i < size; i++) {
        TEST_ASSERT(((uint8_t*)dst)[i] == 0, "SIMD memzero failed");
    }

    hala_free(src);
    hala_free(dst);
    return 1;
}

static int test_prefetch(void) {
    size_t size = 4096;
    void* buffer = hala_alloc(size);
    TEST_ASSERT(buffer != NULL, "Allocation failed");

    memset(buffer, 0, size);

    hala_prefetch(buffer, HALA_PREFETCH_T0);
    hala_prefetch((uint8_t*)buffer + 64, HALA_PREFETCH_T1);
    hala_prefetch((uint8_t*)buffer + 128, HALA_PREFETCH_T2);

    volatile int sum = 0;
    for (size_t i = 0; i < size; i++) {
        sum += ((uint8_t*)buffer)[i];
    }

    hala_free(buffer);
    return 1;
}

static int test_gpu_allocator(void) {
    int device_count = hala_gpu_get_device_count();
    fprintf(stderr, "  GPU devices: %d\n", device_count);

    hala_gpu_allocator_t* alloc = hala_gpu_allocator_create(0);
    TEST_ASSERT(alloc != NULL, "GPU allocator creation failed");

    void* ptr = hala_gpu_alloc(alloc, 1024, HALA_GPU_MEM_DEVICE);
    TEST_ASSERT(ptr != NULL, "GPU allocation failed");

    hala_gpu_free(alloc, ptr);
    hala_gpu_allocator_destroy(alloc);
    return 1;
}

static void pressure_callback(hala_mem_pressure_level_t level, void* user_data) {
    int* called = (int*)user_data;
    *called = 1;
    fprintf(stderr, "  Memory pressure: %d\n", level);
}

static int test_memory_pressure(void) {
    hala_mem_pressure_mgr_t* mgr = hala_mem_pressure_mgr_create();
    TEST_ASSERT(mgr != NULL, "Pressure manager creation failed");

    int callback_called = 0;
    hala_mem_pressure_mgr_register_callback(mgr, pressure_callback, &callback_called);

    hala_mem_pressure_update(mgr);
    hala_mem_pressure_level_t level = hala_mem_pressure_get_level(mgr);
    fprintf(stderr, "  Current pressure level: %d\n", level);

    hala_mem_pressure_mgr_destroy(mgr);
    return 1;
}

static int test_memory_profiler(void) {
    hala_mem_profiler_t* profiler = hala_mem_profiler_create(100);
    TEST_ASSERT(profiler != NULL, "Profiler creation failed");

    for (int i = 0; i < 10; i++) {
        hala_mem_profiler_record_alloc(profiler, 1024 * (i + 1));
        hala_mem_profiler_snapshot(profiler);
    }

    for (int i = 0; i < 5; i++) {
        hala_mem_profiler_record_free(profiler, 1024 * (i + 1));
        hala_mem_profiler_snapshot(profiler);
    }

    size_t count = hala_mem_profiler_get_snapshot_count(profiler);
    TEST_ASSERT(count == 15, "Snapshot count mismatch");

    const hala_mem_snapshot_t* snap = hala_mem_profiler_get_snapshot(profiler, 0);
    TEST_ASSERT(snap != NULL, "Failed to get snapshot");

    hala_mem_profiler_dump(profiler, "memory_profile.csv");
    hala_mem_profiler_destroy(profiler);
    return 1;
}

static int test_memory_heatmap(void) {
    hala_mem_heatmap_t* heatmap = hala_mem_heatmap_create(4096);
    TEST_ASSERT(heatmap != NULL, "Heatmap creation failed");

    void* buffer = hala_alloc(65536);
    TEST_ASSERT(buffer != NULL, "Allocation failed");

    for (int i = 0; i < 1000; i++) {
        size_t offset = (i * 64) % 65536;
        hala_mem_heatmap_record_access(heatmap, (uint8_t*)buffer + offset);
    }

    hala_mem_heatmap_dump(heatmap, "memory_heatmap.csv");

    hala_free(buffer);
    hala_mem_heatmap_destroy(heatmap);
    return 1;
}

static int test_benchmark_alloc_free(void) {
    hala_mem_benchmark_result_t result;
    hala_mem_benchmark_alloc_free(1024, 10000, &result);

    TEST_ASSERT(result.operations_per_second > 0, "Invalid ops/sec");
    hala_mem_benchmark_dump(&result, "Alloc/Free (1KB)");
    return 1;
}

static int test_benchmark_pool(void) {
    hala_obj_pool_config_t config = {
        .object_size = 128,
        .slab_capacity = 256,
        .max_slabs = 0,
        .alignment = 64,
        .zero_on_alloc = false,
        .name = "test_pool"
    };

    hala_obj_pool_t* pool = hala_obj_pool_create(&config);
    TEST_ASSERT(pool != NULL, "Pool creation failed");

    hala_mem_benchmark_result_t result;
    hala_mem_benchmark_pool(pool, 10000, &result);

    TEST_ASSERT(result.operations_per_second > 0, "Invalid ops/sec");
    hala_mem_benchmark_dump(&result, "Object Pool (128B)");

    hala_obj_pool_destroy(pool);
    return 1;
}

static int test_benchmark_cache_locality(void) {
    hala_mem_benchmark_result_t result;

    fprintf(stderr, "  Testing sequential access...\n");
    hala_mem_benchmark_cache_locality(1024 * 1024, 64, &result);
    hala_mem_benchmark_dump(&result, "Cache Locality (stride=64)");

    fprintf(stderr, "  Testing random access...\n");
    hala_mem_benchmark_cache_locality(1024 * 1024, 4096, &result);
    hala_mem_benchmark_dump(&result, "Cache Locality (stride=4096)");

    return 1;
}

static int test_integration(void) {
    hala_advanced_memory_init();

    hala_page_pool_config_t page_config = hala_page_pool_config_default();
    page_config.initial_pages = 4;
    hala_page_pool_t* page_pool = hala_page_pool_create(&page_config);
    TEST_ASSERT(page_pool != NULL, "Page pool creation failed");

    hala_obj_pool_config_t obj_config = {
        .object_size = 256,
        .slab_capacity = 128,
        .max_slabs = 0,
        .alignment = 64,
        .zero_on_alloc = true,
        .name = "integration_pool"
    };
    hala_obj_pool_t* obj_pool = hala_obj_pool_create(&obj_config);
    TEST_ASSERT(obj_pool != NULL, "Object pool creation failed");

    hala_leak_tracker_t* tracker = hala_leak_tracker_create();
    TEST_ASSERT(tracker != NULL, "Leak tracker creation failed");

    void* page = hala_page_pool_acquire(page_pool);
    TEST_ASSERT(page != NULL, "Page acquisition failed");

    void* obj1 = hala_obj_pool_alloc(obj_pool);
    void* obj2 = hala_obj_pool_alloc(obj_pool);
    TEST_ASSERT(obj1 != NULL && obj2 != NULL, "Object allocation failed");

    hala_leak_tracker_record_alloc(tracker, obj1, 256, __FILE__, __LINE__, __func__);
    hala_leak_tracker_record_alloc(tracker, obj2, 256, __FILE__, __LINE__, __func__);

    hala_frag_stats_t stats;
    const hala_obj_pool_t* pools[] = { obj_pool };
    hala_frag_stats_capture(&stats, page_pool, pools, 1, NULL, tracker);
    hala_frag_stats_fprint(&stats);

    hala_leak_tracker_record_free(tracker, obj1);
    hala_obj_pool_free(obj_pool, obj1);
    hala_obj_pool_free(obj_pool, obj2);

    hala_page_pool_release(page_pool, page);

    size_t leaks = hala_leak_tracker_dump(tracker);
    TEST_ASSERT(leaks == 1, "Expected 1 leak");

    hala_leak_tracker_destroy(tracker);
    hala_obj_pool_destroy(obj_pool);
    hala_page_pool_destroy(page_pool);

    hala_advanced_memory_shutdown();
    return 1;
}

/* ================================================================
 *  Main Test Runner
 * ================================================================ */

int main(void) {
    int total = 0, passed = 0, failed = 0;

    fprintf(stderr, "=== HaLa Advanced Memory Management Test Suite ===\n\n");

    RUN_TEST(test_numa_allocator);
    RUN_TEST(test_refcount);
    RUN_TEST(test_shared_ptr);
    RUN_TEST(test_cache_allocator);
    RUN_TEST(test_simd_operations);
    RUN_TEST(test_prefetch);
    RUN_TEST(test_gpu_allocator);
    RUN_TEST(test_memory_pressure);
    RUN_TEST(test_memory_profiler);
    RUN_TEST(test_memory_heatmap);
    RUN_TEST(test_benchmark_alloc_free);
    RUN_TEST(test_benchmark_pool);
    RUN_TEST(test_benchmark_cache_locality);
    RUN_TEST(test_integration);

    fprintf(stderr, "\n=== Test Summary ===\n");
    fprintf(stderr, "Total:  %d\n", total);
    fprintf(stderr, "Passed: %d\n", passed);
    fprintf(stderr, "Failed: %d\n", failed);

    return failed > 0 ? 1 : 0;
}
