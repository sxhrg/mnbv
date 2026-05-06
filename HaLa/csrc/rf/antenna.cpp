// HaLa 射频模块 - 天线分析
// 文档编号：HaLa-PLAN-18
// 目标：实现天线方向图计算和参数分析

#include "../include/hala.h"
#include "../include/hala_complex.h"
#include <math.h>
#include <string.h>

// 天线结构
typedef struct {
    char type[32];        // 天线类型
    double freq;          // 工作频率
    double *theta;        // 俯仰角数组
    double *phi;          // 方位角数组
    int n_theta, n_phi;   // 角度采样点数
    double complex *E_theta;  // θ分量电场
    double complex *E_phi;    // φ分量电场
    double gain_max;      // 最大增益 (dBi)
    double directivity;   // 方向性系数
    double efficiency;    // 效率
    double Z_in;          // 输入阻抗
} Antenna;

// 创建天线
Antenna* hala_antenna_create(const char *type, double freq,
                              int n_theta, int n_phi) {
    Antenna *ant = (Antenna*)malloc(sizeof(Antenna));
    if (!ant) return NULL;

    strncpy(ant->type, type, 31);
    ant->type[31] = '\0';
    ant->freq = freq;
    ant->n_theta = n_theta;
    ant->n_phi = n_phi;

    int size = n_theta * n_phi;
    ant->theta = (double*)malloc(n_theta * sizeof(double));
    ant->phi = (double*)malloc(n_phi * sizeof(double));
    ant->E_theta = (double complex*)calloc(size, sizeof(double complex));
    ant->E_phi = (double complex*)calloc(size, sizeof(double complex));

    // 初始化角度网格
    for (int i = 0; i < n_theta; i++) {
        ant->theta[i] = M_PI * i / (n_theta - 1);
    }
    for (int j = 0; j < n_phi; j++) {
        ant->phi[j] = 2.0 * M_PI * j / n_phi;
    }

    ant->gain_max = 0.0;
    ant->directivity = 1.0;
    ant->efficiency = 1.0;
    ant->Z_in = 50.0;

    return ant;
}

// 销毁天线
void hala_antenna_destroy(Antenna *ant) {
    if (!ant) return;
    free(ant->theta);
    free(ant->phi);
    free(ant->E_theta);
    free(ant->E_phi);
    free(ant);
}

// 设置场分量
void hala_antenna_set_field(Antenna *ant, int i_theta, int i_phi,
                             double complex E_theta, double complex E_phi) {
    int idx = i_theta * ant->n_phi + i_phi;
    ant->E_theta[idx] = E_theta;
    ant->E_phi[idx] = E_phi;
}

// 计算辐射强度
double hala_antenna_radiation_intensity(Antenna *ant, int i_theta, int i_phi) {
    int idx = i_theta * ant->n_phi + i_phi;
    double E_theta_mag = cabs(ant->E_theta[idx]);
    double E_phi_mag = cabs(ant->E_phi[idx]);
    double eta = 377.0;  // 自由空间波阻抗
    return (E_theta_mag * E_theta_mag + E_phi_mag * E_phi_mag) / (2.0 * eta);
}

// 计算总辐射功率
double hala_antenna_radiated_power(Antenna *ant) {
    double P_rad = 0.0;
    double dtheta = M_PI / (ant->n_theta - 1);
    double dphi = 2.0 * M_PI / ant->n_phi;

    for (int i = 0; i < ant->n_theta; i++) {
        double theta = ant->theta[i];
        double sin_theta = sin(theta);
        for (int j = 0; j < ant->n_phi; j++) {
            double U = hala_antenna_radiation_intensity(ant, i, j);
            P_rad += U * sin_theta * dtheta * dphi;
        }
    }

    return P_rad;
}

// 计算方向性系数
double hala_antenna_directivity(Antenna *ant) {
    double P_rad = hala_antenna_radiated_power(ant);
    double U_max = 0.0;

    for (int i = 0; i < ant->n_theta; i++) {
        for (int j = 0; j < ant->n_phi; j++) {
            double U = hala_antenna_radiation_intensity(ant, i, j);
            if (U > U_max) U_max = U;
        }
    }

    ant->directivity = 4.0 * M_PI * U_max / P_rad;
    return ant->directivity;
}

// 计算增益
double hala_antenna_gain(Antenna *ant) {
    double D = hala_antenna_directivity(ant);
    ant->gain_max = 10.0 * log10(D * ant->efficiency);
    return ant->gain_max;
}

// 半功率波束宽度
double hala_antenna_hpbw(Antenna *ant, int phi_idx) {
    double U_max = 0.0;
    int theta_max = 0;

    // 找最大值
    for (int i = 0; i < ant->n_theta; i++) {
        double U = hala_antenna_radiation_intensity(ant, i, phi_idx);
        if (U > U_max) {
            U_max = U;
            theta_max = i;
        }
    }

    double U_half = U_max / 2.0;
    int theta1 = theta_max, theta2 = theta_max;

    // 向下搜索
    for (int i = theta_max; i >= 0; i--) {
        double U = hala_antenna_radiation_intensity(ant, i, phi_idx);
        if (U < U_half) {
            theta1 = i;
            break;
        }
    }

    // 向上搜索
    for (int i = theta_max; i < ant->n_theta; i++) {
        double U = hala_antenna_radiation_intensity(ant, i, phi_idx);
        if (U < U_half) {
            theta2 = i;
            break;
        }
    }

    return fabs(ant->theta[theta2] - ant->theta[theta1]) * 180.0 / M_PI;
}

// 偶极子天线方向图
void hala_antenna_dipole_pattern(Antenna *ant, double length) {
    double lambda = 299792458.0 / ant->freq;
    double k = 2.0 * M_PI / lambda;
    double L = length;

    for (int i = 0; i < ant->n_theta; i++) {
        double theta = ant->theta[i];
        for (int j = 0; j < ant->n_phi; j++) {
            // 半波偶极子方向函数
            double cos_term = cos(k * L / 2.0 * cos(theta));
            double cos_half = cos(k * L / 2.0);
            double sin_theta = sin(theta);

            double complex E_theta_val = 0.0;
            if (fabs(sin_theta) > 1e-10) {
                E_theta_val = (cos_term - cos_half) / sin_theta;
            }

            hala_antenna_set_field(ant, i, j, E_theta_val, 0.0);
        }
    }
}

// 贴片天线方向图（简化模型）
void hala_antenna_patch_pattern(Antenna *ant, double W, double L) {
    double lambda = 299792458.0 / ant->freq;
    double k = 2.0 * M_PI / lambda;

    for (int i = 0; i < ant->n_theta; i++) {
        double theta = ant->theta[i];
        for (int j = 0; j < ant->n_phi; j++) {
            double phi = ant->phi[j];

            // 简化的贴片天线方向函数
            double cos_theta = cos(theta);
            double sin_theta = sin(theta);

            double complex E_theta_val = cos_theta * cos(phi);
            double complex E_phi_val = -sin(phi);

            // 阵因子
            double kx = k * sin_theta * cos(phi);
            double ky = k * sin_theta * sin(phi);
            double sinc_x = (fabs(kx * W / 2.0) > 1e-10) ?
                sin(kx * W / 2.0) / (kx * W / 2.0) : 1.0;
            double sinc_y = (fabs(ky * L / 2.0) > 1e-10) ?
                sin(ky * L / 2.0) / (ky * L / 2.0) : 1.0;

            E_theta_val *= sinc_x * sinc_y;
            E_phi_val *= sinc_x * sinc_y;

            hala_antenna_set_field(ant, i, j, E_theta_val, E_phi_val);
        }
    }
}

// 阵列天线方向图
void hala_antenna_array_pattern(Antenna *ant, int N, double d,
                                 double *weights, double *phases) {
    double lambda = 299792458.0 / ant->freq;
    double k = 2.0 * M_PI / lambda;

    for (int i = 0; i < ant->n_theta; i++) {
        double theta = ant->theta[i];
        for (int j = 0; j < ant->n_phi; j++) {
            double complex AF = 0.0;  // 阵因子

            // 线阵
            for (int n = 0; n < N; n++) {
                double phase = k * n * d * cos(theta) + phases[n];
                AF += weights[n] * cexp(I * phase);
            }

            double complex E_theta_val = AF * cos(theta);
            hala_antenna_set_field(ant, i, j, E_theta_val, 0.0);
        }
    }
}

// 计算前后比
double hala_antenna_front_to_back_ratio(Antenna *ant) {
    // 假设主瓣在θ=90°, φ=0°
    int i_front = ant->n_theta / 2;
    int j_front = 0;
    int j_back = ant->n_phi / 2;

    double U_front = hala_antenna_radiation_intensity(ant, i_front, j_front);
    double U_back = hala_antenna_radiation_intensity(ant, i_front, j_back);

    return 10.0 * log10(U_front / U_back);
}

// 计算有效孔径
double hala_antenna_effective_aperture(Antenna *ant) {
    double lambda = 299792458.0 / ant->freq;
    double D = hala_antenna_directivity(ant);
    return lambda * lambda * D / (4.0 * M_PI);
}

// 归一化方向图
void hala_antenna_normalize_pattern(Antenna *ant) {
    double max_val = 0.0;

    for (int i = 0; i < ant->n_theta; i++) {
        for (int j = 0; j < ant->n_phi; j++) {
            double U = hala_antenna_radiation_intensity(ant, i, j);
            if (U > max_val) max_val = U;
        }
    }

    if (max_val > 0.0) {
        for (int i = 0; i < ant->n_theta * ant->n_phi; i++) {
            ant->E_theta[i] /= sqrt(max_val);
            ant->E_phi[i] /= sqrt(max_val);
        }
    }
}
