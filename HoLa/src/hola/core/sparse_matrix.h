// hola/core/sparse_matrix.h - sparse matrix bridge
#pragma once

#include "hola/core/types.h"

#include <span>
#include <utility>
#include <vector>

namespace hola::math {

struct Triplet {
    i32 row = 0;
    i32 col = 0;
    f64 value = 0.0;
};

class SparseMatrix {
public:
    struct Entry {
        i32 col = 0;
        f64 value = 0.0;
    };

    static SparseMatrix from_triplets(i32 rows, i32 cols, std::span<const Triplet> triplets);

    i32 rows() const noexcept { return rows_; }
    i32 cols() const noexcept { return cols_; }
    i32 nnz() const noexcept { return static_cast<i32>(entries_.size()); }

    f64 get(i32 row, i32 col) const noexcept;
    std::vector<f64> mul_vec(std::span<const f64> x) const;
    SparseMatrix transpose() const;
    SparseMatrix add(const SparseMatrix& b) const;
    SparseMatrix scale(f64 alpha) const;
    std::vector<f64> diagonal() const;
    const Entry* row_begin(i32 row) const noexcept;
    const Entry* row_end(i32 row) const noexcept;
    std::vector<std::vector<f64>> to_dense() const;
    std::vector<Triplet> to_triplets() const;

private:
    i32 rows_ = 0;
    i32 cols_ = 0;
    std::vector<i32> row_ptr_;
    std::vector<Entry> entries_;
};

class SparseVector {
public:
    static SparseVector from_pairs(i32 size, std::span<const std::pair<i32, f64>> pairs);

    i32 size() const noexcept { return size_; }
    i32 nnz() const noexcept { return static_cast<i32>(indices_.size()); }

    f64 get(i32 idx) const noexcept;
    f64 dot(std::span<const f64> dense) const noexcept;
    f64 dot(const SparseVector& other) const noexcept;
    std::vector<f64> to_dense() const;

private:
    i32 size_ = 0;
    std::vector<i32> indices_;
    std::vector<f64> values_;
};

SparseMatrix identity_sparse(i32 n);
SparseMatrix diagonal_sparse(std::span<const f64> diag);

} // namespace hola::math
