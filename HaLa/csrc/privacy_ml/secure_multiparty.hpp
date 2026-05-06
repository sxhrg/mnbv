#pragma once

#include <vector>
#include <random>
#include <cmath>
#include <memory>
#include <algorithm>
#include <map>
#include <functional>

namespace hala {
namespace privacy_ml {

// 秘密共享
class SecretSharing {
private:
    std::mt19937 rng_;
    std::uniform_real_distribution<double> uniform_;

public:
    SecretSharing() : rng_(std::random_device{}()), uniform_(-1000.0, 1000.0) {}

    // Shamir秘密共享
    std::vector<std::vector<double>> shamir_share(
        const std::vector<double>& secret,
        int num_shares,
        int threshold
    ) {
        if (threshold > num_shares) {
            throw std::invalid_argument("Threshold cannot exceed number of shares");
        }

        std::vector<std::vector<double>> shares(num_shares);

        for (double s : secret) {
            // 生成随机多项式系数
            std::vector<double> coeffs(threshold);
            coeffs[0] = s; // 常数项是秘密
            for (int i = 1; i < threshold; ++i) {
                coeffs[i] = uniform_(rng_);
            }

            // 计算每个参与方的份额
            for (int i = 0; i < num_shares; ++i) {
                double x = static_cast<double>(i + 1);
                double y = coeffs[0];
                double x_pow = x;

                for (int j = 1; j < threshold; ++j) {
                    y += coeffs[j] * x_pow;
                    x_pow *= x;
                }

                shares[i].push_back(y);
            }
        }

        return shares;
    }

    // 重构Shamir秘密
    std::vector<double> shamir_reconstruct(
        const std::vector<std::vector<double>>& shares,
        int threshold
    ) {
        if (shares.size() < static_cast<size_t>(threshold)) {
            throw std::invalid_argument("Insufficient shares for reconstruction");
        }

        std::vector<double> secret;
        size_t secret_len = shares[0].size();
        secret.reserve(secret_len);

        for (size_t idx = 0; idx < secret_len; ++idx) {
            double result = 0.0;

            // 拉格朗日插值
            for (int i = 0; i < threshold; ++i) {
                double xi = static_cast<double>(i + 1);
                double yi = shares[i][idx];
                double li = 1.0;

                for (int j = 0; j < threshold; ++j) {
                    if (i != j) {
                        double xj = static_cast<double>(j + 1);
                        li *= (0.0 - xj) / (xi - xj);
                    }
                }

                result += yi * li;
            }

            secret.push_back(result);
        }

        return secret;
    }

    // 加法秘密共享
    std::vector<std::vector<double>> additive_share(
        const std::vector<double>& secret,
        int num_shares
    ) {
        std::vector<std::vector<double>> shares(num_shares);

        for (double s : secret) {
            double sum = 0.0;

            // 生成n-1个随机份额
            for (int i = 0; i < num_shares - 1; ++i) {
                double share = uniform_(rng_);
                shares[i].push_back(share);
                sum += share;
            }

            // 最后一个份额使得总和等于秘密
            shares[num_shares - 1].push_back(s - sum);
        }

        return shares;
    }

    // 重构加法秘密
    std::vector<double> additive_reconstruct(
        const std::vector<std::vector<double>>& shares
    ) {
        if (shares.empty()) return {};

        std::vector<double> secret(shares[0].size(), 0.0);

        for (const auto& share : shares) {
            for (size_t i = 0; i < share.size(); ++i) {
                secret[i] += share[i];
            }
        }

        return secret;
    }

    // 复制秘密共享
    std::vector<std::vector<double>> replicated_share(
        const std::vector<double>& secret,
        int num_parties
    ) {
        // 3方复制秘密共享
        if (num_parties != 3) {
            throw std::invalid_argument("Replicated sharing only supports 3 parties");
        }

        std::vector<std::vector<double>> shares(3);

        for (double s : secret) {
            double r1 = uniform_(rng_);
            double r2 = uniform_(rng_);
            double r3 = s - r1 - r2;

            shares[0].push_back(r1);
            shares[0].push_back(r2);
            shares[1].push_back(r2);
            shares[1].push_back(r3);
            shares[2].push_back(r3);
            shares[2].push_back(r1);
        }

        return shares;
    }
};

// 混淆电路
class GarbledCircuit {
public:
    struct Wire {
        uint64_t label_0;
        uint64_t label_1;
    };

    struct Gate {
        enum Type { AND, OR, XOR, NOT };
        Type type;
        int input1;
        int input2;
        int output;
    };

private:
    std::vector<Wire> wires_;
    std::vector<Gate> gates_;
    std::mt19937_64 rng_;

    uint64_t generate_label() {
        return rng_();
    }

    // 加密门
    std::vector<uint64_t> garble_gate(const Gate& gate) {
        std::vector<uint64_t> garbled_table;

        Wire& w1 = wires_[gate.input1];
        Wire& w2 = wires_[gate.input2];
        Wire& w_out = wires_[gate.output];

        // 为每个输入组合生成加密值
        for (int a = 0; a < 2; ++a) {
            for (int b = 0; b < 2; ++b) {
                bool result = false;
                switch (gate.type) {
                    case Gate::AND: result = a && b; break;
                    case Gate::OR: result = a || b; break;
                    case Gate::XOR: result = a ^ b; break;
                    case Gate::NOT: result = !a; break;
                }

                uint64_t input_label1 = a ? w1.label_1 : w1.label_0;
                uint64_t input_label2 = b ? w2.label_1 : w2.label_0;
                uint64_t output_label = result ? w_out.label_1 : w_out.label_0;

                // 简化的加密：XOR
                uint64_t encrypted = output_label ^ input_label1 ^ input_label2;
                garbled_table.push_back(encrypted);
            }
        }

        // 随机排列
        std::shuffle(garbled_table.begin(), garbled_table.end(), rng_);

        return garbled_table;
    }

public:
    GarbledCircuit() : rng_(std::random_device{}()) {}

    // 添加线路
    int add_wire() {
        Wire w;
        w.label_0 = generate_label();
        w.label_1 = generate_label();
        wires_.push_back(w);
        return wires_.size() - 1;
    }

    // 添加门
    void add_gate(Gate::Type type, int input1, int input2, int output) {
        Gate g;
        g.type = type;
        g.input1 = input1;
        g.input2 = input2;
        g.output = output;
        gates_.push_back(g);
    }

    // 混淆电路
    std::vector<std::vector<uint64_t>> garble() {
        std::vector<std::vector<uint64_t>> garbled_tables;
        for (const auto& gate : gates_) {
            garbled_tables.push_back(garble_gate(gate));
        }
        return garbled_tables;
    }

    // 评估混淆电路
    std::vector<bool> evaluate(
        const std::vector<std::vector<uint64_t>>& garbled_tables,
        const std::vector<uint64_t>& input_labels
    ) {
        std::vector<uint64_t> wire_labels = input_labels;
        wire_labels.resize(wires_.size());

        for (size_t i = 0; i < gates_.size(); ++i) {
            const Gate& gate = gates_[i];
            const auto& table = garbled_tables[i];

            uint64_t label1 = wire_labels[gate.input1];
            uint64_t label2 = wire_labels[gate.input2];

            // 尝试解密每个表项
            for (uint64_t encrypted : table) {
                uint64_t decrypted = encrypted ^ label1 ^ label2;
                // 简化：假设解密成功
                wire_labels[gate.output] = decrypted;
                break;
            }
        }

        // 输出解码
        std::vector<bool> outputs;
        // 简化实现
        return outputs;
    }
};

// 不经意传输
class ObliviousTransfer {
private:
    std::mt19937_64 rng_;

public:
    ObliviousTransfer() : rng_(std::random_device{}()) {}

    // 1-out-of-2 OT
    struct OTMessage {
        uint64_t m0;
        uint64_t m1;
    };

    struct OTChoice {
        bool choice;
        uint64_t random;
    };

    // 发送方生成消息
    std::pair<OTMessage, uint64_t> sender_generate(
        uint64_t message0,
        uint64_t message1
    ) {
        OTMessage msg;
        uint64_t key = rng_();

        msg.m0 = message0 ^ key;
        msg.m1 = message1 ^ (key + 1);

        return {msg, key};
    }

    // 接收方选择
    uint64_t receiver_choose(
        const OTMessage& msg,
        bool choice,
        uint64_t sender_key
    ) {
        if (choice) {
            return msg.m1 ^ (sender_key + 1);
        } else {
            return msg.m0 ^ sender_key;
        }
    }

    // 1-out-of-N OT
    std::vector<uint64_t> sender_generate_n(
        const std::vector<uint64_t>& messages
    ) {
        std::vector<uint64_t> encrypted;
        encrypted.reserve(messages.size());

        uint64_t base_key = rng_();
        for (size_t i = 0; i < messages.size(); ++i) {
            encrypted.push_back(messages[i] ^ (base_key + i));
        }

        return encrypted;
    }

    uint64_t receiver_choose_n(
        const std::vector<uint64_t>& encrypted_messages,
        size_t choice,
        uint64_t base_key
    ) {
        if (choice >= encrypted_messages.size()) {
            throw std::invalid_argument("Invalid choice");
        }
        return encrypted_messages[choice] ^ (base_key + choice);
    }
};

// 安全聚合
class SecureAggregation {
private:
    int num_clients_;
    int threshold_;
    std::unique_ptr<SecretSharing> secret_sharing_;

public:
    SecureAggregation(int num_clients, int threshold)
        : num_clients_(num_clients),
          threshold_(threshold),
          secret_sharing_(std::make_unique<SecretSharing>()) {}

    // 客户端加密更新
    std::vector<std::vector<double>> encrypt_update(
        const std::vector<double>& update
    ) {
        return secret_sharing_->additive_share(update, num_clients_);
    }

    // 服务器聚合加密更新
    std::vector<double> aggregate_encrypted(
        const std::vector<std::vector<std::vector<double>>>& encrypted_updates
    ) {
        if (encrypted_updates.size() < static_cast<size_t>(threshold_)) {
            throw std::runtime_error("Insufficient clients for aggregation");
        }

        // 聚合所有份额
        std::vector<std::vector<double>> aggregated_shares(num_clients_);
        for (const auto& client_shares : encrypted_updates) {
            for (size_t i = 0; i < client_shares.size(); ++i) {
                if (aggregated_shares[i].empty()) {
                    aggregated_shares[i] = client_shares[i];
                } else {
                    for (size_t j = 0; j < client_shares[i].size(); ++j) {
                        aggregated_shares[i][j] += client_shares[i][j];
                    }
                }
            }
        }

        // 重构秘密
        return secret_sharing_->additive_reconstruct(aggregated_shares);
    }

    // 带dropout的安全聚合
    std::vector<double> aggregate_with_dropout(
        const std::vector<std::vector<std::vector<double>>>& encrypted_updates,
        const std::vector<bool>& active_clients
    ) {
        std::vector<std::vector<std::vector<double>>> active_updates;
        for (size_t i = 0; i < encrypted_updates.size(); ++i) {
            if (i < active_clients.size() && active_clients[i]) {
                active_updates.push_back(encrypted_updates[i]);
            }
        }

        return aggregate_encrypted(active_updates);
    }
};

// 私有集合交集 (PSI)
class PrivateSetIntersection {
private:
    std::mt19937_64 rng_;

    uint64_t hash_function(uint64_t value, uint64_t key) {
        return value ^ key;
    }

public:
    PrivateSetIntersection() : rng_(std::random_device{}()) {}

    // 基于哈希的PSI
    std::vector<uint64_t> compute_intersection(
        const std::vector<uint64_t>& set1,
        const std::vector<uint64_t>& set2
    ) {
        // 生成共享密钥
        uint64_t key = rng_();

        // 哈希第一个集合
        std::map<uint64_t, uint64_t> hashed_set1;
        for (uint64_t val : set1) {
            hashed_set1[hash_function(val, key)] = val;
        }

        // 查找交集
        std::vector<uint64_t> intersection;
        for (uint64_t val : set2) {
            uint64_t hashed = hash_function(val, key);
            if (hashed_set1.find(hashed) != hashed_set1.end()) {
                intersection.push_back(val);
            }
        }

        return intersection;
    }

    // 基数PSI（只返回交集大小）
    size_t compute_intersection_size(
        const std::vector<uint64_t>& set1,
        const std::vector<uint64_t>& set2
    ) {
        return compute_intersection(set1, set2).size();
    }

    // 盲化PSI
    struct BlindedSet {
        std::vector<uint64_t> blinded_values;
        uint64_t blinding_key;
    };

    BlindedSet blind_set(const std::vector<uint64_t>& set) {
        BlindedSet result;
        result.blinding_key = rng_();
        result.blinded_values.reserve(set.size());

        for (uint64_t val : set) {
            result.blinded_values.push_back(hash_function(val, result.blinding_key));
        }

        return result;
    }

    std::vector<uint64_t> unblind_intersection(
        const std::vector<uint64_t>& blinded_intersection,
        uint64_t blinding_key
    ) {
        std::vector<uint64_t> result;
        result.reserve(blinded_intersection.size());

        for (uint64_t val : blinded_intersection) {
            result.push_back(hash_function(val, blinding_key));
        }

        return result;
    }
};

// 安全比较
class SecureComparison {
public:
    // 百万富翁问题：比较两个秘密值
    static bool secure_greater_than(
        double value1,
        double value2,
        SecretSharing& ss
    ) {
        // 使用秘密共享比较
        std::vector<double> diff = {value1 - value2};
        auto shares = ss.additive_share(diff, 2);

        // 简化：直接比较（实际需要安全协议）
        double reconstructed = ss.additive_reconstruct(shares)[0];
        return reconstructed > 0;
    }

    // 安全最大值
    static double secure_max(
        const std::vector<double>& values,
        SecretSharing& ss
    ) {
        if (values.empty()) return 0.0;

        double max_val = values[0];
        for (size_t i = 1; i < values.size(); ++i) {
            if (secure_greater_than(values[i], max_val, ss)) {
                max_val = values[i];
            }
        }

        return max_val;
    }

    // 安全最小值
    static double secure_min(
        const std::vector<double>& values,
        SecretSharing& ss
    ) {
        if (values.empty()) return 0.0;

        double min_val = values[0];
        for (size_t i = 1; i < values.size(); ++i) {
            if (secure_greater_than(min_val, values[i], ss)) {
                min_val = values[i];
            }
        }

        return min_val;
    }
};

} // namespace privacy_ml
} // namespace hala
