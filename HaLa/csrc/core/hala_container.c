/**
 * hala_container.c - Array, Tensor & Sparse Container Implementation
 *
 * Document: HaLa-PLAN-02, Topic 05
 */
#define HALA_BUILDING
#include "hala_container.h"
#include "hala_memory.h"
#include "hala_mempool.h"
#include "hala_error_macros.h"

#include <stdio.h>
#include <string.h>

#ifdef HALA_ENABLE_LEGACY_GPU_BACKEND
#include "../legacy/gpu/hala_gpu_legacy.h"
#endif

static volatile int32_t g_view_id_counter = 0;
static volatile int32_t g_buffer_id_counter = 0;
static int64_t g_host_native_buffer_count = 0;
static int64_t g_host_native_buffer_bytes = 0;
static int64_t g_backend_native_buffer_count = 0;
static int64_t g_backend_native_buffer_bytes = 0;
static int64_t g_staging_fallback_buffer_count = 0;
static int64_t g_staging_fallback_buffer_bytes = 0;

typedef struct {
    int                       active;
    int                       published;
    volatile int32_t          live_buffer_count;
    hala_device_backend_ops_t ops;
    void*                     user_data;
} hala_device_backend_entry_t;

#define HALA_DEVICE_BACKEND_KIND_COUNT 5u
#define HALA_DEVICE_BACKEND_SLOT_NONE  0u

static int g_device_backend_registry_initialized = 0;
static hala_device_backend_entry_t g_device_backend_registry[HALA_DEVICE_BACKEND_KIND_COUNT];

#ifdef HALA_ENABLE_LEGACY_GPU_BACKEND
typedef struct {
    int32_t device_id;
    size_t  pool_limit;
    int     initialized;
} hala_legacy_gpu_backend_config_t;

static hala_legacy_gpu_backend_config_t g_legacy_gpu_backend_configs[HALA_DEVICE_BACKEND_KIND_COUNT];
#else
typedef struct {
    void*  ptr;
    size_t size;
    int    in_use;
} hala_cached_staging_backend_block_t;

#define HALA_CACHED_STAGING_BACKEND_MAX_BLOCKS 32

typedef struct {
    int32_t device_id;
    size_t  pool_limit;
    size_t  total_allocated;
    int     block_count;
    hala_cached_staging_backend_block_t blocks[HALA_CACHED_STAGING_BACKEND_MAX_BLOCKS];
} hala_legacy_gpu_backend_config_t;

static hala_legacy_gpu_backend_config_t g_legacy_gpu_backend_configs[HALA_DEVICE_BACKEND_KIND_COUNT];
#endif

static int hala_device_kind_supported(hala_device_kind_t device_kind) {
    return device_kind >= HALA_DEVICE_CPU && device_kind <= HALA_DEVICE_OPENCL;
}

static uint32_t hala_device_backend_slot_from_kind(hala_device_kind_t device_kind) {
    if (!hala_device_kind_supported(device_kind) || device_kind == HALA_DEVICE_CPU) {
        return HALA_DEVICE_BACKEND_SLOT_NONE;
    }
    return (uint32_t)device_kind;
}

#ifdef HALA_ENABLE_LEGACY_GPU_BACKEND
static void hala_legacy_gpu_backend_reset_config(hala_legacy_gpu_backend_config_t* config) {
    if (!config) {
        return;
    }
    memset(config, 0, sizeof(*config));
}
#else
static void hala_legacy_gpu_backend_reset_config(hala_legacy_gpu_backend_config_t* config) {
    int i;
    if (!config) {
        return;
    }
    for (i = 0; i < config->block_count; ++i) {
        if (config->blocks[i].ptr) {
            hala_free(config->blocks[i].ptr);
        }
    }
    memset(config, 0, sizeof(*config));
}
#endif

static void hala_device_backend_cleanup_state(
    uint32_t                           slot,
    const hala_device_backend_entry_t* entry)
{
    if (!entry || slot == HALA_DEVICE_BACKEND_SLOT_NONE || slot >= HALA_DEVICE_BACKEND_KIND_COUNT) {
        return;
    }
    if (entry->user_data == &g_legacy_gpu_backend_configs[slot]) {
        hala_legacy_gpu_backend_reset_config(&g_legacy_gpu_backend_configs[slot]);
    }
}

static void hala_device_backend_registry_init(void) {
    if (g_device_backend_registry_initialized) {
        return;
    }
    memset(g_device_backend_registry, 0, sizeof(g_device_backend_registry));
    g_device_backend_registry_initialized = 1;
}

static hala_device_backend_entry_t* hala_device_backend_entry_mut(hala_device_kind_t device_kind) {
    uint32_t slot = hala_device_backend_slot_from_kind(device_kind);
    hala_device_backend_registry_init();
    if (slot == HALA_DEVICE_BACKEND_SLOT_NONE || slot >= HALA_DEVICE_BACKEND_KIND_COUNT) {
        return NULL;
    }
    return &g_device_backend_registry[slot];
}

static const hala_device_backend_entry_t* hala_device_backend_entry(hala_device_kind_t device_kind) {
    const hala_device_backend_entry_t* entry = hala_device_backend_entry_mut(device_kind);
    if (!entry || !entry->active || !entry->published) {
        return NULL;
    }
    return entry;
}

static const hala_device_backend_entry_t* hala_device_buffer_backend(const hala_device_buffer_t* buf) {
    if (!buf || buf->backend_slot == HALA_DEVICE_BACKEND_SLOT_NONE || buf->backend_slot >= HALA_DEVICE_BACKEND_KIND_COUNT) {
        return NULL;
    }
    return &g_device_backend_registry[buf->backend_slot];
}

static void hala_device_runtime_stats_add_buffer(const hala_device_buffer_t* buf) {
    if (!buf) {
        return;
    }
    switch (buf->route_kind) {
        case HALA_DEVICE_ROUTE_HOST_NATIVE:
            g_host_native_buffer_count += 1;
            g_host_native_buffer_bytes += (int64_t)buf->size;
            break;
        case HALA_DEVICE_ROUTE_BACKEND_NATIVE:
            g_backend_native_buffer_count += 1;
            g_backend_native_buffer_bytes += (int64_t)buf->size;
            break;
        case HALA_DEVICE_ROUTE_STAGING_FALLBACK:
            g_staging_fallback_buffer_count += 1;
            g_staging_fallback_buffer_bytes += (int64_t)buf->size;
            break;
    }
}

static void hala_device_runtime_stats_remove_buffer(const hala_device_buffer_t* buf) {
    if (!buf) {
        return;
    }
    switch (buf->route_kind) {
        case HALA_DEVICE_ROUTE_HOST_NATIVE:
            g_host_native_buffer_count -= 1;
            g_host_native_buffer_bytes -= (int64_t)buf->size;
            break;
        case HALA_DEVICE_ROUTE_BACKEND_NATIVE:
            g_backend_native_buffer_count -= 1;
            g_backend_native_buffer_bytes -= (int64_t)buf->size;
            break;
        case HALA_DEVICE_ROUTE_STAGING_FALLBACK:
            g_staging_fallback_buffer_count -= 1;
            g_staging_fallback_buffer_bytes -= (int64_t)buf->size;
            break;
    }
}

static bool hala_device_buffer_host_visible(const hala_device_buffer_t* buf) {
    if (!buf || !buf->ptr) {
        return false;
    }
    if (buf->device_kind == HALA_DEVICE_CPU) {
        return true;
    }
    return (buf->flags & HALA_BFLAG_HOST_VISIBLE) != 0u;
}

static void hala_device_buffer_release_lease(hala_device_buffer_t* buf) {
    hala_lease_mgr_t* lease_mgr = NULL;
    if (!buf || buf->lease_id == 0u) {
        return;
    }
    lease_mgr = hala_global_lease_manager();
    if (lease_mgr) {
        hala_lease_release(lease_mgr, buf->lease_id);
    }
    buf->lease_id = 0u;
}

static void hala_device_buffer_finalize(hala_device_buffer_t* buf) {
    const hala_device_backend_entry_t* backend = NULL;
    if (!buf) return;
    hala_device_runtime_stats_remove_buffer(buf);
    hala_device_buffer_release_lease(buf);
    backend = hala_device_buffer_backend(buf);
    if (backend && backend->active && backend->ops.release) {
        backend->ops.release(buf, backend->user_data);
    } else if (buf->ptr) {
        hala_free(buf->ptr);
    }
    if (backend && backend->active) {
        int32_t live_after = HALA_ATOMIC_DEC(&((hala_device_backend_entry_t*)backend)->live_buffer_count);
        if (live_after <= 0 && !backend->published) {
            hala_device_backend_cleanup_state(buf->backend_slot, backend);
            memset((hala_device_backend_entry_t*)backend, 0, sizeof(*backend));
        }
    }
    buf->ptr = NULL;
    buf->backend_cookie = NULL;
    hala_free(buf);
}

HALA_EXPORT hala_status_t hala_device_backend_register(
    hala_device_kind_t                device_kind,
    const hala_device_backend_ops_t*  ops,
    void*                             user_data)
{
    hala_device_backend_entry_t* entry = NULL;
    uint32_t slot = HALA_DEVICE_BACKEND_SLOT_NONE;
    if (!hala_device_kind_supported(device_kind) || device_kind == HALA_DEVICE_CPU) {
        return HALA_ERR_INVALID_ARG;
    }
    slot = hala_device_backend_slot_from_kind(device_kind);
    entry = hala_device_backend_entry_mut(device_kind);
    if (!entry) {
        return HALA_ERR_INVALID_ARG;
    }

    if (ops == NULL) {
        if (entry->active && HALA_ATOMIC_LOAD(&entry->live_buffer_count) > 0) {
            return HALA_ERR_STATE;
        }
        hala_device_backend_cleanup_state(slot, entry);
        memset(entry, 0, sizeof(*entry));
        return HALA_OK;
    }

    if (!ops->backend_name || !ops->allocate || !ops->release) {
        return HALA_ERR_INVALID_ARG;
    }
    if (entry->active && HALA_ATOMIC_LOAD(&entry->live_buffer_count) > 0) {
        return HALA_ERR_STATE;
    }
    hala_device_backend_cleanup_state(slot, entry);
    memset(entry, 0, sizeof(*entry));
    entry->ops = *ops;
    entry->user_data = user_data;
    entry->active = 1;
    entry->published = 1;
    return HALA_OK;
}

HALA_EXPORT void hala_device_backend_unregister(hala_device_kind_t device_kind) {
    hala_device_backend_entry_t* entry = hala_device_backend_entry_mut(device_kind);
    uint32_t slot = hala_device_backend_slot_from_kind(device_kind);
    if (!entry) {
        return;
    }
    if (entry->active && HALA_ATOMIC_LOAD(&entry->live_buffer_count) > 0) {
        entry->published = 0;
        HALA_LOG_WARN(
            "Device backend unregister deferred cleanup for kind=%d while %d native buffers remain live",
            device_kind,
            (int)HALA_ATOMIC_LOAD(&entry->live_buffer_count));
        return;
    }
    hala_device_backend_cleanup_state(slot, entry);
    memset(entry, 0, sizeof(*entry));
}

HALA_EXPORT bool hala_device_backend_is_registered(hala_device_kind_t device_kind) {
    const hala_device_backend_entry_t* entry = NULL;
    if (device_kind == HALA_DEVICE_CPU) {
        return true;
    }
    entry = hala_device_backend_entry(device_kind);
    return entry && entry->active && entry->published;
}

HALA_EXPORT const char* hala_device_backend_name(hala_device_kind_t device_kind) {
    const hala_device_backend_entry_t* entry = NULL;
    if (device_kind == HALA_DEVICE_CPU) {
        return "cpu-host";
    }
    entry = hala_device_backend_entry(device_kind);
    if (entry && entry->active && entry->published && entry->ops.backend_name) {
        return entry->ops.backend_name;
    }
    return "host-staging-fallback";
}

HALA_EXPORT hala_status_t hala_device_backend_describe(
    hala_device_kind_t          device_kind,
    hala_device_backend_desc_t* out_desc)
{
    hala_device_backend_entry_t* entry = NULL;
    int32_t live_native_buffer_count = 0;
    int active = 0;
    int published = 0;

    if (!out_desc) {
        return HALA_ERR_NULL_PTR;
    }
    if (!hala_device_kind_supported(device_kind)) {
        return HALA_ERR_INVALID_ARG;
    }

    memset(out_desc, 0, sizeof(*out_desc));
    out_desc->device_kind = device_kind;

    if (device_kind == HALA_DEVICE_CPU) {
        out_desc->native_backend_registered = 1;
        out_desc->fallback_route_available = 0;
        out_desc->native_copy_supported = 1;
        out_desc->native_upload_supported = 1;
        out_desc->native_download_supported = 1;
        out_desc->auto_route_kind = HALA_DEVICE_ROUTE_HOST_NATIVE;
        out_desc->backend_name = "cpu-host";
        return HALA_OK;
    }

    entry = hala_device_backend_entry_mut(device_kind);
    if (entry) {
        active = entry->active ? 1 : 0;
        published = entry->published ? 1 : 0;
        live_native_buffer_count = HALA_ATOMIC_LOAD(&entry->live_buffer_count);
    }

    out_desc->live_native_buffer_count =
        live_native_buffer_count > 0 ? (uint32_t)live_native_buffer_count : 0u;
    out_desc->native_backend_registered = (active && published) ? 1 : 0;
    out_desc->native_backend_draining =
        (active && !published && live_native_buffer_count > 0) ? 1 : 0;
    out_desc->fallback_route_available = 1;
    out_desc->native_copy_supported = (active && entry && entry->ops.copy) ? 1 : 0;
    out_desc->native_upload_supported = (active && entry && entry->ops.upload) ? 1 : 0;
    out_desc->native_download_supported = (active && entry && entry->ops.download) ? 1 : 0;
    out_desc->auto_route_kind = out_desc->native_backend_registered
        ? HALA_DEVICE_ROUTE_BACKEND_NATIVE
        : HALA_DEVICE_ROUTE_STAGING_FALLBACK;
    out_desc->backend_name =
        (active && entry && entry->ops.backend_name)
            ? entry->ops.backend_name
            : "host-staging-fallback";
    return HALA_OK;
}

HALA_EXPORT void hala_device_runtime_stats_capture(
    hala_device_runtime_stats_t* out_stats)
{
    uint32_t slot = 0u;

    if (!out_stats) {
        return;
    }

    memset(out_stats, 0, sizeof(*out_stats));
    out_stats->host_native_buffer_count = g_host_native_buffer_count;
    out_stats->host_native_buffer_bytes = g_host_native_buffer_bytes;
    out_stats->backend_native_buffer_count = g_backend_native_buffer_count;
    out_stats->backend_native_buffer_bytes = g_backend_native_buffer_bytes;
    out_stats->staging_fallback_buffer_count = g_staging_fallback_buffer_count;
    out_stats->staging_fallback_buffer_bytes = g_staging_fallback_buffer_bytes;

    hala_device_backend_registry_init();
    for (slot = 1u; slot < HALA_DEVICE_BACKEND_KIND_COUNT; ++slot) {
        const hala_device_backend_entry_t* entry = &g_device_backend_registry[slot];
        if (!entry->active) {
            continue;
        }
        if (entry->published) {
            out_stats->registered_backend_count += 1;
        } else if (HALA_ATOMIC_LOAD(&entry->live_buffer_count) > 0) {
            out_stats->draining_backend_count += 1;
        }
    }
}

#ifdef HALA_ENABLE_LEGACY_GPU_BACKEND
static hala_status_t hala_legacy_gpu_backend_ensure_ready(
    hala_legacy_gpu_backend_config_t* config)
{
    if (!config) {
        return HALA_ERR_NULL_PTR;
    }
    if (config->initialized) {
        return HALA_OK;
    }
    hala_gpu_shutdown();
    if (hala_gpu_init((int)config->device_id, 1) != HALA_OK) {
        return HALA_ERR_UNSUPPORTED;
    }
    if (hala_gpu_mempool_init(config->pool_limit) != HALA_OK) {
        hala_gpu_shutdown();
        return HALA_ERR_ALLOC;
    }
    config->initialized = 1;
    return HALA_OK;
}

static hala_status_t hala_legacy_gpu_backend_allocate(
    hala_device_buffer_t* buf,
    size_t                size,
    hala_device_kind_t    device_kind,
    int32_t               device_id,
    void*                 user_data)
{
    hala_legacy_gpu_backend_config_t* config = (hala_legacy_gpu_backend_config_t*)user_data;
    hala_device_lease_t observed_lease;
    (void)device_kind;
    if (!buf || !config) {
        return HALA_ERR_NULL_PTR;
    }
    config->device_id = device_id;
    if (hala_legacy_gpu_backend_ensure_ready(config) != HALA_OK) {
        return HALA_ERR_ALLOC;
    }
    buf->ptr = hala_gpu_malloc(size);
    if (!buf->ptr) {
        return HALA_ERR_ALLOC;
    }
    memset(&observed_lease, 0, sizeof(observed_lease));
    if (hala_gpu_mempool_describe_allocation(buf->ptr, &observed_lease, NULL) == HALA_OK) {
        buf->lease_id = observed_lease.lease_id;
    }
    buf->mem_type = HALA_DEV_MEM_STAGING;
    buf->flags |= HALA_BFLAG_STAGING | HALA_BFLAG_HOST_VISIBLE;
    return HALA_OK;
}

static void hala_legacy_gpu_backend_release(
    hala_device_buffer_t* buf,
    void*                 user_data)
{
    (void)user_data;
    if (!buf || !buf->ptr) {
        return;
    }
    (void)hala_gpu_mempool_clear_observed_lease(buf->ptr);
    hala_gpu_free(buf->ptr);
    buf->ptr = NULL;
}
#else
static void hala_cached_staging_backend_compact(hala_legacy_gpu_backend_config_t* config) {
    if (!config) {
        return;
    }
    while (config->block_count > 0) {
        hala_cached_staging_backend_block_t* tail = &config->blocks[config->block_count - 1];
        if (tail->ptr != NULL) {
            break;
        }
        config->block_count--;
    }
}

static void hala_cached_staging_backend_trim(
    hala_legacy_gpu_backend_config_t* config,
    size_t                            incoming_size)
{
    int i;
    if (!config || config->pool_limit == 0u || config->pool_limit == (size_t)(-1)) {
        return;
    }
    while (config->total_allocated + incoming_size > config->pool_limit) {
        int released_any = 0;
        for (i = 0; i < config->block_count; ++i) {
            hala_cached_staging_backend_block_t* block = &config->blocks[i];
            if (!block->ptr || block->in_use) {
                continue;
            }
            hala_free(block->ptr);
            config->total_allocated -= block->size;
            memset(block, 0, sizeof(*block));
            released_any = 1;
            if (config->total_allocated + incoming_size <= config->pool_limit) {
                break;
            }
        }
        if (!released_any) {
            break;
        }
    }
    hala_cached_staging_backend_compact(config);
}

static hala_status_t hala_legacy_gpu_backend_allocate(
    hala_device_buffer_t* buf,
    size_t                size,
    hala_device_kind_t    device_kind,
    int32_t               device_id,
    void*                 user_data)
{
    hala_legacy_gpu_backend_config_t* config = (hala_legacy_gpu_backend_config_t*)user_data;
    hala_cached_staging_backend_block_t* slot = NULL;
    int i;
    (void)device_kind;
    if (!buf || !config) {
        return HALA_ERR_NULL_PTR;
    }
    config->device_id = device_id;

    for (i = 0; i < config->block_count; ++i) {
        hala_cached_staging_backend_block_t* block = &config->blocks[i];
        if (block->ptr && !block->in_use && block->size >= size) {
            block->in_use = 1;
            buf->ptr = block->ptr;
            buf->backend_cookie = block;
            buf->mem_type = HALA_DEV_MEM_STAGING;
            buf->flags |= HALA_BFLAG_STAGING | HALA_BFLAG_HOST_VISIBLE;
            return HALA_OK;
        }
    }

    hala_cached_staging_backend_trim(config, size);
    if (config->pool_limit != 0u &&
        config->pool_limit != (size_t)(-1) &&
        config->total_allocated + size > config->pool_limit)
    {
        return HALA_ERR_ALLOC;
    }

    for (i = 0; i < HALA_CACHED_STAGING_BACKEND_MAX_BLOCKS; ++i) {
        if (config->blocks[i].ptr == NULL) {
            slot = &config->blocks[i];
            if (i >= config->block_count) {
                config->block_count = i + 1;
            }
            break;
        }
    }
    if (!slot) {
        return HALA_ERR_RESOURCE;
    }

    slot->ptr = hala_alloc(size);
    if (!slot->ptr) {
        memset(slot, 0, sizeof(*slot));
        hala_cached_staging_backend_compact(config);
        return HALA_ERR_ALLOC;
    }
    slot->size = size;
    slot->in_use = 1;
    config->total_allocated += size;

    buf->ptr = slot->ptr;
    buf->backend_cookie = slot;
    buf->mem_type = HALA_DEV_MEM_STAGING;
    buf->flags |= HALA_BFLAG_STAGING | HALA_BFLAG_HOST_VISIBLE;
    return HALA_OK;
}

static void hala_legacy_gpu_backend_release(
    hala_device_buffer_t* buf,
    void*                 user_data)
{
    hala_legacy_gpu_backend_config_t* config = (hala_legacy_gpu_backend_config_t*)user_data;
    hala_cached_staging_backend_block_t* block = NULL;
    if (!buf) {
        return;
    }
    block = (hala_cached_staging_backend_block_t*)buf->backend_cookie;
    if (config && block && block->ptr == buf->ptr) {
        block->in_use = 0;
        buf->backend_cookie = NULL;
        buf->ptr = NULL;
        return;
    }
    if (buf->ptr) {
        hala_free(buf->ptr);
        if (config && config->total_allocated >= buf->size) {
            config->total_allocated -= buf->size;
        }
    }
    buf->ptr = NULL;
}
#endif

HALA_EXPORT hala_status_t hala_device_backend_register_legacy_gpu_fallback(
    hala_device_kind_t device_kind,
    int32_t            device_id,
    size_t             pool_limit)
{
    hala_device_backend_entry_t* entry = NULL;
#ifdef HALA_ENABLE_LEGACY_GPU_BACKEND
    hala_device_backend_ops_t ops;
    hala_legacy_gpu_backend_config_t* config = NULL;
    uint32_t slot = hala_device_backend_slot_from_kind(device_kind);

    if (slot == HALA_DEVICE_BACKEND_SLOT_NONE || slot >= HALA_DEVICE_BACKEND_KIND_COUNT) {
        return HALA_ERR_INVALID_ARG;
    }

    entry = hala_device_backend_entry_mut(device_kind);
    if (entry && entry->active && HALA_ATOMIC_LOAD(&entry->live_buffer_count) > 0) {
        return HALA_ERR_STATE;
    }

    config = &g_legacy_gpu_backend_configs[slot];
    hala_legacy_gpu_backend_reset_config(config);
    config->device_id = device_id;
    config->pool_limit = pool_limit;

    memset(&ops, 0, sizeof(ops));
    ops.backend_name = "legacy-gpu-fallback-cache";
    ops.allocate = hala_legacy_gpu_backend_allocate;
    ops.release = hala_legacy_gpu_backend_release;

    return hala_device_backend_register(device_kind, &ops, config);
#else
    hala_device_backend_ops_t ops;
    hala_legacy_gpu_backend_config_t* config = NULL;
    uint32_t slot = hala_device_backend_slot_from_kind(device_kind);

    if (slot == HALA_DEVICE_BACKEND_SLOT_NONE || slot >= HALA_DEVICE_BACKEND_KIND_COUNT) {
        return HALA_ERR_INVALID_ARG;
    }

    entry = hala_device_backend_entry_mut(device_kind);
    if (entry && entry->active && HALA_ATOMIC_LOAD(&entry->live_buffer_count) > 0) {
        return HALA_ERR_STATE;
    }

    config = &g_legacy_gpu_backend_configs[slot];
    hala_legacy_gpu_backend_reset_config(config);
    config->device_id = device_id;
    config->pool_limit = pool_limit > 0 ? pool_limit : (size_t)(-1);

    memset(&ops, 0, sizeof(ops));
    ops.backend_name = "legacy-gpu-fallback-cache";
    ops.allocate = hala_legacy_gpu_backend_allocate;
    ops.release = hala_legacy_gpu_backend_release;

    return hala_device_backend_register(device_kind, &ops, config);
#endif
}

/* ================================================================
 *  1. Dense Descriptor
 * ================================================================ */

HALA_EXPORT hala_dense_desc_t hala_dense_desc_create(
    void* data, hala_scalar_type_t scalar_type,
    int32_t ndim, const int64_t* shape)
{
    hala_dense_desc_t d;
    memset(&d, 0, sizeof(d));

    d.data = data;
    d.scalar_type = scalar_type;
    const hala_scalar_desc_t* si = hala_scalar_info(scalar_type);
    d.elem_size = si ? si->size : 0;
    d.ndim = ndim > HALA_TENSOR_MAX_NDIM ? HALA_TENSOR_MAX_NDIM : ndim;
    d.layout = HALA_LAYOUT_ROW_MAJOR;
    d.device_kind = HALA_DEVICE_CPU;
    d.device_id = -1;
    d.byte_offset = 0;

    /* Copy shape and compute C-order strides */
    d.numel = 1;
    for (int32_t i = 0; i < d.ndim; i++) {
        d.shape[i] = shape ? shape[i] : 0;
        d.numel *= d.shape[i];
    }

    /* Row-major strides: stride[i] = elem_size * product(shape[i+1:]) */
    if (d.ndim > 0) {
        d.strides[d.ndim - 1] = (int64_t)d.elem_size;
        for (int32_t i = d.ndim - 2; i >= 0; i--) {
            d.strides[i] = d.strides[i + 1] * d.shape[i + 1];
        }
    }

    d.flags = HALA_TFLAG_CONTIGUOUS | HALA_TFLAG_WRITEABLE;
    return d;
}

HALA_EXPORT hala_dense_desc_t hala_dense_desc_strided(
    void* data, hala_scalar_type_t scalar_type,
    int32_t ndim, const int64_t* shape, const int64_t* strides_bytes)
{
    hala_dense_desc_t d;
    memset(&d, 0, sizeof(d));

    d.data = data;
    d.scalar_type = scalar_type;
    const hala_scalar_desc_t* si = hala_scalar_info(scalar_type);
    d.elem_size = si ? si->size : 0;
    d.ndim = ndim > HALA_TENSOR_MAX_NDIM ? HALA_TENSOR_MAX_NDIM : ndim;
    d.layout = HALA_LAYOUT_STRIDED;
    d.device_kind = HALA_DEVICE_CPU;
    d.device_id = -1;

    d.numel = 1;
    for (int32_t i = 0; i < d.ndim; i++) {
        d.shape[i] = shape ? shape[i] : 0;
        d.strides[i] = strides_bytes ? strides_bytes[i] : 0;
        d.numel *= d.shape[i];
    }

    /* Check contiguity */
    if (hala_dense_desc_is_contiguous(&d))
        d.flags |= HALA_TFLAG_CONTIGUOUS;
    if (hala_dense_desc_is_f_contiguous(&d))
        d.flags |= HALA_TFLAG_F_CONTIGUOUS;
    d.flags |= HALA_TFLAG_WRITEABLE;

    return d;
}

HALA_EXPORT bool hala_dense_desc_is_contiguous(const hala_dense_desc_t* desc) {
    if (!desc || desc->ndim == 0) return true;
    int64_t expected = (int64_t)desc->elem_size;
    for (int32_t i = desc->ndim - 1; i >= 0; i--) {
        if (desc->shape[i] > 1 && desc->strides[i] != expected)
            return false;
        expected *= desc->shape[i];
    }
    return true;
}

HALA_EXPORT bool hala_dense_desc_is_f_contiguous(const hala_dense_desc_t* desc) {
    if (!desc || desc->ndim == 0) return true;
    int64_t expected = (int64_t)desc->elem_size;
    for (int32_t i = 0; i < desc->ndim; i++) {
        if (desc->shape[i] > 1 && desc->strides[i] != expected)
            return false;
        expected *= desc->shape[i];
    }
    return true;
}

HALA_EXPORT int64_t hala_dense_desc_nbytes(const hala_dense_desc_t* desc) {
    if (!desc) return 0;
    return desc->numel * (int64_t)desc->elem_size;
}

HALA_EXPORT void* hala_dense_desc_ptr_at(
    const hala_dense_desc_t* desc, const int64_t* indices)
{
    if (!desc || !desc->data || !indices) return NULL;
    int64_t offset = desc->byte_offset;
    for (int32_t i = 0; i < desc->ndim; i++) {
        offset += indices[i] * desc->strides[i];
    }
    return (uint8_t*)desc->data + offset;
}

HALA_EXPORT hala_dense_desc_t hala_dense_desc_slice(
    const hala_dense_desc_t* desc,
    int32_t axis, int64_t start, int64_t stop, int64_t step)
{
    hala_dense_desc_t d;
    if (!desc) { memset(&d, 0, sizeof(d)); return d; }

    d = *desc;
    if (axis < 0 || axis >= desc->ndim) return d;

    /* Clamp */
    int64_t dim = desc->shape[axis];
    if (start < 0) start += dim;
    if (stop < 0) stop += dim;
    if (start < 0) start = 0;
    if (stop > dim) stop = dim;
    if (step == 0) step = 1;

    /* Compute new shape for this axis */
    int64_t new_len = 0;
    if (step > 0 && start < stop)
        new_len = (stop - start + step - 1) / step;
    else if (step < 0 && start > stop)
        new_len = (start - stop - step - 1) / (-step);

    /* Adjust offset, shape, stride */
    d.byte_offset += start * desc->strides[axis];
    d.shape[axis] = new_len;
    d.strides[axis] = desc->strides[axis] * step;

    /* Recompute numel */
    d.numel = 1;
    for (int32_t i = 0; i < d.ndim; i++) d.numel *= d.shape[i];

    /* Clear contiguity flags (slice may break it) */
    d.flags &= ~(HALA_TFLAG_CONTIGUOUS | HALA_TFLAG_F_CONTIGUOUS);
    d.flags &= ~HALA_TFLAG_OWNS_DATA;

    return d;
}

HALA_EXPORT hala_dense_desc_t hala_dense_desc_transpose(
    const hala_dense_desc_t* desc, const int32_t* axes)
{
    hala_dense_desc_t d;
    if (!desc) { memset(&d, 0, sizeof(d)); return d; }

    d = *desc;

    if (axes) {
        for (int32_t i = 0; i < desc->ndim; i++) {
            d.shape[i] = desc->shape[axes[i]];
            d.strides[i] = desc->strides[axes[i]];
        }
    } else {
        /* Default: reverse all axes */
        for (int32_t i = 0; i < desc->ndim; i++) {
            d.shape[i] = desc->shape[desc->ndim - 1 - i];
            d.strides[i] = desc->strides[desc->ndim - 1 - i];
        }
    }

    d.flags &= ~(HALA_TFLAG_CONTIGUOUS | HALA_TFLAG_F_CONTIGUOUS);
    d.flags &= ~HALA_TFLAG_OWNS_DATA;
    d.layout = HALA_LAYOUT_STRIDED;

    return d;
}

HALA_EXPORT hala_status_t hala_dense_desc_reshape(
    const hala_dense_desc_t* src, hala_dense_desc_t* dst,
    int32_t new_ndim, const int64_t* new_shape)
{
    if (!src || !dst || !new_shape) return HALA_ERR_NULL_PTR;
    if (!hala_dense_desc_is_contiguous(src)) return HALA_ERR_STATE;

    /* Verify total elements match */
    int64_t new_numel = 1;
    for (int32_t i = 0; i < new_ndim; i++) new_numel *= new_shape[i];
    if (new_numel != src->numel) return HALA_ERR_SHAPE;

    *dst = hala_dense_desc_create(src->data, src->scalar_type, new_ndim, new_shape);
    dst->byte_offset = src->byte_offset;
    dst->device_kind = src->device_kind;
    dst->device_id = src->device_id;
    dst->flags = src->flags & ~HALA_TFLAG_OWNS_DATA;

    return HALA_OK;
}

HALA_EXPORT void hala_dense_desc_fprint(const hala_dense_desc_t* desc) {
    if (!desc) { fprintf(stderr, "[dense_desc: NULL]\n"); return; }
    const hala_scalar_desc_t* si = hala_scalar_info(desc->scalar_type);
    fprintf(stderr, "dense_desc: %s ndim=%d numel=%lld",
            si ? si->name : "?", desc->ndim, (long long)desc->numel);
    fprintf(stderr, " shape=[");
    for (int32_t i = 0; i < desc->ndim; i++)
        fprintf(stderr, "%s%lld", i ? "," : "", (long long)desc->shape[i]);
    fprintf(stderr, "] strides=[");
    for (int32_t i = 0; i < desc->ndim; i++)
        fprintf(stderr, "%s%lld", i ? "," : "", (long long)desc->strides[i]);
    fprintf(stderr, "]\n");
}

/* ================================================================
 *  2. Sparse Descriptor
 * ================================================================ */

static const char* g_sparse_fmt_names[] = {
    "COO", "CSR", "CSC", "BSR", "DIA", "ELL", "HYB"
};

HALA_EXPORT const char* hala_sparse_format_name(hala_sparse_format_t fmt) {
    if ((int)fmt >= 0 && (int)fmt <= 6) return g_sparse_fmt_names[(int)fmt];
    return "unknown";
}

HALA_EXPORT hala_status_t hala_sparse_desc_validate(const hala_sparse_desc_t* desc) {
    if (!desc) return HALA_ERR_NULL_PTR;
    if (desc->nrows <= 0 || desc->ncols <= 0) return HALA_ERR_SHAPE;
    if (desc->nnz < 0) return HALA_ERR_SHAPE;
    if (desc->nnz > 0 && !desc->values) return HALA_ERR_NULL_PTR;

    switch (desc->format) {
        case HALA_SPARSE_COO:
            if (desc->nnz > 0 && (!desc->idx.coo.row_indices || !desc->idx.coo.col_indices))
                return HALA_ERR_NULL_PTR;
            break;
        case HALA_SPARSE_CSR:
            if (!desc->idx.csr.row_ptrs || (desc->nnz > 0 && !desc->idx.csr.col_indices))
                return HALA_ERR_NULL_PTR;
            break;
        case HALA_SPARSE_CSC:
            if (!desc->idx.csc.col_ptrs || (desc->nnz > 0 && !desc->idx.csc.row_indices))
                return HALA_ERR_NULL_PTR;
            break;
        case HALA_SPARSE_BSR: {
            int64_t block_rows = desc->idx.bsr.block_rows;
            int64_t block_cols = desc->idx.bsr.block_cols;
            int64_t n_block_rows;
            if (block_rows <= 0 || block_cols <= 0) return HALA_ERR_INVALID_ARG;
            if (!desc->idx.bsr.row_ptrs || (desc->nnz > 0 && !desc->idx.bsr.col_indices))
                return HALA_ERR_NULL_PTR;
            n_block_rows = (desc->nrows + block_rows - 1) / block_rows;
            if (n_block_rows < 0) return HALA_ERR_SHAPE;
            break;
        }
        case HALA_SPARSE_DIA:
            if (desc->idx.dia.n_diagonals <= 0 || desc->idx.dia.stride <= 0)
                return HALA_ERR_INVALID_ARG;
            if (!desc->idx.dia.offsets)
                return HALA_ERR_NULL_PTR;
            if (desc->nnz > 0 && !desc->values)
                return HALA_ERR_NULL_PTR;
            break;
        default:
            break;
    }
    return HALA_OK;
}

HALA_EXPORT void hala_sparse_desc_fprint(const hala_sparse_desc_t* desc) {
    if (!desc) { fprintf(stderr, "[sparse_desc: NULL]\n"); return; }
    const hala_scalar_desc_t* si = hala_scalar_info(desc->scalar_type);
    fprintf(stderr, "sparse_desc: %s %s %lldx%lld nnz=%lld\n",
            hala_sparse_format_name(desc->format),
            si ? si->name : "?",
            (long long)desc->nrows, (long long)desc->ncols,
            (long long)desc->nnz);
}

/* ================================================================
 *  3. View Object
 * ================================================================ */

HALA_EXPORT hala_view_t hala_view_create(
    const hala_dense_desc_t* desc,
    void* base_data, volatile int32_t* base_refcount)
{
    hala_view_t v;
    memset(&v, 0, sizeof(v));
    if (!desc) return v;

    v.desc = *desc;
    v.desc.flags &= ~HALA_TFLAG_OWNS_DATA;
    v.base_data = base_data;
    v.base_refcount = base_refcount;
    v.view_id = (uint32_t)HALA_ATOMIC_INC(&g_view_id_counter);

    if (base_refcount) HALA_ATOMIC_INC(base_refcount);

    return v;
}

HALA_EXPORT void hala_view_release(hala_view_t* view) {
    if (!view) return;
    if (view->base_refcount) HALA_ATOMIC_DEC(view->base_refcount);
    memset(view, 0, sizeof(*view));
}

HALA_EXPORT bool hala_view_is_valid(const hala_view_t* view) {
    if (!view || !view->base_data) return false;
    if (view->base_refcount && HALA_ATOMIC_LOAD(view->base_refcount) <= 0)
        return false;
    return true;
}

/* ================================================================
 *  4. Device Buffer Handle
 * ================================================================ */

static hala_device_buffer_t* hala_device_buffer_create_internal(
    size_t                      size,
    hala_device_kind_t          device_kind,
    int32_t                     device_id,
    hala_device_buffer_policy_t policy)
{
    hala_device_buffer_t* buf = (hala_device_buffer_t*)hala_calloc(1, sizeof(*buf));
    const hala_device_backend_entry_t* backend = NULL;
    hala_lease_mgr_t* lease_mgr = NULL;
    if (!buf) return NULL;
    if (!hala_device_kind_supported(device_kind)) {
        hala_free(buf);
        return NULL;
    }

    buf->device_kind = device_kind;
    buf->device_id = device_id;
    buf->size = size;
    buf->ref_count = 1;
    buf->buffer_id = (uint32_t)HALA_ATOMIC_INC(&g_buffer_id_counter);
    buf->backend_name = hala_device_backend_name(device_kind);
    buf->backend_slot = hala_device_backend_slot_from_kind(device_kind);

    if (device_kind == HALA_DEVICE_CPU) {
        buf->flags |= HALA_BFLAG_HOST_VISIBLE;
        buf->mem_type = HALA_DEV_MEM_HOST;
        buf->route_kind = HALA_DEVICE_ROUTE_HOST_NATIVE;
        buf->ptr = hala_alloc(size);
        if (!buf->ptr) { hala_free(buf); return NULL; }
    } else {
        if (policy != HALA_DEVICE_BUFFER_POLICY_FORCE_STAGING) {
            backend = hala_device_backend_entry(device_kind);
        }
        if (backend && backend->active && backend->published) {
            hala_status_t st;
            buf->flags |= HALA_BFLAG_BACKEND_NATIVE;
            buf->mem_type = HALA_DEV_MEM_DEVICE;
            buf->route_kind = HALA_DEVICE_ROUTE_BACKEND_NATIVE;
            st = backend->ops.allocate(buf, size, device_kind, device_id, backend->user_data);
            if (st != HALA_OK || !buf->ptr) {
                HALA_LOG_WARN(
                    "Device buffer backend allocation failed for kind=%d, falling back to host staging",
                    device_kind);
                hala_device_buffer_release_lease(buf);
                if (backend->ops.release) {
                    backend->ops.release(buf, backend->user_data);
                }
                buf->ptr = NULL;
                buf->backend_cookie = NULL;
                buf->flags &= ~HALA_BFLAG_BACKEND_NATIVE;
                buf->backend_slot = HALA_DEVICE_BACKEND_SLOT_NONE;
                buf->backend_name = "host-staging-fallback";
                buf->mem_type = HALA_DEV_MEM_STAGING;
                buf->route_kind = HALA_DEVICE_ROUTE_STAGING_FALLBACK;
            } else {
                HALA_ATOMIC_INC(&((hala_device_backend_entry_t*)backend)->live_buffer_count);
            }
        } else {
            buf->backend_slot = HALA_DEVICE_BACKEND_SLOT_NONE;
            buf->backend_name = "host-staging-fallback";
            buf->mem_type = HALA_DEV_MEM_STAGING;
            buf->route_kind = HALA_DEVICE_ROUTE_STAGING_FALLBACK;
        }

        if (!buf->ptr) {
            if (policy == HALA_DEVICE_BUFFER_POLICY_REQUIRE_BACKEND) {
                hala_free(buf);
                return NULL;
            }
            buf->ptr = hala_alloc(size);
            if (!buf->ptr) { hala_free(buf); return NULL; }
            buf->backend_slot = HALA_DEVICE_BACKEND_SLOT_NONE;
            buf->backend_name = "host-staging-fallback";
            buf->backend_cookie = NULL;
            buf->flags &= ~HALA_BFLAG_BACKEND_NATIVE;
            buf->flags |= HALA_BFLAG_STAGING | HALA_BFLAG_CPU_FALLBACK | HALA_BFLAG_HOST_VISIBLE;
            HALA_LOG_INFO("Device buffer: using host staging fallback for device_kind=%d", device_kind);
        }
    }

    if (buf->route_kind == HALA_DEVICE_ROUTE_HOST_NATIVE) {
        buf->backend_slot = HALA_DEVICE_BACKEND_SLOT_NONE;
        buf->backend_name = "cpu-host";
    } else if (buf->route_kind == HALA_DEVICE_ROUTE_STAGING_FALLBACK) {
        buf->backend_slot = HALA_DEVICE_BACKEND_SLOT_NONE;
        buf->backend_name = "host-staging-fallback";
        buf->flags &= ~HALA_BFLAG_BACKEND_NATIVE;
    } else if (!buf->backend_name) {
        buf->backend_name = hala_device_backend_name(device_kind);
    }

    lease_mgr = hala_global_lease_manager();
    if (!lease_mgr) {
        hala_mempool_init();
        lease_mgr = hala_global_lease_manager();
    }
    if (lease_mgr && buf->lease_id == 0u) {
        hala_device_lease_t lease = hala_lease_acquire(
            lease_mgr,
            buf->ptr,
            buf->size,
            buf->mem_type,
            device_kind == HALA_DEVICE_CPU ? -1 : device_id);
        buf->lease_id = lease.lease_id;
    }

    hala_device_runtime_stats_add_buffer(buf);
    return buf;
}

HALA_EXPORT hala_device_buffer_t* hala_device_buffer_create(
    size_t size, hala_device_kind_t device_kind, int32_t device_id)
{
    return hala_device_buffer_create_internal(
        size,
        device_kind,
        device_id,
        HALA_DEVICE_BUFFER_POLICY_AUTO);
}

HALA_EXPORT hala_device_buffer_t* hala_device_buffer_create_with_policy(
    size_t                      size,
    hala_device_kind_t          device_kind,
    int32_t                     device_id,
    hala_device_buffer_policy_t policy)
{
    return hala_device_buffer_create_internal(size, device_kind, device_id, policy);
}

HALA_EXPORT hala_handle_t hala_device_buffer_new(
    size_t size, hala_device_kind_t device_kind, int32_t device_id)
{
    hala_device_buffer_t* buf = hala_device_buffer_create(size, device_kind, device_id);
    hala_handle_t handle;
    if (!buf) return HALA_HANDLE_NULL;
    handle = hala_handle_create(HALA_HANDLE_DEVICE, buf);
    if (hala_handle_is_null(&handle)) {
        hala_device_buffer_destroy(buf);
        return HALA_HANDLE_NULL;
    }
    return handle;
}

HALA_EXPORT hala_handle_t hala_device_buffer_new_with_policy(
    size_t                      size,
    hala_device_kind_t          device_kind,
    int32_t                     device_id,
    hala_device_buffer_policy_t policy)
{
    hala_device_buffer_t* buf = hala_device_buffer_create_with_policy(
        size,
        device_kind,
        device_id,
        policy);
    hala_handle_t handle;
    if (!buf) return HALA_HANDLE_NULL;
    handle = hala_handle_create(HALA_HANDLE_DEVICE, buf);
    if (hala_handle_is_null(&handle)) {
        hala_device_buffer_destroy(buf);
        return HALA_HANDLE_NULL;
    }
    return handle;
}

HALA_EXPORT hala_device_buffer_t* hala_device_buffer_ref(hala_device_buffer_t* buf) {
    if (!buf) return NULL;
    HALA_ATOMIC_INC(&buf->ref_count);
    return buf;
}

HALA_EXPORT void hala_device_buffer_unref(hala_device_buffer_t* buf) {
    if (!buf) return;
    if (HALA_ATOMIC_DEC(&buf->ref_count) > 0) {
        return;
    }
    hala_device_buffer_finalize(buf);
}

HALA_EXPORT void hala_device_buffer_destroy(hala_device_buffer_t* buf) {
    hala_device_buffer_unref(buf);
}

HALA_EXPORT hala_handle_t hala_device_buffer_borrow(hala_device_buffer_t* buf) {
    if (!buf) return HALA_HANDLE_NULL;
    return hala_handle_borrow(HALA_HANDLE_DEVICE, buf);
}

HALA_EXPORT hala_handle_t hala_device_buffer_borrow_handle(const hala_handle_t* handle) {
    hala_device_buffer_t* buf = NULL;
    if (!handle) return HALA_HANDLE_NULL;
    buf = (hala_device_buffer_t*)hala_handle_deref(handle, HALA_HANDLE_DEVICE);
    if (!buf) return HALA_HANDLE_NULL;
    return hala_device_buffer_borrow(buf);
}

HALA_EXPORT hala_handle_t hala_device_buffer_share(hala_device_buffer_t* buf) {
    hala_handle_t handle;
    if (!buf) return HALA_HANDLE_NULL;
    hala_device_buffer_ref(buf);
    handle = hala_handle_create(HALA_HANDLE_DEVICE, buf);
    if (hala_handle_is_null(&handle)) {
        hala_device_buffer_unref(buf);
        return HALA_HANDLE_NULL;
    }
    handle.ownership = (uint8_t)HALA_OWN_SHARED;
    return handle;
}

HALA_EXPORT hala_handle_t hala_device_buffer_share_handle(const hala_handle_t* handle) {
    hala_device_buffer_t* buf = NULL;
    if (!handle) return HALA_HANDLE_NULL;
    buf = (hala_device_buffer_t*)hala_handle_deref(handle, HALA_HANDLE_DEVICE);
    if (!buf) return HALA_HANDLE_NULL;
    return hala_device_buffer_share(buf);
}

HALA_EXPORT hala_status_t hala_device_buffer_describe(
    const hala_device_buffer_t* buf,
    hala_device_buffer_desc_t* out_desc)
{
    if (!buf || !out_desc) return HALA_ERR_NULL_PTR;
    memset(out_desc, 0, sizeof(*out_desc));
    out_desc->buffer_id = buf->buffer_id;
    out_desc->lease_id = buf->lease_id;
    out_desc->ref_count = (uint32_t)HALA_ATOMIC_LOAD(&buf->ref_count);
    out_desc->flags = buf->flags;
    out_desc->device_kind = buf->device_kind;
    out_desc->device_id = buf->device_id;
    out_desc->mem_type = buf->mem_type;
    out_desc->route_kind = buf->route_kind;
    out_desc->size = buf->size;
    out_desc->host_accessible = hala_device_buffer_host_visible(buf) ? 1 : 0;
    out_desc->cpu_fallback_active = (buf->flags & HALA_BFLAG_CPU_FALLBACK) ? 1 : 0;
    out_desc->backend_name = buf->backend_name ? buf->backend_name : hala_device_backend_name(buf->device_kind);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_device_buffer_describe_handle(
    const hala_handle_t* handle,
    hala_device_buffer_desc_t* out_desc)
{
    const hala_device_buffer_t* buf = NULL;
    if (!handle || !out_desc) return HALA_ERR_NULL_PTR;
    buf = (const hala_device_buffer_t*)hala_handle_deref(handle, HALA_HANDLE_DEVICE);
    if (!buf) return HALA_ERR_INVALID_ARG;
    return hala_device_buffer_describe(buf, out_desc);
}

HALA_EXPORT hala_status_t hala_device_buffer_copy(
    const hala_device_buffer_t* src, hala_device_buffer_t* dst, size_t size)
{
    if (!src || !dst) return HALA_ERR_NULL_PTR;
    if (!src->ptr || !dst->ptr) return HALA_ERR_NULL_PTR;
    if (size > src->size || size > dst->size) return HALA_ERR_SHAPE;
    if (size == 0 || src == dst) return HALA_OK;

    if (src->route_kind == HALA_DEVICE_ROUTE_BACKEND_NATIVE &&
        dst->route_kind == HALA_DEVICE_ROUTE_BACKEND_NATIVE &&
        src->backend_slot == dst->backend_slot)
    {
        const hala_device_backend_entry_t* backend = hala_device_buffer_backend(src);
        if (backend && backend->active && backend->ops.copy) {
            hala_status_t st = backend->ops.copy(src, dst, size, backend->user_data);
            if (st != HALA_ERR_UNSUPPORTED) {
                return st;
            }
        }
    }

    if (hala_device_buffer_host_visible(src) && hala_device_buffer_host_visible(dst)) {
        memmove(dst->ptr, src->ptr, size);
        return HALA_OK;
    }

    if (hala_device_buffer_host_visible(src)) {
        return hala_device_buffer_upload(dst, src->ptr, size);
    }

    if (hala_device_buffer_host_visible(dst)) {
        return hala_device_buffer_download(src, dst->ptr, size);
    }

    {
        uint8_t* bounce = (uint8_t*)hala_alloc(size);
        hala_status_t st = HALA_ERR_UNSUPPORTED;
        if (!bounce) {
            return HALA_ERR_ALLOC;
        }
        st = hala_device_buffer_download(src, bounce, size);
        if (st == HALA_OK) {
            st = hala_device_buffer_upload(dst, bounce, size);
        }
        hala_free(bounce);
        return st;
    }
}

HALA_EXPORT hala_status_t hala_device_buffer_copy_handle(
    const hala_handle_t* src_handle,
    const hala_handle_t* dst_handle,
    size_t size)
{
    const hala_device_buffer_t* src = NULL;
    hala_device_buffer_t* dst = NULL;
    if (!src_handle || !dst_handle) return HALA_ERR_NULL_PTR;
    src = (const hala_device_buffer_t*)hala_handle_deref(src_handle, HALA_HANDLE_DEVICE);
    dst = (hala_device_buffer_t*)hala_handle_deref(dst_handle, HALA_HANDLE_DEVICE);
    if (!src || !dst) return HALA_ERR_INVALID_ARG;
    return hala_device_buffer_copy(src, dst, size);
}

HALA_EXPORT hala_status_t hala_device_buffer_upload(
    hala_device_buffer_t* dst, const void* src_host, size_t size)
{
    const hala_device_backend_entry_t* backend = NULL;
    if (!dst || !src_host) return HALA_ERR_NULL_PTR;
    if (!dst->ptr || size > dst->size) return HALA_ERR_SHAPE;
    if (hala_device_buffer_host_visible(dst)) {
        memcpy(dst->ptr, src_host, size);
        return HALA_OK;
    }
    backend = hala_device_buffer_backend(dst);
    if (!backend || !backend->active || !backend->ops.upload) {
        return HALA_ERR_UNSUPPORTED;
    }
    return backend->ops.upload(dst, src_host, size, backend->user_data);
}

HALA_EXPORT hala_status_t hala_device_buffer_upload_handle(
    const hala_handle_t* dst_handle,
    const void* src_host,
    size_t size)
{
    hala_device_buffer_t* dst = NULL;
    if (!dst_handle || !src_host) return HALA_ERR_NULL_PTR;
    dst = (hala_device_buffer_t*)hala_handle_deref(dst_handle, HALA_HANDLE_DEVICE);
    if (!dst) return HALA_ERR_INVALID_ARG;
    return hala_device_buffer_upload(dst, src_host, size);
}

HALA_EXPORT hala_status_t hala_device_buffer_download(
    const hala_device_buffer_t* src, void* dst_host, size_t size)
{
    const hala_device_backend_entry_t* backend = NULL;
    if (!src || !dst_host) return HALA_ERR_NULL_PTR;
    if (!src->ptr || size > src->size) return HALA_ERR_SHAPE;
    if (hala_device_buffer_host_visible(src)) {
        memcpy(dst_host, src->ptr, size);
        return HALA_OK;
    }
    backend = hala_device_buffer_backend(src);
    if (!backend || !backend->active || !backend->ops.download) {
        return HALA_ERR_UNSUPPORTED;
    }
    return backend->ops.download(src, dst_host, size, backend->user_data);
}

HALA_EXPORT hala_status_t hala_device_buffer_download_handle(
    const hala_handle_t* src_handle,
    void* dst_host,
    size_t size)
{
    const hala_device_buffer_t* src = NULL;
    if (!src_handle || !dst_host) return HALA_ERR_NULL_PTR;
    src = (const hala_device_buffer_t*)hala_handle_deref(src_handle, HALA_HANDLE_DEVICE);
    if (!src) return HALA_ERR_INVALID_ARG;
    return hala_device_buffer_download(src, dst_host, size);
}

/* ================================================================
 *  5. Batch Layout
 * ================================================================ */

HALA_EXPORT hala_batch_layout_t hala_batch_layout_create(
    hala_scalar_type_t scalar_type, int32_t ndim,
    const int64_t* shape, int64_t batch_size, void* data)
{
    hala_batch_layout_t bl;
    memset(&bl, 0, sizeof(bl));

    bl.element_desc = hala_dense_desc_create(NULL, scalar_type, ndim, shape);
    bl.batch_size = batch_size;
    bl.batch_stride = hala_dense_desc_nbytes(&bl.element_desc);
    bl.base_data = data;
    bl.device_kind = HALA_DEVICE_CPU;
    bl.device_id = -1;

    return bl;
}

HALA_EXPORT void* hala_batch_layout_get(
    const hala_batch_layout_t* layout, int64_t index)
{
    if (!layout || !layout->base_data) return NULL;
    if (index < 0 || index >= layout->batch_size) return NULL;
    return (uint8_t*)layout->base_data + index * layout->batch_stride;
}

HALA_EXPORT hala_dense_desc_t hala_batch_layout_desc_at(
    const hala_batch_layout_t* layout, int64_t index)
{
    hala_dense_desc_t d;
    memset(&d, 0, sizeof(d));
    if (!layout) return d;

    d = layout->element_desc;
    d.data = hala_batch_layout_get(layout, index);
    return d;
}

HALA_EXPORT hala_status_t hala_batch_layout_validate(
    const hala_batch_layout_t* layout)
{
    if (!layout) return HALA_ERR_NULL_PTR;
    if (layout->batch_size <= 0) return HALA_ERR_SHAPE;
    if (layout->batch_stride <= 0) return HALA_ERR_SHAPE;
    if (!layout->base_data) return HALA_ERR_NULL_PTR;
    return HALA_OK;
}

HALA_EXPORT void hala_batch_layout_fprint(const hala_batch_layout_t* layout) {
    if (!layout) { fprintf(stderr, "[batch_layout: NULL]\n"); return; }
    const hala_scalar_desc_t* si = hala_scalar_info(layout->element_desc.scalar_type);
    fprintf(stderr, "batch_layout: %s batch=%lld stride=%lld shape=[",
            si ? si->name : "?",
            (long long)layout->batch_size,
            (long long)layout->batch_stride);
    for (int32_t i = 0; i < layout->element_desc.ndim; i++)
        fprintf(stderr, "%s%lld", i ? "," : "",
                (long long)layout->element_desc.shape[i]);
    fprintf(stderr, "]\n");
}
