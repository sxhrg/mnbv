// hola/simd/cpu_detect.cpp - CPU指令集探测实现
#include "hola/simd/cpu_detect.h"

#include <algorithm>
#include <cstring>
#include <thread>

#if defined(_MSC_VER)
    #include <intrin.h>
#elif defined(__GNUC__) || defined(__clang__)
    #if defined(__x86_64__) || defined(__i386__)
        #include <cpuid.h>
    #endif
#endif

namespace hola::simd {

const char* cpu_feature_name(CpuFeature f) {
    switch (f) {
        case CpuFeature::SSE2:     return "SSE2";
        case CpuFeature::SSE3:     return "SSE3";
        case CpuFeature::SSSE3:    return "SSSE3";
        case CpuFeature::SSE41:    return "SSE4.1";
        case CpuFeature::SSE42:    return "SSE4.2";
        case CpuFeature::AVX:      return "AVX";
        case CpuFeature::AVX2:     return "AVX2";
        case CpuFeature::AVX512F:  return "AVX512F";
        case CpuFeature::AVX512BW: return "AVX512BW";
        case CpuFeature::AVX512VL: return "AVX512VL";
        case CpuFeature::FMA:      return "FMA";
        case CpuFeature::POPCNT:   return "POPCNT";
        case CpuFeature::BMI1:     return "BMI1";
        case CpuFeature::BMI2:     return "BMI2";
        case CpuFeature::F16C:     return "F16C";
        case CpuFeature::AES_NI:   return "AES-NI";
    }
    return "Unknown";
}

bool CpuInfo::has(CpuFeature f) const {
    return std::find(features.begin(), features.end(), f) != features.end();
}

namespace {

#if defined(_MSC_VER) || defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || defined(_M_IX86)
#define HOLA_CPU_DETECT_X86 1
#else
#define HOLA_CPU_DETECT_X86 0
#endif

#if HOLA_CPU_DETECT_X86

struct CpuidRegs {
    u32 eax, ebx, ecx, edx;
};

CpuidRegs do_cpuid(u32 leaf, u32 subleaf = 0) {
    CpuidRegs r{};
#if defined(_MSC_VER)
    int regs[4];
    __cpuidex(regs, static_cast<int>(leaf), static_cast<int>(subleaf));
    r.eax = static_cast<u32>(regs[0]);
    r.ebx = static_cast<u32>(regs[1]);
    r.ecx = static_cast<u32>(regs[2]);
    r.edx = static_cast<u32>(regs[3]);
#elif defined(__GNUC__) || defined(__clang__)
    __cpuid_count(leaf, subleaf, r.eax, r.ebx, r.ecx, r.edx);
#endif
    return r;
}

std::string read_brand() {
    auto ext = do_cpuid(0x80000000);
    if (ext.eax < 0x80000004) return {};

    char brand[49] = {};
    for (u32 i = 0; i < 3; ++i) {
        auto r = do_cpuid(0x80000002 + i);
        std::memcpy(brand + i * 16,      &r.eax, 4);
        std::memcpy(brand + i * 16 + 4,  &r.ebx, 4);
        std::memcpy(brand + i * 16 + 8,  &r.ecx, 4);
        std::memcpy(brand + i * 16 + 12, &r.edx, 4);
    }
    brand[48] = '\0';
    const char* p = brand;
    while (*p == ' ') ++p;
    return std::string(p);
}

CpuInfo build_cpu_info() {
    CpuInfo info;

    // Leaf 0: vendor
    auto leaf0 = do_cpuid(0);
    char vendor[13] = {};
    std::memcpy(vendor,     &leaf0.ebx, 4);
    std::memcpy(vendor + 4, &leaf0.edx, 4);
    std::memcpy(vendor + 8, &leaf0.ecx, 4);
    vendor[12] = '\0';
    info.vendor = vendor;
    info.brand = read_brand();

    u32 max_leaf = leaf0.eax;

    // Leaf 1: family/model/stepping + basic features
    if (max_leaf >= 1) {
        auto leaf1 = do_cpuid(1);

        i32 base_family = (leaf1.eax >> 8) & 0xF;
        i32 ext_family  = (leaf1.eax >> 20) & 0xFF;
        i32 base_model  = (leaf1.eax >> 4) & 0xF;
        i32 ext_model   = (leaf1.eax >> 16) & 0xF;

        info.family   = (base_family == 0xF) ? base_family + ext_family : base_family;
        info.model    = (base_family == 0x6 || base_family == 0xF) ? (ext_model << 4) + base_model : base_model;
        info.stepping = leaf1.eax & 0xF;

        if ((leaf1.edx >> 26) & 1) info.features.push_back(CpuFeature::SSE2);
        if ((leaf1.ecx >>  0) & 1) info.features.push_back(CpuFeature::SSE3);
        if ((leaf1.ecx >>  9) & 1) info.features.push_back(CpuFeature::SSSE3);
        if ((leaf1.ecx >> 19) & 1) info.features.push_back(CpuFeature::SSE41);
        if ((leaf1.ecx >> 20) & 1) info.features.push_back(CpuFeature::SSE42);
        if ((leaf1.ecx >> 28) & 1) info.features.push_back(CpuFeature::AVX);
        if ((leaf1.ecx >> 12) & 1) info.features.push_back(CpuFeature::FMA);
        if ((leaf1.ecx >> 23) & 1) info.features.push_back(CpuFeature::POPCNT);
        if ((leaf1.ecx >> 29) & 1) info.features.push_back(CpuFeature::F16C);
        if ((leaf1.ecx >> 25) & 1) info.features.push_back(CpuFeature::AES_NI);
    }

    // Leaf 7: extended features
    if (max_leaf >= 7) {
        auto leaf7 = do_cpuid(7, 0);
        if ((leaf7.ebx >>  3) & 1) info.features.push_back(CpuFeature::BMI1);
        if ((leaf7.ebx >>  5) & 1) info.features.push_back(CpuFeature::AVX2);
        if ((leaf7.ebx >>  8) & 1) info.features.push_back(CpuFeature::BMI2);
        if ((leaf7.ebx >> 16) & 1) info.features.push_back(CpuFeature::AVX512F);
        if ((leaf7.ebx >> 30) & 1) info.features.push_back(CpuFeature::AVX512BW);
        // AVX512VL: bit 31 of EBX in leaf 7
        if ((leaf7.ebx >> 31) & 1) info.features.push_back(CpuFeature::AVX512VL);
    }

    // Cache line size from leaf 1 (CLFLUSH line size * 8)
    if (max_leaf >= 1) {
        auto leaf1 = do_cpuid(1);
        i32 clflush = ((leaf1.ebx >> 8) & 0xFF) * 8;
        if (clflush > 0) info.cache_line_size = clflush;
    }

    // Core counts
    info.logical_cores = static_cast<i32>(std::thread::hardware_concurrency());
    info.physical_cores = info.logical_cores > 1 ? info.logical_cores / 2 : 1;

    // Better physical core estimate via leaf 4 (Intel)
    if (max_leaf >= 4) {
        auto c = do_cpuid(4, 0);
        u32 max_ids = ((c.eax >> 26) & 0x3F) + 1;
        if (max_ids > 0) {
            info.physical_cores = static_cast<i32>(max_ids);
        }
    }

    return info;
}

#else

CpuInfo build_cpu_info() {
    CpuInfo info;
    info.vendor = "Unknown";
    info.brand = "Unknown Processor";
    info.logical_cores = static_cast<i32>(std::thread::hardware_concurrency());
    info.physical_cores = info.logical_cores;
    return info;
}

#endif // HOLA_CPU_DETECT_X86

} // anonymous namespace

const CpuInfo& detect_cpu_info() {
    static const CpuInfo info = build_cpu_info();
    return info;
}

bool has_feature(CpuFeature f) {
    return detect_cpu_info().has(f);
}

CpuFeature best_simd_level() {
    const auto& info = detect_cpu_info();
    // 从高到低检查
    if (info.has(CpuFeature::AVX512F))  return CpuFeature::AVX512F;
    if (info.has(CpuFeature::AVX2))     return CpuFeature::AVX2;
    if (info.has(CpuFeature::AVX))      return CpuFeature::AVX;
    if (info.has(CpuFeature::SSE42))    return CpuFeature::SSE42;
    if (info.has(CpuFeature::SSE41))    return CpuFeature::SSE41;
    if (info.has(CpuFeature::SSSE3))    return CpuFeature::SSSE3;
    if (info.has(CpuFeature::SSE3))     return CpuFeature::SSE3;
    return CpuFeature::SSE2;
}

} // namespace hola::simd
