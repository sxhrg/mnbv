#ifndef HALA_ACCEL_GPU_ABSTRACTION_H
#define HALA_ACCEL_GPU_ABSTRACTION_H

#include "../include/hala_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HALA_GPU_MAX_DEVICES 16
#define HALA_GPU_MAX_STREAMS 32
#define HALA_GPU_MAX_EVENTS 64
#define HALA_GPU_NAME_MAX 128

typedef enum hala_gpu_backend {
    HALA_GPU_BACKEND_NONE = 0,
    HALA_GPU_BACKEND_CUDA = 1,
    HALA_GPU_BACKEND_DIRECTML = 2,
    HALA_GPU_BACKEND_VULKAN = 3,
    HALA_GPU_BACKEND_OPENCL = 4,
} hala_gpu_backend_t;

typedef enum hala_gpu_memory_type {
    HALA_GPU_MEMORY_DEVICE = 0,
    HALA_GPU_MEMORY_HOST = 1,
    HALA_GPU_MEMORY_UNIFIED = 2,
    HALA_GPU_MEMORY_PINNED = 3,
} hala_gpu_memory_type_t;

typedef struct hala_gpu_device_info {
    uint32_t device_id;
    char name[HALA_GPU_NAME_MAX];
    char driver_version[32];
    size_t total_memory;
    size_t free_memory;
    uint32_t compute_units;
    uint32_t max_threads_per_block;
    uint32_t max_block_dim[3];
    uint32_t max_grid_dim[3];
    uint32_t warp_size;
    bool unified_memory_support;
    bool concurrent_kernels;
    int32_t pci_bus_id;
    int32_t pci_device_id;
} hala_gpu_device_info_t;

typedef struct hala_gpu_context hala_gpu_context_t;
typedef struct hala_gpu_stream hala_gpu_stream_t;
typedef struct hala_gpu_event hala_gpu_event_t;
typedef struct hala_gpu_kernel hala_gpu_kernel_t;

typedef struct hala_gpu_launch_config {
    uint32_t grid_dim[3];
    uint32_t block_dim[3];
    size_t shared_memory_size;
    hala_gpu_stream_t* stream;
} hala_gpu_launch_config_t;

HALA_EXPORT hala_status_t hala_gpu_init(hala_gpu_backend_t backend);
HALA_EXPORT void hala_gpu_shutdown(void);
HALA_EXPORT hala_gpu_backend_t hala_gpu_get_backend(void);
HALA_EXPORT const char* hala_gpu_backend_name(hala_gpu_backend_t backend);

HALA_EXPORT hala_status_t hala_gpu_get_device_count(uint32_t* count);
HALA_EXPORT hala_status_t hala_gpu_get_device_info(uint32_t device_id, hala_gpu_device_info_t* info);
HALA_EXPORT hala_status_t hala_gpu_set_device(uint32_t device_id);
HALA_EXPORT hala_status_t hala_gpu_get_device(uint32_t* device_id);

HALA_EXPORT hala_status_t hala_gpu_context_create(uint32_t device_id, hala_gpu_context_t** ctx);
HALA_EXPORT void hala_gpu_context_destroy(hala_gpu_context_t* ctx);
HALA_EXPORT hala_status_t hala_gpu_context_set_current(hala_gpu_context_t* ctx);
HALA_EXPORT hala_status_t hala_gpu_context_synchronize(hala_gpu_context_t* ctx);

HALA_EXPORT hala_status_t hala_gpu_malloc(void** ptr, size_t size, hala_gpu_memory_type_t type);
HALA_EXPORT void hala_gpu_free(void* ptr);
HALA_EXPORT hala_status_t hala_gpu_memcpy(void* dst, const void* src, size_t size, bool host_to_device);
HALA_EXPORT hala_status_t hala_gpu_memcpy_async(void* dst, const void* src, size_t size,
                                                 bool host_to_device, hala_gpu_stream_t* stream);
HALA_EXPORT hala_status_t hala_gpu_memset(void* ptr, int value, size_t size);
HALA_EXPORT hala_status_t hala_gpu_memset_async(void* ptr, int value, size_t size, hala_gpu_stream_t* stream);

HALA_EXPORT hala_status_t hala_gpu_stream_create(hala_gpu_stream_t** stream);
HALA_EXPORT void hala_gpu_stream_destroy(hala_gpu_stream_t* stream);
HALA_EXPORT hala_status_t hala_gpu_stream_synchronize(hala_gpu_stream_t* stream);
HALA_EXPORT hala_status_t hala_gpu_stream_query(hala_gpu_stream_t* stream, bool* is_complete);

HALA_EXPORT hala_status_t hala_gpu_event_create(hala_gpu_event_t** event);
HALA_EXPORT void hala_gpu_event_destroy(hala_gpu_event_t* event);
HALA_EXPORT hala_status_t hala_gpu_event_record(hala_gpu_event_t* event, hala_gpu_stream_t* stream);
HALA_EXPORT hala_status_t hala_gpu_event_synchronize(hala_gpu_event_t* event);
HALA_EXPORT hala_status_t hala_gpu_event_query(hala_gpu_event_t* event, bool* is_complete);
HALA_EXPORT hala_status_t hala_gpu_event_elapsed_time(hala_gpu_event_t* start, hala_gpu_event_t* end, float* ms);

HALA_EXPORT hala_status_t hala_gpu_stream_wait_event(hala_gpu_stream_t* stream, hala_gpu_event_t* event);

HALA_EXPORT hala_status_t hala_gpu_kernel_load(const char* source, const char* entry_point, hala_gpu_kernel_t** kernel);
HALA_EXPORT void hala_gpu_kernel_destroy(hala_gpu_kernel_t* kernel);
HALA_EXPORT hala_status_t hala_gpu_kernel_launch(hala_gpu_kernel_t* kernel,
                                                  const hala_gpu_launch_config_t* config,
                                                  void** args, size_t num_args);

HALA_EXPORT void hala_gpu_launch_config_init(hala_gpu_launch_config_t* config);

typedef struct hala_gpu_multi_device_config {
    uint32_t device_count;
    uint32_t device_ids[HALA_GPU_MAX_DEVICES];
    bool enable_peer_access;
    bool load_balance;
} hala_gpu_multi_device_config_t;

HALA_EXPORT hala_status_t hala_gpu_multi_device_init(const hala_gpu_multi_device_config_t* config);
HALA_EXPORT hala_status_t hala_gpu_enable_peer_access(uint32_t device_id, uint32_t peer_device_id);
HALA_EXPORT hala_status_t hala_gpu_can_access_peer(uint32_t device_id, uint32_t peer_device_id, bool* can_access);

#ifdef __cplusplus
}
#endif

#endif /* HALA_ACCEL_GPU_ABSTRACTION_H */
