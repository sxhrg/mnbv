/**
 * ode_system.c - ODE system definition and initial condition specification
 */
#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "../include/hala_platform.h"
#include "../include/hala_ode_system.h"
#include "../include/hala_memory.h"

#include <math.h>
#include <float.h>
#include <stdlib.h>
#include <string.h>

static int hala_is_finite(double x)
{
#if defined(HALA_MSVC)
    return _finite(x);
#else
    return isfinite(x);
#endif
}

static void hala_ode_system_sparsity_free(hala_ode_sparsity_t* sp)
{
    if (!sp) return;
    hala_free(sp->row_idx);
    hala_free(sp->col_idx);
    hala_free(sp);
}

static hala_ode_sparsity_t* hala_ode_system_sparsity_clone(const hala_ode_sparsity_t* src)
{
    hala_ode_sparsity_t* dst;
    size_t idx_bytes;

    if (!src) return NULL;

    dst = (hala_ode_sparsity_t*)hala_calloc(1, sizeof(*dst));
    if (!dst) return NULL;

    dst->nnz = src->nnz;
    idx_bytes = (size_t)src->nnz * sizeof(int64_t);

    dst->row_idx = (int64_t*)hala_alloc(idx_bytes);
    dst->col_idx = (int64_t*)hala_alloc(idx_bytes);
    if (!dst->row_idx || !dst->col_idx) {
        hala_ode_system_sparsity_free(dst);
        return NULL;
    }

    memcpy(dst->row_idx, src->row_idx, idx_bytes);
    memcpy(dst->col_idx, src->col_idx, idx_bytes);
    return dst;
}

static const char HALA_ODE_FOUNDATION_VERSION_TAG[] = "hala.ode.foundation.v1";
static const char HALA_ODE_DEFAULT_SYSTEM_NAME[] = "unnamed_system";
static const char HALA_ODE_CONSISTENT_INIT_VERSION_TAG[] =
    "hala.ode.consistent-initialization-record.v1";
static const char HALA_ODE_INDEX_DETERMINATION_VERSION_TAG[] =
    "hala.ode.index-determination-card.v1";
static const char HALA_ODE_STIFFNESS_CARD_VERSION_TAG[] = "hala.ode.stiffness-card.v1";
static const char HALA_ODE_IMPLICIT_STEP_OBJECT_VERSION_TAG[] =
    "hala.ode.implicit-step-object.v1";

static const hala_ode_stepper_asset_t HALA_ODE_STEPPER_ASSETS[] = {
    { HALA_SOLVER_RK4,        "rk4",        4, 0, false, false, false, false, false, false },
    { HALA_SOLVER_DOPRI5,     "dopri5",     5, 4, true,  false, true,  true,  false, false },
    { HALA_SOLVER_DOPRI853,   "dopri853",   8, 5, true,  false, true,  true,  false, false },
    { HALA_SOLVER_VERNER65,   "verner65",   6, 5, true,  false, true,  true,  false, false },
    { HALA_SOLVER_BDF,        "bdf",        5, 0, true,  true,  true,  false, true,  true  },
    { HALA_SOLVER_RADAU,      "radau",      5, 3, true,  true,  true,  true,  true,  true  },
    { HALA_SOLVER_SDIRK,      "sdirk",      2, 1, true,  true,  true,  true,  true,  true  },
    { HALA_SOLVER_ROSENBROCK, "rosenbrock", 2, 3, true,  true,  true,  true,  true,  false },
    { HALA_SOLVER_ADAMS,      "adams",      12, 11, true, false, true, true,  false, false },
    { HALA_SOLVER_AUTO,       "auto",       0, 0, true,  false, true,  true,  false, false }
};

static void hala_ode_copy_text(char* dst, size_t dst_size, const char* src)
{
    size_t len;

    if (!dst || dst_size == 0) return;

    if (!src) {
        dst[0] = '\0';
        return;
    }

    len = strlen(src);
    if (len >= dst_size) len = dst_size - 1;
    memcpy(dst, src, len);
    dst[len] = '\0';
}

static int hala_ode_system_type_valid(hala_ode_system_type_t type)
{
    return type >= HALA_ODE_EXPLICIT && type <= HALA_ODE_HYBRID;
}

static int hala_ode_solver_type_valid(hala_ode_solver_type_t solver)
{
    return solver >= HALA_SOLVER_RK4 && solver <= HALA_SOLVER_AUTO;
}

static int hala_ode_step_bound_valid(double value, int require_positive)
{
    if (isnan(value)) return 0;
    if (require_positive) return value > 0.0;
    return value >= 0.0;
}

static int hala_ode_system_requires_implicit_solver(hala_ode_system_type_t type)
{
    return type == HALA_ODE_IMPLICIT ||
           type == HALA_ODE_DAE_INDEX1 ||
           type == HALA_ODE_DAE_INDEX2 ||
           type == HALA_ODE_DAE_INDEX3;
}

static hala_ode_solver_type_t hala_ode_system_auto_solver(
    const hala_ode_system_t* sys,
    const hala_ode_config_t* cfg)
{
    (void)cfg;

    if (!sys) return HALA_SOLVER_DOPRI5;

    /*
     * The current native runtime only guarantees implicit-form, mass-matrix
     * and DAE semantics through implicit steppers.
     */
    if (hala_ode_system_requires_implicit_solver(sys->type) || sys->mass) {
        return HALA_SOLVER_SDIRK;
    }

    if (sys->jacobian && sys->n_vars > 50) {
        return HALA_SOLVER_BDF;
    }

    return HALA_SOLVER_DOPRI5;
}

static int hala_ode_system_requires_dae_support(hala_ode_system_type_t type)
{
    return type == HALA_ODE_DAE_INDEX1 ||
           type == HALA_ODE_DAE_INDEX2 ||
           type == HALA_ODE_DAE_INDEX3;
}

static int32_t hala_ode_declared_index_from_type(hala_ode_system_type_t type)
{
    switch (type) {
    case HALA_ODE_DAE_INDEX1:
        return 1;
    case HALA_ODE_DAE_INDEX2:
        return 2;
    case HALA_ODE_DAE_INDEX3:
        return 3;
    default:
        return 0;
    }
}

static int hala_ode_system_requires_runtime_implicit_dispatch(
    const hala_ode_system_t* sys)
{
    if (!sys) return 0;

    return hala_ode_system_requires_implicit_solver(sys->type) ||
           sys->mass != NULL;
}

static int hala_ode_system_requires_runtime_mass_preserving_dispatch(
    const hala_ode_system_t* sys)
{
    if (!sys) return 0;

    return hala_ode_system_requires_dae_support(sys->type) ||
           sys->mass != NULL;
}

static hala_ode_solver_type_t hala_ode_runtime_resolve_solver(
    const hala_ode_system_t* sys,
    const hala_ode_config_t* cfg)
{
    hala_ode_solver_type_t solver;
    const int requires_implicit_dispatch =
        hala_ode_system_requires_runtime_implicit_dispatch(sys);
    const int requires_mass_preserving_dispatch =
        hala_ode_system_requires_runtime_mass_preserving_dispatch(sys);

    if (!sys || !cfg) return HALA_SOLVER_AUTO;

    solver = (cfg->solver == HALA_SOLVER_AUTO)
        ? hala_ode_system_auto_solver(sys, cfg)
        : cfg->solver;

    switch (solver) {
    case HALA_SOLVER_RK4:
    case HALA_SOLVER_DOPRI5:
    case HALA_SOLVER_ADAMS:
    case HALA_SOLVER_DOPRI853:
    case HALA_SOLVER_VERNER65:
        if (requires_implicit_dispatch) {
            return HALA_SOLVER_SDIRK;
        }
        return solver;
    case HALA_SOLVER_BDF:
    case HALA_SOLVER_RADAU:
    case HALA_SOLVER_ROSENBROCK:
        if (requires_mass_preserving_dispatch) {
            return HALA_SOLVER_SDIRK;
        }
        return solver;
    default:
        return solver;
    }
}

static hala_status_t hala_ode_runtime_resolve_stepper_asset(
    const hala_ode_solution_t*           sol,
    hala_ode_solver_type_t*              solver_out,
    const hala_ode_stepper_asset_t**     asset_out)
{
    hala_ode_solver_type_t solver;
    const hala_ode_stepper_asset_t* asset;

    if (!sol || !sol->system || !sol->config || !solver_out || !asset_out) {
        return HALA_ERR_NULL_PTR;
    }

    solver = sol->resolved_solver;
    if (!hala_ode_solver_type_valid(solver) || solver == HALA_SOLVER_AUTO) {
        solver = hala_ode_runtime_resolve_solver(sol->system, sol->config);
    }
    if (!hala_ode_solver_type_valid(solver)) {
        return HALA_ERR_INVALID_ARG;
    }

    asset = hala_ode_stepper_asset_for_solver(solver);
    if (!asset) return HALA_ERR_INVALID_ARG;

    *solver_out = solver;
    *asset_out = asset;
    return HALA_OK;
}

HALA_EXPORT void hala_ode_constraint_residual_report_reset(
    hala_ode_constraint_residual_report_t* report)
{
    if (!report) return;

    if (report->residual_vector) {
        hala_array_decref(report->residual_vector);
    }

    memset(report, 0, sizeof(*report));
    report->max_residual_index = -1;
    report->first_algebraic_violation_index = -1;
}


HALA_EXPORT hala_ode_system_t* hala_ode_system_create(
    int64_t n_vars, hala_ode_rhs_fn rhs, void* user_ctx)
{
    hala_ode_system_t* sys;

    if (n_vars <= 0 || !rhs) return NULL;

    sys = (hala_ode_system_t*)hala_calloc(1, sizeof(*sys));
    if (!sys) return NULL;

    sys->n_vars = n_vars;
    sys->rhs = rhs;
    sys->user_ctx = user_ctx;
    return sys;
}

HALA_EXPORT void hala_ode_system_destroy(hala_ode_system_t* sys)
{
    if (!sys) return;

    hala_ode_system_clear_bound_event_hooks(sys);
    hala_free(sys->params);
    hala_free(sys->events);
    hala_ode_system_sparsity_free(sys->sparsity_pattern);

    memset(sys, 0, sizeof(*sys));
    hala_free(sys);
}

HALA_EXPORT hala_status_t hala_ode_system_set_jacobian(
    hala_ode_system_t* sys, hala_ode_jac_fn jac_func)
{
    if (!sys) return HALA_ERR_NULL_PTR;
    if (!jac_func) return HALA_ERR_INVALID_ARG;

    sys->jacobian = jac_func;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_ode_system_set_mass(
    hala_ode_system_t* sys, hala_ode_mass_fn mass_func)
{
    if (!sys) return HALA_ERR_NULL_PTR;
    if (!mass_func) return HALA_ERR_INVALID_ARG;

    sys->mass = mass_func;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_ode_system_set_diffusion(
    hala_ode_system_t* sys, hala_ode_diffusion_fn diffusion_func)
{
    if (!sys) return HALA_ERR_NULL_PTR;
    if (!diffusion_func) return HALA_ERR_INVALID_ARG;

    sys->diffusion = diffusion_func;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_ode_system_set_events(
    hala_ode_system_t* sys, const hala_ode_event_fn* events, int32_t n_events)
{
    size_t bytes;

    if (!sys) return HALA_ERR_NULL_PTR;
    if (n_events < 0) return HALA_ERR_INVALID_ARG;
    if (!events && n_events > 0) return HALA_ERR_INVALID_ARG;

    hala_ode_system_clear_bound_event_hooks(sys);
    hala_free(sys->events);
    sys->events = NULL;
    sys->n_events = 0;

    if (n_events == 0) return HALA_OK;

    for (int32_t i = 0; i < n_events; i++) {
        if (!events[i]) return HALA_ERR_INVALID_ARG;
    }

    bytes = (size_t)n_events * sizeof(hala_ode_event_fn);
    sys->events = (hala_ode_event_fn*)hala_alloc(bytes);
    if (!sys->events) return HALA_ERR_ALLOC;

    memcpy(sys->events, events, bytes);
    sys->n_events = n_events;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_ode_system_set_params(
    hala_ode_system_t* sys, const double* params, int32_t n_params)
{
    size_t bytes;

    if (!sys) return HALA_ERR_NULL_PTR;
    if (n_params < 0) return HALA_ERR_INVALID_ARG;
    if (!params && n_params > 0) return HALA_ERR_INVALID_ARG;

    hala_free(sys->params);
    sys->params = NULL;
    sys->n_params = 0;

    if (n_params == 0) return HALA_OK;

    for (int32_t i = 0; i < n_params; i++) {
        if (!hala_is_finite(params[i])) return HALA_ERR_INVALID_ARG;
    }

    bytes = (size_t)n_params * sizeof(double);
    sys->params = (double*)hala_alloc(bytes);
    if (!sys->params) return HALA_ERR_ALLOC;

    memcpy(sys->params, params, bytes);
    sys->n_params = n_params;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_ode_system_set_sparsity(
    hala_ode_system_t* sys, const hala_ode_sparsity_t* sparsity)
{
    if (!sys) return HALA_ERR_NULL_PTR;
    if (!sparsity) return HALA_ERR_INVALID_ARG;
    if (sparsity->nnz < 0) return HALA_ERR_INVALID_ARG;
    if (!sparsity->row_idx || !sparsity->col_idx) return HALA_ERR_NULL_PTR;

    for (int64_t k = 0; k < sparsity->nnz; k++) {
        if (sparsity->row_idx[k] < 0 || sparsity->row_idx[k] >= sys->n_vars) {
            return HALA_ERR_INDEX;
        }
        if (sparsity->col_idx[k] < 0 || sparsity->col_idx[k] >= sys->n_vars) {
            return HALA_ERR_INDEX;
        }
    }

    hala_ode_system_sparsity_free(sys->sparsity_pattern);
    sys->sparsity_pattern = hala_ode_system_sparsity_clone(sparsity);
    if (!sys->sparsity_pattern) return HALA_ERR_ALLOC;

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_ode_constraint_residual_report_build(
    hala_ode_constraint_residual_report_t* report,
    const hala_ode_ic_t*                   ic,
    const hala_ode_system_t*               sys,
    double                                 tolerance)
{
    double* rhs_val = NULL;
    double* mass_mat = NULL;
    double* residual = NULL;
    int64_t n;
    hala_status_t status = HALA_OK;

    if (!report) return HALA_ERR_NULL_PTR;
    if (!ic || !sys) return HALA_ERR_NULL_PTR;

    hala_ode_constraint_residual_report_reset(report);

    if (ic->n_vars != sys->n_vars) return HALA_ERR_SHAPE;
    if (ic->n_vars <= 0) return HALA_ERR_INVALID_ARG;
    if (!ic->y0 || !ic->yp0 || !ic->algebraic_mask || !sys->rhs) return HALA_ERR_NULL_PTR;
    if (!hala_is_finite(ic->t0)) return HALA_ERR_INVALID_ARG;

    n = ic->n_vars;
    if (!hala_is_finite(tolerance) || tolerance <= 0.0) {
        tolerance = 1.0e-6;
    }

    rhs_val = (double*)hala_calloc((size_t)n, sizeof(double));
    residual = (double*)hala_calloc((size_t)n, sizeof(double));
    if (!rhs_val || !residual) {
        status = HALA_ERR_ALLOC;
        goto cleanup;
    }

    if (sys->mass) {
        mass_mat = (double*)hala_calloc((size_t)(n * n), sizeof(double));
        if (!mass_mat) {
            status = HALA_ERR_ALLOC;
            goto cleanup;
        }
    }

    for (int64_t i = 0; i < n; i++) {
        if (!hala_is_finite(ic->y0[i]) || !hala_is_finite(ic->yp0[i])) {
            status = HALA_ERR_INVALID_ARG;
            goto cleanup;
        }
        if (ic->algebraic_mask[i]) {
            report->n_algebraic_vars++;
        }
    }

    sys->rhs(ic->t0, ic->y0, rhs_val, n, sys->user_ctx);
    report->n_vars = n;
    report->tolerance = tolerance;
    report->has_mass_matrix = sys->mass != NULL;
    report->max_residual_index = -1;
    report->first_algebraic_violation_index = -1;
    report->is_consistent = true;

    if (sys->mass) {
        sys->mass(ic->t0, mass_mat, n, sys->user_ctx);
    }

    for (int64_t i = 0; i < n; i++) {
        double modeled = 0.0;
        double abs_residual;

        if (sys->mass) {
            for (int64_t j = 0; j < n; j++) {
                modeled += mass_mat[i * n + j] * ic->yp0[j];
            }
        } else {
            modeled = ic->yp0[i];
        }

        residual[i] = rhs_val[i] - modeled;
        abs_residual = fabs(residual[i]);
        report->rms_residual += residual[i] * residual[i];

        if (abs_residual > report->max_abs_residual || report->max_residual_index < 0) {
            report->max_abs_residual = abs_residual;
            report->max_residual_index = i;
        }

        if (ic->algebraic_mask[i]) {
            if (abs_residual > report->algebraic_max_abs_residual) {
                report->algebraic_max_abs_residual = abs_residual;
            }
            if (abs_residual > tolerance && report->first_algebraic_violation_index < 0) {
                report->first_algebraic_violation_index = i;
                report->is_consistent = false;
            }
        }
    }

    report->rms_residual = sqrt(report->rms_residual / (double)n);
    {
        int64_t shape[1] = { n };
        report->residual_vector = hala_array_from_data(residual, 1, shape, HALA_F64);
    }
    if (!report->residual_vector) {
        status = HALA_ERR_ALLOC;
        goto cleanup;
    }

cleanup:
    hala_free(rhs_val);
    hala_free(mass_mat);
    hala_free(residual);
    if (status != HALA_OK) {
        hala_ode_constraint_residual_report_reset(report);
    }
    return status;
}

HALA_EXPORT void hala_ode_consistent_initialization_record_reset(
    hala_ode_consistent_initialization_record_t* record)
{
    if (!record) return;

    if (record->y0_snapshot) hala_array_decref(record->y0_snapshot);
    if (record->yp0_snapshot) hala_array_decref(record->yp0_snapshot);
    if (record->algebraic_mask_snapshot) hala_array_decref(record->algebraic_mask_snapshot);
    if (record->residual_vector) hala_array_decref(record->residual_vector);

    memset(record, 0, sizeof(*record));
    record->first_algebraic_violation_index = -1;
}

HALA_EXPORT hala_status_t hala_ode_consistent_initialization_record_build(
    hala_ode_consistent_initialization_record_t* record,
    const hala_ode_ic_t*                         ic,
    const hala_ode_system_t*                     sys,
    double                                       tolerance)
{
    hala_ode_constraint_residual_report_t residual_report;
    uint8_t* mask_buffer = NULL;
    int64_t shape[1];
    hala_status_t status;

    if (!record) return HALA_ERR_NULL_PTR;
    hala_ode_consistent_initialization_record_reset(record);

    if (!ic || !sys) return HALA_ERR_NULL_PTR;
    if (ic->n_vars != sys->n_vars) return HALA_ERR_SHAPE;
    if (ic->n_vars <= 0) return HALA_ERR_INVALID_ARG;
    if (!ic->y0 || !ic->yp0 || !ic->algebraic_mask) return HALA_ERR_NULL_PTR;

    memset(&residual_report, 0, sizeof(residual_report));
    status = hala_ode_constraint_residual_report_build(
        &residual_report,
        ic,
        sys,
        tolerance);
    if (status != HALA_OK) return status;

    shape[0] = ic->n_vars;
    mask_buffer = (uint8_t*)hala_calloc((size_t)ic->n_vars, sizeof(uint8_t));
    if (!mask_buffer) {
        hala_ode_constraint_residual_report_reset(&residual_report);
        return HALA_ERR_ALLOC;
    }

    for (int64_t i = 0; i < ic->n_vars; i++) {
        mask_buffer[i] = ic->algebraic_mask[i] ? 1u : 0u;
    }

    record->y0_snapshot = hala_array_from_data(ic->y0, 1, shape, HALA_F64);
    record->yp0_snapshot = hala_array_from_data(ic->yp0, 1, shape, HALA_F64);
    record->algebraic_mask_snapshot = hala_array_from_data(mask_buffer, 1, shape, HALA_U8);
    record->residual_vector = residual_report.residual_vector
        ? hala_array_from_data(residual_report.residual_vector->data, 1, shape, HALA_F64)
        : NULL;
    hala_free(mask_buffer);

    if (!record->y0_snapshot || !record->yp0_snapshot ||
        !record->algebraic_mask_snapshot || !record->residual_vector) {
        hala_ode_constraint_residual_report_reset(&residual_report);
        hala_ode_consistent_initialization_record_reset(record);
        return HALA_ERR_ALLOC;
    }

    record->t0 = ic->t0;
    record->n_vars = residual_report.n_vars;
    record->n_algebraic_vars = residual_report.n_algebraic_vars;
    record->first_algebraic_violation_index =
        residual_report.first_algebraic_violation_index;
    record->tolerance = residual_report.tolerance;
    record->max_abs_residual = residual_report.max_abs_residual;
    record->algebraic_max_abs_residual =
        residual_report.algebraic_max_abs_residual;
    record->rms_residual = residual_report.rms_residual;
    record->has_mass_matrix = residual_report.has_mass_matrix;
    record->has_user_jacobian = sys->jacobian != NULL;
    record->is_consistent = residual_report.is_consistent;
    hala_ode_copy_text(
        record->source_tag,
        sizeof(record->source_tag),
        ic->source_tag[0] ? ic->source_tag : "direct_input");
    hala_ode_copy_text(
        record->system_name,
        sizeof(record->system_name),
        sys->name[0] ? sys->name : HALA_ODE_DEFAULT_SYSTEM_NAME);
    hala_ode_copy_text(
        record->version_tag,
        sizeof(record->version_tag),
        HALA_ODE_CONSISTENT_INIT_VERSION_TAG);

    hala_ode_constraint_residual_report_reset(&residual_report);
    return HALA_OK;
}

HALA_EXPORT void hala_ode_index_determination_card_reset(
    hala_ode_index_determination_card_t* card)
{
    if (!card) return;
    memset(card, 0, sizeof(*card));
}

HALA_EXPORT hala_status_t hala_ode_index_determination_card_build(
    hala_ode_index_determination_card_t* card,
    const hala_ode_ic_t*                 ic,
    const hala_ode_system_t*             sys)
{
    int64_t n_algebraic_vars = 0;
    int32_t declared_index;
    int32_t estimated_index;
    const char* classification_basis;

    if (!card) return HALA_ERR_NULL_PTR;
    hala_ode_index_determination_card_reset(card);

    if (!ic || !sys) return HALA_ERR_NULL_PTR;
    if (ic->n_vars != sys->n_vars) return HALA_ERR_SHAPE;
    if (ic->n_vars <= 0) return HALA_ERR_INVALID_ARG;
    if (!ic->algebraic_mask) return HALA_ERR_NULL_PTR;

    for (int64_t i = 0; i < ic->n_vars; i++) {
        if (ic->algebraic_mask[i]) {
            n_algebraic_vars++;
        }
    }

    declared_index = hala_ode_declared_index_from_type(sys->type);
    if (declared_index > 0) {
        estimated_index = declared_index;
        classification_basis = "system_type_enum";
    } else if (sys->mass != NULL || n_algebraic_vars > 0) {
        estimated_index = 1;
        classification_basis = "mass_or_mask";
    } else {
        estimated_index = 0;
        classification_basis = "ode_default";
    }

    card->system_type = sys->type;
    card->declared_index = declared_index;
    card->estimated_index = estimated_index;
    card->n_vars = sys->n_vars;
    card->n_algebraic_vars = n_algebraic_vars;
    card->has_mass_matrix = sys->mass != NULL;
    card->has_user_jacobian = sys->jacobian != NULL;
    card->has_algebraic_variables = n_algebraic_vars > 0;
    card->requires_consistent_initialization =
        card->has_mass_matrix ||
        card->has_algebraic_variables ||
        declared_index > 0;
    card->uses_descriptor_form = sys->mass != NULL;
    hala_ode_copy_text(
        card->classification_basis,
        sizeof(card->classification_basis),
        classification_basis);
    hala_ode_copy_text(
        card->system_name,
        sizeof(card->system_name),
        sys->name[0] ? sys->name : HALA_ODE_DEFAULT_SYSTEM_NAME);
    hala_ode_copy_text(
        card->version_tag,
        sizeof(card->version_tag),
        HALA_ODE_INDEX_DETERMINATION_VERSION_TAG);

    return HALA_OK;
}

HALA_EXPORT int32_t hala_ode_stepper_asset_count(void)
{
    return (int32_t)(sizeof(HALA_ODE_STEPPER_ASSETS) / sizeof(HALA_ODE_STEPPER_ASSETS[0]));
}

HALA_EXPORT const hala_ode_stepper_asset_t* hala_ode_stepper_asset_at(int32_t index)
{
    if (index < 0 || index >= hala_ode_stepper_asset_count()) return NULL;
    return &HALA_ODE_STEPPER_ASSETS[index];
}

HALA_EXPORT const hala_ode_stepper_asset_t* hala_ode_stepper_asset_for_solver(
    hala_ode_solver_type_t solver)
{
    int32_t n_assets = hala_ode_stepper_asset_count();

    for (int32_t i = 0; i < n_assets; i++) {
        if (HALA_ODE_STEPPER_ASSETS[i].solver == solver) {
            return &HALA_ODE_STEPPER_ASSETS[i];
        }
    }

    return NULL;
}

HALA_EXPORT hala_status_t hala_ode_system_object_init(
    hala_ode_system_object_t* obj,
    const hala_ode_system_t*  sys,
    const hala_ode_config_t*  cfg)
{
    const hala_ode_stepper_asset_t* asset;
    hala_ode_solver_type_t solver;

    if (!obj || !sys || !cfg) return HALA_ERR_NULL_PTR;
    if (!sys->rhs) return HALA_ERR_INVALID_ARG;
    if (sys->n_vars <= 0 || sys->n_vars > HALA_ODE_MAX_VARS) return HALA_ERR_INVALID_ARG;
    if (sys->n_events < 0 || sys->n_events > HALA_ODE_MAX_EVENTS) return HALA_ERR_INVALID_ARG;
    if (sys->n_params < 0) return HALA_ERR_INVALID_ARG;
    if (!hala_ode_system_type_valid(sys->type)) return HALA_ERR_INVALID_ARG;
    if (!hala_ode_solver_type_valid(cfg->solver)) return HALA_ERR_INVALID_ARG;

    solver = (cfg->solver == HALA_SOLVER_AUTO)
        ? hala_ode_system_auto_solver(sys, cfg)
        : cfg->solver;
    asset = hala_ode_stepper_asset_for_solver(solver);
    if (!asset) return HALA_ERR_INVALID_ARG;

    memset(obj, 0, sizeof(*obj));

    obj->schema_version = HALA_ODE_SYSTEM_OBJECT_SCHEMA_VERSION;
    obj->system_type = sys->type;
    obj->solver = solver;
    obj->n_vars = sys->n_vars;
    obj->n_events = sys->n_events;
    obj->n_params = sys->n_params;
    obj->stepper_order = asset->order;
    obj->stepper_embedded_order = asset->embedded_order;
    obj->max_steps = cfg->max_steps;
    obj->rtol = cfg->rtol;
    obj->atol = cfg->atol;
    obj->h0 = cfg->h0;
    obj->h_min = cfg->h_min;
    obj->h_max = cfg->h_max;
    obj->has_rhs = sys->rhs != NULL;
    obj->has_jacobian = sys->jacobian != NULL;
    obj->has_mass = sys->mass != NULL;
    obj->has_diffusion = sys->diffusion != NULL;
    obj->has_sparsity = sys->sparsity_pattern != NULL;
    obj->is_autonomous = sys->is_autonomous;
    obj->dense_output = cfg->dense_output;
    obj->stepper_adaptive = asset->adaptive;
    obj->stepper_implicit = asset->implicit;
    obj->stepper_supports_events = asset->supports_events;
    obj->stepper_supports_dense_output = asset->supports_dense_output;
    obj->stepper_supports_stiff = asset->supports_stiff;
    obj->stepper_supports_dae = asset->supports_dae;

    hala_ode_copy_text(
        obj->system_name,
        sizeof(obj->system_name),
        sys->name[0] ? sys->name : HALA_ODE_DEFAULT_SYSTEM_NAME);
    hala_ode_copy_text(obj->stepper_name, sizeof(obj->stepper_name), asset->name);
    hala_ode_copy_text(
        obj->version_tag,
        sizeof(obj->version_tag),
        HALA_ODE_FOUNDATION_VERSION_TAG);

    return hala_ode_system_object_validate(obj);
}

HALA_EXPORT hala_status_t hala_ode_system_object_validate(
    const hala_ode_system_object_t* obj)
{
    const hala_ode_stepper_asset_t* asset;

    if (!obj) return HALA_ERR_NULL_PTR;
    if (obj->schema_version != HALA_ODE_SYSTEM_OBJECT_SCHEMA_VERSION) return HALA_ERR_INVALID_ARG;
    if (!hala_ode_system_type_valid(obj->system_type)) return HALA_ERR_INVALID_ARG;
    if (!hala_ode_solver_type_valid(obj->solver)) return HALA_ERR_INVALID_ARG;
    if (obj->n_vars <= 0 || obj->n_vars > HALA_ODE_MAX_VARS) return HALA_ERR_INVALID_ARG;
    if (obj->n_events < 0 || obj->n_events > HALA_ODE_MAX_EVENTS) return HALA_ERR_INVALID_ARG;
    if (obj->n_params < 0) return HALA_ERR_INVALID_ARG;
    if (obj->max_steps <= 0) return HALA_ERR_INVALID_ARG;
    if (!hala_is_finite(obj->rtol) || obj->rtol <= 0.0) return HALA_ERR_INVALID_ARG;
    if (!hala_is_finite(obj->atol) || obj->atol <= 0.0) return HALA_ERR_INVALID_ARG;
    if (!hala_ode_step_bound_valid(obj->h0, 0)) return HALA_ERR_INVALID_ARG;
    if (!hala_ode_step_bound_valid(obj->h_min, 0)) return HALA_ERR_INVALID_ARG;
    if (!hala_ode_step_bound_valid(obj->h_max, 1)) return HALA_ERR_INVALID_ARG;
    if (hala_is_finite(obj->h_min) && hala_is_finite(obj->h_max) && obj->h_min > obj->h_max) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!obj->has_rhs) return HALA_ERR_INVALID_ARG;
    if (obj->system_name[0] == '\0') return HALA_ERR_INVALID_ARG;
    if (obj->stepper_name[0] == '\0') return HALA_ERR_INVALID_ARG;
    if (obj->version_tag[0] == '\0') return HALA_ERR_INVALID_ARG;

    asset = hala_ode_stepper_asset_for_solver(obj->solver);
    if (!asset) return HALA_ERR_INVALID_ARG;
    if (strcmp(obj->stepper_name, asset->name) != 0) return HALA_ERR_INVALID_ARG;
    if (obj->stepper_order != asset->order) return HALA_ERR_INVALID_ARG;
    if (obj->stepper_embedded_order != asset->embedded_order) return HALA_ERR_INVALID_ARG;
    if (obj->stepper_adaptive != asset->adaptive) return HALA_ERR_INVALID_ARG;
    if (obj->stepper_implicit != asset->implicit) return HALA_ERR_INVALID_ARG;
    if (obj->stepper_supports_events != asset->supports_events) return HALA_ERR_INVALID_ARG;
    if (obj->stepper_supports_dense_output != asset->supports_dense_output) {
        return HALA_ERR_INVALID_ARG;
    }
    if (obj->stepper_supports_stiff != asset->supports_stiff) return HALA_ERR_INVALID_ARG;
    if (obj->stepper_supports_dae != asset->supports_dae) return HALA_ERR_INVALID_ARG;

    if (obj->n_events > 0 && !obj->stepper_supports_events) return HALA_ERR_INVALID_ARG;
    if (obj->dense_output && !obj->stepper_supports_dense_output) return HALA_ERR_INVALID_ARG;
    if (hala_ode_system_requires_implicit_solver(obj->system_type) && !obj->stepper_implicit) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_ode_system_requires_dae_support(obj->system_type) && !obj->stepper_supports_dae) {
        return HALA_ERR_INVALID_ARG;
    }
    if (obj->has_mass && !obj->stepper_supports_dae) return HALA_ERR_INVALID_ARG;

    return HALA_OK;
}

HALA_EXPORT void hala_ode_nonlinear_solve_log_reset(
    hala_ode_nonlinear_solve_log_t* log)
{
    if (!log) return;
    memset(log, 0, sizeof(*log));
}

HALA_EXPORT hala_status_t hala_ode_nonlinear_solve_log_build(
    hala_ode_nonlinear_solve_log_t* log,
    const hala_ode_solution_t*      sol)
{
    hala_ode_solver_type_t solver;
    const hala_ode_stepper_asset_t* asset;
    hala_status_t status;
    int64_t step_attempts;

    if (!log) return HALA_ERR_NULL_PTR;
    hala_ode_nonlinear_solve_log_reset(log);

    if (!sol || !sol->system || !sol->config) return HALA_ERR_NULL_PTR;

    status = hala_ode_runtime_resolve_stepper_asset(sol, &solver, &asset);
    if (status != HALA_OK) return status;

    step_attempts = sol->stats.n_accepted + sol->stats.n_rejected;
    if (step_attempts < 0) return HALA_ERR_INVALID_ARG;

    log->solver = solver;
    log->n_newton_iter = sol->stats.n_newton_iter;
    log->n_jac_eval = sol->stats.n_jac_eval;
    log->n_lu_decomp = sol->stats.n_lu_decomp;
    log->n_accepted_steps = sol->stats.n_accepted;
    log->n_rejected_steps = sol->stats.n_rejected;
    log->max_newton_iter = sol->config->max_newton_iter;
    log->newton_tol = sol->config->newton_tol;
    log->implicit_solver = asset->implicit;
    log->has_user_jacobian = sol->system->jacobian != NULL;
    log->uses_fd_jacobian = log->implicit_solver && !log->has_user_jacobian;
    log->converged =
        sol->status == HALA_ODE_SUCCESS ||
        sol->status == HALA_ODE_EVENT_TERMINAL;

    if (step_attempts > 0) {
        log->avg_newton_iter_per_step =
            (double)log->n_newton_iter / (double)step_attempts;
        log->avg_jacobian_eval_per_step =
            (double)log->n_jac_eval / (double)step_attempts;
    }

    return HALA_OK;
}

HALA_EXPORT void hala_ode_jacobian_reuse_record_reset(
    hala_ode_jacobian_reuse_record_t* record)
{
    if (!record) return;
    memset(record, 0, sizeof(*record));
}

HALA_EXPORT hala_status_t hala_ode_jacobian_reuse_record_build(
    hala_ode_jacobian_reuse_record_t* record,
    const hala_ode_solution_t*        sol)
{
    hala_ode_solver_type_t solver;
    const hala_ode_stepper_asset_t* asset;
    hala_status_t status;
    int64_t step_attempts;

    if (!record) return HALA_ERR_NULL_PTR;
    hala_ode_jacobian_reuse_record_reset(record);

    if (!sol || !sol->system || !sol->config) return HALA_ERR_NULL_PTR;

    status = hala_ode_runtime_resolve_stepper_asset(sol, &solver, &asset);
    if (status != HALA_OK) return status;

    step_attempts = sol->stats.n_accepted + sol->stats.n_rejected;
    if (step_attempts < 0) return HALA_ERR_INVALID_ARG;

    record->solver = solver;
    record->n_jac_eval = sol->stats.n_jac_eval;
    record->n_lu_decomp = sol->stats.n_lu_decomp;
    record->n_accepted_steps = sol->stats.n_accepted;
    record->n_rejected_steps = sol->stats.n_rejected;
    record->implicit_solver = asset->implicit;
    record->has_user_jacobian = sol->system->jacobian != NULL;
    record->uses_fd_jacobian = record->implicit_solver && !record->has_user_jacobian;

    if (record->n_lu_decomp > record->n_jac_eval) {
        record->n_reused_linearizations = record->n_lu_decomp - record->n_jac_eval;
    }

    if (step_attempts > 0) {
        record->jacobian_refresh_ratio =
            (double)record->n_jac_eval / (double)step_attempts;
    }
    if (record->n_lu_decomp > 0) {
        record->jacobian_reuse_ratio =
            (double)record->n_reused_linearizations / (double)record->n_lu_decomp;
    }

    return HALA_OK;
}

static hala_status_t hala_ode_validate_f64_array_exact(
    const hala_array_t* arr,
    int32_t             ndim,
    const int64_t*      shape)
{
    if (!arr || !shape) return HALA_ERR_NULL_PTR;
    if (!arr->data) return HALA_ERR_INVALID_ARG;
    if (arr->dtype != HALA_F64) return HALA_ERR_DTYPE;
    if (arr->ndim != ndim) return HALA_ERR_SHAPE;

    for (int32_t axis = 0; axis < ndim; axis++) {
        if (arr->shape[axis] != shape[axis]) return HALA_ERR_SHAPE;
    }

    return HALA_OK;
}

static void hala_ode_hold_array_ref(hala_array_t** dst, hala_array_t* src)
{
    if (!dst) return;
    *dst = NULL;
    if (!src) return;
    hala_array_incref(src);
    *dst = src;
}

static void hala_ode_compute_positive_stats_from_buffer(
    const double* data,
    int64_t       count,
    int64_t       start_index,
    int64_t*      out_positive_count,
    double*       out_min_value,
    double*       out_max_value,
    double*       out_avg_value)
{
    double min_value = 0.0;
    double max_value = 0.0;
    double sum_value = 0.0;
    int64_t positive_count = 0;

    if (out_positive_count) *out_positive_count = 0;
    if (out_min_value) *out_min_value = 0.0;
    if (out_max_value) *out_max_value = 0.0;
    if (out_avg_value) *out_avg_value = 0.0;

    if (!data || count <= 0 || start_index >= count) return;
    if (start_index < 0) start_index = 0;

    for (int64_t i = start_index; i < count; i++) {
        double value = data[i];
        if (value <= 0.0) continue;

        if (positive_count == 0) {
            min_value = value;
            max_value = value;
        } else {
            if (value < min_value) min_value = value;
            if (value > max_value) max_value = value;
        }

        sum_value += value;
        positive_count++;
    }

    if (positive_count == 0) return;

    if (out_positive_count) *out_positive_count = positive_count;
    if (out_min_value) *out_min_value = min_value;
    if (out_max_value) *out_max_value = max_value;
    if (out_avg_value) *out_avg_value = sum_value / (double)positive_count;
}

static void hala_ode_compute_tail_stats_from_buffer(
    const double* data,
    int64_t       count,
    int64_t       start_index,
    int64_t*      out_value_count,
    double*       out_max_value,
    double*       out_avg_value)
{
    double max_value = 0.0;
    double sum_value = 0.0;
    int64_t value_count = 0;

    if (out_value_count) *out_value_count = 0;
    if (out_max_value) *out_max_value = 0.0;
    if (out_avg_value) *out_avg_value = 0.0;

    if (!data || count <= 0 || start_index >= count) return;
    if (start_index < 0) start_index = 0;

    for (int64_t i = start_index; i < count; i++) {
        double value = data[i];
        if (value_count == 0 || value > max_value) {
            max_value = value;
        }
        sum_value += value;
        value_count++;
    }

    if (value_count == 0) return;

    if (out_value_count) *out_value_count = value_count;
    if (out_max_value) *out_max_value = max_value;
    if (out_avg_value) *out_avg_value = sum_value / (double)value_count;
}

static hala_status_t hala_ode_collect_step_stats(
    const hala_ode_solution_t* sol,
    int64_t*                   out_positive_count,
    double*                    out_min_step,
    double*                    out_max_step,
    double*                    out_avg_step)
{
    if (out_positive_count) *out_positive_count = 0;
    if (out_min_step) *out_min_step = 0.0;
    if (out_max_step) *out_max_step = 0.0;
    if (out_avg_step) *out_avg_step = 0.0;

    if (!sol) return HALA_ERR_NULL_PTR;
    if (sol->trajectory.n_steps < 0) return HALA_ERR_INVALID_ARG;
    if (sol->trajectory.n_steps <= 1) return HALA_OK;

    if (sol->trajectory.h_data) {
        int64_t shape[1] = { sol->trajectory.n_steps };
        hala_status_t status =
            hala_ode_validate_f64_array_exact(sol->trajectory.h_data, 1, shape);
        if (status != HALA_OK) return status;

        hala_ode_compute_positive_stats_from_buffer(
            (const double*)sol->trajectory.h_data->data,
            sol->trajectory.h_data->shape[0],
            1,
            out_positive_count,
            out_min_step,
            out_max_step,
            out_avg_step);
        return HALA_OK;
    }

    if (sol->trajectory.t_data) {
        const double* t_data;
        double min_step = 0.0;
        double max_step = 0.0;
        double sum_step = 0.0;
        int64_t positive_count = 0;
        int64_t shape[1] = { sol->trajectory.n_steps };
        hala_status_t status =
            hala_ode_validate_f64_array_exact(sol->trajectory.t_data, 1, shape);
        if (status != HALA_OK) return status;

        t_data = (const double*)sol->trajectory.t_data->data;
        for (int64_t i = 1; i < sol->trajectory.n_steps; i++) {
            double dt = t_data[i] - t_data[i - 1];
            if (dt <= 0.0) return HALA_ERR_INVALID_ARG;

            if (positive_count == 0) {
                min_step = dt;
                max_step = dt;
            } else {
                if (dt < min_step) min_step = dt;
                if (dt > max_step) max_step = dt;
            }

            sum_step += dt;
            positive_count++;
        }

        if (positive_count > 0) {
            if (out_positive_count) *out_positive_count = positive_count;
            if (out_min_step) *out_min_step = min_step;
            if (out_max_step) *out_max_step = max_step;
            if (out_avg_step) *out_avg_step = sum_step / (double)positive_count;
        }
    }

    return HALA_OK;
}

HALA_EXPORT void hala_ode_stiffness_diagnostic_card_reset(
    hala_ode_stiffness_diagnostic_card_t* card)
{
    if (!card) return;
    memset(card, 0, sizeof(*card));
}

HALA_EXPORT hala_status_t hala_ode_stiffness_diagnostic_card_build(
    hala_ode_stiffness_diagnostic_card_t* card,
    const hala_ode_solution_t*            sol)
{
    hala_ode_solver_type_t solver;
    const hala_ode_stepper_asset_t* asset;
    hala_status_t status;
    int64_t step_attempts;
    int64_t positive_step_count = 0;

    if (!card) return HALA_ERR_NULL_PTR;
    hala_ode_stiffness_diagnostic_card_reset(card);

    if (!sol || !sol->system || !sol->config) return HALA_ERR_NULL_PTR;
    if (sol->trajectory.n_steps < 0) return HALA_ERR_INVALID_ARG;

    status = hala_ode_runtime_resolve_stepper_asset(sol, &solver, &asset);
    if (status != HALA_OK) return status;

    if (sol->trajectory.t_data && sol->trajectory.n_steps > 0) {
        const double* t_data;
        int64_t shape[1] = { sol->trajectory.n_steps };
        status = hala_ode_validate_f64_array_exact(sol->trajectory.t_data, 1, shape);
        if (status != HALA_OK) return status;
        t_data = (const double*)sol->trajectory.t_data->data;
        card->t_start = t_data[0];
        card->t_end = t_data[sol->trajectory.n_steps - 1];
    }

    if (sol->trajectory.y_data && sol->trajectory.n_steps > 0) {
        int64_t shape[2] = { sol->trajectory.n_steps, sol->system->n_vars };
        status = hala_ode_validate_f64_array_exact(sol->trajectory.y_data, 2, shape);
        if (status != HALA_OK) return status;
    }

    status = hala_ode_collect_step_stats(
        sol,
        &positive_step_count,
        &card->min_step_size,
        &card->max_step_size,
        &card->avg_step_size);
    if (status != HALA_OK) return status;

    step_attempts = sol->stats.n_accepted + sol->stats.n_rejected;
    if (step_attempts < 0) return HALA_ERR_INVALID_ARG;

    card->solver = solver;
    card->system_type = sol->system->type;
    card->n_vars = sol->system->n_vars;
    card->n_accepted_steps = sol->stats.n_accepted;
    card->n_rejected_steps = sol->stats.n_rejected;
    card->n_newton_iter = sol->stats.n_newton_iter;
    card->n_jac_eval = sol->stats.n_jac_eval;
    card->n_lu_decomp = sol->stats.n_lu_decomp;
    card->implicit_solver = asset->implicit;
    card->stiff_capable_solver = asset->supports_stiff;
    card->has_mass_matrix = sol->system->mass != NULL;
    card->has_user_jacobian = sol->system->jacobian != NULL;
    card->uses_fd_jacobian = card->implicit_solver && !card->has_user_jacobian;
    card->experienced_step_rejections = sol->stats.n_rejected > 0;
    card->stiff_workflow_active =
        asset->supports_stiff &&
        (asset->implicit ||
         sol->system->mass != NULL ||
         sol->stats.n_newton_iter > 0 ||
         sol->stats.n_jac_eval > 0 ||
         sol->stats.n_lu_decomp > 0);
    hala_ode_copy_text(
        card->system_name,
        sizeof(card->system_name),
        sol->system->name[0] ? sol->system->name : HALA_ODE_DEFAULT_SYSTEM_NAME);
    hala_ode_copy_text(card->stepper_name, sizeof(card->stepper_name), asset->name);
    hala_ode_copy_text(
        card->version_tag,
        sizeof(card->version_tag),
        HALA_ODE_STIFFNESS_CARD_VERSION_TAG);

    if (card->min_step_size > 0.0) {
        card->step_span_ratio = card->max_step_size / card->min_step_size;
    }

    if (step_attempts > 0) {
        card->rejection_ratio =
            (double)card->n_rejected_steps / (double)step_attempts;
        card->avg_newton_iter_per_step =
            (double)card->n_newton_iter / (double)step_attempts;
        card->jacobian_refresh_ratio =
            (double)card->n_jac_eval / (double)step_attempts;
    }

    if (card->n_lu_decomp > card->n_jac_eval && card->n_lu_decomp > 0) {
        card->jacobian_reuse_ratio =
            (double)(card->n_lu_decomp - card->n_jac_eval) /
            (double)card->n_lu_decomp;
    }

    (void)positive_step_count;
    return HALA_OK;
}

HALA_EXPORT void hala_ode_implicit_step_object_reset(
    hala_ode_implicit_step_object_t* step_obj)
{
    if (!step_obj) return;

    if (step_obj->step_times) hala_array_decref(step_obj->step_times);
    if (step_obj->state_samples) hala_array_decref(step_obj->state_samples);
    if (step_obj->step_sizes) hala_array_decref(step_obj->step_sizes);
    if (step_obj->error_estimates) hala_array_decref(step_obj->error_estimates);
    if (step_obj->dense_coeffs) hala_array_decref(step_obj->dense_coeffs);

    memset(step_obj, 0, sizeof(*step_obj));
}

HALA_EXPORT hala_status_t hala_ode_implicit_step_object_build(
    hala_ode_implicit_step_object_t* step_obj,
    const hala_ode_solution_t*       sol)
{
    hala_ode_solver_type_t solver;
    const hala_ode_stepper_asset_t* asset;
    hala_status_t status;
    int64_t shape_1d[1];
    int64_t shape_2d[2];
    int64_t shape_3d[3];
    int64_t effective_accepted_steps;

    if (!step_obj) return HALA_ERR_NULL_PTR;
    hala_ode_implicit_step_object_reset(step_obj);

    if (!sol || !sol->system || !sol->config) return HALA_ERR_NULL_PTR;
    if (sol->trajectory.n_steps <= 0) return HALA_ERR_INVALID_ARG;

    status = hala_ode_runtime_resolve_stepper_asset(sol, &solver, &asset);
    if (status != HALA_OK) return status;
    if (!asset->implicit) return HALA_ERR_INVALID_ARG;

    shape_1d[0] = sol->trajectory.n_steps;
    shape_2d[0] = sol->trajectory.n_steps;
    shape_2d[1] = sol->system->n_vars;
    shape_3d[0] = sol->trajectory.n_steps > 0 ? sol->trajectory.n_steps - 1 : 0;
    shape_3d[1] = sol->system->n_vars;
    shape_3d[2] = 4;

    if (!sol->trajectory.t_data || !sol->trajectory.y_data) return HALA_ERR_INVALID_ARG;

    status = hala_ode_validate_f64_array_exact(sol->trajectory.t_data, 1, shape_1d);
    if (status != HALA_OK) return status;
    status = hala_ode_validate_f64_array_exact(sol->trajectory.y_data, 2, shape_2d);
    if (status != HALA_OK) return status;

    if (sol->trajectory.h_data) {
        status = hala_ode_validate_f64_array_exact(sol->trajectory.h_data, 1, shape_1d);
        if (status != HALA_OK) return status;
    }
    if (sol->trajectory.err_data) {
        status = hala_ode_validate_f64_array_exact(sol->trajectory.err_data, 1, shape_1d);
        if (status != HALA_OK) return status;
    }
    if (sol->trajectory.dense_coeffs) {
        status = hala_ode_validate_f64_array_exact(sol->trajectory.dense_coeffs, 3, shape_3d);
        if (status != HALA_OK) return status;
    }

    step_obj->solver = solver;
    step_obj->system_type = sol->system->type;
    step_obj->n_vars = sol->system->n_vars;
    step_obj->n_step_records = sol->trajectory.n_steps;
    step_obj->n_accepted_steps = sol->stats.n_accepted;
    step_obj->n_rejected_steps = sol->stats.n_rejected;
    step_obj->implicit_solver = asset->implicit;
    step_obj->checkpoint_interval =
        sol->config->checkpoint_interval > 0 ? sol->config->checkpoint_interval : 0;
    step_obj->checkpointing_enabled = step_obj->checkpoint_interval > 0;
    step_obj->has_step_sizes = sol->trajectory.h_data != NULL;
    step_obj->has_error_estimates = sol->trajectory.err_data != NULL;
    step_obj->has_dense_output = sol->trajectory.dense_coeffs != NULL;
    step_obj->n_dense_segments =
        sol->trajectory.dense_coeffs ? sol->trajectory.dense_coeffs->shape[0] : 0;
    step_obj->n_error_records =
        sol->trajectory.err_data ? sol->trajectory.err_data->shape[0] : 0;
    hala_ode_copy_text(
        step_obj->system_name,
        sizeof(step_obj->system_name),
        sol->system->name[0] ? sol->system->name : HALA_ODE_DEFAULT_SYSTEM_NAME);
    hala_ode_copy_text(step_obj->stepper_name, sizeof(step_obj->stepper_name), asset->name);
    hala_ode_copy_text(
        step_obj->version_tag,
        sizeof(step_obj->version_tag),
        HALA_ODE_IMPLICIT_STEP_OBJECT_VERSION_TAG);

    {
        const double* t_data = (const double*)sol->trajectory.t_data->data;
        step_obj->t_start = t_data[0];
        step_obj->t_end = t_data[sol->trajectory.n_steps - 1];
    }

    status = hala_ode_collect_step_stats(
        sol,
        NULL,
        &step_obj->min_step_size,
        &step_obj->max_step_size,
        &step_obj->avg_step_size);
    if (status != HALA_OK) {
        hala_ode_implicit_step_object_reset(step_obj);
        return status;
    }

    if (sol->trajectory.err_data) {
        hala_ode_compute_tail_stats_from_buffer(
            (const double*)sol->trajectory.err_data->data,
            sol->trajectory.err_data->shape[0],
            1,
            NULL,
            &step_obj->max_error_estimate,
            &step_obj->avg_error_estimate);
    }

    effective_accepted_steps = sol->stats.n_accepted;
    if (effective_accepted_steps <= 0 && sol->trajectory.n_steps > 0) {
        effective_accepted_steps = sol->trajectory.n_steps - 1;
    }
    if (step_obj->checkpointing_enabled && effective_accepted_steps > 0) {
        step_obj->planned_checkpoint_count =
            effective_accepted_steps / step_obj->checkpoint_interval;
    }

    hala_ode_hold_array_ref(&step_obj->step_times, sol->trajectory.t_data);
    hala_ode_hold_array_ref(&step_obj->state_samples, sol->trajectory.y_data);
    hala_ode_hold_array_ref(&step_obj->step_sizes, sol->trajectory.h_data);
    hala_ode_hold_array_ref(&step_obj->error_estimates, sol->trajectory.err_data);
    hala_ode_hold_array_ref(&step_obj->dense_coeffs, sol->trajectory.dense_coeffs);
    return HALA_OK;
}

HALA_EXPORT hala_ode_ic_t* hala_ode_ic_create(
    int64_t n_vars, double t0, const double* y0)
{
    hala_ode_ic_t* ic;
    size_t bytes;

    if (n_vars <= 0 || !y0) return NULL;

    ic = (hala_ode_ic_t*)hala_calloc(1, sizeof(*ic));
    if (!ic) return NULL;

    ic->n_vars = n_vars;
    ic->t0 = t0;
    ic->is_consistent = false;
    memcpy(ic->source_tag, "direct_input", sizeof("direct_input"));
    bytes = (size_t)n_vars * sizeof(double);

    ic->y0 = (double*)hala_alloc(bytes);
    ic->yp0 = (double*)hala_calloc((size_t)n_vars, sizeof(double));
    ic->algebraic_mask = (bool*)hala_calloc((size_t)n_vars, sizeof(bool));
    if (!ic->y0 || !ic->yp0 || !ic->algebraic_mask) {
        hala_free(ic->y0);
        hala_free(ic->yp0);
        hala_free(ic->algebraic_mask);
        hala_free(ic);
        return NULL;
    }

    memcpy(ic->y0, y0, bytes);
    return ic;
}

HALA_EXPORT void hala_ode_ic_destroy(hala_ode_ic_t* ic)
{
    if (!ic) return;

    hala_free(ic->y0);
    hala_free(ic->yp0);
    hala_free(ic->algebraic_mask);

    memset(ic, 0, sizeof(*ic));
    hala_free(ic);
}

HALA_EXPORT hala_status_t hala_ode_ic_set_derivatives(
    hala_ode_ic_t* ic, const double* yp0, int64_t n_vars)
{
    if (!ic) return HALA_ERR_NULL_PTR;
    if (!yp0) return HALA_ERR_NULL_PTR;
    if (n_vars != ic->n_vars) return HALA_ERR_SHAPE;

    memcpy(ic->yp0, yp0, (size_t)n_vars * sizeof(double));
    ic->is_consistent = false;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_ode_ic_set_algebraic_mask(
    hala_ode_ic_t* ic, const bool* mask, int64_t n_vars)
{
    if (!ic) return HALA_ERR_NULL_PTR;
    if (!mask) return HALA_ERR_NULL_PTR;
    if (n_vars != ic->n_vars) return HALA_ERR_SHAPE;

    memcpy(ic->algebraic_mask, mask, (size_t)n_vars * sizeof(bool));
    ic->is_consistent = false;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_ode_ic_validate(
    hala_ode_ic_t* ic, const hala_ode_system_t* sys)
{
    hala_ode_constraint_residual_report_t report;
    int64_t n;

    if (!ic) return HALA_ERR_NULL_PTR;
    if (!sys) return HALA_ERR_NULL_PTR;
    ic->is_consistent = false;
    if (ic->n_vars != sys->n_vars) return HALA_ERR_SHAPE;

    n = ic->n_vars;
    for (int64_t i = 0; i < n; i++) {
        if (!hala_is_finite(ic->y0[i])) return HALA_ERR_INVALID_ARG;
    }
    if (!hala_is_finite(ic->t0)) return HALA_ERR_INVALID_ARG;

    if (sys->mass) {
        hala_status_t report_status;
        memset(&report, 0, sizeof(report));

        report_status = hala_ode_constraint_residual_report_build(
            &report,
            ic,
            sys,
            1.0e-6);
        if (report_status != HALA_OK) return report_status;
        if (!report.is_consistent) {
            hala_ode_constraint_residual_report_reset(&report);
            return HALA_ERR_CONVERGENCE;
        }
        hala_ode_constraint_residual_report_reset(&report);
    }

    ic->is_consistent = true;
    return HALA_OK;
}
