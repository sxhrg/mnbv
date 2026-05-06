/**
 * hala_advanced_memory.h - Advanced Memory Management System
 *
 * Features:
 * - Custom allocators with NUMA awareness
 * - SIMD-optimized memory operations
 * - Reference counting and smart pointers
 * - Cache-friendly data layouts
 * - GPU memory management
 * - Performance monitoring and profiling
 */
#ifndef HALA_ADVANCED_MEMORY_H
#define HALA_ADVANCED_MEMORY_H

#include "hala_memory.h"
#include "hala_mempool.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================
 *  1. NUMA-Aware Allocator
 * ================================================================ */

typedef enum {
    HALA_NUMA_POLICY_DEFAULT = 0,
    HALA_NUMA_POLICY_BIND,
    HALA_NUMA_POLICY_INTERLEAVE,
    HALA_NUMA_POLICY_PREFERRED
} hala_numa_policy_t;

typedef struct {
    int32_t node_id;
    size_t total_memory;
    size_t free_memory;
    size_t distance[16];
    uint32_t cpu_mask;
} hala_numa_node_info_t;

typedef struct hala_numa_allocator hala_numa_allocator_t;

HALA_EXPORT hala_numa_allocator_t* hala_numa_allocator_create(void);
HALA_EXPORT void hala_numa_allocator_destroy(hala_numa_allocator_t* alloc);
HALA_EXPORT void* hala_numa_alloc(hala_numa_allocator_t* alloc, size_t size,
                                   int32_t node_id, hala_numa_policy_t policy);
HALA_EXPORT void hala_numa_free(hala_numa_allocator_t* alloc, void* ptr);
HALA_EXPORT int32_t hala_numa_get_node_count(void);
HALA_EXPORT int32_t hala_numa_get_current_node(void);
HALA_EXPORT bool hala_numa_get_node_info(int32_t node_id, hala_numa_node_info_t* info);

/* ================================================================
 *  2. Reference Counting
 * ================================================================ */

typedef struct hala_refcount hala_refcount_t;
typedef void (*hala_destructor_fn)(void* ptr, void* user_data);

HALA_EXPORT hala_refcount_t* hala_refcount_create(void* ptr, size_t size,
                                                    hala_destructor_fn dtor,
                                                    void* user_data);
HALA_EXPORT void hala_refcount_retain(hala_refcount_t* rc);
HALA_EXPORT void hala_refcount_release(hala_refcount_t* rc);
HALA_EXPORT int64_t hala_refcount_get(const hala_refcount_t* rc);
HALA_EXPORT void* hala_refcount_get_ptr(const hala_refcount_t* rc);
HALA_EXPORT size_t hala_refcount_get_size(const hala_refcount_t* rc);

/* ================================================================
 *  3. Smart Pointer (C-style)
 * ================================================================ */

typedef struct {
    hala_refcount_t* rc;
    void* ptr;
} hala_shared_ptr_t;

HALA_EXPORT hala_shared_ptr_t hala_make_shared(size_t size, hala_destructor_fn dtor, void* user_data);
HALA_EXPORT hala_shared_ptr_t hala_shared_ptr_copy(const hala_shared_ptr_t* src);
HALA_EXPORT void hala_shared_ptr_reset(hala_shared_ptr_t* sp);
HALA_EXPORT void* hala_shared_ptr_get(const hala_shared_ptr_t* sp);
HALA_EXPORT int64_t hala_shared_ptr_use_count(const hala_shared_ptr_t* sp);

/* ================================================================
 *  4. Cache-Optimized Allocator
 * ================================================================ */

#define HALA_CACHE_LINE_SIZE 64

typedef enum {
    HALA_PREFETCH_NONE = 0,
    HALA_PREFETCH_NTA,
    HALA_PREFETCH_T0,
    HALA_PREFETCH_T1,
    HALA_PREFETCH_T2
} hala_prefetch_hint_t;

typedef struct hala_cache_allocator hala_cache_allocator_t;

HALA_EXPORT hala_cache_allocator_t* hala_cache_allocator_create(size_t cache_line_size);
HALA_EXPORT void hala_cache_allocator_destroy(hala_cache_allocator_t* alloc);
HALA_EXPORT void* hala_cache_alloc_aligned(hala_cache_allocator_t* alloc, size_t size);
HALA_EXPORT void hala_cache_free(hala_cache_allocator_t* alloc, void* ptr);
HALA_EXPORT void hala_prefetch(const void* addr, hala_prefetch_hint_t hint);
HALA_EXPORT void hala_clflush(const void* addr);

/* ================================================================
 *  5. SIMD-Optimized Memory Operations
 * ================================================================ */

HALA_EXPORT void hala_memcpy_simd(void* dst, const void* src, size_t size);
HALA_EXPORT void hala_memset_simd(void* dst, int value, size_t size);
HALA_EXPORT int hala_memcmp_simd(const void* a, const void* b, size_t size);
HALA_EXPORT void hala_memzero_simd(void* dst, size_t size);

/* ================================================================
 *  6. GPU Memory Manager
 * ================================================================ */

typedef enum {
    HALA_GPU_MEM_DEVICE = 0,
    HALA_GPU_MEM_HOST,
    HALA_GPU_MEM_UNIFIED,
    HALA_GPU_MEM_MANAGED
} hala_gpu_mem_type_t;

typedef struct {
    int32_t device_id;
    size_t total_memory;
    size_t free_memory;
    size_t allocated_memory;
    uint32_t compute_capability_major;
    uint32_t compute_capability_minor;
    bool unified_memory_supported;
} hala_gpu_info_t;

typedef struct hala_gpu_allocator hala_gpu_allocator_t;

HALA_EXPORT hala_gpu_allocator_t* hala_gpu_allocator_create(int32_t device_id);
HALA_EXPORT void hala_gpu_allocator_destroy(hala_gpu_allocator_t* alloc);
HALA_EXPORT void* hala_gpu_alloc(hala_gpu_allocator_t* alloc, size_t size, hala_gpu_mem_type_t type);
HALA_EXPORT void hala_gpu_free(hala_gpu_allocator_t* alloc, void* ptr);
HALA_EXPORT int hala_gpu_memcpy_h2d(hala_gpu_allocator_t* alloc, void* dst, const void* src, size_t size);
HALA_EXPORT int hala_gpu_memcpy_d2h(hala_gpu_allocator_t* alloc, void* dst, const void* src, size_t size);
HALA_EXPORT int hala_gpu_memcpy_d2d(hala_gpu_allocator_t* alloc, void* dst, const void* src, size_t size);
HALA_EXPORT int hala_gpu_get_device_count(void);
HALA_EXPORT bool hala_gpu_get_device_info(int32_t device_id, hala_gpu_info_t* info);

/* ================================================================
 *  7. Memory Pressure Manager
 * ================================================================ */

typedef enum {
    HALA_MEM_PRESSURE_NONE = 0,
    HALA_MEM_PRESSURE_LOW,
    HALA_MEM_PRESSURE_MEDIUM,
    HALA_MEM_PRESSURE_HIGH,
    HALA_MEM_PRESSURE_CRITICAL
} hala_mem_pressure_level_t;

typedef void (*hala_mem_pressure_callback_t)(hala_mem_pressure_level_t level, void* user_data);

typedef struct hala_mem_pressure_mgr hala_mem_pressure_mgr_t;

HALA_EXPORT hala_mem_pressure_mgr_t* hala_mem_pressure_mgr_create(void);
HALA_EXPORT void hala_mem_pressure_mgr_destroy(hala_mem_pressure_mgr_t* mgr);
HALA_EXPORT void hala_mem_pressure_mgr_register_callback(hala_mem_pressure_mgr_t* mgr,
                                                          hala_mem_pressure_callback_t callback,
                                                          void* user_data);
HALA_EXPORT hala_mem_pressure_level_t hala_mem_pressure_get_level(const hala_mem_pressure_mgr_t* mgr);
HALA_EXPORT void hala_mem_pressure_update(hala_mem_pressure_mgr_t* mgr);

/* ================================================================
 *  8. Memory Profiler
 * ================================================================ */

typedef struct {
    uint64_t timestamp_us;
    size_t total_allocated;
    size_t total_freed;
    size_t peak_usage;
    size_t current_usage;
    size_t allocation_count;
    size_t free_count;
    double fragmentation_ratio;
} hala_mem_snapshot_t;

typedef struct hala_mem_profiler hala_mem_profiler_t;

HALA_EXPORT hala_mem_profiler_t* hala_mem_profiler_create(size_t max_snapshots);
HALA_EXPORT void hala_mem_profiler_destroy(hala_mem_profiler_t* profiler);
HALA_EXPORT void hala_mem_profiler_record_alloc(hala_mem_profiler_t* profiler, size_t size);
HALA_EXPORT void hala_mem_profiler_record_free(hala_mem_profiler_t* profiler, size_t size);
HALA_EXPORT void hala_mem_profiler_snapshot(hala_mem_profiler_t* profiler);
HALA_EXPORT size_t hala_mem_profiler_get_snapshot_count(const hala_mem_profiler_t* profiler);
HALA_EXPORT const hala_mem_snapshot_t* hala_mem_profiler_get_snapshot(const hala_mem_profiler_t* profiler, size_t index);
HALA_EXPORT void hala_mem_profiler_dump(const hala_mem_profiler_t* profiler, const char* filename);

/* ================================================================
 *  9. Memory Heatmap
 * ================================================================ */

#define HALA_HEATMAP_BUCKETS 256

typedef struct {
    size_t bucket_size;
    uint64_t buckets[HALA_HEATMAP_BUCKETS];
    size_t total_accesses;
    uint64_t start_time_us;
    uint64_t end_time_us;
} hala_mem_heatmap_t;

HALA_EXPORT hala_mem_heatmap_t* hala_mem_heatmap_create(size_t bucket_size);
HALA_EXPORT void hala_mem_heatmap_destroy(hala_mem_heatmap_t* heatmap);
HALA_EXPORT void hala_mem_heatmap_record_access(hala_mem_heatmap_t* heatmap, void* addr);
HALA_EXPORT void hala_mem_heatmap_reset(hala_mem_heatmap_t* heatmap);
HALA_EXPORT void hala_mem_heatmap_dump(const hala_mem_heatmap_t* heatmap, const char* filename);

/* ================================================================
 *  10. Benchmark Suite
 * ================================================================ */

typedef struct {
    double alloc_time_ms;
    double free_time_ms;
    double total_time_ms;
    size_t operations_per_second;
    size_t bytes_per_second;
    double avg_latency_us;
    double p50_latency_us;
    double p95_latency_us;
    double p99_latency_us;
} hala_mem_benchmark_result_t;

HALA_EXPORT void hala_mem_benchmark_alloc_free(size_t size, size_t iterations,
                                                 hala_mem_benchmark_result_t* result);
HALA_EXPORT void hala_mem_benchmark_pool(hala_obj_pool_t* pool, size_t iterations,
                                          hala_mem_benchmark_result_t* result);
HALA_EXPORT void hala_mem_benchmark_cache_locality(size_t size, size_t stride,
                                                     hala_mem_benchmark_result_t* result);
HALA_EXPORT void hala_mem_benchmark_dump(const hala_mem_benchmark_result_t* result, const char* name);

/* ================================================================
 *  11. Advanced Memory Subsystem Init/Shutdown
 * ================================================================ */

HALA_EXPORT void hala_advanced_memory_init(void);
HALA_EXPORT void hala_advanced_memory_shutdown(void);

#ifdef __cplusplus
}
#endif

#endif /* HALA_ADVANCED_MEMORY_H */
