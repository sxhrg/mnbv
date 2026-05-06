#ifndef HALA_CONTROL_CORE_H
#define HALA_CONTROL_CORE_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    double kp;
    double ki;
    double kd;
    double integral;
    double prev_error;
    double output_min;
    double output_max;
    double dt;
    int anti_windup;
} hala_pid_controller_t;

typedef struct {
    int n_states;
    int n_inputs;
    int n_outputs;
    double* A;
    double* B;
    double* C;
    double* D;
    double* x;
} hala_state_space_t;

typedef struct {
    int n_states;
    int n_inputs;
    int n_outputs;
    int horizon;
    double* Q;
    double* R;
    double* P;
    double* x_ref;
    double* u_ref;
} hala_mpc_controller_t;

typedef struct {
    int n_states;
    int n_inputs;
    double* theta;
    double* P;
    double gamma;
    double lambda;
} hala_adaptive_controller_t;

int hala_control_pid_init(
    hala_pid_controller_t* pid,
    double kp,
    double ki,
    double kd,
    double dt,
    double output_min,
    double output_max
);

int hala_control_pid_reset(hala_pid_controller_t* pid);

int hala_control_pid_compute(
    hala_pid_controller_t* pid,
    double setpoint,
    double measurement,
    double* output
);

int hala_control_pid_tune_ziegler_nichols(
    double ku,
    double tu,
    int controller_type,
    double* kp,
    double* ki,
    double* kd
);

int hala_control_state_space_init(
    hala_state_space_t* ss,
    int n_states,
    int n_inputs,
    int n_outputs
);

int hala_control_state_space_free(hala_state_space_t* ss);

int hala_control_state_space_step(
    hala_state_space_t* ss,
    const double* u,
    double dt,
    double* y
);

int hala_control_lqr_solve(
    const double* A,
    const double* B,
    const double* Q,
    const double* R,
    int n_states,
    int n_inputs,
    int max_iter,
    double tolerance,
    double* K
);

int hala_control_lqr_compute(
    const double* K,
    const double* x,
    const double* x_ref,
    int n_states,
    int n_inputs,
    double* u
);

int hala_control_mpc_init(
    hala_mpc_controller_t* mpc,
    int n_states,
    int n_inputs,
    int n_outputs,
    int horizon
);

int hala_control_mpc_free(hala_mpc_controller_t* mpc);

int hala_control_mpc_solve(
    hala_mpc_controller_t* mpc,
    const double* A,
    const double* B,
    const double* x0,
    double* u_opt
);

int hala_control_adaptive_init(
    hala_adaptive_controller_t* ctrl,
    int n_states,
    int n_inputs,
    double gamma,
    double lambda
);

int hala_control_adaptive_free(hala_adaptive_controller_t* ctrl);

int hala_control_adaptive_update(
    hala_adaptive_controller_t* ctrl,
    const double* x,
    const double* y,
    double y_ref,
    double dt
);

int hala_control_adaptive_compute(
    const hala_adaptive_controller_t* ctrl,
    const double* x,
    double* u
);

int hala_control_lyapunov_stability_check(
    const double* A,
    int n,
    double* eigenvalues_real,
    double* eigenvalues_imag
);

int hala_control_system_identification_arx(
    const double* u,
    const double* y,
    int n_samples,
    int na,
    int nb,
    int nk,
    double* a_coeffs,
    double* b_coeffs
);

#ifdef __cplusplus
}
#endif

#endif
