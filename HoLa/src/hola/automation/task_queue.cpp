// hola/automation/task_queue.cpp - Automation task queue implementation
#include "hola/automation/task_queue.h"

namespace hola::automation {

// --- LambdaTask ---

LambdaTask::LambdaTask(std::string name, std::function<Result<void>(CancelTokenPtr)> func)
    : name_(std::move(name))
    , func_(std::move(func)) {}

// --- TaskQueue ---

void TaskQueue::enqueue(AutoTaskPtr task) {
    if (!task) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        pending_.push(task);
    }
    on_task_enqueued.emit(task);
}

Result<void> TaskQueue::process_next(CancelTokenPtr cancel) {
    AutoTaskPtr task;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (pending_.empty()) {
            return Status::failed_precondition("No pending tasks", "task_queue");
        }
        task = pending_.front();
        pending_.pop();
    }

    task->state_ = AutoTask::State::Running;
    on_task_started.emit(task);

    // Check cancellation before running
    if (cancel && cancel->is_cancelled()) {
        task->state_ = AutoTask::State::Cancelled;
        task->error_msg_ = "Cancelled";
        {
            std::lock_guard<std::mutex> lock(mutex_);
            failed_.push_back(task);
        }
        on_task_failed.emit(task);
        return Status::cancelled("Task cancelled", "task_queue");
    }

    auto result = task->run(cancel);
    if (result.ok()) {
        task->state_ = AutoTask::State::Completed;
        task->progress_ = 1.0f;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            completed_.push_back(task);
        }
        on_task_completed.emit(task);
    } else {
        task->state_ = result.error().code() == StatusCode::Cancelled
            ? AutoTask::State::Cancelled
            : AutoTask::State::Failed;
        task->error_msg_ = result.error().message();
        {
            std::lock_guard<std::mutex> lock(mutex_);
            failed_.push_back(task);
        }
        on_task_failed.emit(task);
    }
    return result;
}

Result<void> TaskQueue::process_all(CancelTokenPtr cancel) {
    Status first_error;
    while (true) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (pending_.empty()) break;
        }
        if (cancel && cancel->is_cancelled()) {
            return Status::cancelled("Task queue cancelled", "task_queue");
        }
        auto result = process_next(cancel);
        if (!result.ok()) {
            if (first_error.ok()) {
                first_error = result.error();
            }
        }
    }
    return first_error.ok() ? Result<void>{} : Result<void>{first_error};
}

i32 TaskQueue::pending_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return static_cast<i32>(pending_.size());
}

i32 TaskQueue::completed_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return static_cast<i32>(completed_.size());
}

i32 TaskQueue::failed_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return static_cast<i32>(failed_.size());
}

bool TaskQueue::empty() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return pending_.empty();
}

std::vector<AutoTaskPtr> TaskQueue::all_tasks() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<AutoTaskPtr> all;
    all.reserve(completed_.size() + failed_.size() + pending_.size());
    all.insert(all.end(), completed_.begin(), completed_.end());
    all.insert(all.end(), failed_.begin(), failed_.end());
    // Copy pending queue
    auto pending_copy = pending_;
    while (!pending_copy.empty()) {
        all.push_back(pending_copy.front());
        pending_copy.pop();
    }
    return all;
}

void TaskQueue::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    while (!pending_.empty()) pending_.pop();
    completed_.clear();
    failed_.clear();
}

} // namespace hola::automation
