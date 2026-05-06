#pragma once

#include "hola/ui/workbench.h"

#include <string>
#include <string_view>
#include <vector>

namespace hola::ui {

enum class WorkbenchBridgeCapability : u64 {
    None = 0,
    ReadProject = 1ull << 0,
    WriteProject = 1ull << 1,
    ObserveTimeline = 1ull << 2,
    MutateTimeline = 1ull << 3,
    ObserveHistory = 1ull << 4,
    AppendHistory = 1ull << 5,
    DeliverySubmit = 1ull << 6,
    DeliveryReview = 1ull << 7,
    AutomationDispatch = 1ull << 8,
    AutomationMonitor = 1ull << 9,
    DiagnosticsPublish = 1ull << 10,
    DiagnosticsRecover = 1ull << 11,
    PluginHost = 1ull << 12,
    PluginMessageBus = 1ull << 13,
    PluginStateAccess = 1ull << 14,
    AuditMirror = 1ull << 15,
};

using WorkbenchBridgeCapabilities = u64;

constexpr WorkbenchBridgeCapabilities operator|(WorkbenchBridgeCapability lhs,
                                                WorkbenchBridgeCapability rhs) {
    return static_cast<WorkbenchBridgeCapabilities>(lhs) |
           static_cast<WorkbenchBridgeCapabilities>(rhs);
}

constexpr WorkbenchBridgeCapabilities operator|(WorkbenchBridgeCapabilities lhs,
                                                WorkbenchBridgeCapability rhs) {
    return lhs | static_cast<WorkbenchBridgeCapabilities>(rhs);
}

constexpr WorkbenchBridgeCapabilities operator&(WorkbenchBridgeCapabilities lhs,
                                                WorkbenchBridgeCapability rhs) {
    return lhs & static_cast<WorkbenchBridgeCapabilities>(rhs);
}

constexpr bool workbench_bridge_has_capability(WorkbenchBridgeCapabilities capabilities,
                                               WorkbenchBridgeCapability capability) {
    return (capabilities & capability) != 0;
}

struct WorkbenchBridgeContract {
    std::string contract_key;
    std::string display_name;
    std::string endpoint_key;
    std::string descriptor_kind = "json";
    std::string source_module = "ui";
    std::string target_module;
    std::string workspace_key = "default";
    std::string plugin_key;
    SemanticVersion contract_version{1, 0, 0};
    WorkbenchBridgeChannel channel = WorkbenchBridgeChannel::Project;
    WorkbenchBridgeCapabilities capabilities =
        static_cast<WorkbenchBridgeCapabilities>(WorkbenchBridgeCapability::AuditMirror);
    std::vector<StableId> related_object_ids;
    std::vector<std::string> metadata_keys;
    std::vector<std::string> tags;
    bool non_destructive = true;
    bool audit_required = true;
    bool recoverable = true;
};

Status validate_workbench_bridge_contract(const WorkbenchBridgeContract& contract);
std::vector<std::string> workbench_bridge_capability_names(WorkbenchBridgeCapabilities capabilities);
Result<std::string> serialize_workbench_bridge_contract(const WorkbenchBridgeContract& contract);
Result<WorkbenchBridgeContract> deserialize_workbench_bridge_contract(std::string_view json);
Result<WorkbenchBridgeContract> decode_workbench_bridge_contract(const WorkbenchBridgeState& bridge);
Result<WorkbenchBridgeState> build_workbench_bridge_state(const StableId& source_panel_id,
                                                          const StableId& target_object_id,
                                                          WorkbenchBridgeContract contract);
Result<StableId> upsert_workbench_bridge_contract(Workbench& workbench,
                                                  const StableId& source_panel_id,
                                                  const StableId& target_object_id,
                                                  WorkbenchBridgeContract contract);

} // namespace hola::ui
