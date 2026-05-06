#include "continual_learning.h"
#include <cmath>
#include <algorithm>
#include <numeric>

namespace hala {
namespace transfer_learning {

// EWC实现
EWC::EWC(std::shared_ptr<Module> model, const Config& config)
    : model_(model), config_(config), current_task_(0) {}

void EWC::learn_task(int task_id,
                     const std::vector<Tensor>& data,
                     const std::vector<Tensor>& labels) {
    current_task_ = task_id;

    for (int epoch = 0; epoch < config_.num_epochs; ++epoch) {
        for (size_t i = 0; i < data.size(); i += config_.batch_size) {
            size_t end = std::min(i + config_.batch_size, data.size());

            // 前向传播
            // Tensor predictions = model_->forward(batch_data);
            // Tensor task_loss = cross_entropy(predictions, batch_labels);

            // 添加EWC正则化
            // Tensor ewc_penalty = ewc_loss(model_->parameters());
            // Tensor total_loss = task_loss + config_.lambda * ewc_penalty;

            // 反向传播
            // backward(total_loss);
        }
    }

    // 计算并保存Fisher信息矩阵
    compute_fisher_information(data, labels);

    // 保存当前任务的最优参数
    // task_params_[task_id] = model_->parameters();
}

void EWC::compute_fisher_information(const std::vector<Tensor>& data,
                                     const std::vector<Tensor>& labels) {
    std::vector<Tensor> fisher_diag;

    // 随机采样用于计算Fisher信息
    std::vector<int> indices(data.size());
    std::iota(indices.begin(), indices.end(), 0);
    std::random_shuffle(indices.begin(), indices.end());

    int num_samples = std::min(config_.fisher_samples, static_cast<int>(data.size()));

    for (int i = 0; i < num_samples; ++i) {
        int idx = indices[i];

        // 计算对数似然的梯度
        // Tensor output = model_->forward(data[idx]);
        // Tensor log_likelihood = log_softmax(output)[labels[idx]];
        // std::vector<Tensor> grads = compute_gradients(log_likelihood);

        // 累积梯度的平方
        // for (size_t j = 0; j < grads.size(); ++j) {
        //     fisher_diag[j] += grads[j] * grads[j];
        // }
    }

    // 平均
    for (auto& f : fisher_diag) {
        f = f / num_samples;
    }

    fisher_information_[current_task_] = fisher_diag;
}

Tensor EWC::ewc_loss(const std::vector<Tensor>& current_params) {
    Tensor loss = 0.0;

    for (const auto& task_pair : task_params_) {
        int task_id = task_pair.first;
        const auto& old_params = task_pair.second;
        const auto& fisher = fisher_information_[task_id];

        for (size_t i = 0; i < current_params.size(); ++i) {
            // loss += sum(fisher[i] * (current_params[i] - old_params[i])^2)
        }
    }

    return loss * 0.5;
}

Tensor EWC::predict(const Tensor& input, int task_id) {
    return model_->forward(input);
}

double EWC::evaluate(const std::vector<Tensor>& data,
                     const std::vector<Tensor>& labels,
                     int task_id) {
    int correct = 0;
    for (size_t i = 0; i < data.size(); ++i) {
        // Tensor pred = predict(data[i]);
        // if (argmax(pred) == labels[i]) correct++;
    }
    return static_cast<double>(correct) / data.size();
}

void EWC::save(const std::string& path) {}
void EWC::load(const std::string& path) {}

// OnlineEWC实现
OnlineEWC::OnlineEWC(std::shared_ptr<Module> model, const Config& config)
    : model_(model), config_(config) {}

void OnlineEWC::learn_task(int task_id,
                           const std::vector<Tensor>& data,
                           const std::vector<Tensor>& labels) {
    for (int epoch = 0; epoch < config_.num_epochs; ++epoch) {
        for (size_t i = 0; i < data.size(); i += config_.batch_size) {
            // 计算任务损失
            // Tensor task_loss = compute_task_loss(batch);

            // 在线更新Fisher信息
            update_fisher_online(task_loss);

            // 计算EWC损失
            // Tensor ewc_penalty = compute_ewc_penalty();
            // Tensor total_loss = task_loss + config_.lambda * ewc_penalty;

            // 更新参数
            // backward(total_loss);
        }
    }

    // 更新最优参数
    // optimal_params_ = model_->parameters();
}

void OnlineEWC::update_fisher_online(const Tensor& loss) {
    // 计算梯度
    // std::vector<Tensor> grads = compute_gradients(loss);

    // 在线更新Fisher信息
    // for (size_t i = 0; i < grads.size(); ++i) {
    //     fisher_information_[i] = config_.gamma * fisher_information_[i] +
    //                              grads[i] * grads[i];
    // }
}

Tensor OnlineEWC::predict(const Tensor& input, int task_id) {
    return model_->forward(input);
}

double OnlineEWC::evaluate(const std::vector<Tensor>& data,
                           const std::vector<Tensor>& labels,
                           int task_id) {
    int correct = 0;
    for (size_t i = 0; i < data.size(); ++i) {
        // Tensor pred = predict(data[i]);
        // if (argmax(pred) == labels[i]) correct++;
    }
    return static_cast<double>(correct) / data.size();
}

void OnlineEWC::save(const std::string& path) {}
void OnlineEWC::load(const std::string& path) {}

// ProgressiveNeuralNetworks实现
ProgressiveNeuralNetworks::ProgressiveNeuralNetworks(const Config& config)
    : config_(config) {}

void ProgressiveNeuralNetworks::learn_task(int task_id,
                                           const std::vector<Tensor>& data,
                                           const std::vector<Tensor>& labels) {
    // 为新任务添加新列
    add_column(task_id);

    // 训练新列（冻结所有旧列）
    for (int epoch = 0; epoch < config_.num_epochs; ++epoch) {
        for (size_t i = 0; i < data.size(); ++i) {
            // Tensor output = forward_column(data[i], columns_.size() - 1);
            // Tensor loss = cross_entropy(output, labels[i]);
            // backward(loss);  // 只更新最新列的参数
        }
    }
}

void ProgressiveNeuralNetworks::add_column(int task_id) {
    Column new_column;
    new_column.task_id = task_id;

    // 创建层
    new_column.layers.resize(config_.hidden_dims.size() + 1);
    // new_column.layers[0] = create_layer(config_.input_dim, config_.hidden_dims[0]);

    for (size_t i = 1; i < config_.hidden_dims.size(); ++i) {
        // new_column.layers[i] = create_layer(config_.hidden_dims[i-1], config_.hidden_dims[i]);
    }

    // 输出层
    // new_column.layers.back() = create_layer(config_.hidden_dims.back(), config_.output_dim);

    // 创建横向连接
    new_column.lateral_connections.resize(new_column.layers.size());
    for (size_t layer = 0; layer < new_column.layers.size(); ++layer) {
        for (size_t prev_col = 0; prev_col < columns_.size(); ++prev_col) {
            // 创建从之前列到新列的横向连接
            // auto lateral = create_lateral_connection(...);
            // new_column.lateral_connections[layer].push_back(lateral);
        }
    }

    columns_.push_back(new_column);
}

Tensor ProgressiveNeuralNetworks::forward_column(const Tensor& input, int column_idx) {
    if (column_idx >= static_cast<int>(columns_.size())) {
        return Tensor();
    }

    Tensor activation = input;
    const Column& column = columns_[column_idx];

    for (size_t layer = 0; layer < column.layers.size(); ++layer) {
        // 当前列的激活
        // Tensor h = column.layers[layer]->forward(activation);

        // 添加横向连接
        // for (size_t prev_col = 0; prev_col < column_idx; ++prev_col) {
        //     Tensor prev_activation = columns_[prev_col].layers[layer]->get_activation();
        //     Tensor lateral_contrib = column.lateral_connections[layer][prev_col]->forward(prev_activation);
        //     h = h + lateral_contrib;
        // }

        // activation = relu(h);
    }

    return activation;
}

Tensor ProgressiveNeuralNetworks::predict(const Tensor& input, int task_id) {
    if (task_id < 0) {
        task_id = columns_.back().task_id;
    }

    // 找到对应任务的列
    for (size_t i = 0; i < columns_.size(); ++i) {
        if (columns_[i].task_id == task_id) {
            return forward_column(input, i);
        }
    }

    return Tensor();
}

double ProgressiveNeuralNetworks::evaluate(const std::vector<Tensor>& data,
                                           const std::vector<Tensor>& labels,
                                           int task_id) {
    int correct = 0;
    for (size_t i = 0; i < data.size(); ++i) {
        // Tensor pred = predict(data[i], task_id);
        // if (argmax(pred) == labels[i]) correct++;
    }
    return static_cast<double>(correct) / data.size();
}

void ProgressiveNeuralNetworks::save(const std::string& path) {}
void ProgressiveNeuralNetworks::load(const std::string& path) {}

// PackNet实现
PackNet::PackNet(std::shared_ptr<Module> model, const Config& config)
    : model_(model), config_(config) {
    // 初始化所有权重为可用
    // free_capacity_ = ones_like(model_->parameters());
}

void PackNet::learn_task(int task_id,
                         const std::vector<Tensor>& data,
                         const std::vector<Tensor>& labels) {
    // 训练当前任务
    for (int epoch = 0; epoch < config_.num_epochs; ++epoch) {
        for (size_t i = 0; i < data.size(); i += config_.batch_size) {
            // 只更新可用的权重
            // Tensor loss = compute_loss(batch);
            // backward_with_mask(loss, free_capacity_);
        }
    }

    // 修剪和打包
    prune_and_pack(task_id);

    // 微调
    for (int epoch = 0; epoch < config_.retrain_epochs; ++epoch) {
        // 使用任务掩码进行微调
    }
}

void PackNet::prune_and_pack(int task_id) {
    // 计算权重重要性
    // compute_weight_importance(data, labels);

    // 选择最重要的权重
    // auto params = model_->parameters();
    // std::vector<Tensor> mask;

    // for (const auto& param : params) {
    //     // 根据重要性排序
    //     // 保留top (1 - prune_percentage) 的权重
    //     // Tensor importance = compute_importance(param);
    //     // Tensor task_mask = select_top_k(importance, keep_ratio);
    //     // mask.push_back(task_mask);
    // }

    // task_masks_[task_id] = mask;

    // 更新可用容量
    // for (size_t i = 0; i < free_capacity_.size(); ++i) {
    //     free_capacity_[i] = free_capacity_[i] * (1 - mask[i]);
    // }
}

void PackNet::compute_weight_importance(const std::vector<Tensor>& data,
                                        const std::vector<Tensor>& labels) {
    // 使用梯度的大小作为重要性度量
    // 或使用Taylor展开: importance = |weight * gradient|
}

Tensor PackNet::predict(const Tensor& input, int task_id) {
    // 应用任务掩码
    // if (task_masks_.find(task_id) != task_masks_.end()) {
    //     apply_mask(task_masks_[task_id]);
    // }

    return model_->forward(input);
}

double PackNet::evaluate(const std::vector<Tensor>& data,
                         const std::vector<Tensor>& labels,
                         int task_id) {
    int correct = 0;
    for (size_t i = 0; i < data.size(); ++i) {
        // Tensor pred = predict(data[i], task_id);
        // if (argmax(pred) == labels[i]) correct++;
    }
    return static_cast<double>(correct) / data.size();
}

void PackNet::save(const std::string& path) {}
void PackNet::load(const std::string& path) {}

// ExperienceReplay实现
ExperienceReplay::ExperienceReplay(std::shared_ptr<Module> model, const Config& config)
    : model_(model), config_(config) {}

void ExperienceReplay::learn_task(int task_id,
                                  const std::vector<Tensor>& data,
                                  const std::vector<Tensor>& labels) {
    for (int epoch = 0; epoch < config_.num_epochs; ++epoch) {
        for (size_t i = 0; i < data.size(); i += config_.batch_size) {
            // 当前任务的batch
            // std::vector<Tensor> current_batch = get_batch(data, i);

            // 从记忆中采样
            int replay_size = static_cast<int>(config_.batch_size * config_.replay_ratio);
            auto replay_samples = sample_from_memory(replay_size);

            // 合并当前batch和回放样本
            // std::vector<Tensor> combined_batch = merge(current_batch, replay_samples);

            // 训练
            // Tensor loss = compute_loss(combined_batch);
            // backward(loss);
        }
    }

    // 更新记忆缓冲区
    update_memory(data, labels, task_id);
}

void ExperienceReplay::update_memory(const std::vector<Tensor>& data,
                                     const std::vector<Tensor>& labels,
                                     int task_id) {
    // 随机选择样本添加到记忆中
    std::vector<int> indices(data.size());
    std::iota(indices.begin(), indices.end(), 0);
    std::random_shuffle(indices.begin(), indices.end());

    int samples_per_task = config_.memory_size / (task_id + 1);

    for (int i = 0; i < samples_per_task && i < static_cast<int>(data.size()); ++i) {
        MemoryItem item;
        item.data = data[indices[i]];
        item.label = labels[indices[i]];
        item.task_id = task_id;

        if (memory_buffer_.size() < config_.memory_size) {
            memory_buffer_.push_back(item);
        } else {
            // 替换策略：随机替换
            int replace_idx = rand() % memory_buffer_.size();
            memory_buffer_[replace_idx] = item;
        }
    }
}

std::vector<ExperienceReplay::MemoryItem> ExperienceReplay::sample_from_memory(
    int num_samples) {
    std::vector<MemoryItem> samples;

    if (memory_buffer_.empty()) {
        return samples;
    }

    for (int i = 0; i < num_samples; ++i) {
        int idx = rand() % memory_buffer_.size();
        samples.push_back(memory_buffer_[idx]);
    }

    return samples;
}

Tensor ExperienceReplay::predict(const Tensor& input, int task_id) {
    return model_->forward(input);
}

double ExperienceReplay::evaluate(const std::vector<Tensor>& data,
                                  const std::vector<Tensor>& labels,
                                  int task_id) {
    int correct = 0;
    for (size_t i = 0; i < data.size(); ++i) {
        // Tensor pred = predict(data[i]);
        // if (argmax(pred) == labels[i]) correct++;
    }
    return static_cast<double>(correct) / data.size();
}

void ExperienceReplay::save(const std::string& path) {}
void ExperienceReplay::load(const std::string& path) {}

// GEM实现
GEM::GEM(std::shared_ptr<Module> model, const Config& config)
    : model_(model), config_(config) {}

void GEM::learn_task(int task_id,
                     const std::vector<Tensor>& data,
                     const std::vector<Tensor>& labels) {
    for (int epoch = 0; epoch < config_.num_epochs; ++epoch) {
        for (size_t i = 0; i < data.size(); i += config_.batch_size) {
            // 计算当前任务的梯度
            // Tensor loss = compute_loss(batch);
            // Tensor gradient = compute_gradient(loss);

            // 计算之前任务的参考梯度
            std::vector<Tensor> reference_gradients;
            for (const auto& task_mem : task_memories_) {
                // Tensor ref_loss = compute_loss(task_mem.second.data);
                // Tensor ref_grad = compute_gradient(ref_loss);
                // reference_gradients.push_back(ref_grad);
            }

            // 检查是否违反约束
            // if (violates_constraints(gradient, reference_gradients)) {
            //     gradient = project_gradient(gradient, reference_gradients);
            // }

            // 使用投影后的梯度更新参数
            // update_parameters(gradient);
        }
    }

    // 保存任务记忆
    TaskMemory memory;
    // 随机选择样本
    for (int i = 0; i < config_.memory_size_per_task && i < static_cast<int>(data.size()); ++i) {
        memory.data.push_back(data[i]);
        memory.labels.push_back(labels[i]);
    }
    task_memories_[task_id] = memory;
}

bool GEM::violates_constraints(const Tensor& gradient,
                               const std::vector<Tensor>& reference_gradients) {
    // 检查梯度是否与参考梯度的点积为负
    for (const auto& ref_grad : reference_gradients) {
        // if (dot(gradient, ref_grad) < 0) {
        //     return true;
        // }
    }
    return false;
}

Tensor GEM::project_gradient(const Tensor& gradient,
                             const std::vector<Tensor>& reference_gradients) {
    // 使用二次规划投影梯度
    // 最小化 ||g' - g||^2
    // 约束: g' · g_ref >= 0 for all reference gradients

    // 这里需要实现QP求解器
    return gradient;
}

Tensor GEM::predict(const Tensor& input, int task_id) {
    return model_->forward(input);
}

double GEM::evaluate(const std::vector<Tensor>& data,
                     const std::vector<Tensor>& labels,
                     int task_id) {
    int correct = 0;
    for (size_t i = 0; i < data.size(); ++i) {
        // Tensor pred = predict(data[i]);
        // if (argmax(pred) == labels[i]) correct++;
    }
    return static_cast<double>(correct) / data.size();
}

void GEM::save(const std::string& path) {}
void GEM::load(const std::string& path) {}

// A-GEM实现
AGEM::AGEM(std::shared_ptr<Module> model, const Config& config)
    : model_(model), config_(config) {}

void AGEM::learn_task(int task_id,
                      const std::vector<Tensor>& data,
                      const std::vector<Tensor>& labels) {
    for (int epoch = 0; epoch < config_.num_epochs; ++epoch) {
        for (size_t i = 0; i < data.size(); i += config_.batch_size) {
            // 计算当前任务的梯度
            // Tensor loss = compute_loss(batch);
            // Tensor gradient = compute_gradient(loss);

            // 从记忆中采样并计算参考梯度
            if (!memory_data_.empty()) {
                // auto ref_batch = sample_from_memory(config_.reference_batch_size);
                // Tensor ref_loss = compute_loss(ref_batch);
                // Tensor ref_gradient = compute_gradient(ref_loss);

                // 如果当前梯度与参考梯度冲突，进行投影
                // if (dot(gradient, ref_gradient) < 0) {
                //     gradient = project_gradient(gradient, ref_gradient);
                // }
            }

            // 更新参数
            // update_parameters(gradient);
        }
    }

    // 更新记忆
    for (size_t i = 0; i < data.size() && memory_data_.size() < config_.memory_size; ++i) {
        memory_data_.push_back(data[i]);
        memory_labels_.push_back(labels[i]);
    }
}

Tensor AGEM::project_gradient(const Tensor& gradient, const Tensor& reference_gradient) {
    // g' = g - (g · g_ref / ||g_ref||^2) * g_ref
    // double dot_prod = dot(gradient, reference_gradient);
    // double ref_norm_sq = dot(reference_gradient, reference_gradient);

    // if (dot_prod < 0) {
    //     return gradient - (dot_prod / ref_norm_sq) * reference_gradient;
    // }

    return gradient;
}

Tensor AGEM::predict(const Tensor& input, int task_id) {
    return model_->forward(input);
}

double AGEM::evaluate(const std::vector<Tensor>& data,
                      const std::vector<Tensor>& labels,
                      int task_id) {
    int correct = 0;
    for (size_t i = 0; i < data.size(); ++i) {
        // Tensor pred = predict(data[i]);
        // if (argmax(pred) == labels[i]) correct++;
    }
    return static_cast<double>(correct) / data.size();
}

void AGEM::save(const std::string& path) {}
void AGEM::load(const std::string& path) {}

} // namespace transfer_learning
} // namespace hala
