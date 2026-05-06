// hola/ml/serialize.h - Model weight serialization
#pragma once

#include "hola/ml/tensor.h"
#include "hola/core/status.h"
#include <string>
#include <unordered_map>

namespace hola::ml {

// Simple binary format for saving/loading tensor collections
// Format: magic(4) + version(4) + num_tensors(4) + [name_len(4) + name + ndim(4) + shape(ndim*4) + dtype(4) + data_size(8) + data]...

class TensorStore {
public:
    void add(std::string name, const Tensor& tensor);
    const Tensor* get(std::string_view name) const;
    bool has(std::string_view name) const;
    std::vector<std::string> names() const;
    i32 count() const;
    void clear();

    // Save to binary file
    Result<void> save(std::string_view path) const;

    // Load from binary file
    static Result<TensorStore> load(std::string_view path);

private:
    std::unordered_map<std::string, Tensor> tensors_;
};

} // namespace hola::ml
