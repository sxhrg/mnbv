/**
 * dc_analysis.c - DC operating point analysis
 *
 * Solves nonlinear DC circuits using Newton-Raphson iteration.
 * Handles diodes, transistors, and other nonlinear devices.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../include/hala_circuit.h"
#include "../include/hala_sparse.h"

#define MAX_NR_ITER 100
#define NR_TOL 1e-6
#define NR_DAMPING 1.0

typedef struct {
    double* V;      /* Node voltages */
    double* F;      /* Residual vector */
    double* dV;     /* Voltage update */
    int n;          /* Number of nodes */
} hala_dc_state_t;

/* Initialize DC analysis state */
hala_dc_state_t* hala_dc_state_create(int n) {
    hala_dc_state_t* state = (hala_dc_state_t*)malloc(sizeof(hala_dc_state_t));
    if (!state) return NULL;

    state->n = n;
    state->V = (double*)calloc(n, sizeof(double));
    state->F = (double*)calloc(n, sizeof(double));
    state->dV = (double*)calloc(n, sizeof(double));

    if (!state->V || !state->F || !state->dV) {
        free(state->V);
        free(state->F);
        free(state->dV);
        free(state);
        return NULL;
    }

    return state;
}

void hala_dc_state_destroy(hala_dc_state_t* state) {
    if (!state) return;
    free(state->V);
    free(state->F);
    free(state->dV);
    free(state);
}

/* Evaluate circuit residual F(V) = I(V) - I_source */
int hala_dc_eval_residual(HalaCircuit* circuit, const double* V, double* F) {
    int n = circuit->num_nodes;
    memset(F, 0, n * sizeof(double));

    for (int i = 0; i < circuit->num_components; i++) {
        HalaComponent* comp = &circuit->components[i];
        int n1 = comp->node_pos - 1;
        int n2 = comp->node_neg - 1;

        switch (comp->type) {
            case HALA_COMP_RESISTOR: {
                if (comp->value <= 0.0) continue;
                double V1 = (n1 >= 0) ? V[n1] : 0.0;
                double V2 = (n2 >= 0) ? V[n2] : 0.0;
                double I = (V1 - V2) / comp->value;

                if (n1 >= 0) F[n1] -= I;
                if (n2 >= 0) F[n2] += I;
                break;
            }

            case HALA_COMP_ISOURCE: {
                if (n1 >= 0) F[n1] -= comp->value;
                if (n2 >= 0) F[n2] += comp->value;
                break;
            }

            case HALA_COMP_DIODE: {
                double V1 = (n1 >= 0) ? V[n1] : 0.0;
                double V2 = (n2 >= 0) ? V[n2] : 0.0;
                double Vd = V1 - V2;

                double Is = comp->aux;
                double Vt = comp->aux2;
                double Id;

                if (Vd / Vt > 80.0) {
                    double exp_80 = exp(80.0);
                    Id = Is * exp_80 * (1.0 + Vd / Vt - 80.0);
                } else if (Vd / Vt < -80.0) {
                    Id = -Is;
                } else {
                    Id = Is * (exp(Vd / Vt) - 1.0);
                }

                if (n1 >= 0) F[n1] -= Id;
                if (n2 >= 0) F[n2] += Id;
                break;
            }

            default:
                break;
        }
    }

    return 0;
}

/* Build Jacobian matrix J = dF/dV */
hala_sparse_t* hala_dc_build_jacobian(HalaCircuit* circuit, const double* V) {
    int n = circuit->num_nodes;
    int nnz_estimate = circuit->num_components * 4;

    double* data = (double*)malloc(nnz_estimate * sizeof(double));
    int64_t* row = (int64_t*)malloc(nnz_estimate * sizeof(int64_t));
    int64_t* col = (int64_t*)malloc(nnz_estimate * sizeof(int64_t));
    int nnz = 0;

    for (int i = 0; i < circuit->num_components; i++) {
        HalaComponent* comp = &circuit->components[i];
        int n1 = comp->node_pos - 1;
        int n2 = comp->node_neg - 1;

        switch (comp->type) {
            case HALA_COMP_RESISTOR: {
                if (comp->value <= 0.0) continue;
                double G = 1.0 / comp->value;

                if (n1 >= 0) {
                    data[nnz] = G; row[nnz] = n1; col[nnz] = n1; nnz++;
                    if (n2 >= 0) {
                        data[nnz] = -G; row[nnz] = n1; col[nnz] = n2; nnz++;
                    }
                }
                if (n2 >= 0) {
                    data[nnz] = G; row[nnz] = n2; col[nnz] = n2; nnz++;
                    if (n1 >= 0) {
                        data[nnz] = -G; row[nnz] = n2; col[nnz] = n1; nnz++;
                    }
                }
                break;
            }

            case HALA_COMP_DIODE: {
                double V1 = (n1 >= 0) ? V[n1] : 0.0;
                double V2 = (n2 >= 0) ? V[n2] : 0.0;
                double Vd = V1 - V2;

                double Is = comp->aux;
                double Vt = comp->aux2;
                double Gd;

                if (Vd / Vt > 80.0) {
                    Gd = Is * exp(80.0) / Vt;
                } else if (Vd / Vt < -80.0) {
                    Gd = 1e-12;
                } else {
                    Gd = Is * exp(Vd / Vt) / Vt;
                }

                if (n1 >= 0) {
                    data[nnz] = Gd; row[nnz] = n1; col[nnz] = n1; nnz++;
                    if (n2 >= 0) {
                        data[nnz] = -Gd; row[nnz] = n1; col[nnz] = n2; nnz++;
                    }
                }
                if (n2 >= 0) {
                    data[nnz] = Gd; row[nnz] = n2; col[nnz] = n2; nnz++;
                    if (n1 >= 0) {
                        data[nnz] = -Gd; row[nnz] = n2; col[nnz] = n1; nnz++;
                    }
                }
                break;
            }

            default:
                break;
        }
    }

    /* Create sparse matrix */
    int64_t shape[1] = {nnz};
    hala_array_t* data_arr = hala_array_from_data(data, 1, shape, HALA_DTYPE_F64);
    hala_array_t* row_arr = hala_array_from_data(row, 1, shape, HALA_DTYPE_I64);
    hala_array_t* col_arr = hala_array_from_data(col, 1, shape, HALA_DTYPE_I64);

    hala_coo_t* coo = hala_sparse_coo(data_arr, row_arr, col_arr, n, n);
    hala_sparse_t* J = hala_coo_to_csr(coo);

    hala_coo_free(coo);
    hala_array_unref(data_arr);
    hala_array_unref(row_arr);
    hala_array_unref(col_arr);

    return J;
}

/* Newton-Raphson DC solver */
int hala_dc_solve_newton(HalaCircuit* circuit, double* V_out) {
    if (!circuit || !V_out) return -1;

    int n = circuit->num_nodes;
    hala_dc_state_t* state = hala_dc_state_create(n);
    if (!state) return -1;

    /* Initial guess: all zeros */
    memset(state->V, 0, n * sizeof(double));

    int converged = 0;
    for (int iter = 0; iter < MAX_NR_ITER; iter++) {
        /* Evaluate residual F(V) */
        hala_dc_eval_residual(circuit, state->V, state->F);

        /* Check convergence */
        double norm_F = 0.0;
        for (int i = 0; i < n; i++) {
            norm_F += state->F[i] * state->F[i];
        }
        norm_F = sqrt(norm_F);

        if (norm_F < NR_TOL) {
            converged = 1;
            break;
        }

        /* Build Jacobian J = dF/dV */
        hala_sparse_t* J = hala_dc_build_jacobian(circuit, state->V);
        if (!J) {
            hala_dc_state_destroy(state);
            return -1;
        }

        /* Solve J * dV = -F */
        int64_t shape[1] = {n};
        hala_array_t* F_arr = hala_array_from_data(state->F, 1, shape, HALA_DTYPE_F64);

        /* Negate F */
        double* F_data = (double*)hala_array_data(F_arr);
        for (int i = 0; i < n; i++) F_data[i] = -F_data[i];

        hala_sparse_solve_result_t result = hala_sparse_gmres(J, F_arr, 30, 1e-9, 100);

        if (!result.converged) {
            hala_sparse_unref(J);
            hala_array_unref(F_arr);
            hala_array_unref(result.x);
            hala_dc_state_destroy(state);
            return -1;
        }

        /* Update: V = V + damping * dV */
        double* dV_data = (double*)hala_array_data(result.x);
        for (int i = 0; i < n; i++) {
            state->V[i] += NR_DAMPING * dV_data[i];
        }

        hala_sparse_unref(J);
        hala_array_unref(F_arr);
        hala_array_unref(result.x);
    }

    if (converged) {
        memcpy(V_out, state->V, n * sizeof(double));
    }

    hala_dc_state_destroy(state);
    return converged ? 0 : -1;
}
