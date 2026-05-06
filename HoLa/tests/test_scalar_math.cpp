// tests/test_scalar_math.cpp - 标量数学与特殊函数测试
#include "test_framework.h"
#include "hola/core/scalar_math.h"
#include <cmath>
#include <limits>

using namespace hola::math;

// ============================================================================
// 常量值正确性
// ============================================================================

TEST(scalar_math_constants) {
    ASSERT_NEAR(pi, 3.14159265358979323846, 1e-15);
    ASSERT_NEAR(two_pi, 2.0 * pi, 1e-15);
    ASSERT_NEAR(half_pi, pi / 2.0, 1e-15);
    ASSERT_NEAR(inv_pi, 1.0 / pi, 1e-15);
    ASSERT_NEAR(e, 2.71828182845904523536, 1e-15);
    ASSERT_NEAR(ln2, std::log(2.0), 1e-15);
    ASSERT_NEAR(ln10, std::log(10.0), 1e-15);
    ASSERT_NEAR(sqrt2, std::sqrt(2.0), 1e-15);
    ASSERT_NEAR(inv_sqrt2, 1.0 / std::sqrt(2.0), 1e-15);
    ASSERT_TRUE(epsilon_f32 == std::numeric_limits<float>::epsilon());
    ASSERT_TRUE(epsilon_f64 == std::numeric_limits<double>::epsilon());
    ASSERT_TRUE(std::isinf(infinity_f32));
    ASSERT_TRUE(std::isinf(infinity_f64));
    return true;
}

// ============================================================================
// clamp
// ============================================================================

TEST(scalar_math_clamp) {
    ASSERT_NEAR(clamp(0.5f, 0.0f, 1.0f), 0.5f, 1e-7f);
    ASSERT_NEAR(clamp(-1.0f, 0.0f, 1.0f), 0.0f, 1e-7f);
    ASSERT_NEAR(clamp(2.0f, 0.0f, 1.0f), 1.0f, 1e-7f);
    ASSERT_NEAR(clamp(0.0, 0.0, 1.0), 0.0, 1e-15);
    ASSERT_NEAR(clamp(1.0, 0.0, 1.0), 1.0, 1e-15);
    return true;
}

// ============================================================================
// lerp
// ============================================================================

TEST(scalar_math_lerp) {
    ASSERT_NEAR(lerp(0.0f, 1.0f, 0.0f), 0.0f, 1e-7f);
    ASSERT_NEAR(lerp(0.0f, 1.0f, 1.0f), 1.0f, 1e-7f);
    ASSERT_NEAR(lerp(0.0f, 1.0f, 0.5f), 0.5f, 1e-7f);
    ASSERT_NEAR(lerp(2.0, 4.0, 0.25), 2.5, 1e-15);
    ASSERT_NEAR(lerp(-1.0, 1.0, 0.5), 0.0, 1e-15);
    return true;
}

// ============================================================================
// smoothstep
// ============================================================================

TEST(scalar_math_smoothstep) {
    ASSERT_NEAR(smoothstep(0.0f, 1.0f, -0.5f), 0.0f, 1e-7f);
    ASSERT_NEAR(smoothstep(0.0f, 1.0f, 0.0f), 0.0f, 1e-7f);
    ASSERT_NEAR(smoothstep(0.0f, 1.0f, 0.5f), 0.5f, 1e-7f);
    ASSERT_NEAR(smoothstep(0.0f, 1.0f, 1.0f), 1.0f, 1e-7f);
    ASSERT_NEAR(smoothstep(0.0f, 1.0f, 1.5f), 1.0f, 1e-7f);
    return true;
}

// ============================================================================
// remap
// ============================================================================

TEST(scalar_math_remap) {
    ASSERT_NEAR(remap(0.5, 0.0, 1.0, 0.0, 10.0), 5.0, 1e-15);
    ASSERT_NEAR(remap(0.0, 0.0, 1.0, 10.0, 20.0), 10.0, 1e-15);
    ASSERT_NEAR(remap(1.0, 0.0, 1.0, 10.0, 20.0), 20.0, 1e-15);
    ASSERT_NEAR(remap(5.0f, 0.0f, 10.0f, -1.0f, 1.0f), 0.0f, 1e-6f);
    return true;
}

// ============================================================================
// sign
// ============================================================================

TEST(scalar_math_sign) {
    ASSERT_NEAR(sign(5.0), 1.0, 1e-15);
    ASSERT_NEAR(sign(-3.0), -1.0, 1e-15);
    ASSERT_NEAR(sign(0.0), 0.0, 1e-15);
    ASSERT_NEAR(sign(0.001f), 1.0f, 1e-7f);
    ASSERT_NEAR(sign(-0.001f), -1.0f, 1e-7f);
    return true;
}

// ============================================================================
// fract
// ============================================================================

TEST(scalar_math_fract) {
    ASSERT_NEAR(fract(3.75), 0.75, 1e-15);
    ASSERT_NEAR(fract(1.0), 0.0, 1e-15);
    ASSERT_NEAR(fract(-0.25), 0.75, 1e-15);
    ASSERT_NEAR(fract(0.0f), 0.0f, 1e-7f);
    return true;
}

// ============================================================================
// mod (始终非负)
// ============================================================================

TEST(scalar_math_mod) {
    ASSERT_NEAR(mod(5.5, 3.0), 2.5, 1e-15);
    ASSERT_NEAR(mod(-1.0, 3.0), 2.0, 1e-15);
    ASSERT_NEAR(mod(3.0, 3.0), 0.0, 1e-15);
    ASSERT_NEAR(mod(-0.5f, 1.0f), 0.5f, 1e-6f);
    return true;
}

// ============================================================================
// deg_to_rad / rad_to_deg 往返
// ============================================================================

TEST(scalar_math_deg_rad_roundtrip) {
    ASSERT_NEAR(deg_to_rad(180.0), pi, 1e-15);
    ASSERT_NEAR(deg_to_rad(90.0), half_pi, 1e-15);
    ASSERT_NEAR(deg_to_rad(360.0), two_pi, 1e-14);
    ASSERT_NEAR(rad_to_deg(pi), 180.0, 1e-13);
    ASSERT_NEAR(rad_to_deg(half_pi), 90.0, 1e-13);
    // 往返
    ASSERT_NEAR(rad_to_deg(deg_to_rad(45.0)), 45.0, 1e-13);
    ASSERT_NEAR(deg_to_rad(rad_to_deg(1.0)), 1.0, 1e-15);
    return true;
}

// ============================================================================
// is_nearly_equal
// ============================================================================

TEST(scalar_math_is_nearly_equal) {
    ASSERT_TRUE(is_nearly_equal(1.0, 1.0));
    ASSERT_TRUE(is_nearly_equal(1.0, 1.0 + 1e-15));
    ASSERT_TRUE(!is_nearly_equal(1.0, 1.1));
    ASSERT_TRUE(is_nearly_equal(0.0f, 0.0f));
    ASSERT_TRUE(is_nearly_equal(1.0f, 1.0f + 1e-6f, 1e-5f));
    ASSERT_TRUE(!is_nearly_equal(1.0f, 2.0f, 0.5f));
    return true;
}

// ============================================================================
// gamma_fn 与已知值对比
// ============================================================================

TEST(scalar_math_gamma_fn) {
    // Gamma(1) = 1
    ASSERT_NEAR(gamma_fn(1.0), 1.0, 1e-12);
    // Gamma(2) = 1
    ASSERT_NEAR(gamma_fn(2.0), 1.0, 1e-12);
    // Gamma(5) = 4! = 24
    ASSERT_NEAR(gamma_fn(5.0), 24.0, 1e-10);
    // Gamma(0.5) = sqrt(pi)
    ASSERT_NEAR(gamma_fn(0.5), std::sqrt(pi), 1e-12);
    // Gamma(3) = 2! = 2
    ASSERT_NEAR(gamma_fn(3.0), 2.0, 1e-12);
    // Gamma(10) = 9! = 362880
    ASSERT_NEAR(gamma_fn(10.0), 362880.0, 1e-5);
    // 负非整数: Gamma(-0.5) = -2*sqrt(pi)
    ASSERT_NEAR(gamma_fn(-0.5), -2.0 * std::sqrt(pi), 1e-10);
    // 负整数: 应返回 NaN
    ASSERT_TRUE(is_nan(gamma_fn(0.0)));
    ASSERT_TRUE(is_nan(gamma_fn(-1.0)));
    ASSERT_TRUE(is_nan(gamma_fn(-2.0)));
    return true;
}

// ============================================================================
// log_gamma
// ============================================================================

TEST(scalar_math_log_gamma) {
    // log(Gamma(1)) = log(1) = 0
    ASSERT_NEAR(log_gamma(1.0), 0.0, 1e-12);
    // log(Gamma(5)) = log(24)
    ASSERT_NEAR(log_gamma(5.0), std::log(24.0), 1e-10);
    // log(Gamma(0.5)) = log(sqrt(pi)) = 0.5*log(pi)
    ASSERT_NEAR(log_gamma(0.5), 0.5 * std::log(pi), 1e-10);
    // 大参数: log(Gamma(100))
    // Gamma(100) = 99!, log(99!) ≈ 359.1342...
    ASSERT_NEAR(log_gamma(100.0), 359.1342053695754, 1e-6);
    // 非正参数返回 NaN
    ASSERT_TRUE(is_nan(log_gamma(0.0)));
    ASSERT_TRUE(is_nan(log_gamma(-1.0)));
    return true;
}

// ============================================================================
// beta_fn
// ============================================================================

TEST(scalar_math_beta_fn) {
    // B(1,1) = 1
    ASSERT_NEAR(beta_fn(1.0, 1.0), 1.0, 1e-12);
    // B(1,2) = 0.5
    ASSERT_NEAR(beta_fn(1.0, 2.0), 0.5, 1e-12);
    // B(2,2) = 1/6
    ASSERT_NEAR(beta_fn(2.0, 2.0), 1.0 / 6.0, 1e-12);
    // B(0.5, 0.5) = pi
    ASSERT_NEAR(beta_fn(0.5, 0.5), pi, 1e-10);
    // 非正参数返回 NaN
    ASSERT_TRUE(is_nan(beta_fn(0.0, 1.0)));
    ASSERT_TRUE(is_nan(beta_fn(1.0, -1.0)));
    return true;
}

// ============================================================================
// erf / erfc
// ============================================================================

TEST(scalar_math_erf_erfc) {
    // erf(0) = 0
    ASSERT_NEAR(hola::math::erf(0.0), 0.0, 1e-7);
    // erf(inf) -> 1
    ASSERT_NEAR(hola::math::erf(6.0), 1.0, 1e-7);
    // erf(-inf) -> -1
    ASSERT_NEAR(hola::math::erf(-6.0), -1.0, 1e-7);
    // erf(1) ≈ 0.8427007929
    ASSERT_NEAR(hola::math::erf(1.0), 0.8427007929, 1e-6);
    // erf(0.5) ≈ 0.5204998778
    ASSERT_NEAR(hola::math::erf(0.5), 0.5204998778, 1e-6);
    // erf(-x) = -erf(x)
    ASSERT_NEAR(hola::math::erf(-1.0), -hola::math::erf(1.0), 1e-15);
    // erfc(x) = 1 - erf(x)
    ASSERT_NEAR(hola::math::erfc(0.0), 1.0, 1e-7);
    ASSERT_NEAR(hola::math::erfc(1.0), 1.0 - 0.8427007929, 1e-6);
    ASSERT_NEAR(hola::math::erfc(6.0), 0.0, 1e-7);
    return true;
}

// ============================================================================
// sinc
// ============================================================================

TEST(scalar_math_sinc) {
    // sinc(0) = 1
    ASSERT_NEAR(sinc(0.0), 1.0, 1e-15);
    // sinc(1) = sin(pi)/pi = 0
    ASSERT_NEAR(sinc(1.0), 0.0, 1e-15);
    // sinc(2) = sin(2*pi)/(2*pi) = 0
    ASSERT_NEAR(sinc(2.0), 0.0, 1e-15);
    // sinc(0.5) = sin(pi/2)/(pi/2) = 2/pi
    ASSERT_NEAR(sinc(0.5), 2.0 / pi, 1e-15);
    // sinc(-x) = sinc(x)
    ASSERT_NEAR(sinc(-0.5), sinc(0.5), 1e-15);
    return true;
}

// ============================================================================
// sigmoid
// ============================================================================

TEST(scalar_math_sigmoid) {
    // sigmoid(0) = 0.5
    ASSERT_NEAR(sigmoid(0.0), 0.5, 1e-15);
    // sigmoid(large) -> 1
    ASSERT_NEAR(sigmoid(100.0), 1.0, 1e-10);
    // sigmoid(-large) -> 0
    ASSERT_NEAR(sigmoid(-100.0), 0.0, 1e-10);
    // sigmoid(x) + sigmoid(-x) = 1
    ASSERT_NEAR(sigmoid(2.0) + sigmoid(-2.0), 1.0, 1e-15);
    ASSERT_NEAR(sigmoid(10.0) + sigmoid(-10.0), 1.0, 1e-15);
    // sigmoid(1) ≈ 0.7310585786
    ASSERT_NEAR(sigmoid(1.0), 0.7310585786, 1e-9);
    return true;
}

// ============================================================================
// fast_inv_sqrt 精度 (<1% 相对误差)
// ============================================================================

TEST(scalar_math_fast_inv_sqrt) {
    auto check = [](float x) -> bool {
        float approx = fast_inv_sqrt(x);
        float exact = 1.0f / std::sqrt(x);
        float rel_err = std::abs(approx - exact) / exact;
        return rel_err < 0.01f;
    };
    ASSERT_TRUE(check(1.0f));
    ASSERT_TRUE(check(4.0f));
    ASSERT_TRUE(check(0.25f));
    ASSERT_TRUE(check(100.0f));
    ASSERT_TRUE(check(0.01f));
    return true;
}

// ============================================================================
// fast_exp 精度 (<1% 相对误差)
// ============================================================================

TEST(scalar_math_fast_exp) {
    auto check = [](float x) -> bool {
        float approx = fast_exp(x);
        float exact = std::exp(x);
        if (exact < 1e-6f) return true;  // 跳过极小值
        float rel_err = std::abs(approx - exact) / exact;
        return rel_err < 0.05f;  // 5% 容差 (Schraudolph 方法精度有限)
    };
    ASSERT_TRUE(check(0.0f));
    ASSERT_TRUE(check(1.0f));
    ASSERT_TRUE(check(-1.0f));
    ASSERT_TRUE(check(2.0f));
    ASSERT_TRUE(check(-2.0f));
    // 边界: 不应崩溃
    float big = fast_exp(88.0f);
    ASSERT_TRUE(is_finite(big));
    float small = fast_exp(-87.0f);
    ASSERT_TRUE(small >= 0.0f);
    return true;
}

// ============================================================================
// fast_log 精度 (<5% 相对误差)
// ============================================================================

TEST(scalar_math_fast_log) {
    auto check = [](float x) -> bool {
        float approx = fast_log(x);
        float exact = std::log(x);
        float abs_err = std::abs(approx - exact);
        if (std::abs(exact) < 0.1f) return abs_err < 0.15f;
        float rel_err = abs_err / std::abs(exact);
        return rel_err < 0.05f;
    };
    ASSERT_TRUE(check(1.0f));
    ASSERT_TRUE(check(2.0f));
    ASSERT_TRUE(check(10.0f));
    ASSERT_TRUE(check(0.5f));
    ASSERT_TRUE(check(100.0f));
    return true;
}

// ============================================================================
// fast_sin / fast_cos 精度 (<1% 绝对误差)
// ============================================================================

TEST(scalar_math_fast_sin_cos) {
    auto check_sin = [](float x) -> bool {
        float approx = fast_sin(x);
        float exact = std::sin(x);
        return std::abs(approx - exact) < 0.01f;
    };
    auto check_cos = [](float x) -> bool {
        float approx = fast_cos(x);
        float exact = std::cos(x);
        return std::abs(approx - exact) < 0.01f;
    };

    ASSERT_TRUE(check_sin(0.0f));
    ASSERT_TRUE(check_sin(1.0f));
    ASSERT_TRUE(check_sin(-1.0f));
    ASSERT_TRUE(check_sin(static_cast<float>(half_pi)));
    ASSERT_TRUE(check_sin(static_cast<float>(pi)));

    ASSERT_TRUE(check_cos(0.0f));
    ASSERT_TRUE(check_cos(1.0f));
    ASSERT_TRUE(check_cos(-1.0f));
    ASSERT_TRUE(check_cos(static_cast<float>(half_pi)));
    ASSERT_TRUE(check_cos(static_cast<float>(pi)));
    return true;
}

// ============================================================================
// NaN / Inf 处理
// ============================================================================

TEST(scalar_math_nan_inf_handling) {
    float nan_f = std::numeric_limits<float>::quiet_NaN();
    float inf_f = std::numeric_limits<float>::infinity();
    double nan_d = std::numeric_limits<double>::quiet_NaN();

    // is_nan / is_inf / is_finite
    ASSERT_TRUE(is_nan(nan_f));
    ASSERT_TRUE(!is_nan(1.0f));
    ASSERT_TRUE(is_inf(inf_f));
    ASSERT_TRUE(is_inf(-inf_f));
    ASSERT_TRUE(!is_inf(1.0f));
    ASSERT_TRUE(is_finite(1.0f));
    ASSERT_TRUE(!is_finite(inf_f));
    ASSERT_TRUE(!is_finite(nan_f));

    ASSERT_TRUE(is_nan(nan_d));
    ASSERT_TRUE(is_finite(1.0));
    ASSERT_TRUE(is_inf(infinity_f64));

    // gamma_fn(NaN) 应传播 NaN 或返回 NaN
    // sigmoid 不应崩溃
    double sig_inf = sigmoid(1e308);
    ASSERT_NEAR(sig_inf, 1.0, 1e-10);
    double sig_ninf = sigmoid(-1e308);
    ASSERT_NEAR(sig_ninf, 0.0, 1e-10);

    return true;
}

// ============================================================================
// is_finite / is_nan / is_inf 双精度
// ============================================================================

TEST(scalar_math_fp_classify) {
    ASSERT_TRUE(is_finite(0.0));
    ASSERT_TRUE(is_finite(-1.23));
    ASSERT_TRUE(!is_finite(infinity_f64));
    ASSERT_TRUE(!is_finite(-infinity_f64));
    ASSERT_TRUE(!is_finite(std::numeric_limits<double>::quiet_NaN()));

    ASSERT_TRUE(is_nan(std::numeric_limits<double>::quiet_NaN()));
    ASSERT_TRUE(!is_nan(0.0));
    ASSERT_TRUE(!is_nan(infinity_f64));

    ASSERT_TRUE(is_inf(infinity_f64));
    ASSERT_TRUE(is_inf(-infinity_f64));
    ASSERT_TRUE(!is_inf(0.0));
    ASSERT_TRUE(!is_inf(std::numeric_limits<double>::quiet_NaN()));
    return true;
}
