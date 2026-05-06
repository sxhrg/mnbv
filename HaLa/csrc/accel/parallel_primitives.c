#include "parallel_primitives.h"
#include <string.h>
#include <stdlib.h>

#ifdef HALA_WINDOWS
#include <windows.h>
#else
#include <pthread.h>
#include <unistd.h>
#endif

static size_t hala_get_default_grain_size(size_t total_count) {
    size_t num_threads = 8;
#ifdef HALA_WINDOWS
    SYSTEM_INFO sysinfo;
    GetSystemInfo(&sysinfo);
    num_threads = sysinfo.dwNumberOfProcessors;
#else
    num_threads = sysconf(_SC_NPROCESSORS_ONLN);
#endif
    size_t grain = total_count / (num_threads * 4);
    return grain < 64 ? 64 : grain;
}

void hala_parallel_for_config_init(hala_parallel_for_config_t* config) {
    config->start = 0;
    config->end = 0;
    config->grain_size = 0;
    config->priority = 100;
    config->numa_node = -1;
    config->allow_steal = true;
}

void hala_parallel_reduce_config_init(hala_parallel_reduce_config_t* config) {
    config->start = 0;
    config->end = 0;
    config->grain_size = 0;
    config->result_size = 0;
    config->identity_value = NULL;
    config->priority = 100;
    config->numa_node = -1;
}

void hala_parallel_scan_config_init(hala_parallel_scan_config_t* config) {
    config->count = 0;
    config->element_size = 0;
    config->grain_size = 0;
    config->inclusive = true;
    config->priority = 100;
}

void hala_parallel_sort_config_init(hala_parallel_sort_config_t* config) {
    config->count = 0;
    config->element_size = 0;
    config->grain_size = 0;
    config->stable = false;
    config->priority = 100;
}

typedef struct parallel_for_task_data {
    hala_parallel_for_fn func;
    void* user_data;
    size_t start;
    size_t end;
} parallel_for_task_data_t;

static void parallel_for_execute_range(void* task_data) {
    parallel_for_task_data_t* data = (parallel_for_task_data_t*)task_data;
    for (size_t i = data->start; i < data->end; ++i) {
        data->func(data->user_data, i);
    }
}

hala_status_t hala_parallel_for(
    hala_parallel_for_fn func,
    void* user_data,
    const hala_parallel_for_config_t* config)
{
    if (!func || !config) return HALA_ERR_NULL_PTR;
    if (config->end <= config->start) return HALA_OK;

    size_t total = config->end - config->start;
    size_t grain = config->grain_size > 0 ? config->grain_size : hala_get_default_grain_size(total);

    if (total <= grain) {
        for (size_t i = config->start; i < config->end; ++i) {
            func(user_data, i);
        }
        return HALA_OK;
    }

    size_t num_chunks = (total + grain - 1) / grain;
    parallel_for_task_data_t* tasks = (parallel_for_task_data_t*)malloc(
        sizeof(parallel_for_task_data_t) * num_chunks);
    if (!tasks) return HALA_ERR_ALLOC;

    for (size_t i = 0; i < num_chunks; ++i) {
        size_t chunk_start = config->start + i * grain;
        size_t chunk_end = chunk_start + grain;
        if (chunk_end > config->end) chunk_end = config->end;

        tasks[i].func = func;
        tasks[i].user_data = user_data;
        tasks[i].start = chunk_start;
        tasks[i].end = chunk_end;
    }

    for (size_t i = 0; i < num_chunks; ++i) {
        parallel_for_execute_range(&tasks[i]);
    }

    free(tasks);
    return HALA_OK;
}

hala_status_t hala_parallel_for_simple(
    hala_parallel_for_fn func,
    void* user_data,
    size_t start,
    size_t end)
{
    hala_parallel_for_config_t config;
    hala_parallel_for_config_init(&config);
    config.start = start;
    config.end = end;
    return hala_parallel_for(func, user_data, &config);
}

hala_status_t hala_parallel_reduce(
    hala_parallel_reduce_fn func,
    hala_parallel_combine_fn combine,
    void* user_data,
    void* result,
    const hala_parallel_reduce_config_t* config)
{
    if (!func || !combine || !result || !config) return HALA_ERR_NULL_PTR;
    if (config->end <= config->start) return HALA_OK;
    if (config->result_size == 0) return HALA_ERR_INVALID_ARG;

    size_t total = config->end - config->start;
    size_t grain = config->grain_size > 0 ? config->grain_size : hala_get_default_grain_size(total);

    if (config->identity_value) {
        memcpy(result, config->identity_value, config->result_size);
    } else {
        memset(result, 0, config->result_size);
    }

    if (total <= grain) {
        void* local = malloc(config->result_size);
        if (!local) return HALA_ERR_ALLOC;

        if (config->identity_value) {
            memcpy(local, config->identity_value, config->result_size);
        } else {
            memset(local, 0, config->result_size);
        }

        for (size_t i = config->start; i < config->end; ++i) {
            func(user_data, i, local);
        }

        combine(result, local);
        free(local);
        return HALA_OK;
    }

    size_t num_chunks = (total + grain - 1) / grain;
    void** locals = (void**)malloc(sizeof(void*) * num_chunks);
    if (!locals) return HALA_ERR_ALLOC;

    for (size_t i = 0; i < num_chunks; ++i) {
        locals[i] = malloc(config->result_size);
        if (!locals[i]) {
            for (size_t j = 0; j < i; ++j) free(locals[j]);
            free(locals);
            return HALA_ERR_ALLOC;
        }

        if (config->identity_value) {
            memcpy(locals[i], config->identity_value, config->result_size);
        } else {
            memset(locals[i], 0, config->result_size);
        }
    }

    for (size_t i = 0; i < num_chunks; ++i) {
        size_t chunk_start = config->start + i * grain;
        size_t chunk_end = chunk_start + grain;
        if (chunk_end > config->end) chunk_end = config->end;

        for (size_t j = chunk_start; j < chunk_end; ++j) {
            func(user_data, j, locals[i]);
        }
    }

    for (size_t i = 0; i < num_chunks; ++i) {
        combine(result, locals[i]);
        free(locals[i]);
    }
    free(locals);

    return HALA_OK;
}

hala_status_t hala_parallel_scan(
    void* input,
    void* output,
    hala_parallel_combine_fn op,
    const hala_parallel_scan_config_t* config)
{
    if (!input || !output || !op || !config) return HALA_ERR_NULL_PTR;
    if (config->count == 0 || config->element_size == 0) return HALA_ERR_INVALID_ARG;

    char* in = (char*)input;
    char* out = (char*)output;
    size_t elem_size = config->element_size;

    if (config->inclusive) {
        memcpy(out, in, elem_size);
        for (size_t i = 1; i < config->count; ++i) {
            memcpy(out + i * elem_size, out + (i - 1) * elem_size, elem_size);
            op(out + i * elem_size, in + i * elem_size);
        }
    } else {
        memset(out, 0, elem_size);
        for (size_t i = 1; i < config->count; ++i) {
            memcpy(out + i * elem_size, out + (i - 1) * elem_size, elem_size);
            op(out + i * elem_size, in + (i - 1) * elem_size);
        }
    }

    return HALA_OK;
}

static void quicksort_impl(
    char* data,
    size_t left,
    size_t right,
    size_t elem_size,
    hala_parallel_compare_fn compare,
    void* user_data,
    char* temp)
{
    if (left >= right) return;

    size_t pivot = left + (right - left) / 2;
    memcpy(temp, data + pivot * elem_size, elem_size);

    size_t i = left;
    size_t j = right;

    while (i <= j) {
        while (i <= right && compare(data + i * elem_size, temp, user_data) < 0) i++;
        while (j >= left && compare(data + j * elem_size, temp, user_data) > 0) {
            if (j == 0) break;
            j--;
        }

        if (i <= j) {
            if (i != j) {
                memcpy(temp, data + i * elem_size, elem_size);
                memcpy(data + i * elem_size, data + j * elem_size, elem_size);
                memcpy(data + j * elem_size, temp, elem_size);
            }
            i++;
            if (j > 0) j--;
        }
    }

    if (left < j) quicksort_impl(data, left, j, elem_size, compare, user_data, temp);
    if (i < right) quicksort_impl(data, i, right, elem_size, compare, user_data, temp);
}

hala_status_t hala_parallel_sort(
    void* data,
    hala_parallel_compare_fn compare,
    void* user_data,
    const hala_parallel_sort_config_t* config)
{
    if (!data || !compare || !config) return HALA_ERR_NULL_PTR;
    if (config->count == 0 || config->element_size == 0) return HALA_ERR_INVALID_ARG;
    if (config->count == 1) return HALA_OK;

    char* temp = (char*)malloc(config->element_size);
    if (!temp) return HALA_ERR_ALLOC;

    quicksort_impl((char*)data, 0, config->count - 1, config->element_size,
                   compare, user_data, temp);

    free(temp);
    return HALA_OK;
}
