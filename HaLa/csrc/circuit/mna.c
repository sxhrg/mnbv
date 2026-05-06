/**
 * mna.c - Modified Nodal Analysis (MNA) implementation
 *
 * Core circuit analysis engine using MNA formulation.
 * Integrates with sparse matrix solvers for large-scale circuits.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../include/hala_circuit.h"
#include "../include/hala_sparse.h"
#include "../include/hala_linalg.h"

typedef struct {
    hala_sparse_t* G;  /* Conductance matrix (sparse) */
    hala_array_t*  I;  /* Current vector */
    hala_array_t*  V;  /* Voltage solution */
    int64_t        n;  /* System size */
} hala_mna_system_t;

/* Create MNA system from circuit topology */
hala_mna_system_t* hala_mna_create(int64_t num_nodes, int64_t num_vsources) {
    hala_mna_system_t* sys = (hala_mna_system_t*)malloc(sizeof(hala_mna_system_t));
    if (!sys) return NULL;

    sys->n = num_nodes + num_vsources;
    sys->G = NULL;  /* Built incrementally */

    int64_t shape[1] = {sys->n};
    sys->I = hala_array_zeros(1, shape, HALA_DTYPE_F64);
    sys->V = hala_array_zeros(1, shape, HALA_DTYPE_F64);

    return sys;
}

void hala_mna_destroy(hala_mna_system_t* sys) {
    if (!sys) return;
    if (sys->G) hala_sparse_unref(sys->G);
    if (sys->I) hala_array_unref(sys->I);
    if (sys->V) hala_array_unref(sys->V);
    free(sys);
}

/* Stamp resistor into MNA matrix */
int hala_mna_stamp_resistor(hala_mna_system_t* sys, int n1, int n2, double R) {
    if (R <= 0.0) return -1;
    double G = 1.0 / R;

    /* G[n1,n1] += G, G[n2,n2] += G */
    /* G[n1,n2] -= G, G[n2,n1] -= G */
    /* Actual stamping deferred to sparse matrix build */

    return 0;
}

/* Stamp capacitor (for transient analysis) */
int hala_mna_stamp_capacitor(hala_mna_system_t* sys, int n1, int n2, double C, double dt) {
    if (C <= 0.0 || dt <= 0.0) return -1;

    /* Companion model: G_eq = C/dt */
    double G_eq = C / dt;

    return hala_mna_stamp_resistor(sys, n1, n2, 1.0/G_eq);
}

/* Stamp inductor (for transient analysis) */
int hala_mna_stamp_inductor(hala_mna_system_t* sys, int n1, int n2, double L, double dt) {
    if (L <= 0.0 || dt <= 0.0) return -1;

    /* Companion model: R_eq = L/dt */
    double R_eq = L / dt;

    return hala_mna_stamp_resistor(sys, n1, n2, R_eq);
}

/* Stamp voltage source */
int hala_mna_stamp_vsource(hala_mna_system_t* sys, int n1, int n2, double V, int vsrc_idx) {
    /* Add extra row/col for voltage source current */
    /* G[n1, n+vsrc_idx] = 1, G[n+vsrc_idx, n1] = 1 */
    /* G[n2, n+vsrc_idx] = -1, G[n+vsrc_idx, n2] = -1 */
    /* I[n+vsrc_idx] = V */

    double* I_data = (double*)hala_array_data(sys->I);
    I_data[sys->n - sys->n + vsrc_idx] = V;

    return 0;
}

/* Stamp current source */
int hala_mna_stamp_isource(hala_mna_system_t* sys, int n1, int n2, double I_val) {
    double* I_data = (double*)hala_array_data(sys->I);

    if (n1 > 0) I_data[n1-1] -= I_val;
    if (n2 > 0) I_data[n2-1] += I_val;

    return 0;
}

/* Solve MNA system: G*V = I */
int hala_mna_solve(hala_mna_system_t* sys) {
    if (!sys || !sys->G || !sys->I) return -1;

    /* Use sparse solver */
    hala_sparse_solve_result_t result = hala_sparse_cg(sys->G, sys->I, 1e-9, 1000);

    if (!result.converged) {
        hala_array_unref(result.x);
        return -1;
    }

    /* Copy solution */
    if (sys->V) hala_array_unref(sys->V);
    sys->V = result.x;

    return 0;
}

/* Build sparse G matrix from circuit */
int hala_mna_build_matrix(HalaCircuit* circuit, hala_mna_system_t* sys) {
    if (!circuit || !sys) return -1;

    int n = sys->n;
    int nnz_estimate = circuit->num_components * 4;

    /* Use COO format for building, then convert to CSR */
    double* data = (double*)malloc(nnz_estimate * sizeof(double));
    int64_t* row = (int64_t*)malloc(nnz_estimate * sizeof(int64_t));
    int64_t* col = (int64_t*)malloc(nnz_estimate * sizeof(int64_t));

    int nnz = 0;
    int vsrc_count = 0;

    for (int i = 0; i < circuit->num_components; i++) {
        HalaComponent* comp = &circuit->components[i];
        int n1 = comp->node_pos - 1;  /* 0-indexed */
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

            case HALA_COMP_VSOURCE: {
                int vsrc_row = circuit->num_nodes + vsrc_count;

                if (n1 >= 0) {
                    data[nnz] = 1.0; row[nnz] = n1; col[nnz] = vsrc_row; nnz++;
                    data[nnz] = 1.0; row[nnz] = vsrc_row; col[nnz] = n1; nnz++;
                }
                if (n2 >= 0) {
                    data[nnz] = -1.0; row[nnz] = n2; col[nnz] = vsrc_row; nnz++;
                    data[nnz] = -1.0; row[nnz] = vsrc_row; col[nnz] = n2; nnz++;
                }

                vsrc_count++;
                break;
            }

            default:
                break;
        }
    }

    /* Create COO sparse matrix */
    int64_t shape_data[1] = {nnz};
    int64_t shape_idx[1] = {nnz};

    hala_array_t* data_arr = hala_array_from_data(data, 1, shape_data, HALA_DTYPE_F64);
    hala_array_t* row_arr = hala_array_from_data(row, 1, shape_idx, HALA_DTYPE_I64);
    hala_array_t* col_arr = hala_array_from_data(col, 1, shape_idx, HALA_DTYPE_I64);

    hala_coo_t* coo = hala_sparse_coo(data_arr, row_arr, col_arr, n, n);

    /* Convert to CSR */
    sys->G = hala_coo_to_csr(coo);

    hala_coo_free(coo);
    hala_array_unref(data_arr);
    hala_array_unref(row_arr);
    hala_array_unref(col_arr);

    return 0;
}
