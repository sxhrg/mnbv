#pragma once

#include "agent_base.hpp"
#include "environment.hpp"
#include "communication.hpp"
#include "coordination.hpp"
#include <vector>
#include <memory>
#include <string>

namespace hala {
namespace multi_agent {

// 多机器人协作场景
class MultiRobotEnvironment : public CooperativeEnvironment {
public:
    struct RobotState {
        std::vector<float> position;
        std::vector<float> velocity;
        std::vector<float> orientation;
        bool carrying_object;
    };

    MultiRobotEnvironment(const EnvironmentConfig& config)
        : CooperativeEnvironment(config) {
        robot_states_.resize(config.num_agents);
        target_position_ = {5.0f, 5.0f, 0.0f};
    }

    EnvironmentState reset() override {
        step_count_ = 0;
        EnvironmentState state;
        state.agent_states.resize(config_.num_agents);

        // 初始化机器人位置
        for (int i = 0; i < config_.num_agents; ++i) {
            robot_states_[i].position = {
                static_cast<float>(i), 0.0f, 0.0f
            };
            robot_states_[i].velocity = {0.0f, 0.0f, 0.0f};
            robot_states_[i].orientation = {0.0f, 0.0f, 0.0f};
            robot_states_[i].carrying_object = false;

            // 设置观察
            state.agent_states[i].observation.continuous_data = {
                robot_states_[i].position[0],
                robot_states_[i].position[1],
                robot_states_[i].position[2],
                target_position_[0],
                target_position_[1],
                target_position_[2]
            };
        }

        return state;
    }

    EnvironmentState step(const std::vector<Action>& actions) override {
        EnvironmentState state;
        state.agent_states.resize(config_.num_agents);

        // 更新机器人状态
        for (int i = 0; i < config_.num_agents; ++i) {
            if (i < static_cast<int>(actions.size())) {
                updateRobotState(i, actions[i]);
            }

            // 设置观察
            state.agent_states[i].observation.continuous_data = {
                robot_states_[i].position[0],
                robot_states_[i].position[1],
                robot_states_[i].position[2],
                target_position_[0],
                target_position_[1],
                target_position_[2]
            };
        }

        // 计算奖励
        auto rewards = computeRewards(state);
        for (int i = 0; i < config_.num_agents; ++i) {
            state.agent_states[i].reward = rewards[i];
        }

        state.done = isDone(state);
        step_count_++;

        return state;
    }

    std::vector<ObservationSpace> getObservationSpaces() const override {
        std::vector<ObservationSpace> spaces(config_.num_agents);
        for (auto& space : spaces) {
            space.type = ObservationType::CONTINUOUS;
            space.shape = {6};  // position + target
        }
        return spaces;
    }

    std::vector<ActionSpace> getActionSpaces() const override {
        std::vector<ActionSpace> spaces(config_.num_agents);
        for (auto& space : spaces) {
            space.type = ActionType::CONTINUOUS;
            space.shape = {3};  // velocity commands
            space.low = {-1.0f, -1.0f, -1.0f};
            space.high = {1.0f, 1.0f, 1.0f};
        }
        return spaces;
    }

    float computeTeamReward(const EnvironmentState& state) override {
        float total_distance = 0.0f;

        for (const auto& robot : robot_states_) {
            float dist = 0.0f;
            for (int i = 0; i < 3; ++i) {
                float diff = robot.position[i] - target_position_[i];
                dist += diff * diff;
            }
            total_distance += std::sqrt(dist);
        }

        return -total_distance / config_.num_agents;
    }

    std::vector<float> computeRewards(const EnvironmentState& state) override {
        float team_reward = computeTeamReward(state);
        return std::vector<float>(config_.num_agents, team_reward);
    }

    bool isDone(const EnvironmentState& state) override {
        if (step_count_ >= config_.max_steps) {
            return true;
        }

        // 检查是否所有机器人都到达目标
        for (const auto& robot : robot_states_) {
            float dist = 0.0f;
            for (int i = 0; i < 3; ++i) {
                float diff = robot.position[i] - target_position_[i];
                dist += diff * diff;
            }
            if (std::sqrt(dist) > 0.5f) {
                return false;
            }
        }

        return true;
    }

private:
    void updateRobotState(int robot_id, const Action& action) {
        if (action.continuous_action.size() >= 3) {
            for (int i = 0; i < 3; ++i) {
                robot_states_[robot_id].velocity[i] = action.continuous_action[i];
                robot_states_[robot_id].position[i] += 0.1f * action.continuous_action[i];
            }
        }
    }

    std::vector<RobotState> robot_states_;
    std::vector<float> target_position_;
};

// 交通控制场景
class TrafficControlEnvironment : public MultiAgentEnvironment {
public:
    struct VehicleState {
        std::vector<float> position;
        std::vector<float> velocity;
        int lane;
        float speed;
    };

    TrafficControlEnvironment(const EnvironmentConfig& config)
        : MultiAgentEnvironment(config) {
        vehicle_states_.resize(config.num_agents);
        num_lanes_ = 4;
        road_length_ = 100.0f;
    }

    EnvironmentState reset() override {
        step_count_ = 0;
        EnvironmentState state;
        state.agent_states.resize(config_.num_agents);

        std::uniform_real_distribution<float> pos_dist(0.0f, road_length_);
        std::uniform_int_distribution<int> lane_dist(0, num_lanes_ - 1);

        for (int i = 0; i < config_.num_agents; ++i) {
            vehicle_states_[i].position = {pos_dist(rng_), 0.0f};
            vehicle_states_[i].velocity = {1.0f, 0.0f};
            vehicle_states_[i].lane = lane_dist(rng_);
            vehicle_states_[i].speed = 1.0f;

            state.agent_states[i].observation.continuous_data =
                getVehicleObservation(i);
        }

        return state;
    }

    EnvironmentState step(const std::vector<Action>& actions) override {
        EnvironmentState state;
        state.agent_states.resize(config_.num_agents);

        // 更新车辆状态
        for (int i = 0; i < config_.num_agents; ++i) {
            if (i < static_cast<int>(actions.size())) {
                updateVehicleState(i, actions[i]);
            }

            state.agent_states[i].observation.continuous_data =
                getVehicleObservation(i);
        }

        // 计算奖励
        auto rewards = computeRewards(state);
        for (int i = 0; i < config_.num_agents; ++i) {
            state.agent_states[i].reward = rewards[i];
        }

        state.done = isDone(state);
        step_count_++;

        return state;
    }

    std::vector<ObservationSpace> getObservationSpaces() const override {
        std::vector<ObservationSpace> spaces(config_.num_agents);
        for (auto& space : spaces) {
            space.type = ObservationType::CONTINUOUS;
            space.shape = {10};  // position, velocity, nearby vehicles
        }
        return spaces;
    }

    std::vector<ActionSpace> getActionSpaces() const override {
        std::vector<ActionSpace> spaces(config_.num_agents);
        for (auto& space : spaces) {
            space.type = ActionType::DISCRETE;
            space.discrete_n = {5};  // accelerate, brake, left, right, maintain
        }
        return spaces;
    }

    std::vector<float> computeRewards(const EnvironmentState& state) override {
        std::vector<float> rewards(config_.num_agents, 0.0f);

        for (int i = 0; i < config_.num_agents; ++i) {
            // 速度奖励
            rewards[i] += vehicle_states_[i].speed * 0.1f;

            // 碰撞惩罚
            if (checkCollision(i)) {
                rewards[i] -= 10.0f;
            }

            // 平滑驾驶奖励
            rewards[i] -= 0.01f * std::abs(vehicle_states_[i].velocity[1]);
        }

        return rewards;
    }

    bool isDone(const EnvironmentState& state) override {
        return step_count_ >= config_.max_steps;
    }

private:
    std::vector<float> getVehicleObservation(int vehicle_id) {
        std::vector<float> obs;

        // 自身状态
        obs.push_back(vehicle_states_[vehicle_id].position[0]);
        obs.push_back(vehicle_states_[vehicle_id].position[1]);
        obs.push_back(vehicle_states_[vehicle_id].velocity[0]);
        obs.push_back(vehicle_states_[vehicle_id].velocity[1]);
        obs.push_back(static_cast<float>(vehicle_states_[vehicle_id].lane));

        // 附近车辆
        for (int i = 0; i < std::min(5, config_.num_agents); ++i) {
            if (i != vehicle_id && i < static_cast<int>(vehicle_states_.size())) {
                obs.push_back(vehicle_states_[i].position[0] -
                             vehicle_states_[vehicle_id].position[0]);
            } else {
                obs.push_back(100.0f);  // 远距离
            }
        }

        return obs;
    }

    void updateVehicleState(int vehicle_id, const Action& action) {
        if (action.discrete_action.empty()) return;

        int act = action.discrete_action[0];
        switch (act) {
            case 0:  // accelerate
                vehicle_states_[vehicle_id].speed += 0.1f;
                break;
            case 1:  // brake
                vehicle_states_[vehicle_id].speed -= 0.1f;
                break;
            case 2:  // left
                vehicle_states_[vehicle_id].lane =
                    std::max(0, vehicle_states_[vehicle_id].lane - 1);
                break;
            case 3:  // right
                vehicle_states_[vehicle_id].lane =
                    std::min(num_lanes_ - 1, vehicle_states_[vehicle_id].lane + 1);
                break;
            case 4:  // maintain
                break;
        }

        vehicle_states_[vehicle_id].speed =
            std::max(0.0f, std::min(2.0f, vehicle_states_[vehicle_id].speed));

        vehicle_states_[vehicle_id].position[0] +=
            vehicle_states_[vehicle_id].speed * 0.1f;

        if (vehicle_states_[vehicle_id].position[0] > road_length_) {
            vehicle_states_[vehicle_id].position[0] = 0.0f;
        }
    }

    bool checkCollision(int vehicle_id) {
        for (int i = 0; i < config_.num_agents; ++i) {
            if (i == vehicle_id) continue;

            if (vehicle_states_[i].lane == vehicle_states_[vehicle_id].lane) {
                float dist = std::abs(vehicle_states_[i].position[0] -
                                     vehicle_states_[vehicle_id].position[0]);
                if (dist < 1.0f) {
                    return true;
                }
            }
        }
        return false;
    }

    std::vector<VehicleState> vehicle_states_;
    int num_lanes_;
    float road_length_;
};

// 资源分配场景
class ResourceAllocationEnvironment : public MultiAgentEnvironment {
public:
    ResourceAllocationEnvironment(const EnvironmentConfig& config,
                                  int num_resources)
        : MultiAgentEnvironment(config), num_resources_(num_resources) {
        resource_values_.resize(num_resources);
        agent_allocations_.resize(config.num_agents);
    }

    EnvironmentState reset() override {
        step_count_ = 0;
        EnvironmentState state;
        state.agent_states.resize(config_.num_agents);

        // 随机初始化资源价值
        std::uniform_real_distribution<float> dist(1.0f, 10.0f);
        for (auto& val : resource_values_) {
            val = dist(rng_);
        }

        for (int i = 0; i < config_.num_agents; ++i) {
            agent_allocations_[i].clear();
            state.agent_states[i].observation.continuous_data =
                getAgentObservation(i);
        }

        return state;
    }

    EnvironmentState step(const std::vector<Action>& actions) override {
        EnvironmentState state;
        state.agent_states.resize(config_.num_agents);

        // 处理资源分配
        allocateResources(actions);

        for (int i = 0; i < config_.num_agents; ++i) {
            state.agent_states[i].observation.continuous_data =
                getAgentObservation(i);
        }

        auto rewards = computeRewards(state);
        for (int i = 0; i < config_.num_agents; ++i) {
            state.agent_states[i].reward = rewards[i];
        }

        state.done = isDone(state);
        step_count_++;

        return state;
    }

    std::vector<ObservationSpace> getObservationSpaces() const override {
        std::vector<ObservationSpace> spaces(config_.num_agents);
        for (auto& space : spaces) {
            space.type = ObservationType::CONTINUOUS;
            space.shape = {num_resources_ * 2};
        }
        return spaces;
    }

    std::vector<ActionSpace> getActionSpaces() const override {
        std::vector<ActionSpace> spaces(config_.num_agents);
        for (auto& space : spaces) {
            space.type = ActionType::DISCRETE;
            space.discrete_n = {num_resources_ + 1};  // +1 for no action
        }
        return spaces;
    }

    std::vector<float> computeRewards(const EnvironmentState& state) override {
        std::vector<float> rewards(config_.num_agents, 0.0f);

        for (int i = 0; i < config_.num_agents; ++i) {
            for (int res : agent_allocations_[i]) {
                rewards[i] += resource_values_[res];
            }
        }

        return rewards;
    }

    bool isDone(const EnvironmentState& state) override {
        return step_count_ >= config_.max_steps;
    }

private:
    std::vector<float> getAgentObservation(int agent_id) {
        std::vector<float> obs;

        // 资源价值
        for (float val : resource_values_) {
            obs.push_back(val);
        }

        // 资源可用性
        for (int i = 0; i < num_resources_; ++i) {
            bool allocated = false;
            for (const auto& alloc : agent_allocations_) {
                if (std::find(alloc.begin(), alloc.end(), i) != alloc.end()) {
                    allocated = true;
                    break;
                }
            }
            obs.push_back(allocated ? 0.0f : 1.0f);
        }

        return obs;
    }

    void allocateResources(const std::vector<Action>& actions) {
        std::vector<std::vector<int>> requests(num_resources_);

        // 收集请求
        for (int i = 0; i < config_.num_agents; ++i) {
            if (i < static_cast<int>(actions.size()) &&
                !actions[i].discrete_action.empty()) {
                int resource = actions[i].discrete_action[0];
                if (resource < num_resources_) {
                    requests[resource].push_back(i);
                }
            }
        }

        // 分配资源
        for (int i = 0; i < config_.num_agents; ++i) {
            agent_allocations_[i].clear();
        }

        for (int res = 0; res < num_resources_; ++res) {
            if (!requests[res].empty()) {
                // 随机选择一个请求者
                std::uniform_int_distribution<int> dist(0, requests[res].size() - 1);
                int winner = requests[res][dist(rng_)];
                agent_allocations_[winner].push_back(res);
            }
        }
    }

    int num_resources_;
    std::vector<float> resource_values_;
    std::vector<std::vector<int>> agent_allocations_;
};

} // namespace multi_agent
} // namespace hala
