#define HALA_BUILDING
#include "../include/hala_ode_system.h"
#include "../include/hala_memory.h"
#include "../tests/hala_test.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int32_t calls;
    int32_t last_event_idx;
    int32_t last_direction;
    int32_t last_terminal;
    int64_t last_n_vars;
} s_event_state_t;

static double s_crossing_event(double t, const double* y, int64_t n, void* ctx) {
    (void)ctx;
    if (!y || n <= 0) return t;
    return y[0] - t;
}

static hala_status_t s_on_event(
    const hala_ode_event_record_t* record, int64_t n_vars, void* user_ctx) {
    s_event_state_t* state = (s_event_state_t*)user_ctx;
    if (!record || !state) return HALA_ERR_NULL_PTR;
    state->calls++;
    state->last_event_idx = record->event_idx;
    state->last_direction = record->direction;
    state->last_terminal = record->is_terminal ? 1 : 0;
    state->last_n_vars = n_vars;
    return HALA_OK;
}

static void s_linear_rhs(double t, const double* y, double* dydt, int64_t n, void* ctx) {
    (void)ctx;
    for (int64_t i = 0; i < n; i++) {
        dydt[i] = y ? (y[i] - t) : -t;
    }
}

static void s_diagonal_jacobian(double t, const double* y, double* jac, int64_t n, void* ctx) {
    (void)t;
    (void)y;
    (void)ctx;
    for (int64_t i = 0; i < n; i++) {
        for (int64_t j = 0; j < n; j++) {
            jac[i * n + j] = i == j ? 1.0 : 0.0;
        }
    }
}

static void s_identity_mass(double t, double* mass, int64_t n, void* ctx) {
    (void)t;
    (void)ctx;
    for (int64_t i = 0; i < n; i++) {
        for (int64_t j = 0; j < n; j++) {
            mass[i * n + j] = i == j ? 1.0 : 0.0;
        }
    }
}

static void s_index1_dae_rhs(double t, const double* y, double* dydt, int64_t n, void* ctx) {
    (void)t;
    (void)ctx;
    if (!dydt || n <= 0) return;

    for (int64_t i = 0; i < n; i++) {
        dydt[i] = 0.0;
    }

    if (!y || n < 2) return;

    dydt[0] = -y[0];
    dydt[1] = y[0] + y[1] - 1.0;
}

static void s_index1_dae_mass(double t, double* mass, int64_t n, void* ctx) {
    (void)t;
    (void)ctx;
    if (!mass || n <= 0) return;

    for (int64_t i = 0; i < n; i++) {
        for (int64_t j = 0; j < n; j++) {
            mass[i * n + j] = 0.0;
        }
    }

    if (n >= 1) {
        mass[0] = 1.0;
    }
}

TEST(stepper_assets_cover_core_solvers) {
    const hala_ode_stepper_asset_t* dopri = hala_ode_stepper_asset_for_solver(HALA_SOLVER_DOPRI5);
    const hala_ode_stepper_asset_t* radau = hala_ode_stepper_asset_for_solver(HALA_SOLVER_RADAU);

    ASSERT_TRUE(hala_ode_stepper_asset_count() >= 10);
    ASSERT_TRUE(hala_ode_stepper_asset_at(-1) == NULL);
    ASSERT_TRUE(hala_ode_stepper_asset_at(hala_ode_stepper_asset_count()) == NULL);

    ASSERT_NOT_NULL(dopri);
    ASSERT_TRUE(strcmp(dopri->name, "dopri5") == 0);
    ASSERT_EQ(dopri->order, 5);
    ASSERT_EQ(dopri->embedded_order, 4);
    ASSERT_TRUE(dopri->adaptive);
    ASSERT_TRUE(dopri->supports_dense_output);

    ASSERT_NOT_NULL(radau);
    ASSERT_TRUE(radau->implicit);
    ASSERT_TRUE(radau->supports_stiff);
    ASSERT_TRUE(radau->supports_dae);
    PASS();
}

TEST(system_object_captures_foundation_contract) {
    hala_ode_system_t sys;
    hala_ode_config_t cfg;
    hala_ode_system_object_t obj;
    hala_ode_sparsity_t sparsity;
    int64_t row_idx[3] = {0, 1, 2};
    int64_t col_idx[3] = {0, 1, 2};

    memset(&sys, 0, sizeof(sys));
    memset(&cfg, 0, sizeof(cfg));
    memset(&obj, 0, sizeof(obj));
    memset(&sparsity, 0, sizeof(sparsity));

    sparsity.nnz = 3;
    sparsity.row_idx = row_idx;
    sparsity.col_idx = col_idx;

    sys.n_vars = 3;
    sys.rhs = s_linear_rhs;
    sys.jacobian = s_diagonal_jacobian;
    sys.mass = s_identity_mass;
    sys.n_events = 2;
    sys.n_params = 1;
    sys.type = HALA_ODE_DAE_INDEX1;
    sys.is_autonomous = true;
    sys.sparsity_pattern = &sparsity;
    strcpy(sys.name, "reactor_model");

    cfg.solver = HALA_SOLVER_RADAU;
    cfg.rtol = 1.0e-6;
    cfg.atol = 1.0e-9;
    cfg.max_steps = 4096;
    cfg.h0 = 0.0;
    cfg.h_min = 1.0e-12;
    cfg.h_max = 10.0;
    cfg.dense_output = true;

    ASSERT_EQ(hala_ode_system_object_init(&obj, &sys, &cfg), HALA_OK);
    ASSERT_EQ(hala_ode_system_object_validate(&obj), HALA_OK);
    ASSERT_EQ(obj.schema_version, HALA_ODE_SYSTEM_OBJECT_SCHEMA_VERSION);
    ASSERT_TRUE(strcmp(obj.system_name, "reactor_model") == 0);
    ASSERT_TRUE(strcmp(obj.stepper_name, "radau") == 0);
    ASSERT_TRUE(strcmp(obj.version_tag, "hala.ode.foundation.v1") == 0);
    ASSERT_EQ(obj.solver, HALA_SOLVER_RADAU);
    ASSERT_EQ(obj.system_type, HALA_ODE_DAE_INDEX1);
    ASSERT_EQ_I64(obj.n_vars, 3);
    ASSERT_EQ(obj.n_events, 2);
    ASSERT_EQ(obj.n_params, 1);
    ASSERT_EQ_I64(obj.max_steps, 4096);
    ASSERT_TRUE(obj.has_rhs);
    ASSERT_TRUE(obj.has_jacobian);
    ASSERT_TRUE(obj.has_mass);
    ASSERT_TRUE(obj.has_sparsity);
    ASSERT_TRUE(obj.is_autonomous);
    ASSERT_TRUE(obj.dense_output);
    ASSERT_TRUE(obj.stepper_implicit);
    ASSERT_TRUE(obj.stepper_supports_dense_output);
    ASSERT_TRUE(obj.stepper_supports_dae);
    PASS();
}

TEST(system_object_rejects_incompatible_solver_binding) {
    hala_ode_system_t sys;
    hala_ode_config_t cfg;
    hala_ode_system_object_t obj;

    memset(&sys, 0, sizeof(sys));
    memset(&cfg, 0, sizeof(cfg));
    memset(&obj, 0, sizeof(obj));

    sys.n_vars = 2;
    sys.rhs = s_linear_rhs;
    sys.mass = s_identity_mass;
    sys.type = HALA_ODE_DAE_INDEX1;

    cfg.solver = HALA_SOLVER_RK4;
    cfg.rtol = 1.0e-6;
    cfg.atol = 1.0e-9;
    cfg.max_steps = 64;
    cfg.h0 = 0.0;
    cfg.h_min = 1.0e-12;
    cfg.h_max = 1.0;

    ASSERT_EQ(hala_ode_system_object_init(&obj, &sys, &cfg), HALA_ERR_INVALID_ARG);

    cfg.solver = HALA_SOLVER_RADAU;
    ASSERT_EQ(hala_ode_system_object_init(&obj, &sys, &cfg), HALA_OK);
    obj.stepper_name[0] = '\0';
    ASSERT_EQ(hala_ode_system_object_validate(&obj), HALA_ERR_INVALID_ARG);
    PASS();
}

TEST(event_hooks_bind_fire_and_apply_config) {
    hala_ode_event_hook_t hook;
    hala_ode_event_record_t record;
    hala_ode_system_t sys;
    hala_ode_config_t cfg;
    s_event_state_t state;

    memset(&hook, 0, sizeof(hook));
    memset(&record, 0, sizeof(record));
    memset(&sys, 0, sizeof(sys));
    memset(&cfg, 0, sizeof(cfg));
    memset(&state, 0, sizeof(state));

    ASSERT_EQ(
        hala_ode_event_hook_init(&hook, "crossing", s_crossing_event, s_on_event, &state, 1, true),
        HALA_OK);
    ASSERT_EQ(
        hala_ode_event_hook_init(&hook, "bad", s_crossing_event, s_on_event, &state, 2, false),
        HALA_ERR_INVALID_ARG);

    record.t_event = 1.25;
    record.y_event[0] = 1.25;
    record.event_idx = 3;
    record.direction = 1;
    record.is_terminal = true;

    ASSERT_EQ(hala_ode_event_hook_fire(&hook, &record, 4), HALA_OK);
    ASSERT_EQ(state.calls, 1);
    ASSERT_EQ(state.last_event_idx, 3);
    ASSERT_EQ(state.last_direction, 1);
    ASSERT_EQ(state.last_terminal, 1);
    ASSERT_EQ_I64(state.last_n_vars, 4);

    ASSERT_EQ(hala_ode_system_bind_event_hooks(&sys, &hook, 1), HALA_OK);
    ASSERT_EQ(sys.n_events, 1);
    ASSERT_TRUE(sys.events != NULL);
    ASSERT_TRUE(sys.events[0] == s_crossing_event);

    ASSERT_EQ(hala_ode_event_hooks_apply_config(&hook, 1, &cfg), HALA_OK);
    ASSERT_TRUE(cfg.event_terminal[0]);
    ASSERT_EQ(cfg.event_direction[0], 1);
    ASSERT_FALSE(cfg.event_terminal[1]);
    ASSERT_EQ(cfg.event_direction[1], 0);

    hala_free(sys.events);
    PASS();
}

TEST(event_hook_binding_flows_through_shared_memory_stats) {
    hala_ode_event_hook_t hook;
    hala_ode_system_t sys;
    int32_t n_bound = 0;
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;

    memset(&hook, 0, sizeof(hook));
    memset(&sys, 0, sizeof(sys));

    ASSERT_EQ(
        hala_ode_event_hook_init(&hook, "crossing", s_crossing_event, s_on_event, NULL, 1, true),
        HALA_OK);

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    ASSERT_EQ(hala_ode_system_bind_event_hooks(&sys, &hook, 1), HALA_OK);
    ASSERT_EQ(sys.n_events, 1);
    ASSERT_TRUE(sys.events != NULL);
    ASSERT_TRUE(hala_ode_system_bound_event_hooks(&sys, &n_bound) != NULL);
    ASSERT_EQ(n_bound, 1);

    during = hala_mem_get_stats();
    ASSERT_TRUE(during.alloc_count > before.alloc_count);
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.peak_bytes >= during.bytes_allocated);

    ASSERT_EQ(hala_ode_system_bind_event_hooks(&sys, NULL, 0), HALA_OK);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    PASS();
}

TEST(root_location_record_and_jump_state_package_capture_event_archives) {
    hala_ode_system_t sys;
    hala_ode_config_t cfg;
    hala_ode_solution_t* sol;
    hala_ode_root_location_record_t record;
    hala_ode_jump_state_package_t package;
    const double t_samples[3] = {0.0, 0.5, 1.0};
    const double y_samples[3] = {1.0, 0.5, 0.25};
    int64_t t_shape[1] = {3};
    int64_t y_shape[2] = {3, 1};
    const double* event_times;
    const int32_t* event_indices;
    const int32_t* event_directions;
    const double* bracket_t_left;
    const double* bracket_t_right;
    const double* bracket_g_left;
    const double* bracket_g_right;
    const double* root_residuals;
    const int32_t* locate_iterations;
    const double* locate_tolerances;
    const int32_t* locate_methods;
    const uint8_t* converged_flags;
    const uint8_t* terminal_flags;
    const double* state_before;
    const double* state_at_event;
    const double* state_after;

    memset(&sys, 0, sizeof(sys));
    memset(&cfg, 0, sizeof(cfg));
    memset(&record, 0, sizeof(record));
    memset(&package, 0, sizeof(package));

    sys.n_vars = 1;
    sys.rhs = s_linear_rhs;
    sys.type = HALA_ODE_EXPLICIT;
    strcpy(sys.name, "event_archive_case");

    cfg.solver = HALA_SOLVER_DOPRI5;
    cfg.rtol = 1.0e-6;
    cfg.atol = 1.0e-9;

    sol = hala_ode_solution_create();
    ASSERT_NOT_NULL(sol);
    sol->system = &sys;
    sol->config = &cfg;
    sol->status = HALA_ODE_SUCCESS;
    sol->trajectory.t_data = hala_array_from_data(t_samples, 1, t_shape, HALA_F64);
    sol->trajectory.y_data = hala_array_from_data(y_samples, 2, y_shape, HALA_F64);
    sol->trajectory.n_steps = 3;
    sol->trajectory.capacity = 3;
    sol->events = (hala_ode_event_record_t*)hala_calloc(1, sizeof(hala_ode_event_record_t));
    ASSERT_NOT_NULL(sol->trajectory.t_data);
    ASSERT_NOT_NULL(sol->trajectory.y_data);
    ASSERT_NOT_NULL(sol->events);
    sol->n_events_found = 1;
    sol->events[0].t_event = 0.75;
    sol->events[0].y_event[0] = 0.375;
    sol->events[0].captured_n_vars = 1;
    sol->events[0].bracket_t_left = 0.5;
    sol->events[0].bracket_t_right = 1.0;
    sol->events[0].bracket_g_left = 0.125;
    sol->events[0].bracket_g_right = -0.125;
    sol->events[0].g_event = 0.0;
    sol->events[0].locate_iterations = 5;
    sol->events[0].locate_tolerance = 1.0e-12;
    sol->events[0].locate_method = HALA_ODE_EVENT_LOCATE_BRENT;
    sol->events[0].locate_converged = true;
    sol->events[0].event_idx = 2;
    sol->events[0].direction = -1;
    sol->events[0].is_terminal = false;

    ASSERT_EQ(hala_ode_root_location_record_build(&record, sol), HALA_OK);
    ASSERT_EQ_I64(record.n_records, 1);
    ASSERT_EQ_I64(record.terminal_record_count, 0);
    ASSERT_EQ_I64(record.converged_record_count, 1);
    ASSERT_EQ(record.first_terminal_index, -1);
    ASSERT_FALSE(record.has_terminal_event);
    ASSERT_TRUE(record.all_records_converged);
    ASSERT_EQ(record.max_locate_iterations, 100);
    ASSERT_NEAR(record.first_event_time, 0.75, 1e-15);
    ASSERT_NEAR(record.last_event_time, 0.75, 1e-15);
    ASSERT_TRUE(strcmp(record.interpolation_mode, "linear_state_interp") == 0);
    ASSERT_TRUE(strcmp(record.system_name, "event_archive_case") == 0);
    ASSERT_TRUE(strcmp(record.version_tag, "hala.ode.root-location-record.v1") == 0);
    ASSERT_NOT_NULL(record.event_times);
    ASSERT_NOT_NULL(record.event_indices);
    ASSERT_NOT_NULL(record.event_directions);
    ASSERT_NOT_NULL(record.terminal_flags);
    ASSERT_NOT_NULL(record.bracket_t_left);
    ASSERT_NOT_NULL(record.bracket_t_right);
    ASSERT_NOT_NULL(record.bracket_g_left);
    ASSERT_NOT_NULL(record.bracket_g_right);
    ASSERT_NOT_NULL(record.root_residuals);
    ASSERT_NOT_NULL(record.locate_iterations);
    ASSERT_NOT_NULL(record.locate_tolerances);
    ASSERT_NOT_NULL(record.locate_methods);
    ASSERT_NOT_NULL(record.converged_flags);

    ASSERT_EQ(hala_ode_jump_state_package_build(&package, sol), HALA_OK);
    ASSERT_EQ_I64(package.n_events, 1);
    ASSERT_EQ_I64(package.n_vars, 1);
    ASSERT_EQ(package.first_terminal_index, -1);
    ASSERT_FALSE(package.has_terminal_event);
    ASSERT_TRUE(strcmp(package.system_name, "event_archive_case") == 0);
    ASSERT_TRUE(strcmp(package.version_tag, "hala.ode.jump-state-package.v1") == 0);
    ASSERT_NOT_NULL(package.event_times);
    ASSERT_NOT_NULL(package.event_indices);
    ASSERT_NOT_NULL(package.event_directions);
    ASSERT_NOT_NULL(package.terminal_flags);
    ASSERT_NOT_NULL(package.state_before);
    ASSERT_NOT_NULL(package.state_at_event);
    ASSERT_NOT_NULL(package.state_after);

    hala_ode_solution_destroy(sol);

    event_times = (const double*)record.event_times->data;
    event_indices = (const int32_t*)record.event_indices->data;
    event_directions = (const int32_t*)record.event_directions->data;
    bracket_t_left = (const double*)record.bracket_t_left->data;
    bracket_t_right = (const double*)record.bracket_t_right->data;
    bracket_g_left = (const double*)record.bracket_g_left->data;
    bracket_g_right = (const double*)record.bracket_g_right->data;
    root_residuals = (const double*)record.root_residuals->data;
    locate_iterations = (const int32_t*)record.locate_iterations->data;
    locate_tolerances = (const double*)record.locate_tolerances->data;
    locate_methods = (const int32_t*)record.locate_methods->data;
    converged_flags = (const uint8_t*)record.converged_flags->data;
    terminal_flags = (const uint8_t*)record.terminal_flags->data;
    state_before = (const double*)package.state_before->data;
    state_at_event = (const double*)package.state_at_event->data;
    state_after = (const double*)package.state_after->data;

    ASSERT_NEAR(event_times[0], 0.75, 1e-15);
    ASSERT_EQ(event_indices[0], 2);
    ASSERT_EQ(event_directions[0], -1);
    ASSERT_NEAR(bracket_t_left[0], 0.5, 1e-15);
    ASSERT_NEAR(bracket_t_right[0], 1.0, 1e-15);
    ASSERT_NEAR(bracket_g_left[0], 0.125, 1e-15);
    ASSERT_NEAR(bracket_g_right[0], -0.125, 1e-15);
    ASSERT_NEAR(root_residuals[0], 0.0, 1e-15);
    ASSERT_EQ(locate_iterations[0], 5);
    ASSERT_NEAR(locate_tolerances[0], 1.0e-12, 0.0);
    ASSERT_EQ(locate_methods[0], HALA_ODE_EVENT_LOCATE_BRENT);
    ASSERT_EQ((int)converged_flags[0], 1);
    ASSERT_EQ((int)terminal_flags[0], 0);
    ASSERT_NEAR(state_before[0], 0.5, 1e-15);
    ASSERT_NEAR(state_at_event[0], 0.375, 1e-12);
    ASSERT_NEAR(state_after[0], 0.25, 1e-15);

    hala_ode_jump_state_package_reset(&package);
    hala_ode_root_location_record_reset(&record);
    PASS();
}

TEST(error_control_record_computes_norm_and_steps) {
    hala_ode_config_t cfg;
    hala_ode_error_control_record_t rec;
    const double y_curr[2] = {1.0, 2.0};
    const double y_next[2] = {1.001, 1.998};
    const double err[2] = {1.0e-6, 2.0e-6};
    double ratio0;
    double ratio1;
    double expected;
    double h_accept;
    double h_reject;

    memset(&cfg, 0, sizeof(cfg));
    memset(&rec, 0, sizeof(rec));
    cfg.rtol = 1.0e-3;
    cfg.atol = 1.0e-6;

    ASSERT_EQ(hala_ode_error_control_init(&rec, &cfg, 2), HALA_OK);

    ratio0 = err[0] / (cfg.atol + cfg.rtol * 1.001);
    ratio1 = err[1] / (cfg.atol + cfg.rtol * 2.0);
    expected = sqrt((ratio0 * ratio0 + ratio1 * ratio1) / 2.0);

    ASSERT_NEAR(hala_ode_error_control_norm(&rec, y_curr, y_next, err), expected, 1e-15);
    ASSERT_NEAR(rec.last_error_norm, expected, 1e-15);
    ASSERT_EQ_I64(rec.worst_component_index, 1);
    ASSERT_TRUE(rec.worst_component_ratio > 0.0);

    h_accept = hala_ode_error_control_suggest_step(&rec, 5, 0.1, true);
    ASSERT_TRUE(h_accept > 0.1);
    ASSERT_NEAR(rec.last_step, 0.1, 0.0);
    hala_ode_error_control_accept(&rec, h_accept);
    ASSERT_EQ_I64(rec.accepted_steps, 1);

    rec.last_error_norm = 4.0;
    h_reject = hala_ode_error_control_suggest_step(&rec, 5, 0.1, false);
    ASSERT_TRUE(h_reject < 0.1);
    hala_ode_error_control_reject(&rec, h_reject);
    ASSERT_EQ_I64(rec.rejected_steps, 1);
    PASS();
}

TEST(nonlinear_solve_log_and_jacobian_reuse_record_capture_formal_metrics) {
    hala_ode_system_t sys;
    hala_ode_config_t cfg;
    hala_ode_solution_t* sol;
    hala_ode_nonlinear_solve_log_t log;
    hala_ode_jacobian_reuse_record_t reuse;
    const hala_ode_solver_type_t expected_solver = HALA_SOLVER_SDIRK;

    memset(&sys, 0, sizeof(sys));
    memset(&cfg, 0, sizeof(cfg));
    memset(&log, 0, sizeof(log));
    memset(&reuse, 0, sizeof(reuse));

    sys.n_vars = 2;
    sys.rhs = s_linear_rhs;
    sys.jacobian = s_diagonal_jacobian;
    sys.mass = s_identity_mass;
    sys.type = HALA_ODE_DAE_INDEX1;
    strcpy(sys.name, "stiff_archive_case");
    strcpy(sys.name, "stiff_archive_case");

    cfg.solver = HALA_SOLVER_RADAU;
    cfg.rtol = 1.0e-6;
    cfg.atol = 1.0e-9;
    cfg.max_steps = 256;
    cfg.h0 = 0.0;
    cfg.h_min = 1.0e-12;
    cfg.h_max = 1.0;
    cfg.max_newton_iter = 9;
    cfg.newton_tol = 1.0e-8;

    sol = hala_ode_solution_create();
    ASSERT_NOT_NULL(sol);
    sol->system = &sys;
    sol->config = &cfg;
    sol->status = HALA_ODE_SUCCESS;
    sol->stats.n_newton_iter = 12;
    sol->stats.n_jac_eval = 3;
    sol->stats.n_lu_decomp = 9;
    sol->stats.n_accepted = 5;
    sol->stats.n_rejected = 1;

    ASSERT_EQ(hala_ode_nonlinear_solve_log_build(&log, sol), HALA_OK);
    ASSERT_EQ(log.solver, expected_solver);
    ASSERT_TRUE(log.implicit_solver);
    ASSERT_TRUE(log.has_user_jacobian);
    ASSERT_FALSE(log.uses_fd_jacobian);
    ASSERT_TRUE(log.converged);
    ASSERT_EQ_I64(log.n_newton_iter, 12);
    ASSERT_EQ_I64(log.n_jac_eval, 3);
    ASSERT_EQ_I64(log.n_lu_decomp, 9);
    ASSERT_EQ(log.max_newton_iter, 9);
    ASSERT_NEAR(log.newton_tol, 1.0e-8, 0.0);
    ASSERT_NEAR(log.avg_newton_iter_per_step, 2.0, 1e-15);
    ASSERT_NEAR(log.avg_jacobian_eval_per_step, 0.5, 1e-15);

    ASSERT_EQ(hala_ode_jacobian_reuse_record_build(&reuse, sol), HALA_OK);
    ASSERT_EQ(reuse.solver, expected_solver);
    ASSERT_TRUE(reuse.implicit_solver);
    ASSERT_TRUE(reuse.has_user_jacobian);
    ASSERT_FALSE(reuse.uses_fd_jacobian);
    ASSERT_EQ_I64(reuse.n_jac_eval, 3);
    ASSERT_EQ_I64(reuse.n_lu_decomp, 9);
    ASSERT_EQ_I64(reuse.n_reused_linearizations, 6);
    ASSERT_NEAR(reuse.jacobian_refresh_ratio, 0.5, 1e-15);
    ASSERT_NEAR(reuse.jacobian_reuse_ratio, 6.0 / 9.0, 1e-15);

    hala_ode_solution_destroy(sol);
    PASS();
}

TEST(stiffness_diagnostic_card_and_implicit_step_object_capture_formal_archives) {
    hala_ode_system_t sys;
    hala_ode_config_t cfg;
    hala_ode_solution_t* sol;
    hala_ode_stiffness_diagnostic_card_t card;
    hala_ode_implicit_step_object_t step_obj;
    const double t_samples[4] = {0.0, 0.1, 0.25, 0.5};
    const double y_samples[8] = {
        1.0, 0.0,
        0.92, 0.08,
        0.78, 0.22,
        0.60, 0.40
    };
    const double h_samples[4] = {0.0, 0.1, 0.15, 0.25};
    const double err_samples[4] = {0.0, 1.0e-6, 2.0e-6, 5.0e-6};
    const double dense_samples[24] = {
        1.0, -0.1, 0.0, 0.0,   0.0,  0.1, 0.0, 0.0,
        0.92, -0.1, 0.0, 0.0,  0.08, 0.1, 0.0, 0.0,
        0.78, -0.1, 0.0, 0.0,  0.22, 0.1, 0.0, 0.0
    };
    const double expected_avg_step = (0.1 + 0.15 + 0.25) / 3.0;
    const double expected_avg_err = (1.0e-6 + 2.0e-6 + 5.0e-6) / 3.0;
    const hala_ode_solver_type_t expected_solver = HALA_SOLVER_SDIRK;
    int64_t t_shape[1] = {4};
    int64_t y_shape[2] = {4, 2};
    int64_t dense_shape[3] = {3, 2, 4};

    memset(&sys, 0, sizeof(sys));
    memset(&cfg, 0, sizeof(cfg));
    memset(&card, 0, sizeof(card));
    memset(&step_obj, 0, sizeof(step_obj));

    sys.n_vars = 2;
    sys.rhs = s_linear_rhs;
    sys.jacobian = s_diagonal_jacobian;
    sys.mass = s_identity_mass;
    sys.type = HALA_ODE_DAE_INDEX1;
    strcpy(sys.name, "stiff_archive_case");

    cfg.solver = HALA_SOLVER_RADAU;
    cfg.rtol = 1.0e-6;
    cfg.atol = 1.0e-9;
    cfg.max_steps = 256;
    cfg.h_min = 1.0e-12;
    cfg.h_max = 1.0;
    cfg.max_newton_iter = 9;
    cfg.newton_tol = 1.0e-8;
    cfg.checkpoint_interval = 2;

    sol = hala_ode_solution_create();
    ASSERT_NOT_NULL(sol);
    sol->system = &sys;
    sol->config = &cfg;
    sol->status = HALA_ODE_SUCCESS;
    sol->stats.n_newton_iter = 12;
    sol->stats.n_jac_eval = 4;
    sol->stats.n_lu_decomp = 10;
    sol->stats.n_accepted = 5;
    sol->stats.n_rejected = 1;
    sol->trajectory.t_data = hala_array_from_data(t_samples, 1, t_shape, HALA_F64);
    ASSERT_NOT_NULL(sol->trajectory.t_data);
    sol->trajectory.y_data = hala_array_from_data(y_samples, 2, y_shape, HALA_F64);
    ASSERT_NOT_NULL(sol->trajectory.y_data);
    sol->trajectory.h_data = hala_array_from_data(h_samples, 1, t_shape, HALA_F64);
    ASSERT_NOT_NULL(sol->trajectory.h_data);
    sol->trajectory.err_data = hala_array_from_data(err_samples, 1, t_shape, HALA_F64);
    ASSERT_NOT_NULL(sol->trajectory.err_data);
    sol->trajectory.dense_coeffs = hala_array_from_data(dense_samples, 3, dense_shape, HALA_F64);
    ASSERT_NOT_NULL(sol->trajectory.dense_coeffs);
    sol->trajectory.n_steps = 4;
    sol->trajectory.capacity = 4;

    ASSERT_EQ(hala_ode_stiffness_diagnostic_card_build(&card, sol), HALA_OK);
    ASSERT_EQ(card.solver, expected_solver);
    ASSERT_EQ(card.system_type, HALA_ODE_DAE_INDEX1);
    ASSERT_EQ_I64(card.n_vars, 2);
    ASSERT_TRUE(card.implicit_solver);
    ASSERT_TRUE(card.stiff_capable_solver);
    ASSERT_TRUE(card.has_mass_matrix);
    ASSERT_TRUE(card.has_user_jacobian);
    ASSERT_FALSE(card.uses_fd_jacobian);
    ASSERT_TRUE(card.stiff_workflow_active);
    ASSERT_TRUE(card.experienced_step_rejections);
    ASSERT_NEAR(card.t_start, 0.0, 0.0);
    ASSERT_NEAR(card.t_end, 0.5, 0.0);
    ASSERT_NEAR(card.min_step_size, 0.1, 1e-15);
    ASSERT_NEAR(card.max_step_size, 0.25, 1e-15);
    ASSERT_NEAR(card.avg_step_size, expected_avg_step, 1e-15);
    ASSERT_NEAR(card.step_span_ratio, 2.5, 1e-15);
    ASSERT_NEAR(card.rejection_ratio, 1.0 / 6.0, 1e-15);
    ASSERT_NEAR(card.avg_newton_iter_per_step, 2.0, 1e-15);
    ASSERT_NEAR(
        card.jacobian_refresh_ratio,
        (double)card.n_jac_eval / (double)(card.n_accepted_steps + card.n_rejected_steps),
        1e-15);
    ASSERT_NEAR(card.jacobian_reuse_ratio, 6.0 / 10.0, 1e-15);
    ASSERT_TRUE(strcmp(card.system_name, "stiff_archive_case") == 0);
    ASSERT_TRUE(strcmp(card.stepper_name, "sdirk") == 0);
    ASSERT_TRUE(strcmp(card.version_tag, "hala.ode.stiffness-card.v1") == 0);

    ASSERT_EQ(hala_ode_implicit_step_object_build(&step_obj, sol), HALA_OK);
    ASSERT_EQ(step_obj.solver, expected_solver);
    ASSERT_EQ(step_obj.system_type, HALA_ODE_DAE_INDEX1);
    ASSERT_TRUE(step_obj.implicit_solver);
    ASSERT_TRUE(step_obj.has_step_sizes);
    ASSERT_TRUE(step_obj.has_error_estimates);
    ASSERT_TRUE(step_obj.has_dense_output);
    ASSERT_TRUE(step_obj.checkpointing_enabled);
    ASSERT_EQ_I64(step_obj.n_step_records, 4);
    ASSERT_EQ_I64(step_obj.n_dense_segments, 3);
    ASSERT_EQ_I64(step_obj.n_error_records, 4);
    ASSERT_EQ_I64(step_obj.checkpoint_interval, 2);
    ASSERT_EQ_I64(step_obj.planned_checkpoint_count, 2);
    ASSERT_NEAR(step_obj.t_start, 0.0, 0.0);
    ASSERT_NEAR(step_obj.t_end, 0.5, 0.0);
    ASSERT_NEAR(step_obj.min_step_size, 0.1, 1e-15);
    ASSERT_NEAR(step_obj.max_step_size, 0.25, 1e-15);
    ASSERT_NEAR(step_obj.avg_step_size, expected_avg_step, 1e-15);
    ASSERT_NEAR(step_obj.max_error_estimate, 5.0e-6, 1e-15);
    ASSERT_NEAR(step_obj.avg_error_estimate, expected_avg_err, 1e-15);
    ASSERT_NOT_NULL(step_obj.step_times);
    ASSERT_NOT_NULL(step_obj.state_samples);
    ASSERT_NOT_NULL(step_obj.step_sizes);
    ASSERT_NOT_NULL(step_obj.error_estimates);
    ASSERT_NOT_NULL(step_obj.dense_coeffs);
    ASSERT_TRUE(strcmp(step_obj.system_name, "stiff_archive_case") == 0);
    ASSERT_TRUE(strcmp(step_obj.stepper_name, "sdirk") == 0);
    ASSERT_TRUE(strcmp(step_obj.version_tag, "hala.ode.implicit-step-object.v1") == 0);

    hala_ode_implicit_step_object_reset(&step_obj);
    hala_ode_stiffness_diagnostic_card_reset(&card);
    hala_ode_solution_destroy(sol);
    PASS();
}

TEST(implicit_step_object_rejects_explicit_archives) {
    hala_ode_system_t sys;
    hala_ode_config_t cfg;
    hala_ode_solution_t* sol;
    hala_ode_stiffness_diagnostic_card_t card;
    hala_ode_implicit_step_object_t step_obj;
    const double t_samples[2] = {0.0, 1.0};
    const double y_samples[2] = {1.0, 0.5};
    int64_t t_shape[1] = {2};
    int64_t y_shape[2] = {2, 1};

    memset(&sys, 0, sizeof(sys));
    memset(&cfg, 0, sizeof(cfg));
    memset(&card, 0, sizeof(card));
    memset(&step_obj, 0, sizeof(step_obj));

    sys.n_vars = 1;
    sys.rhs = s_linear_rhs;
    sys.type = HALA_ODE_EXPLICIT;
    strcpy(sys.name, "explicit_archive_case");

    cfg.solver = HALA_SOLVER_DOPRI5;
    cfg.rtol = 1.0e-6;
    cfg.atol = 1.0e-9;
    cfg.max_steps = 64;
    cfg.h0 = 0.0;
    cfg.h_min = 1.0e-12;
    cfg.h_max = 1.0;

    sol = hala_ode_solution_create();
    ASSERT_NOT_NULL(sol);
    sol->system = &sys;
    sol->config = &cfg;
    sol->status = HALA_ODE_SUCCESS;
    sol->trajectory.t_data = hala_array_from_data(t_samples, 1, t_shape, HALA_F64);
    sol->trajectory.y_data = hala_array_from_data(y_samples, 2, y_shape, HALA_F64);
    sol->trajectory.n_steps = 2;
    sol->trajectory.capacity = 2;

    ASSERT_NOT_NULL(sol->trajectory.t_data);
    ASSERT_NOT_NULL(sol->trajectory.y_data);

    ASSERT_EQ(hala_ode_stiffness_diagnostic_card_build(&card, sol), HALA_OK);
    ASSERT_EQ(card.solver, HALA_SOLVER_DOPRI5);
    ASSERT_FALSE(card.implicit_solver);
    ASSERT_FALSE(card.stiff_workflow_active);
    ASSERT_TRUE(strcmp(card.system_name, "explicit_archive_case") == 0);
    ASSERT_TRUE(strcmp(card.stepper_name, "dopri5") == 0);
    ASSERT_TRUE(strcmp(card.version_tag, "hala.ode.stiffness-card.v1") == 0);

    ASSERT_EQ(hala_ode_implicit_step_object_build(&step_obj, sol), HALA_ERR_INVALID_ARG);

    hala_ode_stiffness_diagnostic_card_reset(&card);
    hala_ode_solution_destroy(sol);
    PASS();
}

TEST(constraint_residual_report_captures_dae_residuals_and_violations) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* good_ic;
    hala_ode_ic_t* bad_ic;
    hala_ode_constraint_residual_report_t good_report;
    hala_ode_constraint_residual_report_t bad_report;
    const double* good_residual;
    const double* bad_residual;
    const double good_y0[2] = {1.0, 0.0};
    const double bad_y0[2] = {1.0, 0.25};
    const double yp0[2] = {-1.0, 0.0};
    const bool algebraic_mask[2] = {false, true};
    const double expected_rms = sqrt((0.25 * 0.25) / 2.0);

    memset(&good_report, 0, sizeof(good_report));
    memset(&bad_report, 0, sizeof(bad_report));

    sys = hala_ode_system_create(2, s_index1_dae_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    ASSERT_EQ(hala_ode_system_set_mass(sys, s_index1_dae_mass), HALA_OK);
    sys->type = HALA_ODE_DAE_INDEX1;

    good_ic = hala_ode_ic_create(2, 0.0, good_y0);
    ASSERT_NOT_NULL(good_ic);
    ASSERT_EQ(hala_ode_ic_set_derivatives(good_ic, yp0, 2), HALA_OK);
    ASSERT_EQ(hala_ode_ic_set_algebraic_mask(good_ic, algebraic_mask, 2), HALA_OK);

    ASSERT_EQ(
        hala_ode_constraint_residual_report_build(&good_report, good_ic, sys, 1.0e-6),
        HALA_OK);
    ASSERT_TRUE(good_report.has_mass_matrix);
    ASSERT_TRUE(good_report.is_consistent);
    ASSERT_EQ_I64(good_report.n_vars, 2);
    ASSERT_EQ_I64(good_report.n_algebraic_vars, 1);
    ASSERT_EQ_I64(good_report.first_algebraic_violation_index, -1);
    ASSERT_EQ_I64(good_report.max_residual_index, 0);
    ASSERT_NEAR(good_report.max_abs_residual, 0.0, 1e-15);
    ASSERT_NEAR(good_report.rms_residual, 0.0, 1e-15);
    ASSERT_NOT_NULL(good_report.residual_vector);
    ASSERT_NOT_NULL(good_report.residual_vector->data);
    good_residual = (const double*)good_report.residual_vector->data;
    ASSERT_NEAR(good_residual[0], 0.0, 1e-15);
    ASSERT_NEAR(good_residual[1], 0.0, 1e-15);

    bad_ic = hala_ode_ic_create(2, 0.0, bad_y0);
    ASSERT_NOT_NULL(bad_ic);
    ASSERT_EQ(hala_ode_ic_set_derivatives(bad_ic, yp0, 2), HALA_OK);
    ASSERT_EQ(hala_ode_ic_set_algebraic_mask(bad_ic, algebraic_mask, 2), HALA_OK);

    ASSERT_EQ(
        hala_ode_constraint_residual_report_build(&bad_report, bad_ic, sys, 1.0e-6),
        HALA_OK);
    ASSERT_FALSE(bad_report.is_consistent);
    ASSERT_EQ_I64(bad_report.n_vars, 2);
    ASSERT_EQ_I64(bad_report.n_algebraic_vars, 1);
    ASSERT_EQ_I64(bad_report.max_residual_index, 1);
    ASSERT_EQ_I64(bad_report.first_algebraic_violation_index, 1);
    ASSERT_NEAR(bad_report.max_abs_residual, 0.25, 1e-15);
    ASSERT_NEAR(bad_report.algebraic_max_abs_residual, 0.25, 1e-15);
    ASSERT_NEAR(bad_report.rms_residual, expected_rms, 1e-15);
    ASSERT_NOT_NULL(bad_report.residual_vector);
    ASSERT_NOT_NULL(bad_report.residual_vector->data);
    bad_residual = (const double*)bad_report.residual_vector->data;
    ASSERT_NEAR(bad_residual[0], 0.0, 1e-15);
    ASSERT_NEAR(bad_residual[1], 0.25, 1e-15);

    hala_ode_constraint_residual_report_reset(&bad_report);
    hala_ode_constraint_residual_report_reset(&good_report);
    hala_ode_ic_destroy(bad_ic);
    hala_ode_ic_destroy(good_ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(constraint_residual_report_uses_shared_memory_tracking) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_constraint_residual_report_t report;
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;
    const double y0[2] = {1.0, 0.0};
    const double yp0[2] = {-1.0, 0.0};
    const bool algebraic_mask[2] = {false, true};

    memset(&report, 0, sizeof(report));

    sys = hala_ode_system_create(2, s_index1_dae_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    ASSERT_EQ(hala_ode_system_set_mass(sys, s_index1_dae_mass), HALA_OK);
    sys->type = HALA_ODE_DAE_INDEX1;

    ic = hala_ode_ic_create(2, 0.0, y0);
    ASSERT_NOT_NULL(ic);
    ASSERT_EQ(hala_ode_ic_set_derivatives(ic, yp0, 2), HALA_OK);
    ASSERT_EQ(hala_ode_ic_set_algebraic_mask(ic, algebraic_mask, 2), HALA_OK);

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    ASSERT_EQ(
        hala_ode_constraint_residual_report_build(&report, ic, sys, 1.0e-6),
        HALA_OK);
    during = hala_mem_get_stats();
    ASSERT_TRUE(during.alloc_count > before.alloc_count);
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.peak_bytes >= during.bytes_allocated);

    hala_ode_constraint_residual_report_reset(&report);
    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);

    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(consistent_initialization_record_freezes_dae_snapshots_and_residuals) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* good_ic;
    hala_ode_ic_t* bad_ic;
    hala_ode_consistent_initialization_record_t good_record;
    hala_ode_consistent_initialization_record_t bad_record;
    const double* y0_snapshot;
    const double* yp0_snapshot;
    const uint8_t* algebraic_mask_snapshot;
    const double* residual_snapshot;
    const double good_y0[2] = {1.0, 0.0};
    const double bad_y0[2] = {1.0, 0.25};
    const double yp0[2] = {-1.0, 0.0};
    const bool algebraic_mask[2] = {false, true};

    memset(&good_record, 0, sizeof(good_record));
    memset(&bad_record, 0, sizeof(bad_record));

    sys = hala_ode_system_create(2, s_index1_dae_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    ASSERT_EQ(hala_ode_system_set_mass(sys, s_index1_dae_mass), HALA_OK);
    ASSERT_EQ(hala_ode_system_set_jacobian(sys, s_diagonal_jacobian), HALA_OK);
    sys->type = HALA_ODE_DAE_INDEX1;
    strcpy(sys->name, "dae_init_case");

    good_ic = hala_ode_ic_create(2, 0.0, good_y0);
    ASSERT_NOT_NULL(good_ic);
    ASSERT_EQ(hala_ode_ic_set_derivatives(good_ic, yp0, 2), HALA_OK);
    ASSERT_EQ(hala_ode_ic_set_algebraic_mask(good_ic, algebraic_mask, 2), HALA_OK);

    ASSERT_EQ(
        hala_ode_consistent_initialization_record_build(
            &good_record,
            good_ic,
            sys,
            1.0e-6),
        HALA_OK);
    ASSERT_TRUE(good_record.is_consistent);
    ASSERT_TRUE(good_record.has_mass_matrix);
    ASSERT_TRUE(good_record.has_user_jacobian);
    ASSERT_EQ_I64(good_record.n_vars, 2);
    ASSERT_EQ_I64(good_record.n_algebraic_vars, 1);
    ASSERT_EQ_I64(good_record.first_algebraic_violation_index, -1);
    ASSERT_TRUE(strcmp(good_record.source_tag, "direct_input") == 0);
    ASSERT_TRUE(strcmp(good_record.system_name, "dae_init_case") == 0);
    ASSERT_TRUE(strcmp(
        good_record.version_tag,
        "hala.ode.consistent-initialization-record.v1") == 0);
    ASSERT_NOT_NULL(good_record.y0_snapshot);
    ASSERT_NOT_NULL(good_record.yp0_snapshot);
    ASSERT_NOT_NULL(good_record.algebraic_mask_snapshot);
    ASSERT_NOT_NULL(good_record.residual_vector);
    y0_snapshot = (const double*)good_record.y0_snapshot->data;
    yp0_snapshot = (const double*)good_record.yp0_snapshot->data;
    algebraic_mask_snapshot = (const uint8_t*)good_record.algebraic_mask_snapshot->data;
    residual_snapshot = (const double*)good_record.residual_vector->data;
    ASSERT_NEAR(y0_snapshot[0], 1.0, 1e-15);
    ASSERT_NEAR(y0_snapshot[1], 0.0, 1e-15);
    ASSERT_NEAR(yp0_snapshot[0], -1.0, 1e-15);
    ASSERT_NEAR(yp0_snapshot[1], 0.0, 1e-15);
    ASSERT_EQ(algebraic_mask_snapshot[0], 0);
    ASSERT_EQ(algebraic_mask_snapshot[1], 1);
    ASSERT_NEAR(residual_snapshot[0], 0.0, 1e-15);
    ASSERT_NEAR(residual_snapshot[1], 0.0, 1e-15);

    bad_ic = hala_ode_ic_create(2, 0.0, bad_y0);
    ASSERT_NOT_NULL(bad_ic);
    ASSERT_EQ(hala_ode_ic_set_derivatives(bad_ic, yp0, 2), HALA_OK);
    ASSERT_EQ(hala_ode_ic_set_algebraic_mask(bad_ic, algebraic_mask, 2), HALA_OK);

    ASSERT_EQ(
        hala_ode_consistent_initialization_record_build(
            &bad_record,
            bad_ic,
            sys,
            1.0e-6),
        HALA_OK);
    ASSERT_FALSE(bad_record.is_consistent);
    ASSERT_EQ_I64(bad_record.first_algebraic_violation_index, 1);
    ASSERT_NEAR(bad_record.max_abs_residual, 0.25, 1e-15);
    ASSERT_NEAR(bad_record.algebraic_max_abs_residual, 0.25, 1e-15);

    hala_ode_consistent_initialization_record_reset(&bad_record);
    hala_ode_consistent_initialization_record_reset(&good_record);
    hala_ode_ic_destroy(bad_ic);
    hala_ode_ic_destroy(good_ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(index_determination_card_captures_declared_dae_index_and_requirements) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_index_determination_card_t card;
    const double y0[2] = {1.0, 0.0};
    const double yp0[2] = {-1.0, 0.0};
    const bool algebraic_mask[2] = {false, true};

    memset(&card, 0, sizeof(card));

    sys = hala_ode_system_create(2, s_index1_dae_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    ASSERT_EQ(hala_ode_system_set_mass(sys, s_index1_dae_mass), HALA_OK);
    ASSERT_EQ(hala_ode_system_set_jacobian(sys, s_diagonal_jacobian), HALA_OK);
    sys->type = HALA_ODE_DAE_INDEX1;
    strcpy(sys->name, "dae_index_case");

    ic = hala_ode_ic_create(2, 0.0, y0);
    ASSERT_NOT_NULL(ic);
    ASSERT_EQ(hala_ode_ic_set_derivatives(ic, yp0, 2), HALA_OK);
    ASSERT_EQ(hala_ode_ic_set_algebraic_mask(ic, algebraic_mask, 2), HALA_OK);

    ASSERT_EQ(hala_ode_index_determination_card_build(&card, ic, sys), HALA_OK);
    ASSERT_EQ(card.system_type, HALA_ODE_DAE_INDEX1);
    ASSERT_EQ(card.declared_index, 1);
    ASSERT_EQ(card.estimated_index, 1);
    ASSERT_EQ_I64(card.n_vars, 2);
    ASSERT_EQ_I64(card.n_algebraic_vars, 1);
    ASSERT_TRUE(card.has_mass_matrix);
    ASSERT_TRUE(card.has_user_jacobian);
    ASSERT_TRUE(card.has_algebraic_variables);
    ASSERT_TRUE(card.requires_consistent_initialization);
    ASSERT_TRUE(card.uses_descriptor_form);
    ASSERT_TRUE(strcmp(card.classification_basis, "system_type_enum") == 0);
    ASSERT_TRUE(strcmp(card.system_name, "dae_index_case") == 0);
    ASSERT_TRUE(strcmp(
        card.version_tag,
        "hala.ode.index-determination-card.v1") == 0);

    hala_ode_index_determination_card_reset(&card);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(dae_initial_condition_mutators_clear_consistency_marker) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    const double y0[2] = {1.0, 0.0};
    const double yp0[2] = {-1.0, 0.0};
    const double yp_changed[2] = {-0.5, 0.0};
    const bool algebraic_mask[2] = {false, true};
    const bool changed_mask[2] = {false, false};

    sys = hala_ode_system_create(2, s_index1_dae_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    ASSERT_EQ(hala_ode_system_set_mass(sys, s_index1_dae_mass), HALA_OK);
    sys->type = HALA_ODE_DAE_INDEX1;

    ic = hala_ode_ic_create(2, 0.0, y0);
    ASSERT_NOT_NULL(ic);
    ASSERT_EQ(hala_ode_ic_set_derivatives(ic, yp0, 2), HALA_OK);
    ASSERT_EQ(hala_ode_ic_set_algebraic_mask(ic, algebraic_mask, 2), HALA_OK);
    ASSERT_EQ(hala_ode_ic_validate(ic, sys), HALA_OK);
    ASSERT_TRUE(ic->is_consistent);

    ASSERT_EQ(hala_ode_ic_set_derivatives(ic, yp_changed, 2), HALA_OK);
    ASSERT_FALSE(ic->is_consistent);

    ASSERT_EQ(hala_ode_ic_validate(ic, sys), HALA_OK);
    ASSERT_TRUE(ic->is_consistent);

    ASSERT_EQ(hala_ode_ic_set_algebraic_mask(ic, changed_mask, 2), HALA_OK);
    ASSERT_FALSE(ic->is_consistent);

    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(dae_initial_conditions_validate_and_inconsistent_inputs_are_rejected_by_solve) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* good_ic;
    hala_ode_ic_t* bad_ic;
    hala_ode_config_t* cfg;
    hala_ode_solution_t* sol;
    const double good_y0[2] = {1.0, 0.0};
    const double bad_y0[2] = {1.0, 0.25};
    const double yp0[2] = {-1.0, 0.0};
    const bool algebraic_mask[2] = {false, true};

    sys = hala_ode_system_create(2, s_index1_dae_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    ASSERT_EQ(hala_ode_system_set_mass(sys, s_index1_dae_mass), HALA_OK);
    sys->type = HALA_ODE_DAE_INDEX1;

    good_ic = hala_ode_ic_create(2, 0.0, good_y0);
    ASSERT_NOT_NULL(good_ic);
    ASSERT_EQ(hala_ode_ic_set_derivatives(good_ic, yp0, 2), HALA_OK);
    ASSERT_EQ(hala_ode_ic_set_algebraic_mask(good_ic, algebraic_mask, 2), HALA_OK);
    ASSERT_EQ(hala_ode_ic_validate(good_ic, sys), HALA_OK);
    ASSERT_TRUE(good_ic->is_consistent);

    bad_ic = hala_ode_ic_create(2, 0.0, bad_y0);
    ASSERT_NOT_NULL(bad_ic);
    ASSERT_EQ(hala_ode_ic_set_derivatives(bad_ic, yp0, 2), HALA_OK);
    ASSERT_EQ(hala_ode_ic_set_algebraic_mask(bad_ic, algebraic_mask, 2), HALA_OK);
    ASSERT_EQ(hala_ode_ic_validate(bad_ic, sys), HALA_ERR_CONVERGENCE);
    ASSERT_FALSE(bad_ic->is_consistent);

    cfg = hala_ode_config_default(HALA_SOLVER_AUTO);
    ASSERT_NOT_NULL(cfg);
    sol = hala_ode_solve(sys, bad_ic, cfg, 0.1);
    ASSERT_NOT_NULL(sol);
    ASSERT_EQ(sol->status, HALA_ODE_INVALID_INPUT);
    ASSERT_TRUE(strstr(sol->message, "initial condition") != NULL);

    hala_ode_solution_destroy(sol);
    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(bad_ic);
    hala_ode_ic_destroy(good_ic);
    hala_ode_system_destroy(sys);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_ode_foundation");

    RUN_TEST(stepper_assets_cover_core_solvers);
    RUN_TEST(system_object_captures_foundation_contract);
    RUN_TEST(system_object_rejects_incompatible_solver_binding);
    RUN_TEST(event_hooks_bind_fire_and_apply_config);
    RUN_TEST(event_hook_binding_flows_through_shared_memory_stats);
    RUN_TEST(root_location_record_and_jump_state_package_capture_event_archives);
    RUN_TEST(error_control_record_computes_norm_and_steps);
    RUN_TEST(nonlinear_solve_log_and_jacobian_reuse_record_capture_formal_metrics);
    RUN_TEST(stiffness_diagnostic_card_and_implicit_step_object_capture_formal_archives);
    RUN_TEST(implicit_step_object_rejects_explicit_archives);
    RUN_TEST(constraint_residual_report_captures_dae_residuals_and_violations);
    RUN_TEST(constraint_residual_report_uses_shared_memory_tracking);
    RUN_TEST(consistent_initialization_record_freezes_dae_snapshots_and_residuals);
    RUN_TEST(index_determination_card_captures_declared_dae_index_and_requirements);
    RUN_TEST(dae_initial_condition_mutators_clear_consistency_marker);
    RUN_TEST(dae_initial_conditions_validate_and_inconsistent_inputs_are_rejected_by_solve);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
