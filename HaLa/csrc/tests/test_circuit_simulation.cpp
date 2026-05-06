/**
 * test_circuit_simulation.cpp - 电路仿真测试
 * 测试电路分析功能
 */
#include "hala_test_framework.hpp"
#include "hala_numerical_test.hpp"
#include <cmath>
#include <vector>

TEST(CircuitSimulation, OhmsLaw) {
    // 欧姆定律: V = IR
    double I = 2.0;  // 电流 (A)
    double R = 5.0;  // 电阻 (Ω)

    double V = I * R;
    ASSERT_DOUBLE_EQ(V, 10.0);
}

TEST(CircuitSimulation, SeriesResistors) {
    // 串联电阻: R_total = R1 + R2 + R3
    double R1 = 10.0, R2 = 20.0, R3 = 30.0;
    double R_total = R1 + R2 + R3;

    ASSERT_DOUBLE_EQ(R_total, 60.0);
}

TEST(CircuitSimulation, ParallelResistors) {
    // 并联电阻: 1/R_total = 1/R1 + 1/R2
    double R1 = 10.0, R2 = 10.0;
    double R_total = 1.0 / (1.0/R1 + 1.0/R2);

    ASSERT_DOUBLE_EQ(R_total, 5.0);
}

TEST(CircuitSimulation, VoltageDivider) {
    // 分压器: V_out = V_in * R2/(R1+R2)
    double V_in = 12.0;
    double R1 = 10.0, R2 = 20.0;

    double V_out = V_in * R2 / (R1 + R2);
    ASSERT_DOUBLE_EQ(V_out, 8.0);
}

TEST(CircuitSimulation, CurrentDivider) {
    // 分流器: I1 = I_total * R2/(R1+R2)
    double I_total = 6.0;
    double R1 = 10.0, R2 = 20.0;

    double I1 = I_total * R2 / (R1 + R2);
    ASSERT_DOUBLE_EQ(I1, 4.0);
}

TEST(CircuitSimulation, PowerDissipation) {
    // 功率: P = I²R = V²/R
    double I = 2.0;
    double R = 10.0;

    double P1 = I * I * R;
    double V = I * R;
    double P2 = V * V / R;

    ASSERT_DOUBLE_EQ(P1, 40.0);
    ASSERT_DOUBLE_EQ(P2, 40.0);
}

TEST(CircuitSimulation, CapacitorCharge) {
    // 电容充电: Q = CV
    double C = 1e-6;  // 1μF
    double V = 10.0;

    double Q = C * V;
    ASSERT_DOUBLE_EQ(Q, 1e-5);
}

TEST(CircuitSimulation, CapacitorEnergy) {
    // 电容储能: E = 0.5*CV²
    double C = 1e-6;
    double V = 10.0;

    double E = 0.5 * C * V * V;
    ASSERT_DOUBLE_EQ(E, 5e-5);
}

TEST(CircuitSimulation, InductorEnergy) {
    // 电感储能: E = 0.5*LI²
    double L = 0.1;  // 0.1H
    double I = 2.0;

    double E = 0.5 * L * I * I;
    ASSERT_DOUBLE_EQ(E, 0.2);
}

TEST(CircuitSimulation, RCTimeConstant) {
    // RC时间常数: τ = RC
    double R = 1000.0;  // 1kΩ
    double C = 1e-6;    // 1μF

    double tau = R * C;
    ASSERT_DOUBLE_EQ(tau, 0.001);  // 1ms
}

TEST(CircuitSimulation, RLTimeConstant) {
    // RL时间常数: τ = L/R
    double L = 0.1;
    double R = 10.0;

    double tau = L / R;
    ASSERT_DOUBLE_EQ(tau, 0.01);
}

TEST(CircuitSimulation, RCCharging) {
    // RC充电: V(t) = V0(1 - e^(-t/τ))
    double V0 = 10.0;
    double R = 1000.0;
    double C = 1e-6;
    double tau = R * C;
    double t = tau;  // 一个时间常数后

    double V = V0 * (1.0 - std::exp(-t / tau));
    ASSERT_NEAR(V, 6.321, 0.01);  // 约63.2%
}

TEST(CircuitSimulation, RCDischarging) {
    // RC放电: V(t) = V0*e^(-t/τ)
    double V0 = 10.0;
    double tau = 0.001;
    double t = tau;

    double V = V0 * std::exp(-t / tau);
    ASSERT_NEAR(V, 3.679, 0.01);  // 约36.8%
}

TEST(CircuitSimulation, ResonantFrequency) {
    // LC谐振频率: f = 1/(2π√(LC))
    double L = 1e-3;  // 1mH
    double C = 1e-6;  // 1μF

    double f = 1.0 / (2.0 * M_PI * std::sqrt(L * C));
    ASSERT_NEAR(f, 5033.0, 10.0);  // 约5kHz
}

TEST(CircuitSimulation, ImpedanceRC) {
    // RC串联阻抗: Z = √(R² + Xc²)
    double R = 100.0;
    double Xc = 100.0;  // 容抗

    double Z = std::sqrt(R*R + Xc*Xc);
    ASSERT_NEAR(Z, 141.42, 0.01);
}

TEST(CircuitSimulation, ImpedanceRL) {
    // RL串联阻抗: Z = √(R² + Xl²)
    double R = 50.0;
    double Xl = 50.0;  // 感抗

    double Z = std::sqrt(R*R + Xl*Xl);
    ASSERT_NEAR(Z, 70.71, 0.01);
}

TEST(CircuitSimulation, PhaseAngle) {
    // 相位角: φ = arctan(X/R)
    double R = 100.0;
    double X = 100.0;

    double phi = std::atan(X / R) * 180.0 / M_PI;
    ASSERT_DOUBLE_EQ(phi, 45.0);
}

TEST(CircuitSimulation, PowerFactor) {
    // 功率因数: pf = cos(φ) = R/Z
    double R = 80.0;
    double Z = 100.0;

    double pf = R / Z;
    ASSERT_DOUBLE_EQ(pf, 0.8);
}

TEST(CircuitSimulation, KirchhoffVoltage) {
    // 基尔霍夫电压定律: ΣV = 0
    double V1 = 10.0, V2 = -5.0, V3 = -5.0;
    double sum = V1 + V2 + V3;

    ASSERT_DOUBLE_EQ(sum, 0.0);
}

TEST(CircuitSimulation, KirchhoffCurrent) {
    // 基尔霍夫电流定律: ΣI = 0
    double I_in = 5.0;
    double I_out1 = 2.0, I_out2 = 3.0;

    double sum = I_in - I_out1 - I_out2;
    ASSERT_DOUBLE_EQ(sum, 0.0);
}

TEST(CircuitSimulation, TheveninEquivalent) {
    // 戴维南等效电路
    double V_th = 10.0;  // 戴维南电压
    double R_th = 5.0;   // 戴维南电阻
    double R_L = 5.0;    // 负载电阻

    double I = V_th / (R_th + R_L);
    ASSERT_DOUBLE_EQ(I, 1.0);
}

int main() {
    return RUN_ALL_TESTS();
}
