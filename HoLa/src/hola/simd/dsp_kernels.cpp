#include "hola/simd/dsp_kernels.h"
#include "hola/simd/cpu_info.h"

#include <algorithm>
#include <cmath>
#include <cstring>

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

} // anonymous namespace

// ---- mix_audio ----

void mix_audio(f32* dst, const f32* src, i32 sample_count, f32 gain) {
    if (sample_count <= 0) return;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_AVX2
    if (path == SimdPath::AVX2) {
        __m256 vg = _mm256_set1_ps(gain);
        i32 i = 0;
        for (; i + 8 <= sample_count; i += 8) {
            __m256 s = _mm256_loadu_ps(src + i);
            __m256 d = _mm256_loadu_ps(dst + i);
            _mm256_storeu_ps(dst + i, _mm256_add_ps(d, _mm256_mul_ps(s, vg)));
        }
        for (; i < sample_count; ++i)
            dst[i] += src[i] * gain;
        return;
    }
#endif
#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2) {
        __m128 vg = _mm_set1_ps(gain);
        i32 i = 0;
        for (; i + 4 <= sample_count; i += 4) {
            __m128 s = _mm_loadu_ps(src + i);
            __m128 d = _mm_loadu_ps(dst + i);
            _mm_storeu_ps(dst + i, _mm_add_ps(d, _mm_mul_ps(s, vg)));
        }
        for (; i < sample_count; ++i)
            dst[i] += src[i] * gain;
        return;
    }
#endif
    for (i32 i = 0; i < sample_count; ++i)
        dst[i] += src[i] * gain;
}

// ---- interleave_stereo ----

void interleave_stereo(f32* dst, const f32* left, const f32* right, i32 sample_count) {
    if (sample_count <= 0) return;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2 || path == SimdPath::AVX2) {
        i32 i = 0;
        for (; i + 4 <= sample_count; i += 4) {
            __m128 l = _mm_loadu_ps(left + i);
            __m128 r = _mm_loadu_ps(right + i);
            // Interleave: L0 R0 L1 R1, L2 R2 L3 R3
            __m128 lo = _mm_unpacklo_ps(l, r);
            __m128 hi = _mm_unpackhi_ps(l, r);
            _mm_storeu_ps(dst + i * 2, lo);
            _mm_storeu_ps(dst + i * 2 + 4, hi);
        }
        for (; i < sample_count; ++i) {
            dst[i * 2]     = left[i];
            dst[i * 2 + 1] = right[i];
        }
        return;
    }
#endif
    for (i32 i = 0; i < sample_count; ++i) {
        dst[i * 2]     = left[i];
        dst[i * 2 + 1] = right[i];
    }
}

// ---- deinterleave_stereo ----

void deinterleave_stereo(f32* left, f32* right, const f32* src, i32 sample_count) {
    if (sample_count <= 0) return;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2 || path == SimdPath::AVX2) {
        i32 i = 0;
        for (; i + 4 <= sample_count; i += 4) {
            // Load 8 interleaved floats: L0 R0 L1 R1 L2 R2 L3 R3
            __m128 v0 = _mm_loadu_ps(src + i * 2);     // L0 R0 L1 R1
            __m128 v1 = _mm_loadu_ps(src + i * 2 + 4); // L2 R2 L3 R3
            // Deinterleave
            __m128 l = _mm_shuffle_ps(v0, v1, _MM_SHUFFLE(2,0,2,0)); // L0 L1 L2 L3
            __m128 r = _mm_shuffle_ps(v0, v1, _MM_SHUFFLE(3,1,3,1)); // R0 R1 R2 R3
            _mm_storeu_ps(left + i, l);
            _mm_storeu_ps(right + i, r);
        }
        for (; i < sample_count; ++i) {
            left[i]  = src[i * 2];
            right[i] = src[i * 2 + 1];
        }
        return;
    }
#endif
    for (i32 i = 0; i < sample_count; ++i) {
        left[i]  = src[i * 2];
        right[i] = src[i * 2 + 1];
    }
}

// ---- biquad_process_block ----

void biquad_process_block(f32* output, const f32* input, i32 count,
                          f64 b0, f64 b1, f64 b2, f64 a1, f64 a2,
                          f64& z1, f64& z2) {
    if (count <= 0) return;
    // Transposed Direct Form II - inherently serial, no SIMD benefit per sample
    // but we avoid per-sample virtual call overhead by processing a block
    f64 s1 = z1, s2 = z2;
    for (i32 i = 0; i < count; ++i) {
        f64 x = static_cast<f64>(input[i]);
        f64 y = b0 * x + s1;
        s1 = b1 * x - a1 * y + s2;
        s2 = b2 * x - a2 * y;
        output[i] = static_cast<f32>(y);
    }
    z1 = s1;
    z2 = s2;
}

// ---- peak_detect ----

f32 peak_detect(const f32* data, i32 count) {
    if (count <= 0) return 0.0f;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_AVX2
    if (path == SimdPath::AVX2) {
        // Absolute value mask: clear sign bit
        __m256 sign_mask = _mm256_castsi256_ps(_mm256_set1_epi32(0x7FFFFFFF));
        __m256 vmax = _mm256_setzero_ps();
        i32 i = 0;
        for (; i + 8 <= count; i += 8) {
            __m256 v = _mm256_loadu_ps(data + i);
            v = _mm256_and_ps(v, sign_mask);
            vmax = _mm256_max_ps(vmax, v);
        }
        __m128 lo = _mm256_castps256_ps128(vmax);
        __m128 hi = _mm256_extractf128_ps(vmax, 1);
        __m128 s = _mm_max_ps(lo, hi);
        s = _mm_max_ps(s, _mm_movehl_ps(s, s));
        s = _mm_max_ss(s, _mm_shuffle_ps(s, s, 1));
        f32 result = _mm_cvtss_f32(s);
        for (; i < count; ++i)
            result = std::max(result, std::fabs(data[i]));
        return result;
    }
#endif
#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2) {
        __m128 sign_mask = _mm_castsi128_ps(_mm_set1_epi32(0x7FFFFFFF));
        __m128 vmax = _mm_setzero_ps();
        i32 i = 0;
        for (; i + 4 <= count; i += 4) {
            __m128 v = _mm_loadu_ps(data + i);
            v = _mm_and_ps(v, sign_mask);
            vmax = _mm_max_ps(vmax, v);
        }
        __m128 s = vmax;
        s = _mm_max_ps(s, _mm_movehl_ps(s, s));
        s = _mm_max_ss(s, _mm_shuffle_ps(s, s, 1));
        f32 result = _mm_cvtss_f32(s);
        for (; i < count; ++i)
            result = std::max(result, std::fabs(data[i]));
        return result;
    }
#endif
    f32 peak = 0.0f;
    for (i32 i = 0; i < count; ++i)
        peak = std::max(peak, std::fabs(data[i]));
    return peak;
}

// ---- rms_calculate ----

f32 rms_calculate(const f32* data, i32 count) {
    if (count <= 0) return 0.0f;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_AVX2
    if (path == SimdPath::AVX2) {
        __m256 sum = _mm256_setzero_ps();
        i32 i = 0;
        for (; i + 8 <= count; i += 8) {
            __m256 v = _mm256_loadu_ps(data + i);
            sum = _mm256_add_ps(sum, _mm256_mul_ps(v, v));
        }
        __m128 lo = _mm256_castps256_ps128(sum);
        __m128 hi = _mm256_extractf128_ps(sum, 1);
        __m128 s = _mm_add_ps(lo, hi);
        s = _mm_add_ps(s, _mm_movehl_ps(s, s));
        s = _mm_add_ss(s, _mm_shuffle_ps(s, s, 1));
        f32 sq_sum = _mm_cvtss_f32(s);
        for (; i < count; ++i)
            sq_sum += data[i] * data[i];
        return std::sqrt(sq_sum / static_cast<f32>(count));
    }
#endif
#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2) {
        __m128 sum = _mm_setzero_ps();
        i32 i = 0;
        for (; i + 4 <= count; i += 4) {
            __m128 v = _mm_loadu_ps(data + i);
            sum = _mm_add_ps(sum, _mm_mul_ps(v, v));
        }
        __m128 s = sum;
        s = _mm_add_ps(s, _mm_movehl_ps(s, s));
        s = _mm_add_ss(s, _mm_shuffle_ps(s, s, 1));
        f32 sq_sum = _mm_cvtss_f32(s);
        for (; i < count; ++i)
            sq_sum += data[i] * data[i];
        return std::sqrt(sq_sum / static_cast<f32>(count));
    }
#endif
    f32 sq_sum = 0.0f;
    for (i32 i = 0; i < count; ++i)
        sq_sum += data[i] * data[i];
    return std::sqrt(sq_sum / static_cast<f32>(count));
}

// ---- resample_linear ----

void resample_linear(f32* dst, i32 dst_count,
                     const f32* src, i32 src_count,
                     f64 ratio) {
    if (dst_count <= 0 || src_count <= 0) return;

    for (i32 i = 0; i < dst_count; ++i) {
        f64 pos = static_cast<f64>(i) * ratio;
        i32 idx = static_cast<i32>(pos);
        f32 frac = static_cast<f32>(pos - idx);
        if (idx >= src_count - 1) {
            dst[i] = src[src_count - 1];
        } else {
            dst[i] = src[idx] * (1.0f - frac) + src[idx + 1] * frac;
        }
    }
}

// ---- apply_window ----

void apply_window(f32* samples, const f32* window, i32 count) {
    if (count <= 0) return;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_AVX2
    if (path == SimdPath::AVX2) {
        i32 i = 0;
        for (; i + 8 <= count; i += 8) {
            __m256 s = _mm256_loadu_ps(samples + i);
            __m256 w = _mm256_loadu_ps(window + i);
            _mm256_storeu_ps(samples + i, _mm256_mul_ps(s, w));
        }
        for (; i < count; ++i)
            samples[i] *= window[i];
        return;
    }
#endif
#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2) {
        i32 i = 0;
        for (; i + 4 <= count; i += 4) {
            __m128 s = _mm_loadu_ps(samples + i);
            __m128 w = _mm_loadu_ps(window + i);
            _mm_storeu_ps(samples + i, _mm_mul_ps(s, w));
        }
        for (; i < count; ++i)
            samples[i] *= window[i];
        return;
    }
#endif
    for (i32 i = 0; i < count; ++i)
        samples[i] *= window[i];
}

// ---- complex_multiply ----

void complex_multiply(f32* dst_re, f32* dst_im,
                      const f32* a_re, const f32* a_im,
                      const f32* b_re, const f32* b_im,
                      i32 count) {
    if (count <= 0) return;
    // (a_re + j*a_im) * (b_re + j*b_im) = (a_re*b_re - a_im*b_im) + j*(a_re*b_im + a_im*b_re)
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_AVX2
    if (path == SimdPath::AVX2) {
        i32 i = 0;
        for (; i + 8 <= count; i += 8) {
            __m256 ar = _mm256_loadu_ps(a_re + i);
            __m256 ai = _mm256_loadu_ps(a_im + i);
            __m256 br = _mm256_loadu_ps(b_re + i);
            __m256 bi = _mm256_loadu_ps(b_im + i);
            _mm256_storeu_ps(dst_re + i, _mm256_sub_ps(_mm256_mul_ps(ar, br), _mm256_mul_ps(ai, bi)));
            _mm256_storeu_ps(dst_im + i, _mm256_add_ps(_mm256_mul_ps(ar, bi), _mm256_mul_ps(ai, br)));
        }
        for (; i < count; ++i) {
            dst_re[i] = a_re[i] * b_re[i] - a_im[i] * b_im[i];
            dst_im[i] = a_re[i] * b_im[i] + a_im[i] * b_re[i];
        }
        return;
    }
#endif
#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2) {
        i32 i = 0;
        for (; i + 4 <= count; i += 4) {
            __m128 ar = _mm_loadu_ps(a_re + i);
            __m128 ai = _mm_loadu_ps(a_im + i);
            __m128 br = _mm_loadu_ps(b_re + i);
            __m128 bi = _mm_loadu_ps(b_im + i);
            _mm_storeu_ps(dst_re + i, _mm_sub_ps(_mm_mul_ps(ar, br), _mm_mul_ps(ai, bi)));
            _mm_storeu_ps(dst_im + i, _mm_add_ps(_mm_mul_ps(ar, bi), _mm_mul_ps(ai, br)));
        }
        for (; i < count; ++i) {
            dst_re[i] = a_re[i] * b_re[i] - a_im[i] * b_im[i];
            dst_im[i] = a_re[i] * b_im[i] + a_im[i] * b_re[i];
        }
        return;
    }
#endif
    for (i32 i = 0; i < count; ++i) {
        dst_re[i] = a_re[i] * b_re[i] - a_im[i] * b_im[i];
        dst_im[i] = a_re[i] * b_im[i] + a_im[i] * b_re[i];
    }
}

} // namespace hola::simd
