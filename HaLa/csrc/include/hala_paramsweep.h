#pragma once

#ifndef HALA_PARAMSWEEP_H
#define HALA_PARAMSWEEP_H

#include <stddef.h>
#include <stdint.h>

#include "hala_platform.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum HalaGridSpacing {
    HALA_GRID_UNIFORM = 0,
    HALA_GRID_LOG = 1,
    HALA_GRID_CUSTOM = 2
} HalaGridSpacing;

typedef enum HalaParallelStrategy {
    HALA_PARALLEL_SERIAL = 0,
    HALA_PARALLEL_THREAD = 1,
    HALA_PARALLEL_SIMD = 2
} HalaParallelStrategy;

typedef struct HalaParamAxis {
    const char* name;
    double lo;
    double hi;
    int n_steps;
    HalaGridSpacing spacing;
    const double* custom_points;
} HalaParamAxis;

typedef struct HalaSweepPlan {
    const HalaParamAxis* axes;
    int n_axes;
    HalaParallelStrategy parallel;
    int n_threads;
    double timeout_ms;
    int store_all;
} HalaSweepPlan;

typedef struct HalaParameterGrid {
    double* coords;
    size_t n_points;
    int n_axes;
    int* shape;
} HalaParameterGrid;

typedef struct HalaSweepResult {
    const HalaParameterGrid* grid;
    double* values;
    double* errors;
    int* converged;
    size_t n_points;
    double elapsed_ms;
    int n_failed;
} HalaSweepResult;

typedef double (*HalaSweepFn)(const double* params, int n_params, void* ctx);

HALA_EXPORT HalaParameterGrid* hala_grid_new(const HalaSweepPlan* plan);
HALA_EXPORT void hala_grid_free(HalaParameterGrid* grid);

HALA_EXPORT HalaSweepResult* hala_sweep_result_new(size_t n_points);
HALA_EXPORT void hala_sweep_result_free(HalaSweepResult* result);

HALA_EXPORT int hala_sweep_1d(
    HalaSweepFn f,
    void* ctx,
    const HalaParamAxis* axis,
    HalaParallelStrategy parallel,
    HalaSweepResult* out);

HALA_EXPORT int hala_sweep_2d(
    HalaSweepFn f,
    void* ctx,
    const HalaParamAxis* axis0,
    const HalaParamAxis* axis1,
    HalaParallelStrategy parallel,
    HalaSweepResult* out);

HALA_EXPORT int hala_sweep_nd(
    HalaSweepFn f,
    void* ctx,
    const HalaSweepPlan* plan,
    HalaSweepResult* out);

HALA_EXPORT double hala_sweep_convergence_rate(const HalaSweepResult* result);

#ifdef __cplusplus
}
#endif

#endif /* HALA_PARAMSWEEP_H */
