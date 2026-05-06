// hola/algo/randomized_linalg.h - Randomized linear algebra algorithms
// \u4e13\u989815: \u968f\u673a\u7ebf\u6027\u4ee3\u6570
#pragma once

#include "hola/algo/dense_matrix.h"
#include "hola/algo/decomposition.h"
#include "hola/algo/types.h"
#include "hola/core/status.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <numeric>
#include <vector>

namespace hola::algo {

// ============================================================================
// Internal PRNG: xoshiro256** with splitmix64 seeding
// ============================================================================
namespace rla_detail {

struct Xoshiro256ss {
    u64 s[4];

    static u64 splitmix64(u64& state) {
        u64 z = (state += 0x9e3779b97f4a7c15ULL);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        return z ^ (z >> 31);
    }

    void seed(u64 seed_val) {
        u64 st = seed_val;
        s[0] = splitmix64(st);
        s[1] = splitmix64(st);
        s[2] = splitmix64(st);
        s[3] = splitmix64(st);
    }

    static u64 rotl(u64 x, int k) {
        return (x << k) | (x >> (64 - k));
    }

    u64 next() {
        u64 result = rotl(s[1] * 5, 7) * 9;
        u64 t = s[1] << 17;
        s[2] ^= s[0];
        s[3] ^= s[1];
        s[1] ^= s[2];
        s[0] ^= s[3];
        s[2] ^= t;
        s[3] = rotl(s[3], 45);
        return result;
    }

    template <typename T>
    T uniform() {
        return static_cast<T>(next() >> 11) * static_cast<T>(1.0 / 9007199254740992.0);
    }

    template <typename T>
    void box_muller(T& z0, T& z1) {
        T u1, u2;
        do { u1 = uniform<T>(); } while (u1 <= T(0));
        u2 = uniform<T>();
        T r = std::sqrt(T(-2) * std::log(u1));
        T theta = T(6.283185307179586476925286766559) * u2;
        z0 = r * std::cos(theta);
        z1 = r * std::sin(theta);
    }

    template <typename T>
    T rademacher() {
        return (next() & 1) ? T(1) : T(-1);
    }
};

template <typename T>
DenseMatrix<T> mat_mul(const DenseMatrix<T>& A, const DenseMatrix<T>& B) {
    auto r = A.multiply(B);
    if (r.ok()) return std::move(r.value());
    return DenseMatrix<T>::zeros(A.rows(), B.cols());
}

template <typename T>
DenseMatrix<T> solve_upper_tri(const DenseMatrix<T>& R, const DenseMatrix<T>& b) {
    i64 k = R.rows();
    i64 nrhs = b.cols();
    auto x = b.clone();
    for (i64 j = 0; j < nrhs; ++j) {
        for (i64 i = k - 1; i >= 0; --i) {
            T s = x(i, j);
            for (i64 kk = i + 1; kk < k; ++kk)
                s -= R(i, kk) * x(kk, j);
            T diag = R(i, i);
            if (std::abs(diag) < std::numeric_limits<T>::min())
                x(i, j) = T(0);
            else
                x(i, j) = s / diag;
        }
    }
    return x;
}

// Symmetric tridiagonal eigendecomposition via implicit QR with Wilkinson shift.
// diag: diagonal entries (length n), offd: off-diagonal entries (length n-1).
// On return diag holds eigenvalues, evecs columns are eigenvectors.
template <typename T>
void tridiag_eigen(std::vector<T>& diag, std::vector<T>& offd,
                   DenseMatrix<T>& evecs) {
    i64 n = static_cast<i64>(diag.size());
    evecs = DenseMatrix<T>::identity(n);
    if (n <= 1) return;

    T eps = std::numeric_limits<T>::epsilon();
    i32 max_iter = 60 * static_cast<i32>(n);
    i32 iter = 0;

    for (i64 hi = n - 1; hi > 0 && iter < max_iter;) {
        // Deflation check
        T thr = eps * (std::abs(diag[static_cast<size_t>(hi - 1)]) +
                       std::abs(diag[static_cast<size_t>(hi)]));
        if (thr == T(0)) thr = eps;
        if (std::abs(offd[static_cast<size_t>(hi - 1)]) <= thr) {
            --hi;
            continue;
        }

        // Find lower bound of unreduced block
        i64 lo = hi - 1;
        while (lo > 0) {
            T thr2 = eps * (std::abs(diag[static_cast<size_t>(lo - 1)]) +
                            std::abs(diag[static_cast<size_t>(lo)]));
            if (thr2 == T(0)) thr2 = eps;
            if (std::abs(offd[static_cast<size_t>(lo - 1)]) <= thr2) break;
            --lo;
        }

        ++iter;

        // Wilkinson shift from trailing 2x2
        T d_diff = (diag[static_cast<size_t>(hi - 1)] - diag[static_cast<size_t>(hi)]) / T(2);
        T e_sq = offd[static_cast<size_t>(hi - 1)] * offd[static_cast<size_t>(hi - 1)];
        T sgn = (d_diff >= T(0)) ? T(1) : T(-1);
        T shift = diag[static_cast<size_t>(hi)] -
                  e_sq / (d_diff + sgn * std::sqrt(d_diff * d_diff + e_sq));

        // Implicit QR step with Givens rotations
        T x = diag[static_cast<size_t>(lo)] - shift;
        T z = offd[static_cast<size_t>(lo)];

        for (i64 k = lo; k < hi; ++k) {
            // Compute Givens rotation to zero z
            T c, s, r;
            r = std::sqrt(x * x + z * z);
            if (r < std::numeric_limits<T>::min()) {
                c = T(1); s = T(0);
            } else {
                c = x / r; s = z / r;
            }

            if (k > lo) offd[static_cast<size_t>(k - 1)] = r;

            T dk = diag[static_cast<size_t>(k)];
            T dk1 = diag[static_cast<size_t>(k + 1)];
            T ek = offd[static_cast<size_t>(k)];

            T new_dk = c * c * dk + T(2) * c * s * ek + s * s * dk1;
            T new_dk1 = s * s * dk - T(2) * c * s * ek + c * c * dk1;
            T new_ek = c * s * (dk1 - dk) + (c * c - s * s) * ek;

            diag[static_cast<size_t>(k)] = new_dk;
            diag[static_cast<size_t>(k + 1)] = new_dk1;
            offd[static_cast<size_t>(k)] = new_ek;

            // Prepare next bulge chase
            if (k + 1 < hi) {
                x = offd[static_cast<size_t>(k)];
                z = s * offd[static_cast<size_t>(k + 1)];
                offd[static_cast<size_t>(k + 1)] *= c;
            }

            // Accumulate eigenvectors
            for (i64 j = 0; j < n; ++j) {
                T v0 = evecs(k, j);
                T v1 = evecs(k + 1, j);
                evecs(k, j) = c * v0 + s * v1;
                evecs(k + 1, j) = -s * v0 + c * v1;
            }
        }
        offd[static_cast<size_t>(hi - 1)] = offd[static_cast<size_t>(hi - 1)];
    }
}

} // namespace rla_detail

// ============================================================================
// 1. Random Matrix Generation
// ============================================================================

template <typename T>
struct RandomMatrix {
    /// Gaussian random matrix (entries ~ N(0,1))
    static DenseMatrix<T> gaussian(i64 rows, i64 cols, u64 seed = 42) {
        rla_detail::Xoshiro256ss rng;
        rng.seed(seed);
        auto M = DenseMatrix<T>::zeros(rows, cols);
        i64 total = rows * cols;
        i64 pairs = total / 2;
        for (i64 p = 0; p < pairs; ++p) {
            T z0, z1;
            rng.box_muller(z0, z1);
            i64 idx0 = p * 2;
            i64 idx1 = idx0 + 1;
            M(idx0 / cols, idx0 % cols) = z0;
            M(idx1 / cols, idx1 % cols) = z1;
        }
        if (total % 2 != 0) {
            T z0, z1;
            rng.box_muller(z0, z1);
            i64 idx = total - 1;
            M(idx / cols, idx % cols) = z0;
        }
        return M;
    }

    /// Rademacher random matrix (entries +1 or -1 with equal probability)
    static DenseMatrix<T> rademacher(i64 rows, i64 cols, u64 seed = 42) {
        rla_detail::Xoshiro256ss rng;
        rng.seed(seed);
        auto M = DenseMatrix<T>::zeros(rows, cols);
        for (i64 i = 0; i < rows; ++i)
            for (i64 j = 0; j < cols; ++j)
                M(i, j) = rng.template rademacher<T>();
        return M;
    }

    /// SRHT (Subsampled Randomized Hadamard Transform) operator
    static DenseMatrix<T> srht(i64 rows, i64 cols, u64 seed = 42) {
        rla_detail::Xoshiro256ss rng;
        rng.seed(seed);

        // Next power of 2 >= cols
        i64 n = 1;
        while (n < cols) n *= 2;

        // Build Hadamard matrix of size n
        auto H = DenseMatrix<T>::zeros(n, n);
        H(0, 0) = T(1);
        for (i64 k = 1; k < n; k *= 2) {
            for (i64 i = 0; i < k; ++i) {
                for (i64 j = 0; j < k; ++j) {
                    T val = H(i, j);
                    H(i, j + k) = val;
                    H(i + k, j) = val;
                    H(i + k, j + k) = -val;
                }
            }
        }
        T scale = T(1) / std::sqrt(static_cast<T>(n));
        H *= scale;

        // Random sign flips (diagonal D)
        for (i64 j = 0; j < n; ++j) {
            T sign = rng.template rademacher<T>();
            for (i64 i = 0; i < n; ++i)
                H(i, j) *= sign;
        }

        // Subsample rows via Fisher-Yates
        std::vector<i64> indices(static_cast<size_t>(n));
        std::iota(indices.begin(), indices.end(), i64(0));
        for (i64 i = 0; i < rows && i < n; ++i) {
            i64 j_idx = i + static_cast<i64>(rng.next() % static_cast<u64>(n - i));
            std::swap(indices[static_cast<size_t>(i)], indices[static_cast<size_t>(j_idx)]);
        }

        i64 out_rows = (rows < n) ? rows : n;
        i64 out_cols = (cols < n) ? cols : n;
        auto result = DenseMatrix<T>::zeros(out_rows, out_cols);
        T row_scale = std::sqrt(static_cast<T>(n) / static_cast<T>(out_rows));
        for (i64 i = 0; i < out_rows; ++i) {
            i64 src = indices[static_cast<size_t>(i)];
            for (i64 j = 0; j < out_cols; ++j)
                result(i, j) = H(src, j) * row_scale;
        }
        return result;
    }

    /// Sparse random projection (CountSketch-like)
    static DenseMatrix<T> sparse_projection(i64 rows, i64 cols, i64 nnz_per_col = 1, u64 seed = 42) {
        rla_detail::Xoshiro256ss rng;
        rng.seed(seed);
        auto M = DenseMatrix<T>::zeros(rows, cols);
        T sc = T(1) / std::sqrt(static_cast<T>(nnz_per_col));
        for (i64 j = 0; j < cols; ++j) {
            for (i64 k = 0; k < nnz_per_col; ++k) {
                i64 row = static_cast<i64>(rng.next() % static_cast<u64>(rows));
                T sign = rng.template rademacher<T>();
                M(row, j) += sign * sc;
            }
        }
        return M;
    }
};
