#pragma once

#include <memory>
#include <vector>
#include <string>
#include <unordered_map>
#include <functional>

namespace hala {
namespace multi_agent {

// 观察空间类型
enum class ObservationType {
    CONTINUOUS,
    DISCRETE,
    MIXED,
    IMAGE,
    GRAPH
};

// 动作空间类型
enum class ActionType {
    CONTINUOUS,
    DISCRETE,
    MULTI_DISCRETE,
    MIXED
};

// 观察空间定义
struct ObservationSpace {
    ObservationType type;
    std::vector<int> shape;
    std::vector<float> low;
    std::vector<float> high;
    int discrete_n;

    ObservationSpace() : type(ObservationType::CONTINUOUS), discrete_n(0) {}
};

// 动作空间定义
struct ActionSpace {
    ActionType type;
    std::vector<int> shape;
    std::vector<float> low;
    std::vector<float> high;
    std::vector<int> discrete_n;

    ActionSpace() : type(ActionType::CONTINUOUS) {}
};

// 观察数据
struct Observation {
    std::vector<float> continuous_data;
    std::vector<int> discrete_data;
    std::vector<std::vector<float>> image_data;
    std::unordered_map<std::string, std::vector<float>> graph_data;

    Observation() = default;
};

// 动作数据
struct Action {
    std::vector<float> continuous_action;
    std::vector<int> discrete_action;

    Action() = default;
};

// 智能体状态
struct AgentState {
    int agent_id;
    Observation observation;
    Action last_action;
    float reward;
    bool done;
    std::unordered_map<std::string, float> info;

    AgentState() : agent_id(-1), reward(0.0f), done(false) {}
};

// 智能体基类
class Agent {
public:
    Agent(int id, const std::string& name)
        : id_(id), name_(name), total_reward_(0.0f), episode_count_(0) {}

    virtual ~Agent() = default;

    // 核心接口
    virtual Action selectAction(const Observation& obs) = 0;
    virtual void update(const AgentState& state) = 0;
    virtual void reset() = 0;

    // 通信接口
    virtual void receiveMessage(int sender_id, const std::vector<float>& message) {}
    virtual std::vector<float> sendMessage() { return {}; }

    // 访问器
    int getId() const { return id_; }
    std::string getName() const { return name_; }
    float getTotalReward() const { return total_reward_; }
    int getEpisodeCount() const { return episode_count_; }

    // 观察和动作空间
    virtual ObservationSpace getObservationSpace() const = 0;
    virtual ActionSpace getActionSpace() const = 0;

    // 保存和加载
    virtual void save(const std::string& path) {}
    virtual void load(const std::string& path) {}

protected:
    int id_;
    std::string name_;
    float total_reward_;
    int episode_count_;
};

// 智能体工厂
class AgentFactory {
public:
    using CreateFunc = std::function<std::shared_ptr<Agent>(int, const std::string&)>;

    static AgentFactory& getInstance() {
        static AgentFactory instance;
        return instance;
    }

    void registerAgent(const std::string& type, CreateFunc func) {
        creators_[type] = func;
    }

    std::shared_ptr<Agent> createAgent(const std::string& type, int id, const std::string& name) {
        auto it = creators_.find(type);
        if (it != creators_.end()) {
            return it->second(id, name);
        }
        return nullptr;
    }

private:
    AgentFactory() = default;
    std::unordered_map<std::string, CreateFunc> creators_;
};

// 智能体注册宏
#define REGISTER_AGENT(type, class_name) \
    namespace { \
        struct class_name##Registrar { \
            class_name##Registrar() { \
                AgentFactory::getInstance().registerAgent(type, \
                    [](int id, const std::string& name) -> std::shared_ptr<Agent> { \
                        return std::make_shared<class_name>(id, name); \
                    }); \
            } \
        }; \
        static class_name##Registrar global_##class_name##Registrar; \
    }

} // namespace multi_agent
} // namespace hala
