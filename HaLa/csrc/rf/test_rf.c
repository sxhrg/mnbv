// HaLa 射频模块 - 测试程序
// 文档编号：HaLa-PLAN-18

#include "hala_rf.h"
#include <stdio.h>
#include <math.h>

// 测试S参数
void test_sparam() {
    printf("=== 测试S参数 ===\n");

    int n_ports = 2;
    int n_freq = 101;
    SParameterNetwork *net = hala_sparam_create(n_ports, n_freq);
    printf("创建%d端口S参数网络, %d频点\n", n_ports, n_freq);

    // 设置频率和S参数
    for (int i = 0; i < n_freq; i++) {
        double freq = 1e9 + i * 1e7;  // 1-2 GHz
        hala_sparam_set_frequency(net, i, freq);

        // 模拟低通滤波器响应
        double f_norm = freq / 1.5e9;
        double complex S11 = 0.1 * cexp(I * f_norm);
        double complex S21 = (1.0 / (1.0 + f_norm * f_norm)) * cexp(-I * f_norm);
        double complex S12 = S21;
        double complex S22 = S11;

        hala_sparam_set(net, i, 0, 0, S11);
        hala_sparam_set(net, i, 0, 1, S12);
        hala_sparam_set(net, i, 1, 0, S21);
        hala_sparam_set(net, i, 1, 1, S22);
    }

    // 计算性能指标
    int mid_idx = n_freq / 2;
    double rl = hala_sparam_return_loss(net, mid_idx, 0);
    double il = hala_sparam_insertion_loss(net, mid_idx, 0, 1);
    double vswr = hala_sparam_vswr(net, mid_idx, 0);
    double k = hala_sparam_stability_k(net, mid_idx);

    printf("中心频率性能:\n");
    printf("  回波损耗: %.2f dB\n", rl);
    printf("  插入损耗: %.2f dB\n", il);
    printf("  驻波比: %.2f\n", vswr);
    printf("  稳定性因数K: %.2f\n", k);

    hala_sparam_destroy(net);
    printf("测试完成\n\n");
}

// 测试传输线
void test_transmission_line() {
    printf("=== 测试传输线 ===\n");

    // 微带线设计
    double w = 3e-3;   // 线宽3mm
    double h = 1.6e-3; // 基板厚度1.6mm
    double eps_r = 4.4; // FR4

    double Z0 = hala_tline_microstrip_z0(w, h, eps_r);
    printf("微带线特性阻抗: %.2f Ω\n", Z0);

    // 同轴线
    double D = 7e-3;   // 外径7mm
    double d = 3e-3;   // 内径3mm
    double Z0_coax = hala_tline_coax_z0(D, d, 2.1);
    printf("同轴线特性阻抗: %.2f Ω\n", Z0_coax);

    // 阻抗匹配
    double complex ZL = 100.0 + 50.0 * I;  // 负载阻抗
    double complex Gamma = hala_tline_reflection_coef(ZL, 50.0);
    double vswr = hala_tline_vswr(Gamma);
    double rl = hala_tline_return_loss(Gamma);

    printf("负载阻抗: %.1f + j%.1f Ω\n", creal(ZL), cimag(ZL));
    printf("反射系数: %.3f∠%.1f°\n", cabs(Gamma), carg(Gamma) * 180 / M_PI);
    printf("驻波比: %.2f\n", vswr);
    printf("回波损耗: %.2f dB\n", rl);

    // 四分之一波长变换器
    double Z_transformer = hala_tline_quarter_wave_transformer(100.0, 50.0);
    printf("λ/4变换器阻抗: %.2f Ω\n", Z_transformer);

    printf("测试完成\n\n");
}

// 测试天线
void test_antenna() {
    printf("=== 测试天线 ===\n");

    double freq = 2.4e9;  // 2.4 GHz
    int n_theta = 181;
    int n_phi = 360;

    Antenna *ant = hala_antenna_create("dipole", freq, n_theta, n_phi);
    printf("创建天线: 频率=%.2f GHz\n", freq / 1e9);

    // 生成半波偶极子方向图
    double lambda = 299792458.0 / freq;
    hala_antenna_dipole_pattern(ant, lambda / 2.0);
    printf("生成半波偶极子方向图\n");

    // 计算参数
    double D = hala_antenna_directivity(ant);
    double gain = hala_antenna_gain(ant);
    double hpbw = hala_antenna_hpbw(ant, 0);
    double Ae = hala_antenna_effective_aperture(ant);

    printf("天线参数:\n");
    printf("  方向性系数: %.2f (%.2f dBi)\n", D, 10 * log10(D));
    printf("  增益: %.2f dBi\n", gain);
    printf("  半功率波束宽度: %.1f°\n", hpbw);
    printf("  有效孔径: %.4f m²\n", Ae);

    // 测试阵列天线
    Antenna *array = hala_antenna_create("array", freq, n_theta, n_phi);
    int N = 8;
    double d = lambda / 2.0;
    double weights[8] = {1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0};
    double phases[8] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0};

    hala_antenna_array_pattern(array, N, d, weights, phases);
    double array_gain = hala_antenna_gain(array);
    printf("\n8元线阵增益: %.2f dBi\n", array_gain);

    hala_antenna_destroy(ant);
    hala_antenna_destroy(array);
    printf("测试完成\n\n");
}

// 测试Smith圆图
void test_smith_chart() {
    printf("=== 测试Smith圆图 ===\n");

    double Z0 = 50.0;
    double complex Z = 75.0 + 25.0 * I;

    double r, x;
    hala_tline_smith_normalize(Z, Z0, &r, &x);
    printf("阻抗: %.1f + j%.1f Ω\n", creal(Z), cimag(Z));
    printf("归一化: r=%.2f, x=%.2f\n", r, x);

    double complex Z_back = hala_tline_smith_denormalize(r, x, Z0);
    printf("反归一化: %.1f + j%.1f Ω\n", creal(Z_back), cimag(Z_back));

    printf("测试完成\n\n");
}

int main() {
    printf("HaLa 射频模块测试\n");
    printf("==================\n\n");

    test_sparam();
    test_transmission_line();
    test_antenna();
    test_smith_chart();

    printf("所有测试完成\n");
    return 0;
}
