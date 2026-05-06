// hola/automation/task_queue.h - Automation task queue
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/cancel_token.h"
#include "hola/core/signal.h"
#include <string>
#include <vector>
#include <queue>
#include <memory>
#include <mutex>
#include <functional>

namespace hola::automation {

using namespace hola;

// A task in the automation queue
class AutoTask {
public:
    virtual ~AutoTask() = default;

    virtual std::string name() const = 0;
    virtual Result<void> run(CancelTokenPtr cancel) = 0;

    enum class State { Pending, Running, Completed, Failed, Cancelled };
    State state() const { return state_; }
    const std::string& error_message() const { return error_msg_; }
    f32 progress() const { return progress_; }

protected:
    void set_progress(f32 p) { progress_ = p; }

private:
    friend class TaskQueue;
    State state_ = State::Pending;
    std::string error_msg_;
    f32 progress_ = 0.0f;
};

using AutoTaskPtr = std::shared_ptr<AutoTask>;

// Lambda-based task
class LambdaTask : public AutoTask {
public:
    LambdaTask(std::string name, std::function<Result<void>(CancelTokenPtr)> func);
    std::string name() const override { return name_; }
    Result<void> run(CancelTokenPtr cancel) override { return func_(cancel); }
private:
    std::string name_;
    std::function<Result<void>(CancelTokenPtr)> func_;
};

// Queue of automation tasks (batch render, export, etc.)
class TaskQueue {
public:
    TaskQueue() = default;

    // Add a task to the queue
    void enqueue(AutoTaskPtr task);

    // Process next task in queue
    Result<void> process_next(CancelTokenPtr cancel = nullptr);

    // Process all tasks
    Result<void> process_all(CancelTokenPtr cancel = nullptr);

    // Queue state
    i32 pending_count() const;
    i32 completed_count() const;
    i32 failed_count() const;
    bool empty() const;

    // Get all tasks
    std::vector<AutoTaskPtr> all_tasks() const;

    void clear();

    // Signals
    Signal<AutoTaskPtr> on_task_enqueued;
    Signal<AutoTaskPtr> on_task_started;
    Signal<AutoTaskPtr> on_task_completed;
    Signal<AutoTaskPtr> on_task_failed;

private:
    std::queue<AutoTaskPtr> pending_;
    std::vector<AutoTaskPtr> completed_;
    std::vector<AutoTaskPtr> failed_;
    mutable std::mutex mutex_;
};

} // namespace hola::automation
