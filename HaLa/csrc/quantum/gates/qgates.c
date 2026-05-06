/**
 * 量子门实现
 * 包括单量子比特门、双量子比特门和多量子比特门
 */

#include "../hala_quantum.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <complex.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* 预定义门矩阵 (2x2 单量子比特门) */
static const double complex PAULI_I[4] = {
    1.0 + 0.0*I, 0.0 + 0.0*I,
    0.0 + 0.0*I, 1.0 + 0.0*I
};

static const double complex PAULI_X[4] = {
    0.0 + 0.0*I, 1.0 + 0.0*I,
    1.0 + 0.0*I, 0.0 + 0.0*I
};

static const double complex PAULI_Y[4] = {
    0.0 + 0.0*I, 0.0 - 1.0*I,
    0.0 + 1.0*I, 0.0 + 0.0*I
};

static const double complex PAULI_Z[4] = {
    1.0 + 0.0*I,  0.0 + 0.0*I,
    0.0 + 0.0*I, -1.0 + 0.0*I
};

static const double complex HADAMARD[4] = {
    0.70710678118 + 0.0*I,  0.70710678118 + 0.0*I,
    0.70710678118 + 0.0*I, -0.70710678118 + 0.0*I
};

static const double complex S_GATE[4] = {
    1.0 + 0.0*I, 0.0 + 0.0*I,
    0.0 + 0.0*I, 0.0 + 1.0*I
};

static const double complex T_GATE[4] = {
    1.0 + 0.0*I, 0.0 + 0.0*I,
    0.0 + 0.0*I, 0.70710678118 + 0.70710678118*I
};

/* 量子门创建 */
hala_qgate_t* hala_qgate_create(hala_qgate_type_t type, const uint32_t* qubits, uint32_t num_qubits) {
    hala_qgate_t* gate = (hala_qgate_t*)malloc(sizeof(hala_qgate_t));
    if (!gate) return NULL;

    gate->type = type;
    gate->num_qubits = num_qubits;
    gate->params = NULL;
    gate->num_params = 0;
    gate->matrix = NULL;
    gate->name = NULL;

    gate->qubits = (uint32_t*)malloc(num_qubits * sizeof(uint32_t));
    if (!gate->qubits) {
        free(gate);
        return NULL;
    }
    memcpy(gate->qubits, qubits, num_qubits * sizeof(uint32_t));

    return gate;
}

hala_qgate_t* hala_qgate_create_parametric(hala_qgate_type_t type, const uint32_t* qubits,
                                            uint32_t num_qubits, const double* params, uint32_t num_params) {
    hala_qgate_t* gate = hala_qgate_create(type, qubits, num_qubits);
    if (!gate) return NULL;

    gate->num_params = num_params;
    gate->params = (double*)malloc(num_params * sizeof(double));
    if (!gate->params) {
        hala_qgate_destroy(gate);
        return NULL;
    }
    memcpy(gate->params, params, num_params * sizeof(double));

    return gate;
}

hala_qgate_t* hala_qgate_create_custom(const uint32_t* qubits, uint32_t num_qubits,
                                        const void* matrix, hala_dtype_t dtype) {
    hala_qgate_t* gate = hala_qgate_create(HALA_QGATE_CUSTOM, qubits, num_qubits);
    if (!gate) return NULL;

    uint64_t dim = (uint64_t)1 << num_qubits;
    size_t matrix_size = dim * dim * ((dtype == HALA_DTYPE_COMPLEX64) ? sizeof(float complex) : sizeof(double complex));

    gate->matrix = malloc(matrix_size);
    if (!gate->matrix) {
        hala_qgate_destroy(gate);
        return NULL;
    }
    memcpy(gate->matrix, matrix, matrix_size);

    return gate;
}

void hala_qgate_destroy(hala_qgate_t* gate) {
    if (!gate) return;

    if (gate->qubits) free(gate->qubits);
    if (gate->params) free(gate->params);
    if (gate->matrix) free(gate->matrix);
    if (gate->name) free(gate->name);
    free(gate);
}

/* 获取门矩阵 */
int hala_qgate_get_matrix(const hala_qgate_t* gate, void* matrix, hala_dtype_t dtype) {
    if (!gate || !matrix) return -1;

    uint64_t dim = (uint64_t)1 << gate->num_qubits;

    if (gate->type == HALA_QGATE_CUSTOM && gate->matrix) {
        size_t matrix_size = dim * dim * ((dtype == HALA_DTYPE_COMPLEX64) ? sizeof(float complex) : sizeof(double complex));
        memcpy(matrix, gate->matrix, matrix_size);
        return 0;
    }

    if (gate->num_qubits == 1) {
        const double complex* src = NULL;

        switch (gate->type) {
            case HALA_QGATE_I: src = PAULI_I; break;
            case HALA_QGATE_X: src = PAULI_X; break;
            case HALA_QGATE_Y: src = PAULI_Y; break;
            case HALA_QGATE_Z: src = PAULI_Z; break;
            case HALA_QGATE_H: src = HADAMARD; break;
            case HALA_QGATE_S: src = S_GATE; break;
            case HALA_QGATE_T: src = T_GATE; break;

            case HALA_QGATE_RX:
            case HALA_QGATE_RY:
            case HALA_QGATE_RZ:
                if (!gate->params || gate->num_params < 1) return -1;
                {
                    double theta = gate->params[0];
                    double cos_half = cos(theta / 2.0);
                    double sin_half = sin(theta / 2.0);

                    if (dtype == HALA_DTYPE_COMPLEX64) {
                        float complex* mat = (float complex*)matrix;
                        if (gate->type == HALA_QGATE_RX) {
                            mat[0] = cos_half + 0.0f*I;
                            mat[1] = 0.0f - sin_half*I;
                            mat[2] = 0.0f - sin_half*I;
                            mat[3] = cos_half + 0.0f*I;
                        } else if (gate->type == HALA_QGATE_RY) {
                            mat[0] = cos_half + 0.0f*I;
                            mat[1] = -sin_half + 0.0f*I;
                            mat[2] = sin_half + 0.0f*I;
                            mat[3] = cos_half + 0.0f*I;
                        } else {
                            mat[0] = cexp(-0.5f*theta*I);
                            mat[1] = 0.0f + 0.0f*I;
                            mat[2] = 0.0f + 0.0f*I;
                            mat[3] = cexp(0.5f*theta*I);
                        }
                    } else {
                        double complex* mat = (double complex*)matrix;
                        if (gate->type == HALA_QGATE_RX) {
                            mat[0] = cos_half + 0.0*I;
                            mat[1] = 0.0 - sin_half*I;
                            mat[2] = 0.0 - sin_half*I;
                            mat[3] = cos_half + 0.0*I;
                        } else if (gate->type == HALA_QGATE_RY) {
                            mat[0] = cos_half + 0.0*I;
                            mat[1] = -sin_half + 0.0*I;
                            mat[2] = sin_half + 0.0*I;
                            mat[3] = cos_half + 0.0*I;
                        } else {
                            mat[0] = cexp(-0.5*theta*I);
                            mat[1] = 0.0 + 0.0*I;
                            mat[2] = 0.0 + 0.0*I;
                            mat[3] = cexp(0.5*theta*I);
                        }
                    }
                }
                return 0;

            default:
                return -1;
        }

        if (src) {
            if (dtype == HALA_DTYPE_COMPLEX64) {
                float complex* mat = (float complex*)matrix;
                for (int i = 0; i < 4; i++) {
                    mat[i] = (float complex)src[i];
                }
            } else {
                memcpy(matrix, src, 4 * sizeof(double complex));
            }
            return 0;
        }
    }

    if (gate->num_qubits == 2) {
        if (dtype == HALA_DTYPE_COMPLEX64) {
            float complex* mat = (float complex*)matrix;
            memset(mat, 0, 16 * sizeof(float complex));

            switch (gate->type) {
                case HALA_QGATE_CNOT:
                    mat[0] = 1.0f; mat[5] = 1.0f; mat[11] = 1.0f; mat[14] = 1.0f;
                    break;
                case HALA_QGATE_CZ:
                    mat[0] = 1.0f; mat[5] = 1.0f; mat[10] = 1.0f; mat[15] = -1.0f;
                    break;
                case HALA_QGATE_SWAP:
                    mat[0] = 1.0f; mat[6] = 1.0f; mat[9] = 1.0f; mat[15] = 1.0f;
                    break;
                default:
                    return -1;
            }
        } else {
            double complex* mat = (double complex*)matrix;
            memset(mat, 0, 16 * sizeof(double complex));

            switch (gate->type) {
                case HALA_QGATE_CNOT:
                    mat[0] = 1.0; mat[5] = 1.0; mat[11] = 1.0; mat[14] = 1.0;
                    break;
                case HALA_QGATE_CZ:
                    mat[0] = 1.0; mat[5] = 1.0; mat[10] = 1.0; mat[15] = -1.0;
                    break;
                case HALA_QGATE_SWAP:
                    mat[0] = 1.0; mat[6] = 1.0; mat[9] = 1.0; mat[15] = 1.0;
                    break;
                default:
                    return -1;
            }
        }
        return 0;
    }

    return -1;
}

/* 应用单量子比特门 */
static int apply_single_qubit_gate(const hala_qgate_t* gate, hala_qstate_t* state) {
    if (!gate || !state) return -1;
    if (gate->num_qubits != 1) return -1;

    uint32_t target = gate->qubits[0];
    if (target >= state->num_qubits) return -1;

    double complex gate_matrix[4];
    if (hala_qgate_get_matrix(gate, gate_matrix, HALA_DTYPE_COMPLEX128) != 0) {
        return -1;
    }

    uint64_t mask = (uint64_t)1 << target;
    uint64_t lower_mask = mask - 1;
    uint64_t upper_mask = ~lower_mask;

    if (state->dtype == HALA_DTYPE_COMPLEX64) {
        float complex* data = (float complex*)state->data;
        float complex g00 = (float complex)gate_matrix[0];
        float complex g01 = (float complex)gate_matrix[1];
        float complex g10 = (float complex)gate_matrix[2];
        float complex g11 = (float complex)gate_matrix[3];

        for (uint64_t i = 0; i < state->dim; i += 2 * mask) {
            for (uint64_t j = 0; j < mask; j++) {
                uint64_t idx0 = i + j;
                uint64_t idx1 = idx0 + mask;

                float complex amp0 = data[idx0];
                float complex amp1 = data[idx1];

                data[idx0] = g00 * amp0 + g01 * amp1;
                data[idx1] = g10 * amp0 + g11 * amp1;
            }
        }
    } else {
        double complex* data = (double complex*)state->data;

        for (uint64_t i = 0; i < state->dim; i += 2 * mask) {
            for (uint64_t j = 0; j < mask; j++) {
                uint64_t idx0 = i + j;
                uint64_t idx1 = idx0 + mask;

                double complex amp0 = data[idx0];
                double complex amp1 = data[idx1];

                data[idx0] = gate_matrix[0] * amp0 + gate_matrix[1] * amp1;
                data[idx1] = gate_matrix[2] * amp0 + gate_matrix[3] * amp1;
            }
        }
    }

    return 0;
}

/* 应用双量子比特门 */
static int apply_two_qubit_gate(const hala_qgate_t* gate, hala_qstate_t* state) {
    if (!gate || !state) return -1;
    if (gate->num_qubits != 2) return -1;

    uint32_t q0 = gate->qubits[0];
    uint32_t q1 = gate->qubits[1];
    if (q0 >= state->num_qubits || q1 >= state->num_qubits) return -1;

    double complex gate_matrix[16];
    if (hala_qgate_get_matrix(gate, gate_matrix, HALA_DTYPE_COMPLEX128) != 0) {
        return -1;
    }

    uint32_t control = (q0 < q1) ? q0 : q1;
    uint32_t target = (q0 < q1) ? q1 : q0;

    uint64_t mask_c = (uint64_t)1 << control;
    uint64_t mask_t = (uint64_t)1 << target;

    if (state->dtype == HALA_DTYPE_COMPLEX64) {
        float complex* data = (float complex*)state->data;
        float complex g[16];
        for (int i = 0; i < 16; i++) g[i] = (float complex)gate_matrix[i];

        for (uint64_t i = 0; i < state->dim; i++) {
            if ((i & mask_c) == 0 && (i & mask_t) == 0) {
                uint64_t idx00 = i;
                uint64_t idx01 = i | mask_t;
                uint64_t idx10 = i | mask_c;
                uint64_t idx11 = i | mask_c | mask_t;

                float complex a00 = data[idx00];
                float complex a01 = data[idx01];
                float complex a10 = data[idx10];
                float complex a11 = data[idx11];

                data[idx00] = g[0]*a00 + g[1]*a01 + g[2]*a10 + g[3]*a11;
                data[idx01] = g[4]*a00 + g[5]*a01 + g[6]*a10 + g[7]*a11;
                data[idx10] = g[8]*a00 + g[9]*a01 + g[10]*a10 + g[11]*a11;
                data[idx11] = g[12]*a00 + g[13]*a01 + g[14]*a10 + g[15]*a11;
            }
        }
    } else {
        double complex* data = (double complex*)state->data;

        for (uint64_t i = 0; i < state->dim; i++) {
            if ((i & mask_c) == 0 && (i & mask_t) == 0) {
                uint64_t idx00 = i;
                uint64_t idx01 = i | mask_t;
                uint64_t idx10 = i | mask_c;
                uint64_t idx11 = i | mask_c | mask_t;

                double complex a00 = data[idx00];
                double complex a01 = data[idx01];
                double complex a10 = data[idx10];
                double complex a11 = data[idx11];

                data[idx00] = gate_matrix[0]*a00 + gate_matrix[1]*a01 + gate_matrix[2]*a10 + gate_matrix[3]*a11;
                data[idx01] = gate_matrix[4]*a00 + gate_matrix[5]*a01 + gate_matrix[6]*a10 + gate_matrix[7]*a11;
                data[idx10] = gate_matrix[8]*a00 + gate_matrix[9]*a01 + gate_matrix[10]*a10 + gate_matrix[11]*a11;
                data[idx11] = gate_matrix[12]*a00 + gate_matrix[13]*a01 + gate_matrix[14]*a10 + gate_matrix[15]*a11;
            }
        }
    }

    return 0;
}

/* 应用量子门 */
int hala_qgate_apply(const hala_qgate_t* gate, hala_qstate_t* state) {
    if (!gate || !state) return -1;
    if (state->type != HALA_QSTATE_VECTOR) return -1;

    if (gate->num_qubits == 1) {
        return apply_single_qubit_gate(gate, state);
    } else if (gate->num_qubits == 2) {
        return apply_two_qubit_gate(gate, state);
    }

    return -1;
}
