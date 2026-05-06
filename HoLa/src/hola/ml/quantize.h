// hola/ml/quantize.h - Tensor quantization
#pragma once

#include "hola/ml/tensor.h"
#include "hola/ml/serialize.h"
#include "hola/core/status.h"

namespace hola::ml {

struct QuantizeParams {
    DataType target_dtype = DataType::Int8;
    bool per_channel = false;   // quantize per output channel
    bool symmetric = true;      // symmetric quantization around 0
};

struct QuantizeInfo {
    f32 scale = 1.0f;
    i32 zero_point = 0;
    f32 min_val = 0;
    f32 max_val = 0;
};

// Quantize a float tensor to lower precision
Result<Tensor> quantize(const Tensor& input, const QuantizeParams& params = {});

// Dequantize back to float
Result<Tensor> dequantize(const Tensor& input, const QuantizeInfo& info);

// Compute quantization parameters from tensor statistics
QuantizeInfo compute_quantize_info(const Tensor& input, DataType target);

// Quantize model weights (all tensors in a TensorStore)
Result<TensorStore> quantize_weights(const TensorStore& weights, const QuantizeParams& params = {});

// Estimate memory savings from quantization
struct QuantizeSavings {
    i64 original_bytes = 0;
    i64 quantized_bytes = 0;
    f64 compression_ratio = 0;
};
QuantizeSavings estimate_savings(const TensorStore& weights, DataType target);

} // namespace hola::ml
