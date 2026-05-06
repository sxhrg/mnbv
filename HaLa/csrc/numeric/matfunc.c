#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif

#include "../include/hala_matfunc.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static int mf_validate_square_input(const hala_array_t* a, int* n_out) {
    if (!a || !n_out) return HALA_ERR_NULL_PTR;
    if (a->ndim != 2) return HALA_ERR_SHAPE;
    if (a->shape[0] != a->shape[1]) return HALA_ERR_SHAPE;
    if (a->shape[0] <= 0 || a->shape[0] > INT32_MAX) return HALA_ERR_INVALID_ARG;
    if (hala_dtype_is_complex(a->dtype)) return HALA_ERR_DTYPE;
    *n_out = (int)a->shape[0];
    return HALA_OK;
}

static int mf_copy_array_to_dense(const hala_array_t* a, double* out, int n) {
    int64_t count = (int64_t)n * (int64_t)n;
    if (!a || !out) return HALA_ERR_NULL_PTR;
    for (int64_t i = 0; i < count; ++i) out[i] = hala_array_get_f64(a, i);
    return HALA_OK;
}

static hala_array_t* mf_dense_to_array(const double* data, int n) {
    int64_t shape[2] = { n, n };
    hala_array_t* result = hala_array_empty(2, shape, HALA_F64);
    if (!result) return NULL;
    memcpy(result->data, data, (size_t)n * (size_t)n * sizeof(double));
    return result;
}

static void mf_zero(double* a, int n) {
    memset(a, 0, (size_t)n * (size_t)n * sizeof(double));
}

static void mf_eye(double* a, int n) {
    mf_zero(a, n);
    for (int i = 0; i < n; ++i) a[i * n + i] = 1.0;
}

static void mf_copy(const double* src, double* dst, int n) {
    memcpy(dst, src, (size_t)n * (size_t)n * sizeof(double));
}

static void mf_mul(const double* a, const double* b, double* c, int n) {
    mf_zero(c, n);
    for (int i = 0; i < n; ++i) {
        for (int k = 0; k < n; ++k) {
            double aik = a[i * n + k];
            for (int j = 0; j < n; ++j) c[i * n + j] += aik * b[k * n + j];
        }
    }
}

static void mf_add_scaled(const double* a, const double* b, double alpha, double beta, double* c, int n) {
    int count = n * n;
    for (int i = 0; i < count; ++i) c[i] = alpha * a[i] + beta * b[i];
}

static double mf_fro_norm(const double* a, int n) {
    double sum = 0.0;
    int count = n * n;
    for (int i = 0; i < count; ++i) sum += a[i] * a[i];
    return sqrt(sum);
}

static double mf_inf_norm(const double* a, int n) {
    double best = 0.0;
    for (int i = 0; i < n; ++i) {
        double row_sum = 0.0;
        for (int j = 0; j < n; ++j) row_sum += fabs(a[i * n + j]);
        if (row_sum > best) best = row_sum;
    }
    return best;
}

static int mf_solve_inplace(double* lu, double* b, int n) {
    for (int k = 0; k < n; ++k) {
        int pivot = k;
        double pivot_abs = fabs(lu[k * n + k]);
        for (int i = k + 1; i < n; ++i) {
            double value = fabs(lu[i * n + k]);
            if (value > pivot_abs) {
                pivot = i;
                pivot_abs = value;
            }
        }
        if (pivot_abs < 1e-15) return HALA_ERR_SINGULAR;
        if (pivot != k) {
            for (int j = 0; j < n; ++j) {
                double tmp = lu[k * n + j];
                lu[k * n + j] = lu[pivot * n + j];
                lu[pivot * n + j] = tmp;
                tmp = b[k * n + j];
                b[k * n + j] = b[pivot * n + j];
                b[pivot * n + j] = tmp;
            }
        }
        for (int i = k + 1; i < n; ++i) {
            double factor = lu[i * n + k] / lu[k * n + k];
            lu[i * n + k] = factor;
            for (int j = k + 1; j < n; ++j) lu[i * n + j] -= factor * lu[k * n + j];
            for (int j = 0; j < n; ++j) b[i * n + j] -= factor * b[k * n + j];
        }
    }
    for (int col = 0; col < n; ++col) {
        for (int i = n - 1; i >= 0; --i) {
            double sum = b[i * n + col];
            for (int j = i + 1; j < n; ++j) sum -= lu[i * n + j] * b[j * n + col];
            b[i * n + col] = sum / lu[i * n + i];
        }
    }
    return HALA_OK;
}

static int mf_inverse(const double* a, double* out, int n) {
    double* lu = (double*)malloc((size_t)n * (size_t)n * sizeof(double));
    if (!lu) return HALA_ERR_ALLOC;
    mf_copy(a, lu, n);
    mf_eye(out, n);
    {
        int status = mf_solve_inplace(lu, out, n);
        free(lu);
        return status;
    }
}

static double mf_spectral_norm_est_dense(const double* a, int n, int max_iter, double tol) {
    double* v = (double*)malloc((size_t)n * sizeof(double));
    double* w = (double*)malloc((size_t)n * sizeof(double));
    if (!v || !w) {
        free(v);
        free(w);
        return NAN;
    }
    for (int i = 0; i < n; ++i) v[i] = 1.0 / (double)n;
    {
        double sigma = 0.0;
        for (int iter = 0; iter < max_iter; ++iter) {
            double norm = 0.0;
            for (int i = 0; i < n; ++i) {
                double sum = 0.0;
                for (int j = 0; j < n; ++j) sum += a[i * n + j] * v[j];
                w[i] = sum;
                norm += sum * sum;
            }
            norm = sqrt(norm);
            if (norm < DBL_EPSILON) {
                sigma = 0.0;
                break;
            }
            if (fabs(norm - sigma) < tol) {
                sigma = norm;
                break;
            }
            sigma = norm;
            for (int i = 0; i < n; ++i) v[i] = w[i] / norm;
        }
        free(v);
        free(w);
        return sigma;
    }
}

static double mf_commutator_residual(const double* a, const double* f, int n) {
    double* af = (double*)malloc((size_t)n * (size_t)n * sizeof(double));
    double* fa = (double*)malloc((size_t)n * (size_t)n * sizeof(double));
    if (!af || !fa) {
        free(af);
        free(fa);
        return NAN;
    }
    mf_mul(a, f, af, n);
    mf_mul(f, a, fa, n);
    {
        double denom = mf_fro_norm(a, n);
        int count = n * n;
        double sum = 0.0;
        for (int i = 0; i < count; ++i) {
            double diff = af[i] - fa[i];
            sum += diff * diff;
        }
        free(af);
        free(fa);
        return denom > DBL_EPSILON ? sqrt(sum) / denom : sqrt(sum);
    }
}

static int mf_expm_dense(const double* a, int n, double* out, int* scaling_out, int* pade_out) {
    static const double coeffs[] = {
        1.0, 0.5, 0.1136363636363636, 0.01515151515151515,
        0.001262626262626263, 6.313131313131313e-05, 1.503126503126503e-06
    };
    const int q = 6;
    size_t bytes = (size_t)n * (size_t)n * sizeof(double);
    double* scaled = (double*)malloc(bytes);
    double* n_mat = (double*)malloc(bytes);
    double* d_mat = (double*)malloc(bytes);
    double* power = (double*)malloc(bytes);
    double* tmp = (double*)malloc(bytes);
    double norm = mf_inf_norm(a, n);
    int scaling = 0;
    double factor = 1.0;
    if (!scaled || !n_mat || !d_mat || !power || !tmp) {
        free(scaled); free(n_mat); free(d_mat); free(power); free(tmp);
        return HALA_ERR_ALLOC;
    }
    while (norm * factor > 0.5) {
        scaling++;
        factor *= 0.5;
    }
    for (int i = 0; i < n * n; ++i) scaled[i] = a[i] * factor;
    mf_eye(n_mat, n);
    mf_eye(d_mat, n);
    mf_eye(power, n);
    for (int k = 1; k <= q; ++k) {
        mf_mul(power, scaled, tmp, n);
        mf_copy(tmp, power, n);
        for (int i = 0; i < n * n; ++i) {
            n_mat[i] += coeffs[k] * power[i];
            d_mat[i] += ((k & 1) ? -coeffs[k] : coeffs[k]) * power[i];
        }
    }
    mf_copy(n_mat, out, n);
    if (mf_solve_inplace(d_mat, out, n) != HALA_OK) {
        free(scaled); free(n_mat); free(d_mat); free(power); free(tmp);
        return HALA_ERR_SINGULAR;
    }
    for (int i = 0; i < scaling; ++i) {
        mf_mul(out, out, tmp, n);
        mf_copy(tmp, out, n);
    }
    if (scaling_out) *scaling_out = scaling;
    if (pade_out) *pade_out = q;
    free(scaled); free(n_mat); free(d_mat); free(power); free(tmp);
    return HALA_OK;
}

static int mf_sqrtm_dense(const double* a, int n, double* out) {
    size_t bytes = (size_t)n * (size_t)n * sizeof(double);
    double* y = (double*)malloc(bytes);
    double* z = (double*)malloc(bytes);
    double* y_next = (double*)malloc(bytes);
    double* z_next = (double*)malloc(bytes);
    double* z_inv = (double*)malloc(bytes);
    double* y_inv = (double*)malloc(bytes);
    double* tmp = (double*)malloc(bytes);
    if (!y || !z || !y_next || !z_next || !z_inv || !y_inv || !tmp) {
        free(y); free(z); free(y_next); free(z_next); free(z_inv); free(y_inv); free(tmp);
        return HALA_ERR_ALLOC;
    }
    mf_copy(a, y, n);
    mf_eye(z, n);
    for (int iter = 0; iter < 100; ++iter) {
        if (mf_inverse(z, z_inv, n) != HALA_OK || mf_inverse(y, y_inv, n) != HALA_OK) {
            free(y); free(z); free(y_next); free(z_next); free(z_inv); free(y_inv); free(tmp);
            return HALA_ERR_SINGULAR;
        }
        mf_add_scaled(y, z_inv, 0.5, 0.5, y_next, n);
        mf_add_scaled(z, y_inv, 0.5, 0.5, z_next, n);
        mf_add_scaled(y_next, y, 1.0, -1.0, tmp, n);
        mf_copy(y_next, y, n);
        mf_copy(z_next, z, n);
        if (mf_fro_norm(tmp, n) < 1e-14 * mf_fro_norm(y, n) + 1e-30) break;
    }
    mf_copy(y, out, n);
    free(y); free(z); free(y_next); free(z_next); free(z_inv); free(y_inv); free(tmp);
    return HALA_OK;
}

static int mf_logm_dense(const double* a, int n, double* out) {
    size_t bytes = (size_t)n * (size_t)n * sizeof(double);
    double* x = (double*)malloc(bytes);
    double* identity = (double*)malloc(bytes);
    double* tmp = (double*)malloc(bytes);
    double* xm1 = (double*)malloc(bytes);
    double* power = (double*)malloc(bytes);
    int scaling = 0;
    if (!x || !identity || !tmp || !xm1 || !power) {
        free(x); free(identity); free(tmp); free(xm1); free(power);
        return HALA_ERR_ALLOC;
    }
    mf_copy(a, x, n);
    mf_eye(identity, n);
    for (; scaling < 50; ++scaling) {
        mf_add_scaled(x, identity, 1.0, -1.0, tmp, n);
        if (mf_fro_norm(tmp, n) < 0.5) break;
        if (mf_sqrtm_dense(x, n, tmp) != HALA_OK) {
            free(x); free(identity); free(tmp); free(xm1); free(power);
            return HALA_ERR_CONVERGENCE;
        }
        mf_copy(tmp, x, n);
    }
    mf_add_scaled(x, identity, 1.0, -1.0, xm1, n);
    mf_copy(xm1, power, n);
    mf_zero(out, n);
    for (int k = 1; k <= 30; ++k) {
        double coeff = ((k & 1) ? 1.0 : -1.0) / (double)k;
        for (int i = 0; i < n * n; ++i) out[i] += coeff * power[i];
        if (k < 30) {
            mf_mul(power, xm1, tmp, n);
            mf_copy(tmp, power, n);
            if (mf_fro_norm(power, n) < 1e-15) break;
        }
    }
    {
        double scale = 1.0;
        for (int i = 0; i < scaling; ++i) scale *= 2.0;
        for (int i = 0; i < n * n; ++i) out[i] *= scale;
    }
    free(x); free(identity); free(tmp); free(xm1); free(power);
    return HALA_OK;
}

static int mf_powm_dense(const double* a, int n, double p, double* out, int* scaling_out, int* pade_out) {
    size_t bytes = (size_t)n * (size_t)n * sizeof(double);
    double* log_value = (double*)malloc(bytes);
    if (!log_value) return HALA_ERR_ALLOC;
    if (mf_logm_dense(a, n, log_value) != HALA_OK) {
        free(log_value);
        return HALA_ERR_CONVERGENCE;
    }
    for (int i = 0; i < n * n; ++i) log_value[i] *= p;
    {
        int status = mf_expm_dense(log_value, n, out, scaling_out, pade_out);
        free(log_value);
        return status;
    }
}

static int mf_sinm_dense(const double* a, int n, double* out) {
    size_t bytes = (size_t)n * (size_t)n * sizeof(double);
    double* a2 = (double*)malloc(bytes);
    double* term = (double*)malloc(bytes);
    double* tmp = (double*)malloc(bytes);
    if (!a2 || !term || !tmp) {
        free(a2); free(term); free(tmp);
        return HALA_ERR_ALLOC;
    }
    mf_mul(a, a, a2, n);
    mf_copy(a, term, n);
    mf_copy(a, out, n);
    for (int k = 0; k < 24; ++k) {
        double scale = -1.0 / ((double)(2 * k + 2) * (double)(2 * k + 3));
        mf_mul(term, a2, tmp, n);
        for (int i = 0; i < n * n; ++i) {
            term[i] = tmp[i] * scale;
            out[i] += term[i];
        }
        if (mf_fro_norm(term, n) < 1e-15) break;
    }
    free(a2); free(term); free(tmp);
    return HALA_OK;
}

static int mf_cosm_dense(const double* a, int n, double* out) {
    size_t bytes = (size_t)n * (size_t)n * sizeof(double);
    double* a2 = (double*)malloc(bytes);
    double* term = (double*)malloc(bytes);
    double* tmp = (double*)malloc(bytes);
    if (!a2 || !term || !tmp) {
        free(a2); free(term); free(tmp);
        return HALA_ERR_ALLOC;
    }
    mf_mul(a, a, a2, n);
    mf_eye(term, n);
    mf_eye(out, n);
    for (int k = 0; k < 24; ++k) {
        double scale = -1.0 / ((double)(2 * k + 1) * (double)(2 * k + 2));
        mf_mul(term, a2, tmp, n);
        for (int i = 0; i < n * n; ++i) {
            term[i] = tmp[i] * scale;
            out[i] += term[i];
        }
        if (mf_fro_norm(term, n) < 1e-15) break;
    }
    free(a2); free(term); free(tmp);
    return HALA_OK;
}

static hala_matfunc_result_t mf_make_error_result(int status) {
    hala_matfunc_result_t result;
    memset(&result, 0, sizeof(result));
    result.status = status;
    return result;
}

static hala_matfunc_result_t mf_eval(const hala_array_t* a, int32_t func, double param) {
    hala_matfunc_result_t result = mf_make_error_result(HALA_ERR_INVALID_ARG);
    double* input = NULL;
    double* output = NULL;
    int n = 0;
    int status = mf_validate_square_input(a, &n);
    int scaling = 0;
    int pade_order = 0;
    if (status != HALA_OK) return mf_make_error_result(status);
    input = (double*)malloc((size_t)n * (size_t)n * sizeof(double));
    output = (double*)malloc((size_t)n * (size_t)n * sizeof(double));
    if (!input || !output) {
        free(input); free(output);
        return mf_make_error_result(HALA_ERR_ALLOC);
    }
    mf_copy_array_to_dense(a, input, n);
    switch (func) {
        case HALA_MFUNC_EXP: status = mf_expm_dense(input, n, output, &scaling, &pade_order); break;
        case HALA_MFUNC_LOG: status = mf_logm_dense(input, n, output); break;
        case HALA_MFUNC_SQRT: status = mf_sqrtm_dense(input, n, output); break;
        case HALA_MFUNC_POW: status = mf_powm_dense(input, n, param, output, &scaling, &pade_order); break;
        case HALA_MFUNC_SIN: status = mf_sinm_dense(input, n, output); break;
        case HALA_MFUNC_COS: status = mf_cosm_dense(input, n, output); break;
        default: status = HALA_ERR_INVALID_ARG; break;
    }
    if (status != HALA_OK) {
        free(input); free(output);
        return mf_make_error_result(status);
    }
    result.result = mf_dense_to_array(output, n);
    if (!result.result) {
        free(input); free(output);
        return mf_make_error_result(HALA_ERR_ALLOC);
    }
    result.evidence.frobenius_residual = mf_commutator_residual(input, output, n);
    result.evidence.spectral_norm_est = mf_spectral_norm_est_dense(output, n, 24, 1e-12);
    result.evidence.scaling_squarings = scaling;
    result.evidence.pade_order = pade_order;
    result.status = HALA_OK;
    free(input);
    free(output);
    return result;
}

HALA_EXPORT hala_matfunc_result_t hala_expm(const hala_array_t* a) {
    return mf_eval(a, HALA_MFUNC_EXP, 0.0);
}

HALA_EXPORT int hala_expm_small(const double* a, int n, double* out) {
    if (!a || !out) return HALA_ERR_NULL_PTR;
    if (n <= 0 || n > HALA_MATFUNC_SMALL_N) return HALA_ERR_INVALID_ARG;
    return mf_expm_dense(a, n, out, NULL, NULL);
}

HALA_EXPORT hala_matfunc_result_t hala_logm(const hala_array_t* a) {
    return mf_eval(a, HALA_MFUNC_LOG, 0.0);
}

HALA_EXPORT hala_matfunc_result_t hala_sqrtm(const hala_array_t* a) {
    return mf_eval(a, HALA_MFUNC_SQRT, 0.0);
}

HALA_EXPORT hala_matfunc_result_t hala_powm(const hala_array_t* a, double p) {
    return mf_eval(a, HALA_MFUNC_POW, p);
}

HALA_EXPORT hala_matfunc_result_t hala_sinm(const hala_array_t* a) {
    return mf_eval(a, HALA_MFUNC_SIN, 0.0);
}

HALA_EXPORT hala_matfunc_result_t hala_cosm(const hala_array_t* a) {
    return mf_eval(a, HALA_MFUNC_COS, 0.0);
}

HALA_EXPORT double hala_norm_frobenius(const hala_array_t* a) {
    double* dense = NULL;
    int n = 0;
    if (mf_validate_square_input(a, &n) != HALA_OK) return NAN;
    dense = (double*)malloc((size_t)n * (size_t)n * sizeof(double));
    if (!dense) return NAN;
    mf_copy_array_to_dense(a, dense, n);
    {
        double value = mf_fro_norm(dense, n);
        free(dense);
        return value;
    }
}

HALA_EXPORT double hala_norm_spectral(const hala_array_t* a, int max_iter, double tol) {
    double* dense = NULL;
    int n = 0;
    if (mf_validate_square_input(a, &n) != HALA_OK) return NAN;
    dense = (double*)malloc((size_t)n * (size_t)n * sizeof(double));
    if (!dense) return NAN;
    mf_copy_array_to_dense(a, dense, n);
    {
        double value = mf_spectral_norm_est_dense(dense, n, max_iter > 0 ? max_iter : 24, tol > 0.0 ? tol : 1e-12);
        free(dense);
        return value;
    }
}

HALA_EXPORT hala_matfunc_result_t hala_matfunc(const hala_matfunc_req_t* req) {
    if (!req) return mf_make_error_result(HALA_ERR_NULL_PTR);
    return mf_eval(req->A, req->func, req->param);
}

HALA_EXPORT void hala_matfunc_result_free(hala_matfunc_result_t* r) {
    if (!r) return;
    if (r->result) {
        hala_array_decref(r->result);
        r->result = NULL;
    }
    memset(&r->evidence, 0, sizeof(r->evidence));
    r->status = HALA_OK;
}
