#pragma once
#include "hola/core/types.h"
#include "hola/core/status.h"
#include <vector>
#include <string>

namespace hola::algo {

// Polynomial represented as coefficients [a0, a1, a2, ...] = a0 + a1*x + a2*x^2 + ...
class Polynomial {
public:
    Polynomial() = default;
    explicit Polynomial(std::vector<f64> coeffs);

    // Evaluate at x (Horner's method)
    f64 evaluate(f64 x) const;

    // Derivative
    Polynomial derivative() const;

    // Integral (constant = 0)
    Polynomial integral() const;

    // Arithmetic
    Polynomial operator+(const Polynomial& other) const;
    Polynomial operator-(const Polynomial& other) const;
    Polynomial operator*(const Polynomial& other) const;
    Polynomial operator*(f64 scalar) const;

    // Degree
    i32 degree() const;
    const std::vector<f64>& coefficients() const { return coeffs_; }

    // Find real roots (for degree <= 4, analytical; otherwise Newton's method)
    std::vector<f64> roots(f64 tolerance = 1e-10, i32 max_iter = 100) const;

    // Fit polynomial to data points (least squares)
    static Polynomial fit(const std::vector<f64>& x, const std::vector<f64>& y, i32 degree);

    std::string to_string() const;

private:
    std::vector<f64> coeffs_;
    void trim(); // remove trailing zeros
};

// Cubic spline interpolation
class CubicSpline {
public:
    // Build spline from data points
    static Result<CubicSpline> build(const std::vector<f64>& x, const std::vector<f64>& y);

    // Evaluate at x
    f64 evaluate(f64 x) const;

    // Evaluate derivative at x
    f64 derivative(f64 x) const;

    // Get the polynomial for a specific segment
    Polynomial segment_polynomial(i32 index) const;

    i32 segment_count() const;

private:
    std::vector<f64> x_, a_, b_, c_, d_; // spline coefficients
};

} // namespace hola::algo
