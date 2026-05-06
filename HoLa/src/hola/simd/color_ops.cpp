#include "hola/simd/color_ops.h"
#include "hola/simd/cpu_info.h"

#include <algorithm>
#include <cmath>

#if defined(_MSC_VER)
    #include <intrin.h>
#endif

#if defined(__SSE2__) || defined(_M_X64) || defined(_M_IX86_FP)
    #include <emmintrin.h>
    #define HOLA_HAS_SSE2 1
#else
    #define HOLA_HAS_SSE2 0
#endif

#if defined(__AVX2__)
    #include <immintrin.h>
    #define HOLA_HAS_AVX2 1
#else
    #define HOLA_HAS_AVX2 0
#endif

namespace hola::simd {

namespace {

enum class SimdPath { Scalar, SSE2, AVX2 };

SimdPath pick_path() {
    const auto& cpu = detect_cpu();
#if HOLA_HAS_AVX2
    if (cpu.avx2) return SimdPath::AVX2;
#endif
#if HOLA_HAS_SSE2
    if (cpu.sse2) return SimdPath::SSE2;
#endif
    (void)cpu;
    return SimdPath::Scalar;
}

SimdPath cached_path() {
    static const SimdPath p = pick_path();
    return p;
}

constexpr f32 srgb_threshold_linear = 0.0031308f;
constexpr f32 srgb_threshold_srgb = 0.04045f;

inline f32 linear_to_srgb_scalar(f32 c) {
    if (c <= 0.0f) return 0.0f;
    if (c >= 1.0f) return 1.0f;
    if (c <= srgb_threshold_linear)
        return c * 12.92f;
    return 1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f;
}

inline f32 srgb_to_linear_scalar(f32 c) {
    if (c <= 0.0f) return 0.0f;
    if (c >= 1.0f) return 1.0f;
    if (c <= srgb_threshold_srgb)
        return c / 12.92f;
    return std::pow((c + 0.055f) / 1.055f, 2.4f);
}

#if HOLA_HAS_SSE2

__m128 fast_pow_approx_sse2(__m128 x, __m128 p) {
    const __m128i bias = _mm_set1_epi32(0x3F800000);
    __m128i xi = _mm_castps_si128(x);
    __m128 fi = _mm_cvtepi32_ps(_mm_sub_epi32(xi, bias));
    fi = _mm_mul_ps(fi, p);
    __m128i ri = _mm_add_epi32(_mm_cvtps_epi32(fi), bias);
    return _mm_castsi128_ps(ri);
}

#endif

} // anonymous namespace

void linear_to_srgb(f32* data, i32 pixel_count) {
    if (pixel_count <= 0) return;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2 || path == SimdPath::AVX2) {
        __m128 thresh = _mm_set1_ps(srgb_threshold_linear);
        __m128 linear_scale = _mm_set1_ps(12.92f);
        __m128 v1055 = _mm_set1_ps(1.055f);
        __m128 v0055 = _mm_set1_ps(0.055f);
        __m128 vzero = _mm_setzero_ps();
        __m128 vone = _mm_set1_ps(1.0f);
        __m128 vpow = _mm_set1_ps(1.0f / 2.4f);

        for (i32 i = 0; i < pixel_count; ++i) {
            f32* px = data + i * 4;
            f32 alpha = px[3];
            __m128 v = _mm_loadu_ps(px);
            v = _mm_max_ps(v, vzero);
            v = _mm_min_ps(v, vone);

            __m128 linear_result = _mm_mul_ps(v, linear_scale);
            __m128 gamma_result = _mm_sub_ps(
                _mm_mul_ps(v1055, fast_pow_approx_sse2(v, vpow)),
                v0055);

            __m128 mask = _mm_cmple_ps(v, thresh);
            __m128 result = _mm_or_ps(
                _mm_and_ps(mask, linear_result),
                _mm_andnot_ps(mask, gamma_result));

            _mm_storeu_ps(px, result);
            px[3] = alpha;
        }
        return;
    }
#endif
    for (i32 i = 0; i < pixel_count; ++i) {
        f32* px = data + i * 4;
        px[0] = linear_to_srgb_scalar(px[0]);
        px[1] = linear_to_srgb_scalar(px[1]);
        px[2] = linear_to_srgb_scalar(px[2]);
    }
}

void srgb_to_linear(f32* data, i32 pixel_count) {
    if (pixel_count <= 0) return;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2 || path == SimdPath::AVX2) {
        __m128 thresh = _mm_set1_ps(srgb_threshold_srgb);
        __m128 inv_linear = _mm_set1_ps(1.0f / 12.92f);
        __m128 inv1055 = _mm_set1_ps(1.0f / 1.055f);
        __m128 v0055 = _mm_set1_ps(0.055f);
        __m128 vzero = _mm_setzero_ps();
        __m128 vone = _mm_set1_ps(1.0f);
        __m128 vpow = _mm_set1_ps(2.4f);

        for (i32 i = 0; i < pixel_count; ++i) {
            f32* px = data + i * 4;
            f32 alpha = px[3];
            __m128 v = _mm_loadu_ps(px);
            v = _mm_max_ps(v, vzero);
            v = _mm_min_ps(v, vone);

            __m128 linear_result = _mm_mul_ps(v, inv_linear);

            __m128 base = _mm_mul_ps(_mm_add_ps(v, v0055), inv1055);
            base = _mm_max_ps(base, vzero);
            __m128 gamma_result = fast_pow_approx_sse2(base, vpow);

            __m128 mask = _mm_cmple_ps(v, thresh);
            __m128 result = _mm_or_ps(
                _mm_and_ps(mask, linear_result),
                _mm_andnot_ps(mask, gamma_result));

            _mm_storeu_ps(px, result);
            px[3] = alpha;
        }
        return;
    }
#endif
    for (i32 i = 0; i < pixel_count; ++i) {
        f32* px = data + i * 4;
        px[0] = srgb_to_linear_scalar(px[0]);
        px[1] = srgb_to_linear_scalar(px[1]);
        px[2] = srgb_to_linear_scalar(px[2]);
    }
}

void apply_color_matrix_3x3(f32* data, i32 pixel_count, const f32* matrix) {
    if (pixel_count <= 0) return;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2 || path == SimdPath::AVX2) {
        __m128 col0 = _mm_setr_ps(matrix[0], matrix[3], matrix[6], 0.0f);
        __m128 col1 = _mm_setr_ps(matrix[1], matrix[4], matrix[7], 0.0f);
        __m128 col2 = _mm_setr_ps(matrix[2], matrix[5], matrix[8], 0.0f);

        for (i32 i = 0; i < pixel_count; ++i) {
            f32* px = data + i * 4;
            f32 alpha = px[3];
            __m128 rgb = _mm_loadu_ps(px);

            __m128 r = _mm_shuffle_ps(rgb, rgb, _MM_SHUFFLE(0,0,0,0));
            __m128 g = _mm_shuffle_ps(rgb, rgb, _MM_SHUFFLE(1,1,1,1));
            __m128 b = _mm_shuffle_ps(rgb, rgb, _MM_SHUFFLE(2,2,2,2));

            __m128 result = _mm_add_ps(
                _mm_add_ps(_mm_mul_ps(r, col0), _mm_mul_ps(g, col1)),
                _mm_mul_ps(b, col2));

            _mm_storeu_ps(px, result);
            px[3] = alpha;
        }
        return;
    }
#endif
    for (i32 i = 0; i < pixel_count; ++i) {
        f32* px = data + i * 4;
        f32 r = px[0], g = px[1], b = px[2];
        px[0] = matrix[0]*r + matrix[1]*g + matrix[2]*b;
        px[1] = matrix[3]*r + matrix[4]*g + matrix[5]*b;
        px[2] = matrix[6]*r + matrix[7]*g + matrix[8]*b;
    }
}

void rgb_to_hsv(f32* data, i32 pixel_count) {
    if (pixel_count <= 0) return;

    for (i32 i = 0; i < pixel_count; ++i) {
        f32* px = data + i * 4;
        f32 r = px[0], g = px[1], b = px[2];

        f32 cmax = std::max({r, g, b});
        f32 cmin = std::min({r, g, b});
        f32 delta = cmax - cmin;

        f32 v = cmax;
        f32 s = (cmax > 1e-6f) ? (delta / cmax) : 0.0f;

        f32 h = 0.0f;
        if (delta > 1e-6f) {
            if (cmax == r) {
                h = (g - b) / delta;
                if (h < 0.0f) h += 6.0f;
            } else if (cmax == g) {
                h = 2.0f + (b - r) / delta;
            } else {
                h = 4.0f + (r - g) / delta;
            }
            h /= 6.0f;
        }

        px[0] = h;
        px[1] = s;
        px[2] = v;
    }
}

void hsv_to_rgb(f32* data, i32 pixel_count) {
    if (pixel_count <= 0) return;

    for (i32 i = 0; i < pixel_count; ++i) {
        f32* px = data + i * 4;
        f32 h = px[0], s = px[1], v = px[2];

        if (s <= 1e-6f) {
            px[0] = px[1] = px[2] = v;
            continue;
        }

        f32 h6 = h * 6.0f;
        if (h6 >= 6.0f) h6 -= 6.0f;
        i32 sector = static_cast<i32>(h6);
        f32 f = h6 - static_cast<f32>(sector);

        f32 p = v * (1.0f - s);
        f32 q = v * (1.0f - s * f);
        f32 t = v * (1.0f - s * (1.0f - f));

        switch (sector) {
            case 0: px[0] = v; px[1] = t; px[2] = p; break;
            case 1: px[0] = q; px[1] = v; px[2] = p; break;
            case 2: px[0] = p; px[1] = v; px[2] = t; break;
            case 3: px[0] = p; px[1] = q; px[2] = v; break;
            case 4: px[0] = t; px[1] = p; px[2] = v; break;
            default: px[0] = v; px[1] = p; px[2] = q; break;
        }
    }
}

} // namespace hola::simd

