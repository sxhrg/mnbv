/**
 * test_ode_solvers.cpp - ODE求解器测试
 * 测试各种常微分方程求解方法
 */
#include "hala_test_framework.hpp"
#include "hala_numerical_test.hpp"
#include <cmath>
#include <vector>
#include <functional>

// ODE求解器类型定义
using ODEFunction = std::function<double(double, double)>;

// Euler方法
double euler_step(ODEFunction f, double t, double y, double h) {
    return y + h * f(t, y);
}

// RK4方法
double rk4_step(ODEFunction f, double t, double y, double h) {
    double k1 = f(t, y);
    double k2 = f(t + h/2, y + h*k1/2);
    double k3 = f(t + h/2, y + h*k2/2);
    double k4 = f(t + h, y + h*k3);
    return y + h * (k1 + 2*k2 + 2*k3 + k4) / 6.0;
}

TEST(ODESolvers, EulerMethodSimple) {
    // 求解 dy/dt = y, y(0) = 1
    // 精确解: y(t) = e^t
    ODEFunction f = [](double t, double y) { return y; };

    double t = 0.0;
    double y = 1.0;
    double h = 0.1;

    // 求解到 t = 1.0
    for (int i = 0; i < 10; i++) {
        y = euler_step(f, t, y, h);
        t += h;
    }

    // 检查结果（Euler方法精度较低）
    double exact = std::exp(1.0);
    ASSERT_NEAR(y, exact, 0.2);  // 允许较大误差
}

TEST(ODESolvers, RK4MethodSimple) {
    // 求解 dy/dt = y, y(0) = 1
    ODEFunction f = [](double t, double y) { return y; };

    double t = 0.0;
    double y = 1.0;
    double h = 0.1;

    for (int i = 0; i < 10; i++) {
        y = rk4_step(f, t, y, h);
        t += h;
    }

    // RK4精度更高
    double exact = std::exp(1.0);
    ASSERT_NEAR(y, exact, 1e-5);
}

TEST(ODESolvers, LinearODE) {
    // 求解 dy/dt = -2y, y(0) = 1
    // 精确解: y(t) = e^(-2t)
    ODEFunction f = [](double t, double y) { return -2.0 * y; };

    double t = 0.0;
    double y = 1.0;
    double h = 0.01;

    for (int i = 0; i < 100; i++) {
        y = rk4_step(f, t, y, h);
        t += h;
    }

    double exact = std::exp(-2.0);
    ASSERT_NEAR(y, exact, 1e-6);
}

TEST(ODESolvers, NonlinearODE) {
    // 求解 dy/dt = y^2, y(0) = 1
    // 精确解: y(t) = 1/(1-t)
    ODEFunction f = [](double t, double y) { return y * y; };

    double t = 0.0;
    double y = 1.0;
    double h = 0.01;

    for (int i = 0; i < 50; i++) {  // 只到 t = 0.5
        y = rk4_step(f, t, y, h);
        t += h;
    }

    double exact = 1.0 / (1.0 - 0.5);
    ASSERT_NEAR(y, exact, 1e-3);
}

TEST(ODESolvers, OscillatorODE) {
    // 简谐振子: d²y/dt² = -y
    // 转换为一阶系统: dy1/dt = y2, dy2/dt = -y1
    auto f1 = [](double t, double y1, double y2) { return y2; };
    auto f2 = [](double t, double y1, double y2) { return -y1; };

    double t = 0.0;
    double y1 = 1.0;  // 位置
    double y2 = 0.0;  // 速度
    double h = 0.01;

    for (int i = 0; i < 628; i++) {  // t = 2π
        double k1_1 = f1(t, y1, y2);
        double k1_2 = f2(t, y1, y2);
        double k2_1 = f1(t + h/2, y1 + h*k1_1/2, y2 + h*k1_2/2);
        double k2_2 = f2(t + h/2, y1 + h*k1_1/2, y2 + h*k1_2/2);
        double k3_1 = f1(t + h/2, y1 + h*k2_1/2, y2 + h*k2_2/2);
        double k3_2 = f2(t + h/2, y1 + h*k2_1/2, y2 + h*k2_2/2);
        double k4_1 = f1(t + h, y1 + h*k3_1, y2 + h*k3_2);
        double k4_2 = f2(t + h, y1 + h*k3_1, y2 + h*k3_2);

        y1 += h * (k1_1 + 2*k2_1 + 2*k3_1 + k4_1) / 6.0;
        y2 += h * (k1_2 + 2*k2_2 + 2*k3_2 + k4_2) / 6.0;
        t += h;
    }

    // 周期为2π，应该回到初始位置
    ASSERT_NEAR(y1, 1.0, 1e-3);
    ASSERT_NEAR(y2, 0.0, 1e-3);
}

TEST(ODESolvers, StiffODE) {
    // 刚性方程: dy/dt = -1000y + 1000
    // 精确解: y(t) = 1 + (y0 - 1)e^(-1000t)
    ODEFunction f = [](double t, double y) { return -1000.0 * y + 1000.0; };

    double t = 0.0;
    double y = 0.0;
    double h = 0.001;  // 需要很小的步长

    for (int i = 0; i < 10; i++) {
        y = rk4_step(f, t, y, h);
        t += h;
    }

    // 应该快速趋向于1
    ASSERT_TRUE(y > 0.5);
}

TEST(ODESolvers, ExponentialGrowth) {
    // dy/dt = ky, y(0) = y0
    double k = 0.5;
    ODEFunction f = [k](double t, double y) { return k * y; };

    double t = 0.0;
    double y = 2.0;
    double h = 0.1;

    for (int i = 0; i < 10; i++) {
        y = rk4_step(f, t, y, h);
        t += h;
    }

    double exact = 2.0 * std::exp(k * 1.0);
    ASSERT_NEAR(y, exact, 1e-5);
}

TEST(ODESolvers, DecayProcess) {
    // 放射性衰变: dy/dt = -λy
    double lambda = 0.693;  // 半衰期相关
    ODEFunction f = [lambda](double t, double y) { return -lambda * y; };

    double t = 0.0;
    double y = 100.0;
    double h = 0.01;

    for (int i = 0; i < 100; i++) {
        y = rk4_step(f, t, y, h);
        t += h;
    }

    // 一个时间单位后应该减半
    ASSERT_NEAR(y, 50.0, 1.0);
}

TEST(ODESolvers, LogisticGrowth) {
    // Logistic方程: dy/dt = ry(1 - y/K)
    double r = 1.0;
    double K = 100.0;
    ODEFunction f = [r, K](double t, double y) { return r * y * (1.0 - y/K); };

    double t = 0.0;
    double y = 10.0;
    double h = 0.1;

    for (int i = 0; i < 100; i++) {
        y = rk4_step(f, t, y, h);
        t += h;
    }

    // 应该趋向于承载量K
    ASSERT_TRUE(y > 50.0 && y < K);
}

TEST(ODESolvers, StepSizeEffect) {
    // 测试步长对精度的影响
    ODEFunction f = [](double t, double y) { return y; };

    // 大步长
    double y1 = 1.0, t1 = 0.0, h1 = 0.5;
    for (int i = 0; i < 2; i++) {
        y1 = rk4_step(f, t1, y1, h1);
        t1 += h1;
    }

    // 小步长
    double y2 = 1.0, t2 = 0.0, h2 = 0.1;
    for (int i = 0; i < 10; i++) {
        y2 = rk4_step(f, t2, y2, h2);
        t2 += h2;
    }

    double exact = std::exp(1.0);

    // 小步长应该更精确
    double error1 = std::abs(y1 - exact);
    double error2 = std::abs(y2 - exact);
    ASSERT_LT(error2, error1);
}

int main() {
    return RUN_ALL_TESTS();
}
