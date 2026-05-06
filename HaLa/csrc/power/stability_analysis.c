// HaLa Power模块 - 电力系统稳定性分析
// 文档编号：HaLa-PLAN-18-POWER-EXT
// 目标：实现暂态稳定性、小信号稳定性和电压稳定性分析

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <complex.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// 发电机模型
typedef struct {
    int bus_id;
    double H;               // 惯性常数 (s)
    double D;               // 阻尼系数
    double Xd;              // d轴同步电抗 (p.u.)
    double Xq;              // q轴同步电抗 (p.u.)
    double Xd_prime;        // d轴暂态电抗 (p.u.)
    double Xq_prime;        // q轴暂态电抗 (p.u.)
    double Td0_prime;       // d轴开路暂态时间常数 (s)
    double Tq0_prime;       // q轴开路暂态时间常数 (s)
    double Pm;              // 机械功率 (p.u.)
    double Ef;              // 励磁电压 (p.u.)
    double delta;           // 功角 (rad)
    double omega;           // 角速度 (p.u.)
} GeneratorModel;

// 励磁系统模型
typedef struct {
    double Ka;              // 放大器增益
    double Ta;              // 放大器时间常数 (s)
    double Ke;              // 励磁机增益
    double Te;              // 励磁机时间常数 (s)
    double Kf;              // 反馈增益
    double Tf;              // 反馈时间常数 (s)
    double Vref;            // 参考电压 (p.u.)
} ExciterModel;

// 调速器模型
typedef struct {
    double R;               // 调差系数
    double Tg;              // 调速器时间常数 (s)
    double Tt;              // 汽轮机时间常数 (s)
    double Pref;            // 参考功率 (p.u.)
} GovernorModel;

// 负荷模型
typedef struct {
    int bus_id;
    double P0;              // 额定有功功率 (p.u.)
    double Q0;              // 额定无功功率 (p.u.)
    double alpha_p;         // 有功功率电压指数
    double alpha_q;         // 无功功率电压指数
    double beta_p;          // 有功功率频率指数
    double beta_q;          // 无功功率频率指数
} LoadModel;

// 创建发电机模型
GeneratorModel* hala_generator_create(int bus_id) {
    GeneratorModel* gen = (GeneratorModel*)malloc(sizeof(GeneratorModel));
    if (!gen) return NULL;

    gen->bus_id = bus_id;
    gen->H = 5.0;
    gen->D = 2.0;
    gen->Xd = 1.8;
    gen->Xq = 1.7;
    gen->Xd_prime = 0.3;
    gen->Xq_prime = 0.55;
    gen->Td0_prime = 8.0;
    gen->Tq0_prime = 0.4;
    gen->Pm = 0.8;
    gen->Ef = 1.0;
    gen->delta = 0.0;
    gen->omega = 1.0;

    return gen;
}

// 销毁发电机模型
void hala_generator_destroy(GeneratorModel* gen) {
    free(gen);
}

// 摇摆方程（暂态稳定性）
void hala_swing_equation(GeneratorModel* gen, double Pe, double dt) {
    double omega_s = 2.0 * M_PI * 60.0;  // 同步角速度 (rad/s)

    // 加速功率
    double Pa = gen->Pm - Pe - gen->D * (gen->omega - 1.0);

    // 更新角速度
    double d_omega = (omega_s / (2.0 * gen->H)) * Pa * dt;
    gen->omega += d_omega;

    // 更新功角
    gen->delta += omega_s * (gen->omega - 1.0) * dt;
}

// 计算电磁功率
double hala_electromagnetic_power(GeneratorModel* gen, double V_bus, double theta_bus) {
    // 简化的功率方程
    double E = gen->Ef;
    double delta = gen->delta;
    double X = gen->Xd_prime;

    double Pe = (E * V_bus / X) * sin(delta - theta_bus);

    return Pe;
}

// 暂态稳定性仿真（时域法）
int hala_transient_stability_simulation(GeneratorModel** generators, int n_gen,
                                         double* V_bus, double* theta_bus,
                                         double t_fault, double t_clear, double t_end,
                                         double dt) {
    int n_steps = (int)(t_end / dt);
    int stable = 1;

    for (int step = 0; step < n_steps; step++) {
        double t = step * dt;

        for (int i = 0; i < n_gen; i++) {
            GeneratorModel* gen = generators[i];

            // 计算电磁功率
            double Pe;
            if (t >= t_fault && t < t_clear) {
                // 故障期间
                Pe = 0.0;
            } else {
                Pe = hala_electromagnetic_power(gen, V_bus[gen->bus_id], theta_bus[gen->bus_id]);
            }

            // 更新摇摆方程
            hala_swing_equation(gen, Pe, dt);

            // 检查稳定性
            if (fabs(gen->delta) > M_PI) {
                stable = 0;
            }
        }
    }

    return stable;
}

// 等面积准则
double hala_critical_clearing_angle(GeneratorModel* gen, double Pm, double Pmax_pre, double Pmax_post) {
    // 计算临界切除角
    double delta_0 = asin(Pm / Pmax_pre);
    double delta_max = M_PI - asin(Pm / Pmax_post);

    // 加速面积 = 减速面积
    double A1 = Pm * (delta_max - delta_0) - Pmax_pre * (cos(delta_0) - cos(delta_max));
    double A2 = Pmax_post * (cos(delta_max) - cos(M_PI - asin(Pm / Pmax_post)));

    // 临界切除角（简化计算）
    double delta_cr = delta_0 + A2 / Pm;

    return delta_cr;
}

// 临界切除时间
double hala_critical_clearing_time(GeneratorModel* gen, double delta_cr) {
    double omega_s = 2.0 * M_PI * 60.0;
    double t_cr = sqrt((4.0 * gen->H * delta_cr) / (omega_s * gen->Pm));

    return t_cr;
}

// 小信号稳定性分析
typedef struct {
    int n_states;
    double** A_matrix;      // 状态矩阵
    double complex* eigenvalues;
    double* damping_ratios;
    double* frequencies;
} SmallSignalAnalysis;

// 创建小信号分析结构
SmallSignalAnalysis* hala_small_signal_create(int n_states) {
    SmallSignalAnalysis* ssa = (SmallSignalAnalysis*)malloc(sizeof(SmallSignalAnalysis));
    if (!ssa) return NULL;

    ssa->n_states = n_states;

    ssa->A_matrix = (double**)malloc(n_states * sizeof(double*));
    for (int i = 0; i < n_states; i++) {
        ssa->A_matrix[i] = (double*)calloc(n_states, sizeof(double));
    }

    ssa->eigenvalues = (double complex*)calloc(n_states, sizeof(double complex));
    ssa->damping_ratios = (double*)calloc(n_states, sizeof(double));
    ssa->frequencies = (double*)calloc(n_states, sizeof(double));

    return ssa;
}

// 销毁小信号分析结构
void hala_small_signal_destroy(SmallSignalAnalysis* ssa) {
    if (!ssa) return;

    for (int i = 0; i < ssa->n_states; i++) {
        free(ssa->A_matrix[i]);
    }
    free(ssa->A_matrix);
    free(ssa->eigenvalues);
    free(ssa->damping_ratios);
    free(ssa->frequencies);
    free(ssa);
}

// 计算阻尼比和频率
void hala_compute_damping_frequency(SmallSignalAnalysis* ssa) {
    for (int i = 0; i < ssa->n_states; i++) {
        double complex lambda = ssa->eigenvalues[i];
        double sigma = creal(lambda);
        double omega = cimag(lambda);

        // 阻尼比
        if (omega != 0.0) {
            ssa->damping_ratios[i] = -sigma / sqrt(sigma * sigma + omega * omega);
            ssa->frequencies[i] = fabs(omega) / (2.0 * M_PI);
        } else {
            ssa->damping_ratios[i] = (sigma < 0.0) ? 1.0 : -1.0;
            ssa->frequencies[i] = 0.0;
        }
    }
}

// 电压稳定性分析
typedef struct {
    int bus_id;
    double V;               // 电压幅值 (p.u.)
    double P;               // 有功功率 (p.u.)
    double Q;               // 无功功率 (p.u.)
    double dV_dQ;           // V-Q灵敏度
    double L_index;         // L指标
} VoltageStabilityIndex;

// 计算V-Q灵敏度
double hala_vq_sensitivity(double V, double Q, double X) {
    // 简化的V-Q灵敏度
    return -X / (V * V);
}

// 计算L指标（电压稳定性指标）
double hala_l_index(double V, double V_ref, double Z_th, double Z_load) {
    // L指标：0表示稳定，1表示临界
    double L = cabs(Z_th) / (cabs(Z_th) + cabs(Z_load));
    return L;
}

// PV曲线（功率-电压曲线）
void hala_pv_curve(double* P_values, double* V_values, int n_points,
                   double Z_source, double Z_line) {
    for (int i = 0; i < n_points; i++) {
        double P = P_values[i];

        // 求解二次方程得到电压
        double a = 1.0;
        double b = -2.0 * Z_source;
        double c = Z_source * Z_source - P * Z_line;

        double discriminant = b * b - 4.0 * a * c;

        if (discriminant >= 0.0) {
            V_values[i] = (-b + sqrt(discriminant)) / (2.0 * a);
        } else {
            V_values[i] = 0.0;  // 无解，系统崩溃
        }
    }
}

// 最大传输功率
double hala_maximum_power_transfer(double V_source, double Z_source, double Z_line) {
    return V_source * V_source / (4.0 * (Z_source + Z_line));
}

// 继电保护
typedef enum {
    RELAY_OVERCURRENT,
    RELAY_DISTANCE,
    RELAY_DIFFERENTIAL,
    RELAY_FREQUENCY,
    RELAY_VOLTAGE
} RelayType;

typedef struct {
    RelayType type;
    double pickup_value;    // 动作值
    double time_delay;      // 时间延迟 (s)
    int tripped;            // 跳闸标志
} ProtectionRelay;

// 过流保护
int hala_overcurrent_protection(ProtectionRelay* relay, double current, double time) {
    if (current > relay->pickup_value) {
        if (time >= relay->time_delay) {
            relay->tripped = 1;
            return 1;
        }
    }
    return 0;
}

// 距离保护
int hala_distance_protection(ProtectionRelay* relay, double complex Z_measured) {
    double Z_mag = cabs(Z_measured);

    if (Z_mag < relay->pickup_value) {
        relay->tripped = 1;
        return 1;
    }

    return 0;
}

// 频率保护
int hala_frequency_protection(ProtectionRelay* relay, double frequency) {
    double f_nominal = 60.0;  // Hz
    double deviation = fabs(frequency - f_nominal);

    if (deviation > relay->pickup_value) {
        relay->tripped = 1;
        return 1;
    }

    return 0;
}

// 低电压保护
int hala_undervoltage_protection(ProtectionRelay* relay, double voltage, double time) {
    if (voltage < relay->pickup_value) {
        if (time >= relay->time_delay) {
            relay->tripped = 1;
            return 1;
        }
    }
    return 0;
}

// 过电压保护
int hala_overvoltage_protection(ProtectionRelay* relay, double voltage, double time) {
    if (voltage > relay->pickup_value) {
        if (time >= relay->time_delay) {
            relay->tripped = 1;
            return 1;
        }
    }
    return 0;
}
