#include "hola/simd/batch_ops.h"
#include "hola/simd/cpu_info.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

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

#if defined(__FMA__) || (defined(_MSC_VER) && defined(__AVX2__))
    #define HOLA_HAS_FMA 1
#else
    #define HOLA_HAS_FMA 0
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

// ---- batch_fill ----

void batch_fill(f32* dst, f32 value, i32 count) {
    if (count <= 0) return;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_AVX2
    if (path == SimdPath::AVX2) {
        __m256 v = _mm256_set1_ps(value);
        i32 i = 0;
        for (; i + 8 <= count; i += 8)
            _mm256_storeu_ps(dst + i, v);
        for (; i < count; ++i)
            dst[i] = value;
        return;
    }
#endif
#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2) {
        __m128 v = _mm_set1_ps(value);
        i32 i = 0;
        for (; i + 4 <= count; i += 4)
            _mm_storeu_ps(dst + i, v);
        for (; i < count; ++i)
            dst[i] = value;
        return;
    }
#endif
    for (i32 i = 0; i < count; ++i)
        dst[i] = value;
}

// ---- batch_copy ----

void batch_copy(f32* dst, const f32* src, i32 count) {
    if (count <= 0) return;
    std::memcpy(dst, src, static_cast<size_t>(count) * sizeof(f32));
}

// ---- batch_add ----

void batch_add(f32* dst, const f32* a, const f32* b, i32 count) {
    if (count <= 0) return;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_AVX2
    if (path == SimdPath::AVX2) {
        i32 i = 0;
        for (; i + 8 <= count; i += 8) {
            __m256 va = _mm256_loadu_ps(a + i);
            __m256 vb = _mm256_loadu_ps(b + i);
            _mm256_storeu_ps(dst + i, _mm256_add_ps(va, vb));
        }
        for (; i < count; ++i)
            dst[i] = a[i] + b[i];
        return;
    }
#endif
#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2) {
        i32 i = 0;
        for (; i + 4 <= count; i += 4) {
            __m128 va = _mm_loadu_ps(a + i);
            __m128 vb = _mm_loadu_ps(b + i);
            _mm_storeu_ps(dst + i, _mm_add_ps(va, vb));
        }
        for (; i < count; ++i)
            dst[i] = a[i] + b[i];
        return;
    }
#endif
    for (i32 i = 0; i < count; ++i)
        dst[i] = a[i] + b[i];
}

// ---- batch_mul ----

void batch_mul(f32* dst, const f32* a, const f32* b, i32 count) {
    if (count <= 0) return;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_AVX2
    if (path == SimdPath::AVX2) {
        i32 i = 0;
        for (; i + 8 <= count; i += 8) {
            __m256 va = _mm256_loadu_ps(a + i);
            __m256 vb = _mm256_loadu_ps(b + i);
            _mm256_storeu_ps(dst + i, _mm256_mul_ps(va, vb));
        }
        for (; i < count; ++i)
            dst[i] = a[i] * b[i];
        return;
    }
#endif
#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2) {
        i32 i = 0;
        for (; i + 4 <= count; i += 4) {
            __m128 va = _mm_loadu_ps(a + i);
            __m128 vb = _mm_loadu_ps(b + i);
            _mm_storeu_ps(dst + i, _mm_mul_ps(va, vb));
        }
        for (; i < count; ++i)
            dst[i] = a[i] * b[i];
        return;
    }
#endif
    for (i32 i = 0; i < count; ++i)
        dst[i] = a[i] * b[i];
}

// ---- batch_scale ----

void batch_scale(f32* dst, const f32* src, f32 scale, i32 count) {
    if (count <= 0) return;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_AVX2
    if (path == SimdPath::AVX2) {
        __m256 vs = _mm256_set1_ps(scale);
        i32 i = 0;
        for (; i + 8 <= count; i += 8) {
            __m256 v = _mm256_loadu_ps(src + i);
            _mm256_storeu_ps(dst + i, _mm256_mul_ps(v, vs));
        }
        for (; i < count; ++i)
            dst[i] = src[i] * scale;
        return;
    }
#endif
#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2) {
        __m128 vs = _mm_set1_ps(scale);
        i32 i = 0;
        for (; i + 4 <= count; i += 4) {
            __m128 v = _mm_loadu_ps(src + i);
            _mm_storeu_ps(dst + i, _mm_mul_ps(v, vs));
        }
        for (; i < count; ++i)
            dst[i] = src[i] * scale;
        return;
    }
#endif
    for (i32 i = 0; i < count; ++i)
        dst[i] = src[i] * scale;
}

// ---- batch_fma ----

void batch_fma(f32* dst, const f32* a, const f32* b, const f32* c, i32 count) {
    if (count <= 0) return;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_AVX2 && HOLA_HAS_FMA
    if (path == SimdPath::AVX2 && detect_cpu().fma) {
        i32 i = 0;
        for (; i + 8 <= count; i += 8) {
            __m256 va = _mm256_loadu_ps(a + i);
            __m256 vb = _mm256_loadu_ps(b + i);
            __m256 vc = _mm256_loadu_ps(c + i);
            _mm256_storeu_ps(dst + i, _mm256_fmadd_ps(va, vb, vc));
        }
        for (; i < count; ++i)
            dst[i] = a[i] * b[i] + c[i];
        return;
    }
#endif
#if HOLA_HAS_AVX2
    if (path == SimdPath::AVX2) {
        i32 i = 0;
        for (; i + 8 <= count; i += 8) {
            __m256 va = _mm256_loadu_ps(a + i);
            __m256 vb = _mm256_loadu_ps(b + i);
            __m256 vc = _mm256_loadu_ps(c + i);
            _mm256_storeu_ps(dst + i, _mm256_add_ps(_mm256_mul_ps(va, vb), vc));
        }
        for (; i < count; ++i)
            dst[i] = a[i] * b[i] + c[i];
        return;
    }
#endif
#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2) {
        i32 i = 0;
        for (; i + 4 <= count; i += 4) {
            __m128 va = _mm_loadu_ps(a + i);
            __m128 vb = _mm_loadu_ps(b + i);
            __m128 vc = _mm_loadu_ps(c + i);
            _mm_storeu_ps(dst + i, _mm_add_ps(_mm_mul_ps(va, vb), vc));
        }
        for (; i < count; ++i)
            dst[i] = a[i] * b[i] + c[i];
        return;
    }
#endif
    for (i32 i = 0; i < count; ++i)
        dst[i] = a[i] * b[i] + c[i];
}

// ---- batch_dot ----

f32 batch_dot(const f32* a, const f32* b, i32 count) {
    if (count <= 0) return 0.0f;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_AVX2
    if (path == SimdPath::AVX2) {
        __m256 sum = _mm256_setzero_ps();
        i32 i = 0;
        for (; i + 8 <= count; i += 8) {
            __m256 va = _mm256_loadu_ps(a + i);
            __m256 vb = _mm256_loadu_ps(b + i);
            sum = _mm256_add_ps(sum, _mm256_mul_ps(va, vb));
        }
        // Horizontal sum of 8 floats
        __m128 lo = _mm256_castps256_ps128(sum);
        __m128 hi = _mm256_extractf128_ps(sum, 1);
        __m128 s = _mm_add_ps(lo, hi);
        s = _mm_add_ps(s, _mm_movehl_ps(s, s));
        s = _mm_add_ss(s, _mm_shuffle_ps(s, s, 1));
        f32 result = _mm_cvtss_f32(s);
        for (; i < count; ++i)
            result += a[i] * b[i];
        return result;
    }
#endif
#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2) {
        __m128 sum = _mm_setzero_ps();
        i32 i = 0;
        for (; i + 4 <= count; i += 4) {
            __m128 va = _mm_loadu_ps(a + i);
            __m128 vb = _mm_loadu_ps(b + i);
            sum = _mm_add_ps(sum, _mm_mul_ps(va, vb));
        }
        // Horizontal sum
        __m128 s = sum;
        s = _mm_add_ps(s, _mm_movehl_ps(s, s));
        s = _mm_add_ss(s, _mm_shuffle_ps(s, s, 1));
        f32 result = _mm_cvtss_f32(s);
        for (; i < count; ++i)
            result += a[i] * b[i];
        return result;
    }
#endif
    f32 result = 0.0f;
    for (i32 i = 0; i < count; ++i)
        result += a[i] * b[i];
    return result;
}

// ---- batch_sum ----

f32 batch_sum(const f32* data, i32 count) {
    if (count <= 0) return 0.0f;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_AVX2
    if (path == SimdPath::AVX2) {
        __m256 sum = _mm256_setzero_ps();
        i32 i = 0;
        for (; i + 8 <= count; i += 8)
            sum = _mm256_add_ps(sum, _mm256_loadu_ps(data + i));
        __m128 lo = _mm256_castps256_ps128(sum);
        __m128 hi = _mm256_extractf128_ps(sum, 1);
        __m128 s = _mm_add_ps(lo, hi);
        s = _mm_add_ps(s, _mm_movehl_ps(s, s));
        s = _mm_add_ss(s, _mm_shuffle_ps(s, s, 1));
        f32 result = _mm_cvtss_f32(s);
        for (; i < count; ++i)
            result += data[i];
        return result;
    }
#endif
#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2) {
        __m128 sum = _mm_setzero_ps();
        i32 i = 0;
        for (; i + 4 <= count; i += 4)
            sum = _mm_add_ps(sum, _mm_loadu_ps(data + i));
        __m128 s = sum;
        s = _mm_add_ps(s, _mm_movehl_ps(s, s));
        s = _mm_add_ss(s, _mm_shuffle_ps(s, s, 1));
        f32 result = _mm_cvtss_f32(s);
        for (; i < count; ++i)
            result += data[i];
        return result;
    }
#endif
    f32 result = 0.0f;
    for (i32 i = 0; i < count; ++i)
        result += data[i];
    return result;
}

// ---- batch_min ----

f32 batch_min(const f32* data, i32 count) {
    if (count <= 0) return std::numeric_limits<f32>::max();
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_AVX2
    if (path == SimdPath::AVX2) {
        __m256 vmin = _mm256_set1_ps(std::numeric_limits<f32>::max());
        i32 i = 0;
        for (; i + 8 <= count; i += 8)
            vmin = _mm256_min_ps(vmin, _mm256_loadu_ps(data + i));
        __m128 lo = _mm256_castps256_ps128(vmin);
        __m128 hi = _mm256_extractf128_ps(vmin, 1);
        __m128 s = _mm_min_ps(lo, hi);
        s = _mm_min_ps(s, _mm_movehl_ps(s, s));
        s = _mm_min_ss(s, _mm_shuffle_ps(s, s, 1));
        f32 result = _mm_cvtss_f32(s);
        for (; i < count; ++i)
            result = std::min(result, data[i]);
        return result;
    }
#endif
#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2) {
        __m128 vmin = _mm_set1_ps(std::numeric_limits<f32>::max());
        i32 i = 0;
        for (; i + 4 <= count; i += 4)
            vmin = _mm_min_ps(vmin, _mm_loadu_ps(data + i));
        __m128 s = vmin;
        s = _mm_min_ps(s, _mm_movehl_ps(s, s));
        s = _mm_min_ss(s, _mm_shuffle_ps(s, s, 1));
        f32 result = _mm_cvtss_f32(s);
        for (; i < count; ++i)
            result = std::min(result, data[i]);
        return result;
    }
#endif
    f32 result = data[0];
    for (i32 i = 1; i < count; ++i)
        result = std::min(result, data[i]);
    return result;
}

// ---- batch_max ----

f32 batch_max(const f32* data, i32 count) {
    if (count <= 0) return std::numeric_limits<f32>::lowest();
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_AVX2
    if (path == SimdPath::AVX2) {
        __m256 vmax = _mm256_set1_ps(std::numeric_limits<f32>::lowest());
        i32 i = 0;
        for (; i + 8 <= count; i += 8)
            vmax = _mm256_max_ps(vmax, _mm256_loadu_ps(data + i));
        __m128 lo = _mm256_castps256_ps128(vmax);
        __m128 hi = _mm256_extractf128_ps(vmax, 1);
        __m128 s = _mm_max_ps(lo, hi);
        s = _mm_max_ps(s, _mm_movehl_ps(s, s));
        s = _mm_max_ss(s, _mm_shuffle_ps(s, s, 1));
        f32 result = _mm_cvtss_f32(s);
        for (; i < count; ++i)
            result = std::max(result, data[i]);
        return result;
    }
#endif
#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2) {
        __m128 vmax = _mm_set1_ps(std::numeric_limits<f32>::lowest());
        i32 i = 0;
        for (; i + 4 <= count; i += 4)
            vmax = _mm_max_ps(vmax, _mm_loadu_ps(data + i));
        __m128 s = vmax;
        s = _mm_max_ps(s, _mm_movehl_ps(s, s));
        s = _mm_max_ss(s, _mm_shuffle_ps(s, s, 1));
        f32 result = _mm_cvtss_f32(s);
        for (; i < count; ++i)
            result = std::max(result, data[i]);
        return result;
    }
#endif
    f32 result = data[0];
    for (i32 i = 1; i < count; ++i)
        result = std::max(result, data[i]);
    return result;
}

// ---- batch_clamp ----

void batch_clamp(f32* data, i32 count, f32 lo, f32 hi) {
    if (count <= 0) return;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_AVX2
    if (path == SimdPath::AVX2) {
        __m256 vlo = _mm256_set1_ps(lo);
        __m256 vhi = _mm256_set1_ps(hi);
        i32 i = 0;
        for (; i + 8 <= count; i += 8) {
            __m256 v = _mm256_loadu_ps(data + i);
            v = _mm256_max_ps(v, vlo);
            v = _mm256_min_ps(v, vhi);
            _mm256_storeu_ps(data + i, v);
        }
        for (; i < count; ++i)
            data[i] = std::clamp(data[i], lo, hi);
        return;
    }
#endif
#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2) {
        __m128 vlo = _mm_set1_ps(lo);
        __m128 vhi = _mm_set1_ps(hi);
        i32 i = 0;
        for (; i + 4 <= count; i += 4) {
            __m128 v = _mm_loadu_ps(data + i);
            v = _mm_max_ps(v, vlo);
            v = _mm_min_ps(v, vhi);
            _mm_storeu_ps(data + i, v);
        }
        for (; i < count; ++i)
            data[i] = std::clamp(data[i], lo, hi);
        return;
    }
#endif
    for (i32 i = 0; i < count; ++i)
        data[i] = std::clamp(data[i], lo, hi);
}

// ---- batch_f32_to_u8 ----

void batch_f32_to_u8(u8* dst, const f32* src, i32 count) {
    if (count <= 0) return;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_AVX2
    if (path == SimdPath::AVX2) {
        __m256 vmin = _mm256_setzero_ps();
        __m256 vmax = _mm256_set1_ps(255.0f);
        __m256 half = _mm256_set1_ps(0.5f);
        i32 i = 0;
        for (; i + 8 <= count; i += 8) {
            __m256 v = _mm256_loadu_ps(src + i);
            v = _mm256_max_ps(v, vmin);
            v = _mm256_min_ps(v, vmax);
            v = _mm256_add_ps(v, half);
            __m256i vi = _mm256_cvttps_epi32(v);
            // Pack 8x i32 -> 8x u8
            // Extract two 128-bit halves
            __m128i lo = _mm256_castsi256_si128(vi);
            __m128i hi = _mm256_extracti128_si256(vi, 1);
            // Pack i32 -> i16
            __m128i packed16 = _mm_packs_epi32(lo, hi);
            // Pack i16 -> u8
            __m128i packed8 = _mm_packus_epi16(packed16, packed16);
            // Store 8 bytes
            _mm_storel_epi64(reinterpret_cast<__m128i*>(dst + i), packed8);
        }
        for (; i < count; ++i) {
            f32 v = std::clamp(src[i], 0.0f, 255.0f);
            dst[i] = static_cast<u8>(v + 0.5f);
        }
        return;
    }
#endif
#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2) {
        __m128 vmin = _mm_setzero_ps();
        __m128 vmax = _mm_set1_ps(255.0f);
        __m128 half = _mm_set1_ps(0.5f);
        i32 i = 0;
        for (; i + 4 <= count; i += 4) {
            __m128 v = _mm_loadu_ps(src + i);
            v = _mm_max_ps(v, vmin);
            v = _mm_min_ps(v, vmax);
            v = _mm_add_ps(v, half);
            __m128i vi = _mm_cvttps_epi32(v);
            __m128i packed16 = _mm_packs_epi32(vi, vi);
            __m128i packed8 = _mm_packus_epi16(packed16, packed16);
            // Store 4 bytes
            u32 val = static_cast<u32>(_mm_cvtsi128_si32(packed8));
            std::memcpy(dst + i, &val, 4);
        }
        for (; i < count; ++i) {
            f32 v = std::clamp(src[i], 0.0f, 255.0f);
            dst[i] = static_cast<u8>(v + 0.5f);
        }
        return;
    }
#endif
    for (i32 i = 0; i < count; ++i) {
        f32 v = std::clamp(src[i], 0.0f, 255.0f);
        dst[i] = static_cast<u8>(v + 0.5f);
    }
}

// ---- batch_u8_to_f32 ----

void batch_u8_to_f32(f32* dst, const u8* src, i32 count) {
    if (count <= 0) return;
    constexpr f32 inv255 = 1.0f / 255.0f;
    [[maybe_unused]] auto path = cached_path();

#if HOLA_HAS_AVX2
    if (path == SimdPath::AVX2) {
        __m256 scale = _mm256_set1_ps(inv255);
        i32 i = 0;
        for (; i + 8 <= count; i += 8) {
            // Load 8 bytes, zero-extend to 32-bit ints, convert to float
            __m128i bytes = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(src + i));
            __m128i words = _mm_unpacklo_epi8(bytes, _mm_setzero_si128());
            __m128i lo32 = _mm_unpacklo_epi16(words, _mm_setzero_si128());
            __m128i hi32 = _mm_unpackhi_epi16(words, _mm_setzero_si128());
            __m256i ints = _mm256_set_m128i(hi32, lo32);
            __m256 floats = _mm256_cvtepi32_ps(ints);
            _mm256_storeu_ps(dst + i, _mm256_mul_ps(floats, scale));
        }
        for (; i < count; ++i)
            dst[i] = static_cast<f32>(src[i]) * inv255;
        return;
    }
#endif
#if HOLA_HAS_SSE2
    if (path == SimdPath::SSE2) {
        __m128 scale = _mm_set1_ps(inv255);
        i32 i = 0;
        for (; i + 4 <= count; i += 4) {
            // Load 4 bytes
            u32 val;
            std::memcpy(&val, src + i, 4);
            __m128i bytes = _mm_cvtsi32_si128(static_cast<i32>(val));
            __m128i words = _mm_unpacklo_epi8(bytes, _mm_setzero_si128());
            __m128i dwords = _mm_unpacklo_epi16(words, _mm_setzero_si128());
            __m128 floats = _mm_cvtepi32_ps(dwords);
            _mm_storeu_ps(dst + i, _mm_mul_ps(floats, scale));
        }
        for (; i < count; ++i)
            dst[i] = static_cast<f32>(src[i]) * inv255;
        return;
    }
#endif
    for (i32 i = 0; i < count; ++i)
        dst[i] = static_cast<f32>(src[i]) * inv255;
}

} // namespace hola::simd
