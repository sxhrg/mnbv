#include "hola/algo/special_functions.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace hola::algo {

namespace {

constexpr f64 kPi = 3.14159265358979323846;
constexpr f64 kSqrtTwoPi = 2.50662827463100050242;
constexpr f64 kLanczosG = 7.0;
constexpr f64 kLanczosCoefficients[9] = {
    0.99999999999980993,
    676.5203681218851,
    -1259.1392167224028,
    771.32342877765313,
    -176.61502916214059,
    12.507343278686905,
    -0.13857109526572012,
    9.9843695780195716e-6,
    1.5056327351493116e-7,
};

[[nodiscard]] inline f64 quiet_nan() noexcept {
    return std::numeric_limits<f64>::quiet_NaN();
}

} // namespace

f64 gamma_fn(f64 x) noexcept {
    if (std::isnan(x)) {
        return x;
    }
    if (std::isinf(x)) {
        return x > 0.0 ? x : quiet_nan();
    }
    if (x <= 0.0) {
        const f64 nearest_integer = std::round(x);
        if (std::abs(x - nearest_integer) <= 1e-12) {
            return quiet_nan();
        }
    }

    if (x < 0.5) {
        const f64 sine = std::sin(kPi * x);
        if (sine == 0.0) {
            return quiet_nan();
        }
        return kPi / (sine * gamma_fn(1.0 - x));
    }

    const f64 shifted = x - 1.0;
    f64 series = kLanczosCoefficients[0];
    for (i32 i = 1; i < 9; ++i) {
        series += kLanczosCoefficients[i] / (shifted + static_cast<f64>(i));
    }

    const f64 t = shifted + kLanczosG + 0.5;
    return kSqrtTwoPi * std::pow(t, shifted + 0.5) * std::exp(-t) * series;
}

f64 log_gamma(f64 x) noexcept {
    if (!(x > 0.0) || std::isnan(x)) {
        return quiet_nan();
    }

    if (x < 12.0) {
        const f64 gamma = gamma_fn(x);
        return gamma > 0.0 ? std::log(gamma) : quiet_nan();
    }

    const f64 inv_x2 = 1.0 / (x * x);
    const f64 series =
        (((-1.0 / 1680.0) * inv_x2 + (1.0 / 1260.0)) * inv_x2 + (-1.0 / 360.0)) * inv_x2 +
        (1.0 / 12.0);
    return (x - 0.5) * std::log(x) - x + 0.91893853320467274178 + series / x;
}

f64 beta_fn(f64 a, f64 b) noexcept {
    if (!(a > 0.0) || !(b > 0.0) || std::isnan(a) || std::isnan(b)) {
        return quiet_nan();
    }
    return std::exp(log_gamma(a) + log_gamma(b) - log_gamma(a + b));
}

f64 erf(f64 x) noexcept {
    f64 sign = 1.0;
    if (x < 0.0) {
        sign = -1.0;
        x = -x;
    }

    constexpr f64 kA1 = 0.254829592;
    constexpr f64 kA2 = -0.284496736;
    constexpr f64 kA3 = 1.421413741;
    constexpr f64 kA4 = -1.453152027;
    constexpr f64 kA5 = 1.061405429;
    constexpr f64 kP = 0.3275911;

    const f64 t = 1.0 / (1.0 + kP * x);
    const f64 t2 = t * t;
    const f64 t3 = t2 * t;
    const f64 t4 = t3 * t;
    const f64 t5 = t4 * t;

    const f64 y =
        1.0 - (kA1 * t + kA2 * t2 + kA3 * t3 + kA4 * t4 + kA5 * t5) * std::exp(-x * x);
    return sign * y;
}

f64 erfc(f64 x) noexcept {
    return 1.0 - erf(x);
}

f64 sigmoid(f64 x) noexcept {
    if (x >= 0.0) {
        const f64 exponent = std::exp(-x);
        return 1.0 / (1.0 + exponent);
    }

    const f64 exponent = std::exp(x);
    return exponent / (1.0 + exponent);
}

f64 sinc(f64 x) noexcept {
    if (std::abs(x) < 1e-12) {
        return 1.0;
    }

    const f64 scaled = kPi * x;
    return std::sin(scaled) / scaled;
}

f64 bessel_i0(f64 x) noexcept {
    x = std::abs(x);

    if (x < 3.75) {
        const f64 t = x / 3.75;
        const f64 t2 = t * t;
        return 1.0 +
               t2 * (3.5156229 +
                     t2 * (3.0899424 +
                           t2 * (1.2067492 +
                                 t2 * (0.2659732 + t2 * (0.0360768 + t2 * 0.0045813)))));
    }

    const f64 t = 3.75 / x;
    return (std::exp(x) / std::sqrt(x)) *
           (0.39894228 +
            t * (0.01328592 +
                 t * (0.00225319 +
                      t * (-0.00157565 +
                           t * (0.00916281 +
                                t * (-0.02057706 +
                                     t * (0.02635537 +
                                          t * (-0.01647633 + t * 0.00392377))))))));
}

f64 lanczos_kernel(f64 x, i32 lobes) noexcept {
    if (lobes <= 0) {
        return 0.0;
    }

    x = std::abs(x);
    if (x < 1e-12) {
        return 1.0;
    }
    if (x >= static_cast<f64>(lobes)) {
        return 0.0;
    }
    return sinc(x) * sinc(x / static_cast<f64>(lobes));
}

f64 mitchell_netravali(f64 x, f64 b, f64 c) noexcept {
    x = std::abs(x);
    if (x < 1.0) {
        return ((12.0 - 9.0 * b - 6.0 * c) * x * x * x +
                (-18.0 + 12.0 * b + 6.0 * c) * x * x +
                (6.0 - 2.0 * b)) /
               6.0;
    }
    if (x < 2.0) {
        return ((-b - 6.0 * c) * x * x * x +
                (6.0 * b + 30.0 * c) * x * x +
                (-12.0 * b - 48.0 * c) * x +
                (8.0 * b + 24.0 * c)) /
               6.0;
    }
    return 0.0;
}

f64 kaiser_window_ratio(f64 ratio, f64 beta) noexcept {
    const f64 clamped_ratio = std::clamp(ratio, -1.0, 1.0);
    const f64 denominator = bessel_i0(beta);
    if (denominator <= 0.0) {
        return 0.0;
    }

    const f64 radial = std::sqrt(std::max(0.0, 1.0 - clamped_ratio * clamped_ratio));
    return bessel_i0(beta * radial) / denominator;
}

f64 kaiser_window_sample(i32 index, i32 size, f64 beta) noexcept {
    if (size <= 0) {
        return 0.0;
    }
    if (size == 1) {
        return 1.0;
    }

    const f64 ratio =
        (2.0 * static_cast<f64>(index) / (static_cast<f64>(size) - 1.0)) - 1.0;
    return kaiser_window_ratio(ratio, beta);
}

} // namespace hola::algo
