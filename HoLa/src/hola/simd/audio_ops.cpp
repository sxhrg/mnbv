#include "hola/simd/audio_ops.h"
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

} // anonymous namespace

// ---- mix_stereo ----

void mix_stereo(f32* dst, const f32* src, i32 frame_count, f32 gain_l, f32 gain_r) {
    if (frame_count <= 0) return;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_AVX2
    if (path == SimdPath::AVX2) {
        // Interleaved stereo: L R L R L R L R -> 4 frames = 8 floats
        __m256 vgain = _mm256_setr_ps(gain_l, gain_r, gain_l, gain_r,
                                       gain_l, gain_r, gain_l, gain_r);
        i32 i = 0;
        for (; i + 4 <= frame_count; i += 4) {
            i32 off = i * 2;
            __m256 s = _mm256_loadu_ps(src + off);
            __m256 d = _mm256_loadu_ps(dst + off);
            _mm256_storeu_ps(dst + off, _mm256_add_ps(d, _mm256_mul_ps(s, vgain)));
        }
        for (; i < frame_count; ++i) {
            i32 off = i * 2;
            dst[off]     += src[off]     * gain_l;
            dst[off + 1] += src[off + 1] * gain_r;
        }
        return;
    }
#endif
#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2) {
        // 2 frames = 4 floats: L R L R
        __m128 vgain = _mm_setr_ps(gain_l, gain_r, gain_l, gain_r);
        i32 i = 0;
        for (; i + 2 <= frame_count; i += 2) {
            i32 off = i * 2;
            __m128 s = _mm_loadu_ps(src + off);
            __m128 d = _mm_loadu_ps(dst + off);
            _mm_storeu_ps(dst + off, _mm_add_ps(d, _mm_mul_ps(s, vgain)));
        }
        for (; i < frame_count; ++i) {
            i32 off = i * 2;
            dst[off]     += src[off]     * gain_l;
            dst[off + 1] += src[off + 1] * gain_r;
        }
        return;
    }
#endif
    for (i32 i = 0; i < frame_count; ++i) {
        i32 off = i * 2;
        dst[off]     += src[off]     * gain_l;
        dst[off + 1] += src[off + 1] * gain_r;
    }
}

// ---- apply_gain_ramp ----

void apply_gain_ramp(f32* data, i32 sample_count, f32 gain_start, f32 gain_end) {
    if (sample_count <= 0) return;
    if (sample_count == 1) {
        data[0] *= gain_start;
        return;
    }
    f32 step = (gain_end - gain_start) / static_cast<f32>(sample_count - 1);
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_AVX2
    if (path == SimdPath::AVX2) {
        __m256 vgain = _mm256_setr_ps(
            gain_start,
            gain_start + step,
            gain_start + step * 2.0f,
            gain_start + step * 3.0f,
            gain_start + step * 4.0f,
            gain_start + step * 5.0f,
            gain_start + step * 6.0f,
            gain_start + step * 7.0f);
        __m256 vstep8 = _mm256_set1_ps(step * 8.0f);
        i32 i = 0;
        for (; i + 8 <= sample_count; i += 8) {
            __m256 v = _mm256_loadu_ps(data + i);
            _mm256_storeu_ps(data + i, _mm256_mul_ps(v, vgain));
            vgain = _mm256_add_ps(vgain, vstep8);
        }
        for (; i < sample_count; ++i) {
            f32 g = gain_start + step * static_cast<f32>(i);
            data[i] *= g;
        }
        return;
    }
#endif
#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2) {
        __m128 vgain = _mm_setr_ps(
            gain_start,
            gain_start + step,
            gain_start + step * 2.0f,
            gain_start + step * 3.0f);
        __m128 vstep4 = _mm_set1_ps(step * 4.0f);
        i32 i = 0;
        for (; i + 4 <= sample_count; i += 4) {
            __m128 v = _mm_loadu_ps(data + i);
            _mm_storeu_ps(data + i, _mm_mul_ps(v, vgain));
            vgain = _mm_add_ps(vgain, vstep4);
        }
        for (; i < sample_count; ++i) {
            f32 g = gain_start + step * static_cast<f32>(i);
            data[i] *= g;
        }
        return;
    }
#endif
    for (i32 i = 0; i < sample_count; ++i) {
        f32 g = gain_start + step * static_cast<f32>(i);
        data[i] *= g;
    }
}

// ---- interleave_channels ----

void interleave_channels(f32* dst, const f32* left, const f32* right, i32 frame_count) {
    if (frame_count <= 0) return;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2 || path == SimdPath::AVX2) {
        i32 i = 0;
        for (; i + 4 <= frame_count; i += 4) {
            __m128 l = _mm_loadu_ps(left + i);
            __m128 r = _mm_loadu_ps(right + i);
            __m128 lo = _mm_unpacklo_ps(l, r); // L0 R0 L1 R1
            __m128 hi = _mm_unpackhi_ps(l, r); // L2 R2 L3 R3
            _mm_storeu_ps(dst + i * 2, lo);
            _mm_storeu_ps(dst + i * 2 + 4, hi);
        }
        for (; i < frame_count; ++i) {
            dst[i * 2]     = left[i];
            dst[i * 2 + 1] = right[i];
        }
        return;
    }
#endif
    for (i32 i = 0; i < frame_count; ++i) {
        dst[i * 2]     = left[i];
        dst[i * 2 + 1] = right[i];
    }
}

// ---- deinterleave_channels ----

void deinterleave_channels(f32* left, f32* right, const f32* src, i32 frame_count) {
    if (frame_count <= 0) return;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2 || path == SimdPath::AVX2) {
        i32 i = 0;
        for (; i + 4 <= frame_count; i += 4) {
            __m128 v0 = _mm_loadu_ps(src + i * 2);     // L0 R0 L1 R1
            __m128 v1 = _mm_loadu_ps(src + i * 2 + 4); // L2 R2 L3 R3
            __m128 l = _mm_shuffle_ps(v0, v1, _MM_SHUFFLE(2,0,2,0));
            __m128 r = _mm_shuffle_ps(v0, v1, _MM_SHUFFLE(3,1,3,1));
            _mm_storeu_ps(left + i, l);
            _mm_storeu_ps(right + i, r);
        }
        for (; i < frame_count; ++i) {
            left[i]  = src[i * 2];
            right[i] = src[i * 2 + 1];
        }
        return;
    }
#endif
    for (i32 i = 0; i < frame_count; ++i) {
        left[i]  = src[i * 2];
        right[i] = src[i * 2 + 1];
    }
}

// ---- peak_sample ----

f32 peak_sample(const f32* data, i32 sample_count) {
    if (sample_count <= 0) return 0.0f;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_AVX2
    if (path == SimdPath::AVX2) {
        __m256 sign_mask = _mm256_castsi256_ps(_mm256_set1_epi32(0x7FFFFFFF));
        __m256 vmax = _mm256_setzero_ps();
        i32 i = 0;
        for (; i + 8 <= sample_count; i += 8) {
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
        for (; i < sample_count; ++i)
            result = std::max(result, std::fabs(data[i]));
        return result;
    }
#endif
#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2) {
        __m128 sign_mask = _mm_castsi128_ps(_mm_set1_epi32(0x7FFFFFFF));
        __m128 vmax = _mm_setzero_ps();
        i32 i = 0;
        for (; i + 4 <= sample_count; i += 4) {
            __m128 v = _mm_loadu_ps(data + i);
            v = _mm_and_ps(v, sign_mask);
            vmax = _mm_max_ps(vmax, v);
        }
        __m128 s = vmax;
        s = _mm_max_ps(s, _mm_movehl_ps(s, s));
        s = _mm_max_ss(s, _mm_shuffle_ps(s, s, 1));
        f32 result = _mm_cvtss_f32(s);
        for (; i < sample_count; ++i)
            result = std::max(result, std::fabs(data[i]));
        return result;
    }
#endif
    f32 peak = 0.0f;
    for (i32 i = 0; i < sample_count; ++i)
        peak = std::max(peak, std::fabs(data[i]));
    return peak;
}

// ---- rms_level ----

f32 rms_level(const f32* data, i32 sample_count) {
    if (sample_count <= 0) return 0.0f;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_AVX2
    if (path == SimdPath::AVX2) {
        __m256 sum = _mm256_setzero_ps();
        i32 i = 0;
        for (; i + 8 <= sample_count; i += 8) {
            __m256 v = _mm256_loadu_ps(data + i);
            sum = _mm256_add_ps(sum, _mm256_mul_ps(v, v));
        }
        __m128 lo = _mm256_castps256_ps128(sum);
        __m128 hi = _mm256_extractf128_ps(sum, 1);
        __m128 s = _mm_add_ps(lo, hi);
        s = _mm_add_ps(s, _mm_movehl_ps(s, s));
        s = _mm_add_ss(s, _mm_shuffle_ps(s, s, 1));
        f32 sq_sum = _mm_cvtss_f32(s);
        for (; i < sample_count; ++i)
            sq_sum += data[i] * data[i];
        return std::sqrt(sq_sum / static_cast<f32>(sample_count));
    }
#endif
#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2) {
        __m128 sum = _mm_setzero_ps();
        i32 i = 0;
        for (; i + 4 <= sample_count; i += 4) {
            __m128 v = _mm_loadu_ps(data + i);
            sum = _mm_add_ps(sum, _mm_mul_ps(v, v));
        }
        __m128 s = sum;
        s = _mm_add_ps(s, _mm_movehl_ps(s, s));
        s = _mm_add_ss(s, _mm_shuffle_ps(s, s, 1));
        f32 sq_sum = _mm_cvtss_f32(s);
        for (; i < sample_count; ++i)
            sq_sum += data[i] * data[i];
        return std::sqrt(sq_sum / static_cast<f32>(sample_count));
    }
#endif
    f32 sq_sum = 0.0f;
    for (i32 i = 0; i < sample_count; ++i)
        sq_sum += data[i] * data[i];
    return std::sqrt(sq_sum / static_cast<f32>(sample_count));
}

} // namespace hola::simd
