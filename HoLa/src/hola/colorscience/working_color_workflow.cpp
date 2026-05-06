#include "hola/colorscience/working_color_workflow.h"

#include "hola/core/type_meta.h"

#include <algorithm>
#include <chrono>
#include <mutex>
#include <utility>

namespace hola::color {

namespace {

constexpr char kWorkingColorWorkflowDomain[] = "working_color_workflow";

template <typename T>
void register_named_type(std::string_view name) {
    auto status = TypeRegistry::instance().register_type(
        make_type_meta<T>(std::string(name)));
    if (!status.ok() && status.code() != StatusCode::AlreadyExists) {
        // Best-effort type metadata registration.
    }
}

i64 workflow_now_us() {
    using namespace std::chrono;
    return duration_cast<microseconds>(
        system_clock::now().time_since_epoch()).count();
}

Result<WorkingColorPipelineDocument> build_session_document(
    const WorkingColorGraph& graph,
    const WorkingColorPipelineDocument& document,
    std::string summary) {
    WorkingColorPipelineDocument temp("Working Color Workflow Session");
    temp.set_lifecycle_route(document.lifecycle_route());
    temp.set_governance_rules(document.governance_rules());

    const auto version_id = temp.active_version_id();
    auto replaced = temp.replace_version_graph(
        version_id,
        graph,
        "system",
        std::move(summary));
    if (!replaced.ok()) {
        return replaced.error();
    }
    return temp;
}

std::string normalize_actor(std::string actor) {
    return actor.empty() ? "system" : actor;
}

i32 count_unresolved_workflow_bindings(const WorkingColorBridgeManifest& manifest) {
    i32 count = 0;
    for (const auto& binding : manifest.bindings) {
        if (!binding.resolved) {
            ++count;
        }
    }
    return count;
}

std::string workflow_governance_status_message(const WorkingColorGovernanceReport& report) {
    if (report.publish_ready) {
        return "publish_ready";
    }
    if (!report.compile_status.ok()) {
        return report.compile_status.message();
    }
    if (!report.bridge_contracts_valid) {
        return "bridge_contract_invalid";
    }
    if (!report.bridge_manifest_resolved) {
        return "bridge_manifest_unresolved";
    }
    if (!report.lifecycle_bound) {
        return "lifecycle_route_unbound";
    }
    if (report.layout.requires_reflow) {
        return "layout_requires_reflow";
    }
    if (report.validation.has_errors()) {
        return "validation_failed";
    }
    return "governance_blocked";
}

std::string default_session_version_name(
    const WorkingColorPipelineDocument& document,
    const WorkingColorVersion* base_version,
    std::string requested_name) {
    if (!requested_name.empty()) {
        return requested_name;
    }
    if (base_version != nullptr && !base_version->name.empty()) {
        return base_version->name + " Session";
    }
    return "Working Color Version " + std::to_string(document.versions().size() + 1);
}

WorkingColorBackgroundTaskState task_state_from_auto_task(
    const automation::AutoTask& task,
    StatusCode last_status_code) {
    if (task.state() == automation::AutoTask::State::Cancelled ||
        last_status_code == StatusCode::Cancelled) {
        return WorkingColorBackgroundTaskState::Cancelled;
    }
    if (task.state() == automation::AutoTask::State::Completed) {
        return WorkingColorBackgroundTaskState::Completed;
    }
    if (task.state() == automation::AutoTask::State::Running) {
        return WorkingColorBackgroundTaskState::Running;
    }
    if (task.state() == automation::AutoTask::State::Pending) {
        return WorkingColorBackgroundTaskState::Pending;
    }
    return WorkingColorBackgroundTaskState::Failed;
}

} // namespace

WorkingColorWorkflowSession::WorkingColorWorkflowSession(
    std::shared_ptr<WorkingColorPipelineDocument> document,
    WorkingColorVersionId base_version_id)
    : document_(std::move(document)) {
    register_working_color_workflow_types();

    if (!document_) {
        state_ = WorkingColorSessionState::Failed;
        staged_graph_ = make_default_working_color_graph();
        return;
    }

    base_version_id_ = base_version_id.is_nil()
        ? document_->active_version_id()
        : base_version_id;
    if (const auto* version = document_->find_version(base_version_id_); version != nullptr) {
        staged_graph_ = version->graph;
        fingerprint_ = version->fingerprint;
    } else if (const auto* active = document_->active_version(); active != nullptr) {
        base_version_id_ = active->id;
        staged_graph_ = active->graph;
        fingerprint_ = active->fingerprint;
    } else {
        staged_graph_ = make_default_working_color_graph();
    }
}

Result<void> WorkingColorWorkflowSession::ensure_document() const {
    if (!document_) {
        return Status::failed_precondition(
            "Working color workflow session is detached from a document",
            kWorkingColorWorkflowDomain);
    }
    return {};
}

void WorkingColorWorkflowSession::mark_dirty() {
    dirty_ = true;
    state_ = WorkingColorSessionState::Dirty;
    last_diagnostics_.reset();
    fingerprint_.clear();
}

Result<void> WorkingColorWorkflowSession::replace_staged_graph(WorkingColorGraph graph) {
    HOLA_TRY(ensure_document());
    normalize_working_color_graph_placement_modes(graph);
    staged_graph_ = std::move(graph);
    mark_dirty();
    return {};
}

Result<WorkingColorNodeId> WorkingColorWorkflowSession::add_node(
    WorkingColorNodeKind kind,
    WorkingColorNodePlacement placement,
    std::string name) {
    HOLA_TRY(ensure_document());
    auto added = add_working_color_node(staged_graph_, kind, placement, std::move(name));
    if (!added.ok()) {
        return added.error();
    }
    mark_dirty();
    return added.value();
}

Result<WorkingColorNodeId> WorkingColorWorkflowSession::insert_node_between(
    WorkingColorNodeId from,
    WorkingColorNodeId to,
    WorkingColorNodeKind kind,
    std::string name) {
    HOLA_TRY(ensure_document());
    auto inserted = insert_working_color_node_between(
        staged_graph_,
        from,
        to,
        kind,
        std::move(name));
    if (!inserted.ok()) {
        return inserted.error();
    }
    mark_dirty();
    return inserted.value();
}

Result<void> WorkingColorWorkflowSession::remove_node(
    WorkingColorNodeId id,
    bool reconnect_neighbors) {
    HOLA_TRY(ensure_document());
    HOLA_TRY(remove_working_color_node(staged_graph_, id, reconnect_neighbors));
    mark_dirty();
    return {};
}

Result<void> WorkingColorWorkflowSession::connect_nodes(
    WorkingColorNodeId from,
    WorkingColorNodeId to,
    bool enabled) {
    HOLA_TRY(ensure_document());
    HOLA_TRY(connect_working_color_nodes(staged_graph_, from, to, enabled));
    mark_dirty();
    return {};
}

Result<void> WorkingColorWorkflowSession::disconnect_nodes(
    WorkingColorNodeId from,
    WorkingColorNodeId to) {
    HOLA_TRY(ensure_document());
    HOLA_TRY(disconnect_working_color_nodes(staged_graph_, from, to));
    mark_dirty();
    return {};
}

Result<void> WorkingColorWorkflowSession::move_node(
    WorkingColorNodeId id,
    WorkingColorNodePlacement placement) {
    HOLA_TRY(ensure_document());
    HOLA_TRY(move_working_color_node(staged_graph_, id, placement));
    mark_dirty();
    return {};
}

Result<void> WorkingColorWorkflowSession::apply_node_placements(
    const std::vector<WorkingColorNodePlacementUpdate>& updates) {
    HOLA_TRY(ensure_document());
    HOLA_TRY(apply_working_color_node_placements(staged_graph_, updates));
    mark_dirty();
    return {};
}

Result<void> WorkingColorWorkflowSession::rename_node(
    WorkingColorNodeId id,
    std::string name) {
    HOLA_TRY(ensure_document());
    HOLA_TRY(rename_working_color_node(staged_graph_, id, std::move(name)));
    mark_dirty();
    return {};
}

Result<void> WorkingColorWorkflowSession::set_node_enabled(
    WorkingColorNodeId id,
    bool enabled) {
    HOLA_TRY(ensure_document());
    HOLA_TRY(set_working_color_node_enabled(staged_graph_, id, enabled));
    mark_dirty();
    return {};
}

Result<void> WorkingColorWorkflowSession::set_node_mix(
    WorkingColorNodeId id,
    f32 mix) {
    HOLA_TRY(ensure_document());
    HOLA_TRY(set_working_color_node_mix(staged_graph_, id, mix));
    mark_dirty();
    return {};
}

Result<void> WorkingColorWorkflowSession::update_node_settings(
    WorkingColorNodeId id,
    WorkingColorNodeSettings settings) {
    HOLA_TRY(ensure_document());
    HOLA_TRY(update_working_color_node_settings(staged_graph_, id, std::move(settings)));
    mark_dirty();
    return {};
}

Result<WorkingColorSessionSnapshot> WorkingColorWorkflowSession::snapshot() const {
    HOLA_TRY(ensure_document());

    WorkingColorSessionSnapshot snapshot;
    snapshot.session_id = id_;
    snapshot.document_id = document_->id();
    snapshot.base_version_id = base_version_id_;
    snapshot.state = state_;
    snapshot.graph = staged_graph_;
    snapshot.validation = validate_working_color_graph(staged_graph_);
    snapshot.layout = diagnose_working_color_layout(staged_graph_);
    snapshot.reference_semantics = effective_working_color_reference_semantics(staged_graph_);
    snapshot.diagnostics = last_diagnostics_;
    auto staged_document = build_session_document(
        staged_graph_,
        *document_,
        "Workflow session snapshot");
    if (staged_document.ok()) {
        auto governance = staged_document.value().governance_report(
            staged_document.value().active_version_id());
        if (governance.ok()) {
            snapshot.governance = governance.value();
            snapshot.governance_status =
                workflow_governance_status_message(governance.value());
            snapshot.unresolved_bridge_count =
                count_unresolved_workflow_bindings(governance.value().bridge_manifest);
            snapshot.bridge_manifest_resolved =
                governance.value().bridge_manifest_resolved;
            snapshot.bridge_contracts_valid =
                governance.value().bridge_contracts_valid;
            snapshot.publish_ready = governance.value().publish_ready;
        }
    }
    snapshot.dirty = dirty_;
    if (last_diagnostics_.has_value() && !last_diagnostics_->fingerprint.empty()) {
        snapshot.fingerprint = last_diagnostics_->fingerprint;
    } else {
        snapshot.fingerprint = fingerprint_working_color_graph_state(staged_graph_);
    }
    return snapshot;
}

Result<WorkingColorDiagnosticsSnapshot> WorkingColorWorkflowSession::diagnose(
    const WorkingColorAssetResolver& assets) {
    HOLA_TRY(ensure_document());

    auto staged_document = build_session_document(
        staged_graph_,
        *document_,
        "Workflow session diagnostics");
    if (!staged_document.ok()) {
        return staged_document.error();
    }

    auto diagnostics = staged_document.value().diagnose_version(
        staged_document.value().active_version_id(),
        assets);
    if (!diagnostics.ok()) {
        return diagnostics.error();
    }

    last_diagnostics_ = diagnostics.value();
    fingerprint_ = diagnostics.value().fingerprint;
    if (!diagnostics.value().status.ok() ||
        diagnostics.value().validation.has_errors() ||
        diagnostics.value().layout.requires_reflow) {
        auto recovery = plan_recovery();
        state_ = recovery.ok()
            ? WorkingColorSessionState::Recoverable
            : WorkingColorSessionState::Failed;
    } else {
        state_ = WorkingColorSessionState::Diagnosed;
    }
    return diagnostics.value();
}

Result<WorkingColorDiagnosticsSnapshot> WorkingColorWorkflowSession::diagnose(
    const img::Image& probe_image,
    const WorkingColorAssetResolver& assets) {
    HOLA_TRY(ensure_document());

    auto staged_document = build_session_document(
        staged_graph_,
        *document_,
        "Workflow session probe diagnostics");
    if (!staged_document.ok()) {
        return staged_document.error();
    }

    auto diagnostics = staged_document.value().diagnose_version(
        staged_document.value().active_version_id(),
        probe_image,
        assets);
    if (!diagnostics.ok()) {
        return diagnostics.error();
    }

    last_diagnostics_ = diagnostics.value();
    fingerprint_ = diagnostics.value().fingerprint;
    if (!diagnostics.value().status.ok() ||
        diagnostics.value().validation.has_errors() ||
        diagnostics.value().layout.requires_reflow) {
        auto recovery = plan_recovery();
        state_ = recovery.ok()
            ? WorkingColorSessionState::Recoverable
            : WorkingColorSessionState::Failed;
    } else {
        state_ = WorkingColorSessionState::Diagnosed;
    }
    return diagnostics.value();
}

Result<WorkingColorLayoutNormalizationResult> WorkingColorWorkflowSession::normalize_layout(
    const WorkingColorLayoutConfig& config) {
    HOLA_TRY(ensure_document());

    auto normalized = normalize_working_color_graph_layout(staged_graph_, config);
    if (normalized.changed) {
        staged_graph_ = normalized.graph;
        last_diagnostics_.reset();
        fingerprint_ = normalized.fingerprint;
        dirty_ = true;
        state_ = WorkingColorSessionState::Dirty;
    }
    return normalized;
}

Result<void> WorkingColorWorkflowSession::restore_persisted_state(
    WorkingColorSessionState state,
    bool dirty,
    std::string fingerprint,
    std::optional<WorkingColorDiagnosticsSnapshot> diagnostics) {
    HOLA_TRY(ensure_document());

    if (diagnostics.has_value()) {
        last_diagnostics_ = std::move(diagnostics);
        if (fingerprint.empty()) {
            fingerprint = last_diagnostics_->fingerprint;
        }
    } else {
        last_diagnostics_.reset();
    }

    state_ = state;
    dirty_ = dirty;
    fingerprint_ = fingerprint.empty()
        ? fingerprint_working_color_graph_state(staged_graph_)
        : std::move(fingerprint);
    return {};
}

Result<WorkingColorRecoveryPlan> WorkingColorWorkflowSession::plan_recovery() const {
    HOLA_TRY(ensure_document());

    WorkingColorRecoveryPlan plan;
    plan.source_version_id = base_version_id_;
    plan.reason = WorkingColorRecoveryReason::CompileFailure;
    plan.validation = validate_working_color_graph(staged_graph_);
    plan.original_layout = diagnose_working_color_layout(staged_graph_);

    if (!plan.validation.has_errors() && !plan.original_layout.requires_reflow) {
        return Status::failed_precondition(
            "Working color workflow session does not require recovery",
            kWorkingColorWorkflowDomain);
    }

    const auto sanitized = sanitize_working_color_graph(staged_graph_);
    plan.recovered_graph = sanitized.graph;
    plan.repairs = sanitized.repairs;
    plan.recovered_layout = diagnose_working_color_layout(plan.recovered_graph);
    plan.fingerprint = fingerprint_working_color_graph_state(plan.recovered_graph);
    plan.summary = plan.validation.has_errors()
        ? "Recovered invalid working color session graph"
        : "Normalized working color session layout";
    return plan;
}

Result<void> WorkingColorWorkflowSession::apply_recovery() {
    auto plan = plan_recovery();
    if (!plan.ok()) {
        return plan.error();
    }

    staged_graph_ = plan.value().recovered_graph;
    last_diagnostics_.reset();
    fingerprint_ = plan.value().fingerprint;
    dirty_ = true;
    state_ = WorkingColorSessionState::Dirty;
    return {};
}

Result<void> WorkingColorWorkflowSession::reset_to_base() {
    HOLA_TRY(ensure_document());

    const WorkingColorVersion* version = nullptr;
    if (!base_version_id_.is_nil()) {
        version = document_->find_version(base_version_id_);
    }
    if (version == nullptr) {
        version = document_->active_version();
    }
    if (version == nullptr) {
        return Status::not_found(
            "Working color workflow session base version not found",
            kWorkingColorWorkflowDomain);
    }

    base_version_id_ = version->id;
    staged_graph_ = version->graph;
    fingerprint_ = version->fingerprint;
    last_diagnostics_.reset();
    dirty_ = false;
    state_ = WorkingColorSessionState::Clean;
    return {};
}

Result<WorkingColorBridgeManifest> WorkingColorWorkflowSession::build_bridge_manifest() const {
    HOLA_TRY(ensure_document());

    auto staged_document = build_session_document(
        staged_graph_,
        *document_,
        "Workflow session bridge manifest");
    if (!staged_document.ok()) {
        return staged_document.error();
    }
    return staged_document.value().build_bridge_manifest(
        staged_document.value().active_version_id());
}

Result<WorkingColorVersionId> WorkingColorWorkflowSession::commit(
    std::string actor,
    std::string version_name,
    std::string summary,
    WorkingColorCommitPolicy policy) {
    HOLA_TRY(ensure_document());

    actor = normalize_actor(std::move(actor));
    if (document_->governance_rules().require_non_destructive_sessions &&
        policy.mode != WorkingColorCommitMode::NonDestructiveFork) {
        return Status::failed_precondition(
            "Working color governance requires non-destructive session commits",
            kWorkingColorWorkflowDomain);
    }

    WorkingColorGraph graph_to_commit = staged_graph_;
    const auto validation = validate_working_color_graph(graph_to_commit);
    const auto layout = diagnose_working_color_layout(graph_to_commit);
    const bool needs_recovery = validation.has_errors();
    const bool needs_reflow = layout.requires_reflow;
    if ((needs_recovery && !policy.auto_recover_invalid_graph) ||
        (needs_reflow && !policy.auto_reflow_layout)) {
        return Status::failed_precondition(
            "Working color workflow session requires recovery before commit",
            kWorkingColorWorkflowDomain);
    }
    if (needs_recovery || needs_reflow) {
        graph_to_commit = sanitize_working_color_graph(graph_to_commit).graph;
    }

    auto compiled = compile_working_color_graph(graph_to_commit);
    if (!compiled.ok()) {
        return compiled.error();
    }

    if (policy.run_governance_checks) {
        auto staged_document = build_session_document(
            graph_to_commit,
            *document_,
            "Workflow session pre-commit governance");
        if (!staged_document.ok()) {
            return staged_document.error();
        }
        auto governance = staged_document.value().governance_report(
            staged_document.value().active_version_id());
        if (!governance.ok()) {
            return governance.error();
        }
        if (!governance.value().compile_status.ok()) {
            return governance.value().compile_status;
        }
    }

    const auto* base_version = document_->find_version(base_version_id_);
    if (policy.create_checkpoint && base_version != nullptr) {
        (void)document_->create_recovery_point(
            base_version->id,
            WorkingColorRecoveryReason::OperatorCheckpoint,
            actor,
            "Checkpoint before working color session commit");
    }

    const std::string effective_summary = summary.empty()
        ? "Committed working color workflow session"
        : summary;
    WorkingColorVersionId committed_version_id;
    if (policy.mode == WorkingColorCommitMode::ReplaceDraft &&
        base_version != nullptr &&
        base_version->state == WorkingColorVersionState::Draft) {
        committed_version_id = base_version->id;
        HOLA_TRY(document_->replace_version_graph(
            committed_version_id,
            graph_to_commit,
            actor,
            effective_summary));
    } else {
        auto created = document_->create_version(
            default_session_version_name(*document_, base_version, std::move(version_name)),
            actor,
            effective_summary);
        if (!created.ok()) {
            return created.error();
        }
        committed_version_id = created.value();
        HOLA_TRY(document_->replace_version_graph(
            committed_version_id,
            graph_to_commit,
            actor,
            effective_summary));
    }

    if (policy.activate_after_commit) {
        HOLA_TRY(document_->set_active_version(
            committed_version_id,
            actor,
            "Activated committed working color session version"));
    }

    base_version_id_ = committed_version_id;
    staged_graph_ = std::move(graph_to_commit);
    fingerprint_ = fingerprint_working_color_graph_state(staged_graph_);
    last_diagnostics_.reset();
    dirty_ = false;
    state_ = WorkingColorSessionState::Clean;
    return committed_version_id;
}

class WorkingColorAutomationBridge::AutomationTaskBase : public automation::AutoTask {
public:
    explicit AutomationTaskBase(std::string task_name)
        : task_name_(std::move(task_name)) {}

    std::string name() const override { return task_name_; }
    StatusCode last_status_code() const { return last_status_code_; }
    const std::string& last_status_message() const { return last_status_message_; }

protected:
    void note_status(const Status& status) {
        last_status_code_ = status.code();
        if (!status.ok()) {
            last_status_message_ = status.message();
        }
    }

    void note_status_message(std::string message) {
        last_status_message_ = std::move(message);
    }

    void note_progress(f32 progress) {
        set_progress(std::clamp(progress, 0.0f, 1.0f));
    }

private:
    std::string task_name_;
    StatusCode last_status_code_ = StatusCode::Ok;
    std::string last_status_message_;
};

class WorkingColorAutomationBridge::BatchAutomationTask final
    : public WorkingColorAutomationBridge::AutomationTaskBase {
public:
    BatchAutomationTask(std::shared_ptr<WorkingColorPipelineDocument> document,
                        WorkingColorBatchTaskRequest request,
                        std::shared_ptr<WorkingColorBatchReport> batch_report_sink)
        : AutomationTaskBase(request.task_name.empty()
              ? "Working Color Batch"
              : request.task_name)
        , document_(std::move(document))
        , request_(std::move(request))
        , batch_report_sink_(std::move(batch_report_sink)) {}

    const std::shared_ptr<WorkingColorBatchReport>& batch_report() const {
        return batch_report_sink_;
    }

    Result<void> run(CancelTokenPtr cancel) override {
        if (!document_) {
            auto status = Status::failed_precondition(
                "Working color batch task is detached from a document",
                kWorkingColorWorkflowDomain);
            note_status(status);
            return status;
        }

        note_progress(0.05f);
        WorkingColorBatchProcessor processor;
        auto report = processor.run(
            *document_,
            request_.version_id,
            request_.items,
            request_.assets,
            cancel);
        if (!report.ok()) {
            note_status(report.error());
            return report.error();
        }
        if (batch_report_sink_) {
            *batch_report_sink_ = report.value();
        }
        note_progress(1.0f);
        note_status(report.value().status);
        if (!report.value().status.ok()) {
            note_status_message(report.value().status.message());
            return report.value().status;
        }
        return {};
    }

private:
    std::shared_ptr<WorkingColorPipelineDocument> document_;
    WorkingColorBatchTaskRequest request_;
    std::shared_ptr<WorkingColorBatchReport> batch_report_sink_;
};

class WorkingColorAutomationBridge::DiagnosticsAutomationTask final
    : public WorkingColorAutomationBridge::AutomationTaskBase {
public:
    DiagnosticsAutomationTask(std::shared_ptr<WorkingColorPipelineDocument> document,
                              WorkingColorDiagnosticTaskRequest request,
                              std::shared_ptr<WorkingColorDiagnosticsSnapshot> diagnostics_sink)
        : AutomationTaskBase(request.task_name.empty()
              ? "Working Color Diagnostics"
              : request.task_name)
        , document_(std::move(document))
        , request_(std::move(request))
        , diagnostics_sink_(std::move(diagnostics_sink)) {}

    Result<void> run(CancelTokenPtr cancel) override {
        if (cancel && cancel->is_cancelled()) {
            auto status = Status::cancelled(
                "Working color diagnostics task cancelled",
                kWorkingColorWorkflowDomain);
            note_status(status);
            return status;
        }
        if (!document_) {
            auto status = Status::failed_precondition(
                "Working color diagnostics task is detached from a document",
                kWorkingColorWorkflowDomain);
            note_status(status);
            return status;
        }

        note_progress(0.05f);
        Result<WorkingColorDiagnosticsSnapshot> diagnostics = request_.probe_image
            ? document_->diagnose_version(request_.version_id, *request_.probe_image, request_.assets)
            : document_->diagnose_version(request_.version_id, request_.assets);
        if (!diagnostics.ok()) {
            note_status(diagnostics.error());
            return diagnostics.error();
        }
        if (diagnostics_sink_) {
            *diagnostics_sink_ = diagnostics.value();
        }
        note_progress(1.0f);
        note_status(diagnostics.value().status);
        if (!diagnostics.value().status.ok()) {
            note_status_message(diagnostics.value().status.message());
            return diagnostics.value().status;
        }
        return {};
    }

private:
    std::shared_ptr<WorkingColorPipelineDocument> document_;
    WorkingColorDiagnosticTaskRequest request_;
    std::shared_ptr<WorkingColorDiagnosticsSnapshot> diagnostics_sink_;
};

WorkingColorAutomationBridge::WorkingColorAutomationBridge(
    std::shared_ptr<WorkingColorPipelineDocument> document,
    automation::TaskQueue* queue)
    : document_(std::move(document)) {
    register_working_color_workflow_types();
    attach_queue(queue);
}

WorkingColorAutomationBridge::~WorkingColorAutomationBridge() {
    std::lock_guard lock(mutex_);
    disconnect_queue_locked();
}

void WorkingColorAutomationBridge::attach_queue(automation::TaskQueue* queue) {
    std::lock_guard lock(mutex_);
    if (queue_ == queue) {
        return;
    }
    disconnect_queue_locked();
    queue_ = queue;
    connect_queue_locked();
}

automation::TaskQueue* WorkingColorAutomationBridge::queue() const {
    std::lock_guard lock(mutex_);
    return queue_;
}

void WorkingColorAutomationBridge::set_task_state_callback(
    std::function<void()> callback) {
    std::lock_guard lock(mutex_);
    task_state_callback_ = std::move(callback);
}

Result<WorkingColorTaskSubmission> WorkingColorAutomationBridge::enqueue_batch(
    WorkingColorBatchTaskRequest request) {
    std::lock_guard lock(mutex_);
    if (queue_ == nullptr) {
        return Status::failed_precondition(
            "Working color automation bridge has no attached queue",
            kWorkingColorWorkflowDomain);
    }

    WorkingColorTaskSubmission submission;
    submission.version_id = request.version_id;
    submission.name = request.task_name.empty() ? "Working Color Batch" : request.task_name;
    submission.task_id = WorkingColorTaskId::generate();
    submission.batch_report = std::make_shared<WorkingColorBatchReport>();

    WorkingColorBackgroundTask task_record;
    task_record.id = submission.task_id;
    task_record.name = submission.name;
    task_record.version_id = request.version_id;
    task_record.created_at_us = workflow_now_us();
    task_record.state = WorkingColorBackgroundTaskState::Pending;
    tasks_[task_record.id] = task_record;

    const std::string actor = normalize_actor(request.actor);
    auto task = std::make_shared<BatchAutomationTask>(
        document_,
        std::move(request),
        submission.batch_report);
    contexts_.emplace(
        task.get(),
        TaskContext{
            submission.task_id,
            submission.version_id,
            actor,
            true,
        });
    queue_->enqueue(task);
    return submission;
}

Result<WorkingColorTaskSubmission> WorkingColorAutomationBridge::enqueue_diagnostics(
    WorkingColorDiagnosticTaskRequest request) {
    std::lock_guard lock(mutex_);
    if (queue_ == nullptr) {
        return Status::failed_precondition(
            "Working color automation bridge has no attached queue",
            kWorkingColorWorkflowDomain);
    }

    WorkingColorTaskSubmission submission;
    submission.version_id = request.version_id;
    submission.name = request.task_name.empty()
        ? "Working Color Diagnostics"
        : request.task_name;
    submission.task_id = WorkingColorTaskId::generate();
    submission.diagnostics = std::make_shared<WorkingColorDiagnosticsSnapshot>();

    WorkingColorBackgroundTask task_record;
    task_record.id = submission.task_id;
    task_record.name = submission.name;
    task_record.version_id = request.version_id;
    task_record.created_at_us = workflow_now_us();
    task_record.state = WorkingColorBackgroundTaskState::Pending;
    tasks_[task_record.id] = task_record;

    const std::string actor = normalize_actor(request.actor);
    auto task = std::make_shared<DiagnosticsAutomationTask>(
        document_,
        std::move(request),
        submission.diagnostics);
    contexts_.emplace(
        task.get(),
        TaskContext{
            submission.task_id,
            submission.version_id,
            actor,
            false,
        });
    queue_->enqueue(task);
    return submission;
}

std::optional<WorkingColorBackgroundTask> WorkingColorAutomationBridge::find_task(
    WorkingColorTaskId id) const {
    std::lock_guard lock(mutex_);
    const auto it = tasks_.find(id);
    if (it == tasks_.end()) {
        return std::nullopt;
    }
    return it->second;
}

std::vector<WorkingColorBackgroundTask> WorkingColorAutomationBridge::tasks() const {
    std::lock_guard lock(mutex_);
    std::vector<WorkingColorBackgroundTask> result;
    result.reserve(tasks_.size());
    for (const auto& [id, task] : tasks_) {
        (void)id;
        result.push_back(task);
    }
    std::sort(result.begin(), result.end(), [](const auto& lhs, const auto& rhs) {
        return lhs.created_at_us < rhs.created_at_us;
    });
    return result;
}

void WorkingColorAutomationBridge::disconnect_queue_locked() {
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

void WorkingColorAutomationBridge::connect_queue_locked() {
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

void WorkingColorAutomationBridge::on_task_started(automation::AutoTaskPtr task) {
    TaskContext context;
    std::function<void()> callback;
    {
        std::lock_guard lock(mutex_);
        const auto it = contexts_.find(task.get());
        if (it == contexts_.end()) {
            return;
        }
        context = it->second;
        auto task_it = tasks_.find(context.id);
        if (task_it == tasks_.end()) {
            return;
        }
        task_it->second.state = WorkingColorBackgroundTaskState::Running;
        task_it->second.started_at_us = workflow_now_us();
        task_it->second.progress = std::clamp(task->progress(), 0.0f, 1.0f);
        callback = task_state_callback_;
    }

    if (!document_ || !document_->governance_rules().audit_background_tasks) {
        if (callback) {
            callback();
        }
        return;
    }
    (void)document_->record_audit_event(
        context.version_id,
        WorkingColorAuditAction::BackgroundTaskStarted,
        context.actor,
        context.batch_task
            ? "Started working color batch task"
            : "Started working color diagnostics task",
        {});
    if (callback) {
        callback();
    }
}

void WorkingColorAutomationBridge::on_task_completed(automation::AutoTaskPtr task) {
    TaskContext context;
    std::function<void()> callback;
    {
        std::lock_guard lock(mutex_);
        const auto it = contexts_.find(task.get());
        if (it == contexts_.end()) {
            return;
        }
        context = it->second;
        auto task_it = tasks_.find(context.id);
        if (task_it == tasks_.end()) {
            return;
        }
        task_it->second.state = WorkingColorBackgroundTaskState::Completed;
        task_it->second.finished_at_us = workflow_now_us();
        task_it->second.progress = 1.0f;
        task_it->second.last_error.clear();
        contexts_.erase(it);
        callback = task_state_callback_;
    }

    if (!document_) {
        if (callback) {
            callback();
        }
        return;
    }
    const auto* version = document_->find_version(context.version_id);
    const std::string fingerprint = version ? version->fingerprint : std::string{};
    if (document_->governance_rules().audit_background_tasks) {
        (void)document_->record_audit_event(
            context.version_id,
            WorkingColorAuditAction::BackgroundTaskCompleted,
            context.actor,
            context.batch_task
                ? "Completed working color batch task"
                : "Completed working color diagnostics task",
            fingerprint);
    }
    if (context.batch_task && document_->governance_rules().audit_batch_renders) {
        std::string summary = "Rendered working color batch";
        if (const auto* batch_task = dynamic_cast<const BatchAutomationTask*>(task.get());
            batch_task != nullptr && batch_task->batch_report()) {
            const auto& report = *batch_task->batch_report();
            summary += " total=" + std::to_string(report.total_items)
                + " succeeded=" + std::to_string(report.succeeded)
                + " failed=" + std::to_string(report.failed);
        }
        (void)document_->record_audit_event(
            context.version_id,
            WorkingColorAuditAction::BatchRendered,
            context.actor,
            std::move(summary),
            fingerprint);
    }
    if (callback) {
        callback();
    }
}

void WorkingColorAutomationBridge::on_task_failed(automation::AutoTaskPtr task) {
    TaskContext context;
    WorkingColorBackgroundTaskState state = WorkingColorBackgroundTaskState::Failed;
    std::string message = task->error_message();
    std::function<void()> callback;
    {
        std::lock_guard lock(mutex_);
        const auto it = contexts_.find(task.get());
        if (it == contexts_.end()) {
            return;
        }
        context = it->second;
        auto task_it = tasks_.find(context.id);
        if (task_it == tasks_.end()) {
            return;
        }

        auto* typed_task = dynamic_cast<AutomationTaskBase*>(task.get());
        const StatusCode last_status_code = typed_task != nullptr
            ? typed_task->last_status_code()
            : StatusCode::Internal;
        if (typed_task != nullptr && !typed_task->last_status_message().empty()) {
            message = typed_task->last_status_message();
        }
        state = task_state_from_auto_task(*task, last_status_code);
        task_it->second.state = state;
        task_it->second.finished_at_us = workflow_now_us();
        task_it->second.progress = std::clamp(task->progress(), 0.0f, 1.0f);
        task_it->second.last_error = message;
        contexts_.erase(it);
        callback = task_state_callback_;
    }

    if (!document_) {
        if (callback) {
            callback();
        }
        return;
    }
    if (document_->governance_rules().audit_background_tasks) {
        (void)document_->record_audit_event(
            context.version_id,
            WorkingColorAuditAction::BackgroundTaskFailed,
            context.actor,
            message.empty() ? "Working color background task failed" : message,
            {});
    }
    if (state != WorkingColorBackgroundTaskState::Cancelled &&
        document_->governance_rules().auto_recovery_on_failure) {
        (void)document_->create_recovery_point(
            context.version_id,
            WorkingColorRecoveryReason::RuntimeFailure,
            context.actor,
            "Automatic checkpoint after working color background task failure");
    }
    if (callback) {
        callback();
    }
}

void register_working_color_workflow_types() {
    static std::once_flag once;
    std::call_once(once, []() {
        register_working_color_pipeline_types();
        register_named_type<WorkingColorCommitPolicy>("hola.color.WorkingColorCommitPolicy");
        register_named_type<WorkingColorSessionSnapshot>("hola.color.WorkingColorSessionSnapshot");
        register_named_type<WorkingColorWorkflowSession>("hola.color.WorkingColorWorkflowSession");
        register_named_type<WorkingColorBatchTaskRequest>(
            "hola.color.WorkingColorBatchTaskRequest");
        register_named_type<WorkingColorDiagnosticTaskRequest>(
            "hola.color.WorkingColorDiagnosticTaskRequest");
        register_named_type<WorkingColorTaskSubmission>("hola.color.WorkingColorTaskSubmission");
        register_named_type<WorkingColorAutomationBridge>(
            "hola.color.WorkingColorAutomationBridge");
    });
}

} // namespace hola::color
