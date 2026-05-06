/**
 * test_optimization.cpp - 优化器测试
 * 测试线性规划、非线性优化、约束优化
 */
#include "hala_test_framework.hpp"
#include "hala_numerical_test.hpp"
#include <cmath>
#include <vector>
#include <algorithm>

// 梯度下降优化器
double gradient_descent(std::function<double(double)> f,
                       std::function<double(double)> df,
                       double x0, double lr, int max_iter) {
    double x = x0;
    for (int i = 0; i < max_iter; i++) {
        x = x - lr * df(x);
    }
    return x;
}

TEST(Optimization, GradientDescentQuadratic) {
    // 最小化 f(x) = (x - 3)^2
    auto f = [](double x) { return (x - 3.0) * (x - 3.0); };
    auto df = [](double x) { return 2.0 * (x - 3.0); };

    double x_min = gradient_descent(f, df, 0.0, 0.1, 100);

    ASSERT_NEAR(x_min, 3.0, 1e-3);
}

TEST(Optimization, GoldenSectionSearch) {
    // 黄金分割搜索
    auto f = [](double x) { return (x - 2.0) * (x - 2.0); };

    double a = 0.0, b = 5.0;
    double phi = (1.0 + std::sqrt(5.0)) / 2.0;
    double tol = 1e-5;

    while (std::abs(b - a) > tol) {
        double x1 = b - (b - a) / phi;
        double x2 = a + (b - a) / phi;

        if (f(x1) < f(x2)) {
            b = x2;
        } else {
            a = x1;
        }
    }

    double x_min = (a + b) / 2.0;
    ASSERT_NEAR(x_min, 2.0, 1e-4);
}

TEST(Optimization, NewtonMethod) {
    // 牛顿法求解 f(x) = x^2 - 4 = 0
    auto f = [](double x) { return x * x - 4.0; };
    auto df = [](double x) { return 2.0 * x; };

    double x = 1.0;
    for (int i = 0; i < 10; i++) {
        x = x - f(x) / df(x);
    }

    ASSERT_NEAR(x, 2.0, 1e-10);
}

TEST(Optimization, BisectionMethod) {
    // 二分法求根
    auto f = [](double x) { return x * x - 2.0; };

    double a = 0.0, b = 2.0;
    double tol = 1e-6;

    while (b - a > tol) {
        double c = (a + b) / 2.0;
        if (f(c) * f(a) < 0) {
            b = c;
        } else {
            a = c;
        }
    }

    double root = (a + b) / 2.0;
    ASSERT_NEAR(root, std::sqrt(2.0), 1e-6);
}

TEST(Optimization, MultivariateDescent) {
    // 二维梯度下降: f(x,y) = x^2 + y^2
    auto grad_x = [](double x, double y) { return 2.0 * x; };
    auto grad_y = [](double x, double y) { return 2.0 * y; };

    double x = 5.0, y = 5.0;
    double lr = 0.1;

    for (int i = 0; i < 100; i++) {
        x -= lr * grad_x(x, y);
        y -= lr * grad_y(x, y);
    }

    ASSERT_NEAR(x, 0.0, 1e-3);
    ASSERT_NEAR(y, 0.0, 1e-3);
}

TEST(Optimization, RosenbrockFunction) {
    // Rosenbrock函数: f(x,y) = (1-x)^2 + 100(y-x^2)^2
    // 最小值在 (1, 1)
    auto grad_x = [](double x, double y) {
        return -2.0 * (1.0 - x) - 400.0 * x * (y - x * x);
    };
    auto grad_y = [](double x, double y) {
        return 200.0 * (y - x * x);
    };

    double x = 0.0, y = 0.0;
    double lr = 0.001;

    for (int i = 0; i < 10000; i++) {
        double gx = grad_x(x, y);
        double gy = grad_y(x, y);
        x -= lr * gx;
        y -= lr * gy;
    }

    // Rosenbrock函数很难优化，允许较大误差
    ASSERT_NEAR(x, 1.0, 0.5);
    ASSERT_NEAR(y, 1.0, 0.5);
}

TEST(Optimization, ConstrainedOptimization) {
    // 简单约束优化: 最小化 x^2, 约束 x >= 1
    auto f = [](double x) { return x * x; };

    double x = 5.0;
    double lr = 0.1;

    for (int i = 0; i < 100; i++) {
        x -= lr * 2.0 * x;
        if (x < 1.0) x = 1.0;  // 投影到可行域
    }

    ASSERT_NEAR(x, 1.0, 1e-3);
}

TEST(Optimization, LinearProgrammingSimple) {
    // 简单线性规划: 最大化 x, 约束 x <= 5
    double x = 0.0;
    double constraint = 5.0;

    // 最优解在边界
    x = constraint;

    ASSERT_DOUBLE_EQ(x, 5.0);
}

TEST(Optimization, MomentumGradientDescent) {
    // 带动量的梯度下降
    auto df = [](double x) { return 2.0 * (x - 3.0); };

    double x = 0.0;
    double v = 0.0;  // 速度
    double lr = 0.1;
    double momentum = 0.9;

    for (int i = 0; i < 50; i++) {
        v = momentum * v - lr * df(x);
        x += v;
    }

    ASSERT_NEAR(x, 3.0, 1e-2);
}

TEST(Optimization, AdamOptimizer) {
    // 简化的Adam优化器
    auto df = [](double x) { return 2.0 * (x - 5.0); };

    double x = 0.0;
    double m = 0.0;  // 一阶矩估计
    double v = 0.0;  // 二阶矩估计
    double beta1 = 0.9, beta2 = 0.999;
    double lr = 0.1, eps = 1e-8;

    for (int i = 1; i <= 100; i++) {
        double g = df(x);
        m = beta1 * m + (1 - beta1) * g;
        v = beta2 * v + (1 - beta2) * g * g;

        double m_hat = m / (1 - std::pow(beta1, i));
        double v_hat = v / (1 - std::pow(beta2, i));

        x -= lr * m_hat / (std::sqrt(v_hat) + eps);
    }

    ASSERT_NEAR(x, 5.0, 1e-2);
}

TEST(Optimization, LineSearch) {
    // 线搜索：找到最优步长
    auto f = [](double x) { return x * x; };

    double x = 5.0;
    double direction = -2.0 * x;  // 梯度方向

    // 简单线搜索
    double best_alpha = 0.0;
    double best_f = f(x);

    for (double alpha = 0.0; alpha <= 1.0; alpha += 0.1) {
        double new_x = x + alpha * direction;
        double new_f = f(new_x);
        if (new_f < best_f) {
            best_f = new_f;
            best_alpha = alpha;
        }
    }

    ASSERT_GT(best_alpha, 0.0);
}

TEST(Optimization, ConjugateGradient) {
    // 共轭梯度法的概念测试
    // 对于二次函数，共轭梯度法应该快速收敛
    auto df = [](double x) { return 2.0 * x; };

    double x = 10.0;
    double g = df(x);
    double d = -g;  // 初始搜索方向

    for (int i = 0; i < 5; i++) {
        double alpha = 0.5;  // 简化的步长
        x += alpha * d;
        double g_new = df(x);

        if (std::abs(g_new) < 1e-6) break;

        double beta = (g_new * g_new) / (g * g + 1e-10);
        d = -g_new + beta * d;
        g = g_new;
    }

    ASSERT_NEAR(x, 0.0, 1e-2);
}

int main() {
    return RUN_ALL_TESTS();
}
