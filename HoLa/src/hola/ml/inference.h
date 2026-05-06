// hola/ml/inference.h - Inference scheduler
#pragma once

#include "hola/ml/model.h"
#include "hola/ml/tensor.h"
#include "hola/core/status.h"
#include "hola/core/cancel_token.h"
#include "hola/core/thread_pool.h"
#include "hola/core/signal.h"
#include <atomic>
#include <condition_variable>
#include <future>
#include <memory>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

namespace hola::ml {

// An inference request
struct InferenceRequest {
    std::string model_name;
    std::unordered_map<std::string, Tensor> inputs;
    i32 priority = 0;          // higher = more urgent
    i64 request_id = 0;
};

// An inference result
struct InferenceResult {
    i64 request_id = 0;
    std::unordered_map<std::string, Tensor> outputs;
    f64 inference_time_ms = 0;
    bool success = false;
    std::string error_message;
};

// Manages inference requests with priority queuing and resource budgeting
class InferenceScheduler {
public:
    explicit InferenceScheduler(i32 max_concurrent = 2);
    ~InferenceScheduler();

    // Submit an inference request (async)
    std::future<InferenceResult> submit(InferenceRequest request);

    // Submit and get result synchronously
    Result<InferenceResult> run_sync(InferenceRequest request, CancelTokenPtr cancel = nullptr);

    // Queue state
    i32 pending_count() const;
    i32 running_count() const;
    i32 completed_count() const;

    // Resource budget
    void set_memory_budget(i64 bytes) { memory_budget_.store(bytes); }
    i64 memory_budget() const { return memory_budget_.load(); }
    i64 memory_used() const { return memory_used_.load(); }

    // Stats
    f64 average_inference_ms() const;
    i64 total_inferences() const { return total_inferences_; }

    // Signals
    Signal<InferenceResult> on_result;

    void shutdown();

private:
    struct QueuedRequest {
        InferenceRequest request;
        CancelTokenPtr cancel;
        std::shared_ptr<std::promise<InferenceResult>> promise;
        i64 sequence = 0;
    };

    struct QueuedRequestCompare {
        bool operator()(const std::shared_ptr<QueuedRequest>& lhs,
                        const std::shared_ptr<QueuedRequest>& rhs) const {
            if (lhs->request.priority != rhs->request.priority) {
                return lhs->request.priority < rhs->request.priority;
            }
            return lhs->sequence > rhs->sequence;
        }
    };

    std::future<InferenceResult> submit_internal(InferenceRequest request,
                                                 CancelTokenPtr cancel);
    void dispatcher_loop();
    void publish_result(const std::shared_ptr<std::promise<InferenceResult>>& promise,
                        InferenceResult result,
                        bool count_as_inference);
    static InferenceResult make_error_result(i64 request_id, std::string error_message);
    static i64 estimate_input_memory(const std::unordered_map<std::string, Tensor>& inputs);
    bool try_reserve_memory(i64 bytes);
    void release_memory(i64 bytes);

    i32 max_concurrent_;
    std::unique_ptr<ThreadPool> pool_;
    std::thread dispatcher_thread_;
    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::priority_queue<std::shared_ptr<QueuedRequest>,
                        std::vector<std::shared_ptr<QueuedRequest>>,
                        QueuedRequestCompare> pending_queue_;

    i64 next_request_id_ = 1;
    i64 next_sequence_ = 0;
    std::atomic<i64> memory_budget_{2LL * 1024 * 1024 * 1024}; // 2GB default
    std::atomic<i64> memory_used_{0};
    bool accepting_ = true;
    bool stopping_ = false;
    i32 in_flight_ = 0;

    // Stats
    std::atomic<i64> total_inferences_{0};
    std::atomic<i64> pending_{0};
    std::atomic<i64> running_{0};
    std::atomic<i64> completed_{0};
    f64 total_inference_ms_ = 0;
    mutable std::mutex stats_mutex_;

    InferenceResult execute_request(const InferenceRequest& request,
                                    CancelTokenPtr cancel);
};

} // namespace hola::ml
