// HaLa RF模块 - 混频器和调制器
// 文档编号：HaLa-PLAN-18-RF-MIXER
// 目标：实现混频器、调制器和解调器功能

#include "hala_rf.h"
#include <math.h>
#include <complex.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// 混频器类型
typedef enum {
    MIXER_SINGLE_BALANCED,
    MIXER_DOUBLE_BALANCED,
    MIXER_TRIPLE_BALANCED,
    MIXER_IMAGE_REJECT,
    MIXER_HARMONIC
} MixerType;

// 混频器规格
typedef struct {
    MixerType type;
    double lo_freq;             // 本振频率 (Hz)
    double rf_freq;             // 射频频率 (Hz)
    double if_freq;             // 中频频率 (Hz)
    double conversion_loss_db;  // 转换损耗 (dB)
    double isolation_db;        // 隔离度 (dB)
    double ip3_dbm;             // 三阶交调点 (dBm)
    double lo_power_dbm;        // 本振功率 (dBm)
} MixerSpec;

// 混频器输出
typedef struct {
    double if_power;            // 中频功率
    double image_power;         // 镜像功率
    double lo_leakage;          // 本振泄漏
    double spurious_power;      // 杂散功率
} MixerOutput;

// 混频器分析
MixerOutput hala_mixer_analysis(MixerSpec* mixer, double rf_power_dbm) {
    MixerOutput output;

    // 转换损耗
    output.if_power = rf_power_dbm - mixer->conversion_loss_db;

    // 镜像抑制
    double image_rejection = (mixer->type == MIXER_IMAGE_REJECT) ? 40.0 : 20.0;
    output.image_power = rf_power_dbm - image_rejection;

    // 本振泄漏
    output.lo_leakage = mixer->lo_power_dbm - mixer->isolation_db;

    // 杂散（简化模型）
    output.spurious_power = rf_power_dbm - 30.0;

    return output;
}

// 上变频
double complex hala_upconversion(double complex baseband, double lo_freq, double time) {
    double complex lo_signal = cexp(I * 2.0 * M_PI * lo_freq * time);
    return baseband * lo_signal;
}

// 下变频
double complex hala_downconversion(double complex rf_signal, double lo_freq, double time) {
    double complex lo_signal = cexp(-I * 2.0 * M_PI * lo_freq * time);
    return rf_signal * lo_signal;
}

// IQ调制器
typedef struct {
    double carrier_freq;
    double i_offset;            // I路直流偏置
    double q_offset;            // Q路直流偏置
    double gain_imbalance;      // 增益不平衡
    double phase_imbalance;     // 相位不平衡
} IQModulator;

// IQ调制
double complex hala_iq_modulation(IQModulator* mod, double i_signal, double q_signal, double time) {
    // 添加偏置
    double i = i_signal + mod->i_offset;
    double q = q_signal + mod->q_offset;

    // 应用增益和相位不平衡
    double i_mod = i * (1.0 + mod->gain_imbalance / 2.0);
    double q_mod = q * (1.0 - mod->gain_imbalance / 2.0);

    double omega = 2.0 * M_PI * mod->carrier_freq;
    double phase_error = mod->phase_imbalance;

    // 生成调制信号
    double complex modulated = i_mod * cos(omega * time) +
                               I * q_mod * sin(omega * time + phase_error);

    return modulated;
}

// IQ解调
void hala_iq_demodulation(double complex rf_signal, double carrier_freq, double time,
                          double* i_out, double* q_out) {
    double omega = 2.0 * M_PI * carrier_freq;

    // 正交下变频
    *i_out = creal(rf_signal * cexp(-I * omega * time));
    *q_out = cimag(rf_signal * cexp(-I * omega * time));
}

// AM调制
double hala_am_modulation(double carrier_amp, double carrier_freq, double mod_signal,
                          double mod_index, double time) {
    double omega_c = 2.0 * M_PI * carrier_freq;
    return carrier_amp * (1.0 + mod_index * mod_signal) * cos(omega_c * time);
}

// FM调制
double hala_fm_modulation(double carrier_amp, double carrier_freq, double mod_signal,
                          double freq_deviation, double time) {
    double omega_c = 2.0 * M_PI * carrier_freq;
    double phase = omega_c * time + 2.0 * M_PI * freq_deviation * mod_signal;
    return carrier_amp * cos(phase);
}

// PM调制
double hala_pm_modulation(double carrier_amp, double carrier_freq, double mod_signal,
                          double phase_deviation, double time) {
    double omega_c = 2.0 * M_PI * carrier_freq;
    return carrier_amp * cos(omega_c * time + phase_deviation * mod_signal);
}

// QPSK调制
double complex hala_qpsk_modulation(int symbol) {
    // 符号映射: 0->00, 1->01, 2->10, 3->11
    double phase = (2.0 * symbol + 1.0) * M_PI / 4.0;
    return cexp(I * phase);
}

// 16-QAM调制
double complex hala_16qam_modulation(int symbol) {
    // 简化的16-QAM星座图
    int i = (symbol >> 2) & 0x03;
    int q = symbol & 0x03;

    double i_level = (i - 1.5) / sqrt(10.0);
    double q_level = (q - 1.5) / sqrt(10.0);

    return i_level + I * q_level;
}

// 64-QAM调制
double complex hala_64qam_modulation(int symbol) {
    int i = (symbol >> 3) & 0x07;
    int q = symbol & 0x07;

    double i_level = (i - 3.5) / sqrt(42.0);
    double q_level = (q - 3.5) / sqrt(42.0);

    return i_level + I * q_level;
}

// OFDM符号生成
void hala_ofdm_symbol_generate(double complex* subcarriers, int n_subcarriers,
                                double complex* time_domain, int n_samples) {
    // 简化的IFFT（实际应使用FFT库）
    for (int n = 0; n < n_samples; n++) {
        time_domain[n] = 0.0;
        for (int k = 0; k < n_subcarriers; k++) {
            double phase = 2.0 * M_PI * k * n / n_samples;
            time_domain[n] += subcarriers[k] * cexp(I * phase);
        }
        time_domain[n] /= sqrt(n_samples);
    }
}
