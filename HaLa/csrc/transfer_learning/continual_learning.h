#ifndef HALA_CONTINUAL_LEARNING_H
#define HALA_CONTINUAL_LEARNING_H

#include <vector>
#include <memory>
#include <string>
#include <unordered_map>

namespace hala {
namespace transfer_learning {

class Tensor;
class Module;

// 持续学习基类
class ContinualLearner {
public:
    virtual ~ContinualLearner() = default;

    virtual void learn_task(int task_id,
                           const std::vector<Tensor>& data,
                           const std::vector<Tensor>& labels) = 0;

    virtual Tensor predict(const Tensor& input, int task_id = -1) = 0;

    virtual double evaluate(const std::vector<Tensor>& data,
                           const std::vector<Tensor>& labels,
                           int task_id) = 0;

    virtual void save(const std::string& path) = 0;
    virtual void load(const std::string& path) = 0;
};

// EWC (Elastic Weight Consolidation)
class EWC : public ContinualLearner {
public:
    struct Config {
        double learning_rate = 0.001;
        double lambda = 1000.0;  // EWC正则化强度
        int num_epochs = 10;
        int batch_size = 32;
        int fisher_samples = 200;  // 计算Fisher信息矩阵的样本数
    };

    EWC(std::shared_ptr<Module> model, const Config& config);

    void learn_task(int task_id,
                   const std::vector<Tensor>& data,
                   const std::vector<Tensor>& labels) override;

    Tensor predict(const Tensor& input, int task_id = -1) override;

    double evaluate(const std::vector<Tensor>& data,
                   const std::vector<Tensor>& labels,
                   int task_id) override;

    void save(const std::string& path) override;
    void load(const std::string& path) override;

private:
    void compute_fisher_information(const std::vector<Tensor>& data,
                                   const std::vector<Tensor>& labels);

    Tensor ewc_loss(const std::vector<Tensor>& current_params);

    std::shared_ptr<Module> model_;
    Config config_;

    // 存储每个任务的重要参数
    std::unordered_map<int, std::vector<Tensor>> task_params_;
    std::unordered_map<int, std::vector<Tensor>> fisher_information_;
    int current_task_;
};

// Online EWC
class OnlineEWC : public ContinualLearner {
public:
    struct Config {
        double learning_rate = 0.001;
        double lambda = 1000.0;
        double gamma = 1.0;  // Fisher信息衰减因子
        int num_epochs = 10;
        int batch_size = 32;
    };

    OnlineEWC(std::shared_ptr<Module> model, const Config& config);

    void learn_task(int task_id,
                   const std::vector<Tensor>& data,
                   const std::vector<Tensor>& labels) override;

    Tensor predict(const Tensor& input, int task_id = -1) override;

    double evaluate(const std::vector<Tensor>& data,
                   const std::vector<Tensor>& labels,
                   int task_id) override;

    void save(const std::string& path) override;
    void load(const std::string& path) override;

private:
    void update_fisher_online(const Tensor& loss);

    std::shared_ptr<Module> model_;
    Config config_;
    std::vector<Tensor> fisher_information_;
    std::vector<Tensor> optimal_params_;
};

// Progressive Neural Networks (持续学习版本)
class ProgressiveNeuralNetworks : public ContinualLearner {
public:
    struct Config {
        int input_dim = 784;
        std::vector<int> hidden_dims = {256, 256};
        int output_dim = 10;
        double learning_rate = 0.001;
        int num_epochs = 10;
    };

    ProgressiveNeuralNetworks(const Config& config);

    void learn_task(int task_id,
                   const std::vector<Tensor>& data,
                   const std::vector<Tensor>& labels) override;

    Tensor predict(const Tensor& input, int task_id = -1) override;

    double evaluate(const std::vector<Tensor>& data,
                   const std::vector<Tensor>& labels,
                   int task_id) override;

    void save(const std::string& path) override;
    void load(const std::string& path) override;

private:
    struct Column {
        std::vector<std::shared_ptr<Module>> layers;
        std::vector<std::vector<std::shared_ptr<Module>>> lateral_connections;
        int task_id;
    };

    void add_column(int task_id);
    Tensor forward_column(const Tensor& input, int column_idx);

    std::vector<Column> columns_;
    Config config_;
};

// PackNet
class PackNet : public ContinualLearner {
public:
    struct Config {
        double learning_rate = 0.001;
        int num_epochs = 10;
        int batch_size = 32;
        double prune_percentage = 0.5;  // 每个任务后修剪的权重百分比
        int retrain_epochs = 5;
    };

    PackNet(std::shared_ptr<Module> model, const Config& config);

    void learn_task(int task_id,
                   const std::vector<Tensor>& data,
                   const std::vector<Tensor>& labels) override;

    Tensor predict(const Tensor& input, int task_id = -1) override;

    double evaluate(const std::vector<Tensor>& data,
                   const std::vector<Tensor>& labels,
                   int task_id) override;

    void save(const std::string& path) override;
    void load(const std::string& path) override;

private:
    void prune_and_pack(int task_id);
    void compute_weight_importance(const std::vector<Tensor>& data,
                                  const std::vector<Tensor>& labels);

    std::shared_ptr<Module> model_;
    Config config_;

    // 每个任务的权重掩码
    std::unordered_map<int, std::vector<Tensor>> task_masks_;
    std::vector<Tensor> free_capacity_;  // 可用的网络容量
};

// 记忆回放 (Experience Replay)
class ExperienceReplay : public ContinualLearner {
public:
    struct Config {
        double learning_rate = 0.001;
        int num_epochs = 10;
        int batch_size = 32;
        int memory_size = 1000;  // 记忆缓冲区大小
        double replay_ratio = 0.5;  // 回放样本占batch的比例
    };

    ExperienceReplay(std::shared_ptr<Module> model, const Config& config);

    void learn_task(int task_id,
                   const std::vector<Tensor>& data,
                   const std::vector<Tensor>& labels) override;

    Tensor predict(const Tensor& input, int task_id = -1) override;

    double evaluate(const std::vector<Tensor>& data,
                   const std::vector<Tensor>& labels,
                   int task_id) override;

    void save(const std::string& path) override;
    void load(const std::string& path) override;

private:
    struct MemoryItem {
        Tensor data;
        Tensor label;
        int task_id;
    };

    void update_memory(const std::vector<Tensor>& data,
                      const std::vector<Tensor>& labels,
                      int task_id);

    std::vector<MemoryItem> sample_from_memory(int num_samples);

    std::shared_ptr<Module> model_;
    Config config_;
    std::vector<MemoryItem> memory_buffer_;
};

// GEM (Gradient Episodic Memory)
class GEM : public ContinualLearner {
public:
    struct Config {
        double learning_rate = 0.001;
        int num_epochs = 10;
        int batch_size = 32;
        int memory_size_per_task = 100;
        double margin = 0.5;
    };

    GEM(std::shared_ptr<Module> model, const Config& config);

    void learn_task(int task_id,
                   const std::vector<Tensor>& data,
                   const std::vector<Tensor>& labels) override;

    Tensor predict(const Tensor& input, int task_id = -1) override;

    double evaluate(const std::vector<Tensor>& data,
                   const std::vector<Tensor>& labels,
                   int task_id) override;

    void save(const std::string& path) override;
    void load(const std::string& path) override;

private:
    struct TaskMemory {
        std::vector<Tensor> data;
        std::vector<Tensor> labels;
    };

    Tensor project_gradient(const Tensor& gradient,
                           const std::vector<Tensor>& reference_gradients);

    bool violates_constraints(const Tensor& gradient,
                             const std::vector<Tensor>& reference_gradients);

    std::shared_ptr<Module> model_;
    Config config_;
    std::unordered_map<int, TaskMemory> task_memories_;
};

// A-GEM (Averaged GEM)
class AGEM : public ContinualLearner {
public:
    struct Config {
        double learning_rate = 0.001;
        int num_epochs = 10;
        int batch_size = 32;
        int memory_size = 1000;
        int reference_batch_size = 64;
    };

    AGEM(std::shared_ptr<Module> model, const Config& config);

    void learn_task(int task_id,
                   const std::vector<Tensor>& data,
                   const std::vector<Tensor>& labels) override;

    Tensor predict(const Tensor& input, int task_id = -1) override;

    double evaluate(const std::vector<Tensor>& data,
                   const std::vector<Tensor>& labels,
                   int task_id) override;

    void save(const std::string& path) override;
    void load(const std::string& path) override;

private:
    Tensor project_gradient(const Tensor& gradient, const Tensor& reference_gradient);

    std::shared_ptr<Module> model_;
    Config config_;
    std::vector<Tensor> memory_data_;
    std::vector<Tensor> memory_labels_;
};

} // namespace transfer_learning
} // namespace hala

#endif // HALA_CONTINUAL_LEARNING_H
