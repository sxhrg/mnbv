#pragma once

#include "../tensor.h"
#include "../federated_types.h"
#include <vector>
#include <map>
#include <string>
#include <cmath>

namespace hala {
namespace federated {
namespace algorithms {

// FedAdam: 联邦自适应优化
template<typename T>
class FedAdam {
public:
    FedAdam(const FederatedConfig& config,
            double beta1 = 0.9, double beta2 = 0.999, double epsilon = 1e-8)
        : config_(config), beta1_(beta1), beta2_(beta2), epsilon_(epsilon),
          timestep_(0) {}

    // 聚合客户端更新
    ModelParameters<T> aggregate(const std::vector<ClientUpdate<T>>& updates) {
        if (updates.empty()) {
            throw std::runtime_error("No client updates to aggregate");
        }

        timestep_++;

        // 计算伪梯度（全局模型 - 客户端更新的平均）
        ModelParameters<T> pseudo_gradient;
        int total_samples = 0;

        for (const auto& update : updates) {
            total_samples += update.num_samples;
        }

        // 加权平均客户端模型
        ModelParameters<T> avg_model;
        for (const auto& update : updates) {
            double weight = static_cast<double>(update.num_samples) / total_samples;

            for (const auto& [name, param] : update.parameters.weights) {
                if (avg_model.weights.find(name) == avg_model.weights.end()) {
                    avg_model.weights[name] = param * weight;
                } else {
                    avg_model.weights[name] += param * weight;
                }
            }
        }

        // 计算伪梯度
        for (const auto& [name, param] : avg_model.weights) {
            if (global_model_.weights.find(name) != global_model_.weights.end()) {
                pseudo_gradient.weights[name] =
                    global_model_.weights[name] - param;
            } else {
                pseudo_gradient.weights[name] = param * (-1.0);
            }
        }

        // 更新一阶矩估计
        for (const auto& [name, grad] : pseudo_gradient.weights) {
            if (m_.find(name) == m_.end()) {
                m_[name] = grad * (1.0 - beta1_);
            } else {
                m_[name] = m_[name] * beta1_ + grad * (1.0 - beta1_);
            }
        }

        // 更新二阶矩估计
        for (const auto& [name, grad] : pseudo_gradient.weights) {
            auto grad_sq = grad;
            for (size_t i = 0; i < grad_sq.size(); ++i) {
                grad_sq[i] = grad[i] * grad[i];
            }

            if (v_.find(name) == v_.end()) {
                v_[name] = grad_sq * (1.0 - beta2_);
            } else {
                v_[name] = v_[name] * beta2_ + grad_sq * (1.0 - beta2_);
            }
        }

        // 偏差修正
        double bias_correction1 = 1.0 - std::pow(beta1_, timestep_);
        double bias_correction2 = 1.0 - std::pow(beta2_, timestep_);

        // 更新全局模型
        ModelParameters<T> new_global_model;
        for (const auto& [name, param] : global_model_.weights) {
            auto m_hat = m_[name] * (1.0 / bias_correction1);
            auto v_hat = v_[name] * (1.0 / bias_correction2);

            // Adam更新: w = w - lr * m_hat / (sqrt(v_hat) + epsilon)
            Tensor<T> update_term(param.shape());
            for (size_t i = 0; i < param.size(); ++i) {
                update_term[i] = config_.learning_rate * m_hat[i] /
                                (std::sqrt(v_hat[i]) + epsilon_);
            }

            new_global_model.weights[name] = param - update_term;
        }

        new_global_model.version = global_model_.version + 1;
        global_model_ = new_global_model;

        return global_model_;
    }

    void set_global_model(const ModelParameters<T>& model) {
        global_model_ = model;
    }

private:
    FederatedConfig config_;
    double beta1_;
    double beta2_;
    double epsilon_;
    int timestep_;

    ModelParameters<T> global_model_;
    std::map<std::string, Tensor<T>> m_;  // 一阶矩
    std::map<std::string, Tensor<T>> v_;  // 二阶矩
};

// FedYogi: 联邦Yogi优化
template<typename T>
class FedYogi {
public:
    FedYogi(const FederatedConfig& config,
            double beta1 = 0.9, double beta2 = 0.999, double epsilon = 1e-8)
        : config_(config), beta1_(beta1), beta2_(beta2), epsilon_(epsilon),
          timestep_(0) {}

    ModelParameters<T> aggregate(const std::vector<ClientUpdate<T>>& updates) {
        if (updates.empty()) {
            throw std::runtime_error("No client updates to aggregate");
        }

        timestep_++;

        // 计算伪梯度
        ModelParameters<T> pseudo_gradient;
        int total_samples = 0;

        for (const auto& update : updates) {
            total_samples += update.num_samples;
        }

        ModelParameters<T> avg_model;
        for (const auto& update : updates) {
            double weight = static_cast<double>(update.num_samples) / total_samples;

            for (const auto& [name, param] : update.parameters.weights) {
                if (avg_model.weights.find(name) == avg_model.weights.end()) {
                    avg_model.weights[name] = param * weight;
                } else {
                    avg_model.weights[name] += param * weight;
                }
            }
        }

        for (const auto& [name, param] : avg_model.weights) {
            if (global_model_.weights.find(name) != global_model_.weights.end()) {
                pseudo_gradient.weights[name] =
                    global_model_.weights[name] - param;
            } else {
                pseudo_gradient.weights[name] = param * (-1.0);
            }
        }

        // 更新一阶矩
        for (const auto& [name, grad] : pseudo_gradient.weights) {
            if (m_.find(name) == m_.end()) {
                m_[name] = grad * (1.0 - beta1_);
            } else {
                m_[name] = m_[name] * beta1_ + grad * (1.0 - beta1_);
            }
        }

        // Yogi的二阶矩更新（与Adam不同）
        for (const auto& [name, grad] : pseudo_gradient.weights) {
            auto grad_sq = grad;
            for (size_t i = 0; i < grad_sq.size(); ++i) {
                grad_sq[i] = grad[i] * grad[i];
            }

            if (v_.find(name) == v_.end()) {
                v_[name] = grad_sq * (1.0 - beta2_);
            } else {
                // Yogi更新: v = v - (1-beta2) * sign(v - grad^2) * grad^2
                auto diff = v_[name] - grad_sq;
                for (size_t i = 0; i < diff.size(); ++i) {
                    double sign = (diff[i] > 0) ? 1.0 : -1.0;
                    v_[name][i] = v_[name][i] - (1.0 - beta2_) * sign * grad_sq[i];
                }
            }
        }

        // 偏差修正和更新
        double bias_correction1 = 1.0 - std::pow(beta1_, timestep_);

        ModelParameters<T> new_global_model;
        for (const auto& [name, param] : global_model_.weights) {
            auto m_hat = m_[name] * (1.0 / bias_correction1);

            Tensor<T> update_term(param.shape());
            for (size_t i = 0; i < param.size(); ++i) {
                update_term[i] = config_.learning_rate * m_hat[i] /
                                (std::sqrt(v_[name][i]) + epsilon_);
            }

            new_global_model.weights[name] = param - update_term;
        }

        new_global_model.version = global_model_.version + 1;
        global_model_ = new_global_model;

        return global_model_;
    }

    void set_global_model(const ModelParameters<T>& model) {
        global_model_ = model;
    }

private:
    FederatedConfig config_;
    double beta1_;
    double beta2_;
    double epsilon_;
    int timestep_;

    ModelParameters<T> global_model_;
    std::map<std::string, Tensor<T>> m_;
    std::map<std::string, Tensor<T>> v_;
};

} // namespace algorithms
} // namespace federated
} // namespace hala
