// HaLa RF模块 - 噪声分析
// 文档编号：HaLa-PLAN-18-RF-NOISE
// 目标：实现噪声系数、相位噪声和链路预算分析

#include "hala_rf.h"
#include <math.h>
#include <stdlib.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// 噪声参数
typedef struct {
    double noise_figure_db;     // 噪声系数 (dB)
    double noise_temperature;   // 噪声温度 (K)
    double gain_db;             // 增益 (dB)
    double bandwidth;           // 带宽 (Hz)
} NoiseParams;

// 级联噪声系数计算（Friis公式）
double hala_cascaded_noise_figure(NoiseParams* stages, int n_stages) {
    double F_total = 1.0;  // 线性噪声因子

    for (int i = 0; i < n_stages; i++) {
        double F_i = pow(10.0, stages[i].noise_figure_db / 10.0);
        double G_prev = 1.0;

        // 计算前面所有级的增益乘积
        for (int j = 0; j < i; j++) {
            G_prev *= pow(10.0, stages[j].gain_db / 10.0);
        }

        if (i == 0) {
            F_total = F_i;
        } else {
            F_total += (F_i - 1.0) / G_prev;
        }
    }

    return 10.0 * log10(F_total);
}

// 噪声温度转换为噪声系数
double hala_noise_temp_to_nf(double T_noise, double T_ref) {
    // T_ref通常为290K
    double F = 1.0 + T_noise / T_ref;
    return 10.0 * log10(F);
}

// 噪声系数转换为噪声温度
double hala_nf_to_noise_temp(double nf_db, double T_ref) {
    double F = pow(10.0, nf_db / 10.0);
    return T_ref * (F - 1.0);
}

// 热噪声功率
double hala_thermal_noise_power(double temperature, double bandwidth) {
    const double k_B = 1.380649e-23;  // 玻尔兹曼常数 (J/K)
    return k_B * temperature * bandwidth;
}

// 热噪声功率密度（dBm/Hz）
double hala_thermal_noise_density(double temperature) {
    const double k_B = 1.380649e-23;
    double power_per_hz = k_B * temperature;
    return 10.0 * log10(power_per_hz / 1e-3);  // 转换为dBm/Hz
}

// 相位噪声模型
typedef struct {
    double f0;                  // 载波频率 (Hz)
    double* offset_freq;        // 偏移频率数组 (Hz)
    double* phase_noise;        // 相位噪声 (dBc/Hz)
    int n_points;
} PhaseNoiseProfile;

// 创建相位噪声轮廓
PhaseNoiseProfile* hala_phase_noise_create(int n_points) {
    PhaseNoiseProfile* pn = (PhaseNoiseProfile*)malloc(sizeof(PhaseNoiseProfile));
    if (!pn) return NULL;

    pn->n_points = n_points;
    pn->offset_freq = (double*)calloc(n_points, sizeof(double));
    pn->phase_noise = (double*)calloc(n_points, sizeof(double));

    if (!pn->offset_freq || !pn->phase_noise) {
        free(pn->offset_freq);
        free(pn->phase_noise);
        free(pn);
        return NULL;
    }

    return pn;
}

// 销毁相位噪声轮廓
void hala_phase_noise_destroy(PhaseNoiseProfile* pn) {
    if (!pn) return;
    free(pn->offset_freq);
    free(pn->phase_noise);
    free(pn);
}

// Leeson相位噪声模型
double hala_leeson_phase_noise(double f0, double offset_freq, double Q, double F,
                                double P_signal, double flicker_corner) {
    const double k_B = 1.380649e-23;
    const double T = 290.0;  // 室温

    // Leeson公式
    double term1 = 1.0 + pow(f0 / (2.0 * Q * offset_freq), 2);
    double term2 = 1.0 + flicker_corner / offset_freq;

    double L_f = 10.0 * log10((k_B * T * F / P_signal) * term1 * term2);

    return L_f;
}

// 积分相位噪声（抖动）
double hala_integrated_phase_noise(PhaseNoiseProfile* pn, double f_low, double f_high) {
    double integrated = 0.0;

    for (int i = 0; i < pn->n_points - 1; i++) {
        if (pn->offset_freq[i] >= f_low && pn->offset_freq[i] <= f_high) {
            double L_f = pow(10.0, pn->phase_noise[i] / 10.0);
            double df = pn->offset_freq[i+1] - pn->offset_freq[i];
            integrated += L_f * df;
        }
    }

    // 转换为时域抖动（秒）
    double jitter = sqrt(2.0 * integrated) / (2.0 * M_PI * pn->f0);

    return jitter;
}

// 链路预算
typedef struct {
    double tx_power_dbm;        // 发射功率
    double tx_gain_db;          // 发射天线增益
    double path_loss_db;        // 路径损耗
    double rx_gain_db;          // 接收天线增益
    double rx_noise_figure_db;  // 接收机噪声系数
    double bandwidth_hz;        // 带宽
    double required_snr_db;     // 所需信噪比
} LinkBudget;

// 计算接收功率
double hala_received_power(LinkBudget* link) {
    return link->tx_power_dbm + link->tx_gain_db - link->path_loss_db + link->rx_gain_db;
}

// 计算噪声底
double hala_noise_floor(LinkBudget* link) {
    const double k_dBm_Hz = -174.0;  // 热噪声密度 @ 290K
    return k_dBm_Hz + 10.0 * log10(link->bandwidth_hz) + link->rx_noise_figure_db;
}

// 计算链路余量
double hala_link_margin(LinkBudget* link) {
    double rx_power = hala_received_power(link);
    double noise_floor = hala_noise_floor(link);
    double sensitivity = noise_floor + link->required_snr_db;

    return rx_power - sensitivity;
}

// 自由空间路径损耗
double hala_free_space_path_loss(double freq_hz, double distance_m) {
    double lambda = 3.0e8 / freq_hz;
    return 20.0 * log10(4.0 * M_PI * distance_m / lambda);
}

// 雨衰减（ITU-R P.838模型）
double hala_rain_attenuation(double freq_ghz, double rain_rate_mm_hr, double distance_km) {
    // 简化的雨衰减模型
    double k, alpha;

    if (freq_ghz < 10.0) {
        k = 0.0001 * pow(freq_ghz, 2.3);
        alpha = 1.0;
    } else {
        k = 0.01 * pow(freq_ghz, 1.5);
        alpha = 1.2;
    }

    double gamma = k * pow(rain_rate_mm_hr, alpha);  // dB/km
    return gamma * distance_km;
}

// 大气吸收损耗
double hala_atmospheric_absorption(double freq_ghz, double distance_km, double elevation_angle) {
    // 简化模型
    double gamma_o2 = 0.0;  // 氧气吸收
    double gamma_h2o = 0.0; // 水蒸气吸收

    // 氧气吸收峰在60GHz附近
    if (freq_ghz > 50.0 && freq_ghz < 70.0) {
        gamma_o2 = 15.0 * exp(-pow((freq_ghz - 60.0) / 5.0, 2));
    }

    // 水蒸气吸收峰在22GHz附近
    if (freq_ghz > 20.0 && freq_ghz < 25.0) {
        gamma_h2o = 0.1 * exp(-pow((freq_ghz - 22.0) / 2.0, 2));
    }

    double path_length = distance_km / sin(elevation_angle * M_PI / 180.0);
    return (gamma_o2 + gamma_h2o) * path_length;
}

// 多径衰落余量
double hala_multipath_fading_margin(double reliability_percent) {
    // 根据可靠性要求计算衰落余量
    // 使用Rayleigh衰落模型
    double p = reliability_percent / 100.0;
    return -10.0 * log10(1.0 - p);
}

// 误码率（BER）计算 - BPSK
double hala_ber_bpsk(double snr_db) {
    double snr_linear = pow(10.0, snr_db / 10.0);
    return 0.5 * erfc(sqrt(snr_linear));
}

// 误码率（BER）计算 - QPSK
double hala_ber_qpsk(double snr_db) {
    return hala_ber_bpsk(snr_db);  // QPSK与BPSK相同
}

// 误码率（BER）计算 - 16-QAM
double hala_ber_16qam(double snr_db) {
    double snr_linear = pow(10.0, snr_db / 10.0);
    return (3.0 / 8.0) * erfc(sqrt(snr_linear / 10.0));
}
