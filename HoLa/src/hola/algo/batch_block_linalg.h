// hola/algo/batch_block_linalg.h - Batch linear algebra, small matrix optimizations, block matrix algorithms
// 专题6: 批量线代与小矩阵优化 + 专题7: 块矩阵与分块算法
#pragma once

#include "hola/algo/dense_matrix.h"
#include "hola/algo/decomposition.h"
#include "hola/algo/types.h"
#include "hola/core/status.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace hola::algo {

// ============================================================================
// 1. SmallMatrix - Fixed-size micro-kernels (小矩阵微内核)
// ============================================================================

template <typename T>
struct SmallMatrix {

    // ---- 2x2 GEMM (fully unrolled) ----
    static void gemm_2x2(const T* A, const T* B, T* C) {
        C[0] = A[0]*B[0] + A[1]*B[2];
        C[1] = A[0]*B[1] + A[1]*B[3];
        C[2] = A[2]*B[0] + A[3]*B[2];
        C[3] = A[2]*B[1] + A[3]*B[3];
    }

    // ---- 3x3 GEMM (fully unrolled) ----
    static void gemm_3x3(const T* A, const T* B, T* C) {
        C[0] = A[0]*B[0] + A[1]*B[3] + A[2]*B[6];
        C[1] = A[0]*B[1] + A[1]*B[4] + A[2]*B[7];
        C[2] = A[0]*B[2] + A[1]*B[5] + A[2]*B[8];
        C[3] = A[3]*B[0] + A[4]*B[3] + A[5]*B[6];
        C[4] = A[3]*B[1] + A[4]*B[4] + A[5]*B[7];
        C[5] = A[3]*B[2] + A[4]*B[5] + A[5]*B[8];
        C[6] = A[6]*B[0] + A[7]*B[3] + A[8]*B[6];
        C[7] = A[6]*B[1] + A[7]*B[4] + A[8]*B[7];
        C[8] = A[6]*B[2] + A[7]*B[5] + A[8]*B[8];
    }

    // ---- 4x4 GEMM (fully unrolled) ----
    static void gemm_4x4(const T* A, const T* B, T* C) {
        C[ 0] = A[ 0]*B[ 0] + A[ 1]*B[ 4] + A[ 2]*B[ 8] + A[ 3]*B[12];
        C[ 1] = A[ 0]*B[ 1] + A[ 1]*B[ 5] + A[ 2]*B[ 9] + A[ 3]*B[13];
        C[ 2] = A[ 0]*B[ 2] + A[ 1]*B[ 6] + A[ 2]*B[10] + A[ 3]*B[14];
        C[ 3] = A[ 0]*B[ 3] + A[ 1]*B[ 7] + A[ 2]*B[11] + A[ 3]*B[15];
        C[ 4] = A[ 4]*B[ 0] + A[ 5]*B[ 4] + A[ 6]*B[ 8] + A[ 7]*B[12];
        C[ 5] = A[ 4]*B[ 1] + A[ 5]*B[ 5] + A[ 6]*B[ 9] + A[ 7]*B[13];
        C[ 6] = A[ 4]*B[ 2] + A[ 5]*B[ 6] + A[ 6]*B[10] + A[ 7]*B[14];
        C[ 7] = A[ 4]*B[ 3] + A[ 5]*B[ 7] + A[ 6]*B[11] + A[ 7]*B[15];
        C[ 8] = A[ 8]*B[ 0] + A[ 9]*B[ 4] + A[10]*B[ 8] + A[11]*B[12];
        C[ 9] = A[ 8]*B[ 1] + A[ 9]*B[ 5] + A[10]*B[ 9] + A[11]*B[13];
        C[10] = A[ 8]*B[ 2] + A[ 9]*B[ 6] + A[10]*B[10] + A[11]*B[14];
        C[11] = A[ 8]*B[ 3] + A[ 9]*B[ 7] + A[10]*B[11] + A[11]*B[15];
        C[12] = A[12]*B[ 0] + A[13]*B[ 4] + A[14]*B[ 8] + A[15]*B[12];
        C[13] = A[12]*B[ 1] + A[13]*B[ 5] + A[14]*B[ 9] + A[15]*B[13];
        C[14] = A[12]*B[ 2] + A[13]*B[ 6] + A[14]*B[10] + A[15]*B[14];
        C[15] = A[12]*B[ 3] + A[13]*B[ 7] + A[14]*B[11] + A[15]*B[15];
    }

    // ---- Determinants ----

    static T det_2x2(const T* A) {
        return A[0]*A[3] - A[1]*A[2];
    }

    static T det_3x3(const T* A) {
        return A[0]*(A[4]*A[8] - A[5]*A[7])
             - A[1]*(A[3]*A[8] - A[5]*A[6])
             + A[2]*(A[3]*A[7] - A[4]*A[6]);
    }

    static T det_4x4(const T* A) {
        T s0 = A[ 0]*A[ 5] - A[ 1]*A[ 4];
        T s1 = A[ 0]*A[ 6] - A[ 2]*A[ 4];
        T s2 = A[ 0]*A[ 7] - A[ 3]*A[ 4];
        T s3 = A[ 1]*A[ 6] - A[ 2]*A[ 5];
        T s4 = A[ 1]*A[ 7] - A[ 3]*A[ 5];
        T s5 = A[ 2]*A[ 7] - A[ 3]*A[ 6];
        T c5 = A[10]*A[15] - A[11]*A[14];
        T c4 = A[ 9]*A[15] - A[11]*A[13];
        T c3 = A[ 9]*A[14] - A[10]*A[13];
        T c2 = A[ 8]*A[15] - A[11]*A[12];
        T c1 = A[ 8]*A[14] - A[10]*A[12];
        T c0 = A[ 8]*A[13] - A[ 9]*A[12];
        return s0*c5 - s1*c4 + s2*c3 + s3*c2 - s4*c1 + s5*c0;
    }

    // ---- Inverses ----

    static bool inv_2x2(const T* A, T* out) {
        T d = det_2x2(A);
        if (std::abs(d) < std::numeric_limits<T>::min()) return false;
        T inv_d = T(1) / d;
        out[0] =  A[3] * inv_d;
        out[1] = -A[1] * inv_d;
        out[2] = -A[2] * inv_d;
        out[3] =  A[0] * inv_d;
        return true;
    }

    static bool inv_3x3(const T* A, T* out) {
        T d = det_3x3(A);
        if (std::abs(d) < std::numeric_limits<T>::min()) return false;
        T inv_d = T(1) / d;
        out[0] = (A[4]*A[8] - A[5]*A[7]) * inv_d;
        out[1] = (A[2]*A[7] - A[1]*A[8]) * inv_d;
        out[2] = (A[1]*A[5] - A[2]*A[4]) * inv_d;
        out[3] = (A[5]*A[6] - A[3]*A[8]) * inv_d;
        out[4] = (A[0]*A[8] - A[2]*A[6]) * inv_d;
        out[5] = (A[2]*A[3] - A[0]*A[5]) * inv_d;
        out[6] = (A[3]*A[7] - A[4]*A[6]) * inv_d;
        out[7] = (A[1]*A[6] - A[0]*A[7]) * inv_d;
        out[8] = (A[0]*A[4] - A[1]*A[3]) * inv_d;
        return true;
    }

    static bool inv_4x4(const T* A, T* out) {
        T s0 = A[ 0]*A[ 5] - A[ 1]*A[ 4];
        T s1 = A[ 0]*A[ 6] - A[ 2]*A[ 4];
        T s2 = A[ 0]*A[ 7] - A[ 3]*A[ 4];
        T s3 = A[ 1]*A[ 6] - A[ 2]*A[ 5];
        T s4 = A[ 1]*A[ 7] - A[ 3]*A[ 5];
        T s5 = A[ 2]*A[ 7] - A[ 3]*A[ 6];
        T c5 = A[10]*A[15] - A[11]*A[14];
        T c4 = A[ 9]*A[15] - A[11]*A[13];
        T c3 = A[ 9]*A[14] - A[10]*A[13];
        T c2 = A[ 8]*A[15] - A[11]*A[12];
        T c1 = A[ 8]*A[14] - A[10]*A[12];
        T c0 = A[ 8]*A[13] - A[ 9]*A[12];
        T d = s0*c5 - s1*c4 + s2*c3 + s3*c2 - s4*c1 + s5*c0;
        if (std::abs(d) < std::numeric_limits<T>::min()) return false;
        T inv_d = T(1) / d;
        out[ 0] = ( A[ 5]*c5 - A[ 6]*c4 + A[ 7]*c3) * inv_d;
        out[ 1] = (-A[ 1]*c5 + A[ 2]*c4 - A[ 3]*c3) * inv_d;
        out[ 2] = ( A[13]*s5 - A[14]*s4 + A[15]*s3) * inv_d;
        out[ 3] = (-A[ 9]*s5 + A[10]*s4 - A[11]*s3) * inv_d;
        out[ 4] = (-A[ 4]*c5 + A[ 6]*c2 - A[ 7]*c1) * inv_d;
        out[ 5] = ( A[ 0]*c5 - A[ 2]*c2 + A[ 3]*c1) * inv_d;
        out[ 6] = (-A[12]*s5 + A[14]*s2 - A[15]*s1) * inv_d;
        out[ 7] = ( A[ 8]*s5 - A[10]*s2 + A[11]*s1) * inv_d;
        out[ 8] = ( A[ 4]*c4 - A[ 5]*c2 + A[ 7]*c0) * inv_d;
        out[ 9] = (-A[ 0]*c4 + A[ 1]*c2 - A[ 3]*c0) * inv_d;
        out[10] = ( A[12]*s4 - A[13]*s2 + A[15]*s0) * inv_d;
        out[11] = (-A[ 8]*s4 + A[ 9]*s2 - A[11]*s0) * inv_d;
        out[12] = (-A[ 4]*c3 + A[ 5]*c1 - A[ 6]*c0) * inv_d;
        out[13] = ( A[ 0]*c3 - A[ 1]*c1 + A[ 2]*c0) * inv_d;
        out[14] = (-A[12]*s3 + A[13]*s1 - A[14]*s0) * inv_d;
        out[15] = ( A[ 8]*s3 - A[ 9]*s1 + A[10]*s0) * inv_d;
        return true;
    }

    // ---- Fixed-size solves (A*x = b, no pivoting) ----

    static bool solve_2x2(const T* A, const T* b, T* x) {
        T inv[4];
        if (!inv_2x2(A, inv)) return false;
        x[0] = inv[0]*b[0] + inv[1]*b[1];
        x[1] = inv[2]*b[0] + inv[3]*b[1];
        return true;
    }

    static bool solve_3x3(const T* A, const T* b, T* x) {
        T inv[9];
        if (!inv_3x3(A, inv)) return false;
        x[0] = inv[0]*b[0] + inv[1]*b[1] + inv[2]*b[2];
        x[1] = inv[3]*b[0] + inv[4]*b[1] + inv[5]*b[2];
        x[2] = inv[6]*b[0] + inv[7]*b[1] + inv[8]*b[2];
        return true;
    }

    static bool solve_4x4(const T* A, const T* b, T* x) {
        T inv[16];
        if (!inv_4x4(A, inv)) return false;
        x[0] = inv[ 0]*b[0] + inv[ 1]*b[1] + inv[ 2]*b[2] + inv[ 3]*b[3];
        x[1] = inv[ 4]*b[0] + inv[ 5]*b[1] + inv[ 6]*b[2] + inv[ 7]*b[3];
        x[2] = inv[ 8]*b[0] + inv[ 9]*b[1] + inv[10]*b[2] + inv[11]*b[3];
        x[3] = inv[12]*b[0] + inv[13]*b[1] + inv[14]*b[2] + inv[15]*b[3];
        return true;
    }

    // ---- 2x2 symmetric eigenvalues/eigenvectors ----
    static void eig_sym_2x2(const T* A, T* eigenvalues, T* eigenvectors) {
        T a = A[0], b = A[1], d = A[3];
        T trace = a + d;
        T diff = a - d;
        T disc = std::sqrt(diff*diff + T(4)*b*b);
        eigenvalues[0] = (trace + disc) / T(2);
        eigenvalues[1] = (trace - disc) / T(2);

        if (std::abs(b) < std::numeric_limits<T>::min()) {
            if (a >= d) {
                eigenvectors[0] = T(1); eigenvectors[1] = T(0);
                eigenvectors[2] = T(0); eigenvectors[3] = T(1);
            } else {
                eigenvectors[0] = T(0); eigenvectors[1] = T(1);
                eigenvectors[2] = T(1); eigenvectors[3] = T(0);
            }
        } else {
            T v1x = eigenvalues[0] - d;
            T v1y = b;
            T len1 = std::sqrt(v1x*v1x + v1y*v1y);
            if (len1 > std::numeric_limits<T>::min()) {
                eigenvectors[0] = v1x / len1;
                eigenvectors[1] = v1y / len1;
            } else {
                eigenvectors[0] = T(1);
                eigenvectors[1] = T(0);
            }
            eigenvectors[2] = -eigenvectors[1];
            eigenvectors[3] =  eigenvectors[0];
        }
    }

    // ---- 2x2 SVD ----
    static void svd_2x2(const T* A, T* U, T* sigma, T* Vt) {
        T ata[4];
        ata[0] = A[0]*A[0] + A[2]*A[2];
        ata[1] = A[0]*A[1] + A[2]*A[3];
        ata[2] = ata[1];
        ata[3] = A[1]*A[1] + A[3]*A[3];

        T evals[2], evecs[4];
        eig_sym_2x2(ata, evals, evecs);

        sigma[0] = std::sqrt(std::abs(evals[0]));
        sigma[1] = std::sqrt(std::abs(evals[1]));

        Vt[0] = evecs[0]; Vt[1] = evecs[1];
        Vt[2] = evecs[2]; Vt[3] = evecs[3];

        if (sigma[0] > std::numeric_limits<T>::min()) {
            T inv_s0 = T(1) / sigma[0];
            U[0] = (A[0]*Vt[0] + A[1]*Vt[1]) * inv_s0;
            U[2] = (A[2]*Vt[0] + A[3]*Vt[1]) * inv_s0;
        } else {
            U[0] = T(1); U[2] = T(0);
        }
        if (sigma[1] > std::numeric_limits<T>::min()) {
            T inv_s1 = T(1) / sigma[1];
            U[1] = (A[0]*Vt[2] + A[1]*Vt[3]) * inv_s1;
            U[3] = (A[2]*Vt[2] + A[3]*Vt[3]) * inv_s1;
        } else {
            U[1] = -U[2]; U[3] = U[0];
        }
    }
};

// ============================================================================
// Internal helpers for SmallMatrix <-> DenseMatrix interop
// ============================================================================

namespace batch_detail {

template <typename T>
inline void dense_to_raw(const DenseMatrix<T>& M, T* raw) {
    i64 r = M.rows(), c = M.cols();
    for (i64 i = 0; i < r; ++i)
        for (i64 j = 0; j < c; ++j)
            raw[i * c + j] = M(i, j);
}

template <typename T>
inline DenseMatrix<T> raw_to_dense(const T* raw, i64 rows, i64 cols) {
    DenseMatrix<T> M(rows, cols);
    for (i64 i = 0; i < rows; ++i)
        for (i64 j = 0; j < cols; ++j)
            M(i, j) = raw[i * cols + j];
    return M;
}

// General NxN determinant via LU
template <typename T>
inline T general_determinant(const DenseMatrix<T>& A) {
    auto lu_res = LUDecomposition<T>::compute(A);
    if (!lu_res.ok()) return T(0);
    return lu_res.value().determinant();
}

// General NxN inverse via LU
template <typename T>
inline Result<DenseMatrix<T>> general_inverse(const DenseMatrix<T>& A) {
    auto lu_res = LUDecomposition<T>::compute(A);
    if (!lu_res.ok()) return lu_res.error();
    return lu_res.value().inverse();
}

// General NxN solve via LU
template <typename T>
inline Result<DenseMatrix<T>> general_solve(const DenseMatrix<T>& A, const DenseMatrix<T>& b) {
    auto lu_res = LUDecomposition<T>::compute(A);
    if (!lu_res.ok()) return lu_res.error();
    return lu_res.value().solve(b);
}

// General NxN eigenvalues for symmetric matrix (Jacobi iteration)
template <typename T>
inline std::vector<T> general_symmetric_eigenvalues(const DenseMatrix<T>& A) {
    i64 n = A.rows();
    std::vector<T> evals(static_cast<size_t>(n), T(0));
    if (n == 0) return evals;
    // Simple Jacobi eigenvalue algorithm for symmetric matrices
    DenseMatrix<T> M = A.clone();
    constexpr i32 max_iter = 200;
    T eps = std::numeric_limits<T>::epsilon() * T(100);
    for (i32 iter = 0; iter < max_iter; ++iter) {
        // Find largest off-diagonal element
        T max_off = T(0);
        i64 p = 0, q = 1;
        for (i64 i = 0; i < n; ++i) {
            for (i64 j = i + 1; j < n; ++j) {
                T v = std::abs(M(i, j));
                if (v > max_off) { max_off = v; p = i; q = j; }
            }
        }
        if (max_off < eps) break;
        // Compute Jacobi rotation
        T app = M(p, p), aqq = M(q, q), apq = M(p, q);
        T theta = (aqq - app) / (T(2) * apq);
        T t = (theta >= T(0) ? T(1) : T(-1)) / (std::abs(theta) + std::sqrt(theta * theta + T(1)));
        T c = T(1) / std::sqrt(t * t + T(1));
        T s = t * c;
        // Apply rotation
        for (i64 i = 0; i < n; ++i) {
            if (i == p || i == q) continue;
            T mip = M(i, p), miq = M(i, q);
            M(i, p) = c * mip - s * miq;
            M(p, i) = M(i, p);
            M(i, q) = s * mip + c * miq;
            M(q, i) = M(i, q);
        }
        T new_pp = c*c*app - T(2)*s*c*apq + s*s*aqq;
        T new_qq = s*s*app + T(2)*s*c*apq + c*c*aqq;
        M(p, p) = new_pp;
        M(q, q) = new_qq;
        M(p, q) = T(0);
        M(q, p) = T(0);
    }
    for (i64 i = 0; i < n; ++i) evals[static_cast<size_t>(i)] = M(i, i);
    // Sort descending
    std::sort(evals.begin(), evals.end(), [](T a, T b) { return a > b; });
    return evals;
}

} // namespace batch_detail

// ============================================================================
// 2. Batch operations (批任务对象)
// ============================================================================

template <typename T>
struct BatchResult {
    std::vector<DenseMatrix<T>> results;
    std::vector<bool> success;
    i64 total = 0;
    i64 succeeded = 0;

    std::string describe() const {
        std::ostringstream os;
        os << "BatchResult: " << succeeded << "/" << total << " succeeded";
        return os.str();
    }
};

template <typename T>
struct BatchLinAlg {

    // ---- Batch GEMM: C[i] = A[i] * B[i] ----
    static BatchResult<T> batch_gemm(
        const std::vector<DenseMatrix<T>>& A,
        const std::vector<DenseMatrix<T>>& B)
    {
        BatchResult<T> res;
        res.total = static_cast<i64>(A.size());
        res.results.resize(A.size());
        res.success.resize(A.size(), false);
        res.succeeded = 0;

        for (size_t idx = 0; idx < A.size(); ++idx) {
            const auto& a = A[idx];
            const auto& b = B[idx];
            if (a.cols() != b.rows()) continue;

            i64 m = a.rows(), n = b.cols(), k = a.cols();
            // Use SmallMatrix fast path for square small matrices
            if (m == k && k == n && m <= 4 && a.is_row_major() && b.is_row_major()) {
                DenseMatrix<T> C(m, n);
                if (m == 2) {
                    SmallMatrix<T>::gemm_2x2(a.data(), b.data(), C.data());
                } else if (m == 3) {
                    SmallMatrix<T>::gemm_3x3(a.data(), b.data(), C.data());
                } else { // m == 4
                    SmallMatrix<T>::gemm_4x4(a.data(), b.data(), C.data());
                }
                res.results[idx] = std::move(C);
                res.success[idx] = true;
                ++res.succeeded;
            } else {
                auto r = a.multiply(b);
                if (r.ok()) {
                    res.results[idx] = std::move(r.value());
                    res.success[idx] = true;
                    ++res.succeeded;
                }
            }
        }
        return res;
    }

    // ---- Batch solve: x[i] = A[i]^{-1} * b[i] ----
    static BatchResult<T> batch_solve(
        const std::vector<DenseMatrix<T>>& A,
        const std::vector<DenseMatrix<T>>& b)
    {
        BatchResult<T> res;
        res.total = static_cast<i64>(A.size());
        res.results.resize(A.size());
        res.success.resize(A.size(), false);
        res.succeeded = 0;

        for (size_t idx = 0; idx < A.size(); ++idx) {
            const auto& mat = A[idx];
            const auto& rhs = b[idx];
            if (!mat.is_square() || mat.rows() != rhs.rows()) continue;
            i64 n = mat.rows();

            // SmallMatrix fast path for single-column RHS
            if (n <= 4 && n >= 2 && rhs.cols() == 1 && mat.is_row_major()) {
                T raw_a[16], raw_b[4], raw_x[4];
                batch_detail::dense_to_raw(mat, raw_a);
                for (i64 i = 0; i < n; ++i) raw_b[i] = rhs(i, 0);
                bool ok = false;
                if (n == 2) ok = SmallMatrix<T>::solve_2x2(raw_a, raw_b, raw_x);
                else if (n == 3) ok = SmallMatrix<T>::solve_3x3(raw_a, raw_b, raw_x);
                else ok = SmallMatrix<T>::solve_4x4(raw_a, raw_b, raw_x);
                if (ok) {
                    DenseMatrix<T> x(n, 1);
                    for (i64 i = 0; i < n; ++i) x(i, 0) = raw_x[i];
                    res.results[idx] = std::move(x);
                    res.success[idx] = true;
                    ++res.succeeded;
                    continue;
                }
            }
            // General path
            auto r = batch_detail::general_solve(mat, rhs);
            if (r.ok()) {
                res.results[idx] = std::move(r.value());
                res.success[idx] = true;
                ++res.succeeded;
            }
        }
        return res;
    }

    // ---- Batch inverse: out[i] = A[i]^{-1} ----
    static BatchResult<T> batch_inverse(
        const std::vector<DenseMatrix<T>>& A)
    {
        BatchResult<T> res;
        res.total = static_cast<i64>(A.size());
        res.results.resize(A.size());
        res.success.resize(A.size(), false);
        res.succeeded = 0;

        for (size_t idx = 0; idx < A.size(); ++idx) {
            const auto& mat = A[idx];
            if (!mat.is_square()) continue;
            i64 n = mat.rows();

            // SmallMatrix fast path
            if (n <= 4 && n >= 2 && mat.is_row_major()) {
                T raw_a[16], raw_inv[16];
                batch_detail::dense_to_raw(mat, raw_a);
                bool ok = false;
                if (n == 2) ok = SmallMatrix<T>::inv_2x2(raw_a, raw_inv);
                else if (n == 3) ok = SmallMatrix<T>::inv_3x3(raw_a, raw_inv);
                else ok = SmallMatrix<T>::inv_4x4(raw_a, raw_inv);
                if (ok) {
                    res.results[idx] = batch_detail::raw_to_dense(raw_inv, n, n);
                    res.success[idx] = true;
                    ++res.succeeded;
                    continue;
                }
            }
            // General path
            auto r = batch_detail::general_inverse(mat);
            if (r.ok()) {
                res.results[idx] = std::move(r.value());
                res.success[idx] = true;
                ++res.succeeded;
            }
        }
        return res;
    }

    // ---- Batch determinant ----
    static std::vector<T> batch_determinant(
        const std::vector<DenseMatrix<T>>& A)
    {
        std::vector<T> dets(A.size(), T(0));
        for (size_t idx = 0; idx < A.size(); ++idx) {
            const auto& mat = A[idx];
            if (!mat.is_square()) continue;
            i64 n = mat.rows();
            if (n <= 4 && n >= 2 && mat.is_row_major()) {
                T raw[16];
                batch_detail::dense_to_raw(mat, raw);
                if (n == 2) dets[idx] = SmallMatrix<T>::det_2x2(raw);
                else if (n == 3) dets[idx] = SmallMatrix<T>::det_3x3(raw);
                else dets[idx] = SmallMatrix<T>::det_4x4(raw);
            } else if (n == 1) {
                dets[idx] = mat(0, 0);
            } else {
                dets[idx] = batch_detail::general_determinant(mat);
            }
        }
        return dets;
    }

    // ---- Batch eigenvalues (symmetric) ----
    static std::vector<std::vector<T>> batch_eigenvalues(
        const std::vector<DenseMatrix<T>>& A)
    {
        std::vector<std::vector<T>> result(A.size());
        for (size_t idx = 0; idx < A.size(); ++idx) {
            const auto& mat = A[idx];
            if (!mat.is_square()) continue;
            i64 n = mat.rows();
            if (n == 1) {
                result[idx] = { mat(0, 0) };
            } else if (n == 2 && mat.is_row_major()) {
                T raw[4], evals[2], evecs[4];
                batch_detail::dense_to_raw(mat, raw);
                SmallMatrix<T>::eig_sym_2x2(raw, evals, evecs);
                result[idx] = { evals[0], evals[1] };
            } else {
                result[idx] = batch_detail::general_symmetric_eigenvalues(mat);
            }
        }
        return result;
    }

    // ---- Batch trace ----
    static std::vector<T> batch_trace(
        const std::vector<DenseMatrix<T>>& A)
    {
        std::vector<T> traces(A.size(), T(0));
        for (size_t idx = 0; idx < A.size(); ++idx) {
            const auto& mat = A[idx];
            i64 n = (mat.rows() < mat.cols()) ? mat.rows() : mat.cols();
            T tr = T(0);
            for (i64 i = 0; i < n; ++i) tr += mat(i, i);
            traces[idx] = tr;
        }
        return traces;
    }

    // ---- Batch Frobenius norm ----
    static std::vector<T> batch_frobenius_norm(
        const std::vector<DenseMatrix<T>>& A)
    {
        std::vector<T> norms(A.size(), T(0));
        for (size_t idx = 0; idx < A.size(); ++idx) {
            norms[idx] = static_cast<T>(A[idx].frobenius_norm());
        }
        return norms;
    }
};

// ============================================================================
// 3. Block matrix operations (分块计划表)
// ============================================================================

template <typename T>
struct BlockMatrix {
    std::vector<std::vector<DenseMatrix<T>>> blocks;  // blocks[i][j]
    i64 block_rows = 0;  // number of block rows
    i64 block_cols = 0;  // number of block columns

    // ---- Construction from dense matrix ----
    static BlockMatrix from_dense(const DenseMatrix<T>& A, i64 block_size) {
        BlockMatrix bm;
        i64 m = A.rows(), n = A.cols();
        if (block_size <= 0) block_size = 1;
        bm.block_rows = (m + block_size - 1) / block_size;
        bm.block_cols = (n + block_size - 1) / block_size;
        bm.blocks.resize(static_cast<size_t>(bm.block_rows));
        for (i64 bi = 0; bi < bm.block_rows; ++bi) {
            bm.blocks[static_cast<size_t>(bi)].resize(static_cast<size_t>(bm.block_cols));
            i64 row_start = bi * block_size;
            i64 row_count = (row_start + block_size <= m) ? block_size : (m - row_start);
            for (i64 bj = 0; bj < bm.block_cols; ++bj) {
                i64 col_start = bj * block_size;
                i64 col_count = (col_start + block_size <= n) ? block_size : (n - col_start);
                bm.blocks[static_cast<size_t>(bi)][static_cast<size_t>(bj)] =
                    A.block(row_start, col_start, row_count, col_count);
            }
        }
        return bm;
    }

    // ---- Construction from pre-built blocks ----
    static BlockMatrix from_blocks(std::vector<std::vector<DenseMatrix<T>>> blks) {
        BlockMatrix bm;
        bm.block_rows = static_cast<i64>(blks.size());
        bm.block_cols = (bm.block_rows > 0) ? static_cast<i64>(blks[0].size()) : 0;
        bm.blocks = std::move(blks);
        return bm;
    }

    // ---- Convert back to dense ----
    DenseMatrix<T> to_dense() const {
        i64 tr = total_rows(), tc = total_cols();
        DenseMatrix<T> A(tr, tc);
        i64 row_off = 0;
        for (i64 bi = 0; bi < block_rows; ++bi) {
            i64 col_off = 0;
            i64 br = blocks[static_cast<size_t>(bi)][0].rows();
            for (i64 bj = 0; bj < block_cols; ++bj) {
                const auto& blk = blocks[static_cast<size_t>(bi)][static_cast<size_t>(bj)];
                for (i64 r = 0; r < blk.rows(); ++r)
                    for (i64 c = 0; c < blk.cols(); ++c)
                        A(row_off + r, col_off + c) = blk(r, c);
                col_off += blk.cols();
            }
            row_off += br;
        }
        return A;
    }

    // ---- Dimensions ----
    i64 total_rows() const {
        i64 tr = 0;
        for (i64 bi = 0; bi < block_rows; ++bi)
            tr += blocks[static_cast<size_t>(bi)][0].rows();
        return tr;
    }

    i64 total_cols() const {
        i64 tc = 0;
        for (i64 bj = 0; bj < block_cols; ++bj)
            tc += blocks[0][static_cast<size_t>(bj)].cols();
        return tc;
    }

    i64 num_block_rows() const { return block_rows; }
    i64 num_block_cols() const { return block_cols; }

    // ---- Block access ----
    DenseMatrix<T>& at(i64 bi, i64 bj) {
        return blocks[static_cast<size_t>(bi)][static_cast<size_t>(bj)];
    }
    const DenseMatrix<T>& at(i64 bi, i64 bj) const {
        return blocks[static_cast<size_t>(bi)][static_cast<size_t>(bj)];
    }

    // ---- Block matrix multiply: C = A * B (block-wise) ----
    static BlockMatrix multiply(const BlockMatrix& A, const BlockMatrix& B) {
        // A is (br_a x bc_a) blocks, B is (br_b x bc_b) blocks
        // Requires bc_a == br_b
        BlockMatrix C;
        C.block_rows = A.block_rows;
        C.block_cols = B.block_cols;
        C.blocks.resize(static_cast<size_t>(C.block_rows));

        for (i64 bi = 0; bi < C.block_rows; ++bi) {
            C.blocks[static_cast<size_t>(bi)].resize(static_cast<size_t>(C.block_cols));
            for (i64 bj = 0; bj < C.block_cols; ++bj) {
                // C[bi][bj] = sum_k A[bi][k] * B[k][bj]
                i64 cr = A.at(bi, 0).rows();
                i64 cc = B.at(0, bj).cols();
                DenseMatrix<T> acc = DenseMatrix<T>::zeros(cr, cc);
                for (i64 bk = 0; bk < A.block_cols; ++bk) {
                    const auto& ablk = A.at(bi, bk);
                    const auto& bblk = B.at(bk, bj);
                    auto prod = ablk.multiply(bblk);
                    if (prod.ok()) acc += prod.value();
                }
                C.blocks[static_cast<size_t>(bi)][static_cast<size_t>(bj)] = std::move(acc);
            }
        }
        return C;
    }

    // ---- Block LU factorization ----
    struct BlockLU {
        BlockMatrix L, U;
        std::vector<i64> block_pivots;
    };

    static Result<BlockLU> block_lu(const BlockMatrix& A) {
        if (A.block_rows != A.block_cols)
            return Status::invalid_argument("block_lu: requires square block structure", "BlockMatrix");
        i64 nb = A.block_rows;
        if (nb == 0)
            return Status::invalid_argument("block_lu: empty block matrix", "BlockMatrix");

        // Work on a mutable copy
        BlockMatrix W;
        W.block_rows = nb;
        W.block_cols = nb;
        W.blocks.resize(static_cast<size_t>(nb));
        for (i64 i = 0; i < nb; ++i) {
            W.blocks[static_cast<size_t>(i)].resize(static_cast<size_t>(nb));
            for (i64 j = 0; j < nb; ++j)
                W.at(i, j) = A.at(i, j).clone();
        }

        // Initialize L as block identity, U as block zeros
        BlockLU result;
        result.block_pivots.resize(static_cast<size_t>(nb));
        result.L.block_rows = nb;
        result.L.block_cols = nb;
        result.L.blocks.resize(static_cast<size_t>(nb));
        result.U.block_rows = nb;
        result.U.block_cols = nb;
        result.U.blocks.resize(static_cast<size_t>(nb));

        for (i64 i = 0; i < nb; ++i) {
            result.L.blocks[static_cast<size_t>(i)].resize(static_cast<size_t>(nb));
            result.U.blocks[static_cast<size_t>(i)].resize(static_cast<size_t>(nb));
            result.block_pivots[static_cast<size_t>(i)] = i;
            for (i64 j = 0; j < nb; ++j) {
                i64 ri = A.at(i, 0).rows();
                i64 cj = A.at(0, j).cols();
                result.L.at(i, j) = (i == j)
                    ? DenseMatrix<T>::identity(ri)
                    : DenseMatrix<T>::zeros(ri, cj);
                result.U.at(i, j) = DenseMatrix<T>::zeros(ri, cj);
            }
        }

        for (i64 k = 0; k < nb; ++k) {
            // Step 1: Factor diagonal block W[k][k] via LU
            auto lu_diag = LUDecomposition<T>::compute(W.at(k, k));
            if (!lu_diag.ok())
                return Status::failed_precondition(
                    "block_lu: singular diagonal block at k=" + std::to_string(k),
                    "BlockMatrix");
            auto& lu_kk = lu_diag.value();

            // L[k][k] = lu L factor, U[k][k] = lu U factor
            result.L.at(k, k) = lu_kk.get_L();
            result.U.at(k, k) = lu_kk.get_U();

            // Step 2: U[k][j] = L[k][k]^{-1} * W[k][j] for j > k
            auto L_kk_inv = batch_detail::general_inverse(result.L.at(k, k));
            if (!L_kk_inv.ok())
                return Status::failed_precondition(
                    "block_lu: cannot invert L diagonal block at k=" + std::to_string(k),
                    "BlockMatrix");
            for (i64 j = k + 1; j < nb; ++j) {
                auto prod = L_kk_inv.value().multiply(W.at(k, j));
                if (prod.ok()) result.U.at(k, j) = std::move(prod.value());
            }

            // Step 3: L[i][k] = W[i][k] * U[k][k]^{-1} for i > k
            auto U_kk_inv = batch_detail::general_inverse(result.U.at(k, k));
            if (!U_kk_inv.ok())
                return Status::failed_precondition(
                    "block_lu: cannot invert U diagonal block at k=" + std::to_string(k),
                    "BlockMatrix");
            for (i64 i = k + 1; i < nb; ++i) {
                auto prod = W.at(i, k).multiply(U_kk_inv.value());
                if (prod.ok()) result.L.at(i, k) = std::move(prod.value());
            }

            // Step 4: W[i][j] -= L[i][k] * U[k][j] for i,j > k
            for (i64 i = k + 1; i < nb; ++i) {
                for (i64 j = k + 1; j < nb; ++j) {
                    auto prod = result.L.at(i, k).multiply(result.U.at(k, j));
                    if (prod.ok()) W.at(i, j) -= prod.value();
                }
            }
        }

        return result;
    }

    // ---- Block Cholesky ----
    struct BlockCholesky {
        BlockMatrix L;
    };

    static Result<BlockCholesky> block_cholesky(const BlockMatrix& A) {
        if (A.block_rows != A.block_cols)
            return Status::invalid_argument("block_cholesky: requires square block structure", "BlockMatrix");
        i64 nb = A.block_rows;
        if (nb == 0)
            return Status::invalid_argument("block_cholesky: empty block matrix", "BlockMatrix");

        BlockCholesky result;
        result.L.block_rows = nb;
        result.L.block_cols = nb;
        result.L.blocks.resize(static_cast<size_t>(nb));
        for (i64 i = 0; i < nb; ++i) {
            result.L.blocks[static_cast<size_t>(i)].resize(static_cast<size_t>(nb));
            for (i64 j = 0; j < nb; ++j) {
                i64 ri = A.at(i, 0).rows();
                i64 cj = A.at(0, j).cols();
                result.L.at(i, j) = DenseMatrix<T>::zeros(ri, cj);
            }
        }

        for (i64 k = 0; k < nb; ++k) {
            // L[k][k] = cholesky(A[k][k] - sum(L[k][j]*L[k][j]^T, j<k))
            DenseMatrix<T> diag_block = A.at(k, k).clone();
            for (i64 j = 0; j < k; ++j) {
                auto lt = result.L.at(k, j).transpose();
                auto prod = result.L.at(k, j).multiply(lt);
                if (prod.ok()) diag_block -= prod.value();
            }
            auto chol = CholeskyDecomposition<T>::compute(diag_block);
            if (!chol.ok())
                return Status::failed_precondition(
                    "block_cholesky: not positive definite at block k=" + std::to_string(k),
                    "BlockMatrix");
            result.L.at(k, k) = chol.value().L;

            // L[i][k] = (A[i][k] - sum(L[i][j]*L[k][j]^T, j<k)) * L[k][k]^{-T} for i > k
            // L[k][k]^{-T} = (L[k][k]^T)^{-1}
            auto Lkk_t = result.L.at(k, k).transpose();
            auto Lkk_t_inv = batch_detail::general_inverse(Lkk_t);
            if (!Lkk_t_inv.ok())
                return Status::failed_precondition(
                    "block_cholesky: cannot invert L^T at block k=" + std::to_string(k),
                    "BlockMatrix");

            for (i64 i = k + 1; i < nb; ++i) {
                DenseMatrix<T> off_block = A.at(i, k).clone();
                for (i64 j = 0; j < k; ++j) {
                    auto lkj_t = result.L.at(k, j).transpose();
                    auto prod = result.L.at(i, j).multiply(lkj_t);
                    if (prod.ok()) off_block -= prod.value();
                }
                auto prod = off_block.multiply(Lkk_t_inv.value());
                if (prod.ok()) result.L.at(i, k) = std::move(prod.value());
            }
        }

        return result;
    }

    // ---- Solve using block LU: L*U*x = b ----
    static Result<DenseMatrix<T>> solve(const BlockLU& lu, const DenseMatrix<T>& b) {
        // Reconstruct L and U as dense, then solve
        DenseMatrix<T> L_dense = lu.L.to_dense();
        DenseMatrix<T> U_dense = lu.U.to_dense();
        // Forward solve: L*y = b
        auto y = forward_substitute(L_dense, b);
        if (!y.ok()) return y.error();
        // Backward solve: U*x = y
        auto x = backward_substitute(U_dense, y.value());
        if (!x.ok()) return x.error();
        return x;
    }

    // ---- Block transpose ----
    BlockMatrix transpose() const {
        BlockMatrix bt;
        bt.block_rows = block_cols;
        bt.block_cols = block_rows;
        bt.blocks.resize(static_cast<size_t>(bt.block_rows));
        for (i64 bi = 0; bi < bt.block_rows; ++bi) {
            bt.blocks[static_cast<size_t>(bi)].resize(static_cast<size_t>(bt.block_cols));
            for (i64 bj = 0; bj < bt.block_cols; ++bj) {
                bt.at(bi, bj) = at(bj, bi).transpose();
            }
        }
        return bt;
    }

    // ---- Describe ----
    std::string describe() const {
        std::ostringstream os;
        os << "BlockMatrix<";
        if constexpr (std::is_same_v<T, f32>) os << "f32";
        else if constexpr (std::is_same_v<T, f64>) os << "f64";
        os << "> " << block_rows << "x" << block_cols << " blocks";
        os << " (" << total_rows() << "x" << total_cols() << " total)";
        return os.str();
    }
};

// ============================================================================
// 4. Cache-friendly blocked GEMM (分块矩阵乘法)
// ============================================================================

template <typename T>
struct BlockedGEMM {

    // Blocked matrix multiply with configurable block size
    // Uses i-k-j loop order within blocks for cache efficiency
    static void multiply(const DenseMatrix<T>& A, const DenseMatrix<T>& B,
                         DenseMatrix<T>& C, i64 block_size = 64)
    {
        i64 m = A.rows(), n = B.cols(), k = A.cols();
        // Zero out C
        for (i64 i = 0; i < m; ++i)
            for (i64 j = 0; j < n; ++j)
                C(i, j) = T(0);

        if (block_size <= 0) block_size = 64;

        // Blocked i-k-j loop order
        for (i64 bi = 0; bi < m; bi += block_size) {
            i64 i_end = (bi + block_size < m) ? bi + block_size : m;
            for (i64 bk = 0; bk < k; bk += block_size) {
                i64 k_end = (bk + block_size < k) ? bk + block_size : k;
                for (i64 bj = 0; bj < n; bj += block_size) {
                    i64 j_end = (bj + block_size < n) ? bj + block_size : n;
                    // Micro-kernel: i-k-j within the block
                    for (i64 ii = bi; ii < i_end; ++ii) {
                        for (i64 kk = bk; kk < k_end; ++kk) {
                            T a_ik = A(ii, kk);
                            for (i64 jj = bj; jj < j_end; ++jj) {
                                C(ii, jj) += a_ik * B(kk, jj);
                            }
                        }
                    }
                }
            }
        }
    }

    // Auto-tune block size based on matrix dimensions
    static i64 optimal_block_size(i64 m, i64 n, i64 k) {
        // Heuristic: target ~32KB of data in L1 cache per block triple
        // 3 blocks of size bs*bs*sizeof(T) should fit in ~32KB
        constexpr i64 target_cache_bytes = 32 * 1024;
        i64 elem_size = static_cast<i64>(sizeof(T));
        // bs^2 * 3 * elem_size <= target_cache_bytes
        i64 bs = static_cast<i64>(std::sqrt(
            static_cast<double>(target_cache_bytes) / (3.0 * static_cast<double>(elem_size))));
        // Clamp to reasonable range
        if (bs < 16) bs = 16;
        if (bs > 256) bs = 256;
        // Don't exceed matrix dimensions
        i64 max_dim = m;
        if (n > max_dim) max_dim = n;
        if (k > max_dim) max_dim = k;
        if (bs > max_dim) bs = max_dim;
        if (bs < 1) bs = 1;
        return bs;
    }
};

} // namespace hola::algo
