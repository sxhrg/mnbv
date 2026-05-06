// hola/automation/task_runner.h - Background execution for automation task queues
#pragma once

#include "hola/automation/task_queue.h"

#include <condition_variable>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>

namespace hola::automation {

enum class TaskRunnerState : i32 {
    Stopped = 0,
    Starting,
    Idle,
    Busy,
    Stopping,
    Faulted,
};

struct TaskRunnerSnapshot {
    TaskRunnerState state = TaskRunnerState::Stopped;
    bool running = false;
    bool busy = false;
    i32 pending_count = 0;
    i32 completed_count = 0;
    i32 failed_count = 0;
    std::string active_task_name;
    std::string last_error;
    i64 last_transition_ms = 0;
};

class TaskRunner final {
public:
    explicit TaskRunner(TaskQueue* queue = nullptr);
    ~TaskRunner();

    TaskRunner(const TaskRunner&) = delete;
    TaskRunner& operator=(const TaskRunner&) = delete;

    void attach_queue(TaskQueue* queue);
    TaskQueue* queue() const;

    Status start();
    Status stop(bool drain = true);
    Status cancel_active(std::string_view reason = {});
    Result<void> wait_until_idle(i64 timeout_ms) const;

    TaskRunnerSnapshot snapshot() const;
    bool running() const;
    bool busy() const;

    Signal<const TaskRunnerSnapshot&> on_state_changed;

private:
    void connect_queue_locked();
    void disconnect_queue_locked();
    void worker_main();

    void handle_task_enqueued(AutoTaskPtr task);
    void handle_task_started(AutoTaskPtr task);
    void handle_task_completed(AutoTaskPtr task);
    void handle_task_failed(AutoTaskPtr task);

    void refresh_counts_locked();
    TaskRunnerSnapshot publish_snapshot_locked();
    static i64 now_ms();

    TaskQueue* queue_ = nullptr;
    ConnectionId enqueued_conn_ = 0;
    ConnectionId started_conn_ = 0;
    ConnectionId completed_conn_ = 0;
    ConnectionId failed_conn_ = 0;

    mutable std::mutex mutex_;
    mutable std::condition_variable cv_;
    std::thread worker_;
    CancelTokenPtr active_cancel_;
    TaskRunnerSnapshot snapshot_;
    bool stop_requested_ = false;
    bool drain_on_stop_ = true;
    bool worker_running_ = false;
};

} // namespace hola::automation
