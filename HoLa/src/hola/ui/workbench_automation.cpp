#include "hola/ui/workbench_automation.h"

#include <algorithm>
#include <utility>

namespace hola::ui {

namespace {

static WorkbenchTaskState workbench_task_state_from_auto_task(automation::AutoTask::State state) {
    switch (state) {
        case automation::AutoTask::State::Pending:
            return WorkbenchTaskState::Queued;
        case automation::AutoTask::State::Running:
            return WorkbenchTaskState::Running;
        case automation::AutoTask::State::Completed:
            return WorkbenchTaskState::Completed;
        case automation::AutoTask::State::Failed:
            return WorkbenchTaskState::Failed;
        case automation::AutoTask::State::Cancelled:
            return WorkbenchTaskState::Cancelled;
        default:
            return WorkbenchTaskState::Queued;
    }
}

static bool task_state_can_retry(WorkbenchTaskState state) {
    return state == WorkbenchTaskState::Failed || state == WorkbenchTaskState::Cancelled;
}

} // namespace

class WorkbenchAutomationBridge::BatchAutomationTask final : public automation::AutoTask {
public:
    BatchAutomationTask(std::weak_ptr<Workbench> workbench,
                        automation::BatchTemplate tmpl,
                        WorkbenchBatchRequest request)
        : workbench_(std::move(workbench))
        , tmpl_(std::move(tmpl))
        , request_(std::move(request)) {}

    std::string name() const override {
        return request_.task_name.empty() ? tmpl_.name() : request_.task_name;
    }

    void set_task_id(const StableId& task_id) {
        task_id_ = task_id;
    }

    Result<void> run(CancelTokenPtr cancel) override {
        automation::BatchProcessor processor;
        const auto weak_workbench = workbench_;
        const auto task_id = task_id_;

        processor.on_progress.connect([weak_workbench, task_id, this](automation::BatchProgress progress) {
            const f32 normalized = progress.percent <= 0.0f
                ? 0.0f
                : std::clamp(progress.percent / 100.0f, 0.0f, 1.0f);
            set_progress(normalized);
            if (task_id.is_nil()) {
                return;
            }
            if (auto workbench = weak_workbench.lock()) {
                workbench->update_task_state(task_id, WorkbenchTaskState::Running,
                                             normalized, progress.current_action);
            }
        });

        processor.on_error.connect([weak_workbench, task_id](std::string message) {
            if (task_id.is_nil()) {
                return;
            }
            if (auto workbench = weak_workbench.lock()) {
                workbench->update_task_state(task_id, WorkbenchTaskState::Running,
                                             0.0f, "batch_error", message);
            }
        });

        auto result = processor.run(tmpl_, request_.input_files, request_.variables, cancel);
        if (result.ok()) {
            set_progress(1.0f);
        }
        return result;
    }

private:
    std::weak_ptr<Workbench> workbench_;
    automation::BatchTemplate tmpl_;
    WorkbenchBatchRequest request_;
    StableId task_id_;
};

WorkbenchAutomationBridge::WorkbenchAutomationBridge(std::shared_ptr<Workbench> workbench,
                                                     automation::TaskQueue* queue)
    : workbench_(std::move(workbench)) {
    attach_queue(queue);
}

WorkbenchAutomationBridge::~WorkbenchAutomationBridge() {
    std::lock_guard lock(mutex_);
    disconnect_queue_locked();
}

void WorkbenchAutomationBridge::attach_queue(automation::TaskQueue* queue) {
    std::lock_guard lock(mutex_);
    if (queue_ == queue) {
        return;
    }
    disconnect_queue_locked();
    queue_ = queue;
    connect_queue_locked();
}

automation::TaskQueue* WorkbenchAutomationBridge::queue() const {
    std::lock_guard lock(mutex_);
    return queue_;
}

std::shared_ptr<Workbench> WorkbenchAutomationBridge::workbench() const {
    return workbench_;
}

Result<StableId> WorkbenchAutomationBridge::enqueue_task(automation::AutoTaskPtr task,
                                                         WorkbenchTaskStateInfo task_state,
                                                         TaskReplayFactory replay_factory) {
    if (!task) {
        return Status::invalid_argument("automation task cannot be null", "ui.workbench_automation");
    }

    automation::TaskQueue* queue = nullptr;
    {
        std::lock_guard lock(mutex_);
        queue = queue_;
    }
    if (queue == nullptr) {
        return Status::failed_precondition("automation queue is not attached", "ui.workbench_automation");
    }
    if (!workbench_) {
        return Status::failed_precondition("workbench bridge is not attached", "ui.workbench_automation");
    }

    task_state.name = task_state.name.empty() ? task->name() : task_state.name;
    const bool replayable = task_state.retryable && static_cast<bool>(replay_factory);
    task_state.retryable = replayable;
    task_state.state = WorkbenchTaskState::Queued;
    task_state.progress = 0.0f;

    auto task_id = workbench_->register_task(std::move(task_state));
    if (!task_id.ok()) {
        return task_id.error();
    }

    if (auto* batch_task = dynamic_cast<BatchAutomationTask*>(task.get())) {
        batch_task->set_task_id(task_id.value());
    }

    {
        std::lock_guard lock(mutex_);
        task_ids_[task.get()] = task_id.value();
        if (replayable) {
            task_replay_factories_[task_id.value()] = std::move(replay_factory);
        } else {
            task_replay_factories_.erase(task_id.value());
        }
    }
    queue->enqueue(std::move(task));
    return task_id.value();
}

Result<StableId> WorkbenchAutomationBridge::enqueue_batch(const automation::BatchTemplate& tmpl,
                                                          WorkbenchBatchRequest request) {
    WorkbenchTaskStateInfo task_state;
    task_state.name = request.task_name.empty() ? tmpl.name() : request.task_name;
    task_state.batch_key = request.batch_key.empty() ? tmpl.name() : request.batch_key;
    task_state.scope_panel_ids = request.scope_panel_ids;
    task_state.retryable = request.retryable;

    TaskReplayFactory replay_factory;
    if (request.retryable) {
        const auto weak_workbench = std::weak_ptr<Workbench>(workbench_);
        auto replay_template = tmpl;
        auto replay_request = request;
        replay_factory = [weak_workbench,
                          replay_template = std::move(replay_template),
                          replay_request = std::move(replay_request)]() mutable -> automation::AutoTaskPtr {
            return std::make_shared<BatchAutomationTask>(weak_workbench,
                                                         replay_template,
                                                         replay_request);
        };
    }

    auto task = std::make_shared<BatchAutomationTask>(workbench_, tmpl, std::move(request));
    return enqueue_task(task, std::move(task_state), std::move(replay_factory));
}

Status WorkbenchAutomationBridge::validate_retry_task(const StableId& task_id) const {
    automation::TaskQueue* queue = nullptr;
    bool has_replay_factory = false;
    {
        std::lock_guard lock(mutex_);
        queue = queue_;
        const auto replay_it = task_replay_factories_.find(task_id);
        has_replay_factory =
            replay_it != task_replay_factories_.end() && static_cast<bool>(replay_it->second);
    }

    if (queue == nullptr) {
        return Status::failed_precondition("automation queue is not attached", "ui.workbench_automation");
    }
    if (!workbench_) {
        return Status::failed_precondition("workbench bridge is not attached", "ui.workbench_automation");
    }
    if (!has_replay_factory) {
        return Status::failed_precondition("workbench task cannot be replayed", "ui.workbench_automation");
    }

    const auto* task_state = workbench_->task(task_id);
    if (task_state == nullptr) {
        return Status::not_found("task not found", "ui.workbench_automation");
    }
    if (!task_state->retryable) {
        return Status::failed_precondition("workbench task is not retryable", "ui.workbench_automation");
    }
    if (!task_state_can_retry(task_state->state)) {
        return Status::failed_precondition("only failed or cancelled workbench tasks can be retried",
                                           "ui.workbench_automation");
    }

    return {};
}

Status WorkbenchAutomationBridge::retry_task(const StableId& task_id) {
    HOLA_TRY(validate_retry_task(task_id));

    automation::TaskQueue* queue = nullptr;
    TaskReplayFactory replay_factory;
    {
        std::lock_guard lock(mutex_);
        queue = queue_;
        const auto replay_it = task_replay_factories_.find(task_id);
        if (replay_it != task_replay_factories_.end()) {
            replay_factory = replay_it->second;
        }
    }

    if (queue == nullptr) {
        return Status::failed_precondition("automation queue is not attached", "ui.workbench_automation");
    }
    if (!replay_factory) {
        return Status::failed_precondition("workbench task cannot be replayed", "ui.workbench_automation");
    }

    auto task = replay_factory();
    if (!task) {
        return Status::failed_precondition("workbench task replay factory returned null",
                                           "ui.workbench_automation");
    }

    if (auto* batch_task = dynamic_cast<BatchAutomationTask*>(task.get())) {
        batch_task->set_task_id(task_id);
    }

    HOLA_TRY(workbench_->update_task_state(task_id,
                                           WorkbenchTaskState::Queued,
                                           0.0f,
                                           "task_requeued",
                                           {}));

    {
        std::lock_guard lock(mutex_);
        for (auto it = task_ids_.begin(); it != task_ids_.end();) {
            if (it->second == task_id) {
                it = task_ids_.erase(it);
            } else {
                ++it;
            }
        }
        task_ids_[task.get()] = task_id;
    }

    queue->enqueue(std::move(task));
    return {};
}

Status WorkbenchAutomationBridge::forget_task(const StableId& task_id) {
    {
        std::lock_guard lock(mutex_);
        for (auto it = task_ids_.begin(); it != task_ids_.end();) {
            if (it->second == task_id) {
                it = task_ids_.erase(it);
            } else {
                ++it;
            }
        }
        task_replay_factories_.erase(task_id);
    }

    if (!workbench_) {
        return Status::failed_precondition("workbench bridge is not attached", "ui.workbench_automation");
    }
    return workbench_->remove_task(task_id);
}

void WorkbenchAutomationBridge::disconnect_queue_locked() {
    if (queue_ == nullptr) {
        return;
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

void WorkbenchAutomationBridge::connect_queue_locked() {
    if (queue_ == nullptr) {
        return;
    }

    started_conn_ = queue_->on_task_started.connect([this](automation::AutoTaskPtr task) {
        on_task_started(std::move(task));
    });
    completed_conn_ = queue_->on_task_completed.connect([this](automation::AutoTaskPtr task) {
        on_task_completed(std::move(task));
    });
    failed_conn_ = queue_->on_task_failed.connect([this](automation::AutoTaskPtr task) {
        on_task_failed(std::move(task));
    });
}

void WorkbenchAutomationBridge::on_task_started(automation::AutoTaskPtr task) {
    StableId task_id;
    {
        std::lock_guard lock(mutex_);
        const auto it = task_ids_.find(task.get());
        if (it == task_ids_.end()) {
            return;
        }
        task_id = it->second;
    }
    if (workbench_) {
        workbench_->update_task_state(task_id, WorkbenchTaskState::Running,
                                      task->progress(), "task_started");
    }
}

void WorkbenchAutomationBridge::on_task_completed(automation::AutoTaskPtr task) {
    StableId task_id;
    {
        std::lock_guard lock(mutex_);
        const auto it = task_ids_.find(task.get());
        if (it == task_ids_.end()) {
            return;
        }
        task_id = it->second;
    }
    if (workbench_) {
        workbench_->update_task_state(task_id, WorkbenchTaskState::Completed,
                                      1.0f, "task_completed");
    }
}

void WorkbenchAutomationBridge::on_task_failed(automation::AutoTaskPtr task) {
    StableId task_id;
    {
        std::lock_guard lock(mutex_);
        const auto it = task_ids_.find(task.get());
        if (it == task_ids_.end()) {
            return;
        }
        task_id = it->second;
    }
    if (!workbench_) {
        return;
    }

    const auto state = workbench_task_state_from_auto_task(task->state());
    workbench_->update_task_state(task_id, state,
                                  std::clamp(task->progress(), 0.0f, 1.0f),
                                  "task_failed",
                                  task->error_message());
}

} // namespace hola::ui
