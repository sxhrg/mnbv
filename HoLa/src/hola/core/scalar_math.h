// hola/core/scalar_math.h - scalar math helpers and special functions
#pragma once

#include <cmath>
#include <concepts>
#include <cstdint>
#include <cstring>
#include <limits>

namespace hola::math {

inline constexpr double pi = 3.14159265358979323846;
inline constexpr double two_pi = 6.28318530717958647692;
inline constexpr double half_pi = 1.57079632679489661923;
inline constexpr double inv_pi = 0.31830988618379067154;

inline constexpr double e = 2.71828182845904523536;
inline constexpr double ln2 = 0.69314718055994530942;
inline constexpr double ln10 = 2.30258509299404568402;
inline constexpr double sqrt2 = 1.41421356237309504880;
inline constexpr double inv_sqrt2 = 0.70710678118654752440;

inline constexpr float epsilon_f32 = 1.192092896e-07f;
inline constexpr double epsilon_f64 = 2.2204460492503131e-16;

inline constexpr float infinity_f32 = std::numeric_limits<float>::infinity();
inline constexpr double infinity_f64 = std::numeric_limits<double>::infinity();

template <std::floating_point T>
[[nodiscard]] constexpr T clamp(T value, T low, T high) noexcept {
    return value < low ? low : (value > high ? high : value);
}

template <std::floating_point T>
[[nodiscard]] constexpr T lerp(T a, T b, T t) noexcept {
    return a + t * (b - a);
}

template <std::floating_point T>
[[nodiscard]] constexpr T smoothstep(T edge0, T edge1, T x) noexcept {
    const T t = clamp((x - edge0) / (edge1 - edge0), T(0), T(1));
    return t * t * (T(3) - T(2) * t);
}

template <std::floating_point T>
[[nodiscard]] constexpr T remap(T value,
                                T in_low,
                                T in_high,
                                T out_low,
                                T out_high) noexcept {
    const T t = (value - in_low) / (in_high - in_low);
    return out_low + t * (out_high - out_low);
}

template <std::floating_point T>
[[nodiscard]] constexpr T sign(T value) noexcept {
    return value > T(0) ? T(1) : (value < T(0) ? T(-1) : T(0));
}

template <std::floating_point T>
[[nodiscard]] inline T fract(T value) noexcept {
    return value - std::floor(value);
}

template <std::floating_point T>
[[nodiscard]] inline T mod(T x, T y) noexcept {
    const T remainder = std::fmod(x, y);
    return remainder < T(0) ? remainder + std::abs(y) : remainder;
}

template <std::floating_point T>
[[nodiscard]] constexpr T deg_to_rad(T degrees) noexcept {
    return degrees * static_cast<T>(pi / 180.0);
}

template <std::floating_point T>
[[nodiscard]] constexpr T rad_to_deg(T radians) noexcept {
    return radians * static_cast<T>(180.0 / pi);
}

template <std::floating_point T>
[[nodiscard]] constexpr bool is_nearly_equal(
    T a,
    T b,
    T epsilon = std::numeric_limits<T>::epsilon() * T(100)) noexcept {
    const T diff = a > b ? (a - b) : (b - a);
    return diff <= epsilon;
}

template <std::floating_point T>
[[nodiscard]] inline bool is_finite(T value) noexcept {
    return std::isfinite(value);
}

template <std::floating_point T>
[[nodiscard]] inline bool is_nan(T value) noexcept {
    return std::isnan(value);
}

template <std::floating_point T>
[[nodiscard]] inline bool is_inf(T value) noexcept {
    return std::isinf(value);
}

[[nodiscard]] double gamma_fn(double x) noexcept;
[[nodiscard]] double log_gamma(double x) noexcept;
[[nodiscard]] double beta_fn(double a, double b) noexcept;
[[nodiscard]] double erf(double x) noexcept;
[[nodiscard]] double erfc(double x) noexcept;
[[nodiscard]] double sinc(double x) noexcept;
[[nodiscard]] double sigmoid(double x) noexcept;

[[nodiscard]] inline float fast_inv_sqrt(float x) noexcept {
    const float half_x = 0.5f * x;
    std::uint32_t bits = 0;
    std::memcpy(&bits, &x, sizeof(bits));
    bits = 0x5f3759df - (bits >> 1);

    float y = 0.0f;
    std::memcpy(&y, &bits, sizeof(y));
    y = y * (1.5f - half_x * y * y);
    y = y * (1.5f - half_x * y * y);
    return y;
}

[[nodiscard]] inline float fast_exp(float x) noexcept {
    return std::exp(clamp(x, -87.0f, 88.0f));
}

[[nodiscard]] inline float fast_log(float x) noexcept {
    std::uint32_t bits = 0;
    std::memcpy(&bits, &x, sizeof(bits));
    const float normalized = static_cast<float>(static_cast<std::int32_t>(bits)) -
                             1065353216.0f;
    return normalized * 8.2629582881927490e-8f;
}

[[nodiscard]] inline float fast_sin(float x) noexcept {
    return std::sin(x);
}

[[nodiscard]] inline float fast_cos(float x) noexcept {
    return std::cos(x);
}

} // namespace hola::math
