#pragma once

#include "hola/core/types.h"

#include <string>

namespace hola::simd {

struct CpuFeatures {
    bool sse2 = false;
    bool sse3 = false;
    bool ssse3 = false;
    bool sse41 = false;
    bool sse42 = false;
    bool avx = false;
    bool avx2 = false;
    bool avx512f = false;
    bool avx512bw = false;
    bool fma = false;
    bool bmi1 = false;
    bool bmi2 = false;
    bool popcnt = false;
    bool f16c = false;
    bool aes_ni = false;

    // ARM
    bool neon = false;

    // General
    i32 cache_line_size = 64;
    i32 l1_cache_kb = 0;
    i32 l2_cache_kb = 0;
    i32 l3_cache_kb = 0;
    i32 logical_cores = 0;
    i32 physical_cores = 0;

    std::string vendor;
    std::string brand;
};

// Detect CPU features (cached after first call)
const CpuFeatures& detect_cpu();

// Get a human-readable summary
std::string cpu_summary();

// Check specific instruction set support
bool has_sse2();
bool has_avx2();
bool has_avx512();
bool has_fma();
bool has_f16c();

} // namespace hola::simd
