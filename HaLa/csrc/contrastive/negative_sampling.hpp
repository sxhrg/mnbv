#ifndef HALA_CONTRASTIVE_NEGATIVE_SAMPLING_HPP
#define HALA_CONTRASTIVE_NEGATIVE_SAMPLING_HPP

#include <vector>
#include <queue>
#include <random>
#include <algorithm>
#include <cmath>

namespace hala {
namespace contrastive {

// Negative Sampling Strategies
class NegativeSampler {
private:
    std::mt19937 gen_;

public:
    NegativeSampler(unsigned int seed = std::random_device{}()) : gen_(seed) {}

    // In-batch negative sampling
    std::vector<std::vector<double>> in_batch_negatives(
        const std::vector<std::vector<double>>& batch,
        size_t anchor_idx) {

        std::vector<std::vector<double>> negatives;
        for (size_t i = 0; i < batch.size(); ++i) {
            if (i != anchor_idx) {
                negatives.push_back(batch[i]);
            }
        }
        return negatives;
    }

    // Random negative sampling
    std::vector<std::vector<double>> random_negatives(
        const std::vector<std::vector<double>>& pool,
        size_t num_negatives) {

        std::vector<size_t> indices(pool.size());
        std::iota(indices.begin(), indices.end(), 0);
        std::shuffle(indices.begin(), indices.end(), gen_);

        std::vector<std::vector<double>> negatives;
        for (size_t i = 0; i < std::min(num_negatives, pool.size()); ++i) {
            negatives.push_back(pool[indices[i]]);
        }

        return negatives;
    }

    // Hard negative mining
    std::vector<std::vector<double>> hard_negative_mining(
        const std::vector<double>& anchor,
        const std::vector<std::vector<double>>& candidates,
        size_t num_negatives,
        bool hardest = true) {

        // Compute similarities
        std::vector<std::pair<double, size_t>> similarities;
        for (size_t i = 0; i < candidates.size(); ++i) {
            double sim = cosine_similarity(anchor, candidates[i]);
            similarities.push_back({sim, i});
        }

        // Sort by similarity
        if (hardest) {
            // Hardest negatives have highest similarity
            std::sort(similarities.begin(), similarities.end(),
                     std::greater<std::pair<double, size_t>>());
        } else {
            // Semi-hard negatives
            std::sort(similarities.begin(), similarities.end());
        }

        // Select top negatives
        std::vector<std::vector<double>> negatives;
        for (size_t i = 0; i < std::min(num_negatives, candidates.size()); ++i) {
            negatives.push_back(candidates[similarities[i].second]);
        }

        return negatives;
    }

    // Semi-hard negative mining (for triplet loss)
    std::vector<std::vector<double>> semi_hard_negatives(
        const std::vector<double>& anchor,
        const std::vector<double>& positive,
        const std::vector<std::vector<double>>& candidates) {

        double pos_dist = euclidean_distance(anchor, positive);

        std::vector<std::vector<double>> semi_hard;
        for (const auto& candidate : candidates) {
            double neg_dist = euclidean_distance(anchor, candidate);
            // Semi-hard: positive distance < negative distance < positive distance + margin
            if (neg_dist > pos_dist && neg_dist < pos_dist + 1.0) {
                semi_hard.push_back(candidate);
            }
        }

        return semi_hard;
    }

private:
    double cosine_similarity(const std::vector<double>& a, const std::vector<double>& b) {
        double dot = 0.0, norm_a = 0.0, norm_b = 0.0;
        for (size_t i = 0; i < a.size(); ++i) {
            dot += a[i] * b[i];
            norm_a += a[i] * a[i];
            norm_b += b[i] * b[i];
        }
        return dot / (std::sqrt(norm_a) * std::sqrt(norm_b) + 1e-8);
    }

    double euclidean_distance(const std::vector<double>& a, const std::vector<double>& b) {
        double sum = 0.0;
        for (size_t i = 0; i < a.size(); ++i) {
            double diff = a[i] - b[i];
            sum += diff * diff;
        }
        return std::sqrt(sum);
    }
};

// Memory Bank for storing negative samples
class MemoryBank {
private:
    std::vector<std::vector<double>> memory_;
    size_t capacity_;
    size_t current_size_;
    size_t insert_pos_;

public:
    MemoryBank(size_t capacity) : capacity_(capacity), current_size_(0), insert_pos_(0) {
        memory_.reserve(capacity);
    }

    // Add samples to memory bank
    void add(const std::vector<std::vector<double>>& samples) {
        for (const auto& sample : samples) {
            if (current_size_ < capacity_) {
                memory_.push_back(sample);
                current_size_++;
            } else {
                memory_[insert_pos_] = sample;
            }
            insert_pos_ = (insert_pos_ + 1) % capacity_;
        }
    }

    // Get all samples from memory bank
    std::vector<std::vector<double>> get_all() const {
        return memory_;
    }

    // Get random samples
    std::vector<std::vector<double>> get_random(size_t num_samples) {
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<> dist(0, current_size_ - 1);

        std::vector<std::vector<double>> samples;
        for (size_t i = 0; i < std::min(num_samples, current_size_); ++i) {
            samples.push_back(memory_[dist(gen)]);
        }

        return samples;
    }

    // Clear memory bank
    void clear() {
        memory_.clear();
        current_size_ = 0;
        insert_pos_ = 0;
    }

    size_t size() const { return current_size_; }
    size_t capacity() const { return capacity_; }
};

// Momentum Encoder for MoCo-style methods
class MomentumEncoder {
private:
    double momentum_;
    std::vector<std::vector<double>> encoder_params_;

public:
    MomentumEncoder(double momentum = 0.999) : momentum_(momentum) {}

    // Update momentum encoder parameters
    void update(const std::vector<std::vector<double>>& query_params) {
        if (encoder_params_.empty()) {
            encoder_params_ = query_params;
            return;
        }

        for (size_t i = 0; i < encoder_params_.size(); ++i) {
            for (size_t j = 0; j < encoder_params_[i].size(); ++j) {
                encoder_params_[i][j] = momentum_ * encoder_params_[i][j] +
                                       (1.0 - momentum_) * query_params[i][j];
            }
        }
    }

    // Get encoder parameters
    const std::vector<std::vector<double>>& get_params() const {
        return encoder_params_;
    }

    // Set momentum
    void set_momentum(double momentum) {
        momentum_ = momentum;
    }

    double get_momentum() const {
        return momentum_;
    }
};

// Queue for storing keys (MoCo-style)
class KeyQueue {
private:
    std::deque<std::vector<double>> queue_;
    size_t max_size_;

public:
    KeyQueue(size_t max_size) : max_size_(max_size) {}

    // Enqueue keys
    void enqueue(const std::vector<std::vector<double>>& keys) {
        for (const auto& key : keys) {
            if (queue_.size() >= max_size_) {
                queue_.pop_front();
            }
            queue_.push_back(key);
        }
    }

    // Dequeue keys
    void dequeue(size_t num_keys) {
        for (size_t i = 0; i < num_keys && !queue_.empty(); ++i) {
            queue_.pop_front();
        }
    }

    // Get all keys
    std::vector<std::vector<double>> get_all() const {
        return std::vector<std::vector<double>>(queue_.begin(), queue_.end());
    }

    // Clear queue
    void clear() {
        queue_.clear();
    }

    size_t size() const { return queue_.size(); }
    size_t max_size() const { return max_size_; }
};

} // namespace contrastive
} // namespace hala

#endif // HALA_CONTRASTIVE_NEGATIVE_SAMPLING_HPP
