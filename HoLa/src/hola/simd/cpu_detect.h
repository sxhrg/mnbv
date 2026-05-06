// hola/simd/cpu_detect.h - CPU指令集探测
#pragma once

#include "hola/core/types.h"

#include <string>
#include <vector>

namespace hola::simd {

enum class CpuFeature : i32 {
    SSE2 = 0,
    SSE3,
    SSSE3,
    SSE41,
    SSE42,
    AVX,
    AVX2,
    AVX512F,
    AVX512BW,
    AVX512VL,
    FMA,
    POPCNT,
    BMI1,
    BMI2,
    F16C,
    AES_NI,
};

const char* cpu_feature_name(CpuFeature f);

struct CpuInfo {
    std::string vendor;
    std::string brand;
    i32 family = 0;
    i32 model = 0;
    i32 stepping = 0;
    i32 physical_cores = 0;
    i32 logical_cores = 0;
    i64 cache_line_size = 64;
    std::vector<CpuFeature> features;

    bool has(CpuFeature f) const;
};

// 使用CPUID指令探测CPU信息（结果缓存）
const CpuInfo& detect_cpu_info();

// 快速查询某特性是否支持（缓存结果）
bool has_feature(CpuFeature f);

// 返回最高支持的SIMD级别
CpuFeature best_simd_level();

} // namespace hola::simd
