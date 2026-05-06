/**
 * ac_analysis.c - AC small-signal analysis
 *
 * Frequency-domain analysis using linearized circuit models.
 * Computes frequency response, impedance, and transfer functions.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <complex.h>
#include "../include/hala_circuit.h"
#include "../include/hala_sparse.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

typedef struct {
    double complex* Y;  /* Admittance matrix */
    double complex* I;  /* Current source vector */
    double complex* V;  /* Voltage solution */
    int n;              /* System size */
} hala_ac_system_t;

/* Create AC analysis system */
hala_ac_system_t* hala_ac_system_create(int n) {
    hala_ac_system_t* sys = (hala_ac_system_t*)malloc(sizeof(hala_ac_system_t));
    if (!sys) return NULL;

    sys->n = n;
    sys->Y = (double complex*)calloc(n * n, sizeof(double complex));
    sys->I = (double complex*)calloc(n, sizeof(double complex));
    sys->V = (double complex*)calloc(n, sizeof(double complex));

    if (!sys->Y || !sys->I || !sys->V) {
        free(sys->Y);
        free(sys->I);
        free(sys->V);
        free(sys);
        return NULL;
    }

    return sys;
}

void hala_ac_system_destroy(hala_ac_system_t* sys) {
    if (!sys) return;
    free(sys->Y);
    free(sys->I);
    free(sys->V);
    free(sys);
}

/* Build AC admittance matrix at given frequency */
int hala_ac_build_matrix(HalaCircuit* circuit, double freq, double* V_dc,
                         hala_ac_system_t* sys) {
    if (!circuit || !sys) return -1;

    int n = circuit->num_nodes;
    double omega = 2.0 * M_PI * freq;

    /* Clear matrices */
    memset(sys->Y, 0, n * n * sizeof(double complex));
    memset(sys->I, 0, n * sizeof(double complex));

    for (int i = 0; i < circuit->num_components; i++) {
        HalaComponent* comp = &circuit->components[i];
        int n1 = comp->node_pos - 1;
        int n2 = comp->node_neg - 1;

        switch (comp->type) {
            case HALA_COMP_RESISTOR: {
                if (comp->value <= 0.0) continue;
                double G = 1.0 / comp->value;

                if (n1 >= 0) {
                    sys->Y[n1 * n + n1] += G;
                    if (n2 >= 0) sys->Y[n1 * n + n2] -= G;
                }
                if (n2 >= 0) {
                    sys->Y[n2 * n + n2] += G;
                    if (n1 >= 0) sys->Y[n2 * n + n1] -= G;
                }
                break;
            }

            case HALA_COMP_CAPACITOR: {
                if (comp->value <= 0.0) continue;
                double complex Y_c = I * omega * comp->value;

                if (n1 >= 0) {
                    sys->Y[n1 * n + n1] += Y_c;
                    if (n2 >= 0) sys->Y[n1 * n + n2] -= Y_c;
                }
                if (n2 >= 0) {
                    sys->Y[n2 * n + n2] += Y_c;
                    if (n1 >= 0) sys->Y[n2 * n + n1] -= Y_c;
                }
                break;
            }

            case HALA_COMP_INDUCTOR: {
                if (comp->value <= 0.0 || omega == 0.0) continue;
                double complex Y_l = 1.0 / (I * omega * comp->value);

                if (n1 >= 0) {
                    sys->Y[n1 * n + n1] += Y_l;
                    if (n2 >= 0) sys->Y[n1 * n + n2] -= Y_l;
                }
                if (n2 >= 0) {
                    sys->Y[n2 * n + n2] += Y_l;
                    if (n1 >= 0) sys->Y[n2 * n + n1] -= Y_l;
                }
                break;
            }

            case HALA_COMP_DIODE: {
                /* Small-signal conductance from DC operating point */
                if (!V_dc) continue;

                double V1 = (n1 >= 0) ? V_dc[n1] : 0.0;
                double V2 = (n2 >= 0) ? V_dc[n2] : 0.0;
                double Vd = V1 - V2;

                double Is = comp->aux;
                double Vt = comp->aux2;
                double gd;

                if (Vd / Vt > 80.0) {
                    gd = Is * exp(80.0) / Vt;
                } else if (Vd / Vt < -80.0) {
                    gd = 1e-12;
                } else {
                    gd = Is * exp(Vd / Vt) / Vt;
                }

                if (n1 >= 0) {
                    sys->Y[n1 * n + n1] += gd;
                    if (n2 >= 0) sys->Y[n1 * n + n2] -= gd;
                }
                if (n2 >= 0) {
                    sys->Y[n2 * n + n2] += gd;
                    if (n1 >= 0) sys->Y[n2 * n + n1] -= gd;
                }
                break;
            }

            default:
                break;
        }
    }

    return 0;
}

/* Solve complex linear system using Gaussian elimination */
int hala_ac_solve_complex(hala_ac_system_t* sys) {
    int n = sys->n;

    /* Copy Y to working matrix */
    double complex* A = (double complex*)malloc(n * n * sizeof(double complex));
    double complex* b = (double complex*)malloc(n * sizeof(double complex));

    memcpy(A, sys->Y, n * n * sizeof(double complex));
    memcpy(b, sys->I, n * sizeof(double complex));

    /* Gaussian elimination with partial pivoting */
    for (int k = 0; k < n; k++) {
        /* Find pivot */
        int pivot = k;
        double max_abs = cabs(A[k * n + k]);
        for (int i = k + 1; i < n; i++) {
            double abs_val = cabs(A[i * n + k]);
            if (abs_val > max_abs) {
                max_abs = abs_val;
                pivot = i;
            }
        }

        if (max_abs < 1e-14) {
            free(A);
            free(b);
            return -1;  /* Singular matrix */
        }

        /* Swap rows */
        if (pivot != k) {
            for (int j = 0; j < n; j++) {
                double complex tmp = A[k * n + j];
                A[k * n + j] = A[pivot * n + j];
                A[pivot * n + j] = tmp;
            }
            double complex tmp = b[k];
            b[k] = b[pivot];
            b[pivot] = tmp;
        }

        /* Eliminate */
        for (int i = k + 1; i < n; i++) {
            double complex factor = A[i * n + k] / A[k * n + k];
            for (int j = k; j < n; j++) {
                A[i * n + j] -= factor * A[k * n + j];
            }
            b[i] -= factor * b[k];
        }
    }

    /* Back substitution */
    for (int i = n - 1; i >= 0; i--) {
        sys->V[i] = b[i];
        for (int j = i + 1; j < n; j++) {
            sys->V[i] -= A[i * n + j] * sys->V[j];
        }
        sys->V[i] /= A[i * n + i];
    }

    free(A);
    free(b);
    return 0;
}

/* AC frequency sweep */
typedef struct {
    double* freq;       /* Frequency points */
    double* mag;        /* Magnitude response */
    double* phase;      /* Phase response (radians) */
    int n_points;       /* Number of frequency points */
    int node;           /* Output node */
} hala_ac_result_t;

hala_ac_result_t* hala_ac_sweep(HalaCircuit* circuit, double* V_dc,
                                double f_start, double f_stop, int n_points,
                                int output_node) {
    if (!circuit || n_points <= 0) return NULL;

    hala_ac_result_t* result = (hala_ac_result_t*)malloc(sizeof(hala_ac_result_t));
    if (!result) return NULL;

    result->n_points = n_points;
    result->node = output_node;
    result->freq = (double*)malloc(n_points * sizeof(double));
    result->mag = (double*)malloc(n_points * sizeof(double));
    result->phase = (double*)malloc(n_points * sizeof(double));

    if (!result->freq || !result->mag || !result->phase) {
        free(result->freq);
        free(result->mag);
        free(result->phase);
        free(result);
        return NULL;
    }

    /* Logarithmic frequency sweep */
    double log_start = log10(f_start);
    double log_stop = log10(f_stop);
    double log_step = (log_stop - log_start) / (n_points - 1);

    hala_ac_system_t* sys = hala_ac_system_create(circuit->num_nodes);
    if (!sys) {
        free(result->freq);
        free(result->mag);
        free(result->phase);
        free(result);
        return NULL;
    }

    for (int i = 0; i < n_points; i++) {
        double freq = pow(10.0, log_start + i * log_step);
        result->freq[i] = freq;

        /* Build and solve at this frequency */
        hala_ac_build_matrix(circuit, freq, V_dc, sys);

        if (hala_ac_solve_complex(sys) != 0) {
            result->mag[i] = 0.0;
            result->phase[i] = 0.0;
            continue;
        }

        /* Extract response at output node */
        if (output_node >= 0 && output_node < circuit->num_nodes) {
            double complex V_out = sys->V[output_node];
            result->mag[i] = cabs(V_out);
            result->phase[i] = carg(V_out);
        } else {
            result->mag[i] = 0.0;
            result->phase[i] = 0.0;
        }
    }

    hala_ac_system_destroy(sys);
    return result;
}

void hala_ac_result_free(hala_ac_result_t* result) {
    if (!result) return;
    free(result->freq);
    free(result->mag);
    free(result->phase);
    free(result);
}
