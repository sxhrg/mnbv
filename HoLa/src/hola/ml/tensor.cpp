// hola/ml/tensor.cpp - N-dimensional tensor implementation
#include "hola/ml/tensor.h"
#include "hola/algo/half_float.h"

#include <cstring>
#include <sstream>
#include <algorithm>

namespace hola::ml {

i32 dtype_size(DataType dt) {
    switch (dt) {
        case DataType::Float32: return 4;
        case DataType::Float16: return 2;
        case DataType::Int32:   return 4;
        case DataType::Int8:    return 1;
        case DataType::UInt8:   return 1;
    }
    return 0;
}

const char* dtype_name(DataType dt) {
    switch (dt) {
        case DataType::Float32: return "Float32";
        case DataType::Float16: return "Float16";
        case DataType::Int32:   return "Int32";
        case DataType::Int8:    return "Int8";
        case DataType::UInt8:   return "UInt8";
    }
    return "Unknown";
}

Result<Tensor> Tensor::create(std::vector<i32> shape, DataType dtype) {
    if (shape.empty()) {
        return Status::invalid_argument("Tensor shape cannot be empty", "ml");
    }
    for (auto d : shape) {
        if (d <= 0) {
            return Status::invalid_argument("Tensor dimensions must be positive", "ml");
        }
    }

    Tensor t;
    t.shape_ = std::move(shape);
    t.dtype_ = dtype;
    t.compute_strides();
    t.data_.resize(static_cast<size_t>(t.numel()) * dtype_size(dtype), 0);
    return t;
}

Tensor Tensor::zeros(std::vector<i32> shape, DataType dtype) {
    auto r = create(std::move(shape), dtype);
    assert(r.ok());
    return std::move(r.value());
}

Tensor Tensor::ones(std::vector<i32> shape, DataType dtype) {
    auto r = create(shape, dtype);
    assert(r.ok());
    auto& t = r.value();
    t.fill(1.0f);
    return std::move(t);
}

i64 Tensor::numel() const {
    if (shape_.empty()) return 0;
    i64 n = 1;
    for (auto d : shape_) n *= d;
    return n;
}

i64 Tensor::byte_size() const {
    return numel() * dtype_size(dtype_);
}

f32 Tensor::at(std::vector<i32> indices) const {
    return flat(flat_index(indices));
}

void Tensor::set(std::vector<i32> indices, f32 value) {
    set_flat(flat_index(indices), value);
}

f32 Tensor::flat(i64 index) const {
    assert(index >= 0 && index < numel());
    switch (dtype_) {
        case DataType::Float32:
            return data_f32()[index];
        case DataType::Float16:
            return algo::HalfFloat::half_to_float(reinterpret_cast<const u16*>(data_.data())[index]);
        case DataType::Int32:
            return static_cast<f32>(reinterpret_cast<const i32*>(data_.data())[index]);
        case DataType::Int8:
            return static_cast<f32>(reinterpret_cast<const i8*>(data_.data())[index]);
        case DataType::UInt8:
            return static_cast<f32>(reinterpret_cast<const u8*>(data_.data())[index]);
    }
    return 0.0f;
}

void Tensor::set_flat(i64 index, f32 value) {
    assert(index >= 0 && index < numel());
    switch (dtype_) {
        case DataType::Float32:
            data_f32()[index] = value;
            return;
        case DataType::Float16:
            reinterpret_cast<u16*>(data_.data())[index] = algo::HalfFloat::float_to_half(value);
            return;
        case DataType::Int32:
            reinterpret_cast<i32*>(data_.data())[index] = static_cast<i32>(value);
            return;
        case DataType::Int8:
            reinterpret_cast<i8*>(data_.data())[index] = static_cast<i8>(value);
            return;
        case DataType::UInt8:
            reinterpret_cast<u8*>(data_.data())[index] = static_cast<u8>(value);
            return;
    }
}

Result<Tensor> Tensor::reshape(std::vector<i32> new_shape) const {
    i64 new_numel = 1;
    for (auto d : new_shape) new_numel *= d;
    if (new_numel != numel()) {
        return Status::invalid_argument("Reshape: element count mismatch", "ml");
    }
    Tensor t;
    t.shape_ = std::move(new_shape);
    t.dtype_ = dtype_;
    t.data_ = data_;
    t.compute_strides();
    return t;
}

Tensor Tensor::clone() const {
    Tensor t;
    t.shape_ = shape_;
    t.strides_ = strides_;
    t.dtype_ = dtype_;
    t.data_ = data_;
    return t;
}

void Tensor::fill(f32 value) {
    switch (dtype_) {
        case DataType::Float32: {
            auto* p = data_f32();
            for (i64 i = 0; i < numel(); ++i) p[i] = value;
            return;
        }
        case DataType::Float16: {
            auto* p = reinterpret_cast<u16*>(data_.data());
            const u16 packed = algo::HalfFloat::float_to_half(value);
            for (i64 i = 0; i < numel(); ++i) p[i] = packed;
            return;
        }
        case DataType::Int32: {
            auto* p = reinterpret_cast<i32*>(data_.data());
            const i32 cast_value = static_cast<i32>(value);
            for (i64 i = 0; i < numel(); ++i) p[i] = cast_value;
            return;
        }
        case DataType::Int8: {
            auto* p = reinterpret_cast<i8*>(data_.data());
            const i8 cast_value = static_cast<i8>(value);
            for (i64 i = 0; i < numel(); ++i) p[i] = cast_value;
            return;
        }
        case DataType::UInt8: {
            auto* p = reinterpret_cast<u8*>(data_.data());
            const u8 cast_value = static_cast<u8>(value);
            for (i64 i = 0; i < numel(); ++i) p[i] = cast_value;
            return;
        }
    }
}

std::string Tensor::describe() const {
    std::ostringstream ss;
    ss << "Tensor(shape=[";
    for (i32 i = 0; i < ndim(); ++i) {
        if (i > 0) ss << ",";
        ss << shape_[i];
    }
    ss << "], dtype=" << dtype_name(dtype_)
       << ", numel=" << numel()
       << ", bytes=" << byte_size() << ")";
    return ss.str();
}

i64 Tensor::flat_index(const std::vector<i32>& indices) const {
    assert(static_cast<i32>(indices.size()) == ndim());
    i64 idx = 0;
    for (i32 i = 0; i < ndim(); ++i) {
        assert(indices[i] >= 0 && indices[i] < shape_[i]);
        idx += static_cast<i64>(indices[i]) * strides_[i];
    }
    return idx;
}

void Tensor::compute_strides() {
    strides_.resize(shape_.size());
    if (shape_.empty()) return;
    strides_.back() = 1;
    for (i32 i = ndim() - 2; i >= 0; --i) {
        strides_[i] = strides_[i + 1] * shape_[i + 1];
    }
}

} // namespace hola::ml
