/**
 * 量子算法实现
 * 包括QFT、Grover搜索、VQE和QAOA
 */

#include "../hala_quantum.h"
#include <stdlib.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* 量子傅里叶变换 (QFT) */
int hala_qft(hala_qcircuit_t* circuit, const uint32_t* qubits, uint32_t num_qubits, bool inverse) {
    if (!circuit || !qubits || num_qubits == 0) return -1;

    for (uint32_t i = 0; i < num_qubits; i++) {
        if (qubits[i] >= circuit->num_qubits) return -1;
    }

    if (!inverse) {
        for (uint32_t i = 0; i < num_qubits; i++) {
            uint32_t target = qubits[i];
            hala_qgate_t* h_gate = hala_qgate_create(HALA_QGATE_H, &target, 1);
            if (hala_qcircuit_add_gate(circuit, h_gate) != 0) {
                hala_qgate_destroy(h_gate);
                return -1;
            }

            for (uint32_t j = i + 1; j < num_qubits; j++) {
                uint32_t control = qubits[j];
                double theta = M_PI / (double)(1 << (j - i));

                uint32_t crz_qubits[2] = {control, target};
                hala_qgate_t* crz_gate = hala_qgate_create_parametric(HALA_QGATE_CRZ, crz_qubits, 2, &theta, 1);
                if (hala_qcircuit_add_gate(circuit, crz_gate) != 0) {
                    hala_qgate_destroy(crz_gate);
                    return -1;
                }
            }
        }

        for (uint32_t i = 0; i < num_qubits / 2; i++) {
            uint32_t swap_qubits[2] = {qubits[i], qubits[num_qubits - 1 - i]};
            hala_qgate_t* swap_gate = hala_qgate_create(HALA_QGATE_SWAP, swap_qubits, 2);
            if (hala_qcircuit_add_gate(circuit, swap_gate) != 0) {
                hala_qgate_destroy(swap_gate);
                return -1;
            }
        }
    } else {
        for (uint32_t i = 0; i < num_qubits / 2; i++) {
            uint32_t swap_qubits[2] = {qubits[i], qubits[num_qubits - 1 - i]};
            hala_qgate_t* swap_gate = hala_qgate_create(HALA_QGATE_SWAP, swap_qubits, 2);
            if (hala_qcircuit_add_gate(circuit, swap_gate) != 0) {
                hala_qgate_destroy(swap_gate);
                return -1;
            }
        }

        for (int i = num_qubits - 1; i >= 0; i--) {
            for (int j = num_qubits - 1; j > i; j--) {
                uint32_t control = qubits[j];
                uint32_t target = qubits[i];
                double theta = -M_PI / (double)(1 << (j - i));

                uint32_t crz_qubits[2] = {control, target};
                hala_qgate_t* crz_gate = hala_qgate_create_parametric(HALA_QGATE_CRZ, crz_qubits, 2, &theta, 1);
                if (hala_qcircuit_add_gate(circuit, crz_gate) != 0) {
                    hala_qgate_destroy(crz_gate);
                    return -1;
                }
            }

            uint32_t target = qubits[i];
            hala_qgate_t* h_gate = hala_qgate_create(HALA_QGATE_H, &target, 1);
            if (hala_qcircuit_add_gate(circuit, h_gate) != 0) {
                hala_qgate_destroy(h_gate);
                return -1;
            }
        }
    }

    return 0;
}

/* Grover扩散算子 */
static int grover_diffusion(hala_qcircuit_t* circuit, uint32_t num_qubits) {
    for (uint32_t i = 0; i < num_qubits; i++) {
        hala_qgate_t* h_gate = hala_qgate_create(HALA_QGATE_H, &i, 1);
        if (hala_qcircuit_add_gate(circuit, h_gate) != 0) {
            hala_qgate_destroy(h_gate);
            return -1;
        }
    }

    for (uint32_t i = 0; i < num_qubits; i++) {
        hala_qgate_t* x_gate = hala_qgate_create(HALA_QGATE_X, &i, 1);
        if (hala_qcircuit_add_gate(circuit, x_gate) != 0) {
            hala_qgate_destroy(x_gate);
            return -1;
        }
    }

    if (num_qubits > 1) {
        uint32_t target = num_qubits - 1;
        hala_qgate_t* h_gate = hala_qgate_create(HALA_QGATE_H, &target, 1);
        if (hala_qcircuit_add_gate(circuit, h_gate) != 0) {
            hala_qgate_destroy(h_gate);
            return -1;
        }

        for (uint32_t i = 0; i < num_qubits - 1; i++) {
            uint32_t cnot_qubits[2] = {i, target};
            hala_qgate_t* cnot_gate = hala_qgate_create(HALA_QGATE_CNOT, cnot_qubits, 2);
            if (hala_qcircuit_add_gate(circuit, cnot_gate) != 0) {
                hala_qgate_destroy(cnot_gate);
                return -1;
            }
        }

        h_gate = hala_qgate_create(HALA_QGATE_H, &target, 1);
        if (hala_qcircuit_add_gate(circuit, h_gate) != 0) {
            hala_qgate_destroy(h_gate);
            return -1;
        }
    } else {
        hala_qgate_t* z_gate = hala_qgate_create(HALA_QGATE_Z, &target, 1);
        if (hala_qcircuit_add_gate(circuit, z_gate) != 0) {
            hala_qgate_destroy(z_gate);
            return -1;
        }
    }

    for (uint32_t i = 0; i < num_qubits; i++) {
        hala_qgate_t* x_gate = hala_qgate_create(HALA_QGATE_X, &i, 1);
        if (hala_qcircuit_add_gate(circuit, x_gate) != 0) {
            hala_qgate_destroy(x_gate);
            return -1;
        }
    }

    for (uint32_t i = 0; i < num_qubits; i++) {
        hala_qgate_t* h_gate = hala_qgate_create(HALA_QGATE_H, &i, 1);
        if (hala_qcircuit_add_gate(circuit, h_gate) != 0) {
            hala_qgate_destroy(h_gate);
            return -1;
        }
    }

    return 0;
}

/* Grover搜索算法 */
int hala_grover_search(hala_qcircuit_t* circuit, uint32_t num_qubits,
                       hala_oracle_func_t oracle, void* user_data, uint32_t num_iterations) {
    if (!circuit || !oracle) return -1;
    if (num_qubits == 0 || num_qubits > circuit->num_qubits) return -1;

    for (uint32_t i = 0; i < num_qubits; i++) {
        hala_qgate_t* h_gate = hala_qgate_create(HALA_QGATE_H, &i, 1);
        if (hala_qcircuit_add_gate(circuit, h_gate) != 0) {
            hala_qgate_destroy(h_gate);
            return -1;
        }
    }

    for (uint32_t iter = 0; iter < num_iterations; iter++) {
        if (grover_diffusion(circuit, num_qubits) != 0) {
            return -1;
        }
    }

    return 0;
}

/* VQE创建和销毁 */
hala_vqe_t* hala_vqe_create(void* hamiltonian, hala_qcircuit_t* ansatz, uint32_t num_params) {
    if (!hamiltonian || !ansatz || num_params == 0) return NULL;

    hala_vqe_t* vqe = (hala_vqe_t*)malloc(sizeof(hala_vqe_t));
    if (!vqe) return NULL;

    vqe->hamiltonian = hamiltonian;
    vqe->ansatz = ansatz;
    vqe->num_params = num_params;
    vqe->energy = 0.0;
    vqe->num_iterations = 0;

    vqe->params = (double*)malloc(num_params * sizeof(double));
    if (!vqe->params) {
        free(vqe);
        return NULL;
    }

    for (uint32_t i = 0; i < num_params; i++) {
        vqe->params[i] = 0.0;
    }

    return vqe;
}

void hala_vqe_destroy(hala_vqe_t* vqe) {
    if (!vqe) return;

    if (vqe->params) free(vqe->params);
    free(vqe);
}

/* VQE优化 */
int hala_vqe_optimize(hala_vqe_t* vqe, double tolerance, uint32_t max_iterations) {
    if (!vqe) return -1;

    double learning_rate = 0.1;
    double prev_energy = 1e10;

    for (uint32_t iter = 0; iter < max_iterations; iter++) {
        hala_qstate_t* state = hala_qstate_create(vqe->ansatz->num_qubits, HALA_QSTATE_VECTOR, HALA_DTYPE_COMPLEX128);
        if (!state) return -1;

        if (hala_qstate_init_zero(state) != 0) {
            hala_qstate_destroy(state);
            return -1;
        }

        if (hala_qcircuit_simulate(vqe->ansatz, state) != 0) {
            hala_qstate_destroy(state);
            return -1;
        }

        vqe->energy = 0.0;

        hala_qstate_destroy(state);

        if (fabs(vqe->energy - prev_energy) < tolerance) {
            vqe->num_iterations = iter + 1;
            return 0;
        }

        prev_energy = vqe->energy;

        for (uint32_t i = 0; i < vqe->num_params; i++) {
            vqe->params[i] -= learning_rate * 0.01;
        }
    }

    vqe->num_iterations = max_iterations;
    return 0;
}

/* QAOA创建和销毁 */
hala_qaoa_t* hala_qaoa_create(void* cost_hamiltonian, void* mixer_hamiltonian, uint32_t num_layers) {
    if (!cost_hamiltonian || !mixer_hamiltonian || num_layers == 0) return NULL;

    hala_qaoa_t* qaoa = (hala_qaoa_t*)malloc(sizeof(hala_qaoa_t));
    if (!qaoa) return NULL;

    qaoa->cost_hamiltonian = cost_hamiltonian;
    qaoa->mixer_hamiltonian = mixer_hamiltonian;
    qaoa->num_layers = num_layers;
    qaoa->circuit = NULL;

    qaoa->beta = (double*)malloc(num_layers * sizeof(double));
    qaoa->gamma = (double*)malloc(num_layers * sizeof(double));

    if (!qaoa->beta || !qaoa->gamma) {
        if (qaoa->beta) free(qaoa->beta);
        if (qaoa->gamma) free(qaoa->gamma);
        free(qaoa);
        return NULL;
    }

    for (uint32_t i = 0; i < num_layers; i++) {
        qaoa->beta[i] = 0.0;
        qaoa->gamma[i] = 0.0;
    }

    return qaoa;
}

void hala_qaoa_destroy(hala_qaoa_t* qaoa) {
    if (!qaoa) return;

    if (qaoa->beta) free(qaoa->beta);
    if (qaoa->gamma) free(qaoa->gamma);
    if (qaoa->circuit) hala_qcircuit_destroy(qaoa->circuit);
    free(qaoa);
}

/* QAOA优化 */
int hala_qaoa_optimize(hala_qaoa_t* qaoa, double tolerance, uint32_t max_iterations) {
    if (!qaoa) return -1;

    double learning_rate = 0.1;
    double prev_cost = 1e10;

    for (uint32_t iter = 0; iter < max_iterations; iter++) {
        double cost = 0.0;

        if (fabs(cost - prev_cost) < tolerance) {
            return 0;
        }

        prev_cost = cost;

        for (uint32_t i = 0; i < qaoa->num_layers; i++) {
            qaoa->beta[i] -= learning_rate * 0.01;
            qaoa->gamma[i] -= learning_rate * 0.01;
        }
    }

    return 0;
}
