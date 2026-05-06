/**
 * hala_gpu.c - HaLa C core: GPU computing module
 *
 * Portable GPU abstraction with:
 *   1. CPU fallback (SIMD-accelerated tiled algorithms) - always available
 *   2. Optional CUDA support (#ifdef HALA_CUDA)
 *   3. Optional OpenCL support (#ifdef HALA_OPENCL)
 *
 * Implements: backend abstraction, GPU arrays, linear algebra, FFT,
 *             neural network ops, custom kernels, memory management,
 *             compute dispatch, parallel primitives.
 *
 * Pure C11. Copyright (c) HaLa Project.
 */

#include "hala_array.h"
#include "hala_error_macros.h"
#include "hala_memory.h"
#include "hala_mempool.h"
#include "hala_simd.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <float.h>

#ifdef HALA_CUDA
#include <cuda_runtime.h>
#include <cublas_v2.h>
#include <cufft.h>
#endif

#ifdef HALA_OPENCL
#include <CL/cl.h>
#endif

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define HALA_GPU_TILE_SIZE   32
#define HALA_GPU_BLOCK_SIZE  256

/* ================================================================== */
/*  Section 1: GPU Backend Abstraction                                 */
/* ================================================================== */

typedef enum {
    HALA_BACKEND_CPU    = 0,
    HALA_BACKEND_CUDA   = 1,
    HALA_BACKEND_OPENCL = 2
} hala_gpu_backend_type_t;

typedef struct {
    char    name[64];
    int     id;
    int64_t total_memory;
    int     compute_major;
    int     compute_minor;
    int     multiprocessor_count;
    int     max_threads_per_block;
    int     warp_size;
} hala_gpu_device_info_t;

typedef struct {
    int64_t total;
    int64_t used;
    int64_t free_bytes;
} hala_gpu_mem_info_t;

typedef struct {
    hala_gpu_backend_type_t type;
    int                     device_id;
    int                     is_gpu;
    char                    device_name[128];
#ifdef HALA_CUDA
    cublasHandle_t          cublas_handle;
#endif
#ifdef HALA_OPENCL
    cl_context              cl_ctx;
    cl_command_queue        cl_queue;
    cl_device_id            cl_dev;
#endif
} hala_gpu_backend_t;

static hala_gpu_backend_t g_backend = {0};
static int g_backend_initialized = 0;

HALA_EXPORT void hala_gpu_mempool_destroy(void);
HALA_EXPORT size_t hala_gpu_mempool_cached_bytes(void);
HALA_EXPORT size_t hala_gpu_mempool_active_lease_bytes(void);
HALA_EXPORT size_t hala_gpu_mempool_total_allocated_bytes(void);
HALA_EXPORT size_t hala_gpu_mempool_total_used_bytes(void);
HALA_EXPORT void hala_gpu_shutdown(void);
HALA_EXPORT void* hala_gpu_malloc(size_t size);
HALA_EXPORT void hala_gpu_free(void* ptr);
HALA_EXPORT hala_status_t hala_gpu_memcpy_h2d(void *dst, const void *src, size_t size);
HALA_EXPORT hala_status_t hala_gpu_memcpy_d2h(void *dst, const void *src, size_t size);
HALA_EXPORT hala_status_t hala_gpu_memcpy_d2d(void *dst, const void *src, size_t size);
static size_t hala_gpu_mempool_limit_bytes(void);
static hala_status_t hala_gpu_mempool_ensure_ready(void);
static hala_status_t hala_gpu_register_device_buffer_backend(void);

/* -- Backend lifecycle ------------------------------------------------ */

HALA_EXPORT hala_status_t hala_gpu_init(int device_id, int force_cpu)
{
    (void)force_cpu;
    if (g_backend_initialized) return HALA_OK;
    memset(&g_backend, 0, sizeof(g_backend));
    g_backend.device_id = device_id;

#ifdef HALA_CUDA
    if (!force_cpu) {
        int dev_count = 0;
        if (cudaGetDeviceCount(&dev_count) == cudaSuccess && dev_count > 0) {
            if (device_id >= dev_count) device_id = 0;
            cudaSetDevice(device_id);
            g_backend.type = HALA_BACKEND_CUDA;
            g_backend.is_gpu = 1;
            struct cudaDeviceProp props;
            cudaGetDeviceProperties(&props, device_id);
            strncpy(g_backend.device_name, props.name, 127);
            cublasCreate(&g_backend.cublas_handle);
            g_backend_initialized = 1;
            if (hala_gpu_mempool_ensure_ready() != HALA_OK) {
                hala_gpu_shutdown();
                return HALA_ERR_ALLOC;
            }
            return HALA_OK;
        }
    }
#endif

#ifdef HALA_OPENCL
    if (!force_cpu) {
        cl_platform_id platform;
        cl_uint n_platforms = 0;
        if (clGetPlatformIDs(1, &platform, &n_platforms) == CL_SUCCESS && n_platforms > 0) {
            cl_device_id dev;
            if (clGetDeviceIDs(platform, CL_DEVICE_TYPE_GPU, 1, &dev, NULL) == CL_SUCCESS) {
                g_backend.cl_dev = dev;
                g_backend.cl_ctx = clCreateContext(NULL, 1, &dev, NULL, NULL, NULL);
                g_backend.cl_queue = clCreateCommandQueue(g_backend.cl_ctx, dev, 0, NULL);
                g_backend.type = HALA_BACKEND_OPENCL;
                g_backend.is_gpu = 1;
                clGetDeviceInfo(dev, CL_DEVICE_NAME, 128, g_backend.device_name, NULL);
                g_backend_initialized = 1;
                if (hala_gpu_mempool_ensure_ready() != HALA_OK) {
                    hala_gpu_shutdown();
                    return HALA_ERR_ALLOC;
                }
                return HALA_OK;
            }
        }
    }
#endif

    g_backend.type = HALA_BACKEND_CPU;
    g_backend.is_gpu = 0;
    strncpy(g_backend.device_name, "CPU", 127);
    g_backend_initialized = 1;
    if (hala_gpu_mempool_ensure_ready() != HALA_OK) {
        hala_gpu_shutdown();
        return HALA_ERR_ALLOC;
    }
    return HALA_OK;
}

HALA_EXPORT void hala_gpu_shutdown(void)
{
    if (!g_backend_initialized) return;
    hala_gpu_mempool_destroy();
#ifdef HALA_CUDA
    if (g_backend.type == HALA_BACKEND_CUDA)
        cublasDestroy(g_backend.cublas_handle);
#endif
#ifdef HALA_OPENCL
    if (g_backend.type == HALA_BACKEND_OPENCL) {
        clReleaseCommandQueue(g_backend.cl_queue);
        clReleaseContext(g_backend.cl_ctx);
    }
#endif
    memset(&g_backend, 0, sizeof(g_backend));
    g_backend_initialized = 0;
}

HALA_EXPORT int hala_gpu_is_available(void)
{
#ifdef HALA_CUDA
    int count = 0;
    if (cudaGetDeviceCount(&count) == cudaSuccess && count > 0) return 1;
#endif
#ifdef HALA_OPENCL
    cl_platform_id p; cl_uint np = 0;
    if (clGetPlatformIDs(1, &p, &np) == CL_SUCCESS && np > 0) {
        cl_device_id d;
        if (clGetDeviceIDs(p, CL_DEVICE_TYPE_GPU, 1, &d, NULL) == CL_SUCCESS) return 1;
    }
#endif
    return 0;
}

HALA_EXPORT int hala_gpu_device_count(void)
{
#ifdef HALA_CUDA
    int count = 0;
    if (cudaGetDeviceCount(&count) == cudaSuccess) return count;
#endif
    return 0;
}

HALA_EXPORT const char* hala_gpu_backend_name(void)
{
    switch (g_backend.type) {
        case HALA_BACKEND_CUDA:   return "cuda";
        case HALA_BACKEND_OPENCL: return "opencl";
        default:                  return "cpu";
    }
}

HALA_EXPORT const char* hala_gpu_device_name(void) { return g_backend.device_name; }
HALA_EXPORT int hala_gpu_is_gpu_backend(void) { return g_backend.is_gpu; }

HALA_EXPORT hala_status_t hala_gpu_get_device_info(int device_id, hala_gpu_device_info_t *info)
{
    if (!info) return HALA_ERR_NULL_PTR;
    memset(info, 0, sizeof(*info));
    info->id = device_id;
#ifdef HALA_CUDA
    struct cudaDeviceProp props;
    if (cudaGetDeviceProperties(&props, device_id) == cudaSuccess) {
        strncpy(info->name, props.name, 63);
        info->total_memory = (int64_t)props.totalGlobalMem;
        info->compute_major = props.major;
        info->compute_minor = props.minor;
        info->multiprocessor_count = props.multiProcessorCount;
        info->max_threads_per_block = props.maxThreadsPerBlock;
        info->warp_size = props.warpSize;
        return HALA_OK;
    }
#endif
    strncpy(info->name, "CPU", 63);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gpu_get_memory_info(hala_gpu_mem_info_t *info)
{
    if (!info) return HALA_ERR_NULL_PTR;
    memset(info, 0, sizeof(*info));
#ifdef HALA_CUDA
    if (g_backend.type == HALA_BACKEND_CUDA) {
        size_t free_mem, total_mem;
        cudaMemGetInfo(&free_mem, &total_mem);
        info->total = (int64_t)total_mem;
        info->free_bytes = (int64_t)free_mem;
        info->used = info->total - info->free_bytes;
        return HALA_OK;
    }
#endif
    info->total = (int64_t)hala_gpu_mempool_total_allocated_bytes();
    info->used = (int64_t)hala_gpu_mempool_active_lease_bytes();
    if (hala_gpu_mempool_limit_bytes() == (size_t)(-1)) {
        info->free_bytes = (int64_t)hala_gpu_mempool_cached_bytes();
    } else {
        size_t limit = hala_gpu_mempool_limit_bytes();
        size_t used_bytes = hala_gpu_mempool_total_used_bytes();
        size_t free_bytes = limit > used_bytes
            ? limit - used_bytes
            : 0u;
        info->free_bytes = (int64_t)free_bytes;
    }
    return HALA_OK;
}

HALA_EXPORT void hala_gpu_synchronize(void)
{
#ifdef HALA_CUDA
    if (g_backend.type == HALA_BACKEND_CUDA) cudaDeviceSynchronize();
#endif
#ifdef HALA_OPENCL
    if (g_backend.type == HALA_BACKEND_OPENCL) clFinish(g_backend.cl_queue);
#endif
}


/* ================================================================== */
/*  Section 2: GPU Memory Management                                   */
/* ================================================================== */

#define HALA_GPU_POOL_MAX_BLOCKS 256

typedef struct {
    void   *ptr;
    size_t  size;
    int     in_use;
    uint32_t lease_id;
    hala_device_mem_type_t mem_type;
    int32_t device_id;
} hala_gpu_pool_entry_t;

typedef struct {
    hala_gpu_pool_entry_t entries[HALA_GPU_POOL_MAX_BLOCKS];
    int                   count;
    size_t                total_allocated;
    size_t                total_used;
    size_t                limit;
    int                   cache_enabled;
    hala_lease_mgr_t*     lease_mgr;
} hala_gpu_mempool_t;

static hala_gpu_mempool_t g_mempool = {0};

static hala_gpu_pool_entry_t* hala_gpu_find_pool_entry(void* ptr)
{
    if (ptr == NULL) {
        return NULL;
    }
    for (int i = 0; i < g_mempool.count; ++i) {
        if (g_mempool.entries[i].ptr == ptr) {
            return &g_mempool.entries[i];
        }
    }
    return NULL;
}

static int32_t hala_gpu_current_device_id(void)
{
    return g_backend.is_gpu ? (int32_t)g_backend.device_id : -1;
}

static hala_device_mem_type_t hala_gpu_primary_mem_type(void)
{
#ifdef HALA_CUDA
    if (g_backend.type == HALA_BACKEND_CUDA) {
        return HALA_DEV_MEM_DEVICE;
    }
#endif
    return HALA_DEV_MEM_HOST;
}

static hala_status_t hala_gpu_mempool_ensure_ready(void)
{
    if (g_mempool.lease_mgr != NULL) {
        return HALA_OK;
    }
    hala_mempool_init();
    g_mempool.limit = g_mempool.limit > 0 ? g_mempool.limit : (size_t)(-1);
    g_mempool.lease_mgr = hala_global_lease_manager();
    return g_mempool.lease_mgr != NULL ? HALA_OK : HALA_ERR_ALLOC;
}

static void hala_gpu_pool_entry_release_lease(hala_gpu_pool_entry_t* entry)
{
    if (entry == NULL || g_mempool.lease_mgr == NULL || entry->lease_id == 0u) {
        return;
    }
    hala_lease_release(g_mempool.lease_mgr, entry->lease_id);
    entry->lease_id = 0u;
}

static hala_status_t hala_gpu_pool_entry_acquire_lease(
    hala_gpu_pool_entry_t* entry,
    hala_device_mem_type_t mem_type)
{
    hala_device_lease_t lease;

    if (entry == NULL || entry->ptr == NULL || entry->size == 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_gpu_mempool_ensure_ready() != HALA_OK) {
        return HALA_ERR_ALLOC;
    }

    hala_gpu_pool_entry_release_lease(entry);
    lease = hala_lease_acquire(
        g_mempool.lease_mgr,
        entry->ptr,
        entry->size,
        mem_type,
        hala_gpu_current_device_id());
    if (!lease.is_active || lease.lease_id == 0u) {
        return HALA_ERR_ALLOC;
    }

    entry->lease_id = lease.lease_id;
    entry->mem_type = mem_type;
    entry->device_id = hala_gpu_current_device_id();
    return HALA_OK;
}

static void hala_gpu_pool_entry_clear(hala_gpu_pool_entry_t* entry)
{
    if (entry == NULL) {
        return;
    }
    entry->ptr = NULL;
    entry->size = 0u;
    entry->in_use = 0;
    entry->lease_id = 0u;
    entry->mem_type = HALA_DEV_MEM_HOST;
    entry->device_id = -1;
}

static void hala_gpu_free_device_ptr(void* ptr)
{
    if (ptr == NULL) {
        return;
    }
#ifdef HALA_CUDA
    if (g_backend.type == HALA_BACKEND_CUDA) {
        cudaFree(ptr);
        return;
    }
#endif
    HALA_ALIGNED_FREE(ptr);
}

static void hala_gpu_mempool_trim_to_limit(size_t incoming_size)
{
    if (g_mempool.limit == (size_t)(-1) || incoming_size == 0u || incoming_size > g_mempool.limit) {
        return;
    }

    while (g_mempool.total_allocated + incoming_size > g_mempool.limit) {
        int released_any = 0;
        for (int i = 0; i < g_mempool.count; ++i) {
            hala_gpu_pool_entry_t* entry = &g_mempool.entries[i];
            if (entry->ptr == NULL || entry->in_use) {
                continue;
            }

            hala_gpu_pool_entry_release_lease(entry);
            hala_gpu_free_device_ptr(entry->ptr);
            g_mempool.total_allocated -= entry->size;
            hala_gpu_pool_entry_clear(entry);
            released_any = 1;

            if (g_mempool.total_allocated + incoming_size <= g_mempool.limit) {
                break;
            }
        }
        if (!released_any) {
            break;
        }
    }
}

HALA_EXPORT hala_status_t hala_gpu_mempool_init(size_t limit)
{
    hala_gpu_mempool_destroy();
    memset(&g_mempool, 0, sizeof(g_mempool));
    g_mempool.limit = limit > 0 ? limit : (size_t)(-1);
    g_mempool.cache_enabled = 1;
    return hala_gpu_mempool_ensure_ready();
}

HALA_EXPORT void hala_gpu_mempool_destroy(void)
{
    for (int i = 0; i < g_mempool.count; i++) {
        if (g_mempool.entries[i].ptr) {
            hala_gpu_pool_entry_release_lease(&g_mempool.entries[i]);
            hala_gpu_free_device_ptr(g_mempool.entries[i].ptr);
        }
    }
    memset(&g_mempool, 0, sizeof(g_mempool));
}

HALA_EXPORT void hala_gpu_mempool_free_unused(void)
{
    for (int i = 0; i < g_mempool.count; i++) {
        if (!g_mempool.entries[i].in_use && g_mempool.entries[i].ptr) {
            hala_gpu_pool_entry_release_lease(&g_mempool.entries[i]);
            hala_gpu_free_device_ptr(g_mempool.entries[i].ptr);
            g_mempool.total_allocated -= g_mempool.entries[i].size;
            hala_gpu_pool_entry_clear(&g_mempool.entries[i]);
        }
    }
}

HALA_EXPORT size_t hala_gpu_mempool_total_allocated_bytes(void)
{
    return g_mempool.total_allocated;
}

HALA_EXPORT size_t hala_gpu_mempool_total_used_bytes(void)
{
    return g_mempool.total_used;
}

HALA_EXPORT size_t hala_gpu_mempool_cached_bytes(void)
{
    return g_mempool.total_allocated >= g_mempool.total_used
        ? g_mempool.total_allocated - g_mempool.total_used
        : 0u;
}

HALA_EXPORT size_t hala_gpu_mempool_active_lease_count(void)
{
    return g_mempool.lease_mgr != NULL ? hala_lease_active_count(g_mempool.lease_mgr) : 0u;
}

HALA_EXPORT size_t hala_gpu_mempool_active_lease_bytes(void)
{
    return g_mempool.lease_mgr != NULL ? hala_lease_total_bytes(g_mempool.lease_mgr) : 0u;
}

HALA_EXPORT hala_status_t hala_gpu_mempool_describe_allocation(
    const void*          ptr,
    hala_device_lease_t* out_lease,
    size_t*              out_size)
{
    hala_gpu_pool_entry_t* entry = hala_gpu_find_pool_entry((void*)ptr);

    if (ptr == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (entry == NULL || entry->ptr == NULL || !entry->in_use) {
        return HALA_ERR_INVALID_ARG;
    }

    if (out_lease != NULL) {
        memset(out_lease, 0, sizeof(*out_lease));
        out_lease->ptr = entry->ptr;
        out_lease->size = entry->size;
        out_lease->mem_type = entry->mem_type;
        out_lease->device_id = entry->device_id;
        out_lease->lease_id = entry->lease_id;
        out_lease->is_active = entry->lease_id != 0u;
    }
    if (out_size != NULL) {
        *out_size = entry->size;
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gpu_mempool_clear_observed_lease(const void* ptr)
{
    hala_gpu_pool_entry_t* entry = hala_gpu_find_pool_entry((void*)ptr);

    if (ptr == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (entry == NULL || entry->ptr == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    entry->lease_id = 0u;
    return HALA_OK;
}

static size_t hala_gpu_mempool_limit_bytes(void)
{
    return g_mempool.limit;
}

static hala_status_t hala_gpu_device_buffer_backend_allocate(
    hala_device_buffer_t* buf,
    size_t                size,
    hala_device_kind_t    device_kind,
    int32_t               device_id,
    void*                 user_data)
{
    hala_gpu_pool_entry_t* entry = NULL;
    (void)user_data;

    if (buf == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (!g_backend_initialized) {
        return HALA_ERR_STATE;
    }
    if (device_kind != HALA_DEVICE_CUDA) {
        return HALA_ERR_UNSUPPORTED;
    }

    buf->ptr = hala_gpu_malloc(size);
    if (buf->ptr == NULL) {
        return HALA_ERR_ALLOC;
    }

    entry = hala_gpu_find_pool_entry(buf->ptr);
    if (entry == NULL) {
        hala_gpu_free(buf->ptr);
        buf->ptr = NULL;
        return HALA_ERR_INTERNAL;
    }

    buf->lease_id = entry->lease_id;
    buf->backend_cookie = entry;
    if (g_backend.is_gpu) {
        buf->mem_type = HALA_DEV_MEM_DEVICE;
        buf->route_kind = HALA_DEVICE_ROUTE_BACKEND_NATIVE;
    } else {
        buf->mem_type = HALA_DEV_MEM_STAGING;
        buf->route_kind = HALA_DEVICE_ROUTE_STAGING_FALLBACK;
        buf->flags &= ~HALA_BFLAG_BACKEND_NATIVE;
        buf->flags |= HALA_BFLAG_STAGING | HALA_BFLAG_CPU_FALLBACK | HALA_BFLAG_HOST_VISIBLE;
    }
    buf->device_id = g_backend.is_gpu ? device_id : -1;
    return HALA_OK;
}

static void hala_gpu_device_buffer_backend_release(
    hala_device_buffer_t* buf,
    void*                 user_data)
{
    hala_gpu_pool_entry_t* entry = NULL;
    (void)user_data;

    if (buf == NULL || buf->ptr == NULL) {
        return;
    }

    entry = (hala_gpu_pool_entry_t*)buf->backend_cookie;
    if (entry != NULL && entry->ptr == buf->ptr) {
        entry->lease_id = 0u;
    }
    hala_gpu_free(buf->ptr);
    buf->ptr = NULL;
}

static hala_status_t hala_gpu_device_buffer_backend_copy(
    const hala_device_buffer_t* src,
    hala_device_buffer_t*       dst,
    size_t                      size,
    void*                       user_data)
{
    (void)user_data;
    if (src == NULL || dst == NULL || src->ptr == NULL || dst->ptr == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (size > src->size || size > dst->size) {
        return HALA_ERR_SHAPE;
    }
    return hala_gpu_memcpy_d2d(dst->ptr, src->ptr, size);
}

static hala_status_t hala_gpu_device_buffer_backend_upload(
    hala_device_buffer_t* dst,
    const void*           src_host,
    size_t                size,
    void*                 user_data)
{
    (void)user_data;
    if (dst == NULL || src_host == NULL || dst->ptr == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (size > dst->size) {
        return HALA_ERR_SHAPE;
    }
    return hala_gpu_memcpy_h2d(dst->ptr, src_host, size);
}

static hala_status_t hala_gpu_device_buffer_backend_download(
    const hala_device_buffer_t* src,
    void*                       dst_host,
    size_t                      size,
    void*                       user_data)
{
    (void)user_data;
    if (src == NULL || dst_host == NULL || src->ptr == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (size > src->size) {
        return HALA_ERR_SHAPE;
    }
    return hala_gpu_memcpy_d2h(dst_host, src->ptr, size);
}

static hala_status_t hala_gpu_register_device_buffer_backend(void)
{
    hala_device_backend_ops_t ops;

    memset(&ops, 0, sizeof(ops));
    ops.backend_name = g_backend.is_gpu ? "legacy-gpu-cuda" : "legacy-gpu-fallback";
    ops.allocate = hala_gpu_device_buffer_backend_allocate;
    ops.release = hala_gpu_device_buffer_backend_release;
    ops.copy = hala_gpu_device_buffer_backend_copy;
    ops.upload = hala_gpu_device_buffer_backend_upload;
    ops.download = hala_gpu_device_buffer_backend_download;
    return hala_device_backend_register(HALA_DEVICE_CUDA, &ops, NULL);
}

/* -- Device memory allocation ----------------------------------------- */

HALA_EXPORT void* hala_gpu_malloc(size_t size)
{
    if (size == 0) return NULL;
    if (hala_gpu_mempool_ensure_ready() != HALA_OK) {
        return NULL;
    }
    /* Cached reuse is explicit opt-in via hala_gpu_mempool_init(). */
    if (g_mempool.cache_enabled) {
        for (int i = 0; i < g_mempool.count; i++) {
            if (!g_mempool.entries[i].in_use && g_mempool.entries[i].size >= size) {
                g_mempool.entries[i].in_use = 1;
                g_mempool.total_used += g_mempool.entries[i].size;
                if (hala_gpu_pool_entry_acquire_lease(
                        &g_mempool.entries[i],
                        hala_gpu_primary_mem_type()) != HALA_OK) {
                    g_mempool.entries[i].in_use = 0;
                    g_mempool.total_used -= g_mempool.entries[i].size;
                    return NULL;
                }
                return g_mempool.entries[i].ptr;
            }
        }
    }
    hala_gpu_mempool_trim_to_limit(size);
    if (g_mempool.cache_enabled &&
        g_mempool.limit != (size_t)(-1) &&
        (size > g_mempool.limit || g_mempool.total_allocated + size > g_mempool.limit)) {
        return NULL;
    }
    void *ptr = NULL;
#ifdef HALA_CUDA
    if (g_backend.type == HALA_BACKEND_CUDA) {
        if (cudaMalloc(&ptr, size) != cudaSuccess) return NULL;
    } else
#endif
    {
        ptr = HALA_ALIGNED_ALLOC(size, HALA_ALIGNMENT);
    }
    if (ptr && g_mempool.count < HALA_GPU_POOL_MAX_BLOCKS) {
        int idx = g_mempool.count++;
        g_mempool.entries[idx].ptr = ptr;
        g_mempool.entries[idx].size = size;
        g_mempool.entries[idx].in_use = 1;
        g_mempool.entries[idx].lease_id = 0u;
        g_mempool.entries[idx].mem_type = hala_gpu_primary_mem_type();
        g_mempool.entries[idx].device_id = hala_gpu_current_device_id();
        g_mempool.total_allocated += size;
        g_mempool.total_used += size;
        if (hala_gpu_pool_entry_acquire_lease(
                &g_mempool.entries[idx],
                g_mempool.entries[idx].mem_type) != HALA_OK) {
            g_mempool.total_allocated -= size;
            g_mempool.total_used -= size;
            hala_gpu_free_device_ptr(ptr);
            hala_gpu_pool_entry_clear(&g_mempool.entries[idx]);
            g_mempool.count -= 1;
            return NULL;
        }
    } else if (ptr) {
        /* When the registry is full we still hand memory to the caller,
           but it bypasses caching and lease observability. */
        return ptr;
    }
    return ptr;
}

HALA_EXPORT void hala_gpu_free(void *ptr)
{
    if (!ptr) return;
    for (int i = 0; i < g_mempool.count; i++) {
        if (g_mempool.entries[i].ptr == ptr) {
            if (!g_mempool.entries[i].in_use) {
                return;
            }
            g_mempool.entries[i].in_use = 0;
            g_mempool.total_used -= g_mempool.entries[i].size;
            hala_gpu_pool_entry_release_lease(&g_mempool.entries[i]);
            if (!g_mempool.cache_enabled) {
                g_mempool.total_allocated -= g_mempool.entries[i].size;
                hala_gpu_free_device_ptr(g_mempool.entries[i].ptr);
                hala_gpu_pool_entry_clear(&g_mempool.entries[i]);
                while (g_mempool.count > 0 &&
                       g_mempool.entries[g_mempool.count - 1].ptr == NULL) {
                    g_mempool.count--;
                }
            }
            return;
        }
    }
#ifdef HALA_CUDA
    if (g_backend.type == HALA_BACKEND_CUDA) cudaFree(ptr);
    else
#endif
        HALA_ALIGNED_FREE(ptr);
}

HALA_EXPORT void* hala_gpu_calloc(size_t count, size_t elem_size)
{
    if (count > 0 && elem_size > ((size_t)(-1) / count)) {
        return NULL;
    }
    size_t total = count * elem_size;
    void *ptr = hala_gpu_malloc(total);
    if (ptr) {
#ifdef HALA_CUDA
        if (g_backend.type == HALA_BACKEND_CUDA) cudaMemset(ptr, 0, total);
        else
#endif
            memset(ptr, 0, total);
    }
    return ptr;
}

/* -- Pinned memory ---------------------------------------------------- */

HALA_EXPORT void* hala_gpu_malloc_pinned(size_t size)
{
#ifdef HALA_CUDA
    if (g_backend.type == HALA_BACKEND_CUDA) {
        void *ptr = NULL;
        if (cudaMallocHost(&ptr, size) == cudaSuccess) return ptr;
        return NULL;
    }
#endif
    return HALA_ALIGNED_ALLOC(size, HALA_ALIGNMENT);
}

HALA_EXPORT void hala_gpu_free_pinned(void *ptr)
{
    if (!ptr) return;
#ifdef HALA_CUDA
    if (g_backend.type == HALA_BACKEND_CUDA) { cudaFreeHost(ptr); return; }
#endif
    HALA_ALIGNED_FREE(ptr);
}

/* -- Host-Device transfers -------------------------------------------- */

HALA_EXPORT hala_status_t hala_gpu_memcpy_h2d(void *dst, const void *src, size_t size)
{
    if (!dst || !src) return HALA_ERR_NULL_PTR;
#ifdef HALA_CUDA
    if (g_backend.type == HALA_BACKEND_CUDA)
        return cudaMemcpy(dst, src, size, cudaMemcpyHostToDevice) == cudaSuccess ? HALA_OK : HALA_ERR_ALLOC;
#endif
    memcpy(dst, src, size);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gpu_memcpy_d2h(void *dst, const void *src, size_t size)
{
    if (!dst || !src) return HALA_ERR_NULL_PTR;
#ifdef HALA_CUDA
    if (g_backend.type == HALA_BACKEND_CUDA)
        return cudaMemcpy(dst, src, size, cudaMemcpyDeviceToHost) == cudaSuccess ? HALA_OK : HALA_ERR_ALLOC;
#endif
    memcpy(dst, src, size);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gpu_memcpy_d2d(void *dst, const void *src, size_t size)
{
    if (!dst || !src) return HALA_ERR_NULL_PTR;
#ifdef HALA_CUDA
    if (g_backend.type == HALA_BACKEND_CUDA)
        return cudaMemcpy(dst, src, size, cudaMemcpyDeviceToDevice) == cudaSuccess ? HALA_OK : HALA_ERR_ALLOC;
#endif
    memcpy(dst, src, size);
    return HALA_OK;
}

/* -- Unified memory --------------------------------------------------- */

HALA_EXPORT void* hala_gpu_malloc_unified(size_t size)
{
#ifdef HALA_CUDA
    if (g_backend.type == HALA_BACKEND_CUDA) {
        void *ptr = NULL;
        if (cudaMallocManaged(&ptr, size, cudaMemAttachGlobal) == cudaSuccess) return ptr;
        return NULL;
    }
#endif
    return HALA_ALIGNED_ALLOC(size, HALA_ALIGNMENT);
}

HALA_EXPORT void hala_gpu_free_unified(void *ptr)
{
    if (!ptr) return;
#ifdef HALA_CUDA
    if (g_backend.type == HALA_BACKEND_CUDA) { cudaFree(ptr); return; }
#endif
    HALA_ALIGNED_FREE(ptr);
}

/* ================================================================== */
/*  Section 3: GPU Array Type                                          */
/* ================================================================== */

typedef struct {
    void   *data;          /* device pointer (or host for CPU backend) */
    int64_t shape[HALA_MAX_DIMS];
    int     ndim;
    int64_t size;          /* total elements */
    size_t  elem_size;     /* bytes per element */
    int     dtype;         /* hala_dtype_t */
    int     on_device;     /* 1 if on GPU, 0 if host */
} hala_gpu_array_t;

HALA_EXPORT hala_gpu_array_t* hala_gpu_array_create(const int64_t *shape, int ndim, int dtype)
{
    if (!shape || ndim <= 0 || ndim > HALA_MAX_DIMS) return NULL;
    hala_gpu_array_t *arr = (hala_gpu_array_t*)hala_calloc(1u, sizeof(hala_gpu_array_t));
    if (!arr) return NULL;
    arr->ndim = ndim;
    arr->dtype = dtype;
    arr->elem_size = (dtype == HALA_FLOAT64) ? 8 : 4;
    arr->size = 1;
    for (int i = 0; i < ndim; i++) {
        arr->shape[i] = shape[i];
        arr->size *= shape[i];
    }
    arr->data = hala_gpu_malloc(arr->size * arr->elem_size);
    if (!arr->data) { hala_free(arr); return NULL; }
    arr->on_device = g_backend.is_gpu;
    return arr;
}

HALA_EXPORT void hala_gpu_array_destroy(hala_gpu_array_t *arr)
{
    if (!arr) return;
    if (arr->data) hala_gpu_free(arr->data);
    hala_free(arr);
}

HALA_EXPORT hala_gpu_array_t* hala_gpu_array_from_host(const void *host_data,
    const int64_t *shape, int ndim, int dtype)
{
    hala_gpu_array_t *arr = hala_gpu_array_create(shape, ndim, dtype);
    if (!arr) return NULL;
    hala_gpu_memcpy_h2d(arr->data, host_data, arr->size * arr->elem_size);
    return arr;
}

HALA_EXPORT hala_status_t hala_gpu_array_to_host(const hala_gpu_array_t *arr, void *host_data)
{
    if (!arr || !host_data) return HALA_ERR_NULL_PTR;
    return hala_gpu_memcpy_d2h(host_data, arr->data, arr->size * arr->elem_size);
}

HALA_EXPORT hala_gpu_array_t* hala_gpu_array_clone(const hala_gpu_array_t *src)
{
    if (!src) return NULL;
    hala_gpu_array_t *dst = hala_gpu_array_create(src->shape, src->ndim, src->dtype);
    if (!dst) return NULL;
    hala_gpu_memcpy_d2d(dst->data, src->data, src->size * src->elem_size);
    return dst;
}

HALA_EXPORT hala_status_t hala_gpu_array_fill(hala_gpu_array_t *arr, double value)
{
    if (!arr) return HALA_ERR_NULL_PTR;
    if (arr->dtype == HALA_FLOAT64) {
        double *p = (double*)arr->data;
        for (int64_t i = 0; i < arr->size; i++) p[i] = value;
    } else {
        float *p = (float*)arr->data;
        float v = (float)value;
        for (int64_t i = 0; i < arr->size; i++) p[i] = v;
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gpu_array_zeros(hala_gpu_array_t *arr)
{
    if (!arr) return HALA_ERR_NULL_PTR;
#ifdef HALA_CUDA
    if (g_backend.type == HALA_BACKEND_CUDA) {
        cudaMemset(arr->data, 0, arr->size * arr->elem_size);
        return HALA_OK;
    }
#endif
    memset(arr->data, 0, arr->size * arr->elem_size);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gpu_array_copy(hala_gpu_array_t *dst, const hala_gpu_array_t *src)
{
    if (!dst || !src) return HALA_ERR_NULL_PTR;
    if (dst->size != src->size || dst->dtype != src->dtype) return HALA_ERR_SHAPE;
    return hala_gpu_memcpy_d2d(dst->data, src->data, src->size * src->elem_size);
}

/* ================================================================== */
/*  Section 4: GPU Linear Algebra (CPU fallback with SIMD tiling)      */
/* ================================================================== */

/* -- GEMM: C = alpha*A*B + beta*C (tiled, SIMD-friendly) ------------- */

static void cpu_sgemm_tiled(int M, int N, int K, float alpha,
    const float *A, const float *B, float beta, float *C)
{
    if (beta == 0.0f)
        memset(C, 0, (size_t)M * N * sizeof(float));
    else if (beta != 1.0f)
        for (int64_t i = 0; i < (int64_t)M * N; i++) C[i] *= beta;

    for (int i0 = 0; i0 < M; i0 += HALA_GPU_TILE_SIZE) {
        int imax = (i0 + HALA_GPU_TILE_SIZE < M) ? i0 + HALA_GPU_TILE_SIZE : M;
        for (int j0 = 0; j0 < N; j0 += HALA_GPU_TILE_SIZE) {
            int jmax = (j0 + HALA_GPU_TILE_SIZE < N) ? j0 + HALA_GPU_TILE_SIZE : N;
            for (int k0 = 0; k0 < K; k0 += HALA_GPU_TILE_SIZE) {
                int kmax = (k0 + HALA_GPU_TILE_SIZE < K) ? k0 + HALA_GPU_TILE_SIZE : K;
                for (int i = i0; i < imax; i++)
                    for (int k = k0; k < kmax; k++) {
                        float a_ik = alpha * A[i * K + k];
                        for (int j = j0; j < jmax; j++)
                            C[i * N + j] += a_ik * B[k * N + j];
                    }
            }
        }
    }
}

static void cpu_dgemm_tiled(int M, int N, int K, double alpha,
    const double *A, const double *B, double beta, double *C)
{
    if (beta == 0.0)
        memset(C, 0, (size_t)M * N * sizeof(double));
    else if (beta != 1.0)
        for (int64_t i = 0; i < (int64_t)M * N; i++) C[i] *= beta;

    for (int i0 = 0; i0 < M; i0 += HALA_GPU_TILE_SIZE) {
        int imax = (i0 + HALA_GPU_TILE_SIZE < M) ? i0 + HALA_GPU_TILE_SIZE : M;
        for (int j0 = 0; j0 < N; j0 += HALA_GPU_TILE_SIZE) {
            int jmax = (j0 + HALA_GPU_TILE_SIZE < N) ? j0 + HALA_GPU_TILE_SIZE : N;
            for (int k0 = 0; k0 < K; k0 += HALA_GPU_TILE_SIZE) {
                int kmax = (k0 + HALA_GPU_TILE_SIZE < K) ? k0 + HALA_GPU_TILE_SIZE : K;
                for (int i = i0; i < imax; i++)
                    for (int k = k0; k < kmax; k++) {
                        double a_ik = alpha * A[i * K + k];
                        for (int j = j0; j < jmax; j++)
                            C[i * N + j] += a_ik * B[k * N + j];
                    }
            }
        }
    }
}

HALA_EXPORT hala_status_t hala_gpu_gemm(int M, int N, int K, double alpha,
    const hala_gpu_array_t *A, const hala_gpu_array_t *B,
    double beta, hala_gpu_array_t *C)
{
    if (!A || !B || !C) return HALA_ERR_NULL_PTR;
#ifdef HALA_CUDA
    if (g_backend.type == HALA_BACKEND_CUDA) {
        if (A->dtype == HALA_FLOAT32) {
            float fa = (float)alpha, fb = (float)beta;
            cublasSgemm(g_backend.cublas_handle, CUBLAS_OP_N, CUBLAS_OP_N,
                N, M, K, &fa, (float*)B->data, N, (float*)A->data, K, &fb, (float*)C->data, N);
        } else {
            cublasDgemm(g_backend.cublas_handle, CUBLAS_OP_N, CUBLAS_OP_N,
                N, M, K, &alpha, (double*)B->data, N, (double*)A->data, K, &beta, (double*)C->data, N);
        }
        return HALA_OK;
    }
#endif
    if (A->dtype == HALA_FLOAT32)
        cpu_sgemm_tiled(M, N, K, (float)alpha, (float*)A->data, (float*)B->data, (float)beta, (float*)C->data);
    else
        cpu_dgemm_tiled(M, N, K, alpha, (double*)A->data, (double*)B->data, beta, (double*)C->data);
    return HALA_OK;
}

/* -- Matrix-vector: y = alpha*A*x + beta*y ----------------------------- */

HALA_EXPORT hala_status_t hala_gpu_gemv(int M, int N, double alpha,
    const hala_gpu_array_t *A, const hala_gpu_array_t *x,
    double beta, hala_gpu_array_t *y)
{
    if (!A || !x || !y) return HALA_ERR_NULL_PTR;
#ifdef HALA_CUDA
    if (g_backend.type == HALA_BACKEND_CUDA) {
        if (A->dtype == HALA_FLOAT32) {
            float fa = (float)alpha, fb = (float)beta;
            cublasSgemv(g_backend.cublas_handle, CUBLAS_OP_T, N, M, &fa,
                (float*)A->data, N, (float*)x->data, 1, &fb, (float*)y->data, 1);
        } else {
            cublasDgemv(g_backend.cublas_handle, CUBLAS_OP_T, N, M, &alpha,
                (double*)A->data, N, (double*)x->data, 1, &beta, (double*)y->data, 1);
        }
        return HALA_OK;
    }
#endif
    if (A->dtype == HALA_FLOAT32) {
        float *a = (float*)A->data, *xp = (float*)x->data, *yp = (float*)y->data;
        float fa = (float)alpha, fb = (float)beta;
        for (int i = 0; i < M; i++) {
            float sum = 0.0f;
            for (int j = 0; j < N; j++) sum += a[i * N + j] * xp[j];
            yp[i] = fa * sum + fb * yp[i];
        }
    } else {
        double *a = (double*)A->data, *xp = (double*)x->data, *yp = (double*)y->data;
        for (int i = 0; i < M; i++) {
            double sum = 0.0;
            for (int j = 0; j < N; j++) sum += a[i * N + j] * xp[j];
            yp[i] = alpha * sum + beta * yp[i];
        }
    }
    return HALA_OK;
}

/* -- Dot product ------------------------------------------------------ */

HALA_EXPORT double hala_gpu_dot(const hala_gpu_array_t *a, const hala_gpu_array_t *b)
{
    if (!a || !b || a->size != b->size) return 0.0;
#ifdef HALA_CUDA
    if (g_backend.type == HALA_BACKEND_CUDA) {
        if (a->dtype == HALA_FLOAT32) {
            float result;
            cublasSdot(g_backend.cublas_handle, (int)a->size, (float*)a->data, 1, (float*)b->data, 1, &result);
            return (double)result;
        } else {
            double result;
            cublasDdot(g_backend.cublas_handle, (int)a->size, (double*)a->data, 1, (double*)b->data, 1, &result);
            return result;
        }
    }
#endif
    double sum = 0.0;
    if (a->dtype == HALA_FLOAT32) {
        float *ap = (float*)a->data, *bp = (float*)b->data;
        for (int64_t i = 0; i < a->size; i++) sum += (double)ap[i] * bp[i];
    } else {
        double *ap = (double*)a->data, *bp = (double*)b->data;
        for (int64_t i = 0; i < a->size; i++) sum += ap[i] * bp[i];
    }
    return sum;
}

/* -- Nrm2 ------------------------------------------------------------- */

HALA_EXPORT double hala_gpu_nrm2(const hala_gpu_array_t *a)
{
    if (!a) return 0.0;
#ifdef HALA_CUDA
    if (g_backend.type == HALA_BACKEND_CUDA) {
        if (a->dtype == HALA_FLOAT32) {
            float r; cublasSnrm2(g_backend.cublas_handle, (int)a->size, (float*)a->data, 1, &r);
            return (double)r;
        } else {
            double r; cublasDnrm2(g_backend.cublas_handle, (int)a->size, (double*)a->data, 1, &r);
            return r;
        }
    }
#endif
    double sum = 0.0;
    if (a->dtype == HALA_FLOAT32) {
        float *p = (float*)a->data;
        for (int64_t i = 0; i < a->size; i++) sum += (double)p[i] * p[i];
    } else {
        double *p = (double*)a->data;
        for (int64_t i = 0; i < a->size; i++) sum += p[i] * p[i];
    }
    return sqrt(sum);
}

/* -- AXPY: y = alpha*x + y -------------------------------------------- */

HALA_EXPORT hala_status_t hala_gpu_axpy(int64_t n, double alpha,
    const hala_gpu_array_t *x, hala_gpu_array_t *y)
{
    if (!x || !y) return HALA_ERR_NULL_PTR;
#ifdef HALA_CUDA
    if (g_backend.type == HALA_BACKEND_CUDA) {
        if (x->dtype == HALA_FLOAT32) {
            float fa = (float)alpha;
            cublasSaxpy(g_backend.cublas_handle, (int)n, &fa, (float*)x->data, 1, (float*)y->data, 1);
        } else {
            cublasDaxpy(g_backend.cublas_handle, (int)n, &alpha, (double*)x->data, 1, (double*)y->data, 1);
        }
        return HALA_OK;
    }
#endif
    if (x->dtype == HALA_FLOAT32) {
        float *xp = (float*)x->data, *yp = (float*)y->data;
        float fa = (float)alpha;
        for (int64_t i = 0; i < n; i++) yp[i] += fa * xp[i];
    } else {
        double *xp = (double*)x->data, *yp = (double*)y->data;
        for (int64_t i = 0; i < n; i++) yp[i] += alpha * xp[i];
    }
    return HALA_OK;
}

/* -- Scale: x = alpha*x ----------------------------------------------- */

HALA_EXPORT hala_status_t hala_gpu_scal(int64_t n, double alpha, hala_gpu_array_t *x)
{
    if (!x) return HALA_ERR_NULL_PTR;
#ifdef HALA_CUDA
    if (g_backend.type == HALA_BACKEND_CUDA) {
        if (x->dtype == HALA_FLOAT32) {
            float fa = (float)alpha;
            cublasSscal(g_backend.cublas_handle, (int)n, &fa, (float*)x->data, 1);
        } else {
            cublasDscal(g_backend.cublas_handle, (int)n, &alpha, (double*)x->data, 1);
        }
        return HALA_OK;
    }
#endif
    if (x->dtype == HALA_FLOAT32) {
        float *p = (float*)x->data; float fa = (float)alpha;
        for (int64_t i = 0; i < n; i++) p[i] *= fa;
    } else {
        double *p = (double*)x->data;
        for (int64_t i = 0; i < n; i++) p[i] *= alpha;
    }
    return HALA_OK;
}

/* -- Matrix transpose ------------------------------------------------- */

HALA_EXPORT hala_status_t hala_gpu_transpose(const hala_gpu_array_t *src, hala_gpu_array_t *dst)
{
    if (!src || !dst) return HALA_ERR_NULL_PTR;
    if (src->ndim != 2 || dst->ndim != 2) return HALA_ERR_SHAPE;
    int M = (int)src->shape[0], N = (int)src->shape[1];
    if (dst->shape[0] != N || dst->shape[1] != M) return HALA_ERR_SHAPE;

    if (src->dtype == HALA_FLOAT32) {
        float *s = (float*)src->data, *d = (float*)dst->data;
        for (int i = 0; i < M; i++)
            for (int j = 0; j < N; j++)
                d[j * M + i] = s[i * N + j];
    } else {
        double *s = (double*)src->data, *d = (double*)dst->data;
        for (int i = 0; i < M; i++)
            for (int j = 0; j < N; j++)
                d[j * M + i] = s[i * N + j];
    }
    return HALA_OK;
}

/* ================================================================== */
/*  Section 5: Element-wise Operations                                 */
/* ================================================================== */

#define GPU_ELEMWISE_UNARY(name, op_f32, op_f64)                          \
HALA_EXPORT hala_status_t hala_gpu_##name(const hala_gpu_array_t *src,    \
    hala_gpu_array_t *dst)                                                \
{                                                                         \
    if (!src || !dst) return HALA_ERR_NULL_PTR;                           \
    if (src->size != dst->size) return HALA_ERR_SHAPE;                    \
    if (src->dtype == HALA_FLOAT32) {                                     \
        float *s = (float*)src->data, *d = (float*)dst->data;            \
        for (int64_t i = 0; i < src->size; i++) d[i] = op_f32;           \
    } else {                                                              \
        double *s = (double*)src->data, *d = (double*)dst->data;         \
        for (int64_t i = 0; i < src->size; i++) d[i] = op_f64;           \
    }                                                                     \
    return HALA_OK;                                                       \
}

GPU_ELEMWISE_UNARY(exp,     expf(s[i]),    exp(s[i]))
GPU_ELEMWISE_UNARY(log,     logf(s[i]),    log(s[i]))
GPU_ELEMWISE_UNARY(sqrt_e,  sqrtf(s[i]),   sqrt(s[i]))
GPU_ELEMWISE_UNARY(abs_e,   fabsf(s[i]),   fabs(s[i]))
GPU_ELEMWISE_UNARY(neg,     -s[i],         -s[i])
GPU_ELEMWISE_UNARY(sin_e,   sinf(s[i]),    sin(s[i]))
GPU_ELEMWISE_UNARY(cos_e,   cosf(s[i]),    cos(s[i]))
GPU_ELEMWISE_UNARY(tanh_e,  tanhf(s[i]),   tanh(s[i]))
GPU_ELEMWISE_UNARY(sigmoid, 1.0f/(1.0f+expf(-s[i])), 1.0/(1.0+exp(-s[i])))
GPU_ELEMWISE_UNARY(relu,    (s[i] > 0 ? s[i] : 0), (s[i] > 0 ? s[i] : 0))
GPU_ELEMWISE_UNARY(square,  s[i]*s[i],     s[i]*s[i])
GPU_ELEMWISE_UNARY(rsqrt,   1.0f/sqrtf(s[i]), 1.0/sqrt(s[i]))
GPU_ELEMWISE_UNARY(recip,   1.0f/s[i],     1.0/s[i])

#define GPU_ELEMWISE_BINARY(name, op_f32, op_f64)                         \
HALA_EXPORT hala_status_t hala_gpu_##name(const hala_gpu_array_t *a,      \
    const hala_gpu_array_t *b, hala_gpu_array_t *c)                       \
{                                                                         \
    if (!a || !b || !c) return HALA_ERR_NULL_PTR;                         \
    if (a->size != b->size || a->size != c->size) return HALA_ERR_SHAPE;  \
    if (a->dtype == HALA_FLOAT32) {                                       \
        float *ap=(float*)a->data, *bp=(float*)b->data, *cp=(float*)c->data; \
        for (int64_t i = 0; i < a->size; i++) cp[i] = op_f32;            \
    } else {                                                              \
        double *ap=(double*)a->data, *bp=(double*)b->data, *cp=(double*)c->data; \
        for (int64_t i = 0; i < a->size; i++) cp[i] = op_f64;            \
    }                                                                     \
    return HALA_OK;                                                       \
}

GPU_ELEMWISE_BINARY(add_e,  ap[i]+bp[i],  ap[i]+bp[i])
GPU_ELEMWISE_BINARY(sub_e,  ap[i]-bp[i],  ap[i]-bp[i])
GPU_ELEMWISE_BINARY(mul_e,  ap[i]*bp[i],  ap[i]*bp[i])
GPU_ELEMWISE_BINARY(div_e,  ap[i]/bp[i],  ap[i]/bp[i])
GPU_ELEMWISE_BINARY(pow_e,  powf(ap[i],bp[i]), pow(ap[i],bp[i]))
GPU_ELEMWISE_BINARY(max_e,  (ap[i]>bp[i]?ap[i]:bp[i]), (ap[i]>bp[i]?ap[i]:bp[i]))
GPU_ELEMWISE_BINARY(min_e,  (ap[i]<bp[i]?ap[i]:bp[i]), (ap[i]<bp[i]?ap[i]:bp[i]))

/* -- Scalar operations on arrays -------------------------------------- */

HALA_EXPORT hala_status_t hala_gpu_add_scalar(hala_gpu_array_t *arr, double val)
{
    if (!arr) return HALA_ERR_NULL_PTR;
    if (arr->dtype == HALA_FLOAT32) {
        float *p = (float*)arr->data; float v = (float)val;
        for (int64_t i = 0; i < arr->size; i++) p[i] += v;
    } else {
        double *p = (double*)arr->data;
        for (int64_t i = 0; i < arr->size; i++) p[i] += val;
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gpu_mul_scalar(hala_gpu_array_t *arr, double val)
{
    if (!arr) return HALA_ERR_NULL_PTR;
    if (arr->dtype == HALA_FLOAT32) {
        float *p = (float*)arr->data; float v = (float)val;
        for (int64_t i = 0; i < arr->size; i++) p[i] *= v;
    } else {
        double *p = (double*)arr->data;
        for (int64_t i = 0; i < arr->size; i++) p[i] *= val;
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gpu_clamp(hala_gpu_array_t *arr, double lo, double hi)
{
    if (!arr) return HALA_ERR_NULL_PTR;
    if (arr->dtype == HALA_FLOAT32) {
        float *p = (float*)arr->data;
        float flo = (float)lo, fhi = (float)hi;
        for (int64_t i = 0; i < arr->size; i++) {
            if (p[i] < flo) p[i] = flo;
            else if (p[i] > fhi) p[i] = fhi;
        }
    } else {
        double *p = (double*)arr->data;
        for (int64_t i = 0; i < arr->size; i++) {
            if (p[i] < lo) p[i] = lo;
            else if (p[i] > hi) p[i] = hi;
        }
    }
    return HALA_OK;
}

/* ================================================================== */
/*  Section 6: Reduction Operations                                    */
/* ================================================================== */

HALA_EXPORT double hala_gpu_sum(const hala_gpu_array_t *a)
{
    if (!a) return 0.0;
    /* Kahan summation for numerical stability */
    if (a->dtype == HALA_FLOAT32) {
        float *p = (float*)a->data;
        float s = 0.0f, c = 0.0f;
        for (int64_t i = 0; i < a->size; i++) {
            float y = p[i] - c, t = s + y;
            c = (t - s) - y; s = t;
        }
        return (double)s;
    } else {
        double *p = (double*)a->data;
        double s = 0.0, c = 0.0;
        for (int64_t i = 0; i < a->size; i++) {
            double y = p[i] - c, t = s + y;
            c = (t - s) - y; s = t;
        }
        return s;
    }
}

HALA_EXPORT double hala_gpu_mean(const hala_gpu_array_t *a)
{
    if (!a || a->size == 0) return 0.0;
    return hala_gpu_sum(a) / (double)a->size;
}

HALA_EXPORT double hala_gpu_variance(const hala_gpu_array_t *a)
{
    if (!a || a->size < 2) return 0.0;
    double mean = hala_gpu_mean(a);
    double var = 0.0;
    if (a->dtype == HALA_FLOAT32) {
        float *p = (float*)a->data;
        for (int64_t i = 0; i < a->size; i++) {
            double d = (double)p[i] - mean; var += d * d;
        }
    } else {
        double *p = (double*)a->data;
        for (int64_t i = 0; i < a->size; i++) {
            double d = p[i] - mean; var += d * d;
        }
    }
    return var / (double)(a->size - 1);
}

HALA_EXPORT double hala_gpu_reduce_max(const hala_gpu_array_t *a)
{
    if (!a || a->size == 0) return -INFINITY;
    if (a->dtype == HALA_FLOAT32) {
        float *p = (float*)a->data, m = p[0];
        for (int64_t i = 1; i < a->size; i++) if (p[i] > m) m = p[i];
        return (double)m;
    } else {
        double *p = (double*)a->data, m = p[0];
        for (int64_t i = 1; i < a->size; i++) if (p[i] > m) m = p[i];
        return m;
    }
}

HALA_EXPORT double hala_gpu_reduce_min(const hala_gpu_array_t *a)
{
    if (!a || a->size == 0) return INFINITY;
    if (a->dtype == HALA_FLOAT32) {
        float *p = (float*)a->data, m = p[0];
        for (int64_t i = 1; i < a->size; i++) if (p[i] < m) m = p[i];
        return (double)m;
    } else {
        double *p = (double*)a->data, m = p[0];
        for (int64_t i = 1; i < a->size; i++) if (p[i] < m) m = p[i];
        return m;
    }
}

HALA_EXPORT int64_t hala_gpu_argmax(const hala_gpu_array_t *a)
{
    if (!a || a->size == 0) return -1;
    int64_t idx = 0;
    if (a->dtype == HALA_FLOAT32) {
        float *p = (float*)a->data;
        for (int64_t i = 1; i < a->size; i++) if (p[i] > p[idx]) idx = i;
    } else {
        double *p = (double*)a->data;
        for (int64_t i = 1; i < a->size; i++) if (p[i] > p[idx]) idx = i;
    }
    return idx;
}

HALA_EXPORT int64_t hala_gpu_argmin(const hala_gpu_array_t *a)
{
    if (!a || a->size == 0) return -1;
    int64_t idx = 0;
    if (a->dtype == HALA_FLOAT32) {
        float *p = (float*)a->data;
        for (int64_t i = 1; i < a->size; i++) if (p[i] < p[idx]) idx = i;
    } else {
        double *p = (double*)a->data;
        for (int64_t i = 1; i < a->size; i++) if (p[i] < p[idx]) idx = i;
    }
    return idx;
}

HALA_EXPORT double hala_gpu_reduce_prod(const hala_gpu_array_t *a)
{
    if (!a || a->size == 0) return 1.0;
    double prod = 1.0;
    if (a->dtype == HALA_FLOAT32) {
        float *p = (float*)a->data;
        for (int64_t i = 0; i < a->size; i++) prod *= (double)p[i];
    } else {
        double *p = (double*)a->data;
        for (int64_t i = 0; i < a->size; i++) prod *= p[i];
    }
    return prod;
}

/* ================================================================== */
/*  Section 7: FFT (CPU Cooley-Tukey / CUDA cuFFT)                     */
/* ================================================================== */

/* Bit-reversal permutation */
static void fft_bit_reverse(double *re, double *im, int n)
{
    int j = 0;
    for (int i = 0; i < n - 1; i++) {
        if (i < j) {
            double tr = re[i]; re[i] = re[j]; re[j] = tr;
            double ti = im[i]; im[i] = im[j]; im[j] = ti;
        }
        int m = n >> 1;
        while (m >= 1 && j >= m) { j -= m; m >>= 1; }
        j += m;
    }
}

/* In-place radix-2 Cooley-Tukey FFT (forward: sign=-1, inverse: sign=+1) */
static void fft_radix2(double *re, double *im, int n, int sign)
{
    fft_bit_reverse(re, im, n);
    for (int len = 2; len <= n; len <<= 1) {
        double ang = sign * 2.0 * M_PI / len;
        double wre = cos(ang), wim = sin(ang);
        int half = len >> 1;
        for (int i = 0; i < n; i += len) {
            double cur_re = 1.0, cur_im = 0.0;
            for (int j = 0; j < half; j++) {
                int u = i + j, v = u + half;
                double tre = cur_re * re[v] - cur_im * im[v];
                double tim = cur_re * im[v] + cur_im * re[v];
                re[v] = re[u] - tre;  im[v] = im[u] - tim;
                re[u] += tre;          im[u] += tim;
                double new_re = cur_re * wre - cur_im * wim;
                cur_im = cur_re * wim + cur_im * wre;
                cur_re = new_re;
            }
        }
    }
    if (sign == 1) {
        double inv = 1.0 / n;
        for (int i = 0; i < n; i++) { re[i] *= inv; im[i] *= inv; }
    }
}

/* Next power of 2 */
static int fft_next_pow2(int n)
{
    int p = 1;
    while (p < n) p <<= 1;
    return p;
}

HALA_EXPORT hala_status_t hala_gpu_fft_forward(const hala_gpu_array_t *input,
    hala_gpu_array_t *out_re, hala_gpu_array_t *out_im)
{
    if (!input || !out_re || !out_im) return HALA_ERR_NULL_PTR;
    int n = fft_next_pow2((int)input->size);
    if (out_re->size < n || out_im->size < n) return HALA_ERR_SHAPE;

    double *re = (double*)out_re->data;
    double *im = (double*)out_im->data;
    memset(re, 0, n * sizeof(double));
    memset(im, 0, n * sizeof(double));

    if (input->dtype == HALA_FLOAT32) {
        float *p = (float*)input->data;
        for (int64_t i = 0; i < input->size; i++) re[i] = (double)p[i];
    } else {
        double *p = (double*)input->data;
        for (int64_t i = 0; i < input->size; i++) re[i] = p[i];
    }

    fft_radix2(re, im, n, -1);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gpu_fft_inverse(const hala_gpu_array_t *in_re,
    const hala_gpu_array_t *in_im, hala_gpu_array_t *output)
{
    if (!in_re || !in_im || !output) return HALA_ERR_NULL_PTR;
    int n = (int)in_re->size;

    double *re = (double*)hala_alloc((size_t)n * sizeof(double));
    double *im = (double*)hala_alloc((size_t)n * sizeof(double));
    if (!re || !im) { hala_free(re); hala_free(im); return HALA_ERR_ALLOC; }

    memcpy(re, in_re->data, n * sizeof(double));
    memcpy(im, in_im->data, n * sizeof(double));

    fft_radix2(re, im, n, 1);

    if (output->dtype == HALA_FLOAT32) {
        float *p = (float*)output->data;
        int64_t sz = output->size < n ? output->size : n;
        for (int64_t i = 0; i < sz; i++) p[i] = (float)re[i];
    } else {
        double *p = (double*)output->data;
        int64_t sz = output->size < n ? output->size : n;
        for (int64_t i = 0; i < sz; i++) p[i] = re[i];
    }

    hala_free(re); hala_free(im);
    return HALA_OK;
}

/* Real-to-complex FFT convenience */
HALA_EXPORT hala_status_t hala_gpu_rfft(const hala_gpu_array_t *input,
    hala_gpu_array_t *out_re, hala_gpu_array_t *out_im)
{
    return hala_gpu_fft_forward(input, out_re, out_im);
}

/* Power spectrum: |FFT(x)|^2 */
HALA_EXPORT hala_status_t hala_gpu_power_spectrum(const hala_gpu_array_t *in_re,
    const hala_gpu_array_t *in_im, hala_gpu_array_t *power)
{
    if (!in_re || !in_im || !power) return HALA_ERR_NULL_PTR;
    int64_t n = in_re->size < power->size ? in_re->size : power->size;
    double *re = (double*)in_re->data, *im = (double*)in_im->data;
    if (power->dtype == HALA_FLOAT32) {
        float *p = (float*)power->data;
        for (int64_t i = 0; i < n; i++) p[i] = (float)(re[i]*re[i] + im[i]*im[i]);
    } else {
        double *p = (double*)power->data;
        for (int64_t i = 0; i < n; i++) p[i] = re[i]*re[i] + im[i]*im[i];
    }
    return HALA_OK;
}

/* ================================================================== */
/*  Section 8: Neural Network Operations                               */
/* ================================================================== */

/* -- Softmax ---------------------------------------------------------- */

HALA_EXPORT hala_status_t hala_gpu_softmax(const hala_gpu_array_t *input,
    hala_gpu_array_t *output, int axis_size)
{
    if (!input || !output) return HALA_ERR_NULL_PTR;
    if (input->size != output->size) return HALA_ERR_SHAPE;
    int64_t total = input->size;
    int64_t batches = total / axis_size;

    if (input->dtype == HALA_FLOAT32) {
        float *in = (float*)input->data, *out = (float*)output->data;
        for (int64_t b = 0; b < batches; b++) {
            float *row_in = in + b * axis_size;
            float *row_out = out + b * axis_size;
            float mx = row_in[0];
            for (int j = 1; j < axis_size; j++) if (row_in[j] > mx) mx = row_in[j];
            float sum = 0.0f;
            for (int j = 0; j < axis_size; j++) {
                row_out[j] = expf(row_in[j] - mx);
                sum += row_out[j];
            }
            float inv = 1.0f / sum;
            for (int j = 0; j < axis_size; j++) row_out[j] *= inv;
        }
    } else {
        double *in = (double*)input->data, *out = (double*)output->data;
        for (int64_t b = 0; b < batches; b++) {
            double *row_in = in + b * axis_size;
            double *row_out = out + b * axis_size;
            double mx = row_in[0];
            for (int j = 1; j < axis_size; j++) if (row_in[j] > mx) mx = row_in[j];
            double sum = 0.0;
            for (int j = 0; j < axis_size; j++) {
                row_out[j] = exp(row_in[j] - mx);
                sum += row_out[j];
            }
            double inv = 1.0 / sum;
            for (int j = 0; j < axis_size; j++) row_out[j] *= inv;
        }
    }
    return HALA_OK;
}

/* -- Log-softmax ------------------------------------------------------ */

HALA_EXPORT hala_status_t hala_gpu_log_softmax(const hala_gpu_array_t *input,
    hala_gpu_array_t *output, int axis_size)
{
    if (!input || !output) return HALA_ERR_NULL_PTR;
    int64_t batches = input->size / axis_size;

    if (input->dtype == HALA_FLOAT32) {
        float *in = (float*)input->data, *out = (float*)output->data;
        for (int64_t b = 0; b < batches; b++) {
            float *ri = in + b * axis_size, *ro = out + b * axis_size;
            float mx = ri[0];
            for (int j = 1; j < axis_size; j++) if (ri[j] > mx) mx = ri[j];
            float sum = 0.0f;
            for (int j = 0; j < axis_size; j++) sum += expf(ri[j] - mx);
            float lse = mx + logf(sum);
            for (int j = 0; j < axis_size; j++) ro[j] = ri[j] - lse;
        }
    } else {
        double *in = (double*)input->data, *out = (double*)output->data;
        for (int64_t b = 0; b < batches; b++) {
            double *ri = in + b * axis_size, *ro = out + b * axis_size;
            double mx = ri[0];
            for (int j = 1; j < axis_size; j++) if (ri[j] > mx) mx = ri[j];
            double sum = 0.0;
            for (int j = 0; j < axis_size; j++) sum += exp(ri[j] - mx);
            double lse = mx + log(sum);
            for (int j = 0; j < axis_size; j++) ro[j] = ri[j] - lse;
        }
    }
    return HALA_OK;
}

/* -- Batch normalization ---------------------------------------------- */

HALA_EXPORT hala_status_t hala_gpu_batchnorm(const hala_gpu_array_t *input,
    hala_gpu_array_t *output, const hala_gpu_array_t *gamma,
    const hala_gpu_array_t *beta_arr, int channels, double epsilon)
{
    if (!input || !output) return HALA_ERR_NULL_PTR;
    int64_t spatial = input->size / channels;

    if (input->dtype == HALA_FLOAT32) {
        float *in = (float*)input->data, *out = (float*)output->data;
        float *g = gamma ? (float*)gamma->data : NULL;
        float *b = beta_arr ? (float*)beta_arr->data : NULL;
        for (int c = 0; c < channels; c++) {
            /* Compute mean and variance for channel */
            float mean = 0.0f, var = 0.0f;
            for (int64_t i = 0; i < spatial; i++) mean += in[c * spatial + i];
            mean /= (float)spatial;
            for (int64_t i = 0; i < spatial; i++) {
                float d = in[c * spatial + i] - mean; var += d * d;
            }
            var /= (float)spatial;
            float inv_std = 1.0f / sqrtf(var + (float)epsilon);
            float gc = g ? g[c] : 1.0f;
            float bc = b ? b[c] : 0.0f;
            for (int64_t i = 0; i < spatial; i++)
                out[c * spatial + i] = gc * (in[c * spatial + i] - mean) * inv_std + bc;
        }
    } else {
        double *in = (double*)input->data, *out = (double*)output->data;
        double *g = gamma ? (double*)gamma->data : NULL;
        double *b = beta_arr ? (double*)beta_arr->data : NULL;
        for (int c = 0; c < channels; c++) {
            double mean = 0.0, var = 0.0;
            for (int64_t i = 0; i < spatial; i++) mean += in[c * spatial + i];
            mean /= (double)spatial;
            for (int64_t i = 0; i < spatial; i++) {
                double d = in[c * spatial + i] - mean; var += d * d;
            }
            var /= (double)spatial;
            double inv_std = 1.0 / sqrt(var + epsilon);
            double gc = g ? g[c] : 1.0;
            double bc = b ? b[c] : 0.0;
            for (int64_t i = 0; i < spatial; i++)
                out[c * spatial + i] = gc * (in[c * spatial + i] - mean) * inv_std + bc;
        }
    }
    return HALA_OK;
}

/* -- Layer normalization ---------------------------------------------- */

HALA_EXPORT hala_status_t hala_gpu_layernorm(const hala_gpu_array_t *input,
    hala_gpu_array_t *output, const hala_gpu_array_t *gamma,
    const hala_gpu_array_t *beta_arr, int norm_size, double epsilon)
{
    if (!input || !output) return HALA_ERR_NULL_PTR;
    int64_t batches = input->size / norm_size;

    if (input->dtype == HALA_FLOAT32) {
        float *in = (float*)input->data, *out = (float*)output->data;
        float *g = gamma ? (float*)gamma->data : NULL;
        float *b = beta_arr ? (float*)beta_arr->data : NULL;
        for (int64_t n = 0; n < batches; n++) {
            float *ri = in + n * norm_size, *ro = out + n * norm_size;
            float mean = 0.0f;
            for (int j = 0; j < norm_size; j++) mean += ri[j];
            mean /= (float)norm_size;
            float var = 0.0f;
            for (int j = 0; j < norm_size; j++) { float d = ri[j] - mean; var += d*d; }
            var /= (float)norm_size;
            float inv = 1.0f / sqrtf(var + (float)epsilon);
            for (int j = 0; j < norm_size; j++) {
                float normed = (ri[j] - mean) * inv;
                ro[j] = (g ? g[j] : 1.0f) * normed + (b ? b[j] : 0.0f);
            }
        }
    } else {
        double *in = (double*)input->data, *out = (double*)output->data;
        double *g = gamma ? (double*)gamma->data : NULL;
        double *b = beta_arr ? (double*)beta_arr->data : NULL;
        for (int64_t n = 0; n < batches; n++) {
            double *ri = in + n * norm_size, *ro = out + n * norm_size;
            double mean = 0.0;
            for (int j = 0; j < norm_size; j++) mean += ri[j];
            mean /= (double)norm_size;
            double var = 0.0;
            for (int j = 0; j < norm_size; j++) { double d = ri[j] - mean; var += d*d; }
            var /= (double)norm_size;
            double inv = 1.0 / sqrt(var + epsilon);
            for (int j = 0; j < norm_size; j++) {
                double normed = (ri[j] - mean) * inv;
                ro[j] = (g ? g[j] : 1.0) * normed + (b ? b[j] : 0.0);
            }
        }
    }
    return HALA_OK;
}

/* -- Cross-entropy loss ----------------------------------------------- */

HALA_EXPORT double hala_gpu_cross_entropy(const hala_gpu_array_t *probs,
    const int *labels, int batch_size, int num_classes)
{
    if (!probs || !labels) return 0.0;
    double loss = 0.0;
    if (probs->dtype == HALA_FLOAT32) {
        float *p = (float*)probs->data;
        for (int b = 0; b < batch_size; b++) {
            int lbl = labels[b];
            if (lbl >= 0 && lbl < num_classes) {
                float val = p[b * num_classes + lbl];
                if (val < 1e-7f) val = 1e-7f;
                loss -= logf(val);
            }
        }
    } else {
        double *p = (double*)probs->data;
        for (int b = 0; b < batch_size; b++) {
            int lbl = labels[b];
            if (lbl >= 0 && lbl < num_classes) {
                double val = p[b * num_classes + lbl];
                if (val < 1e-15) val = 1e-15;
                loss -= log(val);
            }
        }
    }
    return loss / batch_size;
}

/* -- Dropout (in-place) ----------------------------------------------- */

HALA_EXPORT hala_status_t hala_gpu_dropout(hala_gpu_array_t *arr, double drop_rate,
    unsigned int seed)
{
    if (!arr) return HALA_ERR_NULL_PTR;
    /* Simple LCG PRNG */
    unsigned int state = seed;
    double scale = 1.0 / (1.0 - drop_rate);
    if (arr->dtype == HALA_FLOAT32) {
        float *p = (float*)arr->data;
        float fs = (float)scale;
        for (int64_t i = 0; i < arr->size; i++) {
            state = state * 1664525u + 1013904223u;
            double r = (double)(state & 0x7FFFFFFF) / 2147483647.0;
            p[i] = (r < drop_rate) ? 0.0f : p[i] * fs;
        }
    } else {
        double *p = (double*)arr->data;
        for (int64_t i = 0; i < arr->size; i++) {
            state = state * 1664525u + 1013904223u;
            double r = (double)(state & 0x7FFFFFFF) / 2147483647.0;
            p[i] = (r < drop_rate) ? 0.0 : p[i] * scale;
        }
    }
    return HALA_OK;
}

/* -- 2D Convolution (NCHW, CPU fallback) ------------------------------ */

HALA_EXPORT hala_status_t hala_gpu_conv2d(
    const float *input, int in_c, int in_h, int in_w,
    const float *kernel, int out_c, int k_h, int k_w,
    float *output, int stride, int pad)
{
    if (!input || !kernel || !output) return HALA_ERR_NULL_PTR;
    int out_h = (in_h + 2 * pad - k_h) / stride + 1;
    int out_w = (in_w + 2 * pad - k_w) / stride + 1;

    for (int oc = 0; oc < out_c; oc++) {
        for (int oh = 0; oh < out_h; oh++) {
            for (int ow = 0; ow < out_w; ow++) {
                float sum = 0.0f;
                for (int ic = 0; ic < in_c; ic++) {
                    for (int kh = 0; kh < k_h; kh++) {
                        for (int kw = 0; kw < k_w; kw++) {
                            int ih = oh * stride - pad + kh;
                            int iw = ow * stride - pad + kw;
                            if (ih >= 0 && ih < in_h && iw >= 0 && iw < in_w)
                                sum += input[ic * in_h * in_w + ih * in_w + iw]
                                     * kernel[oc * in_c * k_h * k_w + ic * k_h * k_w + kh * k_w + kw];
                        }
                    }
                }
                output[oc * out_h * out_w + oh * out_w + ow] = sum;
            }
        }
    }
    return HALA_OK;
}

/* -- 2D Max Pooling --------------------------------------------------- */

HALA_EXPORT hala_status_t hala_gpu_maxpool2d(
    const float *input, int channels, int in_h, int in_w,
    float *output, int pool_h, int pool_w, int stride)
{
    if (!input || !output) return HALA_ERR_NULL_PTR;
    int out_h = (in_h - pool_h) / stride + 1;
    int out_w = (in_w - pool_w) / stride + 1;

    for (int c = 0; c < channels; c++) {
        for (int oh = 0; oh < out_h; oh++) {
            for (int ow = 0; ow < out_w; ow++) {
                float mx = -FLT_MAX;
                for (int ph = 0; ph < pool_h; ph++) {
                    for (int pw = 0; pw < pool_w; pw++) {
                        int ih = oh * stride + ph, iw = ow * stride + pw;
                        float v = input[c * in_h * in_w + ih * in_w + iw];
                        if (v > mx) mx = v;
                    }
                }
                output[c * out_h * out_w + oh * out_w + ow] = mx;
            }
        }
    }
    return HALA_OK;
}

/* -- 2D Average Pooling ----------------------------------------------- */

HALA_EXPORT hala_status_t hala_gpu_avgpool2d(
    const float *input, int channels, int in_h, int in_w,
    float *output, int pool_h, int pool_w, int stride)
{
    if (!input || !output) return HALA_ERR_NULL_PTR;
    int out_h = (in_h - pool_h) / stride + 1;
    int out_w = (in_w - pool_w) / stride + 1;
    float inv = 1.0f / (float)(pool_h * pool_w);

    for (int c = 0; c < channels; c++) {
        for (int oh = 0; oh < out_h; oh++) {
            for (int ow = 0; ow < out_w; ow++) {
                float sum = 0.0f;
                for (int ph = 0; ph < pool_h; ph++)
                    for (int pw = 0; pw < pool_w; pw++) {
                        int ih = oh * stride + ph, iw = ow * stride + pw;
                        sum += input[c * in_h * in_w + ih * in_w + iw];
                    }
                output[c * out_h * out_w + oh * out_w + ow] = sum * inv;
            }
        }
    }
    return HALA_OK;
}

/* ================================================================== */
/*  Section 9: Parallel Primitives                                     */
/* ================================================================== */

/* -- Prefix sum (inclusive scan) --------------------------------------- */

HALA_EXPORT hala_status_t hala_gpu_prefix_sum(const hala_gpu_array_t *input,
    hala_gpu_array_t *output)
{
    if (!input || !output) return HALA_ERR_NULL_PTR;
    if (input->size != output->size) return HALA_ERR_SHAPE;

    if (input->dtype == HALA_FLOAT32) {
        float *in = (float*)input->data, *out = (float*)output->data;
        out[0] = in[0];
        for (int64_t i = 1; i < input->size; i++) out[i] = out[i-1] + in[i];
    } else {
        double *in = (double*)input->data, *out = (double*)output->data;
        out[0] = in[0];
        for (int64_t i = 1; i < input->size; i++) out[i] = out[i-1] + in[i];
    }
    return HALA_OK;
}

/* -- Exclusive scan --------------------------------------------------- */

HALA_EXPORT hala_status_t hala_gpu_exclusive_scan(const hala_gpu_array_t *input,
    hala_gpu_array_t *output)
{
    if (!input || !output) return HALA_ERR_NULL_PTR;
    if (input->size != output->size) return HALA_ERR_SHAPE;

    if (input->dtype == HALA_FLOAT32) {
        float *in = (float*)input->data, *out = (float*)output->data;
        out[0] = 0.0f;
        for (int64_t i = 1; i < input->size; i++) out[i] = out[i-1] + in[i-1];
    } else {
        double *in = (double*)input->data, *out = (double*)output->data;
        out[0] = 0.0;
        for (int64_t i = 1; i < input->size; i++) out[i] = out[i-1] + in[i-1];
    }
    return HALA_OK;
}

/* -- Parallel sort (odd-even merge sort, CPU fallback) ---------------- */

static int cmp_float_asc(const void *a, const void *b)
{
    float fa = *(const float*)a, fb = *(const float*)b;
    return (fa > fb) - (fa < fb);
}

static int cmp_double_asc(const void *a, const void *b)
{
    double da = *(const double*)a, db = *(const double*)b;
    return (da > db) - (da < db);
}

HALA_EXPORT hala_status_t hala_gpu_sort(hala_gpu_array_t *arr, int ascending)
{
    if (!arr) return HALA_ERR_NULL_PTR;
    if (arr->dtype == HALA_FLOAT32) {
        qsort(arr->data, (size_t)arr->size, sizeof(float), cmp_float_asc);
        if (!ascending) {
            float *p = (float*)arr->data;
            for (int64_t i = 0, j = arr->size - 1; i < j; i++, j--) {
                float t = p[i]; p[i] = p[j]; p[j] = t;
            }
        }
    } else {
        qsort(arr->data, (size_t)arr->size, sizeof(double), cmp_double_asc);
        if (!ascending) {
            double *p = (double*)arr->data;
            for (int64_t i = 0, j = arr->size - 1; i < j; i++, j--) {
                double t = p[i]; p[i] = p[j]; p[j] = t;
            }
        }
    }
    return HALA_OK;
}

/* -- Parallel reduce with custom op ----------------------------------- */

typedef double (*hala_gpu_reduce_fn)(double a, double b);

HALA_EXPORT double hala_gpu_reduce_custom(const hala_gpu_array_t *arr,
    hala_gpu_reduce_fn fn, double identity)
{
    if (!arr || !fn || arr->size == 0) return identity;
    double result = identity;
    if (arr->dtype == HALA_FLOAT32) {
        float *p = (float*)arr->data;
        for (int64_t i = 0; i < arr->size; i++) result = fn(result, (double)p[i]);
    } else {
        double *p = (double*)arr->data;
        for (int64_t i = 0; i < arr->size; i++) result = fn(result, p[i]);
    }
    return result;
}

/* -- Scatter / Gather ------------------------------------------------- */

HALA_EXPORT hala_status_t hala_gpu_scatter(hala_gpu_array_t *dst,
    const hala_gpu_array_t *src, const int64_t *indices, int64_t count)
{
    if (!dst || !src || !indices) return HALA_ERR_NULL_PTR;
    if (dst->dtype == HALA_FLOAT32) {
        float *d = (float*)dst->data, *s = (float*)src->data;
        for (int64_t i = 0; i < count; i++) {
            int64_t idx = indices[i];
            if (idx >= 0 && idx < dst->size) d[idx] = s[i];
        }
    } else {
        double *d = (double*)dst->data, *s = (double*)src->data;
        for (int64_t i = 0; i < count; i++) {
            int64_t idx = indices[i];
            if (idx >= 0 && idx < dst->size) d[idx] = s[i];
        }
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gpu_gather(hala_gpu_array_t *dst,
    const hala_gpu_array_t *src, const int64_t *indices, int64_t count)
{
    if (!dst || !src || !indices) return HALA_ERR_NULL_PTR;
    if (dst->dtype == HALA_FLOAT32) {
        float *d = (float*)dst->data, *s = (float*)src->data;
        for (int64_t i = 0; i < count; i++) {
            int64_t idx = indices[i];
            d[i] = (idx >= 0 && idx < src->size) ? s[idx] : 0.0f;
        }
    } else {
        double *d = (double*)dst->data, *s = (double*)src->data;
        for (int64_t i = 0; i < count; i++) {
            int64_t idx = indices[i];
            d[i] = (idx >= 0 && idx < src->size) ? s[idx] : 0.0;
        }
    }
    return HALA_OK;
}

/* -- Where (conditional select) --------------------------------------- */

HALA_EXPORT hala_status_t hala_gpu_where(const hala_gpu_array_t *cond,
    const hala_gpu_array_t *a, const hala_gpu_array_t *b, hala_gpu_array_t *out)
{
    if (!cond || !a || !b || !out) return HALA_ERR_NULL_PTR;
    if (a->dtype == HALA_FLOAT32) {
        float *cp = (float*)cond->data, *ap = (float*)a->data;
        float *bp = (float*)b->data, *op = (float*)out->data;
        for (int64_t i = 0; i < a->size; i++)
            op[i] = (cp[i] != 0.0f) ? ap[i] : bp[i];
    } else {
        double *cp = (double*)cond->data, *ap = (double*)a->data;
        double *bp = (double*)b->data, *op = (double*)out->data;
        for (int64_t i = 0; i < a->size; i++)
            op[i] = (cp[i] != 0.0) ? ap[i] : bp[i];
    }
    return HALA_OK;
}

/* ================================================================== */
/*  Section 10: Custom Kernel Dispatch & Utilities                     */
/* ================================================================== */

typedef void (*hala_gpu_kernel_fn)(void *data, int64_t idx);

HALA_EXPORT hala_status_t hala_gpu_parallel_for(int64_t count, hala_gpu_kernel_fn fn, void *data)
{
    if (!fn) return HALA_ERR_NULL_PTR;
    for (int64_t i = 0; i < count; i++) fn(data, i);
    return HALA_OK;
}

typedef void (*hala_gpu_map_fn)(const void *in, void *out, int64_t idx);

HALA_EXPORT hala_status_t hala_gpu_map(const hala_gpu_array_t *input,
    hala_gpu_array_t *output, hala_gpu_map_fn fn)
{
    if (!input || !output || !fn) return HALA_ERR_NULL_PTR;
    for (int64_t i = 0; i < input->size; i++) fn(input->data, output->data, i);
    return HALA_OK;
}

/* -- Timing utility --------------------------------------------------- */

typedef struct {
    double start_ms;
    double elapsed_ms;
} hala_gpu_timer_t;

#ifdef _WIN32
#include <windows.h>
static double hala_gpu_time_ms(void)
{
    LARGE_INTEGER freq, cnt;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&cnt);
    return (double)cnt.QuadPart / (double)freq.QuadPart * 1000.0;
}
#else
#include <time.h>
static double hala_gpu_time_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}
#endif

HALA_EXPORT void hala_gpu_timer_start(hala_gpu_timer_t *t)
{
    if (t) { hala_gpu_synchronize(); t->start_ms = hala_gpu_time_ms(); }
}

HALA_EXPORT double hala_gpu_timer_stop(hala_gpu_timer_t *t)
{
    if (!t) return 0.0;
    hala_gpu_synchronize();
    t->elapsed_ms = hala_gpu_time_ms() - t->start_ms;
    return t->elapsed_ms;
}

/* -- Random fill ------------------------------------------------------ */

HALA_EXPORT hala_status_t hala_gpu_rand_uniform(hala_gpu_array_t *arr,
    double lo, double hi, unsigned int seed)
{
    if (!arr) return HALA_ERR_NULL_PTR;
    unsigned int state = seed;
    double range = hi - lo;
    if (arr->dtype == HALA_FLOAT32) {
        float *p = (float*)arr->data;
        for (int64_t i = 0; i < arr->size; i++) {
            state = state * 1664525u + 1013904223u;
            float r = (float)(state & 0x7FFFFFFF) / 2147483647.0f;
            p[i] = (float)(lo + r * range);
        }
    } else {
        double *p = (double*)arr->data;
        for (int64_t i = 0; i < arr->size; i++) {
            state = state * 1664525u + 1013904223u;
            double r = (double)(state & 0x7FFFFFFF) / 2147483647.0;
            p[i] = lo + r * range;
        }
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gpu_rand_normal(hala_gpu_array_t *arr,
    double mean, double stddev, unsigned int seed)
{
    if (!arr) return HALA_ERR_NULL_PTR;
    unsigned int state = seed;
    if (arr->dtype == HALA_FLOAT32) {
        float *p = (float*)arr->data;
        for (int64_t i = 0; i < arr->size; i += 2) {
            state = state * 1664525u + 1013904223u;
            double u1 = ((double)(state & 0x7FFFFFFF) + 1.0) / 2147483649.0;
            state = state * 1664525u + 1013904223u;
            double u2 = (double)(state & 0x7FFFFFFF) / 2147483647.0;
            double z0 = sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
            double z1 = sqrt(-2.0 * log(u1)) * sin(2.0 * M_PI * u2);
            p[i] = (float)(mean + stddev * z0);
            if (i + 1 < arr->size) p[i+1] = (float)(mean + stddev * z1);
        }
    } else {
        double *p = (double*)arr->data;
        for (int64_t i = 0; i < arr->size; i += 2) {
            state = state * 1664525u + 1013904223u;
            double u1 = ((double)(state & 0x7FFFFFFF) + 1.0) / 2147483649.0;
            state = state * 1664525u + 1013904223u;
            double u2 = (double)(state & 0x7FFFFFFF) / 2147483647.0;
            double z0 = sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
            double z1 = sqrt(-2.0 * log(u1)) * sin(2.0 * M_PI * u2);
            p[i] = mean + stddev * z0;
            if (i + 1 < arr->size) p[i+1] = mean + stddev * z1;
        }
    }
    return HALA_OK;
}

/* -- Embedding lookup ------------------------------------------------- */

HALA_EXPORT hala_status_t hala_gpu_embedding(const hala_gpu_array_t *weight,
    const int *indices, int num_indices, int embed_dim, hala_gpu_array_t *output)
{
    if (!weight || !indices || !output) return HALA_ERR_NULL_PTR;
    if (weight->dtype == HALA_FLOAT32) {
        float *w = (float*)weight->data, *o = (float*)output->data;
        for (int i = 0; i < num_indices; i++)
            memcpy(o + i * embed_dim, w + indices[i] * embed_dim, embed_dim * sizeof(float));
    } else {
        double *w = (double*)weight->data, *o = (double*)output->data;
        for (int i = 0; i < num_indices; i++)
            memcpy(o + i * embed_dim, w + indices[i] * embed_dim, embed_dim * sizeof(double));
    }
    return HALA_OK;
}

/* -- Attention (scaled dot-product, single head) ---------------------- */

HALA_EXPORT hala_status_t hala_gpu_attention(
    const hala_gpu_array_t *Q, const hala_gpu_array_t *K, const hala_gpu_array_t *V,
    hala_gpu_array_t *output, int seq_len, int d_k)
{
    if (!Q || !K || !V || !output) return HALA_ERR_NULL_PTR;
    double scale = 1.0 / sqrt((double)d_k);

    if (Q->dtype == HALA_FLOAT32) {
        float *q = (float*)Q->data, *k = (float*)K->data;
        float *v = (float*)V->data, *o = (float*)output->data;
        float fs = (float)scale;

        /* scores = Q * K^T / sqrt(d_k) then softmax, then * V */
        float *scores = (float*)hala_calloc((size_t)seq_len * seq_len, sizeof(float));
        if (!scores) return HALA_ERR_ALLOC;

        /* Q * K^T */
        for (int i = 0; i < seq_len; i++)
            for (int j = 0; j < seq_len; j++) {
                float s = 0.0f;
                for (int d = 0; d < d_k; d++) s += q[i * d_k + d] * k[j * d_k + d];
                scores[i * seq_len + j] = s * fs;
            }

        /* Row-wise softmax */
        for (int i = 0; i < seq_len; i++) {
            float *row = scores + i * seq_len;
            float mx = row[0];
            for (int j = 1; j < seq_len; j++) if (row[j] > mx) mx = row[j];
            float sum = 0.0f;
            for (int j = 0; j < seq_len; j++) { row[j] = expf(row[j] - mx); sum += row[j]; }
            float inv = 1.0f / sum;
            for (int j = 0; j < seq_len; j++) row[j] *= inv;
        }

        /* scores * V */
        for (int i = 0; i < seq_len; i++)
            for (int d = 0; d < d_k; d++) {
                float s = 0.0f;
                for (int j = 0; j < seq_len; j++) s += scores[i * seq_len + j] * v[j * d_k + d];
                o[i * d_k + d] = s;
            }

        hala_free(scores);
    } else {
        double *q = (double*)Q->data, *k = (double*)K->data;
        double *v = (double*)V->data, *o = (double*)output->data;

        double *scores = (double*)hala_calloc((size_t)seq_len * seq_len, sizeof(double));
        if (!scores) return HALA_ERR_ALLOC;

        for (int i = 0; i < seq_len; i++)
            for (int j = 0; j < seq_len; j++) {
                double s = 0.0;
                for (int d = 0; d < d_k; d++) s += q[i * d_k + d] * k[j * d_k + d];
                scores[i * seq_len + j] = s * scale;
            }

        for (int i = 0; i < seq_len; i++) {
            double *row = scores + i * seq_len;
            double mx = row[0];
            for (int j = 1; j < seq_len; j++) if (row[j] > mx) mx = row[j];
            double sum = 0.0;
            for (int j = 0; j < seq_len; j++) { row[j] = exp(row[j] - mx); sum += row[j]; }
            double inv = 1.0 / sum;
            for (int j = 0; j < seq_len; j++) row[j] *= inv;
        }

        for (int i = 0; i < seq_len; i++)
            for (int d = 0; d < d_k; d++) {
                double s = 0.0;
                for (int j = 0; j < seq_len; j++) s += scores[i * seq_len + j] * v[j * d_k + d];
                o[i * d_k + d] = s;
            }

        hala_free(scores);
    }
    return HALA_OK;
}
