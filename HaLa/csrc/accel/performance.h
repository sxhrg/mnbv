#ifndef HALA_ACCEL_PERFORMANCE_H
#define HALA_ACCEL_PERFORMANCE_H

#include "../include/hala_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HALA_PERF_COUNTER_MAX 64
#define HALA_PERF_NAME_MAX 128

typedef enum hala_perf_counter_type {
    HALA_PERF_COUNTER_TIME = 0,
    HALA_PERF_COUNTER_COUNT = 1,
    HALA_PERF_COUNTER_BYTES = 2,
    HALA_PERF_COUNTER_FLOPS = 3,
} hala_perf_counter_type_t;

typedef struct hala_perf_counter {
    char name[HALA_PERF_NAME_MAX];
    hala_perf_counter_type_t type;
    uint64_t value;
    uint64_t count;
    double min_value;
    double max_value;
    double avg_value;
} hala_perf_counter_t;

typedef struct hala_perf_context hala_perf_context_t;

HALA_EXPORT hala_status_t hala_perf_context_create(hala_perf_context_t** ctx);
HALA_EXPORT void hala_perf_context_destroy(hala_perf_context_t* ctx);
HALA_EXPORT hala_status_t hala_perf_context_reset(hala_perf_context_t* ctx);

HALA_EXPORT hala_status_t hala_perf_counter_register(
    hala_perf_context_t* ctx,
    const char* name,
    hala_perf_counter_type_t type,
    uint32_t* counter_id);

HALA_EXPORT hala_status_t hala_perf_counter_add(
    hala_perf_context_t* ctx,
    uint32_t counter_id,
    uint64_t value);

HALA_EXPORT hala_status_t hala_perf_counter_get(
    hala_perf_context_t* ctx,
    uint32_t counter_id,
    hala_perf_counter_t* counter);

HALA_EXPORT hala_status_t hala_perf_counter_get_by_name(
    hala_perf_context_t* ctx,
    const char* name,
    hala_perf_counter_t* counter);

HALA_EXPORT hala_status_t hala_perf_get_counter_count(
    hala_perf_context_t* ctx,
    uint32_t* count);

HALA_EXPORT hala_status_t hala_perf_get_counter_at(
    hala_perf_context_t* ctx,
    uint32_t index,
    hala_perf_counter_t* counter);

typedef struct hala_perf_timer hala_perf_timer_t;

HALA_EXPORT hala_status_t hala_perf_timer_create(hala_perf_timer_t** timer);
HALA_EXPORT void hala_perf_timer_destroy(hala_perf_timer_t* timer);
HALA_EXPORT hala_status_t hala_perf_timer_start(hala_perf_timer_t* timer);
HALA_EXPORT hala_status_t hala_perf_timer_stop(hala_perf_timer_t* timer);
HALA_EXPORT hala_status_t hala_perf_timer_elapsed_us(hala_perf_timer_t* timer, double* us);
HALA_EXPORT hala_status_t hala_perf_timer_elapsed_ms(hala_perf_timer_t* timer, double* ms);

typedef struct hala_perf_task_stats {
    uint64_t task_id;
    char task_name[HALA_PERF_NAME_MAX];
    double execution_time_us;
    double wait_time_us;
    uint32_t worker_id;
    uint32_t numa_node;
    bool was_stolen;
} hala_perf_task_stats_t;

typedef struct hala_perf_load_balance_stats {
    uint32_t worker_count;
    uint64_t* tasks_per_worker;
    double* time_per_worker;
    double load_imbalance_ratio;
    double steal_efficiency;
} hala_perf_load_balance_stats_t;

HALA_EXPORT hala_status_t hala_perf_task_stats_record(
    hala_perf_context_t* ctx,
    const hala_perf_task_stats_t* stats);

HALA_EXPORT hala_status_t hala_perf_load_balance_analyze(
    hala_perf_context_t* ctx,
    hala_perf_load_balance_stats_t* stats);

HALA_EXPORT void hala_perf_load_balance_stats_destroy(
    hala_perf_load_balance_stats_t* stats);

HALA_EXPORT hala_status_t hala_perf_report_generate(
    hala_perf_context_t* ctx,
    char* buffer,
    size_t buffer_size,
    size_t* written);

#ifdef __cplusplus
}
#endif

#endif /* HALA_ACCEL_PERFORMANCE_H */
