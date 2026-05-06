#include "pretraining_tasks.hpp"
#include <cmath>
#include <algorithm>
#include <numeric>
#include <stdexcept>

namespace hala {
namespace self_supervised {

// MaskedLanguageModel 实现
MaskedLanguageModel::MaskedLanguageModel(const Config& config)
    : config_(config), rng_(std::random_device{}()) {}

std::vector<int> MaskedLanguageModel::apply_mask(
    const std::vector<int>& input_ids,
    std::vector<int>& labels) {

    std::vector<int> masked_ids = input_ids;
    labels.resize(input_ids.size(), -100);  // -100 表示忽略

    std::uniform_real_distribution<float> dist(0.0f, 1.0f);
    std::uniform_int_distribution<int> vocab_dist(0, config_.vocab_size - 1);

    for (size_t i = 0; i < input_ids.size(); ++i) {
        if (dist(rng_) < config_.mask_prob) {
            labels[i] = input_ids[i];

            float prob = dist(rng_);
            if (prob < config_.replace_prob) {
                // 替换为[MASK]
                masked_ids[i] = config_.mask_token_id;
            } else if (prob < config_.replace_prob + config_.random_prob) {
                // 替换为随机token
                masked_ids[i] = vocab_dist(rng_);
            }
            // 否则保持原样
        }
    }

    return masked_ids;
}

float MaskedLanguageModel::compute_loss(
    const std::vector<float>& logits,
    const std::vector<int>& labels) {

    float loss = 0.0f;
    int count = 0;

    for (size_t i = 0; i < labels.size(); ++i) {
        if (labels[i] != -100) {
            // 交叉熵损失
            int label = labels[i];
            float max_logit = *std::max_element(
                logits.begin() + i * config_.vocab_size,
                logits.begin() + (i + 1) * config_.vocab_size);

            float sum_exp = 0.0f;
            for (int j = 0; j < config_.vocab_size; ++j) {
                sum_exp += std::exp(logits[i * config_.vocab_size + j] - max_logit);
            }

            float log_prob = logits[i * config_.vocab_size + label] - max_logit - std::log(sum_exp);
            loss -= log_prob;
            ++count;
        }
    }

    return count > 0 ? loss / count : 0.0f;
}

std::vector<int> MaskedLanguageModel::get_mask_positions(
    const std::vector<int>& input_ids) {

    std::vector<int> positions;
    for (size_t i = 0; i < input_ids.size(); ++i) {
        if (input_ids[i] == config_.mask_token_id) {
            positions.push_back(i);
        }
    }
    return positions;
}

// NextSentencePrediction 实现
NextSentencePrediction::NextSentencePrediction(const Config& config)
    : config_(config), rng_(std::random_device{}()) {}

NextSentencePrediction::SamplePair NextSentencePrediction::create_sample(
    const std::vector<std::vector<int>>& sentences,
    int current_idx) {

    SamplePair pair;
    pair.tokens_a = sentences[current_idx];

    std::uniform_real_distribution<float> dist(0.0f, 1.0f);

    if (dist(rng_) < config_.negative_ratio) {
        // 创建负样本
        std::uniform_int_distribution<int> idx_dist(0, sentences.size() - 1);
        int random_idx;
        do {
            random_idx = idx_dist(rng_);
        } while (random_idx == current_idx || random_idx == current_idx + 1);

        pair.tokens_b = sentences[random_idx];
        pair.is_next = false;
    } else {
        // 创建正样本
        if (current_idx + 1 < static_cast<int>(sentences.size())) {
            pair.tokens_b = sentences[current_idx + 1];
        } else {
            pair.tokens_b = sentences[current_idx];
        }
        pair.is_next = true;
    }

    return pair;
}

float NextSentencePrediction::compute_loss(
    const std::vector<float>& logits,
    bool is_next) {

    // 二分类交叉熵
    int label = is_next ? 1 : 0;
    float max_logit = std::max(logits[0], logits[1]);
    float sum_exp = std::exp(logits[0] - max_logit) + std::exp(logits[1] - max_logit);
    float log_prob = logits[label] - max_logit - std::log(sum_exp);

    return -log_prob;
}

// RotationPrediction 实现
RotationPrediction::RotationPrediction()
    : rng_(std::random_device{}()) {}

std::pair<std::vector<float>, RotationPrediction::Rotation>
RotationPrediction::apply_rotation(
    const std::vector<float>& image,
    int height, int width, int channels) {

    std::uniform_int_distribution<int> dist(0, 3);
    Rotation rotation = static_cast<Rotation>(dist(rng_));

    std::vector<float> rotated = rotate_image(image, height, width, channels, rotation);
    return {rotated, rotation};
}

float RotationPrediction::compute_loss(
    const std::vector<float>& logits,
    Rotation rotation) {

    int label = static_cast<int>(rotation);
    float max_logit = *std::max_element(logits.begin(), logits.end());

    float sum_exp = 0.0f;
    for (float logit : logits) {
        sum_exp += std::exp(logit - max_logit);
    }

    float log_prob = logits[label] - max_logit - std::log(sum_exp);
    return -log_prob;
}

std::vector<float> RotationPrediction::rotate_image(
    const std::vector<float>& image,
    int height, int width, int channels,
    Rotation rotation) {

    std::vector<float> rotated;

    switch (rotation) {
        case Rotation::ROTATE_0:
            return image;

        case Rotation::ROTATE_90:
            rotated.resize(image.size());
            for (int h = 0; h < height; ++h) {
                for (int w = 0; w < width; ++w) {
                    for (int c = 0; c < channels; ++c) {
                        int src_idx = (h * width + w) * channels + c;
                        int dst_idx = (w * height + (height - 1 - h)) * channels + c;
                        rotated[dst_idx] = image[src_idx];
                    }
                }
            }
            break;

        case Rotation::ROTATE_180:
            rotated.resize(image.size());
            for (size_t i = 0; i < image.size(); ++i) {
                rotated[image.size() - 1 - i] = image[i];
            }
            break;

        case Rotation::ROTATE_270:
            rotated.resize(image.size());
            for (int h = 0; h < height; ++h) {
                for (int w = 0; w < width; ++w) {
                    for (int c = 0; c < channels; ++c) {
                        int src_idx = (h * width + w) * channels + c;
                        int dst_idx = ((width - 1 - w) * height + h) * channels + c;
                        rotated[dst_idx] = image[src_idx];
                    }
                }
            }
            break;
    }

    return rotated;
}

// JigsawPuzzle 实现
JigsawPuzzle::JigsawPuzzle(const Config& config)
    : config_(config), rng_(std::random_device{}()) {
    generate_permutations();
}

void JigsawPuzzle::generate_permutations() {
    int total_patches = config_.grid_size * config_.grid_size;
    std::vector<int> base(total_patches);
    std::iota(base.begin(), base.end(), 0);

    permutations_.clear();
    for (int i = 0; i < config_.num_permutations; ++i) {
        std::vector<int> perm = base;
        std::shuffle(perm.begin(), perm.end(), rng_);
        permutations_.push_back(perm);
    }
}

JigsawPuzzle::PuzzleData JigsawPuzzle::create_puzzle(
    const std::vector<float>& image,
    int height, int width, int channels) {

    PuzzleData data;
    data.patches = extract_patches(image, height, width, channels);

    std::uniform_int_distribution<int> dist(0, permutations_.size() - 1);
    data.original_order = dist(rng_);
    data.permutation = permutations_[data.original_order];

    return data;
}

std::vector<std::vector<float>> JigsawPuzzle::extract_patches(
    const std::vector<float>& image,
    int height, int width, int channels) {

    std::vector<std::vector<float>> patches;
    int patch_h = height / config_.grid_size;
    int patch_w = width / config_.grid_size;

    for (int i = 0; i < config_.grid_size; ++i) {
        for (int j = 0; j < config_.grid_size; ++j) {
            std::vector<float> patch;
            patch.reserve(patch_h * patch_w * channels);

            for (int h = 0; h < patch_h; ++h) {
                for (int w = 0; w < patch_w; ++w) {
                    int src_h = i * patch_h + h;
                    int src_w = j * patch_w + w;
                    for (int c = 0; c < channels; ++c) {
                        int idx = (src_h * width + src_w) * channels + c;
                        patch.push_back(image[idx]);
                    }
                }
            }
            patches.push_back(patch);
        }
    }

    return patches;
}

float JigsawPuzzle::compute_loss(
    const std::vector<float>& logits,
    const std::vector<int>& permutation) {

    float loss = 0.0f;
    int num_classes = permutations_.size();

    // 找到匹配的排列索引
    int label = -1;
    for (size_t i = 0; i < permutations_.size(); ++i) {
        if (permutations_[i] == permutation) {
            label = i;
            break;
        }
    }

    if (label == -1) return 0.0f;

    float max_logit = *std::max_element(logits.begin(), logits.end());
    float sum_exp = 0.0f;
    for (float logit : logits) {
        sum_exp += std::exp(logit - max_logit);
    }

    float log_prob = logits[label] - max_logit - std::log(sum_exp);
    return -log_prob;
}

// ContextPrediction 实现
ContextPrediction::ContextPrediction(const Config& config)
    : config_(config), rng_(std::random_device{}()) {}

ContextPrediction::ContextSample ContextPrediction::create_sample(
    const std::vector<std::vector<float>>& patches,
    int anchor_idx) {

    ContextSample sample;
    sample.anchor = patches[anchor_idx];

    // 选择正样本（相邻块）
    int positive_idx = anchor_idx;
    if (anchor_idx + 1 < static_cast<int>(patches.size())) {
        positive_idx = anchor_idx + 1;
    } else if (anchor_idx > 0) {
        positive_idx = anchor_idx - 1;
    }
    sample.positive = patches[positive_idx];

    // 选择负样本
    std::uniform_int_distribution<int> dist(0, patches.size() - 1);
    for (int i = 0; i < config_.num_negatives; ++i) {
        int neg_idx;
        do {
            neg_idx = dist(rng_);
        } while (std::abs(neg_idx - anchor_idx) <= config_.context_size);

        sample.negatives.push_back(patches[neg_idx]);
    }

    return sample;
}

float ContextPrediction::compute_contrastive_loss(
    const std::vector<float>& anchor_emb,
    const std::vector<float>& positive_emb,
    const std::vector<std::vector<float>>& negative_embs) {

    float pos_sim = cosine_similarity(anchor_emb, positive_emb) / config_.temperature;

    float sum_exp = std::exp(pos_sim);
    for (const auto& neg_emb : negative_embs) {
        float neg_sim = cosine_similarity(anchor_emb, neg_emb) / config_.temperature;
        sum_exp += std::exp(neg_sim);
    }

    return -pos_sim + std::log(sum_exp);
}

float ContextPrediction::cosine_similarity(
    const std::vector<float>& a,
    const std::vector<float>& b) {

    float dot = 0.0f, norm_a = 0.0f, norm_b = 0.0f;
    for (size_t i = 0; i < a.size(); ++i) {
        dot += a[i] * b[i];
        norm_a += a[i] * a[i];
        norm_b += b[i] * b[i];
    }

    return dot / (std::sqrt(norm_a) * std::sqrt(norm_b) + 1e-8f);
}

// PretrainingTaskManager 实现
PretrainingTaskManager::PretrainingTaskManager() {}

void PretrainingTaskManager::set_mlm_task(
    std::shared_ptr<MaskedLanguageModel> task) {
    mlm_task_ = task;
}

void PretrainingTaskManager::set_nsp_task(
    std::shared_ptr<NextSentencePrediction> task) {
    nsp_task_ = task;
}

void PretrainingTaskManager::set_rotation_task(
    std::shared_ptr<RotationPrediction> task) {
    rotation_task_ = task;
}

void PretrainingTaskManager::set_jigsaw_task(
    std::shared_ptr<JigsawPuzzle> task) {
    jigsaw_task_ = task;
}

void PretrainingTaskManager::set_context_task(
    std::shared_ptr<ContextPrediction> task) {
    context_task_ = task;
}

void PretrainingTaskManager::set_task_weights(const TaskWeights& weights) {
    weights_ = weights;
}

float PretrainingTaskManager::compute_total_loss(
    const std::vector<float>& task_losses) {

    float total = 0.0f;
    if (task_losses.size() > 0) total += task_losses[0] * weights_.mlm_weight;
    if (task_losses.size() > 1) total += task_losses[1] * weights_.nsp_weight;
    if (task_losses.size() > 2) total += task_losses[2] * weights_.rotation_weight;
    if (task_losses.size() > 3) total += task_losses[3] * weights_.jigsaw_weight;
    if (task_losses.size() > 4) total += task_losses[4] * weights_.context_weight;

    return total;
}

PretrainingTaskManager::TaskStats PretrainingTaskManager::get_stats() const {
    return stats_;
}

void PretrainingTaskManager::update_stats(const TaskStats& stats) {
    stats_ = stats;
}

} // namespace self_supervised
} // namespace hala
