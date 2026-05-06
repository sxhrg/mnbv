#pragma once

#include "agent_base.hpp"
#include "environment.hpp"
#include <vector>
#include <memory>
#include <algorithm>
#include <random>

namespace hala {
namespace multi_agent {

// 自我对弈配置
struct SelfPlayConfig {
    int population_size;
    int num_opponents;
    float win_rate_threshold;
    int update_frequency;
    bool save_best_agents;

    SelfPlayConfig()
        : population_size(10), num_opponents(3),
          win_rate_threshold(0.55f), update_frequency(100),
          save_best_agents(true) {}
};

// 自我对弈训练器
class SelfPlayTrainer {
public:
    SelfPlayTrainer(const SelfPlayConfig& config,
                    std::shared_ptr<MultiAgentEnvironment> env)
        : config_(config), env_(env), episode_count_(0) {
        initializePopulation();
    }

    void train(int num_episodes) {
        for (int ep = 0; ep < num_episodes; ++ep) {
            // 选择对手
            auto opponents = selectOpponents();

            // 进行对弈
            auto results = playEpisode(opponents);

            // 更新智能体
            updateAgents(results);

            // 更新种群
            if (++episode_count_ % config_.update_frequency == 0) {
                updatePopulation();
            }
        }
    }

    std::shared_ptr<Agent> getBestAgent() const {
        if (population_.empty()) return nullptr;

        auto best = population_[0];
        float best_score = agent_scores_[0];

        for (size_t i = 1; i < population_.size(); ++i) {
            if (agent_scores_[i] > best_score) {
                best = population_[i];
                best_score = agent_scores_[i];
            }
        }

        return best;
    }

private:
    void initializePopulation() {
        population_.clear();
        agent_scores_.clear();

        for (int i = 0; i < config_.population_size; ++i) {
            // 创建智能体（需要具体实现）
            population_.push_back(nullptr);
            agent_scores_.push_back(0.0f);
        }
    }

    std::vector<std::shared_ptr<Agent>> selectOpponents() {
        std::vector<std::shared_ptr<Agent>> opponents;

        // 随机选择对手
        std::uniform_int_distribution<int> dist(0, config_.population_size - 1);
        for (int i = 0; i < config_.num_opponents; ++i) {
            int idx = dist(rng_);
            if (population_[idx]) {
                opponents.push_back(population_[idx]);
            }
        }

        return opponents;
    }

    struct EpisodeResult {
        std::vector<float> rewards;
        std::vector<bool> wins;
        int episode_length;
    };

    EpisodeResult playEpisode(const std::vector<std::shared_ptr<Agent>>& opponents) {
        EpisodeResult result;
        result.rewards.resize(opponents.size(), 0.0f);
        result.wins.resize(opponents.size(), false);
        result.episode_length = 0;

        auto state = env_->reset();

        while (!state.done && result.episode_length < 1000) {
            // 收集动作
            std::vector<Action> actions;
            for (size_t i = 0; i < opponents.size(); ++i) {
                actions.push_back(opponents[i]->selectAction(
                    state.agent_states[i].observation));
            }

            // 执行动作
            state = env_->step(actions);

            // 累积奖励
            for (size_t i = 0; i < opponents.size(); ++i) {
                result.rewards[i] += state.agent_states[i].reward;
            }

            result.episode_length++;
        }

        // 判断胜负
        float max_reward = *std::max_element(
            result.rewards.begin(), result.rewards.end());
        for (size_t i = 0; i < result.rewards.size(); ++i) {
            result.wins[i] = (result.rewards[i] >= max_reward);
        }

        return result;
    }

    void updateAgents(const EpisodeResult& result) {
        // 更新智能体分数
        for (size_t i = 0; i < result.rewards.size() && i < agent_scores_.size(); ++i) {
            agent_scores_[i] = 0.9f * agent_scores_[i] + 0.1f * result.rewards[i];
        }
    }

    void updatePopulation() {
        // 淘汰表现差的智能体
        std::vector<std::pair<float, int>> scores;
        for (size_t i = 0; i < agent_scores_.size(); ++i) {
            scores.push_back({agent_scores_[i], static_cast<int>(i)});
        }

        std::sort(scores.begin(), scores.end(),
            [](const auto& a, const auto& b) { return a.first > b.first; });

        // 保留前50%，替换后50%
        int keep_count = config_.population_size / 2;
        for (int i = keep_count; i < config_.population_size; ++i) {
            // 复制优秀智能体并添加变异
            int src_idx = scores[i % keep_count].second;
            population_[scores[i].second] = cloneAgent(population_[src_idx]);
        }
    }

    std::shared_ptr<Agent> cloneAgent(std::shared_ptr<Agent> agent) {
        // 克隆智能体（需要具体实现）
        return agent;
    }

    SelfPlayConfig config_;
    std::shared_ptr<MultiAgentEnvironment> env_;
    std::vector<std::shared_ptr<Agent>> population_;
    std::vector<float> agent_scores_;
    int episode_count_;
    std::mt19937 rng_{std::random_device{}()};
};

// 种群训练
class PopulationTrainer {
public:
    PopulationTrainer(int population_size, int num_generations)
        : population_size_(population_size),
          num_generations_(num_generations) {}

    void train() {
        initializePopulation();

        for (int gen = 0; gen < num_generations_; ++gen) {
            // 评估种群
            evaluatePopulation();

            // 选择
            auto selected = selection();

            // 交叉
            auto offspring = crossover(selected);

            // 变异
            mutate(offspring);

            // 更新种群
            updatePopulation(offspring);
        }
    }

    std::vector<std::shared_ptr<Agent>> getPopulation() const {
        return population_;
    }

private:
    void initializePopulation() {
        population_.clear();
        fitness_.clear();

        for (int i = 0; i < population_size_; ++i) {
            population_.push_back(nullptr);
            fitness_.push_back(0.0f);
        }
    }

    void evaluatePopulation() {
        for (size_t i = 0; i < population_.size(); ++i) {
            if (population_[i]) {
                fitness_[i] = evaluateAgent(population_[i]);
            }
        }
    }

    float evaluateAgent(std::shared_ptr<Agent> agent) {
        // 评估智能体性能
        return 0.0f;
    }

    std::vector<std::shared_ptr<Agent>> selection() {
        std::vector<std::shared_ptr<Agent>> selected;

        // 锦标赛选择
        int tournament_size = 3;
        for (int i = 0; i < population_size_ / 2; ++i) {
            std::vector<int> candidates;
            std::uniform_int_distribution<int> dist(0, population_size_ - 1);

            for (int j = 0; j < tournament_size; ++j) {
                candidates.push_back(dist(rng_));
            }

            int best_idx = candidates[0];
            for (int idx : candidates) {
                if (fitness_[idx] > fitness_[best_idx]) {
                    best_idx = idx;
                }
            }

            selected.push_back(population_[best_idx]);
        }

        return selected;
    }

    std::vector<std::shared_ptr<Agent>> crossover(
        const std::vector<std::shared_ptr<Agent>>& parents) {
        std::vector<std::shared_ptr<Agent>> offspring;

        for (size_t i = 0; i + 1 < parents.size(); i += 2) {
            // 交叉两个父代
            auto child1 = crossoverAgents(parents[i], parents[i + 1]);
            auto child2 = crossoverAgents(parents[i + 1], parents[i]);

            offspring.push_back(child1);
            offspring.push_back(child2);
        }

        return offspring;
    }

    std::shared_ptr<Agent> crossoverAgents(
        std::shared_ptr<Agent> parent1,
        std::shared_ptr<Agent> parent2) {
        // 交叉操作（需要具体实现）
        return parent1;
    }

    void mutate(std::vector<std::shared_ptr<Agent>>& agents) {
        float mutation_rate = 0.1f;
        std::uniform_real_distribution<float> dist(0.0f, 1.0f);

        for (auto& agent : agents) {
            if (dist(rng_) < mutation_rate) {
                mutateAgent(agent);
            }
        }
    }

    void mutateAgent(std::shared_ptr<Agent>& agent) {
        // 变异操作（需要具体实现）
    }

    void updatePopulation(const std::vector<std::shared_ptr<Agent>>& offspring) {
        // 精英保留
        int elite_count = population_size_ / 10;
        std::vector<std::pair<float, int>> sorted_fitness;

        for (size_t i = 0; i < fitness_.size(); ++i) {
            sorted_fitness.push_back({fitness_[i], static_cast<int>(i)});
        }

        std::sort(sorted_fitness.begin(), sorted_fitness.end(),
            [](const auto& a, const auto& b) { return a.first > b.first; });

        // 保留精英
        std::vector<std::shared_ptr<Agent>> new_population;
        for (int i = 0; i < elite_count; ++i) {
            new_population.push_back(population_[sorted_fitness[i].second]);
        }

        // 添加后代
        for (size_t i = 0; i < offspring.size() &&
             new_population.size() < static_cast<size_t>(population_size_); ++i) {
            new_population.push_back(offspring[i]);
        }

        population_ = new_population;
    }

    int population_size_;
    int num_generations_;
    std::vector<std::shared_ptr<Agent>> population_;
    std::vector<float> fitness_;
    std::mt19937 rng_{std::random_device{}()};
};

// Nash均衡求解器
class NashEquilibriumSolver {
public:
    NashEquilibriumSolver(int num_agents, int num_actions)
        : num_agents_(num_agents), num_actions_(num_actions) {
        initializePayoffMatrix();
    }

    // 计算Nash均衡
    std::vector<std::vector<float>> solve() {
        std::vector<std::vector<float>> strategies(num_agents_,
            std::vector<float>(num_actions_, 1.0f / num_agents_));

        // 迭代求解
        int max_iterations = 1000;
        float learning_rate = 0.01f;

        for (int iter = 0; iter < max_iterations; ++iter) {
            auto gradients = computeGradients(strategies);

            // 更新策略
            for (int i = 0; i < num_agents_; ++i) {
                for (int j = 0; j < num_actions_; ++j) {
                    strategies[i][j] += learning_rate * gradients[i][j];
                }

                // 归一化
                float sum = 0.0f;
                for (int j = 0; j < num_actions_; ++j) {
                    strategies[i][j] = std::max(0.0f, strategies[i][j]);
                    sum += strategies[i][j];
                }

                for (int j = 0; j < num_actions_; ++j) {
                    strategies[i][j] /= sum;
                }
            }

            // 检查收敛
            if (hasConverged(strategies, gradients)) {
                break;
            }
        }

        return strategies;
    }

    void setPayoff(int agent, const std::vector<int>& action_profile, float payoff) {
        // 设置收益矩阵
        int index = computeIndex(action_profile);
        if (agent >= 0 && agent < num_agents_ &&
            index >= 0 && index < static_cast<int>(payoff_matrix_[agent].size())) {
            payoff_matrix_[agent][index] = payoff;
        }
    }

private:
    void initializePayoffMatrix() {
        int total_profiles = 1;
        for (int i = 0; i < num_agents_; ++i) {
            total_profiles *= num_actions_;
        }

        payoff_matrix_.resize(num_agents_,
            std::vector<float>(total_profiles, 0.0f));
    }

    int computeIndex(const std::vector<int>& action_profile) {
        int index = 0;
        int multiplier = 1;

        for (int i = 0; i < num_agents_; ++i) {
            index += action_profile[i] * multiplier;
            multiplier *= num_actions_;
        }

        return index;
    }

    std::vector<std::vector<float>> computeGradients(
        const std::vector<std::vector<float>>& strategies) {

        std::vector<std::vector<float>> gradients(num_agents_,
            std::vector<float>(num_actions_, 0.0f));

        // 计算期望收益的梯度
        for (int i = 0; i < num_agents_; ++i) {
            for (int a = 0; a < num_actions_; ++a) {
                float expected_payoff = computeExpectedPayoff(i, a, strategies);
                gradients[i][a] = expected_payoff;
            }
        }

        return gradients;
    }

    float computeExpectedPayoff(int agent, int action,
                                const std::vector<std::vector<float>>& strategies) {
        float payoff = 0.0f;

        // 枚举所有可能的动作组合
        std::vector<int> action_profile(num_agents_, 0);
        action_profile[agent] = action;

        enumerateProfiles(0, agent, action_profile, strategies, payoff);

        return payoff;
    }

    void enumerateProfiles(int current_agent, int fixed_agent,
                          std::vector<int>& action_profile,
                          const std::vector<std::vector<float>>& strategies,
                          float& total_payoff) {
        if (current_agent == num_agents_) {
            // 计算该动作组合的概率和收益
            float prob = 1.0f;
            for (int i = 0; i < num_agents_; ++i) {
                if (i != fixed_agent) {
                    prob *= strategies[i][action_profile[i]];
                }
            }

            int index = computeIndex(action_profile);
            total_payoff += prob * payoff_matrix_[fixed_agent][index];
            return;
        }

        if (current_agent == fixed_agent) {
            enumerateProfiles(current_agent + 1, fixed_agent,
                            action_profile, strategies, total_payoff);
            return;
        }

        for (int a = 0; a < num_actions_; ++a) {
            action_profile[current_agent] = a;
            enumerateProfiles(current_agent + 1, fixed_agent,
                            action_profile, strategies, total_payoff);
        }
    }

    bool hasConverged(const std::vector<std::vector<float>>& strategies,
                     const std::vector<std::vector<float>>& gradients) {
        float max_gradient = 0.0f;

        for (int i = 0; i < num_agents_; ++i) {
            for (int j = 0; j < num_actions_; ++j) {
                max_gradient = std::max(max_gradient,
                    std::abs(gradients[i][j]));
            }
        }

        return max_gradient < 0.001f;
    }

    int num_agents_;
    int num_actions_;
    std::vector<std::vector<float>> payoff_matrix_;
};

} // namespace multi_agent
} // namespace hala
