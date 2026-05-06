#include "model_registry.h"
#include <algorithm>
#include <stdexcept>
#include <sstream>

namespace hala {
namespace model_zoo {

void ModelRegistry::register_model(const std::string& name,
                                  const std::string& version,
                                  ModelFactory factory,
                                  const ModelMetadata& metadata) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (!factory) {
        throw std::invalid_argument("Model factory cannot be null");
    }

    models_[name][version] = {factory, metadata};
}

std::unique_ptr<Model> ModelRegistry::create_model(const std::string& name,
                                                   const std::string& version) {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = models_.find(name);
    if (it == models_.end()) {
        throw std::runtime_error("Model not found: " + name);
    }

    std::string actual_version = version;
    if (version == "latest") {
        actual_version = get_latest_version(name);
    }

    auto ver_it = it->second.find(actual_version);
    if (ver_it == it->second.end()) {
        throw std::runtime_error("Model version not found: " + name + ":" + actual_version);
    }

    return ver_it->second.factory();
}

bool ModelRegistry::has_model(const std::string& name, const std::string& version) const {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = models_.find(name);
    if (it == models_.end()) {
        return false;
    }

    if (version == "latest") {
        return !it->second.empty();
    }

    return it->second.find(version) != it->second.end();
}

std::vector<std::string> ModelRegistry::list_models() const {
    std::lock_guard<std::mutex> lock(mutex_);

    std::vector<std::string> names;
    names.reserve(models_.size());

    for (const auto& pair : models_) {
        names.push_back(pair.first);
    }

    std::sort(names.begin(), names.end());
    return names;
}

std::vector<std::string> ModelRegistry::list_versions(const std::string& name) const {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = models_.find(name);
    if (it == models_.end()) {
        return {};
    }

    std::vector<std::string> versions;
    versions.reserve(it->second.size());

    for (const auto& pair : it->second) {
        versions.push_back(pair.first);
    }

    std::sort(versions.begin(), versions.end());
    return versions;
}

ModelMetadata ModelRegistry::get_metadata(const std::string& name,
                                         const std::string& version) const {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = models_.find(name);
    if (it == models_.end()) {
        throw std::runtime_error("Model not found: " + name);
    }

    std::string actual_version = version;
    if (version == "latest") {
        actual_version = get_latest_version(name);
    }

    auto ver_it = it->second.find(actual_version);
    if (ver_it == it->second.end()) {
        throw std::runtime_error("Model version not found: " + name + ":" + actual_version);
    }

    return ver_it->second.metadata;
}

std::vector<ModelMetadata> ModelRegistry::search_by_task(const std::string& task_type) const {
    std::lock_guard<std::mutex> lock(mutex_);

    std::vector<ModelMetadata> results;

    for (const auto& model_pair : models_) {
        for (const auto& version_pair : model_pair.second) {
            if (version_pair.second.metadata.task_type == task_type) {
                results.push_back(version_pair.second.metadata);
            }
        }
    }

    return results;
}

std::vector<ModelMetadata> ModelRegistry::search_by_architecture(const std::string& arch) const {
    std::lock_guard<std::mutex> lock(mutex_);

    std::vector<ModelMetadata> results;

    for (const auto& model_pair : models_) {
        for (const auto& version_pair : model_pair.second) {
            if (version_pair.second.metadata.architecture == arch) {
                results.push_back(version_pair.second.metadata);
            }
        }
    }

    return results;
}

std::vector<ModelMetadata> ModelRegistry::search_by_tag(const std::string& tag) const {
    std::lock_guard<std::mutex> lock(mutex_);

    std::vector<ModelMetadata> results;

    for (const auto& model_pair : models_) {
        for (const auto& version_pair : model_pair.second) {
            const auto& tags = version_pair.second.metadata.tags;
            if (tags.find(tag) != tags.end()) {
                results.push_back(version_pair.second.metadata);
            }
        }
    }

    return results;
}

std::string ModelRegistry::get_latest_version(const std::string& name) const {
    auto it = models_.find(name);
    if (it == models_.end() || it->second.empty()) {
        throw std::runtime_error("No versions found for model: " + name);
    }

    std::vector<std::string> versions;
    for (const auto& pair : it->second) {
        versions.push_back(pair.first);
    }

    std::sort(versions.begin(), versions.end(), std::greater<std::string>());
    return versions[0];
}

bool ModelRegistry::is_compatible(const std::string& name, const std::string& version) const {
    return has_model(name, version);
}

std::string ModelRegistry::make_key(const std::string& name, const std::string& version) const {
    return name + ":" + version;
}

} // namespace model_zoo
} // namespace hala
