// hola/algo/matrix_functions.h - Matrix functions and exponential operators
// 专题14: 矩阵函数与指数算子
#pragma once

#include "hola/algo/dense_matrix.h"
#include "hola/algo/decomposition.h"
#include "hola/algo/eigensolvers.h"
#include "hola/algo/dense_blas.h"
#include "hola/algo/types.h"
#include "hola/core/status.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace hola::algo {

// Forward declarations (needed for cross-references between matrix function structs)
template<typename T> struct MatrixExp;
template<typename T> struct MatrixLog;
template<typename T> struct MatrixSqrt;
template<typename T> struct MatrixPow;
template<typename T> struct MatrixTrig;
template<typename T> struct MatrixSign;
template<typename T> struct FrechetDerivative;

// ============================================================================
// Internal helpers for matrix functions
// ============================================================================

namespace matfunc_detail {

template<typename T>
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

template<typename T>
DenseMatrix<T> mat_add(const DenseMatrix<T>& A, const DenseMatrix<T>& B) {
    i64 m = A.rows(), n = A.cols();
    auto C = DenseMatrix<T>::zeros(m, n);
    for (i64 i = 0; i < m; ++i)
        for (i64 j = 0; j < n; ++j)
            C(i, j) = A(i, j) + B(i, j);
    return C;
}

template<typename T>
DenseMatrix<T> mat_sub(const DenseMatrix<T>& A, const DenseMatrix<T>& B) {
    i64 m = A.rows(), n = A.cols();
    auto C = DenseMatrix<T>::zeros(m, n);
    for (i64 i = 0; i < m; ++i)
        for (i64 j = 0; j < n; ++j)
            C(i, j) = A(i, j) - B(i, j);
    return C;
}

template<typename T>
DenseMatrix<T> mat_scale(const DenseMatrix<T>& A, T s) {
    i64 m = A.rows(), n = A.cols();
    auto C = DenseMatrix<T>::zeros(m, n);
    for (i64 i = 0; i < m; ++i)
        for (i64 j = 0; j < n; ++j)
            C(i, j) = A(i, j) * s;
    return C;
}

template<typename T>
T mat_norm1(const DenseMatrix<T>& A) {
    i64 m = A.rows(), n = A.cols();
    T max_col = T(0);
    for (i64 j = 0; j < n; ++j) {
        T col_sum = T(0);
        for (i64 i = 0; i < m; ++i)
            col_sum += std::abs(A(i, j));
        if (col_sum > max_col) max_col = col_sum;
    }
    return max_col;
}

template<typename T>
Result<DenseMatrix<T>> mat_solve(const DenseMatrix<T>& A, const DenseMatrix<T>& B) {
    auto lu_res = LUDecomposition<T>::compute(A);
    if (!lu_res.ok()) return lu_res.error();
    return lu_res.value().solve(B);
}

template<typename T>
Result<DenseMatrix<T>> mat_inverse(const DenseMatrix<T>& A) {
    auto lu_res = LUDecomposition<T>::compute(A);
    if (!lu_res.ok()) return lu_res.error();
    return lu_res.value().inverse();
}

} // namespace matfunc_detail

// ============================================================================
// MatrixExp - Matrix Exponential
// ============================================================================

template<typename T>
struct MatrixExp {

    // Pade(13,13) approximation with scaling and squaring - the gold standard
    static Result<DenseMatrix<T>> compute(const DenseMatrix<T>& A) {
        if (!A.is_square())
            return Status::invalid_argument("MatrixExp: requires square matrix", "matrix_functions");
        i64 n = A.rows();
        if (n == 0)
            return Status::invalid_argument("MatrixExp: empty matrix", "matrix_functions");

        // Pade(13,13) coefficients b_0 .. b_13
        static const f64 pade_coeff[14] = {
            64764752532480000.0,
            32382376266240000.0,
            7771770303897600.0,
            1187353796428800.0,
            129060195264000.0,
            10559470521600.0,
            670442572800.0,
            33522128640.0,
            1323241920.0,
            40840800.0,
            960960.0,
            16380.0,
            182.0,
            1.0
        };

        // Pade threshold theta_13 for double precision (Higham 2005)
        static const f64 theta_13 = 5.371920351148152;

        T norm1 = matfunc_detail::mat_norm1(A);

        // Determine scaling parameter s = max(0, ceil(log2(||A||_1 / theta_13)))
        i64 s = 0;
        if (static_cast<f64>(norm1) > theta_13) {
            f64 s_f = std::ceil(std::log2(static_cast<f64>(norm1) / theta_13));
            s = static_cast<i64>(s_f);
            if (s < 0) s = 0;
        }

        // Scale: B = A / 2^s
        T scale_factor = T(1);
        for (i64 i = 0; i < s; ++i) scale_factor *= T(2);
        auto B = (s > 0) ? matfunc_detail::mat_scale(A, T(1) / scale_factor) : A.clone();

        // Compute powers of B
        auto B2 = matfunc_detail::mat_mul(B, B);
        auto B4 = matfunc_detail::mat_mul(B2, B2);
        auto B6 = matfunc_detail::mat_mul(B2, B4);

        auto I = DenseMatrix<T>::identity(n);

        T b0  = static_cast<T>(pade_coeff[0]);
        T b1  = static_cast<T>(pade_coeff[1]);
        T b2  = static_cast<T>(pade_coeff[2]);
        T b3  = static_cast<T>(pade_coeff[3]);
        T b4  = static_cast<T>(pade_coeff[4]);
        T b5  = static_cast<T>(pade_coeff[5]);
        T b6  = static_cast<T>(pade_coeff[6]);
        T b7  = static_cast<T>(pade_coeff[7]);
        T b8  = static_cast<T>(pade_coeff[8]);
        T b9  = static_cast<T>(pade_coeff[9]);
        T b10 = static_cast<T>(pade_coeff[10]);
        T b11 = static_cast<T>(pade_coeff[11]);
        T b12 = static_cast<T>(pade_coeff[12]);
        T b13 = static_cast<T>(pade_coeff[13]);

        // U = B * (B6*(b13*B6 + b11*B4 + b9*B2) + b7*B6 + b5*B4 + b3*B2 + b1*I)
        auto inner_U = matfunc_detail::mat_add(
            matfunc_detail::mat_add(
                matfunc_detail::mat_scale(B6, b13),
                matfunc_detail::mat_scale(B4, b11)),
            matfunc_detail::mat_scale(B2, b9));

        auto U_part = matfunc_detail::mat_add(
            matfunc_detail::mat_add(
                matfunc_detail::mat_add(
                    matfunc_detail::mat_add(
                        matfunc_detail::mat_mul(B6, inner_U),
                        matfunc_detail::mat_scale(B6, b7)),
                    matfunc_detail::mat_scale(B4, b5)),
                matfunc_detail::mat_scale(B2, b3)),
            matfunc_detail::mat_scale(I, b1));

        auto U = matfunc_detail::mat_mul(B, U_part);

        // V = B6*(b12*B6 + b10*B4 + b8*B2) + b6*B6 + b4*B4 + b2*B2 + b0*I
        auto inner_V = matfunc_detail::mat_add(
            matfunc_detail::mat_add(
                matfunc_detail::mat_scale(B6, b12),
                matfunc_detail::mat_scale(B4, b10)),
            matfunc_detail::mat_scale(B2, b8));

        auto V = matfunc_detail::mat_add(
            matfunc_detail::mat_add(
                matfunc_detail::mat_add(
                    matfunc_detail::mat_add(
                        matfunc_detail::mat_mul(B6, inner_V),
                        matfunc_detail::mat_scale(B6, b6)),
                    matfunc_detail::mat_scale(B4, b4)),
                matfunc_detail::mat_scale(B2, b2)),
            matfunc_detail::mat_scale(I, b0));

        // r_m(B) = (V + U) * (V - U)^{-1}
        auto VpU = matfunc_detail::mat_add(V, U);
        auto VmU = matfunc_detail::mat_sub(V, U);

        // Solve (V - U) * R = (V + U)
        auto solve_res = matfunc_detail::mat_solve(VmU, VpU);
        if (!solve_res.ok())
            return solve_res.error();
        auto R = std::move(solve_res.value());

        // Squaring phase: R = R^{2^s}
        for (i64 i = 0; i < s; ++i)
            R = matfunc_detail::mat_mul(R, R);

        return R;
    }

    // Taylor series expansion (for comparison/education)
    static Result<DenseMatrix<T>> taylor(const DenseMatrix<T>& A, i64 terms = 20) {
        if (!A.is_square())
            return Status::invalid_argument("MatrixExp::taylor: requires square matrix", "matrix_functions");
        i64 n = A.rows();
        if (n == 0)
            return Status::invalid_argument("MatrixExp::taylor: empty matrix", "matrix_functions");

        auto result = DenseMatrix<T>::identity(n);
        auto term = DenseMatrix<T>::identity(n);

        for (i64 k = 1; k < terms; ++k) {
            term = matfunc_detail::mat_mul(term, A);
            term = matfunc_detail::mat_scale(term, T(1) / static_cast<T>(k));
            result = matfunc_detail::mat_add(result, term);
        }
        return result;
    }

    // exp(t*A) for parameter t (useful for ODEs)
    static Result<DenseMatrix<T>> compute_scaled(const DenseMatrix<T>& A, T t) {
        auto tA = matfunc_detail::mat_scale(A, t);
        return compute(tA);
    }

    // Action of matrix exponential on vector: exp(A)*v without forming exp(A)
    // Uses Krylov subspace method (Arnoldi iteration)
    static Result<DenseMatrix<T>> action(const DenseMatrix<T>& A, const DenseMatrix<T>& v,
                                          i64 krylov_dim = 30) {
        if (!A.is_square())
            return Status::invalid_argument("MatrixExp::action: A must be square", "matrix_functions");
        i64 n = A.rows();
        if (v.rows() != n || v.cols() != 1)
            return Status::invalid_argument("MatrixExp::action: v must be n x 1", "matrix_functions");
        if (n == 0)
            return Status::invalid_argument("MatrixExp::action: empty matrix", "matrix_functions");

        i64 m = krylov_dim;
        if (m > n) m = n;
        if (m < 1) m = 1;

        // Arnoldi iteration: build orthonormal basis V_m and upper Hessenberg H_m
        std::vector<DenseMatrix<T>> V_cols(static_cast<size_t>(m + 1));
        auto H = DenseMatrix<T>::zeros(m + 1, m);

        T beta = T(0);
        for (i64 i = 0; i < n; ++i) beta += v(i, 0) * v(i, 0);
        beta = std::sqrt(beta);

        if (beta < std::numeric_limits<T>::min())
            return DenseMatrix<T>::zeros(n, 1);

        V_cols[0] = DenseMatrix<T>::zeros(n, 1);
        for (i64 i = 0; i < n; ++i)
            V_cols[0](i, 0) = v(i, 0) / beta;

        i64 actual_m = m;
        for (i64 j = 0; j < m; ++j) {
            // w = A * v_j
            auto w = DenseMatrix<T>::zeros(n, 1);
            for (i64 i = 0; i < n; ++i) {
                T s = T(0);
                for (i64 k = 0; k < n; ++k)
                    s += A(i, k) * V_cols[static_cast<size_t>(j)](k, 0);
                w(i, 0) = s;
            }

            // Modified Gram-Schmidt
            for (i64 i = 0; i <= j; ++i) {
                T h_ij = T(0);
                for (i64 r = 0; r < n; ++r)
                    h_ij += V_cols[static_cast<size_t>(i)](r, 0) * w(r, 0);
                H(i, j) = h_ij;
                for (i64 r = 0; r < n; ++r)
                    w(r, 0) -= h_ij * V_cols[static_cast<size_t>(i)](r, 0);
            }

            // Reorthogonalization pass
            for (i64 i = 0; i <= j; ++i) {
                T corr = T(0);
                for (i64 r = 0; r < n; ++r)
                    corr += V_cols[static_cast<size_t>(i)](r, 0) * w(r, 0);
                H(i, j) += corr;
                for (i64 r = 0; r < n; ++r)
                    w(r, 0) -= corr * V_cols[static_cast<size_t>(i)](r, 0);
            }

            T h_next = T(0);
            for (i64 r = 0; r < n; ++r) h_next += w(r, 0) * w(r, 0);
            h_next = std::sqrt(h_next);
            H(j + 1, j) = h_next;

            if (h_next < std::numeric_limits<T>::epsilon() * matfunc_detail::mat_norm1(A)) {
                actual_m = j + 1;
                break;
            }

            V_cols[static_cast<size_t>(j + 1)] = DenseMatrix<T>::zeros(n, 1);
            for (i64 r = 0; r < n; ++r)
                V_cols[static_cast<size_t>(j + 1)](r, 0) = w(r, 0) / h_next;
        }

        // Compute exp(H_m) on the small Hessenberg matrix
        auto Hm = DenseMatrix<T>::zeros(actual_m, actual_m);
        for (i64 i = 0; i < actual_m; ++i)
            for (i64 j = 0; j < actual_m; ++j)
                Hm(i, j) = H(i, j);

        auto expHm_res = compute(Hm);
        if (!expHm_res.ok()) return expHm_res.error();
        auto& expHm = expHm_res.value();

        // result = beta * V_m * exp(H_m) * e_1
        auto result = DenseMatrix<T>::zeros(n, 1);
        for (i64 i = 0; i < n; ++i) {
            T s = T(0);
            for (i64 j = 0; j < actual_m; ++j)
                s += V_cols[static_cast<size_t>(j)](i, 0) * expHm(j, 0);
            result(i, 0) = beta * s;
        }

        return result;
    }
};

// ============================================================================
// MatrixLog - Matrix Logarithm
// ============================================================================

template<typename T>
struct MatrixLog {

    // Inverse scaling and squaring with Pade approximation
    static Result<DenseMatrix<T>> compute(const DenseMatrix<T>& A) {
        if (!A.is_square())
            return Status::invalid_argument("MatrixLog: requires square matrix", "matrix_functions");
        i64 n = A.rows();
        if (n == 0)
            return Status::invalid_argument("MatrixLog: empty matrix", "matrix_functions");

        // Step 1: Repeated square roots to bring A close to I
        // Compute A^{1/2^s} until ||A^{1/2^s} - I|| < 0.5
        auto X = A.clone();
        i64 s = 0;
        const i64 max_sqrt_iter = 64;

        auto I = DenseMatrix<T>::identity(n);
        while (s < max_sqrt_iter) {
            auto diff = matfunc_detail::mat_sub(X, I);
            T diff_norm = matfunc_detail::mat_norm1(diff);
            if (diff_norm < T(0.5)) break;
            // X = sqrt(X) via Denman-Beavers
            auto sqrt_res = MatrixSqrt<T>::compute(X, 50, static_cast<T>(1e-14));
            if (!sqrt_res.ok()) return sqrt_res.error();
            X = std::move(sqrt_res.value());
            ++s;
        }

        // Step 2: Pade approximation of log(I + Y) where Y = X - I
        // Using the [m/m] Pade approximant for log(1+x)
        // For small Y, use the diagonal Pade approximant of degree 8
        auto Y = matfunc_detail::mat_sub(X, I);

        // Pade(8,8) for log(1+x): compute via partial fractions
        // log(I + Y) ~ Y * p(Y) / q(Y)
        // We use the iterative approach: Horner evaluation
        // Coefficients for [7/7] Pade of log(1+x)/x:
        // Numerator: sum c_k * x^k, Denominator: sum d_k * x^k
        // Simpler: use the identity log(I+Y) = 2*atanh(Y*(2I+Y)^{-1}) when ||Y||<1
        // atanh(Z) ~ Z + Z^3/3 + Z^5/5 + ... but Pade is better
        // Use: log(I+Y) via the Gregory series with Pade acceleration

        // Practical approach: direct Pade approximation
        // log(I+Y) = Y - Y^2/2 + Y^3/3 - ... (Taylor)
        // Better: use [m/m] Pade. For m=7:
        // We compute via the continued fraction / partial fraction form.
        // Use the identity: log(I+Y) = integral_0^1 (I + t*Y)^{-1} * Y dt
        // Approximate with Gauss-Legendre quadrature on [0,1]

        // 8-point Gauss-Legendre nodes and weights on [0,1]
        static const f64 gl_nodes[8] = {
            0.01985507175123188, 0.10166676129318664,
            0.23723379504183550, 0.40828267875217510,
            0.59171732124782490, 0.76276620495816450,
            0.89833323870681340, 0.98014492824876810
        };
        static const f64 gl_weights[8] = {
            0.05061426814518813, 0.11119051722668724,
            0.15685332293894364, 0.18134189168918100,
            0.18134189168918100, 0.15685332293894364,
            0.11119051722668724, 0.05061426814518813
        };

        // log(I+Y) = integral_0^1 Y*(I + t*Y)^{-1} dt
        auto result = DenseMatrix<T>::zeros(n, n);
        for (i64 k = 0; k < 8; ++k) {
            T t_k = static_cast<T>(gl_nodes[k]);
            T w_k = static_cast<T>(gl_weights[k]);
            // M = I + t_k * Y
            auto M = matfunc_detail::mat_add(I, matfunc_detail::mat_scale(Y, t_k));
            // Solve M * Z = Y  =>  Z = M^{-1} * Y
            auto solve_res = matfunc_detail::mat_solve(M, Y);
            if (!solve_res.ok()) return solve_res.error();
            result = matfunc_detail::mat_add(result, matfunc_detail::mat_scale(solve_res.value(), w_k));
        }

        // Step 3: Scale back: log(A) = 2^s * log(A^{1/2^s})
        T scale = T(1);
        for (i64 i = 0; i < s; ++i) scale *= T(2);
        if (s > 0)
            result = matfunc_detail::mat_scale(result, scale);

        return result;
    }

    // For SPD matrices: use eigendecomposition
    static Result<DenseMatrix<T>> compute_spd(const DenseMatrix<T>& A) {
        if (!A.is_square())
            return Status::invalid_argument("MatrixLog::compute_spd: requires square matrix", "matrix_functions");
        i64 n = A.rows();
        if (n == 0)
            return Status::invalid_argument("MatrixLog::compute_spd: empty matrix", "matrix_functions");

        // A = Q * D * Q^T  =>  log(A) = Q * log(D) * Q^T
        auto eig_res = SymmetricEigenDecomposition<T>::compute(A);
        if (!eig_res.ok()) return eig_res.error();
        auto& eig = eig_res.value();

        // Check all eigenvalues are positive
        for (i64 i = 0; i < n; ++i) {
            if (eig.eigenvalues[static_cast<size_t>(i)] <= T(0))
                return Status::failed_precondition("MatrixLog::compute_spd: matrix has non-positive eigenvalue", "matrix_functions");
        }

        // log(D)
        auto logD = DenseMatrix<T>::zeros(n, n);
        for (i64 i = 0; i < n; ++i)
            logD(i, i) = std::log(eig.eigenvalues[static_cast<size_t>(i)]);

        // Q * logD * Q^T
        auto tmp = matfunc_detail::mat_mul(eig.eigenvectors, logD);
        return matfunc_detail::mat_mul(tmp, eig.eigenvectors.transpose());
    }
};

// ============================================================================
// MatrixSqrt - Matrix Square Root
// ============================================================================

template<typename T>
struct MatrixSqrt {

    // Denman-Beavers iteration
    // Y_{k+1} = (Y_k + Z_k^{-1}) / 2
    // Z_{k+1} = (Z_k + Y_k^{-1}) / 2
    // Converges: Y -> A^{1/2}, Z -> A^{-1/2}
    static Result<DenseMatrix<T>> compute(const DenseMatrix<T>& A, i64 max_iter = 50, T tol = T(1e-12)) {
        if (!A.is_square())
            return Status::invalid_argument("MatrixSqrt: requires square matrix", "matrix_functions");
        i64 n = A.rows();
        if (n == 0)
            return Status::invalid_argument("MatrixSqrt: empty matrix", "matrix_functions");

        auto Y = A.clone();
        auto Z = DenseMatrix<T>::identity(n);
        auto I = DenseMatrix<T>::identity(n);

        for (i64 iter = 0; iter < max_iter; ++iter) {
            // Z_inv = Z^{-1}
            auto Z_inv_res = matfunc_detail::mat_inverse(Z);
            if (!Z_inv_res.ok()) return Z_inv_res.error();

            // Y_inv = Y^{-1}
            auto Y_inv_res = matfunc_detail::mat_inverse(Y);
            if (!Y_inv_res.ok()) return Y_inv_res.error();

            auto Y_new = matfunc_detail::mat_scale(matfunc_detail::mat_add(Y, Z_inv_res.value()), T(0.5));
            auto Z_new = matfunc_detail::mat_scale(matfunc_detail::mat_add(Z, Y_inv_res.value()), T(0.5));

            // Check convergence: ||Y_new - Y|| / ||Y_new||
            auto diff = matfunc_detail::mat_sub(Y_new, Y);
            T diff_norm = matfunc_detail::mat_norm1(diff);
            T y_norm = matfunc_detail::mat_norm1(Y_new);
            if (y_norm > T(0) && diff_norm / y_norm < tol) {
                return Y_new;
            }

            Y = std::move(Y_new);
            Z = std::move(Z_new);
        }

        return Y;  // Return best approximation even if not fully converged
    }

    // For SPD matrices: use eigendecomposition
    // A = Q * D * Q^T  =>  sqrt(A) = Q * sqrt(D) * Q^T
    static Result<DenseMatrix<T>> compute_spd(const DenseMatrix<T>& A) {
        if (!A.is_square())
            return Status::invalid_argument("MatrixSqrt::compute_spd: requires square matrix", "matrix_functions");
        i64 n = A.rows();
        if (n == 0)
            return Status::invalid_argument("MatrixSqrt::compute_spd: empty matrix", "matrix_functions");

        auto eig_res = SymmetricEigenDecomposition<T>::compute(A);
        if (!eig_res.ok()) return eig_res.error();
        auto& eig = eig_res.value();

        for (i64 i = 0; i < n; ++i) {
            if (eig.eigenvalues[static_cast<size_t>(i)] < T(0))
                return Status::failed_precondition("MatrixSqrt::compute_spd: negative eigenvalue", "matrix_functions");
        }

        auto sqrtD = DenseMatrix<T>::zeros(n, n);
        for (i64 i = 0; i < n; ++i)
            sqrtD(i, i) = std::sqrt(eig.eigenvalues[static_cast<size_t>(i)]);

        auto tmp = matfunc_detail::mat_mul(eig.eigenvectors, sqrtD);
        return matfunc_detail::mat_mul(tmp, eig.eigenvectors.transpose());
    }

    // Principal p-th root: A^{1/p}
    // Uses coupled Newton iteration for the p-th root
    static Result<DenseMatrix<T>> pth_root(const DenseMatrix<T>& A, i64 p, i64 max_iter = 100, T tol = T(1e-12)) {
        if (!A.is_square())
            return Status::invalid_argument("MatrixSqrt::pth_root: requires square matrix", "matrix_functions");
        i64 n = A.rows();
        if (n == 0)
            return Status::invalid_argument("MatrixSqrt::pth_root: empty matrix", "matrix_functions");
        if (p <= 0)
            return Status::invalid_argument("MatrixSqrt::pth_root: p must be positive", "matrix_functions");
        if (p == 1) return A.clone();
        if (p == 2) return compute(A, max_iter, tol);

        // Newton iteration for p-th root:
        // X_{k+1} = ((p-1)*X_k + X_k^{1-p} * A) / p
        // Simplified: X_{k+1} = ((p-1)*X_k + A * X_k^{-(p-1)}) / p
        auto X = DenseMatrix<T>::identity(n);
        T p_val = static_cast<T>(p);
        T pm1 = static_cast<T>(p - 1);

        for (i64 iter = 0; iter < max_iter; ++iter) {
            // Compute X^{p-1} by repeated squaring
            auto Xpm1_res = MatrixPow<T>::integer_power(X, p - 1);
            if (!Xpm1_res.ok()) return Xpm1_res.error();

            // Solve X^{p-1} * W = A  =>  W = X^{-(p-1)} * A
            auto W_res = matfunc_detail::mat_solve(Xpm1_res.value(), A);
            if (!W_res.ok()) return W_res.error();

            // X_new = (pm1 * X + W) / p
            auto X_new = matfunc_detail::mat_scale(
                matfunc_detail::mat_add(matfunc_detail::mat_scale(X, pm1), W_res.value()),
                T(1) / p_val);

            auto diff = matfunc_detail::mat_sub(X_new, X);
            T diff_norm = matfunc_detail::mat_norm1(diff);
            T x_norm = matfunc_detail::mat_norm1(X_new);
            if (x_norm > T(0) && diff_norm / x_norm < tol)
                return X_new;

            X = std::move(X_new);
        }

        return X;
    }
};

// ============================================================================
// MatrixPow - Matrix Power
// ============================================================================

template<typename T>
struct MatrixPow {

    // Integer power: A^n by binary exponentiation O(log n)
    static Result<DenseMatrix<T>> integer_power(const DenseMatrix<T>& A, i64 n) {
        if (!A.is_square())
            return Status::invalid_argument("MatrixPow::integer_power: requires square matrix", "matrix_functions");
        i64 dim = A.rows();
        if (dim == 0)
            return Status::invalid_argument("MatrixPow::integer_power: empty matrix", "matrix_functions");

        if (n == 0) return DenseMatrix<T>::identity(dim);
        if (n == 1) return A.clone();

        // Handle negative powers: A^{-n} = (A^{-1})^n
        if (n < 0) {
            auto inv_res = matfunc_detail::mat_inverse(A);
            if (!inv_res.ok()) return inv_res.error();
            return integer_power(inv_res.value(), -n);
        }

        // Binary exponentiation
        auto result = DenseMatrix<T>::identity(dim);
        auto base = A.clone();
        i64 exp = n;

        while (exp > 0) {
            if (exp & 1)
                result = matfunc_detail::mat_mul(result, base);
            base = matfunc_detail::mat_mul(base, base);
            exp >>= 1;
        }

        return result;
    }

    // Real power: A^p = exp(p * log(A))
    static Result<DenseMatrix<T>> real_power(const DenseMatrix<T>& A, T p) {
        if (!A.is_square())
            return Status::invalid_argument("MatrixPow::real_power: requires square matrix", "matrix_functions");
        i64 n = A.rows();
        if (n == 0)
            return Status::invalid_argument("MatrixPow::real_power: empty matrix", "matrix_functions");

        // Special cases
        if (p == T(0)) return DenseMatrix<T>::identity(n);
        if (p == T(1)) return A.clone();

        // Check if p is an integer
        T p_rounded = std::round(p);
        if (std::abs(p - p_rounded) < std::numeric_limits<T>::epsilon() * T(100)) {
            return integer_power(A, static_cast<i64>(p_rounded));
        }

        // General case: A^p = exp(p * log(A))
        auto log_res = MatrixLog<T>::compute(A);
        if (!log_res.ok()) return log_res.error();
        auto plogA = matfunc_detail::mat_scale(log_res.value(), p);
        return MatrixExp<T>::compute(plogA);
    }

    // For SPD: A^p via eigendecomposition
    static Result<DenseMatrix<T>> spd_power(const DenseMatrix<T>& A, T p) {
        if (!A.is_square())
            return Status::invalid_argument("MatrixPow::spd_power: requires square matrix", "matrix_functions");
        i64 n = A.rows();
        if (n == 0)
            return Status::invalid_argument("MatrixPow::spd_power: empty matrix", "matrix_functions");

        // A = Q * D * Q^T  =>  A^p = Q * D^p * Q^T
        auto eig_res = SymmetricEigenDecomposition<T>::compute(A);
        if (!eig_res.ok()) return eig_res.error();
        auto& eig = eig_res.value();

        for (i64 i = 0; i < n; ++i) {
            if (eig.eigenvalues[static_cast<size_t>(i)] < T(0))
                return Status::failed_precondition("MatrixPow::spd_power: negative eigenvalue", "matrix_functions");
        }

        auto Dp = DenseMatrix<T>::zeros(n, n);
        for (i64 i = 0; i < n; ++i) {
            T ev = eig.eigenvalues[static_cast<size_t>(i)];
            Dp(i, i) = (ev > T(0)) ? std::pow(ev, p) : T(0);
        }

        auto tmp = matfunc_detail::mat_mul(eig.eigenvectors, Dp);
        return matfunc_detail::mat_mul(tmp, eig.eigenvectors.transpose());
    }
};

// ============================================================================
// MatrixTrig - Matrix Trigonometric Functions
// ============================================================================

template<typename T>
struct MatrixTrig {

    // sin(A) and cos(A) via the doubled real system:
    // exp([0, -A; A, 0]) = [cos(A), -sin(A); sin(A), cos(A)]
    // This computes both simultaneously; sin extracts the lower-left block.

    // sin(A) via doubled system
    static Result<DenseMatrix<T>> sin(const DenseMatrix<T>& A) {
        if (!A.is_square())
            return Status::invalid_argument("MatrixTrig::sin: requires square matrix", "matrix_functions");
        i64 n = A.rows();
        if (n == 0)
            return Status::invalid_argument("MatrixTrig::sin: empty matrix", "matrix_functions");

        // Build the 2n x 2n block matrix M = [0, -A; A, 0]
        auto M = DenseMatrix<T>::zeros(2 * n, 2 * n);
        for (i64 i = 0; i < n; ++i) {
            for (i64 j = 0; j < n; ++j) {
                M(i, n + j) = -A(i, j);       // top-right: -A
                M(n + i, j) = A(i, j);         // bottom-left: A
            }
        }

        // exp(M)
        auto expM_res = MatrixExp<T>::compute(M);
        if (!expM_res.ok()) return expM_res.error();
        auto& expM = expM_res.value();

        // Extract sin(A) from bottom-left block
        auto result = DenseMatrix<T>::zeros(n, n);
        for (i64 i = 0; i < n; ++i)
            for (i64 j = 0; j < n; ++j)
                result(i, j) = expM(n + i, j);

        return result;
    }

    // cos(A) via doubled system
    static Result<DenseMatrix<T>> cos(const DenseMatrix<T>& A) {
        if (!A.is_square())
            return Status::invalid_argument("MatrixTrig::cos: requires square matrix", "matrix_functions");
        i64 n = A.rows();
        if (n == 0)
            return Status::invalid_argument("MatrixTrig::cos: empty matrix", "matrix_functions");

        // Build M = [0, -A; A, 0]
        auto M = DenseMatrix<T>::zeros(2 * n, 2 * n);
        for (i64 i = 0; i < n; ++i) {
            for (i64 j = 0; j < n; ++j) {
                M(i, n + j) = -A(i, j);
                M(n + i, j) = A(i, j);
            }
        }

        auto expM_res = MatrixExp<T>::compute(M);
        if (!expM_res.ok()) return expM_res.error();
        auto& expM = expM_res.value();

        // Extract cos(A) from top-left block
        auto result = DenseMatrix<T>::zeros(n, n);
        for (i64 i = 0; i < n; ++i)
            for (i64 j = 0; j < n; ++j)
                result(i, j) = expM(i, j);

        return result;
    }

    // sinh(A) = (exp(A) - exp(-A)) / 2
    static Result<DenseMatrix<T>> sinh(const DenseMatrix<T>& A) {
        if (!A.is_square())
            return Status::invalid_argument("MatrixTrig::sinh: requires square matrix", "matrix_functions");
        i64 n = A.rows();
        if (n == 0)
            return Status::invalid_argument("MatrixTrig::sinh: empty matrix", "matrix_functions");

        auto expA_res = MatrixExp<T>::compute(A);
        if (!expA_res.ok()) return expA_res.error();

        auto negA = matfunc_detail::mat_scale(A, T(-1));
        auto expNegA_res = MatrixExp<T>::compute(negA);
        if (!expNegA_res.ok()) return expNegA_res.error();

        return matfunc_detail::mat_scale(
            matfunc_detail::mat_sub(expA_res.value(), expNegA_res.value()), T(0.5));
    }

    // cosh(A) = (exp(A) + exp(-A)) / 2
    static Result<DenseMatrix<T>> cosh(const DenseMatrix<T>& A) {
        if (!A.is_square())
            return Status::invalid_argument("MatrixTrig::cosh: requires square matrix", "matrix_functions");
        i64 n = A.rows();
        if (n == 0)
            return Status::invalid_argument("MatrixTrig::cosh: empty matrix", "matrix_functions");

        auto expA_res = MatrixExp<T>::compute(A);
        if (!expA_res.ok()) return expA_res.error();

        auto negA = matfunc_detail::mat_scale(A, T(-1));
        auto expNegA_res = MatrixExp<T>::compute(negA);
        if (!expNegA_res.ok()) return expNegA_res.error();

        return matfunc_detail::mat_scale(
            matfunc_detail::mat_add(expA_res.value(), expNegA_res.value()), T(0.5));
    }
};

// ============================================================================
// MatrixSign - Matrix Sign Function
// ============================================================================

template<typename T>
struct MatrixSign {

    // Newton iteration: X_{k+1} = (X_k + X_k^{-1}) / 2
    // Converges to sign(A) for matrices with no pure imaginary eigenvalues
    static Result<DenseMatrix<T>> compute(const DenseMatrix<T>& A, i64 max_iter = 50, T tol = T(1e-12)) {
        if (!A.is_square())
            return Status::invalid_argument("MatrixSign: requires square matrix", "matrix_functions");
        i64 n = A.rows();
        if (n == 0)
            return Status::invalid_argument("MatrixSign: empty matrix", "matrix_functions");

        auto X = A.clone();

        for (i64 iter = 0; iter < max_iter; ++iter) {
            auto X_inv_res = matfunc_detail::mat_inverse(X);
            if (!X_inv_res.ok()) return X_inv_res.error();

            auto X_new = matfunc_detail::mat_scale(
                matfunc_detail::mat_add(X, X_inv_res.value()), T(0.5));

            // Convergence check: ||X_new - X|| / ||X_new||
            auto diff = matfunc_detail::mat_sub(X_new, X);
            T diff_norm = matfunc_detail::mat_norm1(diff);
            T x_norm = matfunc_detail::mat_norm1(X_new);
            if (x_norm > T(0) && diff_norm / x_norm < tol)
                return X_new;

            X = std::move(X_new);
        }

        return X;  // Return best approximation
    }
};

// ============================================================================
// FrechetDerivative - Frechet Derivative of Matrix Functions
// ============================================================================

template<typename T>
struct FrechetDerivative {

    // Frechet derivative of matrix exponential: L(A, E)
    // where d/dt exp(A + t*E)|_{t=0} = L(A, E)
    // Uses the block triangular method:
    // exp([A, E; 0, A]) = [exp(A), L(A,E); 0, exp(A)]
    static Result<DenseMatrix<T>> exp_frechet(const DenseMatrix<T>& A, const DenseMatrix<T>& E) {
        if (!A.is_square())
            return Status::invalid_argument("FrechetDerivative::exp_frechet: A must be square", "matrix_functions");
        if (!E.is_square())
            return Status::invalid_argument("FrechetDerivative::exp_frechet: E must be square", "matrix_functions");
        i64 n = A.rows();
        if (n == 0)
            return Status::invalid_argument("FrechetDerivative::exp_frechet: empty matrix", "matrix_functions");
        if (E.rows() != n || E.cols() != n)
            return Status::invalid_argument("FrechetDerivative::exp_frechet: A and E must have same dimensions", "matrix_functions");

        // Build the 2n x 2n block matrix:
        // M = [A, E; 0, A]
        auto M = DenseMatrix<T>::zeros(2 * n, 2 * n);
        for (i64 i = 0; i < n; ++i) {
            for (i64 j = 0; j < n; ++j) {
                M(i, j) = A(i, j);             // top-left: A
                M(i, n + j) = E(i, j);         // top-right: E
                // bottom-left: 0 (already zero)
                M(n + i, n + j) = A(i, j);     // bottom-right: A
            }
        }

        // Compute exp(M)
        auto expM_res = MatrixExp<T>::compute(M);
        if (!expM_res.ok()) return expM_res.error();
        auto& expM = expM_res.value();

        // Extract L(A, E) from top-right block
        auto L = DenseMatrix<T>::zeros(n, n);
        for (i64 i = 0; i < n; ++i)
            for (i64 j = 0; j < n; ++j)
                L(i, j) = expM(i, n + j);

        return L;
    }

    // Condition number of matrix exponential
    // cond(exp, A) = ||L|| * ||A|| / ||exp(A)||
    // where ||L|| is estimated by computing L(A, E) for several directions E
    static Result<T> exp_condition_number(const DenseMatrix<T>& A) {
        if (!A.is_square())
            return Status::invalid_argument("FrechetDerivative::exp_condition_number: requires square matrix", "matrix_functions");
        i64 n = A.rows();
        if (n == 0)
            return Status::invalid_argument("FrechetDerivative::exp_condition_number: empty matrix", "matrix_functions");

        // Compute exp(A)
        auto expA_res = MatrixExp<T>::compute(A);
        if (!expA_res.ok()) return expA_res.error();
        T expA_norm = matfunc_detail::mat_norm1(expA_res.value());
        T A_norm = matfunc_detail::mat_norm1(A);

        if (expA_norm < std::numeric_limits<T>::min())
            return Status::failed_precondition("FrechetDerivative::exp_condition_number: exp(A) is near zero", "matrix_functions");

        // Estimate ||L|| by probing with unit matrices E_ij
        // Use a power iteration-like approach: pick several random-ish directions
        T max_ratio = T(0);

        // Probe with identity-like directions
        for (i64 k = 0; k < n; ++k) {
            auto E = DenseMatrix<T>::zeros(n, n);
            // Use a structured direction: column k of identity
            for (i64 i = 0; i < n; ++i)
                E(i, k) = T(1);
            T E_norm = matfunc_detail::mat_norm1(E);

            auto L_res = exp_frechet(A, E);
            if (!L_res.ok()) continue;
            T L_norm = matfunc_detail::mat_norm1(L_res.value());

            T ratio = L_norm / E_norm;
            if (ratio > max_ratio) max_ratio = ratio;
        }

        // Also probe with diagonal direction
        {
            auto E = DenseMatrix<T>::identity(n);
            T E_norm = matfunc_detail::mat_norm1(E);
            auto L_res = exp_frechet(A, E);
            if (L_res.ok()) {
                T L_norm = matfunc_detail::mat_norm1(L_res.value());
                T ratio = L_norm / E_norm;
                if (ratio > max_ratio) max_ratio = ratio;
            }
        }

        // cond = ||L_op|| * ||A|| / ||exp(A)||
        T cond = max_ratio * A_norm / expA_norm;
        return cond;
    }
};

} // namespace hola::algo
