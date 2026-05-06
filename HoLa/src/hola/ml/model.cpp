// hola/ml/model.cpp - Model loading and inference implementation
#include "hola/ml/model.h"

namespace hola::ml {

// SequentialModel

SequentialModel::SequentialModel(std::string name) {
    info_.name = std::move(name);
    info_.format = "sequential";
    info_.version = "1.0";
}

void SequentialModel::add_layer(std::string name, LayerFunc func) {
    layers_.push_back({std::move(name), std::move(func)});
}

Result<std::unordered_map<std::string, Tensor>> SequentialModel::infer(
    const std::unordered_map<std::string, Tensor>& inputs,
    CancelTokenPtr cancel)
{
    if (info_.input_names.empty())
        return Status::failed_precondition("No input name set", "ml");

    auto it = inputs.find(info_.input_names[0]);
    if (it == inputs.end())
        return Status::invalid_argument("Missing input: " + info_.input_names[0], "ml");

    Tensor current = it->second.clone();

    for (auto& layer : layers_) {
        if (cancel && cancel->is_cancelled())
            return Status::cancelled("Inference cancelled at layer: " + layer.name, "ml");

        auto r = layer.func(current);
        if (!r.ok()) return r.error();
        current = std::move(r.value());
    }

    std::unordered_map<std::string, Tensor> outputs;
    std::string out_name = info_.output_names.empty() ? "output" : info_.output_names[0];
    outputs.emplace(std::move(out_name), std::move(current));
    return outputs;
}

// ModelRegistry

ModelRegistry& ModelRegistry::instance() {
    static ModelRegistry reg;
    return reg;
}

void ModelRegistry::register_model(std::string name, ModelPtr model) {
    std::lock_guard lock(mutex_);
    models_[std::move(name)] = std::move(model);
}

ModelPtr ModelRegistry::find(std::string_view name) const {
    std::lock_guard lock(mutex_);
    auto it = models_.find(std::string(name));
    if (it == models_.end()) return nullptr;
    return it->second;
}

std::vector<std::string> ModelRegistry::model_names() const {
    std::lock_guard lock(mutex_);
    std::vector<std::string> names;
    names.reserve(models_.size());
    for (auto& [k, v] : models_) names.push_back(k);
    return names;
}

void ModelRegistry::clear() {
    std::lock_guard lock(mutex_);
    models_.clear();
}

} // namespace hola::ml
