#pragma once

#include "hola/core/lifecycle_bridge.h"
#include "hola/core/lifecycle_kernel.h"
#include "hola/core/status.h"

#include <memory>
#include <string>
#include <string_view>

namespace hola {

struct AppConfig;

namespace security {
class RuntimePolicy;
}

namespace app {

struct SessionRuntimeStartResult {
    core::LaunchDisposition disposition = core::LaunchDisposition::Primary;
    core::SessionRestorePlan restore_plan;
};

struct SessionRuntimeLaunchOutcome {
    std::string active_surface;
    std::string startup_path;
    std::string restore_mode;
    bool opened_existing_project = false;
    bool used_recovery_autosave = false;
};

class SessionRuntime {
public:
    SessionRuntime() = default;
    ~SessionRuntime();

    Result<SessionRuntimeStartResult> begin(const AppConfig& config);
    Result<void> complete_launch(const SessionRuntimeLaunchOutcome& outcome);
    Result<void> begin_shutdown(core::ExitKind exit_kind, std::string_view last_action = {});
    Result<void> finish_shutdown();
    Result<void> fail_launch(std::string_view reason);

    Result<void> record_component(std::string_view key,
                                  std::string_view module,
                                  std::string_view component,
                                  core::ModuleAssemblyState state,
                                  bool required,
                                  std::string_view detail = {});

    core::LifecycleKernel* lifecycle() { return lifecycle_.get(); }
    const core::LifecycleKernel* lifecycle() const { return lifecycle_.get(); }
    security::RuntimePolicy* runtime_policy() { return runtime_policy_.get(); }
    const security::RuntimePolicy* runtime_policy() const { return runtime_policy_.get(); }

    const core::SessionRestorePlan& restore_plan() const { return restore_plan_; }
    bool forwarded_to_primary() const { return forwarded_to_primary_; }

private:
    i64 resolved_autosave_interval_seconds() const;
    void clear_runtime_policy();
    void clear_state();

    std::unique_ptr<core::LifecycleKernel> lifecycle_;
    core::LifecycleBridge lifecycle_bridge_;
    std::unique_ptr<security::RuntimePolicy> runtime_policy_;
    core::SessionRestorePlan restore_plan_;
    bool forwarded_to_primary_ = false;
    bool launch_completed_ = false;
};

} // namespace app
} // namespace hola
