#pragma once

#include "agent_base.hpp"
#include <vector>
#include <memory>
#include <algorithm>

namespace hala {
namespace multi_agent {

// COMA (Counterfactual Multi-Agent Policy Gradients)
class COMAAgent : public Agent {
public:
    COMAAgent(int id, const std::string& name,
              int state_dim, int action_dim, int hidden_dim = 128)
        : Agent(id, name),
          state_dim_(state_dim),
          action_dim_(action_dim),
          hidden_dim_(hidden_dim) {
        initializeNetworks();
    }

    Action selectAction(const Observation& obs) override {
        auto action_probs = computePolicy(obs.continuous_data);

        // 根据概率采样动作
        std::discrete_distribution<int> dist(
            action_probs.begin(), action_probs.end());
        int action = dist(rng_);

        Action result;
        result.discrete_action = {action};
        return result;
    }

    void update(const AgentState& state) override {
        total_reward_ += state.reward;
        if (state.done) {
            episode_count_++;
        }
    }

    void reset() override {
        total_reward_ = 0.0f;
    }

    std::vector<float> computePolicy(const std::vector<float>& state) {
        // Actor网络前向传播
        std::vector<float> hidden(hidden_dim_, 0.0f);

        for (int i = 0; i < hidden_dim_; ++i) {
            for (int j = 0; j < state_dim_; ++j) {
                if (j < static_cast<int>(state.size())) {
                    hidden[i] += state[j] * actor_weights_[i * state_dim_ + j];
                }
            }
            hidden[i] = relu(hidden[i] + actor_bias_[i]);
        }

        std::vector<float> logits(action_dim_, 0.0f);
        for (int i = 0; i < action_dim_; ++i) {
            for (int j = 0; j < hidden_dim_; ++j) {
                logits[i] += hidden[j] * actor_out_weights_[i * hidden_dim_ + j];
            }
            logits[i] += actor_out_bias_[i];
        }

        return softmax(logits);
    }

    float computeCriticValue(const std::vector<float>& global_state,
                            const std::vector<int>& joint_action) {
        // Critic网络前向传播
        std::vector<float> input = global_state;
        for (int a : joint_action) {
            input.push_back(static_cast<float>(a));
        }

        std::vector<float> hidden(hidden_dim_, 0.0f);
        for (int i = 0; i < hidden_dim_; ++i) {
            for (size_t j = 0; j < input.size(); ++j) {
                if (i * input.size() + j < critic_weights_.size()) {
                    hidden[i] += input[j] * critic_weights_[i * input.size() + j];
                }
            }
            hidden[i] = relu(hidden[i] + critic_bias_[i]);
        }

        float value = 0.0f;
        for (int j = 0; j < hidden_dim_; ++j) {
            value += hidden[j] * critic_out_weights_[j];
        }
        value += critic_out_bias_;

        return value;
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

    void updateActor(const std::vector<float>& gradients, float lr) {
        for (size_t i = 0; i < actor_out_weights_.size() && i < gradients.size(); ++i) {
            actor_out_weights_[i] += lr * gradients[i];
        }
    }

    void updateCritic(const std::vector<float>& gradients, float lr) {
        for (size_t i = 0; i < critic_out_weights_.size() && i < gradients.size(); ++i) {
            critic_out_weights_[i] += lr * gradients[i];
        }
    }

private:
    void initializeNetworks() {
        std::mt19937 rng(std::random_device{}());
        std::normal_distribution<float> dist(0.0f, 0.1f);

        // Actor网络
        actor_weights_.resize(hidden_dim_ * state_dim_);
        actor_bias_.resize(hidden_dim_);
        actor_out_weights_.resize(action_dim_ * hidden_dim_);
        actor_out_bias_.resize(action_dim_);

        for (auto& w : actor_weights_) w = dist(rng);
        for (auto& b : actor_bias_) b = dist(rng);
        for (auto& w : actor_out_weights_) w = dist(rng);
        for (auto& b : actor_out_bias_) b = dist(rng);

        // Critic网络
        int critic_input_dim = state_dim_ + action_dim_;
        critic_weights_.resize(hidden_dim_ * critic_input_dim);
        critic_bias_.resize(hidden_dim_);
        critic_out_weights_.resize(hidden_dim_);
        critic_out_bias_ = 0.0f;

        for (auto& w : critic_weights_) w = dist(rng);
        for (auto& b : critic_bias_) b = dist(rng);
        for (auto& w : critic_out_weights_) w = dist(rng);
    }

    std::vector<float> softmax(const std::vector<float>& logits) {
        std::vector<float> probs(logits.size());
        float max_logit = *std::max_element(logits.begin(), logits.end());
        float sum = 0.0f;

        for (size_t i = 0; i < logits.size(); ++i) {
            probs[i] = std::exp(logits[i] - max_logit);
            sum += probs[i];
        }

        for (auto& p : probs) {
            p /= sum;
        }

        return probs;
    }

    float relu(float x) { return std::max(0.0f, x); }

    int state_dim_;
    int action_dim_;
    int hidden_dim_;

    std::vector<float> actor_weights_;
    std::vector<float> actor_bias_;
    std::vector<float> actor_out_weights_;
    std::vector<float> actor_out_bias_;

    std::vector<float> critic_weights_;
    std::vector<float> critic_bias_;
    std::vector<float> critic_out_weights_;
    float critic_out_bias_;

    std::mt19937 rng_{std::random_device{}()};
};

// COMA训练器
class COMATrainer {
public:
    COMATrainer(int num_agents, int state_dim, int action_dim,
                int global_state_dim)
        : num_agents_(num_agents),
          state_dim_(state_dim),
          action_dim_(action_dim),
          global_state_dim_(global_state_dim) {

        for (int i = 0; i < num_agents; ++i) {
            agents_.push_back(std::make_shared<COMAAgent>(
                i, "agent_" + std::to_string(i),
                state_dim, action_dim));
        }

        gamma_ = 0.99f;
        actor_lr_ = 0.001f;
        critic_lr_ = 0.001f;
    }

    void train(const std::vector<MADDPGTransition>& batch) {
        for (const auto& transition : batch) {
            trainOnTransition(transition);
        }
    }

    std::vector<std::shared_ptr<Agent>> getAgents() { return agents_; }

private:
    void trainOnTransition(const MADDPGTransition& transition) {
        // 提取联合动作
        std::vector<int> joint_action;
        for (const auto& action : transition.actions) {
            joint_action.push_back(action.discrete_action[0]);
        }

        // 计算团队奖励
        float team_reward = 0.0f;
        for (float r : transition.rewards) {
            team_reward += r;
        }

        // 全局状态
        std::vector<float> global_state;
        for (const auto& obs : transition.observations) {
            global_state.insert(global_state.end(),
                obs.continuous_data.begin(),
                obs.continuous_data.end());
        }

        std::vector<float> next_global_state;
        for (const auto& obs : transition.next_observations) {
            next_global_state.insert(next_global_state.end(),
                obs.continuous_data.begin(),
                obs.continuous_data.end());
        }

        // 更新每个智能体
        for (int i = 0; i < num_agents_; ++i) {
            auto agent = std::dynamic_pointer_cast<COMAAgent>(agents_[i]);
            if (!agent) continue;

            // 计算反事实基线
            float advantage = computeCounterfactualAdvantage(
                agent, i, global_state, joint_action, team_reward);

            // 更新Actor
            std::vector<float> actor_gradients = {advantage};
            agent->updateActor(actor_gradients, actor_lr_);

            // 更新Critic
            float current_value = agent->computeCriticValue(
                global_state, joint_action);

            // 计算下一个状态的值
            std::vector<int> next_joint_action;
            for (int j = 0; j < num_agents_; ++j) {
                auto next_agent = std::dynamic_pointer_cast<COMAAgent>(agents_[j]);
                if (next_agent) {
                    auto policy = next_agent->computePolicy(
                        transition.next_observations[j].continuous_data);
                    int best_action = std::distance(policy.begin(),
                        std::max_element(policy.begin(), policy.end()));
                    next_joint_action.push_back(best_action);
                }
            }

            float next_value = 0.0f;
            bool done = transition.dones[i];
            if (!done) {
                next_value = agent->computeCriticValue(
                    next_global_state, next_joint_action);
            }

            float target = team_reward + gamma_ * next_value;
            float td_error = target - current_value;

            std::vector<float> critic_gradients = {td_error};
            agent->updateCritic(critic_gradients, critic_lr_);
        }
    }

    float computeCounterfactualAdvantage(
        std::shared_ptr<COMAAgent> agent,
        int agent_idx,
        const std::vector<float>& global_state,
        const std::vector<int>& joint_action,
        float team_reward) {

        // 计算实际Q值
        float q_actual = agent->computeCriticValue(global_state, joint_action);

        // 计算反事实基线
        float baseline = 0.0f;
        auto policy = agent->computePolicy(
            std::vector<float>(global_state.begin() + agent_idx * state_dim_,
                             global_state.begin() + (agent_idx + 1) * state_dim_));

        for (int a = 0; a < action_dim_; ++a) {
            std::vector<int> counterfactual_action = joint_action;
            counterfactual_action[agent_idx] = a;

            float q_counterfactual = agent->computeCriticValue(
                global_state, counterfactual_action);

            baseline += policy[a] * q_counterfactual;
        }

        return q_actual - baseline;
    }

    int num_agents_;
    int state_dim_;
    int action_dim_;
    int global_state_dim_;

    std::vector<std::shared_ptr<Agent>> agents_;

    float gamma_;
    float actor_lr_;
    float critic_lr_;
};

// MAAC (Multi-Agent Actor-Critic with Attention)
class MAACAgent : public Agent {
public:
    MAACAgent(int id, const std::string& name,
              int state_dim, int action_dim, int hidden_dim = 128)
        : Agent(id, name),
          state_dim_(state_dim),
          action_dim_(action_dim),
          hidden_dim_(hidden_dim) {
        initializeNetworks();
    }

    Action selectAction(const Observation& obs) override {
        auto action_values = computePolicy(obs.continuous_data);

        // 添加探索噪声
        std::normal_distribution<float> noise(0.0f, 0.1f);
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

    void reset() override {
        total_reward_ = 0.0f;
    }

    std::vector<float> computePolicy(const std::vector<float>& state) {
        std::vector<float> hidden(hidden_dim_, 0.0f);

        for (int i = 0; i < hidden_dim_; ++i) {
            for (int j = 0; j < state_dim_; ++j) {
                if (j < static_cast<int>(state.size())) {
                    hidden[i] += state[j] * actor_weights_[i * state_dim_ + j];
                }
            }
            hidden[i] = relu(hidden[i] + actor_bias_[i]);
        }

        std::vector<float> action(action_dim_, 0.0f);
        for (int i = 0; i < action_dim_; ++i) {
            for (int j = 0; j < hidden_dim_; ++j) {
                action[i] += hidden[j] * actor_out_weights_[i * hidden_dim_ + j];
            }
            action[i] = std::tanh(action[i] + actor_out_bias_[i]);
        }

        return action;
    }

    float computeCriticValue(const std::vector<float>& state,
                            const std::vector<float>& action,
                            const std::vector<std::vector<float>>& other_states,
                            const std::vector<std::vector<float>>& other_actions) {
        // 使用注意力机制聚合其他智能体的信息
        auto attended_info = computeAttention(state, other_states, other_actions);

        // 拼接状态、动作和注意力信息
        std::vector<float> input = state;
        input.insert(input.end(), action.begin(), action.end());
        input.insert(input.end(), attended_info.begin(), attended_info.end());

        // Critic前向传播
        std::vector<float> hidden(hidden_dim_, 0.0f);
        for (int i = 0; i < hidden_dim_ && i * input.size() < critic_weights_.size(); ++i) {
            for (size_t j = 0; j < input.size(); ++j) {
                hidden[i] += input[j] * critic_weights_[i * input.size() + j];
            }
            hidden[i] = relu(hidden[i] + critic_bias_[i]);
        }

        float value = 0.0f;
        for (int j = 0; j < hidden_dim_; ++j) {
            value += hidden[j] * critic_out_weights_[j];
        }
        value += critic_out_bias_;

        return value;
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
        return space;
    }

private:
    void initializeNetworks() {
        std::mt19937 rng(std::random_device{}());
        std::normal_distribution<float> dist(0.0f, 0.1f);

        actor_weights_.resize(hidden_dim_ * state_dim_);
        actor_bias_.resize(hidden_dim_);
        actor_out_weights_.resize(action_dim_ * hidden_dim_);
        actor_out_bias_.resize(action_dim_);

        for (auto& w : actor_weights_) w = dist(rng);
        for (auto& b : actor_bias_) b = dist(rng);
        for (auto& w : actor_out_weights_) w = dist(rng);
        for (auto& b : actor_out_bias_) b = dist(rng);

        int critic_input_dim = state_dim_ + action_dim_ + hidden_dim_;
        critic_weights_.resize(hidden_dim_ * critic_input_dim);
        critic_bias_.resize(hidden_dim_);
        critic_out_weights_.resize(hidden_dim_);
        critic_out_bias_ = 0.0f;

        for (auto& w : critic_weights_) w = dist(rng);
        for (auto& b : critic_bias_) b = dist(rng);
        for (auto& w : critic_out_weights_) w = dist(rng);
    }

    std::vector<float> computeAttention(
        const std::vector<float>& state,
        const std::vector<std::vector<float>>& other_states,
        const std::vector<std::vector<float>>& other_actions) {

        std::vector<float> attended(hidden_dim_, 0.0f);

        if (other_states.empty()) {
            return attended;
        }

        // 简化的注意力机制
        for (const auto& other_state : other_states) {
            for (size_t i = 0; i < attended.size() && i < other_state.size(); ++i) {
                attended[i] += other_state[i] / other_states.size();
            }
        }

        return attended;
    }

    float relu(float x) { return std::max(0.0f, x); }

    int state_dim_;
    int action_dim_;
    int hidden_dim_;

    std::vector<float> actor_weights_;
    std::vector<float> actor_bias_;
    std::vector<float> actor_out_weights_;
    std::vector<float> actor_out_bias_;

    std::vector<float> critic_weights_;
    std::vector<float> critic_bias_;
    std::vector<float> critic_out_weights_;
    float critic_out_bias_;

    std::mt19937 rng_{std::random_device{}()};
};

} // namespace multi_agent
} // namespace hala
