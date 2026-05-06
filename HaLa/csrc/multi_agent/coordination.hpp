#pragma once

#include "agent_base.hpp"
#include "environment.hpp"
#include "communication.hpp"
#include <vector>
#include <memory>
#include <algorithm>

namespace hala {
namespace multi_agent {

// 协调策略类型
enum class CoordinationType {
    CENTRALIZED,        // 中心化
    DECENTRALIZED,      // 去中心化
    HIERARCHICAL,       // 层次化
    MARKET_BASED,       // 市场机制
    CONSENSUS           // 共识机制
};

// 协调机制基类
class CoordinationMechanism {
public:
    virtual ~CoordinationMechanism() = default;

    virtual std::vector<Action> coordinate(
        const std::vector<std::shared_ptr<Agent>>& agents,
        const EnvironmentState& state) = 0;

    virtual void update(const EnvironmentState& state) {}
};

// 中心化协调
class CentralizedCoordination : public CoordinationMechanism {
public:
    CentralizedCoordination(int num_agents)
        : num_agents_(num_agents) {}

    std::vector<Action> coordinate(
        const std::vector<std::shared_ptr<Agent>>& agents,
        const EnvironmentState& state) override {

        // 收集所有观察
        std::vector<Observation> observations;
        for (const auto& agent_state : state.agent_states) {
            observations.push_back(agent_state.observation);
        }

        // 中心化决策
        auto joint_action = centralizedPolicy(observations);

        // 分配动作给各个智能体
        std::vector<Action> actions;
        for (size_t i = 0; i < agents.size(); ++i) {
            actions.push_back(joint_action[i]);
        }

        return actions;
    }

private:
    virtual std::vector<Action> centralizedPolicy(
        const std::vector<Observation>& observations) {
        // 默认实现：每个智能体独立决策
        std::vector<Action> actions;
        return actions;
    }

    int num_agents_;
};

// 去中心化协调
class DecentralizedCoordination : public CoordinationMechanism {
public:
    DecentralizedCoordination(int num_agents)
        : num_agents_(num_agents) {}

    std::vector<Action> coordinate(
        const std::vector<std::shared_ptr<Agent>>& agents,
        const EnvironmentState& state) override {

        std::vector<Action> actions;

        // 每个智能体独立决策
        for (size_t i = 0; i < agents.size(); ++i) {
            actions.push_back(agents[i]->selectAction(
                state.agent_states[i].observation));
        }

        return actions;
    }

private:
    int num_agents_;
};

// 层次化协调
class HierarchicalCoordination : public CoordinationMechanism {
public:
    HierarchicalCoordination(int num_agents, int num_levels)
        : num_agents_(num_agents), num_levels_(num_levels) {
        buildHierarchy();
    }

    std::vector<Action> coordinate(
        const std::vector<std::shared_ptr<Agent>>& agents,
        const EnvironmentState& state) override {

        std::vector<Action> actions(agents.size());

        // 从顶层到底层协调
        for (int level = num_levels_ - 1; level >= 0; --level) {
            coordinateLevel(level, agents, state, actions);
        }

        return actions;
    }

private:
    void buildHierarchy() {
        // 构建层次结构
        hierarchy_.resize(num_levels_);
        int agents_per_level = num_agents_;

        for (int level = 0; level < num_levels_; ++level) {
            hierarchy_[level].resize(agents_per_level);
            for (int i = 0; i < agents_per_level; ++i) {
                hierarchy_[level][i] = i;
            }
            agents_per_level = (agents_per_level + 1) / 2;
        }
    }

    void coordinateLevel(int level,
                        const std::vector<std::shared_ptr<Agent>>& agents,
                        const EnvironmentState& state,
                        std::vector<Action>& actions) {
        // 协调该层的智能体
        for (int agent_id : hierarchy_[level]) {
            if (agent_id < static_cast<int>(agents.size())) {
                actions[agent_id] = agents[agent_id]->selectAction(
                    state.agent_states[agent_id].observation);
            }
        }
    }

    int num_agents_;
    int num_levels_;
    std::vector<std::vector<int>> hierarchy_;
};

// 市场机制协调
class MarketBasedCoordination : public CoordinationMechanism {
public:
    MarketBasedCoordination(int num_agents, int num_tasks)
        : num_agents_(num_agents), num_tasks_(num_tasks) {
        task_prices_.resize(num_tasks_, 1.0f);
    }

    std::vector<Action> coordinate(
        const std::vector<std::shared_ptr<Agent>>& agents,
        const EnvironmentState& state) override {

        // 任务分配拍卖
        auto allocation = auctionTasks(agents, state);

        // 根据分配生成动作
        std::vector<Action> actions;
        for (size_t i = 0; i < agents.size(); ++i) {
            Action action;
            action.discrete_action = {allocation[i]};
            actions.push_back(action);
        }

        return actions;
    }

    void update(const EnvironmentState& state) override {
        // 更新任务价格
        updatePrices(state);
    }

private:
    std::vector<int> auctionTasks(
        const std::vector<std::shared_ptr<Agent>>& agents,
        const EnvironmentState& state) {

        std::vector<int> allocation(agents.size(), -1);
        std::vector<bool> task_assigned(num_tasks_, false);

        // 简单的贪心分配
        for (size_t i = 0; i < agents.size(); ++i) {
            int best_task = -1;
            float best_value = -1e9f;

            for (int j = 0; j < num_tasks_; ++j) {
                if (!task_assigned[j]) {
                    float value = computeValue(i, j, state);
                    if (value > best_value) {
                        best_value = value;
                        best_task = j;
                    }
                }
            }

            if (best_task >= 0) {
                allocation[i] = best_task;
                task_assigned[best_task] = true;
            }
        }

        return allocation;
    }

    float computeValue(int agent_id, int task_id,
                      const EnvironmentState& state) {
        // 计算智能体对任务的价值评估
        return 1.0f / task_prices_[task_id];
    }

    void updatePrices(const EnvironmentState& state) {
        // 根据供需更新价格
        for (int i = 0; i < num_tasks_; ++i) {
            task_prices_[i] *= 0.99f;  // 价格衰减
        }
    }

    int num_agents_;
    int num_tasks_;
    std::vector<float> task_prices_;
};

// 共识机制协调
class ConsensusCoordination : public CoordinationMechanism {
public:
    ConsensusCoordination(int num_agents, int max_iterations = 10)
        : num_agents_(num_agents), max_iterations_(max_iterations) {}

    std::vector<Action> coordinate(
        const std::vector<std::shared_ptr<Agent>>& agents,
        const EnvironmentState& state) override {

        // 初始化每个智能体的提议
        std::vector<Action> proposals(agents.size());
        for (size_t i = 0; i < agents.size(); ++i) {
            proposals[i] = agents[i]->selectAction(
                state.agent_states[i].observation);
        }

        // 迭代达成共识
        for (int iter = 0; iter < max_iterations_; ++iter) {
            proposals = consensusIteration(proposals, agents, state);

            if (hasConverged(proposals)) {
                break;
            }
        }

        return proposals;
    }

private:
    std::vector<Action> consensusIteration(
        const std::vector<Action>& current_proposals,
        const std::vector<std::shared_ptr<Agent>>& agents,
        const EnvironmentState& state) {

        std::vector<Action> new_proposals = current_proposals;

        // 每个智能体根据邻居的提议更新自己的提议
        for (size_t i = 0; i < agents.size(); ++i) {
            Action avg_action;

            // 计算邻居动作的平均值
            int num_neighbors = 0;
            for (size_t j = 0; j < agents.size(); ++j) {
                if (i != j) {
                    if (avg_action.continuous_action.empty()) {
                        avg_action.continuous_action =
                            current_proposals[j].continuous_action;
                    } else {
                        for (size_t k = 0; k < avg_action.continuous_action.size(); ++k) {
                            avg_action.continuous_action[k] +=
                                current_proposals[j].continuous_action[k];
                        }
                    }
                    num_neighbors++;
                }
            }

            if (num_neighbors > 0) {
                for (auto& val : avg_action.continuous_action) {
                    val /= num_neighbors;
                }
            }

            // 更新提议（加权平均）
            float alpha = 0.5f;
            for (size_t k = 0; k < new_proposals[i].continuous_action.size(); ++k) {
                new_proposals[i].continuous_action[k] =
                    alpha * current_proposals[i].continuous_action[k] +
                    (1 - alpha) * avg_action.continuous_action[k];
            }
        }

        return new_proposals;
    }

    bool hasConverged(const std::vector<Action>& proposals) {
        // 检查是否收敛
        if (proposals.size() < 2) return true;

        float max_diff = 0.0f;
        for (size_t i = 1; i < proposals.size(); ++i) {
            for (size_t k = 0; k < proposals[i].continuous_action.size(); ++k) {
                float diff = std::abs(proposals[i].continuous_action[k] -
                                     proposals[0].continuous_action[k]);
                max_diff = std::max(max_diff, diff);
            }
        }

        return max_diff < 0.01f;
    }

    int num_agents_;
    int max_iterations_;
};

} // namespace multi_agent
} // namespace hala
