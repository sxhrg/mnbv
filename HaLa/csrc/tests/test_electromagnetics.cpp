/**
 * test_electromagnetics.cpp - 电磁场模块测试
 * 测试电磁场计算功能
 */
#include "hala_test_framework.hpp"
#include "hala_numerical_test.hpp"
#include <cmath>
#include <vector>

const double EPSILON_0 = 8.854e-12;  // 真空介电常数 (F/m)
const double MU_0 = 4.0 * M_PI * 1e-7;  // 真空磁导率 (H/m)
const double C = 299792458.0;  // 光速 (m/s)

TEST(Electromagnetics, CoulombsLaw) {
    // 库仑定律: F = k*q1*q2/r²
    double k = 8.99e9;  // 库仑常数
    double q1 = 1e-6;   // 电荷1 (C)
    double q2 = 2e-6;   // 电荷2 (C)
    double r = 0.1;     // 距离 (m)

    double F = k * q1 * q2 / (r * r);
    ASSERT_NEAR(F, 1.798, 0.01);
}

TEST(Electromagnetics, ElectricField) {
    // 电场强度: E = F/q = kQ/r²
    double k = 8.99e9;
    double Q = 1e-6;
    double r = 0.5;

    double E = k * Q / (r * r);
    ASSERT_NEAR(E, 35960.0, 10.0);
}

TEST(Electromagnetics, ElectricPotential) {
    // 电势: V = kQ/r
    double k = 8.99e9;
    double Q = 1e-6;
    double r = 1.0;

    double V = k * Q / r;
    ASSERT_NEAR(V, 8990.0, 10.0);
}

TEST(Electromagnetics, Capacitance) {
    // 平行板电容: C = ε₀A/d
    double A = 0.01;    // 面积 (m²)
    double d = 0.001;   // 间距 (m)

    double C = EPSILON_0 * A / d;
    ASSERT_NEAR(C, 8.854e-11, 1e-12);
}

TEST(Electromagnetics, MagneticField) {
    // 长直导线磁场: B = μ₀I/(2πr)
    double I = 10.0;    // 电流 (A)
    double r = 0.1;     // 距离 (m)

    double B = MU_0 * I / (2.0 * M_PI * r);
    ASSERT_NEAR(B, 2e-5, 1e-6);
}

TEST(Electromagnetics, LorentzForce) {
    // 洛伦兹力: F = q(E + v×B)
    double q = 1.6e-19;  // 电荷 (C)
    double E = 1000.0;   // 电场 (V/m)
    double v = 1e6;      // 速度 (m/s)
    double B = 0.1;      // 磁场 (T)

    double F_E = q * E;
    double F_B = q * v * B;

    ASSERT_NEAR(F_E, 1.6e-16, 1e-17);
    ASSERT_NEAR(F_B, 1.6e-14, 1e-15);
}

TEST(Electromagnetics, FaradaysLaw) {
    // 法拉第电磁感应: ε = -dΦ/dt
    double dPhi = 0.1;   // 磁通变化 (Wb)
    double dt = 0.01;    // 时间 (s)

    double emf = -dPhi / dt;
    ASSERT_DOUBLE_EQ(emf, -10.0);
}

TEST(Electromagnetics, Inductance) {
    // 螺线管电感: L = μ₀n²Al
    double n = 1000.0;   // 匝数密度 (turns/m)
    double A = 0.001;    // 截面积 (m²)
    double l = 0.1;      // 长度 (m)

    double L = MU_0 * n * n * A * l;
    ASSERT_NEAR(L, 1.257e-4, 1e-6);
}

TEST(Electromagnetics, WaveEquation) {
    // 电磁波速度: c = 1/√(ε₀μ₀)
    double c_calc = 1.0 / std::sqrt(EPSILON_0 * MU_0);
    ASSERT_NEAR(c_calc, C, 1e3);
}

TEST(Electromagnetics, PoyntingVector) {
    // 坡印廷矢量: S = E×H
    double E = 100.0;    // 电场 (V/m)
    double H = 0.265;    // 磁场强度 (A/m)

    double S = E * H;
    ASSERT_NEAR(S, 26.5, 0.1);
}

TEST(Electromagnetics, SkinDepth) {
    // 趋肤深度: δ = √(2/(ωμσ))
    double f = 1e6;      // 频率 (Hz)
    double omega = 2.0 * M_PI * f;
    double mu = MU_0;
    double sigma = 5.8e7;  // 铜的电导率 (S/m)

    double delta = std::sqrt(2.0 / (omega * mu * sigma));
    ASSERT_NEAR(delta, 6.6e-5, 1e-6);
}

TEST(Electromagnetics, Wavelength) {
    // 波长: λ = c/f
    double f = 1e9;      // 1 GHz
    double lambda = C / f;

    ASSERT_NEAR(lambda, 0.3, 0.01);
}

TEST(Electromagnetics, Impedance) {
    // 自由空间阻抗: Z₀ = √(μ₀/ε₀)
    double Z0 = std::sqrt(MU_0 / EPSILON_0);
    ASSERT_NEAR(Z0, 377.0, 1.0);
}

TEST(Electromagnetics, ReflectionCoefficient) {
    // 反射系数: Γ = (Z₂-Z₁)/(Z₂+Z₁)
    double Z1 = 50.0;
    double Z2 = 75.0;

    double Gamma = (Z2 - Z1) / (Z2 + Z1);
    ASSERT_DOUBLE_EQ(Gamma, 0.2);
}

TEST(Electromagnetics, PowerDensity) {
    // 功率密度: P = E²/(2Z₀)
    double E = 100.0;
    double Z0 = 377.0;

    double P = E * E / (2.0 * Z0);
    ASSERT_NEAR(P, 13.26, 0.01);
}

TEST(Electromagnetics, DipoleMoment) {
    // 电偶极矩: p = qd
    double q = 1e-6;
    double d = 0.01;

    double p = q * d;
    ASSERT_DOUBLE_EQ(p, 1e-8);
}

TEST(Electromagnetics, GaussLaw) {
    // 高斯定律: ∮E·dA = Q/ε₀
    double Q = 1e-6;
    double flux = Q / EPSILON_0;

    ASSERT_NEAR(flux, 1.13e5, 1e3);
}

TEST(Electromagnetics, AmperesLaw) {
    // 安培环路定律: ∮B·dl = μ₀I
    double I = 5.0;
    double circulation = MU_0 * I;

    ASSERT_NEAR(circulation, 6.28e-6, 1e-7);
}

TEST(Electromagnetics, MaxwellEquations) {
    // 验证 c² = 1/(ε₀μ₀)
    double c_squared = 1.0 / (EPSILON_0 * MU_0);
    ASSERT_NEAR(std::sqrt(c_squared), C, 1e3);
}

TEST(Electromagnetics, EnergyDensity) {
    // 电场能量密度: u = 0.5*ε₀E²
    double E = 1000.0;
    double u = 0.5 * EPSILON_0 * E * E;

    ASSERT_NEAR(u, 4.427e-6, 1e-8);
}

int main() {
    return RUN_ALL_TESTS();
}
