// hola/algo/dense_matrix.h - Unified DenseMatrix template for HoLa linear algebra
// 专题01: 稠密矩阵运算核心
#pragma once

#include "hola/algo/types.h"
#include "hola/algo/descriptors.h"
#include "hola/core/status.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <initializer_list>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

namespace hola::algo {

// ---- ABI version tag ----
inline constexpr i32 kDenseMatrixAbiVersion = 1;

// ---- Scalar-to-descriptor mapping ----
template <typename T> struct ScalarTypeOf;
template <> struct ScalarTypeOf<f32>                { static constexpr ScalarType value = ScalarType::F32; };
template <> struct ScalarTypeOf<f64>                { static constexpr ScalarType value = ScalarType::F64; };
template <> struct ScalarTypeOf<std::complex<f32>>  { static constexpr ScalarType value = ScalarType::F32; };
template <> struct ScalarTypeOf<std::complex<f64>>  { static constexpr ScalarType value = ScalarType::F64; };

// ---- Helper utilities ----
namespace dense_detail {

template <typename T>
constexpr bool is_complex_v = false;
template <typename U>
constexpr bool is_complex_v<std::complex<U>> = true;

template <typename T>
f64 real_abs(const T& v) {
    return static_cast<f64>(v < T(0) ? -v : v);
}
template <typename U>
f64 real_abs(const std::complex<U>& v) {
    return static_cast<f64>(std::abs(v));
}

template <typename T>
T conj_val(const T& v) { return v; }
template <typename U>
std::complex<U> conj_val(const std::complex<U>& v) { return std::conj(v); }

} // namespace dense_detail

// ---- Matrix property archive (矩阵属性档案) ----
struct MatrixProperty {
    bool symmetric         = false;
    bool hermitian         = false;
    bool upper_triangular  = false;
    bool lower_triangular  = false;
    bool diagonal          = false;
    bool positive_definite = false;
    bool banded            = false;
    i32  lower_bandwidth   = -1;   // -1 = unknown
    i32  upper_bandwidth   = -1;

    void reset() { *this = MatrixProperty{}; }
};

// ---- Workspace budget (工作区预算表) ----
struct WorkspaceBudget {
    i64 decomposition_bytes = 0;
    i64 solve_bytes         = 0;
    i64 eigenvalue_bytes    = 0;
    i64 svd_bytes           = 0;
    i64 total_bytes         = 0;

    static WorkspaceBudget estimate(i64 rows, i64 cols, i64 elem_size) {
        WorkspaceBudget b;
        i64 n = (rows > cols) ? rows : cols;
        b.decomposition_bytes = n * n * elem_size;
        b.solve_bytes         = n * elem_size;
        b.eigenvalue_bytes    = n * n * elem_size + n * elem_size;
        b.svd_bytes           = n * n * elem_size * 2 + n * elem_size;
        b.total_bytes = b.decomposition_bytes + b.solve_bytes
                      + b.eigenvalue_bytes + b.svd_bytes;
        return b;
    }
};

// ---- Validation report (结果校验报告) ----
struct ValidationReport {
    f64  condition_number   = 0.0;
    f64  residual_norm      = 0.0;
    f64  forward_error      = 0.0;
    bool passed             = true;
    std::string notes;
};

// ============================================================================
// DenseMatrix<T>
// ============================================================================
template <typename T>
class DenseMatrix {
    static_assert(std::is_same_v<T, f32> || std::is_same_v<T, f64>
               || std::is_same_v<T, std::complex<f32>> || std::is_same_v<T, std::complex<f64>>,
                  "DenseMatrix only supports f32, f64, complex<f32>, complex<f64>");
public:
    // ---- Layout descriptor (布局描述符) ----
    struct Layout {
        i64         rows        = 0;
        i64         cols        = 0;
        i64         leading_dim = 0;
        i64         row_stride  = 0;
        i64         col_stride  = 0;
        LayoutOrder order       = LayoutOrder::RowMajor;

        bool is_contiguous() const {
            if (order == LayoutOrder::RowMajor)
                return leading_dim == cols && row_stride == cols && col_stride == 1;
            else
                return leading_dim == rows && col_stride == rows && row_stride == 1;
        }
    };

    // ==== Construction ====

    DenseMatrix()
        : layout_{0, 0, 0, 0, 0, LayoutOrder::RowMajor} {}

    DenseMatrix(i64 rows, i64 cols, LayoutOrder order = LayoutOrder::RowMajor)
        : data_(static_cast<size_t>(rows * cols), T(0))
    {
        init_layout(rows, cols, order);
    }

    // Backward-compatible bool overload (true = row-major)
    DenseMatrix(i64 rows, i64 cols, bool row_major)
        : DenseMatrix(rows, cols, row_major ? LayoutOrder::RowMajor : LayoutOrder::ColumnMajor) {}

    DenseMatrix(i64 rows, i64 cols, const T* raw, LayoutOrder order = LayoutOrder::RowMajor)
        : data_(raw, raw + rows * cols)
    {
        init_layout(rows, cols, order);
    }

    DenseMatrix(i64 rows, i64 cols, std::initializer_list<T> il,
                LayoutOrder order = LayoutOrder::RowMajor)
        : data_(il)
    {
        data_.resize(static_cast<size_t>(rows * cols), T(0));
        init_layout(rows, cols, order);
    }

    // Named constructors
    static DenseMatrix zeros(i64 rows, i64 cols, LayoutOrder order = LayoutOrder::RowMajor) {
        return DenseMatrix(rows, cols, order);
    }

    static DenseMatrix ones(i64 rows, i64 cols, LayoutOrder order = LayoutOrder::RowMajor) {
        DenseMatrix m(rows, cols, order);
        std::fill(m.data_.begin(), m.data_.end(), T(1));
        return m;
    }

    static DenseMatrix identity(i64 n, LayoutOrder order = LayoutOrder::RowMajor) {
        DenseMatrix m(n, n, order);
        for (i64 i = 0; i < n; ++i)
            m(i, i) = T(1);
        return m;
    }

    static DenseMatrix from_raw(i64 rows, i64 cols, const T* data,
                                LayoutOrder order = LayoutOrder::RowMajor) {
        return DenseMatrix(rows, cols, data, order);
    }

    // ==== Element access ====

    T& operator()(i64 row, i64 col) {
        props_dirty_ = true;
        return data_[linear_index(row, col)];
    }

    const T& operator()(i64 row, i64 col) const {
        return data_[linear_index(row, col)];
    }

    Result<T> at(i64 row, i64 col) const {
        if (row < 0 || row >= layout_.rows || col < 0 || col >= layout_.cols)
            return Status::invalid_argument(
                "index (" + std::to_string(row) + "," + std::to_string(col)
                + ") out of range [" + std::to_string(layout_.rows) + "x"
                + std::to_string(layout_.cols) + "]", "DenseMatrix");
        return data_[linear_index(row, col)];
    }

    // ==== Metadata ====

    i64 rows() const { return layout_.rows; }
    i64 cols() const { return layout_.cols; }
    i64 size() const { return layout_.rows * layout_.cols; }
    bool is_square() const { return layout_.rows == layout_.cols; }
    i64 leading_dim() const { return layout_.leading_dim; }
    bool empty() const { return data_.empty(); }
    i32 abi_version() const { return kDenseMatrixAbiVersion; }

    const Layout& layout() const { return layout_; }
    bool is_row_major() const { return layout_.order == LayoutOrder::RowMajor; }
    bool is_col_major() const { return layout_.order == LayoutOrder::ColumnMajor; }
    bool is_contiguous() const { return layout_.is_contiguous(); }

    ScalarType scalar_type() const { return ScalarTypeOf<T>::value; }

    // ==== Memory ====

    T* data() { return data_.data(); }
    const T* data() const { return data_.data(); }

    void resize(i64 new_rows, i64 new_cols) {
        if (new_rows == layout_.rows && new_cols == layout_.cols) return;
        // Preserve existing data where dimensions overlap
        std::vector<T> new_data(static_cast<size_t>(new_rows * new_cols), T(0));
        i64 copy_rows = (new_rows < layout_.rows) ? new_rows : layout_.rows;
        i64 copy_cols = (new_cols < layout_.cols) ? new_cols : layout_.cols;
        for (i64 r = 0; r < copy_rows; ++r) {
            for (i64 c = 0; c < copy_cols; ++c) {
                size_t old_idx = linear_index(r, c);
                size_t new_idx;
                if (layout_.order == LayoutOrder::RowMajor)
                    new_idx = static_cast<size_t>(r * new_cols + c);
                else
                    new_idx = static_cast<size_t>(c * new_rows + r);
                new_data[new_idx] = data_[old_idx];
            }
        }
        data_ = std::move(new_data);
        init_layout(new_rows, new_cols, layout_.order);
        props_dirty_ = true;
    }

    void reserve(i64 capacity) {
        data_.reserve(static_cast<size_t>(capacity));
    }

    DenseMatrix clone() const {
        DenseMatrix m;
        m.data_        = data_;
        m.layout_      = layout_;
        m.props_       = props_;
        m.props_dirty_ = props_dirty_;
        return m;
    }

    // Returns an independent copy (safe view semantics with owned storage)
    DenseMatrix view() const { return clone(); }

    // ==== Properties (矩阵属性档案) ====

    const MatrixProperty& properties() const {
        if (props_dirty_) {
            recompute_properties();
            props_dirty_ = false;
        }
        return props_;
    }

    void set_property_hint(const MatrixProperty& p) {
        props_ = p;
        props_dirty_ = false;
    }

    // ==== Submatrix views ====

    DenseMatrix block(i64 row_start, i64 col_start, i64 num_rows, i64 num_cols) const {
        DenseMatrix sub(num_rows, num_cols, layout_.order);
        for (i64 r = 0; r < num_rows; ++r)
            for (i64 c = 0; c < num_cols; ++c)
                sub(r, c) = (*this)(row_start + r, col_start + c);
        return sub;
    }

    DenseMatrix row(i64 r) const { return block(r, 0, 1, layout_.cols); }
    DenseMatrix col(i64 c) const { return block(0, c, layout_.rows, 1); }

    DenseMatrix diagonal() const {
        i64 n = (layout_.rows < layout_.cols) ? layout_.rows : layout_.cols;
        DenseMatrix d(n, 1, layout_.order);
        for (i64 i = 0; i < n; ++i)
            d(i, 0) = (*this)(i, i);
        return d;
    }

    // ==== Transpose ====

    DenseMatrix transpose() const {
        DenseMatrix t(layout_.cols, layout_.rows, layout_.order);
        for (i64 r = 0; r < layout_.rows; ++r)
            for (i64 c = 0; c < layout_.cols; ++c)
                t(c, r) = (*this)(r, c);
        return t;
    }

    // Lazy transpose view: flips layout order without copying data
    DenseMatrix transpose_view() const {
        DenseMatrix tv;
        tv.data_ = data_;
        LayoutOrder flipped = (layout_.order == LayoutOrder::RowMajor)
                            ? LayoutOrder::ColumnMajor
                            : LayoutOrder::RowMajor;
        tv.init_layout(layout_.cols, layout_.rows, flipped);
        tv.props_dirty_ = true;
        return tv;
    }

    // ==== Arithmetic ====

    DenseMatrix operator+(const DenseMatrix& rhs) const {
        DenseMatrix result(layout_.rows, layout_.cols, layout_.order);
        for (size_t i = 0; i < data_.size(); ++i)
            result.data_[i] = data_[i] + rhs.data_[i];
        return result;
    }

    DenseMatrix operator-(const DenseMatrix& rhs) const {
        DenseMatrix result(layout_.rows, layout_.cols, layout_.order);
        for (size_t i = 0; i < data_.size(); ++i)
            result.data_[i] = data_[i] - rhs.data_[i];
        return result;
    }

    DenseMatrix& operator+=(const DenseMatrix& rhs) {
        for (size_t i = 0; i < data_.size(); ++i)
            data_[i] += rhs.data_[i];
        props_dirty_ = true;
        return *this;
    }

    DenseMatrix& operator-=(const DenseMatrix& rhs) {
        for (size_t i = 0; i < data_.size(); ++i)
            data_[i] -= rhs.data_[i];
        props_dirty_ = true;
        return *this;
    }

    DenseMatrix operator*(const T& scalar) const {
        DenseMatrix result(layout_.rows, layout_.cols, layout_.order);
        for (size_t i = 0; i < data_.size(); ++i)
            result.data_[i] = data_[i] * scalar;
        return result;
    }

    DenseMatrix& operator*=(const T& scalar) {
        for (size_t i = 0; i < data_.size(); ++i)
            data_[i] *= scalar;
        props_dirty_ = true;
        return *this;
    }

    DenseMatrix operator/(const T& scalar) const {
        DenseMatrix result(layout_.rows, layout_.cols, layout_.order);
        for (size_t i = 0; i < data_.size(); ++i)
            result.data_[i] = data_[i] / scalar;
        return result;
    }

    DenseMatrix& operator/=(const T& scalar) {
        for (size_t i = 0; i < data_.size(); ++i)
            data_[i] /= scalar;
        props_dirty_ = true;
        return *this;
    }

    DenseMatrix operator-() const {
        DenseMatrix result(layout_.rows, layout_.cols, layout_.order);
        for (size_t i = 0; i < data_.size(); ++i)
            result.data_[i] = -data_[i];
        return result;
    }

    // Matrix-matrix multiply (returns Result to report dimension mismatch)
    Result<DenseMatrix> multiply(const DenseMatrix& rhs) const {
        if (layout_.cols != rhs.layout_.rows)
            return Status::invalid_argument(
                "dimension mismatch: (" + std::to_string(layout_.rows) + "x"
                + std::to_string(layout_.cols) + ") * ("
                + std::to_string(rhs.layout_.rows) + "x"
                + std::to_string(rhs.layout_.cols) + ")", "DenseMatrix");

        DenseMatrix result(layout_.rows, rhs.layout_.cols, layout_.order);
        for (i64 i = 0; i < layout_.rows; ++i) {
            for (i64 j = 0; j < rhs.layout_.cols; ++j) {
                T sum = T(0);
                for (i64 k = 0; k < layout_.cols; ++k)
                    sum += (*this)(i, k) * rhs(k, j);
                result(i, j) = sum;
            }
        }
        return result;
    }

    // ==== Comparison ====

    bool approx_equal(const DenseMatrix& other, f64 tolerance = 1e-9) const {
        if (layout_.rows != other.layout_.rows || layout_.cols != other.layout_.cols)
            return false;
        for (size_t i = 0; i < data_.size(); ++i) {
            if (dense_detail::real_abs(data_[i] - other.data_[i]) > tolerance)
                return false;
        }
        return true;
    }

    // ==== Norms ====

    f64 frobenius_norm() const {
        f64 sum = 0.0;
        for (size_t i = 0; i < data_.size(); ++i) {
            f64 a = dense_detail::real_abs(data_[i]);
            sum += a * a;
        }
        return std::sqrt(sum);
    }

    f64 inf_norm() const {
        f64 max_row_sum = 0.0;
        for (i64 r = 0; r < layout_.rows; ++r) {
            f64 row_sum = 0.0;
            for (i64 c = 0; c < layout_.cols; ++c)
                row_sum += dense_detail::real_abs((*this)(r, c));
            if (row_sum > max_row_sum)
                max_row_sum = row_sum;
        }
        return max_row_sum;
    }

    f64 one_norm() const {
        f64 max_col_sum = 0.0;
        for (i64 c = 0; c < layout_.cols; ++c) {
            f64 col_sum = 0.0;
            for (i64 r = 0; r < layout_.rows; ++r)
                col_sum += dense_detail::real_abs((*this)(r, c));
            if (col_sum > max_col_sum)
                max_col_sum = col_sum;
        }
        return max_col_sum;
    }

    // ==== Workspace budget (工作区预算表) ====

    WorkspaceBudget workspace_budget() const {
        return WorkspaceBudget::estimate(layout_.rows, layout_.cols,
                                         static_cast<i64>(sizeof(T)));
    }

    // ==== Validation report (结果校验报告) ====
    // Validates A*x = b: computes residual and condition estimate.
    ValidationReport validate(const DenseMatrix& x, const DenseMatrix& b) const {
        ValidationReport report;
        auto ax_result = multiply(x);
        if (!ax_result.ok()) {
            report.passed = false;
            report.notes = ax_result.error().message();
            return report;
        }
        DenseMatrix residual = b - ax_result.value();
        report.residual_norm = residual.frobenius_norm();
        report.condition_number = estimate_condition_number();
        f64 b_norm = b.frobenius_norm();
        report.forward_error = (b_norm > 0.0)
                             ? report.residual_norm / b_norm
                             : report.residual_norm;
        report.passed = report.forward_error < 1e-6;
        return report;
    }

    // ==== Descriptor integration ====

    DenseDescriptor to_descriptor() const {
        DenseDescriptor desc;
        desc.abi_version = kDenseMatrixAbiVersion;

        auto& v = desc.view;
        v.scalar       = ScalarTypeOf<T>::value;
        v.element_size = static_cast<i64>(sizeof(T));
        v.alignment    = static_cast<i64>(alignof(T));
        v.ownership    = OwnershipModel::Owned;
        v.device       = DeviceType::Host;
        v.read_only    = false;
        v.byte_capacity = static_cast<i64>(data_.size() * sizeof(T));

        auto& lay = v.layout;
        lay.order = layout_.order;
        lay.shape = ShapeDescriptor::from_dims({layout_.rows, layout_.cols});
        if (layout_.order == LayoutOrder::RowMajor) {
            lay.strides[0] = layout_.cols;
            lay.strides[1] = 1;
        } else {
            lay.strides[0] = 1;
            lay.strides[1] = layout_.rows;
        }
        lay.byte_offset = 0;

        desc.batch.batch_count = 1;
        desc.batch.item_stride_bytes = 0;
        return desc;
    }

    // ==== I/O ====

    std::string describe() const {
        std::ostringstream os;
        os << "DenseMatrix<";
        if constexpr (std::is_same_v<T, f32>)                    os << "f32";
        else if constexpr (std::is_same_v<T, f64>)               os << "f64";
        else if constexpr (std::is_same_v<T, std::complex<f32>>) os << "complex<f32>";
        else if constexpr (std::is_same_v<T, std::complex<f64>>) os << "complex<f64>";
        os << "> " << layout_.rows << "x" << layout_.cols;
        os << " [" << (is_row_major() ? "RowMajor" : "ColumnMajor") << "]";
        os << " ld=" << layout_.leading_dim;
        os << " abi=v" << kDenseMatrixAbiVersion;

        const auto& p = properties();
        if (p.symmetric)         os << " symmetric";
        if (p.hermitian)         os << " hermitian";
        if (p.upper_triangular)  os << " upper_tri";
        if (p.lower_triangular)  os << " lower_tri";
        if (p.diagonal)          os << " diagonal";
        if (p.positive_definite) os << " spd";
        if (p.banded)            os << " banded[" << p.lower_bandwidth
                                     << "," << p.upper_bandwidth << "]";
        return os.str();
    }

    std::string to_string() const {
        std::ostringstream os;
        os << describe() << "\n";
        for (i64 r = 0; r < layout_.rows; ++r) {
            os << "[ ";
            for (i64 c = 0; c < layout_.cols; ++c) {
                if (c > 0) os << ", ";
                os << (*this)(r, c);
            }
            os << " ]\n";
        }
        return os.str();
    }

private:
    std::vector<T>         data_;
    Layout                 layout_{};
    mutable MatrixProperty props_{};
    mutable bool           props_dirty_ = true;

    void init_layout(i64 rows, i64 cols, LayoutOrder order) {
        layout_.rows  = rows;
        layout_.cols  = cols;
        layout_.order = order;
        if (order == LayoutOrder::RowMajor) {
            layout_.leading_dim = cols;
            layout_.row_stride  = cols;
            layout_.col_stride  = 1;
        } else {
            layout_.leading_dim = rows;
            layout_.row_stride  = 1;
            layout_.col_stride  = rows;
        }
    }

    size_t linear_index(i64 row, i64 col) const {
        if (layout_.order == LayoutOrder::RowMajor)
            return static_cast<size_t>(row * layout_.row_stride + col);
        else
            return static_cast<size_t>(col * layout_.col_stride + row);
    }

    void recompute_properties() const {
        props_.reset();
        if (layout_.rows == 0 || layout_.cols == 0) return;
        if (!is_square()) return;

        i64 n = layout_.rows;
        constexpr f64 eps = 1e-12;

        // Symmetry / hermitian
        bool sym = true;
        bool herm = true;
        for (i64 r = 0; r < n && (sym || herm); ++r) {
            for (i64 c = r + 1; c < n && (sym || herm); ++c) {
                T a = (*this)(r, c);
                T b = (*this)(c, r);
                if (dense_detail::real_abs(a - b) > eps)
                    sym = false;
                if (dense_detail::real_abs(a - dense_detail::conj_val(b)) > eps)
                    herm = false;
            }
        }
        props_.symmetric = sym;
        props_.hermitian = herm;

        // Triangularity
        bool upper = true;
        bool lower = true;
        for (i64 r = 0; r < n; ++r) {
            for (i64 c = 0; c < r && upper; ++c) {
                if (dense_detail::real_abs((*this)(r, c)) > eps)
                    upper = false;
            }
            for (i64 c = r + 1; c < n && lower; ++c) {
                if (dense_detail::real_abs((*this)(r, c)) > eps)
                    lower = false;
            }
        }
        props_.upper_triangular = upper;
        props_.lower_triangular = lower;
        props_.diagonal = upper && lower;

        // Bandedness
        i32 lb = 0, ub = 0;
        for (i64 r = 0; r < n; ++r) {
            for (i64 c = 0; c < n; ++c) {
                if (dense_detail::real_abs((*this)(r, c)) > eps) {
                    i32 diff = static_cast<i32>(r - c);
                    if (diff > lb) lb = diff;
                    if (-diff > ub) ub = -diff;
                }
            }
        }
        props_.lower_bandwidth = lb;
        props_.upper_bandwidth = ub;
        props_.banded = (lb < static_cast<i32>(n) - 1)
                     || (ub < static_cast<i32>(n) - 1);

        // Positive-definiteness heuristic (diagonal dominance for symmetric/hermitian)
        if (props_.symmetric || props_.hermitian) {
            bool spd_candidate = true;
            for (i64 i = 0; i < n && spd_candidate; ++i) {
                f64 diag_val = dense_detail::real_abs((*this)(i, i));
                if (diag_val <= eps) {
                    spd_candidate = false;
                    break;
                }
                f64 off_diag_sum = 0.0;
                for (i64 j = 0; j < n; ++j) {
                    if (j != i)
                        off_diag_sum += dense_detail::real_abs((*this)(i, j));
                }
                if (off_diag_sum >= diag_val)
                    spd_candidate = false;
            }
            props_.positive_definite = spd_candidate;
        }
    }

    // Condition number estimate via ||A||_inf and diagonal dominance
    f64 estimate_condition_number() const {
        if (!is_square() || layout_.rows == 0) return 0.0;
        f64 norm_a = inf_norm();
        if (norm_a == 0.0) return 0.0;

        i64 n = layout_.rows;
        f64 min_dominance = 1e30;
        for (i64 i = 0; i < n; ++i) {
            f64 diag = dense_detail::real_abs((*this)(i, i));
            f64 off = 0.0;
            for (i64 j = 0; j < n; ++j) {
                if (j != i) off += dense_detail::real_abs((*this)(i, j));
            }
            f64 dom = diag - off;
            if (dom < min_dominance)
                min_dominance = dom;
        }
        if (min_dominance <= 0.0)
            return 1e15; // likely ill-conditioned
        return norm_a / min_dominance;
    }
};

// ---- Free function: scalar * matrix ----
template <typename T>
DenseMatrix<T> operator*(const T& scalar, const DenseMatrix<T>& m) {
    return m * scalar;
}

// ---- Common type aliases ----
using DenseMatrixF32  = DenseMatrix<f32>;
using DenseMatrixF64  = DenseMatrix<f64>;
using DenseMatrixCF32 = DenseMatrix<std::complex<f32>>;
using DenseMatrixCF64 = DenseMatrix<std::complex<f64>>;

} // namespace hola::algo
