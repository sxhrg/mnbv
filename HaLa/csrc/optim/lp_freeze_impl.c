/**
 * lp_freeze_impl.c - Foundation-stage LP entrypoints and asset transport.
 *
 * This file is included by constrained.cpp so the frozen LP surface is
 * compiled without touching shared build manifests.
 */

#include "hala_lp.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#if defined(_WIN32)
#include <windows.h>
#include <wchar.h>
#endif

#define HALA_LP_TEXT_MAGIC      "HALA-LP/1"
#define HALA_MPS_TEXT_MAGIC     "HALA-MPS/1"
#define HALA_LP_TEXT_LINE_MAX   65536
#define HALA_LP_BOUND_INF_TOKEN "inf"
#define HALA_LP_NAME_FALLBACK   "HALA_LP_MODEL"
#define HALA_LP_SPARSE_CSR_STORAGE_KIND "sparse_csr"
#define HALA_LP_NATIVE_BRIDGE_SIGNATURE \
    "hala.optim.lp.freeze.v1/native-bridge-selftest-20260414-strict-csr-text-io"

static char* hala_lp_dup_string_local(const char* value)
{
    size_t n;
    char* out;

    if (!value)
        return NULL;

    n = strlen(value);
    out = (char*)hala_alloc(n + 1U);
    if (!out)
        return NULL;

    memcpy(out, value, n + 1U);
    return out;
}

static double hala_lp_default_lb_local(const hala_lp_model_t* model, int64_t j)
{
    if (model->lb)
        return model->lb[j];
    return 0.0;
}

static double hala_lp_default_ub_local(const hala_lp_model_t* model, int64_t j)
{
    if (model->ub)
        return model->ub[j];
    return INFINITY;
}

static hala_constraint_type_t hala_lp_con_type_local(
        const hala_lp_model_t* model,
        int64_t                i)
{
    double bl;
    double bu;

    if (model->con_types)
        return model->con_types[i];

    bl = model->b_lower ? model->b_lower[i] : -INFINITY;
    bu = model->b_upper ? model->b_upper[i] :  INFINITY;

    if (hala_lp_isfinite_bits_local(bl) && hala_lp_isfinite_bits_local(bu)) {
        if (fabs(bl - bu) <= 1e-12)
            return HALA_CONS_EQ;
        return HALA_CONS_RANGE;
    }
    if (hala_lp_isfinite_bits_local(bl))
        return HALA_CONS_GE;
    return HALA_CONS_LE;
}

static double hala_lp_get_coeff_local(const hala_lp_model_t* model,
                                      int64_t                row,
                                      int64_t                col)
{
    if (model->A)
        return model->A[row * model->n + col];

    if (model->A_sparse) {
        int64_t k;
        for (k = model->A_sparse->row_ptr[row];
             k < model->A_sparse->row_ptr[row + 1];
             ++k)
        {
            if (model->A_sparse->col_idx[k] == col)
                return model->A_sparse->values[k];
        }
    }

    return 0.0;
}

static void hala_lp_refresh_row_activity_local(const hala_lp_model_t* model,
                                               hala_lp_result_t*      result)
{
    int64_t i;

    if (!model || !result || !result->base.x || model->m <= 0)
        return;

    hala_free(result->row_activity);
    result->row_activity = (double*)hala_calloc((size_t)model->m, sizeof(double));
    if (!result->row_activity)
        return;

    for (i = 0; i < model->m; ++i) {
        if (model->A)
            result->row_activity[i] = dot_row_dense(model->A, i, model->n, result->base.x);
        else if (model->A_sparse)
            result->row_activity[i] = dot_row_sparse(model->A_sparse, i, result->base.x);
    }
}

static void hala_lp_set_message_local(hala_lp_result_t* result, const char* message)
{
    if (result)
        result->base.message = message;
}

static void hala_lp_sync_log_local(hala_lp_result_t* result)
{
    hala_solve_log_entry_t entry;

    if (!result)
        return;

    memset(&entry, 0, sizeof(entry));
    entry.iteration = result->base.n_iter;
    entry.primal_obj = result->base.obj_value;
    entry.dual_obj = result->report.dual_obj;
    entry.primal_infeas = result->base.primal_infeas;
    entry.dual_infeas = result->base.dual_infeas;
    entry.gap = result->base.gap;
    entry.elapsed_sec = result->base.solve_time_sec;
    entry.n_feval = result->base.n_feval;

    if (result->base.log.count > 0 && result->base.log.entries) {
        result->base.log.entries[result->base.log.count - 1] = entry;
        return;
    }

    if (hala_solve_log_init(&result->base.log, 4) == HALA_OK)
        (void)hala_solve_log_append(&result->base.log, &entry);
}

static void hala_lp_finalize_result_local(const hala_lp_model_t* model,
                                          hala_lp_result_t*      result,
                                          double                 solve_time_sec)
{
    if (!model || !result)
        return;

    result->base.solve_time_sec = solve_time_sec;

    if (result->base.status == HALA_OPTIM_CONVERGED
        || result->base.status == HALA_OPTIM_MAX_ITER)
    {
        hala_lp_refresh_row_activity_local(model, result);
        result->report = hala_lp_compute_optimality_report(model, result);
        result->report.solve_sec = solve_time_sec;
        result->base.gap = result->report.duality_gap;
        result->base.primal_infeas = result->report.max_primal_violation;
        result->base.dual_infeas = result->report.max_dual_violation;
    }

    hala_lp_sync_log_local(result);
}

static hala_lp_result_t hala_lp_solve_bounds_only_local(const hala_lp_model_t* model)
{
    hala_lp_result_t result;
    double effective_cost;
    double lb;
    double ub;
    double xj;
    int64_t j;

    memset(&result, 0, sizeof(result));
    result.base.status = HALA_OPTIM_CONVERGED;
    result.base.message = "optimal";
    result.base.n = model->n;
    result.base.m = 0;

    result.base.x = (double*)hala_calloc((size_t)model->n, sizeof(double));
    result.base.reduced_costs = (double*)hala_calloc((size_t)model->n, sizeof(double));
    result.base.basis_status = (int32_t*)hala_calloc((size_t)model->n, sizeof(int32_t));
    result.basis.var_status = (hala_basis_status_t*)hala_calloc(
            (size_t)model->n, sizeof(hala_basis_status_t));

    if (!result.base.x || !result.base.reduced_costs || !result.base.basis_status
        || !result.basis.var_status)
    {
        hala_lp_result_free(&result);
        result.base.status = HALA_OPTIM_NUMERICAL_ERROR;
        result.base.message = "allocation failure";
        return result;
    }

    result.basis.n = model->n;
    result.basis.m = 0;
    result.basis.valid = 1;
    result.base.obj_value = model->obj_offset;

    for (j = 0; j < model->n; ++j) {
        lb = hala_lp_default_lb_local(model, j);
        ub = hala_lp_default_ub_local(model, j);
        effective_cost = (model->sense == -1 ? -1.0 : 1.0) * model->c[j];

        if (lb > ub) {
            hala_lp_result_free(&result);
            memset(&result, 0, sizeof(result));
            result.base.status = HALA_OPTIM_INFEASIBLE;
            result.base.message = "invalid variable bounds";
            return result;
        }

        if (fabs(effective_cost) <= 1e-15) {
            if (hala_lp_isfinite_bits_local(lb))
                xj = lb;
            else if (hala_lp_isfinite_bits_local(ub) && ub < 0.0)
                xj = ub;
            else
                xj = 0.0;
        } else if (effective_cost > 0.0) {
            if (!hala_lp_isfinite_bits_local(lb)) {
                hala_lp_result_free(&result);
                memset(&result, 0, sizeof(result));
                result.base.status = HALA_OPTIM_UNBOUNDED;
                result.base.message = "objective is unbounded below";
                return result;
            }
            xj = lb;
        } else {
            if (!hala_lp_isfinite_bits_local(ub)) {
                hala_lp_result_free(&result);
                memset(&result, 0, sizeof(result));
                result.base.status = HALA_OPTIM_UNBOUNDED;
                result.base.message = "objective is unbounded below";
                return result;
            }
            xj = ub;
        }

        result.base.x[j] = xj;
        result.base.obj_value += model->c[j] * xj;
        result.base.reduced_costs[j] = effective_cost;

        if (fabs(lb - ub) <= 1e-15) {
            result.base.basis_status[j] = (int32_t)HALA_BASIS_FIXED;
            result.basis.var_status[j] = HALA_BASIS_FIXED;
        } else if (hala_lp_isfinite_bits_local(ub) && fabs(xj - ub) <= 1e-12) {
            result.base.basis_status[j] = (int32_t)HALA_BASIS_AT_UPPER;
            result.basis.var_status[j] = HALA_BASIS_AT_UPPER;
        } else {
            result.base.basis_status[j] = (int32_t)HALA_BASIS_AT_LOWER;
            result.basis.var_status[j] = HALA_BASIS_AT_LOWER;
        }
    }

    return result;
}

static hala_lp_result_t hala_lp_run_dual_core_local(const hala_lp_model_t*      model,
                                                    const hala_solve_options_t* opts,
                                                    const char*                 profile_message)
{
    hala_lp_result_t result;
    clock_t start_clock;
    clock_t end_clock;

    start_clock = clock();

    if (model->m <= 0) {
        result = hala_lp_solve_bounds_only_local(model);
    } else {
        result = hala_lp_solve_dual_simplex(model, opts);
    }

    end_clock = clock();
    hala_lp_finalize_result_local(
            model,
            &result,
            (double)(end_clock - start_clock) / (double)CLOCKS_PER_SEC);

    if (profile_message && result.base.status != HALA_OPTIM_INVALID_MODEL)
        hala_lp_set_message_local(&result, profile_message);

    return result;
}

static const char* hala_lp_route_message_local(const hala_lp_model_t* model,
                                               hala_solver_type_t     solver)
{
    switch (solver) {
        case HALA_SOLVER_SIMPLEX_PRIMAL:
            return "primal simplex routed through the shared frozen simplex core";
        case HALA_SOLVER_SIMPLEX_REVISED:
            if (model && model->A_sparse)
                return "revised simplex routed through the sparse frozen simplex core";
            return "revised simplex routed through the dense frozen simplex fallback";
        case HALA_SOLVER_INTERIOR_POINT:
            if (model && model->A_sparse) {
                return "interior-point profile remains in internal validation and is routed through the sparse frozen simplex fallback";
            }
            return "interior-point profile remains in internal validation and is routed through the dense frozen simplex fallback";
        case HALA_SOLVER_SIMPLEX_DUAL:
        case HALA_SOLVER_AUTO:
        default:
            return NULL;
    }
}

static hala_lp_result_t hala_lp_route_model_local(const hala_lp_model_t*      model,
                                                  const hala_solve_options_t* opts,
                                                  hala_solver_type_t          solver)
{
    return hala_lp_run_dual_core_local(
            model,
            opts,
            hala_lp_route_message_local(model, solver));
}

hala_lp_result_t hala_lp_solve(const hala_lp_model_t*      model,
                               const hala_solve_options_t* opts)
{
    hala_solve_options_t default_opts;
    hala_solver_type_t solver;
    hala_status_t status;

    if (!model)
        return make_error_result(HALA_OPTIM_INVALID_MODEL, "null model");

    status = hala_lp_model_validate(model);
    if ((int)status != (int)HALA_OPTIM_OK)
        return make_error_result((hala_optim_status_t)status, "invalid LP model");

    if (!opts) {
        default_opts = hala_solve_options_default();
        opts = &default_opts;
    }

    solver = opts->solver;
    if (solver == HALA_SOLVER_AUTO) {
        if (model->A_sparse)
            solver = HALA_SOLVER_SIMPLEX_REVISED;
        else
            solver = HALA_SOLVER_SIMPLEX_DUAL;
    }

    return hala_lp_route_model_local(model, opts, solver);
}

hala_lp_result_t hala_lp_solve_primal_simplex(const hala_lp_model_t*      model,
                                              const hala_solve_options_t* opts)
{
    hala_solve_options_t local_opts;

    if (opts)
        local_opts = *opts;
    else
        local_opts = hala_solve_options_default();

    local_opts.solver = HALA_SOLVER_SIMPLEX_PRIMAL;
    return hala_lp_solve(model, &local_opts);
}

hala_lp_result_t hala_lp_solve_revised_simplex(const hala_lp_model_t*      model,
                                               const hala_solve_options_t* opts)
{
    hala_solve_options_t local_opts;

    if (opts)
        local_opts = *opts;
    else
        local_opts = hala_solve_options_default();

    local_opts.solver = HALA_SOLVER_SIMPLEX_REVISED;
    return hala_lp_solve(model, &local_opts);
}

hala_lp_result_t hala_lp_solve_interior_point(const hala_lp_model_t*      model,
                                              const hala_solve_options_t* opts)
{
    hala_solve_options_t local_opts;

    if (opts)
        local_opts = *opts;
    else
        local_opts = hala_solve_options_default();

    local_opts.solver = HALA_SOLVER_INTERIOR_POINT;
    return hala_lp_solve(model, &local_opts);
}

typedef struct {
    int32_t                     use_sparse;
    hala_solver_type_t          solver;
    int64_t                     n;
    int64_t                     m;
    const double*               c;
    const double*               A;
    const hala_constraint_type_t* con_types;
    const double*               b_lower;
    const double*               b_upper;
    const double*               lb;
    const double*               ub;
    const double*               expected_x;
    double                      expected_obj;
    const char*                 expected_message;
} hala_lp_self_test_case_t;

static int hala_lp_copy_test_matrix_local(hala_lp_model_t* model,
                                          const double*     coeffs)
{
    int64_t i;
    int64_t j;

    if (!model || !coeffs)
        return 0;

    if (model->A) {
        memcpy(model->A,
               coeffs,
               (size_t)(model->m * model->n) * sizeof(double));
        return 1;
    }

    if (model->A_sparse) {
        int64_t nnz = 0;
        int64_t k = 0;
        hala_sparse_csr_t* csr;

        for (i = 0; i < model->m * model->n; ++i) {
            if (coeffs[i] != 0.0)
                ++nnz;
        }

        hala_sparse_csr_free(model->A_sparse);
        model->A_sparse = hala_sparse_csr_create(model->m, model->n, nnz);
        if (!model->A_sparse)
            return 0;

        csr = model->A_sparse;
        csr->row_ptr[0] = 0;
        for (i = 0; i < model->m; ++i) {
            for (j = 0; j < model->n; ++j) {
                double value = coeffs[i * model->n + j];
                if (value == 0.0)
                    continue;

                csr->col_idx[k] = j;
                csr->values[k] = value;
                ++k;
            }
            csr->row_ptr[i + 1] = k;
        }

        return 1;
    }

    return 0;
}

static int hala_lp_run_self_test_case_local(
        const hala_lp_self_test_case_t* test_case,
        double                          tol)
{
    hala_lp_model_t* model;
    hala_solve_options_t opts;
    hala_lp_result_t result;
    int64_t i;
    int pass = 1;

    if (!test_case)
        return 0;

    if (test_case->use_sparse)
        model = hala_lp_model_create_sparse(test_case->n, test_case->m, 0);
    else
        model = hala_lp_model_create(test_case->n, test_case->m);

    if (!model)
        return 0;

    memcpy(model->c, test_case->c, (size_t)test_case->n * sizeof(double));
    if (test_case->lb)
        memcpy(model->lb, test_case->lb, (size_t)test_case->n * sizeof(double));
    if (test_case->ub)
        memcpy(model->ub, test_case->ub, (size_t)test_case->n * sizeof(double));
    if (test_case->m > 0) {
        memcpy(model->b_lower,
               test_case->b_lower,
               (size_t)test_case->m * sizeof(double));
        memcpy(model->b_upper,
               test_case->b_upper,
               (size_t)test_case->m * sizeof(double));
        memcpy(model->con_types,
               test_case->con_types,
               (size_t)test_case->m * sizeof(hala_constraint_type_t));
        if (!hala_lp_copy_test_matrix_local(model, test_case->A)) {
            hala_lp_model_free(model);
            return 0;
        }
    }

    opts = hala_solve_options_default();
    opts.solver = test_case->solver;
    opts.verbose = 0;

    result = hala_lp_solve(model, &opts);
    if (result.base.status != HALA_OPTIM_CONVERGED)
        pass = 0;
    if (!result.base.x)
        pass = 0;
    if (pass && fabs(result.base.obj_value - test_case->expected_obj) > tol)
        pass = 0;
    if (pass) {
        for (i = 0; i < test_case->n; ++i) {
            if (fabs(result.base.x[i] - test_case->expected_x[i]) > tol) {
                pass = 0;
                break;
            }
        }
    }
    if (pass && result.report.max_primal_violation > tol)
        pass = 0;
    if (pass && test_case->expected_message) {
        if (!result.base.message
            || !strstr(result.base.message, test_case->expected_message))
        {
            pass = 0;
        }
    }

    hala_lp_result_free(&result);
    hala_lp_model_free(model);
    return pass;
}

static int hala_lp_make_temp_path_local(char*        buffer,
                                        size_t       size,
                                        const char*  prefix)
{
#if defined(_WIN32)
    char temp_dir[MAX_PATH];
    char temp_file[MAX_PATH];
    UINT temp_dir_len;

    if (!buffer || size == 0U)
        return 0;

    temp_dir_len = GetTempPathA((DWORD)sizeof(temp_dir), temp_dir);
    if (temp_dir_len == 0U || temp_dir_len >= sizeof(temp_dir))
        return 0;

    if (!GetTempFileNameA(temp_dir,
                          (prefix && strlen(prefix) >= 3U) ? prefix : "hlp",
                          0,
                          temp_file))
        return 0;

    if (strlen(temp_file) + 1U > size) {
        remove(temp_file);
        return 0;
    }

    memcpy(buffer, temp_file, strlen(temp_file) + 1U);
    return 1;
#else
    char local[L_tmpnam];
    char* generated;

    if (!buffer || size == 0U)
        return 0;

    generated = tmpnam(local);
    if (!generated)
        return 0;
    if (strlen(local) + 1U > size)
        return 0;

    memcpy(buffer, local, strlen(local) + 1U);
    return 1;
#endif
}

static int hala_lp_assign_test_names_local(const char***      names_out,
                                           int64_t            count,
                                           const char* const* source)
{
    const char** names;
    int64_t i;

    if (!names_out)
        return 0;

    *names_out = NULL;
    if (count <= 0)
        return 1;

    names = (const char**)hala_calloc((size_t)count, sizeof(char*));
    if (!names)
        return 0;

    for (i = 0; i < count; ++i) {
        names[i] = hala_lp_dup_string_local(source[i]);
        if (!names[i]) {
            while (i > 0) {
                --i;
                hala_free((void*)names[i]);
            }
            hala_free(names);
            return 0;
        }
    }

    *names_out = names;
    return 1;
}

static int hala_lp_names_match_local(const char* const* lhs,
                                     const char* const* rhs,
                                     int64_t            count)
{
    int64_t i;

    if (count <= 0)
        return 1;
    if (!lhs || !rhs)
        return 0;

    for (i = 0; i < count; ++i) {
        if (!lhs[i] || !rhs[i] || strcmp(lhs[i], rhs[i]) != 0)
            return 0;
    }

    return 1;
}

static int hala_lp_file_contains_line_local(const char* filename,
                                            const char* needle)
{
    FILE* fp;
    char line[HALA_LP_TEXT_LINE_MAX];
    int found = 0;

    if (!filename || !needle)
        return 0;

    fp = hala_lp_open_file_local(filename, "r");
    if (!fp)
        return 0;

    while (fgets(line, sizeof(line), fp)) {
        if (strstr(line, needle)) {
            found = 1;
            break;
        }
    }

    fclose(fp);
    return found;
}

static int hala_lp_sparse_text_roundtrip_local(
        const char* prefix,
        hala_status_t (*writer)(const char*, const hala_lp_model_t*),
        hala_status_t (*reader)(const char*, hala_lp_model_t**))
{
    static const double sparse_c[] = {4.0, -1.0, 2.0};
    static const double sparse_bl[] = {1.0, -INFINITY};
    static const double sparse_bu[] = {1.0, 5.0};
    static const hala_constraint_type_t sparse_types[] = {
        HALA_CONS_EQ, HALA_CONS_LE
    };
    static const double sparse_lb[] = {0.0, -INFINITY, 0.0};
    static const double sparse_ub[] = {INFINITY, 6.0, INFINITY};
    static const int64_t sparse_row_ptr[] = {0, 2, 4};
    static const int64_t sparse_col_idx[] = {0, 2, 0, 1};
    static const double sparse_values[] = {1.0, 3.0, 2.5, -4.0};
    static const char* const var_names[] = {"x0", "x1", "x2"};
    static const char* const con_names[] = {"balance", "capacity"};

    char filename[512];
    hala_lp_model_t* model = NULL;
    hala_lp_model_t* loaded = NULL;
    hala_status_t status;
    int pass = 0;

    if (!writer || !reader || !hala_lp_make_temp_path_local(filename, sizeof(filename), prefix))
        return 0;

    model = hala_lp_model_create_sparse(3, 2, 4);
    if (!model)
        goto cleanup;

    memcpy(model->c, sparse_c, sizeof(sparse_c));
    memcpy(model->b_lower, sparse_bl, sizeof(sparse_bl));
    memcpy(model->b_upper, sparse_bu, sizeof(sparse_bu));
    memcpy(model->con_types, sparse_types, sizeof(sparse_types));
    memcpy(model->lb, sparse_lb, sizeof(sparse_lb));
    memcpy(model->ub, sparse_ub, sizeof(sparse_ub));
    memcpy(model->A_sparse->row_ptr, sparse_row_ptr, sizeof(sparse_row_ptr));
    memcpy(model->A_sparse->col_idx, sparse_col_idx, sizeof(sparse_col_idx));
    memcpy(model->A_sparse->values, sparse_values, sizeof(sparse_values));
    model->obj_offset = 0.25;
    model->sense = 1;
    model->model_name = hala_lp_dup_string_local("lp_sparse_text_sample");
    if (!model->model_name
        || !hala_lp_assign_test_names_local(&model->var_names, model->n, var_names)
        || !hala_lp_assign_test_names_local(&model->con_names, model->m, con_names))
        goto cleanup;

    status = writer(filename, model);
    if (status != HALA_OK)
        goto cleanup;

    if (!hala_lp_file_contains_line_local(filename, "STORAGE_KIND sparse_csr"))
        goto cleanup;
    if (!hala_lp_file_contains_line_local(filename, "CSR_ROW_PTR 0 2 4"))
        goto cleanup;

    status = reader(filename, &loaded);
    if (status != HALA_OK || !loaded || !loaded->A_sparse || loaded->A)
        goto cleanup;

    if (!loaded->model_name || strcmp(loaded->model_name, "lp_sparse_text_sample") != 0)
        goto cleanup;
    if (fabs(loaded->obj_offset - 0.25) > 1.0e-12 || loaded->sense != 1)
        goto cleanup;
    if (!hala_lp_names_match_local(loaded->var_names, var_names, loaded->n)
        || !hala_lp_names_match_local(loaded->con_names, con_names, loaded->m))
        goto cleanup;
    if (memcmp(loaded->c, sparse_c, sizeof(sparse_c)) != 0
        || memcmp(loaded->b_lower, sparse_bl, sizeof(sparse_bl)) != 0
        || memcmp(loaded->b_upper, sparse_bu, sizeof(sparse_bu)) != 0
        || memcmp(loaded->lb, sparse_lb, sizeof(sparse_lb)) != 0
        || memcmp(loaded->ub, sparse_ub, sizeof(sparse_ub)) != 0
        || memcmp(loaded->con_types, sparse_types, sizeof(sparse_types)) != 0)
        goto cleanup;
    if (memcmp(loaded->A_sparse->row_ptr, sparse_row_ptr, sizeof(sparse_row_ptr)) != 0
        || memcmp(loaded->A_sparse->col_idx, sparse_col_idx, sizeof(sparse_col_idx)) != 0
        || memcmp(loaded->A_sparse->values, sparse_values, sizeof(sparse_values)) != 0)
        goto cleanup;

    pass = 1;

cleanup:
    if (loaded)
        hala_lp_model_free(loaded);
    if (model)
        hala_lp_model_free(model);
    remove(filename);
    return pass;
}

static int hala_lp_empty_sparse_text_roundtrip_local(
        const char* prefix,
        hala_status_t (*writer)(const char*, const hala_lp_model_t*),
        hala_status_t (*reader)(const char*, hala_lp_model_t**))
{
    static const double sparse_c[] = {1.0, -2.0, 0.5};
    static const double sparse_bl[] = {0.0, -INFINITY};
    static const double sparse_bu[] = {0.0, 4.0};
    static const hala_constraint_type_t sparse_types[] = {
        HALA_CONS_EQ, HALA_CONS_LE
    };
    static const double sparse_lb[] = {0.0, 0.0, -INFINITY};
    static const double sparse_ub[] = {5.0, INFINITY, INFINITY};
    static const int64_t sparse_row_ptr[] = {0, 0, 0};
    static const char* const var_names[] = {"x0", "x1", "x2"};
    static const char* const con_names[] = {"balance", "capacity"};

    char filename[512];
    hala_lp_model_t* model = NULL;
    hala_lp_model_t* loaded = NULL;
    hala_status_t status;
    int pass = 0;

    if (!writer || !reader || !hala_lp_make_temp_path_local(filename, sizeof(filename), prefix))
        return 0;

    model = hala_lp_model_create_sparse(3, 2, 0);
    if (!model || !model->A_sparse)
        goto cleanup;

    memcpy(model->c, sparse_c, sizeof(sparse_c));
    memcpy(model->b_lower, sparse_bl, sizeof(sparse_bl));
    memcpy(model->b_upper, sparse_bu, sizeof(sparse_bu));
    memcpy(model->con_types, sparse_types, sizeof(sparse_types));
    memcpy(model->lb, sparse_lb, sizeof(sparse_lb));
    memcpy(model->ub, sparse_ub, sizeof(sparse_ub));
    memcpy(model->A_sparse->row_ptr, sparse_row_ptr, sizeof(sparse_row_ptr));
    model->obj_offset = -0.5;
    model->sense = -1;
    model->model_name = hala_lp_dup_string_local("lp_empty_sparse_text_sample");
    if (!model->model_name
        || !hala_lp_assign_test_names_local(&model->var_names, model->n, var_names)
        || !hala_lp_assign_test_names_local(&model->con_names, model->m, con_names))
        goto cleanup;

    status = writer(filename, model);
    if (status != HALA_OK)
        goto cleanup;

    if (!hala_lp_file_contains_line_local(filename, "STORAGE_KIND sparse_csr"))
        goto cleanup;
    if (!hala_lp_file_contains_line_local(filename, "CSR_ROW_PTR 0 0 0"))
        goto cleanup;
    if (!hala_lp_file_contains_line_local(filename, "CSR_COL_IDX"))
        goto cleanup;
    if (!hala_lp_file_contains_line_local(filename, "CSR_VALUES"))
        goto cleanup;

    status = reader(filename, &loaded);
    if (status != HALA_OK || !loaded || !loaded->A_sparse || loaded->A)
        goto cleanup;

    if (!loaded->model_name || strcmp(loaded->model_name, "lp_empty_sparse_text_sample") != 0)
        goto cleanup;
    if (fabs(loaded->obj_offset + 0.5) > 1.0e-12 || loaded->sense != -1)
        goto cleanup;
    if (!hala_lp_names_match_local(loaded->var_names, var_names, loaded->n)
        || !hala_lp_names_match_local(loaded->con_names, con_names, loaded->m))
        goto cleanup;
    if (memcmp(loaded->c, sparse_c, sizeof(sparse_c)) != 0
        || memcmp(loaded->b_lower, sparse_bl, sizeof(sparse_bl)) != 0
        || memcmp(loaded->b_upper, sparse_bu, sizeof(sparse_bu)) != 0
        || memcmp(loaded->lb, sparse_lb, sizeof(sparse_lb)) != 0
        || memcmp(loaded->ub, sparse_ub, sizeof(sparse_ub)) != 0
        || memcmp(loaded->con_types, sparse_types, sizeof(sparse_types)) != 0)
        goto cleanup;
    if (loaded->A_sparse->nnz != 0
        || memcmp(loaded->A_sparse->row_ptr, sparse_row_ptr, sizeof(sparse_row_ptr)) != 0)
        goto cleanup;

    pass = 1;

cleanup:
    if (loaded)
        hala_lp_model_free(loaded);
    if (model)
        hala_lp_model_free(model);
    remove(filename);
    return pass;
}

static int hala_lp_text_reader_rejects_local(
        const char* prefix,
        hala_status_t (*reader)(const char*, hala_lp_model_t**),
        const char* payload)
{
    char filename[512];
    FILE* fp;
    hala_lp_model_t* loaded = NULL;
    hala_status_t status;
    int had_loaded_model;

    if (!reader || !payload || !hala_lp_make_temp_path_local(filename, sizeof(filename), prefix))
        return 0;

    fp = hala_lp_open_file_local(filename, "w");
    if (!fp)
        return 0;

    fputs(payload, fp);
    fclose(fp);

    status = reader(filename, &loaded);
    had_loaded_model = loaded != NULL;
    if (loaded)
        hala_lp_model_free(loaded);

    remove(filename);
    return status != HALA_OK && !had_loaded_model;
}

HALA_EXPORT const char* hala_lp_frozen_bridge_signature(void)
{
    return HALA_LP_NATIVE_BRIDGE_SIGNATURE;
}

HALA_EXPORT int32_t hala_lp_frozen_self_test(void)
{
    static const double teaching_c[] = {-3.0, -2.0};
    static const double teaching_A[] = {
        1.0, 1.0,
        1.0, 0.0,
        0.0, 1.0
    };
    static const hala_constraint_type_t teaching_types[] = {
        HALA_CONS_LE, HALA_CONS_LE, HALA_CONS_LE
    };
    static const double teaching_bl[] = {-INFINITY, -INFINITY, -INFINITY};
    static const double teaching_bu[] = {4.0, 2.0, 3.0};
    static const double teaching_x[] = {2.0, 2.0};

    static const double dense_reg_c[] = {2.0, 1.0, 3.0};
    static const double dense_reg_A[] = {
        1.0, 1.0, 1.0,
        2.0, 1.0, 0.0
    };
    static const hala_constraint_type_t dense_reg_types[] = {
        HALA_CONS_EQ, HALA_CONS_GE
    };
    static const double dense_reg_bl[] = {4.0, 2.0};
    static const double dense_reg_bu[] = {4.0, INFINITY};
    static const double dense_reg_x[] = {0.0, 4.0, 0.0};

    static const double bounded_upper_c[] = {-3.0, -1.0};
    static const double bounded_upper_A[] = {
        1.0, 1.0
    };
    static const hala_constraint_type_t bounded_upper_types[] = {
        HALA_CONS_LE
    };
    static const double bounded_upper_bl[] = {-INFINITY};
    static const double bounded_upper_bu[] = {5.0};
    static const double bounded_upper_lb[] = {0.0, 0.0};
    static const double bounded_upper_ub[] = {2.0, INFINITY};
    static const double bounded_upper_x[] = {2.0, 3.0};

    static const double upper_only_c[] = {1.0};
    static const double upper_only_A[] = {
        1.0
    };
    static const hala_constraint_type_t upper_only_types[] = {
        HALA_CONS_GE
    };
    static const double upper_only_bl[] = {-2.0};
    static const double upper_only_bu[] = {INFINITY};
    static const double upper_only_lb[] = {-INFINITY};
    static const double upper_only_ub[] = {3.0};
    static const double upper_only_x[] = {-2.0};

    static const double range_guard_c[] = {1.0};
    static const double range_guard_A[] = {
        1.0
    };
    static const hala_constraint_type_t range_guard_types[] = {
        HALA_CONS_RANGE
    };
    static const double range_guard_bl[] = {1.0};
    static const double range_guard_bu[] = {3.0};
    static const double range_guard_x[] = {1.0};

    static const double factory_c[] = {-7.0, -5.0};
    static const double factory_A[] = {
        1.0, 1.0,
        2.0, 1.0,
        1.0, 0.0
    };
    static const hala_constraint_type_t factory_types[] = {
        HALA_CONS_LE, HALA_CONS_LE, HALA_CONS_LE
    };
    static const double factory_bl[] = {-INFINITY, -INFINITY, -INFINITY};
    static const double factory_bu[] = {6.0, 8.0, 4.0};
    static const double factory_x[] = {2.0, 4.0};
    static const char invalid_token_text[] =
        HALA_LP_TEXT_MAGIC "\n"
        "NVARS 1\n"
        "NCONS 0\n"
        "NAME invalid_token\n"
        "SENSE MIN\n"
        "OBJ_OFFSET 0\n"
        "VAR_NAMES x0\n"
        "CON_NAMES\n"
        "COST 1\n"
        "LOWER_BOUNDS 0\n"
        "UPPER_BOUNDS inf\n"
        "UNKNOWN_TOKEN 1\n"
        "END\n";
    static const char bad_var_names_text[] =
        HALA_LP_TEXT_MAGIC "\n"
        "NVARS 2\n"
        "NCONS 0\n"
        "NAME bad_var_names\n"
        "SENSE MIN\n"
        "OBJ_OFFSET 0\n"
        "VAR_NAMES x0\n"
        "CON_NAMES\n"
        "COST 1 2\n"
        "LOWER_BOUNDS 0 0\n"
        "UPPER_BOUNDS inf inf\n"
        "END\n";
    static const char missing_row_text[] =
        HALA_LP_TEXT_MAGIC "\n"
        "NVARS 1\n"
        "NCONS 1\n"
        "NAME missing_row\n"
        "SENSE MIN\n"
        "OBJ_OFFSET 0\n"
        "VAR_NAMES x0\n"
        "CON_NAMES c0\n"
        "COST 1\n"
        "LOWER_BOUNDS 0\n"
        "UPPER_BOUNDS inf\n"
        "END\n";
    static const char extra_row_coeff_text[] =
        HALA_LP_TEXT_MAGIC "\n"
        "NVARS 2\n"
        "NCONS 1\n"
        "NAME extra_row_coeff\n"
        "SENSE MIN\n"
        "OBJ_OFFSET 0\n"
        "VAR_NAMES x0 x1\n"
        "CON_NAMES c0\n"
        "COST 1 2\n"
        "LOWER_BOUNDS 0 0\n"
        "UPPER_BOUNDS inf inf\n"
        "ROW 0 LE -inf 5 1 2 9\n"
        "END\n";
    static const char noncanonical_sparse_text[] =
        HALA_LP_TEXT_MAGIC "\n"
        "NVARS 3\n"
        "NCONS 2\n"
        "NAME noncanonical_sparse\n"
        "SENSE MIN\n"
        "OBJ_OFFSET 0\n"
        "VAR_NAMES x0 x1 x2\n"
        "CON_NAMES c0 c1\n"
        "COST 1 2 3\n"
        "LOWER_BOUNDS 0 0 0\n"
        "UPPER_BOUNDS inf inf inf\n"
        "STORAGE_KIND sparse_csr\n"
        "CSR_ROW_PTR 0 2 4\n"
        "CSR_COL_IDX 2 0 0 1\n"
        "CSR_VALUES 3 1 2.5 -4\n"
        "ROW 0 LE -inf 5 1 0 3\n"
        "ROW 1 GE 2 inf 2.5 -4 0\n"
        "END\n";

    static const hala_lp_self_test_case_t cases[] = {
        {
            0, HALA_SOLVER_AUTO, 2, 3,
            teaching_c, teaching_A, teaching_types,
            teaching_bl, teaching_bu,
            NULL, NULL,
            teaching_x, -10.0, NULL
        },
        {
            0, HALA_SOLVER_AUTO, 3, 2,
            dense_reg_c, dense_reg_A, dense_reg_types,
            dense_reg_bl, dense_reg_bu,
            NULL, NULL,
            dense_reg_x, 4.0, NULL
        },
        {
            0, HALA_SOLVER_SIMPLEX_REVISED, 3, 2,
            dense_reg_c, dense_reg_A, dense_reg_types,
            dense_reg_bl, dense_reg_bu,
            NULL, NULL,
            dense_reg_x, 4.0,
            "dense frozen simplex fallback"
        },
        {
            1, HALA_SOLVER_SIMPLEX_REVISED, 3, 2,
            dense_reg_c, dense_reg_A, dense_reg_types,
            dense_reg_bl, dense_reg_bu,
            NULL, NULL,
            dense_reg_x, 4.0,
            "sparse frozen simplex core"
        },
        {
            1, HALA_SOLVER_AUTO, 3, 2,
            dense_reg_c, dense_reg_A, dense_reg_types,
            dense_reg_bl, dense_reg_bu,
            NULL, NULL,
            dense_reg_x, 4.0,
            "sparse frozen simplex core"
        },
        {
            0, HALA_SOLVER_AUTO, 2, 1,
            bounded_upper_c, bounded_upper_A, bounded_upper_types,
            bounded_upper_bl, bounded_upper_bu,
            bounded_upper_lb, bounded_upper_ub,
            bounded_upper_x, -9.0, NULL
        },
        {
            0, HALA_SOLVER_AUTO, 1, 1,
            upper_only_c, upper_only_A, upper_only_types,
            upper_only_bl, upper_only_bu,
            upper_only_lb, upper_only_ub,
            upper_only_x, -2.0, NULL
        },
        {
            1, HALA_SOLVER_AUTO, 1, 1,
            upper_only_c, upper_only_A, upper_only_types,
            upper_only_bl, upper_only_bu,
            upper_only_lb, upper_only_ub,
            upper_only_x, -2.0, NULL
        },
        {
            0, HALA_SOLVER_AUTO, 1, 1,
            range_guard_c, range_guard_A, range_guard_types,
            range_guard_bl, range_guard_bu,
            NULL, NULL,
            range_guard_x, 1.0, NULL
        },
        {
            0, HALA_SOLVER_AUTO, 2, 3,
            factory_c, factory_A, factory_types,
            factory_bl, factory_bu,
            NULL, NULL,
            factory_x, -34.0, NULL
        }
    };
    size_t i;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        if (!hala_lp_run_self_test_case_local(&cases[i], 1.0e-7))
            return 0;
    }
    if (!hala_lp_sparse_text_roundtrip_local(
                "hlp", hala_lp_write_lp_format, hala_lp_read_lp_format))
        return 0;
    if (!hala_lp_sparse_text_roundtrip_local(
                "hmp", hala_lp_write_mps, hala_lp_read_mps))
        return 0;
    if (!hala_lp_empty_sparse_text_roundtrip_local(
                "hlp", hala_lp_write_lp_format, hala_lp_read_lp_format))
        return 0;
    if (!hala_lp_empty_sparse_text_roundtrip_local(
                "hmp", hala_lp_write_mps, hala_lp_read_mps))
        return 0;

    if (!hala_lp_text_reader_rejects_local(
                "hlt", hala_lp_read_lp_format, invalid_token_text))
        return 0;
    if (!hala_lp_text_reader_rejects_local(
                "hlt", hala_lp_read_lp_format, bad_var_names_text))
        return 0;
    if (!hala_lp_text_reader_rejects_local(
                "hlt", hala_lp_read_lp_format, missing_row_text))
        return 0;
    if (!hala_lp_text_reader_rejects_local(
                "hlt", hala_lp_read_lp_format, extra_row_coeff_text))
        return 0;
    if (!hala_lp_text_reader_rejects_local(
                "hlt", hala_lp_read_lp_format, noncanonical_sparse_text))
        return 0;

    return 1;
}

static void hala_lp_fill_range_pair_local(double* pair, double lo, double hi)
{
    pair[0] = lo;
    pair[1] = hi;
}

hala_status_t hala_lp_sensitivity_obj(const hala_lp_model_t*  model,
                                      const hala_lp_result_t* result,
                                      double*                 ranges_out)
{
    int64_t j;

    if (!model || !result || !ranges_out)
        return HALA_ERR_INVALID_ARG;

    for (j = 0; j < model->n; ++j)
        hala_lp_fill_range_pair_local(ranges_out + 2 * j, -INFINITY, INFINITY);

    if (result->base.status != HALA_OPTIM_CONVERGED
        && result->base.status != HALA_OPTIM_MAX_ITER)
        return HALA_ERR_CONVERGENCE;

    if (!result->base.reduced_costs)
        return HALA_OK;

    for (j = 0; j < model->n; ++j) {
        double rc = result->base.reduced_costs[j];
        hala_basis_status_t st = HALA_BASIS_FREE;

        if (result->basis.var_status)
            st = result->basis.var_status[j];
        else if (result->base.basis_status)
            st = (hala_basis_status_t)result->base.basis_status[j];

        if (st == HALA_BASIS_AT_LOWER)
            ranges_out[2 * j] = -rc;
        else if (st == HALA_BASIS_AT_UPPER)
            ranges_out[2 * j + 1] = -rc;
        else if (st == HALA_BASIS_FIXED) {
            ranges_out[2 * j] = 0.0;
            ranges_out[2 * j + 1] = 0.0;
        }
    }

    return HALA_OK;
}

hala_status_t hala_lp_sensitivity_rhs(const hala_lp_model_t*  model,
                                      const hala_lp_result_t* result,
                                      double*                 ranges_out)
{
    int64_t i;

    if (!model || !result || !ranges_out)
        return HALA_ERR_INVALID_ARG;

    for (i = 0; i < model->m; ++i)
        hala_lp_fill_range_pair_local(ranges_out + 2 * i, -INFINITY, INFINITY);

    if (result->base.status != HALA_OPTIM_CONVERGED
        && result->base.status != HALA_OPTIM_MAX_ITER)
        return HALA_ERR_CONVERGENCE;

    if (!result->row_activity)
        return HALA_OK;

    for (i = 0; i < model->m; ++i) {
        double activity = result->row_activity[i];
        hala_constraint_type_t ct = hala_lp_con_type_local(model, i);
        double bl = model->b_lower ? model->b_lower[i] : -INFINITY;
        double bu = model->b_upper ? model->b_upper[i] :  INFINITY;

        switch (ct) {
            case HALA_CONS_EQ:
                ranges_out[2 * i] = -(activity - bl);
                ranges_out[2 * i + 1] = 0.0;
                break;
            case HALA_CONS_LE:
                ranges_out[2 * i] = -INFINITY;
                ranges_out[2 * i + 1] = bu - activity;
                break;
            case HALA_CONS_GE:
                ranges_out[2 * i] = activity - bl;
                ranges_out[2 * i + 1] = INFINITY;
                break;
            case HALA_CONS_RANGE:
                ranges_out[2 * i] = activity - bl;
                ranges_out[2 * i + 1] = bu - activity;
                break;
        }
    }

    return HALA_OK;
}

static const char* hala_lp_name_or_local(const char* const* names,
                                         int64_t            idx,
                                         char*              buffer,
                                         size_t             buffer_size,
                                         char               prefix)
{
    if (names && names[idx] && names[idx][0] != '\0')
        return names[idx];

    snprintf(buffer, buffer_size, "%c%lld", prefix, (long long)idx);
    return buffer;
}

static int hala_lp_write_scalar_local(FILE* fp, double value)
{
    if (hala_lp_isinf_bits_local(value))
        return fprintf(fp, "%s", value < 0.0 ? "-inf" : HALA_LP_BOUND_INF_TOKEN);
    return fprintf(fp, "%.17g", value);
}

#if defined(_WIN32)
static wchar_t* hala_lp_utf8_to_wide_local(const char* text)
{
    int needed;
    wchar_t* wide;

    if (!text)
        return NULL;

    needed = MultiByteToWideChar(
            CP_UTF8,
            MB_ERR_INVALID_CHARS,
            text,
            -1,
            NULL,
            0);
    if (needed <= 0)
        return NULL;

    wide = (wchar_t*)hala_alloc((size_t)needed * sizeof(wchar_t));
    if (!wide)
        return NULL;

    if (MultiByteToWideChar(
                CP_UTF8,
                MB_ERR_INVALID_CHARS,
                text,
                -1,
                wide,
                needed) <= 0)
    {
        hala_free(wide);
        return NULL;
    }

    return wide;
}
#endif

static FILE* hala_lp_open_file_local(const char* filename, const char* mode)
{
#if defined(_WIN32)
    wchar_t* wide_filename;
    wchar_t* wide_mode;
    FILE* fp;

    if (!filename || !mode)
        return NULL;

    wide_filename = hala_lp_utf8_to_wide_local(filename);
    wide_mode = hala_lp_utf8_to_wide_local(mode);

    if (wide_filename && wide_mode) {
        fp = _wfopen(wide_filename, wide_mode);
        hala_free(wide_filename);
        hala_free(wide_mode);
        if (fp)
            return fp;
    } else {
        hala_free(wide_filename);
        hala_free(wide_mode);
    }
#endif

    return fopen(filename, mode);
}

static char* hala_lp_join_asset_path_local(const char* asset_root,
                                           const char* relative_path)
{
    const char* relative_start;
    size_t root_len;
    size_t relative_len;
    char* joined;
    size_t i;

    if (!asset_root || !relative_path)
        return NULL;

    root_len = strlen(asset_root);
    while (root_len > 0
           && (asset_root[root_len - 1] == '/' || asset_root[root_len - 1] == '\\'))
    {
        --root_len;
    }

    relative_start = relative_path;
    while (*relative_start == '/' || *relative_start == '\\')
        ++relative_start;
    relative_len = strlen(relative_start);

    joined = (char*)hala_alloc(root_len + 1U + relative_len + 1U);
    if (!joined)
        return NULL;

    if (root_len > 0)
        memcpy(joined, asset_root, root_len);
    joined[root_len] = '\0';

    if (relative_len == 0)
        return joined;

    joined[root_len] = '/';
    for (i = 0; i < relative_len; ++i) {
        char ch = relative_start[i];
        joined[root_len + 1U + i] = (ch == '\\') ? '/' : ch;
    }
    joined[root_len + 1U + relative_len] = '\0';
    return joined;
}

static hala_status_t hala_lp_read_text_file_local(const char* filename,
                                                  char**      out_data,
                                                  size_t*     out_len)
{
    FILE* fp;
    long file_size_long;
    size_t file_size;
    char* data;
    size_t read_count;

    if (!filename || !out_data)
        return HALA_ERR_NULL_PTR;

    *out_data = NULL;
    if (out_len)
        *out_len = 0U;

    fp = hala_lp_open_file_local(filename, "rb");
    if (!fp)
        return HALA_ERR_INVALID_ARG;

    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return HALA_ERR_INVALID_ARG;
    }

    file_size_long = ftell(fp);
    if (file_size_long < 0) {
        fclose(fp);
        return HALA_ERR_INVALID_ARG;
    }

    if (fseek(fp, 0, SEEK_SET) != 0) {
        fclose(fp);
        return HALA_ERR_INVALID_ARG;
    }

    file_size = (size_t)file_size_long;
    data = (char*)hala_alloc(file_size + 1U);
    if (!data) {
        fclose(fp);
        return HALA_ERR_ALLOC;
    }

    read_count = 0U;
    if (file_size > 0)
        read_count = fread(data, 1U, file_size, fp);
    fclose(fp);

    if (read_count != file_size) {
        hala_free(data);
        return HALA_ERR_INVALID_ARG;
    }

    data[file_size] = '\0';
    *out_data = data;
    if (out_len)
        *out_len = file_size;
    return HALA_OK;
}

static hala_status_t hala_lp_write_text_local(const char*            filename,
                                              const hala_lp_model_t* model,
                                              const char*            magic)
{
    FILE* fp;
    const hala_sparse_csr_t* csr = NULL;
    int64_t i;
    int64_t j;

    if (!filename || !model)
        return HALA_ERR_INVALID_ARG;

    fp = hala_lp_open_file_local(filename, "w");
    if (!fp)
        return HALA_ERR_INVALID_ARG;

    fprintf(fp, "%s\n", magic);
    fprintf(fp, "NVARS %lld\n", (long long)model->n);
    fprintf(fp, "NCONS %lld\n", (long long)model->m);
    fprintf(fp, "NAME %s\n", model->model_name ? model->model_name : HALA_LP_NAME_FALLBACK);
    fprintf(fp, "SENSE %s\n", model->sense == -1 ? "MAX" : "MIN");
    fprintf(fp, "OBJ_OFFSET %.17g\n", model->obj_offset);

    fprintf(fp, "VAR_NAMES");
    for (j = 0; j < model->n; ++j) {
        char buffer[64];
        fprintf(fp, " %s",
                hala_lp_name_or_local(model->var_names, j, buffer, sizeof(buffer), 'x'));
    }
    fprintf(fp, "\n");

    fprintf(fp, "CON_NAMES");
    for (i = 0; i < model->m; ++i) {
        char buffer[64];
        fprintf(fp, " %s",
                hala_lp_name_or_local(model->con_names, i, buffer, sizeof(buffer), 'c'));
    }
    fprintf(fp, "\n");

    fprintf(fp, "COST");
    for (j = 0; j < model->n; ++j)
        fprintf(fp, " %.17g", model->c ? model->c[j] : 0.0);
    fprintf(fp, "\n");

    fprintf(fp, "LOWER_BOUNDS");
    for (j = 0; j < model->n; ++j) {
        fprintf(fp, " ");
        hala_lp_write_scalar_local(fp, hala_lp_default_lb_local(model, j));
    }
    fprintf(fp, "\n");

    fprintf(fp, "UPPER_BOUNDS");
    for (j = 0; j < model->n; ++j) {
        fprintf(fp, " ");
        hala_lp_write_scalar_local(fp, hala_lp_default_ub_local(model, j));
    }
    fprintf(fp, "\n");

    if (model->A_sparse) {
        csr = model->A_sparse;
        fprintf(fp, "STORAGE_KIND %s\n", HALA_LP_SPARSE_CSR_STORAGE_KIND);

        fprintf(fp, "CSR_ROW_PTR");
        for (i = 0; i <= model->m; ++i)
            fprintf(fp, " %lld", (long long)csr->row_ptr[i]);
        fprintf(fp, "\n");

        fprintf(fp, "CSR_COL_IDX");
        for (i = 0; i < csr->nnz; ++i)
            fprintf(fp, " %lld", (long long)csr->col_idx[i]);
        fprintf(fp, "\n");

        fprintf(fp, "CSR_VALUES");
        for (i = 0; i < csr->nnz; ++i) {
            fprintf(fp, " ");
            hala_lp_write_scalar_local(fp, csr->values[i]);
        }
        fprintf(fp, "\n");
    }

    for (i = 0; i < model->m; ++i) {
        fprintf(fp, "ROW %lld ", (long long)i);
        switch (hala_lp_con_type_local(model, i)) {
            case HALA_CONS_EQ:    fprintf(fp, "EQ "); break;
            case HALA_CONS_LE:    fprintf(fp, "LE "); break;
            case HALA_CONS_GE:    fprintf(fp, "GE "); break;
            case HALA_CONS_RANGE: fprintf(fp, "RANGE "); break;
        }
        hala_lp_write_scalar_local(fp, model->b_lower ? model->b_lower[i] : -INFINITY);
        fprintf(fp, " ");
        hala_lp_write_scalar_local(fp, model->b_upper ? model->b_upper[i] : INFINITY);
        for (j = 0; j < model->n; ++j)
            fprintf(fp, " %.17g", hala_lp_get_coeff_local(model, i, j));
        fprintf(fp, "\n");
    }

    fprintf(fp, "END\n");
    fclose(fp);
    return HALA_OK;
}

static int hala_lp_string_ieq_local(const char* lhs, const char* rhs)
{
    unsigned char a;
    unsigned char b;

    if (!lhs || !rhs)
        return 0;

    while (*lhs && *rhs) {
        a = (unsigned char)tolower((unsigned char)*lhs);
        b = (unsigned char)tolower((unsigned char)*rhs);
        if (a != b)
            return 0;
        ++lhs;
        ++rhs;
    }

    return *lhs == '\0' && *rhs == '\0';
}

static int hala_lp_parse_double_local(const char* token, double* out)
{
    char* endptr;

    if (!token || !out)
        return 0;

    if (hala_lp_string_ieq_local(token, "inf")
        || hala_lp_string_ieq_local(token, "+inf"))
    {
        *out = INFINITY;
        return 1;
    }
    if (hala_lp_string_ieq_local(token, "-inf")) {
        *out = -INFINITY;
        return 1;
    }

    *out = strtod(token, &endptr);
    return endptr && *endptr == '\0';
}

static int hala_lp_parse_int64_local(const char* token, int64_t* out)
{
    char* endptr;
    long long value;

    if (!token || !out)
        return 0;

    value = strtoll(token, &endptr, 10);
    if (!endptr || *endptr != '\0')
        return 0;

    *out = (int64_t)value;
    return 1;
}

static int hala_lp_read_int64_vector_local(int64_t expected_count, int64_t* out)
{
    int64_t i;
    char* token;

    if (expected_count < 0 || (expected_count > 0 && !out))
        return 0;

    for (i = 0; i < expected_count; ++i) {
        token = strtok(NULL, " \t\r\n");
        if (!hala_lp_parse_int64_local(token, &out[i]))
            return 0;
    }

    return strtok(NULL, " \t\r\n") == NULL;
}

static int hala_lp_read_double_vector_local(int64_t expected_count, double* out)
{
    int64_t i;
    char* token;

    if (expected_count < 0 || (expected_count > 0 && !out))
        return 0;

    for (i = 0; i < expected_count; ++i) {
        token = strtok(NULL, " \t\r\n");
        if (!hala_lp_parse_double_local(token, &out[i]))
            return 0;
    }

    return strtok(NULL, " \t\r\n") == NULL;
}

static int hala_lp_read_name_vector_local(int64_t expected_count, const char** out)
{
    int64_t i;
    char* token;

    if (expected_count < 0 || (expected_count > 0 && !out))
        return 0;

    for (i = 0; i < expected_count; ++i) {
        token = strtok(NULL, " \t\r\n");
        if (!token)
            return 0;

        out[i] = hala_lp_dup_string_local(token);
        if (!out[i])
            return -1;
    }

    return strtok(NULL, " \t\r\n") == NULL;
}

static int hala_lp_sparse_payload_matches_dense_local(
        const hala_lp_model_t* model,
        const int64_t*         row_ptr,
        const int64_t*         col_idx,
        const double*          values,
        int64_t                nnz)
{
    int64_t i;
    int64_t j;

    if (!model || !model->A || !row_ptr || nnz < 0)
        return 0;
    if (nnz > 0 && (!col_idx || !values))
        return 0;

    if (row_ptr[0] != 0 || row_ptr[model->m] != nnz)
        return 0;

    for (i = 0; i < model->m; ++i) {
        int64_t start = row_ptr[i];
        int64_t stop = row_ptr[i + 1];
        int64_t prev_col = -1;
        int64_t k;

        if (start < 0 || stop < start || stop > nnz)
            return 0;

        for (k = start; k < stop; ++k) {
            if (col_idx[k] < 0 || col_idx[k] >= model->n)
                return 0;
            if (k > start && col_idx[k] <= prev_col)
                return 0;
            prev_col = col_idx[k];
        }

        for (j = 0; j < model->n; ++j) {
            double sparse_value = 0.0;

            for (k = start; k < stop; ++k) {
                if (col_idx[k] == j) {
                    sparse_value = values[k];
                    break;
                }
            }

            if (fabs(model->A[i * model->n + j] - sparse_value) > 1e-12)
                return 0;
        }
    }

    return 1;
}

static int hala_lp_adopt_sparse_payload_local(hala_lp_model_t* model,
                                              const int64_t*   row_ptr,
                                              const int64_t*   col_idx,
                                              const double*    values,
                                              int64_t          nnz)
{
    hala_sparse_csr_t* csr;

    if (!model || !row_ptr || nnz < 0)
        return 0;
    if (nnz > 0 && (!col_idx || !values))
        return 0;

    csr = hala_sparse_csr_create(model->m, model->n, nnz);
    if (!csr)
        return 0;

    memcpy(csr->row_ptr, row_ptr, (size_t)(model->m + 1) * sizeof(int64_t));
    if (nnz > 0) {
        memcpy(csr->col_idx, col_idx, (size_t)nnz * sizeof(int64_t));
        memcpy(csr->values, values, (size_t)nnz * sizeof(double));
    }

    hala_free(model->A);
    model->A = NULL;
    if (model->A_sparse)
        hala_sparse_csr_free(model->A_sparse);
    model->A_sparse = csr;
    return 1;
}

static hala_status_t hala_lp_read_text_local(const char*        filename,
                                             hala_lp_model_t**  model_out,
                                             const char*        expected_magic)
{
    FILE* fp;
    char line[HALA_LP_TEXT_LINE_MAX];
    hala_lp_model_t* model = NULL;
    char* pending_name = NULL;
    char storage_kind[32];
    int use_sparse_storage = 0;
    int64_t n = -1;
    int64_t m = -1;
    int64_t sparse_nnz = -1;
    int64_t* sparse_row_ptr = NULL;
    int64_t* sparse_col_idx = NULL;
    double* sparse_values = NULL;
    int32_t pending_sense = 1;
    int seen_cost = 0;
    int seen_lower_bounds = 0;
    int seen_upper_bounds = 0;

    if (!filename || !model_out)
        return HALA_ERR_INVALID_ARG;

    *model_out = NULL;
    fp = hala_lp_open_file_local(filename, "r");
    if (!fp)
        return HALA_ERR_INVALID_ARG;

    if (!fgets(line, sizeof(line), fp)) {
        fclose(fp);
        return HALA_ERR_INVALID_ARG;
    }

    {
        char* nl = strpbrk(line, "\r\n");
        if (nl)
            *nl = '\0';
    }
    if (!hala_lp_string_ieq_local(line, expected_magic)) {
        fclose(fp);
        return HALA_ERR_INVALID_ARG;
    }

    while (fgets(line, sizeof(line), fp)) {
        char* token;

        token = strtok(line, " \t\r\n");
        if (!token)
            continue;

        if (strcmp(token, "END") == 0)
            break;

        if (strcmp(token, "NAME") == 0) {
            char* name = strtok(NULL, "\r\n");
            hala_free(pending_name);
            while (name && isspace((unsigned char)*name))
                ++name;
            pending_name = hala_lp_dup_string_local(name);
            if (model)
                model->model_name = hala_lp_dup_string_local(name);
            continue;
        }

        if (strcmp(token, "SENSE") == 0) {
            char* sense = strtok(NULL, " \t\r\n");
            if (!sense
                || strtok(NULL, " \t\r\n") != NULL
                || (!hala_lp_string_ieq_local(sense, "MIN")
                    && !hala_lp_string_ieq_local(sense, "MAX")))
            {
                hala_lp_model_free(model);
                hala_free(pending_name);
                hala_free(sparse_row_ptr);
                hala_free(sparse_col_idx);
                hala_free(sparse_values);
                fclose(fp);
                return HALA_ERR_INVALID_ARG;
            }
            pending_sense = hala_lp_string_ieq_local(sense, "MAX") ? -1 : 1;
            if (model)
                model->sense = pending_sense;
            continue;
        }

        if (strcmp(token, "NVARS") == 0) {
            char* value = strtok(NULL, " \t\r\n");
            if (!value
                || strtok(NULL, " \t\r\n") != NULL
                || !hala_lp_parse_int64_local(value, &n))
            {
                hala_lp_model_free(model);
                hala_free(pending_name);
                hala_free(sparse_row_ptr);
                hala_free(sparse_col_idx);
                hala_free(sparse_values);
                fclose(fp);
                return HALA_ERR_INVALID_ARG;
            }
        } else if (strcmp(token, "NCONS") == 0) {
            char* value = strtok(NULL, " \t\r\n");
            if (!value
                || strtok(NULL, " \t\r\n") != NULL
                || !hala_lp_parse_int64_local(value, &m))
            {
                hala_lp_model_free(model);
                hala_free(pending_name);
                hala_free(sparse_row_ptr);
                hala_free(sparse_col_idx);
                hala_free(sparse_values);
                fclose(fp);
                return HALA_ERR_INVALID_ARG;
            }
        }

        if (n >= 0 && m >= 0 && !model) {
            int64_t i;

            if (n <= 0 || m < 0) {
                hala_free(pending_name);
                hala_free(sparse_row_ptr);
                hala_free(sparse_col_idx);
                hala_free(sparse_values);
                fclose(fp);
                return HALA_ERR_INVALID_ARG;
            }

            model = hala_lp_model_create(n, m);
            if (!model) {
                hala_free(pending_name);
                fclose(fp);
                return HALA_ERR_ALLOC;
            }
            model->sense = pending_sense;
            if (pending_name)
                model->model_name = hala_lp_dup_string_local(pending_name);
            for (i = 0; i < model->m; ++i) {
                model->b_lower[i] = NAN;
                model->b_upper[i] = NAN;
            }
        }

        if (!model)
            continue;

        if (strcmp(token, "OBJ_OFFSET") == 0) {
            char* value = strtok(NULL, " \t\r\n");
            if (!value || !hala_lp_parse_double_local(value, &model->obj_offset)) {
                hala_lp_model_free(model);
                hala_free(pending_name);
                hala_free(sparse_row_ptr);
                hala_free(sparse_col_idx);
                hala_free(sparse_values);
                fclose(fp);
                return HALA_ERR_INVALID_ARG;
            }
        } else if (strcmp(token, "VAR_NAMES") == 0) {
            int name_status;

            model->var_names = (const char**)hala_calloc((size_t)model->n, sizeof(char*));
            if (!model->var_names) {
                hala_lp_model_free(model);
                hala_free(pending_name);
                hala_free(sparse_row_ptr);
                hala_free(sparse_col_idx);
                hala_free(sparse_values);
                fclose(fp);
                return HALA_ERR_ALLOC;
            }
            name_status = hala_lp_read_name_vector_local(model->n, model->var_names);
            if (name_status <= 0) {
                hala_lp_model_free(model);
                hala_free(pending_name);
                hala_free(sparse_row_ptr);
                hala_free(sparse_col_idx);
                hala_free(sparse_values);
                fclose(fp);
                return name_status < 0 ? HALA_ERR_ALLOC : HALA_ERR_INVALID_ARG;
            }
        } else if (strcmp(token, "CON_NAMES") == 0) {
            int name_status;

            if (model->m > 0) {
                model->con_names = (const char**)hala_calloc((size_t)model->m, sizeof(char*));
                if (!model->con_names) {
                    hala_lp_model_free(model);
                    hala_free(pending_name);
                    hala_free(sparse_row_ptr);
                    hala_free(sparse_col_idx);
                    hala_free(sparse_values);
                    fclose(fp);
                    return HALA_ERR_ALLOC;
                }
                name_status = hala_lp_read_name_vector_local(model->m, model->con_names);
                if (name_status <= 0) {
                    hala_lp_model_free(model);
                    hala_free(pending_name);
                    hala_free(sparse_row_ptr);
                    hala_free(sparse_col_idx);
                    hala_free(sparse_values);
                    fclose(fp);
                    return name_status < 0 ? HALA_ERR_ALLOC : HALA_ERR_INVALID_ARG;
                }
            } else if (strtok(NULL, " \t\r\n") != NULL) {
                hala_lp_model_free(model);
                hala_free(pending_name);
                hala_free(sparse_row_ptr);
                hala_free(sparse_col_idx);
                hala_free(sparse_values);
                fclose(fp);
                return HALA_ERR_INVALID_ARG;
            }
        } else if (strcmp(token, "COST") == 0) {
            if (!hala_lp_read_double_vector_local(model->n, model->c)) {
                hala_lp_model_free(model);
                hala_free(pending_name);
                hala_free(sparse_row_ptr);
                hala_free(sparse_col_idx);
                hala_free(sparse_values);
                fclose(fp);
                return HALA_ERR_INVALID_ARG;
            }
            seen_cost = 1;
        } else if (strcmp(token, "LOWER_BOUNDS") == 0) {
            if (!hala_lp_read_double_vector_local(model->n, model->lb)) {
                hala_lp_model_free(model);
                hala_free(pending_name);
                hala_free(sparse_row_ptr);
                hala_free(sparse_col_idx);
                hala_free(sparse_values);
                fclose(fp);
                return HALA_ERR_INVALID_ARG;
            }
            seen_lower_bounds = 1;
        } else if (strcmp(token, "UPPER_BOUNDS") == 0) {
            if (!hala_lp_read_double_vector_local(model->n, model->ub)) {
                hala_lp_model_free(model);
                hala_free(pending_name);
                hala_free(sparse_row_ptr);
                hala_free(sparse_col_idx);
                hala_free(sparse_values);
                fclose(fp);
                return HALA_ERR_INVALID_ARG;
            }
            seen_upper_bounds = 1;
        } else if (strcmp(token, "STORAGE_KIND") == 0) {
            char* value = strtok(NULL, " \t\r\n");

            if (!value || strtok(NULL, " \t\r\n") != NULL) {
                hala_lp_model_free(model);
                hala_free(pending_name);
                hala_free(sparse_row_ptr);
                hala_free(sparse_col_idx);
                hala_free(sparse_values);
                fclose(fp);
                return HALA_ERR_INVALID_ARG;
            }

            strncpy(storage_kind, value, sizeof(storage_kind) - 1U);
            storage_kind[sizeof(storage_kind) - 1U] = '\0';
            use_sparse_storage =
                    hala_lp_string_ieq_local(storage_kind, HALA_LP_SPARSE_CSR_STORAGE_KIND);
            if (!use_sparse_storage
                && !hala_lp_string_ieq_local(storage_kind, "dense_row_major"))
            {
                hala_lp_model_free(model);
                hala_free(pending_name);
                hala_free(sparse_row_ptr);
                hala_free(sparse_col_idx);
                hala_free(sparse_values);
                fclose(fp);
                return HALA_ERR_INVALID_ARG;
            }
        } else if (strcmp(token, "CSR_ROW_PTR") == 0) {
            hala_free(sparse_row_ptr);
            sparse_row_ptr = (int64_t*)hala_alloc((size_t)(model->m + 1) * sizeof(int64_t));
            if (!sparse_row_ptr
                || !hala_lp_read_int64_vector_local(model->m + 1, sparse_row_ptr))
            {
                hala_lp_model_free(model);
                hala_free(pending_name);
                hala_free(sparse_row_ptr);
                hala_free(sparse_col_idx);
                hala_free(sparse_values);
                fclose(fp);
                return HALA_ERR_INVALID_ARG;
            }
            sparse_nnz = sparse_row_ptr[model->m];
            if (sparse_nnz < 0) {
                hala_lp_model_free(model);
                hala_free(pending_name);
                hala_free(sparse_row_ptr);
                hala_free(sparse_col_idx);
                hala_free(sparse_values);
                fclose(fp);
                return HALA_ERR_INVALID_ARG;
            }
        } else if (strcmp(token, "CSR_COL_IDX") == 0) {
            hala_free(sparse_col_idx);
            if (sparse_nnz < 0) {
                hala_lp_model_free(model);
                hala_free(pending_name);
                hala_free(sparse_row_ptr);
                hala_free(sparse_values);
                fclose(fp);
                return HALA_ERR_INVALID_ARG;
            }
            sparse_col_idx = (int64_t*)hala_alloc((size_t)sparse_nnz * sizeof(int64_t));
            if ((sparse_nnz > 0 && !sparse_col_idx)
                || !hala_lp_read_int64_vector_local(sparse_nnz, sparse_col_idx))
            {
                hala_lp_model_free(model);
                hala_free(pending_name);
                hala_free(sparse_row_ptr);
                hala_free(sparse_col_idx);
                hala_free(sparse_values);
                fclose(fp);
                return HALA_ERR_INVALID_ARG;
            }
        } else if (strcmp(token, "CSR_VALUES") == 0) {
            hala_free(sparse_values);
            if (sparse_nnz < 0) {
                hala_lp_model_free(model);
                hala_free(pending_name);
                hala_free(sparse_row_ptr);
                hala_free(sparse_col_idx);
                fclose(fp);
                return HALA_ERR_INVALID_ARG;
            }
            sparse_values = (double*)hala_alloc((size_t)sparse_nnz * sizeof(double));
            if ((sparse_nnz > 0 && !sparse_values)
                || !hala_lp_read_double_vector_local(sparse_nnz, sparse_values))
            {
                hala_lp_model_free(model);
                hala_free(pending_name);
                hala_free(sparse_row_ptr);
                hala_free(sparse_col_idx);
                hala_free(sparse_values);
                fclose(fp);
                return HALA_ERR_INVALID_ARG;
            }
        } else if (strcmp(token, "ROW") == 0) {
            char* value = strtok(NULL, " \t\r\n");
            char* type = strtok(NULL, " \t\r\n");
            char* bl_token = strtok(NULL, " \t\r\n");
            char* bu_token = strtok(NULL, " \t\r\n");
            int64_t row;
            int64_t j;

            if (!value || !type || !bl_token || !bu_token) {
                hala_lp_model_free(model);
                hala_free(pending_name);
                hala_free(sparse_row_ptr);
                hala_free(sparse_col_idx);
                hala_free(sparse_values);
                fclose(fp);
                return HALA_ERR_INVALID_ARG;
            }

            row = (int64_t)strtoll(value, NULL, 10);
            if (row < 0 || row >= model->m) {
                hala_lp_model_free(model);
                hala_free(pending_name);
                hala_free(sparse_row_ptr);
                hala_free(sparse_col_idx);
                hala_free(sparse_values);
                fclose(fp);
                return HALA_ERR_INVALID_ARG;
            }

            if (!hala_lp_has_nan_local(model->b_lower[row])
                || !hala_lp_has_nan_local(model->b_upper[row]))
            {
                hala_lp_model_free(model);
                hala_free(pending_name);
                hala_free(sparse_row_ptr);
                hala_free(sparse_col_idx);
                hala_free(sparse_values);
                fclose(fp);
                return HALA_ERR_INVALID_ARG;
            }

            if (!hala_lp_parse_double_local(bl_token, &model->b_lower[row])
                || !hala_lp_parse_double_local(bu_token, &model->b_upper[row]))
            {
                hala_lp_model_free(model);
                hala_free(pending_name);
                hala_free(sparse_row_ptr);
                hala_free(sparse_col_idx);
                hala_free(sparse_values);
                fclose(fp);
                return HALA_ERR_INVALID_ARG;
            }

            if (hala_lp_string_ieq_local(type, "EQ"))
                model->con_types[row] = HALA_CONS_EQ;
            else if (hala_lp_string_ieq_local(type, "LE"))
                model->con_types[row] = HALA_CONS_LE;
            else if (hala_lp_string_ieq_local(type, "GE"))
                model->con_types[row] = HALA_CONS_GE;
            else if (hala_lp_string_ieq_local(type, "RANGE"))
                model->con_types[row] = HALA_CONS_RANGE;
            else {
                hala_lp_model_free(model);
                hala_free(pending_name);
                hala_free(sparse_row_ptr);
                hala_free(sparse_col_idx);
                hala_free(sparse_values);
                fclose(fp);
                return HALA_ERR_INVALID_ARG;
            }

            for (j = 0; j < model->n; ++j) {
                char* coeff = strtok(NULL, " \t\r\n");
                if (!coeff || !hala_lp_parse_double_local(
                        coeff, &model->A[row * model->n + j]))
                {
                    hala_lp_model_free(model);
                    hala_free(pending_name);
                    hala_free(sparse_row_ptr);
                    hala_free(sparse_col_idx);
                    hala_free(sparse_values);
                    fclose(fp);
                    return HALA_ERR_INVALID_ARG;
                }
            }
            if (strtok(NULL, " \t\r\n") != NULL) {
                hala_lp_model_free(model);
                hala_free(pending_name);
                hala_free(sparse_row_ptr);
                hala_free(sparse_col_idx);
                hala_free(sparse_values);
                fclose(fp);
                return HALA_ERR_INVALID_ARG;
            }
        } else {
            hala_lp_model_free(model);
            hala_free(pending_name);
            hala_free(sparse_row_ptr);
            hala_free(sparse_col_idx);
            hala_free(sparse_values);
            fclose(fp);
            return HALA_ERR_INVALID_ARG;
        }
    }

    fclose(fp);

    if (!model) {
        hala_free(pending_name);
        hala_free(sparse_row_ptr);
        hala_free(sparse_col_idx);
        hala_free(sparse_values);
        return HALA_ERR_INVALID_ARG;
    }

    if (!seen_cost || !seen_lower_bounds || !seen_upper_bounds) {
        hala_lp_model_free(model);
        hala_free(pending_name);
        hala_free(sparse_row_ptr);
        hala_free(sparse_col_idx);
        hala_free(sparse_values);
        return HALA_ERR_INVALID_ARG;
    }

    {
        int64_t i;
        for (i = 0; i < model->m; ++i) {
            if (hala_lp_has_nan_local(model->b_lower[i])
                || hala_lp_has_nan_local(model->b_upper[i]))
            {
                hala_lp_model_free(model);
                hala_free(pending_name);
                hala_free(sparse_row_ptr);
                hala_free(sparse_col_idx);
                hala_free(sparse_values);
                return HALA_ERR_INVALID_ARG;
            }
        }
    }

    if (use_sparse_storage && model->m > 0) {
        if (!sparse_row_ptr
            || (sparse_nnz > 0 && (!sparse_col_idx || !sparse_values))
            || !hala_lp_sparse_payload_matches_dense_local(
                    model, sparse_row_ptr, sparse_col_idx, sparse_values, sparse_nnz)
            || !hala_lp_adopt_sparse_payload_local(
                    model, sparse_row_ptr, sparse_col_idx, sparse_values, sparse_nnz))
        {
            hala_lp_model_free(model);
            hala_free(pending_name);
            hala_free(sparse_row_ptr);
            hala_free(sparse_col_idx);
            hala_free(sparse_values);
            return HALA_ERR_INVALID_ARG;
        }
    }

    hala_free(pending_name);
    hala_free(sparse_row_ptr);
    hala_free(sparse_col_idx);
    hala_free(sparse_values);
    *model_out = model;
    return HALA_OK;
}

hala_status_t hala_lp_write_mps(const char*            filename,
                                const hala_lp_model_t* model)
{
    return hala_lp_write_text_local(filename, model, HALA_MPS_TEXT_MAGIC);
}

hala_status_t hala_lp_read_mps(const char*        filename,
                               hala_lp_model_t**  model_out)
{
    return hala_lp_read_text_local(filename, model_out, HALA_MPS_TEXT_MAGIC);
}

hala_status_t hala_lp_write_lp_format(const char*            filename,
                                      const hala_lp_model_t* model)
{
    return hala_lp_write_text_local(filename, model, HALA_LP_TEXT_MAGIC);
}

hala_status_t hala_lp_read_lp_format(const char*        filename,
                                     hala_lp_model_t**  model_out)
{
    return hala_lp_read_text_local(filename, model_out, HALA_LP_TEXT_MAGIC);
}

hala_status_t hala_lp_load_checked_in_asset_text_by_relative_path(
        const char* asset_root,
        const char* relative_path,
        char**      out_data,
        size_t*     out_len)
{
    char* path;
    hala_status_t status;

    if (!asset_root || !relative_path || !out_data)
        return HALA_ERR_NULL_PTR;

    path = hala_lp_join_asset_path_local(asset_root, relative_path);
    if (!path)
        return HALA_ERR_ALLOC;

    status = hala_lp_read_text_file_local(path, out_data, out_len);
    hala_free(path);
    return status;
}
