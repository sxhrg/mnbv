#include "test_framework.h"

#include "hola/algo/integration.h"

#include <cmath>
#include <vector>

using namespace hola::algo;

TEST(algo_trapezoid_integrates_quadratic_polynomial) {
    auto result = integrate_trapezoid(
        [](f64 x) { return x * x; },
        0.0,
        1.0,
        1024);
    ASSERT_TRUE(result.ok());
    ASSERT_NEAR(result.value().value, 1.0 / 3.0, 1e-6);
    ASSERT_EQ(result.value().diagnostics.intervals, 1024);
    ASSERT_TRUE(result.value().diagnostics.evaluations == 1025);
    return true;
}

TEST(algo_simpson_integrates_polynomial_exactly_enough) {
    auto result = integrate_simpson(
        [](f64 x) { return x * x * x; },
        0.0,
        1.0,
        64);
    ASSERT_TRUE(result.ok());
    ASSERT_NEAR(result.value().value, 0.25, 1e-12);
    ASSERT_EQ(result.value().diagnostics.intervals, 64);
    return true;
}

TEST(algo_adaptive_simpson_integrates_sine_curve) {
    auto result = integrate_adaptive_simpson(
        [](f64 x) { return std::sin(x); },
        0.0,
        3.14159265358979323846,
        1e-10,
        1e-10,
        16);
    ASSERT_TRUE(result.ok());
    ASSERT_NEAR(result.value().value, 2.0, 1e-9);
    ASSERT_TRUE(result.value().diagnostics.converged);
    ASSERT_TRUE(result.value().diagnostics.evaluations >= 3);
    return true;
}

TEST(algo_gauss_legendre_matches_even_polynomial_integral) {
    auto result = integrate_gauss_legendre(
        [](f64 x) {
            const f64 x2 = x * x;
            return x2 * x2 * x2 * x2;
        },
        -1.0,
        1.0,
        5);
    ASSERT_TRUE(result.ok());
    ASSERT_NEAR(result.value().value, 2.0 / 9.0, 1e-12);
    ASSERT_TRUE(result.value().diagnostics.evaluations == 5);
    return true;
}

TEST(algo_cumulative_trapezoid_builds_prefix_integral) {
    const std::vector<f64> xs = {0.0, 1.0, 2.0};
    const std::vector<f64> ys = {0.0, 1.0, 2.0};
    auto result = cumulative_trapezoid(xs, ys);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value().size(), 3u);
    ASSERT_NEAR(result.value()[0], 0.0, 1e-12);
    ASSERT_NEAR(result.value()[1], 0.5, 1e-12);
    ASSERT_NEAR(result.value()[2], 2.0, 1e-12);
    return true;
}

TEST(algo_sample_trapezoid_integrates_uniform_samples) {
    const std::vector<f64> ys = {0.0, 1.0, 2.0};
    auto result = integrate_samples_trapezoid(ys, 0.5);
    ASSERT_TRUE(result.ok());
    ASSERT_NEAR(result.value(), 1.0, 1e-12);
    return true;
}

TEST(algo_rk4_solves_exponential_growth) {
    const std::vector<f64> initial_state = {1.0};
    auto result = integrate_rk4(
        [](f64 /*t*/, std::span<const f64> state, std::span<f64> derivative) {
            derivative[0] = state[0];
        },
        0.0,
        1.0,
        initial_state,
        128);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value().state.size(), 1u);
    ASSERT_NEAR(result.value().state[0], std::exp(1.0), 1e-8);
    ASSERT_NEAR(result.value().final_time, 1.0, 1e-12);
    ASSERT_TRUE(result.value().steps == 128);
    return true;
}

TEST(algo_integration_rejects_invalid_arguments) {
    auto simpson = integrate_simpson(
        [](f64 x) { return x; },
        0.0,
        1.0,
        5);
    ASSERT_TRUE(!simpson.ok());

    auto gauss = integrate_gauss_legendre(
        [](f64 x) { return x; },
        0.0,
        1.0,
        7);
    ASSERT_TRUE(!gauss.ok());

    const std::vector<f64> xs = {0.0, 0.5};
    const std::vector<f64> ys = {1.0};
    auto cumulative = cumulative_trapezoid(xs, ys);
    ASSERT_TRUE(!cumulative.ok());

    auto rk4 = integrate_rk4(
        [](f64, std::span<const f64>, std::span<f64>) {},
        0.0,
        1.0,
        std::span<const f64>{},
        8);
    ASSERT_TRUE(!rk4.ok());
    return true;
}
