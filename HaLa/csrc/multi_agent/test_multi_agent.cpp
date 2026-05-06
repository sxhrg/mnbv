#include "../multi_agent/multi_agent_system.hpp"
#include <iostream>
#include <iomanip>

using namespace hala::multi_agent;

void testMADDPG() {
    std::cout << "=== Testing MADDPG ===" << std::endl;

    // 创建MADDPG系统
    auto system = createMultiAgentSystem("maddpg", 3, "decentralized");

    // 训练
    std::cout << "Training MADDPG agents..." << std::endl;
    system->train(100, 200);

    // 评估
    float avg_reward = system->evaluate(10);
    std::cout << "Average reward: " << avg_reward << std::endl;

    // 显示训练统计
    const auto& rewards = system->getEpisodeRewards();
    if (!rewards.empty()) {
        float sum = 0.0f;
        for (float r : rewards) sum += r;
        std::cout << "Training average reward: " << sum / rewards.size() << std::endl;
    }

    std::cout << "Total episodes: " << system->getEpisodeCount() << std::endl;
    std::cout << "Total steps: " << system->getTotalSteps() << std::endl;
}

void testQMIX() {
    std::cout << "\n=== Testing QMIX ===" << std::endl;

    // 创建QMIX系统
    auto system = createMultiAgentSystem("qmix", 4, "centralized");

    // 训练
    std::cout << "Training QMIX agents..." << std::endl;
    system->train(100, 200);

    // 评估
    float avg_reward = system->evaluate(10);
    std::cout << "Average reward: " << avg_reward << std::endl;
}

void testVDN() {
    std::cout << "\n=== Testing VDN ===" << std::endl;

    // 创建VDN系统
    auto system = createMultiAgentSystem("vdn", 4, "decentralized");

    // 训练
    std::cout << "Training VDN agents..." << std::endl;
    system->train(100, 200);

    // 评估
    float avg_reward = system->evaluate(10);
    std::cout << "Average reward: " << avg_reward << std::endl;
}

void testCooperativeSystem() {
    std::cout << "\n=== Testing Cooperative System ===" << std::endl;

    // 创建协作系统
    auto system = createCooperativeSystem(3, "maddpg");

    // 训练
    std::cout << "Training cooperative agents..." << std::endl;
    system->train(50, 200);

    // 评估
    float avg_reward = system->evaluate(10);
    std::cout << "Average reward: " << avg_reward << std::endl;
}

void testCompetitiveSystem() {
    std::cout << "\n=== Testing Competitive System ===" << std::endl;

    // 创建竞争系统
    auto system = createCompetitiveSystem(2, "maddpg");

    // 训练
    std::cout << "Training competitive agents..." << std::endl;
    system->train(50, 200);

    // 评估
    float avg_reward = system->evaluate(10);
    std::cout << "Average reward: " << avg_reward << std::endl;
}

void testCommunication() {
    std::cout << "\n=== Testing Communication ===" << std::endl;

    int num_agents = 3;

    // 测试显式通信
    ExplicitCommunication explicit_comm(num_agents, 64);

    Message msg;
    msg.sender_id = 0;
    msg.type = MessageType::BROADCAST;
    msg.content = {1.0f, 2.0f, 3.0f};

    explicit_comm.sendMessage(msg);

    for (int i = 1; i < num_agents; ++i) {
        auto messages = explicit_comm.receiveMessages(i);
        std::cout << "Agent " << i << " received " << messages.size()
                  << " messages" << std::endl;
    }

    // 测试隐式通信
    ImplicitCommunication implicit_comm(num_agents, 64);

    msg.sender_id = 0;
    msg.content = std::vector<float>(64, 1.0f);
    implicit_comm.sendMessage(msg);

    auto messages = implicit_comm.receiveMessages(1);
    std::cout << "Implicit communication: received " << messages.size()
              << " messages" << std::endl;
}

void testCoordination() {
    std::cout << "\n=== Testing Coordination ===" << std::endl;

    int num_agents = 3;

    // 创建测试环境
    EnvironmentConfig env_config;
    env_config.num_agents = num_agents;
    auto env = std::make_shared<MultiRobotEnvironment>(env_config);

    // 创建智能体
    std::vector<std::shared_ptr<Agent>> agents;
    for (int i = 0; i < num_agents; ++i) {
        agents.push_back(std::make_shared<MAACAgent>(
            i, "agent_" + std::to_string(i), 6, 3));
    }

    // 测试去中心化协调
    DecentralizedCoordination decentralized(num_agents);
    auto state = env->reset();
    auto actions = decentralized.coordinate(agents, state);
    std::cout << "Decentralized coordination: " << actions.size()
              << " actions" << std::endl;

    // 测试层次化协调
    HierarchicalCoordination hierarchical(num_agents, 2);
    actions = hierarchical.coordinate(agents, state);
    std::cout << "Hierarchical coordination: " << actions.size()
              << " actions" << std::endl;
}

void testMultiRobotEnvironment() {
    std::cout << "\n=== Testing Multi-Robot Environment ===" << std::endl;

    EnvironmentConfig config;
    config.num_agents = 3;
    config.max_steps = 100;

    MultiRobotEnvironment env(config);

    auto state = env.reset();
    std::cout << "Initial state: " << state.agent_states.size()
              << " agents" << std::endl;

    // 运行几步
    for (int step = 0; step < 10; ++step) {
        std::vector<Action> actions;
        for (int i = 0; i < config.num_agents; ++i) {
            Action action;
            action.continuous_action = {0.1f, 0.1f, 0.0f};
            actions.push_back(action);
        }

        state = env.step(actions);

        if (step == 0) {
            std::cout << "Step " << step << " rewards: ";
            for (const auto& agent_state : state.agent_states) {
                std::cout << agent_state.reward << " ";
            }
            std::cout << std::endl;
        }
    }

    std::cout << "Environment test completed" << std::endl;
}

void testTrafficControl() {
    std::cout << "\n=== Testing Traffic Control ===" << std::endl;

    EnvironmentConfig config;
    config.num_agents = 5;
    config.max_steps = 100;

    TrafficControlEnvironment env(config);

    auto state = env.reset();
    std::cout << "Traffic simulation started with " << state.agent_states.size()
              << " vehicles" << std::endl;

    float total_reward = 0.0f;
    for (int step = 0; step < 50; ++step) {
        std::vector<Action> actions;
        for (int i = 0; i < config.num_agents; ++i) {
            Action action;
            action.discrete_action = {4};  // maintain speed
            actions.push_back(action);
        }

        state = env.step(actions);

        for (const auto& agent_state : state.agent_states) {
            total_reward += agent_state.reward;
        }
    }

    std::cout << "Total reward: " << total_reward << std::endl;
}

void testResourceAllocation() {
    std::cout << "\n=== Testing Resource Allocation ===" << std::endl;

    EnvironmentConfig config;
    config.num_agents = 4;
    config.max_steps = 50;

    int num_resources = 6;
    ResourceAllocationEnvironment env(config, num_resources);

    auto state = env.reset();
    std::cout << "Resource allocation with " << config.num_agents
              << " agents and " << num_resources << " resources" << std::endl;

    float total_reward = 0.0f;
    for (int step = 0; step < 20; ++step) {
        std::vector<Action> actions;
        for (int i = 0; i < config.num_agents; ++i) {
            Action action;
            action.discrete_action = {i % num_resources};
            actions.push_back(action);
        }

        state = env.step(actions);

        for (const auto& agent_state : state.agent_states) {
            total_reward += agent_state.reward;
        }
    }

    std::cout << "Total reward: " << total_reward << std::endl;
}

int main() {
    std::cout << "Multi-Agent System Test Suite" << std::endl;
    std::cout << "==============================" << std::endl;

    try {
        // 测试基础组件
        testCommunication();
        testCoordination();

        // 测试环境
        testMultiRobotEnvironment();
        testTrafficControl();
        testResourceAllocation();

        // 测试算法
        testMADDPG();
        testQMIX();
        testVDN();

        // 测试系统
        testCooperativeSystem();
        testCompetitiveSystem();

        std::cout << "\n==============================" << std::endl;
        std::cout << "All tests completed successfully!" << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
