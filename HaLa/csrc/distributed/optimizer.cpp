#include "optimizer.h"
#include <cmath>
#include <algorithm>
#include <stdexcept>

namespace hala {
namespace distributed {

// DistributedOptimizer Implementation
DistributedOptimizer::DistributedOptimizer(std::shared_ptr<Backend> backend, const Config& config)
    : backend_(backend), config_(config) {

    if (config_.gradient_accumulation_steps > 1) {
        accumulator_ = std::make_unique<GradientAccumulator>(config_.gradient_accumulation_steps);
    }

    sync_ = std::make_unique<AllReduceSync>(backend_);
}

// DistributedSGD Implementation
DistributedSGD::DistributedSGD(std::shared_ptr<Backend> backend, const SGDConfig& config)
    : DistributedOptimizer(backend, config), sgd_config_(config) {}

void DistributedSGD::step(std::vector<Tensor>& parameters, std::vector<Tensor>& gradients) {
    // Accumulate gradients if needed
    if (accumulator_) {
        accumulator_->accumulate(gradients);
        if (!accumulator_->should_sync()) {
            return;
        }
        accumulator_->get_accumulated_gradients(gradients);
    }

    // Synchronize gradients
    sync_->sync_gradients(gradients, ReduceOp::AVERAGE);

    // Initialize momentum buffers if needed
    if (momentum_buffers_.empty() && sgd_config_.momentum > 0) {
        momentum_buffers_.resize(parameters.size());
        for (size_t i = 0; i < parameters.size(); ++i) {
            momentum_buffers_[i] = Tensor(parameters[i].shape());
            std::fill_n(static_cast<float*>(momentum_buffers_[i].data()),
                       momentum_buffers_[i].size(), 0.0f);
        }
    }

    // Update parameters
    for (size_t i = 0; i < parameters.size(); ++i) {
        float* param_data = static_cast<float*>(parameters[i].data());
        float* grad_data = static_cast<float*>(gradients[i].data());
        size_t size = parameters[i].size();

        // Apply weight decay
        if (config_.weight_decay > 0) {
            for (size_t j = 0; j < size; ++j) {
                grad_data[j] += config_.weight_decay * param_data[j];
            }
        }

        // Apply momentum
        if (sgd_config_.momentum > 0) {
            float* momentum_data = static_cast<float*>(momentum_buffers_[i].data());

            for (size_t j = 0; j < size; ++j) {
                momentum_data[j] = sgd_config_.momentum * momentum_data[j] + grad_data[j];

                if (sgd_config_.nesterov) {
                    grad_data[j] = grad_data[j] + sgd_config_.momentum * momentum_data[j];
                } else {
                    grad_data[j] = momentum_data[j];
                }
            }
        }

        // Update parameters
        for (size_t j = 0; j < size; ++j) {
            param_data[j] -= config_.learning_rate * grad_data[j];
        }
    }

    if (accumulator_) {
        accumulator_->reset();
    }
}

void DistributedSGD::zero_grad() {
    // Gradients are managed externally
}

// DistributedAdam Implementation
DistributedAdam::DistributedAdam(std::shared_ptr<Backend> backend, const AdamConfig& config)
    : DistributedOptimizer(backend, config), adam_config_(config), step_count_(0) {}

void DistributedAdam::step(std::vector<Tensor>& parameters, std::vector<Tensor>& gradients) {
    // Accumulate gradients if needed
    if (accumulator_) {
        accumulator_->accumulate(gradients);
        if (!accumulator_->should_sync()) {
            return;
        }
        accumulator_->get_accumulated_gradients(gradients);
    }

    // Synchronize gradients
    sync_->sync_gradients(gradients, ReduceOp::AVERAGE);

    // Initialize moment buffers if needed
    if (first_moment_.empty()) {
        first_moment_.resize(parameters.size());
        second_moment_.resize(parameters.size());

        if (adam_config_.amsgrad) {
            max_second_moment_.resize(parameters.size());
        }

        for (size_t i = 0; i < parameters.size(); ++i) {
            first_moment_[i] = Tensor(parameters[i].shape());
            second_moment_[i] = Tensor(parameters[i].shape());

            std::fill_n(static_cast<float*>(first_moment_[i].data()),
                       first_moment_[i].size(), 0.0f);
            std::fill_n(static_cast<float*>(second_moment_[i].data()),
                       second_moment_[i].size(), 0.0f);

            if (adam_config_.amsgrad) {
                max_second_moment_[i] = Tensor(parameters[i].shape());
                std::fill_n(static_cast<float*>(max_second_moment_[i].data()),
                           max_second_moment_[i].size(), 0.0f);
            }
        }
    }

    step_count_++;

    // Bias correction
    float bias_correction1 = 1.0f - std::pow(adam_config_.beta1, step_count_);
    float bias_correction2 = 1.0f - std::pow(adam_config_.beta2, step_count_);

    // Update parameters
    for (size_t i = 0; i < parameters.size(); ++i) {
        float* param_data = static_cast<float*>(parameters[i].data());
        float* grad_data = static_cast<float*>(gradients[i].data());
        float* m_data = static_cast<float*>(first_moment_[i].data());
        float* v_data = static_cast<float*>(second_moment_[i].data());
        size_t size = parameters[i].size();

        // Apply weight decay
        if (config_.weight_decay > 0) {
            for (size_t j = 0; j < size; ++j) {
                grad_data[j] += config_.weight_decay * param_data[j];
            }
        }

        // Update biased first and second moment estimates
        for (size_t j = 0; j < size; ++j) {
            m_data[j] = adam_config_.beta1 * m_data[j] + (1 - adam_config_.beta1) * grad_data[j];
            v_data[j] = adam_config_.beta2 * v_data[j] +
                       (1 - adam_config_.beta2) * grad_data[j] * grad_data[j];

            float m_hat = m_data[j] / bias_correction1;
            float v_hat = v_data[j] / bias_correction2;

            if (adam_config_.amsgrad) {
                float* max_v_data = static_cast<float*>(max_second_moment_[i].data());
                max_v_data[j] = std::max(max_v_data[j], v_hat);
                v_hat = max_v_data[j];
            }

            param_data[j] -= config_.learning_rate * m_hat / (std::sqrt(v_hat) + adam_config_.epsilon);
        }
    }

    if (accumulator_) {
        accumulator_->reset();
    }
}

void DistributedAdam::zero_grad() {
    // Gradients are managed externally
}

// ZeROOptimizer Implementation
ZeROOptimizer::ZeROOptimizer(std::shared_ptr<Backend> backend, const ZeROConfig& config)
    : DistributedOptimizer(backend, config), zero_config_(config) {

    partition_optimizer_state();

    if (zero_config_.stage >= Stage::STAGE_2) {
        partition_gradients();
    }

    if (zero_config_.stage >= Stage::STAGE_3) {
        partition_parameters();
    }
}

void ZeROOptimizer::partition_optimizer_state() {
    // Partition optimizer state across ranks
    int world_size = backend_->get_world_size();
    int rank = backend_->get_rank();

    // Create partition info for each rank
    parameter_partitions_.resize(world_size);
}

void ZeROOptimizer::partition_gradients() {
    // Partition gradients across ranks
}

void ZeROOptimizer::partition_parameters() {
    // Partition parameters across ranks
}

void ZeROOptimizer::step(std::vector<Tensor>& parameters, std::vector<Tensor>& gradients) {
    // Synchronize gradients
    sync_->sync_gradients(gradients, ReduceOp::AVERAGE);

    // Scatter gradients to respective ranks
    scatter_gradients(gradients);

    // Each rank updates its partition
    int rank = backend_->get_rank();
    int world_size = backend_->get_world_size();

    size_t params_per_rank = (parameters.size() + world_size - 1) / world_size;
    size_t start_idx = rank * params_per_rank;
    size_t end_idx = std::min(start_idx + params_per_rank, parameters.size());

    for (size_t i = start_idx; i < end_idx; ++i) {
        float* param_data = static_cast<float*>(parameters[i].data());
        float* grad_data = static_cast<float*>(gradients[i].data());
        size_t size = parameters[i].size();

        for (size_t j = 0; j < size; ++j) {
            param_data[j] -= config_.learning_rate * grad_data[j];
        }
    }

    // Gather updated parameters
    gather_parameters(parameters);
}

void ZeROOptimizer::zero_grad() {
    // Gradients are managed externally
}

void ZeROOptimizer::gather_parameters(std::vector<Tensor>& parameters) {
    // Gather parameters from all ranks
    for (auto& param : parameters) {
        backend_->all_gather(param, parameters);
    }
}

void ZeROOptimizer::scatter_gradients(std::vector<Tensor>& gradients) {
    // Scatter gradients to respective ranks
    std::vector<Tensor> scattered;
    backend_->reduce_scatter(gradients, gradients[0], ReduceOp::SUM);
}

// LargeBatchOptimizer Implementation
LargeBatchOptimizer::LargeBatchOptimizer(std::shared_ptr<Backend> backend,
                                         const LargeBatchConfig& config)
    : DistributedOptimizer(backend, config), lb_config_(config), current_step_(0) {}

void LargeBatchOptimizer::step(std::vector<Tensor>& parameters, std::vector<Tensor>& gradients) {
    // Synchronize gradients
    sync_->sync_gradients(gradients, ReduceOp::AVERAGE);

    // Compute adaptive learning rate
    float adaptive_lr = compute_adaptive_learning_rate(current_step_);

    // Apply LARS or LAMB if enabled
    if (lb_config_.use_lars) {
        apply_lars(parameters, gradients);
    } else if (lb_config_.use_lamb) {
        apply_lamb(parameters, gradients);
    }

    // Update parameters
    for (size_t i = 0; i < parameters.size(); ++i) {
        float* param_data = static_cast<float*>(parameters[i].data());
        float* grad_data = static_cast<float*>(gradients[i].data());
        size_t size = parameters[i].size();

        for (size_t j = 0; j < size; ++j) {
            param_data[j] -= adaptive_lr * grad_data[j];
        }
    }

    current_step_++;
}

void LargeBatchOptimizer::zero_grad() {
    // Gradients are managed externally
}

float LargeBatchOptimizer::compute_adaptive_learning_rate(int step) {
    // Linear warmup
    if (step < lb_config_.warmup_steps) {
        return config_.learning_rate * (step + 1) / lb_config_.warmup_steps;
    }

    // Square root scaling for large batch
    float batch_scale = std::sqrt(lb_config_.target_batch_size / lb_config_.base_batch_size);
    return config_.learning_rate * batch_scale;
}

void LargeBatchOptimizer::apply_lars(std::vector<Tensor>& parameters,
                                     std::vector<Tensor>& gradients) {
    for (size_t i = 0; i < parameters.size(); ++i) {
        float layer_lr = compute_layer_lr(parameters[i], gradients[i]);

        float* grad_data = static_cast<float*>(gradients[i].data());
        size_t size = gradients[i].size();

        for (size_t j = 0; j < size; ++j) {
            grad_data[j] *= layer_lr;
        }
    }
}

void LargeBatchOptimizer::apply_lamb(std::vector<Tensor>& parameters,
                                     std::vector<Tensor>& gradients) {
    // Similar to LARS but with Adam-style updates
    apply_lars(parameters, gradients);
}

float LargeBatchOptimizer::compute_layer_lr(const Tensor& param, const Tensor& grad) {
    const float* param_data = static_cast<const float*>(param.data());
    const float* grad_data = static_cast<const float*>(grad.data());
    size_t size = param.size();

    float param_norm = 0.0f;
    float grad_norm = 0.0f;

    for (size_t i = 0; i < size; ++i) {
        param_norm += param_data[i] * param_data[i];
        grad_norm += grad_data[i] * grad_data[i];
    }

    param_norm = std::sqrt(param_norm);
    grad_norm = std::sqrt(grad_norm);

    if (grad_norm > 0) {
        return param_norm / grad_norm;
    }

    return 1.0f;
}

// DistributedAdamW Implementation
DistributedAdamW::DistributedAdamW(std::shared_ptr<Backend> backend, const AdamWConfig& config)
    : DistributedOptimizer(backend, config), adamw_config_(config), step_count_(0) {}

void DistributedAdamW::step(std::vector<Tensor>& parameters, std::vector<Tensor>& gradients) {
    // Synchronize gradients
    sync_->sync_gradients(gradients, ReduceOp::AVERAGE);

    // Initialize moment buffers if needed
    if (first_moment_.empty()) {
        first_moment_.resize(parameters.size());
        second_moment_.resize(parameters.size());

        for (size_t i = 0; i < parameters.size(); ++i) {
            first_moment_[i] = Tensor(parameters[i].shape());
            second_moment_[i] = Tensor(parameters[i].shape());

            std::fill_n(static_cast<float*>(first_moment_[i].data()),
                       first_moment_[i].size(), 0.0f);
            std::fill_n(static_cast<float*>(second_moment_[i].data()),
                       second_moment_[i].size(), 0.0f);
        }
    }

    step_count_++;

    // Apply weight decay (decoupled from gradient)
    apply_weight_decay(parameters);

    // Bias correction
    float bias_correction1 = 1.0f - std::pow(adamw_config_.beta1, step_count_);
    float bias_correction2 = 1.0f - std::pow(adamw_config_.beta2, step_count_);

    // Update parameters
    for (size_t i = 0; i < parameters.size(); ++i) {
        float* param_data = static_cast<float*>(parameters[i].data());
        float* grad_data = static_cast<float*>(gradients[i].data());
        float* m_data = static_cast<float*>(first_moment_[i].data());
        float* v_data = static_cast<float*>(second_moment_[i].data());
        size_t size = parameters[i].size();

        for (size_t j = 0; j < size; ++j) {
            m_data[j] = adamw_config_.beta1 * m_data[j] + (1 - adamw_config_.beta1) * grad_data[j];
            v_data[j] = adamw_config_.beta2 * v_data[j] +
                       (1 - adamw_config_.beta2) * grad_data[j] * grad_data[j];

            float m_hat = m_data[j] / bias_correction1;
            float v_hat = v_data[j] / bias_correction2;

            param_data[j] -= config_.learning_rate * m_hat / (std::sqrt(v_hat) + adamw_config_.epsilon);
        }
    }
}

void DistributedAdamW::zero_grad() {
    // Gradients are managed externally
}

void DistributedAdamW::apply_weight_decay(std::vector<Tensor>& parameters) {
    if (config_.weight_decay <= 0) return;

    for (auto& param : parameters) {
        float* data = static_cast<float*>(param.data());
        size_t size = param.size();

        for (size_t i = 0; i < size; ++i) {
            data[i] *= (1.0f - config_.learning_rate * config_.weight_decay);
        }
    }
}

// OptimizerFactory Implementation
std::unique_ptr<DistributedOptimizer> OptimizerFactory::create(
    OptimizerType type,
    std::shared_ptr<Backend> backend,
    const DistributedOptimizer::Config& config) {

    switch (type) {
        case OptimizerType::SGD: {
            DistributedSGD::SGDConfig sgd_config;
            sgd_config.learning_rate = config.learning_rate;
            sgd_config.weight_decay = config.weight_decay;
            sgd_config.momentum = 0.9f;
            sgd_config.nesterov = false;
            return std::make_unique<DistributedSGD>(backend, sgd_config);
        }
        case OptimizerType::ADAM: {
            DistributedAdam::AdamConfig adam_config;
            adam_config.learning_rate = config.learning_rate;
            adam_config.weight_decay = config.weight_decay;
            adam_config.beta1 = 0.9f;
            adam_config.beta2 = 0.999f;
            adam_config.epsilon = 1e-8f;
            adam_config.amsgrad = false;
            return std::make_unique<DistributedAdam>(backend, adam_config);
        }
        case OptimizerType::ADAMW: {
            DistributedAdamW::AdamWConfig adamw_config;
            adamw_config.learning_rate = config.learning_rate;
            adamw_config.weight_decay = config.weight_decay;
            adamw_config.beta1 = 0.9f;
            adamw_config.beta2 = 0.999f;
            adamw_config.epsilon = 1e-8f;
            return std::make_unique<DistributedAdamW>(backend, adamw_config);
        }
        default:
            throw std::runtime_error("Unknown optimizer type");
    }
}

}} // namespace hala::distributed
