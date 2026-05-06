/**
 * hala_memory_bench.c - Memory Management Performance Benchmarks
 */
#include "hala_advanced_memory.h"
#include "hala_mempool.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef HALA_WINDOWS
    #include <windows.h>
#else
    #include <sys/time.h>
#endif

/* ================================================================
 *  Benchmark Utilities
 * ================================================================ */

static uint64_t get_time_us(void) {
#ifdef HALA_WINDOWS
    LARGE_INTEGER freq, counter;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&counter);
    return (uint64_t)((counter.QuadPart * 1000000) / freq.QuadPart);
#else
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000 + (uint64_t)tv.tv_usec;
#endif
}

static void print_separator(void) {
    fprintf(stderr, "================================================================\n");
}

static void print_result(const char* name, size_t iterations, uint64_t time_us) {
    double time_ms = time_us / 1000.0;
    double ops_per_sec = (iterations * 1000000.0) / time_us;
    double ns_per_op = (double)time_us * 1000.0 / iterations;

    fprintf(stderr, "%-30s: %8.2f ms | %10.0f ops/s | %8.2f ns/op\n",
            name, time_ms, ops_per_sec, ns_per_op);
}

/* ================================================================
 *  Allocation Benchmarks
 * ================================================================ */

static void bench_malloc_free(size_t size, size_t iterations) {
    uint64_t start = get_time_us();

    for (size_t i = 0; i < iterations; i++) {
        void* ptr = malloc(size);
        if (ptr) free(ptr);
    }

    uint64_t end = get_time_us();
    print_result("malloc/free", iterations, end - start);
}

static void bench_hala_alloc_free(size_t size, size_t iterations) {
    uint64_t start = get_time_us();

    for (size_t i = 0; i < iterations; i++) {
        void* ptr = hala_alloc(size);
        if (ptr) hala_free(ptr);
    }

    uint64_t end = get_time_us();
    print_result("hala_alloc/free", iterations, end - start);
}

static void bench_pool_alloc_free(size_t size, size_t iterations) {
    hala_obj_pool_config_t config = {
        .object_size = size,
        .slab_capacity = 256,
        .max_slabs = 0,
        .alignment = 64,
        .zero_on_alloc = false,
        .name = "bench_pool"
    };

    hala_obj_pool_t* pool = hala_obj_pool_create(&config);
    if (!pool) return;

    uint64_t start = get_time_us();

    for (size_t i = 0; i < iterations; i++) {
        void* ptr = hala_obj_pool_alloc(pool);
        if (ptr) hala_obj_pool_free(pool, ptr);
    }

    uint64_t end = get_time_us();
    print_result("pool_alloc/free", iterations, end - start);

    hala_obj_pool_destroy(pool);
}

static void bench_arena_alloc(size_t size, size_t iterations) {
    hala_arena_t* arena = hala_arena_create(1024 * 1024);
    if (!arena) return;

    uint64_t start = get_time_us();

    for (size_t i = 0; i < iterations; i++) {
        void* ptr = hala_arena_alloc(arena, size);
        (void)ptr;
    }

    uint64_t end = get_time_us();
    print_result("arena_alloc", iterations, end - start);

    hala_arena_destroy(arena);
}

static void bench_page_pool(size_t iterations) {
    hala_page_pool_config_t config = hala_page_pool_config_default();
    config.initial_pages = 4;

    hala_page_pool_t* pool = hala_page_pool_create(&config);
    if (!pool) return;

    uint64_t start = get_time_us();

    for (size_t i = 0; i < iterations; i++) {
        void* page = hala_page_pool_acquire(pool);
        if (page) hala_page_pool_release(pool, page);
    }

    uint64_t end = get_time_us();
    print_result("page_pool_acquire/release", iterations, end - start);

    hala_page_pool_destroy(pool);
}

/* ================================================================
 *  Memory Operation Benchmarks
 * ================================================================ */

static void bench_memcpy_std(size_t size, size_t iterations) {
    void* src = hala_alloc(size);
    void* dst = hala_alloc(size);
    if (!src || !dst) return;

    memset(src, 0xAA, size);

    uint64_t start = get_time_us();

    for (size_t i = 0; i < iterations; i++) {
        memcpy(dst, src, size);
    }

    uint64_t end = get_time_us();
    print_result("memcpy (std)", iterations, end - start);

    hala_free(src);
    hala_free(dst);
}

static void bench_memcpy_simd(size_t size, size_t iterations) {
    void* src = hala_alloc(size);
    void* dst = hala_alloc(size);
    if (!src || !dst) return;

    memset(src, 0xAA, size);

    uint64_t start = get_time_us();

    for (size_t i = 0; i < iterations; i++) {
        hala_memcpy_simd(dst, src, size);
    }

    uint64_t end = get_time_us();
    print_result("memcpy (SIMD)", iterations, end - start);

    hala_free(src);
    hala_free(dst);
}

static void bench_memset_std(size_t size, size_t iterations) {
    void* buffer = hala_alloc(size);
    if (!buffer) return;

    uint64_t start = get_time_us();

    for (size_t i = 0; i < iterations; i++) {
        memset(buffer, 0xFF, size);
    }

    uint64_t end = get_time_us();
    print_result("memset (std)", iterations, end - start);

    hala_free(buffer);
}

static void bench_memset_simd(size_t size, size_t iterations) {
    void* buffer = hala_alloc(size);
    if (!buffer) return;

    uint64_t start = get_time_us();

    for (size_t i = 0; i < iterations; i++) {
        hala_memset_simd(buffer, 0xFF, size);
    }

    uint64_t end = get_time_us();
    print_result("memset (SIMD)", iterations, end - start);

    hala_free(buffer);
}

/* ================================================================
 *  Cache Locality Benchmarks
 * ================================================================ */

static void bench_sequential_access(size_t size, size_t iterations) {
    char* buffer = (char*)hala_alloc(size);
    if (!buffer) return;

    memset(buffer, 0, size);

    uint64_t start = get_time_us();

    for (size_t iter = 0; iter < iterations; iter++) {
        volatile char sum = 0;
        for (size_t i = 0; i < size; i += 64) {
            sum += buffer[i];
        }
    }

    uint64_t end = get_time_us();
    print_result("sequential access (64B)", iterations, end - start);

    hala_free(buffer);
}

static void bench_random_access(size_t size, size_t iterations) {
    char* buffer = (char*)hala_alloc(size);
    if (!buffer) return;

    memset(buffer, 0, size);

    uint64_t start = get_time_us();

    for (size_t iter = 0; iter < iterations; iter++) {
        volatile char sum = 0;
        for (size_t i = 0; i < size; i += 4096) {
            sum += buffer[i];
        }
    }

    uint64_t end = get_time_us();
    print_result("random access (4KB)", iterations, end - start);

    hala_free(buffer);
}

static void bench_prefetch_impact(size_t size, size_t iterations) {
    char* buffer = (char*)hala_alloc(size);
    if (!buffer) return;

    memset(buffer, 0, size);

    uint64_t start = get_time_us();

    for (size_t iter = 0; iter < iterations; iter++) {
        volatile char sum = 0;
        for (size_t i = 0; i < size; i += 64) {
            if (i + 128 < size) {
                hala_prefetch(buffer + i + 128, HALA_PREFETCH_T0);
            }
            sum += buffer[i];
        }
    }

    uint64_t end = get_time_us();
    print_result("with prefetch", iterations, end - start);

    hala_free(buffer);
}

/* ================================================================
 *  Reference Counting Benchmarks
 * ================================================================ */

static void bench_refcount_ops(size_t iterations) {
    void* data = hala_alloc(1024);
    if (!data) return;

    hala_refcount_t* rc = hala_refcount_create(data, 1024, NULL, NULL);
    if (!rc) {
        hala_free(data);
        return;
    }

    uint64_t start = get_time_us();

    for (size_t i = 0; i < iterations; i++) {
        hala_refcount_retain(rc);
        hala_refcount_release(rc);
    }

    uint64_t end = get_time_us();
    print_result("refcount retain/release", iterations, end - start);

    hala_refcount_release(rc);
}

static void bench_shared_ptr_ops(size_t iterations) {
    uint64_t start = get_time_us();

    for (size_t i = 0; i < iterations; i++) {
        hala_shared_ptr_t sp1 = hala_make_shared(1024, NULL, NULL);
        hala_shared_ptr_t sp2 = hala_shared_ptr_copy(&sp1);
        hala_shared_ptr_reset(&sp2);
        hala_shared_ptr_reset(&sp1);
    }

    uint64_t end = get_time_us();
    print_result("shared_ptr create/copy/reset", iterations, end - start);
}

/* ================================================================
 *  NUMA Benchmarks
 * ================================================================ */

static void bench_numa_alloc(size_t size, size_t iterations) {
    hala_numa_allocator_t* alloc = hala_numa_allocator_create();
    if (!alloc) return;

    uint64_t start = get_time_us();

    for (size_t i = 0; i < iterations; i++) {
        void* ptr = hala_numa_alloc(alloc, size, 0, HALA_NUMA_POLICY_DEFAULT);
        if (ptr) hala_numa_free(alloc, ptr);
    }

    uint64_t end = get_time_us();
    print_result("numa_alloc/free", iterations, end - start);

    hala_numa_allocator_destroy(alloc);
}

/* ================================================================
 *  Stress Tests
 * ================================================================ */

static void stress_test_mixed_sizes(size_t iterations) {
    size_t sizes[] = {16, 32, 64, 128, 256, 512, 1024, 2048, 4096};
    size_t num_sizes = sizeof(sizes) / sizeof(sizes[0]);

    uint64_t start = get_time_us();

    for (size_t i = 0; i < iterations; i++) {
        size_t size = sizes[i % num_sizes];
        void* ptr = hala_alloc(size);
        if (ptr) {
            memset(ptr, 0, size);
            hala_free(ptr);
        }
    }

    uint64_t end = get_time_us();
    print_result("mixed sizes stress", iterations, end - start);
}

static void stress_test_fragmentation(size_t iterations) {
    void** ptrs = (void**)malloc(iterations * sizeof(void*));
    if (!ptrs) return;

    uint64_t start = get_time_us();

    for (size_t i = 0; i < iterations; i++) {
        ptrs[i] = hala_alloc((i % 10 + 1) * 64);
    }

    for (size_t i = 0; i < iterations; i += 2) {
        if (ptrs[i]) hala_free(ptrs[i]);
    }

    for (size_t i = 0; i < iterations; i += 2) {
        ptrs[i] = hala_alloc((i % 10 + 1) * 64);
    }

    for (size_t i = 0; i < iterations; i++) {
        if (ptrs[i]) hala_free(ptrs[i]);
    }

    uint64_t end = get_time_us();
    print_result("fragmentation stress", iterations, end - start);

    free(ptrs);
}

/* ================================================================
 *  Main Benchmark Runner
 * ================================================================ */

int main(void) {
    fprintf(stderr, "=== HaLa Memory Management Benchmarks ===\n\n");

    hala_advanced_memory_init();

    print_separator();
    fprintf(stderr, "Allocation Benchmarks (64 bytes, 100k iterations)\n");
    print_separator();
    bench_malloc_free(64, 100000);
    bench_hala_alloc_free(64, 100000);
    bench_pool_alloc_free(64, 100000);
    bench_arena_alloc(64, 100000);
    bench_page_pool(10000);

    print_separator();
    fprintf(stderr, "Allocation Benchmarks (1KB, 50k iterations)\n");
    print_separator();
    bench_malloc_free(1024, 50000);
    bench_hala_alloc_free(1024, 50000);
    bench_pool_alloc_free(1024, 50000);
    bench_arena_alloc(1024, 50000);

    print_separator();
    fprintf(stderr, "Memory Operations (4KB, 10k iterations)\n");
    print_separator();
    bench_memcpy_std(4096, 10000);
    bench_memcpy_simd(4096, 10000);
    bench_memset_std(4096, 10000);
    bench_memset_simd(4096, 10000);

    print_separator();
    fprintf(stderr, "Memory Operations (1MB, 1k iterations)\n");
    print_separator();
    bench_memcpy_std(1024*1024, 1000);
    bench_memcpy_simd(1024*1024, 1000);
    bench_memset_std(1024*1024, 1000);
    bench_memset_simd(1024*1024, 1000);

    print_separator();
    fprintf(stderr, "Cache Locality (1MB, 1k iterations)\n");
    print_separator();
    bench_sequential_access(1024*1024, 1000);
    bench_random_access(1024*1024, 1000);
    bench_prefetch_impact(1024*1024, 1000);

    print_separator();
    fprintf(stderr, "Reference Counting (100k iterations)\n");
    print_separator();
    bench_refcount_ops(100000);
    bench_shared_ptr_ops(10000);

    print_separator();
    fprintf(stderr, "NUMA Operations (1KB, 10k iterations)\n");
    print_separator();
    bench_numa_alloc(1024, 10000);

    print_separator();
    fprintf(stderr, "Stress Tests\n");
    print_separator();
    stress_test_mixed_sizes(50000);
    stress_test_fragmentation(10000);

    print_separator();
    fprintf(stderr, "Memory Statistics\n");
    print_separator();
    hala_mem_stats_t stats = hala_mem_get_stats();
    fprintf(stderr, "Total allocations:   %lld\n", (long long)stats.alloc_count);
    fprintf(stderr, "Total frees:         %lld\n", (long long)stats.free_count);
    fprintf(stderr, "Current usage:       %lld bytes\n", (long long)stats.bytes_allocated);
    fprintf(stderr, "Peak usage:          %lld bytes\n", (long long)stats.peak_bytes);

    hala_advanced_memory_shutdown();

    fprintf(stderr, "\n=== Benchmarks Complete ===\n");
    return 0;
}
