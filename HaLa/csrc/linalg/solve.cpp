/**
 * solve.cpp - Linear solvers and matrix utility functions
 *
 * hala_solve  - Solve Ax = b (square: LU, overdetermined: QR lstsq)
 * hala_lstsq  - Least squares via QR (overdetermined) or min-norm via SVD (underdetermined)
 * hala_det    - Determinant via LU
 * hala_inv    - Matrix inverse via LU solve with identity
 * hala_pinv   - Pseudoinverse via SVD
 * hala_norm   - Matrix/vector norms (Frobenius, 1-norm, inf-norm, 2-norm)
 * hala_trace  - Sum of diagonal elements
 * hala_rank   - Numerical rank via SVD
 * hala_cond   - Condition number via SVD (ratio of largest/smallest singular value)
 *
 * Document: HaLa-PLAN-04, Topics 02/04
 */
#define HALA_BUILDING
#include "hala_linalg.h"
#include "hala_memory.h"

#include <cmath>
#include <cstring>
#include <cstdlib>

static inline int64_t idx(int64_t r, int64_t c, int64_t cols) {
    return r * cols + c;
}

static double vector_norm_negative_one(const hala_array_t* A) {
    if (!A || A->size == 0) return 0.0;

    double reciprocal_sum = 0.0;
    for (int64_t i = 0; i < A->size; i++) {
        double abs_value = std::fabs(hala_array_get_f64(A, i));
        if (abs_value == 0.0) return 0.0;
        reciprocal_sum += 1.0 / abs_value;
    }

    return reciprocal_sum > 0.0 ? 1.0 / reciprocal_sum : 0.0;
}

static double matrix_min_abs_column_sum(const hala_array_t* A) {
    if (!A || A->ndim != 2) return 0.0;

    const int64_t m = A->shape[0];
    const int64_t n = A->shape[1];
    if (m == 0 || n == 0) return 0.0;

    double min_sum = INFINITY;
    for (int64_t j = 0; j < n; j++) {
        double col_sum = 0.0;
        for (int64_t i = 0; i < m; i++)
            col_sum += std::fabs(hala_array_get_f64(A, idx(i, j, n)));
        if (col_sum < min_sum) min_sum = col_sum;
    }

    return std::isfinite(min_sum) ? min_sum : 0.0;
}

static hala_array_t* lstsq_min_norm_via_svd(
    const hala_array_t* A,
    const hala_array_t* b,
    bool b_is_1d,
    int64_t nrhs)
{
    const int64_t m = A->shape[0];
    const int64_t n = A->shape[1];
    hala_svd_result_t svd = hala_svd(A);
    if (!svd.U || !svd.S || !svd.Vt) {
        hala_svd_free(&svd);
        return nullptr;
    }

    const int64_t k = svd.S->size;
    const double s_max = (k > 0) ? hala_array_get_f64(svd.S, 0) : 0.0;
    const double tol = 1e-14 * s_max * (double)HALA_MAX(m, n);
    const double* Ud = (const double*)svd.U->data;
    const double* Vtd = (const double*)svd.Vt->data;
    const int64_t u_cols = svd.U->shape[1];
    const int64_t vt_cols = svd.Vt->shape[1];

    hala_array_t* x;
    if (b_is_1d) {
        int64_t shape1[1] = {n};
        x = hala_array_zeros(1, shape1, HALA_F64);
    } else {
        int64_t shape2[2] = {n, nrhs};
        x = hala_array_zeros(2, shape2, HALA_F64);
    }
    if (!x) {
        hala_svd_free(&svd);
        return nullptr;
    }

    double* utb = (double*)hala_alloc(sizeof(double) * (size_t)k);
    if (!utb) {
        hala_svd_free(&svd);
        hala_array_decref(x);
        return nullptr;
    }

    for (int64_t rhs = 0; rhs < nrhs; rhs++) {
        for (int64_t l = 0; l < k; l++) {
            double sum = 0.0;
            for (int64_t row = 0; row < m; row++) {
                const double bval = b_is_1d
                    ? hala_array_get_f64(b, row)
                    : hala_array_get_f64(b, idx(row, rhs, nrhs));
                sum += Ud[idx(row, l, u_cols)] * bval;
            }
            utb[l] = sum;
        }

        for (int64_t col = 0; col < n; col++) {
            double sum = 0.0;
            for (int64_t l = 0; l < k; l++) {
                const double singular_value = hala_array_get_f64(svd.S, l);
                if (singular_value <= tol) {
                    continue;
                }
                sum += Vtd[idx(l, col, vt_cols)] * (utb[l] / singular_value);
            }
            if (b_is_1d) {
                hala_array_set_f64(x, col, sum);
            } else {
                hala_array_set_f64(x, idx(col, rhs, nrhs), sum);
            }
        }
    }

    hala_free(utb);
    hala_svd_free(&svd);
    return x;
}

extern "C" {

/* ── hala_solve: Ax = b ────────────────────────────────────────── */
/* Square: LU with partial pivoting.
 * Overdetermined (m > n): delegates to hala_lstsq.
 * Underdetermined (m < n): not supported, returns NULL. */

HALA_EXPORT hala_array_t* hala_solve(const hala_array_t* A, const hala_array_t* b) {
    if (!A || !b) return nullptr;
    if (A->ndim != 2) return nullptr;

    const int64_t m = A->shape[0];
    const int64_t n = A->shape[1];

    /* Overdetermined: delegate to least-squares */
    if (m > n) return hala_lstsq(A, b);

    /* Underdetermined: not supported via solve (use lstsq or pinv) */
    if (m < n) return nullptr;

    /* Square case: LU solve */
    /* b can be 1D (n,) or 2D (n, nrhs) */
    int64_t nrhs = 1;
    bool b_is_1d = (b->ndim == 1);
    if (b->ndim == 2) {
        if (b->shape[0] != n) return nullptr;
        nrhs = b->shape[1];
    } else if (b->ndim == 1) {
        if (b->size != n) return nullptr;
    } else {
        return nullptr;
    }

    hala_lu_result_t lu = hala_lu(A);
    if (!lu.L || !lu.U || !lu.piv) {
        hala_lu_free(&lu);
        return nullptr;
    }

    double* Ld = (double*)lu.L->data;
    double* Ud = (double*)lu.U->data;
    int64_t l_cols = lu.L->shape[1]; /* k = min(m,n) = n for square */
    int64_t u_cols = lu.U->shape[1]; /* n */

    /* Compute relative singularity threshold from U diagonal */
    double u_max = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double d = std::fabs(Ud[idx(i, i, u_cols)]);
        if (d > u_max) u_max = d;
    }
    double sing_tol = u_max * 2.2204460492503131e-16 * (double)n;
    if (sing_tol < 1e-300) sing_tol = 1e-300;

    /* Create output */
    hala_array_t* x;
    if (b_is_1d) {
        int64_t shape1[1] = {n};
        x = hala_array_zeros(1, shape1, HALA_F64);
    } else {
        int64_t shape2[2] = {n, nrhs};
        x = hala_array_zeros(2, shape2, HALA_F64);
    }
    if (!x) { hala_lu_free(&lu); return nullptr; }

    double* col = (double*)hala_alloc(sizeof(double) * (size_t)n);
    double* y   = (double*)hala_alloc(sizeof(double) * (size_t)n);
    if (!col || !y) {
        hala_free(col); hala_free(y);
        hala_lu_free(&lu); hala_array_decref(x);
        return nullptr;
    }

    for (int64_t rhs = 0; rhs < nrhs; rhs++) {
        /* Apply permutation: col = P * b_col */
        for (int64_t i = 0; i < n; i++) {
            int64_t src_row = lu.piv[i];
            if (b_is_1d)
                col[i] = hala_array_get_f64(b, src_row);
            else
                col[i] = hala_array_get_f64(b, idx(src_row, rhs, nrhs));
        }

        /* Forward substitution: Ly = Pb (L has unit diagonal) */
        for (int64_t i = 0; i < n; i++) {
            double sum = col[i];
            for (int64_t j = 0; j < i; j++)
                sum -= Ld[idx(i, j, l_cols)] * y[j];
            y[i] = sum;
        }

        /* Back substitution: Ux = y */
        for (int64_t i = n - 1; i >= 0; i--) {
            double sum = y[i];
            for (int64_t j = i + 1; j < n; j++)
                sum -= Ud[idx(i, j, u_cols)] * col[j];
            double diag = Ud[idx(i, i, u_cols)];
            if (std::fabs(diag) < sing_tol) {
                /* Singular or near-singular */
                hala_free(col); hala_free(y);
                hala_lu_free(&lu); hala_array_decref(x);
                return nullptr;
            }
            col[i] = sum / diag;
        }

        /* Write result */
        for (int64_t i = 0; i < n; i++) {
            if (b_is_1d)
                hala_array_set_f64(x, i, col[i]);
            else
                hala_array_set_f64(x, idx(i, rhs, nrhs), col[i]);
        }
    }

    hala_free(col);
    hala_free(y);
    hala_lu_free(&lu);
    return x;
}

/* ── hala_det: determinant via LU ──────────────────────────────── */

HALA_EXPORT double hala_det(const hala_array_t* A) {
    if (!A || A->ndim != 2 || A->shape[0] != A->shape[1])
        return 0.0;

    const int64_t n = A->shape[0];
    if (n == 0) return 1.0;

    hala_lu_result_t lu = hala_lu(A);
    if (!lu.U) { hala_lu_free(&lu); return 0.0; }

    double* Ud = (double*)lu.U->data;
    double det = (lu.n_swaps % 2 == 0) ? 1.0 : -1.0;

    for (int64_t i = 0; i < n; i++)
        det *= Ud[idx(i, i, n)];

    hala_lu_free(&lu);
    return det;
}

/* ── hala_inv: inverse via solving A * X = I ───────────────────── */

HALA_EXPORT hala_array_t* hala_inv(const hala_array_t* A) {
    if (!A || A->ndim != 2 || A->shape[0] != A->shape[1])
        return nullptr;

    const int64_t n = A->shape[0];
    hala_array_t* I = hala_array_eye(n, HALA_F64);
    if (!I) return nullptr;

    hala_array_t* result = hala_solve(A, I);
    hala_array_decref(I);
    return result;
}

/* ── hala_lstsq: least squares via QR ──────────────────────────── */

HALA_EXPORT hala_array_t* hala_lstsq(const hala_array_t* A, const hala_array_t* b) {
    if (!A || !b || A->ndim != 2) return nullptr;

    const int64_t m = A->shape[0];
    const int64_t n = A->shape[1];

    bool b_is_1d = (b->ndim == 1);
    int64_t nrhs = 1;
    if (b->ndim == 2) {
        if (b->shape[0] != m) return nullptr;
        nrhs = b->shape[1];
    } else if (b->ndim == 1) {
        if (b->size != m) return nullptr;
    } else {
        return nullptr;
    }

    if (m < n) {
        return lstsq_min_norm_via_svd(A, b, b_is_1d, nrhs);
    }

    /* QR decomposition: A = Q * R */
    hala_qr_result_t qr = hala_qr(A);
    if (!qr.Q || !qr.R) { hala_qr_free(&qr); return nullptr; }

    double* Qd = (double*)qr.Q->data;  /* m x m */
    double* Rd = (double*)qr.R->data;   /* m x n */

    /* Create output x (n,) or (n, nrhs) */
    hala_array_t* x;
    if (b_is_1d) {
        int64_t shape1[1] = {n};
        x = hala_array_zeros(1, shape1, HALA_F64);
    } else {
        int64_t shape2[2] = {n, nrhs};
        x = hala_array_zeros(2, shape2, HALA_F64);
    }
    if (!x) { hala_qr_free(&qr); return nullptr; }

    double* qtb = (double*)hala_alloc(sizeof(double) * (size_t)m);
    if (!qtb) { hala_qr_free(&qr); hala_array_decref(x); return nullptr; }

    for (int64_t rhs = 0; rhs < nrhs; rhs++) {
        /* Compute Q^T * b */
        for (int64_t i = 0; i < m; i++) {
            double sum = 0.0;
            for (int64_t j = 0; j < m; j++) {
                double bval;
                if (b_is_1d)
                    bval = hala_array_get_f64(b, j);
                else
                    bval = hala_array_get_f64(b, idx(j, rhs, nrhs));
                sum += Qd[idx(j, i, m)] * bval; /* Q^T[i,j] = Q[j,i] */
            }
            qtb[i] = sum;
        }

        /* Back substitution on R[0:n, 0:n] * x = qtb[0:n] */
        for (int64_t i = n - 1; i >= 0; i--) {
            double sum = qtb[i];
            for (int64_t j = i + 1; j < n; j++) {
                double xj;
                if (b_is_1d)
                    xj = hala_array_get_f64(x, j);
                else
                    xj = hala_array_get_f64(x, idx(j, rhs, nrhs));
                sum -= Rd[idx(i, j, n)] * xj;
            }
            double diag = Rd[idx(i, i, n)];
            if (std::fabs(diag) < 1e-300) {
                hala_free(qtb); hala_qr_free(&qr); hala_array_decref(x);
                return nullptr;
            }
            double val = sum / diag;
            if (b_is_1d)
                hala_array_set_f64(x, i, val);
            else
                hala_array_set_f64(x, idx(i, rhs, nrhs), val);
        }
    }

    hala_free(qtb);
    hala_qr_free(&qr);
    return x;
}

/* ── hala_pinv: pseudoinverse via SVD ──────────────────────────── */

HALA_EXPORT hala_array_t* hala_pinv(const hala_array_t* A) {
    if (!A || A->ndim != 2) return nullptr;

    const int64_t m = A->shape[0];
    const int64_t n = A->shape[1];

    hala_svd_result_t svd = hala_svd(A);
    if (!svd.U || !svd.S || !svd.Vt) {
        hala_svd_free(&svd);
        return nullptr;
    }

    const int64_t k = svd.S->size; /* min(m, n) */

    /* Tolerance for zero singular values */
    double s_max = hala_array_get_f64(svd.S, 0);
    double tol = 1e-14 * s_max * (double)HALA_MAX(m, n);

    /* pinv(A) = V * diag(1/s_i) * U^T  (n x m) */
    int64_t shape_out[2] = {n, m};
    hala_array_t* result = hala_array_zeros(2, shape_out, HALA_F64);
    if (!result) { hala_svd_free(&svd); return nullptr; }

    double* Ud  = (double*)svd.U->data;   /* m x m or appropriate */
    double* Vtd = (double*)svd.Vt->data;  /* n x n or appropriate */
    double* out = (double*)result->data;

    int64_t u_cols = svd.U->shape[1];
    int64_t vt_cols = svd.Vt->shape[1];

    /* result[i][j] = sum_l V[i][l] * (1/s_l) * U[j][l] */
    /* V[i][l] = Vt[l][i], U[j][l] = U[j][l] */
    for (int64_t l = 0; l < k; l++) {
        double s = hala_array_get_f64(svd.S, l);
        if (s <= tol) continue;
        double inv_s = 1.0 / s;

        for (int64_t i = 0; i < n; i++) {
            double v_il = Vtd[idx(l, i, vt_cols)]; /* Vt[l][i] = V[i][l] */
            double vi_scaled = v_il * inv_s;
            for (int64_t j = 0; j < m; j++) {
                out[idx(i, j, m)] += vi_scaled * Ud[idx(j, l, u_cols)];
            }
        }
    }

    hala_svd_free(&svd);
    return result;
}

/* ── hala_norm ─────────────────────────────────────────────────── */

HALA_EXPORT double hala_norm(const hala_array_t* A, int ord) {
    if (!A) return 0.0;

    /* Vector norm for 1D arrays */
    if (A->ndim == 1) {
        double result = 0.0;
        if (ord == 2 || ord == 0) {
            /* Euclidean norm (ord==0 treated as Frobenius/2-norm for vectors) */
            for (int64_t i = 0; i < A->size; i++) {
                double v = hala_array_get_f64(A, i);
                result += v * v;
            }
            return std::sqrt(result);
        } else if (ord == 1) {
            for (int64_t i = 0; i < A->size; i++)
                result += std::fabs(hala_array_get_f64(A, i));
            return result;
        } else if (ord == -1) {
            return vector_norm_negative_one(A);
        }
        return 0.0;
    }

    if (A->ndim != 2) return 0.0;

    const int64_t m = A->shape[0];
    const int64_t n = A->shape[1];

    if (ord == 0) {
        /* Frobenius norm */
        double sum = 0.0;
        for (int64_t i = 0; i < m * n; i++) {
            double v = hala_array_get_f64(A, i);
            sum += v * v;
        }
        return std::sqrt(sum);
    } else if (ord == 1) {
        /* Max absolute column sum */
        double max_sum = 0.0;
        for (int64_t j = 0; j < n; j++) {
            double col_sum = 0.0;
            for (int64_t i = 0; i < m; i++)
                col_sum += std::fabs(hala_array_get_f64(A, idx(i, j, n)));
            if (col_sum > max_sum) max_sum = col_sum;
        }
        return max_sum;
    } else if (ord == -1) {
        return matrix_min_abs_column_sum(A);
    } else if (ord == 2) {
        /* Spectral norm: largest singular value */
        hala_svd_result_t svd = hala_svd(A);
        if (!svd.S) { hala_svd_free(&svd); return 0.0; }
        double s = hala_array_get_f64(svd.S, 0);
        hala_svd_free(&svd);
        return s;
    }

    return 0.0;
}

/* ── hala_trace ────────────────────────────────────────────────── */

HALA_EXPORT double hala_trace(const hala_array_t* A) {
    if (!A || A->ndim != 2) return 0.0;

    const int64_t m = A->shape[0];
    const int64_t n = A->shape[1];
    const int64_t k = HALA_MIN(m, n);

    double sum = 0.0;
    for (int64_t i = 0; i < k; i++)
        sum += hala_array_get_f64(A, idx(i, i, n));
    return sum;
}

/* ── hala_rank: numerical rank via SVD ─────────────────────────── */

HALA_EXPORT int64_t hala_rank(const hala_array_t* A, double tol) {
    if (!A || A->ndim != 2) return 0;

    hala_svd_result_t svd = hala_svd(A);
    if (!svd.S) { hala_svd_free(&svd); return 0; }

    const int64_t k = svd.S->size;
    if (k == 0) { hala_svd_free(&svd); return 0; }

    /* Default tolerance if tol <= 0 */
    double s_max = hala_array_get_f64(svd.S, 0);
    if (tol <= 0.0) {
        int64_t max_dim = HALA_MAX(A->shape[0], A->shape[1]);
        tol = s_max * (double)max_dim * 2.2204460492503131e-16; /* eps */
    }

    int64_t rank = 0;
    for (int64_t i = 0; i < k; i++) {
        if (hala_array_get_f64(svd.S, i) > tol)
            rank++;
    }

    hala_svd_free(&svd);
    return rank;
}

/* ── hala_cond: condition number via SVD ───────────────────────── */

HALA_EXPORT double hala_cond(const hala_array_t* A) {
    if (!A || A->ndim != 2) return 0.0;

    hala_svd_result_t svd = hala_svd(A);
    if (!svd.S || svd.S->size == 0) {
        hala_svd_free(&svd);
        return 0.0;
    }

    double s_max = hala_array_get_f64(svd.S, 0);
    double s_min = hala_array_get_f64(svd.S, svd.S->size - 1);

    hala_svd_free(&svd);

    if (s_min < 1e-300) return INFINITY;
    return s_max / s_min;
}

} /* extern "C" */
