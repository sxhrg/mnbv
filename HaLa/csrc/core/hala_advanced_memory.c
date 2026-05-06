/**
 * hala_advanced_memory.c - Advanced Memory Management Implementation
 */
#define HALA_BUILDING
#include "hala_advanced_memory.h"
#include "hala_error_macros.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <time.h>

#ifdef HALA_WINDOWS
    #define WIN32_LEAN_AND_MEAN
    #include <windows.h>
    #include <intrin.h>
#else
    #include <pthread.h>
    #include <unistd.h>
    #include <sys/time.h>
    #ifdef __linux__
        #include <numa.h>
        #include <numaif.h>
    #endif
#endif

/* ================================================================
 *  Utility Functions
 * ================================================================ */

static uint64_t hala_get_time_us(void) {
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

static void hala_spin_lock(volatile int32_t* lock) {
#ifdef HALA_MSVC
    while (_InterlockedCompareExchange((long volatile*)lock, 1, 0) != 0) {
        YieldProcessor();
    }
#else
    int32_t expected = 0;
    while (!__atomic_compare_exchange_n(lock, &expected, 1, false,
                                        __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) {
        expected = 0;
    }
#endif
}

static void hala_spin_unlock(volatile int32_t* lock) {
#ifdef HALA_MSVC
    _InterlockedExchange((long volatile*)lock, 0);
#else
    __atomic_store_n(lock, 0, __ATOMIC_SEQ_CST);
#endif
}

/* ================================================================
 *  1. NUMA-Aware Allocator
 * ================================================================ */

#define MAX_NUMA_NODES 16

typedef struct {
    void* ptr;
    size_t size;
    int32_t node_id;
} hala_numa_allocation_t;

struct hala_numa_allocator {
    hala_numa_allocation_t* allocations;
    size_t allocation_count;
    size_t allocation_capacity;
    int32_t node_count;
    volatile int32_t lock;
};

HALA_EXPORT hala_numa_allocator_t* hala_numa_allocator_create(void) {
    hala_numa_allocator_t* alloc = (hala_numa_allocator_t*)hala_calloc(1, sizeof(*alloc));
    if (!alloc) return NULL;

    alloc->allocation_capacity = 1024;
    alloc->allocations = (hala_numa_allocation_t*)hala_calloc(
        alloc->allocation_capacity, sizeof(hala_numa_allocation_t));
    if (!alloc->allocations) {
        hala_free(alloc);
        return NULL;
    }

    alloc->node_count = hala_numa_get_node_count();
    return alloc;
}

HALA_EXPORT void hala_numa_allocator_destroy(hala_numa_allocator_t* alloc) {
    if (!alloc) return;

    for (size_t i = 0; i < alloc->allocation_count; i++) {
        if (alloc->allocations[i].ptr) {
            hala_free(alloc->allocations[i].ptr);
        }
    }
    hala_free(alloc->allocations);
    hala_free(alloc);
}

HALA_EXPORT void* hala_numa_alloc(hala_numa_allocator_t* alloc, size_t size,
                                   int32_t node_id, hala_numa_policy_t policy) {
    if (!alloc || size == 0) return NULL;

    void* ptr = NULL;

#ifdef __linux__
    if (numa_available() >= 0) {
        switch (policy) {
            case HALA_NUMA_POLICY_BIND:
                ptr = numa_alloc_onnode(size, node_id);
                break;
            case HALA_NUMA_POLICY_INTERLEAVE:
                ptr = numa_alloc_interleaved(size);
                break;
            case HALA_NUMA_POLICY_PREFERRED:
                ptr = numa_alloc_local(size);
                break;
            default:
                ptr = numa_alloc(size);
                break;
        }
    } else {
        ptr = hala_alloc(size);
    }
#else
    (void)node_id;
    (void)policy;
    ptr = hala_alloc(size);
#endif

    if (!ptr) return NULL;

    hala_spin_lock(&alloc->lock);
    if (alloc->allocation_count >= alloc->allocation_capacity) {
        size_t new_cap = alloc->allocation_capacity * 2;
        hala_numa_allocation_t* new_allocs = (hala_numa_allocation_t*)hala_realloc(
            alloc->allocations, new_cap * sizeof(hala_numa_allocation_t));
        if (new_allocs) {
            alloc->allocations = new_allocs;
            alloc->allocation_capacity = new_cap;
        }
    }

    if (alloc->allocation_count < alloc->allocation_capacity) {
        alloc->allocations[alloc->allocation_count].ptr = ptr;
        alloc->allocations[alloc->allocation_count].size = size;
        alloc->allocations[alloc->allocation_count].node_id = node_id;
        alloc->allocation_count++;
    }
    hala_spin_unlock(&alloc->lock);

    return ptr;
}

HALA_EXPORT void hala_numa_free(hala_numa_allocator_t* alloc, void* ptr) {
    if (!alloc || !ptr) return;

    hala_spin_lock(&alloc->lock);
    for (size_t i = 0; i < alloc->allocation_count; i++) {
        if (alloc->allocations[i].ptr == ptr) {
#ifdef __linux__
            if (numa_available() >= 0) {
                numa_free(ptr, alloc->allocations[i].size);
            } else {
                hala_free(ptr);
            }
#else
            hala_free(ptr);
#endif
            if (i < alloc->allocation_count - 1) {
                memmove(&alloc->allocations[i], &alloc->allocations[i + 1],
                       (alloc->allocation_count - i - 1) * sizeof(hala_numa_allocation_t));
            }
            alloc->allocation_count--;
            break;
        }
    }
    hala_spin_unlock(&alloc->lock);
}

HALA_EXPORT int32_t hala_numa_get_node_count(void) {
#ifdef __linux__
    if (numa_available() >= 0) {
        return numa_max_node() + 1;
    }
#endif
    return 1;
}

HALA_EXPORT int32_t hala_numa_get_current_node(void) {
#ifdef __linux__
    if (numa_available() >= 0) {
        return numa_node_of_cpu(sched_getcpu());
    }
#endif
    return 0;
}

HALA_EXPORT bool hala_numa_get_node_info(int32_t node_id, hala_numa_node_info_t* info) {
    if (!info) return false;
    memset(info, 0, sizeof(*info));

#ifdef __linux__
    if (numa_available() >= 0 && node_id >= 0 && node_id <= numa_max_node()) {
        info->node_id = node_id;
        long long free_mem;
        info->total_memory = (size_t)numa_node_size64(node_id, &free_mem);
        info->free_memory = (size_t)free_mem;

        for (int i = 0; i <= numa_max_node() && i < 16; i++) {
            info->distance[i] = (size_t)numa_distance(node_id, i);
        }
        return true;
    }
#else
    (void)node_id;
#endif
    return false;
}

/* ================================================================
 *  2. Reference Counting
 * ================================================================ */

struct hala_refcount {
    void* ptr;
    size_t size;
    volatile int64_t count;
    hala_destructor_fn destructor;
    void* user_data;
    volatile int32_t lock;
};

HALA_EXPORT hala_refcount_t* hala_refcount_create(void* ptr, size_t size,
                                                    hala_destructor_fn dtor,
                                                    void* user_data) {
    if (!ptr) return NULL;

    hala_refcount_t* rc = (hala_refcount_t*)hala_calloc(1, sizeof(*rc));
    if (!rc) return NULL;

    rc->ptr = ptr;
    rc->size = size;
    rc->count = 1;
    rc->destructor = dtor;
    rc->user_data = user_data;
    return rc;
}

HALA_EXPORT void hala_refcount_retain(hala_refcount_t* rc) {
    if (!rc) return;
#ifdef HALA_MSVC
    _InterlockedIncrement64((volatile __int64*)&rc->count);
#else
    __atomic_add_fetch(&rc->count, 1, __ATOMIC_SEQ_CST);
#endif
}

HALA_EXPORT void hala_refcount_release(hala_refcount_t* rc) {
    if (!rc) return;

    int64_t new_count;
#ifdef HALA_MSVC
    new_count = _InterlockedDecrement64((volatile __int64*)&rc->count);
#else
    new_count = __atomic_sub_fetch(&rc->count, 1, __ATOMIC_SEQ_CST);
#endif

    if (new_count == 0) {
        if (rc->destructor) {
            rc->destructor(rc->ptr, rc->user_data);
        } else {
            hala_free(rc->ptr);
        }
        hala_free(rc);
    }
}

HALA_EXPORT int64_t hala_refcount_get(const hala_refcount_t* rc) {
    if (!rc) return 0;
#ifdef HALA_MSVC
    return _InterlockedCompareExchange64((volatile __int64*)&rc->count, 0, 0);
#else
    return __atomic_load_n(&rc->count, __ATOMIC_SEQ_CST);
#endif
}

HALA_EXPORT void* hala_refcount_get_ptr(const hala_refcount_t* rc) {
    return rc ? rc->ptr : NULL;
}

HALA_EXPORT size_t hala_refcount_get_size(const hala_refcount_t* rc) {
    return rc ? rc->size : 0;
}

/* ================================================================
 *  3. Smart Pointer
 * ================================================================ */

HALA_EXPORT hala_shared_ptr_t hala_make_shared(size_t size, hala_destructor_fn dtor, void* user_data) {
    hala_shared_ptr_t sp = {NULL, NULL};

    void* ptr = hala_alloc(size);
    if (!ptr) return sp;

    sp.rc = hala_refcount_create(ptr, size, dtor, user_data);
    if (!sp.rc) {
        hala_free(ptr);
        return sp;
    }

    sp.ptr = ptr;
    return sp;
}

HALA_EXPORT hala_shared_ptr_t hala_shared_ptr_copy(const hala_shared_ptr_t* src) {
    hala_shared_ptr_t sp = {NULL, NULL};
    if (!src || !src->rc) return sp;

    hala_refcount_retain(src->rc);
    sp.rc = src->rc;
    sp.ptr = src->ptr;
    return sp;
}

HALA_EXPORT void hala_shared_ptr_reset(hala_shared_ptr_t* sp) {
    if (!sp) return;
    if (sp->rc) {
        hala_refcount_release(sp->rc);
        sp->rc = NULL;
        sp->ptr = NULL;
    }
}

HALA_EXPORT void* hala_shared_ptr_get(const hala_shared_ptr_t* sp) {
    return sp ? sp->ptr : NULL;
}

HALA_EXPORT int64_t hala_shared_ptr_use_count(const hala_shared_ptr_t* sp) {
    return sp ? hala_refcount_get(sp->rc) : 0;
}

/* ================================================================
 *  4. Cache-Optimized Allocator
 * ================================================================ */

struct hala_cache_allocator {
    size_t cache_line_size;
    hala_pool_t* pool;
};

HALA_EXPORT hala_cache_allocator_t* hala_cache_allocator_create(size_t cache_line_size) {
    hala_cache_allocator_t* alloc = (hala_cache_allocator_t*)hala_calloc(1, sizeof(*alloc));
    if (!alloc) return NULL;

    alloc->cache_line_size = cache_line_size > 0 ? cache_line_size : HALA_CACHE_LINE_SIZE;
    alloc->pool = hala_pool_create(1024 * 1024);
    if (!alloc->pool) {
        hala_free(alloc);
        return NULL;
    }

    return alloc;
}

HALA_EXPORT void hala_cache_allocator_destroy(hala_cache_allocator_t* alloc) {
    if (!alloc) return;
    if (alloc->pool) hala_pool_destroy(alloc->pool);
    hala_free(alloc);
}

HALA_EXPORT void* hala_cache_alloc_aligned(hala_cache_allocator_t* alloc, size_t size) {
    if (!alloc) return NULL;
    size_t aligned_size = (size + alloc->cache_line_size - 1) & ~(alloc->cache_line_size - 1);
    return hala_pool_alloc(alloc->pool, aligned_size);
}

HALA_EXPORT void hala_cache_free(hala_cache_allocator_t* alloc, void* ptr) {
    (void)alloc;
    (void)ptr;
}

HALA_EXPORT void hala_prefetch(const void* addr, hala_prefetch_hint_t hint) {
    if (!addr) return;

#if defined(__GNUC__) || defined(__clang__)
    switch (hint) {
        case HALA_PREFETCH_NTA:
            __builtin_prefetch(addr, 0, 0);
            break;
        case HALA_PREFETCH_T0:
            __builtin_prefetch(addr, 0, 3);
            break;
        case HALA_PREFETCH_T1:
            __builtin_prefetch(addr, 0, 2);
            break;
        case HALA_PREFETCH_T2:
            __builtin_prefetch(addr, 0, 1);
            break;
        default:
            break;
    }
#elif defined(_MSC_VER)
    switch (hint) {
        case HALA_PREFETCH_NTA:
            _mm_prefetch((const char*)addr, _MM_HINT_NTA);
            break;
        case HALA_PREFETCH_T0:
            _mm_prefetch((const char*)addr, _MM_HINT_T0);
            break;
        case HALA_PREFETCH_T1:
            _mm_prefetch((const char*)addr, _MM_HINT_T1);
            break;
        case HALA_PREFETCH_T2:
            _mm_prefetch((const char*)addr, _MM_HINT_T2);
            break;
        default:
            break;
    }
#else
    (void)hint;
#endif
}

HALA_EXPORT void hala_clflush(const void* addr) {
    if (!addr) return;
#if defined(__GNUC__) || defined(__clang__)
    __builtin_ia32_clflush(addr);
#elif defined(_MSC_VER)
    _mm_clflush(addr);
#endif
}

/* ================================================================
 *  5. SIMD-Optimized Memory Operations
 * ================================================================ */

HALA_EXPORT void hala_memcpy_simd(void* dst, const void* src, size_t size) {
    if (!dst || !src || size == 0) return;

#if defined(__AVX2__)
    size_t simd_size = size & ~31ULL;
    for (size_t i = 0; i < simd_size; i += 32) {
        __m256i data = _mm256_loadu_si256((const __m256i*)((const char*)src + i));
        _mm256_storeu_si256((__m256i*)((char*)dst + i), data);
    }
    memcpy((char*)dst + simd_size, (const char*)src + simd_size, size - simd_size);
#elif defined(__SSE2__)
    size_t simd_size = size & ~15ULL;
    for (size_t i = 0; i < simd_size; i += 16) {
        __m128i data = _mm_loadu_si128((const __m128i*)((const char*)src + i));
        _mm_storeu_si128((__m128i*)((char*)dst + i), data);
    }
    memcpy((char*)dst + simd_size, (const char*)src + simd_size, size - simd_size);
#else
    memcpy(dst, src, size);
#endif
}

HALA_EXPORT void hala_memset_simd(void* dst, int value, size_t size) {
    if (!dst || size == 0) return;

#if defined(__AVX2__)
    __m256i val = _mm256_set1_epi8((char)value);
    size_t simd_size = size & ~31ULL;
    for (size_t i = 0; i < simd_size; i += 32) {
        _mm256_storeu_si256((__m256i*)((char*)dst + i), val);
    }
    memset((char*)dst + simd_size, value, size - simd_size);
#elif defined(__SSE2__)
    __m128i val = _mm_set1_epi8((char)value);
    size_t simd_size = size & ~15ULL;
    for (size_t i = 0; i < simd_size; i += 16) {
        _mm_storeu_si128((__m128i*)((char*)dst + i), val);
    }
    memset((char*)dst + simd_size, value, size - simd_size);
#else
    memset(dst, value, size);
#endif
}

HALA_EXPORT int hala_memcmp_simd(const void* a, const void* b, size_t size) {
    if (!a || !b) return 0;

#if defined(__AVX2__)
    size_t simd_size = size & ~31ULL;
    for (size_t i = 0; i < simd_size; i += 32) {
        __m256i va = _mm256_loadu_si256((const __m256i*)((const char*)a + i));
        __m256i vb = _mm256_loadu_si256((const __m256i*)((const char*)b + i));
        __m256i cmp = _mm256_cmpeq_epi8(va, vb);
        int mask = _mm256_movemask_epi8(cmp);
        if (mask != -1) {
            return memcmp((const char*)a + i, (const char*)b + i, 32);
        }
    }
    return memcmp((const char*)a + simd_size, (const char*)b + simd_size, size - simd_size);
#elif defined(__SSE2__)
    size_t simd_size = size & ~15ULL;
    for (size_t i = 0; i < simd_size; i += 16) {
        __m128i va = _mm_loadu_si128((const __m128i*)((const char*)a + i));
        __m128i vb = _mm_loadu_si128((const __m128i*)((const char*)b + i));
        __m128i cmp = _mm_cmpeq_epi8(va, vb);
        int mask = _mm_movemask_epi8(cmp);
        if (mask != 0xFFFF) {
            return memcmp((const char*)a + i, (const char*)b + i, 16);
        }
    }
    return memcmp((const char*)a + simd_size, (const char*)b + simd_size, size - simd_size);
#else
    return memcmp(a, b, size);
#endif
}

HALA_EXPORT void hala_memzero_simd(void* dst, size_t size) {
    hala_memset_simd(dst, 0, size);
}

/* ================================================================
 *  6. GPU Memory Manager (Stub - requires CUDA/ROCm)
 * ================================================================ */

struct hala_gpu_allocator {
    int32_t device_id;
    size_t allocated_bytes;
};

HALA_EXPORT hala_gpu_allocator_t* hala_gpu_allocator_create(int32_t device_id) {
    hala_gpu_allocator_t* alloc = (hala_gpu_allocator_t*)hala_calloc(1, sizeof(*alloc));
    if (!alloc) return NULL;
    alloc->device_id = device_id;
    return alloc;
}

HALA_EXPORT void hala_gpu_allocator_destroy(hala_gpu_allocator_t* alloc) {
    if (alloc) hala_free(alloc);
}

HALA_EXPORT void* hala_gpu_alloc(hala_gpu_allocator_t* alloc, size_t size, hala_gpu_mem_type_t type) {
    if (!alloc || size == 0) return NULL;
    (void)type;
    void* ptr = hala_alloc(size);
    if (ptr) alloc->allocated_bytes += size;
    return ptr;
}

HALA_EXPORT void hala_gpu_free(hala_gpu_allocator_t* alloc, void* ptr) {
    if (!alloc || !ptr) return;
    hala_free(ptr);
}

HALA_EXPORT int hala_gpu_memcpy_h2d(hala_gpu_allocator_t* alloc, void* dst, const void* src, size_t size) {
    (void)alloc;
    if (!dst || !src) return -1;
    memcpy(dst, src, size);
    return 0;
}

HALA_EXPORT int hala_gpu_memcpy_d2h(hala_gpu_allocator_t* alloc, void* dst, const void* src, size_t size) {
    (void)alloc;
    if (!dst || !src) return -1;
    memcpy(dst, src, size);
    return 0;
}

HALA_EXPORT int hala_gpu_memcpy_d2d(hala_gpu_allocator_t* alloc, void* dst, const void* src, size_t size) {
    (void)alloc;
    if (!dst || !src) return -1;
    memcpy(dst, src, size);
    return 0;
}

HALA_EXPORT int hala_gpu_get_device_count(void) {
    return 0;
}

HALA_EXPORT bool hala_gpu_get_device_info(int32_t device_id, hala_gpu_info_t* info) {
    (void)device_id;
    if (info) memset(info, 0, sizeof(*info));
    return false;
}

/* ================================================================
 *  7. Memory Pressure Manager
 * ================================================================ */

#define MAX_PRESSURE_CALLBACKS 32

typedef struct {
    hala_mem_pressure_callback_t callback;
    void* user_data;
} hala_pressure_callback_entry_t;

struct hala_mem_pressure_mgr {
    hala_mem_pressure_level_t current_level;
    hala_pressure_callback_entry_t callbacks[MAX_PRESSURE_CALLBACKS];
    size_t callback_count;
    size_t total_memory;
    size_t available_memory;
    volatile int32_t lock;
};

HALA_EXPORT hala_mem_pressure_mgr_t* hala_mem_pressure_mgr_create(void) {
    hala_mem_pressure_mgr_t* mgr = (hala_mem_pressure_mgr_t*)hala_calloc(1, sizeof(*mgr));
    if (!mgr) return NULL;

#ifdef HALA_WINDOWS
    MEMORYSTATUSEX statex;
    statex.dwLength = sizeof(statex);
    if (GlobalMemoryStatusEx(&statex)) {
        mgr->total_memory = (size_t)statex.ullTotalPhys;
        mgr->available_memory = (size_t)statex.ullAvailPhys;
    }
#else
    long pages = sysconf(_SC_PHYS_PAGES);
    long page_size = sysconf(_SC_PAGE_SIZE);
    if (pages > 0 && page_size > 0) {
        mgr->total_memory = (size_t)pages * (size_t)page_size;
    }
    long avail_pages = sysconf(_SC_AVPHYS_PAGES);
    if (avail_pages > 0) {
        mgr->available_memory = (size_t)avail_pages * (size_t)page_size;
    }
#endif

    mgr->current_level = HALA_MEM_PRESSURE_NONE;
    return mgr;
}

HALA_EXPORT void hala_mem_pressure_mgr_destroy(hala_mem_pressure_mgr_t* mgr) {
    if (mgr) hala_free(mgr);
}

HALA_EXPORT void hala_mem_pressure_mgr_register_callback(hala_mem_pressure_mgr_t* mgr,
                                                          hala_mem_pressure_callback_t callback,
                                                          void* user_data) {
    if (!mgr || !callback) return;

    hala_spin_lock(&mgr->lock);
    if (mgr->callback_count < MAX_PRESSURE_CALLBACKS) {
        mgr->callbacks[mgr->callback_count].callback = callback;
        mgr->callbacks[mgr->callback_count].user_data = user_data;
        mgr->callback_count++;
    }
    hala_spin_unlock(&mgr->lock);
}

HALA_EXPORT hala_mem_pressure_level_t hala_mem_pressure_get_level(const hala_mem_pressure_mgr_t* mgr) {
    return mgr ? mgr->current_level : HALA_MEM_PRESSURE_NONE;
}

HALA_EXPORT void hala_mem_pressure_update(hala_mem_pressure_mgr_t* mgr) {
    if (!mgr) return;

#ifdef HALA_WINDOWS
    MEMORYSTATUSEX statex;
    statex.dwLength = sizeof(statex);
    if (GlobalMemoryStatusEx(&statex)) {
        mgr->available_memory = (size_t)statex.ullAvailPhys;
    }
#else
    long avail_pages = sysconf(_SC_AVPHYS_PAGES);
    long page_size = sysconf(_SC_PAGE_SIZE);
    if (avail_pages > 0 && page_size > 0) {
        mgr->available_memory = (size_t)avail_pages * (size_t)page_size;
    }
#endif

    double usage_ratio = 1.0 - ((double)mgr->available_memory / (double)mgr->total_memory);
    hala_mem_pressure_level_t new_level;

    if (usage_ratio >= 0.95) {
        new_level = HALA_MEM_PRESSURE_CRITICAL;
    } else if (usage_ratio >= 0.85) {
        new_level = HALA_MEM_PRESSURE_HIGH;
    } else if (usage_ratio >= 0.70) {
        new_level = HALA_MEM_PRESSURE_MEDIUM;
    } else if (usage_ratio >= 0.50) {
        new_level = HALA_MEM_PRESSURE_LOW;
    } else {
        new_level = HALA_MEM_PRESSURE_NONE;
    }

    if (new_level != mgr->current_level) {
        mgr->current_level = new_level;
        hala_spin_lock(&mgr->lock);
        for (size_t i = 0; i < mgr->callback_count; i++) {
            mgr->callbacks[i].callback(new_level, mgr->callbacks[i].user_data);
        }
        hala_spin_unlock(&mgr->lock);
    }
}

/* ================================================================
 *  8. Memory Profiler
 * ================================================================ */

struct hala_mem_profiler {
    hala_mem_snapshot_t* snapshots;
    size_t snapshot_count;
    size_t max_snapshots;
    size_t total_allocated;
    size_t total_freed;
    size_t peak_usage;
    size_t current_usage;
    size_t allocation_count;
    size_t free_count;
    volatile int32_t lock;
};

HALA_EXPORT hala_mem_profiler_t* hala_mem_profiler_create(size_t max_snapshots) {
    hala_mem_profiler_t* profiler = (hala_mem_profiler_t*)hala_calloc(1, sizeof(*profiler));
    if (!profiler) return NULL;

    profiler->max_snapshots = max_snapshots > 0 ? max_snapshots : 1000;
    profiler->snapshots = (hala_mem_snapshot_t*)hala_calloc(
        profiler->max_snapshots, sizeof(hala_mem_snapshot_t));
    if (!profiler->snapshots) {
        hala_free(profiler);
        return NULL;
    }

    return profiler;
}

HALA_EXPORT void hala_mem_profiler_destroy(hala_mem_profiler_t* profiler) {
    if (!profiler) return;
    if (profiler->snapshots) hala_free(profiler->snapshots);
    hala_free(profiler);
}

HALA_EXPORT void hala_mem_profiler_record_alloc(hala_mem_profiler_t* profiler, size_t size) {
    if (!profiler) return;

    hala_spin_lock(&profiler->lock);
    profiler->total_allocated += size;
    profiler->current_usage += size;
    profiler->allocation_count++;
    if (profiler->current_usage > profiler->peak_usage) {
        profiler->peak_usage = profiler->current_usage;
    }
    hala_spin_unlock(&profiler->lock);
}

HALA_EXPORT void hala_mem_profiler_record_free(hala_mem_profiler_t* profiler, size_t size) {
    if (!profiler) return;

    hala_spin_lock(&profiler->lock);
    profiler->total_freed += size;
    if (profiler->current_usage >= size) {
        profiler->current_usage -= size;
    }
    profiler->free_count++;
    hala_spin_unlock(&profiler->lock);
}

HALA_EXPORT void hala_mem_profiler_snapshot(hala_mem_profiler_t* profiler) {
    if (!profiler) return;

    hala_spin_lock(&profiler->lock);
    if (profiler->snapshot_count < profiler->max_snapshots) {
        hala_mem_snapshot_t* snap = &profiler->snapshots[profiler->snapshot_count++];
        snap->timestamp_us = hala_get_time_us();
        snap->total_allocated = profiler->total_allocated;
        snap->total_freed = profiler->total_freed;
        snap->peak_usage = profiler->peak_usage;
        snap->current_usage = profiler->current_usage;
        snap->allocation_count = profiler->allocation_count;
        snap->free_count = profiler->free_count;

        if (profiler->total_allocated > 0) {
            snap->fragmentation_ratio = 1.0 - ((double)profiler->current_usage /
                                               (double)profiler->total_allocated);
        }
    }
    hala_spin_unlock(&profiler->lock);
}

HALA_EXPORT size_t hala_mem_profiler_get_snapshot_count(const hala_mem_profiler_t* profiler) {
    return profiler ? profiler->snapshot_count : 0;
}

HALA_EXPORT const hala_mem_snapshot_t* hala_mem_profiler_get_snapshot(
    const hala_mem_profiler_t* profiler, size_t index) {
    if (!profiler || index >= profiler->snapshot_count) return NULL;
    return &profiler->snapshots[index];
}

HALA_EXPORT void hala_mem_profiler_dump(const hala_mem_profiler_t* profiler, const char* filename) {
    if (!profiler || !filename) return;

    FILE* f = fopen(filename, "w");
    if (!f) return;

    fprintf(f, "timestamp_us,total_allocated,total_freed,peak_usage,current_usage,"
               "allocation_count,free_count,fragmentation_ratio\n");

    for (size_t i = 0; i < profiler->snapshot_count; i++) {
        const hala_mem_snapshot_t* snap = &profiler->snapshots[i];
        fprintf(f, "%llu,%zu,%zu,%zu,%zu,%zu,%zu,%.4f\n",
                (unsigned long long)snap->timestamp_us,
                snap->total_allocated, snap->total_freed,
                snap->peak_usage, snap->current_usage,
                snap->allocation_count, snap->free_count,
                snap->fragmentation_ratio);
    }

    fclose(f);
}

/* ================================================================
 *  9. Memory Heatmap
 * ================================================================ */

HALA_EXPORT hala_mem_heatmap_t* hala_mem_heatmap_create(size_t bucket_size) {
    hala_mem_heatmap_t* heatmap = (hala_mem_heatmap_t*)hala_calloc(1, sizeof(*heatmap));
    if (!heatmap) return NULL;

    heatmap->bucket_size = bucket_size > 0 ? bucket_size : 4096;
    heatmap->start_time_us = hala_get_time_us();
    return heatmap;
}

HALA_EXPORT void hala_mem_heatmap_destroy(hala_mem_heatmap_t* heatmap) {
    if (heatmap) hala_free(heatmap);
}

HALA_EXPORT void hala_mem_heatmap_record_access(hala_mem_heatmap_t* heatmap, void* addr) {
    if (!heatmap || !addr) return;

    uintptr_t address = (uintptr_t)addr;
    size_t bucket = (address / heatmap->bucket_size) % HALA_HEATMAP_BUCKETS;
    heatmap->buckets[bucket]++;
    heatmap->total_accesses++;
}

HALA_EXPORT void hala_mem_heatmap_reset(hala_mem_heatmap_t* heatmap) {
    if (!heatmap) return;
    memset(heatmap->buckets, 0, sizeof(heatmap->buckets));
    heatmap->total_accesses = 0;
    heatmap->start_time_us = hala_get_time_us();
    heatmap->end_time_us = 0;
}

HALA_EXPORT void hala_mem_heatmap_dump(const hala_mem_heatmap_t* heatmap, const char* filename) {
    if (!heatmap || !filename) return;

    FILE* f = fopen(filename, "w");
    if (!f) return;

    fprintf(f, "bucket,accesses,percentage\n");
    for (size_t i = 0; i < HALA_HEATMAP_BUCKETS; i++) {
        double pct = heatmap->total_accesses > 0 ?
                     (100.0 * heatmap->buckets[i]) / heatmap->total_accesses : 0.0;
        fprintf(f, "%zu,%llu,%.4f\n", i,
                (unsigned long long)heatmap->buckets[i], pct);
    }

    fclose(f);
}

/* ================================================================
 *  10. Benchmark Suite
 * ================================================================ */

static int compare_uint64(const void* a, const void* b) {
    uint64_t va = *(const uint64_t*)a;
    uint64_t vb = *(const uint64_t*)b;
    if (va < vb) return -1;
    if (va > vb) return 1;
    return 0;
}

static void calculate_percentiles(uint64_t* latencies, size_t count,
                                   double* p50, double* p95, double* p99) {
    if (count == 0) {
        *p50 = *p95 = *p99 = 0.0;
        return;
    }

    qsort(latencies, count, sizeof(uint64_t), compare_uint64);
    *p50 = (double)latencies[count * 50 / 100];
    *p95 = (double)latencies[count * 95 / 100];
    *p99 = (double)latencies[count * 99 / 100];
}

HALA_EXPORT void hala_mem_benchmark_alloc_free(size_t size, size_t iterations,
                                                 hala_mem_benchmark_result_t* result) {
    if (!result || iterations == 0) return;
    memset(result, 0, sizeof(*result));

    uint64_t* latencies = (uint64_t*)hala_alloc(iterations * sizeof(uint64_t));
    if (!latencies) return;

    uint64_t start = hala_get_time_us();
    uint64_t alloc_time = 0;
    uint64_t free_time = 0;

    for (size_t i = 0; i < iterations; i++) {
        uint64_t t0 = hala_get_time_us();
        void* ptr = hala_alloc(size);
        uint64_t t1 = hala_get_time_us();
        if (ptr) hala_free(ptr);
        uint64_t t2 = hala_get_time_us();

        alloc_time += (t1 - t0);
        free_time += (t2 - t1);
        latencies[i] = t2 - t0;
    }

    uint64_t end = hala_get_time_us();
    uint64_t total_time = end - start;

    result->alloc_time_ms = alloc_time / 1000.0;
    result->free_time_ms = free_time / 1000.0;
    result->total_time_ms = total_time / 1000.0;
    result->operations_per_second = (size_t)((iterations * 1000000.0) / total_time);
    result->bytes_per_second = (size_t)((iterations * size * 1000000.0) / total_time);
    result->avg_latency_us = (double)total_time / iterations;

    calculate_percentiles(latencies, iterations,
                         &result->p50_latency_us,
                         &result->p95_latency_us,
                         &result->p99_latency_us);

    hala_free(latencies);
}

HALA_EXPORT void hala_mem_benchmark_pool(hala_obj_pool_t* pool, size_t iterations,
                                          hala_mem_benchmark_result_t* result) {
    if (!pool || !result || iterations == 0) return;
    memset(result, 0, sizeof(*result));

    uint64_t* latencies = (uint64_t*)hala_alloc(iterations * sizeof(uint64_t));
    if (!latencies) return;

    uint64_t start = hala_get_time_us();
    uint64_t alloc_time = 0;
    uint64_t free_time = 0;

    for (size_t i = 0; i < iterations; i++) {
        uint64_t t0 = hala_get_time_us();
        void* ptr = hala_obj_pool_alloc(pool);
        uint64_t t1 = hala_get_time_us();
        if (ptr) hala_obj_pool_free(pool, ptr);
        uint64_t t2 = hala_get_time_us();

        alloc_time += (t1 - t0);
        free_time += (t2 - t1);
        latencies[i] = t2 - t0;
    }

    uint64_t end = hala_get_time_us();
    uint64_t total_time = end - start;

    result->alloc_time_ms = alloc_time / 1000.0;
    result->free_time_ms = free_time / 1000.0;
    result->total_time_ms = total_time / 1000.0;
    result->operations_per_second = (size_t)((iterations * 1000000.0) / total_time);
    result->avg_latency_us = (double)total_time / iterations;

    calculate_percentiles(latencies, iterations,
                         &result->p50_latency_us,
                         &result->p95_latency_us,
                         &result->p99_latency_us);

    hala_free(latencies);
}

HALA_EXPORT void hala_mem_benchmark_cache_locality(size_t size, size_t stride,
                                                     hala_mem_benchmark_result_t* result) {
    if (!result || size == 0) return;
    memset(result, 0, sizeof(*result));

    char* buffer = (char*)hala_alloc(size);
    if (!buffer) return;

    memset(buffer, 0, size);

    uint64_t start = hala_get_time_us();
    volatile char sum = 0;
    size_t iterations = 0;

    for (size_t i = 0; i < size; i += stride) {
        sum += buffer[i];
        iterations++;
    }

    uint64_t end = hala_get_time_us();
    uint64_t total_time = end - start;

    result->total_time_ms = total_time / 1000.0;
    result->operations_per_second = (size_t)((iterations * 1000000.0) / total_time);
    result->bytes_per_second = (size_t)((size * 1000000.0) / total_time);
    result->avg_latency_us = (double)total_time / iterations;

    hala_free(buffer);
}

HALA_EXPORT void hala_mem_benchmark_dump(const hala_mem_benchmark_result_t* result, const char* name) {
    if (!result || !name) return;

    fprintf(stderr, "=== Memory Benchmark: %s ===\n", name);
    fprintf(stderr, "Alloc time:    %.3f ms\n", result->alloc_time_ms);
    fprintf(stderr, "Free time:     %.3f ms\n", result->free_time_ms);
    fprintf(stderr, "Total time:    %.3f ms\n", result->total_time_ms);
    fprintf(stderr, "Ops/sec:       %zu\n", result->operations_per_second);
    fprintf(stderr, "Bytes/sec:     %zu\n", result->bytes_per_second);
    fprintf(stderr, "Avg latency:   %.3f us\n", result->avg_latency_us);
    fprintf(stderr, "P50 latency:   %.3f us\n", result->p50_latency_us);
    fprintf(stderr, "P95 latency:   %.3f us\n", result->p95_latency_us);
    fprintf(stderr, "P99 latency:   %.3f us\n", result->p99_latency_us);
}

/* ================================================================
 *  11. Advanced Memory Subsystem Init/Shutdown
 * ================================================================ */

static int g_advanced_memory_initialized = 0;

HALA_EXPORT void hala_advanced_memory_init(void) {
    if (g_advanced_memory_initialized) return;
    hala_mempool_init();
    g_advanced_memory_initialized = 1;
}

HALA_EXPORT void hala_advanced_memory_shutdown(void) {
    if (!g_advanced_memory_initialized) return;
    hala_mempool_shutdown();
    g_advanced_memory_initialized = 0;
}
