#include "thread_pool.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef HALA_WINDOWS
#include <windows.h>
#include <process.h>
typedef HANDLE hala_thread_t;
typedef CRITICAL_SECTION hala_mutex_t;
typedef CONDITION_VARIABLE hala_cond_t;
#else
#include <pthread.h>
#include <unistd.h>
typedef pthread_t hala_thread_t;
typedef pthread_mutex_t hala_mutex_t;
typedef pthread_cond_t hala_cond_t;
#endif

typedef struct hala_thread_pool_task {
    hala_thread_pool_task_fn func;
    void* user_data;
    uint32_t priority;
} hala_thread_pool_task_t;

struct hala_work_stealing_deque {
    void** tasks;
    size_t capacity;
    volatile size_t top;
    volatile size_t bottom;
    hala_mutex_t mutex;
};

struct hala_thread_pool {
    hala_thread_t* threads;
    uint32_t thread_count;
    hala_work_stealing_deque_t** queues;
    uint32_t queue_count;

    hala_mutex_t mutex;
    hala_cond_t cond;

    bool shutdown;
    bool enable_work_stealing;

    hala_thread_pool_stats_t stats;
};

static void hala_mutex_init(hala_mutex_t* mutex) {
#ifdef HALA_WINDOWS
    InitializeCriticalSection(mutex);
#else
    pthread_mutex_init(mutex, NULL);
#endif
}

static void hala_mutex_destroy(hala_mutex_t* mutex) {
#ifdef HALA_WINDOWS
    DeleteCriticalSection(mutex);
#else
    pthread_mutex_destroy(mutex);
#endif
}

static void hala_mutex_lock(hala_mutex_t* mutex) {
#ifdef HALA_WINDOWS
    EnterCriticalSection(mutex);
#else
    pthread_mutex_lock(mutex);
#endif
}

static void hala_mutex_unlock(hala_mutex_t* mutex) {
#ifdef HALA_WINDOWS
    LeaveCriticalSection(mutex);
#else
    pthread_mutex_unlock(mutex);
#endif
}

static void hala_cond_init(hala_cond_t* cond) {
#ifdef HALA_WINDOWS
    InitializeConditionVariable(cond);
#else
    pthread_cond_init(cond, NULL);
#endif
}

static void hala_cond_destroy(hala_cond_t* cond) {
#ifdef HALA_WINDOWS
    (void)cond;
#else
    pthread_cond_destroy(cond);
#endif
}

static void hala_cond_wait(hala_cond_t* cond, hala_mutex_t* mutex) {
#ifdef HALA_WINDOWS
    SleepConditionVariableCS(cond, mutex, INFINITE);
#else
    pthread_cond_wait(cond, mutex);
#endif
}

static void hala_cond_signal(hala_cond_t* cond) {
#ifdef HALA_WINDOWS
    WakeConditionVariable(cond);
#else
    pthread_cond_signal(cond);
#endif
}

static void hala_cond_broadcast(hala_cond_t* cond) {
#ifdef HALA_WINDOWS
    WakeAllConditionVariable(cond);
#else
    pthread_cond_broadcast(cond);
#endif
}

static void hala_thread_pool_copy_string(char* dst, size_t dst_size, const char* src) {
    size_t index;

    if (!dst || dst_size == 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }

    for (index = 0; index + 1 < dst_size && src[index] != '\0'; ++index) {
        dst[index] = src[index];
    }
    dst[index] = '\0';
}

static uint32_t hala_thread_pool_max_u32(uint32_t lhs, uint32_t rhs) {
    return (lhs > rhs) ? lhs : rhs;
}

static uint32_t hala_thread_pool_min_u32(uint32_t lhs, uint32_t rhs) {
    return (lhs < rhs) ? lhs : rhs;
}

static uint32_t hala_thread_pool_clamp_u32(
    uint32_t value,
    uint32_t min_value,
    uint32_t max_value)
{
    if (value < min_value) {
        return min_value;
    }
    if (value > max_value) {
        return max_value;
    }
    return value;
}

static uint32_t hala_thread_pool_resolved_thread_count(
    const hala_thread_pool_config_t* config)
{
    uint32_t target_threads;

    if (!config) return 0;

    target_threads = (config->target_threads == 0u) ? config->max_threads : config->target_threads;
    target_threads = hala_thread_pool_clamp_u32(
        target_threads,
        config->min_threads == 0u ? 1u : config->min_threads,
        config->max_threads == 0u ? 1u : config->max_threads);
    return target_threads;
}

static uint32_t hala_thread_pool_resolved_queue_capacity(
    const hala_thread_pool_config_t* config)
{
    uint32_t queue_capacity;

    if (!config) return 0;

    queue_capacity = config->queue_capacity;
    queue_capacity = hala_thread_pool_max_u32(queue_capacity, config->cpu_queue_capacity);
    queue_capacity = hala_thread_pool_max_u32(queue_capacity, config->io_queue_capacity);
    queue_capacity = hala_thread_pool_max_u32(queue_capacity, config->background_queue_capacity);
    return queue_capacity == 0u ? 1u : queue_capacity;
}

void hala_thread_pool_config_init(hala_thread_pool_config_t* config) {
    if (!config) return;

    uint32_t hw_threads = 4;
#ifdef HALA_WINDOWS
    SYSTEM_INFO sysinfo;
    GetSystemInfo(&sysinfo);
    hw_threads = sysinfo.dwNumberOfProcessors;
#else
    hw_threads = sysconf(_SC_NPROCESSORS_ONLN);
#endif

    config->min_threads = 1;
    config->target_threads = hw_threads;
    config->max_threads = hw_threads;
    config->queue_capacity = 1024;
    config->cpu_queue_capacity = 1024;
    config->io_queue_capacity = 256;
    config->background_queue_capacity = 128;
    config->io_submitters = 1;
    config->background_max_workers = hw_threads > 2 ? hw_threads / 2 : 1;
    config->steal_batch_size = 4;
    config->reserved_gpu_submitters = 1;
    config->enable_work_stealing = true;
    config->enable_numa_aware = false;
    config->allow_cross_node_steal = false;
    config->numa_node = -1;
    config->numa_policy = HALA_SCHED_NUMA_NONE;
    config->spin_count = 100;
    config->realtime_budget_us = 5000u;
    config->degradation_step_count = 0u;
    hala_thread_pool_copy_string(config->template_name, sizeof(config->template_name), "default");
    hala_thread_pool_copy_string(config->workflow_name, sizeof(config->workflow_name), "default");
    hala_thread_pool_copy_string(
        config->degradation_policy,
        sizeof(config->degradation_policy),
        "drop_to_cpu_then_reduce_parallelism");
    hala_thread_pool_copy_string(
        config->gpu_fallback,
        sizeof(config->gpu_fallback),
        "cpu_replay");
    for (uint32_t index = 0u; index < HALA_SCHED_DEGRADATION_STEP_COUNT_MAX; ++index) {
        config->degradation_steps[index][0] = '\0';
    }
}

hala_status_t hala_thread_pool_config_apply_scheduler_template(
    hala_thread_pool_config_t* config,
    const hala_sched_thread_pool_template_t* template_out)
{
    uint32_t step_count;

    if (!config || !template_out) return HALA_ERR_NULL_PTR;

    hala_thread_pool_config_init(config);

    config->min_threads = hala_thread_pool_clamp_u32(
        template_out->min_threads == 0u ? 1u : template_out->min_threads,
        1u,
        HALA_THREAD_POOL_MAX_THREADS);
    config->max_threads = template_out->max_threads == 0u
        ? config->min_threads
        : template_out->max_threads;
    if (config->max_threads < config->min_threads) {
        config->max_threads = config->min_threads;
    }
    if (config->max_threads > HALA_THREAD_POOL_MAX_THREADS) {
        config->max_threads = HALA_THREAD_POOL_MAX_THREADS;
    }

    config->target_threads = hala_thread_pool_clamp_u32(
        template_out->target_threads == 0u ? config->max_threads : template_out->target_threads,
        config->min_threads,
        config->max_threads);
    config->cpu_queue_capacity = template_out->cpu_queue_capacity;
    config->io_queue_capacity = template_out->io_queue_capacity;
    config->background_queue_capacity = template_out->background_queue_capacity;
    config->queue_capacity = hala_thread_pool_max_u32(
        template_out->cpu_queue_capacity,
        hala_thread_pool_max_u32(
            template_out->io_queue_capacity,
            template_out->background_queue_capacity));
    if (config->queue_capacity == 0u) {
        config->queue_capacity = 1u;
    }

    config->io_submitters = template_out->io_submitters;
    config->background_max_workers = template_out->background_max_workers;
    config->steal_batch_size = template_out->steal_batch_size;
    config->reserved_gpu_submitters = template_out->reserved_gpu_submitters;
    config->enable_work_stealing =
        template_out->steal_batch_size > 0u && config->target_threads > 1u;
    config->enable_numa_aware = template_out->numa_policy != HALA_SCHED_NUMA_NONE;
    config->allow_cross_node_steal =
        template_out->allow_cross_node_steal &&
        template_out->numa_policy != HALA_SCHED_NUMA_STRICT;
    config->numa_policy = template_out->numa_policy;
    config->numa_node =
        config->enable_numa_aware && template_out->numa_node_count > 0u ? 0 : -1;
    config->spin_count = template_out->spin_limit;
    config->realtime_budget_us = template_out->realtime_budget_us;
    config->degradation_step_count = hala_thread_pool_min_u32(
        template_out->degradation_step_count,
        HALA_SCHED_DEGRADATION_STEP_COUNT_MAX);

    hala_thread_pool_copy_string(
        config->template_name,
        sizeof(config->template_name),
        template_out->template_name);
    hala_thread_pool_copy_string(
        config->workflow_name,
        sizeof(config->workflow_name),
        template_out->workflow_name);
    hala_thread_pool_copy_string(
        config->degradation_policy,
        sizeof(config->degradation_policy),
        template_out->degradation_policy);
    hala_thread_pool_copy_string(
        config->gpu_fallback,
        sizeof(config->gpu_fallback),
        template_out->gpu_fallback);

    for (step_count = 0u; step_count < HALA_SCHED_DEGRADATION_STEP_COUNT_MAX; ++step_count) {
        const char* step =
            step_count < config->degradation_step_count
            ? template_out->degradation_steps[step_count]
            : "";
        hala_thread_pool_copy_string(
            config->degradation_steps[step_count],
            sizeof(config->degradation_steps[step_count]),
            step);
    }

    return HALA_OK;
}

hala_status_t hala_thread_pool_config_from_workflow(
    hala_thread_pool_config_t* config,
    const char* workflow_name)
{
    hala_sched_thread_pool_template_t template_out;
    hala_status_t status;

    if (!config || !workflow_name) return HALA_ERR_NULL_PTR;

    status = hala_sched_thread_pool_template_from_workflow(&template_out, workflow_name);
    if (status != HALA_OK) {
        return status;
    }
    return hala_thread_pool_config_apply_scheduler_template(config, &template_out);
}

hala_status_t hala_thread_pool_config_format(
    const hala_thread_pool_config_t* config,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    int count;
    uint32_t index;
    size_t used = 0u;

    if (written) *written = 0;
    if (!config || !buffer || buffer_size <= 0) return HALA_ERR_INVALID_ARG;

    count = snprintf(
        buffer,
        (size_t)buffer_size,
        "template_name=%s\n"
        "workflow_name=%s\n"
        "min_threads=%u\n"
        "target_threads=%u\n"
        "max_threads=%u\n"
        "queue_capacity=%u\n"
        "cpu_queue_capacity=%u\n"
        "io_queue_capacity=%u\n"
        "background_queue_capacity=%u\n"
        "io_submitters=%u\n"
        "background_max_workers=%u\n"
        "steal_batch_size=%u\n"
        "reserved_gpu_submitters=%u\n"
        "enable_work_stealing=%s\n"
        "enable_numa_aware=%s\n"
        "allow_cross_node_steal=%s\n"
        "numa_node=%d\n"
        "numa_policy=%d\n"
        "spin_count=%u\n"
        "realtime_budget_us=%llu\n"
        "degradation_policy=%s\n"
        "gpu_fallback=%s\n"
        "degradation_step_count=%u\n",
        config->template_name,
        config->workflow_name,
        config->min_threads,
        config->target_threads,
        config->max_threads,
        config->queue_capacity,
        config->cpu_queue_capacity,
        config->io_queue_capacity,
        config->background_queue_capacity,
        config->io_submitters,
        config->background_max_workers,
        config->steal_batch_size,
        config->reserved_gpu_submitters,
        config->enable_work_stealing ? "true" : "false",
        config->enable_numa_aware ? "true" : "false",
        config->allow_cross_node_steal ? "true" : "false",
        config->numa_node,
        (int)config->numa_policy,
        config->spin_count,
        (unsigned long long)config->realtime_budget_us,
        config->degradation_policy,
        config->gpu_fallback,
        config->degradation_step_count);
    if (count < 0 || count >= buffer_size) {
        buffer[buffer_size - 1] = '\0';
        return HALA_ERR_OVERFLOW;
    }
    used = (size_t)count;

    for (index = 0u; index < config->degradation_step_count; ++index) {
        count = snprintf(
            buffer + used,
            (size_t)buffer_size - used,
            "degradation_step[%u]=%s\n",
            index,
            config->degradation_steps[index]);
        if (count < 0 || (size_t)count >= ((size_t)buffer_size - used)) {
            buffer[buffer_size - 1] = '\0';
            return HALA_ERR_OVERFLOW;
        }
        used += (size_t)count;
    }

    if (written) {
        *written = used >= (size_t)INT32_MAX ? INT32_MAX : (int32_t)used;
    }
    return HALA_OK;
}

hala_status_t hala_work_stealing_deque_create(
    size_t capacity,
    hala_work_stealing_deque_t** deque)
{
    if (!deque || capacity == 0) return HALA_ERR_NULL_PTR;

    hala_work_stealing_deque_t* d = (hala_work_stealing_deque_t*)malloc(
        sizeof(hala_work_stealing_deque_t));
    if (!d) return HALA_ERR_ALLOC;

    d->tasks = (void**)malloc(sizeof(void*) * capacity);
    if (!d->tasks) {
        free(d);
        return HALA_ERR_ALLOC;
    }

    d->capacity = capacity;
    d->top = 0;
    d->bottom = 0;
    hala_mutex_init(&d->mutex);

    *deque = d;
    return HALA_OK;
}

void hala_work_stealing_deque_destroy(hala_work_stealing_deque_t* deque) {
    if (!deque) return;

    hala_mutex_destroy(&deque->mutex);
    free(deque->tasks);
    free(deque);
}

hala_status_t hala_work_stealing_deque_push(
    hala_work_stealing_deque_t* deque,
    void* task)
{
    if (!deque || !task) return HALA_ERR_NULL_PTR;

    hala_mutex_lock(&deque->mutex);

    size_t b = deque->bottom;
    size_t t = deque->top;

    if (b - t >= deque->capacity) {
        hala_mutex_unlock(&deque->mutex);
        return HALA_ERR_OVERFLOW;
    }

    deque->tasks[b % deque->capacity] = task;
    deque->bottom = b + 1;

    hala_mutex_unlock(&deque->mutex);
    return HALA_OK;
}

hala_status_t hala_work_stealing_deque_pop(
    hala_work_stealing_deque_t* deque,
    void** task)
{
    if (!deque || !task) return HALA_ERR_NULL_PTR;

    hala_mutex_lock(&deque->mutex);

    size_t b = deque->bottom;
    size_t t = deque->top;

    if (b <= t) {
        hala_mutex_unlock(&deque->mutex);
        return HALA_ERR_INDEX;
    }

    b--;
    deque->bottom = b;
    *task = deque->tasks[b % deque->capacity];

    if (b == t) {
        deque->top = t + 1;
    }

    hala_mutex_unlock(&deque->mutex);
    return HALA_OK;
}

hala_status_t hala_work_stealing_deque_steal(
    hala_work_stealing_deque_t* deque,
    void** task)
{
    if (!deque || !task) return HALA_ERR_NULL_PTR;

    hala_mutex_lock(&deque->mutex);

    size_t t = deque->top;
    size_t b = deque->bottom;

    if (t >= b) {
        hala_mutex_unlock(&deque->mutex);
        return HALA_ERR_INDEX;
    }

    *task = deque->tasks[t % deque->capacity];
    deque->top = t + 1;

    hala_mutex_unlock(&deque->mutex);
    return HALA_OK;
}

size_t hala_work_stealing_deque_size(hala_work_stealing_deque_t* deque) {
    if (!deque) return 0;

    hala_mutex_lock(&deque->mutex);
    size_t size = deque->bottom - deque->top;
    hala_mutex_unlock(&deque->mutex);

    return size;
}

#ifdef HALA_WINDOWS
static unsigned __stdcall worker_thread(void* arg) {
#else
static void* worker_thread(void* arg) {
#endif
    hala_thread_pool_t* pool = (hala_thread_pool_t*)arg;

    while (1) {
        hala_mutex_lock(&pool->mutex);

        while (!pool->shutdown) {
            bool found_task = false;

            for (uint32_t i = 0; i < pool->queue_count; ++i) {
                void* task_ptr = NULL;
                if (hala_work_stealing_deque_pop(pool->queues[i], &task_ptr) == HALA_OK) {
                    found_task = true;
                    hala_mutex_unlock(&pool->mutex);

                    hala_thread_pool_task_t* task = (hala_thread_pool_task_t*)task_ptr;
                    task->func(task->user_data);
                    free(task);

                    hala_mutex_lock(&pool->mutex);
                    pool->stats.tasks_completed++;
                    break;
                }
            }

            if (!found_task) {
                if (pool->enable_work_stealing) {
                    for (uint32_t i = 0; i < pool->queue_count; ++i) {
                        void* task_ptr = NULL;
                        pool->stats.steal_attempts++;
                        if (hala_work_stealing_deque_steal(pool->queues[i], &task_ptr) == HALA_OK) {
                            found_task = true;
                            pool->stats.tasks_stolen++;
                            hala_mutex_unlock(&pool->mutex);

                            hala_thread_pool_task_t* task = (hala_thread_pool_task_t*)task_ptr;
                            task->func(task->user_data);
                            free(task);

                            hala_mutex_lock(&pool->mutex);
                            pool->stats.tasks_completed++;
                            break;
                        } else {
                            pool->stats.steal_failures++;
                        }
                    }
                }

                if (!found_task) {
                    hala_cond_wait(&pool->cond, &pool->mutex);
                }
            }
        }

        if (pool->shutdown) {
            hala_mutex_unlock(&pool->mutex);
            break;
        }

        hala_mutex_unlock(&pool->mutex);
    }

#ifdef HALA_WINDOWS
    return 0;
#else
    return NULL;
#endif
}

hala_status_t hala_thread_pool_create(
    const hala_thread_pool_config_t* config,
    hala_thread_pool_t** pool)
{
    uint32_t thread_count;
    uint32_t queue_capacity;

    if (!config || !pool) return HALA_ERR_NULL_PTR;
    if (config->max_threads == 0 || config->max_threads > HALA_THREAD_POOL_MAX_THREADS) {
        return HALA_ERR_INVALID_ARG;
    }
    if (config->min_threads == 0 || config->min_threads > config->max_threads) {
        return HALA_ERR_INVALID_ARG;
    }

    thread_count = hala_thread_pool_resolved_thread_count(config);
    queue_capacity = hala_thread_pool_resolved_queue_capacity(config);
    if (thread_count == 0u || thread_count > HALA_THREAD_POOL_MAX_THREADS) {
        return HALA_ERR_INVALID_ARG;
    }

    hala_thread_pool_t* p = (hala_thread_pool_t*)malloc(sizeof(hala_thread_pool_t));
    if (!p) return HALA_ERR_ALLOC;

    memset(p, 0, sizeof(hala_thread_pool_t));
    p->thread_count = thread_count;
    p->queue_count = thread_count;
    p->enable_work_stealing = config->enable_work_stealing;
    p->shutdown = false;

    hala_mutex_init(&p->mutex);
    hala_cond_init(&p->cond);

    p->threads = (hala_thread_t*)malloc(sizeof(hala_thread_t) * p->thread_count);
    if (!p->threads) {
        hala_mutex_destroy(&p->mutex);
        hala_cond_destroy(&p->cond);
        free(p);
        return HALA_ERR_ALLOC;
    }

    p->queues = (hala_work_stealing_deque_t**)malloc(
        sizeof(hala_work_stealing_deque_t*) * p->queue_count);
    if (!p->queues) {
        free(p->threads);
        hala_mutex_destroy(&p->mutex);
        hala_cond_destroy(&p->cond);
        free(p);
        return HALA_ERR_ALLOC;
    }

    for (uint32_t i = 0; i < p->queue_count; ++i) {
        hala_status_t status = hala_work_stealing_deque_create(
            queue_capacity, &p->queues[i]);
        if (status != HALA_OK) {
            for (uint32_t j = 0; j < i; ++j) {
                hala_work_stealing_deque_destroy(p->queues[j]);
            }
            free(p->queues);
            free(p->threads);
            hala_mutex_destroy(&p->mutex);
            hala_cond_destroy(&p->cond);
            free(p);
            return status;
        }
    }

    for (uint32_t i = 0; i < p->thread_count; ++i) {
#ifdef HALA_WINDOWS
        p->threads[i] = (HANDLE)_beginthreadex(NULL, 0, worker_thread, p, 0, NULL);
#else
        pthread_create(&p->threads[i], NULL, worker_thread, p);
#endif
    }

    *pool = p;
    return HALA_OK;
}

void hala_thread_pool_destroy(hala_thread_pool_t* pool) {
    if (!pool) return;

    hala_mutex_lock(&pool->mutex);
    pool->shutdown = true;
    hala_cond_broadcast(&pool->cond);
    hala_mutex_unlock(&pool->mutex);

    for (uint32_t i = 0; i < pool->thread_count; ++i) {
#ifdef HALA_WINDOWS
        WaitForSingleObject(pool->threads[i], INFINITE);
        CloseHandle(pool->threads[i]);
#else
        pthread_join(pool->threads[i], NULL);
#endif
    }

    for (uint32_t i = 0; i < pool->queue_count; ++i) {
        hala_work_stealing_deque_destroy(pool->queues[i]);
    }

    free(pool->queues);
    free(pool->threads);
    hala_mutex_destroy(&pool->mutex);
    hala_cond_destroy(&pool->cond);
    free(pool);
}

hala_status_t hala_thread_pool_submit(
    hala_thread_pool_t* pool,
    hala_thread_pool_task_fn func,
    void* user_data,
    uint32_t priority)
{
    if (!pool || !func) return HALA_ERR_NULL_PTR;

    hala_thread_pool_task_t* task = (hala_thread_pool_task_t*)malloc(
        sizeof(hala_thread_pool_task_t));
    if (!task) return HALA_ERR_ALLOC;

    task->func = func;
    task->user_data = user_data;
    task->priority = priority;

    hala_mutex_lock(&pool->mutex);

    uint32_t queue_idx = pool->stats.tasks_submitted % pool->queue_count;
    hala_status_t status = hala_work_stealing_deque_push(pool->queues[queue_idx], task);

    if (status == HALA_OK) {
        pool->stats.tasks_submitted++;
        hala_cond_signal(&pool->cond);
    } else {
        free(task);
    }

    hala_mutex_unlock(&pool->mutex);
    return status;
}

hala_status_t hala_thread_pool_wait(hala_thread_pool_t* pool) {
    if (!pool) return HALA_ERR_NULL_PTR;

    while (1) {
        hala_mutex_lock(&pool->mutex);

        bool all_empty = true;
        for (uint32_t i = 0; i < pool->queue_count; ++i) {
            if (hala_work_stealing_deque_size(pool->queues[i]) > 0) {
                all_empty = false;
                break;
            }
        }

        uint64_t submitted = pool->stats.tasks_submitted;
        uint64_t completed = pool->stats.tasks_completed;

        hala_mutex_unlock(&pool->mutex);

        if (all_empty && submitted == completed) {
            break;
        }

#ifdef HALA_WINDOWS
        Sleep(1);
#else
        usleep(1000);
#endif
    }

    return HALA_OK;
}

hala_status_t hala_thread_pool_get_stats(
    hala_thread_pool_t* pool,
    hala_thread_pool_stats_t* stats)
{
    if (!pool || !stats) return HALA_ERR_NULL_PTR;

    hala_mutex_lock(&pool->mutex);
    *stats = pool->stats;
    stats->active_threads = pool->thread_count;
    stats->queue_depth = 0;
    for (uint32_t i = 0; i < pool->queue_count; ++i) {
        stats->queue_depth += (uint32_t)hala_work_stealing_deque_size(pool->queues[i]);
    }
    stats->idle_threads = stats->queue_depth >= stats->active_threads
        ? 0u
        : (stats->active_threads - stats->queue_depth);
    hala_mutex_unlock(&pool->mutex);

    return HALA_OK;
}

hala_status_t hala_thread_pool_set_thread_count(
    hala_thread_pool_t* pool,
    uint32_t count)
{
    if (!pool) return HALA_ERR_NULL_PTR;
    if (count == 0 || count > HALA_THREAD_POOL_MAX_THREADS) {
        return HALA_ERR_INVALID_ARG;
    }

    return HALA_ERR_NOT_IMPLEMENTED;
}

hala_status_t hala_thread_pool_get_thread_count(
    hala_thread_pool_t* pool,
    uint32_t* count)
{
    if (!pool || !count) return HALA_ERR_NULL_PTR;

    hala_mutex_lock(&pool->mutex);
    *count = pool->thread_count;
    hala_mutex_unlock(&pool->mutex);

    return HALA_OK;
}

hala_status_t hala_thread_pool_create_for_workflow(
    const char* workflow_name,
    hala_thread_pool_t** pool,
    hala_thread_pool_config_t* effective_config)
{
    hala_thread_pool_config_t local_config;
    hala_status_t status;
    hala_thread_pool_config_t* config_out =
        effective_config ? effective_config : &local_config;

    if (!workflow_name || !pool) return HALA_ERR_NULL_PTR;

    status = hala_thread_pool_config_from_workflow(config_out, workflow_name);
    if (status != HALA_OK) {
        return status;
    }
    return hala_thread_pool_create(config_out, pool);
}
