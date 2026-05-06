#include "hola/ml/tensor2.h"
#include "hola/algo/half_float.h"

#include <algorithm>
#include <cstring>

namespace hola::ml {

i32 tensor_dtype_size(TensorDType dt) {
    switch (dt) {
    case TensorDType::Float32: return 4;
    case TensorDType::Float16: return 2;
    case TensorDType::Int32: return 4;
    case TensorDType::Int8: return 1;
    case TensorDType::UInt8: return 1;
    case TensorDType::Bool: return 1;
    }
    return 0;
}

const char* tensor_dtype_name(TensorDType dt) {
    switch (dt) {
    case TensorDType::Float32: return "Float32";
    case TensorDType::Float16: return "Float16";
    case TensorDType::Int32: return "Int32";
    case TensorDType::Int8: return "Int8";
    case TensorDType::UInt8: return "UInt8";
    case TensorDType::Bool: return "Bool";
    }
    return "Unknown";
}

Tensor2::Tensor2(TensorShape shape, TensorDType dtype)
    : shape_(std::move(shape))
    , dtype_(dtype)
    , contiguous_(true) {
    compute_strides();
    data_.resize(static_cast<size_t>(size_bytes()), 0);
}

void Tensor2::compute_strides() {
    const i32 rank_value = shape_.rank();
    strides_.resize(rank_value);
    if (rank_value == 0) {
        return;
    }
    strides_[rank_value - 1] = 1;
    for (i32 i = rank_value - 2; i >= 0; --i) {
        strides_[i] = strides_[i + 1] * shape_.dims[i + 1];
    }
}

void Tensor2::fill(f32 value) {
    if (dtype_ == TensorDType::Float32) {
        auto* ptr = data<f32>();
        for (i64 i = 0; i < numel(); ++i) {
            ptr[i] = value;
        }
        return;
    }
    if (dtype_ == TensorDType::Float16) {
        auto* ptr = data<u16>();
        const u16 cast_value = algo::HalfFloat::float_to_half(value);
        for (i64 i = 0; i < numel(); ++i) {
            ptr[i] = cast_value;
        }
        return;
    }
    if (dtype_ == TensorDType::Int32) {
        auto* ptr = data<i32>();
        const auto cast_value = static_cast<i32>(value);
        for (i64 i = 0; i < numel(); ++i) {
            ptr[i] = cast_value;
        }
        return;
    }
    if (dtype_ == TensorDType::Int8) {
        auto* ptr = data<i8>();
        const auto cast_value = static_cast<i8>(value);
        for (i64 i = 0; i < numel(); ++i) {
            ptr[i] = cast_value;
        }
        return;
    }
    if (dtype_ == TensorDType::UInt8) {
        auto* ptr = data<u8>();
        const auto cast_value = static_cast<u8>(value);
        for (i64 i = 0; i < numel(); ++i) {
            ptr[i] = cast_value;
        }
        return;
    }
    if (dtype_ == TensorDType::Bool) {
        auto* ptr = data<u8>();
        const u8 cast_value = value != 0.0f ? 1 : 0;
        for (i64 i = 0; i < numel(); ++i) {
            ptr[i] = cast_value;
        }
        return;
    }
}

Tensor2 Tensor2::clone() const {
    Tensor2 copy;
    copy.shape_ = shape_;
    copy.dtype_ = dtype_;
    copy.data_ = data_;
    copy.strides_ = strides_;
    copy.contiguous_ = contiguous_;
    return copy;
}

Status Tensor2::reshape(TensorShape new_shape) {
    if (new_shape.numel() != numel()) {
        return Status::invalid_argument("reshape: element count mismatch", "ml");
    }
    shape_ = std::move(new_shape);
    compute_strides();
    contiguous_ = true;
    return {};
}

Result<Tensor2> Tensor2::slice(i32 dim, i32 start, i32 end) const {
    if (dim < 0 || dim >= rank()) {
        return Status::invalid_argument("slice: dim out of range", "ml");
    }
    if (start < 0 || end > shape_.dims[dim] || start >= end) {
        return Status::invalid_argument("slice: invalid range", "ml");
    }

    TensorShape new_shape = shape_;
    new_shape.dims[dim] = end - start;

    Tensor2 result(new_shape, dtype_);
    if (new_shape.numel() == 0) {
        return result;
    }

    const i64 inner = strides_[dim];
    i64 outer = 1;
    for (i32 i = 0; i < dim; ++i) {
        outer *= shape_.dims[i];
    }

    const i64 src_dim_total = static_cast<i64>(shape_.dims[dim]) * inner;
    const i64 dst_dim_total = static_cast<i64>(end - start) * inner;
    const auto elem_size = static_cast<size_t>(tensor_dtype_size(dtype_));

    const u8* src = data_.data();
    u8* dst = result.data_.data();
    for (i64 outer_index = 0; outer_index < outer; ++outer_index) {
        const u8* src_row =
            src + (outer_index * src_dim_total + static_cast<i64>(start) * inner) * elem_size;
        u8* dst_row = dst + outer_index * dst_dim_total * static_cast<i64>(elem_size);
        std::memcpy(dst_row, src_row, static_cast<size_t>(dst_dim_total) * elem_size);
    }

    return result;
}

bool Tensor2::is_contiguous() const {
    return contiguous_;
}

Tensor2 Tensor2::zeros(TensorShape shape, TensorDType dtype) {
    return Tensor2(std::move(shape), dtype);
}

Tensor2 Tensor2::ones(TensorShape shape, TensorDType dtype) {
    Tensor2 tensor(std::move(shape), dtype);
    tensor.fill(1.0f);
    return tensor;
}

} // namespace hola::ml
