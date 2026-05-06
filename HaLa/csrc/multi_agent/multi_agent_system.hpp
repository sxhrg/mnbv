#pragma once

#include "agent_base.hpp"
#include "environment.hpp"
#include "communication.hpp"
#include "coordination.hpp"
#include "maddpg.hpp"
#include "qmix.hpp"
#include "coma.hpp"
#include "competitive.hpp"
#include "applications.hpp"

#include <memory>
#include <vector>
#include <string>
#include <unordered_map>

namespace hala {
namespace multi_agent {

// 多智能体系统配置
struct MultiAgentSystemConfig {
    int num_agents;
    std::string algorithm;  // "maddpg", "qmix", "vdn", "coma", "maac"
    std::string coordination_type;  // "centralized", "decentralized", "hierarchical"
    bool enable_communication;
    std::string communication_type;  // "explicit", "implicit", "attention"
    EnvironmentConfig env_config;

    MultiAgentSystemConfig()
        : num_agents(2), algorithm("maddpg"),
          coordination_type("decentralized"),
          enable_communication(false),
          communication_type("explicit") {}
};

// 多智能体系统主类
class MultiAgentSystem {
public:
    MultiAgentSystem(const MultiAgentSystemConfig& config)
        : config_(config), episode_count_(0), total_steps_(0) {
        initialize();
    }

    // 训练
    void train(int num_episodes, int max_steps_per_episode = 1000) {
        for (int ep = 0; ep < num_episodes; ++ep) {
            auto state = env_->reset();
            float episode_reward = 0.0f;

            for (int step = 0; step < max_steps_per_episode; ++step) {
                // 选择动作
                std::vector<Action> actions;
                if (coordination_) {
                    actions = coordination_->coordinate(agents_, state);
                } else {
                    for (size_t i = 0; i < agents_.size(); ++i) {
                        actions.push_back(agents_[i]->selectAction(
                            state.agent_states[i].observation));
                    }
                }

                // 执行动作
                auto next_state = env_->step(actions);

                // 存储经验
                if (config_.algorithm == "maddpg" && maddpg_trainer_) {
                    MADDPGTransition transition;
                    for (const auto& agent_state : state.agent_states) {
                        transition.observations.push_back(agent_state.observation);
                    }
                    transition.actions = actions;
                    for (const auto& agent_state : next_state.agent_states) {
                        transition.rewards.push_back(agent_state.reward);
                        transition.next_observations.push_back(agent_state.observation);
                        transition.dones.push_back(agent_state.done);
                    }
                    maddpg_trainer_->addTransition(transition);
                }

                // 更新智能体
                for (size_t i = 0; i < agents_.size(); ++i) {
                    agents_[i]->update(next_state.agent_states[i]);
                    episode_reward += next_state.agent_states[i].reward;
                }

                state = next_state;
                total_steps_++;

                if (state.done) {
                    break;
                }
            }

            // 训练网络
            if (config_.algorithm == "maddpg" && maddpg_trainer_) {
                maddpg_trainer_->train(64);
            } else if ((config_.algorithm == "qmix" || config_.algorithm == "vdn") &&
                       qmix_trainer_) {
                // QMIX训练需要批量数据
            }

            episode_count_++;

            // 记录统计信息
            episode_rewards_.push_back(episode_reward);
        }
    }

    // 评估
    float evaluate(int num_episodes = 10) {
        float total_reward = 0.0f;

        for (int ep = 0; ep < num_episodes; ++ep) {
            auto state = env_->reset();
            float episode_reward = 0.0f;

            for (int step = 0; step < 1000; ++step) {
                std::vector<Action> actions;
                for (size_t i = 0; i < agents_.size(); ++i) {
                    actions.push_back(agents_[i]->selectAction(
                        state.agent_states[i].observation));
                }

                state = env_->step(actions);

                for (const auto& agent_state : state.agent_states) {
                    episode_reward += agent_state.reward;
                }

                if (state.done) {
                    break;
                }
            }

            total_reward += episode_reward;
        }

        return total_reward / num_episodes;
    }

    // 保存模型
    void save(const std::string& path) {
        for (size_t i = 0; i < agents_.size(); ++i) {
            agents_[i]->save(path + "/agent_" + std::to_string(i) + ".model");
        }
    }

    // 加载模型
    void load(const std::string& path) {
        for (size_t i = 0; i < agents_.size(); ++i) {
            agents_[i]->load(path + "/agent_" + std::to_string(i) + ".model");
        }
    }

    // 访问器
    std::vector<std::shared_ptr<Agent>> getAgents() const { return agents_; }
    std::shared_ptr<MultiAgentEnvironment> getEnvironment() const { return env_; }
    const std::vector<float>& getEpisodeRewards() const { return episode_rewards_; }
    int getEpisodeCount() const { return episode_count_; }
    int getTotalSteps() const { return total_steps_; }

private:
    void initialize() {
        // 创建环境
        createEnvironment();

        // 创建智能体
        createAgents();

        // 创建通信协议
        if (config_.enable_communication) {
            createCommunication();
        }

        // 创建协调机制
        createCoordination();

        // 创建训练器
        createTrainer();
    }

    void createEnvironment() {
        // 根据配置创建环境（这里使用默认环境）
        // 实际应用中应根据具体场景选择
        env_ = std::make_shared<MultiRobotEnvironment>(config_.env_config);
    }

    void createAgents() {
        if (config_.algorithm == "maddpg") {
            // MADDPG智能体将由训练器创建
        } else if (config_.algorithm == "qmix" || config_.algorithm == "vdn") {
            // QMIX智能体将由训练器创建
        } else if (config_.algorithm == "coma") {
            for (int i = 0; i < config_.num_agents; ++i) {
                agents_.push_back(std::make_shared<COMAAgent>(
                    i, "agent_" + std::to_string(i), 6, 3));
            }
        } else if (config_.algorithm == "maac") {
            for (int i = 0; i < config_.num_agents; ++i) {
                agents_.push_back(std::make_shared<MAACAgent>(
                    i, "agent_" + std::to_string(i), 6, 3));
            }
        }
    }

    void createCommunication() {
        if (config_.communication_type == "explicit") {
            communication_ = std::make_shared<ExplicitCommunication>(
                config_.num_agents, 64);
        } else if (config_.communication_type == "implicit") {
            communication_ = std::make_shared<ImplicitCommunication>(
                config_.num_agents, 64);
        }
    }

    void createCoordination() {
        if (config_.coordination_type == "centralized") {
            coordination_ = std::make_shared<CentralizedCoordination>(
                config_.num_agents);
        } else if (config_.coordination_type == "decentralized") {
            coordination_ = std::make_shared<DecentralizedCoordination>(
                config_.num_agents);
        } else if (config_.coordination_type == "hierarchical") {
            coordination_ = std::make_shared<HierarchicalCoordination>(
                config_.num_agents, 2);
        }
    }

    void createTrainer() {
        if (config_.algorithm == "maddpg") {
            maddpg_trainer_ = std::make_shared<MADDPGTrainer>(
                config_.num_agents, 6, 3);
            agents_ = maddpg_trainer_->getAgents();
        } else if (config_.algorithm == "qmix") {
            qmix_trainer_ = std::make_shared<QMIXTrainer>(
                config_.num_agents, 6, 3, 18, false);
            agents_ = qmix_trainer_->getAgents();
        } else if (config_.algorithm == "vdn") {
            qmix_trainer_ = std::make_shared<QMIXTrainer>(
                config_.num_agents, 6, 3, 18, true);
            agents_ = qmix_trainer_->getAgents();
        }
    }

    MultiAgentSystemConfig config_;
    std::shared_ptr<MultiAgentEnvironment> env_;
    std::vector<std::shared_ptr<Agent>> agents_;
    std::shared_ptr<CommunicationProtocol> communication_;
    std::shared_ptr<CoordinationMechanism> coordination_;

    // 训练器
    std::shared_ptr<MADDPGTrainer> maddpg_trainer_;
    std::shared_ptr<QMIXTrainer> qmix_trainer_;

    // 统计信息
    int episode_count_;
    int total_steps_;
    std::vector<float> episode_rewards_;
};

// 便捷函数
inline std::shared_ptr<MultiAgentSystem> createMultiAgentSystem(
    const std::string& algorithm,
    int num_agents,
    const std::string& coordination_type = "decentralized") {

    MultiAgentSystemConfig config;
    config.num_agents = num_agents;
    config.algorithm = algorithm;
    config.coordination_type = coordination_type;
    config.env_config.num_agents = num_agents;

    return std::make_shared<MultiAgentSystem>(config);
}

inline std::shared_ptr<MultiAgentSystem> createCooperativeSystem(
    int num_agents,
    const std::string& algorithm = "maddpg") {

    MultiAgentSystemConfig config;
    config.num_agents = num_agents;
    config.algorithm = algorithm;
    config.coordination_type = "decentralized";
    config.enable_communication = true;
    config.communication_type = "attention";
    config.env_config.num_agents = num_agents;
    config.env_config.reward_type = "team";

    return std::make_shared<MultiAgentSystem>(config);
}

inline std::shared_ptr<MultiAgentSystem> createCompetitiveSystem(
    int num_agents,
    const std::string& algorithm = "maddpg") {

    MultiAgentSystemConfig config;
    config.num_agents = num_agents;
    config.algorithm = algorithm;
    config.coordination_type = "decentralized";
    config.enable_communication = false;
    config.env_config.num_agents = num_agents;
    config.env_config.reward_type = "competitive";

    return std::make_shared<MultiAgentSystem>(config);
}

} // namespace multi_agent
} // namespace hala
