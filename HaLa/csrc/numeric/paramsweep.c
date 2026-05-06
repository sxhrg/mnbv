#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif

#include "../include/hala_paramsweep.h"
#include "../include/hala_memory.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int s_is_supported_parallel(HalaParallelStrategy parallel) {
    return parallel == HALA_PARALLEL_SERIAL ||
           parallel == HALA_PARALLEL_THREAD ||
           parallel == HALA_PARALLEL_SIMD;
}

static int s_is_finite_f64(double value) {
    uint64_t bits = 0;
    memcpy(&bits, &value, sizeof(bits));
    return ((bits >> 52) & UINT64_C(0x7FF)) != UINT64_C(0x7FF);
}

static int s_mul_size_checked(size_t a, size_t b, size_t* out) {
    if (out == NULL) {
        return 0;
    }
    if (a != 0 && b > SIZE_MAX / a) {
        return 0;
    }
    *out = a * b;
    return 1;
}

static hala_status_t s_validate_axis(const HalaParamAxis* axis) {
    if (axis == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (axis->n_steps <= 0) {
        return HALA_ERR_INVALID_ARG;
    }
    switch (axis->spacing) {
        case HALA_GRID_UNIFORM:
            return HALA_OK;
        case HALA_GRID_LOG:
            if (axis->lo <= 0.0 || axis->hi <= 0.0) {
                return HALA_ERR_INVALID_ARG;
            }
            return HALA_OK;
        case HALA_GRID_CUSTOM:
            return axis->custom_points != NULL ? HALA_OK : HALA_ERR_NULL_PTR;
        default:
            return HALA_ERR_INVALID_ARG;
    }
}

static hala_status_t s_validate_plan(const HalaSweepPlan* plan) {
    int axis_index;

    if (plan == NULL || plan->axes == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (plan->n_axes <= 0 || !s_is_supported_parallel(plan->parallel) ||
        plan->n_threads < 0 || plan->timeout_ms < 0.0) {
        return HALA_ERR_INVALID_ARG;
    }
    for (axis_index = 0; axis_index < plan->n_axes; ++axis_index) {
        hala_status_t status = s_validate_axis(&plan->axes[axis_index]);
        if (status != HALA_OK) {
            return status;
        }
    }
    return HALA_OK;
}

static double* s_axis_points_new(const HalaParamAxis* axis) {
    double* values = NULL;
    int step = 0;

    if (axis == NULL) {
        return NULL;
    }

    values = (double*)hala_alloc((size_t)axis->n_steps * sizeof(double));
    if (values == NULL) {
        return NULL;
    }

    switch (axis->spacing) {
        case HALA_GRID_UNIFORM:
            if (axis->n_steps == 1) {
                values[0] = 0.5 * (axis->lo + axis->hi);
                return values;
            }
            for (step = 0; step < axis->n_steps; ++step) {
                double t = (double)step / (double)(axis->n_steps - 1);
                values[step] = axis->lo + (axis->hi - axis->lo) * t;
            }
            return values;
        case HALA_GRID_LOG: {
            double log_lo = log(axis->lo);
            double log_hi = log(axis->hi);
            if (axis->n_steps == 1) {
                values[0] = exp(0.5 * (log_lo + log_hi));
                return values;
            }
            for (step = 0; step < axis->n_steps; ++step) {
                double t = (double)step / (double)(axis->n_steps - 1);
                values[step] = exp(log_lo + (log_hi - log_lo) * t);
            }
            return values;
        }
        case HALA_GRID_CUSTOM:
            memcpy(values, axis->custom_points, (size_t)axis->n_steps * sizeof(double));
            return values;
        default:
            hala_free(values);
            return NULL;
    }
}

static void s_free_axis_points(double** axis_points, int n_axes) {
    int axis_index;

    if (axis_points == NULL) {
        return;
    }
    for (axis_index = 0; axis_index < n_axes; ++axis_index) {
        hala_free(axis_points[axis_index]);
    }
    hala_free(axis_points);
}

static double s_now_ms(void) {
    return ((double)clock() * 1000.0) / (double)CLOCKS_PER_SEC;
}

static hala_status_t s_prepare_result(HalaSweepResult* out, size_t n_points) {
    if (out == NULL || out->values == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (out->n_points != n_points) {
        return HALA_ERR_SHAPE;
    }

    memset(out->values, 0, n_points * sizeof(double));
    if (out->errors != NULL) {
        memset(out->errors, 0, n_points * sizeof(double));
    }
    if (out->converged != NULL) {
        memset(out->converged, 0, n_points * sizeof(int));
    }

    if (out->grid != NULL) {
        hala_grid_free((HalaParameterGrid*)out->grid);
        out->grid = NULL;
    }

    out->elapsed_ms = 0.0;
    out->n_failed = 0;
    return HALA_OK;
}

HalaParameterGrid* hala_grid_new(const HalaSweepPlan* plan) {
    HalaParameterGrid* grid = NULL;
    double** axis_points = NULL;
    size_t n_points = 1;
    size_t coord_count = 0;
    int axis_index;

    if (s_validate_plan(plan) != HALA_OK) {
        return NULL;
    }

    grid = (HalaParameterGrid*)hala_calloc(1, sizeof(*grid));
    if (grid == NULL) {
        return NULL;
    }

    grid->n_axes = plan->n_axes;
    grid->shape = (int*)hala_alloc((size_t)plan->n_axes * sizeof(int));
    if (grid->shape == NULL) {
        hala_grid_free(grid);
        return NULL;
    }

    axis_points = (double**)hala_calloc((size_t)plan->n_axes, sizeof(*axis_points));
    if (axis_points == NULL) {
        hala_grid_free(grid);
        return NULL;
    }

    for (axis_index = 0; axis_index < plan->n_axes; ++axis_index) {
        const HalaParamAxis* axis = &plan->axes[axis_index];
        grid->shape[axis_index] = axis->n_steps;
        if (!s_mul_size_checked(n_points, (size_t)axis->n_steps, &n_points)) {
            s_free_axis_points(axis_points, plan->n_axes);
            hala_grid_free(grid);
            return NULL;
        }
        axis_points[axis_index] = s_axis_points_new(axis);
        if (axis_points[axis_index] == NULL) {
            s_free_axis_points(axis_points, plan->n_axes);
            hala_grid_free(grid);
            return NULL;
        }
    }

    if (!s_mul_size_checked(n_points, (size_t)plan->n_axes, &coord_count)) {
        s_free_axis_points(axis_points, plan->n_axes);
        hala_grid_free(grid);
        return NULL;
    }

    grid->coords = (double*)hala_alloc(coord_count * sizeof(double));
    if (grid->coords == NULL) {
        s_free_axis_points(axis_points, plan->n_axes);
        hala_grid_free(grid);
        return NULL;
    }

    grid->n_points = n_points;

    for (size_t point_index = 0; point_index < n_points; ++point_index) {
        size_t remainder = point_index;
        for (axis_index = plan->n_axes - 1; axis_index >= 0; --axis_index) {
            size_t step_index = remainder % (size_t)grid->shape[axis_index];
            remainder /= (size_t)grid->shape[axis_index];
            grid->coords[point_index * (size_t)grid->n_axes + (size_t)axis_index] =
                axis_points[axis_index][step_index];
        }
    }

    s_free_axis_points(axis_points, plan->n_axes);
    return grid;
}

void hala_grid_free(HalaParameterGrid* grid) {
    if (grid == NULL) {
        return;
    }
    hala_free(grid->coords);
    hala_free(grid->shape);
    hala_free(grid);
}

HalaSweepResult* hala_sweep_result_new(size_t n_points) {
    HalaSweepResult* result = NULL;

    if (n_points == 0) {
        return NULL;
    }

    result = (HalaSweepResult*)hala_calloc(1, sizeof(*result));
    if (result == NULL) {
        return NULL;
    }

    result->values = (double*)hala_calloc(n_points, sizeof(double));
    result->errors = (double*)hala_calloc(n_points, sizeof(double));
    result->converged = (int*)hala_calloc(n_points, sizeof(int));
    result->n_points = n_points;

    if (result->values == NULL || result->errors == NULL || result->converged == NULL) {
        hala_sweep_result_free(result);
        return NULL;
    }

    return result;
}

void hala_sweep_result_free(HalaSweepResult* result) {
    if (result == NULL) {
        return;
    }
    if (result->grid != NULL) {
        hala_grid_free((HalaParameterGrid*)result->grid);
    }
    hala_free(result->values);
    hala_free(result->errors);
    hala_free(result->converged);
    hala_free(result);
}

int hala_sweep_1d(HalaSweepFn f, void* ctx, const HalaParamAxis* axis,
                  HalaParallelStrategy parallel, HalaSweepResult* out) {
    HalaSweepPlan plan;

    if (axis == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    plan.axes = axis;
    plan.n_axes = 1;
    plan.parallel = parallel;
    plan.n_threads = 0;
    plan.timeout_ms = 0.0;
    plan.store_all = 1;
    return hala_sweep_nd(f, ctx, &plan, out);
}

int hala_sweep_2d(HalaSweepFn f, void* ctx, const HalaParamAxis* axis0,
                  const HalaParamAxis* axis1, HalaParallelStrategy parallel,
                  HalaSweepResult* out) {
    HalaParamAxis axes[2];
    HalaSweepPlan plan;

    if (axis0 == NULL || axis1 == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    axes[0] = *axis0;
    axes[1] = *axis1;
    plan.axes = axes;
    plan.n_axes = 2;
    plan.parallel = parallel;
    plan.n_threads = 0;
    plan.timeout_ms = 0.0;
    plan.store_all = 1;
    return hala_sweep_nd(f, ctx, &plan, out);
}

int hala_sweep_nd(HalaSweepFn f, void* ctx, const HalaSweepPlan* plan,
                  HalaSweepResult* out) {
    HalaParameterGrid* grid = NULL;
    hala_status_t status;
    double start_ms;

    if (f == NULL || plan == NULL || out == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = s_validate_plan(plan);
    if (status != HALA_OK) {
        return status;
    }

    grid = hala_grid_new(plan);
    if (grid == NULL) {
        return HALA_ERR_OUT_OF_MEMORY;
    }

    status = s_prepare_result(out, grid->n_points);
    if (status != HALA_OK) {
        hala_grid_free(grid);
        return status;
    }

    out->grid = grid;
    start_ms = s_now_ms();

    /* Phase 1 keeps a serial execution core while preserving parallel intent. */
    for (size_t point_index = 0; point_index < grid->n_points; ++point_index) {
        const double* params = &grid->coords[point_index * (size_t)grid->n_axes];
        double value = f(params, grid->n_axes, ctx);
        int is_finite = s_is_finite_f64(value);

        out->values[point_index] = value;
        if (out->errors != NULL) {
            out->errors[point_index] = is_finite ? 0.0 : NAN;
        }
        if (out->converged != NULL) {
            out->converged[point_index] = is_finite ? 1 : 0;
        }
        if (!is_finite) {
            out->n_failed += 1;
        }
    }

    out->elapsed_ms = s_now_ms() - start_ms;
    return HALA_OK;
}

double hala_sweep_convergence_rate(const HalaSweepResult* result) {
    size_t converged_count = 0;

    if (result == NULL || result->n_points == 0) {
        return 0.0;
    }

    if (result->converged != NULL) {
        for (size_t point_index = 0; point_index < result->n_points; ++point_index) {
            if (result->converged[point_index] != 0) {
                converged_count += 1;
            }
        }
        return (double)converged_count / (double)result->n_points;
    }

    if (result->values != NULL) {
        for (size_t point_index = 0; point_index < result->n_points; ++point_index) {
            if (s_is_finite_f64(result->values[point_index])) {
                converged_count += 1;
            }
        }
        return (double)converged_count / (double)result->n_points;
    }

    if (result->n_failed <= 0) {
        return 1.0;
    }
    if ((size_t)result->n_failed >= result->n_points) {
        return 0.0;
    }
    return (double)(result->n_points - (size_t)result->n_failed) /
           (double)result->n_points;
}
