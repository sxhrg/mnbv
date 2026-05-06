// hola/automation/task_runner.cpp - Background execution for automation task queues
#include "hola/automation/task_runner.h"

#include <chrono>
#include <exception>
#include <utility>

namespace hola::automation {

namespace {

static TaskRunnerSnapshot make_snapshot_copy(const TaskRunnerSnapshot& snapshot) {
    return snapshot;
}

} // namespace

TaskRunner::TaskRunner(TaskQueue* queue) {
    snapshot_.last_transition_ms = now_ms();
    attach_queue(queue);
}

TaskRunner::~TaskRunner() {
    (void)stop(false);
}

void TaskRunner::attach_queue(TaskQueue* queue) {
    TaskRunnerSnapshot snapshot;
    {
        std::lock_guard lock(mutex_);
        if (queue_ == queue) {
            return;
        }
        disconnect_queue_locked();
        queue_ = queue;
        connect_queue_locked();
        refresh_counts_locked();
        snapshot = publish_snapshot_locked();
    }
    cv_.notify_all();
    on_state_changed.emit(snapshot);
}

TaskQueue* TaskRunner::queue() const {
    std::lock_guard lock(mutex_);
    return queue_;
}

Status TaskRunner::start() {
    TaskRunnerSnapshot snapshot;
    {
        std::lock_guard lock(mutex_);
        if (queue_ == nullptr) {
            return Status::failed_precondition("task runner queue is not attached",
                                               "automation.task_runner");
        }
        if (worker_running_ || worker_.joinable()) {
            return {};
        }
        stop_requested_ = false;
        drain_on_stop_ = true;
        snapshot_.state = TaskRunnerState::Starting;
        snapshot_.running = true;
        snapshot_.busy = false;
        snapshot_.last_error.clear();
        snapshot = publish_snapshot_locked();
        worker_ = std::thread([this]() { worker_main(); });
    }
    on_state_changed.emit(snapshot);
    return {};
}

Status TaskRunner::stop(bool drain) {
    std::thread worker;
    TaskRunnerSnapshot snapshot;
    {
        std::lock_guard lock(mutex_);
        if (!worker_running_ && !worker_.joinable()) {
            snapshot_.state = TaskRunnerState::Stopped;
            snapshot_.running = false;
            snapshot_.busy = false;
            snapshot_.active_task_name.clear();
            snapshot = publish_snapshot_locked();
        } else {
            stop_requested_ = true;
            drain_on_stop_ = drain;
            snapshot_.state = TaskRunnerState::Stopping;
            snapshot_.running = true;
            snapshot = publish_snapshot_locked();
            if (!drain && active_cancel_) {
                if (active_cancel_->is_cancelled()) {
                    // no-op
                } else {
                    active_cancel_->cancel_with_reason("Task runner stop requested");
                }
            }
            worker = std::move(worker_);
        }
    }

    cv_.notify_all();
    on_state_changed.emit(snapshot);

    if (worker.joinable()) {
        worker.join();
    }
    return {};
}

Status TaskRunner::cancel_active(std::string_view reason) {
    std::lock_guard lock(mutex_);
    if (!active_cancel_) {
        return Status::failed_precondition("no active automation task is running",
                                           "automation.task_runner");
    }
    if (reason.empty()) {
        active_cancel_->cancel();
    } else {
        active_cancel_->cancel_with_reason(std::string(reason));
    }
    return {};
}

Result<void> TaskRunner::wait_until_idle(i64 timeout_ms) const {
    if (timeout_ms < 0) {
        return Status::invalid_argument("timeout_ms must be non-negative",
                                        "automation.task_runner");
    }

    std::unique_lock lock(mutex_);
    const auto idle = [this]() {
        return snapshot_.pending_count == 0 && !snapshot_.busy;
    };
    if (idle()) {
        return {};
    }
    const auto timeout = std::chrono::milliseconds(timeout_ms);
    if (!cv_.wait_for(lock, timeout, idle)) {
        return Status::deadline_exceeded("timed out waiting for automation queue to go idle",
                                         "automation.task_runner");
    }
    return {};
}

TaskRunnerSnapshot TaskRunner::snapshot() const {
    std::lock_guard lock(mutex_);
    return make_snapshot_copy(snapshot_);
}

bool TaskRunner::running() const {
    std::lock_guard lock(mutex_);
    return snapshot_.running;
}

bool TaskRunner::busy() const {
    std::lock_guard lock(mutex_);
    return snapshot_.busy;
}

void TaskRunner::connect_queue_locked() {
    if (queue_ == nullptr) {
        return;
    }
    enqueued_conn_ = queue_->on_task_enqueued.connect([this](AutoTaskPtr task) {
        handle_task_enqueued(std::move(task));
    });
    started_conn_ = queue_->on_task_started.connect([this](AutoTaskPtr task) {
        handle_task_started(std::move(task));
    });
    completed_conn_ = queue_->on_task_completed.connect([this](AutoTaskPtr task) {
        handle_task_completed(std::move(task));
    });
    failed_conn_ = queue_->on_task_failed.connect([this](AutoTaskPtr task) {
        handle_task_failed(std::move(task));
    });
}

void TaskRunner::disconnect_queue_locked() {
    if (queue_ == nullptr) {
        return;
    }
    if (enqueued_conn_ != 0) {
        queue_->on_task_enqueued.disconnect(enqueued_conn_);
        enqueued_conn_ = 0;
    }
    if (started_conn_ != 0) {
        queue_->on_task_started.disconnect(started_conn_);
        started_conn_ = 0;
    }
    if (completed_conn_ != 0) {
        queue_->on_task_completed.disconnect(completed_conn_);
        completed_conn_ = 0;
    }
    if (failed_conn_ != 0) {
        queue_->on_task_failed.disconnect(failed_conn_);
        failed_conn_ = 0;
    }
}

void TaskRunner::worker_main() {
    try {
        for (;;) {
            TaskQueue* queue = nullptr;
            CancelTokenPtr cancel;
            {
                std::unique_lock lock(mutex_);
                worker_running_ = true;
                if (snapshot_.state == TaskRunnerState::Starting ||
                    snapshot_.state == TaskRunnerState::Stopped) {
                    snapshot_.state = TaskRunnerState::Idle;
                }
                snapshot_.running = true;
                snapshot_.busy = false;
                refresh_counts_locked();
                auto snapshot = publish_snapshot_locked();
                lock.unlock();
                cv_.notify_all();
                on_state_changed.emit(snapshot);
                lock.lock();

                cv_.wait(lock, [this]() {
                    if (stop_requested_ && (!drain_on_stop_ || snapshot_.pending_count == 0)) {
                        return true;
                    }
                    return queue_ != nullptr && snapshot_.pending_count > 0;
                });

                if (stop_requested_ && (!drain_on_stop_ || snapshot_.pending_count == 0)) {
                    break;
                }
                if (queue_ == nullptr || snapshot_.pending_count == 0) {
                    continue;
                }

                active_cancel_ = std::make_shared<CancelToken>();
                cancel = active_cancel_;
                queue = queue_;
            }

            auto result = queue->process_next(cancel);
            TaskRunnerSnapshot snapshot;
            {
                std::lock_guard lock(mutex_);
                active_cancel_.reset();
                if (!result.ok() &&
                    result.error().code() != StatusCode::Cancelled) {
                    snapshot_.last_error = result.error().to_string();
                }
                refresh_counts_locked();
                if (snapshot_.active_task_name.empty()) {
                    snapshot_.state = stop_requested_ ? TaskRunnerState::Stopping
                                                      : TaskRunnerState::Idle;
                    snapshot_.busy = false;
                }
                snapshot = publish_snapshot_locked();
            }
            cv_.notify_all();
            on_state_changed.emit(snapshot);
        }
    } catch (const std::exception& ex) {
        TaskRunnerSnapshot snapshot;
        {
            std::lock_guard lock(mutex_);
            snapshot_.state = TaskRunnerState::Faulted;
            snapshot_.running = false;
            snapshot_.busy = false;
            snapshot_.last_error = ex.what();
            active_cancel_.reset();
            worker_running_ = false;
            stop_requested_ = false;
            snapshot = publish_snapshot_locked();
        }
        cv_.notify_all();
        on_state_changed.emit(snapshot);
        return;
    } catch (...) {
        TaskRunnerSnapshot snapshot;
        {
            std::lock_guard lock(mutex_);
            snapshot_.state = TaskRunnerState::Faulted;
            snapshot_.running = false;
            snapshot_.busy = false;
            snapshot_.last_error = "unknown exception";
            active_cancel_.reset();
            worker_running_ = false;
            stop_requested_ = false;
            snapshot = publish_snapshot_locked();
        }
        cv_.notify_all();
        on_state_changed.emit(snapshot);
        return;
    }

    TaskRunnerSnapshot snapshot;
    {
        std::lock_guard lock(mutex_);
        worker_running_ = false;
        stop_requested_ = false;
        active_cancel_.reset();
        snapshot_.state = TaskRunnerState::Stopped;
        snapshot_.running = false;
        snapshot_.busy = false;
        snapshot_.active_task_name.clear();
        refresh_counts_locked();
        snapshot = publish_snapshot_locked();
    }
    cv_.notify_all();
    on_state_changed.emit(snapshot);
}

void TaskRunner::handle_task_enqueued(AutoTaskPtr task) {
    (void)task;
    TaskRunnerSnapshot snapshot;
    {
        std::lock_guard lock(mutex_);
        refresh_counts_locked();
        if (snapshot_.state == TaskRunnerState::Stopped && worker_running_) {
            snapshot_.state = TaskRunnerState::Idle;
        }
        snapshot = publish_snapshot_locked();
    }
    cv_.notify_all();
    on_state_changed.emit(snapshot);
}

void TaskRunner::handle_task_started(AutoTaskPtr task) {
    TaskRunnerSnapshot snapshot;
    {
        std::lock_guard lock(mutex_);
        refresh_counts_locked();
        snapshot_.active_task_name = task ? task->name() : std::string{};
        snapshot_.state = TaskRunnerState::Busy;
        snapshot_.busy = true;
        snapshot = publish_snapshot_locked();
    }
    cv_.notify_all();
    on_state_changed.emit(snapshot);
}

void TaskRunner::handle_task_completed(AutoTaskPtr task) {
    (void)task;
    TaskRunnerSnapshot snapshot;
    {
        std::lock_guard lock(mutex_);
        refresh_counts_locked();
        snapshot_.active_task_name.clear();
        snapshot_.busy = false;
        snapshot_.state = stop_requested_ ? TaskRunnerState::Stopping
                                          : TaskRunnerState::Idle;
        snapshot = publish_snapshot_locked();
    }
    cv_.notify_all();
    on_state_changed.emit(snapshot);
}

void TaskRunner::handle_task_failed(AutoTaskPtr task) {
    TaskRunnerSnapshot snapshot;
    {
        std::lock_guard lock(mutex_);
        refresh_counts_locked();
        snapshot_.active_task_name.clear();
        snapshot_.busy = false;
        if (task && !task->error_message().empty()) {
            snapshot_.last_error = task->error_message();
        }
        snapshot_.state = stop_requested_ ? TaskRunnerState::Stopping
                                          : TaskRunnerState::Idle;
        snapshot = publish_snapshot_locked();
    }
    cv_.notify_all();
    on_state_changed.emit(snapshot);
}

void TaskRunner::refresh_counts_locked() {
    if (queue_ == nullptr) {
        snapshot_.pending_count = 0;
        snapshot_.completed_count = 0;
        snapshot_.failed_count = 0;
        return;
    }
    snapshot_.pending_count = queue_->pending_count();
    snapshot_.completed_count = queue_->completed_count();
    snapshot_.failed_count = queue_->failed_count();
}

TaskRunnerSnapshot TaskRunner::publish_snapshot_locked() {
    snapshot_.running = worker_running_ || worker_.joinable() || snapshot_.state == TaskRunnerState::Starting;
    snapshot_.busy = !snapshot_.active_task_name.empty();
    snapshot_.last_transition_ms = now_ms();
    return snapshot_;
}

i64 TaskRunner::now_ms() {
    const auto now = std::chrono::system_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
}

} // namespace hola::automation
