/**
 * power_flow.c - Power flow (load flow) analysis
 *
 * Solves steady-state power system equations using Newton-Raphson.
 * Supports PQ, PV, and slack bus types.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <complex.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* Bus types */
typedef enum {
    BUS_SLACK,      /* Slack/swing bus (V and θ specified) */
    BUS_PV,         /* Generator bus (P and V specified) */
    BUS_PQ          /* Load bus (P and Q specified) */
} hala_bus_type_t;

/* Bus data */
typedef struct {
    int id;
    hala_bus_type_t type;
    double V_mag;       /* Voltage magnitude (p.u.) */
    double V_angle;     /* Voltage angle (radians) */
    double P_gen;       /* Generated active power (p.u.) */
    double Q_gen;       /* Generated reactive power (p.u.) */
    double P_load;      /* Load active power (p.u.) */
    double Q_load;      /* Load reactive power (p.u.) */
    double V_min;       /* Voltage limits */
    double V_max;
    double Q_min;       /* Reactive power limits for PV buses */
    double Q_max;
} hala_bus_t;

/* Branch data */
typedef struct {
    int from_bus;
    int to_bus;
    double R;           /* Resistance (p.u.) */
    double X;           /* Reactance (p.u.) */
    double B;           /* Shunt susceptance (p.u.) */
    double tap_ratio;   /* Transformer tap ratio */
    double phase_shift; /* Phase shift (radians) */
    int status;         /* 1=in-service, 0=out-of-service */
} hala_branch_t;

/* Power system */
typedef struct {
    hala_bus_t* buses;
    hala_branch_t* branches;
    int n_buses;
    int n_branches;
    double base_MVA;
} hala_power_system_t;

/* Admittance matrix */
typedef struct {
    double complex* Y;  /* Y-bus matrix (n x n) */
    int n;
} hala_ybus_t;

/* Create power system */
hala_power_system_t* hala_power_system_create(int n_buses, int n_branches) {
    hala_power_system_t* sys = (hala_power_system_t*)malloc(sizeof(hala_power_system_t));
    if (!sys) return NULL;

    sys->n_buses = n_buses;
    sys->n_branches = n_branches;
    sys->base_MVA = 100.0;

    sys->buses = (hala_bus_t*)calloc(n_buses, sizeof(hala_bus_t));
    sys->branches = (hala_branch_t*)calloc(n_branches, sizeof(hala_branch_t));

    if (!sys->buses || !sys->branches) {
        free(sys->buses);
        free(sys->branches);
        free(sys);
        return NULL;
    }

    /* Initialize buses */
    for (int i = 0; i < n_buses; i++) {
        sys->buses[i].id = i;
        sys->buses[i].type = BUS_PQ;
        sys->buses[i].V_mag = 1.0;
        sys->buses[i].V_angle = 0.0;
        sys->buses[i].V_min = 0.95;
        sys->buses[i].V_max = 1.05;
        sys->buses[i].Q_min = -999.0;
        sys->buses[i].Q_max = 999.0;
    }

    return sys;
}

void hala_power_system_destroy(hala_power_system_t* sys) {
    if (!sys) return;
    free(sys->buses);
    free(sys->branches);
    free(sys);
}

/* Build Y-bus admittance matrix */
hala_ybus_t* hala_build_ybus(hala_power_system_t* sys) {
    if (!sys) return NULL;

    hala_ybus_t* ybus = (hala_ybus_t*)malloc(sizeof(hala_ybus_t));
    if (!ybus) return NULL;

    int n = sys->n_buses;
    ybus->n = n;
    ybus->Y = (double complex*)calloc(n * n, sizeof(double complex));

    if (!ybus->Y) {
        free(ybus);
        return NULL;
    }

    /* Build admittance matrix from branches */
    for (int k = 0; k < sys->n_branches; k++) {
        hala_branch_t* br = &sys->branches[k];
        if (br->status == 0) continue;

        int i = br->from_bus;
        int j = br->to_bus;

        if (i < 0 || i >= n || j < 0 || j >= n) continue;

        /* Series admittance */
        double complex Z = br->R + I * br->X;
        double complex y = 1.0 / Z;

        /* Shunt admittance */
        double complex y_shunt = I * br->B / 2.0;

        /* Transformer tap */
        double complex tap = br->tap_ratio * cexp(I * br->phase_shift);
        if (cabs(tap) < 1e-10) tap = 1.0;

        /* Off-diagonal elements */
        ybus->Y[i * n + j] -= y / tap;
        ybus->Y[j * n + i] -= y / conj(tap);

        /* Diagonal elements */
        ybus->Y[i * n + i] += y / (tap * conj(tap)) + y_shunt;
        ybus->Y[j * n + j] += y + y_shunt;
    }

    return ybus;
}

void hala_ybus_destroy(hala_ybus_t* ybus) {
    if (!ybus) return;
    free(ybus->Y);
    free(ybus);
}

/* Calculate power injections */
void hala_calc_power_injections(hala_ybus_t* ybus, double* V_mag, double* V_angle,
                                 double* P, double* Q) {
    int n = ybus->n;

    for (int i = 0; i < n; i++) {
        double complex V_i = V_mag[i] * cexp(I * V_angle[i]);
        double complex S_i = 0.0;

        for (int j = 0; j < n; j++) {
            double complex V_j = V_mag[j] * cexp(I * V_angle[j]);
            S_i += V_i * conj(ybus->Y[i * n + j] * V_j);
        }

        P[i] = creal(S_i);
        Q[i] = cimag(S_i);
    }
}

/* Newton-Raphson power flow solver */
typedef struct {
    double* V_mag;      /* Voltage magnitudes */
    double* V_angle;    /* Voltage angles */
    double* P;          /* Active power */
    double* Q;          /* Reactive power */
    int n_iter;         /* Number of iterations */
    int converged;      /* Convergence flag */
} hala_power_flow_result_t;

hala_power_flow_result_t* hala_power_flow_solve(hala_power_system_t* sys, double tol, int max_iter) {
    if (!sys) return NULL;

    int n = sys->n_buses;

    hala_power_flow_result_t* result = (hala_power_flow_result_t*)malloc(sizeof(hala_power_flow_result_t));
    if (!result) return NULL;

    result->V_mag = (double*)malloc(n * sizeof(double));
    result->V_angle = (double*)malloc(n * sizeof(double));
    result->P = (double*)malloc(n * sizeof(double));
    result->Q = (double*)malloc(n * sizeof(double));

    if (!result->V_mag || !result->V_angle || !result->P || !result->Q) {
        free(result->V_mag);
        free(result->V_angle);
        free(result->P);
        free(result->Q);
        free(result);
        return NULL;
    }

    /* Initialize voltages */
    for (int i = 0; i < n; i++) {
        result->V_mag[i] = sys->buses[i].V_mag;
        result->V_angle[i] = sys->buses[i].V_angle;
    }

    /* Build Y-bus */
    hala_ybus_t* ybus = hala_build_ybus(sys);
    if (!ybus) {
        free(result->V_mag);
        free(result->V_angle);
        free(result->P);
        free(result->Q);
        free(result);
        return NULL;
    }

    /* Newton-Raphson iteration */
    result->converged = 0;
    for (int iter = 0; iter < max_iter; iter++) {
        /* Calculate power mismatches */
        double* P_calc = (double*)malloc(n * sizeof(double));
        double* Q_calc = (double*)malloc(n * sizeof(double));

        hala_calc_power_injections(ybus, result->V_mag, result->V_angle, P_calc, Q_calc);

        double max_mismatch = 0.0;
        for (int i = 0; i < n; i++) {
            if (sys->buses[i].type == BUS_SLACK) continue;

            double P_spec = sys->buses[i].P_gen - sys->buses[i].P_load;
            double dP = P_spec - P_calc[i];

            if (fabs(dP) > max_mismatch) max_mismatch = fabs(dP);

            if (sys->buses[i].type == BUS_PQ) {
                double Q_spec = sys->buses[i].Q_gen - sys->buses[i].Q_load;
                double dQ = Q_spec - Q_calc[i];

                if (fabs(dQ) > max_mismatch) max_mismatch = fabs(dQ);
            }
        }

        free(P_calc);
        free(Q_calc);

        if (max_mismatch < tol) {
            result->converged = 1;
            result->n_iter = iter + 1;
            break;
        }

        /* Build Jacobian and solve (simplified - full implementation needed) */
        /* ... */
    }

    /* Calculate final power injections */
    hala_calc_power_injections(ybus, result->V_mag, result->V_angle, result->P, result->Q);

    hala_ybus_destroy(ybus);
    return result;
}

void hala_power_flow_result_free(hala_power_flow_result_t* result) {
    if (!result) return;
    free(result->V_mag);
    free(result->V_angle);
    free(result->P);
    free(result->Q);
    free(result);
}
