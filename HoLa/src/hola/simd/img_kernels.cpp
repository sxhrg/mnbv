#include "hola/simd/img_kernels.h"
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

// ---- convert_rgba8_to_f32 ----

void convert_rgba8_to_f32(f32* dst, const u8* src, i32 pixel_count) {
    if (pixel_count <= 0) return;
    constexpr f32 inv255 = 1.0f / 255.0f;
    i32 total = pixel_count * 4;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_AVX2
    if (path == SimdPath::AVX2) {
        __m256 scale = _mm256_set1_ps(inv255);
        i32 i = 0;
        for (; i + 8 <= total; i += 8) {
            __m128i bytes = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(src + i));
            __m128i words = _mm_unpacklo_epi8(bytes, _mm_setzero_si128());
            __m128i lo32 = _mm_unpacklo_epi16(words, _mm_setzero_si128());
            __m128i hi32 = _mm_unpackhi_epi16(words, _mm_setzero_si128());
            __m256i ints = _mm256_set_m128i(hi32, lo32);
            __m256 floats = _mm256_cvtepi32_ps(ints);
            _mm256_storeu_ps(dst + i, _mm256_mul_ps(floats, scale));
        }
        for (; i < total; ++i)
            dst[i] = static_cast<f32>(src[i]) * inv255;
        return;
    }
#endif
#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2) {
        __m128 scale = _mm_set1_ps(inv255);
        i32 i = 0;
        for (; i + 4 <= total; i += 4) {
            u32 val;
            std::memcpy(&val, src + i, 4);
            __m128i bytes = _mm_cvtsi32_si128(static_cast<i32>(val));
            __m128i words = _mm_unpacklo_epi8(bytes, _mm_setzero_si128());
            __m128i dwords = _mm_unpacklo_epi16(words, _mm_setzero_si128());
            __m128 floats = _mm_cvtepi32_ps(dwords);
            _mm_storeu_ps(dst + i, _mm_mul_ps(floats, scale));
        }
        for (; i < total; ++i)
            dst[i] = static_cast<f32>(src[i]) * inv255;
        return;
    }
#endif
    for (i32 i = 0; i < total; ++i)
        dst[i] = static_cast<f32>(src[i]) * inv255;
}

// ---- convert_f32_to_rgba8 ----

void convert_f32_to_rgba8(u8* dst, const f32* src, i32 pixel_count) {
    if (pixel_count <= 0) return;
    i32 total = pixel_count * 4;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_AVX2
    if (path == SimdPath::AVX2) {
        __m256 v255 = _mm256_set1_ps(255.0f);
        __m256 vmin = _mm256_setzero_ps();
        __m256 half = _mm256_set1_ps(0.5f);
        i32 i = 0;
        for (; i + 8 <= total; i += 8) {
            __m256 v = _mm256_loadu_ps(src + i);
            v = _mm256_mul_ps(v, v255);
            v = _mm256_max_ps(v, vmin);
            v = _mm256_min_ps(v, v255);
            v = _mm256_add_ps(v, half);
            __m256i vi = _mm256_cvttps_epi32(v);
            __m128i lo = _mm256_castsi256_si128(vi);
            __m128i hi = _mm256_extracti128_si256(vi, 1);
            __m128i packed16 = _mm_packs_epi32(lo, hi);
            __m128i packed8 = _mm_packus_epi16(packed16, packed16);
            _mm_storel_epi64(reinterpret_cast<__m128i*>(dst + i), packed8);
        }
        for (; i < total; ++i) {
            f32 v = src[i] * 255.0f;
            v = std::max(0.0f, std::min(255.0f, v));
            dst[i] = static_cast<u8>(v + 0.5f);
        }
        return;
    }
#endif
#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2) {
        __m128 v255 = _mm_set1_ps(255.0f);
        __m128 vmin = _mm_setzero_ps();
        __m128 half = _mm_set1_ps(0.5f);
        i32 i = 0;
        for (; i + 4 <= total; i += 4) {
            __m128 v = _mm_loadu_ps(src + i);
            v = _mm_mul_ps(v, v255);
            v = _mm_max_ps(v, vmin);
            v = _mm_min_ps(v, v255);
            v = _mm_add_ps(v, half);
            __m128i vi = _mm_cvttps_epi32(v);
            __m128i packed16 = _mm_packs_epi32(vi, vi);
            __m128i packed8 = _mm_packus_epi16(packed16, packed16);
            u32 val = static_cast<u32>(_mm_cvtsi128_si32(packed8));
            std::memcpy(dst + i, &val, 4);
        }
        for (; i < total; ++i) {
            f32 v = src[i] * 255.0f;
            v = std::max(0.0f, std::min(255.0f, v));
            dst[i] = static_cast<u8>(v + 0.5f);
        }
        return;
    }
#endif
    for (i32 i = 0; i < total; ++i) {
        f32 v = src[i] * 255.0f;
        v = std::max(0.0f, std::min(255.0f, v));
        dst[i] = static_cast<u8>(v + 0.5f);
    }
}

// ---- convert_bgra8_to_rgba8 ----

void convert_bgra8_to_rgba8(u8* dst, const u8* src, i32 pixel_count) {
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
            _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + i * 4), _mm_or_si128(ga, rb_swapped));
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

// ---- blend_over_rgba8 ----

void blend_over_rgba8(u8* dst, const u8* src, i32 pixel_count) {
    if (pixel_count <= 0) return;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2 || path == SimdPath::AVX2) {
        __m128i zero = _mm_setzero_si128();
        __m128i v255 = _mm_set1_epi16(255);
        __m128i v127 = _mm_set1_epi16(127);
        i32 i = 0;
        for (; i + 2 <= pixel_count; i += 2) {
            __m128i s8 = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(src + i * 4));
            __m128i d8 = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(dst + i * 4));
            __m128i s16 = _mm_unpacklo_epi8(s8, zero);
            __m128i d16 = _mm_unpacklo_epi8(d8, zero);
            __m128i sa0 = _mm_shufflelo_epi16(s16, _MM_SHUFFLE(3,3,3,3));
            __m128i sa = _mm_shufflehi_epi16(sa0, _MM_SHUFFLE(3,3,3,3));
            __m128i inv_a = _mm_sub_epi16(v255, sa);
            __m128i prod = _mm_add_epi16(_mm_mullo_epi16(d16, inv_a), v127);
            __m128i approx = _mm_srli_epi16(_mm_add_epi16(prod, _mm_srli_epi16(prod, 8)), 8);
            __m128i result16 = _mm_add_epi16(s16, approx);
            __m128i result8 = _mm_packus_epi16(result16, zero);
            _mm_storel_epi64(reinterpret_cast<__m128i*>(dst + i * 4), result8);
        }
        for (; i < pixel_count; ++i) {
            i32 off = i * 4;
            u8 sa = src[off + 3];
            u16 inv_a = 255 - sa;
            for (i32 c = 0; c < 4; ++c) {
                u16 d = dst[off + c];
                dst[off + c] = static_cast<u8>(src[off + c] + ((d * inv_a + 127) / 255));
            }
        }
        return;
    }
#endif
    for (i32 i = 0; i < pixel_count; ++i) {
        i32 off = i * 4;
        u8 sa = src[off + 3];
        u16 inv_a = 255 - sa;
        for (i32 c = 0; c < 4; ++c) {
            u16 d = dst[off + c];
            dst[off + c] = static_cast<u8>(src[off + c] + ((d * inv_a + 127) / 255));
        }
    }
}

// ---- blend_over_rgba8_opacity ----

void blend_over_rgba8_opacity(u8* dst, const u8* src, i32 pixel_count, u8 opacity) {
    if (pixel_count <= 0) return;
    if (opacity == 0) return;
    if (opacity == 255) { blend_over_rgba8(dst, src, pixel_count); return; }

    for (i32 i = 0; i < pixel_count; ++i) {
        i32 off = i * 4;
        u8 sr = static_cast<u8>((static_cast<u16>(src[off + 0]) * opacity + 127) / 255);
        u8 sg = static_cast<u8>((static_cast<u16>(src[off + 1]) * opacity + 127) / 255);
        u8 sb = static_cast<u8>((static_cast<u16>(src[off + 2]) * opacity + 127) / 255);
        u8 sa = static_cast<u8>((static_cast<u16>(src[off + 3]) * opacity + 127) / 255);
        u16 inv_a = 255 - sa;
        dst[off + 0] = static_cast<u8>(sr + ((static_cast<u16>(dst[off + 0]) * inv_a + 127) / 255));
        dst[off + 1] = static_cast<u8>(sg + ((static_cast<u16>(dst[off + 1]) * inv_a + 127) / 255));
        dst[off + 2] = static_cast<u8>(sb + ((static_cast<u16>(dst[off + 2]) * inv_a + 127) / 255));
        dst[off + 3] = static_cast<u8>(sa + ((static_cast<u16>(dst[off + 3]) * inv_a + 127) / 255));
    }
}

// ---- scale_nearest_rgba8 ----

void scale_nearest_rgba8(u8* dst, i32 dst_w, i32 dst_h,
                         const u8* src, i32 src_w, i32 src_h) {
    if (dst_w <= 0 || dst_h <= 0 || src_w <= 0 || src_h <= 0) return;

    for (i32 y = 0; y < dst_h; ++y) {
        i32 sy = y * src_h / dst_h;
        if (sy >= src_h) sy = src_h - 1;
        const u8* src_row = src + static_cast<i64>(sy) * src_w * 4;
        u8* dst_row = dst + static_cast<i64>(y) * dst_w * 4;
        for (i32 x = 0; x < dst_w; ++x) {
            i32 sx = x * src_w / dst_w;
            if (sx >= src_w) sx = src_w - 1;
            std::memcpy(dst_row + x * 4, src_row + sx * 4, 4);
        }
    }
}

// ---- box_blur_h_f32 ----

void box_blur_h_f32(f32* dst, const f32* src, i32 width, i32 height, i32 radius) {
    if (width <= 0 || height <= 0 || radius <= 0) return;
    i32 d = radius * 2 + 1;
    f32 inv_d = 1.0f / static_cast<f32>(d);

    auto sample = [&](i32 x, i32 y, i32 c) -> f32 {
        x = std::max(0, std::min(width - 1, x));
        return src[static_cast<i64>(y) * width * 4 + x * 4 + c];
    };

    for (i32 y = 0; y < height; ++y) {
        f32* dp = dst + static_cast<i64>(y) * width * 4;
        for (i32 c = 0; c < 4; ++c) {
            f32 sum = 0.0f;
            for (i32 i = -radius; i <= radius; ++i)
                sum += sample(i, y, c);
            dp[0 * 4 + c] = sum * inv_d;
            for (i32 x = 1; x < width; ++x) {
                sum += sample(x + radius, y, c);
                sum -= sample(x - radius - 1, y, c);
                dp[x * 4 + c] = sum * inv_d;
            }
        }
    }
}

// ---- box_blur_v_f32 ----

void box_blur_v_f32(f32* dst, const f32* src, i32 width, i32 height, i32 radius) {
    if (width <= 0 || height <= 0 || radius <= 0) return;
    i32 d = radius * 2 + 1;
    f32 inv_d = 1.0f / static_cast<f32>(d);

    auto sample = [&](i32 x, i32 y, i32 c) -> f32 {
        y = std::max(0, std::min(height - 1, y));
        return src[static_cast<i64>(y) * width * 4 + x * 4 + c];
    };

    for (i32 x = 0; x < width; ++x) {
        for (i32 c = 0; c < 4; ++c) {
            f32 sum = 0.0f;
            for (i32 i = -radius; i <= radius; ++i)
                sum += sample(x, i, c);
            dst[0 * width * 4 + x * 4 + c] = sum * inv_d;
            for (i32 y = 1; y < height; ++y) {
                sum += sample(x, y + radius, c);
                sum -= sample(x, y - radius - 1, c);
                dst[static_cast<i64>(y) * width * 4 + x * 4 + c] = sum * inv_d;
            }
        }
    }
}

// ---- adjust_brightness_contrast_f32 ----

void adjust_brightness_contrast_f32(f32* data, i32 pixel_count, f32 brightness, f32 contrast) {
    if (pixel_count <= 0) return;
    f32 bias = 0.5f - 0.5f * contrast + brightness;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_AVX2
    if (path == SimdPath::AVX2) {
        __m256 vc = _mm256_set1_ps(contrast);
        __m256 vb = _mm256_set1_ps(bias);
        for (i32 i = 0; i < pixel_count; ++i) {
            f32* px = data + i * 4;
            f32 alpha = px[3];
            // Process 4 floats (1 pixel) with lower 128 of AVX reg
            __m128 v = _mm_loadu_ps(px);
            __m128 vc128 = _mm_set1_ps(contrast);
            __m128 vb128 = _mm_set1_ps(bias);
            v = _mm_add_ps(_mm_mul_ps(v, vc128), vb128);
            _mm_storeu_ps(px, v);
            px[3] = alpha;
        }
        return;
    }
#endif
#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2) {
        __m128 vc = _mm_set1_ps(contrast);
        __m128 vb = _mm_set1_ps(bias);
        for (i32 i = 0; i < pixel_count; ++i) {
            f32* px = data + i * 4;
            f32 alpha = px[3];
            __m128 v = _mm_loadu_ps(px);
            v = _mm_add_ps(_mm_mul_ps(v, vc), vb);
            _mm_storeu_ps(px, v);
            px[3] = alpha;
        }
        return;
    }
#endif
    for (i32 i = 0; i < pixel_count; ++i) {
        f32* px = data + i * 4;
        for (i32 c = 0; c < 3; ++c)
            px[c] = px[c] * contrast + bias;
    }
}

// ---- desaturate_f32 ----

void desaturate_f32(f32* data, i32 pixel_count) {
    if (pixel_count <= 0) return;

    for (i32 i = 0; i < pixel_count; ++i) {
        f32* px = data + i * 4;
        f32 luma = px[0] * 0.2126f + px[1] * 0.7152f + px[2] * 0.0722f;
        px[0] = luma;
        px[1] = luma;
        px[2] = luma;
    }
}

// ---- premultiply_alpha_f32 ----

void premultiply_alpha_f32(f32* data, i32 pixel_count) {
    if (pixel_count <= 0) return;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2 || path == SimdPath::AVX2) {
        for (i32 i = 0; i < pixel_count; ++i) {
            f32* px = data + i * 4;
            f32 a = px[3];
            __m128 v = _mm_loadu_ps(px);
            __m128 va = _mm_set1_ps(a);
            __m128 result = _mm_mul_ps(v, va);
            _mm_storeu_ps(px, result);
            px[3] = a;
        }
        return;
    }
#endif
    for (i32 i = 0; i < pixel_count; ++i) {
        f32* px = data + i * 4;
        f32 a = px[3];
        px[0] *= a;
        px[1] *= a;
        px[2] *= a;
    }
}

// ---- unpremultiply_alpha_f32 ----

void unpremultiply_alpha_f32(f32* data, i32 pixel_count) {
    if (pixel_count <= 0) return;

    for (i32 i = 0; i < pixel_count; ++i) {
        f32* px = data + i * 4;
        f32 a = px[3];
        if (a > 1e-6f) {
            f32 inv = 1.0f / a;
            px[0] *= inv;
            px[1] *= inv;
            px[2] *= inv;
        }
    }
}

} // namespace hola::simd
