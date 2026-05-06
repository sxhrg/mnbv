#include "hola/simd/cpu_info.h"

#include <cstring>
#include <sstream>
#include <thread>

#if defined(_MSC_VER)
    #include <intrin.h>
#elif defined(__GNUC__) || defined(__clang__)
    #if defined(__x86_64__) || defined(__i386__)
        #include <cpuid.h>
    #endif
#endif

namespace hola::simd {

namespace {

#if defined(_MSC_VER) || defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || defined(_M_IX86)
#define HOLA_X86 1
#else
#define HOLA_X86 0
#endif

#if defined(__aarch64__) || defined(_M_ARM64)
#define HOLA_ARM64 1
#else
#define HOLA_ARM64 0
#endif

#if HOLA_X86

struct CpuidResult {
    u32 eax, ebx, ecx, edx;
};

CpuidResult cpuid(u32 leaf, u32 subleaf = 0) {
    CpuidResult r{};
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

std::string read_brand_string() {
    // Check if extended CPUID leaves are available
    auto ext = cpuid(0x80000000);
    if (ext.eax < 0x80000004) return {};

    char brand[49] = {};
    for (u32 i = 0; i < 3; ++i) {
        auto r = cpuid(0x80000002 + i);
        std::memcpy(brand + i * 16,      &r.eax, 4);
        std::memcpy(brand + i * 16 + 4,  &r.ebx, 4);
        std::memcpy(brand + i * 16 + 8,  &r.ecx, 4);
        std::memcpy(brand + i * 16 + 12, &r.edx, 4);
    }
    brand[48] = '\0';

    // Trim leading spaces
    const char* p = brand;
    while (*p == ' ') ++p;
    return std::string(p);
}

CpuFeatures detect_x86() {
    CpuFeatures f;

    // Leaf 0: vendor string
    auto leaf0 = cpuid(0);
    char vendor[13] = {};
    std::memcpy(vendor,     &leaf0.ebx, 4);
    std::memcpy(vendor + 4, &leaf0.edx, 4);
    std::memcpy(vendor + 8, &leaf0.ecx, 4);
    vendor[12] = '\0';
    f.vendor = vendor;

    // Brand string
    f.brand = read_brand_string();

    u32 max_leaf = leaf0.eax;

    // Leaf 1: basic feature flags
    if (max_leaf >= 1) {
        auto leaf1 = cpuid(1);
        f.sse2   = (leaf1.edx >> 26) & 1;
        f.sse3   = (leaf1.ecx >>  0) & 1;
        f.ssse3  = (leaf1.ecx >>  9) & 1;
        f.sse41  = (leaf1.ecx >> 19) & 1;
        f.sse42  = (leaf1.ecx >> 20) & 1;
        f.avx    = (leaf1.ecx >> 28) & 1;
        f.fma    = (leaf1.ecx >> 12) & 1;
        f.f16c   = (leaf1.ecx >> 29) & 1;
        f.popcnt = (leaf1.ecx >> 23) & 1;
        f.aes_ni = (leaf1.ecx >> 25) & 1;
    }

    // Leaf 7: extended feature flags
    if (max_leaf >= 7) {
        auto leaf7 = cpuid(7, 0);
        f.avx2     = (leaf7.ebx >>  5) & 1;
        f.bmi1     = (leaf7.ebx >>  3) & 1;
        f.bmi2     = (leaf7.ebx >>  8) & 1;
        f.avx512f  = (leaf7.ebx >> 16) & 1;
        f.avx512bw = (leaf7.ebx >> 30) & 1;
    }

    // Cache info from leaf 4 (Intel deterministic cache parameters)
    // Try to read L1/L2/L3 sizes
    if (max_leaf >= 4) {
        for (u32 idx = 0; idx < 16; ++idx) {
            auto c = cpuid(4, idx);
            u32 cache_type = c.eax & 0x1F;
            if (cache_type == 0) break; // no more caches

            u32 level = (c.eax >> 5) & 0x7;
            u32 ways = ((c.ebx >> 22) & 0x3FF) + 1;
            u32 partitions = ((c.ebx >> 12) & 0x3FF) + 1;
            u32 line_size = (c.ebx & 0xFFF) + 1;
            u32 sets = c.ecx + 1;
            i32 size_kb = static_cast<i32>(
                (static_cast<i64>(ways) * partitions * line_size * sets) / 1024);

            f.cache_line_size = static_cast<i32>(line_size);

            if (level == 1 && (cache_type == 1)) { // L1 data cache
                f.l1_cache_kb = size_kb;
            } else if (level == 2) {
                f.l2_cache_kb = size_kb;
            } else if (level == 3) {
                f.l3_cache_kb = size_kb;
            }
        }
    }

    // Logical cores
    f.logical_cores = static_cast<i32>(std::thread::hardware_concurrency());
    // Physical cores: approximate via leaf 4 or leaf 0x1F, fallback to logical/2
    f.physical_cores = f.logical_cores > 1 ? f.logical_cores / 2 : 1;

    // Try leaf 4 for a better physical core estimate (Intel)
    if (max_leaf >= 4) {
        auto c = cpuid(4, 0);
        u32 max_ids = ((c.eax >> 26) & 0x3F) + 1;
        if (max_ids > 0) {
            f.physical_cores = static_cast<i32>(max_ids);
        }
    }

    return f;
}

#endif // HOLA_X86

#if HOLA_ARM64

CpuFeatures detect_arm() {
    CpuFeatures f;
    f.neon = true; // NEON is always available on AArch64
    f.vendor = "ARM";
    f.brand = "AArch64 Processor";
    f.logical_cores = static_cast<i32>(std::thread::hardware_concurrency());
    f.physical_cores = f.logical_cores;
    f.cache_line_size = 64;
    return f;
}

#endif // HOLA_ARM64

CpuFeatures build_features() {
#if HOLA_X86
    return detect_x86();
#elif HOLA_ARM64
    return detect_arm();
#else
    CpuFeatures f;
    f.logical_cores = static_cast<i32>(std::thread::hardware_concurrency());
    f.physical_cores = f.logical_cores;
    return f;
#endif
}

} // anonymous namespace

const CpuFeatures& detect_cpu() {
    static const CpuFeatures features = build_features();
    return features;
}

std::string cpu_summary() {
    const auto& f = detect_cpu();
    std::ostringstream ss;
    ss << "CPU: " << f.brand << "\n";
    ss << "Vendor: " << f.vendor << "\n";
    ss << "Cores: " << f.physical_cores << " physical, "
       << f.logical_cores << " logical\n";
    ss << "Cache: L1=" << f.l1_cache_kb << "KB L2=" << f.l2_cache_kb
       << "KB L3=" << f.l3_cache_kb << "KB (line=" << f.cache_line_size << "B)\n";
    ss << "SIMD: ";
    if (f.avx512f)  ss << "AVX-512 ";
    if (f.avx2)     ss << "AVX2 ";
    if (f.avx)      ss << "AVX ";
    if (f.fma)      ss << "FMA ";
    if (f.sse42)    ss << "SSE4.2 ";
    if (f.sse41)    ss << "SSE4.1 ";
    if (f.ssse3)    ss << "SSSE3 ";
    if (f.sse3)     ss << "SSE3 ";
    if (f.sse2)     ss << "SSE2 ";
    if (f.f16c)     ss << "F16C ";
    if (f.aes_ni)   ss << "AES-NI ";
    if (f.popcnt)   ss << "POPCNT ";
    if (f.bmi1)     ss << "BMI1 ";
    if (f.bmi2)     ss << "BMI2 ";
    if (f.neon)     ss << "NEON ";
    ss << "\n";
    return ss.str();
}

bool has_sse2()   { return detect_cpu().sse2; }
bool has_avx2()   { return detect_cpu().avx2; }
bool has_avx512() { return detect_cpu().avx512f; }
bool has_fma()    { return detect_cpu().fma; }
bool has_f16c()   { return detect_cpu().f16c; }

} // namespace hola::simd
