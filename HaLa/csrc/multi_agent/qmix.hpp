#pragma once

#include "agent_base.hpp"
#include <vector>
#include <memory>
#include <algorithm>
#include <cmath>

namespace hala {
namespace multi_agent {

// QMIX混合网络
class QMixingNetwork {
public:
    QMixingNetwork(int num_agents, int state_dim, int hidden_dim = 32)
        : num_agents_(num_agents), state_dim_(state_dim),
          hidden_dim_(hidden_dim) {
        initializeWeights();
    }

    float forward(const std::vector<float>& agent_q_values,
                  const std::vector<float>& state) {
        // 生成超网络权重
        auto w1 = generateWeights(state, num_agents_, hidden_dim_);
        auto b1 = generateBias(state, hidden_dim_);
        auto w2 = generateWeights(state, hidden_dim_, 1);
        auto b2 = generateBias(state, 1);

        // 第一层
        std::vector<float> hidden(hidden_dim_, 0.0f);
        for (int i = 0; i < hidden_dim_; ++i) {
            for (int j = 0; j < num_agents_; ++j) {
                hidden[i] += agent_q_values[j] * w1[i * num_agents_ + j];
            }
            hidden[i] = elu(hidden[i] + b1[i]);
        }

        // 第二层
        float q_total = 0.0f;
        for (int i = 0; i < hidden_dim_; ++i) {
            q_total += hidden[i] * w2[i];
        }
        q_total += b2[0];

        return q_total;
    }

private:
    void initializeWeights() {
        std::mt19937 rng(std::random_device{}());
        std::normal_distribution<float> dist(0.0f, 0.1f);

        // 超网络参数
        hyper_w1_.resize(state_dim_ * num_agents_ * hidden_dim_);
        hyper_b1_.resize(state_dim_ * hidden_dim_);
        hyper_w2_.resize(state_dim_ * hidden_dim_);
        hyper_b2_.resize(state_dim_);

        for (auto& w : hyper_w1_) w = dist(rng);
        for (auto& b : hyper_b1_) b = dist(rng);
        for (auto& w : hyper_w2_) w = dist(rng);
        for (auto& b : hyper_b2_) b = dist(rng);
    }

    std::vector<float> generateWeights(const std::vector<float>& state,
                                       int in_dim, int out_dim) {
        std::vector<float> weights(in_dim * out_dim, 0.0f);

        for (int i = 0; i < in_dim * out_dim; ++i) {
            for (size_t j = 0; j < state.size() && j < hyper_w1_.size(); ++j) {
                weights[i] += state[j] * hyper_w1_[i * state.size() + j];
            }
            weights[i] = std::abs(weights[i]);  // 确保权重非负
        }

        return weights;
    }

    std::vector<float> generateBias(const std::vector<float>& state,
                                    int dim) {
        std::vector<float> bias(dim, 0.0f);

        for (int i = 0; i < dim; ++i) {
            for (size_t j = 0; j < state.size() && j < hyper_b1_.size(); ++j) {
                bias[i] += state[j] * hyper_b1_[i * state.size() + j];
            }
        }

        return bias;
    }

    float elu(float x, float alpha = 1.0f) {
        return x >= 0 ? x : alpha * (std::exp(x) - 1);
    }

    int num_agents_;
    int state_dim_;
    int hidden_dim_;

    std::vector<float> hyper_w1_;
    std::vector<float> hyper_b1_;
    std::vector<float> hyper_w2_;
    std::vector<float> hyper_b2_;
};

// QMIX智能体
class QMIXAgent : public Agent {
public:
    QMIXAgent(int id, const std::string& name,
              int state_dim, int action_dim, int hidden_dim = 64)
        : Agent(id, name),
          state_dim_(state_dim),
          action_dim_(action_dim),
          hidden_dim_(hidden_dim) {
        initializeNetwork();
        epsilon_ = 1.0f;
        epsilon_decay_ = 0.995f;
        epsilon_min_ = 0.01f;
    }

    Action selectAction(const Observation& obs) override {
        Action action;

        // Epsilon-greedy策略
        std::uniform_real_distribution<float> dist(0.0f, 1.0f);
        if (dist(rng_) < epsilon_) {
            // 随机动作
            std::uniform_int_distribution<int> action_dist(0, action_dim_ - 1);
            action.discrete_action = {action_dist(rng_)};
        } else {
            // 贪心动作
            auto q_values = computeQValues(obs.continuous_data);
            int best_action = std::distance(q_values.begin(),
                std::max_element(q_values.begin(), q_values.end()));
            action.discrete_action = {best_action};
        }

        return action;
    }

    void update(const AgentState& state) override {
        total_reward_ += state.reward;
        if (state.done) {
            episode_count_++;
            epsilon_ = std::max(epsilon_min_, epsilon_ * epsilon_decay_);
        }
    }

    void reset() override {
        total_reward_ = 0.0f;
    }

    std::vector<float> computeQValues(const std::vector<float>& state) {
        // 简化的Q网络前向传播
        std::vector<float> hidden(hidden_dim_, 0.0f);

        for (int i = 0; i < hidden_dim_; ++i) {
            for (int j = 0; j < state_dim_; ++j) {
                if (j < static_cast<int>(state.size())) {
                    hidden[i] += state[j] * q_weights_[i * state_dim_ + j];
                }
            }
            hidden[i] = relu(hidden[i] + q_bias_[i]);
        }

        std::vector<float> q_values(action_dim_, 0.0f);
        for (int i = 0; i < action_dim_; ++i) {
            for (int j = 0; j < hidden_dim_; ++j) {
                q_values[i] += hidden[j] * q_out_weights_[i * hidden_dim_ + j];
            }
            q_values[i] += q_out_bias_[i];
        }

        return q_values;
    }

    ObservationSpace getObservationSpace() const override {
        ObservationSpace space;
        space.type = ObservationType::CONTINUOUS;
        space.shape = {state_dim_};
        return space;
    }

    ActionSpace getActionSpace() const override {
        ActionSpace space;
        space.type = ActionType::DISCRETE;
        space.discrete_n = {action_dim_};
        return space;
    }

    void updateWeights(const std::vector<float>& gradients, float lr) {
        for (size_t i = 0; i < q_out_weights_.size() && i < gradients.size(); ++i) {
            q_out_weights_[i] += lr * gradients[i];
        }
    }

private:
    void initializeNetwork() {
        std::mt19937 rng(std::random_device{}());
        std::normal_distribution<float> dist(0.0f, 0.1f);

        q_weights_.resize(hidden_dim_ * state_dim_);
        q_bias_.resize(hidden_dim_);
        q_out_weights_.resize(action_dim_ * hidden_dim_);
        q_out_bias_.resize(action_dim_);

        for (auto& w : q_weights_) w = dist(rng);
        for (auto& b : q_bias_) b = dist(rng);
        for (auto& w : q_out_weights_) w = dist(rng);
        for (auto& b : q_out_bias_) b = dist(rng);
    }

    float relu(float x) { return std::max(0.0f, x); }

    int state_dim_;
    int action_dim_;
    int hidden_dim_;
    float epsilon_;
    float epsilon_decay_;
    float epsilon_min_;

    std::vector<float> q_weights_;
    std::vector<float> q_bias_;
    std::vector<float> q_out_weights_;
    std::vector<float> q_out_bias_;

    std::mt19937 rng_{std::random_device{}()};
};

// VDN (Value Decomposition Network)
class VDNMixer {
public:
    VDNMixer(int num_agents) : num_agents_(num_agents) {}

    float forward(const std::vector<float>& agent_q_values) {
        float q_total = 0.0f;
        for (float q : agent_q_values) {
            q_total += q;
        }
        return q_total;
    }

private:
    int num_agents_;
};

// QMIX训练器
class QMIXTrainer {
public:
    QMIXTrainer(int num_agents, int state_dim, int action_dim,
                int global_state_dim, bool use_vdn = false)
        : num_agents_(num_agents),
          state_dim_(state_dim),
          action_dim_(action_dim),
          global_state_dim_(global_state_dim),
          use_vdn_(use_vdn),
          mixing_network_(num_agents, global_state_dim),
          vdn_mixer_(num_agents) {

        for (int i = 0; i < num_agents; ++i) {
            agents_.push_back(std::make_shared<QMIXAgent>(
                i, "agent_" + std::to_string(i),
                state_dim, action_dim));
        }

        gamma_ = 0.99f;
        learning_rate_ = 0.0005f;
    }

    void train(const std::vector<MADDPGTransition>& batch) {
        for (const auto& transition : batch) {
            // 计算每个智能体的Q值
            std::vector<float> agent_q_values;
            std::vector<float> next_agent_q_values;

            for (int i = 0; i < num_agents_; ++i) {
                auto agent = std::dynamic_pointer_cast<QMIXAgent>(agents_[i]);
                if (!agent) continue;

                auto q_vals = agent->computeQValues(
                    transition.observations[i].continuous_data);
                int action = transition.actions[i].discrete_action[0];
                agent_q_values.push_back(q_vals[action]);

                auto next_q_vals = agent->computeQValues(
                    transition.next_observations[i].continuous_data);
                float max_next_q = *std::max_element(
                    next_q_vals.begin(), next_q_vals.end());
                next_agent_q_values.push_back(max_next_q);
            }

            // 计算总Q值
            float q_total, target_q_total;

            if (use_vdn_) {
                q_total = vdn_mixer_.forward(agent_q_values);
                target_q_total = vdn_mixer_.forward(next_agent_q_values);
            } else {
                q_total = mixing_network_.forward(
                    agent_q_values, transition.observations[0].continuous_data);
                target_q_total = mixing_network_.forward(
                    next_agent_q_values,
                    transition.next_observations[0].continuous_data);
            }

            // 计算目标
            float team_reward = 0.0f;
            bool done = false;
            for (int i = 0; i < num_agents_; ++i) {
                team_reward += transition.rewards[i];
                done = done || transition.dones[i];
            }

            float target = team_reward;
            if (!done) {
                target += gamma_ * target_q_total;
            }

            // TD误差
            float td_error = target - q_total;

            // 更新每个智能体的网络
            for (int i = 0; i < num_agents_; ++i) {
                auto agent = std::dynamic_pointer_cast<QMIXAgent>(agents_[i]);
                if (agent) {
                    std::vector<float> gradients = {td_error};
                    agent->updateWeights(gradients, learning_rate_);
                }
            }
        }
    }

    std::vector<std::shared_ptr<Agent>> getAgents() { return agents_; }

private:
    int num_agents_;
    int state_dim_;
    int action_dim_;
    int global_state_dim_;
    bool use_vdn_;

    std::vector<std::shared_ptr<Agent>> agents_;
    QMixingNetwork mixing_network_;
    VDNMixer vdn_mixer_;

    float gamma_;
    float learning_rate_;
};

} // namespace multi_agent
} // namespace hala
