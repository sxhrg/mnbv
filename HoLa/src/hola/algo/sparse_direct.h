// hola/algo/sparse_direct.h - Sparse direct solvers
// 专题09: 稀疏直接法
#pragma once

#include "hola/algo/types.h"
#include "hola/algo/dense_matrix.h"
#include "hola/algo/sparse_matrix.h"
#include "hola/core/status.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <queue>
#include <sstream>
#include <string>
#include <vector>

namespace hola::algo {

// Forward declarations
template <typename T> struct SymbolicAnalysis;
template <typename T> struct SparseLU;
template <typename T> struct SparseCholesky;
template <typename T> struct SparseTriangularSolve;
template <typename T> struct FillReducingOrder;
template <typename T> struct SparseMemoryBudget;

// ============================================================================
// Internal helpers
// ============================================================================
namespace sparse_direct_detail {

template <typename T>
struct CscArrays {
    std::vector<i64> col_ptr;
    std::vector<i64> row_idx;
    std::vector<T>   values;
    i64 rows, cols, nnz;

    static CscArrays from_matrix(const UnifiedSparseMatrix<T>& A) {
        auto csc = A.to_csc();
        CscArrays result;
        result.col_ptr = csc.outer_ptr();
        result.row_idx = csc.inner_idx();
        result.values  = csc.values();
        result.rows    = csc.rows();
        result.cols    = csc.cols();
        result.nnz     = csc.nnz();
        return result;
    }
};

template <typename T>
struct CsrArrays {
    std::vector<i64> row_ptr;
    std::vector<i64> col_idx;
    std::vector<T>   values;
    i64 rows, cols, nnz;

    static CsrArrays from_matrix(const UnifiedSparseMatrix<T>& A) {
        auto csr = A.to_csr();
        CsrArrays result;
        result.row_ptr = csr.outer_ptr();
        result.col_idx = csr.inner_idx();
        result.values  = csr.values();
        result.rows    = csr.rows();
        result.cols    = csr.cols();
        result.nnz     = csr.nnz();
        return result;
    }
};

template <typename T>
UnifiedSparseMatrix<T> build_csc(i64 rows, i64 cols,
                                  const std::vector<i64>& col_ptr,
                                  const std::vector<i64>& row_idx,
                                  const std::vector<T>& values)
{
    std::vector<i64> r_idx, c_idx;
    std::vector<T> vals;
    i64 nnz_count = static_cast<i64>(values.size());
    r_idx.reserve(static_cast<size_t>(nnz_count));
    c_idx.reserve(static_cast<size_t>(nnz_count));
    vals.reserve(static_cast<size_t>(nnz_count));
    for (i64 c = 0; c < cols; ++c) {
        i64 start = col_ptr[static_cast<size_t>(c)];
        i64 end   = col_ptr[static_cast<size_t>(c + 1)];
        for (i64 j = start; j < end; ++j) {
            r_idx.push_back(row_idx[static_cast<size_t>(j)]);
            c_idx.push_back(c);
            vals.push_back(values[static_cast<size_t>(j)]);
        }
    }
    return UnifiedSparseMatrix<T>::from_triplets(rows, cols, r_idx, c_idx, vals, SparseFormat::Csc);
}

template <typename T>
UnifiedSparseMatrix<T> build_csr(i64 rows, i64 cols,
                                  const std::vector<i64>& row_ptr,
                                  const std::vector<i64>& col_idx,
                                  const std::vector<T>& values)
{
    std::vector<i64> r_idx, c_idx;
    std::vector<T> vals;
    i64 nnz_count = static_cast<i64>(values.size());
    r_idx.reserve(static_cast<size_t>(nnz_count));
    c_idx.reserve(static_cast<size_t>(nnz_count));
    vals.reserve(static_cast<size_t>(nnz_count));
    for (i64 r = 0; r < rows; ++r) {
        i64 start = row_ptr[static_cast<size_t>(r)];
        i64 end   = row_ptr[static_cast<size_t>(r + 1)];
        for (i64 j = start; j < end; ++j) {
            r_idx.push_back(r);
            c_idx.push_back(col_idx[static_cast<size_t>(j)]);
            vals.push_back(values[static_cast<size_t>(j)]);
        }
    }
    return UnifiedSparseMatrix<T>::from_triplets(rows, cols, r_idx, c_idx, vals, SparseFormat::Csr);
}

template <typename T>
std::vector<std::vector<i64>> build_adjacency(const CsrArrays<T>& csr) {
    i64 n = csr.rows;
    std::vector<std::vector<i64>> adj(static_cast<size_t>(n));
    for (i64 r = 0; r < n; ++r) {
        i64 start = csr.row_ptr[static_cast<size_t>(r)];
        i64 end   = csr.row_ptr[static_cast<size_t>(r + 1)];
        for (i64 j = start; j < end; ++j) {
            i64 c = csr.col_idx[static_cast<size_t>(j)];
            if (c != r) adj[static_cast<size_t>(r)].push_back(c);
        }
    }
    return adj;
}

inline std::pair<std::vector<i64>, i64> bfs_traverse(
    const std::vector<std::vector<i64>>& adj, i64 start, i64 n)
{
    std::vector<i64> dist(static_cast<size_t>(n), -1);
    std::queue<i64> q;
    dist[static_cast<size_t>(start)] = 0;
    q.push(start);
    i64 last = start;
    while (!q.empty()) {
        i64 u = q.front(); q.pop();
        last = u;
        for (i64 v : adj[static_cast<size_t>(u)]) {
            if (dist[static_cast<size_t>(v)] < 0) {
                dist[static_cast<size_t>(v)] = dist[static_cast<size_t>(u)] + 1;
                q.push(v);
            }
        }
    }
    return {dist, last};
}

inline i64 find_pseudo_peripheral(const std::vector<std::vector<i64>>& adj, i64 n) {
    if (n == 0) return 0;
    i64 start = 0;
    i64 min_deg = static_cast<i64>(adj[0].size());
    for (i64 i = 1; i < n; ++i) {
        i64 deg = static_cast<i64>(adj[static_cast<size_t>(i)].size());
        if (deg < min_deg) { min_deg = deg; start = i; }
    }
    for (int iter = 0; iter < 10; ++iter) {
        auto [dist, last] = bfs_traverse(adj, start, n);
        if (last == start) break;
        auto [dist2, last2] = bfs_traverse(adj, last, n);
        (void)last2;
        if (dist2[static_cast<size_t>(start)] <= dist[static_cast<size_t>(last)]) {
            start = last; break;
        }
        start = last;
    }
    return start;
}

} // namespace sparse_direct_detail

// ============================================================================
// SymbolicAnalysis<T>
// ============================================================================
template <typename T>
struct SymbolicAnalysis {
    std::vector<i64> elimination_tree;  // etree[j] = parent of j (-1 for root)
    std::vector<i64> post_order;        // postorder traversal
    std::vector<i64> column_counts;     // nonzeros per column in L
    i64 nnz_L = 0;                      // predicted nnz in L factor
    i64 rows = 0, cols = 0;

    static Result<SymbolicAnalysis> analyze(const UnifiedSparseMatrix<T>& A) {
        if (A.rows() != A.cols()) {
            return Status::invalid_argument(
                "SymbolicAnalysis requires square matrix, got "
                + std::to_string(A.rows()) + "x" + std::to_string(A.cols()),
                "sparse_direct");
        }

        i64 n = A.rows();
        SymbolicAnalysis result;
        result.rows = n;
        result.cols = n;

        if (n == 0) {
            result.nnz_L = 0;
            return result;
        }

        // Convert to CSC for column-oriented elimination tree construction
        auto csc = sparse_direct_detail::CscArrays<T>::from_matrix(A);

        // Build elimination tree using union-find on CSC lower triangle
        result.elimination_tree.assign(static_cast<size_t>(n), -1);
        std::vector<i64> ancestor(static_cast<size_t>(n), -1);

        for (i64 j = 0; j < n; ++j) {
            i64 start = csc.col_ptr[static_cast<size_t>(j)];
            i64 end   = csc.col_ptr[static_cast<size_t>(j + 1)];

            for (i64 p = start; p < end; ++p) {
                i64 i = csc.row_idx[static_cast<size_t>(p)];
                if (i <= j) continue; // only lower triangle

                i64 r = i;
                while (ancestor[static_cast<size_t>(r)] != -1 &&
                       ancestor[static_cast<size_t>(r)] != j) {
                    i64 next = ancestor[static_cast<size_t>(r)];
                    ancestor[static_cast<size_t>(r)] = j;
                    r = next;
                }
                if (ancestor[static_cast<size_t>(r)] != j) {
                    ancestor[static_cast<size_t>(r)] = j;
                    if (result.elimination_tree[static_cast<size_t>(r)] == -1) {
                        result.elimination_tree[static_cast<size_t>(r)] = j;
                    }
                }
            }

            // Also handle upper triangle entries (for non-symmetric patterns)
            for (i64 p = start; p < end; ++p) {
                i64 i = csc.row_idx[static_cast<size_t>(p)];
                if (i >= j) continue;
                i64 r = i;
                while (ancestor[static_cast<size_t>(r)] != -1 &&
                       ancestor[static_cast<size_t>(r)] != j) {
                    i64 next = ancestor[static_cast<size_t>(r)];
                    ancestor[static_cast<size_t>(r)] = j;
                    r = next;
                }
                if (ancestor[static_cast<size_t>(r)] != j) {
                    ancestor[static_cast<size_t>(r)] = j;
                    if (result.elimination_tree[static_cast<size_t>(r)] == -1) {
                        result.elimination_tree[static_cast<size_t>(r)] = j;
                    }
                }
            }
        }

        // Compute postorder traversal
        result.post_order.reserve(static_cast<size_t>(n));
        {
            std::vector<std::vector<i64>> children(static_cast<size_t>(n));
            std::vector<i64> roots;
            for (i64 j = 0; j < n; ++j) {
                i64 parent = result.elimination_tree[static_cast<size_t>(j)];
                if (parent == -1) roots.push_back(j);
                else children[static_cast<size_t>(parent)].push_back(j);
            }
            struct Frame { i64 node; size_t child_idx; };
            std::vector<Frame> stk;
            for (i64 root : roots) {
                stk.push_back({root, 0});
                while (!stk.empty()) {
                    auto& top = stk.back();
                    auto& ch = children[static_cast<size_t>(top.node)];
                    if (top.child_idx < ch.size()) {
                        i64 child = ch[top.child_idx++];
                        stk.push_back({child, 0});
                    } else {
                        result.post_order.push_back(top.node);
                        stk.pop_back();
                    }
                }
            }
        }

        // Compute column counts via skeleton path counting
        result.column_counts.assign(static_cast<size_t>(n), 1); // diagonal entry
        {
            std::vector<i64> marker(static_cast<size_t>(n), -1);
            for (i64 j = 0; j < n; ++j) {
                marker[static_cast<size_t>(j)] = j;
                i64 start = csc.col_ptr[static_cast<size_t>(j)];
                i64 end   = csc.col_ptr[static_cast<size_t>(j + 1)];
                for (i64 p = start; p < end; ++p) {
                    i64 i = csc.row_idx[static_cast<size_t>(p)];
                    if (i <= j) continue;
                    i64 node = i;
                    while (node != -1 && node != j && marker[static_cast<size_t>(node)] != j) {
                        marker[static_cast<size_t>(node)] = j;
                        result.column_counts[static_cast<size_t>(node)]++;
                        node = result.elimination_tree[static_cast<size_t>(node)];
                    }
                }
            }
        }

        result.nnz_L = 0;
        for (i64 j = 0; j < n; ++j)
            result.nnz_L += result.column_counts[static_cast<size_t>(j)];

        return result;
    }

    std::string describe() const {
        std::ostringstream os;
        os << "SymbolicAnalysis " << rows << "x" << cols
           << " nnz_L=" << nnz_L;
        if (!elimination_tree.empty()) {
            i64 root_count = 0;
            for (auto p : elimination_tree) if (p == -1) root_count++;
            os << " etree_roots=" << root_count;
        }
        return os.str();
    }
};

// ============================================================================
// SparseTriangularSolve<T>
// ============================================================================
template <typename T>
struct SparseTriangularSolve {
    // Solve L*x = b where L is sparse lower triangular, b is dense
    static Result<DenseMatrix<T>> forward_solve(
        const UnifiedSparseMatrix<T>& L, const DenseMatrix<T>& b)
    {
        i64 n = L.rows();
        if (n != L.cols())
            return Status::invalid_argument("forward_solve: L must be square", "sparse_direct");
        if (n != b.rows())
            return Status::invalid_argument("forward_solve: dimension mismatch", "sparse_direct");

        i64 nrhs = b.cols();
        DenseMatrix<T> x = b.clone();

        auto csc = sparse_direct_detail::CscArrays<T>::from_matrix(L);

        // Column-oriented forward substitution
        for (i64 j = 0; j < n; ++j) {
            i64 col_start = csc.col_ptr[static_cast<size_t>(j)];
            i64 col_end   = csc.col_ptr[static_cast<size_t>(j + 1)];

            // Find diagonal entry
            T diag = T(0);
            i64 diag_pos = -1;
            for (i64 p = col_start; p < col_end; ++p) {
                if (csc.row_idx[static_cast<size_t>(p)] == j) {
                    diag = csc.values[static_cast<size_t>(p)];
                    diag_pos = p;
                    break;
                }
            }
            if (std::abs(diag) < std::numeric_limits<T>::epsilon() * T(100))
                return Status::failed_precondition(
                    "forward_solve: zero diagonal at column " + std::to_string(j),
                    "sparse_direct");

            for (i64 k = 0; k < nrhs; ++k) {
                x(j, k) /= diag;
                T xj = x(j, k);
                // Subtract from rows below
                for (i64 p = col_start; p < col_end; ++p) {
                    i64 i = csc.row_idx[static_cast<size_t>(p)];
                    if (i > j) {
                        x(i, k) -= csc.values[static_cast<size_t>(p)] * xj;
                    }
                }
            }
        }
        return x;
    }

    // Solve U*x = b where U is sparse upper triangular, b is dense
    static Result<DenseMatrix<T>> backward_solve(
        const UnifiedSparseMatrix<T>& U, const DenseMatrix<T>& b)
    {
        i64 n = U.rows();
        if (n != U.cols())
            return Status::invalid_argument("backward_solve: U must be square", "sparse_direct");
        if (n != b.rows())
            return Status::invalid_argument("backward_solve: dimension mismatch", "sparse_direct");

        i64 nrhs = b.cols();
        DenseMatrix<T> x = b.clone();

        auto csc = sparse_direct_detail::CscArrays<T>::from_matrix(U);

        // Column-oriented backward substitution (process columns right to left)
        for (i64 j = n - 1; j >= 0; --j) {
            i64 col_start = csc.col_ptr[static_cast<size_t>(j)];
            i64 col_end   = csc.col_ptr[static_cast<size_t>(j + 1)];

            // Find diagonal entry
            T diag = T(0);
            for (i64 p = col_start; p < col_end; ++p) {
                if (csc.row_idx[static_cast<size_t>(p)] == j) {
                    diag = csc.values[static_cast<size_t>(p)];
                    break;
                }
            }
            if (std::abs(diag) < std::numeric_limits<T>::epsilon() * T(100))
                return Status::failed_precondition(
                    "backward_solve: zero diagonal at column " + std::to_string(j),
                    "sparse_direct");

            for (i64 k = 0; k < nrhs; ++k) {
                // Subtract contributions from rows above
                for (i64 p = col_start; p < col_end; ++p) {
                    i64 i = csc.row_idx[static_cast<size_t>(p)];
                    if (i < j) {
                        x(i, k) -= csc.values[static_cast<size_t>(p)] * x(j, k);
                    }
                }
                x(j, k) /= diag;
            }
        }
        return x;
    }

    // Solve L*x = b where b is sparse (returns dense result)
    static Result<DenseMatrix<T>> sparse_forward_solve(
        const UnifiedSparseMatrix<T>& L, const UnifiedSparseMatrix<T>& b_sparse)
    {
        // Convert sparse b to dense and use standard forward solve
        DenseMatrix<T> b_dense = b_sparse.to_dense();
        return forward_solve(L, b_dense);
    }
};

// ============================================================================
// SparseLU<T> - Left-looking sparse LU with partial pivoting
// ============================================================================
template <typename T>
struct SparseLU {
    UnifiedSparseMatrix<T> L;   // lower triangular
    UnifiedSparseMatrix<T> U;   // upper triangular
    std::vector<i64> perm;      // row permutation (partial pivoting)
    std::vector<i64> inv_perm;  // inverse permutation
    i64 n = 0;

    static Result<SparseLU> compute(const UnifiedSparseMatrix<T>& A) {
        if (A.rows() != A.cols())
            return Status::invalid_argument(
                "SparseLU requires square matrix, got "
                + std::to_string(A.rows()) + "x" + std::to_string(A.cols()),
                "sparse_direct");

        i64 n = A.rows();
        SparseLU result;
        result.n = n;

        if (n == 0) {
            result.L = UnifiedSparseMatrix<T>::identity(0);
            result.U = UnifiedSparseMatrix<T>::identity(0);
            return result;
        }

        if (n == 1) {
            auto a00_r = A.get(0, 0);
            if (!a00_r.ok()) return a00_r.error();
            T a00 = a00_r.value();
            if (std::abs(a00) < std::numeric_limits<T>::epsilon() * T(100))
                return Status::failed_precondition("SparseLU: singular 1x1 matrix", "sparse_direct");
            result.perm = {0};
            result.inv_perm = {0};
            result.L = UnifiedSparseMatrix<T>::identity(1);
            std::vector<i64> ri = {0}, ci = {0};
            std::vector<T> vi = {a00};
            result.U = UnifiedSparseMatrix<T>::from_triplets(1, 1, ri, ci, vi, SparseFormat::Csr);
            return result;
        }

        auto csc = sparse_direct_detail::CscArrays<T>::from_matrix(A);

        result.perm.resize(static_cast<size_t>(n));
        result.inv_perm.resize(static_cast<size_t>(n));
        std::iota(result.perm.begin(), result.perm.end(), i64(0));
        std::iota(result.inv_perm.begin(), result.inv_perm.end(), i64(0));

        std::vector<i64> L_row, L_col, U_row, U_col;
        std::vector<T> L_val, U_val;

        // Sparse accumulator: dense work vector + index tracking
        std::vector<T> work(static_cast<size_t>(n), T(0));
        std::vector<bool> work_flag(static_cast<size_t>(n), false);
        std::vector<i64> work_idx;

        // L columns stored for left-looking updates
        std::vector<std::vector<i64>> L_col_rows(static_cast<size_t>(n));
        std::vector<std::vector<T>>   L_col_vals(static_cast<size_t>(n));

        for (i64 k = 0; k < n; ++k) {
            // Step 1: Gather column k of PA into sparse accumulator
            work_idx.clear();
            i64 col_start = csc.col_ptr[static_cast<size_t>(k)];
            i64 col_end   = csc.col_ptr[static_cast<size_t>(k + 1)];
            for (i64 p = col_start; p < col_end; ++p) {
                i64 orig_row = csc.row_idx[static_cast<size_t>(p)];
                i64 perm_row = result.inv_perm[static_cast<size_t>(orig_row)];
                work[static_cast<size_t>(perm_row)] = csc.values[static_cast<size_t>(p)];
                if (!work_flag[static_cast<size_t>(perm_row)]) {
                    work_flag[static_cast<size_t>(perm_row)] = true;
                    work_idx.push_back(perm_row);
                }
            }

            // Step 2: Left-looking update
            for (i64 j = 0; j < k; ++j) {
                if (!work_flag[static_cast<size_t>(j)]) continue;
                T ujk = work[static_cast<size_t>(j)];
                if (std::abs(ujk) < std::numeric_limits<T>::epsilon() * T(1e-6)) continue;

                const auto& lj_rows = L_col_rows[static_cast<size_t>(j)];
                const auto& lj_vals = L_col_vals[static_cast<size_t>(j)];
                for (size_t idx = 0; idx < lj_rows.size(); ++idx) {
                    i64 i = lj_rows[idx];
                    work[static_cast<size_t>(i)] -= lj_vals[idx] * ujk;
                    if (!work_flag[static_cast<size_t>(i)]) {
                        work_flag[static_cast<size_t>(i)] = true;
                        work_idx.push_back(i);
                    }
                }
            }

            // Step 3: Partial pivoting
            i64 pivot_row = k;
            T max_val = std::abs(work[static_cast<size_t>(k)]);
            for (i64 i : work_idx) {
                if (i >= k && std::abs(work[static_cast<size_t>(i)]) > max_val) {
                    max_val = std::abs(work[static_cast<size_t>(i)]);
                    pivot_row = i;
                }
            }

            if (max_val < std::numeric_limits<T>::epsilon() * T(100))
                return Status::failed_precondition(
                    "SparseLU: singular matrix at column " + std::to_string(k),
                    "sparse_direct");

            if (pivot_row != k) {
                std::swap(work[static_cast<size_t>(k)], work[static_cast<size_t>(pivot_row)]);
                std::swap(work_flag[static_cast<size_t>(k)], work_flag[static_cast<size_t>(pivot_row)]);

                for (auto& wi : work_idx) {
                    if (wi == k) wi = pivot_row;
                    else if (wi == pivot_row) wi = k;
                }

                i64 orig_k = result.perm[static_cast<size_t>(k)];
                i64 orig_p = result.perm[static_cast<size_t>(pivot_row)];
                std::swap(result.perm[static_cast<size_t>(k)],
                          result.perm[static_cast<size_t>(pivot_row)]);
                result.inv_perm[static_cast<size_t>(orig_k)] = pivot_row;
                result.inv_perm[static_cast<size_t>(orig_p)] = k;

                for (i64 j = 0; j < k; ++j) {
                    auto& lj_rows = L_col_rows[static_cast<size_t>(j)];
                    auto& lj_vals = L_col_vals[static_cast<size_t>(j)];
                    i64 pos_k = -1, pos_p = -1;
                    for (size_t idx = 0; idx < lj_rows.size(); ++idx) {
                        if (lj_rows[idx] == k) pos_k = static_cast<i64>(idx);
                        if (lj_rows[idx] == pivot_row) pos_p = static_cast<i64>(idx);
                    }
                    if (pos_k >= 0 && pos_p >= 0) {
                        std::swap(lj_vals[static_cast<size_t>(pos_k)],
                                  lj_vals[static_cast<size_t>(pos_p)]);
                    } else if (pos_k >= 0) {
                        lj_rows[static_cast<size_t>(pos_k)] = pivot_row;
                    } else if (pos_p >= 0) {
                        lj_rows[static_cast<size_t>(pos_p)] = k;
                    }
                }
            }

            // Step 4: Store U and L entries
            T ukk = work[static_cast<size_t>(k)];

            L_row.push_back(k);
            L_col.push_back(k);
            L_val.push_back(T(1));

            L_col_rows[static_cast<size_t>(k)].clear();
            L_col_vals[static_cast<size_t>(k)].clear();

            std::sort(work_idx.begin(), work_idx.end());
            for (i64 i : work_idx) {
                if (!work_flag[static_cast<size_t>(i)]) continue;
                T val = work[static_cast<size_t>(i)];
                if (i <= k) {
                    if (std::abs(val) > T(0)) {
                        U_row.push_back(i);
                        U_col.push_back(k);
                        U_val.push_back(val);
                    }
                } else {
                    T lval = val / ukk;
                    if (std::abs(lval) > T(0)) {
                        L_row.push_back(i);
                        L_col.push_back(k);
                        L_val.push_back(lval);
                        L_col_rows[static_cast<size_t>(k)].push_back(i);
                        L_col_vals[static_cast<size_t>(k)].push_back(lval);
                    }
                }
            }

            // Step 5: Clear sparse accumulator
            for (i64 i : work_idx) {
                work[static_cast<size_t>(i)] = T(0);
                work_flag[static_cast<size_t>(i)] = false;
            }
        }

        result.L = UnifiedSparseMatrix<T>::from_triplets(n, n, L_row, L_col, L_val, SparseFormat::Csr);
        result.U = UnifiedSparseMatrix<T>::from_triplets(n, n, U_row, U_col, U_val, SparseFormat::Csr);
        return result;
    }

    Result<DenseMatrix<T>> solve(const DenseMatrix<T>& b) const {
        if (b.rows() != n)
            return Status::invalid_argument("SparseLU::solve: dimension mismatch", "sparse_direct");
        if (n == 0) return DenseMatrix<T>::zeros(0, b.cols());

        i64 nrhs = b.cols();
        DenseMatrix<T> pb = DenseMatrix<T>::zeros(n, nrhs);
        for (i64 i = 0; i < n; ++i) {
            i64 orig = perm[static_cast<size_t>(i)];
            for (i64 k = 0; k < nrhs; ++k)
                pb(i, k) = b(orig, k);
        }

        auto y_result = SparseTriangularSolve<T>::forward_solve(L, pb);
        if (!y_result.ok()) return y_result.error();

        return SparseTriangularSolve<T>::backward_solve(U, y_result.value());
    }

    T determinant() const {
        if (n == 0) return T(1);
        T det_u = T(1);
        for (i64 i = 0; i < n; ++i) {
            auto r = U.get(i, i);
            if (r.ok()) det_u *= r.value();
        }
        i64 swaps = 0;
        std::vector<bool> visited(static_cast<size_t>(n), false);
        for (i64 i = 0; i < n; ++i) {
            if (!visited[static_cast<size_t>(i)]) {
                visited[static_cast<size_t>(i)] = true;
                i64 cycle_len = 0;
                i64 j = perm[static_cast<size_t>(i)];
                while (j != i) {
                    visited[static_cast<size_t>(j)] = true;
                    j = perm[static_cast<size_t>(j)];
                    cycle_len++;
                }
                swaps += cycle_len;
            }
        }
        T sign = (swaps % 2 == 0) ? T(1) : T(-1);
        return sign * det_u;
    }

    std::string describe() const {
        std::ostringstream os;
        os << "SparseLU " << n << "x" << n
           << " L_nnz=" << L.nnz() << " U_nnz=" << U.nnz();
        return os.str();
    }
};

// ============================================================================
// SparseCholesky<T> - Left-looking sparse Cholesky (up-looking variant)
// ============================================================================
template <typename T>
struct SparseCholesky {
    UnifiedSparseMatrix<T> L;   // lower triangular factor
    i64 n = 0;

    static Result<SparseCholesky> compute(const UnifiedSparseMatrix<T>& A) {
        if (A.rows() != A.cols())
            return Status::invalid_argument(
                "SparseCholesky requires square matrix, got "
                + std::to_string(A.rows()) + "x" + std::to_string(A.cols()),
                "sparse_direct");

        i64 n = A.rows();
        SparseCholesky result;
        result.n = n;

        if (n == 0) {
            result.L = UnifiedSparseMatrix<T>::identity(0);
            return result;
        }

        if (n == 1) {
            auto a00_r = A.get(0, 0);
            if (!a00_r.ok()) return a00_r.error();
            T a00 = a00_r.value();
            if (a00 <= T(0))
                return Status::failed_precondition(
                    "SparseCholesky: matrix is not positive definite (a[0,0] <= 0)",
                    "sparse_direct");
            std::vector<i64> ri = {0}, ci = {0};
            std::vector<T> vi = {std::sqrt(a00)};
            result.L = UnifiedSparseMatrix<T>::from_triplets(1, 1, ri, ci, vi, SparseFormat::Csc);
            return result;
        }

        // Symbolic phase: compute elimination tree and column counts
        auto sym_result = SymbolicAnalysis<T>::analyze(A);
        if (!sym_result.ok()) return sym_result.error();
        const auto& sym = sym_result.value();

        // Convert to CSC for column access
        auto csc = sparse_direct_detail::CscArrays<T>::from_matrix(A);

        // Numeric phase: left-looking sparse Cholesky
        // For each column j, compute L(:,j) using sparse column operations

        // Allocate L in CSC format
        std::vector<i64> L_col_ptr(static_cast<size_t>(n + 1), 0);
        // Predict column sizes from symbolic analysis
        for (i64 j = 0; j < n; ++j) {
            L_col_ptr[static_cast<size_t>(j + 1)] =
                L_col_ptr[static_cast<size_t>(j)] + sym.column_counts[static_cast<size_t>(j)];
        }
        i64 nnz_L = L_col_ptr[static_cast<size_t>(n)];
        std::vector<i64> L_row_idx(static_cast<size_t>(nnz_L), 0);
        std::vector<T> L_values(static_cast<size_t>(nnz_L), T(0));

        // Working arrays: sparse accumulator
        std::vector<T> work(static_cast<size_t>(n), T(0));
        std::vector<bool> work_flag(static_cast<size_t>(n), false);
        std::vector<i64> work_idx;

        // Track actual positions written per column
        std::vector<i64> L_col_pos(static_cast<size_t>(n), 0);
        for (i64 j = 0; j < n; ++j) {
            L_col_pos[static_cast<size_t>(j)] = L_col_ptr[static_cast<size_t>(j)];
        }

        for (i64 j = 0; j < n; ++j) {
            // Load column j of A (lower triangle) into sparse accumulator
            work_idx.clear();
            i64 a_start = csc.col_ptr[static_cast<size_t>(j)];
            i64 a_end   = csc.col_ptr[static_cast<size_t>(j + 1)];
            for (i64 p = a_start; p < a_end; ++p) {
                i64 i = csc.row_idx[static_cast<size_t>(p)];
                if (i >= j) {
                    work[static_cast<size_t>(i)] = csc.values[static_cast<size_t>(p)];
                    if (!work_flag[static_cast<size_t>(i)]) {
                        work_flag[static_cast<size_t>(i)] = true;
                        work_idx.push_back(i);
                    }
                }
            }
            // Also gather symmetric entries from upper triangle
            // For each row i < j where A(i,j) != 0, that means A(j,i) in lower tri
            for (i64 p = a_start; p < a_end; ++p) {
                i64 i = csc.row_idx[static_cast<size_t>(p)];
                if (i < j) {
                    // A(i,j) exists, so A(j,i) = A(i,j) for symmetric matrix
                    // But we only need lower triangle of column j, which is rows >= j
                    // A(i,j) with i < j is upper triangle of column j, skip
                }
            }

            // Left-looking update: subtract L(:,s) * L(j,s) for each s < j
            // where L(j,s) != 0
            // Walk through previous columns that have a nonzero in row j
            for (i64 s = 0; s < j; ++s) {
                // Check if L(j,s) is nonzero by scanning column s of L
                i64 ls_start = L_col_ptr[static_cast<size_t>(s)];
                i64 ls_end   = L_col_pos[static_cast<size_t>(s)];
                T ljs = T(0);
                bool found = false;
                for (i64 p = ls_start; p < ls_end; ++p) {
                    if (L_row_idx[static_cast<size_t>(p)] == j) {
                        ljs = L_values[static_cast<size_t>(p)];
                        found = true;
                        break;
                    }
                }
                if (!found) continue;

                // Subtract L(:,s) * L(j,s) from work vector (only rows >= j)
                for (i64 p = ls_start; p < ls_end; ++p) {
                    i64 i = L_row_idx[static_cast<size_t>(p)];
                    if (i >= j) {
                        work[static_cast<size_t>(i)] -= L_values[static_cast<size_t>(p)] * ljs;
                        if (!work_flag[static_cast<size_t>(i)]) {
                            work_flag[static_cast<size_t>(i)] = true;
                            work_idx.push_back(i);
                        }
                    }
                }
            }

            // Check positive definiteness
            T diag = work[static_cast<size_t>(j)];
            if (diag <= T(0))
                return Status::failed_precondition(
                    "SparseCholesky: matrix is not positive definite at column "
                    + std::to_string(j) + " (diagonal = " + std::to_string(diag) + ")",
                    "sparse_direct");

            T ljj = std::sqrt(diag);

            // Store L(:,j): diagonal first, then below-diagonal entries
            std::sort(work_idx.begin(), work_idx.end());

            i64 write_pos = L_col_ptr[static_cast<size_t>(j)];
            i64 write_end = L_col_ptr[static_cast<size_t>(j + 1)];

            for (i64 i : work_idx) {
                if (!work_flag[static_cast<size_t>(i)]) continue;
                if (i < j) continue;
                T val = work[static_cast<size_t>(i)];
                if (i == j) {
                    if (write_pos < write_end) {
                        L_row_idx[static_cast<size_t>(write_pos)] = j;
                        L_values[static_cast<size_t>(write_pos)] = ljj;
                        write_pos++;
                    }
                } else {
                    T lij = val / ljj;
                    if (std::abs(lij) > T(0) && write_pos < write_end) {
                        L_row_idx[static_cast<size_t>(write_pos)] = i;
                        L_values[static_cast<size_t>(write_pos)] = lij;
                        write_pos++;
                    }
                }
            }
            L_col_pos[static_cast<size_t>(j)] = write_pos;

            // Clear sparse accumulator
            for (i64 i : work_idx) {
                work[static_cast<size_t>(i)] = T(0);
                work_flag[static_cast<size_t>(i)] = false;
            }
        }

        // Trim L arrays to actual written entries and rebuild
        // Rebuild col_ptr based on actual positions
        std::vector<i64> final_col_ptr(static_cast<size_t>(n + 1), 0);
        std::vector<i64> final_row_idx;
        std::vector<T> final_values;
        for (i64 j = 0; j < n; ++j) {
            final_col_ptr[static_cast<size_t>(j + 1)] = final_col_ptr[static_cast<size_t>(j)];
            i64 start = L_col_ptr[static_cast<size_t>(j)];
            i64 end   = L_col_pos[static_cast<size_t>(j)];
            for (i64 p = start; p < end; ++p) {
                final_row_idx.push_back(L_row_idx[static_cast<size_t>(p)]);
                final_values.push_back(L_values[static_cast<size_t>(p)]);
                final_col_ptr[static_cast<size_t>(j + 1)]++;
            }
        }

        result.L = sparse_direct_detail::build_csc<T>(
            n, n, final_col_ptr, final_row_idx, final_values);
        return result;
    }

    Result<DenseMatrix<T>> solve(const DenseMatrix<T>& b) const {
        if (b.rows() != n)
            return Status::invalid_argument("SparseCholesky::solve: dimension mismatch", "sparse_direct");
        if (n == 0) return DenseMatrix<T>::zeros(0, b.cols());

        // Solve L * L^T * x = b
        // Step 1: Forward solve L * y = b
        auto y_result = SparseTriangularSolve<T>::forward_solve(L, b);
        if (!y_result.ok()) return y_result.error();

        // Step 2: Backward solve L^T * x = y
        UnifiedSparseMatrix<T> Lt = L.transpose();
        return SparseTriangularSolve<T>::backward_solve(Lt, y_result.value());
    }

    T log_determinant() const {
        if (n == 0) return T(0);
        // log|det(A)| = 2 * sum(log(L_ii))
        T log_det = T(0);
        for (i64 i = 0; i < n; ++i) {
            auto r = L.get(i, i);
            if (r.ok()) {
                T diag = r.value();
                if (diag > T(0))
                    log_det += std::log(diag);
            }
        }
        return T(2) * log_det;
    }

    std::string describe() const {
        std::ostringstream os;
        os << "SparseCholesky " << n << "x" << n
           << " L_nnz=" << L.nnz();
        return os.str();
    }
};

// ============================================================================
// FillReducingOrder<T>
// ============================================================================
template <typename T>
struct FillReducingOrder {
    std::vector<i64> perm;       // permutation
    std::vector<i64> inv_perm;   // inverse permutation
    i64 n = 0;

    // Reverse Cuthill-McKee ordering (bandwidth reduction)
    static Result<FillReducingOrder> rcm(const UnifiedSparseMatrix<T>& A) {
        if (A.rows() != A.cols())
            return Status::invalid_argument(
                "FillReducingOrder::rcm requires square matrix", "sparse_direct");

        i64 n = A.rows();
        FillReducingOrder result;
        result.n = n;

        if (n == 0) {
            return result;
        }

        if (n == 1) {
            result.perm = {0};
            result.inv_perm = {0};
            return result;
        }

        // Build adjacency from CSR (symmetrize: add both directions)
        auto csr = sparse_direct_detail::CsrArrays<T>::from_matrix(A);
        std::vector<std::vector<i64>> adj(static_cast<size_t>(n));
        for (i64 r = 0; r < n; ++r) {
            i64 start = csr.row_ptr[static_cast<size_t>(r)];
            i64 end   = csr.row_ptr[static_cast<size_t>(r + 1)];
            for (i64 j = start; j < end; ++j) {
                i64 c = csr.col_idx[static_cast<size_t>(j)];
                if (c != r) {
                    adj[static_cast<size_t>(r)].push_back(c);
                    adj[static_cast<size_t>(c)].push_back(r);
                }
            }
        }
        // Deduplicate adjacency lists
        for (i64 i = 0; i < n; ++i) {
            auto& a = adj[static_cast<size_t>(i)];
            std::sort(a.begin(), a.end());
            a.erase(std::unique(a.begin(), a.end()), a.end());
        }

        // Find pseudo-peripheral starting node
        i64 start_node = sparse_direct_detail::find_pseudo_peripheral(adj, n);

        // BFS from start_node, ordering by increasing degree within each level
        result.perm.reserve(static_cast<size_t>(n));
        std::vector<bool> visited(static_cast<size_t>(n), false);

        // Process all connected components
        for (i64 seed = 0; seed < n; ++seed) {
            i64 s = (seed == 0) ? start_node : seed;
            if (visited[static_cast<size_t>(s)]) continue;

            std::queue<i64> q;
            q.push(s);
            visited[static_cast<size_t>(s)] = true;

            while (!q.empty()) {
                i64 u = q.front(); q.pop();
                result.perm.push_back(u);

                // Collect unvisited neighbors, sort by degree
                std::vector<i64> neighbors;
                for (i64 v : adj[static_cast<size_t>(u)]) {
                    if (!visited[static_cast<size_t>(v)]) {
                        visited[static_cast<size_t>(v)] = true;
                        neighbors.push_back(v);
                    }
                }
                std::sort(neighbors.begin(), neighbors.end(),
                    [&adj](i64 a, i64 b) {
                        return adj[static_cast<size_t>(a)].size() < adj[static_cast<size_t>(b)].size();
                    });
                for (i64 v : neighbors) {
                    q.push(v);
                }
            }
        }

        // Reverse the ordering (Cuthill-McKee -> Reverse Cuthill-McKee)
        std::reverse(result.perm.begin(), result.perm.end());

        // Build inverse permutation
        result.inv_perm.resize(static_cast<size_t>(n));
        for (i64 i = 0; i < n; ++i) {
            result.inv_perm[static_cast<size_t>(result.perm[static_cast<size_t>(i)])] = i;
        }

        return result;
    }

    // Approximate Minimum Degree ordering
    static Result<FillReducingOrder> amd(const UnifiedSparseMatrix<T>& A) {
        if (A.rows() != A.cols())
            return Status::invalid_argument(
                "FillReducingOrder::amd requires square matrix", "sparse_direct");

        i64 n = A.rows();
        FillReducingOrder result;
        result.n = n;

        if (n == 0) {
            return result;
        }

        if (n == 1) {
            result.perm = {0};
            result.inv_perm = {0};
            return result;
        }

        // Build symmetric adjacency from CSR
        auto csr = sparse_direct_detail::CsrArrays<T>::from_matrix(A);
        std::vector<std::vector<i64>> adj(static_cast<size_t>(n));
        for (i64 r = 0; r < n; ++r) {
            i64 start = csr.row_ptr[static_cast<size_t>(r)];
            i64 end   = csr.row_ptr[static_cast<size_t>(r + 1)];
            for (i64 j = start; j < end; ++j) {
                i64 c = csr.col_idx[static_cast<size_t>(j)];
                if (c != r) {
                    adj[static_cast<size_t>(r)].push_back(c);
                    adj[static_cast<size_t>(c)].push_back(r);
                }
            }
        }
        for (i64 i = 0; i < n; ++i) {
            auto& a = adj[static_cast<size_t>(i)];
            std::sort(a.begin(), a.end());
            a.erase(std::unique(a.begin(), a.end()), a.end());
        }

        // Simplified AMD: greedily eliminate node with minimum degree
        // updating the elimination graph
        result.perm.reserve(static_cast<size_t>(n));
        std::vector<bool> eliminated(static_cast<size_t>(n), false);
        std::vector<i64> degree(static_cast<size_t>(n));
        for (i64 i = 0; i < n; ++i) {
            degree[static_cast<size_t>(i)] = static_cast<i64>(adj[static_cast<size_t>(i)].size());
        }

        for (i64 step = 0; step < n; ++step) {
            // Find non-eliminated node with minimum degree
            i64 min_node = -1;
            i64 min_deg = n + 1;
            for (i64 i = 0; i < n; ++i) {
                if (!eliminated[static_cast<size_t>(i)] && degree[static_cast<size_t>(i)] < min_deg) {
                    min_deg = degree[static_cast<size_t>(i)];
                    min_node = i;
                }
            }

            if (min_node < 0) break; // should not happen

            result.perm.push_back(min_node);
            eliminated[static_cast<size_t>(min_node)] = true;

            // Collect active neighbors of min_node
            std::vector<i64> active_neighbors;
            for (i64 nb : adj[static_cast<size_t>(min_node)]) {
                if (!eliminated[static_cast<size_t>(nb)]) {
                    active_neighbors.push_back(nb);
                }
            }

            // Form clique among active neighbors (add edges between all pairs)
            for (size_t a = 0; a < active_neighbors.size(); ++a) {
                i64 u = active_neighbors[a];
                for (size_t b = a + 1; b < active_neighbors.size(); ++b) {
                    i64 v = active_neighbors[b];
                    // Add edge u-v if not already present
                    auto& adj_u = adj[static_cast<size_t>(u)];
                    if (!std::binary_search(adj_u.begin(), adj_u.end(), v)) {
                        adj_u.push_back(v);
                        std::sort(adj_u.begin(), adj_u.end());
                        adj[static_cast<size_t>(v)].push_back(u);
                        std::sort(adj[static_cast<size_t>(v)].begin(),
                                  adj[static_cast<size_t>(v)].end());
                    }
                }
            }

            // Update degrees: remove min_node from neighbor lists, recount
            for (i64 nb : active_neighbors) {
                auto& adj_nb = adj[static_cast<size_t>(nb)];
                adj_nb.erase(std::remove(adj_nb.begin(), adj_nb.end(), min_node), adj_nb.end());
                // Recompute degree as count of non-eliminated neighbors
                i64 deg = 0;
                for (i64 x : adj_nb) {
                    if (!eliminated[static_cast<size_t>(x)]) deg++;
                }
                degree[static_cast<size_t>(nb)] = deg;
            }
        }

        // Build inverse permutation
        result.inv_perm.resize(static_cast<size_t>(n));
        for (i64 i = 0; i < n; ++i) {
            result.inv_perm[static_cast<size_t>(result.perm[static_cast<size_t>(i)])] = i;
        }

        return result;
    }

    // Apply permutation to sparse matrix: P*A*P^T
    static UnifiedSparseMatrix<T> apply_symmetric(
        const UnifiedSparseMatrix<T>& A, const FillReducingOrder& order)
    {
        i64 n = A.rows();
        if (n == 0) return A;

        auto csr = sparse_direct_detail::CsrArrays<T>::from_matrix(A);

        std::vector<i64> r_idx, c_idx;
        std::vector<T> vals;
        r_idx.reserve(static_cast<size_t>(csr.nnz));
        c_idx.reserve(static_cast<size_t>(csr.nnz));
        vals.reserve(static_cast<size_t>(csr.nnz));

        for (i64 r = 0; r < n; ++r) {
            i64 new_r = order.inv_perm[static_cast<size_t>(r)];
            i64 start = csr.row_ptr[static_cast<size_t>(r)];
            i64 end   = csr.row_ptr[static_cast<size_t>(r + 1)];
            for (i64 j = start; j < end; ++j) {
                i64 c = csr.col_idx[static_cast<size_t>(j)];
                i64 new_c = order.inv_perm[static_cast<size_t>(c)];
                r_idx.push_back(new_r);
                c_idx.push_back(new_c);
                vals.push_back(csr.values[static_cast<size_t>(j)]);
            }
        }

        return UnifiedSparseMatrix<T>::from_triplets(n, n, r_idx, c_idx, vals, A.format());
    }

    std::string describe() const {
        std::ostringstream os;
        os << "FillReducingOrder n=" << n;
        if (!perm.empty()) {
            // Compute bandwidth of permuted identity test
            os << " perm_size=" << static_cast<i64>(perm.size());
        }
        return os.str();
    }
};

// ============================================================================
// SparseMemoryBudget<T>
// ============================================================================
template <typename T>
struct SparseMemoryBudget {
    i64 factor_nnz = 0;          // predicted nnz in factors
    i64 factor_bytes = 0;        // memory for factors
    i64 workspace_bytes = 0;     // temporary workspace
    i64 total_bytes = 0;

    static SparseMemoryBudget estimate_lu(const UnifiedSparseMatrix<T>& A) {
        SparseMemoryBudget budget;
        i64 n = A.rows();
        i64 nnz = A.nnz();

        if (n == 0) return budget;

        // Estimate fill: for general sparse LU, fill can be significant
        // Heuristic: nnz(L) + nnz(U) ~ 2-10x nnz(A) depending on structure
        // Use symbolic analysis if available, otherwise estimate conservatively
        auto sym_result = SymbolicAnalysis<T>::analyze(A);
        if (sym_result.ok()) {
            const auto& sym = sym_result.value();
            // L factor nnz from symbolic analysis
            i64 nnz_L = sym.nnz_L;
            // U factor is roughly similar size for LU
            i64 nnz_U = nnz_L;
            budget.factor_nnz = nnz_L + nnz_U;
        } else {
            // Conservative estimate: 5x original nnz
            budget.factor_nnz = nnz * 5;
        }

        // Factor storage: values (T) + row indices (i64) + column pointers (i64)
        i64 value_bytes = budget.factor_nnz * static_cast<i64>(sizeof(T));
        i64 index_bytes = budget.factor_nnz * static_cast<i64>(sizeof(i64));
        i64 ptr_bytes   = (n + 1) * 2 * static_cast<i64>(sizeof(i64)); // L and U col ptrs
        budget.factor_bytes = value_bytes + index_bytes + ptr_bytes;

        // Workspace: sparse accumulator (dense vector + flags + index list)
        // + permutation arrays
        budget.workspace_bytes = n * static_cast<i64>(sizeof(T))       // work vector
                               + n * static_cast<i64>(sizeof(bool))    // work flags
                               + n * static_cast<i64>(sizeof(i64))     // work indices
                               + n * 2 * static_cast<i64>(sizeof(i64)) // perm + inv_perm
                               + n * static_cast<i64>(sizeof(i64));    // L column tracking

        budget.total_bytes = budget.factor_bytes + budget.workspace_bytes;
        return budget;
    }

    static SparseMemoryBudget estimate_cholesky(const UnifiedSparseMatrix<T>& A) {
        SparseMemoryBudget budget;
        i64 n = A.rows();

        if (n == 0) return budget;

        // Use symbolic analysis for accurate prediction
        auto sym_result = SymbolicAnalysis<T>::analyze(A);
        if (sym_result.ok()) {
            const auto& sym = sym_result.value();
            budget.factor_nnz = sym.nnz_L;
        } else {
            // Conservative estimate: 3x original nnz (Cholesky has less fill than LU)
            budget.factor_nnz = A.nnz() * 3;
        }

        // Factor storage: only L factor
        i64 value_bytes = budget.factor_nnz * static_cast<i64>(sizeof(T));
        i64 index_bytes = budget.factor_nnz * static_cast<i64>(sizeof(i64));
        i64 ptr_bytes   = (n + 1) * static_cast<i64>(sizeof(i64));
        budget.factor_bytes = value_bytes + index_bytes + ptr_bytes;

        // Workspace: sparse accumulator
        budget.workspace_bytes = n * static_cast<i64>(sizeof(T))       // work vector
                               + n * static_cast<i64>(sizeof(bool))    // work flags
                               + n * static_cast<i64>(sizeof(i64))     // work indices
                               + n * static_cast<i64>(sizeof(i64));    // etree

        budget.total_bytes = budget.factor_bytes + budget.workspace_bytes;
        return budget;
    }

    std::string describe() const {
        std::ostringstream os;
        os << "SparseMemoryBudget"
           << " factor_nnz=" << factor_nnz
           << " factor=" << factor_bytes << "B"
           << " workspace=" << workspace_bytes << "B"
           << " total=" << total_bytes << "B";
        if (total_bytes > 1024 * 1024) {
            os << " (" << (total_bytes / (1024 * 1024)) << " MB)";
        } else if (total_bytes > 1024) {
            os << " (" << (total_bytes / 1024) << " KB)";
        }
        return os.str();
    }
};

} // namespace hola::algo
