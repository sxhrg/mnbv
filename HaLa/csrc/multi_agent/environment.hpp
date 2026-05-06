#pragma once

#include "agent_base.hpp"
#include <vector>
#include <memory>
#include <random>

namespace hala {
namespace multi_agent {

// 环境状态
struct EnvironmentState {
    std::vector<AgentState> agent_states;
    std::vector<std::vector<float>> global_state;
    int step_count;
    bool done;
    std::unordered_map<std::string, float> info;

    EnvironmentState() : step_count(0), done(false) {}
};

// 环境配置
struct EnvironmentConfig {
    int num_agents;
    int max_steps;
    float reward_scale;
    bool enable_communication;
    bool enable_rendering;
    std::string reward_type;  // "individual", "team", "competitive"

    EnvironmentConfig()
        : num_agents(2), max_steps(1000), reward_scale(1.0f),
          enable_communication(false), enable_rendering(false),
          reward_type("individual") {}
};

// 多智能体环境基类
class MultiAgentEnvironment {
public:
    MultiAgentEnvironment(const EnvironmentConfig& config)
        : config_(config), step_count_(0), episode_count_(0) {
        rng_.seed(std::random_device{}());
    }

    virtual ~MultiAgentEnvironment() = default;

    // 核心接口
    virtual EnvironmentState reset() = 0;
    virtual EnvironmentState step(const std::vector<Action>& actions) = 0;
    virtual void render() {}
    virtual void close() {}

    // 观察和动作空间
    virtual std::vector<ObservationSpace> getObservationSpaces() const = 0;
    virtual std::vector<ActionSpace> getActionSpaces() const = 0;

    // 奖励计算
    virtual std::vector<float> computeRewards(const EnvironmentState& state) = 0;
    virtual bool isDone(const EnvironmentState& state) = 0;

    // 访问器
    int getNumAgents() const { return config_.num_agents; }
    int getStepCount() const { return step_count_; }
    int getEpisodeCount() const { return episode_count_; }
    const EnvironmentConfig& getConfig() const { return config_; }

    // 随机数生成器
    std::mt19937& getRNG() { return rng_; }

protected:
    EnvironmentConfig config_;
    int step_count_;
    int episode_count_;
    std::mt19937 rng_;
};

// 协作环境
class CooperativeEnvironment : public MultiAgentEnvironment {
public:
    CooperativeEnvironment(const EnvironmentConfig& config)
        : MultiAgentEnvironment(config) {}

    virtual float computeTeamReward(const EnvironmentState& state) = 0;

    std::vector<float> computeRewards(const EnvironmentState& state) override {
        float team_reward = computeTeamReward(state);
        return std::vector<float>(config_.num_agents, team_reward);
    }
};

// 竞争环境
class CompetitiveEnvironment : public MultiAgentEnvironment {
public:
    CompetitiveEnvironment(const EnvironmentConfig& config)
        : MultiAgentEnvironment(config) {}

    virtual std::vector<float> computeCompetitiveRewards(const EnvironmentState& state) = 0;

    std::vector<float> computeRewards(const EnvironmentState& state) override {
        return computeCompetitiveRewards(state);
    }
};

// 混合环境（协作+竞争）
class MixedEnvironment : public MultiAgentEnvironment {
public:
    MixedEnvironment(const EnvironmentConfig& config)
        : MultiAgentEnvironment(config) {}

    virtual std::vector<float> computeTeamRewards(const EnvironmentState& state) = 0;
    virtual std::vector<float> computeCompetitionRewards(const EnvironmentState& state) = 0;

    std::vector<float> computeRewards(const EnvironmentState& state) override {
        auto team_rewards = computeTeamRewards(state);
        auto comp_rewards = computeCompetitionRewards(state);

        std::vector<float> total_rewards(config_.num_agents);
        for (int i = 0; i < config_.num_agents; ++i) {
            total_rewards[i] = team_rewards[i] + comp_rewards[i];
        }
        return total_rewards;
    }
};

} // namespace multi_agent
} // namespace hala
