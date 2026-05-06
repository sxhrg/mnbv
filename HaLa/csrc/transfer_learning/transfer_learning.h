#ifndef HALA_TRANSFER_LEARNING_H
#define HALA_TRANSFER_LEARNING_H

#include <vector>
#include <memory>
#include <string>
#include <functional>
#include <unordered_map>

namespace hala {
namespace transfer_learning {

// 前向声明
class Tensor;
class Module;

// 迁移学习基类
class TransferLearner {
public:
    virtual ~TransferLearner() = default;

    virtual void adapt(const std::vector<Tensor>& source_data,
                      const std::vector<Tensor>& target_data) = 0;

    virtual Tensor predict(const Tensor& input) = 0;

    virtual void save(const std::string& path) = 0;
    virtual void load(const std::string& path) = 0;
};

// Fine-tuning实现
class FineTuner : public TransferLearner {
public:
    struct Config {
        double learning_rate = 0.001;
        int num_epochs = 10;
        int batch_size = 32;
        bool freeze_early_layers = true;
        int num_frozen_layers = 5;
        double weight_decay = 0.0001;
    };

    FineTuner(std::shared_ptr<Module> pretrained_model, const Config& config);

    void adapt(const std::vector<Tensor>& source_data,
              const std::vector<Tensor>& target_data) override;

    Tensor predict(const Tensor& input) override;

    void freeze_layers(int num_layers);
    void unfreeze_all();

    void save(const std::string& path) override;
    void load(const std::string& path) override;

private:
    std::shared_ptr<Module> model_;
    Config config_;
    std::vector<bool> frozen_layers_;
};

// 特征提取
class FeatureExtractor : public TransferLearner {
public:
    FeatureExtractor(std::shared_ptr<Module> pretrained_model,
                    int feature_layer_idx);

    void adapt(const std::vector<Tensor>& source_data,
              const std::vector<Tensor>& target_data) override;

    Tensor predict(const Tensor& input) override;
    Tensor extract_features(const Tensor& input);

    void save(const std::string& path) override;
    void load(const std::string& path) override;

private:
    std::shared_ptr<Module> feature_model_;
    std::shared_ptr<Module> classifier_;
    int feature_layer_idx_;
};

// 多任务学习
class MultiTaskLearner : public TransferLearner {
public:
    struct TaskConfig {
        std::string name;
        int num_classes;
        double weight;
    };

    MultiTaskLearner(std::shared_ptr<Module> shared_backbone,
                    const std::vector<TaskConfig>& tasks);

    void adapt(const std::vector<Tensor>& source_data,
              const std::vector<Tensor>& target_data) override;

    Tensor predict(const Tensor& input) override;
    std::unordered_map<std::string, Tensor> predict_all_tasks(const Tensor& input);

    void save(const std::string& path) override;
    void load(const std::string& path) override;

private:
    std::shared_ptr<Module> shared_backbone_;
    std::unordered_map<std::string, std::shared_ptr<Module>> task_heads_;
    std::vector<TaskConfig> tasks_;
};

// Progressive Neural Networks
class ProgressiveNN : public TransferLearner {
public:
    ProgressiveNN(int input_dim, int hidden_dim, int output_dim);

    void add_column(int task_id);

    void adapt(const std::vector<Tensor>& source_data,
              const std::vector<Tensor>& target_data) override;

    Tensor predict(const Tensor& input) override;
    Tensor predict_task(const Tensor& input, int task_id);

    void save(const std::string& path) override;
    void load(const std::string& path) override;

private:
    struct Column {
        std::vector<std::shared_ptr<Module>> layers;
        std::vector<std::vector<std::shared_ptr<Module>>> lateral_connections;
    };

    std::vector<Column> columns_;
    int input_dim_;
    int hidden_dim_;
    int output_dim_;
    int current_task_;
};

// Learning Without Forgetting (LwF)
class LwFLearner : public TransferLearner {
public:
    struct Config {
        double learning_rate = 0.001;
        double distillation_weight = 1.0;
        double temperature = 2.0;
        int num_epochs = 10;
    };

    LwFLearner(std::shared_ptr<Module> model, const Config& config);

    void adapt(const std::vector<Tensor>& source_data,
              const std::vector<Tensor>& target_data) override;

    Tensor predict(const Tensor& input) override;

    void save(const std::string& path) override;
    void load(const std::string& path) override;

private:
    Tensor compute_distillation_loss(const Tensor& old_logits,
                                     const Tensor& new_logits);

    std::shared_ptr<Module> model_;
    std::shared_ptr<Module> old_model_;
    Config config_;
};

} // namespace transfer_learning
} // namespace hala

#endif // HALA_TRANSFER_LEARNING_H
