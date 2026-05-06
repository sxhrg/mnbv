#include "hola/media/ingest_queue_runner.h"

#include <chrono>
#include <utility>

namespace hola::media {

namespace {

constexpr std::string_view kRecoveredClaimQueueNote = "recovered_after_restart";

} // namespace

std::string_view ingest_queue_runner_event_kind_name(IngestQueueRunnerEventKind kind) {
    switch (kind) {
        case IngestQueueRunnerEventKind::Claimed: return "claimed";
        case IngestQueueRunnerEventKind::Completed: return "completed";
        case IngestQueueRunnerEventKind::CompletedWithIssues: return "completed_with_issues";
        case IngestQueueRunnerEventKind::Failed: return "failed";
        case IngestQueueRunnerEventKind::RecoveredClaims: return "recovered_claims";
        default: return "claimed";
    }
}

IngestQueueRunner::~IngestQueueRunner() {
    stop();
}

Result<void> IngestQueueRunner::start(const IngestQueueRunnerRequest& request,
                                      IngestQueue* queue,
                                      AssetRegistry* registry,
                                      IngestLedger* ledger) {
    if (queue == nullptr) {
        return Status::invalid_argument(
            "Ingest queue runner requires a queue",
            "media.ingest_queue_runner");
    }
    if (request.poll_interval_ms <= 0) {
        return Status::invalid_argument(
            "Ingest queue runner poll_interval_ms must be positive",
            "media.ingest_queue_runner");
    }

    std::lock_guard<std::mutex> lock(mutex_);
    if (running_ || worker_.joinable()) {
        return Status::already_exists(
            "Ingest queue runner is already running",
            "media.ingest_queue_runner");
    }

    request_ = request;
    queue_ = queue;
    registry_ = registry;
    ledger_ = ledger;
    running_ = true;
    stop_requested_ = false;
    processing_ = false;
    recovered_queue_items_ = request.resume_recovered_claims
        ? queue_->recover_claimed_items(kRecoveredClaimQueueNote)
        : 0;
    completed_workflows_ = 0;
    completed_with_issues_ = 0;
    failed_workflows_ = 0;
    active_queue_id_ = {};
    active_root_path_.clear();
    last_error_ = {};
    active_cancel_ = std::make_unique<CancelToken>();
    worker_ = std::thread([this]() {
        run_loop();
    });
    return {};
}

void IngestQueueRunner::stop() {
    std::thread worker;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!worker_.joinable() && !running_) {
            return;
        }

        stop_requested_ = true;
        if (active_cancel_) {
            active_cancel_->cancel_with_reason("runner_stopped");
        }
        wake_.notify_all();
        worker = std::move(worker_);
    }

    if (worker.joinable()) {
        worker.join();
    }

    std::lock_guard<std::mutex> lock(mutex_);
    running_ = false;
    processing_ = false;
    active_queue_id_ = {};
    active_root_path_.clear();
    active_cancel_.reset();
    queue_ = nullptr;
    registry_ = nullptr;
    ledger_ = nullptr;
}

bool IngestQueueRunner::running() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return running_;
}

IngestQueueRunnerState IngestQueueRunner::state() const {
    std::lock_guard<std::mutex> lock(mutex_);

    IngestQueueRunnerState state;
    state.running = running_;
    state.processing = processing_;
    state.recovered_queue_items = recovered_queue_items_;
    state.completed_workflows = completed_workflows_;
    state.completed_with_issues = completed_with_issues_;
    state.failed_workflows = failed_workflows_;
    state.active_queue_id = active_queue_id_;
    state.active_root_path = active_root_path_;
    state.last_error = last_error_;
    return state;
}

void IngestQueueRunner::run_loop() {
    IngestQueueRunnerRequest request;
    CancelToken* cancel = nullptr;
    IngestQueue* queue = nullptr;
    AssetRegistry* registry = nullptr;
    IngestLedger* ledger = nullptr;
    size_t recovered_queue_items = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        request = request_;
        cancel = active_cancel_.get();
        queue = queue_;
        registry = registry_;
        ledger = ledger_;
        recovered_queue_items = recovered_queue_items_;
    }

    auto should_stop = [this]() {
        std::lock_guard<std::mutex> lock(mutex_);
        return stop_requested_;
    };

    auto wait_interval = [this, &request]() {
        std::unique_lock<std::mutex> lock(mutex_);
        return wake_.wait_for(lock,
                              std::chrono::milliseconds(request.poll_interval_ms),
                              [this]() {
                                  return stop_requested_;
                              });
    };

    auto set_last_error = [this](const Status& status) {
        std::lock_guard<std::mutex> lock(mutex_);
        last_error_ = status;
    };

    Signal<CardIngestProgress> forwarded_progress;
    forwarded_progress.connect([this](CardIngestProgress progress) {
        on_ingest_progress.emit(progress);
    });

    if (recovered_queue_items > 0) {
        IngestQueueRunnerProgress recovered_progress;
        recovered_progress.event = IngestQueueRunnerEventKind::RecoveredClaims;
        recovered_progress.pending_queue_items = queue->pending_count();
        recovered_progress.recovered_queue_items = recovered_queue_items;
        recovered_progress.message.assign(kRecoveredClaimQueueNote.begin(),
                                          kRecoveredClaimQueueNote.end());
        on_progress.emit(recovered_progress);
    }

    while (!should_stop()) {
        auto claimed = queue->claim_next();
        if (!claimed) {
            if (claimed.error().code() != StatusCode::NotFound) {
                set_last_error(claimed.error());
                on_error.emit(claimed.error());
                if (request.stop_on_workflow_error) {
                    break;
                }
            }
            if (wait_interval()) {
                break;
            }
            continue;
        }

        const IngestQueueItem queue_item = claimed.value();
        {
            std::lock_guard<std::mutex> lock(mutex_);
            processing_ = true;
            active_queue_id_ = queue_item.queue_id;
            active_root_path_ = queue_item.root_path;
            last_error_ = {};
        }

        IngestQueueRunnerProgress claimed_progress;
        claimed_progress.event = IngestQueueRunnerEventKind::Claimed;
        claimed_progress.queue_id = queue_item.queue_id;
        claimed_progress.root_path = queue_item.root_path;
        claimed_progress.pending_queue_items = queue->pending_count();
        claimed_progress.message = "claimed";
        {
            std::lock_guard<std::mutex> lock(mutex_);
            claimed_progress.completed_workflows = completed_workflows_;
            claimed_progress.completed_with_issues = completed_with_issues_;
            claimed_progress.failed_workflows = failed_workflows_;
        }
        on_progress.emit(claimed_progress);

        IngestWorkflowRequest workflow_request = request.workflow_request;
        workflow_request.queue_item = queue_item;
        auto workflow_result = IngestWorkflow::run(workflow_request,
                                                   queue,
                                                   registry,
                                                   ledger,
                                                   &forwarded_progress,
                                                   cancel);
        if (!workflow_result) {
            const Status status = workflow_result.error();
            const bool cancelled_by_stop =
                status.code() == StatusCode::Cancelled && should_stop();

            IngestQueueRunnerProgress failed_progress;
            failed_progress.event = IngestQueueRunnerEventKind::Failed;
            failed_progress.queue_id = queue_item.queue_id;
            failed_progress.root_path = queue_item.root_path;
            failed_progress.pending_queue_items = queue->pending_count();
            failed_progress.message = status.message();
            {
                std::lock_guard<std::mutex> lock(mutex_);
                processing_ = false;
                active_queue_id_ = {};
                active_root_path_.clear();
                if (!cancelled_by_stop) {
                    ++failed_workflows_;
                    last_error_ = status;
                }
                failed_progress.completed_workflows = completed_workflows_;
                failed_progress.completed_with_issues = completed_with_issues_;
                failed_progress.failed_workflows = failed_workflows_;
            }

            if (cancelled_by_stop) {
                break;
            }

            on_progress.emit(failed_progress);
            on_error.emit(status);
            if (request.stop_on_workflow_error) {
                break;
            }
            continue;
        }

        IngestWorkflowResult result = std::move(workflow_result.value());
        IngestQueueRunnerProgress completed_progress;
        completed_progress.queue_id = result.queue_id;
        completed_progress.root_path = queue_item.root_path;
        completed_progress.pending_queue_items = queue->pending_count();
        switch (result.outcome) {
            case IngestWorkflowOutcome::Completed:
                completed_progress.event = IngestQueueRunnerEventKind::Completed;
                completed_progress.message = "completed";
                break;
            case IngestWorkflowOutcome::CompletedWithIssues:
                completed_progress.event = IngestQueueRunnerEventKind::CompletedWithIssues;
                completed_progress.message = "completed_with_issues";
                break;
            case IngestWorkflowOutcome::Failed:
                completed_progress.event = IngestQueueRunnerEventKind::Failed;
                completed_progress.message = "failed";
                break;
        }

        {
            std::lock_guard<std::mutex> lock(mutex_);
            processing_ = false;
            active_queue_id_ = {};
            active_root_path_.clear();
            last_error_ = {};
            switch (result.outcome) {
                case IngestWorkflowOutcome::Completed:
                    ++completed_workflows_;
                    break;
                case IngestWorkflowOutcome::CompletedWithIssues:
                    ++completed_with_issues_;
                    break;
                case IngestWorkflowOutcome::Failed:
                    ++failed_workflows_;
                    break;
            }
            completed_progress.completed_workflows = completed_workflows_;
            completed_progress.completed_with_issues = completed_with_issues_;
            completed_progress.failed_workflows = failed_workflows_;
        }

        on_progress.emit(completed_progress);
        on_result.emit(result);
        if (request.stop_on_workflow_error &&
            result.outcome == IngestWorkflowOutcome::Failed) {
            break;
        }
    }

    std::lock_guard<std::mutex> lock(mutex_);
    running_ = false;
    processing_ = false;
    active_queue_id_ = {};
    active_root_path_.clear();
}

} // namespace hola::media
