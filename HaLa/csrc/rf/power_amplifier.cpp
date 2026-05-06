// HaLa RF模块 - 功率放大器设计与分析
// 文档编号：HaLa-PLAN-18-RF-PA
// 目标：实现功率放大器设计、非线性分析和效率优化

#include "hala_rf.h"
#include <math.h>
#include <complex.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// 功率放大器类型
typedef enum {
    PA_CLASS_A,
    PA_CLASS_B,
    PA_CLASS_AB,
    PA_CLASS_C,
    PA_CLASS_D,
    PA_CLASS_E,
    PA_CLASS_F
} PAClass;

// 功率放大器规格
typedef struct {
    PAClass pa_class;
    double freq;                // 工作频率 (Hz)
    double output_power;        // 输出功率 (W)
    double supply_voltage;      // 供电电压 (V)
    double load_impedance;      // 负载阻抗 (Ω)
    double efficiency;          // 效率
    double gain_db;             // 增益 (dB)
    double p1db;                // 1dB压缩点 (dBm)
    double ip3;                 // 三阶交调点 (dBm)
} PowerAmplifierSpec;

// 负载牵引数据
typedef struct {
    int n_gamma;
    double complex* gamma_load;  // 负载反射系数
    double* output_power;        // 输出功率
    double* efficiency;          // 效率
    double* gain;                // 增益
} LoadPullData;

// 创建负载牵引数据结构
LoadPullData* hala_load_pull_create(int n) {
    LoadPullData* lp = (LoadPullData*)malloc(sizeof(LoadPullData));
    if (!lp) return NULL;

    lp->n_gamma = n;
    lp->gamma_load = (double complex*)calloc(n, sizeof(double complex));
    lp->output_power = (double*)calloc(n, sizeof(double));
    lp->efficiency = (double*)calloc(n, sizeof(double));
    lp->gain = (double*)calloc(n, sizeof(double));

    if (!lp->gamma_load || !lp->output_power || !lp->efficiency || !lp->gain) {
        free(lp->gamma_load);
        free(lp->output_power);
        free(lp->efficiency);
        free(lp->gain);
        free(lp);
        return NULL;
    }

    return lp;
}

// 销毁负载牵引数据
void hala_load_pull_destroy(LoadPullData* lp) {
    if (!lp) return;
    free(lp->gamma_load);
    free(lp->output_power);
    free(lp->efficiency);
    free(lp->gain);
    free(lp);
}

// 计算A类放大器效率
double hala_class_a_efficiency(double output_power, double supply_voltage, double load_resistance) {
    double dc_power = supply_voltage * supply_voltage / (2.0 * load_resistance);
    return (dc_power > 0.0) ? (output_power / dc_power) : 0.0;
}

// 计算B类放大器效率
double hala_class_b_efficiency(double output_power, double supply_voltage) {
    // 理论最大效率 π/4 ≈ 78.5%
    double max_efficiency = M_PI / 4.0;
    double normalized_power = output_power / (supply_voltage * supply_voltage);
    return max_efficiency * sqrt(normalized_power);
}

// 计算AB类放大器效率
double hala_class_ab_efficiency(double output_power, double supply_voltage, double conduction_angle) {
    // 导通角在π到2π之间
    double alpha = conduction_angle;
    double efficiency = (alpha - sin(alpha)) / (4.0 * M_PI * (1.0 - cos(alpha / 2.0)));
    return efficiency;
}

// 计算E类放大器效率
double hala_class_e_efficiency(double q_factor) {
    // E类理论效率可达100%，实际受Q值影响
    return 1.0 / (1.0 + 1.0 / (2.0 * q_factor));
}

// AM-AM特性（增益压缩）
double hala_am_am_characteristic(double input_power, double small_signal_gain, double p1db) {
    // 简化的增益压缩模型
    double gain_linear = pow(10.0, small_signal_gain / 20.0);
    double p1db_linear = pow(10.0, p1db / 10.0);

    double compression = 1.0 / (1.0 + input_power / p1db_linear);
    return 20.0 * log10(gain_linear * compression);
}

// AM-PM特性（相位失真）
double hala_am_pm_characteristic(double input_power, double am_pm_coeff) {
    // AM-PM系数通常以度/dB表示
    return am_pm_coeff * 10.0 * log10(input_power);
}

// 三阶交调失真（IMD3）
double hala_third_order_imd(double input_power, double ip3) {
    // IMD3 = 2*Pin - IP3
    return 2.0 * input_power - ip3;
}

// 邻道功率比（ACPR）
double hala_acpr_calculation(double main_channel_power, double adjacent_channel_power) {
    return 10.0 * log10(main_channel_power / adjacent_channel_power);
}

// 峰均功率比（PAPR）
double hala_papr_calculation(double peak_power, double average_power) {
    return 10.0 * log10(peak_power / average_power);
}

// 负载牵引仿真
void hala_load_pull_simulation(PowerAmplifierSpec* pa, LoadPullData* lp) {
    // 在Smith圆图上扫描负载阻抗
    int idx = 0;
    for (int i = 0; i < 10; i++) {
        for (int j = 0; j < 10; j++) {
            if (idx >= lp->n_gamma) break;

            // 生成Smith圆图上的点
            double mag = i / 10.0;
            double phase = j * 2.0 * M_PI / 10.0;
            lp->gamma_load[idx] = mag * cexp(I * phase);

            // 计算对应的负载阻抗
            double complex Z_load = pa->load_impedance * (1.0 + lp->gamma_load[idx]) /
                                    (1.0 - lp->gamma_load[idx]);

            // 简化的功率和效率计算
            double mismatch_loss = 1.0 - mag * mag;
            lp->output_power[idx] = pa->output_power * mismatch_loss;
            lp->efficiency[idx] = pa->efficiency * mismatch_loss;
            lp->gain[idx] = pa->gain_db - 10.0 * log10(1.0 / mismatch_loss);

            idx++;
        }
    }
}

// 源牵引仿真
void hala_source_pull_simulation(PowerAmplifierSpec* pa, double complex* gamma_source,
                                  double* gain, int n_points) {
    for (int i = 0; i < n_points; i++) {
        // 计算源失配对增益的影响
        double mag = cabs(gamma_source[i]);
        double mismatch_factor = (1.0 - mag * mag) / pow(cabs(1.0 - gamma_source[i]), 2);
        gain[i] = pa->gain_db + 10.0 * log10(mismatch_factor);
    }
}

// L型匹配网络设计
typedef struct {
    double L;  // 电感值 (H)
    double C;  // 电容值 (F)
    int topology;  // 0: 低通, 1: 高通
} LMatchNetwork;

LMatchNetwork hala_l_match_design(double complex Z_source, double complex Z_load, double freq) {
    LMatchNetwork match;
    double omega = 2.0 * M_PI * freq;

    double Rs = creal(Z_source);
    double Xs = cimag(Z_source);
    double Rl = creal(Z_load);
    double Xl = cimag(Z_load);

    // 简化设计（假设纯电阻匹配）
    if (Rs > Rl) {
        // 低通拓扑
        match.topology = 0;
        double Q = sqrt(Rs / Rl - 1.0);
        match.L = Q * Rl / omega;
        match.C = Q / (omega * Rs);
    } else {
        // 高通拓扑
        match.topology = 1;
        double Q = sqrt(Rl / Rs - 1.0);
        match.C = 1.0 / (omega * Q * Rl);
        match.L = Rs / (omega * Q);
    }

    return match;
}

// Pi型匹配网络设计
typedef struct {
    double C1, C2;  // 电容值 (F)
    double L;       // 电感值 (H)
} PiMatchNetwork;

PiMatchNetwork hala_pi_match_design(double complex Z_source, double complex Z_load,
                                     double freq, double Q) {
    PiMatchNetwork match;
    double omega = 2.0 * M_PI * freq;

    double Rs = creal(Z_source);
    double Rl = creal(Z_load);

    // 虚拟电阻
    double Rv = Q * Rs;

    match.C1 = Q / (omega * Rs);
    match.C2 = Q / (omega * Rl);
    match.L = Rv / (omega * Q);

    return match;
}
