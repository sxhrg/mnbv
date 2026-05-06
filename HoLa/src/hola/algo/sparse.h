#pragma once
#include "hola/core/types.h"
#include "hola/core/status.h"
#include <vector>
#include <unordered_map>

namespace hola::algo {

// Compressed Sparse Row (CSR) matrix
class SparseMatrix {
public:
    SparseMatrix(i32 rows, i32 cols);

    // Set/get elements
    void set(i32 row, i32 col, f64 value);
    f64 get(i32 row, i32 col) const;

    // Dimensions
    i32 rows() const { return rows_; }
    i32 cols() const { return cols_; }
    i32 non_zeros() const { return static_cast<i32>(values_.size()); }
    f64 sparsity() const;

    // Matrix-vector multiply: y = A * x
    std::vector<f64> multiply(const std::vector<f64>& x) const;

    // Transpose
    SparseMatrix transpose() const;

    // Add two sparse matrices
    SparseMatrix operator+(const SparseMatrix& other) const;

    // Scale
    SparseMatrix operator*(f64 scalar) const;

    // Convert to dense
    std::vector<std::vector<f64>> to_dense() const;

    // Create from dense
    static SparseMatrix from_dense(const std::vector<std::vector<f64>>& dense);

    // Identity matrix
    static SparseMatrix identity(i32 size);

    // Solve Ax = b (conjugate gradient for symmetric positive definite)
    Result<std::vector<f64>> solve_cg(const std::vector<f64>& b, f64 tolerance = 1e-6, i32 max_iter = 1000) const;

private:
    i32 rows_, cols_;
    // COO format for building, convert to CSR for operations
    struct Entry { i32 row, col; f64 value; };
    std::vector<Entry> entries_;
    mutable std::vector<f64> values_;
    mutable std::vector<i32> col_indices_;
    mutable std::vector<i32> row_ptrs_;
    mutable bool csr_dirty_ = true;

    void build_csr() const;
};

} // namespace hola::algo
