#include "hola/simd/math_ops.h"
#include <cmath>
#include <limits>

#ifdef __SSE2__
#include <emmintrin.h>
#endif

namespace hola::simd {

static inline f32 fast_exp_scalar(f32 x) {
    if (x < -87.0f) return 0.0f;
    if (x > 88.0f) return std::numeric_limits<f32>::infinity();
    union { f32 f; i32 i; } v;
    v.i = static_cast<i32>(12102203.0f * x + 1065353216.0f);
    return v.f;
}

void fast_exp(f32* dst, const f32* src, i32 count) {
#ifdef __SSE2__
    const __m128 scale = _mm_set1_ps(12102203.0f);
    const __m128 bias = _mm_set1_ps(1065353216.0f);
    const __m128 lo = _mm_set1_ps(-87.0f);
    const __m128 hi = _mm_set1_ps(88.0f);
    i32 i = 0;
    for (; i + 3 < count; i += 4) {
        __m128 x = _mm_loadu_ps(src + i);
        x = _mm_max_ps(x, lo);
        x = _mm_min_ps(x, hi);
        __m128 val = _mm_add_ps(_mm_mul_ps(scale, x), bias);
        __m128i vi = _mm_cvtps_epi32(val);
        _mm_storeu_ps(dst + i, _mm_castsi128_ps(vi));
    }
    for (; i < count; ++i) dst[i] = fast_exp_scalar(src[i]);
#else
    for (i32 i = 0; i < count; ++i) dst[i] = fast_exp_scalar(src[i]);
#endif
}

static inline f32 fast_log_scalar(f32 x) {
    if (x <= 0.0f) return -std::numeric_limits<f32>::infinity();
    union { f32 f; i32 i; } v;
    v.f = x;
    return (static_cast<f32>(v.i) - 1065353216.0f) / 12102203.0f;
}

void fast_log(f32* dst, const f32* src, i32 count) {
#ifdef __SSE2__
    const __m128 inv_scale = _mm_set1_ps(1.0f / 12102203.0f);
    const __m128 bias = _mm_set1_ps(1065353216.0f);
    i32 i = 0;
    for (; i + 3 < count; i += 4) {
        __m128 x = _mm_loadu_ps(src + i);
        __m128i xi = _mm_castps_si128(x);
        __m128 fi = _mm_cvtepi32_ps(xi);
        __m128 result = _mm_mul_ps(_mm_sub_ps(fi, bias), inv_scale);
        _mm_storeu_ps(dst + i, result);
    }
    for (; i < count; ++i) dst[i] = fast_log_scalar(src[i]);
#else
    for (i32 i = 0; i < count; ++i) dst[i] = fast_log_scalar(src[i]);
#endif
}

void fast_pow(f32* dst, const f32* src, f32 exponent, i32 count) {
    fast_log(dst, src, count);
    for (i32 i = 0; i < count; ++i) dst[i] *= exponent;
    fast_exp(dst, dst, count);
}

static inline f32 fast_sin_scalar(f32 x) {
    constexpr f32 twopi = 6.2831853f;
    constexpr f32 inv_twopi = 1.0f / twopi;
    x = x - twopi * std::floor(x * inv_twopi + 0.5f);
    constexpr f32 B = 4.0f / 3.14159265f;
    constexpr f32 C = -4.0f / (3.14159265f * 3.14159265f);
    constexpr f32 P = 0.225f;
    f32 y = B * x + C * x * std::abs(x);
    y = P * (y * std::abs(y) - y) + y;
    return y;
}

void fast_sin_cos(f32* out_sin, f32* out_cos, const f32* angles, i32 count) {
    for (i32 i = 0; i < count; ++i) {
        out_sin[i] = fast_sin_scalar(angles[i]);
        out_cos[i] = fast_sin_scalar(angles[i] + 1.5707963f);
    }
}

f32 dot_product(const f32* a, const f32* b, i32 count) {
#ifdef __SSE2__
    __m128 sum = _mm_setzero_ps();
    i32 i = 0;
    for (; i + 3 < count; i += 4) {
        sum = _mm_add_ps(sum, _mm_mul_ps(_mm_loadu_ps(a + i), _mm_loadu_ps(b + i)));
    }
    alignas(16) f32 tmp[4];
    _mm_store_ps(tmp, sum);
    f32 result = tmp[0] + tmp[1] + tmp[2] + tmp[3];
    for (; i < count; ++i) result += a[i] * b[i];
    return result;
#else
    f32 result = 0.0f;
    for (i32 i = 0; i < count; ++i) result += a[i] * b[i];
    return result;
#endif
}

void matrix4x4_mul(f32* dst, const f32* a, const f32* b) {
#ifdef __SSE2__
    for (i32 col = 0; col < 4; ++col) {
        __m128 bcol = _mm_loadu_ps(b + col * 4);
        __m128 b0 = _mm_shuffle_ps(bcol, bcol, _MM_SHUFFLE(0, 0, 0, 0));
        __m128 b1 = _mm_shuffle_ps(bcol, bcol, _MM_SHUFFLE(1, 1, 1, 1));
        __m128 b2 = _mm_shuffle_ps(bcol, bcol, _MM_SHUFFLE(2, 2, 2, 2));
        __m128 b3 = _mm_shuffle_ps(bcol, bcol, _MM_SHUFFLE(3, 3, 3, 3));
        __m128 r = _mm_add_ps(
            _mm_add_ps(_mm_mul_ps(_mm_loadu_ps(a), b0), _mm_mul_ps(_mm_loadu_ps(a + 4), b1)),
            _mm_add_ps(_mm_mul_ps(_mm_loadu_ps(a + 8), b2), _mm_mul_ps(_mm_loadu_ps(a + 12), b3))
        );
        _mm_storeu_ps(dst + col * 4, r);
    }
#else
    for (i32 col = 0; col < 4; ++col)
        for (i32 row = 0; row < 4; ++row) {
            f32 s = 0;
            for (i32 k = 0; k < 4; ++k) s += a[k * 4 + row] * b[col * 4 + k];
            dst[col * 4 + row] = s;
        }
#endif
}

void normalize_vec3_array(f32* data, i32 vec_count) {
    for (i32 i = 0; i < vec_count; ++i) {
        f32* v = data + i * 3;
        f32 len_sq = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
        if (len_sq > 1e-12f) {
            f32 inv = 1.0f / std::sqrt(len_sq);
            v[0] *= inv; v[1] *= inv; v[2] *= inv;
        }
    }
}

} // namespace hola::simd
