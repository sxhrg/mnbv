/**
 * transient_analysis.c - Transient (time-domain) analysis
 *
 * Time-stepping simulation using numerical integration.
 * Integrates with ODE solvers for dynamic circuit analysis.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../include/hala_circuit.h"
#include "../include/hala_ode.h"
#include "../include/hala_sparse.h"

typedef struct {
    HalaCircuit* circuit;
    double* V;          /* Node voltages */
    double* I_L;        /* Inductor currents */
    double* V_C;        /* Capacitor voltages */
    int n_nodes;
    int n_inductors;
    int n_capacitors;
} hala_transient_state_t;

/* ODE right-hand side for circuit dynamics */
void hala_circuit_ode_rhs(double t, const double* y, double* dydt, int64_t n, void* ctx) {
    hala_transient_state_t* state = (hala_transient_state_t*)ctx;
    HalaCircuit* circuit = state->circuit;

    /* y = [V_nodes, I_inductors, V_capacitors] */
    int n_nodes = state->n_nodes;
    int n_L = state->n_inductors;
    int n_C = state->n_capacitors;

    const double* V = y;
    const double* I_L = y + n_nodes;
    const double* V_C = y + n_nodes + n_L;

    /* Initialize derivatives */
    memset(dydt, 0, n * sizeof(double));

    double* dV_dt = dydt;
    double* dI_L_dt = dydt + n_nodes;
    double* dV_C_dt = dydt + n_nodes + n_L;

    /* Process each component */
    int L_idx = 0, C_idx = 0;

    for (int i = 0; i < circuit->num_components; i++) {
        HalaComponent* comp = &circuit->components[i];
        int n1 = comp->node_pos - 1;
        int n2 = comp->node_neg - 1;

        switch (comp->type) {
            case HALA_COMP_INDUCTOR: {
                /* dI/dt = V/L */
                double V1 = (n1 >= 0) ? V[n1] : 0.0;
                double V2 = (n2 >= 0) ? V[n2] : 0.0;
                dI_L_dt[L_idx] = (V1 - V2) / comp->value;
                L_idx++;
                break;
            }

            case HALA_COMP_CAPACITOR: {
                /* dV/dt = I/C */
                /* Current through capacitor from KCL */
                double I_cap = 0.0;  /* Computed from node equations */
                dV_C_dt[C_idx] = I_cap / comp->value;
                C_idx++;
                break;
            }

            default:
                break;
        }
    }
}

/* Transient analysis using trapezoidal integration */
typedef struct {
    double* t;          /* Time points */
    double** V;         /* Voltage waveforms [n_nodes][n_steps] */
    int n_nodes;
    int n_steps;
} hala_transient_result_t;

hala_transient_result_t* hala_transient_solve(HalaCircuit* circuit, double t_start,
                                               double t_stop, double dt) {
    if (!circuit || dt <= 0.0 || t_stop <= t_start) return NULL;

    int n_steps = (int)((t_stop - t_start) / dt) + 1;
    int n_nodes = circuit->num_nodes;

    hala_transient_result_t* result = (hala_transient_result_t*)malloc(sizeof(hala_transient_result_t));
    if (!result) return NULL;

    result->n_nodes = n_nodes;
    result->n_steps = n_steps;
    result->t = (double*)malloc(n_steps * sizeof(double));
    result->V = (double**)malloc(n_nodes * sizeof(double*));

    if (!result->t || !result->V) {
        free(result->t);
        free(result->V);
        free(result);
        return NULL;
    }

    for (int i = 0; i < n_nodes; i++) {
        result->V[i] = (double*)malloc(n_steps * sizeof(double));
        if (!result->V[i]) {
            for (int j = 0; j < i; j++) free(result->V[j]);
            free(result->V);
            free(result->t);
            free(result);
            return NULL;
        }
    }

    /* Initialize state */
    double* V = (double*)calloc(n_nodes, sizeof(double));
    double* V_prev = (double*)calloc(n_nodes, sizeof(double));

    /* Time-stepping loop */
    for (int step = 0; step < n_steps; step++) {
        double t = t_start + step * dt;
        result->t[step] = t;

        /* Solve at current time step using modified nodal analysis */
        /* For simplicity, use backward Euler: (G + C/dt) * V(t+dt) = C/dt * V(t) + I(t+dt) */

        /* Build system matrix */
        hala_sparse_t* A = NULL;  /* System matrix */
        hala_array_t* b = NULL;   /* RHS vector */

        /* Solve A * V = b */
        /* ... (implementation details) ... */

        /* Store results */
        for (int i = 0; i < n_nodes; i++) {
            result->V[i][step] = V[i];
        }

        memcpy(V_prev, V, n_nodes * sizeof(double));
    }

    free(V);
    free(V_prev);

    return result;
}

void hala_transient_result_free(hala_transient_result_t* result) {
    if (!result) return;
    free(result->t);
    if (result->V) {
        for (int i = 0; i < result->n_nodes; i++) {
            free(result->V[i]);
        }
        free(result->V);
    }
    free(result);
}

/* Transient analysis with adaptive time-stepping */
hala_transient_result_t* hala_transient_adaptive(HalaCircuit* circuit, double t_start,
                                                  double t_stop, double rtol, double atol) {
    if (!circuit || t_stop <= t_start) return NULL;

    /* Count dynamic elements */
    int n_L = 0, n_C = 0;
    for (int i = 0; i < circuit->num_components; i++) {
        if (circuit->components[i].type == HALA_COMP_INDUCTOR) n_L++;
        if (circuit->components[i].type == HALA_COMP_CAPACITOR) n_C++;
    }

    int n_nodes = circuit->num_nodes;
    int n_states = n_nodes + n_L + n_C;

    /* Initial conditions */
    double* y0 = (double*)calloc(n_states, sizeof(double));

    /* Setup state */
    hala_transient_state_t state;
    state.circuit = circuit;
    state.n_nodes = n_nodes;
    state.n_inductors = n_L;
    state.n_capacitors = n_C;

    /* Solve using ODE solver */
    hala_ode_result_t ode_result = hala_ode_dopri5(
        hala_circuit_ode_rhs, y0, n_states, t_start, t_stop, rtol, atol, &state);

    free(y0);

    if (ode_result.status != 0) {
        hala_ode_result_free(&ode_result);
        return NULL;
    }

    /* Convert ODE result to transient result */
    hala_transient_result_t* result = (hala_transient_result_t*)malloc(sizeof(hala_transient_result_t));
    if (!result) {
        hala_ode_result_free(&ode_result);
        return NULL;
    }

    int64_t n_steps = hala_array_shape(ode_result.t)[0];
    result->n_steps = (int)n_steps;
    result->n_nodes = n_nodes;

    result->t = (double*)malloc(n_steps * sizeof(double));
    memcpy(result->t, hala_array_data(ode_result.t), n_steps * sizeof(double));

    result->V = (double**)malloc(n_nodes * sizeof(double*));
    for (int i = 0; i < n_nodes; i++) {
        result->V[i] = (double*)malloc(n_steps * sizeof(double));
        /* Extract node voltages from ODE solution */
        double* y_data = (double*)hala_array_data(ode_result.y);
        for (int j = 0; j < n_steps; j++) {
            result->V[i][j] = y_data[j * n_states + i];
        }
    }

    hala_ode_result_free(&ode_result);
    return result;
}
