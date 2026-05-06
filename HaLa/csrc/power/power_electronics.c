// HaLa Power模块 - 电力电子与变流器
// 文档编号：HaLa-PLAN-18-POWER-PE
// 目标：实现变流器控制、PWM调制和电力电子器件建模

#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// PWM调制类型
typedef enum {
    PWM_SPWM,               // 正弦PWM
    PWM_SVPWM,              // 空间矢量PWM
    PWM_DPWM,               // 不连续PWM
    PWM_HYBRID
} PWMType;

// 变流器拓扑
typedef enum {
    CONVERTER_VSI,          // 电压源逆变器
    CONVERTER_CSI,          // 电流源逆变器
    CONVERTER_MATRIX,       // 矩阵变流器
    CONVERTER_MULTILEVEL    // 多电平变流器
} ConverterTopology;

// 变流器参数
typedef struct {
    ConverterTopology topology;
    PWMType pwm_type;
    double Vdc;             // 直流母线电压 (V)
    double fsw;             // 开关频率 (Hz)
    double dead_time;       // 死区时间 (s)
    int n_levels;           // 电平数（多电平）
} ConverterParams;

// SPWM调制
void hala_spwm_modulation(double* modulation_signals, int n_phases, double carrier_freq,
                          double fundamental_freq, double modulation_index,
                          int* switching_states, int n_samples) {
    for (int i = 0; i < n_samples; i++) {
        double t = i / (double)n_samples;

        // 载波信号（三角波）
        double carrier = 2.0 * fabs(fmod(carrier_freq * t, 1.0) - 0.5);

        for (int phase = 0; phase < n_phases; phase++) {
            // 调制信号
            double theta = 2.0 * M_PI * fundamental_freq * t + phase * 2.0 * M_PI / n_phases;
            double modulation = modulation_index * sin(theta);

            // 比较生成开关状态
            switching_states[i * n_phases + phase] = (modulation > carrier) ? 1 : 0;
        }
    }
}

// SVPWM调制（空间矢量PWM）
typedef struct {
    int sector;             // 扇区号 (1-6)
    double T1, T2, T0;      // 矢量作用时间
    int V1, V2, V0;         // 矢量编号
} SVPWMOutput;

SVPWMOutput hala_svpwm_modulation(double Valpha, double Vbeta, double Vdc, double Ts) {
    SVPWMOutput output;

    // 计算参考电压幅值和角度
    double Vref = sqrt(Valpha * Valpha + Vbeta * Vbeta);
    double theta = atan2(Vbeta, Valpha);

    // 归一化
    if (theta < 0) theta += 2.0 * M_PI;

    // 确定扇区
    output.sector = (int)(theta / (M_PI / 3.0)) + 1;

    // 计算矢量作用时间
    double theta_sector = theta - (output.sector - 1) * M_PI / 3.0;
    double m = Vref / (Vdc / sqrt(3.0));

    output.T1 = m * Ts * sin(M_PI / 3.0 - theta_sector) / sin(M_PI / 3.0);
    output.T2 = m * Ts * sin(theta_sector) / sin(M_PI / 3.0);
    output.T0 = Ts - output.T1 - output.T2;

    return output;
}

// Clarke变换（abc -> αβ）
void hala_clarke_transform(double a, double b, double c, double* alpha, double* beta) {
    *alpha = (2.0 / 3.0) * (a - 0.5 * b - 0.5 * c);
    *beta = (2.0 / 3.0) * (sqrt(3.0) / 2.0) * (b - c);
}

// 逆Clarke变换（αβ -> abc）
void hala_inverse_clarke_transform(double alpha, double beta, double* a, double* b, double* c) {
    *a = alpha;
    *b = -0.5 * alpha + (sqrt(3.0) / 2.0) * beta;
    *c = -0.5 * alpha - (sqrt(3.0) / 2.0) * beta;
}

// Park变换（αβ -> dq）
void hala_park_transform(double alpha, double beta, double theta, double* d, double* q) {
    double cos_theta = cos(theta);
    double sin_theta = sin(theta);

    *d = alpha * cos_theta + beta * sin_theta;
    *q = -alpha * sin_theta + beta * cos_theta;
}

// 逆Park变换（dq -> αβ）
void hala_inverse_park_transform(double d, double q, double theta, double* alpha, double* beta) {
    double cos_theta = cos(theta);
    double sin_theta = sin(theta);

    *alpha = d * cos_theta - q * sin_theta;
    *beta = d * sin_theta + q * cos_theta;
}

// PI控制器
typedef struct {
    double Kp;              // 比例增益
    double Ki;              // 积分增益
    double integral;        // 积分累积
    double output_min;      // 输出下限
    double output_max;      // 输出上限
} PIController;

// PI控制器更新
double hala_pi_controller_update(PIController* pi, double error, double dt) {
    // 积分项
    pi->integral += error * dt;

    // PI输出
    double output = pi->Kp * error + pi->Ki * pi->integral;

    // 限幅
    if (output > pi->output_max) {
        output = pi->output_max;
        // 抗积分饱和
        pi->integral -= error * dt;
    } else if (output < pi->output_min) {
        output = pi->output_min;
        pi->integral -= error * dt;
    }

    return output;
}

// 矢量控制（FOC）
typedef struct {
    PIController id_controller;     // d轴电流控制器
    PIController iq_controller;     // q轴电流控制器
    PIController speed_controller;  // 速度控制器
    double flux_ref;                // 磁链参考值
} VectorControl;

// 矢量控制更新
void hala_vector_control_update(VectorControl* foc, double id_meas, double iq_meas,
                                 double speed_meas, double speed_ref, double dt,
                                 double* vd_ref, double* vq_ref) {
    // 速度环
    double speed_error = speed_ref - speed_meas;
    double iq_ref = hala_pi_controller_update(&foc->speed_controller, speed_error, dt);

    // d轴电流环（磁链控制）
    double id_ref = foc->flux_ref;
    double id_error = id_ref - id_meas;
    *vd_ref = hala_pi_controller_update(&foc->id_controller, id_error, dt);

    // q轴电流环（转矩控制）
    double iq_error = iq_ref - iq_meas;
    *vq_ref = hala_pi_controller_update(&foc->iq_controller, iq_error, dt);
}

// 直接转矩控制（DTC）
typedef struct {
    double flux_ref;        // 磁链参考值
    double torque_ref;      // 转矩参考值
    double flux_hys;        // 磁链滞环宽度
    double torque_hys;      // 转矩滞环宽度
} DirectTorqueControl;

// DTC开关表
int hala_dtc_switching_table(int flux_status, int torque_status, int sector) {
    // 简化的开关表
    static int table[2][2][6] = {
        {{2, 3, 4, 5, 6, 1}, {6, 1, 2, 3, 4, 5}},
        {{3, 4, 5, 6, 1, 2}, {5, 6, 1, 2, 3, 4}}
    };

    return table[flux_status][torque_status][sector - 1];
}

// 多电平变流器
typedef struct {
    int n_levels;           // 电平数
    double* capacitor_voltages;  // 电容电压
    int* switching_states;  // 开关状态
} MultilevelConverter;

// 创建多电平变流器
MultilevelConverter* hala_multilevel_converter_create(int n_levels) {
    MultilevelConverter* mlc = (MultilevelConverter*)malloc(sizeof(MultilevelConverter));
    if (!mlc) return NULL;

    mlc->n_levels = n_levels;
    mlc->capacitor_voltages = (double*)calloc(n_levels - 1, sizeof(double));
    mlc->switching_states = (int*)calloc(n_levels - 1, sizeof(int));

    return mlc;
}

// 销毁多电平变流器
void hala_multilevel_converter_destroy(MultilevelConverter* mlc) {
    if (!mlc) return;
    free(mlc->capacitor_voltages);
    free(mlc->switching_states);
    free(mlc);
}
