# HaLa Multi-Agent System

完整的多智能体强化学习系统，支持协作、竞争和混合场景。

## 功能特性

### 核心框架
- **智能体基类**: 统一的智能体接口和工厂模式
- **环境抽象**: 支持协作、竞争和混合环境
- **通信协议**: 显式、隐式和基于注意力的通信
- **协调机制**: 中心化、去中心化、层次化等多种协调策略

### 协作算法
1. **MADDPG** (Multi-Agent DDPG)
   - 中心化训练，去中心化执行
   - Actor-Critic架构
   - 经验回放缓冲区

2. **QMIX** (Q-Mixing Network)
   - 值分解方法
   - 超网络生成混合权重
   - 保证单调性约束

3. **VDN** (Value Decomposition Network)
   - 简单的值分解
   - 线性加和Q值

4. **COMA** (Counterfactual Multi-Agent Policy Gradients)
   - 反事实基线
   - 减少方差
   - 信用分配

5. **MAAC** (Multi-Agent Actor-Critic with Attention)
   - 注意力机制
   - 动态信息聚合

### 竞争算法
1. **自我对弈**: 种群训练和对手选择
2. **种群训练**: 遗传算法优化
3. **Nash均衡求解**: 博弈论方法

### 通信机制
1. **显式通信**: 消息传递（广播、单播、组播）
2. **隐式通信**: 共享状态空间
3. **注意力通信**: 动态权重分配
4. **CommNet**: 通信神经网络
5. **图神经网络**: 基于拓扑的消息传递

### 应用场景
1. **多机器人协作**: 目标导航和协同搬运
2. **交通控制**: 车辆协调和碰撞避免
3. **资源分配**: 市场机制和拍卖
4. **游戏AI**: 团队竞技和策略游戏
5. **分布式优化**: 共识算法

## 架构设计

```
multi_agent/
├── agent_base.hpp           # 智能体基类和接口
├── environment.hpp          # 环境抽象
├── communication.hpp        # 通信协议
├── coordination.hpp         # 协调机制
├── maddpg.hpp              # MADDPG算法
├── qmix.hpp                # QMIX/VDN算法
├── coma.hpp                # COMA/MAAC算法
├── competitive.hpp         # 竞争算法
├── applications.hpp        # 应用场景
└── multi_agent_system.hpp  # 系统主类
```

## 使用示例

### 基础使用

```cpp
#include "multi_agent/multi_agent_system.hpp"

using namespace hala::multi_agent;

// 创建MADDPG系统
auto system = createMultiAgentSystem("maddpg", 3, "decentralized");

// 训练
system->train(1000, 200);

// 评估
float avg_reward = system->evaluate(10);

// 保存模型
system->save("models/maddpg");
```

### 协作系统

```cpp
// 创建协作系统（带通信）
auto system = createCooperativeSystem(4, "qmix");

// 训练
system->train(500, 300);

// 获取智能体
auto agents = system->getAgents();
```

### 竞争系统

```cpp
// 创建竞争系统
auto system = createCompetitiveSystem(2, "maddpg");

// 训练
system->train(1000, 200);
```

### 自定义环境

```cpp
class CustomEnvironment : public CooperativeEnvironment {
public:
    CustomEnvironment(const EnvironmentConfig& config)
        : CooperativeEnvironment(config) {}

    EnvironmentState reset() override {
        // 初始化环境
        EnvironmentState state;
        // ...
        return state;
    }

    EnvironmentState step(const std::vector<Action>& actions) override {
        // 执行动作
        EnvironmentState state;
        // ...
        return state;
    }

    float computeTeamReward(const EnvironmentState& state) override {
        // 计算团队奖励
        return 0.0f;
    }
};
```

### 自定义智能体

```cpp
class CustomAgent : public Agent {
public:
    CustomAgent(int id, const std::string& name)
        : Agent(id, name) {}

    Action selectAction(const Observation& obs) override {
        // 选择动作
        Action action;
        // ...
        return action;
    }

    void update(const AgentState& state) override {
        // 更新智能体
    }

    void reset() override {
        // 重置智能体
    }

    ObservationSpace getObservationSpace() const override {
        ObservationSpace space;
        space.type = ObservationType::CONTINUOUS;
        space.shape = {10};
        return space;
    }

    ActionSpace getActionSpace() const override {
        ActionSpace space;
        space.type = ActionType::CONTINUOUS;
        space.shape = {3};
        return space;
    }
};

// 注册智能体
REGISTER_AGENT("custom", CustomAgent);
```

### 通信示例

```cpp
// 显式通信
ExplicitCommunication comm(num_agents, 64);

Message msg;
msg.sender_id = 0;
msg.type = MessageType::BROADCAST;
msg.content = {1.0f, 2.0f, 3.0f};

comm.sendMessage(msg);

auto messages = comm.receiveMessages(1);

// 注意力通信
AttentionCommunication attention_comm(num_agents, 64, 32);

auto attention = attention_comm.computeAttention(queries, keys);
auto aggregated = attention_comm.aggregateMessages(messages, attention);
```

### 协调机制

```cpp
// 层次化协调
HierarchicalCoordination coord(num_agents, 2);
auto actions = coord.coordinate(agents, state);

// 市场机制
MarketBasedCoordination market(num_agents, num_tasks);
auto actions = market.coordinate(agents, state);

// 共识机制
ConsensusCoordination consensus(num_agents, 10);
auto actions = consensus.coordinate(agents, state);
```

## 算法对比

| 算法 | 类型 | 动作空间 | 通信 | 适用场景 |
|------|------|----------|------|----------|
| MADDPG | Off-policy | 连续 | 可选 | 连续控制 |
| QMIX | Off-policy | 离散 | 否 | 协作任务 |
| VDN | Off-policy | 离散 | 否 | 简单协作 |
| COMA | On-policy | 离散 | 否 | 信用分配 |
| MAAC | Off-policy | 连续 | 是 | 复杂协作 |

## 性能优化

### 大规模智能体
- 使用分层协调减少通信开销
- 采用局部观察降低状态空间
- 实现参数共享减少内存占用

### 高效通信
- 使用稀疏通信图
- 实现异步消息传递
- 采用压缩编码

### 训练加速
- 并行环境采样
- 批量经验回放
- 优先级采样

## 编译和测试

```bash
# 编译
mkdir build && cd build
cmake ..
make

# 运行测试
./test_multi_agent

# 或使用CTest
ctest --verbose
```

## 依赖项

- C++17或更高版本
- CMake 3.14+
- 标准库（无外部依赖）

## 扩展性

系统设计高度模块化，易于扩展：

1. **新算法**: 继承Agent基类实现新的学习算法
2. **新环境**: 继承MultiAgentEnvironment实现新场景
3. **新通信**: 继承CommunicationProtocol实现新协议
4. **新协调**: 继承CoordinationMechanism实现新策略

## 注意事项

1. 当前实现为简化版本，神经网络使用简单的线性层
2. 实际应用中建议集成深度学习框架（如PyTorch C++）
3. 大规模场景需要考虑分布式训练
4. 某些算法需要调整超参数以获得最佳性能

## 未来改进

- [ ] 集成深度学习框架
- [ ] 支持GPU加速
- [ ] 实现分布式训练
- [ ] 添加更多算法（MAPPO, MAT等）
- [ ] 提供Python绑定
- [ ] 增加可视化工具
- [ ] 支持模型导出和部署

## 参考文献

1. MADDPG: Lowe et al. "Multi-Agent Actor-Critic for Mixed Cooperative-Competitive Environments"
2. QMIX: Rashid et al. "QMIX: Monotonic Value Function Factorisation for Decentralised Multi-Agent Reinforcement Learning"
3. COMA: Foerster et al. "Counterfactual Multi-Agent Policy Gradients"
4. CommNet: Sukhbaatar et al. "Learning Multiagent Communication with Backpropagation"

## 许可证

本项目是HaLa框架的一部分，遵循相同的许可证。
