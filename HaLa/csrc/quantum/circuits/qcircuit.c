/**
 * 量子电路实现
 * 支持电路构建、模拟和优化
 */

#include "../hala_quantum.h"
#include <stdlib.h>
#include <string.h>

#define INITIAL_GATE_CAPACITY 64

/* 量子电路创建和销毁 */
hala_qcircuit_t* hala_qcircuit_create(uint32_t num_qubits, uint32_t num_classical) {
    if (num_qubits == 0) return NULL;

    hala_qcircuit_t* circuit = (hala_qcircuit_t*)malloc(sizeof(hala_qcircuit_t));
    if (!circuit) return NULL;

    circuit->num_qubits = num_qubits;
    circuit->num_classical = num_classical;
    circuit->num_gates = 0;
    circuit->capacity = INITIAL_GATE_CAPACITY;
    circuit->name = NULL;
    circuit->metadata = NULL;

    circuit->gates = (hala_qgate_t**)malloc(circuit->capacity * sizeof(hala_qgate_t*));
    if (!circuit->gates) {
        free(circuit);
        return NULL;
    }

    return circuit;
}

void hala_qcircuit_destroy(hala_qcircuit_t* circuit) {
    if (!circuit) return;

    if (circuit->gates) {
        for (uint32_t i = 0; i < circuit->num_gates; i++) {
            hala_qgate_destroy(circuit->gates[i]);
        }
        free(circuit->gates);
    }

    if (circuit->name) free(circuit->name);
    if (circuit->metadata) free(circuit->metadata);
    free(circuit);
}

/* 量子电路构建 */
int hala_qcircuit_add_gate(hala_qcircuit_t* circuit, hala_qgate_t* gate) {
    if (!circuit || !gate) return -1;

    for (uint32_t i = 0; i < gate->num_qubits; i++) {
        if (gate->qubits[i] >= circuit->num_qubits) {
            return -1;
        }
    }

    if (circuit->num_gates >= circuit->capacity) {
        uint32_t new_capacity = circuit->capacity * 2;
        hala_qgate_t** new_gates = (hala_qgate_t**)realloc(circuit->gates, new_capacity * sizeof(hala_qgate_t*));
        if (!new_gates) return -1;

        circuit->gates = new_gates;
        circuit->capacity = new_capacity;
    }

    circuit->gates[circuit->num_gates++] = gate;
    return 0;
}

int hala_qcircuit_insert_gate(hala_qcircuit_t* circuit, uint32_t position, hala_qgate_t* gate) {
    if (!circuit || !gate) return -1;
    if (position > circuit->num_gates) return -1;

    for (uint32_t i = 0; i < gate->num_qubits; i++) {
        if (gate->qubits[i] >= circuit->num_qubits) {
            return -1;
        }
    }

    if (circuit->num_gates >= circuit->capacity) {
        uint32_t new_capacity = circuit->capacity * 2;
        hala_qgate_t** new_gates = (hala_qgate_t**)realloc(circuit->gates, new_capacity * sizeof(hala_qgate_t*));
        if (!new_gates) return -1;

        circuit->gates = new_gates;
        circuit->capacity = new_capacity;
    }

    for (uint32_t i = circuit->num_gates; i > position; i--) {
        circuit->gates[i] = circuit->gates[i - 1];
    }

    circuit->gates[position] = gate;
    circuit->num_gates++;
    return 0;
}

int hala_qcircuit_remove_gate(hala_qcircuit_t* circuit, uint32_t position) {
    if (!circuit) return -1;
    if (position >= circuit->num_gates) return -1;

    hala_qgate_destroy(circuit->gates[position]);

    for (uint32_t i = position; i < circuit->num_gates - 1; i++) {
        circuit->gates[i] = circuit->gates[i + 1];
    }

    circuit->num_gates--;
    return 0;
}

/* 量子电路模拟 */
int hala_qcircuit_simulate(const hala_qcircuit_t* circuit, hala_qstate_t* state) {
    if (!circuit || !state) return -1;
    if (state->num_qubits != circuit->num_qubits) return -1;

    for (uint32_t i = 0; i < circuit->num_gates; i++) {
        if (hala_qgate_apply(circuit->gates[i], state) != 0) {
            return -1;
        }
    }

    return 0;
}

int hala_qcircuit_simulate_shots(const hala_qcircuit_t* circuit, uint32_t num_shots,
                                  uint64_t* outcomes, double* probabilities) {
    if (!circuit || !outcomes) return -1;

    for (uint32_t shot = 0; shot < num_shots; shot++) {
        hala_qstate_t* state = hala_qstate_create(circuit->num_qubits, HALA_QSTATE_VECTOR, HALA_DTYPE_COMPLEX128);
        if (!state) return -1;

        if (hala_qstate_init_zero(state) != 0) {
            hala_qstate_destroy(state);
            return -1;
        }

        if (hala_qcircuit_simulate(circuit, state) != 0) {
            hala_qstate_destroy(state);
            return -1;
        }

        hala_qmeasurement_t result;
        if (hala_qstate_measure_all(state, &result) != 0) {
            hala_qstate_destroy(state);
            return -1;
        }

        outcomes[shot] = result.outcome;
        if (probabilities) {
            probabilities[shot] = result.probability;
        }

        hala_qstate_destroy(state);
    }

    return 0;
}

/* 量子电路深度计算 */
int hala_qcircuit_depth(const hala_qcircuit_t* circuit) {
    if (!circuit) return -1;

    uint32_t* qubit_depth = (uint32_t*)calloc(circuit->num_qubits, sizeof(uint32_t));
    if (!qubit_depth) return -1;

    for (uint32_t i = 0; i < circuit->num_gates; i++) {
        hala_qgate_t* gate = circuit->gates[i];
        uint32_t max_depth = 0;

        for (uint32_t j = 0; j < gate->num_qubits; j++) {
            uint32_t q = gate->qubits[j];
            if (qubit_depth[q] > max_depth) {
                max_depth = qubit_depth[q];
            }
        }

        for (uint32_t j = 0; j < gate->num_qubits; j++) {
            qubit_depth[gate->qubits[j]] = max_depth + 1;
        }
    }

    uint32_t depth = 0;
    for (uint32_t i = 0; i < circuit->num_qubits; i++) {
        if (qubit_depth[i] > depth) {
            depth = qubit_depth[i];
        }
    }

    free(qubit_depth);
    return (int)depth;
}

/* 量子电路优化 - 移除相邻的逆门 */
int hala_qcircuit_optimize(hala_qcircuit_t* circuit) {
    if (!circuit) return -1;

    bool changed = true;
    while (changed) {
        changed = false;

        for (uint32_t i = 0; i < circuit->num_gates - 1; i++) {
            hala_qgate_t* gate1 = circuit->gates[i];
            hala_qgate_t* gate2 = circuit->gates[i + 1];

            if (gate1->num_qubits != gate2->num_qubits) continue;

            bool same_qubits = true;
            for (uint32_t j = 0; j < gate1->num_qubits; j++) {
                if (gate1->qubits[j] != gate2->qubits[j]) {
                    same_qubits = false;
                    break;
                }
            }

            if (!same_qubits) continue;

            bool are_inverse = false;
            if ((gate1->type == HALA_QGATE_X && gate2->type == HALA_QGATE_X) ||
                (gate1->type == HALA_QGATE_Y && gate2->type == HALA_QGATE_Y) ||
                (gate1->type == HALA_QGATE_Z && gate2->type == HALA_QGATE_Z) ||
                (gate1->type == HALA_QGATE_H && gate2->type == HALA_QGATE_H) ||
                (gate1->type == HALA_QGATE_CNOT && gate2->type == HALA_QGATE_CNOT) ||
                (gate1->type == HALA_QGATE_SWAP && gate2->type == HALA_QGATE_SWAP)) {
                are_inverse = true;
            }

            if (are_inverse) {
                hala_qgate_destroy(circuit->gates[i]);
                hala_qgate_destroy(circuit->gates[i + 1]);

                for (uint32_t j = i; j < circuit->num_gates - 2; j++) {
                    circuit->gates[j] = circuit->gates[j + 2];
                }

                circuit->num_gates -= 2;
                changed = true;
                break;
            }
        }
    }

    return 0;
}

/* 量子电路分解 - 将多量子比特门分解为基本门 */
int hala_qcircuit_decompose(hala_qcircuit_t* circuit) {
    if (!circuit) return -1;

    for (uint32_t i = 0; i < circuit->num_gates; i++) {
        hala_qgate_t* gate = circuit->gates[i];

        if (gate->type == HALA_QGATE_TOFFOLI && gate->num_qubits == 3) {
            uint32_t c1 = gate->qubits[0];
            uint32_t c2 = gate->qubits[1];
            uint32_t t = gate->qubits[2];

            hala_qgate_t* h = hala_qgate_create(HALA_QGATE_H, &t, 1);
            uint32_t cnot_qubits1[2] = {c2, t};
            hala_qgate_t* cnot1 = hala_qgate_create(HALA_QGATE_CNOT, cnot_qubits1, 2);

            double theta = -M_PI / 4.0;
            hala_qgate_t* tdg = hala_qgate_create_parametric(HALA_QGATE_RZ, &t, 1, &theta, 1);

            uint32_t cnot_qubits2[2] = {c1, t};
            hala_qgate_t* cnot2 = hala_qgate_create(HALA_QGATE_CNOT, cnot_qubits2, 2);

            theta = M_PI / 4.0;
            hala_qgate_t* tgate = hala_qgate_create_parametric(HALA_QGATE_RZ, &t, 1, &theta, 1);

            hala_qgate_t* cnot3 = hala_qgate_create(HALA_QGATE_CNOT, cnot_qubits1, 2);
            hala_qgate_t* tdg2 = hala_qgate_create_parametric(HALA_QGATE_RZ, &t, 1, &theta, 1);
            hala_qgate_t* cnot4 = hala_qgate_create(HALA_QGATE_CNOT, cnot_qubits2, 2);
            hala_qgate_t* h2 = hala_qgate_create(HALA_QGATE_H, &t, 1);

            hala_qcircuit_insert_gate(circuit, i, h);
            hala_qcircuit_insert_gate(circuit, i + 1, cnot1);
            hala_qcircuit_insert_gate(circuit, i + 2, tdg);
            hala_qcircuit_insert_gate(circuit, i + 3, cnot2);
            hala_qcircuit_insert_gate(circuit, i + 4, tgate);
            hala_qcircuit_insert_gate(circuit, i + 5, cnot3);
            hala_qcircuit_insert_gate(circuit, i + 6, tdg2);
            hala_qcircuit_insert_gate(circuit, i + 7, cnot4);
            hala_qcircuit_insert_gate(circuit, i + 8, h2);

            hala_qcircuit_remove_gate(circuit, i + 9);
            i += 8;
        }
    }

    return 0;
}
