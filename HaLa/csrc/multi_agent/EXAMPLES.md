# Multi-Agent System Examples

## Example 1: Multi-Robot Coordination

```cpp
#include "multi_agent/multi_agent_system.hpp"

using namespace hala::multi_agent;

int main() {
    // 创建多机器人环境
    EnvironmentConfig config;
    config.num_agents = 5;
    config.max_steps = 500;
    config.reward_type = "team";

    auto env = std::make_shared<MultiRobotEnvironment>(config);

    // 创建MADDPG系统
    MultiAgentSystemConfig sys_config;
    sys_config.num_agents = 5;
    sys_config.algorithm = "maddpg";
    sys_config.coordination_type = "hierarchical";
    sys_config.enable_communication = true;
    sys_config.communication_type = "attention";

    auto system = std::make_shared<MultiAgentSystem>(sys_config);

    // 训练
    system->train(1000, 500);

    // 评估
    float avg_reward = system->evaluate(20);
    std::cout << "Average reward: " << avg_reward << std::endl;

    // 保存模型
    system->save("models/multi_robot");

    return 0;
}
```

## Example 2: Traffic Control

```cpp
#include "multi_agent/applications.hpp"

int main() {
    // 创建交通控制环境
    EnvironmentConfig config;
    config.num_agents = 10;  // 10辆车
    config.max_steps = 1000;

    auto env = std::make_shared<TrafficControlEnvironment>(config);

    // 使用QMIX算法
    auto system = createMultiAgentSystem("qmix", 10, "centralized");

    // 训练
    system->train(500, 1000);

    // 评估
    float avg_reward = system->evaluate(10);
    std::cout << "Traffic efficiency: " << avg_reward << std::endl;

    return 0;
}
```

## Example 3: Resource Allocation

```cpp
#include "multi_agent/applications.hpp"

int main() {
    // 创建资源分配环境
    EnvironmentConfig config;
    config.num_agents = 6;
    config.max_steps = 100;

    int num_resources = 10;
    auto env = std::make_shared<ResourceAllocationEnvironment>(
        config, num_resources);

    // 使用市场机制协调
    MultiAgentSystemConfig sys_config;
    sys_config.num_agents = 6;
    sys_config.algorithm = "maddpg";
    sys_config.coordination_type = "market_based";

    auto system = std::make_shared<MultiAgentSystem>(sys_config);

    // 训练
    system->train(300, 100);

    return 0;
}
```

## Example 4: Self-Play Training

```cpp
#include "multi_agent/competitive.hpp"

int main() {
    // 创建竞争环境
    EnvironmentConfig config;
    config.num_agents = 2;
    config.reward_type = "competitive";

    auto env = std::make_shared<MultiRobotEnvironment>(config);

    // 自我对弈配置
    SelfPlayConfig sp_config;
    sp_config.population_size = 20;
    sp_config.num_opponents = 3;
    sp_config.win_rate_threshold = 0.55f;

    auto trainer = std::make_shared<SelfPlayTrainer>(sp_config, env);

    // 训练
    trainer->train(1000);

    // 获取最佳智能体
    auto best_agent = trainer->getBestAgent();

    return 0;
}
```

## Example 5: Custom Environment

```cpp
#include "multi_agent/environment.hpp"

class CustomGameEnvironment : public CompetitiveEnvironment {
public:
    CustomGameEnvironment(const EnvironmentConfig& config)
        : CompetitiveEnvironment(config) {
        // 初始化游戏状态
    }

    EnvironmentState reset() override {
        EnvironmentState state;
        state.agent_states.resize(config_.num_agents);

        // 初始化每个智能体的观察
        for (int i = 0; i < config_.num_agents; ++i) {
            state.agent_states[i].observation.continuous_data = 
                getInitialObservation(i);
        }

        return state;
    }

    EnvironmentState step(const std::vector<Action>& actions) override {
        EnvironmentState state;
        state.agent_states.resize(config_.num_agents);

        // 更新游戏状态
        updateGameState(actions);

        // 计算观察和奖励
        for (int i = 0; i < config_.num_agents; ++i) {
            state.agent_states[i].observation.continuous_data = 
                getCurrentObservation(i);
            state.agent_states[i].reward = computeReward(i);
        }

        state.done = isGameOver();
        step_count_++;

        return state;
    }

    std::vector<ObservationSpace> getObservationSpaces() const override {
        std::vector<ObservationSpace> spaces(config_.num_agents);
        for (auto& space : spaces) {
            space.type = ObservationType::CONTINUOUS;
            space.shape = {20};  // 自定义观察维度
        }
        return spaces;
    }

    std::vector<ActionSpace> getActionSpaces() const override {
        std::vector<ActionSpace> spaces(config_.num_agents);
        for (auto& space : spaces) {
            space.type = ActionType::DISCRETE;
            space.discrete_n = {10};  // 10个离散动作
        }
        return spaces;
    }

    std::vector<float> computeCompetitiveRewards(
        const EnvironmentState& state) override {
        std::vector<float> rewards(config_.num_agents);
        
        // 零和游戏奖励
        float total_score = 0.0f;
        for (int i = 0; i < config_.num_agents; ++i) {
            rewards[i] = getPlayerScore(i);
            total_score += rewards[i];
        }

        // 归一化为零和
        for (auto& r : rewards) {
            r -= total_score / config_.num_agents;
        }

        return rewards;
    }

    bool isDone(const EnvironmentState& state) override {
        return step_count_ >= config_.max_steps || isGameOver();
    }

private:
    std::vector<float> getInitialObservation(int agent_id) {
        // 返回初始观察
        return std::vector<float>(20, 0.0f);
    }

    std::vector<float> getCurrentObservation(int agent_id) {
        // 返回当前观察
        return std::vector<float>(20, 0.0f);
    }

    void updateGameState(const std::vector<Action>& actions) {
        // 更新游戏逻辑
    }

    float computeReward(int agent_id) {
        // 计算奖励
        return 0.0f;
    }

    float getPlayerScore(int agent_id) {
        // 获取玩家分数
        return 0.0f;
    }

    bool isGameOver() {
        // 检查游戏是否结束
        return false;
    }
};

int main() {
    EnvironmentConfig config;
    config.num_agents = 4;
    config.max_steps = 500;

    auto env = std::make_shared<CustomGameEnvironment>(config);

    // 使用COMA算法
    auto system = createMultiAgentSystem("coma", 4, "decentralized");

    system->train(1000, 500);

    return 0;
}
```

## Example 6: Communication Network

```cpp
#include "multi_agent/communication.hpp"

int main() {
    int num_agents = 5;
    int message_dim = 64;
    int key_dim = 32;

    // 注意力通信
    AttentionCommunication attention_comm(num_agents, message_dim, key_dim);

    // 准备查询和键
    std::vector<std::vector<float>> queries(num_agents, 
        std::vector<float>(key_dim, 0.0f));
    std::vector<std::vector<float>> keys(num_agents, 
        std::vector<float>(key_dim, 0.0f));
    std::vector<std::vector<float>> messages(num_agents, 
        std::vector<float>(message_dim, 0.0f));

    // 计算注意力权重
    auto attention = attention_comm.computeAttention(queries, keys);

    // 聚合消息
    auto aggregated = attention_comm.aggregateMessages(messages, attention);

    // CommNet
    CommNet commnet(num_agents, 128, 3);
    
    std::vector<std::vector<float>> observations(num_agents, 
        std::vector<float>(128, 0.0f));
    
    auto hidden = commnet.forward(observations);

    return 0;
}
```

## Example 7: Nash Equilibrium

```cpp
#include "multi_agent/competitive.hpp"

int main() {
    int num_agents = 2;
    int num_actions = 3;

    NashEquilibriumSolver solver(num_agents, num_actions);

    // 设置收益矩阵（囚徒困境）
    // 动作: 0=合作, 1=背叛
    solver.setPayoff(0, {0, 0}, -1.0f);  // 双方合作
    solver.setPayoff(0, {0, 1}, -3.0f);  // 我合作，对方背叛
    solver.setPayoff(0, {1, 0}, 0.0f);   // 我背叛，对方合作
    solver.setPayoff(0, {1, 1}, -2.0f);  // 双方背叛

    solver.setPayoff(1, {0, 0}, -1.0f);
    solver.setPayoff(1, {0, 1}, 0.0f);
    solver.setPayoff(1, {1, 0}, -3.0f);
    solver.setPayoff(1, {1, 1}, -2.0f);

    // 求解Nash均衡
    auto strategies = solver.solve();

    // 输出策略
    for (int i = 0; i < num_agents; ++i) {
        std::cout << "Agent " << i << " strategy: ";
        for (int j = 0; j < num_actions; ++j) {
            std::cout << strategies[i][j] << " ";
        }
        std::cout << std::endl;
    }

    return 0;
}
```

## Example 8: Population Training

```cpp
#include "multi_agent/competitive.hpp"

int main() {
    int population_size = 50;
    int num_generations = 100;

    PopulationTrainer trainer(population_size, num_generations);

    // 训练种群
    trainer.train();

    // 获取最终种群
    auto population = trainer.getPopulation();

    std::cout << "Training completed with " << population.size() 
              << " agents" << std::endl;

    return 0;
}
```

## Python Example

```python
from multi_agent import create_cooperative_system

# 创建协作系统
system = create_cooperative_system(num_agents=4, algorithm="qmix")

# 训练
print("Training cooperative agents...")
system.train(num_episodes=500, max_steps_per_episode=300)

# 评估
avg_reward = system.evaluate(num_episodes=20)
print(f"Average reward: {avg_reward:.2f}")

# 保存模型
system.save("models/cooperative")

# 获取训练统计
print(f"Total episodes: {system.episode_count}")
print(f"Total steps: {system.total_steps}")

# 绘制学习曲线
import matplotlib.pyplot as plt

plt.plot(system.episode_rewards)
plt.xlabel('Episode')
plt.ylabel('Reward')
plt.title('Training Progress')
plt.savefig('training_curve.png')
```

## Compilation

```bash
# 编译示例
g++ -std=c++17 -I.. example1_multi_robot.cpp -o example1
g++ -std=c++17 -I.. example2_traffic.cpp -o example2
g++ -std=c++17 -I.. example3_resource.cpp -o example3

# 运行
./example1
./example2
./example3
```
