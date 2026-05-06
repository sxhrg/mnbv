#pragma once

#include "hola/automation/batch_template.h"
#include "hola/automation/task_queue.h"
#include "hola/ui/workbench.h"

#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace hola::ui {

struct WorkbenchBatchRequest {
    std::string task_name;
    std::string batch_key;
    std::vector<StableId> scope_panel_ids;
    std::vector<std::string> input_files;
    std::unordered_map<std::string, std::string> variables;
    bool retryable = true;
};

class WorkbenchAutomationBridge final {
public:
    using TaskReplayFactory = std::function<automation::AutoTaskPtr()>;

    explicit WorkbenchAutomationBridge(std::shared_ptr<Workbench> workbench,
                                       automation::TaskQueue* queue = nullptr);
    ~WorkbenchAutomationBridge();

    WorkbenchAutomationBridge(const WorkbenchAutomationBridge&) = delete;
    WorkbenchAutomationBridge& operator=(const WorkbenchAutomationBridge&) = delete;

    void attach_queue(automation::TaskQueue* queue);
    automation::TaskQueue* queue() const;
    std::shared_ptr<Workbench> workbench() const;

    Result<StableId> enqueue_task(automation::AutoTaskPtr task,
                                  WorkbenchTaskStateInfo task_state,
                                  TaskReplayFactory replay_factory = {});
    Result<StableId> enqueue_batch(const automation::BatchTemplate& tmpl,
                                   WorkbenchBatchRequest request);
    Status validate_retry_task(const StableId& task_id) const;
    Status retry_task(const StableId& task_id);
    Status forget_task(const StableId& task_id);

private:
    class BatchAutomationTask;

    void disconnect_queue_locked();
    void connect_queue_locked();
    void on_task_started(automation::AutoTaskPtr task);
    void on_task_completed(automation::AutoTaskPtr task);
    void on_task_failed(automation::AutoTaskPtr task);

    std::shared_ptr<Workbench> workbench_;
    automation::TaskQueue* queue_ = nullptr;
    ConnectionId started_conn_ = 0;
    ConnectionId completed_conn_ = 0;
    ConnectionId failed_conn_ = 0;
    mutable std::mutex mutex_;
    std::unordered_map<const automation::AutoTask*, StableId> task_ids_;
    std::unordered_map<StableId, TaskReplayFactory, StableIdHash> task_replay_factories_;
};

} // namespace hola::ui
