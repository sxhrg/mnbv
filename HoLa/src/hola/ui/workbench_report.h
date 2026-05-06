#pragma once

#include "hola/ui/workbench.h"
#include "hola/vis/result_card.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hola::ui {

struct WorkbenchDiagnosticSummary {
    i32 info = 0;
    i32 warnings = 0;
    i32 errors = 0;
    i32 critical = 0;
    i32 actionable = 0;

    bool healthy() const { return warnings == 0 && errors == 0 && critical == 0; }
};

struct WorkbenchGovernanceBundle {
    SemanticVersion schema_version{1, 0, 0};
    i64 exported_at_ms = 0;
    std::string label;
    WorkbenchLayoutSnapshot snapshot;
    WorkbenchDiagnosticReport diagnostic;
    WorkbenchRecoveryPlan recovery;
    std::optional<WorkbenchDockTreeRecoveryDiff> dock_tree_recovery;
    std::vector<WorkbenchAuditRecord> audits;
    std::vector<WorkbenchTaskStateInfo> tasks;
};

WorkbenchDiagnosticSummary summarize_workbench_diagnostics(const WorkbenchDiagnosticReport& report);
Result<WorkbenchGovernanceBundle> capture_workbench_governance_bundle(const Workbench& workbench,
                                                                      std::string_view label = {});
Result<std::string> serialize_workbench_governance_bundle(const Workbench& workbench,
                                                          const WorkbenchGovernanceBundle& bundle);
Result<WorkbenchGovernanceBundle> deserialize_workbench_governance_bundle(const Workbench& workbench,
                                                                          std::string_view json);
Result<void> save_workbench_governance_bundle(const Workbench& workbench,
                                              const WorkbenchGovernanceBundle& bundle,
                                              std::string_view path);
Result<WorkbenchGovernanceBundle> load_workbench_governance_bundle(const Workbench& workbench,
                                                                   std::string_view path);
vis::ResultCard make_workbench_result_card(const WorkbenchGovernanceBundle& bundle);

} // namespace hola::ui
