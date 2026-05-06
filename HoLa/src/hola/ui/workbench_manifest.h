#pragma once

#include "hola/core/signal.h"
#include "hola/ui/workbench_batch_catalog.h"
#include "hola/ui/workbench_session.h"

#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace hola::ui {

struct WorkbenchManifestSurface {
    WorkbenchPanelState panel;
    WorkbenchDockPlacement initial_placement = WorkbenchDockPlacement::Root;
    std::string relative_panel_key;
    f32 split_ratio = 0.5f;
    i32 tab_index = -1;
    std::string binding_key;
    std::string module = "ui";
    std::string surface = "hola.workbench.panel";
    std::string kind = "panel";
    std::string primary_path;
    std::string recovery_path;
    bool modified = false;
    bool restore_on_launch = true;
    std::vector<std::string> tags;
    std::vector<WorkbenchSurfaceBridgeSpec> bridges;
};

struct WorkbenchManifestBatchSpec {
    std::string template_key;
    WorkbenchBatchTemplateSource template_source = WorkbenchBatchTemplateSource::BuiltIn;
    std::string template_path;
    std::string task_name;
    std::string batch_key;
    std::vector<std::string> scope_panel_keys;
    std::vector<std::string> input_files;
    std::unordered_map<std::string, std::string> variables;
    bool retryable = true;
    bool dispatch_on_apply = true;
};

struct WorkbenchManifestPolicy {
    bool non_destructive = true;
    bool auto_run_diagnostics = true;
    bool auto_apply_recovery = false;
    bool capture_governance_bundle = true;
    bool persist_governance_bundle = false;
};

struct WorkbenchManifest {
    StableId manifest_id;
    std::string manifest_key;
    std::string display_name;
    std::string actor = "system";
    std::string workspace_key = "default";
    std::string plugin_key;
    SemanticVersion schema_version{1, 0, 0};
    SemanticVersion manifest_version{1, 0, 0};
    WorkbenchWorkflowKind workflow_kind = WorkbenchWorkflowKind::PluginLifecycle;
    WorkbenchManifestPolicy policy;
    std::vector<WorkbenchManifestSurface> surfaces;
    std::vector<WorkbenchManifestBatchSpec> batches;
    std::vector<std::string> tags;
};

struct WorkbenchManifestDeployment {
    StableId deployment_id;
    StableId manifest_id;
    StableId revision_id;
    StableId recovery_cycle_id;
    std::string manifest_key;
    std::string actor = "system";
    std::string workspace_key = "default";
    SemanticVersion manifest_version{1, 0, 0};
    i64 applied_at_ms = 0;
    i64 layout_revision = 0;
    bool diagnostics_healthy = true;
    bool recovery_applied = false;
    std::string governance_bundle_path;
    std::vector<StableId> panel_ids;
    std::vector<StableId> bridge_ids;
    std::vector<StableId> task_ids;
    std::vector<std::string> diagnostics;
};

Status validate_workbench_manifest(const WorkbenchManifest& manifest);
Result<std::string> serialize_workbench_manifest(const WorkbenchManifest& manifest);
Result<WorkbenchManifest> deserialize_workbench_manifest(std::string_view json);

class WorkbenchManifestController final {
public:
    explicit WorkbenchManifestController(WorkbenchSession* session = nullptr);

    void attach_session(WorkbenchSession* session);
    WorkbenchSession* session() const;

    Result<WorkbenchManifestDeployment> apply_manifest(const WorkbenchManifest& manifest,
                                                       std::string_view note = {},
                                                       std::string_view governance_bundle_path = {});
    Status import_deployment(const WorkbenchManifestDeployment& deployment);

    std::optional<WorkbenchManifestDeployment> deployment(const StableId& deployment_id) const;
    std::vector<WorkbenchManifestDeployment> deployments() const;
    std::optional<WorkbenchManifestDeployment> latest_deployment() const;

    Signal<const WorkbenchManifestDeployment&> on_manifest_applied;

private:
    void sync_deployment_runtime_state_locked(const WorkbenchManifestDeployment& deployment) const;
    void mirror_deployment_metadata_locked(const WorkbenchManifestDeployment& deployment);
    static i64 now_ms();

    WorkbenchSession* session_ = nullptr;
    mutable std::mutex mutex_;
    std::vector<WorkbenchManifestDeployment> deployments_;
};

} // namespace hola::ui
