#ifndef HALA_ACCEL_THREAD_POOL_H
#define HALA_ACCEL_THREAD_POOL_H

#include "../include/hala_runtime.h"
#include "task_scheduler.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HALA_THREAD_POOL_MAX_THREADS 256
#define HALA_THREAD_POOL_MAX_QUEUES 16

typedef struct hala_thread_pool hala_thread_pool_t;
typedef void (*hala_thread_pool_task_fn)(void* user_data);

typedef struct hala_thread_pool_config {
    uint32_t min_threads;
    uint32_t target_threads;
    uint32_t max_threads;
    uint32_t queue_capacity;
    uint32_t cpu_queue_capacity;
    uint32_t io_queue_capacity;
    uint32_t background_queue_capacity;
    uint32_t io_submitters;
    uint32_t background_max_workers;
    uint32_t steal_batch_size;
    uint32_t reserved_gpu_submitters;
    bool enable_work_stealing;
    bool enable_numa_aware;
    bool allow_cross_node_steal;
    int32_t numa_node;
    hala_sched_numa_policy_t numa_policy;
    uint32_t spin_count;
    uint64_t realtime_budget_us;
    uint32_t degradation_step_count;
    char template_name[HALA_SCHED_NAME_MAX];
    char workflow_name[HALA_SCHED_NAME_MAX];
    char degradation_policy[HALA_SCHED_LABEL_MAX];
    char gpu_fallback[HALA_SCHED_LABEL_MAX];
    char degradation_steps[HALA_SCHED_DEGRADATION_STEP_COUNT_MAX][HALA_SCHED_LABEL_MAX];
} hala_thread_pool_config_t;

typedef struct hala_thread_pool_stats {
    uint64_t tasks_submitted;
    uint64_t tasks_completed;
    uint64_t tasks_stolen;
    uint64_t steal_attempts;
    uint64_t steal_failures;
    uint32_t active_threads;
    uint32_t idle_threads;
    uint32_t queue_depth;
} hala_thread_pool_stats_t;

HALA_EXPORT hala_status_t hala_thread_pool_create(
    const hala_thread_pool_config_t* config,
    hala_thread_pool_t** pool);

HALA_EXPORT void hala_thread_pool_destroy(hala_thread_pool_t* pool);

HALA_EXPORT hala_status_t hala_thread_pool_submit(
    hala_thread_pool_t* pool,
    hala_thread_pool_task_fn func,
    void* user_data,
    uint32_t priority);

HALA_EXPORT hala_status_t hala_thread_pool_wait(hala_thread_pool_t* pool);

HALA_EXPORT hala_status_t hala_thread_pool_get_stats(
    hala_thread_pool_t* pool,
    hala_thread_pool_stats_t* stats);

HALA_EXPORT void hala_thread_pool_config_init(hala_thread_pool_config_t* config);

HALA_EXPORT hala_status_t hala_thread_pool_config_apply_scheduler_template(
    hala_thread_pool_config_t* config,
    const hala_sched_thread_pool_template_t* template_out);

HALA_EXPORT hala_status_t hala_thread_pool_config_from_workflow(
    hala_thread_pool_config_t* config,
    const char* workflow_name);

HALA_EXPORT hala_status_t hala_thread_pool_config_format(
    const hala_thread_pool_config_t* config,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

HALA_EXPORT hala_status_t hala_thread_pool_set_thread_count(
    hala_thread_pool_t* pool,
    uint32_t count);

HALA_EXPORT hala_status_t hala_thread_pool_get_thread_count(
    hala_thread_pool_t* pool,
    uint32_t* count);

HALA_EXPORT hala_status_t hala_thread_pool_create_for_workflow(
    const char* workflow_name,
    hala_thread_pool_t** pool,
    hala_thread_pool_config_t* effective_config);

typedef struct hala_work_stealing_deque hala_work_stealing_deque_t;

HALA_EXPORT hala_status_t hala_work_stealing_deque_create(
    size_t capacity,
    hala_work_stealing_deque_t** deque);

HALA_EXPORT void hala_work_stealing_deque_destroy(hala_work_stealing_deque_t* deque);

HALA_EXPORT hala_status_t hala_work_stealing_deque_push(
    hala_work_stealing_deque_t* deque,
    void* task);

HALA_EXPORT hala_status_t hala_work_stealing_deque_pop(
    hala_work_stealing_deque_t* deque,
    void** task);

HALA_EXPORT hala_status_t hala_work_stealing_deque_steal(
    hala_work_stealing_deque_t* deque,
    void** task);

HALA_EXPORT size_t hala_work_stealing_deque_size(hala_work_stealing_deque_t* deque);

#ifdef __cplusplus
}
#endif

#endif /* HALA_ACCEL_THREAD_POOL_H */
