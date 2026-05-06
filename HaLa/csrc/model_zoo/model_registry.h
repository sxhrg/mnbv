#ifndef HALA_MODEL_REGISTRY_H
#define HALA_MODEL_REGISTRY_H

#include <string>
#include <memory>
#include <unordered_map>
#include <vector>
#include <functional>
#include <mutex>
#include "../core/tensor.h"

namespace hala {
namespace model_zoo {

// 模型元数据
struct ModelMetadata {
    std::string name;
    std::string version;
    std::string architecture;
    std::string task_type;  // classification, detection, segmentation, nlp, etc.
    std::string framework;  // pytorch, tensorflow, onnx
    std::vector<int> input_shape;
    std::vector<int> output_shape;
    size_t num_parameters;
    size_t model_size_bytes;
    std::string description;
    std::string author;
    std::string license;
    std::string url;
    std::unordered_map<std::string, std::string> tags;
    std::unordered_map<std::string, float> metrics;  // accuracy, f1, etc.
    std::string created_at;
    std::string updated_at;
};

// 模型接口
class Model {
public:
    virtual ~Model() = default;

    virtual void load(const std::string& path) = 0;
    virtual void save(const std::string& path) = 0;
    virtual Tensor forward(const Tensor& input) = 0;
    virtual std::vector<Tensor> forward_batch(const std::vector<Tensor>& inputs) = 0;
    virtual ModelMetadata get_metadata() const = 0;
    virtual void set_device(const std::string& device) = 0;
    virtual void eval() = 0;
    virtual void train() = 0;
};

// 模型工厂函数类型
using ModelFactory = std::function<std::unique_ptr<Model>()>;

// 模型注册表
class ModelRegistry {
public:
    static ModelRegistry& instance() {
        static ModelRegistry registry;
        return registry;
    }

    // 注册模型
    void register_model(const std::string& name,
                       const std::string& version,
                       ModelFactory factory,
                       const ModelMetadata& metadata);

    // 创建模型实例
    std::unique_ptr<Model> create_model(const std::string& name,
                                       const std::string& version = "latest");

    // 查询模型
    bool has_model(const std::string& name, const std::string& version = "latest") const;
    std::vector<std::string> list_models() const;
    std::vector<std::string> list_versions(const std::string& name) const;
    ModelMetadata get_metadata(const std::string& name,
                              const std::string& version = "latest") const;

    // 搜索模型
    std::vector<ModelMetadata> search_by_task(const std::string& task_type) const;
    std::vector<ModelMetadata> search_by_architecture(const std::string& arch) const;
    std::vector<ModelMetadata> search_by_tag(const std::string& tag) const;

    // 模型版本管理
    std::string get_latest_version(const std::string& name) const;
    bool is_compatible(const std::string& name, const std::string& version) const;

private:
    ModelRegistry() = default;
    ModelRegistry(const ModelRegistry&) = delete;
    ModelRegistry& operator=(const ModelRegistry&) = delete;

    struct ModelEntry {
        ModelFactory factory;
        ModelMetadata metadata;
    };

    mutable std::mutex mutex_;
    std::unordered_map<std::string, std::unordered_map<std::string, ModelEntry>> models_;

    std::string make_key(const std::string& name, const std::string& version) const;
};

// 模型注册宏
#define REGISTER_MODEL(name, version, class_name, metadata) \
    namespace { \
        struct ModelRegistrar_##class_name { \
            ModelRegistrar_##class_name() { \
                ModelRegistry::instance().register_model( \
                    name, version, \
                    []() -> std::unique_ptr<Model> { \
                        return std::make_unique<class_name>(); \
                    }, \
                    metadata \
                ); \
            } \
        }; \
        static ModelRegistrar_##class_name registrar_##class_name; \
    }

} // namespace model_zoo
} // namespace hala

#endif // HALA_MODEL_REGISTRY_H
