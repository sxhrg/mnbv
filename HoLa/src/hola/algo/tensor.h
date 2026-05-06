// hola/algo/tensor.h - Unified N-dimensional tensor for HoLa linear algebra
// 专题05: 张量表示与张量算子
#pragma once

#include "hola/algo/types.h"
#include "hola/algo/descriptors.h"
#include "hola/algo/dense_matrix.h"
#include "hola/core/status.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <numeric>
#include <random>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

namespace hola::algo {

inline constexpr i32 kTensorAbiVersion = 1;

namespace tensor_detail {

inline std::vector<i64> compute_strides(const std::vector<i64>& shape) {
    if (shape.empty()) return {};
    std::vector<i64> strides(shape.size(), 1);
    for (i64 i = static_cast<i64>(shape.size()) - 2; i >= 0; --i) {
        auto ui = static_cast<size_t>(i);
        strides[ui] = strides[ui + 1] * shape[ui + 1];
    }
    return strides;
}

inline i64 numel_from_shape(const std::vector<i64>& shape) {
    if (shape.empty()) return 1;
    i64 n = 1;
    for (auto s : shape) n *= s;
    return n;
}

inline i64 linear_offset(const i64* indices, const i64* strides, i64 ndim) {
    i64 off = 0;
    for (i64 i = 0; i < ndim; ++i) off += indices[i] * strides[i];
    return off;
}

inline std::vector<i64> broadcast_shapes(const std::vector<i64>& a, const std::vector<i64>& b) {
    size_t ndim = (a.size() > b.size()) ? a.size() : b.size();
    std::vector<i64> result(ndim);
    for (size_t i = 0; i < ndim; ++i) {
        i64 da = (i < ndim - a.size()) ? 1 : a[a.size() - (ndim - i)];
        i64 db = (i < ndim - b.size()) ? 1 : b[b.size() - (ndim - i)];
        if (da == db) result[i] = da;
        else if (da == 1) result[i] = db;
        else if (db == 1) result[i] = da;
        else return {};
    }
    return result;
}

inline std::vector<i64> broadcast_strides(const std::vector<i64>& orig_shape,
                                           const std::vector<i64>& orig_strides,
                                           const std::vector<i64>& bcast_shape) {
    size_t ndim = bcast_shape.size();
    size_t orig_ndim = orig_shape.size();
    std::vector<i64> result(ndim, 0);
    for (size_t i = 0; i < ndim; ++i) {
        if (i >= ndim - orig_ndim) {
            size_t oi = i - (ndim - orig_ndim);
            result[i] = (orig_shape[oi] == bcast_shape[i]) ? orig_strides[oi] : 0;
        }
    }
    return result;
}

inline bool increment_index(std::vector<i64>& idx, const std::vector<i64>& shape) {
    for (i64 i = static_cast<i64>(idx.size()) - 1; i >= 0; --i) {
        auto ui = static_cast<size_t>(i);
        if (++idx[ui] < shape[ui]) return true;
        idx[ui] = 0;
    }
    return false;
}

} // namespace tensor_detail

// ============================================================================
// Tensor<T> - N-dimensional tensor for scientific computing
// ============================================================================
template <typename T>
class Tensor {
    static_assert(std::is_same_v<T, f32> || std::is_same_v<T, f64>
               || std::is_same_v<T, i32> || std::is_same_v<T, i64>,
                  "Tensor only supports f32, f64, i32, i64");
public:
    // ==== Construction ====

    Tensor() = default;

    explicit Tensor(std::vector<i64> shape)
        : shape_(std::move(shape))
        , strides_(tensor_detail::compute_strides(shape_))
        , data_(static_cast<size_t>(tensor_detail::numel_from_shape(shape_)), T(0))
    {}

    Tensor(std::vector<i64> shape, T fill_value)
        : shape_(std::move(shape))
        , strides_(tensor_detail::compute_strides(shape_))
        , data_(static_cast<size_t>(tensor_detail::numel_from_shape(shape_)), fill_value)
    {}

    // ==== Named constructors ====

    static Tensor zeros(std::vector<i64> shape) {
        return Tensor(std::move(shape), T(0));
    }

    static Tensor ones(std::vector<i64> shape) {
        return Tensor(std::move(shape), T(1));
    }

    static Tensor full(std::vector<i64> shape, T value) {
        return Tensor(std::move(shape), value);
    }

    static Tensor arange(T start, T stop, T step = T(1)) {
        std::vector<T> vals;
        if (step > T(0)) {
            for (T v = start; v < stop; v += step) vals.push_back(v);
        } else if (step < T(0)) {
            for (T v = start; v > stop; v += step) vals.push_back(v);
        }
        Tensor t({static_cast<i64>(vals.size())});
        t.data_ = std::move(vals);
        return t;
    }

    static Tensor linspace(T start, T stop, i64 count) {
        Tensor t({count});
        if (count <= 0) return t;
        if (count == 1) { t.data_[0] = start; return t; }
        for (i64 i = 0; i < count; ++i) {
            f64 frac = static_cast<f64>(i) / static_cast<f64>(count - 1);
            t.data_[static_cast<size_t>(i)] =
                static_cast<T>(static_cast<f64>(start) * (1.0 - frac)
                             + static_cast<f64>(stop) * frac);
        }
        return t;
    }

    static Tensor from_data(std::vector<i64> shape, const std::vector<T>& data) {
        Tensor t(std::move(shape));
        i64 n = t.numel();
        size_t copy_n = static_cast<size_t>(
            (n < static_cast<i64>(data.size())) ? n : static_cast<i64>(data.size()));
        std::copy_n(data.begin(), copy_n, t.data_.begin());
        return t;
    }

    static Tensor identity_matrix(i64 n) {
        Tensor t({n, n});
        for (i64 i = 0; i < n; ++i)
            t.data_[static_cast<size_t>(i * n + i)] = T(1);
        return t;
    }

    static Tensor random_uniform(std::vector<i64> shape, T low = T(0), T high = T(1), u64 seed = 42) {
        Tensor t(std::move(shape));
        std::mt19937_64 rng(seed);
        if constexpr (std::is_floating_point_v<T>) {
            std::uniform_real_distribution<T> dist(low, high);
            for (auto& v : t.data_) v = dist(rng);
        } else {
            std::uniform_int_distribution<T> dist(low, high);
            for (auto& v : t.data_) v = dist(rng);
        }
        return t;
    }

    // ==== Metadata ====

    i64 ndim() const { return static_cast<i64>(shape_.size()); }
    const std::vector<i64>& shape() const { return shape_; }

    i64 shape(i64 dim) const {
        if (dim < 0) dim += ndim();
        return shape_[static_cast<size_t>(dim)];
    }

    const std::vector<i64>& strides() const { return strides_; }
    i64 numel() const { return tensor_detail::numel_from_shape(shape_); }
    i64 byte_size() const { return numel() * static_cast<i64>(sizeof(T)); }

    bool is_contiguous() const {
        if (shape_.empty()) return true;
        return strides_ == tensor_detail::compute_strides(shape_);
    }

    bool is_scalar() const { return shape_.empty() || numel() == 1; }
    bool is_vector() const { return shape_.size() == 1; }
    bool is_matrix() const { return shape_.size() == 2; }

    std::string describe() const {
        std::ostringstream os;
        os << "Tensor<";
        if constexpr (std::is_same_v<T, f32>) os << "f32";
        else if constexpr (std::is_same_v<T, f64>) os << "f64";
        else if constexpr (std::is_same_v<T, i32>) os << "i32";
        else if constexpr (std::is_same_v<T, i64>) os << "i64";
        os << ">(";
        for (size_t i = 0; i < shape_.size(); ++i) {
            if (i > 0) os << ", ";
            os << shape_[i];
        }
        os << ") numel=" << numel()
           << " contiguous=" << (is_contiguous() ? "yes" : "no")
           << " abi=v" << kTensorAbiVersion;
        return os.str();
    }

    // ==== Element access ====

    T& operator()(std::initializer_list<i64> indices) {
        return data_[static_cast<size_t>(offset_ + compute_offset(indices))];
    }

    const T& operator()(std::initializer_list<i64> indices) const {
        return data_[static_cast<size_t>(offset_ + compute_offset(indices))];
    }

    Result<T> at(std::initializer_list<i64> indices) const {
        if (static_cast<i64>(indices.size()) != ndim())
            return Status::invalid_argument(
                "index rank " + std::to_string(indices.size())
                + " != tensor rank " + std::to_string(ndim()), "Tensor");
        auto it = indices.begin();
        for (i64 d = 0; d < ndim(); ++d, ++it) {
            if (*it < 0 || *it >= shape_[static_cast<size_t>(d)])
                return Status::invalid_argument(
                    "index " + std::to_string(*it) + " out of range for dim "
                    + std::to_string(d) + " (size " + std::to_string(shape_[static_cast<size_t>(d)]) + ")",
                    "Tensor");
        }
        return data_[static_cast<size_t>(offset_ + compute_offset(indices))];
    }

    T& flat(i64 idx) {
        return data_[static_cast<size_t>(offset_ + idx)];
    }

    const T& flat(i64 idx) const {
        return data_[static_cast<size_t>(offset_ + idx)];
    }

    T* data() { return data_.data() + offset_; }
    const T* data() const { return data_.data() + offset_; }

    // ==== Reshaping and views ====

    Tensor reshape(std::vector<i64> new_shape) const {
        // Handle one -1 dimension
        i64 neg_idx = -1;
        i64 known_product = 1;
        for (size_t i = 0; i < new_shape.size(); ++i) {
            if (new_shape[i] == -1) {
                neg_idx = static_cast<i64>(i);
            } else {
                known_product *= new_shape[i];
            }
        }
        if (neg_idx >= 0) {
            new_shape[static_cast<size_t>(neg_idx)] = numel() / known_product;
        }

        Tensor result;
        result.shape_ = std::move(new_shape);
        result.strides_ = tensor_detail::compute_strides(result.shape_);
        result.offset_ = 0;
        if (is_contiguous()) {
            // Copy data directly from contiguous region
            result.data_.assign(data_.begin() + offset_,
                                data_.begin() + offset_ + numel());
        } else {
            result.data_.resize(static_cast<size_t>(numel()));
            copy_to_contiguous(result.data_.data());
        }
        return result;
    }

    Tensor view(std::vector<i64> new_shape) const {
        // view requires contiguous layout
        Tensor result;
        result.shape_ = std::move(new_shape);
        result.strides_ = tensor_detail::compute_strides(result.shape_);
        result.data_ = data_;
        result.offset_ = offset_;
        return result;
    }

    Tensor squeeze() const {
        std::vector<i64> new_shape;
        std::vector<i64> new_strides;
        for (size_t i = 0; i < shape_.size(); ++i) {
            if (shape_[i] != 1) {
                new_shape.push_back(shape_[i]);
                new_strides.push_back(strides_[i]);
            }
        }
        Tensor result;
        result.shape_ = std::move(new_shape);
        result.strides_ = std::move(new_strides);
        result.data_ = data_;
        result.offset_ = offset_;
        return result;
    }

    Tensor unsqueeze(i64 dim) const {
        if (dim < 0) dim += ndim() + 1;
        auto ud = static_cast<size_t>(dim);
        std::vector<i64> new_shape = shape_;
        std::vector<i64> new_strides = strides_;
        i64 stride_val = (ud < strides_.size()) ? strides_[ud] * shape_[ud] : 1;
        if (ud > 0 && ud <= strides_.size()) {
            stride_val = strides_[ud - 1] * shape_[ud - 1];
            // Actually for unsqueeze, the new stride at inserted dim should be
            // the product of the stride and size at that position
        }
        // Simpler: for a size-1 dim, stride value doesn't matter for indexing
        // but we set it to what a contiguous layout would have
        if (ud < shape_.size()) {
            stride_val = strides_[ud] * shape_[ud];
        } else if (!strides_.empty()) {
            stride_val = 1; // last dim
        } else {
            stride_val = 1;
        }
        new_shape.insert(new_shape.begin() + static_cast<ptrdiff_t>(dim), 1);
        new_strides.insert(new_strides.begin() + static_cast<ptrdiff_t>(dim), stride_val);

        Tensor result;
        result.shape_ = std::move(new_shape);
        result.strides_ = std::move(new_strides);
        result.data_ = data_;
        result.offset_ = offset_;
        return result;
    }

    Tensor permute(std::vector<i64> dims) const {
        Tensor result;
        result.shape_.resize(dims.size());
        result.strides_.resize(dims.size());
        for (size_t i = 0; i < dims.size(); ++i) {
            auto d = static_cast<size_t>(dims[i]);
            result.shape_[i] = shape_[d];
            result.strides_[i] = strides_[d];
        }
        result.data_ = data_;
        result.offset_ = offset_;
        return result;
    }

    Tensor transpose(i64 dim0, i64 dim1) const {
        if (dim0 < 0) dim0 += ndim();
        if (dim1 < 0) dim1 += ndim();
        std::vector<i64> dims(static_cast<size_t>(ndim()));
        std::iota(dims.begin(), dims.end(), i64(0));
        std::swap(dims[static_cast<size_t>(dim0)], dims[static_cast<size_t>(dim1)]);
        return permute(dims);
    }

    Tensor contiguous() const {
        if (is_contiguous() && offset_ == 0) return *this;
        Tensor result;
        result.shape_ = shape_;
        result.strides_ = tensor_detail::compute_strides(shape_);
        result.offset_ = 0;
        result.data_.resize(static_cast<size_t>(numel()));
        copy_to_contiguous(result.data_.data());
        return result;
    }

    Tensor slice(i64 dim, i64 start, i64 end) const {
        if (dim < 0) dim += ndim();
        auto ud = static_cast<size_t>(dim);
        if (start < 0) start += shape_[ud];
        if (end < 0) end += shape_[ud];
        if (end > shape_[ud]) end = shape_[ud];
        i64 len = end - start;

        Tensor result;
        result.shape_ = shape_;
        result.shape_[ud] = len;
        result.strides_ = strides_;
        result.data_ = data_;
        result.offset_ = offset_ + start * strides_[ud];
        return result;
    }

    Tensor narrow(i64 dim, i64 start, i64 length) const {
        return slice(dim, start, start + length);
    }

    // ==== Element-wise operations ====

    Tensor operator+(const Tensor& other) const {
        return binary_op(other, [](T a, T b) { return a + b; });
    }

    Tensor operator-(const Tensor& other) const {
        return binary_op(other, [](T a, T b) { return a - b; });
    }

    Tensor operator*(const Tensor& other) const {
        return binary_op(other, [](T a, T b) { return a * b; });
    }

    Tensor operator/(const Tensor& other) const {
        return binary_op(other, [](T a, T b) { return a / b; });
    }

    Tensor operator+(T scalar) const {
        return unary_op([scalar](T v) { return v + scalar; });
    }

    Tensor operator*(T scalar) const {
        return unary_op([scalar](T v) { return v * scalar; });
    }

    Tensor operator-() const {
        return unary_op([](T v) { return -v; });
    }

    Tensor abs() const {
        if constexpr (std::is_unsigned_v<T>) {
            return *this;
        } else {
            return unary_op([](T v) { return v < T(0) ? -v : v; });
        }
    }

    Tensor sqrt() const {
        return unary_op([](T v) { return static_cast<T>(std::sqrt(static_cast<f64>(v))); });
    }

    Tensor pow(T exponent) const {
        return unary_op([exponent](T v) {
            return static_cast<T>(std::pow(static_cast<f64>(v), static_cast<f64>(exponent)));
        });
    }

    Tensor exp() const {
        return unary_op([](T v) { return static_cast<T>(std::exp(static_cast<f64>(v))); });
    }

    Tensor log() const {
        return unary_op([](T v) { return static_cast<T>(std::log(static_cast<f64>(v))); });
    }

    Tensor clamp(T min_val, T max_val) const {
        return unary_op([min_val, max_val](T v) {
            return (v < min_val) ? min_val : ((v > max_val) ? max_val : v);
        });
    }

    void fill_(T value) {
        if (is_contiguous() && offset_ == 0) {
            std::fill(data_.begin(), data_.end(), value);
        } else {
            std::vector<i64> idx(shape_.size(), 0);
            i64 n = numel();
            for (i64 i = 0; i < n; ++i) {
                data_[static_cast<size_t>(offset_ +
                    tensor_detail::linear_offset(idx.data(), strides_.data(), ndim()))] = value;
                tensor_detail::increment_index(idx, shape_);
            }
        }
    }

    void zero_() { fill_(T(0)); }

    // ==== Reductions (full) ====

    T sum() const {
        T acc = T(0);
        iterate_elements([&](T v) { acc += v; });
        return acc;
    }

    T mean() const {
        return sum() / static_cast<T>(numel());
    }

    T max_val() const {
        T best = flat_read(0);
        iterate_elements([&](T v) { if (v > best) best = v; });
        return best;
    }

    T min_val() const {
        T best = flat_read(0);
        iterate_elements([&](T v) { if (v < best) best = v; });
        return best;
    }

    i64 argmax() const {
        T best = flat_read(0);
        i64 best_idx = 0;
        i64 counter = 0;
        iterate_elements([&](T v) {
            if (v > best) { best = v; best_idx = counter; }
            ++counter;
        });
        return best_idx;
    }

    i64 argmin() const {
        T best = flat_read(0);
        i64 best_idx = 0;
        i64 counter = 0;
        iterate_elements([&](T v) {
            if (v < best) { best = v; best_idx = counter; }
            ++counter;
        });
        return best_idx;
    }

    T norm(T p = T(2)) const {
        f64 acc = 0.0;
        iterate_elements([&](T v) {
            acc += std::pow(std::abs(static_cast<f64>(v)), static_cast<f64>(p));
        });
        return static_cast<T>(std::pow(acc, 1.0 / static_cast<f64>(p)));
    }

    // ==== Reductions along dimension ====

    Tensor sum(i64 dim, bool keepdim = false) const {
        return reduce_dim(dim, keepdim, T(0), [](T acc, T v) { return acc + v; });
    }

    Tensor mean(i64 dim, bool keepdim = false) const {
        if (dim < 0) dim += ndim();
        auto ud = static_cast<size_t>(dim);
        i64 dim_size = shape_[ud];
        Tensor s = sum(dim, keepdim);
        T divisor = static_cast<T>(dim_size);
        for (auto& v : s.data_) v /= divisor;
        return s;
    }

    Tensor max(i64 dim, bool keepdim = false) const {
        return reduce_dim_init_first(dim, keepdim, [](T acc, T v) { return (v > acc) ? v : acc; });
    }

    Tensor min(i64 dim, bool keepdim = false) const {
        return reduce_dim_init_first(dim, keepdim, [](T acc, T v) { return (v < acc) ? v : acc; });
    }

    // ==== Tensor contractions ====

    static Tensor matmul(const Tensor& a, const Tensor& b) {
        // Both must be 2D
        i64 M = a.shape(0), K = a.shape(1);
        i64 K2 = b.shape(0), N = b.shape(1);
        (void)K2; // K must equal K2

        Tensor result({M, N});
        for (i64 i = 0; i < M; ++i) {
            for (i64 j = 0; j < N; ++j) {
                T acc = T(0);
                for (i64 k = 0; k < K; ++k) {
                    acc += a({i, k}) * b({k, j});
                }
                result({i, j}) = acc;
            }
        }
        return result;
    }

    static Tensor tensordot(const Tensor& a, const Tensor& b, i64 dims) {
        // Contract last `dims` axes of a with first `dims` axes of b
        i64 a_ndim = a.ndim();
        i64 b_ndim = b.ndim();

        // Compute contracted size
        i64 contract_size = 1;
        for (i64 i = 0; i < dims; ++i) {
            contract_size *= a.shape(a_ndim - dims + i);
        }

        // Compute free dimensions
        std::vector<i64> result_shape;
        i64 a_free = 1;
        for (i64 i = 0; i < a_ndim - dims; ++i) {
            result_shape.push_back(a.shape(i));
            a_free *= a.shape(i);
        }
        i64 b_free = 1;
        for (i64 i = dims; i < b_ndim; ++i) {
            result_shape.push_back(b.shape(i));
            b_free *= b.shape(i);
        }

        // Reshape a to (a_free, contract_size) and b to (contract_size, b_free)
        Tensor a_flat = a.reshape({a_free, contract_size});
        Tensor b_flat = b.reshape({contract_size, b_free});
        Tensor c_flat = matmul(a_flat, b_flat);

        if (result_shape.empty()) {
            return c_flat; // scalar-like
        }
        return c_flat.reshape(result_shape);
    }

    static Tensor outer(const Tensor& a, const Tensor& b) {
        i64 na = a.numel();
        i64 nb = b.numel();
        Tensor result({na, nb});
        Tensor a_cont = a.contiguous();
        Tensor b_cont = b.contiguous();
        for (i64 i = 0; i < na; ++i) {
            for (i64 j = 0; j < nb; ++j) {
                result.data_[static_cast<size_t>(i * nb + j)] =
                    a_cont.data_[static_cast<size_t>(i)] * b_cont.data_[static_cast<size_t>(j)];
            }
        }
        return result;
    }

    Tensor dot(const Tensor& other) const {
        Tensor a_cont = contiguous();
        Tensor b_cont = other.contiguous();
        i64 n = numel();
        T acc = T(0);
        for (i64 i = 0; i < n; ++i) {
            acc += a_cont.data_[static_cast<size_t>(i)] * b_cont.data_[static_cast<size_t>(i)];
        }
        Tensor result({});
        result.data_ = {acc};
        result.shape_ = {};
        result.strides_ = {};
        return result;
    }

    // ==== Comparison ====

    bool approx_equal(const Tensor& other, T tol = T(1e-6)) const {
        if (shape_ != other.shape_) return false;
        Tensor a_cont = contiguous();
        Tensor b_cont = other.contiguous();
        i64 n = numel();
        for (i64 i = 0; i < n; ++i) {
            T diff = a_cont.data_[static_cast<size_t>(i)] - b_cont.data_[static_cast<size_t>(i)];
            if (diff < T(0)) diff = -diff;
            if (diff > tol) return false;
        }
        return true;
    }

    Tensor eq(const Tensor& other) const {
        return binary_op(other, [](T a, T b) -> T { return (a == b) ? T(1) : T(0); });
    }

    // ==== Conversion ====

    DenseMatrix<T> to_matrix() const {
        i64 r = shape(0), c = shape(1);
        DenseMatrix<T> m(r, c);
        Tensor cont = contiguous();
        for (i64 i = 0; i < r; ++i)
            for (i64 j = 0; j < c; ++j)
                m(i, j) = cont.data_[static_cast<size_t>(i * c + j)];
        return m;
    }

    static Tensor from_matrix(const DenseMatrix<T>& m) {
        Tensor t({m.rows(), m.cols()});
        for (i64 i = 0; i < m.rows(); ++i)
            for (i64 j = 0; j < m.cols(); ++j)
                t.data_[static_cast<size_t>(i * m.cols() + j)] = m(i, j);
        return t;
    }

    ShapeDescriptor to_shape_descriptor() const {
        ShapeDescriptor sd;
        sd.rank = static_cast<i32>(ndim());
        for (i64 i = 0; i < ndim() && i < kMaxDescriptorRank; ++i)
            sd.extents[static_cast<size_t>(i)] = shape_[static_cast<size_t>(i)];
        return sd;
    }

private:
    std::vector<T> data_;
    std::vector<i64> shape_;
    std::vector<i64> strides_;
    i64 offset_ = 0;

    // Compute linear offset from initializer_list indices using strides
    i64 compute_offset(std::initializer_list<i64> indices) const {
        i64 off = 0;
        auto it = indices.begin();
        for (size_t i = 0; i < strides_.size() && it != indices.end(); ++i, ++it) {
            off += (*it) * strides_[i];
        }
        return off;
    }

    // Read element at flat contiguous index (iterating in row-major order over logical shape)
    T flat_read(i64 flat_idx) const {
        if (is_contiguous()) {
            return data_[static_cast<size_t>(offset_ + flat_idx)];
        }
        // Decompose flat_idx into multi-index
        std::vector<i64> idx(shape_.size());
        i64 rem = flat_idx;
        auto contig_strides = tensor_detail::compute_strides(shape_);
        for (size_t i = 0; i < shape_.size(); ++i) {
            if (contig_strides[i] > 0) {
                idx[i] = rem / contig_strides[i];
                rem %= contig_strides[i];
            }
        }
        i64 off = 0;
        for (size_t i = 0; i < strides_.size(); ++i)
            off += idx[i] * strides_[i];
        return data_[static_cast<size_t>(offset_ + off)];
    }

    // Copy all elements to a contiguous buffer in row-major order
    void copy_to_contiguous(T* dst) const {
        if (shape_.empty()) {
            dst[0] = data_[static_cast<size_t>(offset_)];
            return;
        }
        std::vector<i64> idx(shape_.size(), 0);
        i64 n = numel();
        for (i64 i = 0; i < n; ++i) {
            i64 off = 0;
            for (size_t d = 0; d < strides_.size(); ++d)
                off += idx[d] * strides_[d];
            dst[i] = data_[static_cast<size_t>(offset_ + off)];
            tensor_detail::increment_index(idx, shape_);
        }
    }

    // Iterate all elements in logical order, calling fn(value)
    template <typename Fn>
    void iterate_elements(Fn fn) const {
        if (is_contiguous() && offset_ == 0) {
            for (size_t i = 0; i < data_.size(); ++i)
                fn(data_[i]);
            return;
        }
        if (shape_.empty()) {
            fn(data_[static_cast<size_t>(offset_)]);
            return;
        }
        std::vector<i64> idx(shape_.size(), 0);
        i64 n = numel();
        for (i64 i = 0; i < n; ++i) {
            i64 off = 0;
            for (size_t d = 0; d < strides_.size(); ++d)
                off += idx[d] * strides_[d];
            fn(data_[static_cast<size_t>(offset_ + off)]);
            tensor_detail::increment_index(idx, shape_);
        }
    }

    // Unary element-wise operation producing a new contiguous tensor
    template <typename Fn>
    Tensor unary_op(Fn fn) const {
        Tensor result;
        result.shape_ = shape_;
        result.strides_ = tensor_detail::compute_strides(shape_);
        result.offset_ = 0;
        result.data_.resize(static_cast<size_t>(numel()));
        if (is_contiguous() && offset_ == 0) {
            for (size_t i = 0; i < data_.size(); ++i)
                result.data_[i] = fn(data_[i]);
        } else {
            std::vector<i64> idx(shape_.size(), 0);
            i64 n = numel();
            for (i64 i = 0; i < n; ++i) {
                i64 off = 0;
                for (size_t d = 0; d < strides_.size(); ++d)
                    off += idx[d] * strides_[d];
                result.data_[static_cast<size_t>(i)] =
                    fn(data_[static_cast<size_t>(offset_ + off)]);
                tensor_detail::increment_index(idx, shape_);
            }
        }
        return result;
    }

    // Binary element-wise operation with broadcasting
    template <typename Fn>
    Tensor binary_op(const Tensor& other, Fn fn) const {
        auto out_shape = tensor_detail::broadcast_shapes(shape_, other.shape_);
        // If shapes match exactly and both contiguous, fast path
        if (shape_ == other.shape_ && is_contiguous() && other.is_contiguous()
            && offset_ == 0 && other.offset_ == 0) {
            Tensor result;
            result.shape_ = shape_;
            result.strides_ = tensor_detail::compute_strides(shape_);
            result.offset_ = 0;
            result.data_.resize(data_.size());
            for (size_t i = 0; i < data_.size(); ++i)
                result.data_[i] = fn(data_[i], other.data_[i]);
            return result;
        }

        // General broadcast path
        auto a_strides = tensor_detail::broadcast_strides(shape_, strides_, out_shape);
        auto b_strides = tensor_detail::broadcast_strides(other.shape_, other.strides_, out_shape);

        Tensor result;
        result.shape_ = out_shape;
        result.strides_ = tensor_detail::compute_strides(out_shape);
        result.offset_ = 0;
        i64 n = tensor_detail::numel_from_shape(out_shape);
        result.data_.resize(static_cast<size_t>(n));

        std::vector<i64> idx(out_shape.size(), 0);
        for (i64 i = 0; i < n; ++i) {
            i64 a_off = 0, b_off = 0;
            for (size_t d = 0; d < out_shape.size(); ++d) {
                a_off += idx[d] * a_strides[d];
                b_off += idx[d] * b_strides[d];
            }
            result.data_[static_cast<size_t>(i)] =
                fn(data_[static_cast<size_t>(offset_ + a_off)],
                   other.data_[static_cast<size_t>(other.offset_ + b_off)]);
            tensor_detail::increment_index(idx, out_shape);
        }
        return result;
    }

    // Reduce along a dimension with an initial value
    template <typename Fn>
    Tensor reduce_dim(i64 dim, bool keepdim, T init, Fn fn) const {
        if (dim < 0) dim += ndim();
        auto ud = static_cast<size_t>(dim);

        // Build output shape
        std::vector<i64> out_shape;
        for (size_t i = 0; i < shape_.size(); ++i) {
            if (i == ud) {
                if (keepdim) out_shape.push_back(1);
            } else {
                out_shape.push_back(shape_[i]);
            }
        }
        if (out_shape.empty()) out_shape.push_back(1);

        Tensor result(out_shape, init);

        // Iterate over all elements, mapping each to the reduced output index
        std::vector<i64> idx(shape_.size(), 0);
        i64 n = numel();
        for (i64 i = 0; i < n; ++i) {
            // Compute source offset
            i64 src_off = 0;
            for (size_t d = 0; d < strides_.size(); ++d)
                src_off += idx[d] * strides_[d];
            T val = data_[static_cast<size_t>(offset_ + src_off)];

            // Compute output index
            std::vector<i64> out_idx;
            for (size_t d = 0; d < shape_.size(); ++d) {
                if (d == ud) {
                    if (keepdim) out_idx.push_back(0);
                } else {
                    out_idx.push_back(idx[d]);
                }
            }
            if (out_idx.empty()) out_idx.push_back(0);

            i64 dst_off = 0;
            for (size_t d = 0; d < result.strides_.size(); ++d)
                dst_off += out_idx[d] * result.strides_[d];

            result.data_[static_cast<size_t>(dst_off)] =
                fn(result.data_[static_cast<size_t>(dst_off)], val);

            tensor_detail::increment_index(idx, shape_);
        }
        return result;
    }

    // Reduce along a dimension, initializing with the first element along that dim
    template <typename Fn>
    Tensor reduce_dim_init_first(i64 dim, bool keepdim, Fn fn) const {
        if (dim < 0) dim += ndim();
        auto ud = static_cast<size_t>(dim);

        // Build output shape
        std::vector<i64> out_shape;
        for (size_t i = 0; i < shape_.size(); ++i) {
            if (i == ud) {
                if (keepdim) out_shape.push_back(1);
            } else {
                out_shape.push_back(shape_[i]);
            }
        }
        if (out_shape.empty()) out_shape.push_back(1);

        i64 out_n = tensor_detail::numel_from_shape(out_shape);
        Tensor result(out_shape);
        // Track whether each output position has been initialized
        std::vector<bool> initialized(static_cast<size_t>(out_n), false);

        std::vector<i64> idx(shape_.size(), 0);
        i64 n = numel();
        for (i64 i = 0; i < n; ++i) {
            i64 src_off = 0;
            for (size_t d = 0; d < strides_.size(); ++d)
                src_off += idx[d] * strides_[d];
            T val = data_[static_cast<size_t>(offset_ + src_off)];

            std::vector<i64> out_idx;
            for (size_t d = 0; d < shape_.size(); ++d) {
                if (d == ud) {
                    if (keepdim) out_idx.push_back(0);
                } else {
                    out_idx.push_back(idx[d]);
                }
            }
            if (out_idx.empty()) out_idx.push_back(0);

            i64 dst_off = 0;
            for (size_t d = 0; d < result.strides_.size(); ++d)
                dst_off += out_idx[d] * result.strides_[d];

            auto dst_idx = static_cast<size_t>(dst_off);
            if (!initialized[dst_idx]) {
                result.data_[dst_idx] = val;
                initialized[dst_idx] = true;
            } else {
                result.data_[dst_idx] = fn(result.data_[dst_idx], val);
            }

            tensor_detail::increment_index(idx, shape_);
        }
        return result;
    }
};

// ---- Free function: scalar * tensor ----
template <typename T>
Tensor<T> operator*(T scalar, const Tensor<T>& t) {
    return t * scalar;
}

template <typename T>
Tensor<T> operator+(T scalar, const Tensor<T>& t) {
    return t + scalar;
}

// ---- Common type aliases ----
using TensorF32 = Tensor<f32>;
using TensorF64 = Tensor<f64>;

} // namespace hola::algo
