/**
 * iterative.cpp - Iterative sparse solvers (CG, GMRES, BiCGSTAB)
 */
#define HALA_BUILDING
#include "hala_sparse.h"
#include <cmath>
#include <cstring>
#include <vector>

extern "C" {

/* Helper: dot product of two dense vectors */
static double vec_dot(const double* a, const double* b, int64_t n) {
    double s = 0.0;
    for (int64_t i = 0; i < n; i++) s += a[i] * b[i];
    return s;
}

static double vec_norm(const double* a, int64_t n) {
    return sqrt(vec_dot(a, a, n));
}

/* Helper: y = A*x for sparse CSR */
static void spmv_raw(const hala_sparse_t* A, const double* x, double* y) {
    for (int64_t i = 0; i < A->nrows; i++) {
        int64_t start = (int64_t)hala_array_get_f64(A->indptr, i);
        int64_t end   = (int64_t)hala_array_get_f64(A->indptr, i + 1);
        double sum = 0.0;
        for (int64_t k = start; k < end; k++) {
            int64_t j = (int64_t)hala_array_get_f64(A->indices, k);
            sum += hala_array_get_f64(A->data, k) * x[j];
        }
        y[i] = sum;
    }
}

/* ── Conjugate Gradient (for SPD matrices) ──────────────────────── */
hala_sparse_solve_result_t hala_sparse_cg(const hala_sparse_t* A, const hala_array_t* b,
                                           double tol, int32_t maxiter) {
    hala_sparse_solve_result_t res = {};
    if (!A || !b || A->nrows != A->ncols || b->size != A->nrows) {
        res.converged = 0; return res;
    }

    int64_t n = A->nrows;
    if (tol <= 0) tol = 1e-10;
    if (maxiter <= 0) maxiter = (int32_t)(n * 2);

    std::vector<double> x(n, 0.0);
    std::vector<double> r(n), p(n), Ap(n);

    /* r = b - A*x (x=0, so r=b) */
    for (int64_t i = 0; i < n; i++) r[i] = hala_array_get_f64(b, i);
    memcpy(p.data(), r.data(), n * sizeof(double));

    double rr = vec_dot(r.data(), r.data(), n);
    double bnorm = vec_norm(r.data(), n);
    if (bnorm < 1e-30) bnorm = 1.0;

    for (int32_t iter = 0; iter < maxiter; iter++) {
        res.n_iter = iter + 1;

        spmv_raw(A, p.data(), Ap.data());
        double pAp = vec_dot(p.data(), Ap.data(), n);
        if (fabs(pAp) < 1e-30) break;

        double alpha = rr / pAp;

        for (int64_t i = 0; i < n; i++) {
            x[i] += alpha * p[i];
            r[i] -= alpha * Ap[i];
        }

        double rr_new = vec_dot(r.data(), r.data(), n);
        res.residual = sqrt(rr_new) / bnorm;

        if (res.residual < tol) {
            res.converged = 1;
            break;
        }

        double beta = rr_new / rr;
        for (int64_t i = 0; i < n; i++)
            p[i] = r[i] + beta * p[i];

        rr = rr_new;
    }

    int64_t shape[] = { n };
    res.x = hala_array_from_data(x.data(), 1, shape, HALA_F64);
    return res;
}

/* ── BiCGSTAB ───────────────────────────────────────────────────── */
hala_sparse_solve_result_t hala_sparse_bicgstab(const hala_sparse_t* A, const hala_array_t* b,
                                                 double tol, int32_t maxiter) {
    hala_sparse_solve_result_t res = {};
    if (!A || !b || A->nrows != A->ncols || b->size != A->nrows) {
        res.converged = 0; return res;
    }

    int64_t n = A->nrows;
    if (tol <= 0) tol = 1e-10;
    if (maxiter <= 0) maxiter = (int32_t)(n * 2);

    std::vector<double> x(n, 0.0);
    std::vector<double> r(n), r0(n), p(n), v(n), s(n), t(n);

    for (int64_t i = 0; i < n; i++) {
        r[i] = hala_array_get_f64(b, i);
        r0[i] = r[i];
        p[i] = r[i];
    }

    double bnorm = vec_norm(r.data(), n);
    if (bnorm < 1e-30) bnorm = 1.0;
    double rho = vec_dot(r0.data(), r.data(), n);

    for (int32_t iter = 0; iter < maxiter; iter++) {
        res.n_iter = iter + 1;

        spmv_raw(A, p.data(), v.data());
        double r0v = vec_dot(r0.data(), v.data(), n);
        if (fabs(r0v) < 1e-30) break;
        double alpha = rho / r0v;

        for (int64_t i = 0; i < n; i++)
            s[i] = r[i] - alpha * v[i];

        /* Check if s is small enough */
        double snorm = vec_norm(s.data(), n);
        if (snorm / bnorm < tol) {
            for (int64_t i = 0; i < n; i++) x[i] += alpha * p[i];
            res.residual = snorm / bnorm;
            res.converged = 1;
            break;
        }

        spmv_raw(A, s.data(), t.data());
        double tt = vec_dot(t.data(), t.data(), n);
        double omega = (fabs(tt) > 1e-30) ? vec_dot(t.data(), s.data(), n) / tt : 0.0;

        for (int64_t i = 0; i < n; i++) {
            x[i] += alpha * p[i] + omega * s[i];
            r[i] = s[i] - omega * t[i];
        }

        res.residual = vec_norm(r.data(), n) / bnorm;
        if (res.residual < tol) { res.converged = 1; break; }

        double rho_new = vec_dot(r0.data(), r.data(), n);
        if (fabs(rho) < 1e-30 || fabs(omega) < 1e-30) break;
        double beta = (rho_new / rho) * (alpha / omega);

        for (int64_t i = 0; i < n; i++)
            p[i] = r[i] + beta * (p[i] - omega * v[i]);

        rho = rho_new;
    }

    int64_t shape[] = { n };
    res.x = hala_array_from_data(x.data(), 1, shape, HALA_F64);
    return res;
}

/* ── GMRES (restarted) ──────────────────────────────────────────── */
hala_sparse_solve_result_t hala_sparse_gmres(const hala_sparse_t* A, const hala_array_t* b,
                                              int32_t restart, double tol, int32_t maxiter) {
    hala_sparse_solve_result_t res = {};
    if (!A || !b || A->nrows != A->ncols || b->size != A->nrows) {
        res.converged = 0; return res;
    }

    int64_t n = A->nrows;
    if (tol <= 0) tol = 1e-10;
    if (maxiter <= 0) maxiter = (int32_t)(n * 2);
    if (restart <= 0) restart = 30;
    if (restart > (int32_t)n) restart = (int32_t)n;

    std::vector<double> x(n, 0.0);
    std::vector<double> r(n), w(n);

    double bnorm = 0.0;
    for (int64_t i = 0; i < n; i++) {
        r[i] = hala_array_get_f64(b, i);
        bnorm += r[i] * r[i];
    }
    bnorm = sqrt(bnorm);
    if (bnorm < 1e-30) bnorm = 1.0;

    int32_t total_iter = 0;

    for (int32_t outer = 0; outer < maxiter; outer++) {
        /* r = b - A*x */
        spmv_raw(A, x.data(), w.data());
        for (int64_t i = 0; i < n; i++) r[i] = hala_array_get_f64(b, i) - w[i];

        double beta = vec_norm(r.data(), n);
        if (beta / bnorm < tol) { res.converged = 1; break; }

        /* Arnoldi process */
        int32_t m = restart;
        std::vector<std::vector<double>> V(m + 1, std::vector<double>(n, 0.0));
        std::vector<std::vector<double>> H(m + 1, std::vector<double>(m, 0.0));
        std::vector<double> g(m + 1, 0.0);
        std::vector<double> cs(m, 0.0), sn(m, 0.0);

        for (int64_t i = 0; i < n; i++) V[0][i] = r[i] / beta;
        g[0] = beta;

        int32_t j;
        for (j = 0; j < m; j++) {
            total_iter++;
            spmv_raw(A, V[j].data(), w.data());

            /* Gram-Schmidt */
            for (int32_t i = 0; i <= j; i++) {
                H[i][j] = vec_dot(V[i].data(), w.data(), n);
                for (int64_t k = 0; k < n; k++) w[k] -= H[i][j] * V[i][k];
            }
            H[j+1][j] = vec_norm(w.data(), n);

            if (fabs(H[j+1][j]) < 1e-30) { j++; break; }
            for (int64_t k = 0; k < n; k++) V[j+1][k] = w[k] / H[j+1][j];

            /* Apply previous Givens rotations */
            for (int32_t i = 0; i < j; i++) {
                double tmp = cs[i] * H[i][j] + sn[i] * H[i+1][j];
                H[i+1][j] = -sn[i] * H[i][j] + cs[i] * H[i+1][j];
                H[i][j] = tmp;
            }

            /* Compute new Givens rotation */
            double r_val = sqrt(H[j][j]*H[j][j] + H[j+1][j]*H[j+1][j]);
            cs[j] = H[j][j] / r_val;
            sn[j] = H[j+1][j] / r_val;
            H[j][j] = r_val;
            H[j+1][j] = 0.0;

            double tmp = cs[j] * g[j];
            g[j+1] = -sn[j] * g[j];
            g[j] = tmp;

            res.residual = fabs(g[j+1]) / bnorm;
            if (res.residual < tol) { j++; res.converged = 1; break; }
        }

        /* Back substitution */
        std::vector<double> y(j, 0.0);
        for (int32_t i = j - 1; i >= 0; i--) {
            y[i] = g[i];
            for (int32_t k = i + 1; k < j; k++) y[i] -= H[i][k] * y[k];
            y[i] /= H[i][i];
        }

        /* Update x */
        for (int32_t i = 0; i < j; i++)
            for (int64_t k = 0; k < n; k++)
                x[k] += y[i] * V[i][k];

        if (res.converged) break;
    }

    res.n_iter = total_iter;
    int64_t shape[] = { n };
    res.x = hala_array_from_data(x.data(), 1, shape, HALA_F64);
    return res;
}

} /* extern "C" */
