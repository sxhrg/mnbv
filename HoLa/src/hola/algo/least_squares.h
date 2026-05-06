// hola/algo/least_squares.h - Linear least squares solvers and regularization
// \u4e13\u989804: \u7ebf\u6027\u6700\u5c0f\u4e8c\u4e58\u4e0e\u6b63\u5219\u5316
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
// Result types
// ============================================================================

template <typename T>
struct LeastSquaresResult {
    DenseMatrix<T> x;           // solution vector(s)
    DenseMatrix<T> residuals;   // residual vector b - Ax
    T residual_norm;            // ||b - Ax||_2
    i64 rank;                   // effective rank of A
    std::string method;         // which method was used
};

template <typename T>
struct TikhonovResult {
    DenseMatrix<T> x;
    T residual_norm;
    T solution_norm;
    T regularization_param;
};

// ============================================================================
// Internal helpers (inline matrix multiply without dense_blas.h dependency)
// ============================================================================

namespace ls_detail {

/// C = A^T * B  where A is (m x n), B is (m x p), result is (n x p)
template <typename T>
DenseMatrix<T> at_times_b(const DenseMatrix<T>& A, const DenseMatrix<T>& B) {
    i64 m = A.rows(), n = A.cols(), p = B.cols();
    auto C = DenseMatrix<T>::zeros(n, p);
    for (i64 i = 0; i < n; ++i)
        for (i64 j = 0; j < p; ++j) {
            T sum = T(0);
            for (i64 k = 0; k < m; ++k)
                sum += A(k, i) * B(k, j);
            C(i, j) = sum;
        }
    return C;
}

/// C = A * B  where A is (m x n), B is (n x p), result is (m x p)
template <typename T>
DenseMatrix<T> a_times_b(const DenseMatrix<T>& A, const DenseMatrix<T>& B) {
    i64 m = A.rows(), n = A.cols(), p = B.cols();
    auto C = DenseMatrix<T>::zeros(m, p);
    for (i64 i = 0; i < m; ++i)
        for (i64 j = 0; j < p; ++j) {
            T sum = T(0);
            for (i64 k = 0; k < n; ++k)
                sum += A(i, k) * B(k, j);
            C(i, j) = sum;
        }
    return C;
}

/// Compute r = b - A*x
template <typename T>
DenseMatrix<T> residual_vec(const DenseMatrix<T>& A, const DenseMatrix<T>& x,
                            const DenseMatrix<T>& b) {
    i64 m = A.rows(), n = A.cols(), nrhs = b.cols();
    auto r = b.clone();
    for (i64 i = 0; i < m; ++i)
        for (i64 j = 0; j < nrhs; ++j) {
            T sum = T(0);
            for (i64 k = 0; k < n; ++k)
                sum += A(i, k) * x(k, j);
            r(i, j) -= sum;
        }
    return r;
}

/// Frobenius norm as T
template <typename T>
T fnorm(const DenseMatrix<T>& M) {
    return static_cast<T>(M.frobenius_norm());
}

} // namespace ls_detail

// ============================================================================
// LeastSquaresSolver
// ============================================================================

template <typename T>
struct LeastSquaresSolver {

    /// Normal equations: A^T A x = A^T b (fast but less stable)
    static Result<LeastSquaresResult<T>> solve_normal_equations(
        const DenseMatrix<T>& A, const DenseMatrix<T>& b)
    {
        i64 m = A.rows(), n = A.cols();
        if (b.rows() != m)
            return Status::invalid_argument(
                "least_squares: b.rows()=" + std::to_string(b.rows())
                + " != A.rows()=" + std::to_string(m), "least_squares");

        // Form A^T * A (n x n) and A^T * b (n x nrhs)
        auto AtA = ls_detail::at_times_b(A, A);
        auto Atb = ls_detail::at_times_b(A, b);

        // Try Cholesky first (works if A^T A is SPD, i.e. A has full column rank)
        DenseMatrix<T> x;
        i64 rank_est = n;

        auto chol = CholeskyDecomposition<T>::compute(AtA);
        if (chol.ok()) {
            auto sol = chol.value().solve(Atb);
            if (!sol.ok())
                return sol.error();
            x = std::move(sol.value());
        } else {
            // Fall back to LU
            auto lu = LUDecomposition<T>::compute(AtA);
            if (!lu.ok())
                return Status::failed_precondition(
                    "least_squares normal equations: A^T*A is singular and "
                    "cannot be solved via Cholesky or LU", "least_squares");
            auto sol = lu.value().solve(Atb);
            if (!sol.ok())
                return sol.error();
            x = std::move(sol.value());
        }

        auto residuals = ls_detail::residual_vec(A, x, b);
        T res_norm = ls_detail::fnorm(residuals);

        LeastSquaresResult<T> result;
        result.x = std::move(x);
        result.residuals = std::move(residuals);
        result.residual_norm = res_norm;
        result.rank = rank_est;
        result.method = "normal_equations";
        return result;
    }

    /// QR-based: most common, good balance of speed and stability
    static Result<LeastSquaresResult<T>> solve_qr(
        const DenseMatrix<T>& A, const DenseMatrix<T>& b)
    {
        i64 m = A.rows(), n = A.cols();
        if (b.rows() != m)
            return Status::invalid_argument(
                "least_squares: b.rows()=" + std::to_string(b.rows())
                + " != A.rows()=" + std::to_string(m), "least_squares");
        if (m < n)
            return Status::invalid_argument(
                "least_squares QR: underdetermined system (m < n), use SVD instead",
                "least_squares");

        auto qr = QRDecomposition<T>::compute(A);
        if (!qr.ok())
            return qr.error();

        auto sol = qr.value().solve(b);
        if (!sol.ok())
            return sol.error();

        auto x = std::move(sol.value());
        auto residuals = ls_detail::residual_vec(A, x, b);
        T res_norm = ls_detail::fnorm(residuals);

        // Estimate rank from R diagonal
        auto R = qr.value().get_R();
        i64 k = (m < n) ? m : n;
        T max_diag = T(0);
        for (i64 i = 0; i < k; ++i) {
            T ad = std::abs(R(i, i));
            if (ad > max_diag) max_diag = ad;
        }
        T tol = static_cast<T>((m > n ? m : n)) * std::numeric_limits<T>::epsilon() * max_diag;
        i64 rank_est = 0;
        for (i64 i = 0; i < k; ++i)
            if (std::abs(R(i, i)) > tol) ++rank_est;

        LeastSquaresResult<T> result;
        result.x = std::move(x);
        result.residuals = std::move(residuals);
        result.residual_norm = res_norm;
        result.rank = rank_est;
        result.method = "qr";
        return result;
    }

    /// SVD-based: most stable, handles rank-deficient cases
    static Result<LeastSquaresResult<T>> solve_svd(
        const DenseMatrix<T>& A, const DenseMatrix<T>& b, T rcond = T(-1))
    {
        i64 m = A.rows(), n = A.cols();
        if (b.rows() != m)
            return Status::invalid_argument(
                "least_squares: b.rows()=" + std::to_string(b.rows())
                + " != A.rows()=" + std::to_string(m), "least_squares");

        auto svd = SVDDecomposition<T>::compute(A);
        if (!svd.ok())
            return svd.error();

        auto sol = svd.value().solve(b, rcond);
        if (!sol.ok())
            return sol.error();

        auto x = std::move(sol.value());
        auto residuals = ls_detail::residual_vec(A, x, b);
        T res_norm = ls_detail::fnorm(residuals);

        T tol_for_rank = rcond;
        if (tol_for_rank < T(0)) {
            i64 mx = (m > n) ? m : n;
            tol_for_rank = static_cast<T>(mx) * std::numeric_limits<T>::epsilon();
        }
        T sigma0 = svd.value().sigma.empty() ? T(1) : svd.value().sigma[0];

        LeastSquaresResult<T> result;
        result.x = std::move(x);
        result.residuals = std::move(residuals);
        result.residual_norm = res_norm;
        result.rank = svd.value().rank(tol_for_rank * sigma0);
        result.method = "svd";
        return result;
    }

    /// Auto-select best method based on matrix properties
    static Result<LeastSquaresResult<T>> solve(
        const DenseMatrix<T>& A, const DenseMatrix<T>& b)
    {
        i64 m = A.rows(), n = A.cols();
        if (b.rows() != m)
            return Status::invalid_argument(
                "least_squares: b.rows()=" + std::to_string(b.rows())
                + " != A.rows()=" + std::to_string(m), "least_squares");

        // Underdetermined: must use SVD
        if (m < n)
            return solve_svd(A, b);

        // For tall-skinny systems where speed matters, try normal equations
        if (m > 4 * n && n <= 64) {
            auto ne_result = solve_normal_equations(A, b);
            if (ne_result.ok())
                return ne_result;
        }

        // Default: QR
        auto qr_result = solve_qr(A, b);
        if (qr_result.ok())
            return qr_result;

        // Last resort: SVD (handles rank-deficient)
        return solve_svd(A, b);
    }
};

// ============================================================================
// Regularization
// ============================================================================

template <typename T>
struct Regularization {

    /// Tikhonov (Ridge) regularization: min ||Ax - b||^2 + lambda^2 ||x||^2
    /// Solved via normal equations: (A^T A + lambda^2 I) x = A^T b
    static Result<TikhonovResult<T>> tikhonov(
        const DenseMatrix<T>& A, const DenseMatrix<T>& b, T lambda)
    {
        i64 m = A.rows(), n = A.cols();
        if (b.rows() != m)
            return Status::invalid_argument(
                "tikhonov: b.rows()=" + std::to_string(b.rows())
                + " != A.rows()=" + std::to_string(m), "least_squares");
        if (lambda < T(0))
            return Status::invalid_argument(
                "tikhonov: lambda must be non-negative", "least_squares");

        // Form (A^T A + lambda^2 I)
        auto AtA = ls_detail::at_times_b(A, A);
        T lam2 = lambda * lambda;
        for (i64 i = 0; i < n; ++i)
            AtA(i, i) += lam2;

        auto Atb = ls_detail::at_times_b(A, b);

        // Solve via Cholesky (A^T A + lambda^2 I is always SPD for lambda > 0)
        auto chol = CholeskyDecomposition<T>::compute(AtA);
        DenseMatrix<T> x;
        if (chol.ok()) {
            auto sol = chol.value().solve(Atb);
            if (!sol.ok())
                return sol.error();
            x = std::move(sol.value());
        } else {
            // Fallback to LU if Cholesky fails (shouldn't happen for lambda > 0)
            auto lu = LUDecomposition<T>::compute(AtA);
            if (!lu.ok())
                return Status::failed_precondition(
                    "tikhonov: regularized system is singular", "least_squares");
            auto sol = lu.value().solve(Atb);
            if (!sol.ok())
                return sol.error();
            x = std::move(sol.value());
        }

        auto residuals = ls_detail::residual_vec(A, x, b);
        T res_norm = ls_detail::fnorm(residuals);
        T sol_norm = ls_detail::fnorm(x);

        TikhonovResult<T> result;
        result.x = std::move(x);
        result.residual_norm = res_norm;
        result.solution_norm = sol_norm;
        result.regularization_param = lambda;
        return result;
    }

    /// Tikhonov with general regularization matrix L:
    /// min ||Ax - b||^2 + lambda^2 ||Lx||^2
    /// Solved via (A^T A + lambda^2 L^T L) x = A^T b
    static Result<TikhonovResult<T>> tikhonov_general(
        const DenseMatrix<T>& A, const DenseMatrix<T>& b,
        const DenseMatrix<T>& L, T lambda)
    {
        i64 m = A.rows(), n = A.cols();
        if (b.rows() != m)
            return Status::invalid_argument(
                "tikhonov_general: b.rows()=" + std::to_string(b.rows())
                + " != A.rows()=" + std::to_string(m), "least_squares");
        if (L.cols() != n)
            return Status::invalid_argument(
                "tikhonov_general: L.cols()=" + std::to_string(L.cols())
                + " != A.cols()=" + std::to_string(n), "least_squares");
        if (lambda < T(0))
            return Status::invalid_argument(
                "tikhonov_general: lambda must be non-negative", "least_squares");

        // Form (A^T A + lambda^2 L^T L)
        auto AtA = ls_detail::at_times_b(A, A);
        auto LtL = ls_detail::at_times_b(L, L);
        T lam2 = lambda * lambda;
        for (i64 i = 0; i < n; ++i)
            for (i64 j = 0; j < n; ++j)
                AtA(i, j) += lam2 * LtL(i, j);

        auto Atb = ls_detail::at_times_b(A, b);

        auto chol = CholeskyDecomposition<T>::compute(AtA);
        DenseMatrix<T> x;
        if (chol.ok()) {
            auto sol = chol.value().solve(Atb);
            if (!sol.ok())
                return sol.error();
            x = std::move(sol.value());
        } else {
            auto lu = LUDecomposition<T>::compute(AtA);
            if (!lu.ok())
                return Status::failed_precondition(
                    "tikhonov_general: regularized system is singular", "least_squares");
            auto sol = lu.value().solve(Atb);
            if (!sol.ok())
                return sol.error();
            x = std::move(sol.value());
        }

        auto residuals = ls_detail::residual_vec(A, x, b);
        T res_norm = ls_detail::fnorm(residuals);
        T sol_norm = ls_detail::fnorm(x);

        TikhonovResult<T> result;
        result.x = std::move(x);
        result.residual_norm = res_norm;
        result.solution_norm = sol_norm;
        result.regularization_param = lambda;
        return result;
    }

    /// Truncated SVD: keep only the k largest singular values
    static Result<LeastSquaresResult<T>> truncated_svd(
        const DenseMatrix<T>& A, const DenseMatrix<T>& b, i64 k)
    {
        i64 m = A.rows(), n = A.cols();
        if (b.rows() != m)
            return Status::invalid_argument(
                "truncated_svd: b.rows()=" + std::to_string(b.rows())
                + " != A.rows()=" + std::to_string(m), "least_squares");

        i64 min_mn = (m < n) ? m : n;
        if (k <= 0 || k > min_mn)
            return Status::invalid_argument(
                "truncated_svd: k=" + std::to_string(k)
                + " out of range [1, " + std::to_string(min_mn) + "]", "least_squares");

        auto svd = SVDDecomposition<T>::compute(A);
        if (!svd.ok())
            return svd.error();

        const auto& sv = svd.value();
        i64 nrhs = b.cols();
        i64 nsv = static_cast<i64>(sv.sigma.size());

        // x = V * S_k^{-1} * U_k^T * b
        // Step 1: c = U^T * b  (nsv x nrhs)
        auto c = DenseMatrix<T>::zeros(nsv, nrhs);
        for (i64 i = 0; i < nsv; ++i)
            for (i64 j = 0; j < nrhs; ++j)
                for (i64 r = 0; r < sv.U.rows(); ++r)
                    c(i, j) += sv.U(r, i) * b(r, j);

        // Step 2: scale by 1/sigma for first k components, zero the rest
        for (i64 i = 0; i < nsv; ++i) {
            T scale = T(0);
            if (i < k && sv.sigma[static_cast<size_t>(i)] > std::numeric_limits<T>::min())
                scale = T(1) / sv.sigma[static_cast<size_t>(i)];
            for (i64 j = 0; j < nrhs; ++j)
                c(i, j) *= scale;
        }

        // Step 3: x = Vt^T * c
        auto x = DenseMatrix<T>::zeros(n, nrhs);
        for (i64 i = 0; i < n; ++i)
            for (i64 j = 0; j < nrhs; ++j)
                for (i64 r = 0; r < nsv; ++r)
                    x(i, j) += sv.Vt(r, i) * c(r, j);

        auto residuals = ls_detail::residual_vec(A, x, b);
        T res_norm = ls_detail::fnorm(residuals);

        LeastSquaresResult<T> result;
        result.x = std::move(x);
        result.residuals = std::move(residuals);
        result.residual_norm = res_norm;
        result.rank = k;
        result.method = "truncated_svd(k=" + std::to_string(k) + ")";
        return result;
    }

    /// L-curve method: find optimal lambda for Tikhonov regularization.
    /// Evaluates Tikhonov for logarithmically spaced lambdas and finds the
    /// corner of the L-curve using maximum discrete Menger curvature.
    static Result<T> l_curve_optimal_lambda(
        const DenseMatrix<T>& A, const DenseMatrix<T>& b,
        T lambda_min = T(1e-10), T lambda_max = T(1e2), i64 num_points = 50)
    {
        i64 m = A.rows(), n = A.cols();
        if (b.rows() != m)
            return Status::invalid_argument(
                "l_curve: b.rows()=" + std::to_string(b.rows())
                + " != A.rows()=" + std::to_string(m), "least_squares");
        if (num_points < 3)
            return Status::invalid_argument("l_curve: need at least 3 points", "least_squares");
        if (lambda_min <= T(0) || lambda_max <= lambda_min)
            return Status::invalid_argument("l_curve: invalid lambda range", "least_squares");

        T log_min = std::log(lambda_min);
        T log_max = std::log(lambda_max);
        T step = (log_max - log_min) / static_cast<T>(num_points - 1);

        std::vector<T> lambdas(static_cast<size_t>(num_points));
        std::vector<T> log_res(static_cast<size_t>(num_points));
        std::vector<T> log_sol(static_cast<size_t>(num_points));

        for (i64 i = 0; i < num_points; ++i) {
            T lam = std::exp(log_min + step * static_cast<T>(i));
            lambdas[static_cast<size_t>(i)] = lam;

            auto tik = tikhonov(A, b, lam);
            if (!tik.ok())
                return tik.error();

            T rn = tik.value().residual_norm;
            T sn = tik.value().solution_norm;
            if (rn < std::numeric_limits<T>::min()) rn = std::numeric_limits<T>::min();
            if (sn < std::numeric_limits<T>::min()) sn = std::numeric_limits<T>::min();
            log_res[static_cast<size_t>(i)] = std::log(rn);
            log_sol[static_cast<size_t>(i)] = std::log(sn);
        }

        // Find corner via maximum discrete Menger curvature
        T max_curvature = T(-1);
        i64 best_idx = num_points / 2;

        for (i64 i = 1; i < num_points - 1; ++i) {
            size_t i0 = static_cast<size_t>(i - 1);
            size_t i1 = static_cast<size_t>(i);
            size_t i2 = static_cast<size_t>(i + 1);

            T x1 = log_res[i0], y1 = log_sol[i0];
            T x2 = log_res[i1], y2 = log_sol[i1];
            T x3 = log_res[i2], y3 = log_sol[i2];

            T cross_val = (x2 - x1) * (y3 - y1) - (x3 - x1) * (y2 - y1);

            T d12 = std::sqrt((x2-x1)*(x2-x1) + (y2-y1)*(y2-y1));
            T d13 = std::sqrt((x3-x1)*(x3-x1) + (y3-y1)*(y3-y1));
            T d23 = std::sqrt((x3-x2)*(x3-x2) + (y3-y2)*(y3-y2));

            T denom = d12 * d13 * d23;
            if (denom < std::numeric_limits<T>::min())
                continue;

            T kappa = T(2) * std::abs(cross_val) / denom;

            if (kappa > max_curvature) {
                max_curvature = kappa;
                best_idx = i;
            }
        }

        return lambdas[static_cast<size_t>(best_idx)];
    }

    /// Generalized Cross-Validation (GCV) for optimal lambda.
    /// Minimizes V(lambda) = (1/m)||A x_lambda - b||^2 / ((1/m) trace(I - H))^2
    /// where H = A (A^T A + lambda^2 I)^{-1} A^T.
    /// Uses golden section search over log-spaced lambda range with SVD.
    static Result<T> gcv_optimal_lambda(
        const DenseMatrix<T>& A, const DenseMatrix<T>& b,
        T lambda_min = T(1e-10), T lambda_max = T(1e2), i64 num_points = 50)
    {
        i64 m = A.rows(), n = A.cols();
        if (b.rows() != m)
            return Status::invalid_argument(
                "gcv: b.rows()=" + std::to_string(b.rows())
                + " != A.rows()=" + std::to_string(m), "least_squares");
        if (lambda_min <= T(0) || lambda_max <= lambda_min)
            return Status::invalid_argument("gcv: invalid lambda range", "least_squares");

        // Pre-compute SVD of A for efficient GCV evaluation
        auto svd = SVDDecomposition<T>::compute(A);
        if (!svd.ok())
            return svd.error();

        const auto& sv = svd.value();
        i64 nsv = static_cast<i64>(sv.sigma.size());
        i64 nrhs = b.cols();

        // Compute U^T * b
        auto Utb = DenseMatrix<T>::zeros(nsv, nrhs);
        for (i64 i = 0; i < nsv; ++i)
            for (i64 j = 0; j < nrhs; ++j)
                for (i64 r = 0; r < sv.U.rows(); ++r)
                    Utb(i, j) += sv.U(r, i) * b(r, j);

        // ||b||^2 - ||U^T b||^2 = component of b in null space of A
        T b_norm_sq = T(0);
        for (i64 i = 0; i < m; ++i)
            for (i64 j = 0; j < nrhs; ++j)
                b_norm_sq += b(i, j) * b(i, j);

        T utb_norm_sq = T(0);
        for (i64 i = 0; i < nsv; ++i)
            for (i64 j = 0; j < nrhs; ++j)
                utb_norm_sq += Utb(i, j) * Utb(i, j);

        T null_component = b_norm_sq - utb_norm_sq;

        // GCV function using SVD decomposition
        auto gcv_func = [&](T lam) -> T {
            T lam2 = lam * lam;
            T numerator = null_component;
            T trace_sum = T(0);

            for (i64 i = 0; i < nsv; ++i) {
                T si = sv.sigma[static_cast<size_t>(i)];
                T si2 = si * si;
                T one_minus_filter = lam2 / (si2 + lam2);
                for (i64 j = 0; j < nrhs; ++j) {
                    T utbij = Utb(i, j);
                    numerator += one_minus_filter * one_minus_filter * utbij * utbij;
                }
                trace_sum += si2 / (si2 + lam2);
            }

            T dof = static_cast<T>(m) - trace_sum;
            if (std::abs(dof) < std::numeric_limits<T>::min())
                return std::numeric_limits<T>::max();

            T fm = static_cast<T>(m);
            return (numerator / fm) / ((dof / fm) * (dof / fm));
        };

        // Golden section search in log-space
        T log_a = std::log(lambda_min);
        T log_b_val = std::log(lambda_max);
        const T gr = (std::sqrt(T(5)) - T(1)) / T(2);
        T tol = (log_b_val - log_a) / static_cast<T>(num_points > 0 ? num_points : 50);

        T log_c = log_b_val - gr * (log_b_val - log_a);
        T log_d = log_a + gr * (log_b_val - log_a);

        i64 max_iter = num_points * 2;
        for (i64 iter = 0; iter < max_iter; ++iter) {
            if (std::abs(log_b_val - log_a) < tol)
                break;

            T fc = gcv_func(std::exp(log_c));
            T fd = gcv_func(std::exp(log_d));

            if (fc < fd) {
                log_b_val = log_d;
                log_d = log_c;
                log_c = log_b_val - gr * (log_b_val - log_a);
            } else {
                log_a = log_c;
                log_c = log_d;
                log_d = log_a + gr * (log_b_val - log_a);
            }
        }

        return std::exp((log_a + log_b_val) / T(2));
    }
};

// ============================================================================
// ResidualDiagnostics
// ============================================================================

template <typename T>
struct ResidualDiagnostics {

    /// Compute residual vector r = b - A*x
    static DenseMatrix<T> compute_residual(
        const DenseMatrix<T>& A, const DenseMatrix<T>& x, const DenseMatrix<T>& b)
    {
        return ls_detail::residual_vec(A, x, b);
    }

    /// Relative residual ||b - Ax|| / ||b||
    static T relative_residual(
        const DenseMatrix<T>& A, const DenseMatrix<T>& x, const DenseMatrix<T>& b)
    {
        auto r = ls_detail::residual_vec(A, x, b);
        T r_norm = ls_detail::fnorm(r);
        T b_norm = ls_detail::fnorm(b);
        if (b_norm < std::numeric_limits<T>::min())
            return r_norm;
        return r_norm / b_norm;
    }

    /// Coefficient of determination R^2
    /// R^2 = 1 - SS_res / SS_tot
    /// where SS_res = sum(b_actual - b_predicted)^2
    ///       SS_tot = sum(b_actual - mean(b_actual))^2
    static T r_squared(const DenseMatrix<T>& b_actual, const DenseMatrix<T>& b_predicted)
    {
        i64 m = b_actual.rows();
        i64 nrhs = b_actual.cols();

        T ss_res = T(0);
        T ss_tot = T(0);

        for (i64 j = 0; j < nrhs; ++j) {
            // Compute mean of b_actual column j
            T mean_val = T(0);
            for (i64 i = 0; i < m; ++i)
                mean_val += b_actual(i, j);
            mean_val /= static_cast<T>(m);

            for (i64 i = 0; i < m; ++i) {
                T diff_res = b_actual(i, j) - b_predicted(i, j);
                ss_res += diff_res * diff_res;
                T diff_tot = b_actual(i, j) - mean_val;
                ss_tot += diff_tot * diff_tot;
            }
        }

        if (ss_tot < std::numeric_limits<T>::min())
            return T(1); // perfect fit if no variance
        return T(1) - ss_res / ss_tot;
    }

    /// Effective degrees of freedom for Tikhonov-regularized solution.
    /// dof_eff = trace(H) = sum_i sigma_i^2 / (sigma_i^2 + lambda^2)
    /// where H = A (A^T A + lambda^2 I)^{-1} A^T is the hat matrix.
    static T effective_dof(const DenseMatrix<T>& A, T lambda)
    {
        auto svd = SVDDecomposition<T>::compute(A);
        if (!svd.ok())
            return T(0);

        const auto& sv = svd.value();
        T lam2 = lambda * lambda;
        T dof = T(0);
        for (size_t i = 0; i < sv.sigma.size(); ++i) {
            T si = sv.sigma[i];
            T si2 = si * si;
            dof += si2 / (si2 + lam2);
        }
        return dof;
    }

    /// Generate a diagnostic report string
    static std::string diagnostic_report(
        const DenseMatrix<T>& A, const DenseMatrix<T>& x, const DenseMatrix<T>& b)
    {
        auto r = ls_detail::residual_vec(A, x, b);
        T r_norm = ls_detail::fnorm(r);
        T b_norm = ls_detail::fnorm(b);
        T rel_res = (b_norm > std::numeric_limits<T>::min()) ? r_norm / b_norm : r_norm;

        // Compute predicted b for R^2
        i64 m = A.rows(), n = A.cols(), nrhs = b.cols();
        auto b_pred = DenseMatrix<T>::zeros(m, nrhs);
        for (i64 i = 0; i < m; ++i)
            for (i64 j = 0; j < nrhs; ++j) {
                T sum = T(0);
                for (i64 k = 0; k < n; ++k)
                    sum += A(i, k) * x(k, j);
                b_pred(i, j) = sum;
            }
        T r2 = r_squared(b, b_pred);

        // Estimate rank via SVD
        auto svd = SVDDecomposition<T>::compute(A);
        i64 rank_est = 0;
        T cond_est = T(0);
        if (svd.ok()) {
            rank_est = svd.value().rank();
            const auto& sig = svd.value().sigma;
            if (!sig.empty() && sig.back() > std::numeric_limits<T>::min())
                cond_est = sig.front() / sig.back();
            else
                cond_est = std::numeric_limits<T>::max();
        }

        std::ostringstream os;
        os << "=== Least Squares Diagnostic Report ===\n";
        os << "System: " << m << " x " << n;
        if (nrhs > 1) os << " (" << nrhs << " RHS)";
        os << "\n";
        os << "Numerical rank:     " << rank_est << "\n";
        os << "Condition number:   " << cond_est << "\n";
        os << "Residual norm:      " << r_norm << "\n";
        os << "Relative residual:  " << rel_res << "\n";
        os << "R-squared:          " << r2 << "\n";
        os << "Solution norm:      " << ls_detail::fnorm(x) << "\n";

        if (rank_est < n)
            os << "WARNING: Matrix appears rank-deficient (rank " << rank_est
               << " < " << n << "). Consider regularization.\n";
        if (cond_est > T(1e10))
            os << "WARNING: Ill-conditioned system (cond ~ " << cond_est
               << "). Results may be inaccurate.\n";

        os << "=======================================\n";
        return os.str();
    }
};

} // namespace hola::algo
