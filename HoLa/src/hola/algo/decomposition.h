// hola/algo/decomposition.h - Complete matrix decomposition system
// 专题02: 分解体系 LU QR Cholesky SVD
#pragma once

#include "hola/algo/dense_matrix.h"
#include "hola/algo/types.h"
#include "hola/core/status.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>
#include <vector>

namespace hola::algo {

// ============================================================================
// Helper functions
// ============================================================================

/// Forward substitution: solve L*x = b where L is lower triangular
template <typename T>
Result<DenseMatrix<T>> forward_substitute(const DenseMatrix<T>& L, const DenseMatrix<T>& b) {
    i64 n = L.rows();
    i64 nrhs = b.cols();
    if (L.cols() != n) return Status::invalid_argument("forward_substitute: L must be square", "decomposition");
    if (b.rows() != n) return Status::invalid_argument("forward_substitute: dimension mismatch", "decomposition");
    DenseMatrix<T> x = b.clone();
    for (i64 j = 0; j < nrhs; ++j) {
        for (i64 i = 0; i < n; ++i) {
            T sum = x(i, j);
            for (i64 k = 0; k < i; ++k) sum -= L(i, k) * x(k, j);
            T diag = L(i, i);
            if (std::abs(diag) < std::numeric_limits<T>::min()) return Status::failed_precondition("forward_substitute: singular diagonal", "decomposition");
            x(i, j) = sum / diag;
        }
    }
    return x;
}

/// Backward substitution: solve U*x = b where U is upper triangular
template <typename T>
Result<DenseMatrix<T>> backward_substitute(const DenseMatrix<T>& U, const DenseMatrix<T>& b) {
    i64 n = U.rows();
    i64 nrhs = b.cols();
    if (U.cols() != n) return Status::invalid_argument("backward_substitute: U must be square", "decomposition");
    if (b.rows() != n) return Status::invalid_argument("backward_substitute: dimension mismatch", "decomposition");
    DenseMatrix<T> x = b.clone();
    for (i64 j = 0; j < nrhs; ++j) {
        for (i64 i = n - 1; i >= 0; --i) {
            T sum = x(i, j);
            for (i64 k = i + 1; k < n; ++k) sum -= U(i, k) * x(k, j);
            T diag = U(i, i);
            if (std::abs(diag) < std::numeric_limits<T>::min()) return Status::failed_precondition("backward_substitute: singular diagonal", "decomposition");
            x(i, j) = sum / diag;
        }
    }
    return x;
}

/// Apply row permutation in-place
template <typename T>
void apply_row_permutation(DenseMatrix<T>& A, const std::vector<i64>& perm) {
    i64 n = static_cast<i64>(perm.size());
    i64 cols = A.cols();
    for (i64 i = 0; i < n; ++i) {
        i64 pi = perm[static_cast<size_t>(i)];
        if (pi != i) {
            for (i64 j = 0; j < cols; ++j) {
                T tmp = A(i, j); A(i, j) = A(pi, j); A(pi, j) = tmp;
            }
        }
    }
}

// ============================================================================
// LU Decomposition with Partial Pivoting
// ============================================================================

template <typename T>
struct LUDecomposition {
    DenseMatrix<T> LU;
    std::vector<i64> pivots;
    i64 n;
    i32 sign;

    static Result<LUDecomposition> compute(const DenseMatrix<T>& A) {
        if (A.rows() != A.cols()) return Status::invalid_argument("LU: requires square matrix", "decomposition");
        i64 nn = A.rows();
        if (nn == 0) return Status::invalid_argument("LU: empty matrix", "decomposition");
        LUDecomposition res; res.n = nn; res.LU = A.clone();
        res.pivots.resize(static_cast<size_t>(nn)); res.sign = 1;
        auto& lu = res.LU;
        for (i64 k = 0; k < nn; ++k) {
            T mx = std::abs(lu(k, k)); i64 mr = k;
            for (i64 i = k+1; i < nn; ++i) { T v = std::abs(lu(i,k)); if (v > mx) { mx = v; mr = i; } }
            res.pivots[static_cast<size_t>(k)] = mr;
            if (mr != k) {
                for (i64 j = 0; j < nn; ++j) { T t = lu(k,j); lu(k,j) = lu(mr,j); lu(mr,j) = t; }
                res.sign = -res.sign;
            }
            T piv = lu(k, k);
            if (std::abs(piv) < std::numeric_limits<T>::min()) return Status::failed_precondition("LU: singular matrix (zero pivot at column " + std::to_string(k) + ")", "decomposition");
            for (i64 i = k+1; i < nn; ++i) {
                lu(i, k) /= piv;
                for (i64 j = k+1; j < nn; ++j) lu(i, j) -= lu(i, k) * lu(k, j);
            }
        }
        return res;
    }

    Result<DenseMatrix<T>> solve(const DenseMatrix<T>& b) const {
        if (b.rows() != n) return Status::invalid_argument("LU solve: dimension mismatch", "decomposition");
        i64 nrhs = b.cols(); DenseMatrix<T> x = b.clone();
        for (i64 i = 0; i < n; ++i) {
            i64 pi = pivots[static_cast<size_t>(i)];
            if (pi != i) for (i64 j = 0; j < nrhs; ++j) { T t = x(i,j); x(i,j) = x(pi,j); x(pi,j) = t; }
        }
        for (i64 j = 0; j < nrhs; ++j)
            for (i64 i = 1; i < n; ++i) { T s = x(i,j); for (i64 k = 0; k < i; ++k) s -= LU(i,k)*x(k,j); x(i,j) = s; }
        for (i64 j = 0; j < nrhs; ++j)
            for (i64 i = n-1; i >= 0; --i) { T s = x(i,j); for (i64 k = i+1; k < n; ++k) s -= LU(i,k)*x(k,j); x(i,j) = s / LU(i,i); }
        return x;
    }

    Result<DenseMatrix<T>> inverse() const { return solve(DenseMatrix<T>::identity(n)); }

    T determinant() const { T d = static_cast<T>(sign); for (i64 i = 0; i < n; ++i) d *= LU(i,i); return d; }

    DenseMatrix<T> get_L() const {
        auto M = DenseMatrix<T>::identity(n);
        for (i64 i = 1; i < n; ++i) for (i64 j = 0; j < i; ++j) M(i,j) = LU(i,j);
        return M;
    }

    DenseMatrix<T> get_U() const {
        auto M = DenseMatrix<T>::zeros(n, n);
        for (i64 i = 0; i < n; ++i) for (i64 j = i; j < n; ++j) M(i,j) = LU(i,j);
        return M;
    }

    DenseMatrix<T> get_P() const {
        auto P = DenseMatrix<T>::identity(n);
        for (i64 i = 0; i < n; ++i) {
            i64 pi = pivots[static_cast<size_t>(i)];
            if (pi != i) for (i64 j = 0; j < n; ++j) { T t = P(i,j); P(i,j) = P(pi,j); P(pi,j) = t; }
        }
        return P;
    }
};

// ============================================================================
// QR Decomposition (Householder reflections)
// ============================================================================

template <typename T>
struct QRDecomposition {
    DenseMatrix<T> QR;
    std::vector<T> tau;
    i64 m, n;

    static Result<QRDecomposition> compute(const DenseMatrix<T>& A) {
        i64 mm = A.rows(), nn = A.cols();
        if (mm == 0 || nn == 0) return Status::invalid_argument("QR: empty matrix", "decomposition");
        QRDecomposition res; res.m = mm; res.n = nn; res.QR = A.clone();
        i64 k = (mm < nn) ? mm : nn;
        res.tau.resize(static_cast<size_t>(k), T(0));
        auto& qr = res.QR;
        for (i64 col = 0; col < k; ++col) {
            T norm_sq = T(0);
            for (i64 i = col; i < mm; ++i) { T v = qr(i, col); norm_sq += v * v; }
            T norm_x = std::sqrt(norm_sq);
            if (norm_x < std::numeric_limits<T>::min()) { res.tau[static_cast<size_t>(col)] = T(0); continue; }
            T x0 = qr(col, col);
            T sign_x0 = (x0 >= T(0)) ? T(1) : T(-1);
            T v0 = x0 + sign_x0 * norm_x;
            if (std::abs(v0) < std::numeric_limits<T>::min()) { res.tau[static_cast<size_t>(col)] = T(0); continue; }
            T inv_v0 = T(1) / v0;
            for (i64 i = col + 1; i < mm; ++i) qr(i, col) *= inv_v0;
            T vsq = T(1);
            for (i64 i = col + 1; i < mm; ++i) { T vi = qr(i, col); vsq += vi * vi; }
            T tau_val = T(2) / vsq;
            res.tau[static_cast<size_t>(col)] = tau_val;
            qr(col, col) = -sign_x0 * norm_x;
            for (i64 j = col + 1; j < nn; ++j) {
                T w = qr(col, j);
                for (i64 i = col + 1; i < mm; ++i) w += qr(i, col) * qr(i, j);
                qr(col, j) -= tau_val * w;
                for (i64 i = col + 1; i < mm; ++i) qr(i, j) -= tau_val * w * qr(i, col);
            }
        }
        return res;
    }

    DenseMatrix<T> get_Q() const {
        auto Q = DenseMatrix<T>::identity(m);
        i64 k = (m < n) ? m : n;
        for (i64 col = k - 1; col >= 0; --col) {
            T tv = tau[static_cast<size_t>(col)];
            if (std::abs(tv) < std::numeric_limits<T>::min()) continue;
            for (i64 j = 0; j < m; ++j) {
                T w = Q(col, j);
                for (i64 i = col + 1; i < m; ++i) w += QR(i, col) * Q(i, j);
                Q(col, j) -= tv * w;
                for (i64 i = col + 1; i < m; ++i) Q(i, j) -= tv * w * QR(i, col);
            }
        }
        return Q;
    }

    DenseMatrix<T> get_thin_Q() const {
        i64 k = (m < n) ? m : n;
        auto Q = DenseMatrix<T>::zeros(m, k);
        for (i64 i = 0; i < k; ++i) Q(i, i) = T(1);
        for (i64 col = k - 1; col >= 0; --col) {
            T tv = tau[static_cast<size_t>(col)];
            if (std::abs(tv) < std::numeric_limits<T>::min()) continue;
            for (i64 j = col; j < k; ++j) {
                T w = Q(col, j);
                for (i64 i = col + 1; i < m; ++i) w += QR(i, col) * Q(i, j);
                Q(col, j) -= tv * w;
                for (i64 i = col + 1; i < m; ++i) Q(i, j) -= tv * w * QR(i, col);
            }
        }
        return Q;
    }

    DenseMatrix<T> get_R() const {
        i64 k = (m < n) ? m : n;
        auto R = DenseMatrix<T>::zeros(k, n);
        for (i64 i = 0; i < k; ++i) for (i64 j = i; j < n; ++j) R(i, j) = QR(i, j);
        return R;
    }

    Result<DenseMatrix<T>> solve(const DenseMatrix<T>& b) const {
        if (b.rows() != m) return Status::invalid_argument("QR solve: dimension mismatch", "decomposition");
        if (m < n) return Status::invalid_argument("QR solve: underdetermined (m < n)", "decomposition");
        i64 nrhs = b.cols(); DenseMatrix<T> c = b.clone();
        i64 k = (m < n) ? m : n;
        for (i64 col = 0; col < k; ++col) {
            T tv = tau[static_cast<size_t>(col)];
            if (std::abs(tv) < std::numeric_limits<T>::min()) continue;
            for (i64 j = 0; j < nrhs; ++j) {
                T w = c(col, j);
                for (i64 i = col + 1; i < m; ++i) w += QR(i, col) * c(i, j);
                c(col, j) -= tv * w;
                for (i64 i = col + 1; i < m; ++i) c(i, j) -= tv * w * QR(i, col);
            }
        }
        auto x = DenseMatrix<T>::zeros(n, nrhs);
        for (i64 j = 0; j < nrhs; ++j) {
            for (i64 i = n - 1; i >= 0; --i) {
                T s = c(i, j);
                for (i64 kk = i + 1; kk < n; ++kk) s -= QR(i, kk) * x(kk, j);
                T diag = QR(i, i);
                if (std::abs(diag) < std::numeric_limits<T>::min()) return Status::failed_precondition("QR solve: R is singular", "decomposition");
                x(i, j) = s / diag;
            }
        }
        return x;
    }
};

// ============================================================================
// Cholesky Decomposition
// ============================================================================

template <typename T>
struct CholeskyDecomposition {
    DenseMatrix<T> L;
    i64 n;

    static Result<CholeskyDecomposition> compute(const DenseMatrix<T>& A) {
        if (A.rows() != A.cols()) return Status::invalid_argument("Cholesky: requires square matrix", "decomposition");
        i64 nn = A.rows();
        if (nn == 0) return Status::invalid_argument("Cholesky: empty matrix", "decomposition");
        CholeskyDecomposition res; res.n = nn; res.L = DenseMatrix<T>::zeros(nn, nn);
        auto& LL = res.L;
        for (i64 i = 0; i < nn; ++i) {
            for (i64 j = 0; j < i; ++j) {
                T s = A(i, j);
                for (i64 k = 0; k < j; ++k) s -= LL(i, k) * LL(j, k);
                LL(i, j) = s / LL(j, j);
            }
            T s = A(i, i);
            for (i64 k = 0; k < i; ++k) s -= LL(i, k) * LL(i, k);
            if (s <= T(0)) return Status::failed_precondition("Cholesky: not positive definite (diag " + std::to_string(i) + " = " + std::to_string(s) + ")", "decomposition");
            LL(i, i) = std::sqrt(s);
        }
        return res;
    }

    Result<DenseMatrix<T>> solve(const DenseMatrix<T>& b) const {
        if (b.rows() != n) return Status::invalid_argument("Cholesky solve: dimension mismatch", "decomposition");
        i64 nrhs = b.cols(); DenseMatrix<T> x = b.clone();
        for (i64 j = 0; j < nrhs; ++j)
            for (i64 i = 0; i < n; ++i) { T s = x(i,j); for (i64 k = 0; k < i; ++k) s -= L(i,k)*x(k,j); x(i,j) = s / L(i,i); }
        for (i64 j = 0; j < nrhs; ++j)
            for (i64 i = n-1; i >= 0; --i) { T s = x(i,j); for (i64 k = i+1; k < n; ++k) s -= L(k,i)*x(k,j); x(i,j) = s / L(i,i); }
        return x;
    }

    T determinant() const { T p = T(1); for (i64 i = 0; i < n; ++i) p *= L(i,i); return p * p; }

    Result<DenseMatrix<T>> inverse() const { return solve(DenseMatrix<T>::identity(n)); }
};

// ============================================================================
// SVD Decomposition (Golub-Kahan bidiagonalization + implicit QR iteration)
// ============================================================================

namespace svd_detail {

/// Givens rotation: [c s; -s c]^T * [a; b] = [r; 0]
template <typename T>
void givens(T a, T b, T& c, T& s, T& r) {
    if (std::abs(b) < std::numeric_limits<T>::min()) {
        c = (a >= T(0)) ? T(1) : T(-1); s = T(0); r = std::abs(a);
    } else if (std::abs(a) < std::numeric_limits<T>::min()) {
        c = T(0); s = (b >= T(0)) ? T(1) : T(-1); r = std::abs(b);
    } else if (std::abs(b) > std::abs(a)) {
        T t = a / b; T u = std::sqrt(T(1) + t * t);
        s = (b >= T(0)) ? T(1) / u : T(-1) / u;
        c = s * t; r = b / s;
    } else {
        T t = b / a; T u = std::sqrt(T(1) + t * t);
        c = (a >= T(0)) ? T(1) / u : T(-1) / u;
        s = c * t; r = a / c;
    }
}

/// Apply Givens rotation to two rows of a matrix: rows p and q, columns [0, ncols)
template <typename T>
void rotate_rows(DenseMatrix<T>& M, i64 p, i64 q, T c, T s, i64 ncols) {
    for (i64 j = 0; j < ncols; ++j) {
        T mp = M(p, j), mq = M(q, j);
        M(p, j) = c * mp + s * mq;
        M(q, j) = -s * mp + c * mq;
    }
}

/// Apply Givens rotation to two columns of a matrix: cols p and q, rows [0, nrows)
template <typename T>
void rotate_cols(DenseMatrix<T>& M, i64 p, i64 q, T c, T s, i64 nrows) {
    for (i64 i = 0; i < nrows; ++i) {
        T mp = M(i, p), mq = M(i, q);
        M(i, p) = c * mp + s * mq;
        M(i, q) = -s * mp + c * mq;
    }
}

} // namespace svd_detail

template <typename T>
struct SVDDecomposition {
    DenseMatrix<T> U;
    std::vector<T> sigma;
    DenseMatrix<T> Vt;
    i64 m, n;

    static Result<SVDDecomposition> compute(const DenseMatrix<T>& A, bool thin = true) {
        i64 am = A.rows(), an = A.cols();
        if (am == 0 || an == 0) return Status::invalid_argument("SVD: empty matrix", "decomposition");

        // If m < n, work on A^T then swap U/V at the end
        bool transposed = (am < an);
        DenseMatrix<T> W_mat = transposed ? A.transpose() : A.clone();
        i64 mm = W_mat.rows(), nn = W_mat.cols(); // mm >= nn after possible transpose

        // ---- Phase 1: Golub-Kahan bidiagonalization ----
        // Reduce to bidiagonal B: W = U0 * B * V0^T
        // B has diagonal d[0..nn-1] and superdiagonal e[0..nn-2]
        auto U0 = DenseMatrix<T>::identity(mm);
        auto V0 = DenseMatrix<T>::identity(nn);

        for (i64 k = 0; k < nn; ++k) {
            // Left Householder to zero W[k+1:mm, k]
            {
                T norm_sq = T(0);
                for (i64 i = k; i < mm; ++i) { T v = W_mat(i, k); norm_sq += v * v; }
                T norm_x = std::sqrt(norm_sq);
                if (norm_x > std::numeric_limits<T>::min()) {
                    T x0 = W_mat(k, k);
                    T sg = (x0 >= T(0)) ? T(1) : T(-1);
                    T v0 = x0 + sg * norm_x;
                    if (std::abs(v0) > std::numeric_limits<T>::min()) {
                        T inv_v0 = T(1) / v0;
                        for (i64 i = k + 1; i < mm; ++i) W_mat(i, k) *= inv_v0;
                        T vsq = T(1);
                        for (i64 i = k + 1; i < mm; ++i) { T vi = W_mat(i, k); vsq += vi * vi; }
                        T tau = T(2) / vsq;
                        // Apply to W columns k+1..nn-1
                        for (i64 j = k + 1; j < nn; ++j) {
                            T dot = W_mat(k, j);
                            for (i64 i = k + 1; i < mm; ++i) dot += W_mat(i, k) * W_mat(i, j);
                            W_mat(k, j) -= tau * dot;
                            for (i64 i = k + 1; i < mm; ++i) W_mat(i, j) -= tau * dot * W_mat(i, k);
                        }
                        // Apply to U0 columns
                        for (i64 j = 0; j < mm; ++j) {
                            T dot = U0(k, j);
                            for (i64 i = k + 1; i < mm; ++i) dot += W_mat(i, k) * U0(i, j);
                            U0(k, j) -= tau * dot;
                            for (i64 i = k + 1; i < mm; ++i) U0(i, j) -= tau * dot * W_mat(i, k);
                        }
                        W_mat(k, k) = -sg * norm_x;
                        for (i64 i = k + 1; i < mm; ++i) W_mat(i, k) = T(0);
                    }
                }
            }

            // Right Householder to zero W[k, k+2:nn]
            if (k < nn - 2) {
                T norm_sq = T(0);
                for (i64 j = k + 1; j < nn; ++j) { T v = W_mat(k, j); norm_sq += v * v; }
                T norm_x = std::sqrt(norm_sq);
                if (norm_x > std::numeric_limits<T>::min()) {
                    T x0 = W_mat(k, k + 1);
                    T sg = (x0 >= T(0)) ? T(1) : T(-1);
                    T v0 = x0 + sg * norm_x;
                    if (std::abs(v0) > std::numeric_limits<T>::min()) {
                        T inv_v0 = T(1) / v0;
                        for (i64 j = k + 2; j < nn; ++j) W_mat(k, j) *= inv_v0;
                        T vsq = T(1);
                        for (i64 j = k + 2; j < nn; ++j) { T vj = W_mat(k, j); vsq += vj * vj; }
                        T tau = T(2) / vsq;
                        // Store v temporarily
                        std::vector<T> hv(static_cast<size_t>(nn - k - 1));
                        hv[0] = T(1);
                        for (i64 j = k + 2; j < nn; ++j) hv[static_cast<size_t>(j - k - 1)] = W_mat(k, j);
                        // Apply to W rows k+1..mm-1
                        for (i64 i = k + 1; i < mm; ++i) {
                            T dot = T(0);
                            for (i64 j = 0; j < static_cast<i64>(hv.size()); ++j)
                                dot += hv[static_cast<size_t>(j)] * W_mat(i, k + 1 + j);
                            for (i64 j = 0; j < static_cast<i64>(hv.size()); ++j)
                                W_mat(i, k + 1 + j) -= tau * dot * hv[static_cast<size_t>(j)];
                        }
                        // Apply to V0 columns
                        for (i64 i = 0; i < nn; ++i) {
                            T dot = T(0);
                            for (i64 j = 0; j < static_cast<i64>(hv.size()); ++j)
                                dot += hv[static_cast<size_t>(j)] * V0(k + 1 + j, i);
                            for (i64 j = 0; j < static_cast<i64>(hv.size()); ++j)
                                V0(k + 1 + j, i) -= tau * dot * hv[static_cast<size_t>(j)];
                        }
                        W_mat(k, k + 1) = -sg * norm_x;
                        for (i64 j = k + 2; j < nn; ++j) W_mat(k, j) = T(0);
                    }
                }
            }
        }

        // Extract bidiagonal d[], e[]
        std::vector<T> d(static_cast<size_t>(nn));
        std::vector<T> e(static_cast<size_t>(nn > 1 ? nn - 1 : 0), T(0));
        for (i64 i = 0; i < nn; ++i) d[static_cast<size_t>(i)] = W_mat(i, i);
        for (i64 i = 0; i < nn - 1; ++i) e[static_cast<size_t>(i)] = W_mat(i, i + 1);

        // ---- Phase 2: Implicit QR iteration on bidiagonal ----
        T eps = std::numeric_limits<T>::epsilon();
        i32 max_iter = 60 * static_cast<i32>(nn);
        i32 iter = 0;
        i64 hi = nn - 1; // upper bound of active block

        while (hi > 0 && iter < max_iter) {
            // Zero out negligible superdiagonal entries
            for (i64 i = 0; i < hi; ++i) {
                T thr = eps * (std::abs(d[static_cast<size_t>(i)]) + std::abs(d[static_cast<size_t>(i + 1)]));
                if (thr == T(0)) thr = eps;
                if (std::abs(e[static_cast<size_t>(i)]) <= thr) e[static_cast<size_t>(i)] = T(0);
            }

            // Find active unreduced block [lo..hi]
            if (e[static_cast<size_t>(hi - 1)] == T(0)) { --hi; continue; }
            i64 lo = hi - 1;
            while (lo > 0 && e[static_cast<size_t>(lo - 1)] != T(0)) --lo;

            ++iter;

            // Check for zero diagonal in active block -> chase it out
            bool found_zero = false;
            for (i64 i = lo; i <= hi; ++i) {
                if (std::abs(d[static_cast<size_t>(i)]) < eps * std::abs(d[0] > T(0) ? d[0] : T(1))) {
                    d[static_cast<size_t>(i)] = T(0);
                    // Chase superdiagonal away using Givens from the left
                    if (i < hi) {
                        T f = e[static_cast<size_t>(i)]; e[static_cast<size_t>(i)] = T(0);
                        for (i64 j = i + 1; j <= hi; ++j) {
                            T c, s, r;
                            svd_detail::givens(d[static_cast<size_t>(j)], f, c, s, r);
                            d[static_cast<size_t>(j)] = r;
                            if (j < hi) { f = s * e[static_cast<size_t>(j)]; e[static_cast<size_t>(j)] *= c; }
                            svd_detail::rotate_rows(U0, i, j, c, s, mm);
                        }
                    } else if (i > lo) {
                        T f = e[static_cast<size_t>(i - 1)]; e[static_cast<size_t>(i - 1)] = T(0);
                        for (i64 j = i - 1; j >= lo; --j) {
                            T c, s, r;
                            svd_detail::givens(d[static_cast<size_t>(j)], f, c, s, r);
                            d[static_cast<size_t>(j)] = r;
                            if (j > lo) { f = s * e[static_cast<size_t>(j - 1)]; e[static_cast<size_t>(j - 1)] *= c; }
                            svd_detail::rotate_rows(U0, i, j, c, s, mm);
                        }
                    }
                    found_zero = true;
                    break;
                }
            }
            if (found_zero) continue;

            // Wilkinson shift from trailing 2x2 of B^T*B
            T d_n = d[static_cast<size_t>(hi)];
            T d_n1 = d[static_cast<size_t>(hi - 1)];
            T e_n1 = e[static_cast<size_t>(hi - 1)];
            T e_lo = (lo < hi - 1) ? e[static_cast<size_t>(hi - 2)] : T(0);
            T t11 = d_n1 * d_n1 + e_lo * e_lo;
            T t12 = d_n1 * e_n1;
            T t22 = d_n * d_n + e_n1 * e_n1;
            T shift;
            {
                T diff = (t11 - t22) / T(2);
                T sgn = (diff >= T(0)) ? T(1) : T(-1);
                shift = t22 - t12 * t12 / (diff + sgn * std::sqrt(diff * diff + t12 * t12));
            }

            // Implicit QR step (Golub-Kahan)
            T f = d[static_cast<size_t>(lo)] * d[static_cast<size_t>(lo)] - shift;
            T g = d[static_cast<size_t>(lo)] * e[static_cast<size_t>(lo)];

            for (i64 k = lo; k < hi; ++k) {
                // Right Givens: zero g, rotate columns k and k+1
                T c, s, r;
                svd_detail::givens(f, g, c, s, r);

                if (k > lo) e[static_cast<size_t>(k - 1)] = r;

                f = c * d[static_cast<size_t>(k)] + s * e[static_cast<size_t>(k)];
                e[static_cast<size_t>(k)] = -s * d[static_cast<size_t>(k)] + c * e[static_cast<size_t>(k)];
                g = s * d[static_cast<size_t>(k + 1)];
                d[static_cast<size_t>(k + 1)] *= c;

                // Update V0
                svd_detail::rotate_rows(V0, k, k + 1, c, s, nn);

                // Left Givens: zero g, rotate rows k and k+1
                svd_detail::givens(f, g, c, s, r);
                d[static_cast<size_t>(k)] = r;

                f = c * e[static_cast<size_t>(k)] + s * d[static_cast<size_t>(k + 1)];
                d[static_cast<size_t>(k + 1)] = -s * e[static_cast<size_t>(k)] + c * d[static_cast<size_t>(k + 1)];
                if (k + 1 < hi) {
                    g = s * e[static_cast<size_t>(k + 1)];
                    e[static_cast<size_t>(k + 1)] *= c;
                }
                e[static_cast<size_t>(k)] = f;

                // Update U0
                svd_detail::rotate_cols(U0, k, k + 1, c, s, mm);
            }
            e[static_cast<size_t>(hi - 1)] = f;
        }

        // Make all singular values non-negative
        for (i64 i = 0; i < nn; ++i) {
            if (d[static_cast<size_t>(i)] < T(0)) {
                d[static_cast<size_t>(i)] = -d[static_cast<size_t>(i)];
                for (i64 j = 0; j < nn; ++j) V0(i, j) = -V0(i, j);
            }
        }

        // Sort singular values descending, permute U0 columns and V0 rows
        for (i64 i = 0; i < nn; ++i) {
            i64 mx = i;
            for (i64 j = i + 1; j < nn; ++j)
                if (d[static_cast<size_t>(j)] > d[static_cast<size_t>(mx)]) mx = j;
            if (mx != i) {
                std::swap(d[static_cast<size_t>(i)], d[static_cast<size_t>(mx)]);
                for (i64 r = 0; r < mm; ++r) std::swap(U0(r, i), U0(r, mx));
                for (i64 c = 0; c < nn; ++c) std::swap(V0(i, c), V0(mx, c));
            }
        }

        // Build result
        SVDDecomposition res;
        res.sigma = std::move(d);

        if (transposed) {
            // Original A (an x am) = (W^T) where W (mm x nn) = U0 * B * V0^T
            // So A = V0 * B^T * U0^T, meaning U_A = V0^T columns, Vt_A = U0^T rows
            res.m = an; res.n = am;
            if (thin) {
                // U: an x nn (thin left singular vectors)
                res.U = DenseMatrix<T>::zeros(an, nn);
                for (i64 i = 0; i < nn; ++i)
                    for (i64 j = 0; j < an; ++j)
                        res.U(j, i) = V0(i, j);
                // Vt: nn x am (thin right singular vectors transposed)
                res.Vt = DenseMatrix<T>::zeros(nn, am);
                for (i64 i = 0; i < nn; ++i)
                    for (i64 j = 0; j < am; ++j)
                        res.Vt(i, j) = U0(j, i);
            } else {
                res.U = V0.transpose();
                res.Vt = U0.transpose();
            }
        } else {
            res.m = mm; res.n = nn;
            if (thin) {
                res.U = DenseMatrix<T>::zeros(mm, nn);
                for (i64 i = 0; i < mm; ++i)
                    for (i64 j = 0; j < nn; ++j)
                        res.U(i, j) = U0(i, j);
                res.Vt = V0;
            } else {
                res.U = std::move(U0);
                // Expand Vt to nn x nn (already is)
                res.Vt = std::move(V0);
            }
        }

        return res;
    }

    /// Reconstruct A = U * diag(sigma) * Vt
    DenseMatrix<T> reconstruct() const {
        i64 k = static_cast<i64>(sigma.size());
        auto S = DenseMatrix<T>::zeros(U.cols(), Vt.rows());
        for (i64 i = 0; i < k; ++i) S(i, i) = sigma[static_cast<size_t>(i)];
        auto tmp = U.multiply(S);
        if (!tmp.ok()) return DenseMatrix<T>::zeros(m, n);
        auto res = tmp.value().multiply(Vt);
        if (!res.ok()) return DenseMatrix<T>::zeros(m, n);
        return res.value();
    }

    /// Numerical rank
    i64 rank(T tolerance = T(-1)) const {
        if (sigma.empty()) return 0;
        T tol = tolerance;
        if (tol < T(0)) {
            i64 mx = (m > n) ? m : n;
            tol = static_cast<T>(mx) * std::numeric_limits<T>::epsilon() * sigma[0];
        }
        i64 r = 0;
        for (auto sv : sigma) if (sv > tol) ++r;
        return r;
    }

    /// Pseudoinverse solve: x = V * diag(1/sigma) * U^T * b (with rcond threshold)
    Result<DenseMatrix<T>> solve(const DenseMatrix<T>& b, T rcond = T(-1)) const {
        if (b.rows() != m) return Status::invalid_argument("SVD solve: dimension mismatch", "decomposition");
        T threshold = rcond;
        if (threshold < T(0)) {
            i64 mx = (m > n) ? m : n;
            threshold = static_cast<T>(mx) * std::numeric_limits<T>::epsilon();
        }
        T cutoff = threshold * (sigma.empty() ? T(0) : sigma[0]);
        i64 nrhs = b.cols();
        i64 k = static_cast<i64>(sigma.size());
        // x = V * S^{-1} * U^T * b
        // Step 1: c = U^T * b  (k x nrhs)
        auto c = DenseMatrix<T>::zeros(k, nrhs);
        for (i64 i = 0; i < k; ++i)
            for (i64 j = 0; j < nrhs; ++j)
                for (i64 r = 0; r < U.rows(); ++r)
                    c(i, j) += U(r, i) * b(r, j);
        // Step 2: scale by 1/sigma (with cutoff)
        for (i64 i = 0; i < k; ++i) {
            T sv = sigma[static_cast<size_t>(i)];
            T scale = (sv > cutoff) ? T(1) / sv : T(0);
            for (i64 j = 0; j < nrhs; ++j) c(i, j) *= scale;
        }
        // Step 3: x = V * c = Vt^T * c
        auto x = DenseMatrix<T>::zeros(n, nrhs);
        for (i64 i = 0; i < n; ++i)
            for (i64 j = 0; j < nrhs; ++j)
                for (i64 r = 0; r < k; ++r)
                    x(i, j) += Vt(r, i) * c(r, j);
        return x;
    }

    /// Compute pseudoinverse A^+
    Result<DenseMatrix<T>> pseudoinverse(T rcond = T(-1)) const {
        auto I = DenseMatrix<T>::identity(m);
        return solve(I, rcond);
    }
};

} // namespace hola::algo
