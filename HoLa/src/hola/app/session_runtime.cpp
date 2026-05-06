#include "hola/app/session_runtime.h"

#include "hola/app/app_config.h"
#include "hola/core/logger.h"
#include "hola/core/path_utils.h"
#include "hola/diag/crash_report.h"
#include "hola/diag/health_session_reporter.h"
#include "hola/security/runtime_policy.h"

#include <algorithm>

namespace hola::app {

namespace {

core::LaunchRequest make_launch_request(const AppConfig& config) {
    core::LaunchRequest request;
    request.application_name = config.title;
    request.requested_project_path = config.project_path;
    request.command_line = config.command_line;
    request.restore_previous_session = config.restore_previous_session;
    request.restore_previous_session_overridden = config.restore_previous_session_overridden;
    request.suppress_recovery = config.suppress_recovery;
    request.safe_mode = config.safe_mode;
    request.headless = config.headless;
    return request;
}

std::string restore_mode_text(const SessionRuntimeLaunchOutcome& outcome) {
    if (!outcome.restore_mode.empty()) {
        return outcome.restore_mode;
    }
    if (outcome.used_recovery_autosave) {
        return "autosave";
    }
    return outcome.opened_existing_project ? "project" : "new_session";
}

bool launch_used_recovery(const SessionRuntimeLaunchOutcome& outcome,
                          std::string_view restore_mode) {
    return outcome.used_recovery_autosave || restore_mode == "autosave";
}

bool should_clear_pending_crash_reports(const SessionRuntime& runtime,
                                        const core::LifecycleKernel& lifecycle) {
    return runtime.forwarded_to_primary() == false &&
           runtime.restore_plan().crash_reports.empty() == false &&
           lifecycle.session().last_exit == core::ExitKind::Clean;
}

bool service_requires_shutdown(core::ServiceState state) {
    switch (state) {
        case core::ServiceState::Planned:
        case core::ServiceState::Starting:
        case core::ServiceState::Running:
        case core::ServiceState::Degraded:
            return true;
        case core::ServiceState::Failed:
        case core::ServiceState::Stopped:
        case core::ServiceState::Disabled:
        default:
            return false;
    }
}

void quiesce_runtime_services_best_effort(core::LifecycleKernel& lifecycle,
                                          std::string_view detail) {
    for (const auto& service : lifecycle.services().snapshot()) {
        if (!service_requires_shutdown(service.state)) {
            continue;
        }

        const auto stop_result =
            lifecycle.note_service_state(service.name, core::ServiceState::Stopped, detail);
        if (!stop_result.ok()) {
            HOLA_WARN("Failed to mark service '%s' stopped during shutdown: %s",
                      service.name.c_str(),
                      stop_result.error().to_string().c_str());
        }
    }
}

core::LifecycleComponentDescriptor session_runtime_descriptor(const core::RuntimePaths& paths) {
    core::LifecycleComponentDescriptor descriptor;
    descriptor.key = "app.session_runtime";
    descriptor.module = "app";
    descriptor.component = "session_runtime";
    descriptor.required = true;
    descriptor.service_name = "app.session_runtime";
    descriptor.service_contract = "hola.app.session_runtime";
    descriptor.service_endpoint = paths.runtime_root.empty()
        ? "runtime://app/session_runtime"
        : paths.runtime_root;
    descriptor.service_capabilities = {"launch", "restore", "shutdown"};
    return descriptor;
}

core::LifecycleComponentDescriptor crash_handlers_descriptor(const core::RuntimePaths& paths) {
    core::LifecycleComponentDescriptor descriptor;
    descriptor.key = "diag.crash_handlers";
    descriptor.module = "diag";
    descriptor.component = "crash_handlers";
    descriptor.required = true;
    descriptor.service_name = "diag.crash_handlers";
    descriptor.service_contract = "hola.diag.crash_handlers";
    descriptor.service_endpoint = paths.crash_dir.empty()
        ? "runtime://diag/crash_handlers"
        : paths.crash_dir;
    descriptor.service_capabilities = {"crash", "report"};
    return descriptor;
}

core::LifecycleComponentDescriptor runtime_policy_descriptor(const core::RuntimePaths& paths) {
    core::LifecycleComponentDescriptor descriptor;
    descriptor.key = "security.runtime_policy";
    descriptor.module = "security";
    descriptor.component = "runtime_policy";
    descriptor.required = true;
    descriptor.service_name = "security.runtime_policy";
    descriptor.service_contract = "hola.security.runtime_policy";
    descriptor.service_endpoint = paths.runtime_root.empty()
        ? "runtime://security/runtime_policy"
        : paths.runtime_root;
    descriptor.service_capabilities = {"permissions", "policy", "sandbox"};
    return descriptor;
}

core::LifecycleComponentDescriptor health_session_descriptor(const core::RuntimePaths& paths) {
    core::LifecycleComponentDescriptor descriptor;
    descriptor.key = "diag.health";
    descriptor.module = "diag";
    descriptor.component = "health_session_reporter";
    descriptor.required = false;
    descriptor.service_name = "diag.health";
    descriptor.service_contract = "hola.diag.health";
    descriptor.service_endpoint = paths.cache_dir.empty()
        ? "runtime://diag/health"
        : path::join(path::join(paths.cache_dir, "diag"), "session_health.json");
    descriptor.service_capabilities = {"diagnostics", "health", "report"};
    return descriptor;
}

Result<void> ensure_supervised_service(core::LifecycleKernel& lifecycle,
                                       const core::LifecycleComponentDescriptor& component) {
    if (component.service_name.empty()) {
        return {};
    }

    core::ServiceDescriptor service;
    service.name = component.service_name;
    service.role = core::ServiceRole::MainProcess;
    service.required = component.required;
    service.restartable = false;
    service.initial_state = core::ServiceState::Planned;

    const auto result = lifecycle.services().register_service(service);
    if (result.ok() || result.error().code() == StatusCode::AlreadyExists) {
        return {};
    }
    return result.error();
}

std::string pending_crash_report_detail(const std::vector<std::string>& crash_report_paths,
                                        const std::vector<diag::CrashReport>* reports) {
    const size_t count = crash_report_paths.size();
    std::string detail =
        std::to_string(count) + " pending crash report" + (count == 1u ? "" : "s");
    if (reports != nullptr && !reports->empty()) {
        const auto& latest = reports->back();
        if (!latest.crash_reason.empty()) {
            detail += ": " + latest.crash_reason;
        } else if (!latest.crash_location.empty()) {
            detail += " at " + latest.crash_location;
        }
    }
    return detail;
}

void clear_pending_crash_report_facts(core::LifecycleKernel& lifecycle) {
    lifecycle.clear_session_fact("recovery.crash_report.latest.path");
    lifecycle.clear_session_fact("recovery.crash_report.latest.reason");
    lifecycle.clear_session_fact("recovery.crash_report.latest.location");
    lifecycle.clear_session_fact("recovery.crash_report.latest.last_action");
    lifecycle.clear_session_fact("recovery.crash_report.latest.project_name");
    lifecycle.clear_session_fact("recovery.crash_report.latest.timestamp");
    lifecycle.clear_session_fact("recovery.crash_report.load_error");
}

void publish_pending_crash_report_facts(core::LifecycleKernel& lifecycle,
                                        const core::SessionRestorePlan& restore_plan,
                                        const Result<std::vector<diag::CrashReport>>& reports_result) {
    lifecycle.set_session_fact("launch.planned_crash_report_count",
                               std::to_string(restore_plan.crash_reports.size()));
    clear_pending_crash_report_facts(lifecycle);
    if (restore_plan.crash_reports.empty()) {
        return;
    }

    lifecycle.set_session_fact("recovery.crash_report.latest.path", restore_plan.crash_reports.front());
    if (!reports_result.ok()) {
        lifecycle.set_session_fact("recovery.crash_report.load_error",
                                   reports_result.error().to_string());
        return;
    }
    if (reports_result.value().empty()) {
        return;
    }

    const auto& latest = reports_result.value().back();
    lifecycle.set_session_fact("recovery.crash_report.latest.reason", latest.crash_reason);
    lifecycle.set_session_fact("recovery.crash_report.latest.location", latest.crash_location);
    lifecycle.set_session_fact("recovery.crash_report.latest.last_action", latest.last_action);
    lifecycle.set_session_fact("recovery.crash_report.latest.project_name", latest.project_name);
    lifecycle.set_session_fact("recovery.crash_report.latest.timestamp",
                               std::to_string(latest.timestamp));
}

void clear_launch_failure_facts(core::LifecycleKernel& lifecycle) {
    lifecycle.set_session_fact("launch.failed", "false");
    lifecycle.clear_session_fact("launch.failure_detail");
}

} // namespace

SessionRuntime::~SessionRuntime() {
    clear_runtime_policy();
}

Result<SessionRuntimeStartResult> SessionRuntime::begin(const AppConfig& config) {
    clear_runtime_policy();
    lifecycle_.reset();
    lifecycle_bridge_.attach(nullptr);
    restore_plan_ = {};
    forwarded_to_primary_ = false;
    launch_completed_ = false;

    lifecycle_ = std::make_unique<core::LifecycleKernel>();
    lifecycle_bridge_.attach(lifecycle_.get());
    const auto begin_result = lifecycle_->begin_launch(make_launch_request(config));
    if (!begin_result.ok()) {
        lifecycle_bridge_.attach(nullptr);
        lifecycle_.reset();
        return begin_result.error();
    }

    SessionRuntimeStartResult start_result;
    start_result.disposition = begin_result.value();
    if (begin_result.value() == core::LaunchDisposition::ForwardedToPrimary) {
        forwarded_to_primary_ = true;
        return start_result;
    }

    Logger::instance().set_level(config.log_level);
    diag::install_crash_handlers(lifecycle_->paths().crash_dir);

    const auto session_runtime_component = session_runtime_descriptor(lifecycle_->paths());
    HOLA_TRY(ensure_supervised_service(*lifecycle_, session_runtime_component));
    HOLA_TRY(lifecycle_bridge_.set_component_state(
        session_runtime_component,
        core::ModuleAssemblyState::Ready,
        lifecycle_->paths().runtime_root));

    const auto crash_handlers_component = crash_handlers_descriptor(lifecycle_->paths());
    HOLA_TRY(ensure_supervised_service(*lifecycle_, crash_handlers_component));
    HOLA_TRY(lifecycle_bridge_.set_component_state(
        crash_handlers_component,
        core::ModuleAssemblyState::Ready,
        lifecycle_->paths().crash_dir));

    const auto runtime_policy_component = runtime_policy_descriptor(lifecycle_->paths());
    HOLA_TRY(ensure_supervised_service(*lifecycle_, runtime_policy_component));
    runtime_policy_ = std::make_unique<security::RuntimePolicy>();
    const auto security_result =
        runtime_policy_->initialize(lifecycle_->paths(), config.safe_mode, config.headless);
    if (!security_result.ok()) {
        (void)lifecycle_bridge_.set_component_state(
            runtime_policy_component,
            core::ModuleAssemblyState::Failed,
            security_result.error().to_string());
        clear_runtime_policy();
        lifecycle_bridge_.attach(nullptr);
        lifecycle_.reset();
        return security_result.error();
    }

    const auto policy_snapshot = runtime_policy_->snapshot();
    HOLA_TRY(lifecycle_bridge_.set_component_state(
        runtime_policy_component,
        core::ModuleAssemblyState::Ready,
        policy_snapshot.summary));

    const i64 autosave_interval = config.autosave_interval_seconds_overridden
        ? std::max<i64>(1, static_cast<i64>(config.autosave_interval_seconds))
        : resolved_autosave_interval_seconds();
    lifecycle_->set_session_fact("runtime.policy.summary", policy_snapshot.summary);
    lifecycle_->set_session_fact("runtime.policy.context_count",
                                 std::to_string(policy_snapshot.context_count));
    lifecycle_->set_session_fact("runtime.policy.contexts", policy_snapshot.context_names_csv());
    lifecycle_->set_session_fact("runtime.autosave_interval_seconds",
                                 std::to_string(autosave_interval));
    lifecycle_->set_session_fact("security.runtime_policy.summary", policy_snapshot.summary);
    lifecycle_->set_session_fact("security.runtime_policy.context_count",
                                 std::to_string(policy_snapshot.context_count));
    lifecycle_->set_session_fact("security.runtime_policy.contexts",
                                 policy_snapshot.context_names_csv());
    lifecycle_->set_session_fact("security.runtime_policy.allowed_path_count",
                                 std::to_string(policy_snapshot.allowed_paths.size()));
    lifecycle_->set_session_fact("security.runtime_policy.snapshot_json",
                                 policy_snapshot.to_json());

    HOLA_TRY(lifecycle_->note_service_state("main", core::ServiceState::Starting,
                                            policy_snapshot.summary));
    HOLA_TRY(lifecycle_->note_service_state("codec",
        config.safe_mode ? core::ServiceState::Disabled : core::ServiceState::Running,
        config.safe_mode ? "disabled by safe mode" : "media codec pipeline available"));
    HOLA_TRY(lifecycle_->note_service_state("audio",
        config.headless ? core::ServiceState::Disabled : core::ServiceState::Running,
        config.headless ? "disabled by headless mode" : "in-process audio transport ready"));
    HOLA_TRY(lifecycle_->note_service_state("ai",
        config.safe_mode ? core::ServiceState::Disabled : core::ServiceState::Planned,
        config.safe_mode ? "disabled by safe mode" : "ai modules not attached"));
    HOLA_TRY(lifecycle_->note_service_state("collaboration", core::ServiceState::Disabled,
                                            "collaboration runtime not attached"));

    const auto health_component = health_session_descriptor(lifecycle_->paths());
    HOLA_TRY(ensure_supervised_service(*lifecycle_, health_component));
    diag::HealthSessionReporter health_reporter(lifecycle_.get());
    health_reporter.register_default_checks(lifecycle_->paths());
    const auto health_snapshot = health_reporter.publish(health_component.key,
                                                         health_component.required);
    if (!health_snapshot.publish_status.ok()) {
        HOLA_WARN("Health session reporter publish failed: %s",
                  health_snapshot.publish_status.to_string().c_str());
    }

    restore_plan_ = lifecycle_->build_restore_plan();
    start_result.restore_plan = restore_plan_;

    const auto pending_crash_reports = diag::load_crash_reports(lifecycle_->paths().crash_dir);
    publish_pending_crash_report_facts(*lifecycle_, restore_plan_, pending_crash_reports);
    if (!restore_plan_.crash_reports.empty()) {
        const std::string detail = pending_crash_report_detail(
            restore_plan_.crash_reports,
            pending_crash_reports.ok() ? &pending_crash_reports.value() : nullptr);
        HOLA_TRY(lifecycle_bridge_.set_component_state(
            crash_handlers_descriptor(lifecycle_->paths()),
            core::ModuleAssemblyState::Degraded,
            detail));
    }

    lifecycle_->set_session_fact("launch.restore_surface", restore_plan_.surface);
    lifecycle_->set_session_fact("launch.startup_path", restore_plan_.startup_path);
    lifecycle_->set_session_fact("launch.fallback_path", restore_plan_.fallback_path);
    lifecycle_->set_session_fact("launch.use_recovery", restore_plan_.use_recovery ? "true" : "false");
    lifecycle_->set_session_fact("launch.planned_restore_surface", restore_plan_.surface);
    lifecycle_->set_session_fact("launch.planned_startup_path", restore_plan_.startup_path);
    lifecycle_->set_session_fact("launch.planned_fallback_path", restore_plan_.fallback_path);
    lifecycle_->set_session_fact("launch.planned_use_recovery",
                                 restore_plan_.use_recovery ? "true" : "false");
    lifecycle_->set_session_fact("launch.completed", "false");
    clear_launch_failure_facts(*lifecycle_);

    return start_result;
}

Result<void> SessionRuntime::complete_launch(const SessionRuntimeLaunchOutcome& outcome) {
    if (forwarded_to_primary_) {
        return {};
    }
    if (!lifecycle_) {
        return Status::failed_precondition("lifecycle kernel is unavailable",
                                           "app.session_runtime");
    }

    const std::string surface = outcome.active_surface.empty()
        ? restore_plan_.surface
        : outcome.active_surface;
    const std::string restore_mode = restore_mode_text(outcome);
    const bool used_recovery = launch_used_recovery(outcome, restore_mode);

    lifecycle_->set_active_surface(surface);
    lifecycle_->set_session_fact("launch.restore_surface", surface);
    lifecycle_->set_session_fact("launch.startup_path", outcome.startup_path);
    lifecycle_->clear_session_fact("launch.fallback_path");
    lifecycle_->set_session_fact("launch.use_recovery", used_recovery ? "true" : "false");
    lifecycle_->set_session_fact("launch.opened_existing_project",
                                 outcome.opened_existing_project ? "true" : "false");
    lifecycle_->set_session_fact("launch.used_recovery_autosave",
                                 outcome.used_recovery_autosave ? "true" : "false");
    lifecycle_->set_session_fact("recovery.restore_mode", restore_mode);
    clear_launch_failure_facts(*lifecycle_);

    HOLA_TRY(lifecycle_->finish_launch());
    lifecycle_->set_session_fact("launch.completed", "true");
    launch_completed_ = true;
    return {};
}

Result<void> SessionRuntime::begin_shutdown(core::ExitKind exit_kind, std::string_view last_action) {
    if (forwarded_to_primary_) {
        return {};
    }
    if (!lifecycle_) {
        return Status::failed_precondition("lifecycle kernel is unavailable",
                                           "app.session_runtime");
    }

    HOLA_TRY(record_component("app.shutdown",
                              "app",
                              "shutdown",
                              core::ModuleAssemblyState::Starting,
                              true,
                              std::string(last_action)));

    return lifecycle_->begin_shutdown(exit_kind, last_action);
}

Result<void> SessionRuntime::finish_shutdown() {
    if (forwarded_to_primary_) {
        clear_state();
        return {};
    }
    if (!lifecycle_) {
        clear_state();
        return {};
    }

    HOLA_TRY(lifecycle_bridge_.set_component_state(
        session_runtime_descriptor(lifecycle_->paths()),
        core::ModuleAssemblyState::Stopped,
        "shutdown complete"));

    HOLA_TRY(record_component("app.shutdown",
                              "app",
                              "shutdown",
                              core::ModuleAssemblyState::Stopped,
                              true,
                              "shutdown complete"));

    quiesce_runtime_services_best_effort(*lifecycle_, "shutdown complete");

    std::string crash_handler_shutdown_detail = "shutdown complete";
    if (should_clear_pending_crash_reports(*this, *lifecycle_)) {
        const auto cleared = diag::clear_crash_reports(restore_plan_.crash_reports);
        if (!cleared.ok()) {
            HOLA_WARN("Pending crash report cleanup failed: %s",
                      cleared.error().to_string().c_str());
        } else {
            clear_pending_crash_report_facts(*lifecycle_);
            lifecycle_->set_session_fact("recovery.crash_report_count", "0");
            lifecycle_->set_session_fact("recovery.crash_report.cleared_count",
                                         std::to_string(cleared.value()));
            crash_handler_shutdown_detail = "pending crash reports cleared before shutdown";
        }
    }

    HOLA_TRY(lifecycle_bridge_.set_component_state(
        crash_handlers_descriptor(lifecycle_->paths()),
        core::ModuleAssemblyState::Stopped,
        crash_handler_shutdown_detail));
    if (lifecycle_->module_record("diag.health").has_value()) {
        HOLA_TRY(lifecycle_bridge_.set_component_state(
            health_session_descriptor(lifecycle_->paths()),
            core::ModuleAssemblyState::Stopped,
            "shutdown complete"));
    }
    HOLA_TRY(lifecycle_bridge_.set_component_state(
        runtime_policy_descriptor(lifecycle_->paths()),
        core::ModuleAssemblyState::Stopped,
        "shutdown complete"));

    clear_runtime_policy();
    HOLA_TRY(lifecycle_->finish_shutdown());
    clear_state();
    return {};
}

Result<void> SessionRuntime::fail_launch(std::string_view reason) {
    if (!lifecycle_) {
        clear_state();
        return {};
    }

    const std::string failure_detail =
        reason.empty() ? std::string("launch failed") : std::string(reason);
    const std::string shutdown_detail = "shutdown after launch failure: " + failure_detail;

    lifecycle_->set_session_fact("launch.completed", "false");
    lifecycle_->set_session_fact("launch.failed", "true");
    lifecycle_->set_session_fact("launch.failure_detail", failure_detail);
    lifecycle_->clear_session_fact("launch.startup_path");
    lifecycle_->clear_session_fact("launch.fallback_path");
    lifecycle_->set_session_fact("launch.use_recovery", "false");
    lifecycle_->set_session_fact("launch.opened_existing_project", "false");
    lifecycle_->set_session_fact("launch.used_recovery_autosave", "false");
    lifecycle_->set_session_fact("recovery.restore_mode", "failed");

    (void)record_component("app.launch",
                           "app",
                           "startup_chain",
                           core::ModuleAssemblyState::Failed,
                           true,
                           failure_detail);
    (void)lifecycle_bridge_.set_component_state(
        session_runtime_descriptor(lifecycle_->paths()),
        core::ModuleAssemblyState::Failed,
        failure_detail);
    (void)lifecycle_->note_service_state("main", core::ServiceState::Failed, failure_detail);
    (void)lifecycle_->begin_shutdown(core::ExitKind::Forced, failure_detail);

    quiesce_runtime_services_best_effort(*lifecycle_, shutdown_detail);
    (void)lifecycle_->note_service_state("main", core::ServiceState::Stopped, shutdown_detail);
    (void)lifecycle_bridge_.set_component_state(
        session_runtime_descriptor(lifecycle_->paths()),
        core::ModuleAssemblyState::Stopped,
        shutdown_detail);
    (void)lifecycle_bridge_.set_component_state(
        crash_handlers_descriptor(lifecycle_->paths()),
        core::ModuleAssemblyState::Stopped,
        shutdown_detail);
    if (lifecycle_->module_record("diag.health").has_value()) {
        (void)lifecycle_bridge_.set_component_state(
            health_session_descriptor(lifecycle_->paths()),
            core::ModuleAssemblyState::Stopped,
            shutdown_detail);
    }
    (void)lifecycle_bridge_.set_component_state(
        runtime_policy_descriptor(lifecycle_->paths()),
        core::ModuleAssemblyState::Stopped,
        shutdown_detail);

    clear_runtime_policy();
    const auto finish_result = lifecycle_->finish_shutdown();
    clear_state();
    diag::clear_crash_context();
    return finish_result;
}

Result<void> SessionRuntime::record_component(std::string_view key,
                                              std::string_view module,
                                              std::string_view component,
                                              core::ModuleAssemblyState state,
                                              bool required,
                                              std::string_view detail) {
    core::LifecycleComponentDescriptor descriptor;
    descriptor.key = std::string(key);
    descriptor.module = std::string(module);
    descriptor.component = std::string(component);
    descriptor.required = required;
    return lifecycle_bridge_.set_component_state(descriptor, state, detail);
}

i64 SessionRuntime::resolved_autosave_interval_seconds() const {
    if (!lifecycle_) {
        return 300;
    }
    return std::max<i64>(1, lifecycle_->config().get_i64("runtime.autosave_interval_seconds", 300));
}

void SessionRuntime::clear_runtime_policy() {
    if (runtime_policy_) {
        runtime_policy_->shutdown();
        runtime_policy_.reset();
    }
}

void SessionRuntime::clear_state() {
    restore_plan_ = {};
    launch_completed_ = false;
    forwarded_to_primary_ = false;
    lifecycle_bridge_.attach(nullptr);
    lifecycle_.reset();
}

} // namespace hola::app
