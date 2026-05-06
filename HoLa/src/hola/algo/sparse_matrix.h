// hola/algo/sparse_matrix.h - Unified sparse matrix system (CSR/CSC/COO)
// 专题08: 稀疏格式 CSR CSC COO
#pragma once

#include "hola/algo/types.h"
#include "hola/algo/descriptors.h"
#include "hola/algo/dense_matrix.h"
#include "hola/core/status.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <numeric>
#include <sstream>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <vector>

namespace hola::algo {

// ============================================================================
// UnifiedSparseMatrix<T>
// ============================================================================
template <typename T>
class UnifiedSparseMatrix {
    static_assert(std::is_same_v<T, f32> || std::is_same_v<T, f64>,
                  "UnifiedSparseMatrix only supports f32 and f64");

public:
    // ==== Construction ====

    UnifiedSparseMatrix()
        : format_(SparseFormat::Csr), rows_(0), cols_(0), nnz_(0) {}

    UnifiedSparseMatrix(SparseFormat fmt, i64 rows, i64 cols)
        : format_(fmt), rows_(rows), cols_(cols), nnz_(0)
    {
        if (fmt == SparseFormat::Csr)
            outer_ptr_.assign(static_cast<size_t>(rows + 1), 0);
        else if (fmt == SparseFormat::Csc)
            outer_ptr_.assign(static_cast<size_t>(cols + 1), 0);
    }

    // ---- Named constructors ----

    static UnifiedSparseMatrix zeros(i64 rows, i64 cols, SparseFormat fmt = SparseFormat::Csr) {
        return UnifiedSparseMatrix(fmt, rows, cols);
    }

    static UnifiedSparseMatrix identity(i64 n, SparseFormat fmt = SparseFormat::Csr) {
        std::vector<i64> row_idx(static_cast<size_t>(n));
        std::vector<i64> col_idx(static_cast<size_t>(n));
        std::vector<T> values(static_cast<size_t>(n), T(1));
        for (i64 i = 0; i < n; ++i) {
            row_idx[static_cast<size_t>(i)] = i;
            col_idx[static_cast<size_t>(i)] = i;
        }
        return from_triplets(n, n, row_idx, col_idx, values, fmt);
    }

    static UnifiedSparseMatrix from_dense(const DenseMatrix<T>& A,
                                           SparseFormat fmt = SparseFormat::Csr,
                                           T threshold = T(0))
    {
        std::vector<i64> row_idx;
        std::vector<i64> col_idx;
        std::vector<T> values;
        for (i64 r = 0; r < A.rows(); ++r) {
            for (i64 c = 0; c < A.cols(); ++c) {
                T v = A(r, c);
                if (std::abs(v) > threshold) {
                    row_idx.push_back(r);
                    col_idx.push_back(c);
                    values.push_back(v);
                }
            }
        }
        return from_triplets(A.rows(), A.cols(), row_idx, col_idx, values, fmt);
    }

    static UnifiedSparseMatrix from_triplets(i64 rows, i64 cols,
                                              const std::vector<i64>& row_idx,
                                              const std::vector<i64>& col_idx,
                                              const std::vector<T>& values,
                                              SparseFormat fmt = SparseFormat::Csr)
    {
        // Build COO first, then sum duplicates, then convert
        size_t n = values.size();

        // Create index array for sorting
        std::vector<size_t> perm(n);
        std::iota(perm.begin(), perm.end(), size_t(0));

        // Sort by (row, col) for CSR or (col, row) for CSC
        if (fmt == SparseFormat::Csr || fmt == SparseFormat::Coo) {
            std::sort(perm.begin(), perm.end(), [&](size_t a, size_t b) {
                if (row_idx[a] != row_idx[b]) return row_idx[a] < row_idx[b];
                return col_idx[a] < col_idx[b];
            });
        } else {
            std::sort(perm.begin(), perm.end(), [&](size_t a, size_t b) {
                if (col_idx[a] != col_idx[b]) return col_idx[a] < col_idx[b];
                return row_idx[a] < row_idx[b];
            });
        }

        // Sum duplicates
        std::vector<i64> s_row, s_col;
        std::vector<T> s_val;
        s_row.reserve(n);
        s_col.reserve(n);
        s_val.reserve(n);

        for (size_t i = 0; i < n; ++i) {
            i64 r = row_idx[perm[i]];
            i64 c = col_idx[perm[i]];
            T v = values[perm[i]];
            if (!s_row.empty() && s_row.back() == r && s_col.back() == c) {
                s_val.back() += v;
            } else {
                s_row.push_back(r);
                s_col.push_back(c);
                s_val.push_back(v);
            }
        }

        UnifiedSparseMatrix result;
        result.rows_ = rows;
        result.cols_ = cols;
        result.format_ = fmt;

        if (fmt == SparseFormat::Coo) {
            result.extra_idx_ = std::move(s_row);
            result.inner_idx_ = std::move(s_col);
            result.values_ = std::move(s_val);
            result.nnz_ = static_cast<i64>(result.values_.size());
            return result;
        }

        if (fmt == SparseFormat::Csr) {
            // Build CSR from sorted (row, col) triplets
            result.nnz_ = static_cast<i64>(s_val.size());
            result.outer_ptr_.assign(static_cast<size_t>(rows + 1), 0);
            result.inner_idx_ = std::move(s_col);
            result.values_ = std::move(s_val);
            for (size_t i = 0; i < s_row.size(); ++i)
                result.outer_ptr_[static_cast<size_t>(s_row[i] + 1)]++;
            for (i64 i = 0; i < rows; ++i)
                result.outer_ptr_[static_cast<size_t>(i + 1)] += result.outer_ptr_[static_cast<size_t>(i)];
            return result;
        }

        // CSC: data is already sorted by (col, row)
        result.nnz_ = static_cast<i64>(s_val.size());
        result.outer_ptr_.assign(static_cast<size_t>(cols + 1), 0);
        result.inner_idx_ = std::move(s_row);  // row indices
        result.values_ = std::move(s_val);
        for (size_t i = 0; i < s_col.size(); ++i)
            result.outer_ptr_[static_cast<size_t>(s_col[i] + 1)]++;
        for (i64 i = 0; i < cols; ++i)
            result.outer_ptr_[static_cast<size_t>(i + 1)] += result.outer_ptr_[static_cast<size_t>(i)];
        return result;
    }

    // ==== Format conversion ====

    UnifiedSparseMatrix to_csr() const {
        if (format_ == SparseFormat::Csr) return *this;
        return convert(SparseFormat::Csr);
    }

    UnifiedSparseMatrix to_csc() const {
        if (format_ == SparseFormat::Csc) return *this;
        return convert(SparseFormat::Csc);
    }

    UnifiedSparseMatrix to_coo() const {
        if (format_ == SparseFormat::Coo) return *this;
        return convert(SparseFormat::Coo);
    }

    UnifiedSparseMatrix convert(SparseFormat target) const {
        if (target == format_) return *this;

        // Extract COO triplets from current format
        std::vector<i64> r_idx, c_idx;
        std::vector<T> vals;
        r_idx.reserve(static_cast<size_t>(nnz_));
        c_idx.reserve(static_cast<size_t>(nnz_));
        vals.reserve(static_cast<size_t>(nnz_));

        switch (format_) {
        case SparseFormat::Csr:
            for (i64 r = 0; r < rows_; ++r) {
                i64 start = outer_ptr_[static_cast<size_t>(r)];
                i64 end = outer_ptr_[static_cast<size_t>(r + 1)];
                for (i64 j = start; j < end; ++j) {
                    r_idx.push_back(r);
                    c_idx.push_back(inner_idx_[static_cast<size_t>(j)]);
                    vals.push_back(values_[static_cast<size_t>(j)]);
                }
            }
            break;
        case SparseFormat::Csc:
            for (i64 c = 0; c < cols_; ++c) {
                i64 start = outer_ptr_[static_cast<size_t>(c)];
                i64 end = outer_ptr_[static_cast<size_t>(c + 1)];
                for (i64 j = start; j < end; ++j) {
                    r_idx.push_back(inner_idx_[static_cast<size_t>(j)]);
                    c_idx.push_back(c);
                    vals.push_back(values_[static_cast<size_t>(j)]);
                }
            }
            break;
        case SparseFormat::Coo:
            r_idx = extra_idx_;
            c_idx = inner_idx_;
            vals = values_;
            break;
        }

        return from_triplets(rows_, cols_, r_idx, c_idx, vals, target);
    }

    // ==== Element access ====

    Result<T> get(i64 row, i64 col) const {
        if (row < 0 || row >= rows_ || col < 0 || col >= cols_)
            return Status::invalid_argument(
                "index (" + std::to_string(row) + "," + std::to_string(col)
                + ") out of range [" + std::to_string(rows_) + "x"
                + std::to_string(cols_) + "]", "UnifiedSparseMatrix");

        switch (format_) {
        case SparseFormat::Csr: {
            i64 start = outer_ptr_[static_cast<size_t>(row)];
            i64 end = outer_ptr_[static_cast<size_t>(row + 1)];
            // Binary search for col in inner_idx_[start..end)
            auto begin_it = inner_idx_.begin() + start;
            auto end_it = inner_idx_.begin() + end;
            auto it = std::lower_bound(begin_it, end_it, col);
            if (it != end_it && *it == col) {
                size_t idx = static_cast<size_t>(std::distance(inner_idx_.begin(), it));
                return values_[idx];
            }
            return T(0);
        }
        case SparseFormat::Csc: {
            i64 start = outer_ptr_[static_cast<size_t>(col)];
            i64 end = outer_ptr_[static_cast<size_t>(col + 1)];
            // Binary search for row in inner_idx_[start..end)
            auto begin_it = inner_idx_.begin() + start;
            auto end_it = inner_idx_.begin() + end;
            auto it = std::lower_bound(begin_it, end_it, row);
            if (it != end_it && *it == row) {
                size_t idx = static_cast<size_t>(std::distance(inner_idx_.begin(), it));
                return values_[idx];
            }
            return T(0);
        }
        case SparseFormat::Coo: {
            for (i64 i = 0; i < nnz_; ++i) {
                if (extra_idx_[static_cast<size_t>(i)] == row &&
                    inner_idx_[static_cast<size_t>(i)] == col)
                    return values_[static_cast<size_t>(i)];
            }
            return T(0);
        }
        }
        return T(0);
    }

    void set(i64 row, i64 col, T value) {
        if (row < 0 || row >= rows_ || col < 0 || col >= cols_) return;

        if (format_ == SparseFormat::Coo) {
            // For COO: check existing, otherwise append
            for (i64 i = 0; i < nnz_; ++i) {
                if (extra_idx_[static_cast<size_t>(i)] == row &&
                    inner_idx_[static_cast<size_t>(i)] == col) {
                    values_[static_cast<size_t>(i)] = value;
                    return;
                }
            }
            extra_idx_.push_back(row);
            inner_idx_.push_back(col);
            values_.push_back(value);
            nnz_++;
            return;
        }

        // For CSR/CSC: try in-place update, rebuild if inserting new entry
        if (format_ == SparseFormat::Csr) {
            i64 start = outer_ptr_[static_cast<size_t>(row)];
            i64 end = outer_ptr_[static_cast<size_t>(row + 1)];
            auto begin_it = inner_idx_.begin() + start;
            auto end_it = inner_idx_.begin() + end;
            auto it = std::lower_bound(begin_it, end_it, col);
            if (it != end_it && *it == col) {
                size_t idx = static_cast<size_t>(std::distance(inner_idx_.begin(), it));
                values_[idx] = value;
                return;
            }
            // Insert new entry
            size_t insert_pos = static_cast<size_t>(std::distance(inner_idx_.begin(), it));
            inner_idx_.insert(inner_idx_.begin() + static_cast<ptrdiff_t>(insert_pos), col);
            values_.insert(values_.begin() + static_cast<ptrdiff_t>(insert_pos), value);
            for (i64 r = row + 1; r <= rows_; ++r)
                outer_ptr_[static_cast<size_t>(r)]++;
            nnz_++;
        } else {
            // CSC
            i64 start = outer_ptr_[static_cast<size_t>(col)];
            i64 end = outer_ptr_[static_cast<size_t>(col + 1)];
            auto begin_it = inner_idx_.begin() + start;
            auto end_it = inner_idx_.begin() + end;
            auto it = std::lower_bound(begin_it, end_it, row);
            if (it != end_it && *it == row) {
                size_t idx = static_cast<size_t>(std::distance(inner_idx_.begin(), it));
                values_[idx] = value;
                return;
            }
            size_t insert_pos = static_cast<size_t>(std::distance(inner_idx_.begin(), it));
            inner_idx_.insert(inner_idx_.begin() + static_cast<ptrdiff_t>(insert_pos), row);
            values_.insert(values_.begin() + static_cast<ptrdiff_t>(insert_pos), value);
            for (i64 c = col + 1; c <= cols_; ++c)
                outer_ptr_[static_cast<size_t>(c)]++;
            nnz_++;
        }
    }

    i64 nnz() const { return nnz_; }

    // ==== Metadata ====

    i64 rows() const { return rows_; }
    i64 cols() const { return cols_; }
    SparseFormat format() const { return format_; }

    f64 sparsity() const {
        i64 total = rows_ * cols_;
        if (total == 0) return 1.0;
        return 1.0 - static_cast<f64>(nnz_) / static_cast<f64>(total);
    }

    f64 density() const {
        i64 total = rows_ * cols_;
        if (total == 0) return 0.0;
        return static_cast<f64>(nnz_) / static_cast<f64>(total);
    }

    SparseDescriptor to_descriptor() const {
        SparseDescriptor desc;
        desc.format = format_;
        desc.rows = rows_;
        desc.cols = cols_;
        desc.nonzeros = nnz_;
        desc.value_type = ScalarTypeOf<T>::value;
        desc.index_type = ScalarType::I64;

        switch (format_) {
        case SparseFormat::Csr:
            desc.outer_count = rows_ + 1;
            desc.index_count = nnz_;
            desc.pointer_capacity_bytes = static_cast<i64>(outer_ptr_.size() * sizeof(i64));
            desc.index_capacity_bytes = static_cast<i64>(inner_idx_.size() * sizeof(i64));
            break;
        case SparseFormat::Csc:
            desc.outer_count = cols_ + 1;
            desc.index_count = nnz_;
            desc.pointer_capacity_bytes = static_cast<i64>(outer_ptr_.size() * sizeof(i64));
            desc.index_capacity_bytes = static_cast<i64>(inner_idx_.size() * sizeof(i64));
            break;
        case SparseFormat::Coo:
            desc.outer_count = 0;
            desc.index_count = nnz_ * 2;
            desc.pointer_capacity_bytes = 0;
            desc.index_capacity_bytes = static_cast<i64>((extra_idx_.size() + inner_idx_.size()) * sizeof(i64));
            break;
        }
        desc.value_capacity_bytes = static_cast<i64>(values_.size() * sizeof(T));
        return desc;
    }

    std::string describe() const {
        std::ostringstream os;
        os << "UnifiedSparseMatrix<";
        if constexpr (std::is_same_v<T, f32>) os << "f32";
        else os << "f64";
        os << "> " << rows_ << "x" << cols_;
        os << " nnz=" << nnz_;
        os << " [";
        switch (format_) {
        case SparseFormat::Csr: os << "CSR"; break;
        case SparseFormat::Csc: os << "CSC"; break;
        case SparseFormat::Coo: os << "COO"; break;
        }
        os << "]";
        os << " density=" << density();
        os << " mem=" << memory_bytes() << "B";
        return os.str();
    }

    // ==== Arithmetic ====

    UnifiedSparseMatrix operator+(const UnifiedSparseMatrix& other) const {
        // Convert both to COO, merge, rebuild
        std::vector<i64> r_idx, c_idx;
        std::vector<T> vals;
        r_idx.reserve(static_cast<size_t>(nnz_ + other.nnz_));
        c_idx.reserve(static_cast<size_t>(nnz_ + other.nnz_));
        vals.reserve(static_cast<size_t>(nnz_ + other.nnz_));

        extract_coo(r_idx, c_idx, vals);
        other.extract_coo(r_idx, c_idx, vals);

        return from_triplets(rows_, cols_, r_idx, c_idx, vals, format_);
    }

    UnifiedSparseMatrix operator-(const UnifiedSparseMatrix& other) const {
        std::vector<i64> r_idx, c_idx;
        std::vector<T> vals;
        r_idx.reserve(static_cast<size_t>(nnz_ + other.nnz_));
        c_idx.reserve(static_cast<size_t>(nnz_ + other.nnz_));
        vals.reserve(static_cast<size_t>(nnz_ + other.nnz_));

        extract_coo(r_idx, c_idx, vals);

        // Append negated entries from other
        std::vector<i64> o_r, o_c;
        std::vector<T> o_v;
        other.extract_coo(o_r, o_c, o_v);
        for (size_t i = 0; i < o_v.size(); ++i) {
            r_idx.push_back(o_r[i]);
            c_idx.push_back(o_c[i]);
            vals.push_back(-o_v[i]);
        }

        return from_triplets(rows_, cols_, r_idx, c_idx, vals, format_);
    }

    UnifiedSparseMatrix operator*(T scalar) const {
        UnifiedSparseMatrix result = *this;
        for (size_t i = 0; i < result.values_.size(); ++i)
            result.values_[i] *= scalar;
        return result;
    }

    friend UnifiedSparseMatrix operator*(T scalar, const UnifiedSparseMatrix& m) {
        return m * scalar;
    }

    // SpMV: sparse matrix * dense matrix/vector
    DenseMatrix<T> operator*(const DenseMatrix<T>& x) const {
        DenseMatrix<T> y = DenseMatrix<T>::zeros(rows_, x.cols());

        switch (format_) {
        case SparseFormat::Csr:
            for (i64 r = 0; r < rows_; ++r) {
                i64 start = outer_ptr_[static_cast<size_t>(r)];
                i64 end = outer_ptr_[static_cast<size_t>(r + 1)];
                for (i64 j = start; j < end; ++j) {
                    i64 c = inner_idx_[static_cast<size_t>(j)];
                    T v = values_[static_cast<size_t>(j)];
                    for (i64 k = 0; k < x.cols(); ++k)
                        y(r, k) += v * x(c, k);
                }
            }
            break;
        case SparseFormat::Csc:
            for (i64 c = 0; c < cols_; ++c) {
                i64 start = outer_ptr_[static_cast<size_t>(c)];
                i64 end = outer_ptr_[static_cast<size_t>(c + 1)];
                for (i64 j = start; j < end; ++j) {
                    i64 r = inner_idx_[static_cast<size_t>(j)];
                    T v = values_[static_cast<size_t>(j)];
                    for (i64 k = 0; k < x.cols(); ++k)
                        y(r, k) += v * x(c, k);
                }
            }
            break;
        case SparseFormat::Coo:
            for (i64 i = 0; i < nnz_; ++i) {
                i64 r = extra_idx_[static_cast<size_t>(i)];
                i64 c = inner_idx_[static_cast<size_t>(i)];
                T v = values_[static_cast<size_t>(i)];
                for (i64 k = 0; k < x.cols(); ++k)
                    y(r, k) += v * x(c, k);
            }
            break;
        }
        return y;
    }

    // SpMM: sparse * sparse
    UnifiedSparseMatrix spmm(const UnifiedSparseMatrix& other) const {
        // Use CSR for left, CSC for right for efficient column access
        UnifiedSparseMatrix A = (format_ == SparseFormat::Csr) ? *this : to_csr();
        UnifiedSparseMatrix B = (other.format_ == SparseFormat::Csc) ? other : other.to_csc();

        std::vector<i64> r_idx, c_idx;
        std::vector<T> vals;

        // Row-by-column multiplication using sparse accumulator
        std::vector<T> accumulator(static_cast<size_t>(B.cols_), T(0));
        std::vector<bool> occupied(static_cast<size_t>(B.cols_), false);

        for (i64 r = 0; r < A.rows_; ++r) {
            i64 a_start = A.outer_ptr_[static_cast<size_t>(r)];
            i64 a_end = A.outer_ptr_[static_cast<size_t>(r + 1)];

            std::vector<i64> touched;

            for (i64 ja = a_start; ja < a_end; ++ja) {
                i64 k = A.inner_idx_[static_cast<size_t>(ja)];
                T a_val = A.values_[static_cast<size_t>(ja)];

                for (i64 cb = 0; cb < B.cols_; ++cb) {
                    i64 b_start = B.outer_ptr_[static_cast<size_t>(cb)];
                    i64 b_end = B.outer_ptr_[static_cast<size_t>(cb + 1)];
                    auto b_begin_it = B.inner_idx_.begin() + b_start;
                    auto b_end_it = B.inner_idx_.begin() + b_end;
                    auto it = std::lower_bound(b_begin_it, b_end_it, k);
                    if (it != b_end_it && *it == k) {
                        size_t b_idx = static_cast<size_t>(std::distance(B.inner_idx_.begin(), it));
                        T b_val = B.values_[b_idx];
                        if (!occupied[static_cast<size_t>(cb)]) {
                            occupied[static_cast<size_t>(cb)] = true;
                            touched.push_back(cb);
                        }
                        accumulator[static_cast<size_t>(cb)] += a_val * b_val;
                    }
                }
            }

            std::sort(touched.begin(), touched.end());
            for (i64 c : touched) {
                T val = accumulator[static_cast<size_t>(c)];
                if (val != T(0)) {
                    r_idx.push_back(r);
                    c_idx.push_back(c);
                    vals.push_back(val);
                }
                accumulator[static_cast<size_t>(c)] = T(0);
                occupied[static_cast<size_t>(c)] = false;
            }
        }

        return from_triplets(A.rows_, B.cols_, r_idx, c_idx, vals, format_);
    }

    // ==== Transpose ====

    UnifiedSparseMatrix transpose() const {
        std::vector<i64> r_idx, c_idx;
        std::vector<T> vals;
        extract_coo(r_idx, c_idx, vals);
        return from_triplets(cols_, rows_, c_idx, r_idx, vals, format_);
    }

    // ==== Conversion to dense ====

    DenseMatrix<T> to_dense() const {
        DenseMatrix<T> result = DenseMatrix<T>::zeros(rows_, cols_);

        switch (format_) {
        case SparseFormat::Csr:
            for (i64 r = 0; r < rows_; ++r) {
                i64 start = outer_ptr_[static_cast<size_t>(r)];
                i64 end = outer_ptr_[static_cast<size_t>(r + 1)];
                for (i64 j = start; j < end; ++j)
                    result(r, inner_idx_[static_cast<size_t>(j)]) = values_[static_cast<size_t>(j)];
            }
            break;
        case SparseFormat::Csc:
            for (i64 c = 0; c < cols_; ++c) {
                i64 start = outer_ptr_[static_cast<size_t>(c)];
                i64 end = outer_ptr_[static_cast<size_t>(c + 1)];
                for (i64 j = start; j < end; ++j)
                    result(inner_idx_[static_cast<size_t>(j)], c) = values_[static_cast<size_t>(j)];
            }
            break;
        case SparseFormat::Coo:
            for (i64 i = 0; i < nnz_; ++i)
                result(extra_idx_[static_cast<size_t>(i)], inner_idx_[static_cast<size_t>(i)]) = values_[static_cast<size_t>(i)];
            break;
        }
        return result;
    }

    // ==== Validation ====

    bool is_valid() const {
        if (rows_ < 0 || cols_ < 0 || nnz_ < 0) return false;
        if (static_cast<i64>(values_.size()) != nnz_) return false;

        switch (format_) {
        case SparseFormat::Csr: {
            if (static_cast<i64>(outer_ptr_.size()) != rows_ + 1) return false;
            if (static_cast<i64>(inner_idx_.size()) != nnz_) return false;
            if (outer_ptr_[0] != 0) return false;
            if (outer_ptr_[static_cast<size_t>(rows_)] != nnz_) return false;
            for (i64 r = 0; r < rows_; ++r) {
                if (outer_ptr_[static_cast<size_t>(r)] > outer_ptr_[static_cast<size_t>(r + 1)])
                    return false;
            }
            for (i64 i = 0; i < nnz_; ++i) {
                if (inner_idx_[static_cast<size_t>(i)] < 0 || inner_idx_[static_cast<size_t>(i)] >= cols_)
                    return false;
            }
            break;
        }
        case SparseFormat::Csc: {
            if (static_cast<i64>(outer_ptr_.size()) != cols_ + 1) return false;
            if (static_cast<i64>(inner_idx_.size()) != nnz_) return false;
            if (outer_ptr_[0] != 0) return false;
            if (outer_ptr_[static_cast<size_t>(cols_)] != nnz_) return false;
            for (i64 c = 0; c < cols_; ++c) {
                if (outer_ptr_[static_cast<size_t>(c)] > outer_ptr_[static_cast<size_t>(c + 1)])
                    return false;
            }
            for (i64 i = 0; i < nnz_; ++i) {
                if (inner_idx_[static_cast<size_t>(i)] < 0 || inner_idx_[static_cast<size_t>(i)] >= rows_)
                    return false;
            }
            break;
        }
        case SparseFormat::Coo: {
            if (static_cast<i64>(extra_idx_.size()) != nnz_) return false;
            if (static_cast<i64>(inner_idx_.size()) != nnz_) return false;
            for (i64 i = 0; i < nnz_; ++i) {
                if (extra_idx_[static_cast<size_t>(i)] < 0 || extra_idx_[static_cast<size_t>(i)] >= rows_)
                    return false;
                if (inner_idx_[static_cast<size_t>(i)] < 0 || inner_idx_[static_cast<size_t>(i)] >= cols_)
                    return false;
            }
            break;
        }
        }
        return true;
    }

    bool is_sorted() const {
        switch (format_) {
        case SparseFormat::Csr:
            for (i64 r = 0; r < rows_; ++r) {
                i64 start = outer_ptr_[static_cast<size_t>(r)];
                i64 end = outer_ptr_[static_cast<size_t>(r + 1)];
                for (i64 j = start + 1; j < end; ++j) {
                    if (inner_idx_[static_cast<size_t>(j)] <= inner_idx_[static_cast<size_t>(j - 1)])
                        return false;
                }
            }
            return true;
        case SparseFormat::Csc:
            for (i64 c = 0; c < cols_; ++c) {
                i64 start = outer_ptr_[static_cast<size_t>(c)];
                i64 end = outer_ptr_[static_cast<size_t>(c + 1)];
                for (i64 j = start + 1; j < end; ++j) {
                    if (inner_idx_[static_cast<size_t>(j)] <= inner_idx_[static_cast<size_t>(j - 1)])
                        return false;
                }
            }
            return true;
        case SparseFormat::Coo:
            for (i64 i = 1; i < nnz_; ++i) {
                i64 prev_r = extra_idx_[static_cast<size_t>(i - 1)];
                i64 prev_c = inner_idx_[static_cast<size_t>(i - 1)];
                i64 cur_r = extra_idx_[static_cast<size_t>(i)];
                i64 cur_c = inner_idx_[static_cast<size_t>(i)];
                if (cur_r < prev_r || (cur_r == prev_r && cur_c <= prev_c))
                    return false;
            }
            return true;
        }
        return true;
    }

    void sort_indices() {
        switch (format_) {
        case SparseFormat::Csr:
            sort_inner_within_outer(rows_);
            break;
        case SparseFormat::Csc:
            sort_inner_within_outer(cols_);
            break;
        case SparseFormat::Coo: {
            // Sort by (row, col), co-sorting values
            std::vector<size_t> perm(static_cast<size_t>(nnz_));
            std::iota(perm.begin(), perm.end(), size_t(0));
            std::sort(perm.begin(), perm.end(), [&](size_t a, size_t b) {
                if (extra_idx_[a] != extra_idx_[b]) return extra_idx_[a] < extra_idx_[b];
                return inner_idx_[a] < inner_idx_[b];
            });
            apply_permutation(perm);
            break;
        }
        }
    }

    void remove_zeros(T threshold = T(0)) {
        std::vector<i64> r_idx, c_idx;
        std::vector<T> vals;
        extract_coo(r_idx, c_idx, vals);

        std::vector<i64> nr, nc;
        std::vector<T> nv;
        for (size_t i = 0; i < vals.size(); ++i) {
            if (std::abs(vals[i]) > threshold) {
                nr.push_back(r_idx[i]);
                nc.push_back(c_idx[i]);
                nv.push_back(vals[i]);
            }
        }

        *this = from_triplets(rows_, cols_, nr, nc, nv, format_);
    }

    void sum_duplicates() {
        std::vector<i64> r_idx, c_idx;
        std::vector<T> vals;
        extract_coo(r_idx, c_idx, vals);
        *this = from_triplets(rows_, cols_, r_idx, c_idx, vals, format_);
    }

    // ==== Index width tracking ====

    bool needs_64bit_indices() const {
        return rows_ > INT32_MAX || cols_ > INT32_MAX || nnz_ > INT32_MAX;
    }

    i64 memory_bytes() const {
        i64 bytes = 0;
        bytes += static_cast<i64>(outer_ptr_.size() * sizeof(i64));
        bytes += static_cast<i64>(inner_idx_.size() * sizeof(i64));
        bytes += static_cast<i64>(extra_idx_.size() * sizeof(i64));
        bytes += static_cast<i64>(values_.size() * sizeof(T));
        return bytes;
    }

    // ==== Raw data access (for advanced users) ====

    const std::vector<i64>& outer_ptr() const { return outer_ptr_; }
    const std::vector<i64>& inner_idx() const { return inner_idx_; }
    const std::vector<i64>& extra_idx() const { return extra_idx_; }
    const std::vector<T>& values() const { return values_; }

private:
    SparseFormat format_;
    i64 rows_, cols_, nnz_;
    std::vector<i64> outer_ptr_;   // row_ptr for CSR, col_ptr for CSC, unused for COO
    std::vector<i64> inner_idx_;   // col_idx for CSR, row_idx for CSC, col_idx for COO
    std::vector<i64> extra_idx_;   // unused for CSR/CSC, row_idx for COO
    std::vector<T> values_;

    // Extract all entries as COO triplets (appends to output vectors)
    void extract_coo(std::vector<i64>& r_idx, std::vector<i64>& c_idx,
                     std::vector<T>& vals) const
    {
        switch (format_) {
        case SparseFormat::Csr:
            for (i64 r = 0; r < rows_; ++r) {
                i64 start = outer_ptr_[static_cast<size_t>(r)];
                i64 end = outer_ptr_[static_cast<size_t>(r + 1)];
                for (i64 j = start; j < end; ++j) {
                    r_idx.push_back(r);
                    c_idx.push_back(inner_idx_[static_cast<size_t>(j)]);
                    vals.push_back(values_[static_cast<size_t>(j)]);
                }
            }
            break;
        case SparseFormat::Csc:
            for (i64 c = 0; c < cols_; ++c) {
                i64 start = outer_ptr_[static_cast<size_t>(c)];
                i64 end = outer_ptr_[static_cast<size_t>(c + 1)];
                for (i64 j = start; j < end; ++j) {
                    r_idx.push_back(inner_idx_[static_cast<size_t>(j)]);
                    c_idx.push_back(c);
                    vals.push_back(values_[static_cast<size_t>(j)]);
                }
            }
            break;
        case SparseFormat::Coo:
            for (i64 i = 0; i < nnz_; ++i) {
                r_idx.push_back(extra_idx_[static_cast<size_t>(i)]);
                c_idx.push_back(inner_idx_[static_cast<size_t>(i)]);
                vals.push_back(values_[static_cast<size_t>(i)]);
            }
            break;
        }
    }

    // Sort inner indices within each outer group (CSR/CSC), co-sorting values
    void sort_inner_within_outer(i64 outer_count) {
        for (i64 o = 0; o < outer_count; ++o) {
            i64 start = outer_ptr_[static_cast<size_t>(o)];
            i64 end = outer_ptr_[static_cast<size_t>(o + 1)];
            i64 len = end - start;
            if (len <= 1) continue;

            std::vector<size_t> perm(static_cast<size_t>(len));
            std::iota(perm.begin(), perm.end(), size_t(0));
            size_t s = static_cast<size_t>(start);
            std::sort(perm.begin(), perm.end(), [&](size_t a, size_t b) {
                return inner_idx_[s + a] < inner_idx_[s + b];
            });

            std::vector<i64> tmp_idx(static_cast<size_t>(len));
            std::vector<T> tmp_val(static_cast<size_t>(len));
            for (size_t i = 0; i < static_cast<size_t>(len); ++i) {
                tmp_idx[i] = inner_idx_[s + perm[i]];
                tmp_val[i] = values_[s + perm[i]];
            }
            for (size_t i = 0; i < static_cast<size_t>(len); ++i) {
                inner_idx_[s + i] = tmp_idx[i];
                values_[s + i] = tmp_val[i];
            }
        }
    }

    // Apply permutation to COO arrays
    void apply_permutation(const std::vector<size_t>& perm) {
        size_t n = perm.size();
        std::vector<i64> new_extra(n), new_inner(n);
        std::vector<T> new_vals(n);
        for (size_t i = 0; i < n; ++i) {
            new_extra[i] = extra_idx_[perm[i]];
            new_inner[i] = inner_idx_[perm[i]];
            new_vals[i] = values_[perm[i]];
        }
        extra_idx_ = std::move(new_extra);
        inner_idx_ = std::move(new_inner);
        values_ = std::move(new_vals);
    }
};

// ---- Common type aliases ----
using SparseMatrixF32 = UnifiedSparseMatrix<f32>;
using SparseMatrixF64 = UnifiedSparseMatrix<f64>;

} // namespace hola::algo
