// hola/ml/onnx_loader.h - Basic ONNX model structure parsing
#pragma once

#include "hola/ml/model.h"
#include "hola/ml/tensor.h"
#include "hola/ml/serialize.h"
#include "hola/core/status.h"
#include <string>

namespace hola::ml {

// ONNX model metadata (parsed from file header)
struct OnnxModelInfo {
    std::string producer_name;
    std::string producer_version;
    std::string domain;
    i64 model_version = 0;
    std::string doc_string;
    i32 ir_version = 0;

    // Graph info
    std::string graph_name;
    std::vector<std::string> input_names;
    std::vector<std::string> output_names;
    i32 node_count = 0;
    i32 initializer_count = 0;
};

// Parse ONNX file header to get metadata (without loading weights)
Result<OnnxModelInfo> probe_onnx(std::string_view path);

// Load ONNX model weights into a TensorStore
// Note: This is a simplified loader that handles common cases
// Full ONNX support would require protobuf
Result<TensorStore> load_onnx_weights(std::string_view path);

// Validate an ONNX file (check magic number, version)
Result<void> validate_onnx(std::string_view path);

// Get supported ONNX opset versions
std::vector<i32> supported_opsets();

} // namespace hola::ml
