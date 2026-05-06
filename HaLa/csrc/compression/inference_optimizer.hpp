#ifndef HALA_COMPRESSION_INFERENCE_OPTIMIZER_HPP
#define HALA_COMPRESSION_INFERENCE_OPTIMIZER_HPP

#include <vector>
#include <memory>
#include <string>
#include <unordered_map>
#include <queue>
#include <mutex>
#include <thread>
#include <functional>
#include <cmath>

namespace hala {
namespace compression {

// 算子融合
class OperatorFusion {
public:
    enum class FusionPattern {
        CONV_BN,           // Conv + BatchNorm
        CONV_RELU,         // Conv + ReLU
        CONV_BN_RELU,      // Conv + BatchNorm + ReLU
        LINEAR_RELU,       // Linear + ReLU
        MATMUL_ADD,        // MatMul + Add
        ATTENTION_BLOCK    // Multi-head Attention
    };

    struct FusedOp {
        std::string name;
        FusionPattern pattern;
        std::vector<std::string> original_ops;
        std::vector<float> fused_weights;
        float speedup_ratio;
    };

private:
    std::vector<FusedOp> fused_ops_;

public:
    // 融合Conv + BatchNorm
    FusedOp fuse_conv_bn(
        const std::vector<float>& conv_weight,
        const std::vector<float>& conv_bias,
        const std::vector<float>& bn_weight,
        const std::vector<float>& bn_bias,
        const std::vector<float>& bn_mean,
        const std::vector<float>& bn_var,
        float eps = 1e-5f) {

        FusedOp fused;
        fused.pattern = FusionPattern::CONV_BN;
        fused.original_ops = {"Conv", "BatchNorm"};

        size_t num_channels = bn_weight.size();
        size_t weight_per_channel = conv_weight.size() / num_channels;

        fused.fused_weights.resize(conv_weight.size() + num_channels);

        // 融合权重: w_fused = w_conv * (gamma / sqrt(var + eps))
        for (size_t c = 0; c < num_channels; ++c) {
            float scale = bn_weight[c] / std::sqrt(bn_var[c] + eps);

            for (size_t i = 0; i < weight_per_channel; ++i) {
                size_t idx = c * weight_per_channel + i;
                fused.fused_weights[idx] = conv_weight[idx] * scale;
            }

            // 融合偏置: b_fused = gamma * (b_conv - mean) / sqrt(var + eps) + beta
            float fused_bias = bn_weight[c] * (conv_bias[c] - bn_mean[c]) /
                              std::sqrt(bn_var[c] + eps) + bn_bias[c];
            fused.fused_weights[conv_weight.size() + c] = fused_bias;
        }

        fused.speedup_ratio = 1.2f;  // 估计加速比
        return fused;
    }

    // 融合Conv + ReLU
    FusedOp fuse_conv_relu(
        const std::vector<float>& conv_weight,
        const std::vector<float>& conv_bias) {

        FusedOp fused;
        fused.pattern = FusionPattern::CONV_RELU;
        fused.original_ops = {"Conv", "ReLU"};

        // ReLU可以直接融合到Conv的输出
        fused.fused_weights = conv_weight;
        fused.fused_weights.insert(fused.fused_weights.end(),
                                   conv_bias.begin(), conv_bias.end());

        fused.speedup_ratio = 1.15f;
        return fused;
    }

    // 融合MatMul + Add
    FusedOp fuse_matmul_add(
        const std::vector<float>& matmul_weight,
        const std::vector<float>& add_bias) {

        FusedOp fused;
        fused.pattern = FusionPattern::MATMUL_ADD;
        fused.original_ops = {"MatMul", "Add"};

        fused.fused_weights = matmul_weight;
        fused.fused_weights.insert(fused.fused_weights.end(),
                                   add_bias.begin(), add_bias.end());

        fused.speedup_ratio = 1.1f;
        return fused;
    }

    // 检测可融合的模式
    std::vector<FusionPattern> detect_fusion_patterns(
        const std::vector<std::string>& op_sequence) {

        std::vector<FusionPattern> patterns;

        for (size_t i = 0; i < op_sequence.size() - 1; ++i) {
            if (op_sequence[i] == "Conv" && op_sequence[i + 1] == "BatchNorm") {
                if (i + 2 < op_sequence.size() && op_sequence[i + 2] == "ReLU") {
                    patterns.push_back(FusionPattern::CONV_BN_RELU);
                    i += 2;
                } else {
                    patterns.push_back(FusionPattern::CONV_BN);
                    i += 1;
                }
            } else if (op_sequence[i] == "Conv" && op_sequence[i + 1] == "ReLU") {
                patterns.push_back(FusionPattern::CONV_RELU);
                i += 1;
            } else if (op_sequence[i] == "MatMul" && op_sequence[i + 1] == "Add") {
                patterns.push_back(FusionPattern::MATMUL_ADD);
                i += 1;
            }
        }

        return patterns;
    }

    // 应用所有融合
    void apply_all_fusions() {
        // 实际应用融合操作
    }

    const std::vector<FusedOp>& get_fused_ops() const {
        return fused_ops_;
    }
};

// 内存池
class MemoryPool {
public:
    struct MemoryBlock {
        void* ptr;
        size_t size;
        bool in_use;
        int ref_count;
    };

private:
    std::vector<MemoryBlock> blocks_;
    size_t total_allocated_ = 0;
    size_t peak_usage_ = 0;
    std::mutex mutex_;

public:
    MemoryPool(size_t initial_size = 1024 * 1024 * 100) {  // 100MB
        allocate_block(initial_size);
    }

    ~MemoryPool() {
        for (auto& block : blocks_) {
            if (block.ptr) {
                delete[] static_cast<char*>(block.ptr);
            }
        }
    }

    // 分配内存
    void* allocate(size_t size) {
        std::lock_guard<std::mutex> lock(mutex_);

        // 查找可用的块
        for (auto& block : blocks_) {
            if (!block.in_use && block.size >= size) {
                block.in_use = true;
                block.ref_count = 1;
                return block.ptr;
            }
        }

        // 没有可用块，分配新块
        return allocate_block(size);
    }

    // 释放内存
    void deallocate(void* ptr) {
        std::lock_guard<std::mutex> lock(mutex_);

        for (auto& block : blocks_) {
            if (block.ptr == ptr) {
                block.ref_count--;
                if (block.ref_count <= 0) {
                    block.in_use = false;
                    block.ref_count = 0;
                }
                return;
            }
        }
    }

    // 重置内存池
    void reset() {
        std::lock_guard<std::mutex> lock(mutex_);

        for (auto& block : blocks_) {
            block.in_use = false;
            block.ref_count = 0;
        }
    }

    // 获取统计信息
    struct MemoryStats {
        size_t total_allocated;
        size_t peak_usage;
        size_t current_usage;
        int num_blocks;
        int num_active_blocks;
    };

    MemoryStats get_stats() const {
        MemoryStats stats;
        stats.total_allocated = total_allocated_;
        stats.peak_usage = peak_usage_;
        stats.current_usage = 0;
        stats.num_blocks = blocks_.size();
        stats.num_active_blocks = 0;

        for (const auto& block : blocks_) {
            if (block.in_use) {
                stats.current_usage += block.size;
                stats.num_active_blocks++;
            }
        }

        return stats;
    }

private:
    void* allocate_block(size_t size) {
        MemoryBlock block;
        block.ptr = new char[size];
        block.size = size;
        block.in_use = true;
        block.ref_count = 1;

        blocks_.push_back(block);
        total_allocated_ += size;
        peak_usage_ = std::max(peak_usage_, total_allocated_);

        return block.ptr;
    }
};

// 并行推理
class ParallelInference {
public:
    struct InferenceTask {
        int task_id;
        std::vector<float> input;
        std::vector<float> output;
        std::function<void(const std::vector<float>&, std::vector<float>&)> inference_fn;
        bool completed;
    };

private:
    int num_threads_;
    std::vector<std::thread> workers_;
    std::queue<InferenceTask*> task_queue_;
    std::mutex queue_mutex_;
    std::condition_variable cv_;
    bool stop_ = false;

public:
    ParallelInference(int num_threads = 4) : num_threads_(num_threads) {
        start_workers();
    }

    ~ParallelInference() {
        stop();
    }

    // 提交推理任务
    void submit_task(InferenceTask* task) {
        {
            std::lock_guard<std::mutex> lock(queue_mutex_);
            task_queue_.push(task);
        }
        cv_.notify_one();
    }

    // 批量提交任务
    void submit_batch(std::vector<InferenceTask*>& tasks) {
        {
            std::lock_guard<std::mutex> lock(queue_mutex_);
            for (auto* task : tasks) {
                task_queue_.push(task);
            }
        }
        cv_.notify_all();
    }

    // 等待所有任务完成
    void wait_all() {
        while (true) {
            {
                std::lock_guard<std::mutex> lock(queue_mutex_);
                if (task_queue_.empty()) {
                    break;
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }

    // 停止工作线程
    void stop() {
        {
            std::lock_guard<std::mutex> lock(queue_mutex_);
            stop_ = true;
        }
        cv_.notify_all();

        for (auto& worker : workers_) {
            if (worker.joinable()) {
                worker.join();
            }
        }
    }

private:
    void start_workers() {
        for (int i = 0; i < num_threads_; ++i) {
            workers_.emplace_back([this]() {
                while (true) {
                    InferenceTask* task = nullptr;

                    {
                        std::unique_lock<std::mutex> lock(queue_mutex_);
                        cv_.wait(lock, [this]() {
                            return stop_ || !task_queue_.empty();
                        });

                        if (stop_ && task_queue_.empty()) {
                            return;
                        }

                        if (!task_queue_.empty()) {
                            task = task_queue_.front();
                            task_queue_.pop();
                        }
                    }

                    if (task) {
                        task->inference_fn(task->input, task->output);
                        task->completed = true;
                    }
                }
            });
        }
    }
};

// 批处理推理
class BatchInference {
public:
    struct BatchConfig {
        int max_batch_size = 32;
        int timeout_ms = 100;
        bool dynamic_batching = true;
    };

private:
    BatchConfig config_;
    std::vector<std::vector<float>> batch_inputs_;
    std::vector<std::vector<float>> batch_outputs_;
    std::mutex batch_mutex_;

public:
    BatchInference(const BatchConfig& config = BatchConfig())
        : config_(config) {}

    // 添加到批次
    int add_to_batch(const std::vector<float>& input) {
        std::lock_guard<std::mutex> lock(batch_mutex_);

        batch_inputs_.push_back(input);
        return batch_inputs_.size() - 1;
    }

    // 执行批处理推理
    void execute_batch(
        std::function<void(const std::vector<std::vector<float>>&,
                          std::vector<std::vector<float>>&)> inference_fn) {

        std::lock_guard<std::mutex> lock(batch_mutex_);

        if (batch_inputs_.empty()) {
            return;
        }

        // 动态批处理：根据输入大小调整批次
        if (config_.dynamic_batching) {
            int optimal_batch = compute_optimal_batch_size(batch_inputs_);
            if (optimal_batch < batch_inputs_.size()) {
                // 分割成多个批次
                for (size_t i = 0; i < batch_inputs_.size(); i += optimal_batch) {
                    size_t end = std::min(i + optimal_batch, batch_inputs_.size());
                    std::vector<std::vector<float>> sub_batch(
                        batch_inputs_.begin() + i,
                        batch_inputs_.begin() + end);

                    std::vector<std::vector<float>> sub_outputs;
                    inference_fn(sub_batch, sub_outputs);

                    batch_outputs_.insert(batch_outputs_.end(),
                                         sub_outputs.begin(),
                                         sub_outputs.end());
                }
            } else {
                inference_fn(batch_inputs_, batch_outputs_);
            }
        } else {
            inference_fn(batch_inputs_, batch_outputs_);
        }
    }

    // 获取结果
    std::vector<float> get_result(int index) {
        std::lock_guard<std::mutex> lock(batch_mutex_);

        if (index >= 0 && index < batch_outputs_.size()) {
            return batch_outputs_[index];
        }

        return {};
    }

    // 清空批次
    void clear_batch() {
        std::lock_guard<std::mutex> lock(batch_mutex_);
        batch_inputs_.clear();
        batch_outputs_.clear();
    }

    // 获取当前批次大小
    int get_batch_size() const {
        return batch_inputs_.size();
    }

    // 是否应该执行批次
    bool should_execute_batch() const {
        return batch_inputs_.size() >= config_.max_batch_size;
    }

private:
    int compute_optimal_batch_size(const std::vector<std::vector<float>>& inputs) {
        // 简化的批次大小计算
        // 实际应该考虑内存限制和计算效率

        if (inputs.empty()) return 1;

        size_t avg_input_size = 0;
        for (const auto& input : inputs) {
            avg_input_size += input.size();
        }
        avg_input_size /= inputs.size();

        // 根据输入大小调整批次
        if (avg_input_size > 10000) {
            return std::min(8, config_.max_batch_size);
        } else if (avg_input_size > 1000) {
            return std::min(16, config_.max_batch_size);
        } else {
            return config_.max_batch_size;
        }
    }
};

// 推理优化器
class InferenceOptimizer {
private:
    OperatorFusion op_fusion_;
    std::unique_ptr<MemoryPool> memory_pool_;
    std::unique_ptr<ParallelInference> parallel_inference_;
    std::unique_ptr<BatchInference> batch_inference_;

public:
    struct OptimizationConfig {
        bool enable_op_fusion = true;
        bool enable_memory_pool = true;
        bool enable_parallel = true;
        bool enable_batching = true;
        int num_threads = 4;
        int max_batch_size = 32;
        size_t memory_pool_size = 1024 * 1024 * 100;  // 100MB
    };

private:
    OptimizationConfig config_;

public:
    InferenceOptimizer(const OptimizationConfig& config = OptimizationConfig())
        : config_(config) {

        if (config_.enable_memory_pool) {
            memory_pool_ = std::make_unique<MemoryPool>(config_.memory_pool_size);
        }

        if (config_.enable_parallel) {
            parallel_inference_ = std::make_unique<ParallelInference>(config_.num_threads);
        }

        if (config_.enable_batching) {
            BatchInference::BatchConfig batch_config;
            batch_config.max_batch_size = config_.max_batch_size;
            batch_inference_ = std::make_unique<BatchInference>(batch_config);
        }
    }

    // 优化模型
    void optimize_model(const std::vector<std::string>& op_sequence) {
        if (config_.enable_op_fusion) {
            auto patterns = op_fusion_.detect_fusion_patterns(op_sequence);
            op_fusion_.apply_all_fusions();
        }
    }

    // 执行推理
    std::vector<float> inference(
        const std::vector<float>& input,
        std::function<void(const std::vector<float>&, std::vector<float>&)> inference_fn) {

        std::vector<float> output;

        // 使用内存池分配内存
        void* temp_memory = nullptr;
        if (config_.enable_memory_pool && memory_pool_) {
            temp_memory = memory_pool_->allocate(input.size() * sizeof(float));
        }

        // 执行推理
        inference_fn(input, output);

        // 释放内存
        if (temp_memory && memory_pool_) {
            memory_pool_->deallocate(temp_memory);
        }

        return output;
    }

    // 批量推理
    std::vector<std::vector<float>> batch_inference_execute(
        const std::vector<std::vector<float>>& inputs,
        std::function<void(const std::vector<std::vector<float>>&,
                          std::vector<std::vector<float>>&)> inference_fn) {

        if (!config_.enable_batching || !batch_inference_) {
            // 逐个推理
            std::vector<std::vector<float>> outputs;
            for (const auto& input : inputs) {
                std::vector<float> output;
                std::vector<std::vector<float>> batch_in = {input};
                std::vector<std::vector<float>> batch_out;
                inference_fn(batch_in, batch_out);
                if (!batch_out.empty()) {
                    outputs.push_back(batch_out[0]);
                }
            }
            return outputs;
        }

        // 批处理推理
        batch_inference_->clear_batch();
        for (const auto& input : inputs) {
            batch_inference_->add_to_batch(input);
        }

        batch_inference_->execute_batch(inference_fn);

        std::vector<std::vector<float>> outputs;
        for (size_t i = 0; i < inputs.size(); ++i) {
            outputs.push_back(batch_inference_->get_result(i));
        }

        return outputs;
    }

    // 并行推理
    void parallel_inference_execute(
        std::vector<ParallelInference::InferenceTask*>& tasks) {

        if (!config_.enable_parallel || !parallel_inference_) {
            // 串行执行
            for (auto* task : tasks) {
                task->inference_fn(task->input, task->output);
                task->completed = true;
            }
            return;
        }

        parallel_inference_->submit_batch(tasks);
        parallel_inference_->wait_all();
    }

    // 获取优化统计
    struct OptimizationStats {
        float fusion_speedup;
        size_t memory_saved;
        float parallel_speedup;
        float batch_efficiency;
    };

    OptimizationStats get_stats() const {
        OptimizationStats stats;

        // 算子融合加速
        stats.fusion_speedup = 1.0f;
        if (config_.enable_op_fusion) {
            const auto& fused_ops = op_fusion_.get_fused_ops();
            for (const auto& op : fused_ops) {
                stats.fusion_speedup *= op.speedup_ratio;
            }
        }

        // 内存节省
        stats.memory_saved = 0;
        if (config_.enable_memory_pool && memory_pool_) {
            auto mem_stats = memory_pool_->get_stats();
            stats.memory_saved = mem_stats.total_allocated - mem_stats.current_usage;
        }

        // 并行加速
        stats.parallel_speedup = config_.enable_parallel ? config_.num_threads * 0.8f : 1.0f;

        // 批处理效率
        stats.batch_efficiency = config_.enable_batching ? 0.9f : 1.0f;

        return stats;
    }

    // 获取各个组件
    OperatorFusion& get_op_fusion() { return op_fusion_; }
    MemoryPool* get_memory_pool() { return memory_pool_.get(); }
    ParallelInference* get_parallel_inference() { return parallel_inference_.get(); }
    BatchInference* get_batch_inference() { return batch_inference_.get(); }
};

} // namespace compression
} // namespace hala

#endif // HALA_COMPRESSION_INFERENCE_OPTIMIZER_HPP
