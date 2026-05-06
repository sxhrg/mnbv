#pragma once

#include "hola/algo/types.h"
#include "hola/core/status.h"

#include <functional>
#include <span>
#include <vector>

namespace hola::algo {

using ScalarFunction = std::function<f64(f64)>;

struct IntegrationDiagnostics {
    i64 evaluations = 0;
    i32 intervals = 0;
    i32 refinements = 0;
    f64 estimated_error = 0.0;
    bool converged = true;
};

struct IntegrationResult {
    f64 value = 0.0;
    IntegrationDiagnostics diagnostics;
};

Result<IntegrationResult> integrate_trapezoid(
    const ScalarFunction& integrand,
    f64 a,
    f64 b,
    i32 intervals = 256);

Result<IntegrationResult> integrate_simpson(
    const ScalarFunction& integrand,
    f64 a,
    f64 b,
    i32 intervals = 256);

Result<IntegrationResult> integrate_adaptive_simpson(
    const ScalarFunction& integrand,
    f64 a,
    f64 b,
    f64 abs_tolerance = 1e-9,
    f64 rel_tolerance = 1e-8,
    i32 max_depth = 12);

Result<IntegrationResult> integrate_gauss_legendre(
    const ScalarFunction& integrand,
    f64 a,
    f64 b,
    i32 order = 5);

Result<std::vector<f64>> cumulative_trapezoid(
    std::span<const f64> xs,
    std::span<const f64> ys);

Result<f64> integrate_samples_trapezoid(
    std::span<const f64> ys,
    f64 step);

using OdeSystemFunction = std::function<void(f64, std::span<const f64>, std::span<f64>)>;

struct OdeSolveResult {
    std::vector<f64> state;
    f64 final_time = 0.0;
    i64 steps = 0;
};

Result<OdeSolveResult> integrate_rk4(
    const OdeSystemFunction& system,
    f64 t0,
    f64 t1,
    std::span<const f64> initial_state,
    i32 steps = 64);

} // namespace hola::algo
