#pragma once

#include "../tensor.h"
#include "../federated_types.h"
#include <vector>
#include <random>
#include <cmath>
#include <algorithm>

namespace hala {
namespace federated {
namespace privacy {

// 差分隐私机制
template<typename T>
class DifferentialPrivacy {
public:
    DifferentialPrivacy(double epsilon, double delta, double sensitivity = 1.0)
        : epsilon_(epsilon), delta_(delta), sensitivity_(sensitivity),
          rng_(std::random_device{}()) {}

    // 高斯机制
    Tensor<T> add_gaussian_noise(const Tensor<T>& data, double clip_norm) {
        // 计算噪声标准差: sigma = sqrt(2*ln(1.25/delta)) * sensitivity / epsilon
        double sigma = std::sqrt(2.0 * std::log(1.25 / delta_)) * sensitivity_ / epsilon_;

        Tensor<T> noisy_data = data.clone();
        std::normal_distribution<double> dist(0.0, sigma);

        for (size_t i = 0; i < noisy_data.size(); ++i) {
            noisy_data[i] += static_cast<T>(dist(rng_));
        }

        return noisy_data;
    }

    // 拉普拉斯机制
    Tensor<T> add_laplace_noise(const Tensor<T>& data) {
        double scale = sensitivity_ / epsilon_;

        Tensor<T> noisy_data = data.clone();
        std::uniform_real_distribution<double> uniform(0.0, 1.0);

        for (size_t i = 0; i < noisy_data.size(); ++i) {
            double u = uniform(rng_) - 0.5;
            double noise = -scale * std::copysign(1.0, u) * std::log(1.0 - 2.0 * std::abs(u));
            noisy_data[i] += static_cast<T>(noise);
        }

        return noisy_data;
    }

    // 梯度裁剪
    Tensor<T> clip_gradient(const Tensor<T>& gradient, double max_norm) {
        double grad_norm = gradient.norm();

        if (grad_norm > max_norm) {
            return gradient * (max_norm / grad_norm);
        }

        return gradient.clone();
    }

    // DP-SGD: 差分隐私随机梯度下降
    ModelParameters<T> dp_aggregate(
        const std::vector<ClientUpdate<T>>& updates,
        double clip_norm,
        PrivacyBudget& budget
    ) {
        if (updates.empty()) {
            throw std::runtime_error("No client updates to aggregate");
        }

        ModelParameters<T> global_model;

        // 裁剪每个客户端的梯度
        std::vector<ModelParameters<T>> clipped_updates;
        for (const auto& update : updates) {
            ModelParameters<T> clipped;

            for (const auto& [name, param] : update.parameters.weights) {
                clipped.weights[name] = clip_gradient(param, clip_norm);
            }

            clipped_updates.push_back(clipped);
        }

        // 聚合裁剪后的梯度
        int total_samples = 0;
        for (const auto& update : updates) {
            total_samples += update.num_samples;
        }

        for (size_t i = 0; i < clipped_updates.size(); ++i) {
            double weight = static_cast<double>(updates[i].num_samples) / total_samples;

            for (const auto& [name, param] : clipped_updates[i].weights) {
                if (global_model.weights.find(name) == global_model.weights.end()) {
                    global_model.weights[name] = param * weight;
                } else {
                    global_model.weights[name] += param * weight;
                }
            }
        }

        // 添加噪声
        for (auto& [name, param] : global_model.weights) {
            param = add_gaussian_noise(param, clip_norm);
        }

        // 更新隐私预算
        budget.spent_epsilon += epsilon_;
        budget.num_queries++;

        global_model.version++;
        return global_model;
    }

    // 本地差分隐私
    Tensor<T> local_dp(const Tensor<T>& data, double local_epsilon) {
        double local_sensitivity = sensitivity_;
        double sigma = local_sensitivity / local_epsilon;

        Tensor<T> noisy_data = data.clone();
        std::normal_distribution<double> dist(0.0, sigma);

        for (size_t i = 0; i < noisy_data.size(); ++i) {
            noisy_data[i] += static_cast<T>(dist(rng_));
        }

        return noisy_data;
    }

    // 隐私会计
    double compute_privacy_spent(int num_steps, int batch_size, int dataset_size) {
        // 使用矩生成函数方法计算隐私损失
        double q = static_cast<double>(batch_size) / dataset_size;
        double sigma = std::sqrt(2.0 * std::log(1.25 / delta_)) * sensitivity_ / epsilon_;

        // 简化的隐私会计
        double alpha = 1.0 + q * q / (2.0 * sigma * sigma);
        return num_steps * std::log(alpha);
    }

private:
    double epsilon_;
    double delta_;
    double sensitivity_;
    std::mt19937 rng_;
};

// 同态加密（简化版本）
template<typename T>
class HomomorphicEncryption {
public:
    HomomorphicEncryption(int key_size = 2048) : key_size_(key_size) {
        generate_keys();
    }

    // 加密
    std::vector<uint64_t> encrypt(const Tensor<T>& data) {
        std::vector<uint64_t> ciphertext;
        ciphertext.reserve(data.size());

        for (size_t i = 0; i < data.size(); ++i) {
            // 简化的加密：实际应使用真正的同态加密库（如SEAL）
            uint64_t plaintext = static_cast<uint64_t>(data[i] * 1000);
            uint64_t encrypted = (plaintext * public_key_) % modulus_;
            ciphertext.push_back(encrypted);
        }

        return ciphertext;
    }

    // 解密
    Tensor<T> decrypt(const std::vector<uint64_t>& ciphertext,
                      const std::vector<size_t>& shape) {
        Tensor<T> data(shape);

        for (size_t i = 0; i < ciphertext.size(); ++i) {
            // 简化的解密
            uint64_t decrypted = (ciphertext[i] * private_key_) % modulus_;
            data[i] = static_cast<T>(decrypted) / 1000.0;
        }

        return data;
    }

    // 同态加法
    std::vector<uint64_t> homomorphic_add(
        const std::vector<uint64_t>& ct1,
        const std::vector<uint64_t>& ct2
    ) {
        if (ct1.size() != ct2.size()) {
            throw std::runtime_error("Ciphertext size mismatch");
        }

        std::vector<uint64_t> result;
        result.reserve(ct1.size());

        for (size_t i = 0; i < ct1.size(); ++i) {
            result.push_back((ct1[i] + ct2[i]) % modulus_);
        }

        return result;
    }

    // 同态标量乘法
    std::vector<uint64_t> homomorphic_multiply_scalar(
        const std::vector<uint64_t>& ct,
        uint64_t scalar
    ) {
        std::vector<uint64_t> result;
        result.reserve(ct.size());

        for (size_t i = 0; i < ct.size(); ++i) {
            result.push_back((ct[i] * scalar) % modulus_);
        }

        return result;
    }

private:
    void generate_keys() {
        // 简化的密钥生成
        std::random_device rd;
        std::mt19937_64 gen(rd());
        std::uniform_int_distribution<uint64_t> dist(1, modulus_ - 1);

        private_key_ = dist(gen);
        public_key_ = dist(gen);
    }

    int key_size_;
    uint64_t public_key_;
    uint64_t private_key_;
    static constexpr uint64_t modulus_ = (1ULL << 32) - 1;
};

// 秘密共享
template<typename T>
class SecretSharing {
public:
    SecretSharing(int num_parties, int threshold)
        : num_parties_(num_parties), threshold_(threshold),
          rng_(std::random_device{}()) {}

    // Shamir秘密共享
    std::vector<Tensor<T>> share_secret(const Tensor<T>& secret) {
        std::vector<Tensor<T>> shares;

        for (int i = 0; i < num_parties_; ++i) {
            Tensor<T> share(secret.shape());

            // 为每个元素生成份额
            for (size_t j = 0; j < secret.size(); ++j) {
                share[j] = generate_share(secret[j], i + 1);
            }

            shares.push_back(share);
        }

        return shares;
    }

    // 重构秘密
    Tensor<T> reconstruct_secret(const std::vector<Tensor<T>>& shares) {
        if (shares.size() < static_cast<size_t>(threshold_)) {
            throw std::runtime_error("Not enough shares to reconstruct");
        }

        Tensor<T> secret(shares[0].shape());

        for (size_t i = 0; i < secret.size(); ++i) {
            std::vector<T> share_values;
            for (const auto& share : shares) {
                share_values.push_back(share[i]);
            }

            secret[i] = lagrange_interpolation(share_values);
        }

        return secret;
    }

    // 加法同态性
    std::vector<Tensor<T>> add_shares(
        const std::vector<Tensor<T>>& shares1,
        const std::vector<Tensor<T>>& shares2
    ) {
        if (shares1.size() != shares2.size()) {
            throw std::runtime_error("Share count mismatch");
        }

        std::vector<Tensor<T>> result;
        for (size_t i = 0; i < shares1.size(); ++i) {
            result.push_back(shares1[i] + shares2[i]);
        }

        return result;
    }

private:
    T generate_share(T secret, int party_id) {
        // 简化的份额生成
        std::uniform_real_distribution<double> dist(-1.0, 1.0);
        T random_value = static_cast<T>(dist(rng_));

        // 使用多项式评估
        return secret + random_value * party_id;
    }

    T lagrange_interpolation(const std::vector<T>& values) {
        // 简化的拉格朗日插值
        T result = 0;
        int n = std::min(static_cast<int>(values.size()), threshold_);

        for (int i = 0; i < n; ++i) {
            T term = values[i];
            for (int j = 0; j < n; ++j) {
                if (i != j) {
                    term *= static_cast<T>(-j - 1) / static_cast<T>(i - j);
                }
            }
            result += term;
        }

        return result;
    }

    int num_parties_;
    int threshold_;
    std::mt19937 rng_;
};

// 安全多方计算
template<typename T>
class SecureMultiPartyComputation {
public:
    SecureMultiPartyComputation(int num_parties)
        : num_parties_(num_parties), secret_sharing_(num_parties, (num_parties + 1) / 2) {}

    // 安全聚合
    ModelParameters<T> secure_aggregate(const std::vector<ClientUpdate<T>>& updates) {
        if (updates.empty()) {
            throw std::runtime_error("No client updates to aggregate");
        }

        ModelParameters<T> global_model;

        // 对每个参数进行秘密共享和聚合
        for (const auto& [name, param] : updates[0].parameters.weights) {
            // 收集所有客户端的该参数
            std::vector<Tensor<T>> params;
            for (const auto& update : updates) {
                params.push_back(update.parameters.weights.at(name));
            }

            // 秘密共享每个参数
            std::vector<std::vector<Tensor<T>>> all_shares;
            for (const auto& p : params) {
                all_shares.push_back(secret_sharing_.share_secret(p));
            }

            // 聚合份额
            std::vector<Tensor<T>> aggregated_shares(num_parties_);
            for (int i = 0; i < num_parties_; ++i) {
                aggregated_shares[i] = all_shares[0][i];
                for (size_t j = 1; j < all_shares.size(); ++j) {
                    aggregated_shares[i] += all_shares[j][i];
                }
                aggregated_shares[i] *= (1.0 / params.size());
            }

            // 重构聚合结果
            global_model.weights[name] = secret_sharing_.reconstruct_secret(aggregated_shares);
        }

        global_model.version++;
        return global_model;
    }

private:
    int num_parties_;
    SecretSharing<T> secret_sharing_;
};

} // namespace privacy
} // namespace federated
} // namespace hala
