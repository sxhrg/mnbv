#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "../include/hala_complex.h"

#include <math.h>

static const double HALA_COMPLEX_PI = 3.14159265358979323846264338327950288;
static const double HALA_COMPLEX_TWO_PI = 6.28318530717958647692528676655900576;

static const hala_cx_domain_descriptor_t s_domain_descriptor = {
    "complex64_principal_negative_real_cut",
    "negative_real_axis",
    -3.14159265358979323846264338327950288,
    3.14159265358979323846264338327950288,
    6.28318530717958647692528676655900576,
    {0.0, 0.0},
    1,
    1
};

static hala_complex64_t s_make(double re, double im) {
    hala_complex64_t z;
    z.re = re;
    z.im = im;
    return z;
}

static double s_clamp_tol(double tol) {
    return tol < 0.0 ? 0.0 : tol;
}

static int s_is_zero(hala_complex64_t z) {
    return z.re == 0.0 && z.im == 0.0;
}

static int s_is_finite_complex(hala_complex64_t z) {
    return isfinite(z.re) && isfinite(z.im);
}

static int s_is_nan_complex(hala_complex64_t z) {
    return isnan(z.re) || isnan(z.im);
}

static int s_valid_kind(hala_cx_function_kind_t kind) {
    return kind == HALA_CX_FUNCTION_LOG ||
           kind == HALA_CX_FUNCTION_SQRT ||
           kind == HALA_CX_FUNCTION_POWER;
}

static double s_arg_principal(hala_complex64_t z) {
    double arg = atan2(z.im, z.re);
    if (arg <= -HALA_COMPLEX_PI) {
        arg = HALA_COMPLEX_PI;
    }
    return arg;
}

static int32_t s_on_branch_cut(hala_complex64_t z) {
    return z.re < 0.0 && z.im == 0.0;
}

static int32_t s_near_branch_cut(hala_complex64_t z, double tol) {
    double effective_tol = s_clamp_tol(tol);
    return z.re < 0.0 && fabs(z.im) <= effective_tol;
}

static int32_t s_branch_sheet_shift(hala_complex64_t z, int branch) {
    double arg = s_arg_principal(z);

    if (branch == HALA_BRANCH_PRINCIPAL) {
        return 0;
    }
    if (branch == HALA_BRANCH_UPPER) {
        return arg < 0.0 ? 1 : 0;
    }
    if (branch == HALA_BRANCH_LOWER) {
        return (arg > 0.0 || s_on_branch_cut(z)) ? -1 : 0;
    }
    return (int32_t)branch;
}

static double s_arg_branch(hala_complex64_t z, int branch) {
    return s_arg_principal(z) +
           HALA_COMPLEX_TWO_PI * (double)s_branch_sheet_shift(z, branch);
}

static hala_complex64_t s_divide(hala_complex64_t a, hala_complex64_t b) {
    if (s_is_zero(b)) {
        return s_make(NAN, NAN);
    }

    if (fabs(b.re) >= fabs(b.im)) {
        double ratio = b.im / b.re;
        double denom = b.re + b.im * ratio;
        return s_make((a.re + a.im * ratio) / denom,
                      (a.im - a.re * ratio) / denom);
    }

    {
        double ratio = b.re / b.im;
        double denom = b.re * ratio + b.im;
        return s_make((a.re * ratio + a.im) / denom,
                      (a.im * ratio - a.re) / denom);
    }
}

static const char* s_result_summary(hala_complex64_t value,
                                    const hala_cx_branch_archive_t* archive,
                                    const hala_cx_singularity_record_t* record) {
    if (s_is_nan_complex(value)) {
        return "nan_result";
    }
    if (!s_is_finite_complex(value)) {
        return "nonfinite_result";
    }
    if (record->is_singular) {
        return "input_at_singularity";
    }
    if (record->near_singularity) {
        return "input_near_singularity";
    }
    if (archive->on_branch_cut) {
        return "input_on_branch_cut";
    }
    if (archive->near_branch_cut) {
        return "input_near_branch_cut";
    }
    if (archive->effective_sheet_index != 0) {
        return "shifted_branch";
    }
    return "principal_regular";
}

HALA_EXPORT hala_complex64_t hala_cadd(hala_complex64_t a, hala_complex64_t b) {
    return s_make(a.re + b.re, a.im + b.im);
}

HALA_EXPORT hala_complex64_t hala_csub(hala_complex64_t a, hala_complex64_t b) {
    return s_make(a.re - b.re, a.im - b.im);
}

HALA_EXPORT hala_complex64_t hala_cmul(hala_complex64_t a, hala_complex64_t b) {
    return s_make(a.re * b.re - a.im * b.im,
                  a.re * b.im + a.im * b.re);
}

HALA_EXPORT hala_complex64_t hala_cdiv(hala_complex64_t a, hala_complex64_t b) {
    return s_divide(a, b);
}

HALA_EXPORT hala_complex64_t hala_cconj(hala_complex64_t z) {
    return s_make(z.re, -z.im);
}

HALA_EXPORT double hala_cabs(hala_complex64_t z) {
    return hypot(z.re, z.im);
}

HALA_EXPORT double hala_carg(hala_complex64_t z) {
    return s_arg_principal(z);
}

HALA_EXPORT double hala_carg_branch(hala_complex64_t z, int branch) {
    return s_arg_branch(z, branch);
}

HALA_EXPORT hala_complex64_t hala_cpolar(double r, double theta) {
    return s_make(r * cos(theta), r * sin(theta));
}

HALA_EXPORT hala_complex64_t hala_cexp(hala_complex64_t z) {
    double exp_re = exp(z.re);
    return s_make(exp_re * cos(z.im), exp_re * sin(z.im));
}

HALA_EXPORT hala_complex64_t hala_clog(hala_complex64_t z) {
    return hala_clog_branch(z, HALA_BRANCH_PRINCIPAL);
}

HALA_EXPORT hala_complex64_t hala_clog_branch(hala_complex64_t z, int branch) {
    return s_make(log(hala_cabs(z)), s_arg_branch(z, branch));
}

HALA_EXPORT hala_complex64_t hala_csqrt(hala_complex64_t z) {
    return hala_csqrt_branch(z, HALA_BRANCH_PRINCIPAL);
}

HALA_EXPORT hala_complex64_t hala_csqrt_branch(hala_complex64_t z, int branch) {
    double magnitude;
    double half_arg;

    if (s_is_zero(z)) {
        return s_make(0.0, 0.0);
    }

    magnitude = sqrt(hala_cabs(z));
    half_arg = 0.5 * s_arg_branch(z, branch);
    return s_make(magnitude * cos(half_arg),
                  magnitude * sin(half_arg));
}

HALA_EXPORT hala_complex64_t hala_cpow(hala_complex64_t z, hala_complex64_t w) {
    return hala_cpow_branch(z, w, HALA_BRANCH_PRINCIPAL);
}

HALA_EXPORT hala_complex64_t hala_cpow_branch(hala_complex64_t z,
                                              hala_complex64_t w,
                                              int branch) {
    hala_complex64_t exponent;

    if (s_is_zero(z)) {
        if (s_is_zero(w)) {
            return s_make(1.0, 0.0);
        }
        if (w.im == 0.0 && w.re > 0.0) {
            return s_make(0.0, 0.0);
        }
    }

    exponent = hala_cmul(w, hala_clog_branch(z, branch));
    return hala_cexp(exponent);
}

HALA_EXPORT hala_complex64_t hala_csin(hala_complex64_t z) {
    return s_make(sin(z.re) * cosh(z.im),
                  cos(z.re) * sinh(z.im));
}

HALA_EXPORT hala_complex64_t hala_ccos(hala_complex64_t z) {
    return s_make(cos(z.re) * cosh(z.im),
                  -sin(z.re) * sinh(z.im));
}

HALA_EXPORT hala_complex64_t hala_ctan(hala_complex64_t z) {
    return s_divide(hala_csin(z), hala_ccos(z));
}

HALA_EXPORT hala_complex64_t hala_csinh(hala_complex64_t z) {
    return s_make(sinh(z.re) * cos(z.im),
                  cosh(z.re) * sin(z.im));
}

HALA_EXPORT hala_complex64_t hala_ccosh(hala_complex64_t z) {
    return s_make(cosh(z.re) * cos(z.im),
                  sinh(z.re) * sin(z.im));
}

HALA_EXPORT hala_complex64_t hala_ctanh(hala_complex64_t z) {
    return s_divide(hala_csinh(z), hala_ccosh(z));
}

HALA_EXPORT hala_status_t hala_cx_get_domain_descriptor(hala_cx_domain_descriptor_t* out) {
    if (!out) {
        return HALA_ERR_NULL_PTR;
    }
    *out = s_domain_descriptor;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_cx_capture_branch_archive(hala_cx_function_kind_t kind,
                                                         hala_complex64_t z,
                                                         int branch,
                                                         double tol,
                                                         hala_cx_branch_archive_t* out) {
    if (!out) {
        return HALA_ERR_NULL_PTR;
    }
    if (!s_valid_kind(kind)) {
        return HALA_ERR_INVALID_ARG;
    }

    out->function_kind = kind;
    out->requested_branch = branch;
    out->effective_sheet_index = s_branch_sheet_shift(z, branch);
    out->principal_argument = s_arg_principal(z);
    out->selected_argument = s_arg_branch(z, branch);
    out->argument_delta = out->selected_argument - out->principal_argument;
    out->on_branch_cut = s_on_branch_cut(z);
    out->near_branch_cut = s_near_branch_cut(z, tol);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_cx_capture_singularity_record(hala_cx_function_kind_t kind,
                                                             hala_complex64_t z,
                                                             double radius,
                                                             hala_cx_singularity_record_t* out) {
    double distance;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }
    if (!s_valid_kind(kind)) {
        return HALA_ERR_INVALID_ARG;
    }

    distance = hala_cabs(z);
    out->function_kind = kind;
    out->singularity = s_make(0.0, 0.0);
    out->distance_to_singularity = distance;
    out->neighbourhood_radius = s_clamp_tol(radius);
    out->is_singular = s_is_zero(z);
    out->near_singularity = distance <= out->neighbourhood_radius;
    out->on_branch_cut = s_on_branch_cut(z);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_cx_build_result_card(hala_cx_function_kind_t kind,
                                                    hala_complex64_t input,
                                                    hala_complex64_t value,
                                                    int branch,
                                                    double branch_tol,
                                                    double singularity_radius,
                                                    hala_cx_result_card_t* out) {
    hala_cx_branch_archive_t archive;
    hala_cx_singularity_record_t record;
    hala_status_t status;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }
    if (!s_valid_kind(kind)) {
        return HALA_ERR_INVALID_ARG;
    }

    status = hala_cx_capture_branch_archive(kind, input, branch, branch_tol, &archive);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_cx_capture_singularity_record(kind, input, singularity_radius, &record);
    if (status != HALA_OK) {
        return status;
    }

    out->function_kind = kind;
    out->output_magnitude = hala_cabs(value);
    out->input_principal_argument = archive.principal_argument;
    out->input_selected_argument = archive.selected_argument;
    out->effective_sheet_index = archive.effective_sheet_index;
    out->is_finite = s_is_finite_complex(value);
    out->on_branch_cut = archive.on_branch_cut;
    out->near_singularity = record.near_singularity;
    out->summary = s_result_summary(value, &archive, &record);
    return HALA_OK;
}

HALA_EXPORT int hala_cis_real(hala_complex64_t z, double tol) {
    return fabs(z.im) <= s_clamp_tol(tol);
}

HALA_EXPORT int hala_cis_imaginary(hala_complex64_t z, double tol) {
    return fabs(z.re) <= s_clamp_tol(tol);
}

HALA_EXPORT int hala_cis_finite(hala_complex64_t z) {
    return s_is_finite_complex(z);
}

HALA_EXPORT int hala_cis_nan(hala_complex64_t z) {
    return s_is_nan_complex(z);
}
