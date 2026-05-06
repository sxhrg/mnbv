#include "hola/ml/runtime.h"
#include "hola/ml/runtime_workspace.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <thread>
#include <unordered_map>

using namespace hola;
using namespace hola::ml;

namespace fs = std::filesystem;

namespace {

class IdentityModel final : public Model {
public:
    IdentityModel() {
        info_.name = "identity";
        info_.version = "1.0";
        info_.format = "native";
        info_.input_names = {"input"};
        info_.output_names = {"output"};
        info_.input_shapes["input"] = {1, 4};
        info_.output_shapes["output"] = {1, 4};
    }

    const ModelInfo& info() const override { return info_; }

    Result<std::unordered_map<std::string, Tensor>> infer(
        const std::unordered_map<std::string, Tensor>& inputs,
        CancelTokenPtr) override {
        const auto it = inputs.find("input");
        if (it == inputs.end()) {
            return Status::not_found("identity model missing input", "ml.runtime_probe");
        }

        std::unordered_map<std::string, Tensor> outputs;
        outputs.emplace("output", it->second.clone());
        return outputs;
    }

private:
    ModelInfo info_;
};

class WrongOutputShapeModel final : public Model {
public:
    WrongOutputShapeModel() {
        info_.name = "wrong_output_shape";
        info_.version = "1.0";
        info_.format = "native";
        info_.input_names = {"input"};
        info_.output_names = {"output"};
        info_.input_shapes["input"] = {1, 4};
        info_.output_shapes["output"] = {1, 4};
    }

    const ModelInfo& info() const override { return info_; }

    Result<std::unordered_map<std::string, Tensor>> infer(
        const std::unordered_map<std::string, Tensor>&,
        CancelTokenPtr) override {
        std::unordered_map<std::string, Tensor> outputs;
        outputs.emplace("output", Tensor::zeros({1, 5}));
        return outputs;
    }

private:
    ModelInfo info_;
};

class BlockingIdentityModel final : public Model {
public:
    explicit BlockingIdentityModel(std::shared_ptr<std::atomic<bool>> release_signal)
        : release_signal_(std::move(release_signal)) {
        info_.name = "blocking_identity";
        info_.version = "1.0";
        info_.format = "native";
        info_.input_names = {"input"};
        info_.output_names = {"output"};
        info_.input_shapes["input"] = {1, 4};
        info_.output_shapes["output"] = {1, 4};
    }

    const ModelInfo& info() const override { return info_; }

    Result<std::unordered_map<std::string, Tensor>> infer(
        const std::unordered_map<std::string, Tensor>& inputs,
        CancelTokenPtr cancel) override {
        const auto it = inputs.find("input");
        if (it == inputs.end()) {
            return Status::not_found("blocking identity model missing input",
                                     "ml.runtime_probe");
        }

        const auto deadline =
            std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (!release_signal_->load(std::memory_order_acquire)) {
            if (cancel && cancel->is_cancelled()) {
                return Status::cancelled("blocking identity model cancelled",
                                         "ml.runtime_probe");
            }
            if (std::chrono::steady_clock::now() >= deadline) {
                return Status::deadline_exceeded(
                    "blocking identity model timed out waiting for release signal",
                    "ml.runtime_probe");
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }

        std::unordered_map<std::string, Tensor> outputs;
        outputs.emplace("output", it->second.clone());
        return outputs;
    }

private:
    ModelInfo info_;
    std::shared_ptr<std::atomic<bool>> release_signal_;
};

fs::path make_temp_dir() {
    const auto stamp =
        std::chrono::steady_clock::now().time_since_epoch().count();
    const auto dir = fs::temp_directory_path() /
        ("hola_ml_runtime_probe_" + std::to_string(stamp));
    fs::create_directories(dir);
    return dir;
}

bool overwrite_file(const fs::path& path, const std::string& content) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream.is_open()) {
        return false;
    }
    stream.write(content.data(), static_cast<std::streamsize>(content.size()));
    return static_cast<bool>(stream);
}

bool read_file(const fs::path& path, std::string& content) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream.is_open()) {
        return false;
    }
    content.assign(std::istreambuf_iterator<char>(stream),
                   std::istreambuf_iterator<char>());
    return static_cast<bool>(stream) || stream.eof();
}

bool corrupt_first_tensor_checksum(const fs::path& manifest_path) {
    std::string manifest;
    if (!read_file(manifest_path, manifest)) {
        return false;
    }

    const auto tensors_pos = manifest.find("\"tensors\"");
    if (tensors_pos == std::string::npos) {
        return false;
    }

    const auto checksum_key = manifest.find("\"checksum\"", tensors_pos);
    if (checksum_key == std::string::npos) {
        return false;
    }

    const auto value_quote = manifest.find('"', manifest.find(':', checksum_key));
    if (value_quote == std::string::npos || value_quote + 1 >= manifest.size()) {
        return false;
    }

    const auto checksum_end = manifest.find('"', value_quote + 1);
    if (checksum_end == std::string::npos || checksum_end == value_quote + 1) {
        return false;
    }

    manifest[value_quote + 1] = manifest[value_quote + 1] == '0' ? '1' : '0';
    return overwrite_file(manifest_path, manifest);
}

bool has_audit_action(const std::vector<RuntimeAuditEntry>& audits,
                      std::string_view action) {
    return std::any_of(audits.begin(),
                       audits.end(),
                       [action](const RuntimeAuditEntry& entry) {
                           return entry.action == action;
                       });
}

bool has_workspace_audit_action(const std::vector<RuntimeWorkspaceAuditRecord>& audits,
                                RuntimeBackgroundTaskId task_id,
                                std::string_view action) {
    const auto task_id_text = task_id.to_string();
    return std::any_of(
        audits.begin(),
        audits.end(),
        [&](const RuntimeWorkspaceAuditRecord& audit) {
            const auto it = audit.attributes.find("background_task_id");
            return audit.category == "background" &&
                   audit.action == action &&
                   it != audit.attributes.end() &&
                   it->second == task_id_text;
        });
}

bool has_lineage_edge(const RuntimeLineageSnapshot& snapshot,
                      RuntimeLineageEdgeKind kind,
                      RuntimeWorkspaceObjectKind from,
                      RuntimeWorkspaceObjectKind to) {
    return std::any_of(snapshot.edges.begin(),
                       snapshot.edges.end(),
                       [&](const RuntimeLineageEdge& edge) {
                           return edge.kind == kind &&
                                  edge.from.kind == from &&
                                  edge.to.kind == to;
                       });
}

node::ObjectLifecycleRoute make_probe_route(const ProjectId& project_id,
                                            std::string_view suffix) {
    node::ObjectLifecycleRoute route;
    route.project.kind = node::ObjectKind::Project;
    route.project.object_id = project_id.raw();
    route.project.interface_name = "core.project";
    route.project.external_locator = "project://runtime-probe/" + std::string(suffix);

    route.timeline.kind = node::ObjectKind::Timeline;
    route.timeline.interface_name = "core.timeline.node";
    route.timeline.external_locator = "timeline://runtime-probe/" + std::string(suffix);

    route.history.kind = node::ObjectKind::HistoryRecord;
    route.history.interface_name = "core.history";
    route.history.external_locator = "history://runtime-probe/" + std::string(suffix);

    route.delivery.kind = node::ObjectKind::DeliveryPackage;
    route.delivery.interface_name = "core.delivery.package";
    route.delivery.external_locator = "delivery://runtime-probe/" + std::string(suffix);
    return route;
}

int verify_input_contract_guard() {
    ModelRuntime runtime;
    auto registered =
        runtime.register_model("identity_contract", std::make_shared<IdentityModel>());
    if (!registered.ok()) {
        std::fprintf(stderr, "register_model failed: %s\n",
                     registered.error().message().c_str());
        return 1;
    }

    const Tensor bad_input = Tensor::zeros({2, 4});
    auto plan = runtime.create_plan("identity_contract", {{"input", bad_input}});
    if (plan.ok() ||
        plan.error().code() != StatusCode::FailedPrecondition) {
        std::fprintf(stderr,
                     "create_plan did not reject mismatched input shape\n");
        return 2;
    }

    return 0;
}

int verify_output_contract_guard() {
    ModelRuntime runtime;
    auto registered =
        runtime.register_model("wrong_output_contract",
                               std::make_shared<WrongOutputShapeModel>());
    if (!registered.ok()) {
        std::fprintf(stderr, "register_model failed: %s\n",
                     registered.error().message().c_str());
        return 3;
    }

    const Tensor input = Tensor::zeros({1, 4});
    auto plan = runtime.create_plan("wrong_output_contract", {{"input", input}});
    if (!plan.ok()) {
        std::fprintf(stderr, "create_plan failed: %s\n",
                     plan.error().message().c_str());
        return 4;
    }

    auto record = runtime.run(plan.value());
    if (!record.ok()) {
        std::fprintf(stderr, "run failed: %s\n",
                     record.error().message().c_str());
        return 5;
    }

    if (record.value().state != RuntimeExecutionState::Failed ||
        record.value().status_code != StatusCode::FailedPrecondition ||
        record.value().recovery_id.is_nil() ||
        !record.value().outputs.empty()) {
        std::fprintf(stderr,
                     "run did not fail with an output contract violation\n");
        return 6;
    }

    if (runtime.find_recovery(record.value().recovery_id) == nullptr ||
        !has_audit_action(runtime.audit_log(), "output_contract_failed")) {
        std::fprintf(stderr,
                     "output contract failure did not emit recovery/audit context\n");
        return 7;
    }

    return 0;
}

int verify_archive_tensor_integrity_guard() {
    ModelRuntime runtime;
    auto registered =
        runtime.register_model("identity_archive", std::make_shared<IdentityModel>());
    if (!registered.ok()) {
        std::fprintf(stderr, "register_model failed: %s\n",
                     registered.error().message().c_str());
        return 8;
    }

    const Tensor input = Tensor::ones({1, 4});
    auto plan = runtime.create_plan("identity_archive", {{"input", input}});
    if (!plan.ok()) {
        std::fprintf(stderr, "create_plan failed: %s\n",
                     plan.error().message().c_str());
        return 9;
    }

    auto record = runtime.run(plan.value());
    if (!record.ok() || record.value().state != RuntimeExecutionState::Completed) {
        std::fprintf(stderr, "run did not produce a completed execution\n");
        return 10;
    }

    const fs::path dir = make_temp_dir();
    const fs::path manifest = dir / "runtime_manifest.json";
    const fs::path tensors = dir / "tensor_store.bin";

    const auto cleanup = [&dir]() {
        std::error_code error;
        fs::remove_all(dir, error);
    };

    auto saved = runtime.save_workspace(manifest.string(), tensors.string());
    if (!saved.ok()) {
        cleanup();
        std::fprintf(stderr, "save_workspace failed: %s\n",
                     saved.error().message().c_str());
        return 11;
    }

    if (!corrupt_first_tensor_checksum(manifest)) {
        cleanup();
        std::fprintf(stderr, "failed to corrupt tensor checksum in runtime manifest\n");
        return 12;
    }

    ModelRuntime restored;
    auto loaded = restored.load_workspace(manifest.string(), tensors.string());
    cleanup();
    if (loaded.ok() || loaded.error().code() != StatusCode::DataLoss) {
        std::fprintf(stderr, "load_workspace did not reject corrupted tensor descriptor\n");
        return 13;
    }

    return 0;
}

int verify_workspace_background_resume_guard() {
    RuntimeWorkspace workspace;
    const ProjectId project_id = ProjectId::generate();
    workspace.set_project_identity(project_id, "Runtime Workspace Probe");

    RuntimeModelRegistration registration;
    registration.runtime_name = "identity_background_resume";
    registration.display_name = "Identity Background Resume";
    registration.route = make_probe_route(project_id, "model");
    registration.actor = "runtime_probe";
    registration.summary = "register identity background resume model";

    auto model_id = workspace.register_model(registration, std::make_shared<IdentityModel>());
    if (!model_id.ok()) {
        std::fprintf(stderr, "workspace register_model failed: %s\n",
                     model_id.error().message().c_str());
        return 14;
    }

    RuntimeWorkflowCreateInfo workflow_info;
    workflow_info.name = "identity_background_resume_workflow";
    workflow_info.description = "Background resume workflow";
    workflow_info.model_id = model_id.value();
    workflow_info.route = make_probe_route(project_id, "workflow");
    workflow_info.actor = "runtime_probe";
    workflow_info.summary = "create background resume workflow";
    auto workflow_id = workspace.create_workflow(workflow_info);
    if (!workflow_id.ok()) {
        std::fprintf(stderr, "workspace create_workflow failed: %s\n",
                     workflow_id.error().message().c_str());
        return 15;
    }

    RuntimeTensorStageInfo tensor_info;
    tensor_info.name = "input";
    tensor_info.workflow_id = workflow_id.value();
    tensor_info.route = make_probe_route(project_id, "input");
    tensor_info.actor = "runtime_probe";
    tensor_info.summary = "stage workflow input";
    auto tensor_id = workspace.stage_tensor(tensor_info, Tensor::ones({1, 4}));
    if (!tensor_id.ok()) {
        std::fprintf(stderr, "workspace stage_tensor failed: %s\n",
                     tensor_id.error().message().c_str());
        return 16;
    }

    RuntimeWorkflowRunRequest request;
    request.workflow_id = workflow_id.value();
    request.label = "background_resume";
    request.route = make_probe_route(project_id, "execution");
    request.actor = "runtime_probe";
    request.summary = "queue archive-resumable background execution";
    request.metadata.insert_or_assign("probe.case", "background_resume");
    RuntimeInputBinding input_binding;
    input_binding.name = "input";
    input_binding.tensor_id = tensor_id.value();
    request.inputs.push_back(input_binding);

    auto background_task_id = workspace.enqueue_background_run(request);
    if (!background_task_id.ok()) {
        std::fprintf(stderr, "workspace enqueue_background_run failed: %s\n",
                     background_task_id.error().message().c_str());
        return 17;
    }

    const auto queued_task = workspace.find_background_task(background_task_id.value());
    if (!queued_task.has_value() ||
        queued_task->state != RuntimeBackgroundTaskState::Queued ||
        queued_task->execution_id.is_nil()) {
        std::fprintf(stderr, "queued background workflow state was not materialized\n");
        return 18;
    }
    const auto queued_pending = workspace.find_pending_execution(queued_task->execution_id);
    if (!queued_pending.has_value()) {
        std::fprintf(stderr, "queued background workflow state was not materialized\n");
        return 18;
    }

    const fs::path dir = make_temp_dir();
    const RuntimeWorkspaceArchivePaths archive_paths{
        (dir / "workspace_manifest.json").string(),
        (dir / "runtime_manifest.json").string(),
        (dir / "tensor_store.bin").string(),
    };
    const auto cleanup = [&dir]() {
        std::error_code error;
        fs::remove_all(dir, error);
    };

    auto saved = workspace.save_archive(archive_paths);
    if (!saved.ok()) {
        cleanup();
        std::fprintf(stderr, "workspace save_archive failed: %s\n",
                     saved.error().message().c_str());
        return 19;
    }

    RuntimeWorkspace restored;
    auto loaded = restored.load_archive(archive_paths);
    if (!loaded.ok()) {
        cleanup();
        std::fprintf(stderr, "workspace load_archive failed: %s\n",
                     loaded.error().message().c_str());
        return 20;
    }

    const auto blocked_task = restored.find_background_task(background_task_id.value());
    const auto blocked_pending = restored.find_pending_execution(queued_task->execution_id);
    const auto blocked_diagnostics = restored.diagnostics();
    if (!blocked_task.has_value() ||
        blocked_task->state != RuntimeBackgroundTaskState::Queued ||
        blocked_task->execution_id != queued_task->execution_id ||
        blocked_task->last_error.empty() ||
        !blocked_pending.has_value() ||
        restored.find_execution(queued_task->execution_id).has_value() ||
        blocked_diagnostics.background_pending != 1 ||
        !has_workspace_audit_action(restored.audit_log(),
                                    background_task_id.value(),
                                    "resume_waiting_live_model")) {
        cleanup();
        std::fprintf(stderr, "archive restore did not preserve blocked background queue state\n");
        return 21;
    }

    auto reattached = restored.reattach_model(model_id.value(),
                                              std::make_shared<IdentityModel>(),
                                              nullptr,
                                              "runtime_probe",
                                              "reattach after archive load");
    if (!reattached.ok()) {
        cleanup();
        std::fprintf(stderr, "reattach_model failed: %s\n",
                     reattached.error().message().c_str());
        return 22;
    }

    auto resumed = restored.resume_background_tasks("runtime_probe",
                                                    "resume queued background work");
    if (!resumed.ok()) {
        cleanup();
        std::fprintf(stderr, "resume_background_tasks failed: %s\n",
                     resumed.error().message().c_str());
        return 23;
    }

    const auto resumed_task = restored.find_background_task(background_task_id.value());
    if (!resumed_task.has_value() ||
        resumed_task->state != RuntimeBackgroundTaskState::Queued ||
        !resumed_task->last_error.empty() ||
        !has_workspace_audit_action(restored.audit_log(),
                                    background_task_id.value(),
                                    "resumed")) {
        cleanup();
        std::fprintf(stderr, "explicit background resume did not clear blocked queue state\n");
        return 24;
    }

    auto processed = restored.process_background_queue();
    cleanup();
    if (!processed.ok()) {
        std::fprintf(stderr, "process_background_queue failed after resume: %s\n",
                     processed.error().message().c_str());
        return 25;
    }

    const auto completed_task = restored.find_background_task(background_task_id.value());
    const auto completed_execution = restored.find_execution(queued_task->execution_id);
    const auto lineage = restored.lineage_snapshot();
    if (!completed_task.has_value() ||
        completed_task->state != RuntimeBackgroundTaskState::Completed ||
        completed_task->execution_id != queued_task->execution_id ||
        !completed_task->last_error.empty() ||
        restored.find_pending_execution(queued_task->execution_id).has_value() ||
        !completed_execution.has_value() ||
        completed_execution->state != RuntimeExecutionState::Completed ||
        lineage.object_count == 0 ||
        !has_lineage_edge(lineage,
                          RuntimeLineageEdgeKind::WorkflowRunsExecution,
                          RuntimeWorkspaceObjectKind::Workflow,
                          RuntimeWorkspaceObjectKind::Execution) ||
        !has_lineage_edge(lineage,
                          RuntimeLineageEdgeKind::TensorFeedsExecution,
                          RuntimeWorkspaceObjectKind::Tensor,
                          RuntimeWorkspaceObjectKind::Execution) ||
        !has_lineage_edge(lineage,
                          RuntimeLineageEdgeKind::ExecutionProducesTensor,
                          RuntimeWorkspaceObjectKind::Execution,
                          RuntimeWorkspaceObjectKind::Tensor) ||
        !has_lineage_edge(lineage,
                          RuntimeLineageEdgeKind::WorkflowQueuesBackgroundTask,
                          RuntimeWorkspaceObjectKind::Workflow,
                          RuntimeWorkspaceObjectKind::BackgroundTask) ||
        !has_lineage_edge(lineage,
                          RuntimeLineageEdgeKind::BackgroundTaskRunsExecution,
                          RuntimeWorkspaceObjectKind::BackgroundTask,
                          RuntimeWorkspaceObjectKind::Execution)) {
        std::fprintf(stderr, "resumed background workflow did not complete successfully\n");
        return 26;
    }

    return 0;
}

int verify_workspace_background_batch_archive_resume_guard() {
    RuntimeWorkspace workspace;
    const ProjectId project_id = ProjectId::generate();
    workspace.set_project_identity(project_id, "Runtime Workspace Batch Probe");

    const auto release_signal = std::make_shared<std::atomic<bool>>(false);

    RuntimeModelRegistration registration;
    registration.runtime_name = "blocking_identity_background_batch";
    registration.display_name = "Blocking Identity Background Batch";
    registration.route = make_probe_route(project_id, "batch-model");
    registration.actor = "runtime_probe";
    registration.summary = "register blocking identity background batch model";

    auto model_id = workspace.register_model(
        registration,
        std::make_shared<BlockingIdentityModel>(release_signal));
    if (!model_id.ok()) {
        std::fprintf(stderr, "workspace register_model failed: %s\n",
                     model_id.error().message().c_str());
        return 27;
    }

    RuntimeWorkflowCreateInfo workflow_info;
    workflow_info.name = "blocking_identity_background_batch_workflow";
    workflow_info.description = "Background batch archive resume workflow";
    workflow_info.model_id = model_id.value();
    workflow_info.route = make_probe_route(project_id, "batch-workflow");
    workflow_info.actor = "runtime_probe";
    workflow_info.summary = "create background batch archive resume workflow";
    auto workflow_id = workspace.create_workflow(workflow_info);
    if (!workflow_id.ok()) {
        std::fprintf(stderr, "workspace create_workflow failed: %s\n",
                     workflow_id.error().message().c_str());
        return 28;
    }

    RuntimeTensorStageInfo tensor_info;
    tensor_info.name = "input";
    tensor_info.workflow_id = workflow_id.value();
    tensor_info.route = make_probe_route(project_id, "batch-input");
    tensor_info.actor = "runtime_probe";
    tensor_info.summary = "stage batch workflow input";
    auto tensor_id = workspace.stage_tensor(tensor_info, Tensor::ones({1, 4}));
    if (!tensor_id.ok()) {
        std::fprintf(stderr, "workspace stage_tensor failed: %s\n",
                     tensor_id.error().message().c_str());
        return 29;
    }

    RuntimeWorkflowRunRequest request;
    request.workflow_id = workflow_id.value();
    request.label = "background_batch_archive_resume";
    request.route = make_probe_route(project_id, "batch-execution");
    request.actor = "runtime_probe";
    request.summary = "queue archive-resumable background batch execution";
    request.metadata.insert_or_assign("probe.case", "background_batch_archive_resume");
    RuntimeInputBinding input_binding;
    input_binding.name = "input";
    input_binding.tensor_id = tensor_id.value();
    request.inputs.push_back(input_binding);

    RuntimeBatchSubmitInfo batch_info;
    batch_info.name = "background-batch-archive-resume";
    batch_info.route = make_probe_route(project_id, "batch");
    batch_info.actor = "runtime_probe";
    batch_info.summary = "queue archive-resumable background batch";
    batch_info.metadata.insert_or_assign("probe.case", "background_batch_archive_resume");
    batch_info.requests.push_back(request);

    auto background_task_id = workspace.enqueue_background_batch(batch_info);
    if (!background_task_id.ok()) {
        std::fprintf(stderr, "workspace enqueue_background_batch failed: %s\n",
                     background_task_id.error().message().c_str());
        return 30;
    }

    const auto queued_task = workspace.find_background_task(background_task_id.value());
    if (!queued_task.has_value() ||
        queued_task->state != RuntimeBackgroundTaskState::Queued ||
        queued_task->batch_id.is_nil()) {
        std::fprintf(stderr, "queued background batch state was not materialized\n");
        return 31;
    }

    const auto queued_batch = workspace.find_batch(queued_task->batch_id);
    if (!queued_batch.has_value() ||
        queued_batch->items.size() != 1 ||
        queued_batch->items.front().execution_id.is_nil()) {
        std::fprintf(stderr, "queued background batch placeholder was not materialized\n");
        return 32;
    }

    const fs::path dir = make_temp_dir();
    const RuntimeWorkspaceArchivePaths archive_paths{
        (dir / "workspace_manifest.json").string(),
        (dir / "runtime_manifest.json").string(),
        (dir / "tensor_store.bin").string(),
    };
    const auto cleanup = [&dir, &release_signal]() {
        release_signal->store(true, std::memory_order_release);
        std::error_code error;
        fs::remove_all(dir, error);
    };

    auto processed = workspace.process_background_queue();
    if (!processed.ok()) {
        cleanup();
        std::fprintf(stderr, "workspace process_background_queue failed: %s\n",
                     processed.error().message().c_str());
        return 33;
    }

    std::optional<RuntimeBatchObject> in_flight_batch;
    const auto wait_deadline =
        std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (std::chrono::steady_clock::now() < wait_deadline) {
        in_flight_batch = workspace.find_batch(queued_task->batch_id);
        if (in_flight_batch.has_value() &&
            !in_flight_batch->runtime_batch_id.is_nil() &&
            in_flight_batch->state == RuntimeBatchState::Running) {
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }

    const auto completed_submission_task =
        workspace.find_background_task(background_task_id.value());
    if (!completed_submission_task.has_value() ||
        completed_submission_task->state != RuntimeBackgroundTaskState::Completed ||
        !in_flight_batch.has_value() ||
        in_flight_batch->runtime_batch_id.is_nil() ||
        in_flight_batch->state != RuntimeBatchState::Running) {
        cleanup();
        std::fprintf(stderr, "background batch did not reach an archived in-flight state\n");
        return 34;
    }

    auto saved = workspace.save_archive(archive_paths);
    release_signal->store(true, std::memory_order_release);
    if (!saved.ok()) {
        cleanup();
        std::fprintf(stderr, "workspace save_archive failed: %s\n",
                     saved.error().message().c_str());
        return 35;
    }

    RuntimeWorkspace restored;
    auto loaded = restored.load_archive(archive_paths);
    if (!loaded.ok()) {
        cleanup();
        std::fprintf(stderr, "workspace load_archive failed: %s\n",
                     loaded.error().message().c_str());
        return 36;
    }

    const auto blocked_task = restored.find_background_task(background_task_id.value());
    const auto blocked_batch = restored.find_batch(queued_task->batch_id);
    if (!blocked_task.has_value() ||
        blocked_task->state != RuntimeBackgroundTaskState::Queued ||
        blocked_task->batch_id != queued_task->batch_id ||
        blocked_task->last_error.empty() ||
        !blocked_batch.has_value() ||
        !blocked_batch->runtime_batch_id.is_nil() ||
        blocked_batch->submission_state != RuntimeBackgroundTaskState::Queued ||
        blocked_batch->state != RuntimeBatchState::Queued ||
        !has_workspace_audit_action(restored.audit_log(),
                                    background_task_id.value(),
                                    "resume_waiting_live_model")) {
        cleanup();
        std::fprintf(stderr, "archive restore did not preserve blocked background batch state\n");
        return 37;
    }

    auto reattached = restored.reattach_model(model_id.value(),
                                              std::make_shared<IdentityModel>(),
                                              nullptr,
                                              "runtime_probe",
                                              "reattach batch model after archive load");
    if (!reattached.ok()) {
        cleanup();
        std::fprintf(stderr, "reattach_model failed: %s\n",
                     reattached.error().message().c_str());
        return 38;
    }

    auto resumed = restored.resume_background_tasks("runtime_probe",
                                                    "resume archived background batch");
    if (!resumed.ok()) {
        cleanup();
        std::fprintf(stderr, "resume_background_tasks failed: %s\n",
                     resumed.error().message().c_str());
        return 39;
    }

    const auto resumed_task = restored.find_background_task(background_task_id.value());
    const auto resumed_batch = restored.find_batch(queued_task->batch_id);
    if (!resumed_task.has_value() ||
        resumed_task->state != RuntimeBackgroundTaskState::Queued ||
        !resumed_task->last_error.empty() ||
        !resumed_batch.has_value() ||
        !resumed_batch->runtime_batch_id.is_nil() ||
        resumed_batch->submission_state != RuntimeBackgroundTaskState::Queued ||
        resumed_batch->state != RuntimeBatchState::Queued ||
        !has_workspace_audit_action(restored.audit_log(),
                                    background_task_id.value(),
                                    "resumed")) {
        cleanup();
        std::fprintf(stderr, "explicit batch resume did not clear blocked queue state\n");
        return 40;
    }

    auto restored_processed = restored.process_background_queue();
    if (!restored_processed.ok()) {
        cleanup();
        std::fprintf(stderr, "process_background_queue failed after batch resume: %s\n",
                     restored_processed.error().message().c_str());
        return 41;
    }

    auto waited = restored.wait_batch(queued_task->batch_id);
    if (!waited.ok()) {
        cleanup();
        std::fprintf(stderr, "wait_batch failed after batch resume: %s\n",
                     waited.error().message().c_str());
        return 42;
    }

    const auto final_task = restored.find_background_task(background_task_id.value());
    const auto final_batch = restored.find_batch(queued_task->batch_id);
    const auto final_execution =
        restored.find_execution(queued_batch->items.front().execution_id);
    const auto final_lineage = restored.lineage_snapshot();
    cleanup();
    if (!final_task.has_value() ||
        final_task->state != RuntimeBackgroundTaskState::Completed ||
        !final_batch.has_value() ||
        final_batch->state != RuntimeBatchState::Completed ||
        final_batch->runtime_batch_id.is_nil() ||
        !final_execution.has_value() ||
        final_execution->state != RuntimeExecutionState::Completed ||
        !has_lineage_edge(final_lineage,
                          RuntimeLineageEdgeKind::BackgroundTaskSubmitsBatch,
                          RuntimeWorkspaceObjectKind::BackgroundTask,
                          RuntimeWorkspaceObjectKind::Batch) ||
        !has_lineage_edge(final_lineage,
                          RuntimeLineageEdgeKind::BatchContainsExecution,
                          RuntimeWorkspaceObjectKind::Batch,
                          RuntimeWorkspaceObjectKind::Execution)) {
        std::fprintf(stderr, "resumed background batch did not complete successfully\n");
        return 43;
    }

    return 0;
}

} // namespace

int main() {
    if (const int input_guard = verify_input_contract_guard(); input_guard != 0) {
        return input_guard;
    }
    if (const int output_guard = verify_output_contract_guard(); output_guard != 0) {
        return output_guard;
    }
    if (const int archive_guard = verify_archive_tensor_integrity_guard();
        archive_guard != 0) {
        return archive_guard;
    }
    if (const int background_resume_guard = verify_workspace_background_resume_guard();
        background_resume_guard != 0) {
        return background_resume_guard;
    }
    if (const int background_batch_resume_guard =
            verify_workspace_background_batch_archive_resume_guard();
        background_batch_resume_guard != 0) {
        return background_batch_resume_guard;
    }

    std::printf("runtime probe passed\n");
    return 0;
}
