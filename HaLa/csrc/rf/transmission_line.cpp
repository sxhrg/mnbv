// HaLa 射频模块 - 传输线理论
// 文档编号：HaLa-PLAN-18
// 目标：实现传输线分析和阻抗匹配

#include "../include/hala.h"
#include "../include/hala_complex.h"
#include <math.h>

// 传输线参数
typedef struct {
    double Z0;        // 特性阻抗
    double length;    // 长度
    double freq;      // 频率
    double eps_eff;   // 有效介电常数
    double alpha;     // 衰减常数 (Np/m)
    double beta;      // 相位常数 (rad/m)
    char type[32];    // 类型: "microstrip", "stripline", "coax"
} TransmissionLine;

// 创建传输线
TransmissionLine* hala_tline_create(const char *type, double Z0, double length) {
    TransmissionLine *tline = (TransmissionLine*)malloc(sizeof(TransmissionLine));
    if (!tline) return NULL;

    tline->Z0 = Z0;
    tline->length = length;
    tline->freq = 1e9;  // 默认1GHz
    tline->eps_eff = 1.0;
    tline->alpha = 0.0;
    tline->beta = 0.0;
    strncpy(tline->type, type, 31);
    tline->type[31] = '\0';

    return tline;
}

// 销毁传输线
void hala_tline_destroy(TransmissionLine *tline) {
    free(tline);
}

// 计算传播常数
void hala_tline_update_propagation(TransmissionLine *tline, double freq) {
    tline->freq = freq;
    double c = 299792458.0;
    double lambda = c / (freq * sqrt(tline->eps_eff));
    tline->beta = 2.0 * M_PI / lambda;
}

// 微带线特性阻抗计算
double hala_tline_microstrip_z0(double w, double h, double eps_r) {
    // w: 线宽, h: 基板厚度, eps_r: 介电常数
    double u = w / h;
    double eps_eff;

    if (u <= 1.0) {
        eps_eff = (eps_r + 1.0) / 2.0 + (eps_r - 1.0) / 2.0 *
                  (1.0 / sqrt(1.0 + 12.0 / u) + 0.04 * pow(1.0 - u, 2));
    } else {
        eps_eff = (eps_r + 1.0) / 2.0 + (eps_r - 1.0) / 2.0 / sqrt(1.0 + 12.0 / u);
    }

    double Z0;
    if (u <= 1.0) {
        Z0 = 60.0 / sqrt(eps_eff) * log(8.0 / u + u / 4.0);
    } else {
        Z0 = 120.0 * M_PI / (sqrt(eps_eff) * (u + 1.393 + 0.667 * log(u + 1.444)));
    }

    return Z0;
}

// 同轴线特性阻抗
double hala_tline_coax_z0(double D, double d, double eps_r) {
    // D: 外导体内径, d: 内导体外径
    return 60.0 / sqrt(eps_r) * log(D / d);
}

// 带状线特性阻抗
double hala_tline_stripline_z0(double w, double b, double eps_r) {
    // w: 线宽, b: 两地平面间距
    double u = w / b;
    double Z0;

    if (u <= 0.35) {
        Z0 = 60.0 / sqrt(eps_r) * log(4.0 / (M_PI * u));
    } else {
        Z0 = 94.15 / sqrt(eps_r) / (u + 2.0 / M_PI * log(M_PI * u / 2.0 + 1.0));
    }

    return Z0;
}

// 计算反射系数
double complex hala_tline_reflection_coef(double complex ZL, double Z0) {
    return (ZL - Z0) / (ZL + Z0);
}

// 计算输入阻抗
double complex hala_tline_input_impedance(TransmissionLine *tline, double complex ZL) {
    double complex gamma = tline->alpha + I * tline->beta;
    double complex tanh_gl = ctanh(gamma * tline->length);

    return tline->Z0 * (ZL + tline->Z0 * tanh_gl) / (tline->Z0 + ZL * tanh_gl);
}

// 阻抗匹配 - 单枝节匹配
typedef struct {
    double d;         // 枝节位置
    double l;         // 枝节长度
    int is_shunt;     // 是否并联
    double Z0_stub;   // 枝节特性阻抗
} StubMatch;

// 计算单枝节匹配
int hala_tline_single_stub_match(double complex ZL, double Z0,
                                  double beta, StubMatch *match) {
    // 归一化负载阻抗
    double complex zL = ZL / Z0;
    double rL = creal(zL);
    double xL = cimag(zL);

    // 计算枝节位置
    double B = (1.0 - rL * rL - xL * xL) / (2.0 * xL);
    if (B * B < rL) return -1;  // 无解

    double y = sqrt(B * B - rL);
    double d1 = atan2(y - B, 1.0) / beta;
    double d2 = atan2(-y - B, 1.0) / beta;

    // 选择较近的解
    match->d = (d1 > 0 && d1 < d2) ? d1 : d2;
    match->is_shunt = 1;
    match->Z0_stub = Z0;

    // 计算枝节长度
    double complex Yin = 1.0 / zL;  // 简化
    double Bstub = -cimag(Yin);
    match->l = atan(Bstub) / beta;

    return 0;
}

// 四分之一波长变换器
double hala_tline_quarter_wave_transformer(double ZL, double Z0) {
    return sqrt(ZL * Z0);
}

// Smith圆图归一化阻抗
void hala_tline_smith_normalize(double complex Z, double Z0,
                                 double *r, double *x) {
    double complex z = Z / Z0;
    *r = creal(z);
    *x = cimag(z);
}

// Smith圆图反归一化
double complex hala_tline_smith_denormalize(double r, double x, double Z0) {
    return Z0 * (r + I * x);
}

// 计算驻波比
double hala_tline_vswr(double complex Gamma) {
    double rho = cabs(Gamma);
    if (rho >= 1.0) return INFINITY;
    return (1.0 + rho) / (1.0 - rho);
}

// 计算回波损耗
double hala_tline_return_loss(double complex Gamma) {
    return -20.0 * log10(cabs(Gamma));
}

// 计算失配损耗
double hala_tline_mismatch_loss(double complex Gamma) {
    double rho_sq = cabs(Gamma) * cabs(Gamma);
    return -10.0 * log10(1.0 - rho_sq);
}

// 双枝节匹配
typedef struct {
    double d;         // 第一枝节位置
    double l1, l2;    // 两个枝节长度
    double spacing;   // 枝节间距
} DoubleStubMatch;

// 计算双枝节匹配
int hala_tline_double_stub_match(double complex ZL, double Z0,
                                  double spacing, double beta,
                                  DoubleStubMatch *match) {
    match->spacing = spacing;
    match->d = 0.0;

    // 归一化
    double complex yL = Z0 / ZL;
    double gL = creal(yL);
    double bL = cimag(yL);

    // 计算第一枝节电纳
    double d = spacing * beta;
    double tan_d = tan(d);
    double B1_num = bL - tan_d * (1.0 + bL * bL - gL * gL);
    double B1_den = 2.0 * gL * tan_d;

    if (fabs(B1_den) < 1e-10) return -1;

    double B1 = B1_num / B1_den;
    match->l1 = atan(B1) / beta;

    // 计算第二枝节电纳
    double complex y1 = gL + I * (bL + B1);
    double complex y2 = (y1 - I * tan_d) / (1.0 + I * y1 * tan_d);
    double B2 = 1.0 - cimag(y2);
    match->l2 = atan(B2) / beta;

    return 0;
}
