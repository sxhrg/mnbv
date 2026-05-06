#ifndef HALA_DATASET_LOADER_H
#define HALA_DATASET_LOADER_H

#include "dataset_base.h"
#include <queue>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <random>

namespace hala {
namespace datasets {

// 批处理配置
struct BatchConfig {
    size_t batch_size = 32;
    bool shuffle = true;
    bool drop_last = false;
    size_t num_workers = 4;
    size_t prefetch_factor = 2;
    int seed = 42;
};

// 批处理数据
template<typename T>
struct Batch {
    std::vector<T> data;
    std::vector<std::vector<double>> labels;
    size_t batch_index;
};

// 数据加载器
template<typename T>
class DataLoader {
public:
    DataLoader(std::shared_ptr<Dataset<T>> dataset, const BatchConfig& config)
        : dataset_(dataset), config_(config), stop_(false), epoch_(0) {
        initialize();
    }

    ~DataLoader() {
        stop();
    }

    // 获取下一批数据
    std::optional<Batch<T>> next_batch() {
        if (current_index_ >= indices_.size()) {
            return std::nullopt;
        }

        Batch<T> batch;
        batch.batch_index = current_batch_index_++;

        size_t batch_end = std::min(current_index_ + config_.batch_size, indices_.size());
        size_t actual_batch_size = batch_end - current_index_;

        // 检查是否丢弃最后一个不完整的批次
        if (config_.drop_last && actual_batch_size < config_.batch_size) {
            return std::nullopt;
        }

        batch.data.reserve(actual_batch_size);
        batch.labels.reserve(actual_batch_size);

        for (size_t i = current_index_; i < batch_end; ++i) {
            auto sample = dataset_->get(indices_[i]);
            batch.data.push_back(sample.data);
            if (sample.label) {
                batch.labels.push_back(*sample.label);
            }
        }

        current_index_ = batch_end;
        return batch;
    }

    // 重置加载器（新epoch）
    void reset() {
        current_index_ = 0;
        current_batch_index_ = 0;
        ++epoch_;

        if (config_.shuffle) {
            shuffle_indices();
        }
    }

    // 获取批次数量
    size_t num_batches() const {
        size_t total = indices_.size();
        if (config_.drop_last) {
            return total / config_.batch_size;
        }
        return (total + config_.batch_size - 1) / config_.batch_size;
    }

    size_t epoch() const { return epoch_; }

    // 迭代器支持
    class Iterator {
    public:
        Iterator(DataLoader<T>* loader, bool is_end)
            : loader_(loader), is_end_(is_end) {
            if (!is_end_) {
                current_batch_ = loader_->next_batch();
                if (!current_batch_) {
                    is_end_ = true;
                }
            }
        }

        Batch<T>& operator*() { return *current_batch_; }
        const Batch<T>& operator*() const { return *current_batch_; }

        Iterator& operator++() {
            current_batch_ = loader_->next_batch();
            if (!current_batch_) {
                is_end_ = true;
            }
            return *this;
        }

        bool operator!=(const Iterator& other) const {
            return is_end_ != other.is_end_;
        }

    private:
        DataLoader<T>* loader_;
        bool is_end_;
        std::optional<Batch<T>> current_batch_;
    };

    Iterator begin() {
        reset();
        return Iterator(this, false);
    }

    Iterator end() {
        return Iterator(this, true);
    }

private:
    void initialize() {
        size_t dataset_size = dataset_->size();
        indices_.resize(dataset_size);
        for (size_t i = 0; i < dataset_size; ++i) {
            indices_[i] = i;
        }

        if (config_.shuffle) {
            shuffle_indices();
        }
    }

    void shuffle_indices() {
        std::mt19937 rng(config_.seed + epoch_);
        std::shuffle(indices_.begin(), indices_.end(), rng);
    }

    void stop() {
        stop_ = true;
    }

    std::shared_ptr<Dataset<T>> dataset_;
    BatchConfig config_;
    std::vector<size_t> indices_;
    size_t current_index_ = 0;
    size_t current_batch_index_ = 0;
    size_t epoch_;
    bool stop_;
};

// 并行数据加载器
template<typename T>
class ParallelDataLoader {
public:
    ParallelDataLoader(std::shared_ptr<Dataset<T>> dataset, const BatchConfig& config)
        : dataset_(dataset), config_(config), stop_(false) {
        start_workers();
    }

    ~ParallelDataLoader() {
        stop();
    }

    std::optional<Batch<T>> next_batch() {
        std::unique_lock<std::mutex> lock(queue_mutex_);
        cv_consumer_.wait(lock, [this] {
            return !batch_queue_.empty() || stop_;
        });

        if (stop_ && batch_queue_.empty()) {
            return std::nullopt;
        }

        auto batch = batch_queue_.front();
        batch_queue_.pop();
        cv_producer_.notify_one();
        return batch;
    }

private:
    void start_workers() {
        for (size_t i = 0; i < config_.num_workers; ++i) {
            workers_.emplace_back([this]() { worker_loop(); });
        }
    }

    void worker_loop() {
        DataLoader<T> loader(dataset_, config_);

        while (!stop_) {
            auto batch = loader.next_batch();
            if (!batch) {
                break;
            }

            std::unique_lock<std::mutex> lock(queue_mutex_);
            cv_producer_.wait(lock, [this] {
                return batch_queue_.size() < config_.prefetch_factor || stop_;
            });

            if (stop_) break;

            batch_queue_.push(*batch);
            cv_consumer_.notify_one();
        }
    }

    void stop() {
        stop_ = true;
        cv_producer_.notify_all();
        cv_consumer_.notify_all();

        for (auto& worker : workers_) {
            if (worker.joinable()) {
                worker.join();
            }
        }
    }

    std::shared_ptr<Dataset<T>> dataset_;
    BatchConfig config_;
    std::queue<Batch<T>> batch_queue_;
    std::vector<std::thread> workers_;
    std::mutex queue_mutex_;
    std::condition_variable cv_producer_;
    std::condition_variable cv_consumer_;
    bool stop_;
};

} // namespace datasets
} // namespace hala

#endif // HALA_DATASET_LOADER_H
