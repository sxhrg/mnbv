#include "hola/algo/sparse.h"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace hola::algo {

SparseMatrix::SparseMatrix(i32 rows, i32 cols)
    : rows_(rows), cols_(cols) {}

void SparseMatrix::set(i32 row, i32 col, f64 value) {
    // Check if entry already exists
    for (auto& e : entries_) {
        if (e.row == row && e.col == col) {
            e.value = value;
            csr_dirty_ = true;
            return;
        }
    }
    if (std::abs(value) > 1e-15) {
        entries_.push_back({row, col, value});
        csr_dirty_ = true;
    }
}

f64 SparseMatrix::get(i32 row, i32 col) const {
    for (const auto& e : entries_) {
        if (e.row == row && e.col == col) return e.value;
    }
    return 0.0;
}

f64 SparseMatrix::sparsity() const {
    i64 total = static_cast<i64>(rows_) * cols_;
    if (total == 0) return 1.0;
    return 1.0 - static_cast<f64>(entries_.size()) / static_cast<f64>(total);
}

void SparseMatrix::build_csr() const {
    if (!csr_dirty_) return;

    // Sort entries by row, then column
    auto sorted = entries_;
    std::sort(sorted.begin(), sorted.end(), [](const Entry& a, const Entry& b) {
        return a.row < b.row || (a.row == b.row && a.col < b.col);
    });

    values_.clear();
    col_indices_.clear();
    row_ptrs_.assign(rows_ + 1, 0);

    for (const auto& e : sorted) {
        if (std::abs(e.value) < 1e-15) continue;
        values_.push_back(e.value);
        col_indices_.push_back(e.col);
        row_ptrs_[e.row + 1]++;
    }

    // Prefix sum for row_ptrs
    for (i32 i = 1; i <= rows_; ++i) {
        row_ptrs_[i] += row_ptrs_[i - 1];
    }

    csr_dirty_ = false;
}

std::vector<f64> SparseMatrix::multiply(const std::vector<f64>& x) const {
    build_csr();
    std::vector<f64> y(rows_, 0.0);
    for (i32 r = 0; r < rows_; ++r) {
        f64 sum = 0.0;
        for (i32 j = row_ptrs_[r]; j < row_ptrs_[r + 1]; ++j) {
            sum += values_[j] * x[col_indices_[j]];
        }
        y[r] = sum;
    }
    return y;
}

SparseMatrix SparseMatrix::transpose() const {
    SparseMatrix t(cols_, rows_);
    t.entries_.reserve(entries_.size());
    for (const auto& e : entries_) {
        t.entries_.push_back({e.col, e.row, e.value});
    }
    t.csr_dirty_ = true;
    return t;
}

SparseMatrix SparseMatrix::operator+(const SparseMatrix& other) const {
    SparseMatrix result(rows_, cols_);
    // Add all entries from this
    for (const auto& e : entries_) {
        result.set(e.row, e.col, e.value);
    }
    // Add entries from other
    for (const auto& e : other.entries_) {
        f64 existing = result.get(e.row, e.col);
        result.set(e.row, e.col, existing + e.value);
    }
    return result;
}

SparseMatrix SparseMatrix::operator*(f64 scalar) const {
    SparseMatrix result(rows_, cols_);
    result.entries_.reserve(entries_.size());
    for (const auto& e : entries_) {
        result.entries_.push_back({e.row, e.col, e.value * scalar});
    }
    result.csr_dirty_ = true;
    return result;
}

std::vector<std::vector<f64>> SparseMatrix::to_dense() const {
    std::vector<std::vector<f64>> dense(rows_, std::vector<f64>(cols_, 0.0));
    for (const auto& e : entries_) {
        dense[e.row][e.col] = e.value;
    }
    return dense;
}

SparseMatrix SparseMatrix::from_dense(const std::vector<std::vector<f64>>& dense) {
    i32 rows = static_cast<i32>(dense.size());
    i32 cols = rows > 0 ? static_cast<i32>(dense[0].size()) : 0;
    SparseMatrix m(rows, cols);
    for (i32 r = 0; r < rows; ++r) {
        for (i32 c = 0; c < cols; ++c) {
            if (std::abs(dense[r][c]) > 1e-15) {
                m.entries_.push_back({r, c, dense[r][c]});
            }
        }
    }
    m.csr_dirty_ = true;
    return m;
}

SparseMatrix SparseMatrix::identity(i32 size) {
    SparseMatrix m(size, size);
    m.entries_.reserve(size);
    for (i32 i = 0; i < size; ++i) {
        m.entries_.push_back({i, i, 1.0});
    }
    m.csr_dirty_ = true;
    return m;
}

Result<std::vector<f64>> SparseMatrix::solve_cg(const std::vector<f64>& b, f64 tolerance, i32 max_iter) const {
    if (rows_ != cols_)
        return Status::invalid_argument("CG solver requires square matrix", "algo");
    if (static_cast<i32>(b.size()) != rows_)
        return Status::invalid_argument("b vector size must match matrix rows", "algo");

    i32 n = rows_;
    std::vector<f64> x(n, 0.0);  // initial guess = 0
    std::vector<f64> r = b;       // r = b - A*x = b (since x=0)
    std::vector<f64> p = r;

    f64 rs_old = 0.0;
    for (i32 i = 0; i < n; ++i) rs_old += r[i] * r[i];

    if (std::sqrt(rs_old) < tolerance) return x;

    for (i32 iter = 0; iter < max_iter; ++iter) {
        auto ap = multiply(p);

        f64 p_ap = 0.0;
        for (i32 i = 0; i < n; ++i) p_ap += p[i] * ap[i];

        if (std::abs(p_ap) < 1e-30)
            return Status::internal("CG: breakdown, p^T A p ~ 0", "algo");

        f64 alpha = rs_old / p_ap;

        for (i32 i = 0; i < n; ++i) {
            x[i] += alpha * p[i];
            r[i] -= alpha * ap[i];
        }

        f64 rs_new = 0.0;
        for (i32 i = 0; i < n; ++i) rs_new += r[i] * r[i];

        if (std::sqrt(rs_new) < tolerance) return x;

        f64 beta = rs_new / rs_old;
        for (i32 i = 0; i < n; ++i) {
            p[i] = r[i] + beta * p[i];
        }

        rs_old = rs_new;
    }

    return x; // Return best approximation even if not fully converged
}

} // namespace hola::algo
