// hola/ml/inference.cpp - Inference scheduler implementation
#include "hola/ml/inference.h"

#include <algorithm>
#include <chrono>
#include <exception>

namespace hola::ml {

InferenceScheduler::InferenceScheduler(i32 max_concurrent)
    : max_concurrent_(max_concurrent > 0
                          ? max_concurrent
                          : static_cast<i32>(std::max(1u, std::thread::hardware_concurrency())))
    , pool_(std::make_unique<ThreadPool>(max_concurrent_))
{
    dispatcher_thread_ = std::thread([this] { dispatcher_loop(); });
}

InferenceScheduler::~InferenceScheduler() {
    shutdown();
}

std::future<InferenceResult> InferenceScheduler::submit(InferenceRequest request) {
    return submit_internal(std::move(request), nullptr);
}

Result<InferenceResult> InferenceScheduler::run_sync(InferenceRequest request, CancelTokenPtr cancel) {
    if (cancel && cancel->is_cancelled()) {
        return Status::cancelled("Inference cancelled before start", "ml");
    }

    auto future = submit_internal(std::move(request), cancel);

    // Poll the future, checking cancellation periodically
    if (cancel) {
        while (true) {
            auto status = future.wait_for(std::chrono::milliseconds(10));
            if (status == std::future_status::ready) {
                break;
            }
            if (cancel->is_cancelled()) {
                // Can't truly cancel the running task, but return cancelled status
                // The task will still complete in the background
                return Status::cancelled("Inference cancelled", "ml");
            }
        }
    }

    return future.get();
}

i32 InferenceScheduler::pending_count() const {
    return static_cast<i32>(pending_.load());
}

i32 InferenceScheduler::running_count() const {
    return static_cast<i32>(running_.load());
}

i32 InferenceScheduler::completed_count() const {
    return static_cast<i32>(completed_.load());
}

f64 InferenceScheduler::average_inference_ms() const {
    i64 total = total_inferences_.load();
    if (total == 0) return 0.0;
    std::lock_guard lock(stats_mutex_);
    return total_inference_ms_ / static_cast<f64>(total);
}

void InferenceScheduler::shutdown() {
    std::vector<std::shared_ptr<QueuedRequest>> dropped_requests;
    {
        std::lock_guard lock(mutex_);
        if (!accepting_ && stopping_ && !dispatcher_thread_.joinable() && !pool_) {
            return;
        }

        accepting_ = false;
        stopping_ = true;
        while (!pending_queue_.empty()) {
            dropped_requests.push_back(pending_queue_.top());
            pending_queue_.pop();
        }
    }

    if (!dropped_requests.empty()) {
        pending_.fetch_sub(static_cast<i64>(dropped_requests.size()));
        for (const auto& queued : dropped_requests) {
            publish_result(
                queued->promise,
                make_error_result(queued->request.request_id, "Inference scheduler shut down"),
                false);
        }
    }

    cv_.notify_all();
    if (dispatcher_thread_.joinable()) {
        dispatcher_thread_.join();
    }
    pool_.reset();
}

std::future<InferenceResult> InferenceScheduler::submit_internal(InferenceRequest request,
                                                                 CancelTokenPtr cancel) {
    auto promise = std::make_shared<std::promise<InferenceResult>>();
    auto future = promise->get_future();

    {
        std::lock_guard lock(mutex_);
        request.request_id = next_request_id_++;
        if (!accepting_) {
            promise->set_value(
                make_error_result(request.request_id, "Inference scheduler is not accepting requests"));
            return future;
        }

        if (cancel && cancel->is_cancelled()) {
            promise->set_value(make_error_result(request.request_id, "Inference cancelled before start"));
            return future;
        }

        auto queued = std::make_shared<QueuedRequest>();
        queued->request = std::move(request);
        queued->cancel = std::move(cancel);
        queued->promise = promise;
        queued->sequence = next_sequence_++;
        pending_queue_.push(std::move(queued));
        pending_.fetch_add(1);
    }

    cv_.notify_one();
    return future;
}

void InferenceScheduler::dispatcher_loop() {
    for (;;) {
        std::shared_ptr<QueuedRequest> queued;
        {
            std::unique_lock lock(mutex_);
            cv_.wait(lock, [this] {
                const bool can_dispatch = !pending_queue_.empty() && in_flight_ < max_concurrent_;
                const bool can_exit = stopping_ && pending_queue_.empty() && in_flight_ == 0;
                return can_dispatch || can_exit;
            });

            if (stopping_ && pending_queue_.empty() && in_flight_ == 0) {
                return;
            }

            if (in_flight_ >= max_concurrent_) {
                continue;
            }

            queued = pending_queue_.top();
            pending_queue_.pop();
            pending_.fetch_sub(1);
            ++in_flight_;
        }

        if (queued->cancel && queued->cancel->is_cancelled()) {
            publish_result(queued->promise,
                           make_error_result(queued->request.request_id,
                                             "Inference cancelled before execution"),
                           false);
            {
                std::lock_guard lock(mutex_);
                --in_flight_;
            }
            cv_.notify_all();
            continue;
        }

        pool_->submit([this, queued]() {
            InferenceResult result;
            bool count_as_inference = false;
            running_.fetch_add(1);
            try {
                result = execute_request(queued->request, queued->cancel);
                count_as_inference = true;
            } catch (const std::exception& ex) {
                result = make_error_result(
                    queued->request.request_id,
                    "Unhandled inference exception: " + std::string(ex.what()));
            } catch (...) {
                result = make_error_result(
                    queued->request.request_id,
                    "Unhandled inference exception");
            }
            running_.fetch_sub(1);

            publish_result(queued->promise, std::move(result), count_as_inference);
            {
                std::lock_guard lock(mutex_);
                --in_flight_;
            }
            cv_.notify_all();
        });
    }
}

void InferenceScheduler::publish_result(
    const std::shared_ptr<std::promise<InferenceResult>>& promise,
    InferenceResult result,
    bool count_as_inference) {
    if (count_as_inference) {
        total_inferences_.fetch_add(1);
        std::lock_guard lock(stats_mutex_);
        total_inference_ms_ += result.inference_time_ms;
    }

    completed_.fetch_add(1);
    promise->set_value(result);
    on_result.emit(result);
}

InferenceResult InferenceScheduler::make_error_result(i64 request_id, std::string error_message) {
    InferenceResult result;
    result.request_id = request_id;
    result.success = false;
    result.error_message = std::move(error_message);
    return result;
}

i64 InferenceScheduler::estimate_input_memory(
    const std::unordered_map<std::string, Tensor>& inputs) {
    i64 input_mem = 0;
    for (const auto& [name, tensor] : inputs) {
        (void)name;
        input_mem += tensor.byte_size();
    }
    return input_mem;
}

bool InferenceScheduler::try_reserve_memory(i64 bytes) {
    if (bytes <= 0) {
        return true;
    }

    i64 current_used = memory_used_.load();
    while (true) {
        const i64 budget = memory_budget_.load();
        if (current_used + bytes > budget) {
            return false;
        }
        if (memory_used_.compare_exchange_weak(current_used, current_used + bytes)) {
            return true;
        }
    }
}

void InferenceScheduler::release_memory(i64 bytes) {
    if (bytes > 0) {
        memory_used_.fetch_sub(bytes);
    }
}

InferenceResult InferenceScheduler::execute_request(const InferenceRequest& request,
                                                    CancelTokenPtr cancel) {
    InferenceResult result;
    result.request_id = request.request_id;

    auto start = std::chrono::high_resolution_clock::now();

    if (cancel && cancel->is_cancelled()) {
        result.success = false;
        result.error_message = "Inference cancelled";
        return result;
    }

    // Find model in registry
    auto model = ModelRegistry::instance().find(request.model_name);
    if (!model) {
        result.success = false;
        result.error_message = "Model not found: " + request.model_name;
        return result;
    }

    // Estimate input memory
    const i64 input_mem = estimate_input_memory(request.inputs);

    // Check memory budget
    if (!try_reserve_memory(input_mem)) {
        result.success = false;
        result.error_message = "Memory budget exceeded";
        return result;
    }

    const auto release_reserved_memory = [this, input_mem]() {
        release_memory(input_mem);
    };

    if (cancel && cancel->is_cancelled()) {
        release_reserved_memory();
        result.success = false;
        result.error_message = "Inference cancelled";
        return result;
    }

    // Run inference
    auto infer_result = model->infer(request.inputs, cancel);

    // Release memory tracking
    release_reserved_memory();

    auto end = std::chrono::high_resolution_clock::now();
    result.inference_time_ms = std::chrono::duration<f64, std::milli>(end - start).count();

    if (infer_result.ok()) {
        result.success = true;
        result.outputs = std::move(infer_result.value());
    } else {
        result.success = false;
        result.error_message = infer_result.error().message();
    }

    return result;
}

} // namespace hola::ml
