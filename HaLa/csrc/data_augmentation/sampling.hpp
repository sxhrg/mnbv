#pragma once

#include "augmentation_base.hpp"
#include <vector>
#include <algorithm>
#include <random>

namespace hala {
namespace data_augmentation {

// ============================================================================
// Data Sampling
// ============================================================================

// Random sampling
template<typename T>
class RandomSampler {
public:
    RandomSampler(unsigned int seed = std::random_device{}())
        : rng_(seed) {}

    std::vector<T> sample(const std::vector<T>& data, size_t n_samples, bool replacement = false) {
        if (replacement) {
            return sample_with_replacement(data, n_samples);
        } else {
            return sample_without_replacement(data, n_samples);
        }
    }

    void set_seed(unsigned int seed) {
        rng_.seed(seed);
    }

private:
    std::mt19937 rng_;

    std::vector<T> sample_with_replacement(const std::vector<T>& data, size_t n_samples) {
        std::vector<T> result;
        result.reserve(n_samples);

        std::uniform_int_distribution<size_t> dist(0, data.size() - 1);

        for (size_t i = 0; i < n_samples; ++i) {
            result.push_back(data[dist(rng_)]);
        }

        return result;
    }

    std::vector<T> sample_without_replacement(const std::vector<T>& data, size_t n_samples) {
        n_samples = std::min(n_samples, data.size());

        std::vector<size_t> indices(data.size());
        std::iota(indices.begin(), indices.end(), 0);
        std::shuffle(indices.begin(), indices.end(), rng_);

        std::vector<T> result;
        result.reserve(n_samples);

        for (size_t i = 0; i < n_samples; ++i) {
            result.push_back(data[indices[i]]);
        }

        return result;
    }
};

// Stratified sampling
template<typename T>
class StratifiedSampler {
public:
    StratifiedSampler(unsigned int seed = std::random_device{}())
        : rng_(seed) {}

    std::vector<T> sample(const std::vector<T>& data, const std::vector<int>& labels,
                         size_t n_samples) {
        // Group data by labels
        std::map<int, std::vector<T>> groups;
        for (size_t i = 0; i < data.size(); ++i) {
            groups[labels[i]].push_back(data[i]);
        }

        // Calculate samples per group
        std::vector<T> result;
        result.reserve(n_samples);

        for (auto& [label, group_data] : groups) {
            size_t group_samples = (n_samples * group_data.size()) / data.size();

            RandomSampler<T> sampler(rng_());
            auto sampled = sampler.sample(group_data, group_samples, false);

            result.insert(result.end(), sampled.begin(), sampled.end());
        }

        // Shuffle result
        std::shuffle(result.begin(), result.end(), rng_);

        return result;
    }

private:
    std::mt19937 rng_;
};

// Weighted sampling
template<typename T>
class WeightedSampler {
public:
    WeightedSampler(unsigned int seed = std::random_device{}())
        : rng_(seed) {}

    std::vector<T> sample(const std::vector<T>& data, const std::vector<float>& weights,
                         size_t n_samples, bool replacement = true) {
        if (data.size() != weights.size()) {
            return {};
        }

        std::discrete_distribution<size_t> dist(weights.begin(), weights.end());

        std::vector<T> result;
        result.reserve(n_samples);

        if (replacement) {
            for (size_t i = 0; i < n_samples; ++i) {
                result.push_back(data[dist(rng_)]);
            }
        } else {
            std::vector<bool> selected(data.size(), false);
            size_t count = 0;

            while (count < n_samples && count < data.size()) {
                size_t idx = dist(rng_);
                if (!selected[idx]) {
                    result.push_back(data[idx]);
                    selected[idx] = true;
                    count++;
                }
            }
        }

        return result;
    }

private:
    std::mt19937 rng_;
};

// Oversampling (for imbalanced datasets)
template<typename T>
class Oversampler {
public:
    Oversampler(unsigned int seed = std::random_device{}())
        : rng_(seed) {}

    std::pair<std::vector<T>, std::vector<int>> oversample(
        const std::vector<T>& data, const std::vector<int>& labels) {

        // Find class distribution
        std::map<int, std::vector<size_t>> class_indices;
        for (size_t i = 0; i < labels.size(); ++i) {
            class_indices[labels[i]].push_back(i);
        }

        // Find majority class size
        size_t max_size = 0;
        for (const auto& [label, indices] : class_indices) {
            max_size = std::max(max_size, indices.size());
        }

        // Oversample minority classes
        std::vector<T> result_data;
        std::vector<int> result_labels;

        for (const auto& [label, indices] : class_indices) {
            // Add original samples
            for (size_t idx : indices) {
                result_data.push_back(data[idx]);
                result_labels.push_back(label);
            }

            // Add synthetic samples
            size_t n_synthetic = max_size - indices.size();
            std::uniform_int_distribution<size_t> dist(0, indices.size() - 1);

            for (size_t i = 0; i < n_synthetic; ++i) {
                size_t idx = indices[dist(rng_)];
                result_data.push_back(data[idx]);
                result_labels.push_back(label);
            }
        }

        // Shuffle
        std::vector<size_t> shuffle_indices(result_data.size());
        std::iota(shuffle_indices.begin(), shuffle_indices.end(), 0);
        std::shuffle(shuffle_indices.begin(), shuffle_indices.end(), rng_);

        std::vector<T> shuffled_data;
        std::vector<int> shuffled_labels;
        for (size_t idx : shuffle_indices) {
            shuffled_data.push_back(result_data[idx]);
            shuffled_labels.push_back(result_labels[idx]);
        }

        return {shuffled_data, shuffled_labels};
    }

private:
    std::mt19937 rng_;
};

// Undersampling
template<typename T>
class Undersampler {
public:
    Undersampler(unsigned int seed = std::random_device{}())
        : rng_(seed) {}

    std::pair<std::vector<T>, std::vector<int>> undersample(
        const std::vector<T>& data, const std::vector<int>& labels) {

        // Find class distribution
        std::map<int, std::vector<size_t>> class_indices;
        for (size_t i = 0; i < labels.size(); ++i) {
            class_indices[labels[i]].push_back(i);
        }

        // Find minority class size
        size_t min_size = data.size();
        for (const auto& [label, indices] : class_indices) {
            min_size = std::min(min_size, indices.size());
        }

        // Undersample majority classes
        std::vector<T> result_data;
        std::vector<int> result_labels;

        for (auto& [label, indices] : class_indices) {
            // Shuffle indices
            std::shuffle(indices.begin(), indices.end(), rng_);

            // Take only min_size samples
            for (size_t i = 0; i < min_size; ++i) {
                result_data.push_back(data[indices[i]]);
                result_labels.push_back(label);
            }
        }

        // Shuffle result
        std::vector<size_t> shuffle_indices(result_data.size());
        std::iota(shuffle_indices.begin(), shuffle_indices.end(), 0);
        std::shuffle(shuffle_indices.begin(), shuffle_indices.end(), rng_);

        std::vector<T> shuffled_data;
        std::vector<int> shuffled_labels;
        for (size_t idx : shuffle_indices) {
            shuffled_data.push_back(result_data[idx]);
            shuffled_labels.push_back(result_labels[idx]);
        }

        return {shuffled_data, shuffled_labels};
    }

private:
    std::mt19937 rng_;
};

// SMOTE (Synthetic Minority Over-sampling Technique)
class SMOTE {
public:
    SMOTE(int k_neighbors = 5, unsigned int seed = std::random_device{}())
        : k_neighbors_(k_neighbors), rng_(seed) {}

    std::pair<std::vector<std::vector<float>>, std::vector<int>> oversample(
        const std::vector<std::vector<float>>& data, const std::vector<int>& labels) {

        // Find class distribution
        std::map<int, std::vector<size_t>> class_indices;
        for (size_t i = 0; i < labels.size(); ++i) {
            class_indices[labels[i]].push_back(i);
        }

        // Find majority class size
        size_t max_size = 0;
        for (const auto& [label, indices] : class_indices) {
            max_size = std::max(max_size, indices.size());
        }

        std::vector<std::vector<float>> result_data = data;
        std::vector<int> result_labels = labels;

        // Generate synthetic samples for minority classes
        for (const auto& [label, indices] : class_indices) {
            size_t n_synthetic = max_size - indices.size();

            for (size_t i = 0; i < n_synthetic; ++i) {
                // Select random sample from minority class
                std::uniform_int_distribution<size_t> dist(0, indices.size() - 1);
                size_t idx = indices[dist(rng_)];

                // Find k nearest neighbors
                auto neighbors = find_k_neighbors(data, idx, indices);

                // Select random neighbor
                std::uniform_int_distribution<size_t> neighbor_dist(0, neighbors.size() - 1);
                size_t neighbor_idx = neighbors[neighbor_dist(rng_)];

                // Generate synthetic sample
                std::uniform_real_distribution<float> lambda_dist(0.0f, 1.0f);
                float lambda = lambda_dist(rng_);

                std::vector<float> synthetic(data[idx].size());
                for (size_t j = 0; j < data[idx].size(); ++j) {
                    synthetic[j] = data[idx][j] + lambda * (data[neighbor_idx][j] - data[idx][j]);
                }

                result_data.push_back(synthetic);
                result_labels.push_back(label);
            }
        }

        return {result_data, result_labels};
    }

private:
    int k_neighbors_;
    std::mt19937 rng_;

    std::vector<size_t> find_k_neighbors(const std::vector<std::vector<float>>& data,
                                         size_t idx, const std::vector<size_t>& candidates) {
        std::vector<std::pair<float, size_t>> distances;

        for (size_t candidate_idx : candidates) {
            if (candidate_idx != idx) {
                float dist = euclidean_distance(data[idx], data[candidate_idx]);
                distances.push_back({dist, candidate_idx});
            }
        }

        std::sort(distances.begin(), distances.end());

        std::vector<size_t> neighbors;
        int k = std::min(k_neighbors_, static_cast<int>(distances.size()));
        for (int i = 0; i < k; ++i) {
            neighbors.push_back(distances[i].second);
        }

        return neighbors;
    }

    float euclidean_distance(const std::vector<float>& a, const std::vector<float>& b) {
        float sum = 0.0f;
        for (size_t i = 0; i < a.size(); ++i) {
            float diff = a[i] - b[i];
            sum += diff * diff;
        }
        return std::sqrt(sum);
    }
};

} // namespace data_augmentation
} // namespace hala
