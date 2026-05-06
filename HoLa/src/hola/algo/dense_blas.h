// hola/algo/dense_blas.h - BLAS-equivalent operations for DenseMatrix
#pragma once

#include "hola/algo/dense_matrix.h"
#include "hola/algo/types.h"
#include "hola/core/status.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace hola::algo {

// ============================================================================
// Internal helpers
// ============================================================================
namespace detail {

template <typename T>
inline bool is_vector(const DenseMatrix<T>& m) {
    return m.rows() == 1 || m.cols() == 1;
}

template <typename T>
inline i64 vec_len(const DenseMatrix<T>& m) {
    return m.rows() == 1 ? m.cols() : m.rows();
}

// Linear element access for vectors stored as Nx1 or 1xN
template <typename T>
inline const T& vec_elem(const DenseMatrix<T>& m, i64 i) {
    return m.rows() == 1 ? m(0, i) : m(i, 0);
}

template <typename T>
inline T& vec_elem_mut(DenseMatrix<T>& m, i64 i) {
    return m.rows() == 1 ? m(0, i) : m(i, 0);
}

} // namespace detail

// ============================================================================
// Level 1 BLAS (vector-vector)
// ============================================================================

// dot - dot product of two vectors
template <typename T>
Result<T> dot(const DenseMatrix<T>& x, const DenseMatrix<T>& y) {
    if (!detail::is_vector(x) || !detail::is_vector(y))
        return Status::invalid_argument("dot: arguments must be vectors", "dense_blas");
    const i64 n = detail::vec_len(x);
    if (n != detail::vec_len(y))
        return Status::invalid_argument("dot: vector lengths must match", "dense_blas");

    T sum{0};
    for (i64 i = 0; i < n; ++i)
        sum += detail::vec_elem(x, i) * detail::vec_elem(y, i);
    return sum;
}

// nrm2 - Euclidean norm
template <typename T>
Result<T> nrm2(const DenseMatrix<T>& x) {
    if (!detail::is_vector(x))
        return Status::invalid_argument("nrm2: argument must be a vector", "dense_blas");
    const i64 n = detail::vec_len(x);

    // Use scaled summation to avoid overflow
    T scale{0};
    T ssq{1};
    for (i64 i = 0; i < n; ++i) {
        T val = detail::vec_elem(x, i);
        if (val != T{0}) {
            T abs_val = std::abs(val);
            if (scale < abs_val) {
                T ratio = scale / abs_val;
                ssq = T{1} + ssq * ratio * ratio;
                scale = abs_val;
            } else {
                T ratio = abs_val / scale;
                ssq += ratio * ratio;
            }
        }
    }
    return scale * std::sqrt(ssq);
}

// asum - sum of absolute values
template <typename T>
Result<T> asum(const DenseMatrix<T>& x) {
    if (!detail::is_vector(x))
        return Status::invalid_argument("asum: argument must be a vector", "dense_blas");
    const i64 n = detail::vec_len(x);

    T sum{0};
    for (i64 i = 0; i < n; ++i)
        sum += std::abs(detail::vec_elem(x, i));
    return sum;
}

// axpy - y = alpha*x + y
template <typename T>
Result<void> axpy(T alpha, const DenseMatrix<T>& x, DenseMatrix<T>& y) {
    if (!detail::is_vector(x) || !detail::is_vector(y))
        return Status::invalid_argument("axpy: arguments must be vectors", "dense_blas");
    const i64 n = detail::vec_len(x);
    if (n != detail::vec_len(y))
        return Status::invalid_argument("axpy: vector lengths must match", "dense_blas");

    if (alpha == T{0}) return Result<void>{};
    for (i64 i = 0; i < n; ++i)
        detail::vec_elem_mut(y, i) += alpha * detail::vec_elem(x, i);
    return Result<void>{};
}

// scal - x = alpha*x
template <typename T>
Result<void> scal(T alpha, DenseMatrix<T>& x) {
    if (!detail::is_vector(x))
        return Status::invalid_argument("scal: argument must be a vector", "dense_blas");
    const i64 n = detail::vec_len(x);

    if (alpha == T{0}) {
        for (i64 i = 0; i < n; ++i)
            detail::vec_elem_mut(x, i) = T{0};
    } else {
        for (i64 i = 0; i < n; ++i)
            detail::vec_elem_mut(x, i) *= alpha;
    }
    return Result<void>{};
}

// iamax - index of element with max absolute value
template <typename T>
Result<i64> iamax(const DenseMatrix<T>& x) {
    if (!detail::is_vector(x))
        return Status::invalid_argument("iamax: argument must be a vector", "dense_blas");
    const i64 n = detail::vec_len(x);
    if (n == 0)
        return Status::invalid_argument("iamax: vector must be non-empty", "dense_blas");

    i64 idx = 0;
    T max_val = std::abs(detail::vec_elem(x, 0));
    for (i64 i = 1; i < n; ++i) {
        T abs_val = std::abs(detail::vec_elem(x, i));
        if (abs_val > max_val) {
            max_val = abs_val;
            idx = i;
        }
    }
    return idx;
}

// ============================================================================
// Level 2 BLAS (matrix-vector)
// ============================================================================

// gemv - y = alpha*A*x + beta*y
template <typename T>
Result<void> gemv(T alpha, const DenseMatrix<T>& A, const DenseMatrix<T>& x,
                  T beta, DenseMatrix<T>& y) {
    if (!detail::is_vector(x))
        return Status::invalid_argument("gemv: x must be a vector", "dense_blas");
    if (!detail::is_vector(y))
        return Status::invalid_argument("gemv: y must be a vector", "dense_blas");

    const i64 m = A.rows();
    const i64 n = A.cols();

    if (detail::vec_len(x) != n)
        return Status::invalid_argument("gemv: A columns must match x length", "dense_blas");
    if (detail::vec_len(y) != m)
        return Status::invalid_argument("gemv: A rows must match y length", "dense_blas");

    // Scale y by beta first
    if (beta == T{0}) {
        for (i64 i = 0; i < m; ++i)
            detail::vec_elem_mut(y, i) = T{0};
    } else if (beta != T{1}) {
        for (i64 i = 0; i < m; ++i)
            detail::vec_elem_mut(y, i) *= beta;
    }

    if (alpha == T{0}) return Result<void>{};

    // y += alpha * A * x
    for (i64 i = 0; i < m; ++i) {
        T sum{0};
        for (i64 j = 0; j < n; ++j)
            sum += A(i, j) * detail::vec_elem(x, j);
        detail::vec_elem_mut(y, i) += alpha * sum;
    }
    return Result<void>{};
}

// trmv - triangular matrix-vector multiply: x = A*x
template <typename T>
Result<void> trmv(const DenseMatrix<T>& A, DenseMatrix<T>& x,
                  bool upper, bool unit_diag) {
    if (A.rows() != A.cols())
        return Status::invalid_argument("trmv: A must be square", "dense_blas");
    if (!detail::is_vector(x))
        return Status::invalid_argument("trmv: x must be a vector", "dense_blas");

    const i64 n = A.rows();
    if (detail::vec_len(x) != n)
        return Status::invalid_argument("trmv: A dimension must match x length", "dense_blas");

    if (upper) {
        // Forward substitution for upper triangular
        for (i64 i = 0; i < n; ++i) {
            T sum = unit_diag ? detail::vec_elem(x, i) : A(i, i) * detail::vec_elem(x, i);
            for (i64 j = i + 1; j < n; ++j)
                sum += A(i, j) * detail::vec_elem(x, j);
            detail::vec_elem_mut(x, i) = sum;
        }
    } else {
        // Backward for lower triangular (process from bottom)
        for (i64 i = n - 1; i >= 0; --i) {
            T sum = unit_diag ? detail::vec_elem(x, i) : A(i, i) * detail::vec_elem(x, i);
            for (i64 j = 0; j < i; ++j)
                sum += A(i, j) * detail::vec_elem(x, j);
            detail::vec_elem_mut(x, i) = sum;
        }
    }
    return Result<void>{};
}

// ger - rank-1 update: A = alpha*x*y^T + A
template <typename T>
Result<void> ger(T alpha, const DenseMatrix<T>& x, const DenseMatrix<T>& y,
                 DenseMatrix<T>& A) {
    if (!detail::is_vector(x) || !detail::is_vector(y))
        return Status::invalid_argument("ger: x and y must be vectors", "dense_blas");

    const i64 m = detail::vec_len(x);
    const i64 n = detail::vec_len(y);

    if (A.rows() != m || A.cols() != n)
        return Status::invalid_argument("ger: A dimensions must match x and y lengths", "dense_blas");

    if (alpha == T{0}) return Result<void>{};

    for (i64 i = 0; i < m; ++i) {
        const T ax_i = alpha * detail::vec_elem(x, i);
        for (i64 j = 0; j < n; ++j)
            A(i, j) += ax_i * detail::vec_elem(y, j);
    }
    return Result<void>{};
}

// ============================================================================
// Level 3 BLAS (matrix-matrix)
// ============================================================================

// gemm - C = alpha*A*B + beta*C  (cache-friendly blocked algorithm)
template <typename T>
Result<void> gemm(T alpha, const DenseMatrix<T>& A, const DenseMatrix<T>& B,
                  T beta, DenseMatrix<T>& C) {
    const i64 m = A.rows();
    const i64 k = A.cols();
    const i64 n = B.cols();

    if (B.rows() != k)
        return Status::invalid_argument("gemm: A columns must match B rows", "dense_blas");
    if (C.rows() != m || C.cols() != n)
        return Status::invalid_argument("gemm: C dimensions must be A.rows x B.cols", "dense_blas");

    // Scale C by beta
    if (beta == T{0}) {
        for (i64 i = 0; i < m; ++i)
            for (i64 j = 0; j < n; ++j)
                C(i, j) = T{0};
    } else if (beta != T{1}) {
        for (i64 i = 0; i < m; ++i)
            for (i64 j = 0; j < n; ++j)
                C(i, j) *= beta;
    }

    if (alpha == T{0}) return Result<void>{};

    // Blocked matrix multiply for cache efficiency
    constexpr i64 block_size = 64;

    for (i64 ii = 0; ii < m; ii += block_size) {
        const i64 i_end = (std::min)(ii + block_size, m);
        for (i64 kk = 0; kk < k; kk += block_size) {
            const i64 k_end = (std::min)(kk + block_size, k);
            for (i64 jj = 0; jj < n; jj += block_size) {
                const i64 j_end = (std::min)(jj + block_size, n);

                // Micro-kernel: multiply block A[ii:i_end, kk:k_end] * B[kk:k_end, jj:j_end]
                for (i64 i = ii; i < i_end; ++i) {
                    for (i64 p = kk; p < k_end; ++p) {
                        const T a_ip = alpha * A(i, p);
                        for (i64 j = jj; j < j_end; ++j) {
                            C(i, j) += a_ip * B(p, j);
                        }
                    }
                }
            }
        }
    }
    return Result<void>{};
}

// trmm - triangular matrix-matrix multiply: B = alpha*op(A)*B or B = alpha*B*op(A)
template <typename T>
Result<void> trmm(T alpha, const DenseMatrix<T>& A, DenseMatrix<T>& B,
                  bool left, bool upper, bool unit_diag) {
    if (A.rows() != A.cols())
        return Status::invalid_argument("trmm: A must be square", "dense_blas");

    const i64 m = B.rows();
    const i64 n = B.cols();

    if (left && A.rows() != m)
        return Status::invalid_argument("trmm: left multiply requires A.rows == B.rows", "dense_blas");
    if (!left && A.rows() != n)
        return Status::invalid_argument("trmm: right multiply requires A.rows == B.cols", "dense_blas");

    if (left) {
        // B = alpha * A * B  where A is triangular
        // Work with a temporary row to avoid aliasing
        if (upper) {
            for (i64 i = 0; i < m; ++i) {
                // Compute row i of the result
                for (i64 j = 0; j < n; ++j) {
                    T sum{0};
                    // Upper triangular: A(i,p) is nonzero for p >= i
                    const i64 p_start = unit_diag ? i + 1 : i;
                    if (unit_diag) sum = B(i, j);
                    for (i64 p = p_start; p < m; ++p)
                        sum += A(i, p) * B(p, j);
                    B(i, j) = alpha * sum;
                }
            }
        } else {
            // Lower triangular: process rows from bottom to top to avoid aliasing
            for (i64 i = m - 1; i >= 0; --i) {
                for (i64 j = 0; j < n; ++j) {
                    T sum{0};
                    for (i64 p = 0; p < (unit_diag ? i : i + 1); ++p)
                        sum += A(i, p) * B(p, j);
                    if (unit_diag) sum += B(i, j);
                    B(i, j) = alpha * sum;
                }
            }
        }
    } else {
        // B = alpha * B * A  where A is triangular
        if (upper) {
            // Process columns from right to left
            for (i64 j = n - 1; j >= 0; --j) {
                for (i64 i = 0; i < m; ++i) {
                    T sum{0};
                    for (i64 p = 0; p < (unit_diag ? j : j + 1); ++p)
                        sum += B(i, p) * A(p, j);
                    if (unit_diag) sum += B(i, j);
                    B(i, j) = alpha * sum;
                }
            }
        } else {
            // Process columns from left to right
            for (i64 j = 0; j < n; ++j) {
                for (i64 i = 0; i < m; ++i) {
                    T sum{0};
                    const i64 p_start = unit_diag ? j + 1 : j;
                    if (unit_diag) sum = B(i, j);
                    for (i64 p = p_start; p < n; ++p)
                        sum += B(i, p) * A(p, j);
                    B(i, j) = alpha * sum;
                }
            }
        }
    }
    return Result<void>{};
}

// syrk - symmetric rank-k update: C = alpha*A*A^T + beta*C
template <typename T>
Result<void> syrk(T alpha, const DenseMatrix<T>& A, T beta,
                  DenseMatrix<T>& C, bool upper) {
    const i64 n = A.rows();
    const i64 k = A.cols();

    if (C.rows() != n || C.cols() != n)
        return Status::invalid_argument("syrk: C must be n x n where n = A.rows", "dense_blas");

    // Scale C by beta
    if (beta == T{0}) {
        for (i64 i = 0; i < n; ++i)
            for (i64 j = 0; j < n; ++j)
                C(i, j) = T{0};
    } else if (beta != T{1}) {
        for (i64 i = 0; i < n; ++i)
            for (i64 j = 0; j < n; ++j)
                C(i, j) *= beta;
    }

    if (alpha == T{0}) return Result<void>{};

    // C += alpha * A * A^T, only filling the specified triangle
    if (upper) {
        for (i64 i = 0; i < n; ++i) {
            for (i64 j = i; j < n; ++j) {
                T sum{0};
                for (i64 p = 0; p < k; ++p)
                    sum += A(i, p) * A(j, p);
                C(i, j) += alpha * sum;
            }
        }
        // Mirror upper to lower for a complete symmetric matrix
        for (i64 i = 0; i < n; ++i)
            for (i64 j = i + 1; j < n; ++j)
                C(j, i) = C(i, j);
    } else {
        for (i64 i = 0; i < n; ++i) {
            for (i64 j = 0; j <= i; ++j) {
                T sum{0};
                for (i64 p = 0; p < k; ++p)
                    sum += A(i, p) * A(j, p);
                C(i, j) += alpha * sum;
            }
        }
        // Mirror lower to upper
        for (i64 i = 0; i < n; ++i)
            for (i64 j = i + 1; j < n; ++j)
                C(i, j) = C(j, i);
    }
    return Result<void>{};
}

// ============================================================================
// Utility functions
// ============================================================================

// transpose - create a new transposed matrix
template <typename T>
DenseMatrix<T> transpose(const DenseMatrix<T>& A) {
    const i64 m = A.rows();
    const i64 n = A.cols();
    auto result = DenseMatrix<T>::zeros(n, m);
    for (i64 i = 0; i < m; ++i)
        for (i64 j = 0; j < n; ++j)
            result(j, i) = A(i, j);
    return result;
}

// trace - sum of diagonal elements
template <typename T>
Result<T> trace(const DenseMatrix<T>& A) {
    if (A.rows() != A.cols())
        return Status::invalid_argument("trace: matrix must be square", "dense_blas");
    const i64 n = A.rows();
    T sum{0};
    for (i64 i = 0; i < n; ++i)
        sum += A(i, i);
    return sum;
}

// frobenius_norm - sqrt(sum of squares of all elements)
template <typename T>
Result<T> frobenius_norm(const DenseMatrix<T>& A) {
    const i64 m = A.rows();
    const i64 n = A.cols();
    if (m == 0 || n == 0)
        return Status::invalid_argument("frobenius_norm: matrix must be non-empty", "dense_blas");

    // Scaled summation to avoid overflow
    T scale{0};
    T ssq{1};
    for (i64 i = 0; i < m; ++i) {
        for (i64 j = 0; j < n; ++j) {
            T val = A(i, j);
            if (val != T{0}) {
                T abs_val = std::abs(val);
                if (scale < abs_val) {
                    T ratio = scale / abs_val;
                    ssq = T{1} + ssq * ratio * ratio;
                    scale = abs_val;
                } else {
                    T ratio = abs_val / scale;
                    ssq += ratio * ratio;
                }
            }
        }
    }
    return scale * std::sqrt(ssq);
}

// infinity_norm - max row sum of absolute values
template <typename T>
Result<T> infinity_norm(const DenseMatrix<T>& A) {
    const i64 m = A.rows();
    const i64 n = A.cols();
    if (m == 0 || n == 0)
        return Status::invalid_argument("infinity_norm: matrix must be non-empty", "dense_blas");

    T max_row_sum{0};
    for (i64 i = 0; i < m; ++i) {
        T row_sum{0};
        for (i64 j = 0; j < n; ++j)
            row_sum += std::abs(A(i, j));
        if (row_sum > max_row_sum)
            max_row_sum = row_sum;
    }
    return max_row_sum;
}

// one_norm - max column sum of absolute values
template <typename T>
Result<T> one_norm(const DenseMatrix<T>& A) {
    const i64 m = A.rows();
    const i64 n = A.cols();
    if (m == 0 || n == 0)
        return Status::invalid_argument("one_norm: matrix must be non-empty", "dense_blas");

    T max_col_sum{0};
    for (i64 j = 0; j < n; ++j) {
        T col_sum{0};
        for (i64 i = 0; i < m; ++i)
            col_sum += std::abs(A(i, j));
        if (col_sum > max_col_sum)
            max_col_sum = col_sum;
    }
    return max_col_sum;
}

} // namespace hola::algo
