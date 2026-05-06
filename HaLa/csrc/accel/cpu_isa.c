#ifndef HALA_BUILDING
#define HALA_BUILDING 1
#endif

#include "cpu_isa.h"

#include <stdbool.h>

#if defined(HALA_X86_64) || defined(HALA_X86)
#if defined(HALA_MSVC)
#include <intrin.h>
static void hala_cpuid(int info[4], int leaf) {
    __cpuid(info, leaf);
}
static void hala_cpuidex(int info[4], int leaf, int subleaf) {
    __cpuidex(info, leaf, subleaf);
}
static unsigned long long hala_xgetbv(unsigned int index) {
    return _xgetbv(index);
}
#else
#include <cpuid.h>
static void hala_cpuid(int info[4], int leaf) {
    __cpuid(leaf, info[0], info[1], info[2], info[3]);
}
static void hala_cpuidex(int info[4], int leaf, int subleaf) {
    __cpuid_count(leaf, subleaf, info[0], info[1], info[2], info[3]);
}
static unsigned long long hala_xgetbv(unsigned int index) {
    unsigned int eax = 0;
    unsigned int edx = 0;
    __asm__ volatile(
        ".byte 0x0f, 0x01, 0xd0"
        : "=a"(eax), "=d"(edx)
        : "c"(index)
    );
    return ((unsigned long long)edx << 32) | eax;
}
#endif

static bool hala_x86_os_supports_avx(void) {
    int info[4] = {0, 0, 0, 0};
    hala_cpuid(info, 1);

    const bool osxsave = (info[2] & (1 << 27)) != 0;
    const bool avx = (info[2] & (1 << 28)) != 0;
    if (!osxsave || !avx) {
        return false;
    }

    /* 需要操作系统保存 XMM/YMM 上下文，否则 AVX 指令不可安全执行。 */
    const unsigned long long xcr0 = hala_xgetbv(0);
    return (xcr0 & 0x6ULL) == 0x6ULL;
}

static bool hala_x86_os_supports_avx512(void) {
    if (!hala_x86_os_supports_avx()) {
        return false;
    }

    /* AVX-512 还要求操作系统启用 opmask/ZMM 扩展状态。 */
    const unsigned long long xcr0 = hala_xgetbv(0);
    return (xcr0 & 0xE6ULL) == 0xE6ULL;
}
#endif

hala_accel_cpu_isa_t hala_accel_detect_cpu_isa(void) {
#if defined(HALA_X86_64) || defined(HALA_X86)
    int info[4] = {0, 0, 0, 0};
    hala_cpuid(info, 0);
    const int max_leaf = info[0];
    if (max_leaf < 1) {
        return HALA_ACCEL_CPU_ISA_SCALAR;
    }

    hala_cpuid(info, 1);
    const bool has_sse2 = (info[3] & (1 << 26)) != 0;
    const bool avx_os_ready = hala_x86_os_supports_avx();

    if (max_leaf >= 7) {
        int extended_info[4] = {0, 0, 0, 0};
        hala_cpuidex(extended_info, 7, 0);
        const bool has_avx512f = (extended_info[1] & (1 << 16)) != 0;
        if (has_avx512f && hala_x86_os_supports_avx512()) {
            return HALA_ACCEL_CPU_ISA_AVX512F;
        }

        const bool has_avx2 = (extended_info[1] & (1 << 5)) != 0;
        if (has_avx2 && avx_os_ready) {
            return HALA_ACCEL_CPU_ISA_AVX2;
        }
    }

    if (has_sse2) {
        return HALA_ACCEL_CPU_ISA_SSE2;
    }
    return HALA_ACCEL_CPU_ISA_SCALAR;
#elif defined(HALA_ARM64) || defined(HALA_ARM32)
    return HALA_ACCEL_CPU_ISA_NEON;
#else
    return HALA_ACCEL_CPU_ISA_SCALAR;
#endif
}

const char* hala_accel_cpu_isa_name(hala_accel_cpu_isa_t isa) {
    switch (isa) {
        case HALA_ACCEL_CPU_ISA_SCALAR:
            return "scalar";
        case HALA_ACCEL_CPU_ISA_SSE2:
            return "sse2";
        case HALA_ACCEL_CPU_ISA_AVX2:
            return "avx2";
        case HALA_ACCEL_CPU_ISA_AVX512F:
            return "avx512f";
        case HALA_ACCEL_CPU_ISA_NEON:
            return "neon";
        default:
            return "unknown";
    }
}
