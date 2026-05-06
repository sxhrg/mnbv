#include "hola/simd/image_ops.h"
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

// ---- premultiply_alpha_u8 ----

void premultiply_alpha_u8(u8* data, i32 pixel_count) {
    if (pixel_count <= 0) return;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2 || path == SimdPath::AVX2) {
        __m128i zero = _mm_setzero_si128();
        __m128i v128 = _mm_set1_epi16(128);
        i32 i = 0;
        for (; i + 2 <= pixel_count; i += 2) {
            u8* px = data + i * 4;
            // Load 2 pixels (8 bytes)
            __m128i p8 = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(px));
            __m128i p16 = _mm_unpacklo_epi8(p8, zero);
            // Extract alpha for each pixel and broadcast
            __m128i a0 = _mm_shufflelo_epi16(p16, _MM_SHUFFLE(3,3,3,3));
            __m128i a = _mm_shufflehi_epi16(a0, _MM_SHUFFLE(3,3,3,3));
            // result = (channel * alpha + 128) / 255 ~= (channel * alpha + 128 + ((channel * alpha + 128) >> 8)) >> 8
            __m128i prod = _mm_add_epi16(_mm_mullo_epi16(p16, a), v128);
            __m128i result = _mm_srli_epi16(_mm_add_epi16(prod, _mm_srli_epi16(prod, 8)), 8);
            // Restore original alpha
            // Mask: keep computed RGB, restore original A
            __m128i alpha_mask = _mm_set_epi16(
                static_cast<i16>(0xFFFFu), 0, 0, 0,
                static_cast<i16>(0xFFFFu), 0, 0, 0);
            result = _mm_or_si128(
                _mm_andnot_si128(alpha_mask, result),
                _mm_and_si128(alpha_mask, p16));
            __m128i r8 = _mm_packus_epi16(result, zero);
            _mm_storel_epi64(reinterpret_cast<__m128i*>(px), r8);
        }
        for (; i < pixel_count; ++i) {
            u8* px = data + i * 4;
            u16 a = px[3];
            px[0] = static_cast<u8>((static_cast<u16>(px[0]) * a + 128) / 255);
            px[1] = static_cast<u8>((static_cast<u16>(px[1]) * a + 128) / 255);
            px[2] = static_cast<u8>((static_cast<u16>(px[2]) * a + 128) / 255);
        }
        return;
    }
#endif
    for (i32 i = 0; i < pixel_count; ++i) {
        u8* px = data + i * 4;
        u16 a = px[3];
        px[0] = static_cast<u8>((static_cast<u16>(px[0]) * a + 128) / 255);
        px[1] = static_cast<u8>((static_cast<u16>(px[1]) * a + 128) / 255);
        px[2] = static_cast<u8>((static_cast<u16>(px[2]) * a + 128) / 255);
    }
}

// ---- unpremultiply_alpha_u8 ----

void unpremultiply_alpha_u8(u8* data, i32 pixel_count) {
    if (pixel_count <= 0) return;
    // Build a lookup table: for each alpha, store 255.0f / alpha
    // This is inherently hard to SIMD due to the division, so we use a LUT approach
    f32 inv_table[256];
    inv_table[0] = 0.0f;
    for (i32 a = 1; a < 256; ++a)
        inv_table[a] = 255.0f / static_cast<f32>(a);

    for (i32 i = 0; i < pixel_count; ++i) {
        u8* px = data + i * 4;
        u8 a = px[3];
        if (a == 0) {
            px[0] = px[1] = px[2] = 0;
        } else if (a == 255) {
            // already correct
        } else {
            f32 inv = inv_table[a];
            px[0] = static_cast<u8>(std::min(255.0f, static_cast<f32>(px[0]) * inv + 0.5f));
            px[1] = static_cast<u8>(std::min(255.0f, static_cast<f32>(px[1]) * inv + 0.5f));
            px[2] = static_cast<u8>(std::min(255.0f, static_cast<f32>(px[2]) * inv + 0.5f));
        }
    }
}

// ---- convert_rgba_to_bgra ----

void convert_rgba_to_bgra(u8* dst, const u8* src, i32 pixel_count) {
    if (pixel_count <= 0) return;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_AVX2
    if (path == SimdPath::AVX2) {
        const __m256i shuf = _mm256_setr_epi8(
            2,1,0,3, 6,5,4,7, 10,9,8,11, 14,13,12,15,
            2,1,0,3, 6,5,4,7, 10,9,8,11, 14,13,12,15
        );
        i32 i = 0;
        for (; i + 8 <= pixel_count; i += 8) {
            __m256i v = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(src + i * 4));
            v = _mm256_shuffle_epi8(v, shuf);
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(dst + i * 4), v);
        }
        for (; i < pixel_count; ++i) {
            i32 off = i * 4;
            dst[off + 0] = src[off + 2];
            dst[off + 1] = src[off + 1];
            dst[off + 2] = src[off + 0];
            dst[off + 3] = src[off + 3];
        }
        return;
    }
#endif
#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2) {
        __m128i mask_rb = _mm_set1_epi32(0x00FF00FF);
        i32 i = 0;
        for (; i + 4 <= pixel_count; i += 4) {
            __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(src + i * 4));
            __m128i rb = _mm_and_si128(v, mask_rb);
            __m128i rb_swapped = _mm_or_si128(_mm_slli_epi32(rb, 16), _mm_srli_epi32(rb, 16));
            __m128i ga = _mm_andnot_si128(mask_rb, v);
            _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + i * 4),
                             _mm_or_si128(ga, rb_swapped));
        }
        for (; i < pixel_count; ++i) {
            i32 off = i * 4;
            dst[off + 0] = src[off + 2];
            dst[off + 1] = src[off + 1];
            dst[off + 2] = src[off + 0];
            dst[off + 3] = src[off + 3];
        }
        return;
    }
#endif
    for (i32 i = 0; i < pixel_count; ++i) {
        i32 off = i * 4;
        dst[off + 0] = src[off + 2];
        dst[off + 1] = src[off + 1];
        dst[off + 2] = src[off + 0];
        dst[off + 3] = src[off + 3];
    }
}

// ---- blend_normal_f32 ----

void blend_normal_f32(f32* dst, const f32* src, i32 pixel_count) {
    if (pixel_count <= 0) return;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2 || path == SimdPath::AVX2) {
        __m128 one = _mm_set1_ps(1.0f);
        for (i32 i = 0; i < pixel_count; ++i) {
            const f32* sp = src + i * 4;
            f32* dp = dst + i * 4;
            __m128 s = _mm_loadu_ps(sp);
            __m128 d = _mm_loadu_ps(dp);
            // src_alpha is sp[3], broadcast it
            __m128 sa = _mm_shuffle_ps(s, s, _MM_SHUFFLE(3,3,3,3));
            __m128 inv_sa = _mm_sub_ps(one, sa);
            // dst = src + dst * (1 - src_alpha)
            __m128 result = _mm_add_ps(s, _mm_mul_ps(d, inv_sa));
            _mm_storeu_ps(dp, result);
        }
        return;
    }
#endif
    for (i32 i = 0; i < pixel_count; ++i) {
        const f32* sp = src + i * 4;
        f32* dp = dst + i * 4;
        f32 sa = sp[3];
        f32 inv_sa = 1.0f - sa;
        dp[0] = sp[0] + dp[0] * inv_sa;
        dp[1] = sp[1] + dp[1] * inv_sa;
        dp[2] = sp[2] + dp[2] * inv_sa;
        dp[3] = sp[3] + dp[3] * inv_sa;
    }
}

// ---- apply_lut_1d ----

void apply_lut_1d(f32* data, i32 pixel_count, const f32* lut, i32 lut_size) {
    if (pixel_count <= 0 || lut_size < 2) return;
    f32 scale = static_cast<f32>(lut_size - 1);
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2 || path == SimdPath::AVX2) {
        __m128 vscale = _mm_set1_ps(scale);
        __m128 vzero = _mm_setzero_ps();
        __m128 vmax = _mm_set1_ps(scale);
        for (i32 i = 0; i < pixel_count; ++i) {
            f32* px = data + i * 4;
            f32 alpha = px[3];
            // Load RGB, clamp to [0,1], scale to LUT range
            __m128 v = _mm_loadu_ps(px);
            v = _mm_max_ps(v, vzero);
            v = _mm_min_ps(v, _mm_set1_ps(1.0f));
            v = _mm_mul_ps(v, vscale);
            // Clamp to valid LUT range
            v = _mm_max_ps(v, vzero);
            v = _mm_min_ps(v, vmax);
            // Extract and interpolate per channel
            alignas(16) f32 indices[4];
            _mm_store_ps(indices, v);
            for (i32 c = 0; c < 3; ++c) {
                f32 idx = indices[c];
                i32 lo = static_cast<i32>(idx);
                i32 hi = std::min(lo + 1, lut_size - 1);
                f32 frac = idx - static_cast<f32>(lo);
                px[c] = lut[lo] * (1.0f - frac) + lut[hi] * frac;
            }
            px[3] = alpha;
        }
        return;
    }
#endif
    for (i32 i = 0; i < pixel_count; ++i) {
        f32* px = data + i * 4;
        for (i32 c = 0; c < 3; ++c) {
            f32 val = std::max(0.0f, std::min(1.0f, px[c]));
            f32 idx = val * scale;
            i32 lo = static_cast<i32>(idx);
            i32 hi = std::min(lo + 1, lut_size - 1);
            f32 frac = idx - static_cast<f32>(lo);
            px[c] = lut[lo] * (1.0f - frac) + lut[hi] * frac;
        }
    }
}

} // namespace hola::simd
