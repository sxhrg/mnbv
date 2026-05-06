/**
 * 噪声模型实现
 * 包括去极化、振幅阻尼、相位阻尼等噪声模型
 */

#include "../hala_quantum.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <complex.h>

/* 噪声模型创建 */
hala_noise_model_t* hala_noise_create(hala_noise_type_t type, const double* params, uint32_t num_params) {
    if (!params || num_params == 0) return NULL;

    hala_noise_model_t* noise = (hala_noise_model_t*)malloc(sizeof(hala_noise_model_t));
    if (!noise) return NULL;

    noise->type = type;
    noise->num_params = num_params;
    noise->kraus_ops = NULL;
    noise->num_kraus = 0;

    noise->params = (double*)malloc(num_params * sizeof(double));
    if (!noise->params) {
        free(noise);
        return NULL;
    }
    memcpy(noise->params, params, num_params * sizeof(double));

    switch (type) {
        case HALA_NOISE_DEPOLARIZING:
            noise->num_kraus = 4;
            break;
        case HALA_NOISE_AMPLITUDE_DAMPING:
        case HALA_NOISE_PHASE_DAMPING:
            noise->num_kraus = 2;
            break;
        case HALA_NOISE_BIT_FLIP:
        case HALA_NOISE_PHASE_FLIP:
            noise->num_kraus = 2;
            break;
        case HALA_NOISE_THERMAL:
            noise->num_kraus = 4;
            break;
        default:
            free(noise->params);
            free(noise);
            return NULL;
    }

    size_t kraus_size = noise->num_kraus * 4 * sizeof(double complex);
    noise->kraus_ops = malloc(kraus_size);
    if (!noise->kraus_ops) {
        free(noise->params);
        free(noise);
        return NULL;
    }

    double complex* kraus = (double complex*)noise->kraus_ops;

    switch (type) {
        case HALA_NOISE_DEPOLARIZING: {
            double p = params[0];
            double factor = sqrt(1.0 - 3.0 * p / 4.0);
            double noise_factor = sqrt(p / 4.0);

            kraus[0] = factor; kraus[1] = 0.0; kraus[2] = 0.0; kraus[3] = factor;

            kraus[4] = 0.0; kraus[5] = noise_factor; kraus[6] = noise_factor; kraus[7] = 0.0;

            kraus[8] = 0.0; kraus[9] = -noise_factor * I; kraus[10] = noise_factor * I; kraus[11] = 0.0;

            kraus[12] = noise_factor; kraus[13] = 0.0; kraus[14] = 0.0; kraus[15] = -noise_factor;
            break;
        }

        case HALA_NOISE_AMPLITUDE_DAMPING: {
            double gamma = params[0];
            kraus[0] = 1.0; kraus[1] = 0.0; kraus[2] = 0.0; kraus[3] = sqrt(1.0 - gamma);

            kraus[4] = 0.0; kraus[5] = sqrt(gamma); kraus[6] = 0.0; kraus[7] = 0.0;
            break;
        }

        case HALA_NOISE_PHASE_DAMPING: {
            double gamma = params[0];
            kraus[0] = 1.0; kraus[1] = 0.0; kraus[2] = 0.0; kraus[3] = sqrt(1.0 - gamma);

            kraus[4] = 0.0; kraus[5] = 0.0; kraus[6] = 0.0; kraus[7] = sqrt(gamma);
            break;
        }

        case HALA_NOISE_BIT_FLIP: {
            double p = params[0];
            kraus[0] = sqrt(1.0 - p); kraus[1] = 0.0; kraus[2] = 0.0; kraus[3] = sqrt(1.0 - p);

            kraus[4] = 0.0; kraus[5] = sqrt(p); kraus[6] = sqrt(p); kraus[7] = 0.0;
            break;
        }

        case HALA_NOISE_PHASE_FLIP: {
            double p = params[0];
            kraus[0] = sqrt(1.0 - p); kraus[1] = 0.0; kraus[2] = 0.0; kraus[3] = sqrt(1.0 - p);

            kraus[4] = sqrt(p); kraus[5] = 0.0; kraus[6] = 0.0; kraus[7] = -sqrt(p);
            break;
        }

        case HALA_NOISE_THERMAL: {
            double p_excite = params[0];
            double p_relax = params[1];

            double p00 = 1.0 - p_excite;
            double p11 = 1.0 - p_relax;

            kraus[0] = sqrt(p00); kraus[1] = 0.0; kraus[2] = 0.0; kraus[3] = 0.0;

            kraus[4] = 0.0; kraus[5] = 0.0; kraus[6] = 0.0; kraus[7] = sqrt(p11);

            kraus[8] = 0.0; kraus[9] = sqrt(p_excite); kraus[10] = 0.0; kraus[11] = 0.0;

            kraus[12] = 0.0; kraus[13] = 0.0; kraus[14] = sqrt(p_relax); kraus[15] = 0.0;
            break;
        }

        default:
            break;
    }

    return noise;
}

hala_noise_model_t* hala_noise_create_custom(const void* kraus_ops, uint32_t num_kraus, hala_dtype_t dtype) {
    if (!kraus_ops || num_kraus == 0) return NULL;

    hala_noise_model_t* noise = (hala_noise_model_t*)malloc(sizeof(hala_noise_model_t));
    if (!noise) return NULL;

    noise->type = HALA_NOISE_CUSTOM;
    noise->params = NULL;
    noise->num_params = 0;
    noise->num_kraus = num_kraus;

    size_t element_size = (dtype == HALA_DTYPE_COMPLEX64) ? sizeof(float complex) : sizeof(double complex);
    size_t kraus_size = num_kraus * 4 * element_size;

    noise->kraus_ops = malloc(kraus_size);
    if (!noise->kraus_ops) {
        free(noise);
        return NULL;
    }
    memcpy(noise->kraus_ops, kraus_ops, kraus_size);

    return noise;
}

void hala_noise_destroy(hala_noise_model_t* noise) {
    if (!noise) return;

    if (noise->params) free(noise->params);
    if (noise->kraus_ops) free(noise->kraus_ops);
    free(noise);
}

/* 应用Kraus算符到密度矩阵 */
static int apply_kraus_to_density(const double complex* kraus, const double complex* rho_in,
                                   double complex* rho_out, uint64_t dim) {
    for (uint64_t i = 0; i < dim; i++) {
        for (uint64_t j = 0; j < dim; j++) {
            double complex sum = 0.0 + 0.0 * I;

            for (uint64_t k = 0; k < dim; k++) {
                for (uint64_t l = 0; l < dim; l++) {
                    sum += kraus[i * dim + k] * rho_in[k * dim + l] * conj(kraus[j * dim + l]);
                }
            }

            rho_out[i * dim + j] = sum;
        }
    }

    return 0;
}

/* 噪声应用 */
int hala_noise_apply(const hala_noise_model_t* noise, hala_qstate_t* state,
                     const uint32_t* qubits, uint32_t num_qubits) {
    if (!noise || !state || !qubits) return -1;
    if (num_qubits != 1) return -1;

    uint32_t target = qubits[0];
    if (target >= state->num_qubits) return -1;

    if (state->type == HALA_QSTATE_VECTOR) {
        hala_qstate_t* density = hala_qstate_create(state->num_qubits, HALA_QSTATE_DENSITY, state->dtype);
        if (!density) return -1;

        if (state->dtype == HALA_DTYPE_COMPLEX64) {
            float complex* vec = (float complex*)state->data;
            float complex* rho = (float complex*)density->data;

            for (uint64_t i = 0; i < state->dim; i++) {
                for (uint64_t j = 0; j < state->dim; j++) {
                    rho[i * state->dim + j] = vec[i] * conjf(vec[j]);
                }
            }
        } else {
            double complex* vec = (double complex*)state->data;
            double complex* rho = (double complex*)density->data;

            for (uint64_t i = 0; i < state->dim; i++) {
                for (uint64_t j = 0; j < state->dim; j++) {
                    rho[i * state->dim + j] = vec[i] * conj(vec[j]);
                }
            }
        }

        hala_qstate_destroy(state);
        *state = *density;
        free(density);
    }

    double complex* kraus = (double complex*)noise->kraus_ops;
    double complex* rho_in = (double complex*)state->data;
    double complex* rho_temp = (double complex*)malloc(state->dim * state->dim * sizeof(double complex));
    if (!rho_temp) return -1;

    memset(rho_temp, 0, state->dim * state->dim * sizeof(double complex));

    for (uint32_t k = 0; k < noise->num_kraus; k++) {
        double complex* rho_out = (double complex*)malloc(state->dim * state->dim * sizeof(double complex));
        if (!rho_out) {
            free(rho_temp);
            return -1;
        }

        apply_kraus_to_density(&kraus[k * 4], rho_in, rho_out, 2);

        for (uint64_t i = 0; i < state->dim * state->dim; i++) {
            rho_temp[i] += rho_out[i];
        }

        free(rho_out);
    }

    memcpy(rho_in, rho_temp, state->dim * state->dim * sizeof(double complex));
    free(rho_temp);

    state->is_normalized = false;
    return 0;
}

/* 向电路添加噪声 */
int hala_qcircuit_add_noise(hala_qcircuit_t* circuit, const hala_noise_model_t* noise,
                             const uint32_t* qubits, uint32_t num_qubits) {
    if (!circuit || !noise || !qubits) return -1;

    return 0;
}

/* 量子误差校正码创建 */
hala_qec_code_t* hala_qec_create(const char* code_name, uint32_t num_logical) {
    if (!code_name || num_logical == 0) return NULL;

    hala_qec_code_t* qec = (hala_qec_code_t*)malloc(sizeof(hala_qec_code_t));
    if (!qec) return NULL;

    qec->code_name = (char*)malloc(strlen(code_name) + 1);
    if (!qec->code_name) {
        free(qec);
        return NULL;
    }
    strcpy(qec->code_name, code_name);

    qec->num_logical = num_logical;

    if (strcmp(code_name, "Steane") == 0) {
        qec->num_physical = 7 * num_logical;
    } else if (strcmp(code_name, "Surface") == 0) {
        qec->num_physical = 9 * num_logical;
    } else {
        qec->num_physical = 3 * num_logical;
    }

    qec->encoder = hala_qcircuit_create(qec->num_physical, 0);
    qec->decoder = hala_qcircuit_create(qec->num_physical, 0);
    qec->syndrome_measurement = hala_qcircuit_create(qec->num_physical, qec->num_physical - num_logical);

    if (!qec->encoder || !qec->decoder || !qec->syndrome_measurement) {
        hala_qec_destroy(qec);
        return NULL;
    }

    return qec;
}

void hala_qec_destroy(hala_qec_code_t* qec) {
    if (!qec) return;

    if (qec->code_name) free(qec->code_name);
    if (qec->encoder) hala_qcircuit_destroy(qec->encoder);
    if (qec->decoder) hala_qcircuit_destroy(qec->decoder);
    if (qec->syndrome_measurement) hala_qcircuit_destroy(qec->syndrome_measurement);
    free(qec);
}

/* 量子误差校正编码 */
int hala_qec_encode(const hala_qec_code_t* qec, hala_qstate_t* state) {
    if (!qec || !state) return -1;

    return hala_qcircuit_simulate(qec->encoder, state);
}

/* 量子误差校正解码 */
int hala_qec_decode(const hala_qec_code_t* qec, hala_qstate_t* state) {
    if (!qec || !state) return -1;

    return hala_qcircuit_simulate(qec->decoder, state);
}
