#include "hola/algo/integration.h"

#include <array>
#include <cmath>
#include <string>

namespace hola::algo {
namespace {

constexpr const char* kDomain = "integration";

Result<f64> evaluate_integrand(const ScalarFunction& integrand, f64 x, IntegrationDiagnostics& diagnostics) {
    const f64 value = integrand(x);
    diagnostics.evaluations += 1;
    if (!std::isfinite(value)) {
        return Status::failed_precondition(
            "integrand returned a non-finite value at x=" + std::to_string(x),
            kDomain);
    }
    return value;
}

Status validate_scalar_inputs(const ScalarFunction& integrand, f64 a, f64 b) {
    if (!integrand) {
        return Status::invalid_argument("integrand must be callable", kDomain);
    }
    if (!std::isfinite(a) || !std::isfinite(b)) {
        return Status::invalid_argument("integration bounds must be finite", kDomain);
    }
    return {};
}

f64 simpson_estimate(f64 fa, f64 fm, f64 fb, f64 interval_length) {
    return (interval_length / 6.0) * (fa + 4.0 * fm + fb);
}

Status adaptive_simpson_recursive(
    const ScalarFunction& integrand,
    f64 a,
    f64 b,
    f64 fa,
    f64 fm,
    f64 fb,
    f64 whole,
    f64 abs_tolerance,
    f64 rel_tolerance,
    i32 depth,
    IntegrationDiagnostics& diagnostics,
    f64& out_value) {
    const f64 mid = 0.5 * (a + b);
    const f64 left_mid = 0.5 * (a + mid);
    const f64 right_mid = 0.5 * (mid + b);

    auto f_left_mid = evaluate_integrand(integrand, left_mid, diagnostics);
    if (!f_left_mid.ok()) {
        return f_left_mid.error();
    }

    auto f_right_mid = evaluate_integrand(integrand, right_mid, diagnostics);
    if (!f_right_mid.ok()) {
        return f_right_mid.error();
    }

    const f64 left = simpson_estimate(fa, f_left_mid.value(), fm, mid - a);
    const f64 right = simpson_estimate(fm, f_right_mid.value(), fb, b - mid);
    const f64 refined = left + right;
    const f64 estimated_error = std::abs(refined - whole) / 15.0;
    const f64 tolerance = std::max(abs_tolerance, rel_tolerance * std::abs(refined));

    if (depth <= 0) {
        diagnostics.converged = false;
        diagnostics.estimated_error += estimated_error;
        out_value = refined + ((refined - whole) / 15.0);
        return {};
    }

    if (estimated_error <= tolerance) {
        diagnostics.estimated_error += estimated_error;
        out_value = refined + ((refined - whole) / 15.0);
        return {};
    }

    diagnostics.refinements += 1;

    f64 left_value = 0.0;
    auto left_status = adaptive_simpson_recursive(
        integrand,
        a,
        mid,
        fa,
        f_left_mid.value(),
        fm,
        left,
        abs_tolerance * 0.5,
        rel_tolerance,
        depth - 1,
        diagnostics,
        left_value);
    if (!left_status.ok()) {
        return left_status;
    }

    f64 right_value = 0.0;
    auto right_status = adaptive_simpson_recursive(
        integrand,
        mid,
        b,
        fm,
        f_right_mid.value(),
        fb,
        right,
        abs_tolerance * 0.5,
        rel_tolerance,
        depth - 1,
        diagnostics,
        right_value);
    if (!right_status.ok()) {
        return right_status;
    }

    out_value = left_value + right_value;
    return {};
}

template <std::size_t N>
Result<IntegrationResult> integrate_gauss_legendre_rule(
    const ScalarFunction& integrand,
    f64 a,
    f64 b,
    const std::array<f64, N>& nodes,
    const std::array<f64, N>& weights) {
    auto status = validate_scalar_inputs(integrand, a, b);
    if (!status.ok()) {
        return status;
    }

    IntegrationDiagnostics diagnostics;
    diagnostics.intervals = static_cast<i32>(N);

    const f64 center = 0.5 * (a + b);
    const f64 half_length = 0.5 * (b - a);
    f64 weighted_sum = 0.0;

    for (std::size_t i = 0; i < N; ++i) {
        auto value = evaluate_integrand(integrand, center + (half_length * nodes[i]), diagnostics);
        if (!value.ok()) {
            return value.error();
        }
        weighted_sum += weights[i] * value.value();
    }

    IntegrationResult result;
    result.value = half_length * weighted_sum;
    result.diagnostics = diagnostics;
    return result;
}

} // namespace

Result<IntegrationResult> integrate_trapezoid(
    const ScalarFunction& integrand,
    f64 a,
    f64 b,
    i32 intervals) {
    auto status = validate_scalar_inputs(integrand, a, b);
    if (!status.ok()) {
        return status;
    }
    if (intervals <= 0) {
        return Status::invalid_argument("trapezoid integration requires a positive interval count", kDomain);
    }

    IntegrationDiagnostics diagnostics;
    diagnostics.intervals = intervals;

    const f64 h = (b - a) / static_cast<f64>(intervals);

    auto fa = evaluate_integrand(integrand, a, diagnostics);
    if (!fa.ok()) {
        return fa.error();
    }

    auto fb = evaluate_integrand(integrand, b, diagnostics);
    if (!fb.ok()) {
        return fb.error();
    }

    f64 sum = 0.5 * (fa.value() + fb.value());
    for (i32 i = 1; i < intervals; ++i) {
        auto value = evaluate_integrand(integrand, a + (h * static_cast<f64>(i)), diagnostics);
        if (!value.ok()) {
            return value.error();
        }
        sum += value.value();
    }

    IntegrationResult result;
    result.value = h * sum;
    result.diagnostics = diagnostics;
    return result;
}

Result<IntegrationResult> integrate_simpson(
    const ScalarFunction& integrand,
    f64 a,
    f64 b,
    i32 intervals) {
    auto status = validate_scalar_inputs(integrand, a, b);
    if (!status.ok()) {
        return status;
    }
    if (intervals <= 0 || (intervals % 2) != 0) {
        return Status::invalid_argument(
            "Simpson integration requires a positive even interval count",
            kDomain);
    }

    IntegrationDiagnostics diagnostics;
    diagnostics.intervals = intervals;

    const f64 h = (b - a) / static_cast<f64>(intervals);

    auto fa = evaluate_integrand(integrand, a, diagnostics);
    if (!fa.ok()) {
        return fa.error();
    }

    auto fb = evaluate_integrand(integrand, b, diagnostics);
    if (!fb.ok()) {
        return fb.error();
    }

    f64 sum = fa.value() + fb.value();
    for (i32 i = 1; i < intervals; ++i) {
        auto value = evaluate_integrand(integrand, a + (h * static_cast<f64>(i)), diagnostics);
        if (!value.ok()) {
            return value.error();
        }
        sum += (i % 2 == 0) ? (2.0 * value.value()) : (4.0 * value.value());
    }

    IntegrationResult result;
    result.value = (h / 3.0) * sum;
    result.diagnostics = diagnostics;
    return result;
}

Result<IntegrationResult> integrate_adaptive_simpson(
    const ScalarFunction& integrand,
    f64 a,
    f64 b,
    f64 abs_tolerance,
    f64 rel_tolerance,
    i32 max_depth) {
    auto status = validate_scalar_inputs(integrand, a, b);
    if (!status.ok()) {
        return status;
    }
    if (!std::isfinite(abs_tolerance) || !std::isfinite(rel_tolerance) ||
        abs_tolerance <= 0.0 || rel_tolerance < 0.0) {
        return Status::invalid_argument("adaptive Simpson tolerances must be finite and positive", kDomain);
    }
    if (max_depth < 0) {
        return Status::invalid_argument("adaptive Simpson max depth must be non-negative", kDomain);
    }

    IntegrationDiagnostics diagnostics;

    const f64 mid = 0.5 * (a + b);
    auto fa = evaluate_integrand(integrand, a, diagnostics);
    if (!fa.ok()) {
        return fa.error();
    }

    auto fm = evaluate_integrand(integrand, mid, diagnostics);
    if (!fm.ok()) {
        return fm.error();
    }

    auto fb = evaluate_integrand(integrand, b, diagnostics);
    if (!fb.ok()) {
        return fb.error();
    }

    const f64 whole = simpson_estimate(fa.value(), fm.value(), fb.value(), b - a);
    f64 value = 0.0;
    status = adaptive_simpson_recursive(
        integrand,
        a,
        b,
        fa.value(),
        fm.value(),
        fb.value(),
        whole,
        abs_tolerance,
        rel_tolerance,
        max_depth,
        diagnostics,
        value);
    if (!status.ok()) {
        return status;
    }

    IntegrationResult result;
    result.value = value;
    result.diagnostics = diagnostics;
    return result;
}

Result<IntegrationResult> integrate_gauss_legendre(
    const ScalarFunction& integrand,
    f64 a,
    f64 b,
    i32 order) {
    static constexpr std::array<f64, 2> nodes2 = {
        -0.57735026918962576451, 0.57735026918962576451};
    static constexpr std::array<f64, 2> weights2 = {1.0, 1.0};

    static constexpr std::array<f64, 3> nodes3 = {
        -0.77459666924148337704, 0.0, 0.77459666924148337704};
    static constexpr std::array<f64, 3> weights3 = {
        0.55555555555555555556, 0.88888888888888888889, 0.55555555555555555556};

    static constexpr std::array<f64, 4> nodes4 = {
        -0.86113631159405257522,
        -0.33998104358485626480,
        0.33998104358485626480,
        0.86113631159405257522};
    static constexpr std::array<f64, 4> weights4 = {
        0.34785484513745385737,
        0.65214515486254614263,
        0.65214515486254614263,
        0.34785484513745385737};

    static constexpr std::array<f64, 5> nodes5 = {
        -0.90617984593866399280,
        -0.53846931010568309104,
        0.0,
        0.53846931010568309104,
        0.90617984593866399280};
    static constexpr std::array<f64, 5> weights5 = {
        0.23692688505618908751,
        0.47862867049936646804,
        0.56888888888888888889,
        0.47862867049936646804,
        0.23692688505618908751};

    switch (order) {
    case 2:
        return integrate_gauss_legendre_rule(integrand, a, b, nodes2, weights2);
    case 3:
        return integrate_gauss_legendre_rule(integrand, a, b, nodes3, weights3);
    case 4:
        return integrate_gauss_legendre_rule(integrand, a, b, nodes4, weights4);
    case 5:
        return integrate_gauss_legendre_rule(integrand, a, b, nodes5, weights5);
    default:
        return Status::invalid_argument("Gauss-Legendre order must be between 2 and 5", kDomain);
    }
}

Result<std::vector<f64>> cumulative_trapezoid(
    std::span<const f64> xs,
    std::span<const f64> ys) {
    if (xs.size() != ys.size()) {
        return Status::invalid_argument("cumulative trapezoid requires xs/ys with the same size", kDomain);
    }
    if (xs.empty()) {
        return Status::invalid_argument("cumulative trapezoid requires at least one sample", kDomain);
    }

    std::vector<f64> prefix(xs.size(), 0.0);
    for (std::size_t i = 0; i < xs.size(); ++i) {
        if (!std::isfinite(xs[i]) || !std::isfinite(ys[i])) {
            return Status::invalid_argument("cumulative trapezoid requires finite samples", kDomain);
        }
    }

    for (std::size_t i = 1; i < xs.size(); ++i) {
        const f64 dx = xs[i] - xs[i - 1];
        if (!(dx > 0.0)) {
            return Status::invalid_argument("cumulative trapezoid requires strictly increasing xs", kDomain);
        }
        prefix[i] = prefix[i - 1] + (0.5 * dx * (ys[i - 1] + ys[i]));
    }

    return prefix;
}

Result<f64> integrate_samples_trapezoid(
    std::span<const f64> ys,
    f64 step) {
    if (!std::isfinite(step) || !(step > 0.0)) {
        return Status::invalid_argument("sample integration requires a positive finite step", kDomain);
    }
    if (ys.empty()) {
        return Status::invalid_argument("sample integration requires at least one sample", kDomain);
    }

    if (ys.size() == 1) {
        if (!std::isfinite(ys.front())) {
            return Status::invalid_argument("sample integration requires finite samples", kDomain);
        }
        return 0.0;
    }

    f64 sum = 0.0;
    for (std::size_t i = 0; i + 1 < ys.size(); ++i) {
        if (!std::isfinite(ys[i]) || !std::isfinite(ys[i + 1])) {
            return Status::invalid_argument("sample integration requires finite samples", kDomain);
        }
        sum += 0.5 * step * (ys[i] + ys[i + 1]);
    }
    return sum;
}

Result<OdeSolveResult> integrate_rk4(
    const OdeSystemFunction& system,
    f64 t0,
    f64 t1,
    std::span<const f64> initial_state,
    i32 steps) {
    if (!system) {
        return Status::invalid_argument("RK4 integration requires a system callback", kDomain);
    }
    if (!std::isfinite(t0) || !std::isfinite(t1)) {
        return Status::invalid_argument("RK4 integration requires finite time bounds", kDomain);
    }
    if (initial_state.empty()) {
        return Status::invalid_argument("RK4 integration requires a non-empty initial state", kDomain);
    }
    if (steps <= 0) {
        return Status::invalid_argument("RK4 integration requires a positive step count", kDomain);
    }

    for (f64 value : initial_state) {
        if (!std::isfinite(value)) {
            return Status::invalid_argument("RK4 integration requires a finite initial state", kDomain);
        }
    }

    OdeSolveResult result;
    result.state.assign(initial_state.begin(), initial_state.end());
    result.final_time = t0;
    result.steps = 0;

    if (t0 == t1) {
        result.final_time = t1;
        return result;
    }

    const std::size_t n = result.state.size();
    const f64 dt = (t1 - t0) / static_cast<f64>(steps);

    std::vector<f64> k1(n, 0.0);
    std::vector<f64> k2(n, 0.0);
    std::vector<f64> k3(n, 0.0);
    std::vector<f64> k4(n, 0.0);
    std::vector<f64> scratch(n, 0.0);

    auto validate_derivative = [&](std::span<const f64> derivative, f64 time_point) -> Status {
        for (f64 value : derivative) {
            if (!std::isfinite(value)) {
                return Status::failed_precondition(
                    "RK4 derivative became non-finite at t=" + std::to_string(time_point),
                    kDomain);
            }
        }
        return {};
    };

    f64 time = t0;
    for (i32 step_index = 0; step_index < steps; ++step_index) {
        system(time, std::span<const f64>(result.state.data(), n), std::span<f64>(k1.data(), n));
        auto status = validate_derivative(std::span<const f64>(k1.data(), n), time);
        if (!status.ok()) {
            return status;
        }

        for (std::size_t i = 0; i < n; ++i) {
            scratch[i] = result.state[i] + (0.5 * dt * k1[i]);
        }
        system(time + (0.5 * dt), std::span<const f64>(scratch.data(), n), std::span<f64>(k2.data(), n));
        status = validate_derivative(std::span<const f64>(k2.data(), n), time + (0.5 * dt));
        if (!status.ok()) {
            return status;
        }

        for (std::size_t i = 0; i < n; ++i) {
            scratch[i] = result.state[i] + (0.5 * dt * k2[i]);
        }
        system(time + (0.5 * dt), std::span<const f64>(scratch.data(), n), std::span<f64>(k3.data(), n));
        status = validate_derivative(std::span<const f64>(k3.data(), n), time + (0.5 * dt));
        if (!status.ok()) {
            return status;
        }

        for (std::size_t i = 0; i < n; ++i) {
            scratch[i] = result.state[i] + (dt * k3[i]);
        }
        system(time + dt, std::span<const f64>(scratch.data(), n), std::span<f64>(k4.data(), n));
        status = validate_derivative(std::span<const f64>(k4.data(), n), time + dt);
        if (!status.ok()) {
            return status;
        }

        for (std::size_t i = 0; i < n; ++i) {
            result.state[i] += (dt / 6.0) * (k1[i] + (2.0 * k2[i]) + (2.0 * k3[i]) + k4[i]);
            if (!std::isfinite(result.state[i])) {
                return Status::failed_precondition(
                    "RK4 state became non-finite while advancing the solution",
                    kDomain);
            }
        }

        time = t0 + (dt * static_cast<f64>(step_index + 1));
        result.final_time = time;
        result.steps = step_index + 1;
    }

    return result;
}

} // namespace hola::algo
