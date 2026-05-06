// hola/ml/tensor.h - N-dimensional tensor type
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include <vector>
#include <memory>
#include <string>
#include <numeric>
#include <cassert>

namespace hola::ml {

enum class DataType : u8 { Float32, Float16, Int32, Int8, UInt8 };

i32 dtype_size(DataType dt);
const char* dtype_name(DataType dt);

class Tensor {
public:
    static Result<Tensor> create(std::vector<i32> shape, DataType dtype = DataType::Float32);
    static Tensor zeros(std::vector<i32> shape, DataType dtype = DataType::Float32);
    static Tensor ones(std::vector<i32> shape, DataType dtype = DataType::Float32);

    const std::vector<i32>& shape() const { return shape_; }
    i32 ndim() const { return static_cast<i32>(shape_.size()); }
    i32 dim(i32 i) const { return shape_[i]; }
    i64 numel() const;
    i64 byte_size() const;
    DataType dtype() const { return dtype_; }

    void* data() { return data_.data(); }
    const void* data() const { return data_.data(); }
    f32* data_f32() { return reinterpret_cast<f32*>(data_.data()); }
    const f32* data_f32() const { return reinterpret_cast<const f32*>(data_.data()); }

    f32 at(std::vector<i32> indices) const;
    void set(std::vector<i32> indices, f32 value);

    f32 flat(i64 index) const;
    void set_flat(i64 index, f32 value);

    Result<Tensor> reshape(std::vector<i32> new_shape) const;

    Tensor clone() const;

    void fill(f32 value);

    std::string describe() const;

private:
    std::vector<i32> shape_;
    std::vector<i32> strides_;
    DataType dtype_ = DataType::Float32;
    std::vector<u8> data_;

    i64 flat_index(const std::vector<i32>& indices) const;
    void compute_strides();
};

} // namespace hola::ml
