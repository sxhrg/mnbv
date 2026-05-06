// hola/ml/model.h - Model loading and inference abstraction
#pragma once

#include "hola/ml/tensor.h"
#include "hola/core/status.h"
#include "hola/core/cancel_token.h"
#include <string>
#include <vector>
#include <memory>
#include <unordered_map>
#include <functional>
#include <mutex>

namespace hola::ml {

struct ModelInfo {
    std::string name;
    std::string version;
    std::string format;
    std::vector<std::string> input_names;
    std::vector<std::string> output_names;
    std::unordered_map<std::string, std::vector<i32>> input_shapes;
    std::unordered_map<std::string, std::vector<i32>> output_shapes;
    i64 parameter_count = 0;
    i64 model_size_bytes = 0;
};

class Model {
public:
    virtual ~Model() = default;

    virtual const ModelInfo& info() const = 0;

    virtual Result<std::unordered_map<std::string, Tensor>> infer(
        const std::unordered_map<std::string, Tensor>& inputs,
        CancelTokenPtr cancel = nullptr) = 0;

    virtual Result<void> warmup() { return {}; }
};

using ModelPtr = std::shared_ptr<Model>;

class SequentialModel : public Model {
public:
    using LayerFunc = std::function<Result<Tensor>(const Tensor&)>;

    explicit SequentialModel(std::string name);

    void add_layer(std::string name, LayerFunc func);

    void set_input_name(std::string name) { info_.input_names = {std::move(name)}; }
    void set_output_name(std::string name) { info_.output_names = {std::move(name)}; }

    const ModelInfo& info() const override { return info_; }

    Result<std::unordered_map<std::string, Tensor>> infer(
        const std::unordered_map<std::string, Tensor>& inputs,
        CancelTokenPtr cancel = nullptr) override;

private:
    ModelInfo info_;
    struct Layer { std::string name; LayerFunc func; };
    std::vector<Layer> layers_;
};

class ModelRegistry {
public:
    static ModelRegistry& instance();

    void register_model(std::string name, ModelPtr model);
    ModelPtr find(std::string_view name) const;
    std::vector<std::string> model_names() const;
    void clear();

private:
    ModelRegistry() = default;
    std::unordered_map<std::string, ModelPtr> models_;
    mutable std::mutex mutex_;
};

} // namespace hola::ml
