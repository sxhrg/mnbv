#ifndef HALA_ACCEL_PARALLEL_PRIMITIVES_H
#define HALA_ACCEL_PARALLEL_PRIMITIVES_H

#include "../include/hala_runtime.h"
#include "task_scheduler.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*hala_parallel_for_fn)(void* user_data, size_t index);
typedef void (*hala_parallel_reduce_fn)(void* user_data, size_t index, void* local_result);
typedef void (*hala_parallel_combine_fn)(void* dst, const void* src);
typedef int (*hala_parallel_compare_fn)(const void* a, const void* b, void* user_data);

typedef struct hala_parallel_for_config {
    size_t start;
    size_t end;
    size_t grain_size;
    uint32_t priority;
    int32_t numa_node;
    bool allow_steal;
} hala_parallel_for_config_t;

typedef struct hala_parallel_reduce_config {
    size_t start;
    size_t end;
    size_t grain_size;
    size_t result_size;
    void* identity_value;
    uint32_t priority;
    int32_t numa_node;
} hala_parallel_reduce_config_t;

typedef struct hala_parallel_scan_config {
    size_t count;
    size_t element_size;
    size_t grain_size;
    bool inclusive;
    uint32_t priority;
} hala_parallel_scan_config_t;

typedef struct hala_parallel_sort_config {
    size_t count;
    size_t element_size;
    size_t grain_size;
    bool stable;
    uint32_t priority;
} hala_parallel_sort_config_t;

HALA_EXPORT hala_status_t hala_parallel_for(
    hala_parallel_for_fn func,
    void* user_data,
    const hala_parallel_for_config_t* config);

HALA_EXPORT hala_status_t hala_parallel_for_simple(
    hala_parallel_for_fn func,
    void* user_data,
    size_t start,
    size_t end);

HALA_EXPORT hala_status_t hala_parallel_reduce(
    hala_parallel_reduce_fn func,
    hala_parallel_combine_fn combine,
    void* user_data,
    void* result,
    const hala_parallel_reduce_config_t* config);

HALA_EXPORT hala_status_t hala_parallel_scan(
    void* input,
    void* output,
    hala_parallel_combine_fn op,
    const hala_parallel_scan_config_t* config);

HALA_EXPORT hala_status_t hala_parallel_sort(
    void* data,
    hala_parallel_compare_fn compare,
    void* user_data,
    const hala_parallel_sort_config_t* config);

HALA_EXPORT void hala_parallel_for_config_init(hala_parallel_for_config_t* config);
HALA_EXPORT void hala_parallel_reduce_config_init(hala_parallel_reduce_config_t* config);
HALA_EXPORT void hala_parallel_scan_config_init(hala_parallel_scan_config_t* config);
HALA_EXPORT void hala_parallel_sort_config_init(hala_parallel_sort_config_t* config);

#ifdef __cplusplus
}
#endif

#endif /* HALA_ACCEL_PARALLEL_PRIMITIVES_H */
