/**
 * HaLa量子计算模块示例
 * 演示基本量子电路构建和模拟
 */

#include "../hala_quantum.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

/* 示例1: 创建Bell态 */
void example_bell_state(void) {
    printf("=== 示例1: 创建Bell态 ===\n");

    // 创建2量子比特电路
    hala_qcircuit_t* circuit = hala_qcircuit_create(2, 0);
    if (!circuit) {
        printf("错误: 无法创建电路\n");
        return;
    }

    // 添加Hadamard门到第0个量子比特
    uint32_t q0 = 0;
    hala_qgate_t* h_gate = hala_qgate_create(HALA_QGATE_H, &q0, 1);
    hala_qcircuit_add_gate(circuit, h_gate);

    // 添加CNOT门（控制比特0，目标比特1）
    uint32_t cnot_qubits[2] = {0, 1};
    hala_qgate_t* cnot = hala_qgate_create(HALA_QGATE_CNOT, cnot_qubits, 2);
    hala_qcircuit_add_gate(circuit, cnot);

    // 创建量子态并初始化为|00⟩
    hala_qstate_t* state = hala_qstate_create(2, HALA_QSTATE_VECTOR, HALA_DTYPE_COMPLEX128);
    hala_qstate_init_zero(state);

    // 模拟电路
    if (hala_qcircuit_simulate(circuit, state) == 0) {
        printf("Bell态创建成功\n");
        printf("电路深度: %d\n", hala_qcircuit_depth(circuit));

        // 多次测量
        uint64_t outcomes[1000];
        if (hala_qstate_sample(state, 1000, outcomes, NULL) == 0) {
            int count_00 = 0, count_11 = 0;
            for (int i = 0; i < 1000; i++) {
                if (outcomes[i] == 0) count_00++;
                else if (outcomes[i] == 3) count_11++;
            }
            printf("测量结果: |00⟩: %d次, |11⟩: %d次\n", count_00, count_11);
        }
    }

    hala_qstate_destroy(state);
    hala_qcircuit_destroy(circuit);
    printf("\n");
}

/* 示例2: 量子傅里叶变换 */
void example_qft(void) {
    printf("=== 示例2: 量子傅里叶变换 ===\n");

    uint32_t num_qubits = 3;
    hala_qcircuit_t* circuit = hala_qcircuit_create(num_qubits, 0);
    if (!circuit) {
        printf("错误: 无法创建电路\n");
        return;
    }

    // 构建QFT电路
    uint32_t qubits[3] = {0, 1, 2};
    if (hala_qft(circuit, qubits, num_qubits, false) == 0) {
        printf("QFT电路构建成功\n");
        printf("电路深度: %d\n", hala_qcircuit_depth(circuit));
        printf("门数量: %d\n", circuit->num_gates);

        // 创建初始态|001⟩
        hala_qstate_t* state = hala_qstate_create(num_qubits, HALA_QSTATE_VECTOR, HALA_DTYPE_COMPLEX128);
        hala_qstate_init_zero(state);

        // 应用X门到第0个量子比特，创建|001⟩
        uint32_t q0 = 0;
        hala_qgate_t* x_gate = hala_qgate_create(HALA_QGATE_X, &q0, 1);
        hala_qgate_apply(x_gate, state);
        hala_qgate_destroy(x_gate);

        // 应用QFT
        if (hala_qcircuit_simulate(circuit, state) == 0) {
            printf("QFT应用成功\n");
        }

        hala_qstate_destroy(state);
    }

    hala_qcircuit_destroy(circuit);
    printf("\n");
}

/* 示例3: 噪声模拟 */
void example_noise(void) {
    printf("=== 示例3: 噪声模拟 ===\n");

    // 创建单量子比特态
    hala_qstate_t* state = hala_qstate_create(1, HALA_QSTATE_VECTOR, HALA_DTYPE_COMPLEX128);
    hala_qstate_init_plus(state);  // 初始化为|+⟩

    printf("初始态: |+⟩\n");

    // 创建去极化噪声（错误率15%）
    double p = 0.15;
    hala_noise_model_t* noise = hala_noise_create(HALA_NOISE_DEPOLARIZING, &p, 1);
    if (noise) {
        uint32_t qubit = 0;
        if (hala_noise_apply(noise, state, &qubit, 1) == 0) {
            printf("去极化噪声应用成功 (p=%.2f)\n", p);
        }
        hala_noise_destroy(noise);
    }

    // 创建振幅阻尼噪声（衰减率20%）
    double gamma = 0.20;
    noise = hala_noise_create(HALA_NOISE_AMPLITUDE_DAMPING, &gamma, 1);
    if (noise) {
        uint32_t qubit = 0;
        if (hala_noise_apply(noise, state, &qubit, 1) == 0) {
            printf("振幅阻尼噪声应用成功 (γ=%.2f)\n", gamma);
        }
        hala_noise_destroy(noise);
    }

    hala_qstate_destroy(state);
    printf("\n");
}

/* 示例4: 量子态保真度 */
void example_fidelity(void) {
    printf("=== 示例4: 量子态保真度 ===\n");

    // 创建两个量子态
    hala_qstate_t* state1 = hala_qstate_create(2, HALA_QSTATE_VECTOR, HALA_DTYPE_COMPLEX128);
    hala_qstate_t* state2 = hala_qstate_create(2, HALA_QSTATE_VECTOR, HALA_DTYPE_COMPLEX128);

    // 两个态都初始化为|00⟩
    hala_qstate_init_zero(state1);
    hala_qstate_init_zero(state2);

    double fidelity = hala_qstate_fidelity(state1, state2);
    printf("相同态的保真度: %.6f (应该接近1.0)\n", fidelity);

    // 改变state2为|11⟩
    hala_qstate_init_one(state2);
    fidelity = hala_qstate_fidelity(state1, state2);
    printf("正交态的保真度: %.6f (应该接近0.0)\n", fidelity);

    hala_qstate_destroy(state1);
    hala_qstate_destroy(state2);
    printf("\n");
}

/* 示例5: 电路优化 */
void example_circuit_optimization(void) {
    printf("=== 示例5: 电路优化 ===\n");

    hala_qcircuit_t* circuit = hala_qcircuit_create(2, 0);

    // 添加一些可以消除的门
    uint32_t q0 = 0;
    hala_qgate_t* x1 = hala_qgate_create(HALA_QGATE_X, &q0, 1);
    hala_qgate_t* x2 = hala_qgate_create(HALA_QGATE_X, &q0, 1);
    hala_qgate_t* h1 = hala_qgate_create(HALA_QGATE_H, &q0, 1);
    hala_qgate_t* h2 = hala_qgate_create(HALA_QGATE_H, &q0, 1);

    hala_qcircuit_add_gate(circuit, x1);
    hala_qcircuit_add_gate(circuit, x2);  // X·X = I，可以消除
    hala_qcircuit_add_gate(circuit, h1);
    hala_qcircuit_add_gate(circuit, h2);  // H·H = I，可以消除

    printf("优化前门数量: %d\n", circuit->num_gates);

    if (hala_qcircuit_optimize(circuit) == 0) {
        printf("优化后门数量: %d\n", circuit->num_gates);
    }

    hala_qcircuit_destroy(circuit);
    printf("\n");
}

/* 示例6: 张量积 */
void example_tensor_product(void) {
    printf("=== 示例6: 张量积 ===\n");

    // 创建两个单量子比特态
    hala_qstate_t* state1 = hala_qstate_create(1, HALA_QSTATE_VECTOR, HALA_DTYPE_COMPLEX128);
    hala_qstate_t* state2 = hala_qstate_create(1, HALA_QSTATE_VECTOR, HALA_DTYPE_COMPLEX128);

    hala_qstate_init_zero(state1);  // |0⟩
    hala_qstate_init_one(state2);   // |1⟩

    // 计算张量积 |0⟩⊗|1⟩ = |01⟩
    hala_qstate_t* result = hala_qstate_create(2, HALA_QSTATE_VECTOR, HALA_DTYPE_COMPLEX128);
    if (hala_qstate_tensor_product(state1, state2, result) == 0) {
        printf("张量积计算成功: |0⟩⊗|1⟩ = |01⟩\n");
        printf("结果态量子比特数: %d\n", result->num_qubits);
    }

    hala_qstate_destroy(state1);
    hala_qstate_destroy(state2);
    hala_qstate_destroy(result);
    printf("\n");
}

int main(void) {
    printf("HaLa量子计算模块示例程序\n");
    printf("================================\n\n");

    example_bell_state();
    example_qft();
    example_noise();
    example_fidelity();
    example_circuit_optimization();
    example_tensor_product();

    printf("所有示例执行完成\n");
    return 0;
}
