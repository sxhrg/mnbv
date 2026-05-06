#ifndef HALA_DATASET_BASE_H
#define HALA_DATASET_BASE_H

#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <unordered_map>
#include <optional>

namespace hala {
namespace datasets {

// 数据集元数据
struct DatasetMetadata {
    std::string name;
    std::string version;
    std::string description;
    std::string url;
    std::string license;
    size_t num_samples;
    size_t num_features;
    std::vector<std::string> feature_names;
    std::unordered_map<std::string, std::string> properties;
};

// 数据样本基类
template<typename T>
struct Sample {
    T data;
    std::optional<std::vector<double>> label;
    std::unordered_map<std::string, std::string> metadata;
};

// 数据集基类
template<typename T>
class Dataset {
public:
    virtual ~Dataset() = default;

    // 基本接口
    virtual size_t size() const = 0;
    virtual Sample<T> get(size_t index) const = 0;
    virtual DatasetMetadata metadata() const = 0;

    // 数据分割
    virtual std::pair<std::shared_ptr<Dataset<T>>, std::shared_ptr<Dataset<T>>>
    train_test_split(double train_ratio = 0.8, bool shuffle = true, int seed = 42);

    // 数据转换
    virtual void transform(std::function<T(const T&)> func) = 0;

    // 迭代器支持
    class Iterator {
    public:
        Iterator(Dataset<T>* dataset, size_t index)
            : dataset_(dataset), index_(index) {}

        Sample<T> operator*() const { return dataset_->get(index_); }
        Iterator& operator++() { ++index_; return *this; }
        bool operator!=(const Iterator& other) const {
            return index_ != other.index_;
        }

    private:
        Dataset<T>* dataset_;
        size_t index_;
    };

    Iterator begin() { return Iterator(this, 0); }
    Iterator end() { return Iterator(this, size()); }
};

// 数据集注册表
class DatasetRegistry {
public:
    using DatasetCreator = std::function<std::shared_ptr<Dataset<std::vector<double>>>(
        const std::string&, const std::unordered_map<std::string, std::string>&)>;

    static DatasetRegistry& instance() {
        static DatasetRegistry registry;
        return registry;
    }

    void register_dataset(const std::string& name, DatasetCreator creator) {
        creators_[name] = creator;
    }

    std::shared_ptr<Dataset<std::vector<double>>> create(
        const std::string& name,
        const std::unordered_map<std::string, std::string>& config = {}) {
        auto it = creators_.find(name);
        if (it == creators_.end()) {
            throw std::runtime_error("Dataset not found: " + name);
        }
        return it->second(name, config);
    }

    std::vector<std::string> list_datasets() const {
        std::vector<std::string> names;
        for (const auto& pair : creators_) {
            names.push_back(pair.first);
        }
        return names;
    }

private:
    DatasetRegistry() = default;
    std::unordered_map<std::string, DatasetCreator> creators_;
};

// 注册宏
#define REGISTER_DATASET(name, class_type) \
    namespace { \
        struct Register##class_type { \
            Register##class_type() { \
                DatasetRegistry::instance().register_dataset(name, \
                    [](const std::string& n, const std::unordered_map<std::string, std::string>& cfg) { \
                        return std::make_shared<class_type>(n, cfg); \
                    }); \
            } \
        }; \
        static Register##class_type register_##class_type##_instance; \
    }

} // namespace datasets
} // namespace hala

#endif // HALA_DATASET_BASE_H
