// hola/algo/math_utils.h - basic math utilities
#pragma once

#include "hola/algo/types.h"
#include <cmath>
#include <limits>
#include <type_traits>

namespace hola::algo {

template <typename T>
constexpr T clamp(T v, T lo, T hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

template <typename T>
constexpr T remap(T v, T in_lo, T in_hi, T out_lo, T out_hi) {
    if (in_hi == in_lo) return out_lo;
    return out_lo + (v - in_lo) * (out_hi - out_lo) / (in_hi - in_lo);
}

template <typename T>
constexpr T wrap(T v, T lo, T hi) {
    T range = hi - lo;
    if (range <= T{0}) return lo;
    T result = v - lo;
    result = result - std::floor(result / range) * range;
    return result + lo;
}

template <typename T>
constexpr T sign(T v) {
    return (v > T{0}) ? T{1} : ((v < T{0}) ? T{-1} : T{0});
}

template <typename T>
constexpr T step(T edge, T v) {
    return v < edge ? T{0} : T{1};
}

template <typename T>
constexpr T fract(T v) {
    return v - std::floor(v);
}

template <typename T>
constexpr T safe_div(T num, T den, T fallback = T{0}) {
    if constexpr (std::is_floating_point_v<T>) {
        return (den == T{0} || !std::isfinite(den)) ? fallback : num / den;
    } else {
        return den == T{0} ? fallback : num / den;
    }
}

constexpr f64 deg_to_rad(f64 deg) { return deg * 3.14159265358979323846 / 180.0; }
constexpr f64 rad_to_deg(f64 rad) { return rad * 180.0 / 3.14159265358979323846; }
constexpr f32 deg_to_rad_f(f32 deg) { return deg * 3.14159265f / 180.0f; }
constexpr f32 rad_to_deg_f(f32 rad) { return rad * 180.0f / 3.14159265f; }

constexpr f32 saturate(f32 v) { return clamp(v, 0.0f, 1.0f); }
constexpr f64 saturate64(f64 v) { return clamp(v, 0.0, 1.0); }

template <typename T>
constexpr T lerp_unclamped(T a, T b, T t) { return a + (b - a) * t; }

constexpr f64 pi = 3.14159265358979323846;
constexpr f64 two_pi = 6.28318530717958647692;
constexpr f64 half_pi = 1.57079632679489661923;
constexpr f32 pi_f = 3.14159265f;

} // namespace hola::algo
