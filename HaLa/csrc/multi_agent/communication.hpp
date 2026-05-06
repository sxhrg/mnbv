#pragma once

#include "agent_base.hpp"
#include <vector>
#include <memory>
#include <queue>
#include <unordered_map>

namespace hala {
namespace multi_agent {

// 消息类型
enum class MessageType {
    BROADCAST,      // 广播
    UNICAST,        // 单播
    MULTICAST,      // 组播
    IMPLICIT        // 隐式通信
};

// 消息结构
struct Message {
    int sender_id;
    int receiver_id;
    MessageType type;
    std::vector<float> content;
    int timestamp;
    float priority;

    Message() : sender_id(-1), receiver_id(-1),
                type(MessageType::BROADCAST),
                timestamp(0), priority(0.0f) {}
};

// 通信协议
class CommunicationProtocol {
public:
    virtual ~CommunicationProtocol() = default;

    virtual void sendMessage(const Message& msg) = 0;
    virtual std::vector<Message> receiveMessages(int agent_id) = 0;
    virtual void clear() = 0;
};

// 显式通信协议
class ExplicitCommunication : public CommunicationProtocol {
public:
    ExplicitCommunication(int num_agents, int max_message_size)
        : num_agents_(num_agents), max_message_size_(max_message_size) {
        message_queues_.resize(num_agents);
    }

    void sendMessage(const Message& msg) override {
        if (msg.type == MessageType::BROADCAST) {
            for (int i = 0; i < num_agents_; ++i) {
                if (i != msg.sender_id) {
                    message_queues_[i].push(msg);
                }
            }
        } else if (msg.type == MessageType::UNICAST) {
            if (msg.receiver_id >= 0 && msg.receiver_id < num_agents_) {
                message_queues_[msg.receiver_id].push(msg);
            }
        }
    }

    std::vector<Message> receiveMessages(int agent_id) override {
        std::vector<Message> messages;
        auto& queue = message_queues_[agent_id];

        while (!queue.empty()) {
            messages.push_back(queue.front());
            queue.pop();
        }

        return messages;
    }

    void clear() override {
        for (auto& queue : message_queues_) {
            while (!queue.empty()) queue.pop();
        }
    }

private:
    int num_agents_;
    int max_message_size_;
    std::vector<std::queue<Message>> message_queues_;
};

// 隐式通信（通过共享状态）
class ImplicitCommunication : public CommunicationProtocol {
public:
    ImplicitCommunication(int num_agents, int state_dim)
        : num_agents_(num_agents), state_dim_(state_dim) {
        shared_states_.resize(num_agents, std::vector<float>(state_dim, 0.0f));
    }

    void sendMessage(const Message& msg) override {
        if (msg.sender_id >= 0 && msg.sender_id < num_agents_) {
            shared_states_[msg.sender_id] = msg.content;
        }
    }

    std::vector<Message> receiveMessages(int agent_id) override {
        std::vector<Message> messages;

        for (int i = 0; i < num_agents_; ++i) {
            if (i != agent_id) {
                Message msg;
                msg.sender_id = i;
                msg.receiver_id = agent_id;
                msg.type = MessageType::IMPLICIT;
                msg.content = shared_states_[i];
                messages.push_back(msg);
            }
        }

        return messages;
    }

    void clear() override {
        for (auto& state : shared_states_) {
            std::fill(state.begin(), state.end(), 0.0f);
        }
    }

private:
    int num_agents_;
    int state_dim_;
    std::vector<std::vector<float>> shared_states_;
};

// 注意力通信机制
class AttentionCommunication {
public:
    AttentionCommunication(int num_agents, int message_dim, int key_dim)
        : num_agents_(num_agents), message_dim_(message_dim), key_dim_(key_dim) {
        initializeWeights();
    }

    // 计算注意力权重
    std::vector<std::vector<float>> computeAttention(
        const std::vector<std::vector<float>>& queries,
        const std::vector<std::vector<float>>& keys) {

        std::vector<std::vector<float>> attention(num_agents_,
            std::vector<float>(num_agents_, 0.0f));

        for (int i = 0; i < num_agents_; ++i) {
            float sum = 0.0f;
            std::vector<float> scores(num_agents_);

            // 计算注意力分数
            for (int j = 0; j < num_agents_; ++j) {
                float score = 0.0f;
                for (int k = 0; k < key_dim_; ++k) {
                    score += queries[i][k] * keys[j][k];
                }
                score /= std::sqrt(static_cast<float>(key_dim_));
                scores[j] = std::exp(score);
                sum += scores[j];
            }

            // 归一化
            for (int j = 0; j < num_agents_; ++j) {
                attention[i][j] = scores[j] / sum;
            }
        }

        return attention;
    }

    // 应用注意力机制聚合消息
    std::vector<std::vector<float>> aggregateMessages(
        const std::vector<std::vector<float>>& messages,
        const std::vector<std::vector<float>>& attention) {

        std::vector<std::vector<float>> aggregated(num_agents_,
            std::vector<float>(message_dim_, 0.0f));

        for (int i = 0; i < num_agents_; ++i) {
            for (int j = 0; j < num_agents_; ++j) {
                for (int k = 0; k < message_dim_; ++k) {
                    aggregated[i][k] += attention[i][j] * messages[j][k];
                }
            }
        }

        return aggregated;
    }

private:
    void initializeWeights() {
        // 初始化查询、键、值权重矩阵
    }

    int num_agents_;
    int message_dim_;
    int key_dim_;
};

// CommNet通信网络
class CommNet {
public:
    CommNet(int num_agents, int hidden_dim, int num_layers)
        : num_agents_(num_agents), hidden_dim_(hidden_dim),
          num_layers_(num_layers) {}

    // 前向传播
    std::vector<std::vector<float>> forward(
        const std::vector<std::vector<float>>& observations) {

        auto hidden = observations;

        for (int layer = 0; layer < num_layers_; ++layer) {
            hidden = communicationLayer(hidden);
        }

        return hidden;
    }

private:
    std::vector<std::vector<float>> communicationLayer(
        const std::vector<std::vector<float>>& hidden) {

        std::vector<std::vector<float>> output(num_agents_,
            std::vector<float>(hidden_dim_, 0.0f));

        // 计算平均通信
        std::vector<float> mean_comm(hidden_dim_, 0.0f);
        for (int i = 0; i < num_agents_; ++i) {
            for (int j = 0; j < hidden_dim_; ++j) {
                mean_comm[j] += hidden[i][j];
            }
        }

        for (int j = 0; j < hidden_dim_; ++j) {
            mean_comm[j] /= num_agents_;
        }

        // 更新每个智能体的隐藏状态
        for (int i = 0; i < num_agents_; ++i) {
            for (int j = 0; j < hidden_dim_; ++j) {
                output[i][j] = hidden[i][j] + mean_comm[j];
            }
        }

        return output;
    }

    int num_agents_;
    int hidden_dim_;
    int num_layers_;
};

// 图神经网络通信
class GraphCommunication {
public:
    GraphCommunication(int num_agents, int feature_dim)
        : num_agents_(num_agents), feature_dim_(feature_dim) {
        adjacency_matrix_.resize(num_agents_,
            std::vector<float>(num_agents_, 0.0f));
    }

    // 设置邻接矩阵
    void setAdjacencyMatrix(const std::vector<std::vector<float>>& adj) {
        adjacency_matrix_ = adj;
    }

    // 消息传递
    std::vector<std::vector<float>> messagePass(
        const std::vector<std::vector<float>>& node_features) {

        std::vector<std::vector<float>> messages(num_agents_,
            std::vector<float>(feature_dim_, 0.0f));

        for (int i = 0; i < num_agents_; ++i) {
            for (int j = 0; j < num_agents_; ++j) {
                if (adjacency_matrix_[i][j] > 0.0f) {
                    for (int k = 0; k < feature_dim_; ++k) {
                        messages[i][k] += adjacency_matrix_[i][j] *
                                         node_features[j][k];
                    }
                }
            }
        }

        return messages;
    }

private:
    int num_agents_;
    int feature_dim_;
    std::vector<std::vector<float>> adjacency_matrix_;
};

} // namespace multi_agent
} // namespace hala
