// tests/test_numeric_diff.cpp - 数值微分与灵敏度基元测试
#include "test_framework.h"
#include "hola/core/numeric_diff.h"
#include <cmath>
#include <vector>

using namespace hola::math;

// ============================================================================
// derivative: 基本正确性
// ============================================================================

TEST(numeric_diff_derivative_basic) {
    // sin'(0) = cos(0) = 1
    auto sin_fn = [](double x) { return std::sin(x); };
    ASSERT_NEAR(derivative(sin_fn, 0.0), 1.0, 1e-6);

    // cos'(0) = -sin(0) = 0
    auto cos_fn = [](double x) { return std::cos(x); };
    ASSERT_NEAR(derivative(cos_fn, 0.0), 0.0, 1e-6);

    // (x²)'(3) = 2·3 = 6
    auto sq_fn = [](double x) { return x * x; };
    ASSERT_NEAR(derivative(sq_fn, 3.0), 6.0, 1e-6);

    // exp'(0) = 1
    auto exp_fn = [](double x) { return std::exp(x); };
    ASSERT_NEAR(derivative(exp_fn, 0.0), 1.0, 1e-6);

    // (x³)'(2) = 12
    auto cube_fn = [](double x) { return x * x * x; };
    ASSERT_NEAR(derivative(cube_fn, 2.0), 12.0, 1e-5);

    return true;
}

// ============================================================================
// derivative: 三种方法精度对比 (Richardson > Central > Forward)
// ============================================================================

TEST(numeric_diff_method_accuracy) {
    // 用 sin'(1) = cos(1) 作为基准
    auto sin_fn = [](double x) { return std::sin(x); };
    double exact = std::cos(1.0);
    double h = 1e-4;  // 较大步长以凸显精度差异

    double err_fwd = std::abs(derivative(sin_fn, 1.0, h, DiffMethod::Forward) - exact);
    double err_cen = std::abs(derivative(sin_fn, 1.0, h, DiffMethod::Central) - exact);
    double err_ric = std::abs(derivative(sin_fn, 1.0, h, DiffMethod::Richardson) - exact);

    // Richardson 应比 Central 更精确，Central 应比 Forward 更精确
    ASSERT_TRUE(err_ric < err_cen);
    ASSERT_TRUE(err_cen < err_fwd);

    // Richardson 在 h=1e-4 时应达到 ~1e-12 级精度
    ASSERT_TRUE(err_ric < 1e-10);
    // Central 应达到 ~1e-8 级
    ASSERT_TRUE(err_cen < 1e-7);
    // Forward 应达到 ~1e-4 级
    ASSERT_TRUE(err_fwd < 1e-3);

    return true;
}

// ============================================================================
// second_derivative
// ============================================================================

TEST(numeric_diff_second_derivative) {
    // sin''(0) = -sin(0) = 0
    auto sin_fn = [](double x) { return std::sin(x); };
    ASSERT_NEAR(second_derivative(sin_fn, 0.0), 0.0, 1e-5);

    // (x²)'' = 2 (任意点)
    auto sq_fn = [](double x) { return x * x; };
    ASSERT_NEAR(second_derivative(sq_fn, 0.0), 2.0, 1e-5);
    ASSERT_NEAR(second_derivative(sq_fn, 5.0), 2.0, 1e-5);
    ASSERT_NEAR(second_derivative(sq_fn, -3.0), 2.0, 1e-5);

    // sin''(pi/2) = -sin(pi/2) = -1
    double half_pi_val = 3.14159265358979323846 / 2.0;
    ASSERT_NEAR(second_derivative(sin_fn, half_pi_val), -1.0, 1e-5);

    // exp''(0) = exp(0) = 1
    auto exp_fn = [](double x) { return std::exp(x); };
    ASSERT_NEAR(second_derivative(exp_fn, 0.0), 1.0, 1e-5);

    // (x³)'' = 6x, at x=2 → 12
    auto cube_fn = [](double x) { return x * x * x; };
    ASSERT_NEAR(second_derivative(cube_fn, 2.0), 12.0, 1e-4);

    return true;
}

// ============================================================================
// gradient: f(x,y) = x² + y², ∇f = (2x, 2y)
// ============================================================================

TEST(numeric_diff_gradient) {
    auto f = [](std::span<const double> v) {
        return v[0] * v[0] + v[1] * v[1];
    };

    // 在 (3, 4) 处: ∇f = (6, 8)
    std::vector<double> x = {3.0, 4.0};
    auto g = gradient(f, x);
    ASSERT_EQ(g.size(), 2u);
    ASSERT_NEAR(g[0], 6.0, 1e-6);
    ASSERT_NEAR(g[1], 8.0, 1e-6);

    // 在原点: ∇f = (0, 0)
    std::vector<double> origin = {0.0, 0.0};
    auto g0 = gradient(f, origin);
    ASSERT_NEAR(g0[0], 0.0, 1e-6);
    ASSERT_NEAR(g0[1], 0.0, 1e-6);

    // 三维: f(x,y,z) = x² + 2y² + 3z², ∇f = (2x, 4y, 6z)
    auto f3 = [](std::span<const double> v) {
        return v[0]*v[0] + 2.0*v[1]*v[1] + 3.0*v[2]*v[2];
    };
    std::vector<double> x3 = {1.0, 2.0, 3.0};
    auto g3 = gradient(f3, x3);
    ASSERT_EQ(g3.size(), 3u);
    ASSERT_NEAR(g3[0], 2.0, 1e-6);
    ASSERT_NEAR(g3[1], 8.0, 1e-6);
    ASSERT_NEAR(g3[2], 18.0, 1e-5);

    return true;
}

// ============================================================================
// jacobian: 线性映射验证
// ============================================================================

TEST(numeric_diff_jacobian) {
    // f(x,y) = (2x + 3y, x - y) → J = [[2, 3], [1, -1]]
    auto f = [](std::span<const double> v) -> std::vector<double> {
        return { 2.0*v[0] + 3.0*v[1], v[0] - v[1] };
    };

    std::vector<double> x = {1.0, 2.0};
    auto J = jacobian(f, x);

    ASSERT_EQ(J.size(), 2u);
    ASSERT_EQ(J[0].size(), 2u);
    ASSERT_EQ(J[1].size(), 2u);

    ASSERT_NEAR(J[0][0], 2.0, 1e-6);
    ASSERT_NEAR(J[0][1], 3.0, 1e-6);
    ASSERT_NEAR(J[1][0], 1.0, 1e-6);
    ASSERT_NEAR(J[1][1], -1.0, 1e-6);

    // 非线性: f(x,y) = (x*y, x²), J = [[y, x], [2x, 0]]
    // 在 (3, 5): J = [[5, 3], [6, 0]]
    auto f2 = [](std::span<const double> v) -> std::vector<double> {
        return { v[0]*v[1], v[0]*v[0] };
    };
    std::vector<double> x2 = {3.0, 5.0};
    auto J2 = jacobian(f2, x2);
    ASSERT_NEAR(J2[0][0], 5.0, 1e-5);
    ASSERT_NEAR(J2[0][1], 3.0, 1e-5);
    ASSERT_NEAR(J2[1][0], 6.0, 1e-5);
    ASSERT_NEAR(J2[1][1], 0.0, 1e-5);

    return true;
}

// ============================================================================
// hessian: 二次函数验证
// ============================================================================

TEST(numeric_diff_hessian) {
    // f(x,y) = x² + 3xy + 2y²
    // H = [[2, 3], [3, 4]]
    auto f = [](std::span<const double> v) {
        return v[0]*v[0] + 3.0*v[0]*v[1] + 2.0*v[1]*v[1];
    };

    std::vector<double> x = {1.0, 1.0};
    auto H = hessian(f, x);

    ASSERT_EQ(H.size(), 2u);
    ASSERT_EQ(H[0].size(), 2u);

    ASSERT_NEAR(H[0][0], 2.0, 1e-4);
    ASSERT_NEAR(H[0][1], 3.0, 1e-4);
    ASSERT_NEAR(H[1][0], 3.0, 1e-4);  // 对称
    ASSERT_NEAR(H[1][1], 4.0, 1e-4);

    // Hessian 不依赖求值点 (二次函数)
    std::vector<double> x2 = {10.0, -5.0};
    auto H2 = hessian(f, x2);
    ASSERT_NEAR(H2[0][0], 2.0, 1e-3);
    ASSERT_NEAR(H2[0][1], 3.0, 1e-3);
    ASSERT_NEAR(H2[1][1], 4.0, 1e-3);

    // 纯二次: f(x,y,z) = x² + y² + z², H = 2·I
    auto f3 = [](std::span<const double> v) {
        return v[0]*v[0] + v[1]*v[1] + v[2]*v[2];
    };
    std::vector<double> x3 = {1.0, 2.0, 3.0};
    auto H3 = hessian(f3, x3);
    ASSERT_EQ(H3.size(), 3u);
    for (std::size_t i = 0; i < 3; ++i) {
        for (std::size_t j = 0; j < 3; ++j) {
            double expected = (i == j) ? 2.0 : 0.0;
            ASSERT_NEAR(H3[i][j], expected, 1e-4);
        }
    }

    return true;
}

// ============================================================================
// directional_derivative
// ============================================================================

TEST(numeric_diff_directional_derivative) {
    // f(x,y) = x² + y², 方向 (1,0) → ∂f/∂x = 2x
    auto f = [](std::span<const double> v) {
        return v[0]*v[0] + v[1]*v[1];
    };

    std::vector<double> x = {3.0, 4.0};
    std::vector<double> dir_x = {1.0, 0.0};
    ASSERT_NEAR(directional_derivative(f, x, dir_x), 6.0, 1e-6);

    // 方向 (0,1) → ∂f/∂y = 2y = 8
    std::vector<double> dir_y = {0.0, 1.0};
    ASSERT_NEAR(directional_derivative(f, x, dir_y), 8.0, 1e-6);

    // 方向 (1,1)/√2 → (2x + 2y)/√2 = (6+8)/√2
    std::vector<double> dir_diag = {1.0, 1.0};
    double expected = (6.0 + 8.0) / std::sqrt(2.0);
    ASSERT_NEAR(directional_derivative(f, x, dir_diag), expected, 1e-5);

    // 非单位方向向量 (3,4) 应被归一化，结果同 (0.6, 0.8)
    std::vector<double> dir_34 = {3.0, 4.0};
    double expected_34 = 6.0 * 0.6 + 8.0 * 0.8;  // ∇f · d̂ = (6,8)·(0.6,0.8) = 10
    ASSERT_NEAR(directional_derivative(f, x, dir_34), expected_34, 1e-5);

    // 零方向向量 → 0
    std::vector<double> dir_zero = {0.0, 0.0};
    ASSERT_NEAR(directional_derivative(f, x, dir_zero), 0.0, 1e-15);

    return true;
}

// ============================================================================
// sensitivity
// ============================================================================

TEST(numeric_diff_sensitivity) {
    // f(x,y) = 3x + 5y, sensitivity(0) = |3|, sensitivity(1) = |5|
    auto f = [](std::span<const double> v) {
        return 3.0*v[0] + 5.0*v[1];
    };

    std::vector<double> x = {1.0, 2.0};
    ASSERT_NEAR(sensitivity(f, x, 0), 3.0, 1e-6);
    ASSERT_NEAR(sensitivity(f, x, 1), 5.0, 1e-6);

    // f(x,y) = -2x², sensitivity(0) at x=3 = |−12| = 12
    auto f2 = [](std::span<const double> v) {
        return -2.0 * v[0] * v[0];
    };
    std::vector<double> x2 = {3.0};
    ASSERT_NEAR(sensitivity(f2, x2, 0), 12.0, 1e-5);

    // 越界 param_idx → 0
    ASSERT_NEAR(sensitivity(f, x, 99), 0.0, 1e-15);

    return true;
}

// ============================================================================
// adaptive_step: 合理性检查
// ============================================================================

TEST(numeric_diff_adaptive_step) {
    auto sin_fn = [](double x) { return std::sin(x); };
    auto big_fn = [](double x) { return 1e10 * x * x; };
    auto const_fn = [](double x) { (void)x; return 42.0; };

    // 步长应在合理范围 [1e-12, 1e-2]
    double h1 = adaptive_step(sin_fn, 0.0);
    ASSERT_TRUE(h1 >= 1e-12);
    ASSERT_TRUE(h1 <= 1e-2);

    double h2 = adaptive_step(sin_fn, 1.0);
    ASSERT_TRUE(h2 >= 1e-12);
    ASSERT_TRUE(h2 <= 1e-2);

    // 大函数值应产生更大步长
    double h_big = adaptive_step(big_fn, 100.0);
    double h_sin = adaptive_step(sin_fn, 1.0);
    ASSERT_TRUE(h_big > h_sin);

    // 常函数步长也应合理
    double h_const = adaptive_step(const_fn, 0.0);
    ASSERT_TRUE(h_const >= 1e-12);
    ASSERT_TRUE(h_const <= 1e-2);

    // 用自适应步长求导应得到好结果
    double d = derivative(sin_fn, 1.0, adaptive_step(sin_fn, 1.0));
    ASSERT_NEAR(d, std::cos(1.0), 1e-8);

    // x=0 处不应退化
    double h0 = adaptive_step(sin_fn, 0.0);
    ASSERT_TRUE(h0 > 1e-12);

    return true;
}

// ============================================================================
// 边界: h=0 处理
// ============================================================================

TEST(numeric_diff_h_zero) {
    auto sq_fn = [](double x) { return x * x; };

    // h=0 应被安全处理 (内部 clamp 到 min_step)，不崩溃
    double d = derivative(sq_fn, 3.0, 0.0);
    // 结果可能不精确但不应是 NaN/Inf
    ASSERT_TRUE(std::isfinite(d));

    // 同理 second_derivative
    double d2 = second_derivative(sq_fn, 3.0, 0.0);
    ASSERT_TRUE(std::isfinite(d2));

    return true;
}

// ============================================================================
// 边界: 常函数导数 = 0
// ============================================================================

TEST(numeric_diff_constant_function) {
    auto const_fn = [](double x) { (void)x; return 7.0; };

    ASSERT_NEAR(derivative(const_fn, 0.0), 0.0, 1e-10);
    ASSERT_NEAR(derivative(const_fn, 100.0), 0.0, 1e-10);
    ASSERT_NEAR(second_derivative(const_fn, 0.0), 0.0, 1e-5);

    // 多元常函数梯度 = 零向量
    auto const_mv = [](std::span<const double>) { return 7.0; };
    std::vector<double> x = {1.0, 2.0, 3.0};
    auto g = gradient(const_mv, x);
    for (auto v : g) {
        ASSERT_NEAR(v, 0.0, 1e-10);
    }

    return true;
}

// ============================================================================
// Forward 方法单独验证
// ============================================================================

TEST(numeric_diff_forward_method) {
    auto sq_fn = [](double x) { return x * x; };

    // Forward: (f(x+h) - f(x)) / h, 精度 O(h)
    double d = derivative(sq_fn, 3.0, 1e-8, DiffMethod::Forward);
    ASSERT_NEAR(d, 6.0, 1e-4);

    auto exp_fn = [](double x) { return std::exp(x); };
    double d2 = derivative(exp_fn, 0.0, 1e-8, DiffMethod::Forward);
    ASSERT_NEAR(d2, 1.0, 1e-4);

    return true;
}

// ============================================================================
// Richardson 方法单独验证
// ============================================================================

TEST(numeric_diff_richardson_method) {
    auto sin_fn = [](double x) { return std::sin(x); };

    // Richardson 在较大步长下仍应高精度
    double d = derivative(sin_fn, 1.0, 1e-3, DiffMethod::Richardson);
    ASSERT_NEAR(d, std::cos(1.0), 1e-10);

    auto exp_fn = [](double x) { return std::exp(x); };
    double d2 = derivative(exp_fn, 1.0, 1e-3, DiffMethod::Richardson);
    ASSERT_NEAR(d2, std::exp(1.0), 1e-9);

    return true;
}
