#pragma once

#include "hola/core/status.h"
#include "hola/core/types.h"

#include <cstring>
#include <span>
#include <vector>

namespace hola::ml {

enum class TensorDType : u8 {
    Float32,
    Float16,
    Int32,
    Int8,
    UInt8,
    Bool,
};

i32 tensor_dtype_size(TensorDType dt);
const char* tensor_dtype_name(TensorDType dt);

struct TensorShape {
    std::vector<i32> dims;

    i32 rank() const { return static_cast<i32>(dims.size()); }

    i64 numel() const {
        if (dims.empty()) {
            return 0;
        }
        i64 n = 1;
        for (i32 dim : dims) {
            n *= dim;
        }
        return n;
    }

    bool operator==(const TensorShape& other) const { return dims == other.dims; }
    bool operator!=(const TensorShape& other) const { return !(*this == other); }
};

class Tensor2 {
public:
    Tensor2() = default;
    Tensor2(TensorShape shape, TensorDType dtype);

    const TensorShape& shape() const { return shape_; }
    TensorDType dtype() const { return dtype_; }
    i32 rank() const { return shape_.rank(); }
    i64 numel() const { return shape_.numel(); }
    i64 size_bytes() const { return numel() * tensor_dtype_size(dtype_); }

    template <typename T>
    T* data() {
        return reinterpret_cast<T*>(data_.data());
    }

    template <typename T>
    const T* data() const {
        return reinterpret_cast<const T*>(data_.data());
    }

    void fill(f32 value);

    Tensor2 clone() const;

    Status reshape(TensorShape new_shape);

    Result<Tensor2> slice(i32 dim, i32 start, i32 end) const;

    bool is_contiguous() const;

    static Tensor2 zeros(TensorShape shape, TensorDType dtype);
    static Tensor2 ones(TensorShape shape, TensorDType dtype);

private:
    TensorShape shape_;
    TensorDType dtype_ = TensorDType::Float32;
    std::vector<u8> data_;
    std::vector<i64> strides_;
    bool contiguous_ = true;

    void compute_strides();
};

} // namespace hola::ml
