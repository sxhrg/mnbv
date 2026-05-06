#pragma once

#include "federated_types.hpp"
#include <random>
#include <cmath>
#include <algorithm>
#include <vector>

namespace hala {
namespace federated {
namespace privacy {

// 差分隐私机制
class DifferentialPrivacy {
public:
    virtual ~DifferentialPrivacy() = default;

    virtual void add_noise(
        ModelParameters& params,
        const DPConfig& config
    ) = 0;

    virtual double compute_privacy_loss(
        const DPConfig& config,
        int num_rounds
    ) = 0;
};

// 高斯机制
class GaussianMechanism : public DifferentialPrivacy {
private:
    std::mt19937 rng_;
    std::normal_distribution<float> dist_;

public:
    GaussianMechanism() : rng_(std::random_device{}()), dist_(0.0f, 1.0f) {}

    void add_noise(
        ModelParameters& params,
        const DPConfig& config
    ) override {
        float sigma = config.noise_multiplier * config.clip_norm;

        // 对权重添加高斯噪声
        for (auto& layer : params.weights) {
            for (auto& w : layer) {
                w += dist_(rng_) * sigma;
            }
        }

        // 对偏置添加高斯噪声
        for (auto& layer : params.biases) {
            for (auto& b : layer) {
                b += dist_(rng_) * sigma;
            }
        }
    }

    double compute_privacy_loss(
        const DPConfig& config,
        int num_rounds
    ) override {
        // 使用高级组合定理
        double sigma = config.noise_multiplier;
        double epsilon_per_round = config.budget.sensitivity / sigma;

        // 高级组合
        double epsilon_total = epsilon_per_round * std::sqrt(2.0 * num_rounds *
            std::log(1.0 / config.budget.delta));

        return epsilon_total;
    }
};

// 拉普拉斯机制
class LaplaceMechanism : public DifferentialPrivacy {
private:
    std::mt19937 rng_;
    std::uniform_real_distribution<float> uniform_;

public:
    LaplaceMechanism() : rng_(std::random_device{}()), uniform_(0.0f, 1.0f) {}

    void add_noise(
        ModelParameters& params,
        const DPConfig& config
    ) override {
        float scale = config.budget.sensitivity / config.budget.epsilon;

        for (auto& layer : params.weights) {
            for (auto& w : layer) {
                float u = uniform_(rng_) - 0.5f;
                w += scale * (u > 0 ? 1.0f : -1.0f) * std::log(1.0f - 2.0f * std::abs(u));
            }
        }

        for (auto& layer : params.biases) {
            for (auto& b : layer) {
                float u = uniform_(rng_) - 0.5f;
                b += scale * (u > 0 ? 1.0f : -1.0f) * std::log(1.0f - 2.0f * std::abs(u));
            }
        }
    }

    double compute_privacy_loss(
        const DPConfig& config,
        int num_rounds
    ) override {
        // 拉普拉斯机制的组合
        return config.budget.epsilon * num_rounds;
    }
};

// 梯度裁剪
class GradientClipper {
public:
    static void clip_gradients(
        Gradients& gradients,
        float clip_norm
    ) {
        // 计算梯度范数
        float norm = 0.0f;
        for (const auto& layer : gradients.weights) {
            for (float g : layer) {
                norm += g * g;
            }
        }
        norm = std::sqrt(norm);

        // 裁剪
        if (norm > clip_norm) {
            float scale = clip_norm / norm;
            for (auto& layer : gradients.weights) {
                for (auto& g : layer) {
                    g *= scale;
                }
            }
            for (auto& layer : gradients.biases) {
                for (auto& g : layer) {
                    g *= scale;
                }
            }
        }
    }

    static float compute_norm(const Gradients& gradients) {
        float norm = 0.0f;
        for (const auto& layer : gradients.weights) {
            for (float g : layer) {
                norm += g * g;
            }
        }
        return std::sqrt(norm);
    }
};

// 同态加密（简化接口）
class HomomorphicEncryption {
public:
    virtual ~HomomorphicEncryption() = default;

    virtual std::vector<uint64_t> encrypt(const std::vector<float>& plaintext) = 0;
    virtual std::vector<float> decrypt(const std::vector<uint64_t>& ciphertext) = 0;

    virtual std::vector<uint64_t> add_encrypted(
        const std::vector<uint64_t>& a,
        const std::vector<uint64_t>& b
    ) = 0;

    virtual std::vector<uint64_t> multiply_plain(
        const std::vector<uint64_t>& ciphertext,
        float scalar
    ) = 0;
};

// Paillier同态加密（简化实现）
class PaillierEncryption : public HomomorphicEncryption {
private:
    uint64_t n_;  // 公钥模数
    uint64_t g_;  // 生成元
    uint64_t lambda_; // 私钥
    uint64_t mu_;     // 私钥
    std::mt19937_64 rng_;

    uint64_t mod_pow(uint64_t base, uint64_t exp, uint64_t mod) {
        uint64_t result = 1;
        base %= mod;
        while (exp > 0) {
            if (exp & 1) result = (result * base) % mod;
            base = (base * base) % mod;
            exp >>= 1;
        }
        return result;
    }

public:
    PaillierEncryption(uint64_t key_size = 1024)
        : rng_(std::random_device{}()) {
        // 简化的密钥生成（实际应使用大素数）
        n_ = (1ULL << 32) - 5; // 伪素数
        g_ = n_ + 1;
        lambda_ = n_ - 1;
        mu_ = 1;
    }

    std::vector<uint64_t> encrypt(const std::vector<float>& plaintext) override {
        std::vector<uint64_t> ciphertext;
        ciphertext.reserve(plaintext.size());

        for (float val : plaintext) {
            // 将浮点数编码为整数
            int64_t m = static_cast<int64_t>(val * 1000000);
            uint64_t um = static_cast<uint64_t>(m);

            // Paillier加密: c = g^m * r^n mod n^2
            uint64_t r = rng_() % n_;
            uint64_t n_sq = n_ * n_;
            uint64_t c = (mod_pow(g_, um, n_sq) * mod_pow(r, n_, n_sq)) % n_sq;

            ciphertext.push_back(c);
        }

        return ciphertext;
    }

    std::vector<float> decrypt(const std::vector<uint64_t>& ciphertext) override {
        std::vector<float> plaintext;
        plaintext.reserve(ciphertext.size());

        for (uint64_t c : ciphertext) {
            // Paillier解密: m = L(c^lambda mod n^2) * mu mod n
            uint64_t n_sq = n_ * n_;
            uint64_t x = mod_pow(c, lambda_, n_sq);
            uint64_t l = (x - 1) / n_;
            int64_t m = static_cast<int64_t>((l * mu_) % n_);

            plaintext.push_back(static_cast<float>(m) / 1000000.0f);
        }

        return plaintext;
    }

    std::vector<uint64_t> add_encrypted(
        const std::vector<uint64_t>& a,
        const std::vector<uint64_t>& b
    ) override {
        std::vector<uint64_t> result;
        result.reserve(a.size());

        uint64_t n_sq = n_ * n_;
        for (size_t i = 0; i < a.size(); ++i) {
            // 同态加法: E(m1 + m2) = E(m1) * E(m2) mod n^2
            result.push_back((a[i] * b[i]) % n_sq);
        }

        return result;
    }

    std::vector<uint64_t> multiply_plain(
        const std::vector<uint64_t>& ciphertext,
        float scalar
    ) override {
        std::vector<uint64_t> result;
        result.reserve(ciphertext.size());

        int64_t k = static_cast<int64_t>(scalar * 1000000);
        uint64_t uk = static_cast<uint64_t>(k);
        uint64_t n_sq = n_ * n_;

        for (uint64_t c : ciphertext) {
            // 同态标量乘法: E(k*m) = E(m)^k mod n^2
            result.push_back(mod_pow(c, uk, n_sq));
        }

        return result;
    }
};

// 秘密共享
class SecretSharing {
public:
    // Shamir秘密共享
    static std::vector<std::vector<float>> share_secret(
        const std::vector<float>& secret,
        int num_shares,
        int threshold
    ) {
        std::mt19937 rng(std::random_device{}());
        std::uniform_real_distribution<float> dist(-1000.0f, 1000.0f);

        std::vector<std::vector<float>> shares(num_shares);

        for (float s : secret) {
            // 生成随机多项式系数
            std::vector<float> coeffs(threshold);
            coeffs[0] = s; // 常数项是秘密
            for (int i = 1; i < threshold; ++i) {
                coeffs[i] = dist(rng);
            }

            // 计算每个参与方的份额
            for (int i = 0; i < num_shares; ++i) {
                float x = static_cast<float>(i + 1);
                float y = coeffs[0];
                float x_pow = x;

                for (int j = 1; j < threshold; ++j) {
                    y += coeffs[j] * x_pow;
                    x_pow *= x;
                }

                shares[i].push_back(y);
            }
        }

        return shares;
    }

    // 重构秘密
    static std::vector<float> reconstruct_secret(
        const std::vector<std::vector<float>>& shares,
        int threshold
    ) {
        if (shares.size() < static_cast<size_t>(threshold)) {
            return {};
        }

        std::vector<float> secret;
        size_t secret_len = shares[0].size();
        secret.reserve(secret_len);

        for (size_t idx = 0; idx < secret_len; ++idx) {
            float result = 0.0f;

            // 拉格朗日插值
            for (int i = 0; i < threshold; ++i) {
                float xi = static_cast<float>(i + 1);
                float yi = shares[i][idx];
                float li = 1.0f;

                for (int j = 0; j < threshold; ++j) {
                    if (i != j) {
                        float xj = static_cast<float>(j + 1);
                        li *= (0.0f - xj) / (xi - xj);
                    }
                }

                result += yi * li;
            }

            secret.push_back(result);
        }

        return secret;
    }

    // 加法秘密共享（更简单但常用）
    static std::vector<std::vector<float>> additive_share(
        const std::vector<float>& secret,
        int num_shares
    ) {
        std::mt19937 rng(std::random_device{}());
        std::uniform_real_distribution<float> dist(-1000.0f, 1000.0f);

        std::vector<std::vector<float>> shares(num_shares);

        for (float s : secret) {
            float sum = 0.0f;

            // 生成n-1个随机份额
            for (int i = 0; i < num_shares - 1; ++i) {
                float share = dist(rng);
                shares[i].push_back(share);
                sum += share;
            }

            // 最后一个份额使得总和等于秘密
            shares[num_shares - 1].push_back(s - sum);
        }

        return shares;
    }

    // 重构加法秘密共享
    static std::vector<float> reconstruct_additive(
        const std::vector<std::vector<float>>& shares
    ) {
        if (shares.empty()) return {};

        std::vector<float> secret(shares[0].size(), 0.0f);

        for (const auto& share : shares) {
            for (size_t i = 0; i < share.size(); ++i) {
                secret[i] += share[i];
            }
        }

        return secret;
    }
};

// 零知识证明（简化接口）
class ZeroKnowledgeProof {
public:
    struct Proof {
        std::vector<uint64_t> commitments;
        std::vector<uint64_t> responses;
        std::vector<uint64_t> challenges;
    };

    // 生成证明：证明知道某个秘密而不泄露秘密本身
    static Proof generate_proof(
        const std::vector<float>& secret,
        const std::vector<float>& public_value
    ) {
        Proof proof;
        std::mt19937_64 rng(std::random_device{}());

        // Schnorr协议的简化版本
        for (size_t i = 0; i < secret.size(); ++i) {
            // 生成随机数
            uint64_t r = rng();
            proof.commitments.push_back(r);

            // 生成挑战
            uint64_t c = rng() % 1000000;
            proof.challenges.push_back(c);

            // 生成响应
            uint64_t s_int = static_cast<uint64_t>(secret[i] * 1000000);
            uint64_t response = r + c * s_int;
            proof.responses.push_back(response);
        }

        return proof;
    }

    // 验证证明
    static bool verify_proof(
        const Proof& proof,
        const std::vector<float>& public_value
    ) {
        if (proof.commitments.size() != proof.responses.size() ||
            proof.responses.size() != proof.challenges.size()) {
            return false;
        }

        // 简化的验证逻辑
        for (size_t i = 0; i < proof.commitments.size(); ++i) {
            // 在实际实现中，这里会验证承诺和响应的一致性
            if (proof.responses[i] < proof.commitments[i]) {
                return false;
            }
        }

        return true;
    }
};

// 安全聚合协议
class SecureAggregation {
private:
    int num_clients_;
    int threshold_;
    std::unique_ptr<SecretSharing> secret_sharing_;

public:
    SecureAggregation(int num_clients, int threshold)
        : num_clients_(num_clients), threshold_(threshold),
          secret_sharing_(std::make_unique<SecretSharing>()) {}

    // 客户端加密其更新
    std::vector<std::vector<float>> encrypt_update(
        const ModelParameters& update,
        int client_id
    ) {
        // 将模型参数展平
        std::vector<float> flat_params;
        for (const auto& layer : update.weights) {
            flat_params.insert(flat_params.end(), layer.begin(), layer.end());
        }

        // 使用秘密共享
        return SecretSharing::additive_share(flat_params, num_clients_);
    }

    // 服务器聚合加密的更新
    ModelParameters aggregate_encrypted(
        const std::vector<std::vector<std::vector<float>>>& encrypted_updates,
        const ModelParameters& template_model
    ) {
        if (encrypted_updates.size() < static_cast<size_t>(threshold_)) {
            return template_model;
        }

        // 聚合所有份额
        std::vector<std::vector<float>> aggregated_shares(num_clients_);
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
        auto aggregated_flat = SecretSharing::reconstruct_additive(aggregated_shares);

        // 重构模型参数
        ModelParameters result = template_model;
        size_t idx = 0;
        for (auto& layer : result.weights) {
            for (auto& w : layer) {
                if (idx < aggregated_flat.size()) {
                    w = aggregated_flat[idx++];
                }
            }
        }

        return result;
    }
};

// 隐私预算管理器
class PrivacyBudgetManager {
private:
    PrivacyBudget total_budget_;
    PrivacyBudget spent_budget_;
    std::vector<double> round_epsilons_;

public:
    explicit PrivacyBudgetManager(const PrivacyBudget& budget)
        : total_budget_(budget) {
        spent_budget_.epsilon = 0.0;
        spent_budget_.delta = 0.0;
        spent_budget_.sensitivity = budget.sensitivity;
        spent_budget_.composition_rounds = 0;
    }

    bool can_spend(double epsilon, double delta) const {
        return (spent_budget_.epsilon + epsilon <= total_budget_.epsilon) &&
               (spent_budget_.delta + delta <= total_budget_.delta);
    }

    void spend(double epsilon, double delta) {
        spent_budget_.epsilon += epsilon;
        spent_budget_.delta += delta;
        spent_budget_.composition_rounds++;
        round_epsilons_.push_back(epsilon);
    }

    PrivacyBudget get_remaining() const {
        PrivacyBudget remaining = total_budget_;
        remaining.epsilon -= spent_budget_.epsilon;
        remaining.delta -= spent_budget_.delta;
        remaining.composition_rounds = total_budget_.composition_rounds -
                                      spent_budget_.composition_rounds;
        return remaining;
    }

    double get_spent_epsilon() const { return spent_budget_.epsilon; }
    double get_spent_delta() const { return spent_budget_.delta; }

    // 使用Renyi差分隐私进行更精确的组合
    double compute_rdp_epsilon(double alpha) const {
        double rdp = 0.0;
        for (double eps : round_epsilons_) {
            rdp += eps * eps / (2.0 * alpha);
        }
        return rdp;
    }
};

} // namespace privacy
} // namespace federated
} // namespace hala

