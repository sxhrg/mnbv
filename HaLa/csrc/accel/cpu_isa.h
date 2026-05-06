#ifndef HALA_ACCEL_CPU_ISA_H
#define HALA_ACCEL_CPU_ISA_H

#include "../include/hala_platform.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum hala_accel_cpu_isa {
    HALA_ACCEL_CPU_ISA_SCALAR = 0,
    HALA_ACCEL_CPU_ISA_SSE2 = 1,
    HALA_ACCEL_CPU_ISA_AVX2 = 2,
    HALA_ACCEL_CPU_ISA_AVX512F = 3,
    HALA_ACCEL_CPU_ISA_NEON = 4,
} hala_accel_cpu_isa_t;

HALA_EXPORT hala_accel_cpu_isa_t hala_accel_detect_cpu_isa(void);
HALA_EXPORT const char* hala_accel_cpu_isa_name(hala_accel_cpu_isa_t isa);

#ifdef __cplusplus
}
#endif

#endif /* HALA_ACCEL_CPU_ISA_H */
