// hola/algo/low_rank.h - Low-rank matrix decomposition and compression
// 专题16: 低秩分解与压缩
#pragma once

#include "hola/algo/dense_matrix.h"
#include "hola/algo/decomposition.h"
#include "hola/algo/types.h"
#include "hola/core/status.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace hola::algo {

// ============================================================================
// Internal helpers for low-rank operations
// ============================================================================
namespace low_rank_detail {

/// Simple matrix multiply: C = A * B (no error checking, caller guarantees dims)
template <typename T>
DenseMatrix<T> mat_mul(const DenseMatrix<T>& A, const DenseMatrix<T>& B) {
    i64 m = A.rows(), k = A.cols(), n = B.cols();
    auto C = DenseMatrix<T>::zeros(m, n);
    for (i64 i = 0; i < m; ++i)
        for (i64 p = 0; p < k; ++p) {
            T a_ip = A(i, p);
            for (i64 j = 0; j < n; ++j)
                C(i, j) += a_ip * B(p, j);
        }
    return C;
}

/// Frobenius norm
template <typename T>
T frobenius(const DenseMatrix<T>& A) {
    return static_cast<T>(A.frobenius_norm());
}

/// Column norms squared
template <typename T>
std::vector<T> col_norms_sq(const DenseMatrix<T>& A) {
    i64 m = A.rows(), n = A.cols();
    std::vector<T> norms(static_cast<size_t>(n), T(0));
    for (i64 j = 0; j < n; ++j)
        for (i64 i = 0; i < m; ++i) {
            T v = A(i, j);
            norms[static_cast<size_t>(j)] += v * v;
        }
    return norms;
}

/// Solve upper triangular R * X = B, R is k x k, B is k x n
template <typename T>
DenseMatrix<T> solve_upper_tri(const DenseMatrix<T>& R, const DenseMatrix<T>& B) {
    i64 k = R.rows(), n = B.cols();
    auto X = B.clone();
    for (i64 j = 0; j < n; ++j) {
        for (i64 i = k - 1; i >= 0; --i) {
            T s = X(i, j);
            for (i64 p = i + 1; p < k; ++p)
                s -= R(i, p) * X(p, j);
            T diag = R(i, i);
            if (std::abs(diag) < std::numeric_limits<T>::min())
                X(i, j) = T(0);
            else
                X(i, j) = s / diag;
        }
    }
    return X;
}

/// Non-negative random matrix
template <typename T>
DenseMatrix<T> nonneg_random_matrix(i64 rows, i64 cols, u64 seed) {
    std::mt19937_64 rng(seed);
    std::uniform_real_distribution<double> dist(0.001, 1.0);
    auto M = DenseMatrix<T>::zeros(rows, cols);
    for (i64 i = 0; i < rows; ++i)
        for (i64 j = 0; j < cols; ++j)
            M(i, j) = static_cast<T>(dist(rng));
    return M;
}

} // namespace low_rank_detail

// ============================================================================
// 1. Truncated SVD (low-rank approximation)
// ============================================================================

template <typename T>
struct TruncatedSVD {
    DenseMatrix<T> U;       // m x k
    std::vector<T> sigma;   // k singular values
    DenseMatrix<T> Vt;      // k x n
    i64 rank;
    T compression_ratio;    // original_size / compressed_size
    T relative_error;       // ||A - U*S*Vt||_F / ||A||_F

    /// Fixed rank truncation
    static Result<TruncatedSVD> compute(const DenseMatrix<T>& A, i64 k) {
        i64 m = A.rows(), n = A.cols();
        if (k <= 0) return Status::invalid_argument("TruncatedSVD: k must be positive", "low_rank");
        i64 min_mn = (m < n) ? m : n;
        if (k > min_mn) k = min_mn;

        auto svd_res = SVDDecomposition<T>::compute(A, true);
        if (!svd_res.ok()) return svd_res.error();
        auto& svd = svd_res.value();

        TruncatedSVD result;
        result.rank = k;

        // Truncate U to m x k
        result.U = DenseMatrix<T>::zeros(m, k);
        for (i64 i = 0; i < m; ++i)
            for (i64 j = 0; j < k; ++j)
                result.U(i, j) = svd.U(i, j);

        // Truncate sigma to k
        result.sigma.resize(static_cast<size_t>(k));
        for (i64 i = 0; i < k; ++i)
            result.sigma[static_cast<size_t>(i)] = svd.sigma[static_cast<size_t>(i)];

        // Truncate Vt to k x n
        result.Vt = DenseMatrix<T>::zeros(k, n);
        for (i64 i = 0; i < k; ++i)
            for (i64 j = 0; j < n; ++j)
                result.Vt(i, j) = svd.Vt(i, j);

        // Relative error: sqrt(sum discarded sigma^2) / sqrt(sum all sigma^2)
        T total_sq = T(0), kept_sq = T(0);
        for (size_t i = 0; i < svd.sigma.size(); ++i) {
            T s = svd.sigma[i];
            total_sq += s * s;
            if (static_cast<i64>(i) < k) kept_sq += s * s;
        }
        T discarded_sq = total_sq - kept_sq;
        if (discarded_sq < T(0)) discarded_sq = T(0);
        result.relative_error = (total_sq > T(0)) ? std::sqrt(discarded_sq) / std::sqrt(total_sq) : T(0);

        T orig = static_cast<T>(m * n);
        T comp = static_cast<T>(m * k + k + k * n);
        result.compression_ratio = (comp > T(0)) ? orig / comp : T(1);

        return result;
    }

    /// Adaptive: find rank to achieve target relative error
    static Result<TruncatedSVD> compute_adaptive(const DenseMatrix<T>& A, T target_error) {
        i64 m = A.rows(), n = A.cols();
        if (target_error < T(0))
            return Status::invalid_argument("TruncatedSVD: target_error must be non-negative", "low_rank");

        auto svd_res = SVDDecomposition<T>::compute(A, true);
        if (!svd_res.ok()) return svd_res.error();
        auto& svd = svd_res.value();

        i64 nsv = static_cast<i64>(svd.sigma.size());
        T total_sq = T(0);
        for (auto s : svd.sigma) total_sq += s * s;

        T discarded_sq = total_sq;
        i64 k = 0;
        for (i64 i = 0; i < nsv; ++i) {
            T s = svd.sigma[static_cast<size_t>(i)];
            discarded_sq -= s * s;
            if (discarded_sq < T(0)) discarded_sq = T(0);
            k = i + 1;
            T rel_err = (total_sq > T(0)) ? std::sqrt(discarded_sq) / std::sqrt(total_sq) : T(0);
            if (rel_err <= target_error) break;
        }
        if (k == 0) k = 1;

        TruncatedSVD result;
        result.rank = k;

        result.U = DenseMatrix<T>::zeros(m, k);
        for (i64 i = 0; i < m; ++i)
            for (i64 j = 0; j < k; ++j)
                result.U(i, j) = svd.U(i, j);

        result.sigma.resize(static_cast<size_t>(k));
        for (i64 i = 0; i < k; ++i)
            result.sigma[static_cast<size_t>(i)] = svd.sigma[static_cast<size_t>(i)];

        result.Vt = DenseMatrix<T>::zeros(k, n);
        for (i64 i = 0; i < k; ++i)
            for (i64 j = 0; j < n; ++j)
                result.Vt(i, j) = svd.Vt(i, j);

        T kept_sq = T(0);
        for (i64 i = 0; i < k; ++i) {
            T s = result.sigma[static_cast<size_t>(i)];
            kept_sq += s * s;
        }
        T disc = total_sq - kept_sq;
        if (disc < T(0)) disc = T(0);
        result.relative_error = (total_sq > T(0)) ? std::sqrt(disc) / std::sqrt(total_sq) : T(0);

        T orig = static_cast<T>(m * n);
        T comp = static_cast<T>(m * k + k + k * n);
        result.compression_ratio = (comp > T(0)) ? orig / comp : T(1);

        return result;
    }

    /// Reconstruct A ~ U * diag(sigma) * Vt
    DenseMatrix<T> reconstruct() const {
        i64 m = U.rows(), n = Vt.cols(), k = rank;
        auto R = DenseMatrix<T>::zeros(m, n);
        for (i64 i = 0; i < m; ++i)
            for (i64 j = 0; j < n; ++j) {
                T sum = T(0);
                for (i64 p = 0; p < k; ++p)
                    sum += U(i, p) * sigma[static_cast<size_t>(p)] * Vt(p, j);
                R(i, j) = sum;
            }
        return R;
    }

    i64 original_bytes() const {
        i64 m = U.rows(), n = Vt.cols();
        return m * n * static_cast<i64>(sizeof(T));
    }

    i64 compressed_bytes() const {
        i64 m = U.rows(), n = Vt.cols(), k = rank;
        return (m * k + k + k * n) * static_cast<i64>(sizeof(T));
    }

    std::string describe() const {
        std::ostringstream os;
        os << "TruncatedSVD rank=" << rank
           << " compression=" << compression_ratio << "x"
           << " rel_error=" << relative_error
           << " original=" << original_bytes() << "B"
           << " compressed=" << compressed_bytes() << "B";
        return os.str();
    }
};

// ============================================================================
// 2. Pivoted QR (rank-revealing)
// ============================================================================

template <typename T>
struct PivotedQR {
    DenseMatrix<T> Q;           // m x k
    DenseMatrix<T> R;           // k x n (with column permutation applied)
    std::vector<i64> col_perm;  // column permutation
    i64 rank;

    /// Rank-revealing QR with column pivoting. tol < 0 means use default eps-based.
    static Result<PivotedQR> compute(const DenseMatrix<T>& A, T tol = T(-1)) {
        i64 m = A.rows(), n = A.cols();
        if (m == 0 || n == 0)
            return Status::invalid_argument("PivotedQR: empty matrix", "low_rank");

        i64 min_mn = (m < n) ? m : n;
        T threshold = tol;
        if (threshold < T(0)) {
            threshold = static_cast<T>((m > n ? m : n)) * std::numeric_limits<T>::epsilon()
                        * static_cast<T>(A.frobenius_norm());
        }

        // Work on a copy
        auto W = A.clone();

        // Column permutation: perm[j] = original column index
        std::vector<i64> perm(static_cast<size_t>(n));
        for (i64 j = 0; j < n; ++j) perm[static_cast<size_t>(j)] = j;

        // Column norms squared for pivoting
        auto cnorms = low_rank_detail::col_norms_sq(W);

        // Householder vectors stored below diagonal of W
        std::vector<T> tau_vec;
        tau_vec.reserve(static_cast<size_t>(min_mn));

        i64 k = 0;
        for (i64 col = 0; col < min_mn; ++col) {
            // Find pivot: column with largest remaining norm
            i64 best = col;
            T best_norm = cnorms[static_cast<size_t>(col)];
            for (i64 j = col + 1; j < n; ++j) {
                if (cnorms[static_cast<size_t>(j)] > best_norm) {
                    best_norm = cnorms[static_cast<size_t>(j)];
                    best = j;
                }
            }

            // Check if remaining columns are negligible
            if (std::sqrt(best_norm) <= threshold) break;

            // Swap columns col and best
            if (best != col) {
                std::swap(perm[static_cast<size_t>(col)], perm[static_cast<size_t>(best)]);
                std::swap(cnorms[static_cast<size_t>(col)], cnorms[static_cast<size_t>(best)]);
                for (i64 i = 0; i < m; ++i)
                    std::swap(W(i, col), W(i, best));
            }

            // Householder reflection to zero out W[col+1:m, col]
            T norm_sq = T(0);
            for (i64 i = col; i < m; ++i) { T v = W(i, col); norm_sq += v * v; }
            T norm_x = std::sqrt(norm_sq);

            if (norm_x < std::numeric_limits<T>::min()) {
                tau_vec.push_back(T(0));
                ++k;
                continue;
            }

            T x0 = W(col, col);
            T sign_x0 = (x0 >= T(0)) ? T(1) : T(-1);
            T v0 = x0 + sign_x0 * norm_x;

            if (std::abs(v0) < std::numeric_limits<T>::min()) {
                tau_vec.push_back(T(0));
                ++k;
                continue;
            }

            T inv_v0 = T(1) / v0;
            for (i64 i = col + 1; i < m; ++i) W(i, col) *= inv_v0;

            T vsq = T(1);
            for (i64 i = col + 1; i < m; ++i) { T vi = W(i, col); vsq += vi * vi; }
            T tau_val = T(2) / vsq;
            tau_vec.push_back(tau_val);

            W(col, col) = -sign_x0 * norm_x;

            // Apply reflection to remaining columns
            for (i64 j = col + 1; j < n; ++j) {
                T dot = W(col, j);
                for (i64 i = col + 1; i < m; ++i) dot += W(i, col) * W(i, j);
                W(col, j) -= tau_val * dot;
                for (i64 i = col + 1; i < m; ++i) W(i, j) -= tau_val * dot * W(i, col);
            }

            // Update column norms for remaining columns
            for (i64 j = col + 1; j < n; ++j) {
                T v = W(col, j);
                cnorms[static_cast<size_t>(j)] -= v * v;
                if (cnorms[static_cast<size_t>(j)] < T(0))
                    cnorms[static_cast<size_t>(j)] = T(0);
            }

            ++k;
        }

        // Extract R (k x n)
        PivotedQR result;
        result.rank = k;
        result.col_perm = std::move(perm);

        result.R = DenseMatrix<T>::zeros(k, n);
        for (i64 i = 0; i < k; ++i)
            for (i64 j = i; j < n; ++j)
                result.R(i, j) = W(i, j);

        // Build Q (m x k) by accumulating Householder reflections
        result.Q = DenseMatrix<T>::zeros(m, k);
        for (i64 i = 0; i < k; ++i) result.Q(i, i) = T(1);

        for (i64 col = k - 1; col >= 0; --col) {
            T tv = tau_vec[static_cast<size_t>(col)];
            if (std::abs(tv) < std::numeric_limits<T>::min()) continue;
            // v = [1; W[col+1:m, col]]
            for (i64 j = col; j < k; ++j) {
                T dot = result.Q(col, j);
                for (i64 i = col + 1; i < m; ++i) dot += W(i, col) * result.Q(i, j);
                result.Q(col, j) -= tv * dot;
                for (i64 i = col + 1; i < m; ++i) result.Q(i, j) -= tv * dot * W(i, col);
            }
        }

        return result;
    }

    /// Fixed rank
    static Result<PivotedQR> compute_rank(const DenseMatrix<T>& A, i64 k) {
        i64 m = A.rows(), n = A.cols();
        if (k <= 0) return Status::invalid_argument("PivotedQR: k must be positive", "low_rank");
        i64 min_mn = (m < n) ? m : n;
        if (k > min_mn) k = min_mn;

        // Use a very small tolerance so we get at least k columns, then truncate
        auto res = compute(A, T(0));
        if (!res.ok()) return res.error();
        auto& pqr = res.value();

        if (pqr.rank <= k) return pqr;

        // Truncate to rank k
        PivotedQR result;
        result.rank = k;
        result.col_perm = pqr.col_perm;

        result.Q = DenseMatrix<T>::zeros(m, k);
        for (i64 i = 0; i < m; ++i)
            for (i64 j = 0; j < k; ++j)
                result.Q(i, j) = pqr.Q(i, j);

        result.R = DenseMatrix<T>::zeros(k, n);
        for (i64 i = 0; i < k; ++i)
            for (i64 j = 0; j < n; ++j)
                result.R(i, j) = pqr.R(i, j);

        return result;
    }

    DenseMatrix<T> reconstruct() const {
        i64 m = Q.rows(), n = R.cols();
        // Q*R gives the column-permuted A. We need to un-permute.
        auto QR_prod = low_rank_detail::mat_mul(Q, R);

        // Inverse permutation
        auto result = DenseMatrix<T>::zeros(m, n);
        for (i64 j = 0; j < n; ++j) {
            i64 orig_col = col_perm[static_cast<size_t>(j)];
            for (i64 i = 0; i < m; ++i)
                result(i, orig_col) = QR_prod(i, j);
        }
        return result;
    }

    std::string describe() const {
        std::ostringstream os;
        os << "PivotedQR rank=" << rank
           << " Q=" << Q.rows() << "x" << Q.cols()
           << " R=" << R.rows() << "x" << R.cols();
        return os.str();
    }
};

// ============================================================================
// 3. Interpolative Decomposition (ID)
// ============================================================================

template <typename T>
struct InterpolativeDecomposition {
    DenseMatrix<T> C;           // m x k (selected columns of A)
    DenseMatrix<T> Z;           // k x n (interpolation matrix)
    std::vector<i64> col_idx;   // indices of selected columns
    i64 rank;

    /// Column ID: A ~ C * Z where C is a subset of columns of A
    static Result<InterpolativeDecomposition> compute(const DenseMatrix<T>& A, i64 k) {
        i64 m = A.rows(), n = A.cols();
        if (k <= 0) return Status::invalid_argument("ID: k must be positive", "low_rank");
        i64 min_mn = (m < n) ? m : n;
        if (k > min_mn) k = min_mn;

        // Use pivoted QR to find the best k columns
        auto pqr_res = PivotedQR<T>::compute_rank(A, k);
        if (!pqr_res.ok()) return pqr_res.error();
        auto& pqr = pqr_res.value();

        InterpolativeDecomposition result;
        result.rank = k;

        // The first k pivot columns become C
        result.col_idx.resize(static_cast<size_t>(k));
        for (i64 i = 0; i < k; ++i)
            result.col_idx[static_cast<size_t>(i)] = pqr.col_perm[static_cast<size_t>(i)];

        // C = A[:, col_idx]
        result.C = DenseMatrix<T>::zeros(m, k);
        for (i64 j = 0; j < k; ++j) {
            i64 orig = result.col_idx[static_cast<size_t>(j)];
            for (i64 i = 0; i < m; ++i)
                result.C(i, j) = A(i, orig);
        }

        // Z = R_11^{-1} * R where R_11 is the k x k upper-left of R
        // R is k x n in permuted column order
        auto R11 = DenseMatrix<T>::zeros(k, k);
        for (i64 i = 0; i < k; ++i)
            for (i64 j = i; j < k; ++j)
                R11(i, j) = pqr.R(i, j);

        // Z = R_11^{-1} * R (k x n), then un-permute columns
        auto Z_perm = low_rank_detail::solve_upper_tri(R11, pqr.R);

        // Un-permute columns of Z to match original column ordering
        result.Z = DenseMatrix<T>::zeros(k, n);
        for (i64 j = 0; j < n; ++j) {
            i64 orig_col = pqr.col_perm[static_cast<size_t>(j)];
            for (i64 i = 0; i < k; ++i)
                result.Z(i, orig_col) = Z_perm(i, j);
        }

        return result;
    }

    /// Adaptive rank
    static Result<InterpolativeDecomposition> compute_adaptive(const DenseMatrix<T>& A, T tol) {
        if (tol < T(0))
            return Status::invalid_argument("ID: tolerance must be non-negative", "low_rank");

        // Use pivoted QR with tolerance to determine rank
        auto pqr_res = PivotedQR<T>::compute(A, tol);
        if (!pqr_res.ok()) return pqr_res.error();
        i64 k = pqr_res.value().rank;
        if (k == 0) k = 1;

        return compute(A, k);
    }

    DenseMatrix<T> reconstruct() const {
        return low_rank_detail::mat_mul(C, Z);
    }

    std::string describe() const {
        std::ostringstream os;
        os << "InterpolativeDecomposition rank=" << rank
           << " C=" << C.rows() << "x" << C.cols()
           << " Z=" << Z.rows() << "x" << Z.cols();
        return os.str();
    }
};

// ============================================================================
// 4. CUR Decomposition
// ============================================================================

template <typename T>
struct CURDecomposition {
    DenseMatrix<T> C;    // m x c (selected columns)
    DenseMatrix<T> U;    // c x r (linking matrix)
    DenseMatrix<T> R;    // r x n (selected rows)
    std::vector<i64> col_idx;
    std::vector<i64> row_idx;

    /// CUR decomposition using leverage scores from SVD
    static Result<CURDecomposition> compute(const DenseMatrix<T>& A, i64 c, i64 r) {
        i64 m = A.rows(), n = A.cols();
        if (c <= 0 || r <= 0)
            return Status::invalid_argument("CUR: c and r must be positive", "low_rank");
        if (c > n) c = n;
        if (r > m) r = m;

        // Compute SVD for leverage scores
        i64 k = (c < r) ? c : r;
        i64 min_mn = (m < n) ? m : n;
        if (k > min_mn) k = min_mn;

        auto svd_res = SVDDecomposition<T>::compute(A, true);
        if (!svd_res.ok()) return svd_res.error();
        auto& svd = svd_res.value();

        i64 nsv = static_cast<i64>(svd.sigma.size());
        if (k > nsv) k = nsv;

        // Column leverage scores: sum of squared right singular vectors (first k)
        std::vector<T> col_scores(static_cast<size_t>(n), T(0));
        for (i64 j = 0; j < n; ++j)
            for (i64 i = 0; i < k; ++i)
                col_scores[static_cast<size_t>(j)] += svd.Vt(i, j) * svd.Vt(i, j);

        // Row leverage scores: sum of squared left singular vectors (first k)
        std::vector<T> row_scores(static_cast<size_t>(m), T(0));
        for (i64 i = 0; i < m; ++i)
            for (i64 j = 0; j < k; ++j)
                row_scores[static_cast<size_t>(i)] += svd.U(i, j) * svd.U(i, j);

        // Select top-c columns by leverage score
        std::vector<i64> col_order(static_cast<size_t>(n));
        std::iota(col_order.begin(), col_order.end(), i64(0));
        std::sort(col_order.begin(), col_order.end(), [&](i64 a, i64 b) {
            return col_scores[static_cast<size_t>(a)] > col_scores[static_cast<size_t>(b)];
        });

        // Select top-r rows by leverage score
        std::vector<i64> row_order(static_cast<size_t>(m));
        std::iota(row_order.begin(), row_order.end(), i64(0));
        std::sort(row_order.begin(), row_order.end(), [&](i64 a, i64 b) {
            return row_scores[static_cast<size_t>(a)] > row_scores[static_cast<size_t>(b)];
        });

        CURDecomposition result;
        result.col_idx.resize(static_cast<size_t>(c));
        for (i64 i = 0; i < c; ++i)
            result.col_idx[static_cast<size_t>(i)] = col_order[static_cast<size_t>(i)];
        std::sort(result.col_idx.begin(), result.col_idx.end());

        result.row_idx.resize(static_cast<size_t>(r));
        for (i64 i = 0; i < r; ++i)
            result.row_idx[static_cast<size_t>(i)] = row_order[static_cast<size_t>(i)];
        std::sort(result.row_idx.begin(), result.row_idx.end());

        // C = A[:, col_idx]  (m x c)
        result.C = DenseMatrix<T>::zeros(m, c);
        for (i64 j = 0; j < c; ++j) {
            i64 cj = result.col_idx[static_cast<size_t>(j)];
            for (i64 i = 0; i < m; ++i)
                result.C(i, j) = A(i, cj);
        }

        // R = A[row_idx, :]  (r x n)
        result.R = DenseMatrix<T>::zeros(r, n);
        for (i64 i = 0; i < r; ++i) {
            i64 ri = result.row_idx[static_cast<size_t>(i)];
            for (i64 j = 0; j < n; ++j)
                result.R(i, j) = A(ri, j);
        }

        // W = A[row_idx, col_idx]  (r x c) -- the intersection submatrix
        auto W = DenseMatrix<T>::zeros(r, c);
        for (i64 i = 0; i < r; ++i) {
            i64 ri = result.row_idx[static_cast<size_t>(i)];
            for (i64 j = 0; j < c; ++j) {
                i64 cj = result.col_idx[static_cast<size_t>(j)];
                W(i, j) = A(ri, cj);
            }
        }

        // U = pseudoinverse of W via SVD
        auto w_svd = SVDDecomposition<T>::compute(W, true);
        if (!w_svd.ok()) return w_svd.error();
        auto pinv_res = w_svd.value().pseudoinverse();
        if (!pinv_res.ok()) return pinv_res.error();
        result.U = std::move(pinv_res.value());  // c x r

        return result;
    }

    /// Deterministic CUR via pivoted QR for both rows and columns
    static Result<CURDecomposition> compute_deterministic(const DenseMatrix<T>& A, i64 k) {
        i64 m = A.rows(), n = A.cols();
        if (k <= 0) return Status::invalid_argument("CUR: k must be positive", "low_rank");
        i64 min_mn = (m < n) ? m : n;
        if (k > min_mn) k = min_mn;

        // Pivoted QR on A to select columns
        auto col_pqr = PivotedQR<T>::compute_rank(A, k);
        if (!col_pqr.ok()) return col_pqr.error();

        // Pivoted QR on A^T to select rows
        auto At = A.transpose();
        auto row_pqr = PivotedQR<T>::compute_rank(At, k);
        if (!row_pqr.ok()) return row_pqr.error();

        CURDecomposition result;
        result.col_idx.resize(static_cast<size_t>(k));
        for (i64 i = 0; i < k; ++i)
            result.col_idx[static_cast<size_t>(i)] = col_pqr.value().col_perm[static_cast<size_t>(i)];
        std::sort(result.col_idx.begin(), result.col_idx.end());

        result.row_idx.resize(static_cast<size_t>(k));
        for (i64 i = 0; i < k; ++i)
            result.row_idx[static_cast<size_t>(i)] = row_pqr.value().col_perm[static_cast<size_t>(i)];
        std::sort(result.row_idx.begin(), result.row_idx.end());

        // C = A[:, col_idx]
        result.C = DenseMatrix<T>::zeros(m, k);
        for (i64 j = 0; j < k; ++j) {
            i64 cj = result.col_idx[static_cast<size_t>(j)];
            for (i64 i = 0; i < m; ++i)
                result.C(i, j) = A(i, cj);
        }

        // R = A[row_idx, :]
        result.R = DenseMatrix<T>::zeros(k, n);
        for (i64 i = 0; i < k; ++i) {
            i64 ri = result.row_idx[static_cast<size_t>(i)];
            for (i64 j = 0; j < n; ++j)
                result.R(i, j) = A(ri, j);
        }

        // W = intersection submatrix
        auto W = DenseMatrix<T>::zeros(k, k);
        for (i64 i = 0; i < k; ++i) {
            i64 ri = result.row_idx[static_cast<size_t>(i)];
            for (i64 j = 0; j < k; ++j) {
                i64 cj = result.col_idx[static_cast<size_t>(j)];
                W(i, j) = A(ri, cj);
            }
        }

        // U = pseudoinverse of W
        auto w_svd = SVDDecomposition<T>::compute(W, true);
        if (!w_svd.ok()) return w_svd.error();
        auto pinv_res = w_svd.value().pseudoinverse();
        if (!pinv_res.ok()) return pinv_res.error();
        result.U = std::move(pinv_res.value());

        return result;
    }

    DenseMatrix<T> reconstruct() const {
        auto CU = low_rank_detail::mat_mul(C, U);
        return low_rank_detail::mat_mul(CU, R);
    }

    std::string describe() const {
        std::ostringstream os;
        os << "CURDecomposition C=" << C.rows() << "x" << C.cols()
           << " U=" << U.rows() << "x" << U.cols()
           << " R=" << R.rows() << "x" << R.cols();
        return os.str();
    }
};

// ============================================================================
// 5. Non-negative Matrix Factorization (NMF)
// ============================================================================

template <typename T>
struct NMFResult {
    DenseMatrix<T> W;    // m x k (basis)
    DenseMatrix<T> H;    // k x n (coefficients)
    T final_error;
    i64 iterations;
    bool converged;
};

template <typename T>
struct NMF {
    /// Multiplicative update rules (Lee-Seung)
    /// A ~ W * H, all non-negative
    static Result<NMFResult<T>> compute_mu(const DenseMatrix<T>& A, i64 k,
                                            i64 max_iter = 200, T tol = T(1e-4), u64 seed = 42) {
        i64 m = A.rows(), n = A.cols();
        if (k <= 0) return Status::invalid_argument("NMF: k must be positive", "low_rank");
        if (k > m || k > n) return Status::invalid_argument("NMF: k exceeds matrix dimensions", "low_rank");

        // Check non-negativity
        for (i64 i = 0; i < m; ++i)
            for (i64 j = 0; j < n; ++j)
                if (A(i, j) < T(0))
                    return Status::invalid_argument("NMF: input matrix must be non-negative", "low_rank");

        constexpr T eps = T(1e-16);

        // Initialize W and H with non-negative random values
        auto W = low_rank_detail::nonneg_random_matrix<T>(m, k, seed);
        auto H = low_rank_detail::nonneg_random_matrix<T>(k, n, seed + 1);

        T prev_error = std::numeric_limits<T>::max();
        bool converged = false;
        i64 iter = 0;

        for (iter = 0; iter < max_iter; ++iter) {
            // Update H: H = H .* (W^T * A) ./ (W^T * W * H + eps)
            {
                auto Wt = W.transpose();
                auto WtA = low_rank_detail::mat_mul(Wt, A);       // k x n
                auto WtW = low_rank_detail::mat_mul(Wt, W);       // k x k
                auto WtWH = low_rank_detail::mat_mul(WtW, H);     // k x n

                for (i64 i = 0; i < k; ++i)
                    for (i64 j = 0; j < n; ++j)
                        H(i, j) = H(i, j) * WtA(i, j) / (WtWH(i, j) + eps);
            }

            // Update W: W = W .* (A * H^T) ./ (W * H * H^T + eps)
            {
                auto Ht = H.transpose();
                auto AHt = low_rank_detail::mat_mul(A, Ht);       // m x k
                auto WH = low_rank_detail::mat_mul(W, H);         // m x n
                auto WHHt = low_rank_detail::mat_mul(WH, Ht);     // m x k

                for (i64 i = 0; i < m; ++i)
                    for (i64 j = 0; j < k; ++j)
                        W(i, j) = W(i, j) * AHt(i, j) / (WHHt(i, j) + eps);
            }

            // Compute error: ||A - W*H||_F / ||A||_F
            auto WH = low_rank_detail::mat_mul(W, H);
            auto diff = A - WH;
            T err = low_rank_detail::frobenius(diff);
            T a_norm = low_rank_detail::frobenius(A);
            T rel_err = (a_norm > T(0)) ? err / a_norm : err;

            if (std::abs(prev_error - rel_err) < tol) {
                converged = true;
                prev_error = rel_err;
                ++iter;
                break;
            }
            prev_error = rel_err;
        }

        NMFResult<T> result;
        result.W = std::move(W);
        result.H = std::move(H);
        result.final_error = prev_error;
        result.iterations = iter;
        result.converged = converged;
        return result;
    }

    /// Alternating Least Squares
    static Result<NMFResult<T>> compute_als(const DenseMatrix<T>& A, i64 k,
                                             i64 max_iter = 200, T tol = T(1e-4), u64 seed = 42) {
        i64 m = A.rows(), n = A.cols();
        if (k <= 0) return Status::invalid_argument("NMF: k must be positive", "low_rank");
        if (k > m || k > n) return Status::invalid_argument("NMF: k exceeds matrix dimensions", "low_rank");

        for (i64 i = 0; i < m; ++i)
            for (i64 j = 0; j < n; ++j)
                if (A(i, j) < T(0))
                    return Status::invalid_argument("NMF: input matrix must be non-negative", "low_rank");

        auto W = low_rank_detail::nonneg_random_matrix<T>(m, k, seed);
        auto H = low_rank_detail::nonneg_random_matrix<T>(k, n, seed + 1);

        T prev_error = std::numeric_limits<T>::max();
        bool converged = false;
        i64 iter = 0;

        for (iter = 0; iter < max_iter; ++iter) {
            // Solve for H: minimize ||A - W*H||_F  =>  H = (W^T W)^{-1} W^T A, then clamp
            {
                auto Wt = W.transpose();
                auto WtW = low_rank_detail::mat_mul(Wt, W);   // k x k
                auto WtA = low_rank_detail::mat_mul(Wt, A);   // k x n

                // Solve WtW * H = WtA via LU
                auto lu_res = LUDecomposition<T>::compute(WtW);
                if (lu_res.ok()) {
                    auto h_res = lu_res.value().solve(WtA);
                    if (h_res.ok()) {
                        H = std::move(h_res.value());
                        // Clamp to non-negative
                        for (i64 i = 0; i < k; ++i)
                            for (i64 j = 0; j < n; ++j)
                                if (H(i, j) < T(0)) H(i, j) = T(0);
                    }
                }
            }

            // Solve for W: minimize ||A^T - H^T * W^T||_F  =>  W^T = (H H^T)^{-1} H A^T, then clamp
            {
                auto Ht = H.transpose();
                auto HHt = low_rank_detail::mat_mul(H, Ht);   // k x k
                auto At = A.transpose();
                auto HAt = low_rank_detail::mat_mul(H, At);   // k x m

                auto lu_res = LUDecomposition<T>::compute(HHt);
                if (lu_res.ok()) {
                    auto wt_res = lu_res.value().solve(HAt);   // k x m
                    if (wt_res.ok()) {
                        auto Wt_new = std::move(wt_res.value());
                        W = Wt_new.transpose();  // m x k
                        for (i64 i = 0; i < m; ++i)
                            for (i64 j = 0; j < k; ++j)
                                if (W(i, j) < T(0)) W(i, j) = T(0);
                    }
                }
            }

            // Compute error
            auto WH = low_rank_detail::mat_mul(W, H);
            auto diff = A - WH;
            T err = low_rank_detail::frobenius(diff);
            T a_norm = low_rank_detail::frobenius(A);
            T rel_err = (a_norm > T(0)) ? err / a_norm : err;

            if (std::abs(prev_error - rel_err) < tol) {
                converged = true;
                prev_error = rel_err;
                ++iter;
                break;
            }
            prev_error = rel_err;
        }

        NMFResult<T> result;
        result.W = std::move(W);
        result.H = std::move(H);
        result.final_error = prev_error;
        result.iterations = iter;
        result.converged = converged;
        return result;
    }
};

// ============================================================================
// 6. Skeleton (Cross) Approximation
// ============================================================================

template <typename T>
struct SkeletonApproximation {
    DenseMatrix<T> C;    // selected columns (m x k)
    DenseMatrix<T> U;    // intersection matrix inverse (k x k)
    DenseMatrix<T> R;    // selected rows (k x n)
    std::vector<i64> row_idx;
    std::vector<i64> col_idx;
    i64 rank;

    /// Maxvol-based cross approximation
    static Result<SkeletonApproximation> compute(const DenseMatrix<T>& A, i64 k, i64 max_iter = 10) {
        i64 m = A.rows(), n = A.cols();
        if (k <= 0) return Status::invalid_argument("Skeleton: k must be positive", "low_rank");
        i64 min_mn = (m < n) ? m : n;
        if (k > min_mn) k = min_mn;

        // Initial column selection via pivoted QR
        auto col_pqr = PivotedQR<T>::compute_rank(A, k);
        if (!col_pqr.ok()) return col_pqr.error();

        std::vector<i64> cidx(static_cast<size_t>(k));
        for (i64 i = 0; i < k; ++i)
            cidx[static_cast<size_t>(i)] = col_pqr.value().col_perm[static_cast<size_t>(i)];

        // Initial row selection via pivoted QR on A^T
        auto At = A.transpose();
        auto row_pqr = PivotedQR<T>::compute_rank(At, k);
        if (!row_pqr.ok()) return row_pqr.error();

        std::vector<i64> ridx(static_cast<size_t>(k));
        for (i64 i = 0; i < k; ++i)
            ridx[static_cast<size_t>(i)] = row_pqr.value().col_perm[static_cast<size_t>(i)];

        // Maxvol iteration: improve row and column selection
        for (i64 iteration = 0; iteration < max_iter; ++iteration) {
            bool changed = false;

            // Build intersection submatrix W = A[ridx, cidx] (k x k)
            auto W = DenseMatrix<T>::zeros(k, k);
            for (i64 i = 0; i < k; ++i) {
                i64 ri = ridx[static_cast<size_t>(i)];
                for (i64 j = 0; j < k; ++j) {
                    i64 cj = cidx[static_cast<size_t>(j)];
                    W(i, j) = A(ri, cj);
                }
            }

            auto lu_res = LUDecomposition<T>::compute(W);
            if (!lu_res.ok()) break;
            auto W_inv_res = lu_res.value().inverse();
            if (!W_inv_res.ok()) break;
            auto W_inv = std::move(W_inv_res.value());

            // Improve columns
            {
                auto R_sub = DenseMatrix<T>::zeros(k, n);
                for (i64 i = 0; i < k; ++i) {
                    i64 ri = ridx[static_cast<size_t>(i)];
                    for (i64 j = 0; j < n; ++j)
                        R_sub(i, j) = A(ri, j);
                }
                auto Z = low_rank_detail::mat_mul(W_inv, R_sub);

                T max_val = T(0);
                i64 best_row = -1, best_col = -1;
                std::vector<bool> is_sel_col(static_cast<size_t>(n), false);
                for (i64 j = 0; j < k; ++j)
                    is_sel_col[static_cast<size_t>(cidx[static_cast<size_t>(j)])] = true;

                for (i64 j = 0; j < n; ++j) {
                    if (is_sel_col[static_cast<size_t>(j)]) continue;
                    for (i64 i = 0; i < k; ++i) {
                        T av = std::abs(Z(i, j));
                        if (av > max_val) { max_val = av; best_row = i; best_col = j; }
                    }
                }
                if (max_val > T(1.01) && best_row >= 0 && best_col >= 0) {
                    cidx[static_cast<size_t>(best_row)] = best_col;
                    changed = true;
                }
            }

            // Improve rows
            {
                auto C_sub = DenseMatrix<T>::zeros(m, k);
                for (i64 j = 0; j < k; ++j) {
                    i64 cj = cidx[static_cast<size_t>(j)];
                    for (i64 i = 0; i < m; ++i)
                        C_sub(i, j) = A(i, cj);
                }

                auto W2 = DenseMatrix<T>::zeros(k, k);
                for (i64 i = 0; i < k; ++i) {
                    i64 ri = ridx[static_cast<size_t>(i)];
                    for (i64 j = 0; j < k; ++j) {
                        i64 cj = cidx[static_cast<size_t>(j)];
                        W2(i, j) = A(ri, cj);
                    }
                }
                auto lu2 = LUDecomposition<T>::compute(W2);
                if (!lu2.ok()) break;
                auto W2_inv_res = lu2.value().inverse();
                if (!W2_inv_res.ok()) break;
                auto W2_inv = std::move(W2_inv_res.value());

                auto Z_row = low_rank_detail::mat_mul(C_sub, W2_inv);

                T max_val = T(0);
                i64 best_row = -1, best_col = -1;
                std::vector<bool> is_sel_row(static_cast<size_t>(m), false);
                for (i64 i = 0; i < k; ++i)
                    is_sel_row[static_cast<size_t>(ridx[static_cast<size_t>(i)])] = true;

                for (i64 i = 0; i < m; ++i) {
                    if (is_sel_row[static_cast<size_t>(i)]) continue;
                    for (i64 j = 0; j < k; ++j) {
                        T av = std::abs(Z_row(i, j));
                        if (av > max_val) { max_val = av; best_row = i; best_col = j; }
                    }
                }
                if (max_val > T(1.01) && best_row >= 0 && best_col >= 0) {
                    ridx[static_cast<size_t>(best_col)] = best_row;
                    changed = true;
                }
            }

            if (!changed) break;
        }

        // Build final result
        SkeletonApproximation result;
        result.rank = k;
        result.col_idx = cidx;
        result.row_idx = ridx;

        result.C = DenseMatrix<T>::zeros(m, k);
        for (i64 j = 0; j < k; ++j) {
            i64 cj = cidx[static_cast<size_t>(j)];
            for (i64 i = 0; i < m; ++i)
                result.C(i, j) = A(i, cj);
        }

        result.R = DenseMatrix<T>::zeros(k, n);
        for (i64 i = 0; i < k; ++i) {
            i64 ri = ridx[static_cast<size_t>(i)];
            for (i64 j = 0; j < n; ++j)
                result.R(i, j) = A(ri, j);
        }

        // U = W^{-1} where W = A[ridx, cidx]
        auto W_final = DenseMatrix<T>::zeros(k, k);
        for (i64 i = 0; i < k; ++i) {
            i64 ri = ridx[static_cast<size_t>(i)];
            for (i64 j = 0; j < k; ++j) {
                i64 cj = cidx[static_cast<size_t>(j)];
                W_final(i, j) = A(ri, cj);
            }
        }

        auto lu_final = LUDecomposition<T>::compute(W_final);
        if (!lu_final.ok()) {
            auto w_svd = SVDDecomposition<T>::compute(W_final, true);
            if (!w_svd.ok()) return w_svd.error();
            auto pinv = w_svd.value().pseudoinverse();
            if (!pinv.ok()) return pinv.error();
            result.U = std::move(pinv.value());
        } else {
            auto inv_res = lu_final.value().inverse();
            if (!inv_res.ok()) return inv_res.error();
            result.U = std::move(inv_res.value());
        }

        return result;
    }

    DenseMatrix<T> reconstruct() const {
        auto CU = low_rank_detail::mat_mul(C, U);
        return low_rank_detail::mat_mul(CU, R);
    }

    std::string describe() const {
        std::ostringstream os;
        os << "SkeletonApproximation rank=" << rank
           << " C=" << C.rows() << "x" << C.cols()
           << " U=" << U.rows() << "x" << U.cols()
           << " R=" << R.rows() << "x" << R.cols();
        return os.str();
    }
};

// ============================================================================
// 7. Compression utilities
// ============================================================================

template <typename T>
struct LowRankCompression {
    /// Estimate numerical rank using SVD with tolerance
    static i64 estimate_rank(const DenseMatrix<T>& A, T tol = T(-1)) {
        auto svd_res = SVDDecomposition<T>::compute(A, true);
        if (!svd_res.ok()) return 0;
        return svd_res.value().rank(tol);
    }

    /// Best low-rank approximation (via SVD, Eckart-Young theorem)
    static DenseMatrix<T> best_rank_k(const DenseMatrix<T>& A, i64 k) {
        auto res = TruncatedSVD<T>::compute(A, k);
        if (!res.ok()) return A.clone();
        return res.value().reconstruct();
    }

    /// Compress to target relative error
    static Result<TruncatedSVD<T>> compress(const DenseMatrix<T>& A, T target_error) {
        return TruncatedSVD<T>::compute_adaptive(A, target_error);
    }

    /// Low-rank matrix addition: (U1*S1*V1t) + (U2*S2*V2t) -> recompressed
    /// Concatenate factors then recompress via SVD to avoid rank growth
    static Result<TruncatedSVD<T>> add_low_rank(
        const TruncatedSVD<T>& a, const TruncatedSVD<T>& b, i64 max_rank = -1)
    {
        i64 m = a.U.rows(), n = a.Vt.cols();
        if (b.U.rows() != m || b.Vt.cols() != n)
            return Status::invalid_argument("add_low_rank: dimension mismatch", "low_rank");

        i64 ka = a.rank, kb = b.rank;
        i64 k_total = ka + kb;

        // Build concatenated U_cat = [U1*S1, U2*S2] (m x k_total)
        auto U_cat = DenseMatrix<T>::zeros(m, k_total);
        for (i64 i = 0; i < m; ++i) {
            for (i64 j = 0; j < ka; ++j)
                U_cat(i, j) = a.U(i, j) * a.sigma[static_cast<size_t>(j)];
            for (i64 j = 0; j < kb; ++j)
                U_cat(i, ka + j) = b.U(i, j) * b.sigma[static_cast<size_t>(j)];
        }

        // Build concatenated Vt_cat = [V1t; V2t] (k_total x n)
        auto Vt_cat = DenseMatrix<T>::zeros(k_total, n);
        for (i64 i = 0; i < ka; ++i)
            for (i64 j = 0; j < n; ++j)
                Vt_cat(i, j) = a.Vt(i, j);
        for (i64 i = 0; i < kb; ++i)
            for (i64 j = 0; j < n; ++j)
                Vt_cat(ka + i, j) = b.Vt(i, j);

        // QR of U_cat for numerical stability: U_cat = Qu * Ru
        auto qr_u = QRDecomposition<T>::compute(U_cat);
        if (!qr_u.ok()) return qr_u.error();
        auto Qu = qr_u.value().get_thin_Q();  // m x k_total
        auto Ru = qr_u.value().get_R();        // k_total x k_total (upper part)

        // QR of Vt_cat^T for numerical stability: Vt_cat^T = Qv * Rv
        auto Vt_cat_t = Vt_cat.transpose();  // n x k_total
        auto qr_v = QRDecomposition<T>::compute(Vt_cat_t);
        if (!qr_v.ok()) return qr_v.error();
        auto Qv = qr_v.value().get_thin_Q();  // n x k_total
        auto Rv = qr_v.value().get_R();        // k_total x k_total

        // Small matrix: S = Ru * Rv^T (k_total x k_total)
        auto Rv_t = Rv.transpose();
        auto S_small = low_rank_detail::mat_mul(Ru, Rv_t);

        // SVD of S_small
        auto svd_s = SVDDecomposition<T>::compute(S_small, true);
        if (!svd_s.ok()) return svd_s.error();

        // Determine output rank
        i64 out_rank = static_cast<i64>(svd_s.value().sigma.size());
        if (max_rank > 0 && max_rank < out_rank) out_rank = max_rank;

        // Truncate
        TruncatedSVD<T> result;
        result.rank = out_rank;

        result.sigma.resize(static_cast<size_t>(out_rank));
        for (i64 i = 0; i < out_rank; ++i)
            result.sigma[static_cast<size_t>(i)] = svd_s.value().sigma[static_cast<size_t>(i)];

        // U_out = Qu * Us[:, :out_rank]
        auto Us_trunc = DenseMatrix<T>::zeros(svd_s.value().U.rows(), out_rank);
        for (i64 i = 0; i < svd_s.value().U.rows(); ++i)
            for (i64 j = 0; j < out_rank; ++j)
                Us_trunc(i, j) = svd_s.value().U(i, j);
        result.U = low_rank_detail::mat_mul(Qu, Us_trunc);  // m x out_rank

        // Vt_out = Vs[:out_rank, :] * Qv^T
        auto Vs_trunc = DenseMatrix<T>::zeros(out_rank, svd_s.value().Vt.cols());
        for (i64 i = 0; i < out_rank; ++i)
            for (i64 j = 0; j < svd_s.value().Vt.cols(); ++j)
                Vs_trunc(i, j) = svd_s.value().Vt(i, j);
        auto Qv_t = Qv.transpose();
        result.Vt = low_rank_detail::mat_mul(Vs_trunc, Qv_t);  // out_rank x n

        // Compute compression ratio and relative error estimate
        T orig = static_cast<T>(m * n);
        T comp = static_cast<T>(m * out_rank + out_rank + out_rank * n);
        result.compression_ratio = (comp > T(0)) ? orig / comp : T(1);

        // Relative error from discarded singular values
        T total_sq = T(0), kept_sq = T(0);
        for (size_t i = 0; i < svd_s.value().sigma.size(); ++i) {
            T sv = svd_s.value().sigma[i];
            total_sq += sv * sv;
            if (static_cast<i64>(i) < out_rank) kept_sq += sv * sv;
        }
        T disc = total_sq - kept_sq;
        if (disc < T(0)) disc = T(0);
        result.relative_error = (total_sq > T(0)) ? std::sqrt(disc) / std::sqrt(total_sq) : T(0);

        return result;
    }

    /// Low-rank matrix multiply: (U1*S1*V1t) * (U2*S2*V2t) -> recompressed
    static Result<TruncatedSVD<T>> multiply_low_rank(
        const TruncatedSVD<T>& a, const TruncatedSVD<T>& b, i64 max_rank = -1)
    {
        // (U1 * S1 * V1t) * (U2 * S2 * V2t) = U1 * S1 * (V1t * U2) * S2 * V2t
        i64 n_a = a.Vt.cols();
        i64 m_b = b.U.rows();
        if (n_a != m_b)
            return Status::invalid_argument("multiply_low_rank: inner dimension mismatch", "low_rank");

        i64 ka = a.rank, kb = b.rank;
        i64 m = a.U.rows(), n = b.Vt.cols();

        // M = V1t * U2 (ka x kb) -- the small core
        auto M = DenseMatrix<T>::zeros(ka, kb);
        for (i64 i = 0; i < ka; ++i)
            for (i64 j = 0; j < kb; ++j) {
                T sum = T(0);
                for (i64 p = 0; p < n_a; ++p)
                    sum += a.Vt(i, p) * b.U(p, j);
                M(i, j) = sum;
            }

        // Scale: S_core = diag(S1) * M * diag(S2) (ka x kb)
        for (i64 i = 0; i < ka; ++i)
            for (i64 j = 0; j < kb; ++j)
                M(i, j) *= a.sigma[static_cast<size_t>(i)] * b.sigma[static_cast<size_t>(j)];

        // SVD of the small core M (ka x kb)
        auto svd_m = SVDDecomposition<T>::compute(M, true);
        if (!svd_m.ok()) return svd_m.error();

        i64 out_rank = static_cast<i64>(svd_m.value().sigma.size());
        if (max_rank > 0 && max_rank < out_rank) out_rank = max_rank;

        TruncatedSVD<T> result;
        result.rank = out_rank;

        result.sigma.resize(static_cast<size_t>(out_rank));
        for (i64 i = 0; i < out_rank; ++i)
            result.sigma[static_cast<size_t>(i)] = svd_m.value().sigma[static_cast<size_t>(i)];

        // U_out = U1 * Um[:, :out_rank]  (m x out_rank)
        auto Um_trunc = DenseMatrix<T>::zeros(svd_m.value().U.rows(), out_rank);
        for (i64 i = 0; i < svd_m.value().U.rows(); ++i)
            for (i64 j = 0; j < out_rank; ++j)
                Um_trunc(i, j) = svd_m.value().U(i, j);
        result.U = low_rank_detail::mat_mul(a.U, Um_trunc);

        // Vt_out = Vm[:out_rank, :] * V2t  (out_rank x n)
        auto Vm_trunc = DenseMatrix<T>::zeros(out_rank, svd_m.value().Vt.cols());
        for (i64 i = 0; i < out_rank; ++i)
            for (i64 j = 0; j < svd_m.value().Vt.cols(); ++j)
                Vm_trunc(i, j) = svd_m.value().Vt(i, j);
        result.Vt = low_rank_detail::mat_mul(Vm_trunc, b.Vt);

        T orig = static_cast<T>(m * n);
        T comp = static_cast<T>(m * out_rank + out_rank + out_rank * n);
        result.compression_ratio = (comp > T(0)) ? orig / comp : T(1);

        T total_sq = T(0), kept_sq = T(0);
        for (size_t i = 0; i < svd_m.value().sigma.size(); ++i) {
            T sv = svd_m.value().sigma[i];
            total_sq += sv * sv;
            if (static_cast<i64>(i) < out_rank) kept_sq += sv * sv;
        }
        T disc = total_sq - kept_sq;
        if (disc < T(0)) disc = T(0);
        result.relative_error = (total_sq > T(0)) ? std::sqrt(disc) / std::sqrt(total_sq) : T(0);

        return result;
    }
};

} // namespace hola::algo
