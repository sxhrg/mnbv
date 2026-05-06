#pragma once

#include "hola/core/lifecycle_bridge.h"
#include "hola/diag/health.h"

#include <string>
#include <string_view>

namespace hola::diag {

struct HealthSessionSnapshot {
    DiagnosticsReport report;
    core::ModuleAssemblyState module_state = core::ModuleAssemblyState::Planned;
    std::string summary;
    std::string report_path;
    Status publish_status;
};

class HealthSessionReporter {
public:
    explicit HealthSessionReporter(core::LifecycleKernel* lifecycle = nullptr);

    void attach_lifecycle(core::LifecycleKernel* lifecycle);
    core::LifecycleKernel* lifecycle() const;

    HealthChecker& checker() { return checker_; }
    const HealthChecker& checker() const { return checker_; }

    void register_default_checks(const core::RuntimePaths& paths);
    HealthSessionSnapshot publish(std::string_view component_key = "diag.health",
                                  bool required = false);

private:
    static std::string make_summary(const DiagnosticsReport& report);
    static core::ModuleAssemblyState resolve_module_state(const DiagnosticsReport& report);

    core::LifecycleBridge bridge_;
    HealthChecker checker_;
    bool default_checks_registered_ = false;
};

} // namespace hola::diag
