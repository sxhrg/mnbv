// hola/algo/linalg_workspace.h - workspace budget, allocation, and result validation
#pragma once

#include "hola/algo/dense_matrix.h"
#include "hola/algo/types.h"
#include "hola/core/status.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace hola::algo {

// DenseMatrix is now defined in dense_matrix.h -- use that as the canonical type.
// This header provides workspace management, condition estimation, and validation
// utilities that operate on DenseMatrix<T>.

// ---------------------------------------------------------------------------
// LinalgWorkspaceBudget - pre-calculated memory requirements for decompositions
// ---------------------------------------------------------------------------
struct LinalgWorkspaceBudget {
    i64 primary_bytes = 0;
    i64 auxiliary_bytes = 0;
    i64 alignment = 64;

    // Round up to alignment boundary
    static i64 align_up(i64 bytes, i64 align) {
        return (bytes + align - 1) / align * align;
    }

    // LU decomposition: needs n*n work + n pivot indices
    static LinalgWorkspaceBudget for_lu(i64 n) {
        LinalgWorkspaceBudget b;
        b.primary_bytes = align_up(n * n * static_cast<i64>(sizeof(f64)), 64);
        b.auxiliary_bytes = align_up(n * static_cast<i64>(sizeof(i64)), 64);
        return b;
    }

    // QR decomposition: needs m*n work + min(m,n) tau scalars
    static LinalgWorkspaceBudget for_qr(i64 m, i64 n) {
        LinalgWorkspaceBudget b;
        i64 mn_min = (m < n) ? m : n;
        // LAPACK DGEQRF: optimal LWORK ~ n*NB, NB typically 64
        i64 nb = 64;
        i64 lwork = n * nb;
        if (lwork < mn_min) lwork = mn_min;
        b.primary_bytes = align_up(lwork * static_cast<i64>(sizeof(f64)), 64);
        b.auxiliary_bytes = align_up(mn_min * static_cast<i64>(sizeof(f64)), 64);
        return b;
    }

    // Cholesky: needs n*n work area
    static LinalgWorkspaceBudget for_cholesky(i64 n) {
        LinalgWorkspaceBudget b;
        b.primary_bytes = align_up(n * n * static_cast<i64>(sizeof(f64)), 64);
        b.auxiliary_bytes = 0;
        return b;
    }

    // SVD: needs max(3*min(m,n)+max(m,n), 5*min(m,n)) work + min(m,n) for singular values
    static LinalgWorkspaceBudget for_svd(i64 m, i64 n) {
        LinalgWorkspaceBudget b;
        i64 mn_min = (m < n) ? m : n;
        i64 mn_max = (m > n) ? m : n;
        // LAPACK DGESVD optimal workspace
        i64 lwork_a = 3 * mn_min + mn_max;
        i64 lwork_b = 5 * mn_min;
        i64 lwork = (lwork_a > lwork_b) ? lwork_a : lwork_b;
        // Add space for U (m*m) and Vt (n*n) temporaries
        lwork += m * m + n * n;
        b.primary_bytes = align_up(lwork * static_cast<i64>(sizeof(f64)), 64);
        b.auxiliary_bytes = align_up(mn_min * static_cast<i64>(sizeof(f64)), 64);
        return b;
    }

    // Symmetric eigenvalue: needs 3*n work + n for eigenvalues
    static LinalgWorkspaceBudget for_eigen_symmetric(i64 n) {
        LinalgWorkspaceBudget b;
        // LAPACK DSYEV: LWORK >= 3*N-1, optimal ~ (NB+2)*N
        i64 nb = 64;
        i64 lwork = (nb + 2) * n;
        if (lwork < 3 * n - 1) lwork = 3 * n - 1;
        b.primary_bytes = align_up(lwork * static_cast<i64>(sizeof(f64)), 64);
        b.auxiliary_bytes = align_up(n * static_cast<i64>(sizeof(f64)), 64);
        return b;
    }

    // General eigenvalue: needs n*n + 3*n work
    static LinalgWorkspaceBudget for_eigen_general(i64 n) {
        LinalgWorkspaceBudget b;
        // LAPACK DGEEV: LWORK >= 4*N, optimal ~ (2+NB)*N
        i64 nb = 64;
        i64 lwork = (2 + nb) * n;
        if (lwork < 4 * n) lwork = 4 * n;
        // Extra space for Schur vectors
        lwork += n * n;
        b.primary_bytes = align_up(lwork * static_cast<i64>(sizeof(f64)), 64);
        // Auxiliary: real and imaginary eigenvalue arrays
        b.auxiliary_bytes = align_up(2 * n * static_cast<i64>(sizeof(f64)), 64);
        return b;
    }

    // Least squares: needs max(1, m*nrhs + max(m,n) + nrhs*nb) work
    static LinalgWorkspaceBudget for_least_squares(i64 m, i64 n, i64 nrhs) {
        LinalgWorkspaceBudget b;
        i64 mn_min = (m < n) ? m : n;
        i64 mn_max = (m > n) ? m : n;
        i64 nb = 64;
        i64 lwork = mn_min + mn_max + nrhs * nb;
        if (lwork < 2 * mn_min + mn_max) lwork = 2 * mn_min + mn_max;
        b.primary_bytes = align_up(lwork * static_cast<i64>(sizeof(f64)), 64);
        b.auxiliary_bytes = align_up(nrhs * mn_max * static_cast<i64>(sizeof(f64)), 64);
        return b;
    }

    // Blocked GEMM: tile buffers for cache-friendly multiply
    static LinalgWorkspaceBudget for_gemm(i64 m, i64 n, i64 k) {
        LinalgWorkspaceBudget b;
        // Two tile buffers of size TILE*TILE for packing A and B panels
        i64 tile = 64;
        i64 tile_a = tile * k; // packed panel of A
        i64 tile_b = k * tile; // packed panel of B
        b.primary_bytes = align_up((tile_a + tile_b) * static_cast<i64>(sizeof(f64)), 64);
        b.auxiliary_bytes = 0;
        // Suppress unused parameter warnings
        (void)m; (void)n;
        return b;
    }

    i64 total_bytes() const {
        return align_up(primary_bytes, alignment) + align_up(auxiliary_bytes, alignment);
    }

    std::string describe() const {
        std::ostringstream oss;
        oss << "LinalgWorkspaceBudget { primary=" << primary_bytes
            << " B, auxiliary=" << auxiliary_bytes
            << " B, total=" << total_bytes()
            << " B, alignment=" << alignment << " }";
        return oss.str();
    }
};

// ---------------------------------------------------------------------------
// LinalgWorkspace - owns aligned memory for linear algebra temporaries
// ---------------------------------------------------------------------------
class LinalgWorkspace {
public:
    LinalgWorkspace() = default;
    ~LinalgWorkspace() { free_memory(); }

    LinalgWorkspace(const LinalgWorkspace&) = delete;
    LinalgWorkspace& operator=(const LinalgWorkspace&) = delete;

    LinalgWorkspace(LinalgWorkspace&& other) noexcept
        : raw_buffer_(other.raw_buffer_)
        , buffer_(other.buffer_)
        , primary_offset_(other.primary_offset_)
        , auxiliary_offset_(other.auxiliary_offset_)
        , primary_bytes_(other.primary_bytes_)
        , auxiliary_bytes_(other.auxiliary_bytes_)
        , total_bytes_(other.total_bytes_)
        , alignment_(other.alignment_) {
        other.raw_buffer_ = nullptr;
        other.buffer_ = nullptr;
        other.total_bytes_ = 0;
    }

    LinalgWorkspace& operator=(LinalgWorkspace&& other) noexcept {
        if (this != &other) {
            free_memory();
            raw_buffer_ = other.raw_buffer_;
            buffer_ = other.buffer_;
            primary_offset_ = other.primary_offset_;
            auxiliary_offset_ = other.auxiliary_offset_;
            primary_bytes_ = other.primary_bytes_;
            auxiliary_bytes_ = other.auxiliary_bytes_;
            total_bytes_ = other.total_bytes_;
            alignment_ = other.alignment_;
            other.raw_buffer_ = nullptr;
            other.buffer_ = nullptr;
            other.total_bytes_ = 0;
        }
        return *this;
    }

    static Result<LinalgWorkspace> allocate(const LinalgWorkspaceBudget& budget) {
        if (budget.total_bytes() <= 0 && budget.primary_bytes <= 0 && budget.auxiliary_bytes <= 0) {
            // Zero-size workspace is valid
            LinalgWorkspace ws;
            ws.alignment_ = budget.alignment;
            return ws;
        }

        i64 align = budget.alignment;
        if (align <= 0) align = 64;

        i64 primary_alloc = LinalgWorkspaceBudget::align_up(budget.primary_bytes, align);
        i64 auxiliary_alloc = LinalgWorkspaceBudget::align_up(budget.auxiliary_bytes, align);
        i64 total = primary_alloc + auxiliary_alloc;

        if (total <= 0) {
            LinalgWorkspace ws;
            ws.alignment_ = align;
            return ws;
        }

        // Allocate with extra room to guarantee alignment
        i64 raw_size = total + align;
        void* raw = std::malloc(static_cast<size_t>(raw_size));
        if (!raw) {
            return Status(StatusCode::ResourceExhausted,
                "Failed to allocate workspace of " + std::to_string(total) + " bytes",
                "linalg_workspace");
        }

        // Align the base pointer
        auto raw_addr = reinterpret_cast<uintptr_t>(raw);
        auto aligned_addr = (raw_addr + static_cast<uintptr_t>(align) - 1)
                          & ~(static_cast<uintptr_t>(align) - 1);

        LinalgWorkspace ws;
        ws.raw_buffer_ = raw;
        ws.buffer_ = reinterpret_cast<u8*>(aligned_addr);
        ws.primary_offset_ = 0;
        ws.auxiliary_offset_ = primary_alloc;
        ws.primary_bytes_ = budget.primary_bytes;
        ws.auxiliary_bytes_ = budget.auxiliary_bytes;
        ws.total_bytes_ = total;
        ws.alignment_ = align;

        // Zero-initialize
        std::memset(ws.buffer_, 0, static_cast<size_t>(total));

        return ws;
    }

    template <typename T>
    T* primary() {
        if (!buffer_ || primary_bytes_ <= 0) return nullptr;
        return reinterpret_cast<T*>(buffer_ + primary_offset_);
    }

    template <typename T>
    const T* primary() const {
        if (!buffer_ || primary_bytes_ <= 0) return nullptr;
        return reinterpret_cast<const T*>(buffer_ + primary_offset_);
    }

    template <typename T>
    T* auxiliary() {
        if (!buffer_ || auxiliary_bytes_ <= 0) return nullptr;
        return reinterpret_cast<T*>(buffer_ + auxiliary_offset_);
    }

    template <typename T>
    const T* auxiliary() const {
        if (!buffer_ || auxiliary_bytes_ <= 0) return nullptr;
        return reinterpret_cast<const T*>(buffer_ + auxiliary_offset_);
    }

    template <typename T>
    i64 primary_count() const {
        if (primary_bytes_ <= 0) return 0;
        return primary_bytes_ / static_cast<i64>(sizeof(T));
    }

    template <typename T>
    i64 auxiliary_count() const {
        if (auxiliary_bytes_ <= 0) return 0;
        return auxiliary_bytes_ / static_cast<i64>(sizeof(T));
    }

    void reset() {
        if (buffer_ && total_bytes_ > 0) {
            std::memset(buffer_, 0, static_cast<size_t>(total_bytes_));
        }
    }

    i64 total_bytes() const { return total_bytes_; }
    i64 primary_bytes() const { return primary_bytes_; }
    i64 auxiliary_bytes() const { return auxiliary_bytes_; }
    bool valid() const { return buffer_ != nullptr || total_bytes_ == 0; }

private:
    void free_memory() {
        if (raw_buffer_) {
            std::free(raw_buffer_);
            raw_buffer_ = nullptr;
            buffer_ = nullptr;
            total_bytes_ = 0;
        }
    }

    void* raw_buffer_ = nullptr;   // original malloc pointer
    u8* buffer_ = nullptr;         // aligned pointer
    i64 primary_offset_ = 0;
    i64 auxiliary_offset_ = 0;
    i64 primary_bytes_ = 0;
    i64 auxiliary_bytes_ = 0;
    i64 total_bytes_ = 0;
    i64 alignment_ = 64;
};

// Backward-compatible aliases
using Workspace = LinalgWorkspace;

// ---------------------------------------------------------------------------
// LinalgValidationReport - numerical quality assessment
// ---------------------------------------------------------------------------
struct LinalgValidationReport {
    f64 forward_error = 0.0;
    f64 backward_error = 0.0;
    f64 condition_number = 0.0;
    f64 residual_norm = 0.0;
    f64 orthogonality_error = 0.0;
    i64 iterations = 0;
    bool converged = true;
    std::string method_name;

    std::string describe() const {
        std::ostringstream oss;
        oss << "LinalgValidationReport [" << method_name << "]\n";
        oss << "  forward_error      = " << forward_error << "\n";
        oss << "  backward_error     = " << backward_error << "\n";
        oss << "  condition_number   = " << condition_number << "\n";
        oss << "  residual_norm      = " << residual_norm << "\n";
        oss << "  orthogonality_error= " << orthogonality_error << "\n";
        oss << "  iterations         = " << iterations << "\n";
        oss << "  converged          = " << (converged ? "yes" : "no") << "\n";

        f64 tol = 1e-10;
        bool ok = is_acceptable(tol);
        oss << "  acceptable(1e-10)  = " << (ok ? "yes" : "NO") << "\n";
        return oss.str();
    }

    bool is_acceptable(f64 tolerance = 1e-10) const {
        if (!converged) return false;
        // Any reported error metric that exceeds tolerance is unacceptable
        if (forward_error > tolerance && forward_error != 0.0) return false;
        if (backward_error > tolerance && backward_error != 0.0) return false;
        if (residual_norm > tolerance && residual_norm != 0.0) return false;
        if (orthogonality_error > tolerance && orthogonality_error != 0.0) return false;
        return true;
    }
};

// ---------------------------------------------------------------------------
// ConditionEstimator - estimate condition number without full inversion
// ---------------------------------------------------------------------------
template <typename T>
struct ConditionEstimator {

    // Estimate 1-norm of a matrix: max column sum of absolute values
    static T matrix_1norm(const DenseMatrix<T>& A) {
        i64 m = A.rows();
        i64 n = A.cols();
        T best = T{0};
        for (i64 j = 0; j < n; ++j) {
            T col_sum = T{0};
            for (i64 i = 0; i < m; ++i) {
                col_sum += std::abs(A(i, j));
            }
            if (col_sum > best) best = col_sum;
        }
        return best;
    }

    // Estimate infinity-norm of a matrix: max row sum of absolute values
    static T matrix_inf_norm(const DenseMatrix<T>& A) {
        i64 m = A.rows();
        i64 n = A.cols();
        T best = T{0};
        for (i64 i = 0; i < m; ++i) {
            T row_sum = T{0};
            for (i64 j = 0; j < n; ++j) {
                row_sum += std::abs(A(i, j));
            }
            if (row_sum > best) best = row_sum;
        }
        return best;
    }

    // Solve lower-triangular system Lx = b in-place (b overwritten with x)
    static void solve_lower(const DenseMatrix<T>& L, std::vector<T>& b) {
        i64 n = L.rows();
        for (i64 i = 0; i < n; ++i) {
            for (i64 j = 0; j < i; ++j) {
                b[static_cast<size_t>(i)] -= L(i, j) * b[static_cast<size_t>(j)];
            }
            T diag = L(i, i);
            if (std::abs(diag) > T{1e-300}) {
                b[static_cast<size_t>(i)] /= diag;
            }
        }
    }

    // Solve upper-triangular system Ux = b in-place
    static void solve_upper(const DenseMatrix<T>& U, std::vector<T>& b) {
        i64 n = U.rows();
        for (i64 i = n - 1; i >= 0; --i) {
            for (i64 j = i + 1; j < n; ++j) {
                b[static_cast<size_t>(i)] -= U(i, j) * b[static_cast<size_t>(j)];
            }
            T diag = U(i, i);
            if (std::abs(diag) > T{1e-300}) {
                b[static_cast<size_t>(i)] /= diag;
            }
        }
    }

    // In-place LU decomposition (no pivoting) of a copy of A.
    // Returns L and U packed into a single matrix (L has implicit 1s on diagonal).
    // Returns false if a zero pivot is encountered.
    static bool lu_no_pivot(const DenseMatrix<T>& A, DenseMatrix<T>& LU) {
        i64 n = A.rows();
        LU = A; // copy
        for (i64 k = 0; k < n; ++k) {
            if (std::abs(LU(k, k)) < T{1e-300}) return false;
            for (i64 i = k + 1; i < n; ++i) {
                LU(i, k) /= LU(k, k);
                for (i64 j = k + 1; j < n; ++j) {
                    LU(i, j) -= LU(i, k) * LU(k, j);
                }
            }
        }
        return true;
    }

    // Hager's algorithm for estimating ||A^{-1}||_1 given LU factorization.
    // This avoids forming the full inverse.
    static T estimate_inv_1norm_from_lu(const DenseMatrix<T>& LU) {
        i64 n = LU.rows();
        if (n <= 0) return T{0};

        // x = A^{-1} * e, where e is chosen to maximize ||x||_1
        // Hager iteration: start with x = (1/n, ..., 1/n)
        std::vector<T> x(static_cast<size_t>(n), T{1} / static_cast<T>(n));

        // Extract L (unit lower) and U (upper) from packed LU
        // We solve A^{-1} * v by solving L(Ux) = v => solve Ly = v, then Ux = y

        T gamma = T{0};
        constexpr int max_iter = 5;

        for (int iter = 0; iter < max_iter; ++iter) {
            // Solve A * z = x  =>  L * (U * z) = x
            // First solve L * y = x
            std::vector<T> y = x;
            // Forward substitution with unit diagonal L
            for (i64 i = 0; i < n; ++i) {
                for (i64 j = 0; j < i; ++j) {
                    y[static_cast<size_t>(i)] -= LU(i, j) * y[static_cast<size_t>(j)];
                }
            }
            // Back substitution with U
            for (i64 i = n - 1; i >= 0; --i) {
                for (i64 j = i + 1; j < n; ++j) {
                    y[static_cast<size_t>(i)] -= LU(i, j) * y[static_cast<size_t>(j)];
                }
                T diag = LU(i, i);
                if (std::abs(diag) > T{1e-300}) {
                    y[static_cast<size_t>(i)] /= diag;
                }
            }

            // gamma = ||y||_1
            T new_gamma = T{0};
            for (i64 i = 0; i < n; ++i) {
                new_gamma += std::abs(y[static_cast<size_t>(i)]);
            }

            if (new_gamma <= gamma && iter > 0) break;
            gamma = new_gamma;

            // xi = sign(y)
            std::vector<T> xi(static_cast<size_t>(n));
            for (i64 i = 0; i < n; ++i) {
                xi[static_cast<size_t>(i)] = (y[static_cast<size_t>(i)] >= T{0}) ? T{1} : T{-1};
            }

            // Solve A^T * z = xi  =>  U^T * (L^T * z) = xi
            // First solve U^T * w = xi (forward sub on U^T)
            std::vector<T> w = xi;
            for (i64 i = 0; i < n; ++i) {
                T diag = LU(i, i);
                if (std::abs(diag) > T{1e-300}) {
                    w[static_cast<size_t>(i)] /= diag;
                }
                for (i64 j = i + 1; j < n; ++j) {
                    w[static_cast<size_t>(j)] -= LU(i, j) * w[static_cast<size_t>(i)];
                }
            }
            // Then solve L^T * z = w (back sub on L^T, unit diagonal)
            for (i64 i = n - 1; i >= 0; --i) {
                for (i64 j = i + 1; j < n; ++j) {
                    w[static_cast<size_t>(i)] -= LU(j, i) * w[static_cast<size_t>(j)];
                }
            }

            // x = e_j where j = argmax |w_j|
            i64 j_max = 0;
            T w_max = T{0};
            for (i64 i = 0; i < n; ++i) {
                T av = std::abs(w[static_cast<size_t>(i)]);
                if (av > w_max) {
                    w_max = av;
                    j_max = i;
                }
            }

            // Check if x == e_{j_max} already (converged)
            bool same = (x[static_cast<size_t>(j_max)] == T{1});
            if (same) {
                T sum_others = T{0};
                for (i64 i = 0; i < n; ++i) {
                    if (i != j_max) sum_others += std::abs(x[static_cast<size_t>(i)]);
                }
                if (sum_others < T{1e-14}) break;
            }

            std::fill(x.begin(), x.end(), T{0});
            x[static_cast<size_t>(j_max)] = T{1};
        }

        return gamma;
    }

    // 1-norm condition number estimation (Hager's algorithm)
    // cond_1(A) = ||A||_1 * ||A^{-1}||_1
    static Result<f64> estimate_1norm(const DenseMatrix<T>& A) {
        if (A.rows() != A.cols()) {
            return Status::invalid_argument(
                "Condition number requires square matrix", "linalg_workspace");
        }
        i64 n = A.rows();
        if (n == 0) {
            return Status::invalid_argument(
                "Empty matrix", "linalg_workspace");
        }

        T norm_a = matrix_1norm(A);
        if (norm_a == T{0}) {
            return f64{0.0}; // zero matrix
        }

        DenseMatrix<T> LU;
        if (!lu_no_pivot(A, LU)) {
            // Singular matrix - condition number is infinity
            return std::numeric_limits<f64>::infinity();
        }

        T inv_norm = estimate_inv_1norm_from_lu(LU);
        return static_cast<f64>(norm_a) * static_cast<f64>(inv_norm);
    }

    // Infinity-norm condition number estimation
    // cond_inf(A) = ||A||_inf * ||A^{-1}||_inf
    // Note: ||A^{-1}||_inf = ||A^{-T}||_1, so we transpose and use 1-norm estimation
    static Result<f64> estimate_inf_norm(const DenseMatrix<T>& A) {
        if (A.rows() != A.cols()) {
            return Status::invalid_argument(
                "Condition number requires square matrix", "linalg_workspace");
        }
        i64 n = A.rows();
        if (n == 0) {
            return Status::invalid_argument(
                "Empty matrix", "linalg_workspace");
        }

        T norm_a = matrix_inf_norm(A);
        if (norm_a == T{0}) {
            return f64{0.0};
        }

        // Transpose A
        DenseMatrix<T> At(n, n);
        for (i64 i = 0; i < n; ++i) {
            for (i64 j = 0; j < n; ++j) {
                At(i, j) = A(j, i);
            }
        }

        DenseMatrix<T> LU;
        if (!lu_no_pivot(At, LU)) {
            return std::numeric_limits<f64>::infinity();
        }

        // ||A^{-1}||_inf = ||A^{-T}||_1
        T inv_norm = estimate_inv_1norm_from_lu(LU);
        return static_cast<f64>(norm_a) * static_cast<f64>(inv_norm);
    }

    // Check if matrix is numerically singular by examining diagonal dominance
    // and smallest pivot magnitude from LU without pivoting
    static bool is_numerically_singular(const DenseMatrix<T>& A, f64 threshold = 1e-12) {
        if (A.rows() != A.cols()) return true;
        i64 n = A.rows();
        if (n == 0) return true;

        // Attempt LU without pivoting; check smallest pivot
        DenseMatrix<T> LU;
        if (!lu_no_pivot(A, LU)) {
            return true; // exact zero pivot
        }

        // Find smallest absolute diagonal (pivot) value
        T min_pivot = std::abs(LU(0, 0));
        T max_pivot = min_pivot;
        for (i64 i = 1; i < n; ++i) {
            T ap = std::abs(LU(i, i));
            if (ap < min_pivot) min_pivot = ap;
            if (ap > max_pivot) max_pivot = ap;
        }

        if (max_pivot == T{0}) return true;

        // Ratio of smallest to largest pivot gives a rough singularity indicator
        f64 ratio = static_cast<f64>(min_pivot) / static_cast<f64>(max_pivot);
        return ratio < threshold;
    }
};

} // namespace hola::algo
