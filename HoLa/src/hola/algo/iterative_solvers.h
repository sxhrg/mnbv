// hola/algo/iterative_solvers.h - Iterative linear solvers and preconditioners
// 专题10: 迭代法与Krylov子空间 + 专题11: 预条件器体系
#pragma once

#include "hola/algo/types.h"
#include "hola/algo/dense_matrix.h"
#include "hola/algo/sparse_matrix.h"
#include "hola/core/status.h"

#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <sstream>
#include <vector>

namespace hola::algo {

// ============================================================================
// Helper: dense vector operations (column vectors stored as Nx1 DenseMatrix)
// ============================================================================
namespace iter_detail {

template <typename T>
T vdot(const DenseMatrix<T>& a, const DenseMatrix<T>& b) {
    T sum = T(0);
    const T* pa = a.data();
    const T* pb = b.data();
    i64 n = a.rows();
    for (i64 i = 0; i < n; ++i)
        sum += pa[i] * pb[i];
    return sum;
}

template <typename T>
void vaxpy(T alpha, const DenseMatrix<T>& x, DenseMatrix<T>& y) {
    T* py = y.data();
    const T* px = x.data();
    i64 n = x.rows();
    for (i64 i = 0; i < n; ++i)
        py[i] += alpha * px[i];
}

template <typename T>
T vnorm(const DenseMatrix<T>& x) {
    return std::sqrt(vdot(x, x));
}

template <typename T>
void vscal(T alpha, DenseMatrix<T>& x) {
    T* px = x.data();
    i64 n = x.rows();
    for (i64 i = 0; i < n; ++i)
        px[i] *= alpha;
}

template <typename T>
DenseMatrix<T> vcopy(const DenseMatrix<T>& x) {
    return x.clone();
}

} // namespace iter_detail

// ============================================================================
// IterationResult<T> - common result type for iterative solvers
// ============================================================================
template <typename T>
struct IterationResult {
    DenseMatrix<T> x;
    i64 iterations = 0;
    T residual_norm = T(0);
    T relative_residual = T(0);
    bool converged = false;
    std::vector<T> residual_history;
    std::string method_name;

    std::string describe() const {
        std::ostringstream os;
        os << method_name << ": ";
        if (converged)
            os << "converged";
        else
            os << "NOT converged";
        os << " in " << iterations << " iterations";
        os << ", ||r|| = " << residual_norm;
        os << ", ||r||/||b|| = " << relative_residual;
        return os.str();
    }
};

// ============================================================================
// LinearOperator<T> - abstract matrix interface for iterative solvers
// ============================================================================
template <typename T>
struct LinearOperator {
    i64 rows = 0;
    i64 cols = 0;
    std::function<DenseMatrix<T>(const DenseMatrix<T>&)> apply;

    static LinearOperator from_dense(const DenseMatrix<T>& A) {
        LinearOperator op;
        op.rows = A.rows();
        op.cols = A.cols();
        auto A_ptr = std::make_shared<DenseMatrix<T>>(A.clone());
        op.apply = [A_ptr](const DenseMatrix<T>& x) -> DenseMatrix<T> {
            const auto& M = *A_ptr;
            i64 n = M.rows();
            i64 m = M.cols();
            DenseMatrix<T> y = DenseMatrix<T>::zeros(n, 1);
            for (i64 i = 0; i < n; ++i) {
                T sum = T(0);
                for (i64 j = 0; j < m; ++j)
                    sum += M(i, j) * x(j, 0);
                y(i, 0) = sum;
            }
            return y;
        };
        return op;
    }

    static LinearOperator from_sparse(const UnifiedSparseMatrix<T>& A) {
        LinearOperator op;
        op.rows = A.rows();
        op.cols = A.cols();
        auto A_ptr = std::make_shared<UnifiedSparseMatrix<T>>(A);
        op.apply = [A_ptr](const DenseMatrix<T>& x) -> DenseMatrix<T> {
            return (*A_ptr) * x;
        };
        return op;
    }
};

// ============================================================================
// Preconditioner<T> - abstract preconditioner interface
// ============================================================================
template <typename T>
struct Preconditioner {
    std::function<DenseMatrix<T>(const DenseMatrix<T>&)> apply;

    // Identity (no preconditioning)
    static Preconditioner identity(i64 /*n*/) {
        Preconditioner P;
        P.apply = [](const DenseMatrix<T>& r) -> DenseMatrix<T> {
            return r.clone();
        };
        return P;
    }

    // Jacobi (diagonal) preconditioner from dense matrix
    static Preconditioner jacobi(const DenseMatrix<T>& A) {
        i64 n = A.rows();
        auto diag_inv = std::make_shared<DenseMatrix<T>>(DenseMatrix<T>::zeros(n, 1));
        for (i64 i = 0; i < n; ++i) {
            T d = A(i, i);
            (*diag_inv)(i, 0) = (std::abs(d) > T(1e-30)) ? T(1) / d : T(1);
        }
        Preconditioner P;
        P.apply = [diag_inv, n](const DenseMatrix<T>& r) -> DenseMatrix<T> {
            DenseMatrix<T> z = DenseMatrix<T>::zeros(n, 1);
            for (i64 i = 0; i < n; ++i)
                z(i, 0) = r(i, 0) * (*diag_inv)(i, 0);
            return z;
        };
        return P;
    }

    // Jacobi (diagonal) preconditioner from sparse matrix
    static Preconditioner jacobi_sparse(const UnifiedSparseMatrix<T>& A) {
        i64 n = A.rows();
        auto diag_inv = std::make_shared<DenseMatrix<T>>(DenseMatrix<T>::zeros(n, 1));
        for (i64 i = 0; i < n; ++i) {
            auto res = A.get(i, i);
            T d = res.ok() ? res.value() : T(0);
            (*diag_inv)(i, 0) = (std::abs(d) > T(1e-30)) ? T(1) / d : T(1);
        }
        Preconditioner P;
        P.apply = [diag_inv, n](const DenseMatrix<T>& r) -> DenseMatrix<T> {
            DenseMatrix<T> z = DenseMatrix<T>::zeros(n, 1);
            for (i64 i = 0; i < n; ++i)
                z(i, 0) = r(i, 0) * (*diag_inv)(i, 0);
            return z;
        };
        return P;
    }

    // SSOR preconditioner from dense matrix
    static Preconditioner ssor(const DenseMatrix<T>& A, T omega = T(1.0)) {
        i64 n = A.rows();
        auto A_ptr = std::make_shared<DenseMatrix<T>>(A.clone());
        Preconditioner P;
        P.apply = [A_ptr, n, omega](const DenseMatrix<T>& r) -> DenseMatrix<T> {
            const auto& M = *A_ptr;

            // Forward sweep: (D + omega*L) * z_half = omega * r
            DenseMatrix<T> z_half = DenseMatrix<T>::zeros(n, 1);
            for (i64 i = 0; i < n; ++i) {
                T sum = omega * r(i, 0);
                for (i64 j = 0; j < i; ++j)
                    sum -= omega * M(i, j) * z_half(j, 0);
                T d = M(i, i);
                z_half(i, 0) = (std::abs(d) > T(1e-30)) ? sum / d : sum;
            }

            // Backward sweep: (D + omega*U) * z = D * z_half
            DenseMatrix<T> z = DenseMatrix<T>::zeros(n, 1);
            for (i64 i = n - 1; i >= 0; --i) {
                T sum = M(i, i) * z_half(i, 0);
                for (i64 j = i + 1; j < n; ++j)
                    sum -= omega * M(i, j) * z(j, 0);
                T d = M(i, i);
                z(i, 0) = (std::abs(d) > T(1e-30)) ? sum / d : sum;
            }

            // Scale by 1/(omega*(2-omega))
            T scale = omega * (T(2) - omega);
            if (std::abs(scale) > T(1e-30)) {
                for (i64 i = 0; i < n; ++i)
                    z(i, 0) /= scale;
            }

            return z;
        };
        return P;
    }

    // Incomplete LU (ILU(0)) preconditioner from sparse matrix
    static Preconditioner ilu0(const UnifiedSparseMatrix<T>& A) {
        UnifiedSparseMatrix<T> csr = A.to_csr();
        i64 n = csr.rows();

        auto rp_ptr = std::make_shared<std::vector<i64>>(csr.outer_ptr());
        auto ci_ptr = std::make_shared<std::vector<i64>>(csr.inner_idx());
        auto lu_ptr = std::make_shared<std::vector<T>>(csr.values());

        const auto& rp = *rp_ptr;
        const auto& ci = *ci_ptr;
        auto& lu = *lu_ptr;

        // Binary search for column col in row
        auto find_idx = [&rp, &ci](i64 row, i64 col) -> i64 {
            i64 start = rp[static_cast<size_t>(row)];
            i64 end = rp[static_cast<size_t>(row + 1)];
            auto begin_it = ci.begin() + start;
            auto end_it = ci.begin() + end;
            auto it = std::lower_bound(begin_it, end_it, col);
            if (it != end_it && *it == col)
                return static_cast<i64>(std::distance(ci.begin(), it));
            return i64(-1);
        };

        // ILU(0) factorization in-place
        for (i64 i = 1; i < n; ++i) {
            i64 row_start = rp[static_cast<size_t>(i)];
            i64 row_end = rp[static_cast<size_t>(i + 1)];

            for (i64 jj = row_start; jj < row_end; ++jj) {
                i64 k = ci[static_cast<size_t>(jj)];
                if (k >= i) break;

                i64 diag_k_idx = find_idx(k, k);
                if (diag_k_idx < 0) continue;
                T diag_k = lu[static_cast<size_t>(diag_k_idx)];
                if (std::abs(diag_k) < T(1e-30)) continue;

                T factor = lu[static_cast<size_t>(jj)] / diag_k;
                lu[static_cast<size_t>(jj)] = factor;

                i64 k_start = rp[static_cast<size_t>(k)];
                i64 k_end = rp[static_cast<size_t>(k + 1)];
                for (i64 kk = k_start; kk < k_end; ++kk) {
                    i64 j = ci[static_cast<size_t>(kk)];
                    if (j <= k) continue;
                    i64 ij_idx = find_idx(i, j);
                    if (ij_idx >= 0) {
                        lu[static_cast<size_t>(ij_idx)] -=
                            factor * lu[static_cast<size_t>(kk)];
                    }
                }
            }
        }

        Preconditioner P;
        P.apply = [lu_ptr, rp_ptr, ci_ptr, n](const DenseMatrix<T>& r) -> DenseMatrix<T> {
            const auto& lu = *lu_ptr;
            const auto& rp = *rp_ptr;
            const auto& ci = *ci_ptr;
            DenseMatrix<T> z = r.clone();

            // Forward solve: L * y = r (unit diagonal)
            for (i64 i = 0; i < n; ++i) {
                i64 start = rp[static_cast<size_t>(i)];
                i64 end = rp[static_cast<size_t>(i + 1)];
                T sum = T(0);
                for (i64 jj = start; jj < end; ++jj) {
                    i64 j = ci[static_cast<size_t>(jj)];
                    if (j >= i) break;
                    sum += lu[static_cast<size_t>(jj)] * z(j, 0);
                }
                z(i, 0) -= sum;
            }

            // Backward solve: U * z = y
            for (i64 i = n - 1; i >= 0; --i) {
                i64 start = rp[static_cast<size_t>(i)];
                i64 end = rp[static_cast<size_t>(i + 1)];
                T sum = T(0);
                T diag = T(1);
                for (i64 jj = start; jj < end; ++jj) {
                    i64 j = ci[static_cast<size_t>(jj)];
                    if (j == i) {
                        diag = lu[static_cast<size_t>(jj)];
                    } else if (j > i) {
                        sum += lu[static_cast<size_t>(jj)] * z(j, 0);
                    }
                }
                z(i, 0) = (std::abs(diag) > T(1e-30))
                    ? (z(i, 0) - sum) / diag
                    : (z(i, 0) - sum);
            }

            return z;
        };
        return P;
    }
};

// ============================================================================
// ConjugateGradient<T> - Preconditioned CG for SPD systems
// ============================================================================
template <typename T>
struct ConjugateGradient {
    // Main solver: preconditioned CG
    static Result<IterationResult<T>> solve(
        const LinearOperator<T>& A,
        const DenseMatrix<T>& b,
        const DenseMatrix<T>& x0,
        const Preconditioner<T>& M,
        i64 max_iter = 1000,
        T tol = T(1e-10))
    {
        using namespace iter_detail;
        i64 n = A.rows;
        if (n != A.cols)
            return Status::invalid_argument("CG requires square operator", "iterative_solvers");
        if (b.rows() != n || b.cols() != 1)
            return Status::invalid_argument("b must be Nx1 column vector", "iterative_solvers");
        if (x0.rows() != n || x0.cols() != 1)
            return Status::invalid_argument("x0 must be Nx1 column vector", "iterative_solvers");

        IterationResult<T> result;
        result.method_name = "Preconditioned CG";
        result.x = x0.clone();

        T b_norm = vnorm(b);
        if (b_norm < T(1e-30)) {
            // Zero RHS => zero solution
            result.x = DenseMatrix<T>::zeros(n, 1);
            result.iterations = 0;
            result.residual_norm = T(0);
            result.relative_residual = T(0);
            result.converged = true;
            return result;
        }

        // r0 = b - A*x0
        DenseMatrix<T> r = b - A.apply(result.x);
        // z0 = M^{-1} * r0
        DenseMatrix<T> z = M.apply(r);
        // p0 = z0
        DenseMatrix<T> p = z.clone();

        T rz = vdot(r, z);
        T r_norm = vnorm(r);
        result.residual_history.push_back(r_norm);

        for (i64 k = 0; k < max_iter; ++k) {
            // Ap = A * p
            DenseMatrix<T> Ap = A.apply(p);
            T pAp = vdot(p, Ap);

            // Breakdown check
            if (std::abs(pAp) < T(1e-30)) {
                result.iterations = k + 1;
                result.residual_norm = r_norm;
                result.relative_residual = r_norm / b_norm;
                result.converged = (r_norm / b_norm) <= tol;
                return result;
            }

            T alpha = rz / pAp;

            // x = x + alpha * p
            vaxpy(alpha, p, result.x);
            // r = r - alpha * Ap
            vaxpy(-alpha, Ap, r);

            r_norm = vnorm(r);
            result.residual_history.push_back(r_norm);

            // Convergence check
            if (r_norm / b_norm <= tol) {
                result.iterations = k + 1;
                result.residual_norm = r_norm;
                result.relative_residual = r_norm / b_norm;
                result.converged = true;
                return result;
            }

            // z = M^{-1} * r
            z = M.apply(r);
            T rz_new = vdot(r, z);

            T beta = rz_new / rz;
            rz = rz_new;

            // p = z + beta * p
            vscal(beta, p);
            vaxpy(T(1), z, p);
        }

        result.iterations = max_iter;
        result.residual_norm = r_norm;
        result.relative_residual = r_norm / b_norm;
        result.converged = false;
        return result;
    }

    // Convenience: dense matrix, no preconditioner
    static Result<IterationResult<T>> solve(
        const DenseMatrix<T>& A,
        const DenseMatrix<T>& b,
        i64 max_iter = 1000,
        T tol = T(1e-10))
    {
        auto op = LinearOperator<T>::from_dense(A);
        auto M = Preconditioner<T>::identity(A.rows());
        auto x0 = DenseMatrix<T>::zeros(A.rows(), 1);
        return solve(op, b, x0, M, max_iter, tol);
    }

    // Convenience: sparse matrix, no preconditioner
    static Result<IterationResult<T>> solve(
        const UnifiedSparseMatrix<T>& A,
        const DenseMatrix<T>& b,
        i64 max_iter = 1000,
        T tol = T(1e-10))
    {
        auto op = LinearOperator<T>::from_sparse(A);
        auto M = Preconditioner<T>::identity(A.rows());
        auto x0 = DenseMatrix<T>::zeros(A.rows(), 1);
        return solve(op, b, x0, M, max_iter, tol);
    }
};

// ============================================================================
// GMRES<T> - Restarted GMRES for general systems
// ============================================================================
template <typename T>
struct GMRES {
    static Result<IterationResult<T>> solve(
        const LinearOperator<T>& A,
        const DenseMatrix<T>& b,
        const DenseMatrix<T>& x0,
        const Preconditioner<T>& M,
        i64 restart = 30,
        i64 max_iter = 1000,
        T tol = T(1e-10))
    {
        using namespace iter_detail;
        i64 n = A.rows;
        if (n != A.cols)
            return Status::invalid_argument("GMRES requires square operator", "iterative_solvers");
        if (b.rows() != n || b.cols() != 1)
            return Status::invalid_argument("b must be Nx1 column vector", "iterative_solvers");
        if (x0.rows() != n || x0.cols() != 1)
            return Status::invalid_argument("x0 must be Nx1 column vector", "iterative_solvers");

        IterationResult<T> result;
        result.method_name = "Restarted GMRES(" + std::to_string(restart) + ")";
        result.x = x0.clone();

        T b_norm = vnorm(b);
        if (b_norm < T(1e-30)) {
            result.x = DenseMatrix<T>::zeros(n, 1);
            result.iterations = 0;
            result.residual_norm = T(0);
            result.relative_residual = T(0);
            result.converged = true;
            return result;
        }

        i64 total_iter = 0;

        while (total_iter < max_iter) {
            // r = b - A*x
            DenseMatrix<T> r = b - A.apply(result.x);
            // Precondition: z = M^{-1} * r
            DenseMatrix<T> z = M.apply(r);
            T beta_val = vnorm(z);

            if (beta_val / b_norm <= tol) {
                result.iterations = total_iter;
                result.residual_norm = vnorm(r);
                result.relative_residual = result.residual_norm / b_norm;
                result.converged = true;
                return result;
            }

            // Determine how many Arnoldi steps this cycle
            i64 m = restart;
            if (total_iter + m > max_iter)
                m = max_iter - total_iter;

            // Krylov basis V[0..m], each is Nx1
            std::vector<DenseMatrix<T>> V(static_cast<size_t>(m + 1));
            // Upper Hessenberg H: (m+1) x m stored as dense
            DenseMatrix<T> H = DenseMatrix<T>::zeros(m + 1, m);

            // v0 = z / ||z||
            V[0] = z * (T(1) / beta_val);

            // Givens rotation storage
            std::vector<T> cs(static_cast<size_t>(m), T(0));
            std::vector<T> sn(static_cast<size_t>(m), T(0));

            // g = beta * e1 (length m+1)
            DenseMatrix<T> g = DenseMatrix<T>::zeros(m + 1, 1);
            g(0, 0) = beta_val;

            i64 j = 0;
            bool cycle_converged = false;

            for (j = 0; j < m; ++j) {
                total_iter++;

                // w = M^{-1} * A * V[j]
                DenseMatrix<T> Avj = A.apply(V[static_cast<size_t>(j)]);
                DenseMatrix<T> w = M.apply(Avj);

                // Modified Gram-Schmidt
                for (i64 i = 0; i <= j; ++i) {
                    T h_ij = vdot(w, V[static_cast<size_t>(i)]);
                    H(i, j) = h_ij;
                    vaxpy(-h_ij, V[static_cast<size_t>(i)], w);
                }

                T h_jp1_j = vnorm(w);
                H(j + 1, j) = h_jp1_j;

                if (std::abs(h_jp1_j) > T(1e-30)) {
                    V[static_cast<size_t>(j + 1)] = w * (T(1) / h_jp1_j);
                } else {
                    // Lucky breakdown: w is in span(V)
                    V[static_cast<size_t>(j + 1)] = DenseMatrix<T>::zeros(n, 1);
                }

                // Apply previous Givens rotations to column j of H
                for (i64 i = 0; i < j; ++i) {
                    T temp = cs[static_cast<size_t>(i)] * H(i, j)
                           + sn[static_cast<size_t>(i)] * H(i + 1, j);
                    H(i + 1, j) = -sn[static_cast<size_t>(i)] * H(i, j)
                                  + cs[static_cast<size_t>(i)] * H(i + 1, j);
                    H(i, j) = temp;
                }

                // Compute new Givens rotation for (j, j+1)
                T h_jj = H(j, j);
                T h_jp1j = H(j + 1, j);
                T denom = std::sqrt(h_jj * h_jj + h_jp1j * h_jp1j);
                if (std::abs(denom) < T(1e-30)) {
                    cs[static_cast<size_t>(j)] = T(1);
                    sn[static_cast<size_t>(j)] = T(0);
                } else {
                    cs[static_cast<size_t>(j)] = h_jj / denom;
                    sn[static_cast<size_t>(j)] = h_jp1j / denom;
                }

                // Apply rotation to H and g
                H(j, j) = cs[static_cast<size_t>(j)] * h_jj + sn[static_cast<size_t>(j)] * h_jp1j;
                H(j + 1, j) = T(0);

                T g_j = g(j, 0);
                g(j, 0) = cs[static_cast<size_t>(j)] * g_j;
                g(j + 1, 0) = -sn[static_cast<size_t>(j)] * g_j;

                T res_est = std::abs(g(j + 1, 0));
                result.residual_history.push_back(res_est);

                if (res_est / b_norm <= tol) {
                    cycle_converged = true;
                    j++;
                    break;
                }
            }

            // Solve upper triangular system H(0:j, 0:j) * y = g(0:j)
            DenseMatrix<T> y = DenseMatrix<T>::zeros(j, 1);
            for (i64 i = j - 1; i >= 0; --i) {
                T sum = g(i, 0);
                for (i64 k = i + 1; k < j; ++k)
                    sum -= H(i, k) * y(k, 0);
                T diag = H(i, i);
                y(i, 0) = (std::abs(diag) > T(1e-30)) ? sum / diag : sum;
            }

            // x = x + V * y
            for (i64 i = 0; i < j; ++i)
                vaxpy(y(i, 0), V[static_cast<size_t>(i)], result.x);

            if (cycle_converged) {
                DenseMatrix<T> r_final = b - A.apply(result.x);
                result.iterations = total_iter;
                result.residual_norm = vnorm(r_final);
                result.relative_residual = result.residual_norm / b_norm;
                result.converged = true;
                return result;
            }
        }

        DenseMatrix<T> r_final = b - A.apply(result.x);
        result.iterations = total_iter;
        result.residual_norm = vnorm(r_final);
        result.relative_residual = result.residual_norm / b_norm;
        result.converged = false;
        return result;
    }

    // Convenience: dense matrix
    static Result<IterationResult<T>> solve(
        const DenseMatrix<T>& A,
        const DenseMatrix<T>& b,
        i64 max_iter = 1000,
        T tol = T(1e-10))
    {
        auto op = LinearOperator<T>::from_dense(A);
        auto M = Preconditioner<T>::identity(A.rows());
        auto x0 = DenseMatrix<T>::zeros(A.rows(), 1);
        return solve(op, b, x0, M, 30, max_iter, tol);
    }

    // Convenience: sparse matrix
    static Result<IterationResult<T>> solve(
        const UnifiedSparseMatrix<T>& A,
        const DenseMatrix<T>& b,
        i64 max_iter = 1000,
        T tol = T(1e-10))
    {
        auto op = LinearOperator<T>::from_sparse(A);
        auto M = Preconditioner<T>::identity(A.rows());
        auto x0 = DenseMatrix<T>::zeros(A.rows(), 1);
        return solve(op, b, x0, M, 30, max_iter, tol);
    }
};

// ============================================================================
// BiCGSTAB<T> - Bi-Conjugate Gradient Stabilized for general systems
// ============================================================================
template <typename T>
struct BiCGSTAB {
    static Result<IterationResult<T>> solve(
        const LinearOperator<T>& A,
        const DenseMatrix<T>& b,
        const DenseMatrix<T>& x0,
        const Preconditioner<T>& M,
        i64 max_iter = 1000,
        T tol = T(1e-10))
    {
        using namespace iter_detail;
        i64 n = A.rows;
        if (n != A.cols)
            return Status::invalid_argument("BiCGSTAB requires square operator", "iterative_solvers");
        if (b.rows() != n || b.cols() != 1)
            return Status::invalid_argument("b must be Nx1 column vector", "iterative_solvers");
        if (x0.rows() != n || x0.cols() != 1)
            return Status::invalid_argument("x0 must be Nx1 column vector", "iterative_solvers");

        IterationResult<T> result;
        result.method_name = "BiCGSTAB";
        result.x = x0.clone();

        T b_norm = vnorm(b);
        if (b_norm < T(1e-30)) {
            result.x = DenseMatrix<T>::zeros(n, 1);
            result.iterations = 0;
            result.residual_norm = T(0);
            result.relative_residual = T(0);
            result.converged = true;
            return result;
        }

        // r0 = b - A*x0
        DenseMatrix<T> r = b - A.apply(result.x);
        // Choose r_hat = r0 (shadow residual)
        DenseMatrix<T> r_hat = r.clone();

        T rho = T(1);
        T alpha = T(1);
        T omega = T(1);

        DenseMatrix<T> v = DenseMatrix<T>::zeros(n, 1);
        DenseMatrix<T> p = DenseMatrix<T>::zeros(n, 1);

        T r_norm = vnorm(r);
        result.residual_history.push_back(r_norm);

        for (i64 k = 0; k < max_iter; ++k) {
            T rho_new = vdot(r_hat, r);

            // Breakdown check: rho = 0
            if (std::abs(rho_new) < T(1e-30)) {
                result.iterations = k + 1;
                result.residual_norm = vnorm(r);
                result.relative_residual = result.residual_norm / b_norm;
                result.converged = (result.relative_residual <= tol);
                return result;
            }

            T beta = (rho_new / rho) * (alpha / omega);
            rho = rho_new;

            // p = r + beta * (p - omega * v)
            for (i64 i = 0; i < n; ++i)
                p(i, 0) = r(i, 0) + beta * (p(i, 0) - omega * v(i, 0));

            // Precondition: p_hat = M^{-1} * p
            DenseMatrix<T> p_hat = M.apply(p);

            // v = A * p_hat
            v = A.apply(p_hat);

            T r_hat_v = vdot(r_hat, v);
            if (std::abs(r_hat_v) < T(1e-30)) {
                result.iterations = k + 1;
                result.residual_norm = vnorm(r);
                result.relative_residual = result.residual_norm / b_norm;
                result.converged = (result.relative_residual <= tol);
                return result;
            }

            alpha = rho / r_hat_v;

            // s = r - alpha * v
            DenseMatrix<T> s = r.clone();
            vaxpy(-alpha, v, s);

            T s_norm = vnorm(s);
            // Early convergence check on s
            if (s_norm / b_norm <= tol) {
                vaxpy(alpha, p_hat, result.x);
                result.iterations = k + 1;
                result.residual_norm = s_norm;
                result.relative_residual = s_norm / b_norm;
                result.converged = true;
                result.residual_history.push_back(s_norm);
                return result;
            }

            // Precondition: s_hat = M^{-1} * s
            DenseMatrix<T> s_hat = M.apply(s);

            // t = A * s_hat
            DenseMatrix<T> t = A.apply(s_hat);

            // omega = (t, s) / (t, t)
            T t_dot_s = vdot(t, s);
            T t_dot_t = vdot(t, t);

            // Breakdown check: omega = 0
            if (std::abs(t_dot_t) < T(1e-30)) {
                vaxpy(alpha, p_hat, result.x);
                result.iterations = k + 1;
                result.residual_norm = vnorm(s);
                result.relative_residual = result.residual_norm / b_norm;
                result.converged = (result.relative_residual <= tol);
                return result;
            }

            omega = t_dot_s / t_dot_t;

            // x = x + alpha * p_hat + omega * s_hat
            vaxpy(alpha, p_hat, result.x);
            vaxpy(omega, s_hat, result.x);

            // r = s - omega * t
            r = s.clone();
            vaxpy(-omega, t, r);

            r_norm = vnorm(r);
            result.residual_history.push_back(r_norm);

            if (r_norm / b_norm <= tol) {
                result.iterations = k + 1;
                result.residual_norm = r_norm;
                result.relative_residual = r_norm / b_norm;
                result.converged = true;
                return result;
            }

            // Breakdown check: omega = 0 after update
            if (std::abs(omega) < T(1e-30)) {
                result.iterations = k + 1;
                result.residual_norm = r_norm;
                result.relative_residual = r_norm / b_norm;
                result.converged = false;
                return result;
            }
        }

        result.iterations = max_iter;
        result.residual_norm = vnorm(r);
        result.relative_residual = result.residual_norm / b_norm;
        result.converged = false;
        return result;
    }

    // Convenience: dense matrix
    static Result<IterationResult<T>> solve(
        const DenseMatrix<T>& A, const DenseMatrix<T>& b,
        i64 max_iter = 1000, T tol = T(1e-10))
    {
        auto op = LinearOperator<T>::from_dense(A);
        auto M = Preconditioner<T>::identity(A.rows());
        auto x0 = DenseMatrix<T>::zeros(A.rows(), 1);
        return solve(op, b, x0, M, max_iter, tol);
    }

    // Convenience: sparse matrix
    static Result<IterationResult<T>> solve(
        const UnifiedSparseMatrix<T>& A, const DenseMatrix<T>& b,
        i64 max_iter = 1000, T tol = T(1e-10))
    {
        auto op = LinearOperator<T>::from_sparse(A);
        auto M = Preconditioner<T>::identity(A.rows());
        auto x0 = DenseMatrix<T>::zeros(A.rows(), 1);
        return solve(op, b, x0, M, max_iter, tol);
    }
};

// ============================================================================
// StationaryIterative<T> - Jacobi, Gauss-Seidel, SOR
// ============================================================================
template <typename T>
struct StationaryIterative {
    // Jacobi iteration
    static Result<IterationResult<T>> jacobi(
        const DenseMatrix<T>& A, const DenseMatrix<T>& b,
        i64 max_iter = 1000, T tol = T(1e-10))
    {
        using namespace iter_detail;
        i64 n = A.rows();
        if (n != A.cols())
            return Status::invalid_argument("Jacobi requires square matrix", "iterative_solvers");
        if (b.rows() != n || b.cols() != 1)
            return Status::invalid_argument("b must be Nx1 column vector", "iterative_solvers");

        IterationResult<T> result;
        result.method_name = "Jacobi";
        result.x = DenseMatrix<T>::zeros(n, 1);

        T b_norm = vnorm(b);
        if (b_norm < T(1e-30)) {
            result.iterations = 0;
            result.residual_norm = T(0);
            result.relative_residual = T(0);
            result.converged = true;
            return result;
        }

        DenseMatrix<T> x_new = DenseMatrix<T>::zeros(n, 1);

        for (i64 k = 0; k < max_iter; ++k) {
            for (i64 i = 0; i < n; ++i) {
                T sum = b(i, 0);
                for (i64 j = 0; j < n; ++j) {
                    if (j != i)
                        sum -= A(i, j) * result.x(j, 0);
                }
                T d = A(i, i);
                x_new(i, 0) = (std::abs(d) > T(1e-30)) ? sum / d : sum;
            }
            result.x = x_new.clone();

            // Compute residual: r = b - A*x
            DenseMatrix<T> r = b.clone();
            for (i64 i = 0; i < n; ++i) {
                T sum = T(0);
                for (i64 j = 0; j < n; ++j)
                    sum += A(i, j) * result.x(j, 0);
                r(i, 0) = b(i, 0) - sum;
            }
            T r_norm = vnorm(r);
            result.residual_history.push_back(r_norm);

            if (r_norm / b_norm <= tol) {
                result.iterations = k + 1;
                result.residual_norm = r_norm;
                result.relative_residual = r_norm / b_norm;
                result.converged = true;
                return result;
            }
        }

        T r_norm = result.residual_history.empty() ? T(0) : result.residual_history.back();
        result.iterations = max_iter;
        result.residual_norm = r_norm;
        result.relative_residual = r_norm / b_norm;
        result.converged = false;
        return result;
    }

    // Gauss-Seidel iteration
    static Result<IterationResult<T>> gauss_seidel(
        const DenseMatrix<T>& A, const DenseMatrix<T>& b,
        i64 max_iter = 1000, T tol = T(1e-10))
    {
        return sor(A, b, T(1.0), max_iter, tol);
    }

    // SOR (Successive Over-Relaxation)
    static Result<IterationResult<T>> sor(
        const DenseMatrix<T>& A, const DenseMatrix<T>& b,
        T omega = T(1.5), i64 max_iter = 1000, T tol = T(1e-10))
    {
        using namespace iter_detail;
        i64 n = A.rows();
        if (n != A.cols())
            return Status::invalid_argument("SOR requires square matrix", "iterative_solvers");
        if (b.rows() != n || b.cols() != 1)
            return Status::invalid_argument("b must be Nx1 column vector", "iterative_solvers");

        IterationResult<T> result;
        result.method_name = "SOR(omega=" + std::to_string(static_cast<double>(omega)) + ")";
        result.x = DenseMatrix<T>::zeros(n, 1);

        T b_norm = vnorm(b);
        if (b_norm < T(1e-30)) {
            result.iterations = 0;
            result.residual_norm = T(0);
            result.relative_residual = T(0);
            result.converged = true;
            return result;
        }

        for (i64 k = 0; k < max_iter; ++k) {
            for (i64 i = 0; i < n; ++i) {
                T sigma = T(0);
                for (i64 j = 0; j < n; ++j) {
                    if (j != i)
                        sigma += A(i, j) * result.x(j, 0);
                }
                T d = A(i, i);
                T x_gs = (std::abs(d) > T(1e-30))
                    ? (b(i, 0) - sigma) / d
                    : (b(i, 0) - sigma);
                result.x(i, 0) = (T(1) - omega) * result.x(i, 0) + omega * x_gs;
            }

            // Compute residual
            DenseMatrix<T> r = b.clone();
            for (i64 i = 0; i < n; ++i) {
                T sum = T(0);
                for (i64 j = 0; j < n; ++j)
                    sum += A(i, j) * result.x(j, 0);
                r(i, 0) = b(i, 0) - sum;
            }
            T r_norm = vnorm(r);
            result.residual_history.push_back(r_norm);

            if (r_norm / b_norm <= tol) {
                result.iterations = k + 1;
                result.residual_norm = r_norm;
                result.relative_residual = r_norm / b_norm;
                result.converged = true;
                return result;
            }
        }

        T r_norm = result.residual_history.empty() ? T(0) : result.residual_history.back();
        result.iterations = max_iter;
        result.residual_norm = r_norm;
        result.relative_residual = r_norm / b_norm;
        result.converged = false;
        return result;
    }
};

} // namespace hola::algo

