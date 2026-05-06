#include "test_framework.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <unordered_map>
#include <vector>

#include "hola/automation/task_queue.h"
#include "hola/core/cancel_token.h"
#include "hola/core/file_io.h"
#include "hola/core/semantic_version.h"
#include "hola/core/signal.h"
#include "hola/core/status.h"
#include "hola/core/typed_id.h"
#include "hola/diag/health.h"
#include "hola/ml/model.h"
#include "hola/ml/ops.h"
#include "hola/ml/runtime.h"
#include "hola/node/object_model.h"

#define private public
#include "hola/ml/runtime_workspace.h"
#undef private

using namespace hola;
using namespace hola::ml;

namespace fs = std::filesystem;

namespace {

struct TempDirGuard {
    fs::path path;

    ~TempDirGuard() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

ModelPtr make_double_model(std::string_view name) {
    auto model = std::make_shared<SequentialModel>(std::string(name));
    model->set_input_name("x");
    model->set_output_name("y");
    model->add_layer("double", [](const Tensor& input) -> Result<Tensor> {
        return multiply_scalar(input, 2.0f);
    });
    return model;
}

RuntimeBridgeRef make_bridge(const StableId& object_id,
                             std::string_view core_route,
                             std::string_view external_key) {
    RuntimeBridgeRef bridge;
    bridge.kind = RuntimeBridgeKind::TimelineNode;
    bridge.object_id = object_id;
    bridge.core_route = std::string(core_route);
    bridge.type_name = "test.runtime_workspace.bridge";
    bridge.display_name = "Runtime Workspace Test Bridge";
    bridge.external_key = std::string(external_key);
    bridge.metadata["suite"] = "runtime_workspace";
    return bridge;
}

i32 count_subject_kind(const std::vector<RuntimeWorkspaceObjectHandle>& subjects,
                       RuntimeWorkspaceObjectKind kind) {
    return static_cast<i32>(std::count_if(subjects.begin(),
                                          subjects.end(),
                                          [kind](const RuntimeWorkspaceObjectHandle& subject) {
                                              return subject.kind == kind;
                                          }));
}

RuntimeWorkspaceObjectHandle make_subject_handle(RuntimeWorkspaceObjectKind kind, const StableId& id) {
    RuntimeWorkspaceObjectHandle subject;
    subject.kind = kind;
    subject.id = id;
    return subject;
}

void push_unique_subject(std::vector<RuntimeWorkspaceObjectHandle>& subjects,
                         const RuntimeWorkspaceObjectHandle& subject) {
    const auto duplicate = std::find_if(subjects.begin(),
                                        subjects.end(),
                                        [&subject](const RuntimeWorkspaceObjectHandle& candidate) {
                                            return candidate.kind == subject.kind &&
                                                   candidate.id == subject.id;
                                        });
    if (duplicate == subjects.end()) {
        subjects.push_back(subject);
    }
}

template <typename Id, typename Value, typename Hash>
void append_declared_bridges(RuntimeWorkspace& workspace,
                             const std::unordered_map<Id, Value, Hash>& objects,
                             RuntimeWorkspaceObjectKind kind) {
    for (const auto& [id, object] : objects) {
        const auto subject = make_subject_handle(kind, id.raw());
        for (const auto& bridge : object.bridges) {
            workspace.bridge_bindings_.push_back({bridge, subject});
            if (!bridge.object_id.is_nil()) {
                push_unique_subject(workspace.bridge_object_index_[bridge.object_id], subject);
            }
            if (!bridge.external_key.empty()) {
                push_unique_subject(workspace.bridge_external_index_[bridge.external_key], subject);
            }
        }
    }
}

void append_workflow_revision_bridges(RuntimeWorkspace& workspace) {
    for (const auto& [_, revisions] : workspace.workflow_revisions_) {
        for (const auto& revision : revisions) {
            const auto subject = make_subject_handle(
                RuntimeWorkspaceObjectKind::WorkflowRevision,
                revision.revision_id);
            for (const auto& bridge : revision.bridges) {
                workspace.bridge_bindings_.push_back({bridge, subject});
                if (!bridge.object_id.is_nil()) {
                    push_unique_subject(workspace.bridge_object_index_[bridge.object_id], subject);
                }
                if (!bridge.external_key.empty()) {
                    push_unique_subject(workspace.bridge_external_index_[bridge.external_key], subject);
                }
            }
        }
    }
}

void append_model_revision_bridges(RuntimeWorkspace& workspace) {
    for (const auto& [_, revisions] : workspace.model_revisions_) {
        for (const auto& revision : revisions) {
            const auto subject = make_subject_handle(
                RuntimeWorkspaceObjectKind::ModelRevision,
                revision.revision_id);
            for (const auto& bridge : revision.bridges) {
                workspace.bridge_bindings_.push_back({bridge, subject});
                if (!bridge.object_id.is_nil()) {
                    push_unique_subject(workspace.bridge_object_index_[bridge.object_id], subject);
                }
                if (!bridge.external_key.empty()) {
                    push_unique_subject(workspace.bridge_external_index_[bridge.external_key], subject);
                }
            }
        }
    }
}

void rebuild_bridge_bindings_for_test(RuntimeWorkspace& workspace) {
    workspace.bridge_bindings_.clear();
    workspace.bridge_object_index_.clear();
    workspace.bridge_external_index_.clear();
    append_declared_bridges(workspace, workspace.models_, RuntimeWorkspaceObjectKind::Model);
    append_model_revision_bridges(workspace);
    append_declared_bridges(workspace, workspace.workflows_, RuntimeWorkspaceObjectKind::Workflow);
    append_workflow_revision_bridges(workspace);
    append_declared_bridges(workspace, workspace.tensors_, RuntimeWorkspaceObjectKind::Tensor);
    append_declared_bridges(workspace, workspace.executions_, RuntimeWorkspaceObjectKind::Execution);
    append_declared_bridges(workspace, workspace.batches_, RuntimeWorkspaceObjectKind::Batch);
    append_declared_bridges(workspace, workspace.recoveries_, RuntimeWorkspaceObjectKind::Recovery);
}

void initialize_workspace(RuntimeWorkspace& workspace, std::string_view project_name) {
    workspace.set_project_identity(ProjectId::generate(), std::string(project_name));
}

RuntimeWorkspaceArchivePaths make_archive_paths(const fs::path& root, std::string_view prefix) {
    RuntimeWorkspaceArchivePaths paths;
    paths.workspace_manifest_path = (root / (std::string(prefix) + "_workspace.json")).string();
    paths.runtime_manifest_path = (root / (std::string(prefix) + "_runtime.json")).string();
    paths.tensor_store_path = (root / (std::string(prefix) + "_runtime.tensors.bin")).string();
    return paths;
}

bool contains_substring(std::string_view text, std::string_view needle) {
    return text.find(needle) != std::string_view::npos;
}

bool any_contains_substring(const std::vector<std::string>& values, std::string_view needle) {
    return std::any_of(values.begin(), values.end(), [needle](const std::string& value) {
        return contains_substring(value, needle);
    });
}

} // namespace

TEST(runtime_workspace_archive_roundtrip_restores_execution_bridge_and_audit_state) {
    const fs::path temp_root =
        fs::temp_directory_path() / "hola_runtime_workspace_archive_roundtrip";
    std::error_code ec;
    fs::remove_all(temp_root, ec);
    fs::create_directories(temp_root);
    TempDirGuard temp_guard{temp_root};

    RuntimeWorkspace workspace;
    initialize_workspace(workspace, "Runtime Workspace Archive Test");

    const StableId bridge_object_id = StableId::generate();
    const std::string bridge_external_key = "runtime://archive-surface";
    const RuntimeBridgeRef bridge = make_bridge(
        bridge_object_id,
        "timeline.runtime.surface",
        bridge_external_key);

    RuntimeModelRegistration registration;
    registration.runtime_name = "archive_model";
    registration.display_name = "Archive Model";
    registration.bridges = {bridge};
    registration.actor = "tester";
    registration.summary = "register archive model";

    auto model_id = workspace.register_model(
        registration,
        make_double_model("archive_model"));
    ASSERT_TRUE(model_id.ok());

    RuntimeWorkflowCreateInfo workflow_info;
    workflow_info.name = "archive_workflow";
    workflow_info.description = "runtime workspace archive test";
    workflow_info.model_id = model_id.value();
    workflow_info.bridges = {bridge};
    workflow_info.actor = "tester";
    workflow_info.summary = "create archive workflow";

    auto workflow_id = workspace.create_workflow(workflow_info);
    ASSERT_TRUE(workflow_id.ok());

    RuntimeTensorStageInfo tensor_info;
    tensor_info.name = "x";
    tensor_info.workflow_id = workflow_id.value();
    tensor_info.bridges = {bridge};
    tensor_info.actor = "tester";
    tensor_info.summary = "stage archive input";

    auto input_id = workspace.stage_tensor(tensor_info, Tensor::ones({4}));
    ASSERT_TRUE(input_id.ok());

    RuntimeWorkflowRunRequest run_request;
    run_request.workflow_id = workflow_id.value();
    run_request.label = "archive_run";
    run_request.inputs.push_back({"x", input_id.value(), false});
    run_request.bridges = {bridge};
    run_request.actor = "tester";
    run_request.summary = "execute archive workflow";
    run_request.metadata["suite"] = "runtime_workspace_archive";

    auto execution_id = workspace.run_workflow(run_request);
    ASSERT_TRUE(execution_id.ok());

    auto execution = workspace.find_execution(execution_id.value());
    ASSERT_TRUE(execution.has_value());
    ASSERT_EQ(execution->state, RuntimeExecutionState::Completed);
    ASSERT_EQ(execution->status_code, StatusCode::Ok);
    ASSERT_EQ(static_cast<i32>(execution->output_tensor_ids.size()), 1);

    const auto bridge_subjects_by_object = workspace.find_bridge_subjects(bridge_object_id);
    ASSERT_TRUE(static_cast<i32>(bridge_subjects_by_object.size()) >= 5);
    ASSERT_EQ(count_subject_kind(bridge_subjects_by_object, RuntimeWorkspaceObjectKind::Model), 1);
    ASSERT_EQ(count_subject_kind(bridge_subjects_by_object, RuntimeWorkspaceObjectKind::Workflow), 1);
    ASSERT_EQ(count_subject_kind(bridge_subjects_by_object, RuntimeWorkspaceObjectKind::Execution), 1);
    ASSERT_TRUE(count_subject_kind(bridge_subjects_by_object, RuntimeWorkspaceObjectKind::Tensor) >= 2);

    const auto bridge_subjects_by_key = workspace.find_bridge_subjects(bridge_external_key);
    ASSERT_EQ(static_cast<i32>(bridge_subjects_by_key.size()),
              static_cast<i32>(bridge_subjects_by_object.size()));
    ASSERT_TRUE(static_cast<i32>(workspace.bridge_bindings().size()) >= 5);
    ASSERT_TRUE(static_cast<i32>(workspace.audit_log().size()) >= 4);
    ASSERT_TRUE(workspace.validate().ok());

    RuntimeWorkspaceArchivePaths archive_paths;
    archive_paths.workspace_manifest_path = (temp_root / "workspace.json").string();
    archive_paths.runtime_manifest_path = (temp_root / "runtime.json").string();
    archive_paths.tensor_store_path = (temp_root / "runtime.tensors.bin").string();

    ASSERT_TRUE(workspace.save_archive(archive_paths).ok());

    const auto audit_path = temp_root / "workspace_audit.json";
    ASSERT_TRUE(workspace.export_workspace_audit_log(audit_path.string()).ok());

    auto exported_audit = io::read_text_file(audit_path.string());
    ASSERT_TRUE(exported_audit.ok());
    ASSERT_TRUE(exported_audit.value().find("\"audits\"") != std::string::npos);
    ASSERT_TRUE(exported_audit.value().find(execution_id.value().to_string()) != std::string::npos);

    RuntimeWorkspace restored;
    initialize_workspace(restored, "Restored Runtime Workspace");
    ASSERT_TRUE(restored.load_archive(archive_paths).ok());
    ASSERT_TRUE(restored.validate().ok());

    ASSERT_EQ(restored.workspace_id(), workspace.workspace_id());
    ASSERT_EQ(restored.project_id(), workspace.project_id());
    ASSERT_TRUE(restored.find_model("archive_model").has_value());
    ASSERT_TRUE(restored.find_workflow("archive_workflow").has_value());

    auto restored_execution = restored.find_execution(execution_id.value());
    ASSERT_TRUE(restored_execution.has_value());
    ASSERT_EQ(restored_execution->state, RuntimeExecutionState::Completed);
    ASSERT_EQ(restored_execution->status_code, StatusCode::Ok);
    ASSERT_EQ(static_cast<i32>(restored.audit_log().size()),
              static_cast<i32>(workspace.audit_log().size()));
    ASSERT_EQ(static_cast<i32>(restored.bridge_bindings().size()),
              static_cast<i32>(workspace.bridge_bindings().size()));

    const auto restored_subjects = restored.find_bridge_subjects(bridge_external_key);
    ASSERT_EQ(static_cast<i32>(restored_subjects.size()),
              static_cast<i32>(bridge_subjects_by_key.size()));
    ASSERT_TRUE(count_subject_kind(restored_subjects, RuntimeWorkspaceObjectKind::Tensor) >= 2);
    return true;
}

TEST(runtime_workspace_validate_rejects_tampered_bridge_registry) {
    RuntimeWorkspace workspace;
    initialize_workspace(workspace, "Runtime Workspace Bridge Registry Tamper Test");

    const StableId bridge_object_id = StableId::generate();
    const std::string bridge_external_key = "runtime://tamper-surface";
    const RuntimeBridgeRef bridge = make_bridge(
        bridge_object_id,
        "timeline.runtime.surface",
        bridge_external_key);

    RuntimeModelRegistration registration;
    registration.runtime_name = "tamper_model";
    registration.display_name = "Tamper Model";
    registration.bridges = {bridge};
    registration.actor = "tester";
    registration.summary = "register tamper model";

    auto model_id = workspace.register_model(
        registration,
        make_double_model("tamper_model"));
    ASSERT_TRUE(model_id.ok());

    RuntimeWorkflowCreateInfo workflow_info;
    workflow_info.name = "tamper_workflow";
    workflow_info.description = "runtime workspace bridge tamper test";
    workflow_info.model_id = model_id.value();
    workflow_info.bridges = {bridge};
    workflow_info.actor = "tester";
    workflow_info.summary = "create tamper workflow";

    auto workflow_id = workspace.create_workflow(workflow_info);
    ASSERT_TRUE(workflow_id.ok());

    RuntimeTensorStageInfo tensor_info;
    tensor_info.name = "x";
    tensor_info.workflow_id = workflow_id.value();
    tensor_info.bridges = {bridge};
    tensor_info.actor = "tester";
    tensor_info.summary = "stage tamper input";

    auto input_id = workspace.stage_tensor(tensor_info, Tensor::ones({4}));
    ASSERT_TRUE(input_id.ok());

    RuntimeWorkflowRunRequest run_request;
    run_request.workflow_id = workflow_id.value();
    run_request.label = "tamper_run";
    run_request.inputs.push_back({"x", input_id.value(), false});
    run_request.bridges = {bridge};
    run_request.actor = "tester";
    run_request.summary = "execute tamper workflow";

    auto execution_id = workspace.run_workflow(run_request);
    ASSERT_TRUE(execution_id.ok());
    ASSERT_TRUE(workspace.find_execution(execution_id.value()).has_value());
    ASSERT_TRUE(workspace.validate().ok());

    ASSERT_TRUE(!workspace.bridge_bindings_.empty());
    workspace.bridge_bindings_.pop_back();

    auto missing_binding_status = workspace.validate();
    ASSERT_TRUE(!missing_binding_status.ok());
    ASSERT_EQ(missing_binding_status.error().domain(), std::string("ml.runtime_workspace"));
    ASSERT_TRUE(missing_binding_status.error().message().find(
                    "Bridge binding registry is missing entry") != std::string::npos);

    rebuild_bridge_bindings_for_test(workspace);
    ASSERT_TRUE(workspace.validate().ok());

    auto object_index_it = workspace.bridge_object_index_.find(bridge_object_id);
    ASSERT_TRUE(object_index_it != workspace.bridge_object_index_.end());
    ASSERT_TRUE(!object_index_it->second.empty());
    object_index_it->second.pop_back();

    auto object_index_status = workspace.validate();
    ASSERT_TRUE(!object_index_status.ok());
    ASSERT_EQ(object_index_status.error().domain(), std::string("ml.runtime_workspace"));
    ASSERT_TRUE(object_index_status.error().message().find(
                    "Bridge object_id index subject set mismatch") != std::string::npos);

    rebuild_bridge_bindings_for_test(workspace);
    ASSERT_TRUE(workspace.validate().ok());

    RuntimeWorkspaceObjectHandle ghost_subject;
    ghost_subject.kind = RuntimeWorkspaceObjectKind::Batch;
    ghost_subject.id = StableId::generate();
    workspace.bridge_external_index_[bridge_external_key].push_back(ghost_subject);

    auto external_index_status = workspace.validate();
    ASSERT_TRUE(!external_index_status.ok());
    ASSERT_EQ(external_index_status.error().domain(), std::string("ml.runtime_workspace"));
    ASSERT_TRUE(external_index_status.error().message().find(
                    "Bridge external_key index contains ghost subject") != std::string::npos);
    return true;
}

TEST(runtime_workspace_validate_rejects_tampered_workflow_revision_bridge_registry) {
    RuntimeWorkspace workspace;
    initialize_workspace(workspace, "Runtime Workspace Workflow Revision Bridge Registry Test");

    const StableId bridge_object_id = StableId::generate();
    const std::string bridge_external_key = "runtime://workflow-revision-surface";
    const RuntimeBridgeRef bridge = make_bridge(
        bridge_object_id,
        "timeline.runtime.surface",
        bridge_external_key);

    RuntimeModelRegistration registration;
    registration.runtime_name = "workflow_revision_bridge_model";
    registration.display_name = "Workflow Revision Bridge Model";
    registration.bridges = {bridge};
    registration.actor = "tester";
    registration.summary = "register workflow revision bridge model";

    auto model_id = workspace.register_model(
        registration,
        make_double_model("workflow_revision_bridge_model"));
    ASSERT_TRUE(model_id.ok());

    RuntimeWorkflowCreateInfo workflow_info;
    workflow_info.name = "workflow_revision_bridge_workflow";
    workflow_info.description = "runtime workspace workflow revision bridge registry test";
    workflow_info.model_id = model_id.value();
    workflow_info.bridges = {bridge};
    workflow_info.actor = "tester";
    workflow_info.summary = "create workflow revision bridge workflow";

    auto workflow_id = workspace.create_workflow(workflow_info);
    ASSERT_TRUE(workflow_id.ok());

    RuntimeWorkflowCreateInfo revision_info = workflow_info;
    revision_info.description = "runtime workspace workflow revision bridge registry test revision";
    revision_info.actor = "tester";
    revision_info.summary = "revise workflow revision bridge workflow";

    ASSERT_TRUE(workspace.revise_workflow(workflow_id.value(), revision_info).ok());

    auto revision_it = workspace.workflow_revisions_.find(workflow_id.value());
    ASSERT_TRUE(revision_it != workspace.workflow_revisions_.end());
    ASSERT_TRUE(static_cast<i32>(revision_it->second.size()) >= 2);
    ASSERT_TRUE(workspace.validate().ok());

    const RuntimeBridgeRef tampered_bridge = make_bridge(
        StableId::generate(),
        "timeline.runtime.revision.surface",
        "runtime://workflow-revision-tampered-surface");
    revision_it->second.front().bridges = {tampered_bridge};

    auto status = workspace.validate();
    ASSERT_TRUE(!status.ok());
    ASSERT_EQ(status.error().domain(), std::string("ml.runtime_workspace"));
    ASSERT_TRUE(contains_substring(
        status.error().message(),
        "Historical workflow revision bridge drift detected"));
    ASSERT_TRUE(contains_substring(status.error().message(), "WorkflowRevision"));
    return true;
}

TEST(runtime_workspace_validate_rejects_tampered_model_revision_bridge_registry) {
    RuntimeWorkspace workspace;
    initialize_workspace(workspace, "Runtime Workspace Model Revision Bridge Registry Test");

    const StableId bridge_object_id = StableId::generate();
    const std::string bridge_external_key = "runtime://model-revision-surface";
    const RuntimeBridgeRef bridge = make_bridge(
        bridge_object_id,
        "timeline.runtime.surface",
        bridge_external_key);

    RuntimeModelRegistration registration;
    registration.runtime_name = "model_revision_bridge_model";
    registration.display_name = "Model Revision Bridge Model";
    registration.bridges = {bridge};
    registration.actor = "tester";
    registration.summary = "register model revision bridge model";

    auto model_id = workspace.register_model(
        registration,
        make_double_model("model_revision_bridge_model"));
    ASSERT_TRUE(model_id.ok());

    RuntimeLifecycleUpdate lifecycle_update;
    lifecycle_update.approval_state = RuntimeApprovalState::InReview;
    lifecycle_update.delivery_state = RuntimeDeliveryState::Working;
    lifecycle_update.actor = "tester";
    lifecycle_update.summary = "revise model revision bridge model";

    ASSERT_TRUE(workspace.update_model_lifecycle(model_id.value(), lifecycle_update).ok());

    auto revision_it = workspace.model_revisions_.find(model_id.value());
    ASSERT_TRUE(revision_it != workspace.model_revisions_.end());
    ASSERT_TRUE(static_cast<i32>(revision_it->second.size()) >= 2);
    ASSERT_TRUE(workspace.validate().ok());

    const RuntimeBridgeRef tampered_bridge = make_bridge(
        StableId::generate(),
        "timeline.runtime.model.revision.surface",
        "runtime://model-revision-tampered-surface");
    revision_it->second.front().bridges = {tampered_bridge};

    auto status = workspace.validate();
    ASSERT_TRUE(!status.ok());
    ASSERT_EQ(status.error().domain(), std::string("ml.runtime_workspace"));
    ASSERT_TRUE(contains_substring(
        status.error().message(),
        "Historical model revision bridge drift detected"));
    ASSERT_TRUE(contains_substring(status.error().message(), "ModelRevision"));
    return true;
}

TEST(runtime_workspace_validate_rejects_cross_project_model_revision_project_anchor) {
    RuntimeWorkspace workspace;
    initialize_workspace(workspace, "Runtime Workspace Model Revision Project Anchor Test");

    RuntimeModelRegistration registration;
    registration.runtime_name = "model_revision_project_anchor_model";
    registration.display_name = "Model Revision Project Anchor Model";
    registration.actor = "tester";
    registration.summary = "register model revision project anchor model";

    auto model_id = workspace.register_model(
        registration,
        make_double_model("model_revision_project_anchor_model"));
    ASSERT_TRUE(model_id.ok());

    RuntimeLifecycleUpdate lifecycle_update;
    lifecycle_update.approval_state = RuntimeApprovalState::InReview;
    lifecycle_update.delivery_state = RuntimeDeliveryState::Working;
    lifecycle_update.actor = "tester";
    lifecycle_update.summary = "revise model revision project anchor model";

    ASSERT_TRUE(workspace.update_model_lifecycle(model_id.value(), lifecycle_update).ok());

    auto revision_it = workspace.model_revisions_.find(model_id.value());
    ASSERT_TRUE(revision_it != workspace.model_revisions_.end());
    ASSERT_TRUE(static_cast<i32>(revision_it->second.size()) >= 2);
    ASSERT_TRUE(workspace.validate().ok());

    const StableId original_project_object_id = revision_it->second.front().route.project.object_id;
    revision_it->second.front().route.project.object_id = ProjectId::generate().raw();

    auto status = workspace.validate();
    ASSERT_TRUE(!status.ok());
    ASSERT_EQ(status.error().domain(), std::string("ml.runtime_workspace"));
    ASSERT_TRUE(contains_substring(
        status.error().message(),
        "Model revision project route does not match the workspace project"));

    revision_it->second.front().route.project.object_id = original_project_object_id;
    ASSERT_TRUE(workspace.validate().ok());
    return true;
}

TEST(runtime_workspace_validate_accepts_same_project_historical_model_revision_project_anchor) {
    RuntimeWorkspace workspace;
    initialize_workspace(workspace, "Runtime Workspace Historical Model Revision Project Anchor Test");

    RuntimeModelRegistration registration;
    registration.runtime_name = "historical_model_revision_project_anchor_model";
    registration.display_name = "Historical Model Revision Project Anchor Model";
    registration.actor = "tester";
    registration.summary = "register historical model revision project anchor model";

    auto model_id = workspace.register_model(
        registration,
        make_double_model("historical_model_revision_project_anchor_model"));
    ASSERT_TRUE(model_id.ok());

    RuntimeLifecycleUpdate lifecycle_update;
    lifecycle_update.approval_state = RuntimeApprovalState::InReview;
    lifecycle_update.delivery_state = RuntimeDeliveryState::Working;
    lifecycle_update.actor = "tester";
    lifecycle_update.summary = "revise historical model revision project anchor model";

    ASSERT_TRUE(workspace.update_model_lifecycle(model_id.value(), lifecycle_update).ok());

    auto revision_it = workspace.model_revisions_.find(model_id.value());
    ASSERT_TRUE(revision_it != workspace.model_revisions_.end());
    ASSERT_TRUE(static_cast<i32>(revision_it->second.size()) >= 2);

    auto& historical_revision = revision_it->second.front();
    historical_revision.route.project.kind = node::ObjectKind::Project;
    historical_revision.route.project.object_id = workspace.project_id().raw();
    historical_revision.route.project.interface_name = "core.project";
    historical_revision.route.project.external_locator =
        "runtime://historical-model-revision-same-project-anchor";

    ASSERT_TRUE(workspace.validate().ok());
    return true;
}

TEST(runtime_workspace_validate_rejects_cross_project_recovery_bridge_subject) {
    RuntimeWorkspace workspace;
    initialize_workspace(workspace, "Runtime Workspace Recovery Bridge Project Test");

    const StableId bridge_object_id = StableId::generate();
    const std::string bridge_external_key = "runtime://recovery-surface";
    const RuntimeBridgeRef bridge = make_bridge(
        bridge_object_id,
        "timeline.runtime.surface",
        bridge_external_key);

    RuntimeModelRegistration registration;
    registration.runtime_name = "recovery_bridge_model";
    registration.display_name = "Recovery Bridge Model";
    registration.bridges = {bridge};
    registration.actor = "tester";
    registration.summary = "register recovery bridge model";

    auto model_id = workspace.register_model(
        registration,
        make_double_model("recovery_bridge_model"));
    ASSERT_TRUE(model_id.ok());

    RuntimeWorkflowCreateInfo workflow_info;
    workflow_info.name = "recovery_bridge_workflow";
    workflow_info.description = "runtime workspace recovery bridge governance test";
    workflow_info.model_id = model_id.value();
    workflow_info.bridges = {bridge};
    workflow_info.actor = "tester";
    workflow_info.summary = "create recovery bridge workflow";

    auto workflow_id = workspace.create_workflow(workflow_info);
    ASSERT_TRUE(workflow_id.ok());

    RuntimeTensorStageInfo tensor_info;
    tensor_info.name = "x";
    tensor_info.workflow_id = workflow_id.value();
    tensor_info.bridges = {bridge};
    tensor_info.actor = "tester";
    tensor_info.summary = "stage recovery bridge input";

    auto input_id = workspace.stage_tensor(tensor_info, Tensor::ones({4}));
    ASSERT_TRUE(input_id.ok());

    RuntimeWorkflowRunRequest run_request;
    run_request.workflow_id = workflow_id.value();
    run_request.label = "recovery_bridge_run";
    run_request.inputs.push_back({"x", input_id.value(), false});
    run_request.bridges = {bridge};
    run_request.actor = "tester";
    run_request.summary = "execute recovery bridge workflow";

    auto execution_id = workspace.run_workflow(run_request);
    ASSERT_TRUE(execution_id.ok());
    ASSERT_TRUE(workspace.find_execution(execution_id.value()).has_value());

    RuntimeRecoveryCase recovery;
    recovery.id = RuntimeRecoveryCaseId::generate();
    recovery.execution_id = execution_id.value();
    recovery.workflow_id = workflow_id.value();
    recovery.state = RuntimeRecoveryState::Proposed;
    recovery.reason = "lock recovery bridge same-project governance";
    recovery.bridges = {bridge};
    recovery.metadata["suite"] = "runtime_workspace_recovery_bridge";
    workspace.recoveries_[recovery.id] = recovery;

    auto execution_it = workspace.executions_.find(execution_id.value());
    ASSERT_TRUE(execution_it != workspace.executions_.end());
    execution_it->second.recovery_id = recovery.id;
    rebuild_bridge_bindings_for_test(workspace);
    ASSERT_TRUE(workspace.validate().ok());

    const ProjectId workspace_project_id = workspace.project_id();
    const ProjectId foreign_project_id = ProjectId::generate();
    const StableId original_project_object_id = execution_it->second.route.project.object_id;

    execution_it->second.route.project.object_id = foreign_project_id.raw();

    auto cross_project_status = workspace.validate();
    ASSERT_TRUE(!cross_project_status.ok());
    ASSERT_TRUE(contains_substring(cross_project_status.error().message(), "Bridge object_id") ||
                contains_substring(cross_project_status.error().message(), "Bridge external_key"));
    ASSERT_TRUE(contains_substring(cross_project_status.error().message(), "resolved project"));
    ASSERT_TRUE(contains_substring(cross_project_status.error().message(), foreign_project_id.to_string()));
    ASSERT_TRUE(contains_substring(cross_project_status.error().message(), workspace_project_id.to_string()));

    execution_it->second.route.project.object_id = original_project_object_id;
    ASSERT_TRUE(workspace.validate().ok());
    return true;
}

TEST(runtime_workspace_validate_rejects_output_head_drift_to_staged_input_tensor) {
    RuntimeWorkspace workspace;
    initialize_workspace(workspace, "Runtime Workspace Output Head Drift Test");

    RuntimeModelRegistration registration;
    registration.runtime_name = "output_head_drift_model";
    registration.display_name = "Output Head Drift Model";
    registration.actor = "tester";
    registration.summary = "register output head drift model";

    auto model_id = workspace.register_model(
        registration,
        make_double_model("output_head_drift_model"));
    ASSERT_TRUE(model_id.ok());

    RuntimeWorkflowCreateInfo workflow_info;
    workflow_info.name = "output_head_drift_workflow";
    workflow_info.description = "output head drift validation test";
    workflow_info.model_id = model_id.value();
    workflow_info.actor = "tester";
    workflow_info.summary = "create output head drift workflow";

    auto workflow_id = workspace.create_workflow(workflow_info);
    ASSERT_TRUE(workflow_id.ok());

    RuntimeTensorStageInfo tensor_info;
    tensor_info.name = "x";
    tensor_info.workflow_id = workflow_id.value();
    tensor_info.actor = "tester";
    tensor_info.summary = "stage output head drift input";

    auto input_id = workspace.stage_tensor(tensor_info, Tensor::ones({4}));
    ASSERT_TRUE(input_id.ok());

    RuntimeWorkflowRunRequest run_request;
    run_request.workflow_id = workflow_id.value();
    run_request.label = "output_head_drift_run";
    run_request.inputs.push_back({"x", input_id.value(), false});
    run_request.actor = "tester";
    run_request.summary = "execute output head drift workflow";

    auto execution_id = workspace.run_workflow(run_request);
    ASSERT_TRUE(execution_id.ok());
    ASSERT_TRUE(workspace.find_execution(execution_id.value()).has_value());
    ASSERT_TRUE(workspace.validate().ok());

    auto workflow_it = workspace.workflows_.find(workflow_id.value());
    ASSERT_TRUE(workflow_it != workspace.workflows_.end());
    workflow_it->second.output_heads["y"] = input_id.value();

    auto status = workspace.validate();
    ASSERT_TRUE(!status.ok());
    ASSERT_EQ(status.error().domain(), std::string("ml.runtime_workspace"));
    return true;
}

TEST(runtime_workspace_background_queue_completes_and_records_execution) {
    RuntimeWorkspace workspace;
    initialize_workspace(workspace, "Runtime Workspace Background Queue Test");

    RuntimeModelRegistration registration;
    registration.runtime_name = "background_model";
    registration.display_name = "Background Model";
    registration.actor = "tester";
    registration.summary = "register background model";

    auto model_id = workspace.register_model(
        registration,
        make_double_model("background_model"));
    ASSERT_TRUE(model_id.ok());

    RuntimeWorkflowCreateInfo workflow_info;
    workflow_info.name = "background_workflow";
    workflow_info.description = "background queue test";
    workflow_info.model_id = model_id.value();
    workflow_info.actor = "tester";
    workflow_info.summary = "create background workflow";

    auto workflow_id = workspace.create_workflow(workflow_info);
    ASSERT_TRUE(workflow_id.ok());

    RuntimeTensorStageInfo tensor_info;
    tensor_info.name = "x";
    tensor_info.workflow_id = workflow_id.value();
    tensor_info.actor = "tester";
    tensor_info.summary = "stage background input";

    auto input_id = workspace.stage_tensor(tensor_info, Tensor::ones({8}));
    ASSERT_TRUE(input_id.ok());

    RuntimeWorkflowRunRequest request;
    request.workflow_id = workflow_id.value();
    request.label = "background_run";
    request.inputs.push_back({"x", input_id.value(), false});
    request.actor = "tester";
    request.summary = "queue background workflow";
    request.metadata["suite"] = "runtime_workspace_background";

    ASSERT_TRUE(workspace.enqueue_background_run(request).ok());

    const auto queued_tasks = workspace.background_tasks();
    ASSERT_EQ(static_cast<i32>(queued_tasks.size()), 1);
    ASSERT_EQ(queued_tasks.front().state, RuntimeBackgroundTaskState::Queued);

    ASSERT_TRUE(workspace.process_background_queue().ok());

    bool execution_recorded = false;
    for (i32 attempt = 0; attempt < 100; ++attempt) {
        if (!workspace.execution_objects().empty()) {
            execution_recorded = true;
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    ASSERT_TRUE(execution_recorded);

    const auto tasks = workspace.background_tasks();
    ASSERT_EQ(static_cast<i32>(tasks.size()), 1);
    ASSERT_EQ(tasks.front().state, RuntimeBackgroundTaskState::Completed);
    ASSERT_TRUE(tasks.front().started_at_us != 0);
    ASSERT_TRUE(tasks.front().finished_at_us != 0);

    const auto executions = workspace.execution_objects();
    ASSERT_EQ(static_cast<i32>(executions.size()), 1);
    ASSERT_EQ(executions.front().state, RuntimeExecutionState::Completed);
    ASSERT_TRUE(workspace.validate().ok());
    return true;
}

TEST(runtime_workspace_archive_load_degrades_legacy_background_tasks_missing_resume_payload) {
    const fs::path temp_root =
        fs::temp_directory_path() / "hola_runtime_workspace_archive_legacy_background_resume";
    std::error_code ec;
    fs::remove_all(temp_root, ec);
    fs::create_directories(temp_root);
    TempDirGuard temp_guard{temp_root};

    RuntimeWorkspace workspace;
    initialize_workspace(workspace, "Runtime Workspace Legacy Background Resume Test");

    RuntimeModelRegistration registration;
    registration.runtime_name = "legacy_background_model";
    registration.display_name = "Legacy Background Model";
    registration.actor = "tester";
    registration.summary = "register legacy background model";

    auto model_id = workspace.register_model(
        registration,
        make_double_model("legacy_background_model"));
    ASSERT_TRUE(model_id.ok());

    RuntimeWorkflowCreateInfo workflow_info;
    workflow_info.name = "legacy_background_workflow";
    workflow_info.description = "legacy background resume compatibility";
    workflow_info.model_id = model_id.value();
    workflow_info.actor = "tester";
    workflow_info.summary = "create legacy background workflow";

    auto workflow_id = workspace.create_workflow(workflow_info);
    ASSERT_TRUE(workflow_id.ok());

    RuntimeTensorStageInfo tensor_info;
    tensor_info.name = "x";
    tensor_info.workflow_id = workflow_id.value();
    tensor_info.actor = "tester";
    tensor_info.summary = "stage legacy background input";

    auto input_id = workspace.stage_tensor(tensor_info, Tensor::ones({8}));
    ASSERT_TRUE(input_id.ok());

    RuntimeWorkflowRunRequest workflow_request;
    workflow_request.workflow_id = workflow_id.value();
    workflow_request.label = "legacy_background_workflow";
    workflow_request.inputs.push_back({"x", input_id.value(), false});
    workflow_request.actor = "tester";
    workflow_request.summary = "queue legacy background workflow";
    workflow_request.metadata["suite"] = "runtime_workspace_legacy_background_workflow";

    ASSERT_TRUE(workspace.enqueue_background_run(workflow_request).ok());

    RuntimeBatchSubmitInfo batch_info;
    batch_info.name = "legacy_background_batch";
    batch_info.actor = "tester";
    batch_info.summary = "queue legacy background batch";

    RuntimeWorkflowRunRequest batch_request;
    batch_request.workflow_id = workflow_id.value();
    batch_request.label = "legacy_background_batch_request";
    batch_request.inputs.push_back({"x", input_id.value(), false});
    batch_request.actor = "tester";
    batch_request.summary = "prepare legacy background batch request";
    batch_request.metadata["suite"] = "runtime_workspace_legacy_background_batch";
    batch_info.requests.push_back(batch_request);

    ASSERT_TRUE(workspace.enqueue_background_batch(batch_info).ok());

    RuntimeBackgroundTaskRecord* workflow_task = nullptr;
    RuntimeBackgroundTaskRecord* batch_task = nullptr;
    for (auto& [_, record] : workspace.background_tasks_) {
        if (record.kind == RuntimeBackgroundTaskKind::WorkflowSubmission) {
            workflow_task = &record;
        } else if (record.kind == RuntimeBackgroundTaskKind::BatchSubmission) {
            batch_task = &record;
        }
    }
    ASSERT_TRUE(workflow_task != nullptr);
    ASSERT_TRUE(batch_task != nullptr);
    ASSERT_EQ(workspace.batches_.size(), 1);

    const RuntimeBackgroundTaskId workflow_task_id = workflow_task->id;
    const RuntimeBackgroundTaskId batch_task_id = batch_task->id;
    const RuntimeBatchRecordId batch_id = RuntimeBatchRecordId(batch_task->subject.id);
    ASSERT_TRUE(!batch_id.is_nil());

    auto batch_it = workspace.batches_.find(batch_id);
    ASSERT_TRUE(batch_it != workspace.batches_.end());
    auto workflow_it = workspace.workflows_.find(workflow_id.value());
    ASSERT_TRUE(workflow_it != workspace.workflows_.end());
    auto model_it = workspace.models_.find(workflow_it->second.model_id);
    ASSERT_TRUE(model_it != workspace.models_.end());
    ASSERT_TRUE(!batch_it->second.items.empty());

    RuntimeWorkspace::PendingExecutionContext pending_context;
    pending_context.workflow_id = workflow_it->second.id;
    pending_context.workflow_version_id = workflow_it->second.version.version_id;
    pending_context.workflow_name = workflow_it->second.name;
    pending_context.model_id = workflow_it->second.model_id;
    pending_context.model_version_id = model_it->second.version.version_id;
    pending_context.route = batch_it->second.route;
    pending_context.workflow_lifecycle = workflow_it->second.lifecycle;
    pending_context.inputs = batch_request.inputs;
    pending_context.metadata = batch_request.metadata;
    pending_context.metadata.insert_or_assign("actor", batch_request.actor);
    pending_context.metadata.insert_or_assign("summary", batch_request.summary);
    pending_context.actor = batch_request.actor;
    pending_context.summary = batch_request.summary;
    pending_context.publish_outputs = batch_request.publish_outputs;
    pending_context.batch_id = batch_id;
    pending_context.batch_item_index = 0;
    workspace.pending_executions_[batch_it->second.items.front().execution_id] = pending_context;

    batch_task->state = RuntimeBackgroundTaskState::Running;
    batch_task->started_at_us = batch_task->created_at_us == 0 ? 1 : batch_task->created_at_us;
    batch_it->second.submission_state = RuntimeBackgroundTaskState::Running;

    workflow_task->metadata.erase(std::string(RuntimeWorkspace::kPreparedExecutionMetadataKey));
    batch_task->metadata.erase(std::string(RuntimeWorkspace::kPreparedBatchMetadataKey));

    ASSERT_TRUE(workspace.validate().ok());

    const auto archive_paths = make_archive_paths(temp_root, "legacy_background_resume");
    ASSERT_TRUE(workspace.save_archive(archive_paths).ok());

    RuntimeWorkspace restored;
    initialize_workspace(restored, "Restored Legacy Background Resume Workspace");
    ASSERT_TRUE(restored.load_archive(archive_paths).ok());

    ASSERT_EQ(restored.background_queue().pending_count(), 0);
    ASSERT_TRUE(restored.pending_executions_.empty());

    auto restored_workflow_task = restored.find_background_task(workflow_task_id);
    ASSERT_TRUE(restored_workflow_task.has_value());
    ASSERT_EQ(restored_workflow_task->state, RuntimeBackgroundTaskState::Failed);
    ASSERT_TRUE(restored_workflow_task->finished_at_us != 0);
    ASSERT_TRUE(contains_substring(restored_workflow_task->last_error, "Legacy archive compatibility"));
    ASSERT_TRUE(contains_substring(restored_workflow_task->last_error, "resume.prepared_execution"));

    auto restored_batch_task = restored.find_background_task(batch_task_id);
    ASSERT_TRUE(restored_batch_task.has_value());
    ASSERT_EQ(restored_batch_task->state, RuntimeBackgroundTaskState::Failed);
    ASSERT_TRUE(restored_batch_task->finished_at_us != 0);
    ASSERT_TRUE(contains_substring(restored_batch_task->last_error, "Legacy archive compatibility"));
    ASSERT_TRUE(contains_substring(restored_batch_task->last_error, "resume.prepared_batch"));

    auto restored_batch = restored.find_batch(batch_id);
    ASSERT_TRUE(restored_batch.has_value());
    ASSERT_EQ(restored_batch->submission_state, RuntimeBackgroundTaskState::Failed);
    ASSERT_EQ(restored_batch->state, RuntimeBatchState::Failed);
    ASSERT_TRUE(restored_batch->finished_at_us != 0);
    ASSERT_TRUE(any_contains_substring(restored_batch->errors, "resume.prepared_batch"));

    ASSERT_TRUE(restored.validate().ok());
    return true;
}
