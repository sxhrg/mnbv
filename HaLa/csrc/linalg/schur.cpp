/**
 * schur.cpp - Real Schur decomposition
 *
 * A = Q * T * Q^T where T is quasi-upper-triangular (real Schur form).
 * Real eigenvalues appear on the diagonal of T.
 * Complex conjugate pairs appear as 2x2 blocks on the diagonal.
 *
 * Algorithm: Hessenberg reduction + implicit single-shift QR iteration.
 * Reuses the Hessenberg infrastructure from eigen.cpp.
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

static inline double safe_hypot_schur(double a, double b) {
    a = std::fabs(a); b = std::fabs(b);
    if (a > b) { double t = b / a; return a * std::sqrt(1.0 + t * t); }
    if (b > 0.0) { double t = a / b; return b * std::sqrt(1.0 + t * t); }
    return 0.0;
}

/*
 * Hessenberg reduction via Householder reflections.
 * H is overwritten to upper Hessenberg form.
 * Q accumulates the similarity transformation.
 */
static void schur_hessenberg(double* H, int64_t n, double* Q) {
    std::memset(Q, 0, sizeof(double) * (size_t)(n * n));
    for (int64_t i = 0; i < n; i++) Q[idx(i, i, n)] = 1.0;

    double* v = (double*)hala_alloc(sizeof(double) * (size_t)n);
    if (!v) return;

    for (int64_t k = 0; k < n - 2; k++) {
        int64_t len = n - k - 1;
        double norm_sq = 0.0;
        for (int64_t i = 0; i < len; i++) {
            v[i] = H[idx(k + 1 + i, k, n)];
            norm_sq += v[i] * v[i];
        }
        double alpha = std::sqrt(norm_sq);
        if (alpha < 1e-300) continue;

        double sign = (v[0] >= 0.0) ? 1.0 : -1.0;
        v[0] += sign * alpha;
        double v_sq = 0.0;
        for (int64_t i = 0; i < len; i++) v_sq += v[i] * v[i];
        if (v_sq < 1e-300) continue;
        double beta = 2.0 / v_sq;

        /* Left: H[k+1:n, k:n] */
        for (int64_t j = k; j < n; j++) {
            double dot = 0.0;
            for (int64_t i = 0; i < len; i++)
                dot += v[i] * H[idx(k + 1 + i, j, n)];
            dot *= beta;
            for (int64_t i = 0; i < len; i++)
                H[idx(k + 1 + i, j, n)] -= dot * v[i];
        }
        /* Right: H[0:n, k+1:n] */
        for (int64_t i = 0; i < n; i++) {
            double dot = 0.0;
            for (int64_t j = 0; j < len; j++)
                dot += H[idx(i, k + 1 + j, n)] * v[j];
            dot *= beta;
            for (int64_t j = 0; j < len; j++)
                H[idx(i, k + 1 + j, n)] -= dot * v[j];
        }
        /* Q accumulation */
        for (int64_t i = 0; i < n; i++) {
            double dot = 0.0;
            for (int64_t j = 0; j < len; j++)
                dot += Q[idx(i, k + 1 + j, n)] * v[j];
            dot *= beta;
            for (int64_t j = 0; j < len; j++)
                Q[idx(i, k + 1 + j, n)] -= dot * v[j];
        }
    }
    hala_free(v);
}

/*
 * Single-shift QR step on Hessenberg H[p..q, p..q].
 */
static void schur_qr_step(double* H, int64_t n,
                            int64_t p, int64_t q, double* Q) {
    double a = H[idx(q - 1, q - 1, n)];
    double b = H[idx(q - 1, q, n)];
    double c = H[idx(q, q - 1, n)];
    double d = H[idx(q, q, n)];

    double tr = a + d;
    double det = a * d - b * c;
    double disc = tr * tr - 4.0 * det;

    double mu;
    if (disc >= 0.0) {
        double sq = std::sqrt(disc);
        double e1 = (tr + sq) * 0.5;
        double e2 = (tr - sq) * 0.5;
        mu = (std::fabs(e1 - d) < std::fabs(e2 - d)) ? e1 : e2;
    } else {
        mu = d;
    }

    double x = H[idx(p, p, n)] - mu;
    double z = H[idx(p + 1, p, n)];

    for (int64_t k = p; k < q; k++) {
        double r = safe_hypot_schur(x, z);
        double cs = (r > 0.0) ? x / r : 1.0;
        double sn = (r > 0.0) ? z / r : 0.0;

        int64_t j_start = (k > p) ? k - 1 : k;
        for (int64_t j = j_start; j < n; j++) {
            double h1 = H[idx(k, j, n)];
            double h2 = H[idx(k + 1, j, n)];
            H[idx(k, j, n)]     = cs * h1 + sn * h2;
            H[idx(k + 1, j, n)] = -sn * h1 + cs * h2;
        }

        int64_t i_end = (k + 2 < q) ? k + 3 : n;
        if (i_end > n) i_end = n;
        for (int64_t i = 0; i < i_end; i++) {
            double h1 = H[idx(i, k, n)];
            double h2 = H[idx(i, k + 1, n)];
            H[idx(i, k, n)]     = cs * h1 + sn * h2;
            H[idx(i, k + 1, n)] = -sn * h1 + cs * h2;
        }

        for (int64_t i = 0; i < n; i++) {
            double q1 = Q[idx(i, k, n)];
            double q2 = Q[idx(i, k + 1, n)];
            Q[idx(i, k, n)]     = cs * q1 + sn * q2;
            Q[idx(i, k + 1, n)] = -sn * q1 + cs * q2;
        }

        if (k + 1 < q) {
            x = H[idx(k + 1, k, n)];
            z = (k + 2 <= q) ? H[idx(k + 2, k, n)] : 0.0;
        }
    }
}

extern "C" {

HALA_EXPORT hala_schur_result_t hala_schur(const hala_array_t* A) {
    hala_schur_result_t res;
    std::memset(&res, 0, sizeof(res));

    if (!A || A->ndim != 2 || A->shape[0] != A->shape[1])
        return res;

    const int64_t n = A->shape[0];
    if (n == 0) return res;

    /* Copy A */
    double* H = (double*)hala_alloc(sizeof(double) * (size_t)(n * n));
    double* Q_data = (double*)hala_alloc(sizeof(double) * (size_t)(n * n));
    if (!H || !Q_data) {
        hala_free(H); hala_free(Q_data);
        return res;
    }

    for (int64_t i = 0; i < n * n; i++)
        H[i] = hala_array_get_f64(A, i);

    /* Phase 1: Hessenberg reduction */
    schur_hessenberg(H, n, Q_data);

    /* Phase 2: QR iteration to quasi-triangular form */
    const int max_total_iter = 200 * (int)n;
    int total_iter = 0;
    int64_t nn = n;

    double* eig_re_data = (double*)hala_calloc((size_t)n, sizeof(double));
    double* eig_im_data = (double*)hala_calloc((size_t)n, sizeof(double));
    if (!eig_re_data || !eig_im_data) {
        hala_free(H); hala_free(Q_data);
        hala_free(eig_re_data); hala_free(eig_im_data);
        return res;
    }

    while (nn > 0 && total_iter < max_total_iter) {
        int64_t l = nn - 1;
        while (l > 0) {
            double tol = 1e-14 * (std::fabs(H[idx(l - 1, l - 1, n)]) +
                                   std::fabs(H[idx(l, l, n)]));
            if (tol < 1e-300) tol = 1e-300;
            if (std::fabs(H[idx(l, l - 1, n)]) <= tol) {
                H[idx(l, l - 1, n)] = 0.0;
                l--;
            } else {
                break;
            }
        }

        if (l >= nn - 1) {
            /* 1x1 block */
            if (nn >= 1) {
                eig_re_data[nn - 1] = H[idx(nn - 1, nn - 1, n)];
                eig_im_data[nn - 1] = 0.0;
            }
            nn--;
            continue;
        }

        if (l >= nn - 2) {
            /* 2x2 block */
            int64_t i = nn - 2;
            double a = H[idx(i, i, n)];
            double b = H[idx(i, i + 1, n)];
            double c = H[idx(i + 1, i, n)];
            double d = H[idx(i + 1, i + 1, n)];
            double tr = a + d;
            double det = a * d - b * c;
            double disc = tr * tr - 4.0 * det;

            if (disc >= 0.0) {
                double sq = std::sqrt(disc);
                eig_re_data[i]     = (tr + sq) * 0.5;
                eig_im_data[i]     = 0.0;
                eig_re_data[i + 1] = (tr - sq) * 0.5;
                eig_im_data[i + 1] = 0.0;
            } else {
                double sq = std::sqrt(-disc);
                eig_re_data[i]     = tr * 0.5;
                eig_im_data[i]     = sq * 0.5;
                eig_re_data[i + 1] = tr * 0.5;
                eig_im_data[i + 1] = -sq * 0.5;
            }
            nn -= 2;
            continue;
        }

        /* Find active block start */
        int64_t p = nn - 1;
        while (p > 0) {
            double tol = 1e-14 * (std::fabs(H[idx(p - 1, p - 1, n)]) +
                                   std::fabs(H[idx(p, p, n)]));
            if (tol < 1e-300) tol = 1e-300;
            if (std::fabs(H[idx(p, p - 1, n)]) <= tol) {
                H[idx(p, p - 1, n)] = 0.0;
                break;
            }
            p--;
        }

        schur_qr_step(H, n, p, nn - 1, Q_data);
        total_iter++;
    }

    if (total_iter >= max_total_iter) {
        /* Convergence failure */
        hala_free(H); hala_free(Q_data);
        hala_free(eig_re_data); hala_free(eig_im_data);
        return res;
    }

    /* Build output arrays */
    int64_t shape2[2] = {n, n};
    int64_t shape1[1] = {n};

    res.T = hala_array_empty(2, shape2, HALA_F64);
    res.Q = hala_array_empty(2, shape2, HALA_F64);
    res.eig_re = hala_array_empty(1, shape1, HALA_F64);
    res.eig_im = hala_array_empty(1, shape1, HALA_F64);

    if (!res.T || !res.Q || !res.eig_re || !res.eig_im) {
        if (res.T) hala_array_decref(res.T);
        if (res.Q) hala_array_decref(res.Q);
        if (res.eig_re) hala_array_decref(res.eig_re);
        if (res.eig_im) hala_array_decref(res.eig_im);
        std::memset(&res, 0, sizeof(res));
        hala_free(H); hala_free(Q_data);
        hala_free(eig_re_data); hala_free(eig_im_data);
        return res;
    }

    std::memcpy(res.T->data, H, sizeof(double) * (size_t)(n * n));
    std::memcpy(res.Q->data, Q_data, sizeof(double) * (size_t)(n * n));
    for (int64_t i = 0; i < n; i++) {
        hala_array_set_f64(res.eig_re, i, eig_re_data[i]);
        hala_array_set_f64(res.eig_im, i, eig_im_data[i]);
    }

    hala_free(H);
    hala_free(Q_data);
    hala_free(eig_re_data);
    hala_free(eig_im_data);
    return res;
}

HALA_EXPORT void hala_schur_free(hala_schur_result_t* r) {
    if (!r) return;
    if (r->T)      { hala_array_decref(r->T);      r->T      = nullptr; }
    if (r->Q)      { hala_array_decref(r->Q);      r->Q      = nullptr; }
    if (r->eig_re) { hala_array_decref(r->eig_re); r->eig_re = nullptr; }
    if (r->eig_im) { hala_array_decref(r->eig_im); r->eig_im = nullptr; }
}

} /* extern "C" */
