/**
 * env_base.c - RL Environment Base Implementation
 */
#include "env_base.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* ================================================================== */
/*  Space Creation                                                     */
/* ================================================================== */

hala_space_t* hala_space_discrete_create(int32_t n) {
    hala_space_t* space = (hala_space_t*)malloc(sizeof(hala_space_t));
    space->type = HALA_SPACE_DISCRETE;
    space->n = n;
    space->shape = NULL;
    space->ndim = 0;
    space->low = NULL;
    space->high = NULL;
    space->data = NULL;
    return space;
}

hala_space_t* hala_space_box_create(double* low, double* high, int32_t* shape, int32_t ndim) {
    hala_space_t* space = (hala_space_t*)malloc(sizeof(hala_space_t));
    space->type = HALA_SPACE_BOX;
    space->ndim = ndim;

    space->shape = (int32_t*)malloc(ndim * sizeof(int32_t));
    memcpy(space->shape, shape, ndim * sizeof(int32_t));

    int32_t size = 1;
    for (int32_t i = 0; i < ndim; i++) {
        size *= shape[i];
    }

    space->low = (double*)malloc(size * sizeof(double));
    space->high = (double*)malloc(size * sizeof(double));
    memcpy(space->low, low, size * sizeof(double));
    memcpy(space->high, high, size * sizeof(double));

    space->n = 0;
    space->data = NULL;
    return space;
}

hala_space_t* hala_space_multi_discrete_create(int32_t* nvec, int32_t n) {
    hala_space_t* space = (hala_space_t*)malloc(sizeof(hala_space_t));
    space->type = HALA_SPACE_MULTI_DISCRETE;
    space->ndim = 1;
    space->shape = (int32_t*)malloc(sizeof(int32_t));
    space->shape[0] = n;
    space->n = n;

    space->data = malloc(n * sizeof(int32_t));
    memcpy(space->data, nvec, n * sizeof(int32_t));

    space->low = NULL;
    space->high = NULL;
    return space;
}

void hala_space_destroy(hala_space_t* space) {
    if (!space) return;
    free(space->shape);
    free(space->low);
    free(space->high);
    free(space->data);
    free(space);
}

/* ================================================================== */
/*  Array Operations                                                   */
/* ================================================================== */

hala_array_t* hala_array_create(int32_t* shape, int32_t ndim) {
    hala_array_t* array = (hala_array_t*)malloc(sizeof(hala_array_t));
    array->ndim = ndim;
    array->shape = (int32_t*)malloc(ndim * sizeof(int32_t));
    memcpy(array->shape, shape, ndim * sizeof(int32_t));

    array->size = 1;
    for (int32_t i = 0; i < ndim; i++) {
        array->size *= shape[i];
    }

    array->data = (double*)malloc(array->size * sizeof(double));
    return array;
}

hala_array_t* hala_array_zeros(int32_t* shape, int32_t ndim) {
    hala_array_t* array = hala_array_create(shape, ndim);
    memset(array->data, 0, array->size * sizeof(double));
    return array;
}

hala_array_t* hala_array_ones(int32_t* shape, int32_t ndim) {
    hala_array_t* array = hala_array_create(shape, ndim);
    for (int32_t i = 0; i < array->size; i++) {
        array->data[i] = 1.0;
    }
    return array;
}

hala_array_t* hala_array_copy(const hala_array_t* src) {
    hala_array_t* dst = hala_array_create(src->shape, src->ndim);
    memcpy(dst->data, src->data, src->size * sizeof(double));
    return dst;
}

void hala_array_destroy(hala_array_t* array) {
    if (!array) return;
    free(array->data);
    free(array->shape);
    free(array);
}

/* ================================================================== */
/*  Random Number Generation                                           */
/* ================================================================== */

double hala_random_uniform(uint64_t* seed) {
    *seed = *seed * 6364136223846793005ULL + 1442695040888963407ULL;
    return (double)(*seed >> 32) / 4294967296.0;
}

double hala_random_normal(uint64_t* seed, double mean, double std) {
    /* Box-Muller transform */
    double u1 = hala_random_uniform(seed);
    double u2 = hala_random_uniform(seed);
    double z0 = sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
    return mean + std * z0;
}

int32_t hala_random_int(uint64_t* seed, int32_t low, int32_t high) {
    double u = hala_random_uniform(seed);
    return low + (int32_t)(u * (high - low));
}

/* ================================================================== */
/*  Space Sampling                                                     */
/* ================================================================== */

hala_array_t* hala_space_sample(hala_space_t* space, uint64_t* seed) {
    if (space->type == HALA_SPACE_DISCRETE) {
        int32_t shape[1] = {1};
        hala_array_t* sample = hala_array_create(shape, 1);
        sample->data[0] = (double)hala_random_int(seed, 0, space->n);
        return sample;
    } else if (space->type == HALA_SPACE_BOX) {
        hala_array_t* sample = hala_array_create(space->shape, space->ndim);
        for (int32_t i = 0; i < sample->size; i++) {
            double u = hala_random_uniform(seed);
            sample->data[i] = space->low[i] + u * (space->high[i] - space->low[i]);
        }
        return sample;
    }
    return NULL;
}

bool hala_space_contains(hala_space_t* space, hala_array_t* x) {
    if (space->type == HALA_SPACE_DISCRETE) {
        int32_t val = (int32_t)x->data[0];
        return val >= 0 && val < space->n;
    } else if (space->type == HALA_SPACE_BOX) {
        if (x->ndim != space->ndim) return false;
        for (int32_t i = 0; i < x->size; i++) {
            if (x->data[i] < space->low[i] || x->data[i] > space->high[i]) {
                return false;
            }
        }
        return true;
    }
    return false;
}

/* ================================================================== */
/*  Step Result                                                        */
/* ================================================================== */

hala_step_result_t* hala_step_result_create(void) {
    hala_step_result_t* result = (hala_step_result_t*)malloc(sizeof(hala_step_result_t));
    result->observation = NULL;
    result->reward = 0.0;
    result->done = false;
    result->truncated = false;
    result->info = NULL;
    return result;
}

void hala_step_result_destroy(hala_step_result_t* result) {
    if (!result) return;
    hala_array_destroy(result->observation);
    free(result->info);
    free(result);
}
