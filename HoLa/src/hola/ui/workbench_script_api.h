#pragma once

#include "hola/automation/script_api.h"
#include "hola/ui/workbench.h"
#include "hola/ui/workbench_automation.h"

#include <memory>

namespace hola::ui {

class WorkbenchControlPlane;

class WorkbenchScriptApiBridge final {
public:
    explicit WorkbenchScriptApiBridge(std::shared_ptr<Workbench> workbench,
                                      WorkbenchAutomationBridge* automation_bridge = nullptr);

    void attach_automation_bridge(WorkbenchAutomationBridge* automation_bridge);
    void attach_control_plane(WorkbenchControlPlane* control_plane);
    WorkbenchAutomationBridge* automation_bridge() const;
    WorkbenchControlPlane* control_plane() const;
    std::shared_ptr<Workbench> workbench() const;

    void register_functions(automation::ScriptAPI& api) const;

private:
    std::shared_ptr<Workbench> workbench_;
    WorkbenchAutomationBridge* automation_bridge_ = nullptr;
    WorkbenchControlPlane* control_plane_ = nullptr;
};

} // namespace hola::ui
