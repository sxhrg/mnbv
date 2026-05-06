#pragma once

#include "augmentation_base.hpp"
#include <vector>
#include <algorithm>
#include <memory>

namespace hala {
namespace data_augmentation {

// ============================================================================
// Batch Processing
// ============================================================================

// Batch generator for training
template<typename DataType, typename LabelType>
class BatchGenerator {
public:
    BatchGenerator(const std::vector<DataType>& data,
                   const std::vector<LabelType>& labels,
                   size_t batch_size,
                   bool shuffle = true,
                   unsigned int seed = std::random_device{}())
        : data_(data), labels_(labels), batch_size_(batch_size),
          shuffle_(shuffle), rng_(seed), current_idx_(0) {

        if (data_.size() != labels_.size()) {
            throw std::invalid_argument("Data and labels must have the same size");
        }

        indices_.resize(data_.size());
        std::iota(indices_.begin(), indices_.end(), 0);

        if (shuffle_) {
            std::shuffle(indices_.begin(), indices_.end(), rng_);
        }
    }

    bool has_next() const {
        return current_idx_ < data_.size();
    }

    std::pair<std::vector<DataType>, std::vector<LabelType>> next_batch() {
        if (!has_next()) {
            return {{}, {}};
        }

        size_t end_idx = std::min(current_idx_ + batch_size_, data_.size());
        size_t actual_batch_size = end_idx - current_idx_;

        std::vector<DataType> batch_data;
        std::vector<LabelType> batch_labels;
        batch_data.reserve(actual_batch_size);
        batch_labels.reserve(actual_batch_size);

        for (size_t i = current_idx_; i < end_idx; ++i) {
            batch_data.push_back(data_[indices_[i]]);
            batch_labels.push_back(labels_[indices_[i]]);
        }

        current_idx_ = end_idx;

        return {batch_data, batch_labels};
    }

    void reset() {
        current_idx_ = 0;
        if (shuffle_) {
            std::shuffle(indices_.begin(), indices_.end(), rng_);
        }
    }

    size_t num_batches() const {
        return (data_.size() + batch_size_ - 1) / batch_size_;
    }

    size_t batch_size() const {
        return batch_size_;
    }

    size_t dataset_size() const {
        return data_.size();
    }

private:
    const std::vector<DataType>& data_;
    const std::vector<LabelType>& labels_;
    size_t batch_size_;
    bool shuffle_;
    std::mt19937 rng_;
    std::vector<size_t> indices_;
    size_t current_idx_;
};

// Data loader with augmentation pipeline
template<typename DataType, typename LabelType>
class DataLoader {
public:
    using AugmentationPipelinePtr = std::shared_ptr<AugmentationPipeline<DataType>>;

    DataLoader(const std::vector<DataType>& data,
               const std::vector<LabelType>& labels,
               size_t batch_size,
               bool shuffle = true,
               AugmentationPipelinePtr augmentation = nullptr,
               unsigned int seed = std::random_device{}())
        : generator_(data, labels, batch_size, shuffle, seed),
          augmentation_(augmentation) {}

    bool has_next() const {
        return generator_.has_next();
    }

    std::pair<std::vector<DataType>, std::vector<LabelType>> next_batch() {
        auto [batch_data, batch_labels] = generator_.next_batch();

        if (augmentation_) {
            for (auto& data : batch_data) {
                data = augmentation_->apply(data);
            }
        }

        return {batch_data, batch_labels};
    }

    void reset() {
        generator_.reset();
    }

    size_t num_batches() const {
        return generator_.num_batches();
    }

    void set_augmentation(AugmentationPipelinePtr augmentation) {
        augmentation_ = augmentation;
    }

private:
    BatchGenerator<DataType, LabelType> generator_;
    AugmentationPipelinePtr augmentation_;
};

// Parallel data loader (simplified version)
template<typename DataType, typename LabelType>
class ParallelDataLoader {
public:
    using AugmentationPipelinePtr = std::shared_ptr<AugmentationPipeline<DataType>>;

    ParallelDataLoader(const std::vector<DataType>& data,
                       const std::vector<LabelType>& labels,
                       size_t batch_size,
                       size_t num_workers = 4,
                       bool shuffle = true,
                       AugmentationPipelinePtr augmentation = nullptr,
                       unsigned int seed = std::random_device{}())
        : data_(data), labels_(labels), batch_size_(batch_size),
          num_workers_(num_workers), shuffle_(shuffle),
          augmentation_(augmentation), rng_(seed), current_idx_(0) {

        indices_.resize(data_.size());
        std::iota(indices_.begin(), indices_.end(), 0);

        if (shuffle_) {
            std::shuffle(indices_.begin(), indices_.end(), rng_);
        }
    }

    bool has_next() const {
        return current_idx_ < data_.size();
    }

    std::pair<std::vector<DataType>, std::vector<LabelType>> next_batch() {
        if (!has_next()) {
            return {{}, {}};
        }

        size_t end_idx = std::min(current_idx_ + batch_size_, data_.size());
        size_t actual_batch_size = end_idx - current_idx_;

        std::vector<DataType> batch_data;
        std::vector<LabelType> batch_labels;
        batch_data.reserve(actual_batch_size);
        batch_labels.reserve(actual_batch_size);

        // In a real implementation, this would use thread pool
        for (size_t i = current_idx_; i < end_idx; ++i) {
            DataType data = data_[indices_[i]];

            if (augmentation_) {
                data = augmentation_->apply(data);
            }

            batch_data.push_back(data);
            batch_labels.push_back(labels_[indices_[i]]);
        }

        current_idx_ = end_idx;

        return {batch_data, batch_labels};
    }

    void reset() {
        current_idx_ = 0;
        if (shuffle_) {
            std::shuffle(indices_.begin(), indices_.end(), rng_);
        }
    }

    size_t num_batches() const {
        return (data_.size() + batch_size_ - 1) / batch_size_;
    }

private:
    const std::vector<DataType>& data_;
    const std::vector<LabelType>& labels_;
    size_t batch_size_;
    size_t num_workers_;
    bool shuffle_;
    AugmentationPipelinePtr augmentation_;
    std::mt19937 rng_;
    std::vector<size_t> indices_;
    size_t current_idx_;
};

// Dataset splitter
template<typename DataType, typename LabelType>
class DatasetSplitter {
public:
    struct Split {
        std::vector<DataType> data;
        std::vector<LabelType> labels;
    };

    static std::pair<Split, Split> train_test_split(
        const std::vector<DataType>& data,
        const std::vector<LabelType>& labels,
        float test_ratio = 0.2f,
        bool shuffle = true,
        unsigned int seed = std::random_device{}()) {

        std::mt19937 rng(seed);
        std::vector<size_t> indices(data.size());
        std::iota(indices.begin(), indices.end(), 0);

        if (shuffle) {
            std::shuffle(indices.begin(), indices.end(), rng);
        }

        size_t test_size = static_cast<size_t>(data.size() * test_ratio);
        size_t train_size = data.size() - test_size;

        Split train_split, test_split;
        train_split.data.reserve(train_size);
        train_split.labels.reserve(train_size);
        test_split.data.reserve(test_size);
        test_split.labels.reserve(test_size);

        for (size_t i = 0; i < train_size; ++i) {
            train_split.data.push_back(data[indices[i]]);
            train_split.labels.push_back(labels[indices[i]]);
        }

        for (size_t i = train_size; i < data.size(); ++i) {
            test_split.data.push_back(data[indices[i]]);
            test_split.labels.push_back(labels[indices[i]]);
        }

        return {train_split, test_split};
    }

    static std::vector<Split> k_fold_split(
        const std::vector<DataType>& data,
        const std::vector<LabelType>& labels,
        int k = 5,
        bool shuffle = true,
        unsigned int seed = std::random_device{}()) {

        std::mt19937 rng(seed);
        std::vector<size_t> indices(data.size());
        std::iota(indices.begin(), indices.end(), 0);

        if (shuffle) {
            std::shuffle(indices.begin(), indices.end(), rng);
        }

        std::vector<Split> folds(k);
        size_t fold_size = data.size() / k;

        for (int i = 0; i < k; ++i) {
            size_t start = i * fold_size;
            size_t end = (i == k - 1) ? data.size() : (i + 1) * fold_size;

            folds[i].data.reserve(end - start);
            folds[i].labels.reserve(end - start);

            for (size_t j = start; j < end; ++j) {
                folds[i].data.push_back(data[indices[j]]);
                folds[i].labels.push_back(labels[indices[j]]);
            }
        }

        return folds;
    }

    static std::tuple<Split, Split, Split> train_val_test_split(
        const std::vector<DataType>& data,
        const std::vector<LabelType>& labels,
        float val_ratio = 0.15f,
        float test_ratio = 0.15f,
        bool shuffle = true,
        unsigned int seed = std::random_device{}()) {

        std::mt19937 rng(seed);
        std::vector<size_t> indices(data.size());
        std::iota(indices.begin(), indices.end(), 0);

        if (shuffle) {
            std::shuffle(indices.begin(), indices.end(), rng);
        }

        size_t test_size = static_cast<size_t>(data.size() * test_ratio);
        size_t val_size = static_cast<size_t>(data.size() * val_ratio);
        size_t train_size = data.size() - test_size - val_size;

        Split train_split, val_split, test_split;
        train_split.data.reserve(train_size);
        train_split.labels.reserve(train_size);
        val_split.data.reserve(val_size);
        val_split.labels.reserve(val_size);
        test_split.data.reserve(test_size);
        test_split.labels.reserve(test_size);

        size_t idx = 0;

        for (size_t i = 0; i < train_size; ++i, ++idx) {
            train_split.data.push_back(data[indices[idx]]);
            train_split.labels.push_back(labels[indices[idx]]);
        }

        for (size_t i = 0; i < val_size; ++i, ++idx) {
            val_split.data.push_back(data[indices[idx]]);
            val_split.labels.push_back(labels[indices[idx]]);
        }

        for (size_t i = 0; i < test_size; ++i, ++idx) {
            test_split.data.push_back(data[indices[idx]]);
            test_split.labels.push_back(labels[indices[idx]]);
        }

        return {train_split, val_split, test_split};
    }
};

} // namespace data_augmentation
} // namespace hala
