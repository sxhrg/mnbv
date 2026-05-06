#pragma once

#include "agent_base.hpp"
#include <vector>
#include <memory>
#include <random>
#include <deque>

namespace hala {
namespace multi_agent {

// 经验回放缓冲区
struct MADDPGTransition {
    std::vector<Observation> observations;
    std::vector<Action> actions;
    std::vector<float> rewards;
    std::vector<Observation> next_observations;
    std::vector<bool> dones;
};

class ReplayBuffer {
public:
    ReplayBuffer(size_t capacity) : capacity_(capacity) {}

    void add(const MADDPGTransition& transition) {
        if (buffer_.size() >= capacity_) {
            buffer_.pop_front();
        }
        buffer_.push_back(transition);
    }

    std::vector<MADDPGTransition> sample(size_t batch_size) {
        std::vector<MADDPGTransition> batch;
        std::uniform_int_distribution<size_t> dist(0, buffer_.size() - 1);

        for (size_t i = 0; i < batch_size && i < buffer_.size(); ++i) {
            batch.push_back(buffer_[dist(rng_)]);
        }

        return batch;
    }

    size_t size() const { return buffer_.size(); }
    bool empty() const { return buffer_.empty(); }

private:
    size_t capacity_;
    std::deque<MADDPGTransition> buffer_;
    std::mt19937 rng_{std::random_device{}()};
};

// Actor网络
class MADDPGActor {
public:
    MADDPGActor(int state_dim, int action_dim, int hidden_dim = 256)
        : state_dim_(state_dim), action_dim_(action_dim),
          hidden_dim_(hidden_dim) {
        initializeWeights();
    }

    std::vector<float> forward(const std::vector<float>& state) {
        // 简化的前向传播
        std::vector<float> hidden(hidden_dim_, 0.0f);

        // 第一层
        for (int i = 0; i < hidden_dim_; ++i) {
            for (int j = 0; j < state_dim_; ++j) {
                hidden[i] += state[j] * fc1_weights_[i * state_dim_ + j];
            }
            hidden[i] = relu(hidden[i] + fc1_bias_[i]);
        }

        // 第二层
        std::vector<float> action(action_dim_, 0.0f);
        for (int i = 0; i < action_dim_; ++i) {
            for (int j = 0; j < hidden_dim_; ++j) {
                action[i] += hidden[j] * fc2_weights_[i * hidden_dim_ + j];
            }
            action[i] = tanh(action[i] + fc2_bias_[i]);
        }

        return action;
    }

    void updateWeights(const std::vector<float>& gradients, float lr) {
        // 简化的权重更新
        for (size_t i = 0; i < fc2_weights_.size() && i < gradients.size(); ++i) {
            fc2_weights_[i] += lr * gradients[i];
        }
    }

private:
    void initializeWeights() {
        std::mt19937 rng(std::random_device{}());
        std::normal_distribution<float> dist(0.0f, 0.1f);

        fc1_weights_.resize(hidden_dim_ * state_dim_);
        fc1_bias_.resize(hidden_dim_);
        fc2_weights_.resize(action_dim_ * hidden_dim_);
        fc2_bias_.resize(action_dim_);

        for (auto& w : fc1_weights_) w = dist(rng);
        for (auto& b : fc1_bias_) b = dist(rng);
        for (auto& w : fc2_weights_) w = dist(rng);
        for (auto& b : fc2_bias_) b = dist(rng);
    }

    float relu(float x) { return std::max(0.0f, x); }
    float tanh(float x) { return std::tanh(x); }

    int state_dim_;
    int action_dim_;
    int hidden_dim_;

    std::vector<float> fc1_weights_;
    std::vector<float> fc1_bias_;
    std::vector<float> fc2_weights_;
    std::vector<float> fc2_bias_;
};

// Critic网络
class MADDPGCritic {
public:
    MADDPGCritic(int total_state_dim, int total_action_dim, int hidden_dim = 256)
        : total_state_dim_(total_state_dim),
          total_action_dim_(total_action_dim),
          hidden_dim_(hidden_dim) {
        initializeWeights();
    }

    float forward(const std::vector<float>& states,
                  const std::vector<float>& actions) {
        // 拼接状态和动作
        std::vector<float> input;
        input.insert(input.end(), states.begin(), states.end());
        input.insert(input.end(), actions.begin(), actions.end());

        // 第一层
        std::vector<float> hidden(hidden_dim_, 0.0f);
        int input_dim = total_state_dim_ + total_action_dim_;

        for (int i = 0; i < hidden_dim_; ++i) {
            for (int j = 0; j < input_dim; ++j) {
                hidden[i] += input[j] * fc1_weights_[i * input_dim + j];
            }
            hidden[i] = relu(hidden[i] + fc1_bias_[i]);
        }

        // 第二层
        float q_value = 0.0f;
        for (int j = 0; j < hidden_dim_; ++j) {
            q_value += hidden[j] * fc2_weights_[j];
        }
        q_value += fc2_bias_;

        return q_value;
    }

    void updateWeights(const std::vector<float>& gradients, float lr) {
        // 简化的权重更新
        for (size_t i = 0; i < fc2_weights_.size() && i < gradients.size(); ++i) {
            fc2_weights_[i] += lr * gradients[i];
        }
    }

private:
    void initializeWeights() {
        std::mt19937 rng(std::random_device());
        std::normal_distribution<float> dist(0.0f, 0.1f);

        int input_dim = total_state_dim_ + total_action_dim_;
        fc1_weights_.resize(hidden_dim_ * input_dim);
        fc1_bias_.resize(hidden_dim_);
        fc2_weights_.resize(hidden_dim_);
        fc2_bias_ = 0.0f;

        for (auto& w : fc1_weights_) w = dist(rng);
        for (auto& b : fc1_bias_) b = dist(rng);
        for (auto& w : fc2_weights_) w = dist(rng);
    }

    float relu(float x) { return std::max(0.0f, x); }

    int total_state_dim_;
    int total_action_dim_;
    int hidden_dim_;

    std::vector<float> fc1_weights_;
    std::vector<float> fc1_bias_;
    std::vector<float> fc2_weights_;
    float fc2_bias_;
};

// MADDPG智能体
class MADDPGAgent : public Agent {
public:
    MADDPGAgent(int id, const std::string& name,
                int state_dim, int action_dim,
                int total_state_dim, int total_action_dim)
        : Agent(id, name),
          state_dim_(state_dim),
          action_dim_(action_dim),
          actor_(state_dim, action_dim),
          critic_(total_state_dim, total_action_dim),
          target_actor_(state_dim, action_dim),
          target_critic_(total_state_dim, total_action_dim) {

        gamma_ = 0.95f;
        tau_ = 0.01f;
        actor_lr_ = 0.001f;
        critic_lr_ = 0.001f;
        noise_scale_ = 0.1f;
    }

    Action selectAction(const Observation& obs) override {
        auto state = obs.continuous_data;
        auto action_values = actor_.forward(state);

        // 添加探索噪声
        std::normal_distribution<float> noise(0.0f, noise_scale_);
        for (auto& val : action_values) {
            val += noise(rng_);
            val = std::max(-1.0f, std::min(1.0f, val));
        }

        Action action;
        action.continuous_action = action_values;
        return action;
    }

    void update(const AgentState& state) override {
        total_reward_ += state.reward;
        if (state.done) {
            episode_count_++;
        }
    }

    void updatePolicy(const std::vector<MADDPGTransition>& batch,
                     int agent_idx) {
        // 更新Critic
        updateCritic(batch, agent_idx);

        // 更新Actor
        updateActor(batch, agent_idx);

        // 软更新目标网络
        softUpdate();
    }

    ObservationSpace getObservationSpace() const override {
        ObservationSpace space;
        space.type = ObservationType::CONTINUOUS;
        space.shape = {state_dim_};
        return space;
    }

    ActionSpace getActionSpace() const override {
        ActionSpace space;
        space.type = ActionType::CONTINUOUS;
        space.shape = {action_dim_};
        space.low = std::vector<float>(action_dim_, -1.0f);
        space.high = std::vector<float>(action_dim_, 1.0f);
        return space;
    }

    void reset() override {
        total_reward_ = 0.0f;
    }

    float getCriticValue(const std::vector<float>& states,
                        const std::vector<float>& actions) {
        return critic_.forward(states, actions);
    }

private:
    void updateCritic(const std::vector<MADDPGTransition>& batch,
                     int agent_idx) {
        float total_loss = 0.0f;

        for (const auto& transition : batch) {
            // 计算目标Q值
            std::vector<float> next_states;
            std::vector<float> next_actions;

            for (const auto& obs : transition.next_observations) {
                next_states.insert(next_states.end(),
                    obs.continuous_data.begin(),
                    obs.continuous_data.end());
            }

            for (size_t i = 0; i < transition.next_observations.size(); ++i) {
                auto next_action = target_actor_.forward(
                    transition.next_observations[i].continuous_data);
                next_actions.insert(next_actions.end(),
                    next_action.begin(), next_action.end());
            }

            float target_q = transition.rewards[agent_idx];
            if (!transition.dones[agent_idx]) {
                target_q += gamma_ * target_critic_.forward(next_states, next_actions);
            }

            // 当前Q值
            std::vector<float> current_states;
            std::vector<float> current_actions;

            for (const auto& obs : transition.observations) {
                current_states.insert(current_states.end(),
                    obs.continuous_data.begin(),
                    obs.continuous_data.end());
            }

            for (const auto& action : transition.actions) {
                current_actions.insert(current_actions.end(),
                    action.continuous_action.begin(),
                    action.continuous_action.end());
            }

            float current_q = critic_.forward(current_states, current_actions);

            // TD误差
            float td_error = target_q - current_q;
            total_loss += td_error * td_error;

            // 更新Critic权重
            std::vector<float> gradients = {td_error};
            critic_.updateWeights(gradients, critic_lr_);
        }
    }

    void updateActor(const std::vector<MADDPGTransition>& batch,
                    int agent_idx) {
        for (const auto& transition : batch) {
            // 计算策略梯度
            auto state = transition.observations[agent_idx].continuous_data;
            auto action = actor_.forward(state);

            // 简化的梯度计算
            std::vector<float> gradients(action.size(), 0.01f);
            actor_.updateWeights(gradients, actor_lr_);
        }
    }

    void softUpdate() {
        // 软更新目标网络（简化版本）
        // target = tau * current + (1 - tau) * target
    }

    int state_dim_;
    int action_dim_;

    MADDPGActor actor_;
    MADDPGCritic critic_;
    MADDPGActor target_actor_;
    MADDPGCritic target_critic_;

    float gamma_;
    float tau_;
    float actor_lr_;
    float critic_lr_;
    float noise_scale_;

    std::mt19937 rng_{std::random_device{}()};
};

// MADDPG训练器
class MADDPGTrainer {
public:
    MADDPGTrainer(int num_agents, int state_dim, int action_dim,
                  size_t buffer_capacity = 100000)
        : num_agents_(num_agents),
          state_dim_(state_dim),
          action_dim_(action_dim),
          replay_buffer_(buffer_capacity) {

        int total_state_dim = num_agents * state_dim;
        int total_action_dim = num_agents * action_dim;

        for (int i = 0; i < num_agents; ++i) {
            agents_.push_back(std::make_shared<MADDPGAgent>(
                i, "agent_" + std::to_string(i),
                state_dim, action_dim,
                total_state_dim, total_action_dim));
        }
    }

    void addTransition(const MADDPGTransition& transition) {
        replay_buffer_.add(transition);
    }

    void train(size_t batch_size = 64) {
        if (replay_buffer_.size() < batch_size) {
            return;
        }

        auto batch = replay_buffer_.sample(batch_size);

        for (int i = 0; i < num_agents_; ++i) {
            auto agent = std::dynamic_pointer_cast<MADDPGAgent>(agents_[i]);
            if (agent) {
                agent->updatePolicy(batch, i);
            }
        }
    }

    std::vector<std::shared_ptr<Agent>> getAgents() { return agents_; }

private:
    int num_agents_;
    int state_dim_;
    int action_dim_;
    std::vector<std::shared_ptr<Agent>> agents_;
    ReplayBuffer replay_buffer_;
};

} // namespace multi_agent
} // namespace hala
