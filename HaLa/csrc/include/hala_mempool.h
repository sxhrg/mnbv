/**
 * hala_mempool.h - Unified Memory Allocation & Object Pool
 *
 * Document: HaLa-PLAN-02, Topic 03
 * Frozen assets: page pool, object pool, device lease,
 *                leak record, fragmentation stats.
 *
 * CPU small objects, large arrays, cross-thread caches and
 * cross-device buffers all share a single lifecycle & tracking
 * mechanism.  No high-frequency path may introduce a private
 * allocator, private pooler or unobservable VRAM cache.
 *
 * Upstream: runtime, ABI rules
 * Downstream: containers, task scheduler, GPU path, log buffers
 */
#ifndef HALA_MEMPOOL_H
#define HALA_MEMPOOL_H

#include "hala_platform.h"
#include "hala_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ════════════════════════════════════════════════════════════════════
 *  1. Page Pool (large-block allocator)
 *
 *  Manages large aligned memory pages (default 2 MB).
 *  Used as the backing store for arena allocators, large arrays,
 *  and GPU staging buffers.  Supports commit/decommit on Windows.
 * ════════════════════════════════════════════════════════════════════ */

/** Page pool configuration. */
typedef struct {
    size_t   page_size;         /**< Size of each page (default 2MB)    */
    size_t   max_pages;         /**< Max pages to cache (0 = unlimited) */
    size_t   initial_pages;     /**< Pre-allocate on creation           */
    bool     use_large_pages;   /**< Try OS large pages (2MB/1GB)       */
    bool     zero_on_alloc;     /**< Zero pages on allocation           */
} hala_page_pool_config_t;

/** Default page pool configuration. */
HALA_EXPORT hala_page_pool_config_t hala_page_pool_config_default(void);

/** Opaque page pool handle. */
typedef struct hala_page_pool hala_page_pool_t;

/** Create a page pool. */
HALA_EXPORT hala_page_pool_t* hala_page_pool_create(
    const hala_page_pool_config_t* config);

/** Destroy a page pool. All pages must have been returned. */
HALA_EXPORT void hala_page_pool_destroy(hala_page_pool_t* pool);

/** Acquire a page from the pool. Returns aligned pointer or NULL. */
HALA_EXPORT void* hala_page_pool_acquire(hala_page_pool_t* pool);

/** Return a page to the pool. */
HALA_EXPORT void hala_page_pool_release(hala_page_pool_t* pool, void* page);

/** Get number of pages currently in use. */
HALA_EXPORT size_t hala_page_pool_active_count(
    const hala_page_pool_t* pool);

/** Get number of pages cached (available for reuse). */
HALA_EXPORT size_t hala_page_pool_cached_count(
    const hala_page_pool_t* pool);

/** Get total bytes managed by this pool. */
HALA_EXPORT size_t hala_page_pool_total_bytes(
    const hala_page_pool_t* pool);

/* ════════════════════════════════════════════════════════════════════
 *  2. Object Pool (fixed-size slab allocator)
 *
 *  Fast allocation of fixed-size objects (e.g. matrix descriptors,
 *  graph nodes, task objects).  Lock-free per-thread free lists
 *  with periodic rebalancing.
 * ════════════════════════════════════════════════════════════════════ */

/** Object pool configuration. */
typedef struct {
    size_t   object_size;       /**< Size of each object in bytes       */
    size_t   alignment;         /**< Alignment (0 = HALA_ALIGNMENT)     */
    size_t   slab_capacity;     /**< Objects per slab (default 256)     */
    size_t   max_slabs;         /**< Max slabs (0 = unlimited)          */
    bool     zero_on_alloc;     /**< Zero objects on allocation         */
    const char* name;           /**< Human-readable name for diagnostics*/
} hala_obj_pool_config_t;

/** Opaque object pool handle. */
typedef struct hala_obj_pool hala_obj_pool_t;

/** Create an object pool. */
HALA_EXPORT hala_obj_pool_t* hala_obj_pool_create(
    const hala_obj_pool_config_t* config);

/** Destroy an object pool. All objects must have been returned. */
HALA_EXPORT void hala_obj_pool_destroy(hala_obj_pool_t* pool);

/** Allocate one object from the pool. */
HALA_EXPORT void* hala_obj_pool_alloc(hala_obj_pool_t* pool);

/** Return one object to the pool. */
HALA_EXPORT void hala_obj_pool_free(hala_obj_pool_t* pool, void* obj);

/** Mark all objects in the pool free without releasing slab storage. */
HALA_EXPORT void hala_obj_pool_reset(hala_obj_pool_t* pool);

/** Get number of objects currently in use. */
HALA_EXPORT size_t hala_obj_pool_active_count(
    const hala_obj_pool_t* pool);

/** Get total capacity (allocated slab slots). */
HALA_EXPORT size_t hala_obj_pool_capacity(
    const hala_obj_pool_t* pool);

/** Get the configured object size. */
HALA_EXPORT size_t hala_obj_pool_object_size(
    const hala_obj_pool_t* pool);

/** Get pool name. */
HALA_EXPORT const char* hala_obj_pool_name(
    const hala_obj_pool_t* pool);

/* ════════════════════════════════════════════════════════════════════
 *  3. Device Lease (cross-device buffer management)
 *
 *  Tracks buffers that live on accelerator devices (GPU, etc.).
 *  A lease represents a temporary claim on device memory.
 *  The lease system ensures proper cleanup on context exit.
 * ════════════════════════════════════════════════════════════════════ */

/** Device memory types. */
typedef enum {
    HALA_DEV_MEM_HOST       = 0,  /**< Regular host (CPU) memory        */
    HALA_DEV_MEM_PINNED     = 1,  /**< Host memory pinned for DMA       */
    HALA_DEV_MEM_DEVICE     = 2,  /**< Device-local (GPU VRAM)          */
    HALA_DEV_MEM_MANAGED    = 3,  /**< Unified / managed memory         */
    HALA_DEV_MEM_STAGING    = 4,  /**< Staging buffer for transfers     */
} hala_device_mem_type_t;

/** Device lease descriptor. */
typedef struct {
    void*                   ptr;          /**< Device pointer               */
    size_t                  size;         /**< Size in bytes                */
    hala_device_mem_type_t  mem_type;     /**< Memory type                  */
    int32_t                 device_id;    /**< Device index (-1 = host)     */
    uint32_t                lease_id;     /**< Unique lease identifier      */
    int64_t                 acquire_time; /**< Timestamp of acquisition     */
    bool                    is_active;    /**< Currently held               */
} hala_device_lease_t;

/** Opaque device lease manager. */
typedef struct hala_lease_mgr hala_lease_mgr_t;

/** Create a device lease manager. */
HALA_EXPORT hala_lease_mgr_t* hala_lease_mgr_create(void);

/** Destroy a device lease manager. Warns about unreleased leases. */
HALA_EXPORT void hala_lease_mgr_destroy(hala_lease_mgr_t* mgr);

/** Process-wide lease manager created by hala_mempool_init(). */
HALA_EXPORT hala_lease_mgr_t* hala_global_lease_manager(void);

/**
 * Acquire a device memory lease.
 * Returns a lease descriptor. The actual allocation is done by the
 * caller (GPU backend); this just tracks the lease.
 */
HALA_EXPORT hala_device_lease_t hala_lease_acquire(
    hala_lease_mgr_t*      mgr,
    void*                  ptr,
    size_t                 size,
    hala_device_mem_type_t mem_type,
    int32_t                device_id);

/** Release a device memory lease. */
HALA_EXPORT void hala_lease_release(
    hala_lease_mgr_t*      mgr,
    uint32_t               lease_id);

/** Get number of active leases. */
HALA_EXPORT size_t hala_lease_active_count(
    const hala_lease_mgr_t* mgr);

/** Get total bytes currently leased. */
HALA_EXPORT size_t hala_lease_total_bytes(
    const hala_lease_mgr_t* mgr);

/** Get total bytes leased on a specific device. */
HALA_EXPORT size_t hala_lease_device_bytes(
    const hala_lease_mgr_t* mgr,
    int32_t                 device_id);

/* ════════════════════════════════════════════════════════════════════
 *  4. Leak Record (allocation tracking & leak detection)
 *
 *  Debug-mode allocation tracker that records every allocation
 *  with source location.  On shutdown, reports any unfreed blocks.
 * ════════════════════════════════════════════════════════════════════ */

/** Single leak record entry. */
typedef struct {
    void*       ptr;
    size_t      size;
    const char* file;
    int         line;
    const char* func;
    int64_t     timestamp_us;
    uint32_t    thread_id;
} hala_leak_entry_t;

/** Opaque leak tracker. */
typedef struct hala_leak_tracker hala_leak_tracker_t;

/** Create a leak tracker. */
HALA_EXPORT hala_leak_tracker_t* hala_leak_tracker_create(void);

/** Destroy a leak tracker. */
HALA_EXPORT void hala_leak_tracker_destroy(hala_leak_tracker_t* tracker);

/** Record an allocation. */
HALA_EXPORT void hala_leak_tracker_record_alloc(
    hala_leak_tracker_t* tracker,
    void*                ptr,
    size_t               size,
    const char*          file,
    int                  line,
    const char*          func);

/** Record a deallocation. */
HALA_EXPORT void hala_leak_tracker_record_free(
    hala_leak_tracker_t* tracker,
    void*                ptr);

/** Get number of currently unfreed allocations. */
HALA_EXPORT size_t hala_leak_tracker_leak_count(
    const hala_leak_tracker_t* tracker);

/** Get total bytes currently unfreed. */
HALA_EXPORT size_t hala_leak_tracker_leak_bytes(
    const hala_leak_tracker_t* tracker);

/**
 * Dump all unfreed allocations to stderr.
 * Returns the number of leaks found.
 */
HALA_EXPORT size_t hala_leak_tracker_dump(
    const hala_leak_tracker_t* tracker);

/**
 * Get leak entry by index (0 = oldest).
 * Returns NULL if index out of range.
 */
HALA_EXPORT const hala_leak_entry_t* hala_leak_tracker_get(
    const hala_leak_tracker_t* tracker,
    size_t                     index);

/* ════════════════════════════════════════════════════════════════════
 *  5. Fragmentation Statistics
 *
 *  Tracks memory fragmentation metrics for the page pool and
 *  object pools.  Used by the diagnostic snapshot system.
 * ════════════════════════════════════════════════════════════════════ */

typedef struct {
    /* Page pool stats */
    size_t  page_pool_total_pages;
    size_t  page_pool_active_pages;
    size_t  page_pool_cached_pages;
    size_t  page_pool_total_bytes;

    /* Object pool aggregate stats */
    size_t  obj_pool_count;          /**< Number of active object pools  */
    size_t  obj_pool_total_objects;
    size_t  obj_pool_active_objects;
    size_t  obj_pool_total_bytes;
    double  obj_pool_utilization;    /**< active / total ratio           */

    /* Device lease stats */
    size_t  lease_active_count;
    size_t  lease_total_bytes;
    size_t  device_registered_backend_count;
    size_t  device_draining_backend_count;
    size_t  device_host_native_buffer_count;
    size_t  device_host_native_buffer_bytes;
    size_t  device_backend_native_buffer_count;
    size_t  device_backend_native_buffer_bytes;
    size_t  device_staging_fallback_buffer_count;
    size_t  device_staging_fallback_buffer_bytes;

    /* Leak tracker stats */
    size_t  leak_count;
    size_t  leak_bytes;

    /* Global allocator stats */
    int64_t global_alloc_count;
    int64_t global_free_count;
    int64_t global_bytes_current;
    int64_t global_peak_bytes;

    /* Fragmentation estimate (0.0 = perfect, 1.0 = fully fragmented) */
    double  fragmentation_ratio;
} hala_frag_stats_t;

/**
 * Capture fragmentation statistics from all memory subsystems.
 * Pass NULL for any subsystem that is not in use.
 */
HALA_EXPORT void hala_frag_stats_capture(
    hala_frag_stats_t*         stats,
    const hala_page_pool_t*    page_pool,
    const hala_obj_pool_t**    obj_pools,
    size_t                     obj_pool_count,
    const hala_lease_mgr_t*    lease_mgr,
    const hala_leak_tracker_t* leak_tracker);

/** Print fragmentation stats to stderr. */
HALA_EXPORT void hala_frag_stats_fprint(const hala_frag_stats_t* stats);

/** Format fragmentation stats into buffer. */
HALA_EXPORT int hala_frag_stats_format(
    const hala_frag_stats_t* stats,
    char*                    buf,
    size_t                   buf_size);

/**
 * Capture a process-wide snapshot across all registered Topic 03 objects.
 * This aggregates every page pool, object pool, device lease manager, and
 * leak tracker created through the hala_mempool API.
 */
HALA_EXPORT void hala_mempool_capture_global_stats(
    hala_frag_stats_t* stats);

/* ════════════════════════════════════════════════════════════════════
 *  6. Debug-mode tracked allocation macros
 *
 *  When HALA_MEM_DEBUG is defined, hala_alloc/free are wrapped
 *  to record source locations in the global leak tracker.
 * ════════════════════════════════════════════════════════════════════ */

#ifdef HALA_MEM_DEBUG

/** Global leak tracker (created by hala_mempool_init). */
HALA_EXPORT hala_leak_tracker_t* hala_global_leak_tracker(void);

#define HALA_ALLOC_TRACKED(size) \
    hala_alloc_tracked((size), __FILE__, __LINE__, __func__)

#define HALA_FREE_TRACKED(ptr) \
    hala_free_tracked((ptr))

HALA_EXPORT void* hala_alloc_tracked(
    size_t size, const char* file, int line, const char* func);

HALA_EXPORT void hala_free_tracked(void* ptr);

#endif /* HALA_MEM_DEBUG */

/* ════════════════════════════════════════════════════════════════════
 *  7. Memory Subsystem Lifecycle
 * ════════════════════════════════════════════════════════════════════ */

/** Initialize the memory pool subsystem. Called by hala_runtime_init(). */
HALA_EXPORT void hala_mempool_init(void);

/** Shutdown the memory pool subsystem. Reports leaks if debug mode. */
HALA_EXPORT void hala_mempool_shutdown(void);

#ifdef __cplusplus
}
#endif

#endif /* HALA_MEMPOOL_H */
