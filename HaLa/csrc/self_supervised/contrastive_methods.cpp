#include "contrastive_methods.hpp"
#include <cmath>
#include <algorithm>
#include <numeric>
#include <stdexcept>

namespace hala {
namespace self_supervised {

// SimCLR 实现
SimCLR::SimCLR(const Config& config) : config_(config) {}

float SimCLR::compute_nt_xent_loss(
    const std::vector<std::vector<float>>& embeddings_i,
    const std::vector<std::vector<float>>& embeddings_j) {

    int batch_size = embeddings_i.size();
    float total_loss = 0.0f;

    // 合并两个视图的嵌入
    std::vector<std::vector<float>> all_embeddings;
    all_embeddings.reserve(2 * batch_size);
    for (const auto& emb : embeddings_i) {
        all_embeddings.push_back(config_.normalize_embeddings ? normalize(emb) : emb);
    }
    for (const auto& emb : embeddings_j) {
        all_embeddings.push_back(config_.normalize_embeddings ? normalize(emb) : emb);
    }

    // 计算相似度矩阵
    auto sim_matrix = compute_similarity_matrix(all_embeddings);

    // 计算每个样本的损失
    for (int i = 0; i < batch_size; ++i) {
        // 正样本对：(i, i+batch_size) 和 (i+batch_size, i)
        float pos_sim_1 = sim_matrix[i][i + batch_size] / config_.temperature;
        float pos_sim_2 = sim_matrix[i + batch_size][i] / config_.temperature;

        // 计算分母（所有负样本）
        float sum_exp_1 = 0.0f;
        float sum_exp_2 = 0.0f;

        for (int j = 0; j < 2 * batch_size; ++j) {
            if (j != i) {
                sum_exp_1 += std::exp(sim_matrix[i][j] / config_.temperature);
            }
            if (j != i + batch_size) {
                sum_exp_2 += std::exp(sim_matrix[i + batch_size][j] / config_.temperature);
            }
        }

        // NT-Xent损失
        total_loss -= pos_sim_1 - std::log(sum_exp_1);
        total_loss -= pos_sim_2 - std::log(sum_exp_2);
    }

    return total_loss / (2.0f * batch_size);
}

std::vector<float> SimCLR::projection_head(const std::vector<float>& features) {
    // 简单的线性投影（实际应用中应该是MLP）
    std::vector<float> projection(config_.projection_dim);
    int feature_dim = features.size();

    for (int i = 0; i < config_.projection_dim; ++i) {
        float sum = 0.0f;
        for (int j = 0; j < feature_dim; ++j) {
            sum += features[j];  // 简化版本
        }
        projection[i] = sum / feature_dim;
    }

    return projection;
}

std::vector<float> SimCLR::normalize(const std::vector<float>& embedding) {
    float norm = 0.0f;
    for (float val : embedding) {
        norm += val * val;
    }
    norm = std::sqrt(norm) + 1e-8f;

    std::vector<float> normalized(embedding.size());
    for (size_t i = 0; i < embedding.size(); ++i) {
        normalized[i] = embedding[i] / norm;
    }
    return normalized;
}

std::vector<std::vector<float>> SimCLR::compute_similarity_matrix(
    const std::vector<std::vector<float>>& embeddings) {

    int n = embeddings.size();
    std::vector<std::vector<float>> sim_matrix(n, std::vector<float>(n, 0.0f));

    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            sim_matrix[i][j] = cosine_similarity(embeddings[i], embeddings[j]);
        }
    }

    return sim_matrix;
}

float SimCLR::cosine_similarity(const std::vector<float>& a,
                                const std::vector<float>& b) {
    float dot = 0.0f, norm_a = 0.0f, norm_b = 0.0f;
    for (size_t i = 0; i < a.size(); ++i) {
        dot += a[i] * b[i];
        norm_a += a[i] * a[i];
        norm_b += b[i] * b[i];
    }
    return dot / (std::sqrt(norm_a) * std::sqrt(norm_b) + 1e-8f);
}

// MoCo 实现
MoCo::MoCo(const Config& config) : config_(config) {
    queue_storage_.reserve(config_.queue_size);
}

float MoCo::compute_loss(
    const std::vector<float>& query,
    const std::vector<float>& key_positive,
    const std::vector<std::vector<float>>& key_negatives) {

    // 正样本相似度
    float pos_sim = compute_similarity(query, key_positive) / config_.temperature;

    // 负样本相似度
    float sum_exp = std::exp(pos_sim);
    for (const auto& key_neg : key_negatives) {
        float neg_sim = compute_similarity(query, key_neg) / config_.temperature;
        sum_exp += std::exp(neg_sim);
    }

    // 从队列中获取额外的负样本
    for (const auto& queue_key : queue_storage_) {
        float neg_sim = compute_similarity(query, queue_key) / config_.temperature;
        sum_exp += std::exp(neg_sim);
    }

    return -pos_sim + std::log(sum_exp);
}

void MoCo::update_momentum_encoder(
    const std::vector<float>& encoder_params,
    std::vector<float>& momentum_params) {

    for (size_t i = 0; i < encoder_params.size(); ++i) {
        momentum_params[i] = config_.momentum * momentum_params[i] +
                            (1.0f - config_.momentum) * encoder_params[i];
    }
}

void MoCo::enqueue_and_dequeue(const std::vector<std::vector<float>>& keys) {
    for (const auto& key : keys) {
        if (queue_storage_.size() >= static_cast<size_t>(config_.queue_size)) {
            queue_storage_.erase(queue_storage_.begin());
        }
        queue_storage_.push_back(key);
    }
}

const std::vector<std::vector<float>>& MoCo::get_queue() const {
    return queue_storage_;
}

void MoCo::clear_queue() {
    queue_storage_.clear();
}

float MoCo::compute_similarity(const std::vector<float>& a,
                               const std::vector<float>& b) {
    float dot = 0.0f;
    for (size_t i = 0; i < a.size(); ++i) {
        dot += a[i] * b[i];
    }
    return dot;
}

// BYOL 实现
BYOL::BYOL(const Config& config) : config_(config) {}

float BYOL::compute_loss(const std::vector<float>& online_pred,
                        const std::vector<float>& target_proj) {

    auto norm_pred = normalize(online_pred);
    auto norm_target = normalize(target_proj);

    return mean_squared_error(norm_pred, norm_target);
}

std::vector<float> BYOL::prediction_head(const std::vector<float>& projection) {
    // 简化的预测头（实际应该是MLP）
    std::vector<float> prediction(config_.prediction_dim);
    for (size_t i = 0; i < prediction.size() && i < projection.size(); ++i) {
        prediction[i] = projection[i];
    }
    return prediction;
}

std::vector<float> BYOL::projection_head(const std::vector<float>& features) {
    // 简化的投影头
    std::vector<float> projection(config_.projection_dim);
    for (size_t i = 0; i < projection.size() && i < features.size(); ++i) {
        projection[i] = features[i];
    }
    return projection;
}

void BYOL::update_target_network(
    const std::vector<float>& online_params,
    std::vector<float>& target_params) {

    for (size_t i = 0; i < online_params.size(); ++i) {
        target_params[i] = config_.momentum * target_params[i] +
                          (1.0f - config_.momentum) * online_params[i];
    }
}

std::vector<float> BYOL::normalize(const std::vector<float>& vec) {
    float norm = 0.0f;
    for (float val : vec) {
        norm += val * val;
    }
    norm = std::sqrt(norm) + 1e-8f;

    std::vector<float> normalized(vec.size());
    for (size_t i = 0; i < vec.size(); ++i) {
        normalized[i] = vec[i] / norm;
    }
    return normalized;
}

float BYOL::mean_squared_error(const std::vector<float>& pred,
                               const std::vector<float>& target) {
    float mse = 0.0f;
    for (size_t i = 0; i < pred.size(); ++i) {
        float diff = pred[i] - target[i];
        mse += diff * diff;
    }
    return mse / pred.size();
}

// SwAV 实现
SwAV::SwAV(const Config& config) : config_(config) {}

float SwAV::compute_loss(
    const std::vector<std::vector<float>>& embeddings,
    const std::vector<std::vector<float>>& prototypes) {

    auto codes = compute_codes(embeddings, prototypes);
    auto scores = compute_similarity_scores(embeddings, prototypes);

    float total_loss = 0.0f;
    for (size_t i = 0; i < embeddings.size(); ++i) {
        total_loss += cross_entropy_loss(scores[i], codes[i]);
    }

    return total_loss / embeddings.size();
}

std::vector<std::vector<float>> SwAV::sinkhorn_knopp(
    const std::vector<std::vector<float>>& scores) {

    int batch_size = scores.size();
    int num_prototypes = scores[0].size();

    // 初始化Q
    std::vector<std::vector<float>> Q = scores;

    // Sinkhorn-Knopp迭代
    for (int iter = 0; iter < config_.sinkhorn_iterations; ++iter) {
        // 行归一化
        for (int i = 0; i < batch_size; ++i) {
            float sum = 0.0f;
            for (int j = 0; j < num_prototypes; ++j) {
                sum += std::exp(Q[i][j] / config_.epsilon);
            }
            for (int j = 0; j < num_prototypes; ++j) {
                Q[i][j] = std::exp(Q[i][j] / config_.epsilon) / sum;
            }
        }

        // 列归一化
        for (int j = 0; j < num_prototypes; ++j) {
            float sum = 0.0f;
            for (int i = 0; i < batch_size; ++i) {
                sum += Q[i][j];
            }
            for (int i = 0; i < batch_size; ++i) {
                Q[i][j] = Q[i][j] / (sum + 1e-8f) * batch_size;
            }
        }
    }

    return Q;
}

void SwAV::update_prototypes(
    const std::vector<std::vector<float>>& embeddings,
    std::vector<std::vector<float>>& prototypes) {

    // 使用K-means更新原型
    int num_prototypes = prototypes.size();
    int embedding_dim = embeddings[0].size();

    std::vector<std::vector<float>> new_prototypes(num_prototypes,
                                                   std::vector<float>(embedding_dim, 0.0f));
    std::vector<int> counts(num_prototypes, 0);

    // 分配样本到最近的原型
    for (const auto& emb : embeddings) {
        int nearest = 0;
        float max_sim = -1e9f;

        for (int i = 0; i < num_prototypes; ++i) {
            float sim = 0.0f;
            for (int j = 0; j < embedding_dim; ++j) {
                sim += emb[j] * prototypes[i][j];
            }
            if (sim > max_sim) {
                max_sim = sim;
                nearest = i;
            }
        }

        for (int j = 0; j < embedding_dim; ++j) {
            new_prototypes[nearest][j] += emb[j];
        }
        counts[nearest]++;
    }

    // 平均并归一化
    for (int i = 0; i < num_prototypes; ++i) {
        if (counts[i] > 0) {
            float norm = 0.0f;
            for (int j = 0; j < embedding_dim; ++j) {
                new_prototypes[i][j] /= counts[i];
                norm += new_prototypes[i][j] * new_prototypes[i][j];
            }
            norm = std::sqrt(norm) + 1e-8f;
            for (int j = 0; j < embedding_dim; ++j) {
                prototypes[i][j] = new_prototypes[i][j] / norm;
            }
        }
    }
}

std::vector<std::vector<float>> SwAV::compute_codes(
    const std::vector<std::vector<float>>& embeddings,
    const std::vector<std::vector<float>>& prototypes) {

    auto scores = compute_similarity_scores(embeddings, prototypes);
    return sinkhorn_knopp(scores);
}

float SwAV::cross_entropy_loss(const std::vector<float>& pred,
                               const std::vector<float>& target) {
    float loss = 0.0f;
    for (size_t i = 0; i < pred.size(); ++i) {
        loss -= target[i] * std::log(pred[i] + 1e-8f);
    }
    return loss;
}

std::vector<std::vector<float>> SwAV::compute_similarity_scores(
    const std::vector<std::vector<float>>& embeddings,
    const std::vector<std::vector<float>>& prototypes) {

    int batch_size = embeddings.size();
    int num_prototypes = prototypes.size();
    int embedding_dim = embeddings[0].size();

    std::vector<std::vector<float>> scores(batch_size,
                                          std::vector<float>(num_prototypes, 0.0f));

    for (int i = 0; i < batch_size; ++i) {
        for (int j = 0; j < num_prototypes; ++j) {
            float sim = 0.0f;
            for (int k = 0; k < embedding_dim; ++k) {
                sim += embeddings[i][k] * prototypes[j][k];
            }
            scores[i][j] = sim / config_.temperature;
        }
    }

    return scores;
}

// BarlowTwins 实现
BarlowTwins::BarlowTwins(const Config& config) : config_(config) {}

float BarlowTwins::compute_loss(
    const std::vector<std::vector<float>>& embeddings_a,
    const std::vector<std::vector<float>>& embeddings_b) {

    // 批归一化
    auto norm_a = config_.normalize_embeddings ? batch_normalize(embeddings_a) : embeddings_a;
    auto norm_b = config_.normalize_embeddings ? batch_normalize(embeddings_b) : embeddings_b;

    // 计算交叉相关矩阵
    auto cross_corr = compute_cross_correlation(norm_a, norm_b);

    // 计算损失
    float loss = 0.0f;
    int dim = cross_corr.size();

    for (int i = 0; i < dim; ++i) {
        for (int j = 0; j < dim; ++j) {
            if (i == j) {
                // 对角项：希望接近1
                loss += (cross_corr[i][j] - 1.0f) * (cross_corr[i][j] - 1.0f);
            } else {
                // 非对角项：希望接近0
                loss += config_.lambda * cross_corr[i][j] * cross_corr[i][j];
            }
        }
    }

    return loss;
}

std::vector<std::vector<float>> BarlowTwins::compute_cross_correlation(
    const std::vector<std::vector<float>>& embeddings_a,
    const std::vector<std::vector<float>>& embeddings_b) {

    int batch_size = embeddings_a.size();
    int dim = embeddings_a[0].size();

    std::vector<std::vector<float>> cross_corr(dim, std::vector<float>(dim, 0.0f));

    // 计算交叉相关
    for (int i = 0; i < dim; ++i) {
        for (int j = 0; j < dim; ++j) {
            float corr = 0.0f;
            for (int b = 0; b < batch_size; ++b) {
                corr += embeddings_a[b][i] * embeddings_b[b][j];
            }
            cross_corr[i][j] = corr / batch_size;
        }
    }

    return cross_corr;
}

std::vector<float> BarlowTwins::projection_head(const std::vector<float>& features) {
    std::vector<float> projection(config_.projection_dim);
    for (size_t i = 0; i < projection.size() && i < features.size(); ++i) {
        projection[i] = features[i];
    }
    return projection;
}

std::vector<std::vector<float>> BarlowTwins::batch_normalize(
    const std::vector<std::vector<float>>& embeddings) {

    auto mean = compute_mean(embeddings);
    auto std = compute_std(embeddings, mean);

    std::vector<std::vector<float>> normalized = embeddings;
    for (auto& emb : normalized) {
        for (size_t i = 0; i < emb.size(); ++i) {
            emb[i] = (emb[i] - mean[i]) / (std[i] + 1e-8f);
        }
    }

    return normalized;
}

std::vector<float> BarlowTwins::compute_mean(
    const std::vector<std::vector<float>>& embeddings) {

    int dim = embeddings[0].size();
    std::vector<float> mean(dim, 0.0f);

    for (const auto& emb : embeddings) {
        for (int i = 0; i < dim; ++i) {
            mean[i] += emb[i];
        }
    }

    for (int i = 0; i < dim; ++i) {
        mean[i] /= embeddings.size();
    }

    return mean;
}

std::vector<float> BarlowTwins::compute_std(
    const std::vector<std::vector<float>>& embeddings,
    const std::vector<float>& mean) {

    int dim = embeddings[0].size();
    std::vector<float> std(dim, 0.0f);

    for (const auto& emb : embeddings) {
        for (int i = 0; i < dim; ++i) {
            float diff = emb[i] - mean[i];
            std[i] += diff * diff;
        }
    }

    for (int i = 0; i < dim; ++i) {
        std[i] = std::sqrt(std[i] / embeddings.size());
    }

    return std;
}

// ContrastiveLearningManager 实现
ContrastiveLearningManager::ContrastiveLearningManager()
    : current_method_(Method::SIMCLR) {}

void ContrastiveLearningManager::set_method(Method method) {
    current_method_ = method;
}

ContrastiveLearningManager::Method ContrastiveLearningManager::get_method() const {
    return current_method_;
}

void ContrastiveLearningManager::set_simclr(std::shared_ptr<SimCLR> framework) {
    simclr_ = framework;
}

void ContrastiveLearningManager::set_moco(std::shared_ptr<MoCo> framework) {
    moco_ = framework;
}

void ContrastiveLearningManager::set_byol(std::shared_ptr<BYOL> framework) {
    byol_ = framework;
}

void ContrastiveLearningManager::set_swav(std::shared_ptr<SwAV> framework) {
    swav_ = framework;
}

void ContrastiveLearningManager::set_barlow_twins(std::shared_ptr<BarlowTwins> framework) {
    barlow_twins_ = framework;
}

ContrastiveLearningManager::TrainingStats
ContrastiveLearningManager::get_stats() const {
    return stats_;
}

void ContrastiveLearningManager::update_stats(const TrainingStats& stats) {
    stats_ = stats;
}

void ContrastiveLearningManager::set_augmentation(const Augmentation& aug) {
    augmentation_ = aug;
}

ContrastiveLearningManager::Augmentation
ContrastiveLearningManager::get_augmentation() const {
    return augmentation_;
}

} // namespace self_supervised
} // namespace hala
