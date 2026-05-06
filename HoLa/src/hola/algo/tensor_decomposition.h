// hola/algo/tensor_decomposition.h - Tensor decomposition algorithms
// 专题17: 张量分解 CP Tucker TT
#pragma once

#include "hola/algo/types.h"
#include "hola/algo/dense_matrix.h"
#include "hola/algo/tensor.h"
#include "hola/algo/decomposition.h"
#include "hola/core/status.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <random>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

namespace hola::algo {

// ============================================================================
// TensorOps - Utility functions for tensor algebra
// ============================================================================

template <typename T>
struct TensorOps {

    /// Mode-n unfolding (matricization): unfold tensor along mode n.
    /// Result is a matrix of size shape[n] x (product of other dimensions).
    static DenseMatrix<T> unfold(const Tensor<T>& X, i64 mode) {
        const auto& sh = X.shape();
        i64 N = X.ndim();
        i64 rows = sh[static_cast<size_t>(mode)];

        i64 cols = 1;
        for (i64 d = 0; d < N; ++d) {
            if (d != mode) cols *= sh[static_cast<size_t>(d)];
        }

        DenseMatrix<T> M = DenseMatrix<T>::zeros(rows, cols);

        // Build ordering of dimensions for columns: all dims except mode
        std::vector<i64> col_dims;
        col_dims.reserve(static_cast<size_t>(N - 1));
        for (i64 d = 0; d < N; ++d) {
            if (d != mode) col_dims.push_back(d);
        }

        // Column strides: rightmost col_dim cycles fastest
        std::vector<i64> col_strides(col_dims.size(), 1);
        for (i64 i = static_cast<i64>(col_dims.size()) - 2; i >= 0; --i) {
            auto ui = static_cast<size_t>(i);
            col_strides[ui] = col_strides[ui + 1] * sh[static_cast<size_t>(col_dims[ui + 1])];
        }

        // Iterate all elements
        std::vector<i64> idx(static_cast<size_t>(N), 0);
        i64 total = X.numel();
        for (i64 flat = 0; flat < total; ++flat) {
            i64 r = idx[static_cast<size_t>(mode)];
            i64 c = 0;
            for (size_t k = 0; k < col_dims.size(); ++k) {
                c += idx[static_cast<size_t>(col_dims[k])] * col_strides[k];
            }
            M(r, c) = X.flat(flat);

            for (i64 d = N - 1; d >= 0; --d) {
                auto ud = static_cast<size_t>(d);
                if (++idx[ud] < sh[ud]) break;
                idx[ud] = 0;
            }
        }

        return M;
    }

    /// Fold matrix back into tensor (inverse of unfold).
    static Tensor<T> fold(const DenseMatrix<T>& M, i64 mode, const std::vector<i64>& shape) {
        i64 N = static_cast<i64>(shape.size());
        Tensor<T> X = Tensor<T>::zeros(shape);

        std::vector<i64> col_dims;
        col_dims.reserve(static_cast<size_t>(N - 1));
        for (i64 d = 0; d < N; ++d) {
            if (d != mode) col_dims.push_back(d);
        }

        std::vector<i64> col_strides(col_dims.size(), 1);
        for (i64 i = static_cast<i64>(col_dims.size()) - 2; i >= 0; --i) {
            auto ui = static_cast<size_t>(i);
            col_strides[ui] = col_strides[ui + 1] * shape[static_cast<size_t>(col_dims[ui + 1])];
        }

        std::vector<i64> idx(static_cast<size_t>(N), 0);
        i64 total = X.numel();
        for (i64 flat = 0; flat < total; ++flat) {
            i64 r = idx[static_cast<size_t>(mode)];
            i64 c = 0;
            for (size_t k = 0; k < col_dims.size(); ++k) {
                c += idx[static_cast<size_t>(col_dims[k])] * col_strides[k];
            }
            X.flat(flat) = M(r, c);

            for (i64 d = N - 1; d >= 0; --d) {
                auto ud = static_cast<size_t>(d);
                if (++idx[ud] < shape[ud]) break;
                idx[ud] = 0;
            }
        }

        return X;
    }

    /// Mode-n product: Y = X x_n M (multiply tensor X by matrix M along mode n).
    /// M is J x I_n, result shape replaces I_n with J.
    static Result<Tensor<T>> mode_product(const Tensor<T>& X, const DenseMatrix<T>& M, i64 mode) {
        const auto& sh = X.shape();
        if (mode < 0 || mode >= X.ndim())
            return Status::invalid_argument("mode_product: invalid mode", "tensor_decomposition");
        if (M.cols() != sh[static_cast<size_t>(mode)])
            return Status::invalid_argument("mode_product: dimension mismatch along mode", "tensor_decomposition");

        DenseMatrix<T> Xn = unfold(X, mode);
        auto prod = M.multiply(Xn);
        if (!prod.ok()) return prod.error();

        std::vector<i64> new_shape = sh;
        new_shape[static_cast<size_t>(mode)] = M.rows();

        return fold(prod.value(), mode, new_shape);
    }

    /// Kronecker product of two matrices.
    static DenseMatrix<T> kronecker(const DenseMatrix<T>& A, const DenseMatrix<T>& B) {
        i64 ar = A.rows(), ac = A.cols();
        i64 br = B.rows(), bc = B.cols();
        DenseMatrix<T> K = DenseMatrix<T>::zeros(ar * br, ac * bc);
        for (i64 i = 0; i < ar; ++i)
            for (i64 j = 0; j < ac; ++j) {
                T a_ij = A(i, j);
                for (i64 p = 0; p < br; ++p)
                    for (i64 q = 0; q < bc; ++q)
                        K(i * br + p, j * bc + q) = a_ij * B(p, q);
            }
        return K;
    }

    /// Khatri-Rao product (column-wise Kronecker).
    /// A is I x R, B is J x R, result is (I*J) x R.
    static DenseMatrix<T> khatri_rao(const DenseMatrix<T>& A, const DenseMatrix<T>& B) {
        i64 I = A.rows(), J = B.rows(), R = A.cols();
        DenseMatrix<T> K = DenseMatrix<T>::zeros(I * J, R);
        for (i64 r = 0; r < R; ++r)
            for (i64 i = 0; i < I; ++i)
                for (i64 j = 0; j < J; ++j)
                    K(i * J + j, r) = A(i, r) * B(j, r);
        return K;
    }

    /// Hadamard (element-wise) product of matrices.
    static DenseMatrix<T> hadamard(const DenseMatrix<T>& A, const DenseMatrix<T>& B) {
        i64 r = A.rows(), c = A.cols();
        DenseMatrix<T> H = DenseMatrix<T>::zeros(r, c);
        for (i64 i = 0; i < r; ++i)
            for (i64 j = 0; j < c; ++j)
                H(i, j) = A(i, j) * B(i, j);
        return H;
    }

    /// Tensor Frobenius norm.
    static T frobenius_norm(const Tensor<T>& X) {
        T sum = T(0);
        i64 n = X.numel();
        for (i64 i = 0; i < n; ++i) {
            T v = X.flat(i);
            sum += v * v;
        }
        return static_cast<T>(std::sqrt(static_cast<f64>(sum)));
    }

    /// Inner product of two tensors (must have same shape).
    static T inner_product(const Tensor<T>& X, const Tensor<T>& Y) {
        T sum = T(0);
        i64 n = X.numel();
        for (i64 i = 0; i < n; ++i)
            sum += X.flat(i) * Y.flat(i);
        return sum;
    }
};

// ============================================================================
// CPDecomposition - CP (CANDECOMP/PARAFAC) via ALS
// ============================================================================

template <typename T>
struct CPDecomposition {
    std::vector<DenseMatrix<T>> factors;  // one matrix per mode, each I_n x R
    std::vector<T> weights;               // R weights (lambda)
    i64 rank;
    T fit;                                // 1 - ||X - X_approx||/||X||
    i64 iterations;
    bool converged;

    /// CP-ALS (Alternating Least Squares).
    static Result<CPDecomposition> als(const Tensor<T>& X, i64 R,
                                        i64 max_iter = 200, T tol = T(1e-6), u64 seed = 42) {
        i64 N = X.ndim();
        if (N < 2) return Status::invalid_argument("CP-ALS: tensor must have at least 2 modes", "tensor_decomposition");
        if (R <= 0) return Status::invalid_argument("CP-ALS: rank must be positive", "tensor_decomposition");

        const auto& sh = X.shape();
        T X_norm = TensorOps<T>::frobenius_norm(X);
        if (X_norm < std::numeric_limits<T>::min())
            X_norm = T(1);

        // Initialize factor matrices randomly
        std::mt19937_64 rng(seed);
        std::uniform_real_distribution<T> dist(T(0), T(1));

        std::vector<DenseMatrix<T>> A(static_cast<size_t>(N));
        for (i64 n = 0; n < N; ++n) {
            i64 In = sh[static_cast<size_t>(n)];
            A[static_cast<size_t>(n)] = DenseMatrix<T>::zeros(In, R);
            for (i64 i = 0; i < In; ++i)
                for (i64 r = 0; r < R; ++r)
                    A[static_cast<size_t>(n)](i, r) = dist(rng);
        }

        std::vector<T> lambda(static_cast<size_t>(R), T(1));
        T prev_fit = T(0);
        bool conv = false;
        i64 iter = 0;

        // Precompute unfoldings
        std::vector<DenseMatrix<T>> unfoldings(static_cast<size_t>(N));
        for (i64 n = 0; n < N; ++n)
            unfoldings[static_cast<size_t>(n)] = TensorOps<T>::unfold(X, n);

        for (iter = 0; iter < max_iter; ++iter) {
            for (i64 n = 0; n < N; ++n) {
                auto un = static_cast<size_t>(n);

                // V = hadamard product of (A_k^T * A_k) for all k != n
                DenseMatrix<T> V = DenseMatrix<T>::ones(R, R);
                for (i64 k = 0; k < N; ++k) {
                    if (k == n) continue;
                    auto uk = static_cast<size_t>(k);
                    auto AtA = A[uk].transpose().multiply(A[uk]);
                    if (!AtA.ok()) return AtA.error();
                    V = TensorOps<T>::hadamard(V, AtA.value());
                }

                // Khatri-Rao product of all factors except n (in order)
                DenseMatrix<T> KR;
                bool first = true;
                for (i64 k = 0; k < N; ++k) {
                    if (k == n) continue;
                    auto uk = static_cast<size_t>(k);
                    if (first) {
                        KR = A[uk].clone();
                        first = false;
                    } else {
                        KR = TensorOps<T>::khatri_rao(KR, A[uk]);
                    }
                }

                // MTTKRP: M = X_(n) * KR
                auto M_result = unfoldings[un].multiply(KR);
                if (!M_result.ok()) return M_result.error();
                DenseMatrix<T> M = M_result.value();

                // Solve: A_n = M * V^{-1} via SVD pseudoinverse
                auto svd_r = SVDDecomposition<T>::compute(V);
                if (!svd_r.ok()) return svd_r.error();
                auto V_pinv = svd_r.value().pseudoinverse();
                if (!V_pinv.ok()) return V_pinv.error();

                auto new_A = M.multiply(V_pinv.value());
                if (!new_A.ok()) return new_A.error();
                A[un] = new_A.value();
            }

            // Normalize columns and extract weights
            for (i64 r = 0; r < R; ++r) {
                T combined = T(1);
                for (i64 n = 0; n < N; ++n) {
                    auto un = static_cast<size_t>(n);
                    i64 In = A[un].rows();
                    T col_norm = T(0);
                    for (i64 i = 0; i < In; ++i) {
                        T v = A[un](i, r);
                        col_norm += v * v;
                    }
                    col_norm = static_cast<T>(std::sqrt(static_cast<f64>(col_norm)));
                    if (col_norm > std::numeric_limits<T>::min()) {
                        for (i64 i = 0; i < In; ++i)
                            A[un](i, r) /= col_norm;
                        combined *= col_norm;
                    }
                }
                lambda[static_cast<size_t>(r)] = combined;
            }

            // Compute fit
            CPDecomposition tmp;
            tmp.factors = A;
            tmp.weights = lambda;
            tmp.rank = R;
            T current_fit = tmp.compute_fit_internal(X, X_norm);

            if (std::abs(current_fit - prev_fit) < tol) {
                conv = true;
                prev_fit = current_fit;
                ++iter;
                break;
            }
            prev_fit = current_fit;
        }

        CPDecomposition result;
        result.factors = std::move(A);
        result.weights = std::move(lambda);
        result.rank = R;
        result.fit = prev_fit;
        result.iterations = iter;
        result.converged = conv;
        return result;
    }

    /// Reconstruct tensor from CP factors.
    Tensor<T> reconstruct(const std::vector<i64>& shape) const {
        i64 N = static_cast<i64>(factors.size());
        Tensor<T> X = Tensor<T>::zeros(shape);

        i64 total = X.numel();
        std::vector<i64> idx(static_cast<size_t>(N), 0);

        for (i64 flat = 0; flat < total; ++flat) {
            T val = T(0);
            for (i64 r = 0; r < rank; ++r) {
                T prod = weights[static_cast<size_t>(r)];
                for (i64 n = 0; n < N; ++n) {
                    prod *= factors[static_cast<size_t>(n)](idx[static_cast<size_t>(n)], r);
                }
                val += prod;
            }
            X.flat(flat) = val;

            for (i64 d = N - 1; d >= 0; --d) {
                auto ud = static_cast<size_t>(d);
                if (++idx[ud] < shape[ud]) break;
                idx[ud] = 0;
            }
        }
        return X;
    }

    /// Compute fit: 1 - ||X - reconstruct||/||X||.
    T compute_fit(const Tensor<T>& X) const {
        T X_norm = TensorOps<T>::frobenius_norm(X);
        if (X_norm < std::numeric_limits<T>::min()) return T(1);
        return compute_fit_internal(X, X_norm);
    }

    std::string describe() const {
        std::ostringstream os;
        os << "CPDecomposition(rank=" << rank
           << ", fit=" << fit
           << ", iter=" << iterations
           << ", converged=" << (converged ? "yes" : "no")
           << ", modes=" << factors.size() << ")";
        return os.str();
    }

private:
    T compute_fit_internal(const Tensor<T>& X, T X_norm) const {
        Tensor<T> approx = reconstruct(X.shape());
        T err = T(0);
        i64 n = X.numel();
        for (i64 i = 0; i < n; ++i) {
            T d = X.flat(i) - approx.flat(i);
            err += d * d;
        }
        err = static_cast<T>(std::sqrt(static_cast<f64>(err)));
        return T(1) - err / X_norm;
    }
};

// ============================================================================
// TuckerDecomposition - Tucker via HOSVD, ST-HOSVD, HOOI
// ============================================================================

template <typename T>
struct TuckerDecomposition {
    Tensor<T> core;                        // core tensor (r1 x r2 x ... x rN)
    std::vector<DenseMatrix<T>> factors;   // factor matrices, each I_n x r_n
    std::vector<i64> ranks;                // multilinear rank
    T fit;
    i64 iterations;
    bool converged;

private:
    static DenseMatrix<T> extract_truncated_U(const SVDDecomposition<T>& svd, i64 nrows, i64 rn) {
        DenseMatrix<T> Un = DenseMatrix<T>::zeros(nrows, rn);
        i64 cols_avail = svd.U.cols();
        i64 cols_copy = (rn < cols_avail) ? rn : cols_avail;
        for (i64 i = 0; i < nrows; ++i)
            for (i64 j = 0; j < cols_copy; ++j)
                Un(i, j) = svd.U(i, j);
        return Un;
    }

    static T compute_fit_from_approx(const Tensor<T>& X, const Tensor<T>& approx, T X_norm) {
        T err = T(0);
        i64 total = X.numel();
        for (i64 i = 0; i < total; ++i) {
            T d = X.flat(i) - approx.flat(i);
            err += d * d;
        }
        err = static_cast<T>(std::sqrt(static_cast<f64>(err)));
        return T(1) - err / X_norm;
    }

    static Result<Tensor<T>> compute_core(const Tensor<T>& X, const std::vector<DenseMatrix<T>>& U) {
        i64 N = static_cast<i64>(U.size());
        Tensor<T> c = X.clone();
        for (i64 n = 0; n < N; ++n) {
            auto un = static_cast<size_t>(n);
            DenseMatrix<T> Ut = U[un].transpose();
            auto mp = TensorOps<T>::mode_product(c, Ut, n);
            if (!mp.ok()) return mp.error();
            c = std::move(mp.value());
        }
        return c;
    }

public:
    /// HOSVD (Higher-Order SVD) - one-pass, not iterative.
    static Result<TuckerDecomposition> hosvd(const Tensor<T>& X, const std::vector<i64>& ranks) {
        i64 N = X.ndim();
        if (static_cast<i64>(ranks.size()) != N)
            return Status::invalid_argument("HOSVD: ranks size must match tensor ndim", "tensor_decomposition");

        const auto& sh = X.shape();
        std::vector<DenseMatrix<T>> U(static_cast<size_t>(N));

        for (i64 n = 0; n < N; ++n) {
            auto un = static_cast<size_t>(n);
            i64 rn = ranks[un];
            if (rn > sh[un]) rn = sh[un];

            DenseMatrix<T> Xn = TensorOps<T>::unfold(X, n);
            auto svd_r = SVDDecomposition<T>::compute(Xn, true);
            if (!svd_r.ok()) return svd_r.error();
            U[un] = extract_truncated_U(svd_r.value(), sh[un], rn);
        }

        auto core_r = compute_core(X, U);
        if (!core_r.ok()) return core_r.error();
        Tensor<T> core_tensor = std::move(core_r.value());

        T X_norm = TensorOps<T>::frobenius_norm(X);
        T fit_val = T(1);
        if (X_norm > std::numeric_limits<T>::min()) {
            TuckerDecomposition tmp;
            tmp.core = core_tensor; tmp.factors = U; tmp.ranks = ranks;
            fit_val = compute_fit_from_approx(X, tmp.reconstruct(), X_norm);
        }

        TuckerDecomposition result;
        result.core = std::move(core_tensor);
        result.factors = std::move(U);
        result.ranks = ranks;
        result.fit = fit_val;
        result.iterations = 1;
        result.converged = true;
        return result;
    }

    /// ST-HOSVD (Sequentially Truncated HOSVD) - better compression.
    static Result<TuckerDecomposition> st_hosvd(const Tensor<T>& X, const std::vector<i64>& ranks) {
        i64 N = X.ndim();
        if (static_cast<i64>(ranks.size()) != N)
            return Status::invalid_argument("ST-HOSVD: ranks size must match tensor ndim", "tensor_decomposition");

        const auto& sh = X.shape();
        std::vector<DenseMatrix<T>> U(static_cast<size_t>(N));
        Tensor<T> S = X.clone();

        for (i64 n = 0; n < N; ++n) {
            auto un = static_cast<size_t>(n);
            i64 rn = ranks[un];
            i64 current_dim = S.shape(n);
            if (rn > current_dim) rn = current_dim;

            DenseMatrix<T> Sn = TensorOps<T>::unfold(S, n);
            auto svd_r = SVDDecomposition<T>::compute(Sn, true);
            if (!svd_r.ok()) return svd_r.error();
            U[un] = extract_truncated_U(svd_r.value(), current_dim, rn);

            DenseMatrix<T> Ut = U[un].transpose();
            auto mp = TensorOps<T>::mode_product(S, Ut, n);
            if (!mp.ok()) return mp.error();
            S = std::move(mp.value());
        }

        T X_norm = TensorOps<T>::frobenius_norm(X);
        T fit_val = T(1);
        if (X_norm > std::numeric_limits<T>::min()) {
            TuckerDecomposition tmp;
            tmp.core = S; tmp.factors = U; tmp.ranks = ranks;
            fit_val = compute_fit_from_approx(X, tmp.reconstruct(), X_norm);
        }

        TuckerDecomposition result;
        result.core = std::move(S);
        result.factors = std::move(U);
        result.ranks = ranks;
        result.fit = fit_val;
        result.iterations = 1;
        result.converged = true;
        return result;
    }

    /// HOOI (Higher-Order Orthogonal Iteration) - iterative refinement.
    static Result<TuckerDecomposition> hooi(const Tensor<T>& X, const std::vector<i64>& ranks,
                                             i64 max_iter = 50, T tol = T(1e-6)) {
        i64 N = X.ndim();
        if (static_cast<i64>(ranks.size()) != N)
            return Status::invalid_argument("HOOI: ranks size must match tensor ndim", "tensor_decomposition");

        const auto& sh = X.shape();
        T X_norm = TensorOps<T>::frobenius_norm(X);
        if (X_norm < std::numeric_limits<T>::min()) X_norm = T(1);

        // Initialize via HOSVD
        auto init = hosvd(X, ranks);
        if (!init.ok()) return init.error();
        std::vector<DenseMatrix<T>> U = std::move(init.value().factors);

        T prev_fit = T(0);
        bool conv = false;
        i64 iter = 0;
        Tensor<T> core_tensor;

        for (iter = 0; iter < max_iter; ++iter) {
            for (i64 n = 0; n < N; ++n) {
                auto un = static_cast<size_t>(n);

                // Y = X x_{k!=n} U_k^T
                Tensor<T> Y = X.clone();
                for (i64 k = 0; k < N; ++k) {
                    if (k == n) continue;
                    auto uk = static_cast<size_t>(k);
                    DenseMatrix<T> Ut = U[uk].transpose();
                    auto mp = TensorOps<T>::mode_product(Y, Ut, k);
                    if (!mp.ok()) return mp.error();
                    Y = std::move(mp.value());
                }

                DenseMatrix<T> Yn = TensorOps<T>::unfold(Y, n);
                auto svd_r = SVDDecomposition<T>::compute(Yn, true);
                if (!svd_r.ok()) return svd_r.error();

                i64 rn = ranks[un];
                if (rn > sh[un]) rn = sh[un];
                U[un] = extract_truncated_U(svd_r.value(), sh[un], rn);
            }

            // Compute core
            auto core_r = compute_core(X, U);
            if (!core_r.ok()) return core_r.error();
            core_tensor = std::move(core_r.value());

            T core_norm = TensorOps<T>::frobenius_norm(core_tensor);
            T current_fit = core_norm / X_norm;

            if (std::abs(current_fit - prev_fit) < tol) {
                conv = true;
                prev_fit = current_fit;
                ++iter;
                break;
            }
            prev_fit = current_fit;
        }

        // Compute actual fit
        TuckerDecomposition tmp_dec;
        tmp_dec.core = core_tensor; tmp_dec.factors = U; tmp_dec.ranks = ranks;
        T actual_fit = compute_fit_from_approx(X, tmp_dec.reconstruct(), X_norm);

        TuckerDecomposition result;
        result.core = std::move(core_tensor);
        result.factors = std::move(U);
        result.ranks = ranks;
        result.fit = actual_fit;
        result.iterations = iter;
        result.converged = conv;
        return result;
    }

    /// Adaptive rank selection to target error.
    static Result<TuckerDecomposition> adaptive(const Tensor<T>& X, T target_error) {
        i64 N = X.ndim();
        const auto& sh = X.shape();
        std::vector<i64> cur_ranks(static_cast<size_t>(N), 1);

        for (i32 attempt = 0; attempt < 20; ++attempt) {
            auto dec = hooi(X, cur_ranks);
            if (!dec.ok()) return dec.error();

            T error = T(1) - dec.value().fit;
            if (error <= target_error) return dec;

            bool any_increased = false;
            for (i64 n = 0; n < N; ++n) {
                auto un = static_cast<size_t>(n);
                i64 new_rank = cur_ranks[un] * 2;
                if (new_rank > sh[un]) new_rank = sh[un];
                if (new_rank > cur_ranks[un]) {
                    cur_ranks[un] = new_rank;
                    any_increased = true;
                }
            }
            if (!any_increased) return dec;
        }

        return hooi(X, cur_ranks);
    }

    /// Reconstruct tensor: X_approx = core x_1 U_1 x_2 U_2 ... x_N U_N.
    Tensor<T> reconstruct() const {
        i64 N = static_cast<i64>(factors.size());
        Tensor<T> Y = core.clone();
        for (i64 n = 0; n < N; ++n) {
            auto un = static_cast<size_t>(n);
            auto mp = TensorOps<T>::mode_product(Y, factors[un], n);
            if (!mp.ok()) return Tensor<T>::zeros({});
            Y = std::move(mp.value());
        }
        return Y;
    }

    T compute_fit(const Tensor<T>& X) const {
        T X_norm = TensorOps<T>::frobenius_norm(X);
        if (X_norm < std::numeric_limits<T>::min()) return T(1);
        return compute_fit_from_approx(X, reconstruct(), X_norm);
    }

    T compression_ratio(const std::vector<i64>& original_shape) const {
        i64 orig = 1;
        for (auto s : original_shape) orig *= s;
        i64 compressed = core.numel();
        for (size_t n = 0; n < factors.size(); ++n)
            compressed += factors[n].rows() * factors[n].cols();
        if (compressed == 0) return T(0);
        return static_cast<T>(orig) / static_cast<T>(compressed);
    }

    std::string describe() const {
        std::ostringstream os;
        os << "TuckerDecomposition(ranks=[";
        for (size_t i = 0; i < ranks.size(); ++i) {
            if (i > 0) os << ",";
            os << ranks[i];
        }
        os << "], fit=" << fit
           << ", iter=" << iterations
           << ", converged=" << (converged ? "yes" : "no") << ")";
        return os.str();
    }
};

