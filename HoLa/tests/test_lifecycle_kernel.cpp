#include "test_framework.h"

#include "hola/core/file_io.h"
#include "hola/core/lifecycle_bridge.h"
#include "hola/core/lifecycle_kernel.h"
#include "hola/core/path_utils.h"

#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>

namespace {

class ScopedEnvVar {
public:
    ScopedEnvVar(const char* name, std::string value) : name_(name) {
#ifdef HOLA_PLATFORM_WINDOWS
        const char* previous = std::getenv(name);
        if (previous != nullptr) {
            had_previous_ = true;
            previous_value_ = previous;
        }
        _putenv_s(name, value.c_str());
#else
        const char* previous = std::getenv(name);
        if (previous != nullptr) {
            had_previous_ = true;
            previous_value_ = previous;
        }
        setenv(name, value.c_str(), 1);
#endif
    }

    ~ScopedEnvVar() {
#ifdef HOLA_PLATFORM_WINDOWS
        _putenv_s(name_.c_str(), had_previous_ ? previous_value_.c_str() : "");
#else
        if (had_previous_) {
            setenv(name_.c_str(), previous_value_.c_str(), 1);
        } else {
            unsetenv(name_.c_str());
        }
#endif
    }

private:
    std::string name_;
    std::string previous_value_;
    bool had_previous_ = false;
};

std::filesystem::path make_runtime_root(const char* prefix) {
    auto root = std::filesystem::temp_directory_path() /
        (std::string(prefix) + "_" + hola::StableId::generate().to_string());
    std::filesystem::create_directories(root);
    return root;
}

bool write_runtime_config(const std::filesystem::path& runtime_root,
                          std::string_view json_body) {
    std::filesystem::create_directories(runtime_root / "config");
    return hola::io::write_text_file((runtime_root / "config" / "runtime.json").string(),
                                     std::string(json_body)).ok();
}

} // namespace

using namespace hola;
using namespace hola::core;
using namespace hola::io;

TEST(process_supervisor_registers_and_discovers_services) {
    ProcessSupervisor supervisor;

    ServiceDescriptor render;
    render.name = "render";
    render.role = ServiceRole::RenderProcess;
    render.required = true;
    render.restartable = true;
    render.initial_state = ServiceState::Planned;
    ASSERT_TRUE(supervisor.register_service(render).ok());

    ServiceDescriptor audio;
    audio.name = "audio";
    audio.role = ServiceRole::AudioProcess;
    audio.required = false;
    audio.restartable = true;
    audio.initial_state = ServiceState::Disabled;
    ASSERT_TRUE(supervisor.register_service(audio).ok());

    ASSERT_TRUE(supervisor.has_service("render"));
    ASSERT_TRUE(supervisor.has_service("audio"));
    ASSERT_TRUE(!supervisor.has_service("missing"));

    const auto render_record = supervisor.find_service("render");
    ASSERT_TRUE(render_record.has_value());
    ASSERT_EQ(render_record->role, ServiceRole::RenderProcess);
    ASSERT_EQ(render_record->state, ServiceState::Planned);
    ASSERT_TRUE(render_record->required);

    const auto render_services = supervisor.services_for_role(ServiceRole::RenderProcess);
    ASSERT_EQ(render_services.size(), static_cast<size_t>(1));
    ASSERT_EQ(render_services[0].name, "render");

    const auto audio_services = supervisor.services_for_role(ServiceRole::AudioProcess);
    ASSERT_EQ(audio_services.size(), static_cast<size_t>(1));
    ASSERT_EQ(audio_services[0].name, "audio");

    ASSERT_TRUE(!supervisor.find_service("missing").has_value());
    return true;
}

TEST(process_supervisor_rejects_invalid_registration_and_restart_rules) {
    ProcessSupervisor supervisor;

    ServiceDescriptor invalid;
    const auto invalid_result = supervisor.register_service(invalid);
    ASSERT_TRUE(!invalid_result.ok());
    ASSERT_EQ(invalid_result.error().code(), StatusCode::InvalidArgument);

    ServiceDescriptor main;
    main.name = "main";
    main.role = ServiceRole::MainProcess;
    main.required = true;
    main.restartable = false;
    main.initial_state = ServiceState::Starting;
    ASSERT_TRUE(supervisor.register_service(main).ok());

    const auto duplicate_result = supervisor.register_service(main);
    ASSERT_TRUE(!duplicate_result.ok());
    ASSERT_EQ(duplicate_result.error().code(), StatusCode::AlreadyExists);

    const auto restart_result = supervisor.request_restart("main", "manual retry");
    ASSERT_TRUE(!restart_result.ok());
    ASSERT_EQ(restart_result.error().code(), StatusCode::FailedPrecondition);
    return true;
}

TEST(lifecycle_kernel_syncs_service_state_into_session_snapshot) {
    const auto runtime_root = make_runtime_root("hola_lifecycle_services");
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel kernel;
    LaunchRequest request;
    request.application_name = "LifecycleKernelServiceSync";
    ASSERT_TRUE(kernel.begin_launch(request).ok());

    ASSERT_TRUE(kernel.services().has_service("render"));
    const auto initial_render = kernel.services().find_service("render");
    ASSERT_TRUE(initial_render.has_value());
    ASSERT_EQ(initial_render->state, ServiceState::Starting);

    ASSERT_TRUE(kernel.note_service_state("render", ServiceState::Running, "frame graph ready").ok());
    const auto render_running = kernel.services().find_service("render");
    ASSERT_TRUE(render_running.has_value());
    ASSERT_EQ(render_running->state, ServiceState::Running);
    ASSERT_EQ(render_running->detail, "frame graph ready");
    ASSERT_TRUE(render_running->last_heartbeat_at > 0);

    bool found_render = false;
    for (const auto& service : kernel.session().services) {
        if (service.name == "render") {
            ASSERT_EQ(service.state, ServiceState::Running);
            ASSERT_EQ(service.detail, "frame graph ready");
            ASSERT_TRUE(service.last_heartbeat_at > 0);
            found_render = true;
            break;
        }
    }
    ASSERT_TRUE(found_render);

    ASSERT_TRUE(kernel.note_service_heartbeat("render", "heartbeat").ok());
    const auto render_heartbeat = kernel.services().find_service("render");
    ASSERT_TRUE(render_heartbeat.has_value());
    ASSERT_EQ(render_heartbeat->detail, "heartbeat");
    ASSERT_TRUE(render_heartbeat->last_heartbeat_at >= render_running->last_heartbeat_at);

    ASSERT_TRUE(kernel.begin_shutdown(ExitKind::Clean, "tests.shutdown").ok());
    ASSERT_TRUE(kernel.finish_shutdown().ok());

    std::filesystem::remove_all(runtime_root);
    return true;
}

TEST(lifecycle_kernel_publishes_default_service_contracts_for_discovery) {
    const auto runtime_root = make_runtime_root("hola_lifecycle_service_registry");
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel kernel;
    LaunchRequest request;
    request.application_name = "LifecycleKernelServiceDiscovery";
    ASSERT_TRUE(kernel.begin_launch(request).ok());

    ASSERT_TRUE(!kernel.resolve_service("render").has_value());
    ASSERT_EQ(kernel.discover_services_by_contract("hola.runtime.render").size(), static_cast<size_t>(0));

    ASSERT_TRUE(kernel.note_service_state("render", ServiceState::Running, "render ready").ok());
    const auto render = kernel.resolve_service("render");
    ASSERT_TRUE(render.has_value());
    ASSERT_EQ(render->version, (SemanticVersion{1, 0, 0}));
    ASSERT_EQ(render->contract, std::string("hola.runtime.render"));
    ASSERT_EQ(render->endpoint, std::string("service://render"));

    const auto render_contract = kernel.discover_services_by_contract("hola.runtime.render");
    ASSERT_EQ(render_contract.size(), static_cast<size_t>(1));
    ASSERT_EQ(render_contract[0].name, std::string("render"));

    const auto render_capability = kernel.discover_services_by_capability("render");
    ASSERT_EQ(render_capability.size(), static_cast<size_t>(1));
    ASSERT_EQ(render_capability[0].name, std::string("render"));

    ASSERT_TRUE(kernel.note_service_state("render", ServiceState::Failed, "device lost").ok());
    ASSERT_TRUE(!kernel.resolve_service("render").has_value());

    ASSERT_TRUE(kernel.begin_shutdown(ExitKind::Clean, "tests.shutdown").ok());
    ASSERT_TRUE(kernel.finish_shutdown().ok());
    std::filesystem::remove_all(runtime_root);
    return true;
}

TEST(lifecycle_kernel_can_advertise_and_withdraw_custom_services) {
    const auto runtime_root = make_runtime_root("hola_lifecycle_custom_service_registry");
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel kernel;
    LaunchRequest request;
    request.application_name = "LifecycleKernelCustomServices";
    ASSERT_TRUE(kernel.begin_launch(request).ok());

    ServiceRegistration legacy;
    legacy.name = "timeline.discovery";
    legacy.version = SemanticVersion{1, 0, 0};
    legacy.contract = "hola.timeline.discovery";
    legacy.endpoint = "ipc://timeline/discovery/v1";
    legacy.capabilities = {"edit", "timeline"};
    ASSERT_TRUE(kernel.advertise_service(legacy).ok());

    ServiceRegistration modern = legacy;
    modern.version = SemanticVersion{1, 2, 0};
    modern.endpoint = "ipc://timeline/discovery/v2";
    modern.capabilities = {"analysis", "edit", "timeline"};
    ASSERT_TRUE(kernel.advertise_service(modern).ok());

    const auto resolved = kernel.resolve_service("timeline.discovery", SemanticVersion{1, 1, 0});
    ASSERT_TRUE(resolved.has_value());
    ASSERT_EQ(resolved->version, (SemanticVersion{1, 2, 0}));
    ASSERT_EQ(resolved->endpoint, std::string("ipc://timeline/discovery/v2"));

    const auto contract = kernel.discover_services_by_contract(
        "hola.timeline.discovery",
        SemanticVersion{1, 0, 0});
    ASSERT_EQ(contract.size(), static_cast<size_t>(2));
    ASSERT_EQ(contract[0].version, (SemanticVersion{1, 2, 0}));
    ASSERT_EQ(contract[1].version, (SemanticVersion{1, 0, 0}));

    const auto capability = kernel.discover_services_by_capability("edit");
    ASSERT_EQ(capability.size(), static_cast<size_t>(2));

    ASSERT_TRUE(kernel.set_service_availability(
        "timeline.discovery", SemanticVersion{1, 2, 0}, false).ok());
    ASSERT_TRUE(!kernel.resolve_service("timeline.discovery", SemanticVersion{1, 1, 0}).has_value());

    const auto fallback = kernel.resolve_service("timeline.discovery", SemanticVersion{1, 0, 0});
    ASSERT_TRUE(fallback.has_value());
    ASSERT_EQ(fallback->version, (SemanticVersion{1, 0, 0}));

    ASSERT_TRUE(kernel.withdraw_service("timeline.discovery", SemanticVersion{1, 0, 0}).ok());
    ASSERT_TRUE(!kernel.resolve_service("timeline.discovery", SemanticVersion{1, 0, 0}).has_value());

    ASSERT_TRUE(kernel.begin_shutdown(ExitKind::Clean, "tests.shutdown").ok());
    ASSERT_TRUE(kernel.finish_shutdown().ok());
    std::filesystem::remove_all(runtime_root);
    return true;
}

TEST(lifecycle_bridge_can_publish_and_discover_services) {
    const auto runtime_root = make_runtime_root("hola_lifecycle_bridge_services");
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel kernel;
    LaunchRequest request;
    request.application_name = "LifecycleBridgeServices";
    ASSERT_TRUE(kernel.begin_launch(request).ok());

    LifecycleBridge bridge(&kernel);

    ServiceRegistration service;
    service.name = "automation.runner";
    service.version = SemanticVersion{2, 0, 0};
    service.contract = "hola.automation";
    service.endpoint = "ipc://automation/runner";
    service.capabilities = {"jobs", "scripts"};
    ASSERT_TRUE(bridge.advertise_service(service).ok());

    const auto resolved = bridge.resolve_service("automation.runner");
    ASSERT_TRUE(resolved.ok());
    ASSERT_TRUE(resolved.value().has_value());
    ASSERT_EQ(resolved.value()->contract, std::string("hola.automation"));

    const auto contract = bridge.discover_services_by_contract("hola.automation");
    ASSERT_TRUE(contract.ok());
    ASSERT_EQ(contract.value().size(), static_cast<size_t>(1));
    ASSERT_EQ(contract.value()[0].name, std::string("automation.runner"));

    const auto capability = bridge.discover_services_by_capability("jobs");
    ASSERT_TRUE(capability.ok());
    ASSERT_EQ(capability.value().size(), static_cast<size_t>(1));
    ASSERT_EQ(capability.value()[0].endpoint, std::string("ipc://automation/runner"));

    ASSERT_TRUE(bridge.set_service_availability(
        "automation.runner", SemanticVersion{2, 0, 0}, false).ok());
    const auto hidden = bridge.resolve_service("automation.runner");
    ASSERT_TRUE(hidden.ok());
    ASSERT_TRUE(!hidden.value().has_value());

    ASSERT_TRUE(bridge.withdraw_service("automation.runner", SemanticVersion{2, 0, 0}).ok());
    const auto missing = bridge.resolve_service("automation.runner");
    ASSERT_TRUE(missing.ok());
    ASSERT_TRUE(!missing.value().has_value());

    ASSERT_TRUE(kernel.begin_shutdown(ExitKind::Clean, "tests.shutdown").ok());
    ASSERT_TRUE(kernel.finish_shutdown().ok());
    std::filesystem::remove_all(runtime_root);
    return true;
}

TEST(lifecycle_kernel_persists_service_registry_snapshot_for_diagnostics) {
    const auto runtime_root = make_runtime_root("hola_lifecycle_service_registry_snapshot");
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel kernel;
    LaunchRequest request;
    request.application_name = "LifecycleServiceRegistrySnapshot";
    ASSERT_TRUE(kernel.begin_launch(request).ok());

    ServiceRegistration service;
    service.name = "diag.health";
    service.version = SemanticVersion{1, 5, 0};
    service.contract = "hola.diag.health";
    service.endpoint = "ipc://diag/health";
    service.capabilities = {"health", "report"};
    ASSERT_TRUE(kernel.advertise_service(service).ok());
    ASSERT_TRUE(kernel.finish_launch().ok());

    const auto snapshot_path = runtime_root / "state" / "service_registry.json";
    ASSERT_TRUE(std::filesystem::exists(snapshot_path));

    const auto snapshot = io::read_text_file(snapshot_path.string());
    ASSERT_TRUE(snapshot.ok());
    ASSERT_TRUE(snapshot.value().find("\"schema_version\":1") != std::string::npos);
    ASSERT_TRUE(snapshot.value().find("\"diag.health\"") != std::string::npos);
    ASSERT_TRUE(snapshot.value().find("\"version\":\"1.5.0\"") != std::string::npos);
    ASSERT_TRUE(snapshot.value().find("\"hola.diag.health\"") != std::string::npos);

    ASSERT_TRUE(kernel.begin_shutdown(ExitKind::Clean, "tests.shutdown").ok());
    ASSERT_TRUE(kernel.finish_shutdown().ok());
    std::filesystem::remove_all(runtime_root);
    return true;
}

TEST(lifecycle_kernel_persists_workspace_entries_and_facts) {
    const auto runtime_root = make_runtime_root("hola_lifecycle_persist");
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel kernel;
    LaunchRequest request;
    request.application_name = "LifecycleKernelTest";

    ASSERT_TRUE(kernel.begin_launch(request).ok());

    const auto project_id = StableId::generate();
    const auto project_path = (runtime_root / "projects" / "workspace_state.hola").string();
    kernel.bind_project(project_id, "Workspace State", project_path, true);
    kernel.set_session_fact("runtime.policy.summary", "contexts=4");

    SessionWorkspaceEntry workspace_entry;
    workspace_entry.binding_key = "app.project";
    workspace_entry.entry_id = project_id;
    workspace_entry.module = "app";
    workspace_entry.surface = "hola.workbench";
    workspace_entry.kind = "project";
    workspace_entry.display_name = "Workspace State";
    workspace_entry.primary_path = project_path;
    workspace_entry.recovery_path = kernel.session().project.autosave_path;
    workspace_entry.modified = true;
    workspace_entry.restore_on_launch = true;
    workspace_entry.metadata_json = "{\"origin\":\"test\"}";
    ASSERT_TRUE(kernel.upsert_workspace_entry(std::move(workspace_entry)).ok());

    ASSERT_EQ(static_cast<i32>(kernel.session().workspace_entries.size()), 1);
    ASSERT_EQ(kernel.session_fact("runtime.policy.summary"), "contexts=4");

    ASSERT_TRUE(kernel.finish_launch().ok());
    ASSERT_TRUE(kernel.begin_shutdown(ExitKind::Clean, "tests.shutdown").ok());
    ASSERT_TRUE(kernel.finish_shutdown().ok());

    const auto session_state_path = runtime_root / "state" / "session_state.json";
    ASSERT_TRUE(std::filesystem::exists(session_state_path));

    const auto session_state = io::read_text_file(session_state_path.string());
    ASSERT_TRUE(session_state.ok());
    ASSERT_TRUE(session_state.value().find("\"workspace_entries\"") != std::string::npos);
    ASSERT_TRUE(session_state.value().find("\"facts\"") != std::string::npos);
    ASSERT_TRUE(session_state.value().find("runtime.policy.summary") != std::string::npos);
    ASSERT_TRUE(session_state.value().find("Workspace State") != std::string::npos);

    std::filesystem::remove_all(runtime_root);
    return true;
}

TEST(lifecycle_kernel_restore_plan_prefers_recovery_autosave) {
    const auto runtime_root = make_runtime_root("hola_lifecycle_recovery");
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto project_path = runtime_root / "projects" / "recover_me.hola";
    std::filesystem::create_directories(project_path.parent_path());
    ASSERT_TRUE(io::write_text_file(project_path.string(), "{}").ok());

    std::string autosave_path;
    {
        LifecycleKernel first;
        LaunchRequest request;
        request.application_name = "LifecycleKernelRecoverySource";

        ASSERT_TRUE(first.begin_launch(request).ok());

        const auto project_id = StableId::generate();
        first.bind_project(project_id, "Recover Me", project_path.string(), true);
        autosave_path = first.session().project.autosave_path;
        ASSERT_TRUE(io::write_text_file(autosave_path, "{\"autosave\":true}").ok());

        SessionWorkspaceEntry workspace_entry;
        workspace_entry.binding_key = "app.project";
        workspace_entry.entry_id = project_id;
        workspace_entry.module = "app";
        workspace_entry.surface = "hola.workbench";
        workspace_entry.kind = "project";
        workspace_entry.display_name = "Recover Me";
        workspace_entry.primary_path = project_path.string();
        workspace_entry.recovery_path = autosave_path;
        workspace_entry.modified = true;
        workspace_entry.restore_on_launch = true;
        ASSERT_TRUE(first.upsert_workspace_entry(std::move(workspace_entry)).ok());

        ASSERT_TRUE(first.finish_launch().ok());
        ASSERT_TRUE(std::filesystem::exists(runtime_root / "state" / "running_session.json"));
    }

    LifecycleKernel second;
    LaunchRequest request;
    request.application_name = "LifecycleKernelRecoveryTarget";
    ASSERT_TRUE(second.begin_launch(request).ok());

    ASSERT_TRUE(second.previous_session_was_unclean());
    ASSERT_EQ(static_cast<i32>(second.recovery().restore_entries.size()), 1);

    const auto restore_plan = second.build_restore_plan();
    ASSERT_TRUE(restore_plan.previous_session_unclean);
    ASSERT_TRUE(restore_plan.use_recovery);
    ASSERT_EQ(restore_plan.startup_path, path::normalize(autosave_path));
    ASSERT_EQ(restore_plan.fallback_path, path::normalize(project_path.string()));
    ASSERT_EQ(static_cast<i32>(restore_plan.workspace_entries.size()), 1);
    ASSERT_EQ(restore_plan.workspace_entries[0].binding_key, "app.project");
    ASSERT_EQ(second.suggest_recovery_project_path(), path::normalize(autosave_path));
    ASSERT_EQ(second.suggest_restore_project_path(), path::normalize(project_path.string()));

    ASSERT_TRUE(second.begin_shutdown(ExitKind::Clean, "tests.shutdown").ok());
    ASSERT_TRUE(second.finish_shutdown().ok());

    std::filesystem::remove_all(runtime_root);
    return true;
}

TEST(lifecycle_kernel_runtime_config_can_disable_restore_defaults) {
    const auto runtime_root = make_runtime_root("hola_lifecycle_restore_config");
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto project_path = runtime_root / "projects" / "restore_disabled.hola";
    std::filesystem::create_directories(project_path.parent_path());
    ASSERT_TRUE(io::write_text_file(project_path.string(), "{}").ok());

    {
        LifecycleKernel first;
        LaunchRequest request;
        request.application_name = "LifecycleKernelRestoreSeed";

        ASSERT_TRUE(first.begin_launch(request).ok());
        first.bind_project(StableId::generate(), "Restore Disabled", project_path.string(), false);
        ASSERT_TRUE(first.finish_launch().ok());
        ASSERT_TRUE(first.begin_shutdown(ExitKind::Clean, "tests.shutdown").ok());
        ASSERT_TRUE(first.finish_shutdown().ok());
    }

    ASSERT_TRUE(write_runtime_config(runtime_root, "{\"runtime.restore_previous_session\":false}"));

    LifecycleKernel second;
    LaunchRequest request;
    request.application_name = "LifecycleKernelRestoreDisabled";
    ASSERT_TRUE(second.begin_launch(request).ok());

    const auto restore_plan = second.build_restore_plan();
    ASSERT_TRUE(restore_plan.startup_path.empty());
    ASSERT_TRUE(!restore_plan.use_recovery);
    ASSERT_TRUE(second.suggest_restore_project_path().empty());
    ASSERT_EQ(second.session_fact("launch.restore_previous_session"), "false");

    ASSERT_TRUE(second.begin_shutdown(ExitKind::Clean, "tests.shutdown").ok());
    ASSERT_TRUE(second.finish_shutdown().ok());

    std::filesystem::remove_all(runtime_root);
    return true;
}

TEST(lifecycle_kernel_explicit_restore_override_beats_runtime_config) {
    const auto runtime_root = make_runtime_root("hola_lifecycle_restore_override");
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto project_path = runtime_root / "projects" / "restore_override.hola";
    std::filesystem::create_directories(project_path.parent_path());
    ASSERT_TRUE(io::write_text_file(project_path.string(), "{}").ok());

    {
        LifecycleKernel first;
        LaunchRequest request;
        request.application_name = "LifecycleKernelOverrideSeed";

        ASSERT_TRUE(first.begin_launch(request).ok());
        first.bind_project(StableId::generate(), "Restore Override", project_path.string(), false);
        ASSERT_TRUE(first.finish_launch().ok());
        ASSERT_TRUE(first.begin_shutdown(ExitKind::Clean, "tests.shutdown").ok());
        ASSERT_TRUE(first.finish_shutdown().ok());
    }

    ASSERT_TRUE(write_runtime_config(runtime_root, "{\"runtime.restore_previous_session\":false}"));

    LifecycleKernel second;
    LaunchRequest request;
    request.application_name = "LifecycleKernelOverrideTarget";
    request.restore_previous_session = true;
    request.restore_previous_session_overridden = true;
    ASSERT_TRUE(second.begin_launch(request).ok());

    const auto restore_plan = second.build_restore_plan();
    ASSERT_EQ(restore_plan.startup_path, path::normalize(project_path.string()));
    ASSERT_TRUE(!restore_plan.use_recovery);
    ASSERT_EQ(second.suggest_restore_project_path(), path::normalize(project_path.string()));
    ASSERT_EQ(second.session_fact("launch.restore_previous_session"), "true");

    ASSERT_TRUE(second.begin_shutdown(ExitKind::Clean, "tests.shutdown").ok());
    ASSERT_TRUE(second.finish_shutdown().ok());

    std::filesystem::remove_all(runtime_root);
    return true;
}

TEST(lifecycle_kernel_session_snapshot_roundtrip_public_api) {
    SessionSnapshot session;
    session.session_id = StableId::generate();
    session.schema_version = 3;
    session.launch_started_at = 101;
    session.last_activity_at = 202;
    session.last_exit = ExitKind::Restart;
    session.last_action = "tests.roundtrip";
    session.active_surface = "hola.workbench";
    session.playhead = Rational(240, 24);
    session.was_playing = true;
    session.project.project_id = StableId::generate();
    session.project.name = "Roundtrip Project";
    session.project.project_path = "F:/projects/roundtrip.hola";
    session.project.autosave_path = "F:/projects/roundtrip.autosave.hola";
    session.project.modified = true;
    session.project.last_saved_at = 303;
    session.project.last_autosave_at = 404;
    session.recent_projects = {"F:/projects/a.hola", "F:/projects/b.hola"};

    SessionWorkspaceEntry entry;
    entry.entry_id = StableId::generate();
    entry.binding_key = "app.project";
    entry.module = "app";
    entry.surface = "hola.workbench";
    entry.kind = "project";
    entry.display_name = "Roundtrip Project";
    entry.primary_path = session.project.project_path;
    entry.recovery_path = session.project.autosave_path;
    entry.modified = true;
    entry.restore_on_launch = true;
    entry.last_touched_at = 505;
    entry.metadata_json = "{\"origin\":\"test\"}";
    session.workspace_entries.push_back(entry);

    session.facts.push_back({"runtime.policy.summary", "contexts=2", 606});
    session.services.push_back({"render", ServiceRole::RenderProcess, ServiceState::Running,
                                true, true, 1, 707, "steady"});
    session.module_records.push_back({"module.render", "render", "device_backend",
                                      ModuleAssemblyState::Ready, true, 808, "healthy"});
    session.boot_records.push_back({BootStage::Graphics, 11, 22, true, "booted"});

    const auto serialized = serialize_session_snapshot(session);
    ASSERT_TRUE(serialized.ok());
    ASSERT_TRUE(serialized.value().find("\"workspace_entries\"") != std::string::npos);
    ASSERT_TRUE(serialized.value().find("\"facts\"") != std::string::npos);

    const auto restored = deserialize_session_snapshot(serialized.value());
    ASSERT_TRUE(restored.ok());
    ASSERT_EQ(restored.value().session_id, session.session_id);
    ASSERT_EQ(restored.value().schema_version, session.schema_version);
    ASSERT_EQ(restored.value().last_exit, session.last_exit);
    ASSERT_EQ(restored.value().active_surface, session.active_surface);
    ASSERT_EQ(restored.value().playhead.num(), session.playhead.num());
    ASSERT_EQ(restored.value().playhead.den(), session.playhead.den());
    ASSERT_TRUE(restored.value().was_playing);
    ASSERT_EQ(restored.value().project.project_id, session.project.project_id);
    ASSERT_EQ(restored.value().project.project_path, session.project.project_path);
    ASSERT_EQ(static_cast<i32>(restored.value().workspace_entries.size()), 1);
    ASSERT_EQ(restored.value().workspace_entries[0].binding_key, "app.project");
    ASSERT_EQ(static_cast<i32>(restored.value().facts.size()), 1);
    ASSERT_EQ(restored.value().facts[0].key, "runtime.policy.summary");
    ASSERT_EQ(static_cast<i32>(restored.value().services.size()), 1);
    ASSERT_EQ(restored.value().services[0].name, "render");
    ASSERT_EQ(static_cast<i32>(restored.value().module_records.size()), 1);
    ASSERT_EQ(restored.value().module_records[0].key, "module.render");
    ASSERT_EQ(static_cast<i32>(restored.value().boot_records.size()), 1);
    ASSERT_EQ(restored.value().boot_records[0].detail, "booted");
    return true;
}

TEST(lifecycle_kernel_session_snapshot_public_api_rejects_bad_inputs) {
    SessionSnapshot invalid_session;
    invalid_session.session_id = StableId::generate();
    invalid_session.schema_version = 0;

    const auto serialize_result = serialize_session_snapshot(invalid_session);
    ASSERT_TRUE(!serialize_result.ok());
    ASSERT_EQ(serialize_result.error().code(), StatusCode::InvalidArgument);

    const auto deserialize_result =
        deserialize_session_snapshot(R"({"schema_version":0,"session_id":"not-a-valid-id"})");
    ASSERT_TRUE(!deserialize_result.ok());
    ASSERT_EQ(deserialize_result.error().code(), StatusCode::ParseError);

    SessionSnapshot future_session;
    future_session.session_id = StableId::generate();
    future_session.schema_version = 99;
    const auto future_serialize_result = serialize_session_snapshot(future_session);
    ASSERT_TRUE(!future_serialize_result.ok());
    ASSERT_EQ(future_serialize_result.error().code(), StatusCode::InvalidArgument);

    const auto future_deserialize_result =
        deserialize_session_snapshot(R"({"schema_version":99,"session_id":"11111111-1111-1111-1111-111111111111"})");
    ASSERT_TRUE(!future_deserialize_result.ok());
    ASSERT_EQ(future_deserialize_result.error().code(), StatusCode::ParseError);
    return true;
}

TEST(lifecycle_kernel_session_snapshot_drops_invalid_workspace_entries) {
    const auto restored = deserialize_session_snapshot(R"({
        "schema_version":3,
        "session_id":"11111111-1111-1111-1111-111111111111",
        "workspace_entries":[
            {
                "entry_id":"bad-id",
                "binding_key":"broken.entry",
                "module":"app",
                "surface":"hola.workbench",
                "kind":"project",
                "primary_path":"broken.hola",
                "restore_on_launch":true
            },
            {
                "entry_id":"22222222-2222-2222-2222-222222222222",
                "binding_key":"app.project",
                "module":"app",
                "surface":"hola.workbench",
                "kind":"project",
                "primary_path":"valid.hola",
                "restore_on_launch":true
            }
        ]
    })");

    ASSERT_TRUE(restored.ok());
    ASSERT_EQ(static_cast<i32>(restored.value().workspace_entries.size()), 1);
    ASSERT_EQ(restored.value().workspace_entries[0].binding_key, "app.project");
    ASSERT_EQ(restored.value().workspace_entries[0].primary_path, "valid.hola");
    return true;
}

TEST(lifecycle_kernel_ignores_unsupported_session_snapshot_on_launch) {
    const auto runtime_root = make_runtime_root("hola_lifecycle_bad_schema");
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto project_path = runtime_root / "projects" / "unsupported_schema.hola";
    std::filesystem::create_directories(project_path.parent_path());
    ASSERT_TRUE(io::write_text_file(project_path.string(), "{}").ok());

    std::filesystem::create_directories(runtime_root / "state");
    const std::string session_json =
        std::string(R"({
            "schema_version":99,
            "session_id":"33333333-3333-3333-3333-333333333333",
            "project":{"project_path":")") +
        project_path.string() +
        std::string(R"("},
            "workspace_entries":[
                {
                    "entry_id":"44444444-4444-4444-4444-444444444444",
                    "binding_key":"app.project",
                    "module":"app",
                    "surface":"hola.workbench",
                    "kind":"project",
                    "primary_path":")") +
        project_path.string() +
        std::string(R"(",
                    "restore_on_launch":true
                }
            ]
        })");
    ASSERT_TRUE(io::write_text_file(
        (runtime_root / "state" / "session_state.json").string(),
        session_json).ok());

    LifecycleKernel kernel;
    LaunchRequest request;
    request.application_name = "LifecycleKernelBadSchema";
    ASSERT_TRUE(kernel.begin_launch(request).ok());

    ASSERT_TRUE(kernel.suggest_restore_project_path().empty());
    ASSERT_EQ(static_cast<i32>(kernel.recovery().restore_entries.size()), 0);

    ASSERT_TRUE(kernel.begin_shutdown(ExitKind::Clean, "tests.shutdown").ok());
    ASSERT_TRUE(kernel.finish_shutdown().ok());

    std::filesystem::remove_all(runtime_root);
    return true;
}
