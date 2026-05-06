#include "hola/algo/polynomial.h"
#include <cmath>
#include <algorithm>
#include <complex>
#include <sstream>
#include <iomanip>
#include <numeric>

namespace hola::algo {

Polynomial::Polynomial(std::vector<f64> coeffs) : coeffs_(std::move(coeffs)) {
    trim();
}

void Polynomial::trim() {
    while (coeffs_.size() > 1 && std::abs(coeffs_.back()) < 1e-15) {
        coeffs_.pop_back();
    }
    if (coeffs_.empty()) coeffs_.push_back(0.0);
}

f64 Polynomial::evaluate(f64 x) const {
    if (coeffs_.empty()) return 0.0;
    // Horner's method: a0 + x*(a1 + x*(a2 + ...))
    f64 result = coeffs_.back();
    for (i32 i = static_cast<i32>(coeffs_.size()) - 2; i >= 0; --i) {
        result = result * x + coeffs_[i];
    }
    return result;
}

Polynomial Polynomial::derivative() const {
    if (coeffs_.size() <= 1) return Polynomial({0.0});
    std::vector<f64> d(coeffs_.size() - 1);
    for (size_t i = 1; i < coeffs_.size(); ++i) {
        d[i - 1] = coeffs_[i] * static_cast<f64>(i);
    }
    return Polynomial(std::move(d));
}

Polynomial Polynomial::integral() const {
    std::vector<f64> integ(coeffs_.size() + 1);
    integ[0] = 0.0; // constant of integration
    for (size_t i = 0; i < coeffs_.size(); ++i) {
        integ[i + 1] = coeffs_[i] / static_cast<f64>(i + 1);
    }
    return Polynomial(std::move(integ));
}

Polynomial Polynomial::operator+(const Polynomial& other) const {
    size_t n = std::max(coeffs_.size(), other.coeffs_.size());
    std::vector<f64> r(n, 0.0);
    for (size_t i = 0; i < coeffs_.size(); ++i) r[i] += coeffs_[i];
    for (size_t i = 0; i < other.coeffs_.size(); ++i) r[i] += other.coeffs_[i];
    return Polynomial(std::move(r));
}

Polynomial Polynomial::operator-(const Polynomial& other) const {
    size_t n = std::max(coeffs_.size(), other.coeffs_.size());
    std::vector<f64> r(n, 0.0);
    for (size_t i = 0; i < coeffs_.size(); ++i) r[i] += coeffs_[i];
    for (size_t i = 0; i < other.coeffs_.size(); ++i) r[i] -= other.coeffs_[i];
    return Polynomial(std::move(r));
}

Polynomial Polynomial::operator*(const Polynomial& other) const {
    if (coeffs_.empty() || other.coeffs_.empty()) return Polynomial({0.0});
    size_t n = coeffs_.size() + other.coeffs_.size() - 1;
    std::vector<f64> r(n, 0.0);
    for (size_t i = 0; i < coeffs_.size(); ++i) {
        for (size_t j = 0; j < other.coeffs_.size(); ++j) {
            r[i + j] += coeffs_[i] * other.coeffs_[j];
        }
    }
    return Polynomial(std::move(r));
}

Polynomial Polynomial::operator*(f64 scalar) const {
    std::vector<f64> r(coeffs_.size());
    for (size_t i = 0; i < coeffs_.size(); ++i) {
        r[i] = coeffs_[i] * scalar;
    }
    return Polynomial(std::move(r));
}

i32 Polynomial::degree() const {
    if (coeffs_.empty()) return 0;
    return static_cast<i32>(coeffs_.size()) - 1;
}

std::vector<f64> Polynomial::roots(f64 tolerance, i32 max_iter) const {
    i32 deg = degree();
    if (deg <= 0) return {};

    // Linear: a0 + a1*x = 0 => x = -a0/a1
    if (deg == 1) {
        return {-coeffs_[0] / coeffs_[1]};
    }

    // Quadratic: a0 + a1*x + a2*x^2 = 0
    if (deg == 2) {
        f64 a = coeffs_[2], b = coeffs_[1], c = coeffs_[0];
        f64 disc = b * b - 4.0 * a * c;
        if (disc < 0) return {};
        if (disc < tolerance) {
            return {-b / (2.0 * a)};
        }
        f64 sq = std::sqrt(disc);
        return {(-b - sq) / (2.0 * a), (-b + sq) / (2.0 * a)};
    }

    // For higher degrees, use companion matrix eigenvalues approximation
    // via Durand-Kerner method
    std::vector<f64> real_roots;

    // Normalize polynomial so leading coefficient is 1
    f64 lead = coeffs_[deg];
    Polynomial normalized = *this * (1.0 / lead);

    // Initial guesses spread on unit circle
    std::vector<std::complex<double>> z(deg);
    for (i32 i = 0; i < deg; ++i) {
        f64 angle = 2.0 * 3.14159265358979323846 * i / deg + 0.4;
        f64 r = 1.0 + 0.1 * i;
        z[i] = std::complex<double>(r * std::cos(angle), r * std::sin(angle));
    }

    // Durand-Kerner iterations
    for (i32 iter = 0; iter < max_iter; ++iter) {
        bool converged = true;
        for (i32 i = 0; i < deg; ++i) {
            // Evaluate polynomial at z[i]
            std::complex<double> pz(normalized.coeffs_.back());
            for (i32 k = static_cast<i32>(normalized.coeffs_.size()) - 2; k >= 0; --k) {
                pz = pz * z[i] + normalized.coeffs_[k];
            }

            // Product of (z[i] - z[j]) for j != i
            std::complex<double> denom(1.0, 0.0);
            for (i32 j = 0; j < deg; ++j) {
                if (j != i) denom *= (z[i] - z[j]);
            }

            auto delta = pz / denom;
            z[i] -= delta;
            if (std::abs(delta) > tolerance) converged = false;
        }
        if (converged) break;
    }

    // Extract real roots
    for (i32 i = 0; i < deg; ++i) {
        if (std::abs(z[i].imag()) < tolerance * 100.0) {
            real_roots.push_back(z[i].real());
        }
    }

    std::sort(real_roots.begin(), real_roots.end());
    return real_roots;
}

Polynomial Polynomial::fit(const std::vector<f64>& x, const std::vector<f64>& y, i32 degree) {
    i32 n = static_cast<i32>(x.size());
    i32 m = degree + 1;
    if (n < m) return Polynomial({0.0});

    // Build normal equations: (X^T X) c = X^T y
    // X is Vandermonde matrix
    std::vector<f64> xtx(m * m, 0.0);
    std::vector<f64> xty(m, 0.0);

    for (i32 i = 0; i < n; ++i) {
        std::vector<f64> xi(m);
        xi[0] = 1.0;
        for (i32 j = 1; j < m; ++j) xi[j] = xi[j - 1] * x[i];

        for (i32 r = 0; r < m; ++r) {
            for (i32 c = 0; c < m; ++c) {
                xtx[r * m + c] += xi[r] * xi[c];
            }
            xty[r] += xi[r] * y[i];
        }
    }

    // Solve via Gaussian elimination with partial pivoting
    std::vector<f64> aug(m * (m + 1));
    for (i32 r = 0; r < m; ++r) {
        for (i32 c = 0; c < m; ++c) aug[r * (m + 1) + c] = xtx[r * m + c];
        aug[r * (m + 1) + m] = xty[r];
    }

    for (i32 col = 0; col < m; ++col) {
        // Pivot
        i32 max_row = col;
        f64 max_val = std::abs(aug[col * (m + 1) + col]);
        for (i32 r = col + 1; r < m; ++r) {
            f64 v = std::abs(aug[r * (m + 1) + col]);
            if (v > max_val) { max_val = v; max_row = r; }
        }
        if (max_row != col) {
            for (i32 c = 0; c <= m; ++c) {
                std::swap(aug[col * (m + 1) + c], aug[max_row * (m + 1) + c]);
            }
        }

        f64 pivot = aug[col * (m + 1) + col];
        if (std::abs(pivot) < 1e-15) continue;

        for (i32 c = col; c <= m; ++c) aug[col * (m + 1) + c] /= pivot;

        for (i32 r = 0; r < m; ++r) {
            if (r == col) continue;
            f64 factor = aug[r * (m + 1) + col];
            for (i32 c = col; c <= m; ++c) {
                aug[r * (m + 1) + c] -= factor * aug[col * (m + 1) + c];
            }
        }
    }

    std::vector<f64> coeffs(m);
    for (i32 i = 0; i < m; ++i) coeffs[i] = aug[i * (m + 1) + m];
    return Polynomial(std::move(coeffs));
}

std::string Polynomial::to_string() const {
    if (coeffs_.empty() || (coeffs_.size() == 1 && coeffs_[0] == 0.0)) return "0";

    std::ostringstream oss;
    bool first = true;
    for (i32 i = static_cast<i32>(coeffs_.size()) - 1; i >= 0; --i) {
        f64 c = coeffs_[i];
        if (std::abs(c) < 1e-15) continue;

        if (!first) {
            if (c > 0) oss << " + ";
            else { oss << " - "; c = -c; }
        } else {
            if (c < 0) { oss << "-"; c = -c; }
            first = false;
        }

        if (i == 0) {
            oss << c;
        } else if (std::abs(c - 1.0) < 1e-15) {
            oss << "x";
            if (i > 1) oss << "^" << i;
        } else {
            oss << c << "*x";
            if (i > 1) oss << "^" << i;
        }
    }
    if (first) return "0";
    return oss.str();
}

// --- CubicSpline ---

Result<CubicSpline> CubicSpline::build(const std::vector<f64>& x, const std::vector<f64>& y) {
    i32 n = static_cast<i32>(x.size());
    if (n < 2) return Status::invalid_argument("Need at least 2 data points", "algo");
    if (n != static_cast<i32>(y.size()))
        return Status::invalid_argument("x and y must have same size", "algo");

    // Check x is sorted
    for (i32 i = 1; i < n; ++i) {
        if (x[i] <= x[i - 1])
            return Status::invalid_argument("x values must be strictly increasing", "algo");
    }

    CubicSpline spline;
    spline.x_ = x;
    i32 segs = n - 1;
    spline.a_.resize(n);
    spline.b_.resize(n, 0.0);
    spline.c_.resize(n, 0.0);
    spline.d_.resize(n, 0.0);

    for (i32 i = 0; i < n; ++i) spline.a_[i] = y[i];

    if (n == 2) {
        // Linear
        spline.b_[0] = (y[1] - y[0]) / (x[1] - x[0]);
        return spline;
    }

    // Natural cubic spline: solve tridiagonal system for c
    std::vector<f64> h(segs), alpha(segs);
    for (i32 i = 0; i < segs; ++i) {
        h[i] = x[i + 1] - x[i];
    }
    for (i32 i = 1; i < segs; ++i) {
        alpha[i] = 3.0 / h[i] * (spline.a_[i + 1] - spline.a_[i])
                 - 3.0 / h[i - 1] * (spline.a_[i] - spline.a_[i - 1]);
    }

    // Solve tridiagonal system
    std::vector<f64> l(n, 1.0), mu(n, 0.0), z(n, 0.0);
    for (i32 i = 1; i < segs; ++i) {
        l[i] = 2.0 * (x[i + 1] - x[i - 1]) - h[i - 1] * mu[i - 1];
        mu[i] = h[i] / l[i];
        z[i] = (alpha[i] - h[i - 1] * z[i - 1]) / l[i];
    }

    // Back substitution
    for (i32 j = segs - 1; j >= 0; --j) {
        spline.c_[j] = z[j] - mu[j] * spline.c_[j + 1];
        spline.b_[j] = (spline.a_[j + 1] - spline.a_[j]) / h[j]
                      - h[j] * (spline.c_[j + 1] + 2.0 * spline.c_[j]) / 3.0;
        spline.d_[j] = (spline.c_[j + 1] - spline.c_[j]) / (3.0 * h[j]);
    }

    return spline;
}

f64 CubicSpline::evaluate(f64 x) const {
    if (x_.empty()) return 0.0;
    // Find segment
    i32 n = static_cast<i32>(x_.size()) - 1;
    i32 seg = 0;
    if (x <= x_[0]) {
        seg = 0;
    } else if (x >= x_[n]) {
        seg = n - 1;
    } else {
        // Binary search
        i32 lo = 0, hi = n;
        while (lo < hi - 1) {
            i32 mid = (lo + hi) / 2;
            if (x_[mid] <= x) lo = mid;
            else hi = mid;
        }
        seg = lo;
    }

    f64 dx = x - x_[seg];
    return a_[seg] + b_[seg] * dx + c_[seg] * dx * dx + d_[seg] * dx * dx * dx;
}

f64 CubicSpline::derivative(f64 x) const {
    if (x_.empty()) return 0.0;
    i32 n = static_cast<i32>(x_.size()) - 1;
    i32 seg = 0;
    if (x <= x_[0]) {
        seg = 0;
    } else if (x >= x_[n]) {
        seg = n - 1;
    } else {
        i32 lo = 0, hi = n;
        while (lo < hi - 1) {
            i32 mid = (lo + hi) / 2;
            if (x_[mid] <= x) lo = mid;
            else hi = mid;
        }
        seg = lo;
    }

    f64 dx = x - x_[seg];
    return b_[seg] + 2.0 * c_[seg] * dx + 3.0 * d_[seg] * dx * dx;
}

Polynomial CubicSpline::segment_polynomial(i32 index) const {
    if (index < 0 || index >= segment_count()) return Polynomial({0.0});
    return Polynomial({a_[index], b_[index], c_[index], d_[index]});
}

i32 CubicSpline::segment_count() const {
    return x_.empty() ? 0 : static_cast<i32>(x_.size()) - 1;
}

} // namespace hola::algo
