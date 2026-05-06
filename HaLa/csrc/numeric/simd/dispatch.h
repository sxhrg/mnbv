#ifndef HALA_NUMERIC_SIMD_DISPATCH_H
#define HALA_NUMERIC_SIMD_DISPATCH_H

#include "../../accel/cpu_isa.h"
#include "../../include/hala_platform.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum hala_numeric_simd_mode {
    HALA_NUMERIC_SIMD_MODE_AUTO = 0,
    HALA_NUMERIC_SIMD_MODE_FORCE_SCALAR = 1,
} hala_numeric_simd_mode_t;

typedef struct hala_numeric_simd_dispatch {
    hala_accel_cpu_isa_t isa;
    double (*sum_f64)(const double* data, int64_t length);
    double (*asum_f64)(const double* data, int64_t length);
    double (*dot_f64)(const double* x, const double* y, int64_t length);
    double (*nrm2_f64)(const double* data, int64_t length);
    void (*copy_f64)(const double* x, double* y, int64_t length);
    void (*fill_f64)(double value, double* x, int64_t length);
    void (*scal_f64)(double alpha, double* x, int64_t length);
    void (*axpy_f64)(double alpha, const double* x, double* y, int64_t length);
    void (*vadd_f64)(const double* x, const double* y, double* out, int64_t length);
    void (*vmul_f64)(const double* x, const double* y, double* out, int64_t length);
} hala_numeric_simd_dispatch_t;

HALA_EXPORT hala_accel_cpu_isa_t hala_numeric_active_cpu_isa(void);
HALA_EXPORT hala_numeric_simd_mode_t hala_numeric_get_simd_mode(void);
HALA_EXPORT void hala_numeric_set_simd_mode(hala_numeric_simd_mode_t mode);
HALA_EXPORT const hala_numeric_simd_dispatch_t* hala_numeric_get_simd_dispatch(void);

#ifdef __cplusplus
}
#endif

#endif /* HALA_NUMERIC_SIMD_DISPATCH_H */
