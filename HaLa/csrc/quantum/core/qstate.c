/**
 * 量子态表示核心实现
 * 支持态向量、密度矩阵、稳定子和稀疏表示
 */

#include "../hala_quantum.h"
#include "../../include/hala_memory.h"
#include "../../include/hala_runtime.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <complex.h>

#define HALA_QSTATE_EPSILON 1e-10

/* 内部辅助函数 */
static inline uint64_t qstate_dim(uint32_t num_qubits) {
    return (uint64_t)1 << num_qubits;
}

static inline size_t qstate_data_size(uint32_t num_qubits, hala_qstate_type_t type, hala_dtype_t dtype) {
    uint64_t dim = qstate_dim(num_qubits);
    size_t element_size = (dtype == HALA_DTYPE_COMPLEX64) ? sizeof(float complex) : sizeof(double complex);

    switch (type) {
        case HALA_QSTATE_VECTOR:
        case HALA_QSTATE_SPARSE:
            return dim * element_size;
        case HALA_QSTATE_DENSITY:
            return dim * dim * element_size;
        case HALA_QSTATE_STABILIZER:
            return num_qubits * (2 * num_qubits + 1) * sizeof(uint8_t);
        default:
            return 0;
    }
}

/* 量子态创建和销毁 */
hala_qstate_t* hala_qstate_create(uint32_t num_qubits, hala_qstate_type_t type, hala_dtype_t dtype) {
    if (num_qubits == 0 || num_qubits > 30) {
        return NULL;
    }

    hala_qstate_t* state = (hala_qstate_t*)malloc(sizeof(hala_qstate_t));
    if (!state) return NULL;

    state->type = type;
    state->num_qubits = num_qubits;
    state->dim = qstate_dim(num_qubits);
    state->dtype = dtype;
    state->is_normalized = false;
    state->metadata = NULL;

    size_t data_size = qstate_data_size(num_qubits, type, dtype);
    state->data = malloc(data_size);
    if (!state->data) {
        free(state);
        return NULL;
    }

    memset(state->data, 0, data_size);
    return state;
}

void hala_qstate_destroy(hala_qstate_t* state) {
    if (!state) return;

    if (state->data) {
        free(state->data);
    }
    if (state->metadata) {
        free(state->metadata);
    }
    free(state);
}

/* 量子态初始化 */
int hala_qstate_init_zero(hala_qstate_t* state) {
    if (!state || !state->data) return -1;

    size_t data_size = qstate_data_size(state->num_qubits, state->type, state->dtype);
    memset(state->data, 0, data_size);

    if (state->type == HALA_QSTATE_VECTOR) {
        if (state->dtype == HALA_DTYPE_COMPLEX64) {
            ((float complex*)state->data)[0] = 1.0f + 0.0f * I;
        } else {
            ((double complex*)state->data)[0] = 1.0 + 0.0 * I;
        }
    } else if (state->type == HALA_QSTATE_DENSITY) {
        if (state->dtype == HALA_DTYPE_COMPLEX64) {
            ((float complex*)state->data)[0] = 1.0f + 0.0f * I;
        } else {
            ((double complex*)state->data)[0] = 1.0 + 0.0 * I;
        }
    }

    state->is_normalized = true;
    return 0;
}

int hala_qstate_init_one(hala_qstate_t* state) {
    if (!state || !state->data) return -1;

    size_t data_size = qstate_data_size(state->num_qubits, state->type, state->dtype);
    memset(state->data, 0, data_size);

    uint64_t idx = state->dim - 1;

    if (state->type == HALA_QSTATE_VECTOR) {
        if (state->dtype == HALA_DTYPE_COMPLEX64) {
            ((float complex*)state->data)[idx] = 1.0f + 0.0f * I;
        } else {
            ((double complex*)state->data)[idx] = 1.0 + 0.0 * I;
        }
    } else if (state->type == HALA_QSTATE_DENSITY) {
        uint64_t matrix_idx = idx * state->dim + idx;
        if (state->dtype == HALA_DTYPE_COMPLEX64) {
            ((float complex*)state->data)[matrix_idx] = 1.0f + 0.0f * I;
        } else {
            ((double complex*)state->data)[matrix_idx] = 1.0 + 0.0 * I;
        }
    }

    state->is_normalized = true;
    return 0;
}

int hala_qstate_init_plus(hala_qstate_t* state) {
    if (!state || !state->data) return -1;

    if (state->type != HALA_QSTATE_VECTOR) {
        return -1;
    }

    double norm_factor = 1.0 / sqrt((double)state->dim);

    if (state->dtype == HALA_DTYPE_COMPLEX64) {
        float complex* data = (float complex*)state->data;
        float factor = (float)norm_factor;
        for (uint64_t i = 0; i < state->dim; i++) {
            data[i] = factor + 0.0f * I;
        }
    } else {
        double complex* data = (double complex*)state->data;
        for (uint64_t i = 0; i < state->dim; i++) {
            data[i] = norm_factor + 0.0 * I;
        }
    }

    state->is_normalized = true;
    return 0;
}

int hala_qstate_init_custom(hala_qstate_t* state, const void* amplitudes) {
    if (!state || !state->data || !amplitudes) return -1;

    size_t data_size = qstate_data_size(state->num_qubits, state->type, state->dtype);
    memcpy(state->data, amplitudes, data_size);

    state->is_normalized = false;
    return 0;
}

/* 量子态归一化 */
int hala_qstate_normalize(hala_qstate_t* state) {
    if (!state || !state->data) return -1;

    if (state->type == HALA_QSTATE_VECTOR) {
        double norm_sq = 0.0;

        if (state->dtype == HALA_DTYPE_COMPLEX64) {
            float complex* data = (float complex*)state->data;
            for (uint64_t i = 0; i < state->dim; i++) {
                float complex amp = data[i];
                norm_sq += crealf(amp) * crealf(amp) + cimagf(amp) * cimagf(amp);
            }

            if (norm_sq < HALA_QSTATE_EPSILON) return -1;

            float norm = sqrtf((float)norm_sq);
            for (uint64_t i = 0; i < state->dim; i++) {
                data[i] /= norm;
            }
        } else {
            double complex* data = (double complex*)state->data;
            for (uint64_t i = 0; i < state->dim; i++) {
                double complex amp = data[i];
                norm_sq += creal(amp) * creal(amp) + cimag(amp) * cimag(amp);
            }

            if (norm_sq < HALA_QSTATE_EPSILON) return -1;

            double norm = sqrt(norm_sq);
            for (uint64_t i = 0; i < state->dim; i++) {
                data[i] /= norm;
            }
        }

        state->is_normalized = true;
        return 0;
    }

    return -1;
}

/* 张量积 */
int hala_qstate_tensor_product(const hala_qstate_t* state1, const hala_qstate_t* state2, hala_qstate_t* result) {
    if (!state1 || !state2 || !result) return -1;
    if (state1->type != state2->type || state1->dtype != state2->dtype) return -1;
    if (state1->type != HALA_QSTATE_VECTOR) return -1;

    uint32_t total_qubits = state1->num_qubits + state2->num_qubits;
    if (result->num_qubits != total_qubits) return -1;

    if (state1->dtype == HALA_DTYPE_COMPLEX64) {
        float complex* data1 = (float complex*)state1->data;
        float complex* data2 = (float complex*)state2->data;
        float complex* result_data = (float complex*)result->data;

        for (uint64_t i = 0; i < state1->dim; i++) {
            for (uint64_t j = 0; j < state2->dim; j++) {
                result_data[i * state2->dim + j] = data1[i] * data2[j];
            }
        }
    } else {
        double complex* data1 = (double complex*)state1->data;
        double complex* data2 = (double complex*)state2->data;
        double complex* result_data = (double complex*)result->data;

        for (uint64_t i = 0; i < state1->dim; i++) {
            for (uint64_t j = 0; j < state2->dim; j++) {
                result_data[i * state2->dim + j] = data1[i] * data2[j];
            }
        }
    }

    result->is_normalized = state1->is_normalized && state2->is_normalized;
    return 0;
}

/* 保真度计算 */
double hala_qstate_fidelity(const hala_qstate_t* state1, const hala_qstate_t* state2) {
    if (!state1 || !state2) return -1.0;
    if (state1->num_qubits != state2->num_qubits) return -1.0;
    if (state1->type != HALA_QSTATE_VECTOR || state2->type != HALA_QSTATE_VECTOR) return -1.0;

    double fidelity = 0.0;

    if (state1->dtype == HALA_DTYPE_COMPLEX64) {
        float complex* data1 = (float complex*)state1->data;
        float complex* data2 = (float complex*)state2->data;
        float complex inner_product = 0.0f + 0.0f * I;

        for (uint64_t i = 0; i < state1->dim; i++) {
            inner_product += conjf(data1[i]) * data2[i];
        }

        fidelity = crealf(inner_product) * crealf(inner_product) + cimagf(inner_product) * cimagf(inner_product);
    } else {
        double complex* data1 = (double complex*)state1->data;
        double complex* data2 = (double complex*)state2->data;
        double complex inner_product = 0.0 + 0.0 * I;

        for (uint64_t i = 0; i < state1->dim; i++) {
            inner_product += conj(data1[i]) * data2[i];
        }

        fidelity = creal(inner_product) * creal(inner_product) + cimag(inner_product) * cimag(inner_product);
    }

    return fidelity;
}

/* 纯度计算 */
double hala_qstate_purity(const hala_qstate_t* state) {
    if (!state) return -1.0;

    if (state->type == HALA_QSTATE_VECTOR) {
        return 1.0;
    }

    return -1.0;
}

/* 量子态测量 */
int hala_qstate_measure_all(hala_qstate_t* state, hala_qmeasurement_t* result) {
    if (!state || !result) return -1;
    if (state->type != HALA_QSTATE_VECTOR) return -1;

    double* probabilities = (double*)malloc(state->dim * sizeof(double));
    if (!probabilities) return -1;

    double total_prob = 0.0;

    if (state->dtype == HALA_DTYPE_COMPLEX64) {
        float complex* data = (float complex*)state->data;
        for (uint64_t i = 0; i < state->dim; i++) {
            float complex amp = data[i];
            probabilities[i] = crealf(amp) * crealf(amp) + cimagf(amp) * cimagf(amp);
            total_prob += probabilities[i];
        }
    } else {
        double complex* data = (double complex*)state->data;
        for (uint64_t i = 0; i < state->dim; i++) {
            double complex amp = data[i];
            probabilities[i] = creal(amp) * creal(amp) + cimag(amp) * cimag(amp);
            total_prob += probabilities[i];
        }
    }

    double rand_val = ((double)rand() / RAND_MAX) * total_prob;
    double cumulative = 0.0;
    uint64_t outcome = 0;

    for (uint64_t i = 0; i < state->dim; i++) {
        cumulative += probabilities[i];
        if (rand_val <= cumulative) {
            outcome = i;
            break;
        }
    }

    result->outcome = outcome;
    result->probability = probabilities[outcome];

    size_t data_size = qstate_data_size(state->num_qubits, state->type, state->dtype);
    memset(state->data, 0, data_size);

    if (state->dtype == HALA_DTYPE_COMPLEX64) {
        ((float complex*)state->data)[outcome] = 1.0f + 0.0f * I;
    } else {
        ((double complex*)state->data)[outcome] = 1.0 + 0.0 * I;
    }

    state->is_normalized = true;

    free(probabilities);
    return 0;
}

/* 采样 */
int hala_qstate_sample(const hala_qstate_t* state, uint32_t num_shots, uint64_t* outcomes, double* probabilities) {
    if (!state || !outcomes) return -1;
    if (state->type != HALA_QSTATE_VECTOR) return -1;

    double* probs = (double*)malloc(state->dim * sizeof(double));
    if (!probs) return -1;

    if (state->dtype == HALA_DTYPE_COMPLEX64) {
        float complex* data = (float complex*)state->data;
        for (uint64_t i = 0; i < state->dim; i++) {
            float complex amp = data[i];
            probs[i] = crealf(amp) * crealf(amp) + cimagf(amp) * cimagf(amp);
        }
    } else {
        double complex* data = (double complex*)state->data;
        for (uint64_t i = 0; i < state->dim; i++) {
            double complex amp = data[i];
            probs[i] = creal(amp) * creal(amp) + cimag(amp) * cimag(amp);
        }
    }

    for (uint32_t shot = 0; shot < num_shots; shot++) {
        double rand_val = (double)rand() / RAND_MAX;
        double cumulative = 0.0;

        for (uint64_t i = 0; i < state->dim; i++) {
            cumulative += probs[i];
            if (rand_val <= cumulative) {
                outcomes[shot] = i;
                if (probabilities) {
                    probabilities[shot] = probs[i];
                }
                break;
            }
        }
    }

    free(probs);
    return 0;
}
