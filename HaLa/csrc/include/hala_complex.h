/**
 * hala_complex.h - Complex number domain and branch switching
 *
 * Topic 15: Complex Domain & Branch Switching
 * Frozen objects: complex domain descriptor, branch selection archive,
 * singularity neighbourhood record, result interpretation card.
 */
#pragma once
#ifndef HALA_COMPLEX_H
#define HALA_COMPLEX_H

#include "hala_platform.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Complex number with two f64 components. */
typedef struct {
    double re;
    double im;
} hala_complex64_t;

/* Branch selection flags for multi-valued functions. */
#define HALA_BRANCH_PRINCIPAL  0
#define HALA_BRANCH_UPPER      1
#define HALA_BRANCH_LOWER      2

typedef enum {
    HALA_CX_FUNCTION_LOG = 0,
    HALA_CX_FUNCTION_SQRT = 1,
    HALA_CX_FUNCTION_POWER = 2
} hala_cx_function_kind_t;

typedef struct {
    const char* domain_name;
    const char* branch_cut_name;
    double principal_arg_min;
    double principal_arg_max;
    double sheet_period;
    hala_complex64_t singularity_anchor;
    int32_t supports_upper_lower;
    int32_t supports_sheet_offset;
} hala_cx_domain_descriptor_t;

typedef struct {
    hala_cx_function_kind_t function_kind;
    int32_t requested_branch;
    int32_t effective_sheet_index;
    double principal_argument;
    double selected_argument;
    double argument_delta;
    int32_t on_branch_cut;
    int32_t near_branch_cut;
} hala_cx_branch_archive_t;

typedef struct {
    hala_cx_function_kind_t function_kind;
    hala_complex64_t singularity;
    double distance_to_singularity;
    double neighbourhood_radius;
    int32_t is_singular;
    int32_t near_singularity;
    int32_t on_branch_cut;
} hala_cx_singularity_record_t;

typedef struct {
    hala_cx_function_kind_t function_kind;
    double output_magnitude;
    double input_principal_argument;
    double input_selected_argument;
    int32_t effective_sheet_index;
    int32_t is_finite;
    int32_t on_branch_cut;
    int32_t near_singularity;
    const char* summary;
} hala_cx_result_card_t;

HALA_EXPORT hala_complex64_t hala_cadd(hala_complex64_t a, hala_complex64_t b);
HALA_EXPORT hala_complex64_t hala_csub(hala_complex64_t a, hala_complex64_t b);
HALA_EXPORT hala_complex64_t hala_cmul(hala_complex64_t a, hala_complex64_t b);
HALA_EXPORT hala_complex64_t hala_cdiv(hala_complex64_t a, hala_complex64_t b);
HALA_EXPORT hala_complex64_t hala_cconj(hala_complex64_t z);
HALA_EXPORT double hala_cabs(hala_complex64_t z);
HALA_EXPORT double hala_carg(hala_complex64_t z);
HALA_EXPORT double hala_carg_branch(hala_complex64_t z, int branch);
HALA_EXPORT hala_complex64_t hala_cpolar(double r, double theta);

HALA_EXPORT hala_complex64_t hala_cexp(hala_complex64_t z);
HALA_EXPORT hala_complex64_t hala_clog(hala_complex64_t z);
HALA_EXPORT hala_complex64_t hala_clog_branch(hala_complex64_t z, int branch);
HALA_EXPORT hala_complex64_t hala_csqrt(hala_complex64_t z);
HALA_EXPORT hala_complex64_t hala_csqrt_branch(hala_complex64_t z, int branch);
HALA_EXPORT hala_complex64_t hala_cpow(hala_complex64_t z, hala_complex64_t w);
HALA_EXPORT hala_complex64_t hala_cpow_branch(hala_complex64_t z, hala_complex64_t w, int branch);
HALA_EXPORT hala_complex64_t hala_csin(hala_complex64_t z);
HALA_EXPORT hala_complex64_t hala_ccos(hala_complex64_t z);
HALA_EXPORT hala_complex64_t hala_ctan(hala_complex64_t z);
HALA_EXPORT hala_complex64_t hala_csinh(hala_complex64_t z);
HALA_EXPORT hala_complex64_t hala_ccosh(hala_complex64_t z);
HALA_EXPORT hala_complex64_t hala_ctanh(hala_complex64_t z);

HALA_EXPORT hala_status_t hala_cx_get_domain_descriptor(hala_cx_domain_descriptor_t* out);
HALA_EXPORT hala_status_t hala_cx_capture_branch_archive(hala_cx_function_kind_t kind,
                                                         hala_complex64_t z,
                                                         int branch,
                                                         double tol,
                                                         hala_cx_branch_archive_t* out);
HALA_EXPORT hala_status_t hala_cx_capture_singularity_record(hala_cx_function_kind_t kind,
                                                             hala_complex64_t z,
                                                             double radius,
                                                             hala_cx_singularity_record_t* out);
HALA_EXPORT hala_status_t hala_cx_build_result_card(hala_cx_function_kind_t kind,
                                                    hala_complex64_t input,
                                                    hala_complex64_t value,
                                                    int branch,
                                                    double branch_tol,
                                                    double singularity_radius,
                                                    hala_cx_result_card_t* out);

HALA_EXPORT int hala_cis_real(hala_complex64_t z, double tol);
HALA_EXPORT int hala_cis_imaginary(hala_complex64_t z, double tol);
HALA_EXPORT int hala_cis_finite(hala_complex64_t z);
HALA_EXPORT int hala_cis_nan(hala_complex64_t z);

static inline hala_complex64_t hala_complex(double re, double im) {
    hala_complex64_t z;
    z.re = re;
    z.im = im;
    return z;
}

static inline hala_complex64_t hala_complex_real(double re) {
    return hala_complex(re, 0.0);
}

#ifdef __cplusplus
}
#endif

#endif /* HALA_COMPLEX_H */
