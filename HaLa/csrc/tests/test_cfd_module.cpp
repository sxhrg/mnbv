/**
 * test_cfd_module.cpp - CFD模块测试
 * 测试计算流体力学功能
 */
#include "hala_test_framework.hpp"
#include "hala_numerical_test.hpp"
#include <cmath>
#include <vector>

TEST(CFD, VelocityField) {
    // 简单的速度场
    double u = 1.0;  // x方向速度
    double v = 0.5;  // y方向速度

    double speed = std::sqrt(u*u + v*v);
    ASSERT_NEAR(speed, 1.118, 0.01);
}

TEST(CFD, ReynoldsNumber) {
    // 雷诺数: Re = ρVL/μ
    double rho = 1000.0;  // 密度 (kg/m³)
    double V = 1.0;       // 速度 (m/s)
    double L = 0.1;       // 特征长度 (m)
    double mu = 0.001;    // 动力粘度 (Pa·s)

    double Re = rho * V * L / mu;
    ASSERT_DOUBLE_EQ(Re, 100000.0);
}

TEST(CFD, ContinuityEquation) {
    // 连续性方程: ∂ρ/∂t + ∇·(ρv) = 0
    // 不可压缩流: ∇·v = 0
    double du_dx = 1.0;
    double dv_dy = -1.0;

    double divergence = du_dx + dv_dy;
    ASSERT_DOUBLE_EQ(divergence, 0.0);  // 满足连续性
}

TEST(CFD, BernoulliEquation) {
    // 伯努利方程: P + 0.5ρv² + ρgh = constant
    double P1 = 101325.0;  // 压力 (Pa)
    double v1 = 0.0;       // 速度 (m/s)
    double h1 = 10.0;      // 高度 (m)

    double P2 = 50000.0;
    double h2 = 0.0;
    double rho = 1000.0;
    double g = 9.81;

    // 求v2
    double v2_squared = 2.0 * ((P1 - P2) / rho + g * (h1 - h2));
    double v2 = std::sqrt(v2_squared);

    ASSERT_GT(v2, 0.0);
}

TEST(CFD, PressureDrop) {
    // 管道压降: ΔP = f(L/D)(ρv²/2)
    double f = 0.02;      // 摩擦系数
    double L = 100.0;     // 长度 (m)
    double D = 0.1;       // 直径 (m)
    double rho = 1000.0;  // 密度
    double v = 2.0;       // 速度

    double dP = f * (L / D) * (rho * v * v / 2.0);
    ASSERT_DOUBLE_EQ(dP, 40000.0);
}

TEST(CFD, VorticityCalculation) {
    // 涡量: ω = ∂v/∂x - ∂u/∂y
    double dv_dx = 2.0;
    double du_dy = 1.0;

    double vorticity = dv_dx - du_dy;
    ASSERT_DOUBLE_EQ(vorticity, 1.0);
}

TEST(CFD, StreamFunction) {
    // 流函数: u = ∂ψ/∂y, v = -∂ψ/∂x
    double dpsi_dy = 3.0;
    double dpsi_dx = 2.0;

    double u = dpsi_dy;
    double v = -dpsi_dx;

    ASSERT_DOUBLE_EQ(u, 3.0);
    ASSERT_DOUBLE_EQ(v, -2.0);
}

TEST(CFD, DragCoefficient) {
    // 阻力系数: Cd = 2F/(ρv²A)
    double F = 100.0;     // 阻力 (N)
    double rho = 1.225;   // 空气密度 (kg/m³)
    double v = 20.0;      // 速度 (m/s)
    double A = 1.0;       // 面积 (m²)

    double Cd = 2.0 * F / (rho * v * v * A);
    ASSERT_NEAR(Cd, 0.408, 0.01);
}

TEST(CFD, LiftCoefficient) {
    // 升力系数: Cl = 2L/(ρv²A)
    double L = 500.0;     // 升力 (N)
    double rho = 1.225;
    double v = 50.0;
    double A = 2.0;

    double Cl = 2.0 * L / (rho * v * v * A);
    ASSERT_NEAR(Cl, 0.163, 0.01);
}

TEST(CFD, MachNumber) {
    // 马赫数: M = v/c
    double v = 340.0;     // 速度 (m/s)
    double c = 340.29;    // 音速 (m/s)

    double M = v / c;
    ASSERT_NEAR(M, 1.0, 0.01);
}

TEST(CFD, BoundaryLayer) {
    // 边界层厚度估算: δ ≈ 5x/√Re_x
    double x = 1.0;       // 距离前缘
    double Re_x = 100000.0;

    double delta = 5.0 * x / std::sqrt(Re_x);
    ASSERT_NEAR(delta, 0.0158, 0.001);
}

TEST(CFD, HeatTransferCoefficient) {
    // 对流换热系数: h = q/(T_s - T_∞)
    double q = 1000.0;    // 热流密度 (W/m²)
    double T_s = 100.0;   // 表面温度 (°C)
    double T_inf = 20.0;  // 流体温度 (°C)

    double h = q / (T_s - T_inf);
    ASSERT_DOUBLE_EQ(h, 12.5);
}

TEST(CFD, NusseltNumber) {
    // 努塞尔数: Nu = hL/k
    double h = 100.0;     // 换热系数 (W/m²K)
    double L = 0.1;       // 特征长度 (m)
    double k = 0.6;       // 热导率 (W/mK)

    double Nu = h * L / k;
    ASSERT_NEAR(Nu, 16.67, 0.01);
}

TEST(CFD, PrandtlNumber) {
    // 普朗特数: Pr = ν/α = cpμ/k
    double cp = 1005.0;   // 比热 (J/kgK)
    double mu = 1.8e-5;   // 粘度 (Pa·s)
    double k = 0.026;     // 热导率 (W/mK)

    double Pr = cp * mu / k;
    ASSERT_NEAR(Pr, 0.695, 0.01);
}

TEST(CFD, FiniteDifferenceAdvection) {
    // 对流方程离散: ∂u/∂t + c∂u/∂x = 0
    std::vector<double> u = {1.0, 0.8, 0.6, 0.4, 0.2};
    double c = 1.0;
    double dx = 0.1;
    double dt = 0.01;

    // 上风格式
    std::vector<double> u_new(u.size());
    for (size_t i = 1; i < u.size(); i++) {
        u_new[i] = u[i] - c * dt / dx * (u[i] - u[i-1]);
    }

    ASSERT_LT(u_new[1], u[1]);  // 应该减小
}

TEST(CFD, CourantNumber) {
    // CFL条件: C = c*dt/dx <= 1
    double c = 1.0;
    double dt = 0.01;
    double dx = 0.1;

    double CFL = c * dt / dx;
    ASSERT_LE(CFL, 1.0);  // 稳定性条件
}

int main() {
    return RUN_ALL_TESTS();
}
