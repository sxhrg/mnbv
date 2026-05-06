// hola/algo/eigensolvers.h - Eigenvalue/eigenvector solvers
// 专题03: 特征值与特征向量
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
// Internal helpers for eigensolvers
// ============================================================================

namespace eigen_detail {

template <typename T>
T sign_of(T x) { return (x >= T(0)) ? T(1) : T(-1); }

template <typename T>
T hypot_safe(T a, T b) {
    T aa = std::abs(a), bb = std::abs(b);
    if (aa > bb) { T r = bb / aa; return aa * std::sqrt(T(1) + r * r); }
    if (bb > T(0)) { T r = aa / bb; return bb * std::sqrt(T(1) + r * r); }
    return T(0);
}

template <typename T>
void givens_rotation(T a, T b, T& c, T& s) {
    if (b == T(0)) { c = T(1); s = T(0); }
    else if (std::abs(b) > std::abs(a)) {
        T t = -a / b; s = T(1) / std::sqrt(T(1) + t * t); c = s * t;
    } else {
        T t = -b / a; c = T(1) / std::sqrt(T(1) + t * t); s = c * t;
    }
}

template <typename T>
void rotate_cols(DenseMatrix<T>& M, i64 p, i64 q, T c, T s, i64 nrows) {
    for (i64 i = 0; i < nrows; ++i) {
        T a = M(i, p), b = M(i, q);
        M(i, p) = c * a - s * b;
        M(i, q) = s * a + c * b;
    }
}

template <typename T>
void rotate_rows(DenseMatrix<T>& M, i64 p, i64 q, T c, T s, i64 ncols) {
    for (i64 j = 0; j < ncols; ++j) {
        T a = M(p, j), b = M(q, j);
        M(p, j) = c * a - s * b;
        M(q, j) = s * a + c * b;
    }
}

template <typename T>
T vec_norm2(const T* v, i64 n) {
    T s = T(0);
    for (i64 i = 0; i < n; ++i) s += v[i] * v[i];
    return std::sqrt(s);
}

template <typename T>
T vec_normalize(T* v, i64 n) {
    T nm = vec_norm2(v, n);
    if (nm > std::numeric_limits<T>::min()) {
        T inv = T(1) / nm;
        for (i64 i = 0; i < n; ++i) v[i] *= inv;
    }
    return nm;
}

template <typename T>
T vec_dot(const T* a, const T* b, i64 n) {
    T s = T(0);
    for (i64 i = 0; i < n; ++i) s += a[i] * b[i];
    return s;
}

template <typename T>
void mat_vec_mul(const DenseMatrix<T>& A, const T* x, T* y, i64 n) {
    for (i64 i = 0; i < n; ++i) {
        T s = T(0);
        for (i64 j = 0; j < n; ++j) s += A(i, j) * x[j];
        y[i] = s;
    }
}

template <typename T>
bool lu_solve_inplace(const DenseMatrix<T>& A, const T* b, T* x, i64 n) {
    std::vector<T> lu(static_cast<size_t>(n * n));
    for (i64 i = 0; i < n; ++i)
        for (i64 j = 0; j < n; ++j)
            lu[static_cast<size_t>(i * n + j)] = A(i, j);
    for (i64 i = 0; i < n; ++i) x[i] = b[i];
    auto at = [&](i64 i, i64 j) -> T& { return lu[static_cast<size_t>(i * n + j)]; };
    for (i64 k = 0; k < n; ++k) {
        T mx = std::abs(at(k, k)); i64 mr = k;
        for (i64 i = k + 1; i < n; ++i) { T v = std::abs(at(i, k)); if (v > mx) { mx = v; mr = i; } }
        if (mx < std::numeric_limits<T>::min() * T(100)) return false;
        if (mr != k) {
            for (i64 j = 0; j < n; ++j) std::swap(at(k, j), at(mr, j));
            std::swap(x[k], x[mr]);
        }
        for (i64 i = k + 1; i < n; ++i) {
            T f = at(i, k) / at(k, k); at(i, k) = f;
            for (i64 j = k + 1; j < n; ++j) at(i, j) -= f * at(k, j);
            x[i] -= f * x[k];
        }
    }
    for (i64 i = n - 1; i >= 0; --i) {
        for (i64 j = i + 1; j < n; ++j) x[i] -= at(i, j) * x[j];
        x[i] /= at(i, i);
    }
    return true;
}

// ---- Householder tridiagonalization of symmetric matrix ----
// A -> Q^T A Q = tridiag(diag, offdiag)
// Q accumulated if non-null (must be identity on entry)
template <typename T>
void symmetric_tridiag(const DenseMatrix<T>& A, std::vector<T>& diag,
                       std::vector<T>& offdiag, DenseMatrix<T>* Q, i64 n) {
    // Flat row-major work copy
    std::vector<T> W(static_cast<size_t>(n * n));
    for (i64 i = 0; i < n; ++i)
        for (i64 j = 0; j < n; ++j)
            W[static_cast<size_t>(i * n + j)] = A(i, j);
    auto w = [&](i64 i, i64 j) -> T& { return W[static_cast<size_t>(i * n + j)]; };

    std::vector<T> u(static_cast<size_t>(n));
    std::vector<T> p(static_cast<size_t>(n));
    std::vector<T> q(static_cast<size_t>(n));

    for (i64 k = 0; k < n - 2; ++k) {
        i64 len = n - k - 1;

        // u = W(k+1:n, k)
        for (i64 i = 0; i < len; ++i)
            u[static_cast<size_t>(i)] = w(k + 1 + i, k);

        T sigma = T(0);
        for (i64 i = 0; i < len; ++i) sigma += u[static_cast<size_t>(i)] * u[static_cast<size_t>(i)];
        T norm_u = std::sqrt(sigma);

        if (norm_u < std::numeric_limits<T>::epsilon() * std::abs(w(k, k) + T(1))) {
            offdiag[static_cast<size_t>(k)] = u[0];
            continue;
        }

        T alpha = -sign_of(u[0]) * norm_u;
        u[0] -= alpha;

        // Normalize u so that H = I - 2 u u^T
        T unorm = T(0);
        for (i64 i = 0; i < len; ++i) unorm += u[static_cast<size_t>(i)] * u[static_cast<size_t>(i)];
        unorm = std::sqrt(unorm);
        if (unorm < std::numeric_limits<T>::min()) {
            offdiag[static_cast<size_t>(k)] = alpha;
            continue;
        }
        for (i64 i = 0; i < len; ++i) u[static_cast<size_t>(i)] /= unorm;

        // p = 2 * W_sub * u
        for (i64 i = 0; i < len; ++i) {
            T s = T(0);
            for (i64 j = 0; j < len; ++j)
                s += w(k + 1 + i, k + 1 + j) * u[static_cast<size_t>(j)];
            p[static_cast<size_t>(i)] = T(2) * s;
        }

        // K = u^T p
        T K = T(0);
        for (i64 i = 0; i < len; ++i) K += u[static_cast<size_t>(i)] * p[static_cast<size_t>(i)];

        // q = p - K u
        for (i64 i = 0; i < len; ++i)
            q[static_cast<size_t>(i)] = p[static_cast<size_t>(i)] - K * u[static_cast<size_t>(i)];

        // W_sub -= u q^T + q u^T  (symmetric rank-2)
        for (i64 i = 0; i < len; ++i) {
            for (i64 j = i; j < len; ++j) {
                T val = u[static_cast<size_t>(i)] * q[static_cast<size_t>(j)]
                      + q[static_cast<size_t>(i)] * u[static_cast<size_t>(j)];
                w(k + 1 + i, k + 1 + j) -= val;
                w(k + 1 + j, k + 1 + i) = w(k + 1 + i, k + 1 + j);
            }
        }

        offdiag[static_cast<size_t>(k)] = alpha;
        w(k, k + 1) = alpha; w(k + 1, k) = alpha;
        for (i64 i = k + 2; i < n; ++i) { w(i, k) = T(0); w(k, i) = T(0); }

        // Q <- Q * (I - 2 u u^T)
        if (Q) {
            for (i64 i = 0; i < n; ++i) {
                T dot = T(0);
                for (i64 j = 0; j < len; ++j)
                    dot += (*Q)(i, k + 1 + j) * u[static_cast<size_t>(j)];
                dot *= T(2);
                for (i64 j = 0; j < len; ++j)
                    (*Q)(i, k + 1 + j) -= dot * u[static_cast<size_t>(j)];
            }
        }
    }

    for (i64 i = 0; i < n; ++i) diag[static_cast<size_t>(i)] = w(i, i);
    if (n >= 2) offdiag[static_cast<size_t>(n - 2)] = w(n - 2, n - 1);
}

// ---- Implicit QR on symmetric tridiagonal with Wilkinson shift ----
// Golub-Van Loan Algorithm 8.3.2
// d = diagonal, e = off-diagonal. On exit d = eigenvalues.
// Q accumulated if non-null.
template <typename T>
bool tridiag_implicit_qr(std::vector<T>& d, std::vector<T>& e,
                         DenseMatrix<T>* Q, i64 n, i64 max_iter) {
    if (n <= 1) return true;
    T eps = std::numeric_limits<T>::epsilon();

    auto is_negligible = [&](i64 i) -> bool {
        T tst = std::abs(d[static_cast<size_t>(i)]) + std::abs(d[static_cast<size_t>(i + 1)]);
        if (tst == T(0)) tst = T(1);
        return std::abs(e[static_cast<size_t>(i)]) <= eps * tst;
    };

    for (i64 iter = 0; iter < max_iter; ++iter) {
        // Find the bottom-most unreduced subdiagonal
        i64 m = -1;
        for (i64 i = n - 2; i >= 0; --i) {
            if (!is_negligible(i)) { m = i + 1; break; }
        }
        if (m < 0) return true; // fully converged

        // Find l: start of unreduced block [l..m]
        i64 l = m - 1;
        while (l > 0 && !is_negligible(l - 1)) --l;

        // Wilkinson shift from trailing 2x2 block
        T dm = d[static_cast<size_t>(m)];
        T dm1 = d[static_cast<size_t>(m - 1)];
        T em1 = e[static_cast<size_t>(m - 1)];
        T delta = (dm1 - dm) / T(2);
        T mu;
        if (delta == T(0)) {
            mu = dm - std::abs(em1);
        } else {
            T r = hypot_safe(delta, em1);
            mu = dm - em1 * em1 / (delta + sign_of(delta) * r);
        }

        // Chase bulge
        T x = d[static_cast<size_t>(l)] - mu;
        T z = e[static_cast<size_t>(l)];

        for (i64 k = l; k < m; ++k) {
            T c, s;
            givens_rotation(x, z, c, s);

            if (k > l)
                e[static_cast<size_t>(k - 1)] = hypot_safe(x, z);

            T dk  = d[static_cast<size_t>(k)];
            T dk1 = d[static_cast<size_t>(k + 1)];
            T ek  = e[static_cast<size_t>(k)];

            // Similarity transform: G^T * T * G
            d[static_cast<size_t>(k)]     = c * c * dk - T(2) * c * s * ek + s * s * dk1;
            d[static_cast<size_t>(k + 1)] = s * s * dk + T(2) * c * s * ek + c * c * dk1;
            e[static_cast<size_t>(k)]     = c * s * (dk - dk1) + (c * c - s * s) * ek;

            if (k < m - 1) {
                T ek1 = e[static_cast<size_t>(k + 1)];
                z = -s * ek1;
                e[static_cast<size_t>(k + 1)] = c * ek1;
                x = e[static_cast<size_t>(k)];
            }

            if (Q) rotate_cols(*Q, k, k + 1, c, s, n);
        }
    }
    return false;
}

// ---- Hessenberg reduction via Householder ----
template <typename T>
void hessenberg_reduce(DenseMatrix<T>& H, DenseMatrix<T>* Q, i64 n) {
    std::vector<T> v(static_cast<size_t>(n));
    for (i64 k = 0; k < n - 2; ++k) {
        i64 len = n - k - 1;
        T sigma = T(0);
        for (i64 i = 0; i < len; ++i) {
            v[static_cast<size_t>(i)] = H(k + 1 + i, k);
            sigma += v[static_cast<size_t>(i)] * v[static_cast<size_t>(i)];
        }
        T norm_v = std::sqrt(sigma);
        if (norm_v < std::numeric_limits<T>::epsilon()) continue;

        T alpha = -sign_of(v[0]) * norm_v;
        v[0] -= alpha;
        T unorm = T(0);
        for (i64 i = 0; i < len; ++i) unorm += v[static_cast<size_t>(i)] * v[static_cast<size_t>(i)];
        unorm = std::sqrt(unorm);
        if (unorm < std::numeric_limits<T>::min()) continue;
        for (i64 i = 0; i < len; ++i) v[static_cast<size_t>(i)] /= unorm;

        // H <- (I - 2vv^T) H (I - 2vv^T)
        // Left: H[k+1:n, :] -= 2 v (v^T H[k+1:n, :])
        for (i64 j = 0; j < n; ++j) {
            T dot = T(0);
            for (i64 i = 0; i < len; ++i) dot += v[static_cast<size_t>(i)] * H(k + 1 + i, j);
            dot *= T(2);
            for (i64 i = 0; i < len; ++i) H(k + 1 + i, j) -= dot * v[static_cast<size_t>(i)];
        }
        // Right: H[:, k+1:n] -= 2 (H[:, k+1:n] v) v^T
        for (i64 i = 0; i < n; ++i) {
            T dot = T(0);
            for (i64 j = 0; j < len; ++j) dot += H(i, k + 1 + j) * v[static_cast<size_t>(j)];
            dot *= T(2);
            for (i64 j = 0; j < len; ++j) H(i, k + 1 + j) -= dot * v[static_cast<size_t>(j)];
        }
        // Q <- Q (I - 2vv^T)
        if (Q) {
            for (i64 i = 0; i < n; ++i) {
                T dot = T(0);
                for (i64 j = 0; j < len; ++j) dot += (*Q)(i, k + 1 + j) * v[static_cast<size_t>(j)];
                dot *= T(2);
                for (i64 j = 0; j < len; ++j) (*Q)(i, k + 1 + j) -= dot * v[static_cast<size_t>(j)];
            }
        }
    }
}

// ---- Francis double-shift QR on upper Hessenberg ----
// On exit H is in real Schur form (quasi-upper-triangular).
// Q accumulated if non-null.
template <typename T>
bool francis_qr(DenseMatrix<T>& H, DenseMatrix<T>* Q, i64 n, i64 max_iter) {
    T eps = std::numeric_limits<T>::epsilon();
    i64 nn = n;
    i64 total_iter = 0;

    while (nn > 1 && total_iter < max_iter) {
        // Find active block: largest nn such that H(nn-1, nn-2) != 0
        T tst = std::abs(H(nn - 2, nn - 2)) + std::abs(H(nn - 1, nn - 1));
        if (tst == T(0)) tst = T(1);
        if (std::abs(H(nn - 1, nn - 2)) <= eps * tst) {
            H(nn - 1, nn - 2) = T(0);
            --nn;
            continue;
        }

        // Check 2x2 block deflation
        if (nn > 2) {
            T tst2 = std::abs(H(nn - 3, nn - 3)) + std::abs(H(nn - 2, nn - 2));
            if (tst2 == T(0)) tst2 = T(1);
            if (std::abs(H(nn - 2, nn - 3)) <= eps * tst2) {
                H(nn - 2, nn - 3) = T(0);
                nn -= 2;
                continue;
            }
        }

        ++total_iter;

        // Find start of active unreduced Hessenberg block
        i64 lo = nn - 1;
        while (lo > 0) {
            T t2 = std::abs(H(lo - 1, lo - 1)) + std::abs(H(lo, lo));
            if (t2 == T(0)) t2 = T(1);
            if (std::abs(H(lo, lo - 1)) <= eps * t2) {
                H(lo, lo - 1) = T(0);
                break;
            }
            --lo;
        }

        if (nn - lo <= 1) { --nn; continue; }
        if (nn - lo == 2) { nn -= 2; continue; }

        // Double shift from trailing 2x2
        T a11 = H(nn - 2, nn - 2), a12 = H(nn - 2, nn - 1);
        T a21 = H(nn - 1, nn - 2), a22 = H(nn - 1, nn - 1);
        T s_tr = a11 + a22;
        T s_det = a11 * a22 - a12 * a21;

        // First column of (H - s1*I)(H - s2*I) = H^2 - s*H + det*I
        T h00 = H(lo, lo), h01 = H(lo, lo + 1);
        T h10 = H(lo + 1, lo), h11 = H(lo + 1, lo + 1);
        T x = h00 * h00 + h01 * h10 - s_tr * h00 + s_det;
        T y = h10 * (h00 + h11 - s_tr);
        T z = h10 * H(lo + 2, lo + 1);

        for (i64 k = lo; k < nn - 2; ++k) {
            // 3x1 Householder reflector
            T nrm = std::sqrt(x * x + y * y + z * z);
            if (nrm < std::numeric_limits<T>::min()) {
                x = H(k + 1, k);
                y = (k + 2 < nn) ? H(k + 2, k) : T(0);
                z = (k + 3 < nn) ? H(k + 3, k) : T(0);
                continue;
            }
            T v0 = x + sign_of(x) * nrm;
            T v1 = y;
            T v2 = z;
            T vsq = v0 * v0 + v1 * v1 + v2 * v2;
            if (vsq < std::numeric_limits<T>::min()) {
                x = H(k + 1, k);
                y = (k + 2 < nn) ? H(k + 2, k) : T(0);
                z = (k + 3 < nn) ? H(k + 3, k) : T(0);
                continue;
            }
            T tau = T(2) / vsq;

            // Left multiply: rows k, k+1, k+2
            i64 jstart = (k > lo) ? k - 1 : lo;
            for (i64 j = jstart; j < n; ++j) {
                T dot = v0 * H(k, j) + v1 * H(k + 1, j) + v2 * H(k + 2, j);
                dot *= tau;
                H(k, j)     -= dot * v0;
                H(k + 1, j) -= dot * v1;
                H(k + 2, j) -= dot * v2;
            }
            // Right multiply: cols k, k+1, k+2
            i64 iend = (k + 4 < nn) ? k + 4 : nn;
            for (i64 i = 0; i < iend; ++i) {
                T dot = v0 * H(i, k) + v1 * H(i, k + 1) + v2 * H(i, k + 2);
                dot *= tau;
                H(i, k)     -= dot * v0;
                H(i, k + 1) -= dot * v1;
                H(i, k + 2) -= dot * v2;
            }
            // Accumulate Q
            if (Q) {
                for (i64 i = 0; i < n; ++i) {
                    T dot = v0 * (*Q)(i, k) + v1 * (*Q)(i, k + 1) + v2 * (*Q)(i, k + 2);
                    dot *= tau;
                    (*Q)(i, k)     -= dot * v0;
                    (*Q)(i, k + 1) -= dot * v1;
                    (*Q)(i, k + 2) -= dot * v2;
                }
            }

            x = H(k + 1, k);
            y = H(k + 2, k);
            z = (k + 3 < nn) ? H(k + 3, k) : T(0);
        }

        // Final 2x1 Givens rotation
        i64 k = nn - 2;
        T c, s;
        givens_rotation(x, y, c, s);
        i64 jstart = (k > lo) ? k - 1 : lo;
        for (i64 j = jstart; j < n; ++j) {
            T a = H(k, j), b = H(k + 1, j);
            H(k, j)     = c * a - s * b;
            H(k + 1, j) = s * a + c * b;
        }
        for (i64 i = 0; i < nn; ++i) {
            T a = H(i, k), b = H(i, k + 1);
            H(i, k)     = c * a - s * b;
            H(i, k + 1) = s * a + c * b;
        }
        if (Q) rotate_cols(*Q, k, k + 1, c, s, n);
    }
    return nn <= 1;
}

// Extract eigenvalues from real Schur form
template <typename T>
void extract_schur_eigenvalues(const DenseMatrix<T>& H, i64 n,
                               std::vector<T>& real_parts, std::vector<T>& imag_parts) {
    real_parts.resize(static_cast<size_t>(n));
    imag_parts.resize(static_cast<size_t>(n));
    i64 i = 0;
    while (i < n) {
        if (i == n - 1 || std::abs(H(i + 1, i)) <=
            std::numeric_limits<T>::epsilon() * (std::abs(H(i, i)) + std::abs(H(i + 1, i + 1)) + T(1))) {
            // 1x1 block: real eigenvalue
            real_parts[static_cast<size_t>(i)] = H(i, i);
            imag_parts[static_cast<size_t>(i)] = T(0);
            ++i;
        } else {
            // 2x2 block: possibly complex conjugate pair
            T a = H(i, i), b = H(i, i + 1);
            T c = H(i + 1, i), d = H(i + 1, i + 1);
            T tr = a + d;
            T det = a * d - b * c;
            T disc = tr * tr - T(4) * det;
            if (disc >= T(0)) {
                T sq = std::sqrt(disc);
                real_parts[static_cast<size_t>(i)]     = (tr + sq) / T(2);
                imag_parts[static_cast<size_t>(i)]     = T(0);
                real_parts[static_cast<size_t>(i + 1)] = (tr - sq) / T(2);
                imag_parts[static_cast<size_t>(i + 1)] = T(0);
            } else {
                T sq = std::sqrt(-disc);
                real_parts[static_cast<size_t>(i)]     = tr / T(2);
                imag_parts[static_cast<size_t>(i)]     = sq / T(2);
                real_parts[static_cast<size_t>(i + 1)] = tr / T(2);
                imag_parts[static_cast<size_t>(i + 1)] = -sq / T(2);
            }
            i += 2;
        }
    }
}

} // namespace eigen_detail

// ============================================================================
// SymmetricEigenDecomposition
// ============================================================================

template <typename T>
struct SymmetricEigenDecomposition {
    std::vector<T> eigenvalues;     // sorted ascending
    DenseMatrix<T> eigenvectors;    // columns are eigenvectors
    i64 n;

    static Result<SymmetricEigenDecomposition> compute(const DenseMatrix<T>& A) {
        if (!A.is_square())
            return Status::invalid_argument("SymmetricEigen: requires square matrix", "eigensolvers");
        i64 nn = A.rows();
        if (nn == 0)
            return Status::invalid_argument("SymmetricEigen: empty matrix", "eigensolvers");

        // 1x1
        if (nn == 1) {
            SymmetricEigenDecomposition res;
            res.n = 1;
            res.eigenvalues = { A(0, 0) };
            res.eigenvectors = DenseMatrix<T>::identity(1);
            return res;
        }

        // 2x2 analytical
        if (nn == 2) return solve_2x2_sym(A);

        // Check if diagonal
        bool is_diag = true;
        for (i64 i = 0; i < nn && is_diag; ++i)
            for (i64 j = 0; j < nn && is_diag; ++j)
                if (i != j && std::abs(A(i, j)) > std::numeric_limits<T>::epsilon() *
                    (std::abs(A(i, i)) + std::abs(A(j, j)) + T(1)))
                    is_diag = false;
        if (is_diag) {
            SymmetricEigenDecomposition res;
            res.n = nn;
            res.eigenvalues.resize(static_cast<size_t>(nn));
            for (i64 i = 0; i < nn; ++i) res.eigenvalues[static_cast<size_t>(i)] = A(i, i);
            res.eigenvectors = DenseMatrix<T>::identity(nn);
            // Sort ascending
            for (i64 i = 0; i < nn; ++i) {
                i64 mi = i;
                for (i64 j = i + 1; j < nn; ++j)
                    if (res.eigenvalues[static_cast<size_t>(j)] < res.eigenvalues[static_cast<size_t>(mi)]) mi = j;
                if (mi != i) {
                    std::swap(res.eigenvalues[static_cast<size_t>(i)], res.eigenvalues[static_cast<size_t>(mi)]);
                    for (i64 r = 0; r < nn; ++r)
                        std::swap(res.eigenvectors(r, i), res.eigenvectors(r, mi));
                }
            }
            return res;
        }

        // General: Householder tridiagonalization + implicit QR
        std::vector<T> diag(static_cast<size_t>(nn));
        std::vector<T> offdiag(static_cast<size_t>(nn - 1), T(0));
        auto Q = DenseMatrix<T>::identity(nn);

        eigen_detail::symmetric_tridiag(A, diag, offdiag, &Q, nn);

        i64 max_iter = 30 * nn;
        bool converged = eigen_detail::tridiag_implicit_qr(diag, offdiag, &Q, nn, max_iter);
        if (!converged)
            return Status::deadline_exceeded("SymmetricEigen: QR iteration did not converge after "
                + std::to_string(max_iter) + " iterations", "eigensolvers");

        // Sort ascending and permute eigenvectors
        for (i64 i = 0; i < nn; ++i) {
            i64 mi = i;
            for (i64 j = i + 1; j < nn; ++j)
                if (diag[static_cast<size_t>(j)] < diag[static_cast<size_t>(mi)]) mi = j;
            if (mi != i) {
                std::swap(diag[static_cast<size_t>(i)], diag[static_cast<size_t>(mi)]);
                for (i64 r = 0; r < nn; ++r)
                    std::swap(Q(r, i), Q(r, mi));
            }
        }

        SymmetricEigenDecomposition res;
        res.n = nn;
        res.eigenvalues = std::move(diag);
        res.eigenvectors = std::move(Q);
        return res;
    }

    static Result<std::vector<T>> eigenvalues_only(const DenseMatrix<T>& A) {
        if (!A.is_square())
            return Status::invalid_argument("SymmetricEigen: requires square matrix", "eigensolvers");
        i64 nn = A.rows();
        if (nn == 0)
            return Status::invalid_argument("SymmetricEigen: empty matrix", "eigensolvers");
        if (nn == 1) return std::vector<T>{ A(0, 0) };
        if (nn == 2) {
            T a = A(0, 0), b = A(0, 1), d = A(1, 1);
            T tr = a + d;
            T det = a * d - b * b;
            T disc = tr * tr - T(4) * det;
            if (disc < T(0)) disc = T(0);
            T sq = std::sqrt(disc);
            std::vector<T> ev = { (tr - sq) / T(2), (tr + sq) / T(2) };
            return ev;
        }

        std::vector<T> diag(static_cast<size_t>(nn));
        std::vector<T> offdiag(static_cast<size_t>(nn - 1), T(0));
        eigen_detail::symmetric_tridiag(A, diag, offdiag, nullptr, nn);

        i64 max_iter = 30 * nn;
        bool converged = eigen_detail::tridiag_implicit_qr(diag, offdiag, nullptr, nn, max_iter);
        if (!converged)
            return Status::deadline_exceeded("SymmetricEigen: QR did not converge", "eigensolvers");

        std::sort(diag.begin(), diag.end());
        return diag;
    }

private:
    static Result<SymmetricEigenDecomposition> solve_2x2_sym(const DenseMatrix<T>& A) {
        T a = A(0, 0), b = (A(0, 1) + A(1, 0)) / T(2), d = A(1, 1);
        T tr = a + d;
        T det = a * d - b * b;
        T disc = tr * tr - T(4) * det;
        if (disc < T(0)) disc = T(0);
        T sq = std::sqrt(disc);
        T e1 = (tr - sq) / T(2);
        T e2 = (tr + sq) / T(2);

        SymmetricEigenDecomposition res;
        res.n = 2;
        res.eigenvalues = { e1, e2 };
        res.eigenvectors = DenseMatrix<T>::zeros(2, 2);

        if (std::abs(b) > std::numeric_limits<T>::epsilon() * (std::abs(a) + std::abs(d) + T(1))) {
            T v1x = -b, v1y = a - e1;
            T n1 = std::sqrt(v1x * v1x + v1y * v1y);
            if (n1 > std::numeric_limits<T>::min()) {
                res.eigenvectors(0, 0) = v1x / n1;
                res.eigenvectors(1, 0) = v1y / n1;
            } else {
                res.eigenvectors(0, 0) = T(1);
                res.eigenvectors(1, 0) = T(0);
            }
            res.eigenvectors(0, 1) = -res.eigenvectors(1, 0);
            res.eigenvectors(1, 1) = res.eigenvectors(0, 0);
        } else {
            res.eigenvectors = DenseMatrix<T>::identity(2);
            if (a > d) {
                std::swap(res.eigenvalues[0], res.eigenvalues[1]);
                res.eigenvectors(0, 0) = T(0); res.eigenvectors(1, 0) = T(1);
                res.eigenvectors(0, 1) = T(1); res.eigenvectors(1, 1) = T(0);
            }
        }
        return res;
    }
};

// ============================================================================
// GeneralEigenDecomposition
// ============================================================================

template <typename T>
struct GeneralEigenDecomposition {
    std::vector<T> eigenvalues_real;   // real parts
    std::vector<T> eigenvalues_imag;   // imaginary parts
    DenseMatrix<T> eigenvectors;       // right eigenvectors
    i64 n;

    static Result<GeneralEigenDecomposition> compute(const DenseMatrix<T>& A) {
        if (!A.is_square())
            return Status::invalid_argument("GeneralEigen: requires square matrix", "eigensolvers");
        i64 nn = A.rows();
        if (nn == 0)
            return Status::invalid_argument("GeneralEigen: empty matrix", "eigensolvers");

        // 1x1
        if (nn == 1) {
            GeneralEigenDecomposition res;
            res.n = 1;
            res.eigenvalues_real = { A(0, 0) };
            res.eigenvalues_imag = { T(0) };
            res.eigenvectors = DenseMatrix<T>::identity(1);
            return res;
        }

        // 2x2 analytical
        if (nn == 2) {
            T a = A(0, 0), b = A(0, 1), c = A(1, 0), d = A(1, 1);
            T tr = a + d;
            T det = a * d - b * c;
            T disc = tr * tr - T(4) * det;

            GeneralEigenDecomposition res;
            res.n = 2;
            res.eigenvalues_real.resize(2);
            res.eigenvalues_imag.resize(2);
            res.eigenvectors = DenseMatrix<T>::zeros(2, 2);

            if (disc >= T(0)) {
                T sq = std::sqrt(disc);
                res.eigenvalues_real[0] = (tr + sq) / T(2);
                res.eigenvalues_real[1] = (tr - sq) / T(2);
                res.eigenvalues_imag[0] = T(0);
                res.eigenvalues_imag[1] = T(0);
                // Eigenvectors
                for (i64 idx = 0; idx < 2; ++idx) {
                    T lam = res.eigenvalues_real[static_cast<size_t>(idx)];
                    T vx, vy;
                    if (std::abs(c) > std::abs(a - lam)) {
                        vx = (lam - d) / c; vy = T(1);
                    } else if (std::abs(a - lam) > std::numeric_limits<T>::min()) {
                        vx = T(1); vy = (lam - a) / b;
                    } else {
                        vx = T(1); vy = T(0);
                    }
                    T nm = std::sqrt(vx * vx + vy * vy);
                    if (nm > std::numeric_limits<T>::min()) { vx /= nm; vy /= nm; }
                    res.eigenvectors(0, idx) = vx;
                    res.eigenvectors(1, idx) = vy;
                }
            } else {
                T sq = std::sqrt(-disc);
                res.eigenvalues_real[0] = tr / T(2);
                res.eigenvalues_imag[0] = sq / T(2);
                res.eigenvalues_real[1] = tr / T(2);
                res.eigenvalues_imag[1] = -sq / T(2);
                // For complex eigenvalues, store real/imag parts of eigenvector in columns
                T lam_r = tr / T(2), lam_i = sq / T(2);
                // (A - lam*I)v = 0 => (a-lam_r)*vr - lam_i*vi + b*wr = 0 etc.
                // Simple approach: first column = real part, second = imag part
                if (std::abs(b) > std::numeric_limits<T>::min()) {
                    res.eigenvectors(0, 0) = b;
                    res.eigenvectors(0, 1) = T(0);
                    res.eigenvectors(1, 0) = lam_r - a;
                    res.eigenvectors(1, 1) = lam_i;
                } else {
                    res.eigenvectors(0, 0) = T(1);
                    res.eigenvectors(1, 0) = T(0);
                    res.eigenvectors(0, 1) = T(0);
                    res.eigenvectors(1, 1) = T(1);
                }
            }
            return res;
        }

        // General: Hessenberg reduction + Francis QR
        auto H = A.clone();
        auto Q = DenseMatrix<T>::identity(nn);

        eigen_detail::hessenberg_reduce(H, &Q, nn);

        i64 max_iter = 30 * nn;
        bool converged = eigen_detail::francis_qr(H, &Q, nn, max_iter);
        if (!converged)
            return Status::deadline_exceeded("GeneralEigen: Francis QR did not converge after "
                + std::to_string(max_iter) + " iterations", "eigensolvers");

        // Extract eigenvalues from real Schur form
        GeneralEigenDecomposition res;
        res.n = nn;
        eigen_detail::extract_schur_eigenvalues(H, nn, res.eigenvalues_real, res.eigenvalues_imag);

        // Back-substitute to get eigenvectors from Schur form
        // Compute right eigenvectors of the Schur matrix, then transform by Q
        auto V = back_substitute_schur(H, nn);
        // Transform: eigenvectors = Q * V
        auto qv = Q.multiply(V);
        if (qv.ok()) {
            res.eigenvectors = std::move(qv.value());
            // Normalize columns
            for (i64 j = 0; j < nn; ++j) {
                T nm = T(0);
                for (i64 i = 0; i < nn; ++i) nm += res.eigenvectors(i, j) * res.eigenvectors(i, j);
                nm = std::sqrt(nm);
                if (nm > std::numeric_limits<T>::min())
                    for (i64 i = 0; i < nn; ++i) res.eigenvectors(i, j) /= nm;
            }
        } else {
            res.eigenvectors = std::move(Q);
        }

        return res;
    }

    static Result<GeneralEigenDecomposition> eigenvalues_only(const DenseMatrix<T>& A) {
        if (!A.is_square())
            return Status::invalid_argument("GeneralEigen: requires square matrix", "eigensolvers");
        i64 nn = A.rows();
        if (nn == 0)
            return Status::invalid_argument("GeneralEigen: empty matrix", "eigensolvers");

        if (nn == 1) {
            GeneralEigenDecomposition res;
            res.n = 1;
            res.eigenvalues_real = { A(0, 0) };
            res.eigenvalues_imag = { T(0) };
            res.eigenvectors = DenseMatrix<T>::zeros(0, 0);
            return res;
        }

        auto H = A.clone();
        eigen_detail::hessenberg_reduce(H, nullptr, nn);

        i64 max_iter = 30 * nn;
        bool converged = eigen_detail::francis_qr(H, nullptr, nn, max_iter);
        if (!converged)
            return Status::deadline_exceeded("GeneralEigen: Francis QR did not converge", "eigensolvers");

        GeneralEigenDecomposition res;
        res.n = nn;
        eigen_detail::extract_schur_eigenvalues(H, nn, res.eigenvalues_real, res.eigenvalues_imag);
        res.eigenvectors = DenseMatrix<T>::zeros(0, 0);
        return res;
    }

    bool has_complex_eigenvalues() const {
        for (size_t i = 0; i < eigenvalues_imag.size(); ++i)
            if (std::abs(eigenvalues_imag[i]) > std::numeric_limits<T>::epsilon()) return true;
        return false;
    }

    i64 num_complex_pairs() const {
        i64 count = 0;
        for (size_t i = 0; i < eigenvalues_imag.size(); ++i)
            if (eigenvalues_imag[i] > std::numeric_limits<T>::epsilon()) ++count;
        return count;
    }

private:
    // Back-substitution on upper quasi-triangular (real Schur) matrix
    // to get right eigenvectors. Returns n x n matrix V.
    static DenseMatrix<T> back_substitute_schur(const DenseMatrix<T>& H, i64 n) {
        auto V = DenseMatrix<T>::identity(n);
        T eps = std::numeric_limits<T>::epsilon();

        for (i64 idx = n - 1; idx >= 0; --idx) {
            bool is_complex = (idx > 0 && std::abs(H(idx, idx - 1)) >
                eps * (std::abs(H(idx, idx)) + std::abs(H(idx - 1, idx - 1)) + T(1)));

            if (is_complex) {
                // 2x2 block: skip, eigenvectors already set from identity
                --idx; // skip the pair
                continue;
            }

            // Real eigenvalue: back-substitute
            T lam = H(idx, idx);
            V(idx, idx) = T(1);
            for (i64 i = idx - 1; i >= 0; --i) {
                T sum = T(0);
                for (i64 j = i + 1; j <= idx; ++j)
                    sum += H(i, j) * V(j, idx);
                T denom = H(i, i) - lam;
                if (std::abs(denom) < eps * (std::abs(H(i, i)) + std::abs(lam) + T(1)))
                    denom = eps * (std::abs(H(i, i)) + std::abs(lam) + T(1));
                V(i, idx) = -sum / denom;
            }
        }
        return V;
    }
};

// ============================================================================
// SpectralAnalysis
// ============================================================================

template <typename T>
struct SpectralAnalysis {
    /// Spectral radius: max |eigenvalue|
    static Result<T> spectral_radius(const DenseMatrix<T>& A) {
        auto result = GeneralEigenDecomposition<T>::eigenvalues_only(A);
        if (!result.ok()) return result.error();
        auto& res = result.value();
        T max_abs = T(0);
        for (i64 i = 0; i < res.n; ++i) {
            T r = res.eigenvalues_real[static_cast<size_t>(i)];
            T im = res.eigenvalues_imag[static_cast<size_t>(i)];
            T mag = std::sqrt(r * r + im * im);
            if (mag > max_abs) max_abs = mag;
        }
        return max_abs;
    }

    /// Power iteration for dominant eigenvalue/eigenvector
    static Result<std::pair<T, DenseMatrix<T>>> power_iteration(
        const DenseMatrix<T>& A, i64 max_iter = 1000, T tol = T(1e-10)) {
        if (!A.is_square())
            return Status::invalid_argument("power_iteration: requires square matrix", "eigensolvers");
        i64 n = A.rows();
        if (n == 0)
            return Status::invalid_argument("power_iteration: empty matrix", "eigensolvers");

        // Deterministic initial vector
        auto x = DenseMatrix<T>::zeros(n, 1);
        for (i64 i = 0; i < n; ++i)
            x(i, 0) = T(1) + T(i % 7) * T(0.1);
        // Normalize
        T nm = T(0);
        for (i64 i = 0; i < n; ++i) nm += x(i, 0) * x(i, 0);
        nm = std::sqrt(nm);
        for (i64 i = 0; i < n; ++i) x(i, 0) /= nm;

        T lambda = T(0);
        std::vector<T> y(static_cast<size_t>(n));

        for (i64 iter = 0; iter < max_iter; ++iter) {
            // y = A * x
            for (i64 i = 0; i < n; ++i) {
                T s = T(0);
                for (i64 j = 0; j < n; ++j) s += A(i, j) * x(j, 0);
                y[static_cast<size_t>(i)] = s;
            }

            // Rayleigh quotient: lambda = x^T y
            T new_lambda = T(0);
            for (i64 i = 0; i < n; ++i) new_lambda += x(i, 0) * y[static_cast<size_t>(i)];

            // Normalize y
            nm = T(0);
            for (i64 i = 0; i < n; ++i) nm += y[static_cast<size_t>(i)] * y[static_cast<size_t>(i)];
            nm = std::sqrt(nm);
            if (nm < std::numeric_limits<T>::min())
                return Status::failed_precondition("power_iteration: zero vector encountered", "eigensolvers");
            for (i64 i = 0; i < n; ++i) x(i, 0) = y[static_cast<size_t>(i)] / nm;

            if (iter > 0 && std::abs(new_lambda - lambda) < tol * (std::abs(new_lambda) + T(1)))
                return std::pair<T, DenseMatrix<T>>{ new_lambda, std::move(x) };

            lambda = new_lambda;
        }

        return std::pair<T, DenseMatrix<T>>{ lambda, std::move(x) };
    }

    /// Inverse iteration for eigenvalue closest to sigma
    static Result<std::pair<T, DenseMatrix<T>>> inverse_iteration(
        const DenseMatrix<T>& A, T sigma, i64 max_iter = 1000, T tol = T(1e-10)) {
        if (!A.is_square())
            return Status::invalid_argument("inverse_iteration: requires square matrix", "eigensolvers");
        i64 n = A.rows();
        if (n == 0)
            return Status::invalid_argument("inverse_iteration: empty matrix", "eigensolvers");

        // Build (A - sigma*I)
        auto Ashift = A.clone();
        for (i64 i = 0; i < n; ++i) Ashift(i, i) -= sigma;

        // Initial vector
        std::vector<T> x(static_cast<size_t>(n));
        for (i64 i = 0; i < n; ++i) x[static_cast<size_t>(i)] = T(1) + T(i % 7) * T(0.1);
        eigen_detail::vec_normalize(x.data(), n);

        std::vector<T> y(static_cast<size_t>(n));
        T lambda = sigma;

        for (i64 iter = 0; iter < max_iter; ++iter) {
            // Solve (A - sigma*I) * y = x
            bool ok = eigen_detail::lu_solve_inplace(Ashift, x.data(), y.data(), n);
            if (!ok)
                return Status::failed_precondition("inverse_iteration: singular shift matrix", "eigensolvers");

            // Rayleigh quotient on original A
            T rq_num = T(0), rq_den = T(0);
            std::vector<T> Ay(static_cast<size_t>(n));
            eigen_detail::mat_vec_mul(A, y.data(), Ay.data(), n);
            for (i64 i = 0; i < n; ++i) {
                rq_num += y[static_cast<size_t>(i)] * Ay[static_cast<size_t>(i)];
                rq_den += y[static_cast<size_t>(i)] * y[static_cast<size_t>(i)];
            }
            T new_lambda = (std::abs(rq_den) > std::numeric_limits<T>::min()) ? rq_num / rq_den : sigma;

            // Normalize y -> x
            eigen_detail::vec_normalize(y.data(), n);
            for (i64 i = 0; i < n; ++i) x[static_cast<size_t>(i)] = y[static_cast<size_t>(i)];

            if (iter > 0 && std::abs(new_lambda - lambda) < tol * (std::abs(new_lambda) + T(1))) {
                auto evec = DenseMatrix<T>::zeros(n, 1);
                for (i64 i = 0; i < n; ++i) evec(i, 0) = x[static_cast<size_t>(i)];
                return std::pair<T, DenseMatrix<T>>{ new_lambda, std::move(evec) };
            }
            lambda = new_lambda;
        }

        auto evec = DenseMatrix<T>::zeros(n, 1);
        for (i64 i = 0; i < n; ++i) evec(i, 0) = x[static_cast<size_t>(i)];
        return std::pair<T, DenseMatrix<T>>{ lambda, std::move(evec) };
    }

    /// Rayleigh quotient iteration
    static Result<std::pair<T, DenseMatrix<T>>> rayleigh_quotient_iteration(
        const DenseMatrix<T>& A, const DenseMatrix<T>& x0, i64 max_iter = 100, T tol = T(1e-12)) {
        if (!A.is_square())
            return Status::invalid_argument("rayleigh_quotient: requires square matrix", "eigensolvers");
        i64 n = A.rows();
        if (n == 0)
            return Status::invalid_argument("rayleigh_quotient: empty matrix", "eigensolvers");
        if (x0.rows() != n || x0.cols() != 1)
            return Status::invalid_argument("rayleigh_quotient: x0 must be n x 1", "eigensolvers");

        std::vector<T> x(static_cast<size_t>(n));
        for (i64 i = 0; i < n; ++i) x[static_cast<size_t>(i)] = x0(i, 0);
        eigen_detail::vec_normalize(x.data(), n);

        // Initial Rayleigh quotient
        std::vector<T> Ax(static_cast<size_t>(n));
        eigen_detail::mat_vec_mul(A, x.data(), Ax.data(), n);
        T mu = eigen_detail::vec_dot(x.data(), Ax.data(), n);

        std::vector<T> y(static_cast<size_t>(n));

        for (i64 iter = 0; iter < max_iter; ++iter) {
            // Build (A - mu*I)
            auto Ashift = A.clone();
            for (i64 i = 0; i < n; ++i) Ashift(i, i) -= mu;

            // Solve (A - mu*I) y = x
            bool ok = eigen_detail::lu_solve_inplace(Ashift, x.data(), y.data(), n);
            if (!ok) {
                // mu is (nearly) an eigenvalue - we've converged
                auto evec = DenseMatrix<T>::zeros(n, 1);
                for (i64 i = 0; i < n; ++i) evec(i, 0) = x[static_cast<size_t>(i)];
                return std::pair<T, DenseMatrix<T>>{ mu, std::move(evec) };
            }

            eigen_detail::vec_normalize(y.data(), n);
            for (i64 i = 0; i < n; ++i) x[static_cast<size_t>(i)] = y[static_cast<size_t>(i)];

            // New Rayleigh quotient
            eigen_detail::mat_vec_mul(A, x.data(), Ax.data(), n);
            T new_mu = eigen_detail::vec_dot(x.data(), Ax.data(), n);

            if (std::abs(new_mu - mu) < tol * (std::abs(new_mu) + T(1))) {
                auto evec = DenseMatrix<T>::zeros(n, 1);
                for (i64 i = 0; i < n; ++i) evec(i, 0) = x[static_cast<size_t>(i)];
                return std::pair<T, DenseMatrix<T>>{ new_mu, std::move(evec) };
            }
            mu = new_mu;
        }

        auto evec = DenseMatrix<T>::zeros(n, 1);
        for (i64 i = 0; i < n; ++i) evec(i, 0) = x[static_cast<size_t>(i)];
        return std::pair<T, DenseMatrix<T>>{ mu, std::move(evec) };
    }

    /// Verify eigendecomposition: ||A*v - lambda*v|| / (||A|| * ||v||)
    static T residual(const DenseMatrix<T>& A, T eigenvalue, const DenseMatrix<T>& eigenvector) {
        i64 n = A.rows();
        if (n == 0 || eigenvector.rows() != n || eigenvector.cols() != 1) return T(-1);

        // Compute A*v
        std::vector<T> Av(static_cast<size_t>(n));
        for (i64 i = 0; i < n; ++i) {
            T s = T(0);
            for (i64 j = 0; j < n; ++j) s += A(i, j) * eigenvector(j, 0);
            Av[static_cast<size_t>(i)] = s;
        }

        // Compute A*v - lambda*v
        T res_norm = T(0);
        for (i64 i = 0; i < n; ++i) {
            T diff = Av[static_cast<size_t>(i)] - eigenvalue * eigenvector(i, 0);
            res_norm += diff * diff;
        }
        res_norm = std::sqrt(res_norm);

        T a_norm = static_cast<T>(A.frobenius_norm());
        T v_norm = T(0);
        for (i64 i = 0; i < n; ++i) v_norm += eigenvector(i, 0) * eigenvector(i, 0);
        v_norm = std::sqrt(v_norm);

        T denom = a_norm * v_norm;
        if (denom < std::numeric_limits<T>::min()) return res_norm;
        return res_norm / denom;
    }
};

} // namespace hola::algo
