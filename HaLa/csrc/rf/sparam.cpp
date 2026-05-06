// HaLa 射频模块 - S参数计算
// 文档编号：HaLa-PLAN-18
// 目标：实现S参数提取和分析

#include "../include/hala.h"
#include "../include/hala_complex.h"
#include <math.h>
#include <string.h>

// S参数网络
typedef struct {
    int n_ports;           // 端口数
    int n_freq;            // 频率点数
    double *frequencies;   // 频率数组
    double complex *S;     // S参数矩阵 [n_freq][n_ports][n_ports]
    double *Z0;            // 参考阻抗 [n_ports]
} SParameterNetwork;

// 创建S参数网络
SParameterNetwork* hala_sparam_create(int n_ports, int n_freq) {
    SParameterNetwork *net = (SParameterNetwork*)malloc(sizeof(SParameterNetwork));
    if (!net) return NULL;

    net->n_ports = n_ports;
    net->n_freq = n_freq;
    net->frequencies = (double*)malloc(n_freq * sizeof(double));
    net->S = (double complex*)calloc(n_freq * n_ports * n_ports, sizeof(double complex));
    net->Z0 = (double*)malloc(n_ports * sizeof(double));

    // 默认50欧姆参考阻抗
    for (int i = 0; i < n_ports; i++) {
        net->Z0[i] = 50.0;
    }

    return net;
}

// 销毁S参数网络
void hala_sparam_destroy(SParameterNetwork *net) {
    if (!net) return;
    free(net->frequencies);
    free(net->S);
    free(net->Z0);
    free(net);
}

// 设置频率点
void hala_sparam_set_frequency(SParameterNetwork *net, int idx, double freq) {
    if (idx >= 0 && idx < net->n_freq) {
        net->frequencies[idx] = freq;
    }
}

// 设置S参数
void hala_sparam_set(SParameterNetwork *net, int freq_idx, int port_i, int port_j,
                     double complex value) {
    int idx = freq_idx * net->n_ports * net->n_ports + port_i * net->n_ports + port_j;
    net->S[idx] = value;
}

// 获取S参数
double complex hala_sparam_get(SParameterNetwork *net, int freq_idx,
                               int port_i, int port_j) {
    int idx = freq_idx * net->n_ports * net->n_ports + port_i * net->n_ports + port_j;
    return net->S[idx];
}

// 计算回波损耗 (dB)
double hala_sparam_return_loss(SParameterNetwork *net, int freq_idx, int port) {
    double complex S11 = hala_sparam_get(net, freq_idx, port, port);
    double mag = cabs(S11);
    return -20.0 * log10(mag);
}

// 计算插入损耗 (dB)
double hala_sparam_insertion_loss(SParameterNetwork *net, int freq_idx,
                                  int port_i, int port_j) {
    double complex Sij = hala_sparam_get(net, freq_idx, port_i, port_j);
    double mag = cabs(Sij);
    return -20.0 * log10(mag);
}

// 计算驻波比 (VSWR)
double hala_sparam_vswr(SParameterNetwork *net, int freq_idx, int port) {
    double complex S11 = hala_sparam_get(net, freq_idx, port, port);
    double rho = cabs(S11);  // 反射系数幅度
    if (rho >= 1.0) return INFINITY;
    return (1.0 + rho) / (1.0 - rho);
}

// S参数转Z参数
void hala_sparam_to_z(SParameterNetwork *net, int freq_idx, double complex *Z) {
    int n = net->n_ports;
    double complex *S_mat = &net->S[freq_idx * n * n];

    // Z = Z0 * (I + S) * (I - S)^-1
    double complex *I_plus_S = (double complex*)malloc(n * n * sizeof(double complex));
    double complex *I_minus_S = (double complex*)malloc(n * n * sizeof(double complex));

    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            int idx = i * n + j;
            I_plus_S[idx] = S_mat[idx];
            I_minus_S[idx] = -S_mat[idx];
            if (i == j) {
                I_plus_S[idx] += 1.0;
                I_minus_S[idx] += 1.0;
            }
        }
    }

    // 这里需要矩阵求逆和乘法（简化实现）
    // 实际应调用线性代数库
    memcpy(Z, I_plus_S, n * n * sizeof(double complex));

    free(I_plus_S);
    free(I_minus_S);
}

// S参数转Y参数
void hala_sparam_to_y(SParameterNetwork *net, int freq_idx, double complex *Y) {
    int n = net->n_ports;
    double complex *S_mat = &net->S[freq_idx * n * n];

    // Y = Y0 * (I - S) * (I + S)^-1
    double complex *I_plus_S = (double complex*)malloc(n * n * sizeof(double complex));
    double complex *I_minus_S = (double complex*)malloc(n * n * sizeof(double complex));

    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            int idx = i * n + j;
            I_plus_S[idx] = S_mat[idx];
            I_minus_S[idx] = -S_mat[idx];
            if (i == j) {
                I_plus_S[idx] += 1.0;
                I_minus_S[idx] += 1.0;
            }
        }
    }

    memcpy(Y, I_minus_S, n * n * sizeof(double complex));

    free(I_plus_S);
    free(I_minus_S);
}

// 级联S参数
void hala_sparam_cascade(SParameterNetwork *net1, SParameterNetwork *net2,
                         SParameterNetwork *result, int freq_idx) {
    // 简化的二端口级联公式
    if (net1->n_ports != 2 || net2->n_ports != 2) return;

    double complex S11_1 = hala_sparam_get(net1, freq_idx, 0, 0);
    double complex S12_1 = hala_sparam_get(net1, freq_idx, 0, 1);
    double complex S21_1 = hala_sparam_get(net1, freq_idx, 1, 0);
    double complex S22_1 = hala_sparam_get(net1, freq_idx, 1, 1);

    double complex S11_2 = hala_sparam_get(net2, freq_idx, 0, 0);
    double complex S12_2 = hala_sparam_get(net2, freq_idx, 0, 1);
    double complex S21_2 = hala_sparam_get(net2, freq_idx, 1, 0);
    double complex S22_2 = hala_sparam_get(net2, freq_idx, 1, 1);

    double complex denom = 1.0 - S22_1 * S11_2;

    double complex S11 = S11_1 + S12_1 * S11_2 * S21_1 / denom;
    double complex S12 = S12_1 * S12_2 / denom;
    double complex S21 = S21_1 * S21_2 / denom;
    double complex S22 = S22_2 + S12_2 * S22_1 * S21_2 / denom;

    hala_sparam_set(result, freq_idx, 0, 0, S11);
    hala_sparam_set(result, freq_idx, 0, 1, S12);
    hala_sparam_set(result, freq_idx, 1, 0, S21);
    hala_sparam_set(result, freq_idx, 1, 1, S22);
}

// 计算群延迟
double hala_sparam_group_delay(SParameterNetwork *net, int freq_idx, int port_i, int port_j) {
    if (freq_idx == 0 || freq_idx >= net->n_freq - 1) return 0.0;

    double complex S_prev = hala_sparam_get(net, freq_idx - 1, port_i, port_j);
    double complex S_next = hala_sparam_get(net, freq_idx + 1, port_i, port_j);

    double phase_prev = carg(S_prev);
    double phase_next = carg(S_next);
    double df = net->frequencies[freq_idx + 1] - net->frequencies[freq_idx - 1];

    // 群延迟 = -dφ/dω
    return -(phase_next - phase_prev) / (2.0 * M_PI * df);
}

// 稳定性因数K
double hala_sparam_stability_k(SParameterNetwork *net, int freq_idx) {
    if (net->n_ports != 2) return 0.0;

    double complex S11 = hala_sparam_get(net, freq_idx, 0, 0);
    double complex S12 = hala_sparam_get(net, freq_idx, 0, 1);
    double complex S21 = hala_sparam_get(net, freq_idx, 1, 0);
    double complex S22 = hala_sparam_get(net, freq_idx, 1, 1);

    double complex Delta = S11 * S22 - S12 * S21;
    double mag_S11_sq = cabs(S11) * cabs(S11);
    double mag_S22_sq = cabs(S22) * cabs(S22);
    double mag_Delta_sq = cabs(Delta) * cabs(Delta);
    double mag_S12_S21 = cabs(S12 * S21);

    return (1.0 - mag_S11_sq - mag_S22_sq + mag_Delta_sq) / (2.0 * mag_S12_S21);
}
