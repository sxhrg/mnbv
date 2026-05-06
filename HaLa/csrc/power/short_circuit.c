/**
 * short_circuit.c - Short circuit analysis
 *
 * Calculates fault currents and voltages for various fault types.
 * Supports 3-phase, line-to-ground, line-to-line, and double line-to-ground faults.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <complex.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* Fault types */
typedef enum {
    FAULT_3PHASE,           /* Three-phase balanced fault */
    FAULT_LINE_TO_GROUND,   /* Single line-to-ground (SLG) */
    FAULT_LINE_TO_LINE,     /* Line-to-line (LL) */
    FAULT_DOUBLE_LG         /* Double line-to-ground (DLG) */
} hala_fault_type_t;

/* Sequence networks */
typedef struct {
    double complex* Z_pos;  /* Positive sequence impedance matrix */
    double complex* Z_neg;  /* Negative sequence impedance matrix */
    double complex* Z_zero; /* Zero sequence impedance matrix */
    int n;
} hala_sequence_networks_t;

/* Short circuit result */
typedef struct {
    hala_fault_type_t type;
    int fault_bus;
    double complex I_fault[3];  /* Fault currents (phase A, B, C) */
    double complex* V_bus;      /* Bus voltages during fault [n_buses * 3] */
    double I_mag;               /* Fault current magnitude */
    int n_buses;
} hala_short_circuit_result_t;

/* Create sequence networks */
hala_sequence_networks_t* hala_sequence_networks_create(int n) {
    hala_sequence_networks_t* seq = (hala_sequence_networks_t*)malloc(sizeof(hala_sequence_networks_t));
    if (!seq) return NULL;

    seq->n = n;
    seq->Z_pos = (double complex*)calloc(n * n, sizeof(double complex));
    seq->Z_neg = (double complex*)calloc(n * n, sizeof(double complex));
    seq->Z_zero = (double complex*)calloc(n * n, sizeof(double complex));

    if (!seq->Z_pos || !seq->Z_neg || !seq->Z_zero) {
        free(seq->Z_pos);
        free(seq->Z_neg);
        free(seq->Z_zero);
        free(seq);
        return NULL;
    }

    return seq;
}

void hala_sequence_networks_destroy(hala_sequence_networks_t* seq) {
    if (!seq) return;
    free(seq->Z_pos);
    free(seq->Z_neg);
    free(seq->Z_zero);
    free(seq);
}

/* Build sequence impedance matrices from Y-bus */
int hala_build_sequence_impedances(hala_sequence_networks_t* seq,
                                   double complex* Y_pos,
                                   double complex* Y_neg,
                                   double complex* Y_zero) {
    /* Invert admittance matrices to get impedance matrices */
    /* Simplified - full matrix inversion needed */

    int n = seq->n;

    /* For now, use diagonal approximation */
    for (int i = 0; i < n; i++) {
        if (cabs(Y_pos[i * n + i]) > 1e-10) {
            seq->Z_pos[i * n + i] = 1.0 / Y_pos[i * n + i];
        }
        if (cabs(Y_neg[i * n + i]) > 1e-10) {
            seq->Z_neg[i * n + i] = 1.0 / Y_neg[i * n + i];
        }
        if (cabs(Y_zero[i * n + i]) > 1e-10) {
            seq->Z_zero[i * n + i] = 1.0 / Y_zero[i * n + i];
        }
    }

    return 0;
}

/* Three-phase fault analysis */
hala_short_circuit_result_t* hala_fault_3phase(hala_sequence_networks_t* seq,
                                                int fault_bus, double V_prefault) {
    hala_short_circuit_result_t* result = (hala_short_circuit_result_t*)malloc(sizeof(hala_short_circuit_result_t));
    if (!result) return NULL;

    result->type = FAULT_3PHASE;
    result->fault_bus = fault_bus;
    result->n_buses = seq->n;

    /* Three-phase fault: only positive sequence network involved */
    double complex Z_th = seq->Z_pos[fault_bus * seq->n + fault_bus];
    double complex I_pos = V_prefault / Z_th;

    /* Symmetrical fault - all phases equal */
    double complex a = cexp(I * 2.0 * M_PI / 3.0);  /* 120° operator */
    result->I_fault[0] = I_pos;
    result->I_fault[1] = a * a * I_pos;
    result->I_fault[2] = a * I_pos;

    result->I_mag = cabs(I_pos);

    /* Calculate bus voltages */
    result->V_bus = (double complex*)calloc(seq->n * 3, sizeof(double complex));
    if (!result->V_bus) {
        free(result);
        return NULL;
    }

    for (int i = 0; i < seq->n; i++) {
        double complex V_pos = V_prefault - seq->Z_pos[i * seq->n + fault_bus] * I_pos;
        result->V_bus[i * 3 + 0] = V_pos;
        result->V_bus[i * 3 + 1] = a * a * V_pos;
        result->V_bus[i * 3 + 2] = a * V_pos;
    }

    return result;
}

/* Single line-to-ground fault */
hala_short_circuit_result_t* hala_fault_slg(hala_sequence_networks_t* seq,
                                             int fault_bus, double V_prefault) {
    hala_short_circuit_result_t* result = (hala_short_circuit_result_t*)malloc(sizeof(hala_short_circuit_result_t));
    if (!result) return NULL;

    result->type = FAULT_LINE_TO_GROUND;
    result->fault_bus = fault_bus;
    result->n_buses = seq->n;

    /* SLG fault: all three sequence networks in series */
    double complex Z_pos = seq->Z_pos[fault_bus * seq->n + fault_bus];
    double complex Z_neg = seq->Z_neg[fault_bus * seq->n + fault_bus];
    double complex Z_zero = seq->Z_zero[fault_bus * seq->n + fault_bus];

    double complex Z_eq = Z_pos + Z_neg + Z_zero;
    double complex I_seq = V_prefault / Z_eq;

    /* Sequence currents are equal for SLG */
    double complex I_pos = I_seq;
    double complex I_neg = I_seq;
    double complex I_zero = I_seq;

    /* Transform to phase currents */
    double complex a = cexp(I * 2.0 * M_PI / 3.0);
    result->I_fault[0] = I_pos + I_neg + I_zero;  /* Phase A (faulted) */
    result->I_fault[1] = a * a * I_pos + a * I_neg + I_zero;  /* Phase B */
    result->I_fault[2] = a * I_pos + a * a * I_neg + I_zero;  /* Phase C */

    result->I_mag = cabs(result->I_fault[0]);

    /* Calculate bus voltages */
    result->V_bus = (double complex*)calloc(seq->n * 3, sizeof(double complex));
    if (!result->V_bus) {
        free(result);
        return NULL;
    }

    for (int i = 0; i < seq->n; i++) {
        double complex V_pos = V_prefault - seq->Z_pos[i * seq->n + fault_bus] * I_pos;
        double complex V_neg = -seq->Z_neg[i * seq->n + fault_bus] * I_neg;
        double complex V_zero = -seq->Z_zero[i * seq->n + fault_bus] * I_zero;

        result->V_bus[i * 3 + 0] = V_pos + V_neg + V_zero;
        result->V_bus[i * 3 + 1] = a * a * V_pos + a * V_neg + V_zero;
        result->V_bus[i * 3 + 2] = a * V_pos + a * a * V_neg + V_zero;
    }

    return result;
}

/* Line-to-line fault */
hala_short_circuit_result_t* hala_fault_ll(hala_sequence_networks_t* seq,
                                            int fault_bus, double V_prefault) {
    hala_short_circuit_result_t* result = (hala_short_circuit_result_t*)malloc(sizeof(hala_short_circuit_result_t));
    if (!result) return NULL;

    result->type = FAULT_LINE_TO_LINE;
    result->fault_bus = fault_bus;
    result->n_buses = seq->n;

    /* LL fault: positive and negative sequence in parallel */
    double complex Z_pos = seq->Z_pos[fault_bus * seq->n + fault_bus];
    double complex Z_neg = seq->Z_neg[fault_bus * seq->n + fault_bus];

    double complex I_pos = V_prefault / (Z_pos + Z_neg);
    double complex I_neg = -I_pos;
    double complex I_zero = 0.0;

    /* Transform to phase currents (fault between phases B and C) */
    double complex a = cexp(I * 2.0 * M_PI / 3.0);
    result->I_fault[0] = I_pos + I_neg + I_zero;  /* Phase A */
    result->I_fault[1] = a * a * I_pos + a * I_neg + I_zero;  /* Phase B */
    result->I_fault[2] = a * I_pos + a * a * I_neg + I_zero;  /* Phase C */

    result->I_mag = cabs(result->I_fault[1]);

    /* Calculate bus voltages */
    result->V_bus = (double complex*)calloc(seq->n * 3, sizeof(double complex));
    if (!result->V_bus) {
        free(result);
        return NULL;
    }

    for (int i = 0; i < seq->n; i++) {
        double complex V_pos = V_prefault - seq->Z_pos[i * seq->n + fault_bus] * I_pos;
        double complex V_neg = -seq->Z_neg[i * seq->n + fault_bus] * I_neg;
        double complex V_zero = 0.0;

        result->V_bus[i * 3 + 0] = V_pos + V_neg + V_zero;
        result->V_bus[i * 3 + 1] = a * a * V_pos + a * V_neg + V_zero;
        result->V_bus[i * 3 + 2] = a * V_pos + a * a * V_neg + V_zero;
    }

    return result;
}

/* Calculate fault MVA */
double hala_fault_mva(hala_short_circuit_result_t* result, double base_MVA, double base_kV) {
    if (!result) return 0.0;

    /* MVA = sqrt(3) * kV * kA */
    double I_kA = result->I_mag * base_MVA / (sqrt(3.0) * base_kV);
    double MVA = sqrt(3.0) * base_kV * I_kA;

    return MVA;
}

void hala_short_circuit_result_free(hala_short_circuit_result_t* result) {
    if (!result) return;
    free(result->V_bus);
    free(result);
}
