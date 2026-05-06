#include "performance.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

#ifdef HALA_WINDOWS
#include <windows.h>
#else
#include <sys/time.h>
#include <time.h>
#endif

struct hala_perf_context {
    hala_perf_counter_t counters[HALA_PERF_COUNTER_MAX];
    uint32_t counter_count;
    hala_perf_task_stats_t* task_stats;
    size_t task_stats_count;
    size_t task_stats_capacity;
};

struct hala_perf_timer {
    uint64_t start_time;
    uint64_t end_time;
    bool running;
};

static uint64_t hala_perf_get_time_us(void) {
#ifdef HALA_WINDOWS
    LARGE_INTEGER freq, counter;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&counter);
    return (uint64_t)((counter.QuadPart * 1000000) / freq.QuadPart);
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)(ts.tv_sec * 1000000ULL + ts.tv_nsec / 1000);
#endif
}

hala_status_t hala_perf_context_create(hala_perf_context_t** ctx) {
    if (!ctx) return HALA_ERR_NULL_PTR;

    hala_perf_context_t* c = (hala_perf_context_t*)malloc(sizeof(hala_perf_context_t));
    if (!c) return HALA_ERR_ALLOC;

    memset(c, 0, sizeof(hala_perf_context_t));
    c->task_stats_capacity = 1024;
    c->task_stats = (hala_perf_task_stats_t*)malloc(
        sizeof(hala_perf_task_stats_t) * c->task_stats_capacity);

    if (!c->task_stats) {
        free(c);
        return HALA_ERR_ALLOC;
    }

    *ctx = c;
    return HALA_OK;
}

void hala_perf_context_destroy(hala_perf_context_t* ctx) {
    if (!ctx) return;
    if (ctx->task_stats) free(ctx->task_stats);
    free(ctx);
}

hala_status_t hala_perf_context_reset(hala_perf_context_t* ctx) {
    if (!ctx) return HALA_ERR_NULL_PTR;

    memset(ctx->counters, 0, sizeof(ctx->counters));
    ctx->counter_count = 0;
    ctx->task_stats_count = 0;

    return HALA_OK;
}

hala_status_t hala_perf_counter_register(
    hala_perf_context_t* ctx,
    const char* name,
    hala_perf_counter_type_t type,
    uint32_t* counter_id)
{
    if (!ctx || !name || !counter_id) return HALA_ERR_NULL_PTR;
    if (ctx->counter_count >= HALA_PERF_COUNTER_MAX) return HALA_ERR_OVERFLOW;

    uint32_t id = ctx->counter_count++;
    hala_perf_counter_t* counter = &ctx->counters[id];

    strncpy(counter->name, name, HALA_PERF_NAME_MAX - 1);
    counter->name[HALA_PERF_NAME_MAX - 1] = '\0';
    counter->type = type;
    counter->value = 0;
    counter->count = 0;
    counter->min_value = INFINITY;
    counter->max_value = -INFINITY;
    counter->avg_value = 0.0;

    *counter_id = id;
    return HALA_OK;
}

hala_status_t hala_perf_counter_add(
    hala_perf_context_t* ctx,
    uint32_t counter_id,
    uint64_t value)
{
    if (!ctx) return HALA_ERR_NULL_PTR;
    if (counter_id >= ctx->counter_count) return HALA_ERR_INDEX;

    hala_perf_counter_t* counter = &ctx->counters[counter_id];
    counter->value += value;
    counter->count++;

    double dval = (double)value;
    if (dval < counter->min_value) counter->min_value = dval;
    if (dval > counter->max_value) counter->max_value = dval;
    counter->avg_value = (double)counter->value / (double)counter->count;

    return HALA_OK;
}

hala_status_t hala_perf_counter_get(
    hala_perf_context_t* ctx,
    uint32_t counter_id,
    hala_perf_counter_t* counter)
{
    if (!ctx || !counter) return HALA_ERR_NULL_PTR;
    if (counter_id >= ctx->counter_count) return HALA_ERR_INDEX;

    *counter = ctx->counters[counter_id];
    return HALA_OK;
}

hala_status_t hala_perf_counter_get_by_name(
    hala_perf_context_t* ctx,
    const char* name,
    hala_perf_counter_t* counter)
{
    if (!ctx || !name || !counter) return HALA_ERR_NULL_PTR;

    for (uint32_t i = 0; i < ctx->counter_count; ++i) {
        if (strcmp(ctx->counters[i].name, name) == 0) {
            *counter = ctx->counters[i];
            return HALA_OK;
        }
    }

    return HALA_ERR_INDEX;
}

hala_status_t hala_perf_get_counter_count(
    hala_perf_context_t* ctx,
    uint32_t* count)
{
    if (!ctx || !count) return HALA_ERR_NULL_PTR;
    *count = ctx->counter_count;
    return HALA_OK;
}

hala_status_t hala_perf_get_counter_at(
    hala_perf_context_t* ctx,
    uint32_t index,
    hala_perf_counter_t* counter)
{
    if (!ctx || !counter) return HALA_ERR_NULL_PTR;
    if (index >= ctx->counter_count) return HALA_ERR_INDEX;

    *counter = ctx->counters[index];
    return HALA_OK;
}

hala_status_t hala_perf_timer_create(hala_perf_timer_t** timer) {
    if (!timer) return HALA_ERR_NULL_PTR;

    hala_perf_timer_t* t = (hala_perf_timer_t*)malloc(sizeof(hala_perf_timer_t));
    if (!t) return HALA_ERR_ALLOC;

    t->start_time = 0;
    t->end_time = 0;
    t->running = false;

    *timer = t;
    return HALA_OK;
}

void hala_perf_timer_destroy(hala_perf_timer_t* timer) {
    if (timer) free(timer);
}

hala_status_t hala_perf_timer_start(hala_perf_timer_t* timer) {
    if (!timer) return HALA_ERR_NULL_PTR;

    timer->start_time = hala_perf_get_time_us();
    timer->running = true;

    return HALA_OK;
}

hala_status_t hala_perf_timer_stop(hala_perf_timer_t* timer) {
    if (!timer) return HALA_ERR_NULL_PTR;
    if (!timer->running) return HALA_ERR_STATE;

    timer->end_time = hala_perf_get_time_us();
    timer->running = false;

    return HALA_OK;
}

hala_status_t hala_perf_timer_elapsed_us(hala_perf_timer_t* timer, double* us) {
    if (!timer || !us) return HALA_ERR_NULL_PTR;

    if (timer->running) {
        *us = (double)(hala_perf_get_time_us() - timer->start_time);
    } else {
        *us = (double)(timer->end_time - timer->start_time);
    }

    return HALA_OK;
}

hala_status_t hala_perf_timer_elapsed_ms(hala_perf_timer_t* timer, double* ms) {
    if (!timer || !ms) return HALA_ERR_NULL_PTR;

    double us;
    hala_status_t status = hala_perf_timer_elapsed_us(timer, &us);
    if (status != HALA_OK) return status;

    *ms = us / 1000.0;
    return HALA_OK;
}

hala_status_t hala_perf_task_stats_record(
    hala_perf_context_t* ctx,
    const hala_perf_task_stats_t* stats)
{
    if (!ctx || !stats) return HALA_ERR_NULL_PTR;

    if (ctx->task_stats_count >= ctx->task_stats_capacity) {
        size_t new_capacity = ctx->task_stats_capacity * 2;
        hala_perf_task_stats_t* new_stats = (hala_perf_task_stats_t*)realloc(
            ctx->task_stats, sizeof(hala_perf_task_stats_t) * new_capacity);

        if (!new_stats) return HALA_ERR_ALLOC;

        ctx->task_stats = new_stats;
        ctx->task_stats_capacity = new_capacity;
    }

    ctx->task_stats[ctx->task_stats_count++] = *stats;
    return HALA_OK;
}

hala_status_t hala_perf_load_balance_analyze(
    hala_perf_context_t* ctx,
    hala_perf_load_balance_stats_t* stats)
{
    if (!ctx || !stats) return HALA_ERR_NULL_PTR;

    memset(stats, 0, sizeof(hala_perf_load_balance_stats_t));

    if (ctx->task_stats_count == 0) return HALA_OK;

    uint32_t max_worker = 0;
    for (size_t i = 0; i < ctx->task_stats_count; ++i) {
        if (ctx->task_stats[i].worker_id > max_worker) {
            max_worker = ctx->task_stats[i].worker_id;
        }
    }

    stats->worker_count = max_worker + 1;
    stats->tasks_per_worker = (uint64_t*)calloc(stats->worker_count, sizeof(uint64_t));
    stats->time_per_worker = (double*)calloc(stats->worker_count, sizeof(double));

    if (!stats->tasks_per_worker || !stats->time_per_worker) {
        hala_perf_load_balance_stats_destroy(stats);
        return HALA_ERR_ALLOC;
    }

    uint64_t total_stolen = 0;
    for (size_t i = 0; i < ctx->task_stats_count; ++i) {
        uint32_t worker = ctx->task_stats[i].worker_id;
        stats->tasks_per_worker[worker]++;
        stats->time_per_worker[worker] += ctx->task_stats[i].execution_time_us;
        if (ctx->task_stats[i].was_stolen) total_stolen++;
    }

    double max_time = 0.0;
    double min_time = INFINITY;
    for (uint32_t i = 0; i < stats->worker_count; ++i) {
        if (stats->time_per_worker[i] > max_time) max_time = stats->time_per_worker[i];
        if (stats->time_per_worker[i] < min_time) min_time = stats->time_per_worker[i];
    }

    stats->load_imbalance_ratio = (min_time > 0.0) ? (max_time / min_time) : 1.0;
    stats->steal_efficiency = (double)total_stolen / (double)ctx->task_stats_count;

    return HALA_OK;
}

void hala_perf_load_balance_stats_destroy(hala_perf_load_balance_stats_t* stats) {
    if (!stats) return;

    if (stats->tasks_per_worker) free(stats->tasks_per_worker);
    if (stats->time_per_worker) free(stats->time_per_worker);

    memset(stats, 0, sizeof(hala_perf_load_balance_stats_t));
}

hala_status_t hala_perf_report_generate(
    hala_perf_context_t* ctx,
    char* buffer,
    size_t buffer_size,
    size_t* written)
{
    if (!ctx || !buffer || !written) return HALA_ERR_NULL_PTR;

    size_t offset = 0;
    int n;

    n = snprintf(buffer + offset, buffer_size - offset,
                 "=== Performance Report ===\n\n");
    if (n < 0 || (size_t)n >= buffer_size - offset) return HALA_ERR_OVERFLOW;
    offset += n;

    n = snprintf(buffer + offset, buffer_size - offset,
                 "Counters (%u):\n", ctx->counter_count);
    if (n < 0 || (size_t)n >= buffer_size - offset) return HALA_ERR_OVERFLOW;
    offset += n;

    for (uint32_t i = 0; i < ctx->counter_count; ++i) {
        hala_perf_counter_t* c = &ctx->counters[i];
        const char* type_str = "unknown";
        switch (c->type) {
            case HALA_PERF_COUNTER_TIME: type_str = "time"; break;
            case HALA_PERF_COUNTER_COUNT: type_str = "count"; break;
            case HALA_PERF_COUNTER_BYTES: type_str = "bytes"; break;
            case HALA_PERF_COUNTER_FLOPS: type_str = "flops"; break;
        }

        n = snprintf(buffer + offset, buffer_size - offset,
                     "  %s (%s): total=%llu, count=%llu, avg=%.2f, min=%.2f, max=%.2f\n",
                     c->name, type_str,
                     (unsigned long long)c->value,
                     (unsigned long long)c->count,
                     c->avg_value, c->min_value, c->max_value);
        if (n < 0 || (size_t)n >= buffer_size - offset) return HALA_ERR_OVERFLOW;
        offset += n;
    }

    n = snprintf(buffer + offset, buffer_size - offset,
                 "\nTask Statistics: %zu tasks recorded\n",
                 ctx->task_stats_count);
    if (n < 0 || (size_t)n >= buffer_size - offset) return HALA_ERR_OVERFLOW;
    offset += n;

    *written = offset;
    return HALA_OK;
}
