/**
 * motor_models.c - Electric motor models
 *
 * Implements induction motor, synchronous motor, and DC motor models.
 * Supports dynamic simulation and steady-state analysis.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <complex.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* Induction motor parameters */
typedef struct {
    double P;           /* Number of poles */
    double Rs;          /* Stator resistance [Ohm] */
    double Rr;          /* Rotor resistance [Ohm] */
    double Xs;          /* Stator reactance [Ohm] */
    double Xr;          /* Rotor reactance [Ohm] */
    double Xm;          /* Magnetizing reactance [Ohm] */
    double J;           /* Moment of inertia [kg·m²] */
    double rated_power; /* Rated power [W] */
    double rated_voltage; /* Rated voltage [V] */
    double rated_freq;  /* Rated frequency [Hz] */
} hala_induction_motor_t;

/* Motor state */
typedef struct {
    double omega_m;     /* Mechanical speed [rad/s] */
    double theta_m;     /* Rotor position [rad] */
    double Te;          /* Electromagnetic torque [N·m] */
    double Tl;          /* Load torque [N·m] */
    double slip;        /* Slip */
    double complex Is;  /* Stator current [A] */
    double complex Ir;  /* Rotor current [A] */
} hala_motor_state_t;

/* Create induction motor */
hala_induction_motor_t* hala_induction_motor_create(double rated_power, double rated_voltage,
                                                     double rated_freq, int poles) {
    hala_induction_motor_t* motor = (hala_induction_motor_t*)malloc(sizeof(hala_induction_motor_t));
    if (!motor) return NULL;

    motor->P = poles;
    motor->rated_power = rated_power;
    motor->rated_voltage = rated_voltage;
    motor->rated_freq = rated_freq;

    /* Typical parameter estimation (simplified) */
    double base_Z = rated_voltage * rated_voltage / rated_power;
    motor->Rs = 0.01 * base_Z;
    motor->Rr = 0.01 * base_Z;
    motor->Xs = 0.1 * base_Z;
    motor->Xr = 0.1 * base_Z;
    motor->Xm = 3.0 * base_Z;
    motor->J = rated_power / 1000.0;  /* Rough estimate */

    return motor;
}

void hala_induction_motor_destroy(hala_induction_motor_t* motor) {
    free(motor);
}

/* Calculate synchronous speed */
double hala_motor_sync_speed(hala_induction_motor_t* motor, double freq) {
    return 4.0 * M_PI * freq / motor->P;  /* rad/s */
}

/* Steady-state torque-slip characteristic */
double hala_induction_motor_torque(hala_induction_motor_t* motor, double slip, double voltage, double freq) {
    if (fabs(slip) < 1e-10) return 0.0;

    double omega_s = 2.0 * M_PI * freq;

    /* Thevenin equivalent */
    double complex Zth = (I * omega_s * motor->Xm * (motor->Rs + I * omega_s * motor->Xs)) /
                         (motor->Rs + I * omega_s * (motor->Xs + motor->Xm));
    double Vth = cabs(voltage * motor->Xm / (motor->Rs + I * omega_s * (motor->Xs + motor->Xm)));
    double Rth = creal(Zth);
    double Xth = cimag(Zth);

    /* Torque equation */
    double Rr_s = motor->Rr / slip;
    double Z_sq = (Rth + Rr_s) * (Rth + Rr_s) + (Xth + motor->Xr) * (Xth + motor->Xr);

    double P_poles = motor->P / 2.0;
    double Te = P_poles * (Vth * Vth * Rr_s) / (omega_s * Z_sq);

    return Te;
}

/* Calculate motor current */
double complex hala_induction_motor_current(hala_induction_motor_t* motor, double slip,
                                             double voltage, double freq) {
    double omega_s = 2.0 * M_PI * freq;

    if (fabs(slip) < 1e-10) slip = 1e-10;

    double complex Z_rotor = motor->Rr / slip + I * omega_s * motor->Xr;
    double complex Z_mag = I * omega_s * motor->Xm;
    double complex Z_parallel = (Z_rotor * Z_mag) / (Z_rotor + Z_mag);
    double complex Z_total = motor->Rs + I * omega_s * motor->Xs + Z_parallel;

    double complex Is = voltage / Z_total;

    return Is;
}

/* Dynamic motor model (ODE right-hand side) */
void hala_induction_motor_dynamics(double t, const double* y, double* dydt, int64_t n, void* ctx) {
    hala_induction_motor_t* motor = (hala_induction_motor_t*)ctx;

    /* State: [omega_m, theta_m, psi_ds, psi_qs, psi_dr, psi_qr] */
    double omega_m = y[0];
    double theta_m = y[1];

    /* Simplified dynamics - full dq model needed */
    double omega_s = 2.0 * M_PI * motor->rated_freq;
    double slip = (omega_s - omega_m * motor->P / 2.0) / omega_s;

    double Te = hala_induction_motor_torque(motor, slip, motor->rated_voltage, motor->rated_freq);
    double Tl = 0.0;  /* Load torque from context */

    /* Mechanical equation */
    dydt[0] = (Te - Tl) / motor->J;  /* d(omega_m)/dt */
    dydt[1] = omega_m;                /* d(theta_m)/dt */

    /* Electrical dynamics (simplified) */
    for (int i = 2; i < n; i++) {
        dydt[i] = 0.0;
    }
}

/* Synchronous motor (PMSM) model */
typedef struct {
    double P;           /* Number of poles */
    double Rs;          /* Stator resistance [Ohm] */
    double Ld;          /* d-axis inductance [H] */
    double Lq;          /* q-axis inductance [H] */
    double lambda_m;    /* Permanent magnet flux linkage [Wb] */
    double J;           /* Moment of inertia [kg·m²] */
    double B;           /* Damping coefficient [N·m·s/rad] */
} hala_pmsm_motor_t;

/* PMSM torque equation */
double hala_pmsm_torque(hala_pmsm_motor_t* motor, double id, double iq) {
    double P_poles = motor->P / 2.0;
    double Te = 1.5 * P_poles * (motor->lambda_m * iq + (motor->Ld - motor->Lq) * id * iq);
    return Te;
}

/* DC motor model */
typedef struct {
    double Ra;          /* Armature resistance [Ohm] */
    double La;          /* Armature inductance [H] */
    double Ke;          /* Back-EMF constant [V·s/rad] */
    double Kt;          /* Torque constant [N·m/A] */
    double J;           /* Moment of inertia [kg·m²] */
    double B;           /* Damping coefficient [N·m·s/rad] */
} hala_dc_motor_t;

/* DC motor dynamics */
void hala_dc_motor_dynamics(double t, const double* y, double* dydt, int64_t n, void* ctx) {
    hala_dc_motor_t* motor = (hala_dc_motor_t*)ctx;

    /* State: [ia, omega_m, theta_m] */
    double ia = y[0];
    double omega_m = y[1];

    /* Assume constant voltage input */
    double Va = 24.0;  /* Should come from context */
    double Tl = 0.0;   /* Load torque */

    /* Electrical equation: La * dia/dt = Va - Ra*ia - Ke*omega_m */
    dydt[0] = (Va - motor->Ra * ia - motor->Ke * omega_m) / motor->La;

    /* Mechanical equation: J * domega/dt = Kt*ia - B*omega_m - Tl */
    dydt[1] = (motor->Kt * ia - motor->B * omega_m - Tl) / motor->J;

    /* Position */
    dydt[2] = omega_m;
}

/* Motor starting analysis */
typedef struct {
    double* time;
    double* speed;
    double* torque;
    double* current;
    int n_points;
} hala_motor_starting_result_t;

hala_motor_starting_result_t* hala_motor_starting_analysis(hala_induction_motor_t* motor,
                                                            double voltage, double freq,
                                                            double t_end, double dt) {
    hala_motor_starting_result_t* result = (hala_motor_starting_result_t*)malloc(sizeof(hala_motor_starting_result_t));
    if (!result) return NULL;

    int n_points = (int)(t_end / dt) + 1;
    result->n_points = n_points;
    result->time = (double*)malloc(n_points * sizeof(double));
    result->speed = (double*)malloc(n_points * sizeof(double));
    result->torque = (double*)malloc(n_points * sizeof(double));
    result->current = (double*)malloc(n_points * sizeof(double));

    if (!result->time || !result->speed || !result->torque || !result->current) {
        free(result->time);
        free(result->speed);
        free(result->torque);
        free(result->current);
        free(result);
        return NULL;
    }

    /* Simplified starting simulation */
    double omega_s = hala_motor_sync_speed(motor, freq);
    double omega = 0.0;

    for (int i = 0; i < n_points; i++) {
        double t = i * dt;
        result->time[i] = t;

        double slip = (omega_s - omega) / omega_s;
        double Te = hala_induction_motor_torque(motor, slip, voltage, freq);
        double complex Is = hala_induction_motor_current(motor, slip, voltage, freq);

        result->speed[i] = omega;
        result->torque[i] = Te;
        result->current[i] = cabs(Is);

        /* Simple Euler integration */
        double Tl = 0.1 * motor->rated_power / omega_s;  /* Constant load */
        double domega = (Te - Tl) / motor->J * dt;
        omega += domega;

        if (omega > omega_s) omega = omega_s * 0.99;
    }

    return result;
}

void hala_motor_starting_result_free(hala_motor_starting_result_t* result) {
    if (!result) return;
    free(result->time);
    free(result->speed);
    free(result->torque);
    free(result->current);
    free(result);
}
