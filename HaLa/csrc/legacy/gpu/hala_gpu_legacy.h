#ifndef HALA_GPU_LEGACY_H
#define HALA_GPU_LEGACY_H

#include "../../include/hala_platform.h"
#include "../../include/hala_mempool.h"
#include "../../include/hala_mempool.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int64_t total;
    int64_t used;
    int64_t free_bytes;
} hala_gpu_mem_info_t;

HALA_EXPORT hala_status_t hala_gpu_init(int device_id, int force_cpu);
HALA_EXPORT void hala_gpu_shutdown(void);
HALA_EXPORT hala_status_t hala_gpu_get_memory_info(hala_gpu_mem_info_t* info);

HALA_EXPORT hala_status_t hala_gpu_mempool_init(size_t limit);
HALA_EXPORT void hala_gpu_mempool_destroy(void);
HALA_EXPORT void hala_gpu_mempool_free_unused(void);
HALA_EXPORT size_t hala_gpu_mempool_total_allocated_bytes(void);
HALA_EXPORT size_t hala_gpu_mempool_total_used_bytes(void);
HALA_EXPORT size_t hala_gpu_mempool_cached_bytes(void);
HALA_EXPORT size_t hala_gpu_mempool_active_lease_count(void);
HALA_EXPORT size_t hala_gpu_mempool_active_lease_bytes(void);
HALA_EXPORT hala_status_t hala_gpu_mempool_describe_allocation(
    const void*           ptr,
    hala_device_lease_t*  out_lease,
    size_t*               out_size);
HALA_EXPORT hala_status_t hala_gpu_mempool_clear_observed_lease(const void* ptr);

HALA_EXPORT void* hala_gpu_malloc(size_t size);
HALA_EXPORT void hala_gpu_free(void* ptr);
HALA_EXPORT void* hala_gpu_calloc(size_t count, size_t elem_size);

#ifdef __cplusplus
}
#endif

#endif /* HALA_GPU_LEGACY_H */
