// hola/ml/ops.h - Basic tensor operations
#pragma once

#include "hola/ml/tensor.h"

namespace hola::ml {

// Element-wise operations (return new tensor)
Result<Tensor> add(const Tensor& a, const Tensor& b);
Result<Tensor> subtract(const Tensor& a, const Tensor& b);
Result<Tensor> multiply(const Tensor& a, const Tensor& b);
Result<Tensor> divide(const Tensor& a, const Tensor& b);

// Scalar operations
Tensor add_scalar(const Tensor& a, f32 scalar);
Tensor multiply_scalar(const Tensor& a, f32 scalar);

// Reduction operations
f32 sum(const Tensor& t);
f32 mean(const Tensor& t);
f32 max_val(const Tensor& t);
f32 min_val(const Tensor& t);
i64 argmax(const Tensor& t);
i64 argmin(const Tensor& t);

// Matrix multiply (2D tensors only)
Result<Tensor> matmul(const Tensor& a, const Tensor& b);

// Transpose (2D)
Result<Tensor> transpose(const Tensor& t);

// Activation functions (element-wise, in-place)
void relu(Tensor& t);
void sigmoid(Tensor& t);
void tanh_activation(Tensor& t);
void softmax(Tensor& t);

// Clamp values
void clamp(Tensor& t, f32 min_val, f32 max_val);

} // namespace hola::ml
