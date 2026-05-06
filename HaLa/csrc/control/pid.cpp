#include "../include/hala_runtime.h"
#include <cstring>

extern "C" {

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

int hala_control_pid_init(
    hala_pid_controller_t* pid,
    double kp,
    double ki,
    double kd,
    double dt,
    double output_min,
    double output_max
) {
    if (!pid || dt <= 0) return -1;

    pid->kp = kp;
    pid->ki = ki;
    pid->kd = kd;
    pid->dt = dt;
    pid->integral = 0.0;
    pid->prev_error = 0.0;
    pid->output_min = output_min;
    pid->output_max = output_max;
    pid->anti_windup = 1;

    return 0;
}

int hala_control_pid_reset(hala_pid_controller_t* pid) {
    if (!pid) return -1;

    pid->integral = 0.0;
    pid->prev_error = 0.0;

    return 0;
}

int hala_control_pid_compute(
    hala_pid_controller_t* pid,
    double setpoint,
    double measurement,
    double* output
) {
    if (!pid || !output) return -1;

    double error = setpoint - measurement;

    pid->integral += error * pid->dt;

    double derivative = (error - pid->prev_error) / pid->dt;

    double u = pid->kp * error + pid->ki * pid->integral + pid->kd * derivative;

    if (u > pid->output_max) {
        u = pid->output_max;
        if (pid->anti_windup && error * pid->ki > 0) {
            pid->integral -= error * pid->dt;
        }
    } else if (u < pid->output_min) {
        u = pid->output_min;
        if (pid->anti_windup && error * pid->ki < 0) {
            pid->integral -= error * pid->dt;
        }
    }

    *output = u;
    pid->prev_error = error;

    return 0;
}

int hala_control_pid_tune_ziegler_nichols(
    double ku,
    double tu,
    int controller_type,
    double* kp,
    double* ki,
    double* kd
) {
    if (!kp || !ki || !kd || ku <= 0 || tu <= 0) return -1;

    switch (controller_type) {
        case 0:
            *kp = 0.5 * ku;
            *ki = 0.0;
            *kd = 0.0;
            break;
        case 1:
            *kp = 0.45 * ku;
            *ki = 0.54 * ku / tu;
            *kd = 0.0;
            break;
        case 2:
            *kp = 0.6 * ku;
            *ki = 1.2 * ku / tu;
            *kd = 0.075 * ku * tu;
            break;
        default:
            return -2;
    }

    return 0;
}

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

int hala_control_state_space_init(
    hala_state_space_t* ss,
    int n_states,
    int n_inputs,
    int n_outputs
) {
    if (!ss || n_states <= 0 || n_inputs <= 0 || n_outputs <= 0) return -1;

    ss->n_states = n_states;
    ss->n_inputs = n_inputs;
    ss->n_outputs = n_outputs;

    ss->A = (double*)calloc(n_states * n_states, sizeof(double));
    ss->B = (double*)calloc(n_states * n_inputs, sizeof(double));
    ss->C = (double*)calloc(n_outputs * n_states, sizeof(double));
    ss->D = (double*)calloc(n_outputs * n_inputs, sizeof(double));
    ss->x = (double*)calloc(n_states, sizeof(double));

    if (!ss->A || !ss->B || !ss->C || !ss->D || !ss->x) {
        free(ss->A); free(ss->B); free(ss->C); free(ss->D); free(ss->x);
        return -2;
    }

    return 0;
}

int hala_control_state_space_free(hala_state_space_t* ss) {
    if (!ss) return -1;

    free(ss->A);
    free(ss->B);
    free(ss->C);
    free(ss->D);
    free(ss->x);

    memset(ss, 0, sizeof(hala_state_space_t));

    return 0;
}

int hala_control_state_space_step(
    hala_state_space_t* ss,
    const double* u,
    double dt,
    double* y
) {
    if (!ss || !u || !y || dt <= 0) return -1;

    double* x_dot = (double*)malloc(ss->n_states * sizeof(double));
    if (!x_dot) return -2;

    for (int i = 0; i < ss->n_states; i++) {
        x_dot[i] = 0.0;
        for (int j = 0; j < ss->n_states; j++) {
            x_dot[i] += ss->A[i * ss->n_states + j] * ss->x[j];
        }
        for (int j = 0; j < ss->n_inputs; j++) {
            x_dot[i] += ss->B[i * ss->n_inputs + j] * u[j];
        }
    }

    for (int i = 0; i < ss->n_states; i++) {
        ss->x[i] += x_dot[i] * dt;
    }

    for (int i = 0; i < ss->n_outputs; i++) {
        y[i] = 0.0;
        for (int j = 0; j < ss->n_states; j++) {
            y[i] += ss->C[i * ss->n_states + j] * ss->x[j];
        }
        for (int j = 0; j < ss->n_inputs; j++) {
            y[i] += ss->D[i * ss->n_inputs + j] * u[j];
        }
    }

    free(x_dot);
    return 0;
}

}
