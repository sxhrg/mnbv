#include "../include/hala_ode_system.h"
#include "../include/hala_ode.h"
#include "../include/hala_memory.h"
#include "../tests/hala_test.h"

#include <math.h>
#include <string.h>

static void s_decay_rhs(double t, const double* y, double* dydt, int64_t n, void* ctx) {
    (void)t;
    (void)ctx;
    for (int64_t i = 0; i < n; i++) {
        dydt[i] = -y[i];
    }
}

static double s_half_event(double t, const double* y, int64_t n, void* ctx) {
    (void)t;
    (void)ctx;
    if (!y || n <= 0) return 0.0;
    return y[0] - 0.5;
}

static void s_decay_jac(double t, const double* y, double* jac, int64_t n, void* ctx) {
    (void)t;
    (void)y;
    (void)ctx;
    if (!jac || n <= 0) {
        return;
    }

    for (int64_t i = 0; i < n; i++) {
        for (int64_t j = 0; j < n; j++) {
            jac[i * n + j] = (i == j) ? -1.0 : 0.0;
        }
    }
}

static void s_harmonic_hamiltonian_rhs(double t, const double* y, double* dydt, int64_t n, void* ctx) {
    (void)t;
    (void)ctx;
    if (!y || !dydt || n != 2) {
        return;
    }
    dydt[0] = y[1];
    dydt[1] = -y[0];
}

static void s_constant_diffusion(double t, const double* y, double* diffusion, int64_t n, void* ctx) {
    const double sigma = ctx ? *(const double*)ctx : 0.1;
    (void)t;
    (void)y;
    if (!diffusion || n <= 0) {
        return;
    }
    for (int64_t i = 0; i < n; i++) {
        diffusion[i] = sigma;
    }
}

static void s_double_mass(double t, double* mass, int64_t n, void* ctx) {
    (void)t;
    (void)ctx;
    if (!mass || n <= 0) {
        return;
    }

    for (int64_t i = 0; i < n; i++) {
        for (int64_t j = 0; j < n; j++) {
            mass[i * n + j] = (i == j) ? 2.0 : 0.0;
        }
    }
}

static void s_stiff_decay_rhs(double t, const double* y, double* dydt, int64_t n, void* ctx) {
    (void)t;
    (void)ctx;
    for (int64_t i = 0; i < n; i++) {
        dydt[i] = -25.0 * y[i];
    }
}

static void s_stiff_decay_jac(double t, const double* y, double* jac, int64_t n, void* ctx) {
    (void)t;
    (void)y;
    (void)ctx;
    if (!jac || n <= 0) {
        return;
    }

    for (int64_t i = 0; i < n; i++) {
        for (int64_t j = 0; j < n; j++) {
            jac[i * n + j] = (i == j) ? -25.0 : 0.0;
        }
    }
}

static void s_index1_dae_rhs(double t, const double* y, double* dydt, int64_t n, void* ctx) {
    (void)t;
    (void)ctx;
    if (!dydt || n <= 0) {
        return;
    }

    for (int64_t i = 0; i < n; i++) {
        dydt[i] = 0.0;
    }

    if (!y || n < 2) {
        return;
    }

    dydt[0] = -y[0];
    dydt[1] = y[0] + y[1] - 1.0;
}

static void s_index1_dae_jac(double t, const double* y, double* jac, int64_t n, void* ctx) {
    (void)t;
    (void)y;
    (void)ctx;
    if (!jac || n <= 0) {
        return;
    }

    for (int64_t i = 0; i < n; i++) {
        for (int64_t j = 0; j < n; j++) {
            jac[i * n + j] = 0.0;
        }
    }

    if (n >= 2) {
        jac[0 * n + 0] = -1.0;
        jac[1 * n + 0] = 1.0;
        jac[1 * n + 1] = 1.0;
    }
}

static void s_index1_dae_mass(double t, double* mass, int64_t n, void* ctx) {
    (void)t;
    (void)ctx;
    if (!mass || n <= 0) {
        return;
    }

    for (int64_t i = 0; i < n; i++) {
        for (int64_t j = 0; j < n; j++) {
            mass[i * n + j] = 0.0;
        }
    }

    if (n >= 1) {
        mass[0] = 1.0;
    }
}

static double s_high_dim_half_event(double t, const double* y, int64_t n, void* ctx) {
    (void)t;
    (void)ctx;
    if (!y || n <= 0) return 0.0;
    return y[0] - 0.5;
}

typedef struct {
    int32_t calls;
    int32_t last_event_idx;
    int32_t last_direction;
    int32_t last_terminal;
    int64_t last_n_vars;
    double  last_t_event;
    double  last_y_event;
} s_event_hook_state_t;

static hala_status_t s_capture_event_hook(
    const hala_ode_event_record_t* record,
    int64_t                        n_vars,
    void*                          user_ctx) {
    s_event_hook_state_t* state = (s_event_hook_state_t*)user_ctx;

    if (!record || !state) return HALA_ERR_NULL_PTR;

    state->calls++;
    state->last_event_idx = record->event_idx;
    state->last_direction = record->direction;
    state->last_terminal = record->is_terminal ? 1 : 0;
    state->last_n_vars = n_vars;
    state->last_t_event = record->t_event;
    state->last_y_event = record->y_event[0];
    return HALA_OK;
}

static void s_assert_direct_solver_result(const hala_ode_result_t* res,
                                          double expected_final,
                                          double tol) {
    const double* y_data;
    int64_t n_steps;
    int64_t n_vars;

    ASSERT_NOT_NULL(res);
    ASSERT_NOT_NULL(res->t);
    ASSERT_NOT_NULL(res->y);
    ASSERT_NOT_NULL(res->t->data);
    ASSERT_NOT_NULL(res->y->data);
    ASSERT_EQ(res->status, 0);

    n_steps = res->y->shape[0];
    n_vars = res->y->shape[1];
    ASSERT_TRUE(n_steps > 0);
    ASSERT_EQ_I64(n_vars, 1);

    y_data = (const double*)res->y->data;
    ASSERT_NEAR(y_data[(n_steps - 1) * n_vars], expected_final, tol);
}

static void s_assert_direct_solver_tracking(hala_mem_stats_t before,
                                            hala_mem_stats_t during) {
    ASSERT_EQ_I64(before.bytes_allocated, 0);
    ASSERT_TRUE(during.alloc_count > before.alloc_count + 4);
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.peak_bytes > during.bytes_allocated);
}

static void s_assert_unimplemented_system_type_rejected(
    hala_ode_system_type_t system_type,
    const char*            message_fragment)
{
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_config_t* cfg;
    hala_ode_solution_t* sol;
    double y0 = 1.0;

    sys = hala_ode_system_create(1, s_decay_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    sys->type = system_type;

    ic = hala_ode_ic_create(1, 0.0, &y0);
    ASSERT_NOT_NULL(ic);

    cfg = hala_ode_config_default(HALA_SOLVER_AUTO);
    ASSERT_NOT_NULL(cfg);

    sol = hala_ode_solve(sys, ic, cfg, 1.0);
    ASSERT_NOT_NULL(sol);
    ASSERT_EQ(sol->status, HALA_ODE_INVALID_INPUT);
    ASSERT_TRUE(strstr(sol->message, message_fragment) != NULL);

    hala_ode_solution_destroy(sol);
    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);
}

TEST(public_and_live_trajectory_interpolation_use_linear_fallback_without_derivatives) {
    hala_ode_trajectory_t* traj = hala_ode_trajectory_create(1, 2);
    hala_ode_solution_t* sol;
    int64_t t_shape[1] = {2};
    int64_t y_shape[2] = {2, 1};
    double y0[1] = {0.0};
    double y1[1] = {1.0};
    double t_samples[2] = {0.0, 1.0};
    double y_samples[2] = {0.0, 1.0};
    double out[1] = {0.0};

    ASSERT_NOT_NULL(traj);
    ASSERT_EQ(hala_ode_trajectory_append(traj, 0.0, y0, 1), HALA_OK);
    ASSERT_EQ(hala_ode_trajectory_append(traj, 1.0, y1, 1), HALA_OK);
    ASSERT_EQ(hala_ode_trajectory_get_state_at(traj, 0.25, out, 1), HALA_OK);
    ASSERT_NEAR(out[0], 0.25, 1e-12);
    hala_ode_trajectory_destroy(traj);

    sol = hala_ode_solution_create();
    ASSERT_NOT_NULL(sol);
    sol->trajectory.t_data = hala_array_from_data(t_samples, 1, t_shape, HALA_F64);
    ASSERT_NOT_NULL(sol->trajectory.t_data);
    sol->trajectory.y_data = hala_array_from_data(y_samples, 2, y_shape, HALA_F64);
    ASSERT_NOT_NULL(sol->trajectory.y_data);
    sol->trajectory.n_steps = 2;
    sol->trajectory.capacity = 2;

    ASSERT_EQ(hala_ode_trajectory_get_state_at(&sol->trajectory, 0.25, out, 1), HALA_OK);
    ASSERT_NEAR(out[0], 0.25, 1e-12);
    ASSERT_EQ(hala_ode_solution_interpolate(sol, 0.25, out, 1), HALA_OK);
    ASSERT_NEAR(out[0], 0.25, 1e-12);

    hala_ode_solution_destroy(sol);
    PASS();
}

TEST(unified_solve_dispatches_to_dopri5_when_requested) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_config_t* cfg;
    hala_ode_solution_t* sol;
    double y0 = 1.0;
    double interp[1] = {0.0};
    const double* y_data;

    sys = hala_ode_system_create(1, s_decay_rhs, NULL);
    ASSERT_NOT_NULL(sys);

    ic = hala_ode_ic_create(1, 0.0, &y0);
    ASSERT_NOT_NULL(ic);

    cfg = hala_ode_config_default(HALA_SOLVER_DOPRI5);
    ASSERT_NOT_NULL(cfg);

    sol = hala_ode_solve(sys, ic, cfg, 1.0);
    ASSERT_NOT_NULL(sol);
    ASSERT_EQ(sol->status, HALA_ODE_SUCCESS);
    ASSERT_TRUE(sol->trajectory.n_steps > 1);
    ASSERT_NOT_NULL(sol->trajectory.y_data);
    ASSERT_NOT_NULL(sol->trajectory.y_data->data);

    y_data = (const double*)sol->trajectory.y_data->data;
    ASSERT_NEAR(y_data[sol->trajectory.n_steps - 1], exp(-1.0), 5e-4);

    ASSERT_EQ(hala_ode_solution_interpolate(sol, 0.25, interp, 1), HALA_OK);
    ASSERT_NEAR(interp[0], exp(-0.25), 5e-3);

    hala_ode_solution_destroy(sol);
    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(unified_solve_honors_requested_output_times) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_config_t* cfg;
    hala_ode_solution_t* sol;
    const double t_eval[4] = {0.0, 0.3, 0.7, 1.0};
    const double* t_data;
    const double* y_data;
    double y0 = 1.0;

    sys = hala_ode_system_create(1, s_decay_rhs, NULL);
    ASSERT_NOT_NULL(sys);

    ic = hala_ode_ic_create(1, 0.0, &y0);
    ASSERT_NOT_NULL(ic);

    cfg = hala_ode_config_default(HALA_SOLVER_DOPRI5);
    ASSERT_NOT_NULL(cfg);
    ASSERT_EQ(hala_ode_config_set_output_times(cfg, t_eval, 4), HALA_OK);

    sol = hala_ode_solve(sys, ic, cfg, 1.0);
    ASSERT_NOT_NULL(sol);
    ASSERT_EQ(sol->status, HALA_ODE_SUCCESS);
    ASSERT_EQ_I64(sol->trajectory.n_steps, 4);

    t_data = (const double*)sol->trajectory.t_data->data;
    y_data = (const double*)sol->trajectory.y_data->data;
    for (int64_t i = 0; i < 4; i++) {
        ASSERT_NEAR(t_data[i], t_eval[i], 1e-12);
        ASSERT_NEAR(y_data[i], exp(-t_eval[i]), 5e-3);
    }

    hala_ode_solution_destroy(sol);
    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(unified_solve_appends_terminal_event_after_requested_output_times) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_config_t* cfg;
    hala_ode_solution_t* sol;
    hala_ode_event_fn events[1] = {s_half_event};
    const double t_eval[4] = {0.25, 0.5, 0.75, 1.0};
    const double* t_data;
    const double* y_data;
    const double expected_event_time = log(2.0);
    double y0 = 1.0;

    sys = hala_ode_system_create(1, s_decay_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    strcpy(sys->name, "runtime_event_case");
    ASSERT_EQ(hala_ode_system_set_events(sys, events, 1), HALA_OK);

    ic = hala_ode_ic_create(1, 0.0, &y0);
    ASSERT_NOT_NULL(ic);

    cfg = hala_ode_config_default(HALA_SOLVER_DOPRI5);
    ASSERT_NOT_NULL(cfg);
    ASSERT_EQ(hala_ode_config_set_output_times(cfg, t_eval, 4), HALA_OK);
    cfg->event_terminal[0] = true;
    cfg->event_direction[0] = -1;

    sol = hala_ode_solve(sys, ic, cfg, 1.0);
    ASSERT_NOT_NULL(sol);
    ASSERT_EQ(sol->status, HALA_ODE_EVENT_TERMINAL);
    ASSERT_EQ(sol->n_events_found, 1);
    ASSERT_TRUE(sol->events != NULL);
    ASSERT_TRUE(sol->events[0].is_terminal);
    ASSERT_NEAR(sol->events[0].t_event, expected_event_time, 1e-2);

    ASSERT_EQ_I64(sol->trajectory.n_steps, 3);
    t_data = (const double*)sol->trajectory.t_data->data;
    y_data = (const double*)sol->trajectory.y_data->data;
    ASSERT_NEAR(t_data[0], 0.25, 1e-12);
    ASSERT_NEAR(t_data[1], 0.5, 1e-12);
    ASSERT_NEAR(t_data[2], expected_event_time, 1e-2);
    ASSERT_NEAR(y_data[0], exp(-0.25), 5e-3);
    ASSERT_NEAR(y_data[1], exp(-0.5), 5e-3);
    ASSERT_NEAR(y_data[2], 0.5, 5e-3);

    hala_ode_solution_destroy(sol);
    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(unified_solve_rejects_unsorted_output_times) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_config_t* cfg;
    hala_ode_solution_t* sol;
    const double t_eval[2] = {0.75, 0.25};
    double y0 = 1.0;

    sys = hala_ode_system_create(1, s_decay_rhs, NULL);
    ASSERT_NOT_NULL(sys);

    ic = hala_ode_ic_create(1, 0.0, &y0);
    ASSERT_NOT_NULL(ic);

    cfg = hala_ode_config_default(HALA_SOLVER_DOPRI5);
    ASSERT_NOT_NULL(cfg);
    ASSERT_EQ(hala_ode_config_set_output_times(cfg, t_eval, 2), HALA_OK);

    sol = hala_ode_solve(sys, ic, cfg, 1.0);
    ASSERT_NOT_NULL(sol);
    ASSERT_EQ(sol->status, HALA_ODE_INVALID_INPUT);
    ASSERT_TRUE(strstr(sol->message, "t_eval") != NULL);

    hala_ode_solution_destroy(sol);
    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(unified_solve_rejects_unimplemented_delay_system_type) {
    s_assert_unimplemented_system_type_rejected(HALA_ODE_DDE, "delay");
    PASS();
}

TEST(unified_solve_handles_stochastic_system_type_with_fixed_seed_runtime) {
    hala_ode_system_t* sys_a;
    hala_ode_system_t* sys_b;
    hala_ode_system_t* sys_c;
    hala_ode_ic_t* ic_a;
    hala_ode_ic_t* ic_b;
    hala_ode_ic_t* ic_c;
    hala_ode_config_t* cfg_a;
    hala_ode_config_t* cfg_b;
    hala_ode_config_t* cfg_c;
    hala_ode_solution_t* sol_a;
    hala_ode_solution_t* sol_b;
    hala_ode_solution_t* sol_c;
    const double* y_a;
    const double* y_b;
    const double* y_c;
    double y0 = 1.0;
    double sigma = 0.1;
    double final_a;
    double final_b;
    double final_c;

    sys_a = hala_ode_system_create(1, s_decay_rhs, &sigma);
    sys_b = hala_ode_system_create(1, s_decay_rhs, &sigma);
    sys_c = hala_ode_system_create(1, s_decay_rhs, &sigma);
    ASSERT_NOT_NULL(sys_a);
    ASSERT_NOT_NULL(sys_b);
    ASSERT_NOT_NULL(sys_c);
    sys_a->type = HALA_ODE_SDE;
    sys_b->type = HALA_ODE_SDE;
    sys_c->type = HALA_ODE_SDE;
    ASSERT_EQ(hala_ode_system_set_diffusion(sys_a, s_constant_diffusion), HALA_OK);
    ASSERT_EQ(hala_ode_system_set_diffusion(sys_b, s_constant_diffusion), HALA_OK);
    ASSERT_EQ(hala_ode_system_set_diffusion(sys_c, s_constant_diffusion), HALA_OK);

    ic_a = hala_ode_ic_create(1, 0.0, &y0);
    ic_b = hala_ode_ic_create(1, 0.0, &y0);
    ic_c = hala_ode_ic_create(1, 0.0, &y0);
    ASSERT_NOT_NULL(ic_a);
    ASSERT_NOT_NULL(ic_b);
    ASSERT_NOT_NULL(ic_c);

    cfg_a = hala_ode_config_default(HALA_SOLVER_RK4);
    cfg_b = hala_ode_config_default(HALA_SOLVER_RK4);
    cfg_c = hala_ode_config_default(HALA_SOLVER_RK4);
    ASSERT_NOT_NULL(cfg_a);
    ASSERT_NOT_NULL(cfg_b);
    ASSERT_NOT_NULL(cfg_c);
    cfg_a->h0 = 0.01; cfg_a->h_min = 0.01; cfg_a->h_max = 0.01;
    cfg_b->h0 = 0.01; cfg_b->h_min = 0.01; cfg_b->h_max = 0.01;
    cfg_c->h0 = 0.01; cfg_c->h_min = 0.01; cfg_c->h_max = 0.01;
    ASSERT_EQ(hala_ode_config_set_stochastic_seed(cfg_a, UINT64_C(123456789)), HALA_OK);
    ASSERT_EQ(hala_ode_config_set_stochastic_seed(cfg_b, UINT64_C(123456789)), HALA_OK);
    ASSERT_EQ(hala_ode_config_set_stochastic_seed(cfg_c, UINT64_C(987654321)), HALA_OK);

    sol_a = hala_ode_solve(sys_a, ic_a, cfg_a, 0.2);
    sol_b = hala_ode_solve(sys_b, ic_b, cfg_b, 0.2);
    sol_c = hala_ode_solve(sys_c, ic_c, cfg_c, 0.2);
    ASSERT_NOT_NULL(sol_a);
    ASSERT_NOT_NULL(sol_b);
    ASSERT_NOT_NULL(sol_c);
    ASSERT_EQ(sol_a->status, HALA_ODE_SUCCESS);
    ASSERT_EQ(sol_b->status, HALA_ODE_SUCCESS);
    ASSERT_EQ(sol_c->status, HALA_ODE_SUCCESS);
    ASSERT_TRUE(sol_a->trajectory.n_steps > 5);
    ASSERT_TRUE(sol_b->trajectory.n_steps == sol_a->trajectory.n_steps);
    ASSERT_TRUE(sol_c->trajectory.n_steps == sol_a->trajectory.n_steps);
    ASSERT_NOT_NULL(sol_a->trajectory.y_data);
    ASSERT_NOT_NULL(sol_b->trajectory.y_data);
    ASSERT_NOT_NULL(sol_c->trajectory.y_data);

    y_a = (const double*)sol_a->trajectory.y_data->data;
    y_b = (const double*)sol_b->trajectory.y_data->data;
    y_c = (const double*)sol_c->trajectory.y_data->data;
    final_a = y_a[sol_a->trajectory.n_steps - 1];
    final_b = y_b[sol_b->trajectory.n_steps - 1];
    final_c = y_c[sol_c->trajectory.n_steps - 1];
    ASSERT_TRUE(isfinite(final_a));
    ASSERT_TRUE(isfinite(final_b));
    ASSERT_TRUE(isfinite(final_c));
    ASSERT_NEAR(final_a, final_b, 1e-15);
    ASSERT_TRUE(fabs(final_a - final_c) > 1e-6);

    hala_ode_solution_destroy(sol_a);
    hala_ode_solution_destroy(sol_b);
    hala_ode_solution_destroy(sol_c);
    hala_ode_config_destroy(cfg_a);
    hala_ode_config_destroy(cfg_b);
    hala_ode_config_destroy(cfg_c);
    hala_ode_ic_destroy(ic_a);
    hala_ode_ic_destroy(ic_b);
    hala_ode_ic_destroy(ic_c);
    hala_ode_system_destroy(sys_a);
    hala_ode_system_destroy(sys_b);
    hala_ode_system_destroy(sys_c);
    PASS();
}

TEST(unified_solve_handles_hamiltonian_system_type_with_symplectic_stepper) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_config_t* cfg;
    hala_ode_solution_t* sol;
    const double* y_data;
    double y0[2] = {1.0, 0.0};
    double q_final;
    double p_final;
    double energy_final;

    sys = hala_ode_system_create(2, s_harmonic_hamiltonian_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    sys->type = HALA_ODE_HAMILTONIAN;
    strcpy(sys->name, "harmonic_hamiltonian");

    ic = hala_ode_ic_create(2, 0.0, y0);
    ASSERT_NOT_NULL(ic);

    cfg = hala_ode_config_default(HALA_SOLVER_RK4);
    ASSERT_NOT_NULL(cfg);
    cfg->h0 = 0.01;
    cfg->h_min = 0.01;
    cfg->h_max = 0.01;
    cfg->dense_output = false;

    sol = hala_ode_solve(sys, ic, cfg, 1.0);
    ASSERT_NOT_NULL(sol);
    ASSERT_EQ(sol->status, HALA_ODE_SUCCESS);
    ASSERT_TRUE(sol->trajectory.n_steps > 10);
    ASSERT_NOT_NULL(sol->trajectory.y_data);
    ASSERT_NOT_NULL(sol->trajectory.y_data->data);

    y_data = (const double*)sol->trajectory.y_data->data;
    q_final = y_data[(sol->trajectory.n_steps - 1) * 2 + 0];
    p_final = y_data[(sol->trajectory.n_steps - 1) * 2 + 1];
    energy_final = q_final * q_final + p_final * p_final;

    ASSERT_NEAR(q_final, cos(1.0), 2e-2);
    ASSERT_NEAR(p_final, -sin(1.0), 2e-2);
    ASSERT_NEAR(energy_final, 1.0, 2e-2);

    hala_ode_solution_destroy(sol);
    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(bound_event_hooks_fire_during_unified_solve_terminal_event_processing) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_config_t* cfg;
    hala_ode_solution_t* sol;
    hala_ode_event_hook_t hook;
    s_event_hook_state_t state;
    hala_mem_stats_t before;
    hala_mem_stats_t after;
    const double expected_event_time = log(2.0);
    double y0 = 1.0;

    memset(&hook, 0, sizeof(hook));
    memset(&state, 0, sizeof(state));

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    sys = hala_ode_system_create(1, s_decay_rhs, NULL);
    ASSERT_NOT_NULL(sys);

    ASSERT_EQ(
        hala_ode_event_hook_init(
            &hook,
            "half-crossing",
            s_half_event,
            s_capture_event_hook,
            &state,
            -1,
            true),
        HALA_OK);
    ASSERT_EQ(hala_ode_system_bind_event_hooks(sys, &hook, 1), HALA_OK);

    ic = hala_ode_ic_create(1, 0.0, &y0);
    ASSERT_NOT_NULL(ic);

    cfg = hala_ode_config_default(HALA_SOLVER_DOPRI5);
    ASSERT_NOT_NULL(cfg);
    ASSERT_EQ(hala_ode_event_hooks_apply_config(&hook, 1, cfg), HALA_OK);

    sol = hala_ode_solve(sys, ic, cfg, 1.0);
    ASSERT_NOT_NULL(sol);
    ASSERT_EQ(sol->status, HALA_ODE_EVENT_TERMINAL);
    ASSERT_EQ(sol->n_events_found, 1);

    ASSERT_EQ(state.calls, 1);
    ASSERT_EQ(state.last_event_idx, 0);
    ASSERT_EQ(state.last_direction, -1);
    ASSERT_EQ(state.last_terminal, 1);
    ASSERT_EQ_I64(state.last_n_vars, 1);
    ASSERT_NEAR(state.last_t_event, expected_event_time, 1e-2);
    ASSERT_NEAR(state.last_y_event, 0.5, 5e-3);

    ASSERT_NOT_NULL(sol->events);
    ASSERT_NEAR(sol->events[0].t_event, state.last_t_event, 1e-12);
    ASSERT_EQ(sol->events[0].direction, state.last_direction);

    hala_ode_solution_destroy(sol);
    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    PASS();
}

TEST(event_terminal_solution_keeps_root_location_and_state_snapshots) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_config_t* cfg;
    hala_ode_solution_t* sol;
    hala_ode_event_fn events[1] = {s_half_event};
    const double t_eval[3] = {0.25, 0.5, 1.0};
    const double* t_data;
    const double* y_data;
    const double expected_event_time = log(2.0);
    double y0 = 1.0;

    sys = hala_ode_system_create(1, s_decay_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    strcpy(sys->name, "runtime_event_case");
    ASSERT_EQ(hala_ode_system_set_events(sys, events, 1), HALA_OK);

    ic = hala_ode_ic_create(1, 0.0, &y0);
    ASSERT_NOT_NULL(ic);

    cfg = hala_ode_config_default(HALA_SOLVER_DOPRI5);
    ASSERT_NOT_NULL(cfg);
    ASSERT_EQ(hala_ode_config_set_output_times(cfg, t_eval, 3), HALA_OK);
    cfg->event_terminal[0] = true;
    cfg->event_direction[0] = -1;

    sol = hala_ode_solve(sys, ic, cfg, 1.0);
    ASSERT_NOT_NULL(sol);
    ASSERT_EQ(sol->status, HALA_ODE_EVENT_TERMINAL);
    ASSERT_EQ(sol->n_events_found, 1);
    ASSERT_NOT_NULL(sol->events);
    ASSERT_NOT_NULL(sol->trajectory.t_data);
    ASSERT_NOT_NULL(sol->trajectory.y_data);
    ASSERT_NOT_NULL(sol->trajectory.t_data->data);
    ASSERT_NOT_NULL(sol->trajectory.y_data->data);
    ASSERT_EQ_I64(sol->trajectory.n_steps, 3);

    t_data = (const double*)sol->trajectory.t_data->data;
    y_data = (const double*)sol->trajectory.y_data->data;

    ASSERT_NEAR(sol->events[0].t_event, expected_event_time, 1e-2);
    ASSERT_EQ(sol->events[0].event_idx, 0);
    ASSERT_EQ(sol->events[0].direction, -1);
    ASSERT_TRUE(sol->events[0].is_terminal);
    ASSERT_NEAR(t_data[0], 0.25, 1e-12);
    ASSERT_NEAR(t_data[1], 0.5, 1e-12);
    ASSERT_NEAR(t_data[2], expected_event_time, 1e-2);
    ASSERT_NEAR(y_data[1], exp(-0.5), 5e-3);
    ASSERT_NEAR(y_data[2], 0.5, 5e-3);

    hala_ode_solution_destroy(sol);
    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(bound_event_hooks_clamp_snapshot_dimension_for_large_state_systems) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_config_t* cfg;
    hala_ode_solution_t* sol;
    hala_ode_event_hook_t hook;
    hala_ode_event_fn events[1] = {s_high_dim_half_event};
    s_event_hook_state_t hook_state;
    double y0[80];

    for (int64_t i = 0; i < 80; i++) {
        y0[i] = 1.0;
    }

    memset(&hook, 0, sizeof(hook));
    memset(&hook_state, 0, sizeof(hook_state));

    sys = hala_ode_system_create(80, s_decay_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    ASSERT_EQ(hala_ode_system_set_events(sys, events, 1), HALA_OK);

    ASSERT_EQ(
        hala_ode_event_hook_init(
            &hook,
            "high-dim-crossing",
            s_high_dim_half_event,
            s_capture_event_hook,
            &hook_state,
            -1,
            true),
        HALA_OK);
    ASSERT_EQ(hala_ode_system_bind_event_hooks(sys, &hook, 1), HALA_OK);

    ic = hala_ode_ic_create(80, 0.0, y0);
    ASSERT_NOT_NULL(ic);

    cfg = hala_ode_config_default(HALA_SOLVER_DOPRI5);
    ASSERT_NOT_NULL(cfg);
    ASSERT_EQ(hala_ode_event_hooks_apply_config(&hook, 1, cfg), HALA_OK);

    sol = hala_ode_solve(sys, ic, cfg, 1.0);
    ASSERT_NOT_NULL(sol);
    ASSERT_EQ(sol->status, HALA_ODE_EVENT_TERMINAL);
    ASSERT_EQ(hook_state.calls, 1);
    ASSERT_EQ_I64(hook_state.last_n_vars, HALA_ODE_EVENT_SNAP_DIM);
    ASSERT_NEAR(hook_state.last_y_event, 0.5, 5e-3);

    hala_ode_solution_destroy(sol);
    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(event_audit_report_builds_formal_arrays_for_terminal_event) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_config_t* cfg;
    hala_ode_solution_t* sol;
    hala_ode_event_audit_report_t report;
    hala_ode_event_fn events[1] = {s_half_event};
    const double t_eval[3] = {0.25, 0.5, 1.0};
    const double* event_times;
    const int32_t* event_indices;
    const int32_t* event_directions;
    const uint8_t* terminal_flags;
    const double* state_before;
    const double* state_at_event;
    const double* state_after;
    const double expected_event_time = log(2.0);
    double y0 = 1.0;

    memset(&report, 0, sizeof(report));

    sys = hala_ode_system_create(1, s_decay_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    strcpy(sys->name, "runtime_event_case");
    ASSERT_EQ(hala_ode_system_set_events(sys, events, 1), HALA_OK);

    ic = hala_ode_ic_create(1, 0.0, &y0);
    ASSERT_NOT_NULL(ic);

    cfg = hala_ode_config_default(HALA_SOLVER_DOPRI5);
    ASSERT_NOT_NULL(cfg);
    ASSERT_EQ(hala_ode_config_set_output_times(cfg, t_eval, 3), HALA_OK);
    cfg->event_terminal[0] = true;
    cfg->event_direction[0] = -1;

    sol = hala_ode_solve(sys, ic, cfg, 1.0);
    ASSERT_NOT_NULL(sol);
    ASSERT_EQ(sol->status, HALA_ODE_EVENT_TERMINAL);
    ASSERT_EQ(sol->n_events_found, 1);

    ASSERT_EQ(hala_ode_event_audit_report_build(&report, sol), HALA_OK);
    ASSERT_EQ(report.n_events, 1);
    ASSERT_EQ_I64(report.n_vars, 1);
    ASSERT_EQ(report.first_terminal_index, 0);
    ASSERT_TRUE(report.has_terminal_event);
    ASSERT_NEAR(report.first_event_time, expected_event_time, 1e-2);
    ASSERT_NEAR(report.last_event_time, expected_event_time, 1e-2);
    ASSERT_NOT_NULL(report.event_times);
    ASSERT_NOT_NULL(report.event_indices);
    ASSERT_NOT_NULL(report.event_directions);
    ASSERT_NOT_NULL(report.terminal_flags);
    ASSERT_NOT_NULL(report.state_before);
    ASSERT_NOT_NULL(report.state_at_event);
    ASSERT_NOT_NULL(report.state_after);

    event_times = (const double*)report.event_times->data;
    event_indices = (const int32_t*)report.event_indices->data;
    event_directions = (const int32_t*)report.event_directions->data;
    terminal_flags = (const uint8_t*)report.terminal_flags->data;
    state_before = (const double*)report.state_before->data;
    state_at_event = (const double*)report.state_at_event->data;
    state_after = (const double*)report.state_after->data;

    ASSERT_NEAR(event_times[0], expected_event_time, 1e-2);
    ASSERT_EQ(event_indices[0], 0);
    ASSERT_EQ(event_directions[0], -1);
    ASSERT_EQ((int)terminal_flags[0], 1);
    ASSERT_NEAR(state_before[0], exp(-0.5), 5e-3);
    ASSERT_NEAR(state_at_event[0], 0.5, 5e-3);
    ASSERT_NEAR(state_after[0], 0.5, 5e-3);

    hala_ode_event_audit_report_reset(&report);
    hala_ode_solution_destroy(sol);
    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(root_location_record_and_jump_state_package_build_from_terminal_event_solution) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_config_t* cfg;
    hala_ode_solution_t* sol;
    hala_ode_root_location_record_t record;
    hala_ode_jump_state_package_t package;
    hala_ode_event_fn events[1] = {s_half_event};
    const double t_eval[3] = {0.25, 0.5, 1.0};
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
    const double expected_event_time = log(2.0);
    double y0 = 1.0;

    memset(&record, 0, sizeof(record));
    memset(&package, 0, sizeof(package));

    sys = hala_ode_system_create(1, s_decay_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    strcpy(sys->name, "runtime_event_case");
    ASSERT_EQ(hala_ode_system_set_events(sys, events, 1), HALA_OK);

    ic = hala_ode_ic_create(1, 0.0, &y0);
    ASSERT_NOT_NULL(ic);

    cfg = hala_ode_config_default(HALA_SOLVER_DOPRI5);
    ASSERT_NOT_NULL(cfg);
    ASSERT_EQ(hala_ode_config_set_output_times(cfg, t_eval, 3), HALA_OK);
    cfg->event_terminal[0] = true;
    cfg->event_direction[0] = -1;

    sol = hala_ode_solve(sys, ic, cfg, 1.0);
    ASSERT_NOT_NULL(sol);
    ASSERT_EQ(sol->status, HALA_ODE_EVENT_TERMINAL);
    ASSERT_EQ(sol->n_events_found, 1);

    ASSERT_EQ(hala_ode_root_location_record_build(&record, sol), HALA_OK);
    ASSERT_EQ_I64(record.n_records, 1);
    ASSERT_EQ_I64(record.terminal_record_count, 1);
    ASSERT_EQ_I64(record.converged_record_count, 1);
    ASSERT_EQ(record.first_terminal_index, 0);
    ASSERT_TRUE(record.has_terminal_event);
    ASSERT_TRUE(record.all_records_converged);
    ASSERT_EQ(record.max_locate_iterations, 100);
    ASSERT_NEAR(record.first_event_time, expected_event_time, 1e-2);
    ASSERT_NEAR(record.last_event_time, expected_event_time, 1e-2);
    ASSERT_TRUE(strcmp(record.interpolation_mode, "linear_state_interp") == 0);
    ASSERT_TRUE(strcmp(record.system_name, "runtime_event_case") == 0);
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
    ASSERT_EQ(package.first_terminal_index, 0);
    ASSERT_TRUE(package.has_terminal_event);
    ASSERT_TRUE(strcmp(package.system_name, "runtime_event_case") == 0);
    ASSERT_TRUE(strcmp(package.version_tag, "hala.ode.jump-state-package.v1") == 0);
    ASSERT_NOT_NULL(package.state_before);
    ASSERT_NOT_NULL(package.state_at_event);
    ASSERT_NOT_NULL(package.state_after);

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

    ASSERT_NEAR(event_times[0], expected_event_time, 1e-2);
    ASSERT_EQ(event_indices[0], 0);
    ASSERT_EQ(event_directions[0], -1);
    ASSERT_TRUE(bracket_t_left[0] < event_times[0]);
    ASSERT_TRUE(bracket_t_right[0] >= event_times[0]);
    ASSERT_TRUE(bracket_g_left[0] * bracket_g_right[0] <= 0.0);
    ASSERT_TRUE(fabs(root_residuals[0]) <= 1e-10);
    ASSERT_TRUE(locate_iterations[0] >= 0);
    ASSERT_TRUE(locate_tolerances[0] > 0.0);
    ASSERT_TRUE(locate_methods[0] == HALA_ODE_EVENT_LOCATE_BRENT ||
                locate_methods[0] == HALA_ODE_EVENT_LOCATE_ENDPOINT);
    ASSERT_EQ((int)converged_flags[0], 1);
    ASSERT_EQ((int)terminal_flags[0], 1);
    ASSERT_NEAR(state_before[0], exp(-0.5), 5e-3);
    ASSERT_NEAR(state_at_event[0], 0.5, 5e-3);
    ASSERT_NEAR(state_after[0], 0.5, 5e-3);

    hala_ode_jump_state_package_reset(&package);
    hala_ode_root_location_record_reset(&record);
    hala_ode_solution_destroy(sol);
    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(unified_solve_preserves_mass_matrix_semantics_for_simple_index1_dae) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_config_t* cfg;
    hala_ode_solution_t* sol;
    double y0 = 1.0;
    double yp0 = -0.5;
    double interp[1] = {0.0};
    const double* y_data;

    sys = hala_ode_system_create(1, s_decay_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    ASSERT_EQ(hala_ode_system_set_mass(sys, s_double_mass), HALA_OK);
    ASSERT_EQ(hala_ode_system_set_jacobian(sys, s_decay_jac), HALA_OK);
    sys->type = HALA_ODE_DAE_INDEX1;

    ic = hala_ode_ic_create(1, 0.0, &y0);
    ASSERT_NOT_NULL(ic);
    ASSERT_EQ(hala_ode_ic_set_derivatives(ic, &yp0, 1), HALA_OK);

    cfg = hala_ode_config_default(HALA_SOLVER_AUTO);
    ASSERT_NOT_NULL(cfg);

    sol = hala_ode_solve(sys, ic, cfg, 1.0);
    ASSERT_NOT_NULL(sol);
    ASSERT_EQ(sol->status, HALA_ODE_SUCCESS);
    ASSERT_TRUE(sol->trajectory.n_steps > 1);
    ASSERT_NOT_NULL(sol->trajectory.y_data);
    ASSERT_NOT_NULL(sol->trajectory.y_data->data);

    y_data = (const double*)sol->trajectory.y_data->data;
    ASSERT_NEAR(y_data[sol->trajectory.n_steps - 1], exp(-0.5), 5e-3);

    ASSERT_EQ(hala_ode_solution_interpolate(sol, 0.25, interp, 1), HALA_OK);
    ASSERT_NEAR(interp[0], exp(-0.125), 8e-3);

    hala_ode_solution_destroy(sol);
    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(unified_solve_honors_requested_output_times_for_mass_matrix_path) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_config_t* cfg;
    hala_ode_solution_t* sol;
    const double t_eval[3] = {0.0, 0.5, 1.0};
    const double* t_data;
    const double* y_data;
    double y0 = 1.0;
    double yp0 = -0.5;

    sys = hala_ode_system_create(1, s_decay_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    ASSERT_EQ(hala_ode_system_set_mass(sys, s_double_mass), HALA_OK);
    ASSERT_EQ(hala_ode_system_set_jacobian(sys, s_decay_jac), HALA_OK);
    sys->type = HALA_ODE_DAE_INDEX1;

    ic = hala_ode_ic_create(1, 0.0, &y0);
    ASSERT_NOT_NULL(ic);
    ASSERT_EQ(hala_ode_ic_set_derivatives(ic, &yp0, 1), HALA_OK);

    cfg = hala_ode_config_default(HALA_SOLVER_AUTO);
    ASSERT_NOT_NULL(cfg);
    ASSERT_EQ(hala_ode_config_set_output_times(cfg, t_eval, 3), HALA_OK);

    sol = hala_ode_solve(sys, ic, cfg, 1.0);
    ASSERT_NOT_NULL(sol);
    ASSERT_EQ(sol->status, HALA_ODE_SUCCESS);
    ASSERT_EQ_I64(sol->trajectory.n_steps, 3);

    t_data = (const double*)sol->trajectory.t_data->data;
    y_data = (const double*)sol->trajectory.y_data->data;
    for (int64_t i = 0; i < 3; i++) {
        ASSERT_NEAR(t_data[i], t_eval[i], 1e-12);
        ASSERT_NEAR(y_data[i], exp(-0.5 * t_eval[i]), 8e-3);
    }

    hala_ode_solution_destroy(sol);
    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(unified_solve_explicit_solver_request_does_not_drop_mass_matrix_semantics) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_config_t* cfg;
    hala_ode_solution_t* sol;
    const double* y_data;
    double interp[1] = {0.0};
    double y0 = 1.0;
    double yp0 = -0.5;
    const double expected_mass_preserved = exp(-0.5);
    const double explicit_decay = exp(-1.0);

    sys = hala_ode_system_create(1, s_decay_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    ASSERT_EQ(hala_ode_system_set_mass(sys, s_double_mass), HALA_OK);
    ASSERT_EQ(hala_ode_system_set_jacobian(sys, s_decay_jac), HALA_OK);
    sys->type = HALA_ODE_DAE_INDEX1;

    ic = hala_ode_ic_create(1, 0.0, &y0);
    ASSERT_NOT_NULL(ic);
    ASSERT_EQ(hala_ode_ic_set_derivatives(ic, &yp0, 1), HALA_OK);

    cfg = hala_ode_config_default(HALA_SOLVER_DOPRI5);
    ASSERT_NOT_NULL(cfg);

    sol = hala_ode_solve(sys, ic, cfg, 1.0);
    ASSERT_NOT_NULL(sol);
    ASSERT_EQ(sol->status, HALA_ODE_SUCCESS);
    ASSERT_TRUE(sol->trajectory.n_steps > 1);
    ASSERT_NOT_NULL(sol->trajectory.y_data);
    ASSERT_NOT_NULL(sol->trajectory.y_data->data);

    y_data = (const double*)sol->trajectory.y_data->data;
    ASSERT_NEAR(y_data[sol->trajectory.n_steps - 1], expected_mass_preserved, 5e-3);
    ASSERT_TRUE(fabs(y_data[sol->trajectory.n_steps - 1] - explicit_decay) > 0.15);

    ASSERT_EQ(hala_ode_solution_interpolate(sol, 0.25, interp, 1), HALA_OK);
    ASSERT_NEAR(interp[0], exp(-0.125), 8e-3);

    hala_ode_solution_destroy(sol);
    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(unified_solve_rejects_nonfinite_mass_matrix_initial_derivative) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_config_t* cfg;
    hala_ode_solution_t* sol;
    double y0 = 1.0;
    double yp0 = NAN;

    sys = hala_ode_system_create(1, s_decay_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    ASSERT_EQ(hala_ode_system_set_mass(sys, s_double_mass), HALA_OK);
    sys->type = HALA_ODE_DAE_INDEX1;

    ic = hala_ode_ic_create(1, 0.0, &y0);
    ASSERT_NOT_NULL(ic);
    ASSERT_EQ(hala_ode_ic_set_derivatives(ic, &yp0, 1), HALA_OK);

    cfg = hala_ode_config_default(HALA_SOLVER_AUTO);
    ASSERT_NOT_NULL(cfg);

    sol = hala_ode_solve(sys, ic, cfg, 1.0);
    ASSERT_NOT_NULL(sol);
    ASSERT_EQ(sol->status, HALA_ODE_INVALID_INPUT);
    ASSERT_TRUE(strstr(sol->message, "initial") != NULL);

    hala_ode_solution_destroy(sol);
    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(unified_solve_allows_full_rank_mass_matrix_path_without_jacobian) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_config_t* cfg;
    hala_ode_solution_t* sol;
    const double* y_data;
    double y0 = 1.0;
    double yp0 = -0.5;
    const double expected = exp(-0.5);

    sys = hala_ode_system_create(1, s_decay_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    ASSERT_EQ(hala_ode_system_set_mass(sys, s_double_mass), HALA_OK);
    sys->type = HALA_ODE_DAE_INDEX1;

    ic = hala_ode_ic_create(1, 0.0, &y0);
    ASSERT_NOT_NULL(ic);
    ASSERT_EQ(hala_ode_ic_set_derivatives(ic, &yp0, 1), HALA_OK);

    cfg = hala_ode_config_default(HALA_SOLVER_AUTO);
    ASSERT_NOT_NULL(cfg);

    sol = hala_ode_solve(sys, ic, cfg, 1.0);
    ASSERT_NOT_NULL(sol);
    ASSERT_EQ(sol->status, HALA_ODE_SUCCESS);
    ASSERT_TRUE(sol->trajectory.n_steps > 1);
    ASSERT_NOT_NULL(sol->trajectory.y_data);
    ASSERT_NOT_NULL(sol->trajectory.y_data->data);
    y_data = (const double*)sol->trajectory.y_data->data;
    ASSERT_NEAR(y_data[sol->trajectory.n_steps - 1], expected, 5e-3);

    hala_ode_solution_destroy(sol);
    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(unified_solve_handles_simple_index1_dae_with_algebraic_variable) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_config_t* cfg;
    hala_ode_solution_t* sol;
    const double* y_data;
    const double expected_y0 = exp(-1.0);
    const double expected_y1 = 1.0 - exp(-1.0);
    const bool algebraic_mask[2] = {false, true};
    const double y0[2] = {1.0, 0.0};
    const double yp0[2] = {-1.0, 0.0};

    sys = hala_ode_system_create(2, s_index1_dae_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    ASSERT_EQ(hala_ode_system_set_mass(sys, s_index1_dae_mass), HALA_OK);
    ASSERT_EQ(hala_ode_system_set_jacobian(sys, s_index1_dae_jac), HALA_OK);
    sys->type = HALA_ODE_DAE_INDEX1;

    ic = hala_ode_ic_create(2, 0.0, y0);
    ASSERT_NOT_NULL(ic);
    ASSERT_EQ(hala_ode_ic_set_derivatives(ic, yp0, 2), HALA_OK);
    ASSERT_EQ(hala_ode_ic_set_algebraic_mask(ic, algebraic_mask, 2), HALA_OK);

    cfg = hala_ode_config_default(HALA_SOLVER_AUTO);
    ASSERT_NOT_NULL(cfg);

    sol = hala_ode_solve(sys, ic, cfg, 1.0);
    ASSERT_NOT_NULL(sol);
    ASSERT_EQ(sol->status, HALA_ODE_SUCCESS);
    ASSERT_TRUE(sol->trajectory.n_steps > 1);
    ASSERT_NOT_NULL(sol->trajectory.y_data);
    ASSERT_NOT_NULL(sol->trajectory.y_data->data);

    y_data = (const double*)sol->trajectory.y_data->data;
    ASSERT_NEAR(y_data[(sol->trajectory.n_steps - 1) * 2 + 0], expected_y0, 2e-2);
    ASSERT_NEAR(y_data[(sol->trajectory.n_steps - 1) * 2 + 1], expected_y1, 2e-2);
    ASSERT_NEAR(
        y_data[(sol->trajectory.n_steps - 1) * 2 + 0] +
        y_data[(sol->trajectory.n_steps - 1) * 2 + 1],
        1.0,
        2e-2);

    hala_ode_solution_destroy(sol);
    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(unified_solve_honors_requested_output_times_for_index1_dae_with_algebraic_variable) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_config_t* cfg;
    hala_ode_solution_t* sol;
    const double t_eval[3] = {0.0, 0.5, 1.0};
    const double* t_data;
    const double* y_data;
    const bool algebraic_mask[2] = {false, true};
    const double y0[2] = {1.0, 0.0};
    const double yp0[2] = {-1.0, 0.0};

    sys = hala_ode_system_create(2, s_index1_dae_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    ASSERT_EQ(hala_ode_system_set_mass(sys, s_index1_dae_mass), HALA_OK);
    ASSERT_EQ(hala_ode_system_set_jacobian(sys, s_index1_dae_jac), HALA_OK);
    sys->type = HALA_ODE_DAE_INDEX1;

    ic = hala_ode_ic_create(2, 0.0, y0);
    ASSERT_NOT_NULL(ic);
    ASSERT_EQ(hala_ode_ic_set_derivatives(ic, yp0, 2), HALA_OK);
    ASSERT_EQ(hala_ode_ic_set_algebraic_mask(ic, algebraic_mask, 2), HALA_OK);

    cfg = hala_ode_config_default(HALA_SOLVER_AUTO);
    ASSERT_NOT_NULL(cfg);
    ASSERT_EQ(hala_ode_config_set_output_times(cfg, t_eval, 3), HALA_OK);

    sol = hala_ode_solve(sys, ic, cfg, 1.0);
    ASSERT_NOT_NULL(sol);
    ASSERT_EQ(sol->status, HALA_ODE_SUCCESS);
    ASSERT_EQ_I64(sol->trajectory.n_steps, 3);

    t_data = (const double*)sol->trajectory.t_data->data;
    y_data = (const double*)sol->trajectory.y_data->data;
    for (int64_t i = 0; i < 3; i++) {
        const double expected_y0 = exp(-t_eval[i]);
        const double expected_y1 = 1.0 - expected_y0;
        ASSERT_NEAR(t_data[i], t_eval[i], 1e-12);
        ASSERT_NEAR(y_data[i * 2 + 0], expected_y0, 2e-2);
        ASSERT_NEAR(y_data[i * 2 + 1], expected_y1, 2e-2);
        ASSERT_NEAR(y_data[i * 2 + 0] + y_data[i * 2 + 1], 1.0, 2e-2);
    }

    hala_ode_solution_destroy(sol);
    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(unified_solve_handles_simple_index1_dae_with_algebraic_variable_without_jacobian) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_config_t* cfg;
    hala_ode_solution_t* sol;
    const double* y_data;
    const double expected_y0 = exp(-1.0);
    const double expected_y1 = 1.0 - exp(-1.0);
    const bool algebraic_mask[2] = {false, true};
    const double y0[2] = {1.0, 0.0};
    const double yp0[2] = {-1.0, 0.0};

    sys = hala_ode_system_create(2, s_index1_dae_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    ASSERT_EQ(hala_ode_system_set_mass(sys, s_index1_dae_mass), HALA_OK);
    sys->type = HALA_ODE_DAE_INDEX1;

    ic = hala_ode_ic_create(2, 0.0, y0);
    ASSERT_NOT_NULL(ic);
    ASSERT_EQ(hala_ode_ic_set_derivatives(ic, yp0, 2), HALA_OK);
    ASSERT_EQ(hala_ode_ic_set_algebraic_mask(ic, algebraic_mask, 2), HALA_OK);

    cfg = hala_ode_config_default(HALA_SOLVER_AUTO);
    ASSERT_NOT_NULL(cfg);

    sol = hala_ode_solve(sys, ic, cfg, 1.0);
    ASSERT_NOT_NULL(sol);
    ASSERT_EQ(sol->status, HALA_ODE_SUCCESS);
    ASSERT_TRUE(sol->trajectory.n_steps > 1);
    ASSERT_NOT_NULL(sol->trajectory.y_data);
    ASSERT_NOT_NULL(sol->trajectory.y_data->data);

    y_data = (const double*)sol->trajectory.y_data->data;
    ASSERT_NEAR(y_data[(sol->trajectory.n_steps - 1) * 2 + 0], expected_y0, 3e-2);
    ASSERT_NEAR(y_data[(sol->trajectory.n_steps - 1) * 2 + 1], expected_y1, 3e-2);
    ASSERT_NEAR(
        y_data[(sol->trajectory.n_steps - 1) * 2 + 0] +
        y_data[(sol->trajectory.n_steps - 1) * 2 + 1],
        1.0,
        3e-2);

    hala_ode_solution_destroy(sol);
    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(implicit_runtime_exports_nonlinear_solve_log_and_jacobian_reuse_record) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_config_t* cfg;
    hala_ode_solution_t* sol;
    hala_ode_nonlinear_solve_log_t log;
    hala_ode_jacobian_reuse_record_t reuse;
    const bool algebraic_mask[2] = {false, true};
    const double y0[2] = {1.0, 0.0};
    const double yp0[2] = {-1.0, 0.0};

    memset(&log, 0, sizeof(log));
    memset(&reuse, 0, sizeof(reuse));

    sys = hala_ode_system_create(2, s_index1_dae_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    ASSERT_EQ(hala_ode_system_set_mass(sys, s_index1_dae_mass), HALA_OK);
    sys->type = HALA_ODE_DAE_INDEX1;

    ic = hala_ode_ic_create(2, 0.0, y0);
    ASSERT_NOT_NULL(ic);
    ASSERT_EQ(hala_ode_ic_set_derivatives(ic, yp0, 2), HALA_OK);
    ASSERT_EQ(hala_ode_ic_set_algebraic_mask(ic, algebraic_mask, 2), HALA_OK);

    cfg = hala_ode_config_default(HALA_SOLVER_AUTO);
    ASSERT_NOT_NULL(cfg);

    sol = hala_ode_solve(sys, ic, cfg, 1.0);
    ASSERT_NOT_NULL(sol);
    ASSERT_EQ(sol->status, HALA_ODE_SUCCESS);

    ASSERT_EQ(hala_ode_nonlinear_solve_log_build(&log, sol), HALA_OK);
    ASSERT_EQ(hala_ode_jacobian_reuse_record_build(&reuse, sol), HALA_OK);

    ASSERT_TRUE(log.implicit_solver);
    ASSERT_FALSE(log.has_user_jacobian);
    ASSERT_TRUE(log.uses_fd_jacobian);
    ASSERT_TRUE(log.converged);
    ASSERT_TRUE(log.n_newton_iter > 0);
    ASSERT_TRUE(log.n_jac_eval > 0);
    ASSERT_TRUE(log.n_lu_decomp > 0);
    ASSERT_TRUE(log.avg_newton_iter_per_step > 0.0);
    ASSERT_TRUE(log.avg_jacobian_eval_per_step > 0.0);

    ASSERT_TRUE(reuse.implicit_solver);
    ASSERT_FALSE(reuse.has_user_jacobian);
    ASSERT_TRUE(reuse.uses_fd_jacobian);
    ASSERT_TRUE(reuse.n_jac_eval > 0);
    ASSERT_TRUE(reuse.n_lu_decomp >= reuse.n_jac_eval);
    ASSERT_TRUE(reuse.jacobian_refresh_ratio > 0.0);
    ASSERT_TRUE(reuse.jacobian_reuse_ratio >= 0.0);
    ASSERT_TRUE(reuse.jacobian_reuse_ratio <= 1.0);

    hala_ode_nonlinear_solve_log_reset(&log);
    hala_ode_jacobian_reuse_record_reset(&reuse);
    hala_ode_solution_destroy(sol);
    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(high_order_explicit_runtime_populates_step_and_error_archives) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_config_t* cfg;
    hala_ode_solution_t* sol;
    const double* h_data;
    const double* err_data;
    double interp[1] = {0.0};
    bool saw_positive_h = false;
    bool saw_positive_err = false;
    double y0 = 1.0;

    sys = hala_ode_system_create(1, s_decay_rhs, NULL);
    ASSERT_NOT_NULL(sys);

    ic = hala_ode_ic_create(1, 0.0, &y0);
    ASSERT_NOT_NULL(ic);

    cfg = hala_ode_config_default(HALA_SOLVER_DOPRI853);
    ASSERT_NOT_NULL(cfg);

    sol = hala_ode_solve(sys, ic, cfg, 1.0);
    ASSERT_NOT_NULL(sol);
    ASSERT_EQ(sol->status, HALA_ODE_SUCCESS);
    ASSERT_TRUE(sol->trajectory.n_steps > 2);
    ASSERT_NOT_NULL(sol->trajectory.h_data);
    ASSERT_NOT_NULL(sol->trajectory.err_data);
    ASSERT_NOT_NULL(sol->trajectory.dense_coeffs);
    ASSERT_NOT_NULL(sol->trajectory.h_data->data);
    ASSERT_NOT_NULL(sol->trajectory.err_data->data);
    ASSERT_NOT_NULL(sol->trajectory.dense_coeffs->data);
    ASSERT_EQ_I64(sol->trajectory.h_data->shape[0], sol->trajectory.n_steps);
    ASSERT_EQ_I64(sol->trajectory.err_data->shape[0], sol->trajectory.n_steps);
    ASSERT_EQ_I64(sol->trajectory.dense_coeffs->shape[0], sol->trajectory.n_steps - 1);
    ASSERT_EQ_I64(sol->trajectory.dense_coeffs->shape[1], 1);
    ASSERT_EQ_I64(sol->trajectory.dense_coeffs->shape[2], 4);

    h_data = (const double*)sol->trajectory.h_data->data;
    err_data = (const double*)sol->trajectory.err_data->data;
    ASSERT_NEAR(h_data[0], 0.0, 0.0);
    ASSERT_NEAR(err_data[0], 0.0, 0.0);

    for (int64_t i = 1; i < sol->trajectory.n_steps; i++) {
        ASSERT_TRUE(h_data[i] > 0.0);
        ASSERT_TRUE(err_data[i] >= 0.0);
        if (h_data[i] > 0.0) {
            saw_positive_h = true;
        }
        if (err_data[i] > 0.0) {
            saw_positive_err = true;
        }
    }

    ASSERT_TRUE(saw_positive_h);
    ASSERT_TRUE(saw_positive_err);
    ASSERT_EQ(hala_ode_solution_interpolate(sol, 0.25, interp, 1), HALA_OK);
    ASSERT_NEAR(interp[0], exp(-0.25), 5e-3);

    hala_ode_solution_destroy(sol);
    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(rosenbrock_runtime_populates_step_and_error_archives) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_config_t* cfg;
    hala_ode_solution_t* sol;
    const double* h_data;
    const double* err_data;
    double interp[1] = {0.0};
    bool saw_positive_h = false;
    bool saw_positive_err = false;
    double y0 = 1.0;

    sys = hala_ode_system_create(1, s_stiff_decay_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    ASSERT_EQ(hala_ode_system_set_jacobian(sys, s_stiff_decay_jac), HALA_OK);

    ic = hala_ode_ic_create(1, 0.0, &y0);
    ASSERT_NOT_NULL(ic);

    cfg = hala_ode_config_default(HALA_SOLVER_ROSENBROCK);
    ASSERT_NOT_NULL(cfg);

    sol = hala_ode_solve(sys, ic, cfg, 0.5);
    ASSERT_NOT_NULL(sol);
    ASSERT_EQ(sol->status, HALA_ODE_SUCCESS);
    ASSERT_TRUE(sol->trajectory.n_steps > 2);
    ASSERT_NOT_NULL(sol->trajectory.h_data);
    ASSERT_NOT_NULL(sol->trajectory.err_data);
    ASSERT_NOT_NULL(sol->trajectory.dense_coeffs);
    ASSERT_NOT_NULL(sol->trajectory.h_data->data);
    ASSERT_NOT_NULL(sol->trajectory.err_data->data);
    ASSERT_NOT_NULL(sol->trajectory.dense_coeffs->data);
    ASSERT_EQ_I64(sol->trajectory.dense_coeffs->shape[0], sol->trajectory.n_steps - 1);
    ASSERT_EQ_I64(sol->trajectory.dense_coeffs->shape[1], 1);
    ASSERT_EQ_I64(sol->trajectory.dense_coeffs->shape[2], 4);

    h_data = (const double*)sol->trajectory.h_data->data;
    err_data = (const double*)sol->trajectory.err_data->data;
    ASSERT_NEAR(h_data[0], 0.0, 0.0);
    ASSERT_NEAR(err_data[0], 0.0, 0.0);

    for (int64_t i = 1; i < sol->trajectory.n_steps; i++) {
        ASSERT_TRUE(h_data[i] > 0.0);
        ASSERT_TRUE(err_data[i] >= 0.0);
        if (h_data[i] > 0.0) {
            saw_positive_h = true;
        }
        if (err_data[i] > 0.0) {
            saw_positive_err = true;
        }
    }

    ASSERT_TRUE(saw_positive_h);
    ASSERT_TRUE(saw_positive_err);
    ASSERT_EQ(hala_ode_solution_interpolate(sol, 0.1, interp, 1), HALA_OK);
    ASSERT_NEAR(interp[0], exp(-2.5), 3e-2);

    hala_ode_solution_destroy(sol);
    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(implicit_runtime_exports_stiffness_diagnostic_card_and_implicit_step_object) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_config_t* cfg;
    hala_ode_solution_t* sol;
    hala_ode_stiffness_diagnostic_card_t card;
    hala_ode_implicit_step_object_t step_obj;
    double y0 = 1.0;

    memset(&card, 0, sizeof(card));
    memset(&step_obj, 0, sizeof(step_obj));

    sys = hala_ode_system_create(1, s_stiff_decay_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    ASSERT_EQ(hala_ode_system_set_jacobian(sys, s_stiff_decay_jac), HALA_OK);

    ic = hala_ode_ic_create(1, 0.0, &y0);
    ASSERT_NOT_NULL(ic);

    cfg = hala_ode_config_default(HALA_SOLVER_ROSENBROCK);
    ASSERT_NOT_NULL(cfg);
    cfg->checkpoint_interval = 2;

    sol = hala_ode_solve(sys, ic, cfg, 0.5);
    ASSERT_NOT_NULL(sol);
    ASSERT_EQ(sol->status, HALA_ODE_SUCCESS);

    ASSERT_EQ(hala_ode_stiffness_diagnostic_card_build(&card, sol), HALA_OK);
    ASSERT_TRUE(card.implicit_solver);
    ASSERT_TRUE(card.stiff_capable_solver);
    ASSERT_TRUE(card.has_user_jacobian);
    ASSERT_FALSE(card.uses_fd_jacobian);
    ASSERT_TRUE(card.stiff_workflow_active);
    ASSERT_TRUE(card.avg_step_size > 0.0);
    ASSERT_TRUE(card.max_step_size >= card.min_step_size);
    ASSERT_TRUE(card.jacobian_refresh_ratio > 0.0);
    ASSERT_TRUE(card.jacobian_reuse_ratio >= 0.0);
    ASSERT_TRUE(card.jacobian_reuse_ratio <= 1.0);
    ASSERT_TRUE(strcmp(card.stepper_name, "rosenbrock") == 0);
    ASSERT_TRUE(strcmp(card.version_tag, "hala.ode.stiffness-card.v1") == 0);

    ASSERT_EQ(hala_ode_implicit_step_object_build(&step_obj, sol), HALA_OK);
    ASSERT_TRUE(step_obj.implicit_solver);
    ASSERT_TRUE(step_obj.has_step_sizes);
    ASSERT_TRUE(step_obj.has_error_estimates);
    ASSERT_TRUE(step_obj.has_dense_output);
    ASSERT_TRUE(step_obj.checkpointing_enabled);
    ASSERT_EQ_I64(step_obj.n_step_records, sol->trajectory.n_steps);
    ASSERT_EQ_I64(step_obj.n_dense_segments, sol->trajectory.n_steps - 1);
    ASSERT_EQ_I64(step_obj.n_error_records, sol->trajectory.n_steps);
    ASSERT_EQ_I64(step_obj.checkpoint_interval, 2);
    ASSERT_EQ_I64(step_obj.planned_checkpoint_count, sol->stats.n_accepted / 2);
    ASSERT_TRUE(step_obj.avg_step_size > 0.0);
    ASSERT_TRUE(step_obj.max_error_estimate >= 0.0);
    ASSERT_TRUE(step_obj.max_error_estimate >= step_obj.avg_error_estimate);
    ASSERT_NOT_NULL(step_obj.step_times);
    ASSERT_NOT_NULL(step_obj.state_samples);
    ASSERT_NOT_NULL(step_obj.step_sizes);
    ASSERT_NOT_NULL(step_obj.error_estimates);
    ASSERT_NOT_NULL(step_obj.dense_coeffs);
    ASSERT_EQ_I64(step_obj.state_samples->shape[1], 1);
    ASSERT_TRUE(strcmp(step_obj.stepper_name, "rosenbrock") == 0);
    ASSERT_TRUE(strcmp(step_obj.version_tag, "hala.ode.implicit-step-object.v1") == 0);

    hala_ode_implicit_step_object_reset(&step_obj);
    hala_ode_stiffness_diagnostic_card_reset(&card);
    hala_ode_solution_destroy(sol);
    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(runtime_formal_diagnostics_follow_effective_implicit_dispatch_for_explicit_dae_request) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_config_t* cfg;
    hala_ode_solution_t* sol;
    hala_ode_nonlinear_solve_log_t log;
    hala_ode_jacobian_reuse_record_t reuse;
    hala_ode_stiffness_diagnostic_card_t card;
    hala_ode_implicit_step_object_t step_obj;
    const bool algebraic_mask[2] = {false, true};
    const double y0[2] = {1.0, 0.0};
    const double yp0[2] = {-1.0, 0.0};

    memset(&log, 0, sizeof(log));
    memset(&reuse, 0, sizeof(reuse));
    memset(&card, 0, sizeof(card));
    memset(&step_obj, 0, sizeof(step_obj));

    sys = hala_ode_system_create(2, s_index1_dae_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    ASSERT_EQ(hala_ode_system_set_mass(sys, s_index1_dae_mass), HALA_OK);
    sys->type = HALA_ODE_DAE_INDEX1;

    ic = hala_ode_ic_create(2, 0.0, y0);
    ASSERT_NOT_NULL(ic);
    ASSERT_EQ(hala_ode_ic_set_derivatives(ic, yp0, 2), HALA_OK);
    ASSERT_EQ(hala_ode_ic_set_algebraic_mask(ic, algebraic_mask, 2), HALA_OK);

    cfg = hala_ode_config_default(HALA_SOLVER_DOPRI5);
    ASSERT_NOT_NULL(cfg);

    sol = hala_ode_solve(sys, ic, cfg, 1.0);
    ASSERT_NOT_NULL(sol);
    ASSERT_EQ(sol->status, HALA_ODE_SUCCESS);

    ASSERT_EQ(hala_ode_nonlinear_solve_log_build(&log, sol), HALA_OK);
    ASSERT_EQ(hala_ode_jacobian_reuse_record_build(&reuse, sol), HALA_OK);
    ASSERT_EQ(hala_ode_stiffness_diagnostic_card_build(&card, sol), HALA_OK);
    ASSERT_EQ(hala_ode_implicit_step_object_build(&step_obj, sol), HALA_OK);

    ASSERT_EQ(log.solver, HALA_SOLVER_SDIRK);
    ASSERT_EQ(reuse.solver, HALA_SOLVER_SDIRK);
    ASSERT_EQ(card.solver, HALA_SOLVER_SDIRK);
    ASSERT_EQ(step_obj.solver, HALA_SOLVER_SDIRK);

    ASSERT_TRUE(log.implicit_solver);
    ASSERT_TRUE(reuse.implicit_solver);
    ASSERT_TRUE(card.implicit_solver);
    ASSERT_TRUE(step_obj.implicit_solver);

    ASSERT_FALSE(log.has_user_jacobian);
    ASSERT_FALSE(reuse.has_user_jacobian);
    ASSERT_FALSE(card.has_user_jacobian);
    ASSERT_TRUE(log.uses_fd_jacobian);
    ASSERT_TRUE(reuse.uses_fd_jacobian);
    ASSERT_TRUE(card.uses_fd_jacobian);
    ASSERT_TRUE(card.has_mass_matrix);
    ASSERT_TRUE(card.stiff_workflow_active);

    ASSERT_TRUE(step_obj.n_step_records > 1);
    ASSERT_TRUE(step_obj.n_accepted_steps > 0);
    ASSERT_NOT_NULL(step_obj.step_times);
    ASSERT_NOT_NULL(step_obj.state_samples);
    ASSERT_TRUE(step_obj.avg_step_size > 0.0);

    hala_ode_implicit_step_object_reset(&step_obj);
    hala_ode_stiffness_diagnostic_card_reset(&card);
    hala_ode_jacobian_reuse_record_reset(&reuse);
    hala_ode_nonlinear_solve_log_reset(&log);
    hala_ode_solution_destroy(sol);
    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(runtime_formal_diagnostics_follow_mass_equivalent_explicit_dispatch) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_config_t* cfg;
    hala_ode_solution_t* sol;
    hala_ode_nonlinear_solve_log_t log;
    hala_ode_jacobian_reuse_record_t reuse;
    hala_ode_stiffness_diagnostic_card_t card;
    hala_ode_implicit_step_object_t step_obj;
    double y0 = 1.0;
    double yp0 = -0.5;

    memset(&log, 0, sizeof(log));
    memset(&reuse, 0, sizeof(reuse));
    memset(&card, 0, sizeof(card));
    memset(&step_obj, 0, sizeof(step_obj));

    sys = hala_ode_system_create(1, s_decay_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    ASSERT_EQ(hala_ode_system_set_mass(sys, s_double_mass), HALA_OK);
    ASSERT_EQ(hala_ode_system_set_jacobian(sys, s_decay_jac), HALA_OK);
    sys->type = HALA_ODE_DAE_INDEX1;

    ic = hala_ode_ic_create(1, 0.0, &y0);
    ASSERT_NOT_NULL(ic);
    ASSERT_EQ(hala_ode_ic_set_derivatives(ic, &yp0, 1), HALA_OK);

    cfg = hala_ode_config_default(HALA_SOLVER_DOPRI5);
    ASSERT_NOT_NULL(cfg);

    sol = hala_ode_solve(sys, ic, cfg, 1.0);
    ASSERT_NOT_NULL(sol);
    ASSERT_EQ(sol->status, HALA_ODE_SUCCESS);

    ASSERT_EQ(sol->resolved_solver, HALA_SOLVER_DOPRI5);
    ASSERT_EQ(hala_ode_nonlinear_solve_log_build(&log, sol), HALA_OK);
    ASSERT_EQ(hala_ode_jacobian_reuse_record_build(&reuse, sol), HALA_OK);
    ASSERT_EQ(hala_ode_stiffness_diagnostic_card_build(&card, sol), HALA_OK);
    ASSERT_EQ(hala_ode_implicit_step_object_build(&step_obj, sol), HALA_ERR_INVALID_ARG);

    ASSERT_EQ(log.solver, HALA_SOLVER_DOPRI5);
    ASSERT_EQ(reuse.solver, HALA_SOLVER_DOPRI5);
    ASSERT_EQ(card.solver, HALA_SOLVER_DOPRI5);
    ASSERT_FALSE(log.implicit_solver);
    ASSERT_FALSE(reuse.implicit_solver);
    ASSERT_FALSE(card.implicit_solver);
    ASSERT_TRUE(log.has_user_jacobian);
    ASSERT_TRUE(reuse.has_user_jacobian);
    ASSERT_TRUE(card.has_user_jacobian);
    ASSERT_FALSE(log.uses_fd_jacobian);
    ASSERT_FALSE(reuse.uses_fd_jacobian);
    ASSERT_FALSE(card.uses_fd_jacobian);
    ASSERT_TRUE(card.has_mass_matrix);
    ASSERT_FALSE(card.stiff_workflow_active);
    ASSERT_TRUE(card.avg_step_size > 0.0);
    ASSERT_TRUE(card.max_step_size >= card.min_step_size);
    ASSERT_NEAR(log.avg_newton_iter_per_step, 0.0, 0.0);
    ASSERT_NEAR(log.avg_jacobian_eval_per_step, 0.0, 0.0);
    ASSERT_NEAR(reuse.jacobian_refresh_ratio, 0.0, 0.0);
    ASSERT_NEAR(reuse.jacobian_reuse_ratio, 0.0, 0.0);

    hala_ode_stiffness_diagnostic_card_reset(&card);
    hala_ode_jacobian_reuse_record_reset(&reuse);
    hala_ode_nonlinear_solve_log_reset(&log);
    hala_ode_solution_destroy(sol);
    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);
    PASS();
}

TEST(ode_config_and_trajectory_helpers_flow_through_shared_memory_stats) {
    hala_ode_config_t* cfg;
    hala_ode_trajectory_t* traj;
    hala_ode_solution_t* sol;
    hala_mem_stats_t before;
    hala_mem_stats_t during_helpers;
    hala_mem_stats_t during_solution;
    hala_mem_stats_t after;
    const double t_eval[3] = {0.0, 0.5, 1.0};
    double y0[1] = {1.0};
    double y1[1] = {0.5};
    double y2[1] = {0.25};

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    cfg = hala_ode_config_default(HALA_SOLVER_DOPRI5);
    ASSERT_NOT_NULL(cfg);
    ASSERT_EQ(hala_ode_config_set_output_times(cfg, t_eval, 3), HALA_OK);

    traj = hala_ode_trajectory_create(1, 1);
    ASSERT_NOT_NULL(traj);
    ASSERT_EQ(hala_ode_trajectory_append(traj, 0.0, y0, 1), HALA_OK);
    ASSERT_EQ(hala_ode_trajectory_append(traj, 0.5, y1, 1), HALA_OK);
    ASSERT_EQ(hala_ode_trajectory_append(traj, 1.0, y2, 1), HALA_OK);

    during_helpers = hala_mem_get_stats();
    ASSERT_TRUE(during_helpers.alloc_count > before.alloc_count);
    ASSERT_TRUE(during_helpers.bytes_allocated > 0);
    ASSERT_TRUE(during_helpers.peak_bytes >= during_helpers.bytes_allocated);

    ASSERT_EQ(hala_ode_trajectory_finalize(traj), HALA_OK);

    sol = hala_ode_solution_create();
    ASSERT_NOT_NULL(sol);
    sol->events = (hala_ode_event_record_t*)hala_calloc(1u, sizeof(*sol->events));
    ASSERT_NOT_NULL(sol->events);
    sol->n_events_found = 1;

    during_solution = hala_mem_get_stats();
    ASSERT_TRUE(during_solution.alloc_count > during_helpers.alloc_count);
    ASSERT_TRUE(during_solution.bytes_allocated > 0);
    ASSERT_TRUE(during_solution.peak_bytes >= during_solution.bytes_allocated);

    hala_ode_solution_destroy(sol);
    hala_ode_trajectory_destroy(traj);
    hala_ode_config_destroy(cfg);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    PASS();
}

TEST(ode_public_objects_flow_through_shared_memory_stats) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_config_t* cfg;
    hala_mem_stats_t stats;
    hala_ode_event_fn events[1] = {s_half_event};
    hala_ode_sparsity_t sparsity;
    int64_t row_idx[1] = {0};
    int64_t col_idx[1] = {0};
    bool algebraic_mask[1] = {false};
    double params[2] = {1.0, 2.0};
    double t_eval[3] = {0.0, 0.5, 1.0};
    double y0 = 1.0;
    double yp0 = -1.0;

    sparsity.nnz = 1;
    sparsity.row_idx = row_idx;
    sparsity.col_idx = col_idx;

    hala_mem_reset_stats();
    stats = hala_mem_get_stats();
    ASSERT_EQ_I64(stats.bytes_allocated, 0);

    sys = hala_ode_system_create(1, s_decay_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    ASSERT_EQ(hala_ode_system_set_events(sys, events, 1), HALA_OK);
    ASSERT_EQ(hala_ode_system_set_params(sys, params, 2), HALA_OK);
    ASSERT_EQ(hala_ode_system_set_sparsity(sys, &sparsity), HALA_OK);

    ic = hala_ode_ic_create(1, 0.0, &y0);
    ASSERT_NOT_NULL(ic);
    ASSERT_EQ(hala_ode_ic_set_derivatives(ic, &yp0, 1), HALA_OK);
    ASSERT_EQ(hala_ode_ic_set_algebraic_mask(ic, algebraic_mask, 1), HALA_OK);

    cfg = hala_ode_config_default(HALA_SOLVER_DOPRI5);
    ASSERT_NOT_NULL(cfg);
    ASSERT_EQ(hala_ode_config_set_output_times(cfg, t_eval, 3), HALA_OK);

    stats = hala_mem_get_stats();
    ASSERT_TRUE(stats.alloc_count > 0);
    ASSERT_TRUE(stats.bytes_allocated > 0);
    ASSERT_TRUE(stats.peak_bytes >= stats.bytes_allocated);

    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);

    stats = hala_mem_get_stats();
    ASSERT_EQ_I64(stats.bytes_allocated, 0);
    PASS();
}

TEST(event_detector_flow_uses_shared_memory_allocator) {
    hala_ode_system_t* sys;
    hala_ode_config_t* cfg;
    hala_ode_event_detector_t* det;
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;
    hala_ode_event_fn events[1] = {s_half_event};
    double y0 = 1.0;
    double y1 = 0.4;

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    sys = hala_ode_system_create(1, s_decay_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    ASSERT_EQ(hala_ode_system_set_events(sys, events, 1), HALA_OK);

    cfg = hala_ode_config_default(HALA_SOLVER_DOPRI5);
    ASSERT_NOT_NULL(cfg);
    cfg->event_terminal[0] = true;
    cfg->event_direction[0] = -1;

    det = hala_ode_event_detector_create(sys, cfg);
    ASSERT_NOT_NULL(det);
    ASSERT_EQ(hala_ode_event_detector_init(det, 0.0, &y0), HALA_OK);
    ASSERT_TRUE(hala_ode_event_detector_check(det, 0.0, &y0, 1.0, &y1));
    ASSERT_EQ(hala_ode_event_detector_num_records(det), 1);

    during = hala_mem_get_stats();
    ASSERT_TRUE(during.alloc_count > before.alloc_count);
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.peak_bytes >= during.bytes_allocated);

    hala_ode_event_detector_destroy(det);
    hala_ode_config_destroy(cfg);
    hala_ode_system_destroy(sys);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    PASS();
}

TEST(radau_direct_solver_workspaces_flow_through_shared_memory_allocator) {
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;
    hala_ode_result_t result;
    const double* t_data;
    const double* y_data;
    double y0 = 1.0;
    const double expected = exp(-0.1);

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    result = hala_ode_radau(s_decay_rhs, &y0, 1, 0.0, 0.1, 1e-4, 1e-6, s_decay_jac, NULL);
    ASSERT_EQ(result.status, 0);
    ASSERT_NOT_NULL(result.t);
    ASSERT_NOT_NULL(result.y);
    ASSERT_TRUE(result.t->size >= 2);
    ASSERT_TRUE(result.y->size >= result.t->size);

    t_data = (const double*)result.t->data;
    y_data = (const double*)result.y->data;
    ASSERT_NEAR(t_data[result.t->size - 1], 0.1, 1e-12);
    ASSERT_NEAR(y_data[result.t->size - 1], expected, 3e-2);

    during = hala_mem_get_stats();
    ASSERT_TRUE(during.alloc_count > before.alloc_count);
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.peak_bytes > during.bytes_allocated);

    hala_ode_result_free(&result);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    PASS();
}

TEST(ode_solve_runtime_workspaces_flow_through_shared_memory_allocator) {
    hala_ode_system_t* sys;
    hala_ode_ic_t* ic;
    hala_ode_config_t* cfg;
    hala_ode_solution_t* sol;
    hala_mem_stats_t before_solve;
    hala_mem_stats_t during_solve;
    hala_mem_stats_t after_destroy;
    hala_ode_event_fn events[1] = {s_half_event};
    double y0 = 1.0;

    hala_mem_reset_stats();

    sys = hala_ode_system_create(1, s_decay_rhs, NULL);
    ASSERT_NOT_NULL(sys);
    ASSERT_EQ(hala_ode_system_set_events(sys, events, 1), HALA_OK);

    ic = hala_ode_ic_create(1, 0.0, &y0);
    ASSERT_NOT_NULL(ic);

    cfg = hala_ode_config_default(HALA_SOLVER_DOPRI5);
    ASSERT_NOT_NULL(cfg);

    before_solve = hala_mem_get_stats();
    sol = hala_ode_solve(sys, ic, cfg, 1.0);
    ASSERT_NOT_NULL(sol);
    ASSERT_EQ(sol->status, HALA_ODE_SUCCESS);

    during_solve = hala_mem_get_stats();
    ASSERT_TRUE(during_solve.alloc_count > before_solve.alloc_count);
    ASSERT_TRUE(during_solve.bytes_allocated > before_solve.bytes_allocated);
    ASSERT_TRUE(during_solve.peak_bytes >= during_solve.bytes_allocated);

    hala_ode_solution_destroy(sol);
    hala_ode_config_destroy(cfg);
    hala_ode_ic_destroy(ic);
    hala_ode_system_destroy(sys);

    after_destroy = hala_mem_get_stats();
    ASSERT_EQ_I64(after_destroy.bytes_allocated, 0);
    PASS();
}

TEST(direct_cpp_solver_entrypoints_use_shared_allocator_tracking) {
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;
    hala_ode_result_t res;
    double y0[1] = {1.0};
    const double expected = exp(-1.0);

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    res = hala_ode_rk4(s_decay_rhs, y0, 1, 0.0, 1.0, 0.05, NULL);
    s_assert_direct_solver_result(&res, expected, 5e-4);
    during = hala_mem_get_stats();
    s_assert_direct_solver_tracking(before, during);
    hala_ode_result_free(&res);
    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    res = hala_ode_dopri5(s_decay_rhs, y0, 1, 0.0, 1.0, 1e-8, 1e-8, NULL);
    s_assert_direct_solver_result(&res, expected, 1e-6);
    during = hala_mem_get_stats();
    s_assert_direct_solver_tracking(before, during);
    hala_ode_result_free(&res);
    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    res = hala_ode_bdf(s_decay_rhs, y0, 1, 0.0, 1.0, 1e-6, 1e-6, NULL);
    s_assert_direct_solver_result(&res, expected, 3e-2);
    during = hala_mem_get_stats();
    s_assert_direct_solver_tracking(before, during);
    hala_ode_result_free(&res);
    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    res = hala_ode_adams(s_decay_rhs, y0, 1, 0.0, 1.0, 1e-8, 1e-8, NULL);
    s_assert_direct_solver_result(&res, expected, 5e-3);
    during = hala_mem_get_stats();
    s_assert_direct_solver_tracking(before, during);
    hala_ode_result_free(&res);
    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);

    PASS();
}

TEST(direct_radau_solver_entrypoint_uses_shared_allocator_tracking) {
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;
    hala_ode_result_t res;
    double y0[1] = {1.0};
    const double expected = exp(-0.1);

    hala_mem_reset_stats();
    before = hala_mem_get_stats();

    res = hala_ode_radau(s_decay_rhs, y0, 1, 0.0, 0.1, 1e-4, 1e-6, s_decay_jac, NULL);
    s_assert_direct_solver_result(&res, expected, 3e-2);

    during = hala_mem_get_stats();
    s_assert_direct_solver_tracking(before, during);

    hala_ode_result_free(&res);
    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    PASS();
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    TEST_SUITE_BEGIN("hala_numeric_ode_runtime");

    RUN_TEST(public_and_live_trajectory_interpolation_use_linear_fallback_without_derivatives);
    RUN_TEST(unified_solve_dispatches_to_dopri5_when_requested);
    RUN_TEST(unified_solve_honors_requested_output_times);
    RUN_TEST(unified_solve_appends_terminal_event_after_requested_output_times);
    RUN_TEST(unified_solve_rejects_unsorted_output_times);
    RUN_TEST(unified_solve_rejects_unimplemented_delay_system_type);
    RUN_TEST(unified_solve_handles_stochastic_system_type_with_fixed_seed_runtime);
    RUN_TEST(unified_solve_handles_hamiltonian_system_type_with_symplectic_stepper);
    RUN_TEST(bound_event_hooks_fire_during_unified_solve_terminal_event_processing);
    RUN_TEST(bound_event_hooks_clamp_snapshot_dimension_for_large_state_systems);
    RUN_TEST(event_terminal_solution_keeps_root_location_and_state_snapshots);
    RUN_TEST(event_audit_report_builds_formal_arrays_for_terminal_event);
    RUN_TEST(root_location_record_and_jump_state_package_build_from_terminal_event_solution);
    RUN_TEST(unified_solve_preserves_mass_matrix_semantics_for_simple_index1_dae);
    RUN_TEST(unified_solve_honors_requested_output_times_for_mass_matrix_path);
    RUN_TEST(unified_solve_explicit_solver_request_does_not_drop_mass_matrix_semantics);
    RUN_TEST(unified_solve_rejects_nonfinite_mass_matrix_initial_derivative);
    RUN_TEST(unified_solve_allows_full_rank_mass_matrix_path_without_jacobian);
    RUN_TEST(unified_solve_handles_simple_index1_dae_with_algebraic_variable);
    RUN_TEST(unified_solve_honors_requested_output_times_for_index1_dae_with_algebraic_variable);
    RUN_TEST(unified_solve_handles_simple_index1_dae_with_algebraic_variable_without_jacobian);
    RUN_TEST(implicit_runtime_exports_nonlinear_solve_log_and_jacobian_reuse_record);
    RUN_TEST(high_order_explicit_runtime_populates_step_and_error_archives);
    RUN_TEST(rosenbrock_runtime_populates_step_and_error_archives);
    RUN_TEST(implicit_runtime_exports_stiffness_diagnostic_card_and_implicit_step_object);
    RUN_TEST(runtime_formal_diagnostics_follow_effective_implicit_dispatch_for_explicit_dae_request);
    RUN_TEST(runtime_formal_diagnostics_follow_mass_equivalent_explicit_dispatch);
    RUN_TEST(ode_config_and_trajectory_helpers_flow_through_shared_memory_stats);
    RUN_TEST(ode_public_objects_flow_through_shared_memory_stats);
    RUN_TEST(event_detector_flow_uses_shared_memory_allocator);
    RUN_TEST(radau_direct_solver_workspaces_flow_through_shared_memory_allocator);
    RUN_TEST(ode_solve_runtime_workspaces_flow_through_shared_memory_allocator);
    RUN_TEST(direct_cpp_solver_entrypoints_use_shared_allocator_tracking);
    RUN_TEST(direct_radau_solver_entrypoint_uses_shared_allocator_tracking);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
