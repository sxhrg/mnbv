#pragma once

#include "hola/core/cancel_token.h"
#include "hola/core/signal.h"
#include "hola/core/stable_id.h"
#include "hola/core/status.h"
#include "hola/core/types.h"
#include "hola/media/ingest_workflow.h"

#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace hola::media {

enum class IngestQueueRunnerEventKind : i32 {
    Claimed = 0,
    Completed,
    CompletedWithIssues,
    Failed,
    RecoveredClaims,
};

struct IngestQueueRunnerRequest {
    IngestWorkflowRequest workflow_request;
    i32 poll_interval_ms = 250;
    bool stop_on_workflow_error = false;
    bool resume_recovered_claims = true;
};

struct IngestQueueRunnerProgress {
    IngestQueueRunnerEventKind event = IngestQueueRunnerEventKind::Claimed;
    StableId queue_id;
    std::string root_path;
    size_t pending_queue_items = 0;
    size_t recovered_queue_items = 0;
    i64 completed_workflows = 0;
    i64 completed_with_issues = 0;
    i64 failed_workflows = 0;
    std::string message;
};

struct IngestQueueRunnerState {
    bool running = false;
    bool processing = false;
    size_t recovered_queue_items = 0;
    i64 completed_workflows = 0;
    i64 completed_with_issues = 0;
    i64 failed_workflows = 0;
    StableId active_queue_id;
    std::string active_root_path;
    Status last_error;
};

std::string_view ingest_queue_runner_event_kind_name(IngestQueueRunnerEventKind kind);

class IngestQueueRunner {
public:
    IngestQueueRunner() = default;
    ~IngestQueueRunner();

    IngestQueueRunner(const IngestQueueRunner&) = delete;
    IngestQueueRunner& operator=(const IngestQueueRunner&) = delete;

    Result<void> start(const IngestQueueRunnerRequest& request,
                       IngestQueue* queue,
                       AssetRegistry* registry = nullptr,
                       IngestLedger* ledger = nullptr);
    void stop();

    bool running() const;
    IngestQueueRunnerState state() const;

    Signal<IngestQueueRunnerProgress> on_progress;
    Signal<CardIngestProgress> on_ingest_progress;
    Signal<IngestWorkflowResult> on_result;
    Signal<Status> on_error;

private:
    void run_loop();

    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::thread worker_;
    std::unique_ptr<CancelToken> active_cancel_;
    IngestQueueRunnerRequest request_;
    IngestQueue* queue_ = nullptr;
    AssetRegistry* registry_ = nullptr;
    IngestLedger* ledger_ = nullptr;
    bool running_ = false;
    bool stop_requested_ = false;
    bool processing_ = false;
    size_t recovered_queue_items_ = 0;
    i64 completed_workflows_ = 0;
    i64 completed_with_issues_ = 0;
    i64 failed_workflows_ = 0;
    StableId active_queue_id_;
    std::string active_root_path_;
    Status last_error_;
};

} // namespace hola::media
