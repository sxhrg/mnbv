// hola/core/sparse_matrix.cpp - 稀疏结构桥接实现
// CSR格式稀疏矩阵、稀疏向量、辅助函数
#include "hola/core/sparse_matrix.h"
#include <algorithm>
#include <cstring>

namespace hola::math {

// ============================================================================
// SparseMatrix
// ============================================================================

SparseMatrix SparseMatrix::from_triplets(i32 rows, i32 cols, std::span<const Triplet> triplets) {
    SparseMatrix m;
    m.rows_ = rows;
    m.cols_ = cols;

    if (rows <= 0 || cols <= 0 || triplets.empty()) {
        m.row_ptr_.assign(static_cast<size_t>(rows) + 1, 0);
        return m;
    }

    // 按 (row, col) 排序的副本
    std::vector<Triplet> sorted(triplets.begin(), triplets.end());
    std::sort(sorted.begin(), sorted.end(), [](const Triplet& a, const Triplet& b) {
        return a.row < b.row || (a.row == b.row && a.col < b.col);
    });

    // 合并重复位置（求和）并构建CSR
    m.row_ptr_.resize(static_cast<size_t>(rows) + 1, 0);
    m.entries_.reserve(sorted.size());

    for (size_t k = 0; k < sorted.size(); ) {
        i32 r = sorted[k].row;
        i32 c = sorted[k].col;
        f64 sum = 0.0;
        while (k < sorted.size() && sorted[k].row == r && sorted[k].col == c) {
            sum += sorted[k].value;
            ++k;
        }
        if (sum != 0.0) {
            m.entries_.push_back({c, sum});
            m.row_ptr_[static_cast<size_t>(r) + 1]++;
        }
    }

    // 前缀和
    for (i32 i = 0; i < rows; ++i) {
        m.row_ptr_[static_cast<size_t>(i) + 1] += m.row_ptr_[static_cast<size_t>(i)];
    }

    return m;
}

f64 SparseMatrix::get(i32 row, i32 col) const noexcept {
    if (row < 0 || row >= rows_ || col < 0 || col >= cols_) return 0.0;

    i32 start = row_ptr_[static_cast<size_t>(row)];
    i32 end   = row_ptr_[static_cast<size_t>(row) + 1];

    // 二分查找
    i32 lo = start, hi = end;
    while (lo < hi) {
        i32 mid = lo + (hi - lo) / 2;
        if (entries_[static_cast<size_t>(mid)].col < col) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    if (lo < end && entries_[static_cast<size_t>(lo)].col == col) {
        return entries_[static_cast<size_t>(lo)].value;
    }
    return 0.0;
}

std::vector<f64> SparseMatrix::mul_vec(std::span<const f64> x) const {
    std::vector<f64> y(static_cast<size_t>(rows_), 0.0);
    if (static_cast<i32>(x.size()) != cols_) return y;

    for (i32 i = 0; i < rows_; ++i) {
        f64 sum = 0.0;
        i32 start = row_ptr_[static_cast<size_t>(i)];
        i32 end   = row_ptr_[static_cast<size_t>(i) + 1];
        for (i32 k = start; k < end; ++k) {
            const auto& e = entries_[static_cast<size_t>(k)];
            sum += e.value * x[static_cast<size_t>(e.col)];
        }
        y[static_cast<size_t>(i)] = sum;
    }
    return y;
}

SparseMatrix SparseMatrix::transpose() const {
    SparseMatrix t;
    t.rows_ = cols_;
    t.cols_ = rows_;
    t.row_ptr_.resize(static_cast<size_t>(cols_) + 1, 0);

    // 统计每列非零元素数
    for (const auto& e : entries_) {
        t.row_ptr_[static_cast<size_t>(e.col) + 1]++;
    }
    // 前缀和
    for (i32 i = 0; i < cols_; ++i) {
        t.row_ptr_[static_cast<size_t>(i) + 1] += t.row_ptr_[static_cast<size_t>(i)];
    }

    // 填充
    t.entries_.resize(entries_.size());
    std::vector<i32> pos(t.row_ptr_.begin(), t.row_ptr_.end() - 1);

    for (i32 i = 0; i < rows_; ++i) {
        i32 start = row_ptr_[static_cast<size_t>(i)];
        i32 end   = row_ptr_[static_cast<size_t>(i) + 1];
        for (i32 k = start; k < end; ++k) {
            const auto& e = entries_[static_cast<size_t>(k)];
            i32 dest = pos[static_cast<size_t>(e.col)]++;
            t.entries_[static_cast<size_t>(dest)] = {i, e.value};
        }
    }

    return t;
}

SparseMatrix SparseMatrix::add(const SparseMatrix& b) const {
    // 维度不匹配返回空矩阵
    if (rows_ != b.rows_ || cols_ != b.cols_) {
        return {};
    }

    SparseMatrix c;
    c.rows_ = rows_;
    c.cols_ = cols_;
    c.row_ptr_.resize(static_cast<size_t>(rows_) + 1, 0);
    c.entries_.reserve(entries_.size() + b.entries_.size());

    for (i32 i = 0; i < rows_; ++i) {
        i32 a_start = row_ptr_[static_cast<size_t>(i)];
        i32 a_end   = row_ptr_[static_cast<size_t>(i) + 1];
        i32 b_start = b.row_ptr_[static_cast<size_t>(i)];
        i32 b_end   = b.row_ptr_[static_cast<size_t>(i) + 1];

        i32 aj = a_start, bj = b_start;
        while (aj < a_end && bj < b_end) {
            const auto& ae = entries_[static_cast<size_t>(aj)];
            const auto& be = b.entries_[static_cast<size_t>(bj)];
            if (ae.col < be.col) {
                c.entries_.push_back(ae);
                ++aj;
            } else if (ae.col > be.col) {
                c.entries_.push_back(be);
                ++bj;
            } else {
                f64 sum = ae.value + be.value;
                if (sum != 0.0) {
                    c.entries_.push_back({ae.col, sum});
                }
                ++aj;
                ++bj;
            }
        }
        while (aj < a_end) {
            c.entries_.push_back(entries_[static_cast<size_t>(aj++)]);
        }
        while (bj < b_end) {
            c.entries_.push_back(b.entries_[static_cast<size_t>(bj++)]);
        }

        c.row_ptr_[static_cast<size_t>(i) + 1] = static_cast<i32>(c.entries_.size());
    }

    return c;
}

SparseMatrix SparseMatrix::scale(f64 alpha) const {
    SparseMatrix s;
    s.rows_ = rows_;
    s.cols_ = cols_;
    s.row_ptr_ = row_ptr_;
    s.entries_.resize(entries_.size());

    for (size_t k = 0; k < entries_.size(); ++k) {
        s.entries_[k] = {entries_[k].col, entries_[k].value * alpha};
    }
    return s;
}

std::vector<f64> SparseMatrix::diagonal() const {
    i32 n = (rows_ < cols_) ? rows_ : cols_;
    std::vector<f64> diag(static_cast<size_t>(n), 0.0);

    for (i32 i = 0; i < n; ++i) {
        diag[static_cast<size_t>(i)] = get(i, i);
    }
    return diag;
}

const SparseMatrix::Entry* SparseMatrix::row_begin(i32 row) const noexcept {
    if (row < 0 || row >= rows_ || entries_.empty()) return nullptr;
    i32 start = row_ptr_[static_cast<size_t>(row)];
    if (start >= static_cast<i32>(entries_.size())) return nullptr;
    return entries_.data() + start;
}

const SparseMatrix::Entry* SparseMatrix::row_end(i32 row) const noexcept {
    if (row < 0 || row >= rows_ || entries_.empty()) return nullptr;
    i32 end = row_ptr_[static_cast<size_t>(row) + 1];
    return entries_.data() + end;
}

std::vector<std::vector<f64>> SparseMatrix::to_dense() const {
    std::vector<std::vector<f64>> dense(static_cast<size_t>(rows_),
        std::vector<f64>(static_cast<size_t>(cols_), 0.0));

    for (i32 i = 0; i < rows_; ++i) {
        i32 start = row_ptr_[static_cast<size_t>(i)];
        i32 end   = row_ptr_[static_cast<size_t>(i) + 1];
        for (i32 k = start; k < end; ++k) {
            const auto& e = entries_[static_cast<size_t>(k)];
            dense[static_cast<size_t>(i)][static_cast<size_t>(e.col)] = e.value;
        }
    }
    return dense;
}

std::vector<Triplet> SparseMatrix::to_triplets() const {
    std::vector<Triplet> trips;
    trips.reserve(static_cast<size_t>(nnz()));

    for (i32 i = 0; i < rows_; ++i) {
        i32 start = row_ptr_[static_cast<size_t>(i)];
        i32 end   = row_ptr_[static_cast<size_t>(i) + 1];
        for (i32 k = start; k < end; ++k) {
            const auto& e = entries_[static_cast<size_t>(k)];
            trips.push_back({i, e.col, e.value});
        }
    }
    return trips;
}

// ============================================================================
// SparseVector
// ============================================================================

SparseVector SparseVector::from_pairs(i32 size, std::span<const std::pair<i32, f64>> pairs) {
    SparseVector v;
    v.size_ = size;

    if (pairs.empty()) return v;

    // 排序副本
    std::vector<std::pair<i32, f64>> sorted(pairs.begin(), pairs.end());
    std::sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) {
        return a.first < b.first;
    });

    // 合并重复索引（求和）
    v.indices_.reserve(sorted.size());
    v.values_.reserve(sorted.size());

    for (size_t k = 0; k < sorted.size(); ) {
        i32 idx = sorted[k].first;
        f64 sum = 0.0;
        while (k < sorted.size() && sorted[k].first == idx) {
            sum += sorted[k].second;
            ++k;
        }
        if (sum != 0.0) {
            v.indices_.push_back(idx);
            v.values_.push_back(sum);
        }
    }

    return v;
}

f64 SparseVector::get(i32 idx) const noexcept {
    if (idx < 0 || idx >= size_) return 0.0;

    // 二分查找
    i32 lo = 0, hi = static_cast<i32>(indices_.size());
    while (lo < hi) {
        i32 mid = lo + (hi - lo) / 2;
        if (indices_[static_cast<size_t>(mid)] < idx) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    if (lo < static_cast<i32>(indices_.size()) && indices_[static_cast<size_t>(lo)] == idx) {
        return values_[static_cast<size_t>(lo)];
    }
    return 0.0;
}

f64 SparseVector::dot(std::span<const f64> dense) const noexcept {
    f64 sum = 0.0;
    for (size_t k = 0; k < indices_.size(); ++k) {
        i32 idx = indices_[k];
        if (idx >= 0 && idx < static_cast<i32>(dense.size())) {
            sum += values_[k] * dense[static_cast<size_t>(idx)];
        }
    }
    return sum;
}

f64 SparseVector::dot(const SparseVector& other) const noexcept {
    f64 sum = 0.0;
    size_t i = 0, j = 0;
    while (i < indices_.size() && j < other.indices_.size()) {
        if (indices_[i] < other.indices_[j]) {
            ++i;
        } else if (indices_[i] > other.indices_[j]) {
            ++j;
        } else {
            sum += values_[i] * other.values_[j];
            ++i;
            ++j;
        }
    }
    return sum;
}

std::vector<f64> SparseVector::to_dense() const {
    std::vector<f64> d(static_cast<size_t>(size_), 0.0);
    for (size_t k = 0; k < indices_.size(); ++k) {
        d[static_cast<size_t>(indices_[k])] = values_[k];
    }
    return d;
}

// ============================================================================
// 辅助函数
// ============================================================================

SparseMatrix identity_sparse(i32 n) {
    std::vector<Triplet> trips(static_cast<size_t>(n));
    for (i32 i = 0; i < n; ++i) {
        trips[static_cast<size_t>(i)] = {i, i, 1.0};
    }
    return SparseMatrix::from_triplets(n, n, trips);
}

SparseMatrix diagonal_sparse(std::span<const f64> diag) {
    i32 n = static_cast<i32>(diag.size());
    std::vector<Triplet> trips;
    trips.reserve(static_cast<size_t>(n));
    for (i32 i = 0; i < n; ++i) {
        if (diag[static_cast<size_t>(i)] != 0.0) {
            trips.push_back({i, i, diag[static_cast<size_t>(i)]});
        }
    }
    return SparseMatrix::from_triplets(n, n, trips);
}

} // namespace hola::math
