#include "hola/core/lifecycle_kernel.h"

#include "hola/core/file_io.h"
#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/core/logger.h"
#include "hola/core/path_utils.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <thread>

#ifdef HOLA_PLATFORM_WINDOWS
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <debugapi.h>
#include <processthreadsapi.h>
#else
#include <unistd.h>
#endif

namespace hola::core {

namespace {

constexpr std::string_view kLifecycleDomain = "lifecycle";
constexpr std::string_view kSessionFileName = "session_state.json";
constexpr std::string_view kRunningMarkerName = "running_session.json";
constexpr std::string_view kServiceRegistrySnapshotName = "service_registry.json";
constexpr std::string_view kUserConfigName = "runtime.json";
constexpr std::string_view kLaunchRequestDirectoryName = "launch_requests";
constexpr std::string_view kLaunchAckDirectoryName = "launch_acks";
constexpr i64 kLaunchAckWaitMs = 1500;
constexpr i64 kLaunchRequestExpiryMs = 5 * 60 * 1000;
constexpr i64 kCurrentSessionSchemaVersion = 3;
constexpr std::string_view kPendingForwardedActivationFactPrefix =
    "launch.forwarded.pending_activation.";
constexpr std::string_view kWorkspaceActiveNotebookBindingFact =
    "workspace.context.active.notebook_binding_key";
constexpr std::string_view kWorkspaceActiveNotebookPanelHostFact =
    "workspace.context.active.notebook_panel_host";
constexpr std::string_view kWorkspaceActiveEditorBindingFact =
    "workspace.context.active.editor_binding_key";
constexpr std::string_view kWorkspaceActiveEditorPanelHostFact =
    "workspace.context.active.editor_panel_host";
constexpr std::string_view kWorkspaceActiveAnimationBindingFact =
    "workspace.context.active.animation_binding_key";
constexpr std::string_view kWorkspaceActiveAnimationPanelHostFact =
    "workspace.context.active.animation_panel_host";

i64 now_ms() {
    const auto now = std::chrono::system_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
}

std::string read_env(std::string_view name) {
    if (name.empty()) {
        return {};
    }
    if (const char* value = std::getenv(std::string(name).c_str())) {
        return value;
    }
    return {};
}

std::string sanitize_component(std::string_view input) {
    std::string result;
    result.reserve(input.size());
    for (char ch : input) {
        const bool safe =
            (ch >= 'a' && ch <= 'z') ||
            (ch >= 'A' && ch <= 'Z') ||
            (ch >= '0' && ch <= '9') ||
            ch == '-' || ch == '_' || ch == '.';
        result.push_back(safe ? ch : '_');
    }
    if (result.empty()) {
        result = "untitled";
    }
    return result;
}

u64 hash_string(std::string_view text) {
    constexpr u64 kOffset = 14695981039346656037ull;
    constexpr u64 kPrime = 1099511628211ull;
    u64 value = kOffset;
    for (const char ch : text) {
        value ^= static_cast<unsigned char>(ch);
        value *= kPrime;
    }
    return value;
}

std::string hex_u64(u64 value) {
    constexpr char kDigits[] = "0123456789abcdef";
    std::string text(16, '0');
    for (int i = 15; i >= 0; --i) {
        text[static_cast<size_t>(i)] = kDigits[value & 0xfu];
        value >>= 4u;
    }
    return text;
}

bool should_carry_forward_session_fact(std::string_view key) {
    return key == kWorkspaceActiveNotebookBindingFact ||
           key == kWorkspaceActiveNotebookPanelHostFact ||
           key == kWorkspaceActiveEditorBindingFact ||
           key == kWorkspaceActiveEditorPanelHostFact ||
           key == kWorkspaceActiveAnimationBindingFact ||
           key == kWorkspaceActiveAnimationPanelHostFact ||
           key.starts_with(kPendingForwardedActivationFactPrefix);
}

void upsert_session_fact(SessionSnapshot& session, const SessionFact& fact) {
    auto it = std::find_if(session.facts.begin(),
                           session.facts.end(),
                           [&](const SessionFact& candidate) {
                               return candidate.key == fact.key;
                           });
    if (it != session.facts.end()) {
        *it = fact;
        return;
    }
    session.facts.push_back(fact);
}

std::vector<SessionFact> collect_recovery_session_facts(const SessionSnapshot& source) {
    std::vector<SessionFact> carried_facts;
    for (const auto& fact : source.facts) {
        if (!should_carry_forward_session_fact(fact.key)) {
            continue;
        }
        carried_facts.push_back(fact);
    }
    return carried_facts;
}

void publish_environment_facts(LifecycleKernel& lifecycle,
                               const EnvironmentSnapshot& environment) {
    lifecycle.set_session_fact("environment.launch_timestamp",
                               std::to_string(environment.launch_timestamp));
    lifecycle.set_session_fact("environment.process_id",
                               std::to_string(environment.process_id));
    lifecycle.set_session_fact("environment.os_name", environment.os_name);
    lifecycle.set_session_fact("environment.user_name", environment.user_name);
    lifecycle.set_session_fact("environment.host_name", environment.host_name);
    lifecycle.set_session_fact("environment.cpu_count",
                               std::to_string(environment.cpu_count));
    lifecycle.set_session_fact("environment.executable_path",
                               environment.executable_path);
    lifecycle.set_session_fact("environment.working_dir", environment.working_dir);
    lifecycle.set_session_fact("environment.portable_mode",
                               environment.portable_mode ? "true" : "false");
    lifecycle.set_session_fact("environment.debugger_attached",
                               environment.debugger_attached ? "true" : "false");
    lifecycle.set_session_fact("environment.command_line_count",
                               std::to_string(environment.command_line.size()));
}

void publish_runtime_path_facts(LifecycleKernel& lifecycle,
                                const RuntimePaths& paths) {
    lifecycle.set_session_fact("runtime.paths.executable_path",
                               paths.executable_path);
    lifecycle.set_session_fact("runtime.paths.executable_dir",
                               paths.executable_dir);
    lifecycle.set_session_fact("runtime.paths.working_dir",
                               paths.working_dir);
    lifecycle.set_session_fact("runtime.paths.runtime_root",
                               paths.runtime_root);
    lifecycle.set_session_fact("runtime.paths.config_dir",
                               paths.config_dir);
    lifecycle.set_session_fact("runtime.paths.state_dir",
                               paths.state_dir);
    lifecycle.set_session_fact("runtime.paths.cache_dir",
                               paths.cache_dir);
    lifecycle.set_session_fact("runtime.paths.recovery_dir",
                               paths.recovery_dir);
    lifecycle.set_session_fact("runtime.paths.crash_dir",
                               paths.crash_dir);
}

std::string join_csv_values(const std::vector<std::string>& values) {
    if (values.empty()) {
        return {};
    }

    std::string joined;
    for (size_t index = 0; index < values.size(); ++index) {
        if (index > 0) {
            joined += ',';
        }
        joined += values[index];
    }
    return joined;
}

Result<std::vector<ServiceRegistration>> load_service_registry_snapshot_entries(
    std::string_view snapshot_path) {
    const auto json = io::read_text_file(snapshot_path);
    HOLA_TRY(json);

    ServiceRegistry registry;
    HOLA_TRY(registry.load_snapshot(json.value()));
    return registry.enumerate();
}

struct ServiceRegistryRehydrateReport {
    size_t rehydrated_count = 0;
    size_t replaced_existing_count = 0;
    size_t skipped_existing_count = 0;
    size_t failed_count = 0;
    std::string first_error;
};

void note_service_registry_rehydrate_failure(ServiceRegistryRehydrateReport& report,
                                             const std::string& service_name,
                                             const Status& status) {
    ++report.failed_count;
    if (report.first_error.empty()) {
        report.first_error = status.to_string();
    }
    HOLA_WARN("LifecycleKernel: recovered service registry entry '%s' could not be rehydrated: %s",
              service_name.c_str(),
              status.to_string().c_str());
}

ServiceRegistryRehydrateReport rehydrate_recovered_service_registry(
    ServiceRegistry& service_registry,
    const RecoveryState& recovery) {
    ServiceRegistryRehydrateReport report;

    for (const auto& registration : recovery.service_registrations) {
        ServiceRegistration recovered_registration = registration;
        recovered_registration.available = false;

        const auto existing =
            service_registry.find_exact(registration.name, registration.version);
        if (existing.has_value()) {
            if (existing->available) {
                ++report.skipped_existing_count;
                continue;
            }

            const auto remove_result =
                service_registry.unregister_service(registration.name, registration.version);
            if (!remove_result.ok()) {
                note_service_registry_rehydrate_failure(report,
                                                        registration.name,
                                                        remove_result);
                continue;
            }

            const auto replace_result =
                service_registry.register_service(std::move(recovered_registration));
            if (!replace_result.ok()) {
                const auto restore_result = service_registry.register_service(*existing);
                if (!restore_result.ok()) {
                    HOLA_WARN(
                        "LifecycleKernel: failed to restore previous service registry entry '%s' "
                        "after rehydrate rollback: %s",
                        registration.name.c_str(),
                        restore_result.to_string().c_str());
                }
                note_service_registry_rehydrate_failure(report,
                                                        registration.name,
                                                        replace_result);
                continue;
            }

            ++report.replaced_existing_count;
            continue;
        }

        const auto result = service_registry.register_service(std::move(recovered_registration));
        if (!result.ok()) {
            note_service_registry_rehydrate_failure(report, registration.name, result);
            continue;
        }

        ++report.rehydrated_count;
    }

    return report;
}

void publish_recovered_service_registry_facts(LifecycleKernel& lifecycle) {
    const RecoveryState& recovery = lifecycle.recovery();
    lifecycle.set_session_fact("recovery.service_registry.entry_count",
                               std::to_string(recovery.service_registrations.size()));

    size_t available_count = 0;
    for (const auto& registration : recovery.service_registrations) {
        if (registration.available) {
            ++available_count;
        }
    }
    lifecycle.set_session_fact("recovery.service_registry.available_count",
                               std::to_string(available_count));

    if (!recovery.service_registry_snapshot_path.empty()) {
        lifecycle.set_session_fact("recovery.service_registry.snapshot_path",
                                   recovery.service_registry_snapshot_path);
    }
    if (!recovery.service_registry_load_error.empty()) {
        lifecycle.set_session_fact("recovery.service_registry.load_error",
                                   recovery.service_registry_load_error);
    }

    for (size_t registration_index = 0;
         registration_index < recovery.service_registrations.size();
         ++registration_index) {
        const auto& registration = recovery.service_registrations[registration_index];
        const std::string prefix =
            "recovery.service_registry.entries." + std::to_string(registration_index);
        lifecycle.set_session_fact(prefix + ".name", registration.name);
        lifecycle.set_session_fact(prefix + ".version", registration.version.to_string());
        lifecycle.set_session_fact(prefix + ".contract", registration.contract);
        lifecycle.set_session_fact(prefix + ".endpoint", registration.endpoint);
        lifecycle.set_session_fact(prefix + ".available",
                                   registration.available ? "true" : "false");
        lifecycle.set_session_fact(prefix + ".capability_count",
                                   std::to_string(registration.capabilities.size()));
        lifecycle.set_session_fact(prefix + ".capabilities_csv",
                                   join_csv_values(registration.capabilities));
        for (size_t capability_index = 0;
             capability_index < registration.capabilities.size();
             ++capability_index) {
            lifecycle.set_session_fact(
                prefix + ".capabilities." + std::to_string(capability_index),
                registration.capabilities[capability_index]);
        }
    }
}

std::string detect_executable_path() {
#ifdef HOLA_PLATFORM_WINDOWS
    char buffer[MAX_PATH];
    const DWORD length = GetModuleFileNameA(nullptr, buffer, MAX_PATH);
    if (length > 0 && length < MAX_PATH) {
        return path::normalize(std::string(buffer, buffer + length));
    }
    return {};
#else
    char buffer[4096];
    const ssize_t length = ::readlink("/proc/self/exe", buffer, sizeof(buffer));
    if (length > 0) {
        return path::normalize(std::string(buffer, buffer + length));
    }
    return {};
#endif
}

std::string detect_current_directory() {
    std::error_code ec;
    const auto current = std::filesystem::current_path(ec);
    if (ec) {
        return {};
    }
    return path::normalize(current.string());
}

std::string detect_user_name() {
#ifdef HOLA_PLATFORM_WINDOWS
    char buffer[256];
    DWORD size = static_cast<DWORD>(sizeof(buffer));
    if (GetUserNameA(buffer, &size) != 0 && size > 0) {
        return std::string(buffer, buffer + size - 1);
    }
#endif
    std::string user = read_env("USERNAME");
    if (!user.empty()) {
        return user;
    }
    user = read_env("USER");
    if (!user.empty()) {
        return user;
    }
    return "unknown";
}

std::string detect_host_name() {
#ifdef HOLA_PLATFORM_WINDOWS
    char buffer[MAX_COMPUTERNAME_LENGTH + 1];
    DWORD size = static_cast<DWORD>(sizeof(buffer));
    if (GetComputerNameA(buffer, &size) != 0 && size > 0) {
        return std::string(buffer, buffer + size);
    }
#endif
    std::string host = read_env("COMPUTERNAME");
    if (!host.empty()) {
        return host;
    }
    host = read_env("HOSTNAME");
    if (!host.empty()) {
        return host;
    }
    return "unknown";
}

std::string detect_os_name() {
#ifdef HOLA_PLATFORM_WINDOWS
    return "Windows";
#elif defined(HOLA_PLATFORM_MACOS)
    return "macOS";
#elif defined(HOLA_PLATFORM_LINUX)
    return "Linux";
#else
    return "Unknown";
#endif
}

bool is_debugger_attached() {
#ifdef HOLA_PLATFORM_WINDOWS
    return IsDebuggerPresent() != 0;
#else
    return false;
#endif
}

i64 current_process_id() {
#ifdef HOLA_PLATFORM_WINDOWS
    return static_cast<i64>(GetCurrentProcessId());
#else
    return static_cast<i64>(::getpid());
#endif
}

const char* boot_stage_name(BootStage stage) {
    switch (stage) {
        case BootStage::Idle: return "idle";
        case BootStage::Paths: return "paths";
        case BootStage::Environment: return "environment";
        case BootStage::Config: return "config";
        case BootStage::Recovery: return "recovery";
        case BootStage::Services: return "services";
        case BootStage::Graphics: return "graphics";
        case BootStage::WindowSystem: return "window_system";
        case BootStage::SessionRestore: return "session_restore";
        case BootStage::Running: return "running";
        case BootStage::Shutdown: return "shutdown";
        default: return "unknown";
    }
}

const char* exit_kind_name(ExitKind kind) {
    switch (kind) {
        case ExitKind::Unknown: return "unknown";
        case ExitKind::Clean: return "clean";
        case ExitKind::Crash: return "crash";
        case ExitKind::Forced: return "forced";
        case ExitKind::Restart: return "restart";
        default: return "unknown";
    }
}

const char* launch_disposition_name(LaunchDisposition disposition) {
    switch (disposition) {
        case LaunchDisposition::Primary: return "primary";
        case LaunchDisposition::ForwardedToPrimary: return "forwarded_to_primary";
        default: return "unknown";
    }
}

const char* service_role_name(ServiceRole role) {
    switch (role) {
        case ServiceRole::MainProcess: return "main";
        case ServiceRole::RenderProcess: return "render";
        case ServiceRole::AudioProcess: return "audio";
        case ServiceRole::CodecProcess: return "codec";
        case ServiceRole::AiProcess: return "ai";
        case ServiceRole::CollaborationProcess: return "collaboration";
        default: return "unknown";
    }
}

std::string service_contract_for_role(ServiceRole role) {
    switch (role) {
        case ServiceRole::MainProcess:
            return "hola.runtime.main";
        case ServiceRole::RenderProcess:
            return "hola.runtime.render";
        case ServiceRole::AudioProcess:
            return "hola.runtime.audio";
        case ServiceRole::CodecProcess:
            return "hola.runtime.codec";
        case ServiceRole::AiProcess:
            return "hola.runtime.ai";
        case ServiceRole::CollaborationProcess:
            return "hola.runtime.collaboration";
        default:
            return "hola.runtime.unknown";
    }
}

std::vector<std::string> service_capabilities_for_role(ServiceRole role) {
    switch (role) {
        case ServiceRole::MainProcess:
            return {"lifecycle", "session"};
        case ServiceRole::RenderProcess:
            return {"frame_graph", "render"};
        case ServiceRole::AudioProcess:
            return {"audio", "mix"};
        case ServiceRole::CodecProcess:
            return {"decode", "encode"};
        case ServiceRole::AiProcess:
            return {"analysis", "infer"};
        case ServiceRole::CollaborationProcess:
            return {"presence", "sync"};
        default:
            return {"runtime"};
    }
}

const char* service_state_name(ServiceState state) {
    switch (state) {
        case ServiceState::Planned: return "planned";
        case ServiceState::Starting: return "starting";
        case ServiceState::Running: return "running";
        case ServiceState::Degraded: return "degraded";
        case ServiceState::Failed: return "failed";
        case ServiceState::Stopped: return "stopped";
        case ServiceState::Disabled: return "disabled";
        default: return "unknown";
    }
}

bool service_state_is_discoverable(ServiceState state) {
    return state == ServiceState::Running || state == ServiceState::Degraded;
}

SemanticVersion default_service_version() {
    return SemanticVersion{1, 0, 0};
}

ServiceRegistration default_service_registration(const ServiceDescriptor& descriptor) {
    ServiceRegistration registration;
    registration.name = descriptor.name;
    registration.version = default_service_version();
    registration.contract = service_contract_for_role(descriptor.role);
    registration.endpoint = "service://" + descriptor.name;
    registration.capabilities = service_capabilities_for_role(descriptor.role);
    registration.available = service_state_is_discoverable(descriptor.initial_state);
    return registration;
}

const char* module_assembly_state_name(ModuleAssemblyState state) {
    switch (state) {
        case ModuleAssemblyState::Planned: return "planned";
        case ModuleAssemblyState::Starting: return "starting";
        case ModuleAssemblyState::Ready: return "ready";
        case ModuleAssemblyState::Degraded: return "degraded";
        case ModuleAssemblyState::Failed: return "failed";
        case ModuleAssemblyState::Stopped: return "stopped";
        case ModuleAssemblyState::Disabled: return "disabled";
        default: return "unknown";
    }
}

BootStage boot_stage_from_i64(i64 value) {
    switch (value) {
        case 0: return BootStage::Idle;
        case 1: return BootStage::Paths;
        case 2: return BootStage::Environment;
        case 3: return BootStage::Config;
        case 4: return BootStage::Recovery;
        case 5: return BootStage::Services;
        case 6: return BootStage::Graphics;
        case 7: return BootStage::WindowSystem;
        case 8: return BootStage::SessionRestore;
        case 9: return BootStage::Running;
        case 10: return BootStage::Shutdown;
        default: return BootStage::Idle;
    }
}

ExitKind exit_kind_from_i64(i64 value) {
    switch (value) {
        case 1: return ExitKind::Clean;
        case 2: return ExitKind::Crash;
        case 3: return ExitKind::Forced;
        case 4: return ExitKind::Restart;
        default: return ExitKind::Unknown;
    }
}

ServiceRole service_role_from_i64(i64 value) {
    switch (value) {
        case 0: return ServiceRole::MainProcess;
        case 1: return ServiceRole::RenderProcess;
        case 2: return ServiceRole::AudioProcess;
        case 3: return ServiceRole::CodecProcess;
        case 4: return ServiceRole::AiProcess;
        case 5: return ServiceRole::CollaborationProcess;
        default: return ServiceRole::MainProcess;
    }
}

ServiceState service_state_from_i64(i64 value) {
    switch (value) {
        case 0: return ServiceState::Planned;
        case 1: return ServiceState::Starting;
        case 2: return ServiceState::Running;
        case 3: return ServiceState::Degraded;
        case 4: return ServiceState::Failed;
        case 5: return ServiceState::Stopped;
        case 6: return ServiceState::Disabled;
        default: return ServiceState::Planned;
    }
}

ModuleAssemblyState module_assembly_state_from_i64(i64 value) {
    switch (value) {
        case 0: return ModuleAssemblyState::Planned;
        case 1: return ModuleAssemblyState::Starting;
        case 2: return ModuleAssemblyState::Ready;
        case 3: return ModuleAssemblyState::Degraded;
        case 4: return ModuleAssemblyState::Failed;
        case 5: return ModuleAssemblyState::Stopped;
        case 6: return ModuleAssemblyState::Disabled;
        default: return ModuleAssemblyState::Planned;
    }
}

void maybe_skip_value(JsonReader& reader, JsonReader::Token token) {
    if (token == JsonReader::Token::ObjectBegin || token == JsonReader::Token::ArrayBegin) {
        const auto skipped = reader.skip_value();
        if (!skipped.ok()) {
            HOLA_WARN("LifecycleKernel: failed to skip JSON value: %s",
                      skipped.error().to_string().c_str());
        }
    }
}

void set_default_runtime_config(Config& config) {
    config.clear();
    config.set("runtime.restore_previous_session", true, Config::Layer::Defaults);
    config.set("runtime.autosave_interval_seconds", static_cast<i64>(300), Config::Layer::Defaults);
    config.set("runtime.session_checkpoint_interval_ms", static_cast<i64>(5000), Config::Layer::Defaults);
    config.set("runtime.keep_recent_projects", static_cast<i64>(16), Config::Layer::Defaults);
}

std::string resolved_launch_surface(const LaunchRequest& request,
                                    std::string_view restored_surface) {
    if (!restored_surface.empty() &&
        restored_surface != "hola.headless") {
        if (restored_surface == "hola.app") {
            return "hola.workbench";
        }
        return std::string(restored_surface);
    }

    if (request.headless) {
        return "hola.headless";
    }

    return "hola.workbench";
}

std::string resolve_forwarded_project_path(std::string_view project_path,
                                           std::string_view working_dir) {
    if (project_path.empty()) {
        return {};
    }

    if (path::is_absolute(project_path) || working_dir.empty()) {
        return path::normalize(project_path);
    }

    return path::normalize(path::join(working_dir, project_path));
}

void write_boot_record(JsonWriter& writer, const BootRecord& record) {
    writer.begin_object();
    writer.write("stage", static_cast<i64>(record.stage));
    writer.write("stage_name", boot_stage_name(record.stage));
    writer.write("started_at", record.started_at);
    writer.write("finished_at", record.finished_at);
    writer.write("success", record.success);
    writer.write("detail", std::string_view(record.detail));
    writer.end_object();
}

void write_service_record(JsonWriter& writer, const ServiceRecord& record) {
    writer.begin_object();
    writer.write("name", std::string_view(record.name));
    writer.write("role", static_cast<i64>(record.role));
    writer.write("role_name", service_role_name(record.role));
    writer.write("state", static_cast<i64>(record.state));
    writer.write("state_name", service_state_name(record.state));
    writer.write("required", record.required);
    writer.write("restartable", record.restartable);
    writer.write("restart_count", static_cast<i64>(record.restart_count));
    writer.write("last_heartbeat_at", record.last_heartbeat_at);
    writer.write("detail", std::string_view(record.detail));
    writer.end_object();
}

void write_module_record(JsonWriter& writer, const ModuleAssemblyRecord& record) {
    writer.begin_object();
    writer.write("key", std::string_view(record.key));
    writer.write("module", std::string_view(record.module));
    writer.write("component", std::string_view(record.component));
    writer.write("state", static_cast<i64>(record.state));
    writer.write("state_name", module_assembly_state_name(record.state));
    writer.write("required", record.required);
    writer.write("updated_at", record.updated_at);
    writer.write("detail", std::string_view(record.detail));
    writer.end_object();
}

void write_project_state(JsonWriter& writer, const ProjectSessionState& project) {
    writer.begin_object();
    writer.write("project_id", project.project_id.to_string());
    writer.write("name", std::string_view(project.name));
    writer.write("project_path", std::string_view(project.project_path));
    writer.write("autosave_path", std::string_view(project.autosave_path));
    writer.write("modified", project.modified);
    writer.write("last_saved_at", project.last_saved_at);
    writer.write("last_autosave_at", project.last_autosave_at);
    writer.end_object();
}

void write_workspace_entry(JsonWriter& writer, const SessionWorkspaceEntry& entry) {
    writer.begin_object();
    writer.write("entry_id", entry.entry_id.to_string());
    writer.write("binding_key", std::string_view(entry.binding_key));
    writer.write("module", std::string_view(entry.module));
    writer.write("surface", std::string_view(entry.surface));
    writer.write("kind", std::string_view(entry.kind));
    writer.write("display_name", std::string_view(entry.display_name));
    writer.write("primary_path", std::string_view(entry.primary_path));
    writer.write("recovery_path", std::string_view(entry.recovery_path));
    writer.write("modified", entry.modified);
    writer.write("restore_on_launch", entry.restore_on_launch);
    writer.write("last_recovered", static_cast<i64>(entry.last_recovered));
    writer.write("last_touched_at", entry.last_touched_at);
    writer.write("metadata_json", std::string_view(entry.metadata_json));
    writer.end_object();
}

void write_session_fact(JsonWriter& writer, const SessionFact& fact) {
    writer.begin_object();
    writer.write("key", std::string_view(fact.key));
    writer.write("value", std::string_view(fact.value));
    writer.write("updated_at", fact.updated_at);
    writer.end_object();
}

struct LaunchActivationAck {
    StableId request_id;
    i64 handled_at = 0;
    bool accepted = false;
    std::string detail;
};

void write_launch_activation_request(JsonWriter& writer, const LaunchActivationRequest& request) {
    writer.begin_object();
    writer.write("request_id", request.request_id.to_string());
    writer.write("created_at", request.created_at);
    writer.write("sender_process_id", request.sender_process_id);
    writer.write("application_name", std::string_view(request.application_name));
    writer.write("requested_project_path", std::string_view(request.requested_project_path));
    writer.write("working_dir", std::string_view(request.working_dir));
    writer.write("restore_previous_session", request.restore_previous_session);
    writer.write("suppress_recovery", request.suppress_recovery);
    writer.write("safe_mode", request.safe_mode);
    writer.write("headless", request.headless);
    writer.key("command_line");
    writer.begin_array();
    for (const auto& arg : request.command_line) {
        writer.value_string(arg);
    }
    writer.end_array();
    writer.end_object();
}

void write_launch_activation_ack(JsonWriter& writer, const LaunchActivationAck& ack) {
    writer.begin_object();
    writer.write("request_id", ack.request_id.to_string());
    writer.write("handled_at", ack.handled_at);
    writer.write("accepted", ack.accepted);
    writer.write("detail", std::string_view(ack.detail));
    writer.end_object();
}

std::string launch_activation_request_to_json(const LaunchActivationRequest& request) {
    JsonWriter writer;
    write_launch_activation_request(writer, request);
    return writer.to_string();
}

std::string launch_activation_ack_to_json(const LaunchActivationAck& ack) {
    JsonWriter writer;
    write_launch_activation_ack(writer, ack);
    return writer.to_string();
}

std::string session_to_json(const SessionSnapshot& session) {
    JsonWriter writer;
    writer.begin_object();
    writer.write("schema_version", session.schema_version);
    writer.write("session_id", session.session_id.to_string());
    writer.write("launch_started_at", session.launch_started_at);
    writer.write("last_activity_at", session.last_activity_at);
    writer.write("last_exit", static_cast<i64>(session.last_exit));
    writer.write("last_exit_name", exit_kind_name(session.last_exit));
    writer.write("last_action", std::string_view(session.last_action));
    writer.write("active_surface", std::string_view(session.active_surface));
    writer.write("playhead_num", session.playhead.num());
    writer.write("playhead_den", session.playhead.den());
    writer.write("was_playing", session.was_playing);

    writer.key("project");
    write_project_state(writer, session.project);

    writer.key("recent_projects");
    writer.begin_array();
    for (const auto& recent : session.recent_projects) {
        writer.value_string(recent);
    }
    writer.end_array();

    writer.key("workspace_entries");
    writer.begin_array();
    for (const auto& entry : session.workspace_entries) {
        write_workspace_entry(writer, entry);
    }
    writer.end_array();

    writer.key("facts");
    writer.begin_array();
    for (const auto& fact : session.facts) {
        write_session_fact(writer, fact);
    }
    writer.end_array();

    writer.key("services");
    writer.begin_array();
    for (const auto& service : session.services) {
        write_service_record(writer, service);
    }
    writer.end_array();

    writer.key("module_records");
    writer.begin_array();
    for (const auto& record : session.module_records) {
        write_module_record(writer, record);
    }
    writer.end_array();

    writer.key("boot_records");
    writer.begin_array();
    for (const auto& record : session.boot_records) {
        write_boot_record(writer, record);
    }
    writer.end_array();

    writer.end_object();
    return writer.to_string();
}

Result<BootRecord> parse_boot_record(JsonReader& reader) {
    BootRecord record;
    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            return record;
        }
        if (token != JsonReader::Token::Key) {
            return Status::parse_error("boot record expected key", std::string(kLifecycleDomain));
        }
        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (value_token == JsonReader::Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kLifecycleDomain));
        }
        if (key == "stage" && value_token == JsonReader::Token::Number) {
            record.stage = boot_stage_from_i64(reader.integer_value());
        } else if (key == "started_at" && value_token == JsonReader::Token::Number) {
            record.started_at = reader.integer_value();
        } else if (key == "finished_at" && value_token == JsonReader::Token::Number) {
            record.finished_at = reader.integer_value();
        } else if (key == "success" && value_token == JsonReader::Token::Bool) {
            record.success = reader.bool_value();
        } else if (key == "detail" && value_token == JsonReader::Token::String) {
            record.detail = std::string(reader.string_value());
        } else {
            maybe_skip_value(reader, value_token);
        }
    }
}

Result<ServiceRecord> parse_service_record(JsonReader& reader) {
    ServiceRecord record;
    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            return record;
        }
        if (token != JsonReader::Token::Key) {
            return Status::parse_error("service record expected key", std::string(kLifecycleDomain));
        }
        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (value_token == JsonReader::Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kLifecycleDomain));
        }
        if (key == "name" && value_token == JsonReader::Token::String) {
            record.name = std::string(reader.string_value());
        } else if (key == "role" && value_token == JsonReader::Token::Number) {
            record.role = service_role_from_i64(reader.integer_value());
        } else if (key == "state" && value_token == JsonReader::Token::Number) {
            record.state = service_state_from_i64(reader.integer_value());
        } else if (key == "required" && value_token == JsonReader::Token::Bool) {
            record.required = reader.bool_value();
        } else if (key == "restartable" && value_token == JsonReader::Token::Bool) {
            record.restartable = reader.bool_value();
        } else if (key == "restart_count" && value_token == JsonReader::Token::Number) {
            record.restart_count = static_cast<i32>(reader.integer_value());
        } else if (key == "last_heartbeat_at" && value_token == JsonReader::Token::Number) {
            record.last_heartbeat_at = reader.integer_value();
        } else if (key == "detail" && value_token == JsonReader::Token::String) {
            record.detail = std::string(reader.string_value());
        } else {
            maybe_skip_value(reader, value_token);
        }
    }
}

Result<ProjectSessionState> parse_project_state(JsonReader& reader) {
    ProjectSessionState project;
    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            return project;
        }
        if (token != JsonReader::Token::Key) {
            return Status::parse_error("project state expected key", std::string(kLifecycleDomain));
        }
        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (value_token == JsonReader::Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kLifecycleDomain));
        }
        if (key == "project_id" && value_token == JsonReader::Token::String) {
            const auto parsed = StableId::parse(reader.string_value(), std::string(kLifecycleDomain));
            if (parsed.ok()) {
                project.project_id = parsed.value();
            }
        } else if (key == "name" && value_token == JsonReader::Token::String) {
            project.name = std::string(reader.string_value());
        } else if (key == "project_path" && value_token == JsonReader::Token::String) {
            project.project_path = std::string(reader.string_value());
        } else if (key == "autosave_path" && value_token == JsonReader::Token::String) {
            project.autosave_path = std::string(reader.string_value());
        } else if (key == "modified" && value_token == JsonReader::Token::Bool) {
            project.modified = reader.bool_value();
        } else if (key == "last_saved_at" && value_token == JsonReader::Token::Number) {
            project.last_saved_at = reader.integer_value();
        } else if (key == "last_autosave_at" && value_token == JsonReader::Token::Number) {
            project.last_autosave_at = reader.integer_value();
        } else {
            maybe_skip_value(reader, value_token);
        }
    }
}

Result<ModuleAssemblyRecord> parse_module_record(JsonReader& reader) {
    ModuleAssemblyRecord record;
    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            return record;
        }
        if (token != JsonReader::Token::Key) {
            return Status::parse_error("module record expected key", std::string(kLifecycleDomain));
        }
        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (value_token == JsonReader::Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kLifecycleDomain));
        }
        if (key == "key" && value_token == JsonReader::Token::String) {
            record.key = std::string(reader.string_value());
        } else if (key == "module" && value_token == JsonReader::Token::String) {
            record.module = std::string(reader.string_value());
        } else if (key == "component" && value_token == JsonReader::Token::String) {
            record.component = std::string(reader.string_value());
        } else if (key == "state" && value_token == JsonReader::Token::Number) {
            record.state = module_assembly_state_from_i64(reader.integer_value());
        } else if (key == "required" && value_token == JsonReader::Token::Bool) {
            record.required = reader.bool_value();
        } else if (key == "updated_at" && value_token == JsonReader::Token::Number) {
            record.updated_at = reader.integer_value();
        } else if (key == "detail" && value_token == JsonReader::Token::String) {
            record.detail = std::string(reader.string_value());
        } else {
            maybe_skip_value(reader, value_token);
        }
    }
}

Result<SessionWorkspaceEntry> parse_workspace_entry(JsonReader& reader) {
    SessionWorkspaceEntry entry;
    bool saw_entry_id = false;
    bool saw_binding_key = false;
    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            if (!saw_entry_id || entry.entry_id.is_nil()) {
                return Status::parse_error("workspace entry missing valid entry_id",
                                           std::string(kLifecycleDomain));
            }
            if (!saw_binding_key || entry.binding_key.empty()) {
                return Status::parse_error("workspace entry missing binding_key",
                                           std::string(kLifecycleDomain));
            }
            return entry;
        }
        if (token != JsonReader::Token::Key) {
            return Status::parse_error("workspace entry expected key", std::string(kLifecycleDomain));
        }
        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (value_token == JsonReader::Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kLifecycleDomain));
        }
        if (key == "entry_id" && value_token == JsonReader::Token::String) {
            const auto parsed = StableId::parse(reader.string_value(), std::string(kLifecycleDomain));
            if (!parsed.ok()) {
                return parsed.error().with_context("workspace entry entry_id");
            }
            entry.entry_id = parsed.value();
            saw_entry_id = true;
        } else if (key == "binding_key" && value_token == JsonReader::Token::String) {
            entry.binding_key = std::string(reader.string_value());
            saw_binding_key = true;
        } else if (key == "module" && value_token == JsonReader::Token::String) {
            entry.module = std::string(reader.string_value());
        } else if (key == "surface" && value_token == JsonReader::Token::String) {
            entry.surface = std::string(reader.string_value());
        } else if (key == "kind" && value_token == JsonReader::Token::String) {
            entry.kind = std::string(reader.string_value());
        } else if (key == "display_name" && value_token == JsonReader::Token::String) {
            entry.display_name = std::string(reader.string_value());
        } else if (key == "primary_path" && value_token == JsonReader::Token::String) {
            entry.primary_path = std::string(reader.string_value());
        } else if (key == "recovery_path" && value_token == JsonReader::Token::String) {
            entry.recovery_path = std::string(reader.string_value());
        } else if (key == "modified" && value_token == JsonReader::Token::Bool) {
            entry.modified = reader.bool_value();
        } else if (key == "restore_on_launch" && value_token == JsonReader::Token::Bool) {
            entry.restore_on_launch = reader.bool_value();
        } else if (key == "last_recovered" && value_token == JsonReader::Token::Number) {
            entry.last_recovered = static_cast<u32>(reader.integer_value());
        } else if (key == "last_touched_at" && value_token == JsonReader::Token::Number) {
            entry.last_touched_at = reader.integer_value();
        } else if (key == "metadata_json" && value_token == JsonReader::Token::String) {
            entry.metadata_json = std::string(reader.string_value());
        } else {
            maybe_skip_value(reader, value_token);
        }
    }
}

Result<SessionFact> parse_session_fact(JsonReader& reader) {
    SessionFact fact;
    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            return fact;
        }
        if (token != JsonReader::Token::Key) {
            return Status::parse_error("session fact expected key", std::string(kLifecycleDomain));
        }
        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (value_token == JsonReader::Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kLifecycleDomain));
        }
        if (key == "key" && value_token == JsonReader::Token::String) {
            fact.key = std::string(reader.string_value());
        } else if (key == "value" && value_token == JsonReader::Token::String) {
            fact.value = std::string(reader.string_value());
        } else if (key == "updated_at" && value_token == JsonReader::Token::Number) {
            fact.updated_at = reader.integer_value();
        } else {
            maybe_skip_value(reader, value_token);
        }
    }
}

Result<LaunchActivationRequest> parse_launch_activation_request(JsonReader& reader) {
    LaunchActivationRequest request;
    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            if (request.request_id.is_nil()) {
                request.request_id = StableId::generate();
            }
            request.requested_project_path = resolve_forwarded_project_path(
                request.requested_project_path,
                request.working_dir);
            return request;
        }
        if (token != JsonReader::Token::Key) {
            return Status::parse_error("launch activation request expected key",
                                       std::string(kLifecycleDomain));
        }
        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (value_token == JsonReader::Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kLifecycleDomain));
        }

        if (key == "request_id" && value_token == JsonReader::Token::String) {
            const auto parsed = StableId::parse(reader.string_value(), std::string(kLifecycleDomain));
            if (parsed.ok()) {
                request.request_id = parsed.value();
            }
        } else if (key == "created_at" && value_token == JsonReader::Token::Number) {
            request.created_at = reader.integer_value();
        } else if (key == "sender_process_id" && value_token == JsonReader::Token::Number) {
            request.sender_process_id = reader.integer_value();
        } else if (key == "application_name" && value_token == JsonReader::Token::String) {
            request.application_name = std::string(reader.string_value());
        } else if (key == "requested_project_path" && value_token == JsonReader::Token::String) {
            request.requested_project_path = path::normalize(reader.string_value());
        } else if (key == "working_dir" && value_token == JsonReader::Token::String) {
            request.working_dir = path::normalize(reader.string_value());
        } else if (key == "restore_previous_session" && value_token == JsonReader::Token::Bool) {
            request.restore_previous_session = reader.bool_value();
        } else if (key == "suppress_recovery" && value_token == JsonReader::Token::Bool) {
            request.suppress_recovery = reader.bool_value();
        } else if (key == "safe_mode" && value_token == JsonReader::Token::Bool) {
            request.safe_mode = reader.bool_value();
        } else if (key == "headless" && value_token == JsonReader::Token::Bool) {
            request.headless = reader.bool_value();
        } else if (key == "command_line" && value_token == JsonReader::Token::ArrayBegin) {
            while (true) {
                const auto item_token = reader.next();
                if (item_token == JsonReader::Token::ArrayEnd) {
                    break;
                }
                if (item_token == JsonReader::Token::String) {
                    request.command_line.emplace_back(reader.string_value());
                } else {
                    maybe_skip_value(reader, item_token);
                }
            }
        } else {
            maybe_skip_value(reader, value_token);
        }
    }
}

Result<LaunchActivationRequest> launch_activation_request_from_json(std::string_view json) {
    JsonReader reader(json);
    if (reader.next() != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("launch activation request expected object",
                                   std::string(kLifecycleDomain));
    }
    return parse_launch_activation_request(reader);
}

Result<LaunchActivationAck> parse_launch_activation_ack(JsonReader& reader) {
    LaunchActivationAck ack;
    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            return ack;
        }
        if (token != JsonReader::Token::Key) {
            return Status::parse_error("launch activation ack expected key",
                                       std::string(kLifecycleDomain));
        }
        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (value_token == JsonReader::Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kLifecycleDomain));
        }

        if (key == "request_id" && value_token == JsonReader::Token::String) {
            const auto parsed = StableId::parse(reader.string_value(), std::string(kLifecycleDomain));
            if (parsed.ok()) {
                ack.request_id = parsed.value();
            }
        } else if (key == "handled_at" && value_token == JsonReader::Token::Number) {
            ack.handled_at = reader.integer_value();
        } else if (key == "accepted" && value_token == JsonReader::Token::Bool) {
            ack.accepted = reader.bool_value();
        } else if (key == "detail" && value_token == JsonReader::Token::String) {
            ack.detail = std::string(reader.string_value());
        } else {
            maybe_skip_value(reader, value_token);
        }
    }
}

Result<LaunchActivationAck> launch_activation_ack_from_json(std::string_view json) {
    JsonReader reader(json);
    if (reader.next() != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("launch activation ack expected object",
                                   std::string(kLifecycleDomain));
    }
    return parse_launch_activation_ack(reader);
}

Result<SessionSnapshot> session_from_json(std::string_view json) {
    JsonReader reader(json);
    if (reader.next() != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("session snapshot expected object", std::string(kLifecycleDomain));
    }

    SessionSnapshot session;
    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            if (session.session_id.is_nil()) {
                session.session_id = StableId::generate();
            }
            return session;
        }
        if (token != JsonReader::Token::Key) {
            return Status::parse_error("session snapshot expected key", std::string(kLifecycleDomain));
        }
        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (value_token == JsonReader::Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kLifecycleDomain));
        }

        if (key == "schema_version" && value_token == JsonReader::Token::Number) {
            session.schema_version = reader.integer_value();
        } else if (key == "session_id" && value_token == JsonReader::Token::String) {
            const auto parsed = StableId::parse(reader.string_value(), std::string(kLifecycleDomain));
            if (parsed.ok()) {
                session.session_id = parsed.value();
            }
        } else if (key == "launch_started_at" && value_token == JsonReader::Token::Number) {
            session.launch_started_at = reader.integer_value();
        } else if (key == "last_activity_at" && value_token == JsonReader::Token::Number) {
            session.last_activity_at = reader.integer_value();
        } else if (key == "last_exit" && value_token == JsonReader::Token::Number) {
            session.last_exit = exit_kind_from_i64(reader.integer_value());
        } else if (key == "last_action" && value_token == JsonReader::Token::String) {
            session.last_action = std::string(reader.string_value());
        } else if (key == "active_surface" && value_token == JsonReader::Token::String) {
            session.active_surface = std::string(reader.string_value());
        } else if (key == "playhead_num" && value_token == JsonReader::Token::Number) {
            session.playhead = Rational(reader.integer_value(), session.playhead.den());
        } else if (key == "playhead_den" && value_token == JsonReader::Token::Number) {
            session.playhead = Rational(session.playhead.num(), (std::max<i64>)(1, reader.integer_value()));
        } else if (key == "was_playing" && value_token == JsonReader::Token::Bool) {
            session.was_playing = reader.bool_value();
        } else if (key == "project" && value_token == JsonReader::Token::ObjectBegin) {
            auto project = parse_project_state(reader);
            if (!project.ok()) {
                return project.error();
            }
            session.project = std::move(project.value());
        } else if (key == "recent_projects" && value_token == JsonReader::Token::ArrayBegin) {
            while (true) {
                const auto item_token = reader.next();
                if (item_token == JsonReader::Token::ArrayEnd) {
                    break;
                }
                if (item_token == JsonReader::Token::String) {
                    session.recent_projects.emplace_back(reader.string_value());
                } else {
                    maybe_skip_value(reader, item_token);
                }
            }
        } else if (key == "workspace_entries" && value_token == JsonReader::Token::ArrayBegin) {
            while (true) {
                const auto item_token = reader.next();
                if (item_token == JsonReader::Token::ArrayEnd) {
                    break;
                }
                if (item_token != JsonReader::Token::ObjectBegin) {
                    maybe_skip_value(reader, item_token);
                    continue;
                }
                auto entry = parse_workspace_entry(reader);
                if (!entry.ok()) {
                    HOLA_WARN("LifecycleKernel: dropping invalid workspace entry from snapshot: %s",
                              entry.error().to_string().c_str());
                    continue;
                }
                session.workspace_entries.push_back(std::move(entry.value()));
            }
        } else if (key == "facts" && value_token == JsonReader::Token::ArrayBegin) {
            while (true) {
                const auto item_token = reader.next();
                if (item_token == JsonReader::Token::ArrayEnd) {
                    break;
                }
                if (item_token != JsonReader::Token::ObjectBegin) {
                    maybe_skip_value(reader, item_token);
                    continue;
                }
                auto fact = parse_session_fact(reader);
                if (!fact.ok()) {
                    return fact.error();
                }
                if (!fact.value().key.empty()) {
                    session.facts.push_back(std::move(fact.value()));
                }
            }
        } else if (key == "services" && value_token == JsonReader::Token::ArrayBegin) {
            while (true) {
                const auto item_token = reader.next();
                if (item_token == JsonReader::Token::ArrayEnd) {
                    break;
                }
                if (item_token != JsonReader::Token::ObjectBegin) {
                    maybe_skip_value(reader, item_token);
                    continue;
                }
                auto service = parse_service_record(reader);
                if (!service.ok()) {
                    return service.error();
                }
                session.services.push_back(std::move(service.value()));
            }
        } else if (key == "module_records" && value_token == JsonReader::Token::ArrayBegin) {
            while (true) {
                const auto item_token = reader.next();
                if (item_token == JsonReader::Token::ArrayEnd) {
                    break;
                }
                if (item_token != JsonReader::Token::ObjectBegin) {
                    maybe_skip_value(reader, item_token);
                    continue;
                }
                auto record = parse_module_record(reader);
                if (!record.ok()) {
                    return record.error();
                }
                if (!record.value().key.empty()) {
                    session.module_records.push_back(std::move(record.value()));
                }
            }
        } else if (key == "boot_records" && value_token == JsonReader::Token::ArrayBegin) {
            while (true) {
                const auto item_token = reader.next();
                if (item_token == JsonReader::Token::ArrayEnd) {
                    break;
                }
                if (item_token != JsonReader::Token::ObjectBegin) {
                    maybe_skip_value(reader, item_token);
                    continue;
                }
                auto record = parse_boot_record(reader);
                if (!record.ok()) {
                    return record.error();
                }
                session.boot_records.push_back(std::move(record.value()));
            }
        } else {
            maybe_skip_value(reader, value_token);
        }
    }
}

std::vector<std::string> list_json_files(std::string_view directory) {
    std::vector<std::string> files;
    std::error_code ec;
    const std::filesystem::path root{std::string(directory)};
    if (!std::filesystem::exists(root, ec)) {
        return files;
    }
    for (const auto& entry : std::filesystem::directory_iterator(root, ec)) {
        if (ec || !entry.is_regular_file()) {
            continue;
        }
        if (entry.path().extension() == ".json") {
            files.push_back(path::normalize(entry.path().string()));
        }
    }
    std::sort(files.begin(), files.end(), std::greater<>());
    return files;
}

std::string launch_requests_directory(const RuntimePaths& paths) {
    return path::join(paths.state_dir, kLaunchRequestDirectoryName);
}

std::string launch_acks_directory(const RuntimePaths& paths) {
    return path::join(paths.state_dir, kLaunchAckDirectoryName);
}

std::string launch_request_path(const RuntimePaths& paths, const StableId& request_id) {
    return path::join(launch_requests_directory(paths), request_id.to_string() + ".json");
}

std::string launch_ack_path(const RuntimePaths& paths, const StableId& request_id) {
    return path::join(launch_acks_directory(paths), request_id.to_string() + ".json");
}

Result<void> remove_file_if_exists(std::string_view file_path) {
    std::error_code ec;
    const std::filesystem::path path_value{std::string(file_path)};
    if (!std::filesystem::exists(path_value, ec)) {
        return {};
    }
    std::filesystem::remove(path_value, ec);
    if (ec) {
        return Status::io_error("failed to remove file: " + std::string(file_path) + ": " + ec.message(),
                                std::string(kLifecycleDomain));
    }
    return {};
}

void cleanup_stale_launch_artifacts(const RuntimePaths& paths) {
    const i64 now = now_ms();
    for (const std::string& request_path : list_json_files(launch_requests_directory(paths))) {
        const auto data = io::read_text_file(request_path);
        if (!data.ok()) {
            continue;
        }
        const auto parsed = launch_activation_request_from_json(data.value());
        if (parsed.ok() && parsed.value().created_at > 0 &&
            now - parsed.value().created_at > kLaunchRequestExpiryMs) {
            const auto remove_result = remove_file_if_exists(request_path);
            if (!remove_result.ok()) {
                HOLA_WARN("LifecycleKernel: stale launch request cleanup failed: %s",
                          remove_result.error().to_string().c_str());
            }
        }
    }
    for (const std::string& ack_path : list_json_files(launch_acks_directory(paths))) {
        const auto data = io::read_text_file(ack_path);
        if (!data.ok()) {
            continue;
        }
        const auto parsed = launch_activation_ack_from_json(data.value());
        if (parsed.ok() && parsed.value().handled_at > 0 &&
            now - parsed.value().handled_at > kLaunchRequestExpiryMs) {
            const auto remove_result = remove_file_if_exists(ack_path);
            if (!remove_result.ok()) {
                HOLA_WARN("LifecycleKernel: stale launch ack cleanup failed: %s",
                          remove_result.error().to_string().c_str());
            }
        }
    }
}

std::string bool_text(bool value) {
    return value ? "true" : "false";
}

const SessionWorkspaceEntry* find_project_entry(const std::vector<SessionWorkspaceEntry>& entries,
                                                bool prefer_recovery) {
    const SessionWorkspaceEntry* fallback = nullptr;
    for (const auto& entry : entries) {
        if (!entry.restore_on_launch) {
            continue;
        }
        if (!entry.kind.empty() && entry.kind != "project") {
            continue;
        }
        if (prefer_recovery) {
            const bool has_recovery_candidate =
                !entry.recovery_path.empty() && path::is_file(entry.recovery_path);
            if (has_recovery_candidate && entry.modified) {
                return &entry;
            }
            if (fallback == nullptr && has_recovery_candidate) {
                fallback = &entry;
            }
        } else {
            if (!entry.primary_path.empty()) {
                return &entry;
            }
        }
    }
    return fallback;
}

} // namespace

Result<std::string> serialize_session_snapshot(const SessionSnapshot& session) {
    if (session.schema_version <= 0 ||
        session.schema_version > kCurrentSessionSchemaVersion) {
        return Status::invalid_argument(
            "session snapshot schema_version must be within supported range",
            std::string(kLifecycleDomain));
    }
    return session_to_json(session);
}

Result<SessionSnapshot> deserialize_session_snapshot(std::string_view json) {
    auto parsed = session_from_json(json);
    if (!parsed.ok()) {
        return parsed.error();
    }
    if (parsed.value().schema_version <= 0 ||
        parsed.value().schema_version > kCurrentSessionSchemaVersion) {
        return Status::parse_error(
            "session snapshot schema_version is outside supported range",
            std::string(kLifecycleDomain));
    }
    return parsed;
}

Result<void> ProcessSupervisor::register_service(const ServiceDescriptor& descriptor) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (descriptor.name.empty()) {
        return Status::invalid_argument("service name must not be empty",
                                        std::string(kLifecycleDomain));
    }
    if (find_unlocked(descriptor.name) != nullptr) {
        return Status(StatusCode::AlreadyExists,
                      "service already registered: " + descriptor.name,
                      std::string(kLifecycleDomain));
    }

    ServiceRecord record;
    record.name = descriptor.name;
    record.role = descriptor.role;
    record.state = descriptor.initial_state;
    record.required = descriptor.required;
    record.restartable = descriptor.restartable;
    services_.push_back(std::move(record));
    return {};
}

Result<void> ProcessSupervisor::set_state(std::string_view name,
                                          ServiceState state,
                                          std::string_view detail) {
    std::lock_guard<std::mutex> lock(mutex_);
    ServiceRecord* record = find_unlocked(name);
    if (record == nullptr) {
        return Status::not_found("service not found: " + std::string(name), std::string(kLifecycleDomain));
    }
    record->state = state;
    if (!detail.empty()) {
        record->detail = std::string(detail);
    }
    if (state == ServiceState::Running || state == ServiceState::Degraded) {
        record->last_heartbeat_at = now_ms();
    }
    return {};
}

Result<void> ProcessSupervisor::set_detail(std::string_view name, std::string_view detail) {
    std::lock_guard<std::mutex> lock(mutex_);
    ServiceRecord* record = find_unlocked(name);
    if (record == nullptr) {
        return Status::not_found("service not found: " + std::string(name), std::string(kLifecycleDomain));
    }
    record->detail = std::string(detail);
    return {};
}

Result<void> ProcessSupervisor::note_heartbeat(std::string_view name) {
    std::lock_guard<std::mutex> lock(mutex_);
    ServiceRecord* record = find_unlocked(name);
    if (record == nullptr) {
        return Status::not_found("service not found: " + std::string(name), std::string(kLifecycleDomain));
    }
    record->last_heartbeat_at = now_ms();
    return {};
}

Result<void> ProcessSupervisor::request_restart(std::string_view name, std::string_view detail) {
    std::lock_guard<std::mutex> lock(mutex_);
    ServiceRecord* record = find_unlocked(name);
    if (record == nullptr) {
        return Status::not_found("service not found: " + std::string(name), std::string(kLifecycleDomain));
    }
    if (!record->restartable) {
        return Status::failed_precondition("service is not restartable: " + std::string(name),
                                           std::string(kLifecycleDomain));
    }
    ++record->restart_count;
    record->state = ServiceState::Starting;
    record->detail = std::string(detail);
    record->last_heartbeat_at = now_ms();
    return {};
}

std::optional<ServiceRecord> ProcessSupervisor::find_service(std::string_view name) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const ServiceRecord* record = find_unlocked(name);
    if (record == nullptr) {
        return std::nullopt;
    }
    return *record;
}

std::vector<ServiceRecord> ProcessSupervisor::services_for_role(ServiceRole role) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<ServiceRecord> matches;
    for (const auto& service : services_) {
        if (service.role == role) {
            matches.push_back(service);
        }
    }
    return matches;
}

std::vector<ServiceRecord> ProcessSupervisor::snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return services_;
}

bool ProcessSupervisor::has_service(std::string_view name) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return find_unlocked(name) != nullptr;
}

void ProcessSupervisor::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    services_.clear();
}

ServiceRecord* ProcessSupervisor::find_unlocked(std::string_view name) {
    const auto it = std::find_if(services_.begin(), services_.end(),
        [&](const ServiceRecord& record) { return record.name == name; });
    return it == services_.end() ? nullptr : &(*it);
}

const ServiceRecord* ProcessSupervisor::find_unlocked(std::string_view name) const {
    const auto it = std::find_if(services_.begin(), services_.end(),
        [&](const ServiceRecord& record) { return record.name == name; });
    return it == services_.end() ? nullptr : &(*it);
}

LifecycleKernel::LifecycleKernel() = default;

LifecycleKernel::~LifecycleKernel() {
    release_primary_instance();
}

Result<LaunchDisposition> LifecycleKernel::begin_launch(const LaunchRequest& request) {
    launch_request_ = request;
    launch_started_ = false;
    shutdown_started_ = false;
    active_boot_index_ = -1;
    last_running_marker_write_at_ = 0;
    recovery_ = {};
    services_.clear();
    service_registry_.clear();
    session_ = {};
    primary_instance_ = true;
    release_primary_instance();

    begin_boot_stage(BootStage::Paths, "resolve runtime directories");
    HOLA_TRY(resolve_paths());
    end_boot_stage(true, paths_.runtime_root);

    begin_boot_stage(BootStage::Environment, "probe host environment");
    environment_.launch_timestamp = now_ms();
    environment_.process_id = current_process_id();
    environment_.cpu_count = static_cast<i32>((std::max<u32>)(1, std::thread::hardware_concurrency()));
    environment_.os_name = detect_os_name();
    environment_.user_name = detect_user_name();
    environment_.host_name = detect_host_name();
    environment_.executable_path = paths_.executable_path;
    environment_.working_dir = paths_.working_dir;
    environment_.portable_mode =
        path::parent(paths_.runtime_root) == paths_.working_dir ||
        path::parent(paths_.runtime_root) == paths_.executable_dir;
    environment_.debugger_attached = is_debugger_attached();
    environment_.command_line = request.command_line;
    end_boot_stage(true, environment_.os_name);

    HOLA_TRY(claim_primary_instance());
    if (!primary_instance_) {
        return forward_launch_to_primary();
    }

    begin_boot_stage(BootStage::Config, "load runtime config");
    HOLA_TRY(load_runtime_config());
    apply_runtime_launch_defaults();
    end_boot_stage(true, path::join(paths_.config_dir, kUserConfigName));

    begin_boot_stage(BootStage::Recovery, "inspect previous session");
    HOLA_TRY(inspect_previous_state());
    end_boot_stage(true, recovery_.unclean_shutdown ? "unclean shutdown detected" : "clean previous exit");

    begin_boot_stage(BootStage::Services, "register supervised services");
    initialize_default_services();
    const auto service_registry_rehydrate =
        rehydrate_recovered_service_registry(service_registry_, recovery_);
    end_boot_stage(true, "service plan initialized");

    session_.session_id = StableId::generate();
    session_.schema_version = 3;
    session_.launch_started_at = now_ms();
    session_.last_activity_at = session_.launch_started_at;
    session_.last_exit = ExitKind::Unknown;
    session_.last_action = "launch.begin";
    session_.active_surface = resolved_launch_surface(launch_request_, recovery_.restore_surface);
    session_.playhead = Rational(0);
    session_.was_playing = false;
    session_.project.name = "Untitled";
    session_.project.autosave_path = path::join(
        paths_.recovery_dir,
        "untitled_" + session_.session_id.to_string() + ".hola.autosave");
    session_.workspace_entries = recovery_.restore_entries;
    for (const auto& fact : recovery_.carried_session_facts) {
        upsert_session_fact(session_, fact);
    }

    const std::string session_file = path::join(paths_.state_dir, kSessionFileName);
    if (path::is_file(session_file)) {
        const auto stored = io::read_text_file(session_file);
        if (stored.ok()) {
            const auto parsed = session_from_json(stored.value());
            if (parsed.ok()) {
                session_.recent_projects = parsed.value().recent_projects;
                session_.playhead = parsed.value().playhead;
                session_.was_playing = parsed.value().was_playing;
                if (session_.project.project_path.empty()) {
                    session_.project.project_path = parsed.value().project.project_path;
                }
            }
        }
    }

    if (!recovery_.restore_project_path.empty()) {
        session_.project.project_path = recovery_.restore_project_path;
    }
    if (!recovery_.recovery_project_path.empty()) {
        session_.project.autosave_path = recovery_.recovery_project_path;
        session_.project.modified = true;
    }

    publish_environment_facts(*this, environment_);
    publish_runtime_path_facts(*this, paths_);
    set_session_fact("launch.safe_mode", bool_text(launch_request_.safe_mode));
    set_session_fact("launch.headless", bool_text(launch_request_.headless));
    set_session_fact("launch.restore_previous_session",
                     bool_text(launch_request_.restore_previous_session));
    set_session_fact("launch.suppress_recovery", bool_text(launch_request_.suppress_recovery));
    set_session_fact("runtime.session_checkpoint_interval_ms",
                     std::to_string((std::max<i64>)(
                         0,
                         config_.get_i64("runtime.session_checkpoint_interval_ms", 5000))));
    set_session_fact("recovery.unclean_shutdown", bool_text(recovery_.unclean_shutdown));
    set_session_fact("recovery.crash_report_count", std::to_string(recovery_.crash_reports.size()));
    publish_recovered_service_registry_facts(*this);
    set_session_fact("recovery.service_registry.rehydrated_count",
                     std::to_string(service_registry_rehydrate.rehydrated_count));
    set_session_fact("recovery.service_registry.replaced_existing_count",
                     std::to_string(service_registry_rehydrate.replaced_existing_count));
    set_session_fact("recovery.service_registry.skipped_existing_count",
                     std::to_string(service_registry_rehydrate.skipped_existing_count));
    set_session_fact("recovery.service_registry.rehydrate_failed_count",
                     std::to_string(service_registry_rehydrate.failed_count));
    set_session_fact("recovery.service_registry.rehydrate_error",
                     service_registry_rehydrate.first_error);

    sync_service_snapshot();
    HOLA_TRY(write_running_marker());
    launch_started_ = true;
    return LaunchDisposition::Primary;
}

Result<void> LifecycleKernel::finish_launch() {
    if (!launch_started_) {
        return Status::failed_precondition("launch has not started", std::string(kLifecycleDomain));
    }

    const auto main_result = note_service_state("main", ServiceState::Running, "main process ready");
    if (!main_result.ok()) {
        HOLA_WARN("LifecycleKernel: failed to mark main service running: %s",
                  main_result.error().to_string().c_str());
    }

    note_action("launch.ready");
    begin_boot_stage(BootStage::Running, "application ready");
    end_boot_stage(true, "running");
    return write_running_marker();
}

Result<void> LifecycleKernel::begin_shutdown(ExitKind exit_kind, std::string_view last_action) {
    if (!launch_started_) {
        return {};
    }
    shutdown_started_ = true;
    begin_boot_stage(BootStage::Shutdown, "shutdown");
    session_.last_exit = exit_kind;
    if (!last_action.empty()) {
        session_.last_action = std::string(last_action);
    } else if (session_.last_action.empty()) {
        session_.last_action = "shutdown";
    }
    session_.was_playing = false;
    touch_activity();
    sync_service_snapshot();
    return write_running_marker();
}

Result<void> LifecycleKernel::finish_shutdown() {
    if (!launch_started_) {
        release_primary_instance();
        return {};
    }

    sync_service_snapshot();
    if (active_boot_index_ >= 0 &&
        session_.boot_records[static_cast<size_t>(active_boot_index_)].stage == BootStage::Shutdown) {
        end_boot_stage(true, "shutdown complete");
    }
    HOLA_TRY(write_session_snapshot());
    HOLA_TRY(clear_running_marker());
    release_primary_instance();
    launch_started_ = false;
    shutdown_started_ = false;
    return {};
}

Result<std::vector<LaunchActivationRequest>> LifecycleKernel::poll_launch_requests() {
    if (!primary_instance_) {
        return Status::failed_precondition("launch requests require the primary instance",
                                           std::string(kLifecycleDomain));
    }

    cleanup_stale_launch_artifacts(paths_);
    std::vector<LaunchActivationRequest> requests;
    for (const std::string& file_path : list_json_files(launch_requests_directory(paths_))) {
        const auto data = io::read_text_file(file_path);
        if (!data.ok()) {
            HOLA_WARN("LifecycleKernel: failed to read launch request '%s': %s",
                      file_path.c_str(),
                      data.error().to_string().c_str());
            continue;
        }
        const auto parsed = launch_activation_request_from_json(data.value());
        if (!parsed.ok()) {
            HOLA_WARN("LifecycleKernel: failed to parse launch request '%s': %s",
                      file_path.c_str(),
                      parsed.error().to_string().c_str());
            continue;
        }
        requests.push_back(parsed.value());
    }

    std::sort(requests.begin(), requests.end(),
              [](const LaunchActivationRequest& lhs, const LaunchActivationRequest& rhs) {
                  if (lhs.created_at == rhs.created_at) {
                      return lhs.request_id < rhs.request_id;
                  }
                  return lhs.created_at < rhs.created_at;
              });
    return requests;
}

Result<void> LifecycleKernel::acknowledge_launch_request(const StableId& request_id,
                                                         bool accepted,
                                                         std::string_view detail) {
    if (!primary_instance_) {
        return Status::failed_precondition("launch request acknowledgement requires the primary instance",
                                           std::string(kLifecycleDomain));
    }
    if (request_id.is_nil()) {
        return Status::invalid_argument("launch request id is empty", std::string(kLifecycleDomain));
    }

    LaunchActivationAck ack;
    ack.request_id = request_id;
    ack.handled_at = now_ms();
    ack.accepted = accepted;
    ack.detail = std::string(detail);

    HOLA_TRY(io::write_text_file(launch_ack_path(paths_, request_id),
                                 launch_activation_ack_to_json(ack)));
    HOLA_TRY(remove_file_if_exists(launch_request_path(paths_, request_id)));
    return {};
}

void LifecycleKernel::begin_boot_stage(BootStage stage, std::string_view detail) {
    if (active_boot_index_ >= 0) {
        end_boot_stage(false, "superseded");
    }

    BootRecord record;
    record.stage = stage;
    record.started_at = now_ms();
    record.detail = std::string(detail);
    session_.boot_records.push_back(std::move(record));
    active_boot_index_ = static_cast<i32>(session_.boot_records.size() - 1);
}

void LifecycleKernel::end_boot_stage(bool success, std::string_view detail) {
    if (active_boot_index_ < 0 ||
        static_cast<size_t>(active_boot_index_) >= session_.boot_records.size()) {
        return;
    }

    BootRecord& record = session_.boot_records[static_cast<size_t>(active_boot_index_)];
    record.success = success;
    record.finished_at = now_ms();
    if (!detail.empty()) {
        record.detail = std::string(detail);
    }
    active_boot_index_ = -1;
}

void LifecycleKernel::note_action(std::string_view action) {
    session_.last_action = std::string(action);
    touch_activity();
    persist_running_marker_best_effort();
}

void LifecycleKernel::set_active_surface(std::string_view surface) {
    session_.active_surface = surface.empty() ? "hola.app" : std::string(surface);
    touch_activity();
    persist_running_marker_best_effort();
}

void LifecycleKernel::set_playback_state(const Rational& playhead, bool is_playing) {
    session_.playhead = playhead;
    session_.was_playing = is_playing;
    touch_activity();
    persist_running_marker_best_effort(false);
}

Result<void> LifecycleKernel::checkpoint_session() {
    if (!launch_started_) {
        return Status::failed_precondition("launch has not started", std::string(kLifecycleDomain));
    }
    if (shutdown_started_) {
        return Status::failed_precondition("shutdown has already started",
                                           std::string(kLifecycleDomain));
    }

    touch_activity();
    sync_service_snapshot();

    const auto json = serialize_session_snapshot(session_);
    HOLA_TRY(json);

    const std::string session_path = path::join(paths_.state_dir, kSessionFileName);
    HOLA_TRY(io::write_text_file(session_path, json.value()));

    const std::string marker_path = path::join(paths_.state_dir, kRunningMarkerName);
    HOLA_TRY(io::write_text_file(marker_path, json.value()));

    HOLA_TRY(write_service_registry_snapshot());
    last_running_marker_write_at_ = now_ms();
    return {};
}

void LifecycleKernel::bind_project(const StableId& project_id,
                                   std::string_view name,
                                   std::string_view project_path,
                                   bool modified) {
    session_.project.project_id = project_id;
    session_.project.name = std::string(name.empty() ? "Untitled" : name);
    session_.project.project_path = project_path.empty() ? std::string{} : path::normalize(project_path);
    session_.project.modified = modified;
    if (session_.project.autosave_path.empty() || !project_path.empty()) {
        const std::string base_name = !session_.project.project_path.empty()
            ? std::string(path::stem(session_.project.project_path))
            : session_.project.name;
        session_.project.autosave_path = path::join(
            paths_.recovery_dir,
            sanitize_component(base_name) + "_" + session_.session_id.to_string() + ".hola.autosave");
    }
    if (!session_.project.project_path.empty()) {
        note_recent_project(session_.project.project_path);
    }
    touch_activity();
    persist_running_marker_best_effort();
}

void LifecycleKernel::clear_project() {
    session_.project = {};
    session_.project.name = "Untitled";
    session_.project.autosave_path = path::join(
        paths_.recovery_dir,
        "untitled_" + session_.session_id.to_string() + ".hola.autosave");
    session_.playhead = Rational(0);
    session_.was_playing = false;
    touch_activity();
    persist_running_marker_best_effort();
}

void LifecycleKernel::note_project_modified(bool modified) {
    session_.project.modified = modified;
    touch_activity();
    persist_running_marker_best_effort();
}

void LifecycleKernel::note_project_saved(std::string_view project_path) {
    if (!project_path.empty()) {
        session_.project.project_path = path::normalize(project_path);
        note_recent_project(session_.project.project_path);
    }
    session_.project.modified = false;
    session_.project.last_saved_at = now_ms();
    touch_activity();
    persist_running_marker_best_effort();
}

void LifecycleKernel::note_autosave(std::string_view autosave_path) {
    session_.project.autosave_path = autosave_path.empty() ? session_.project.autosave_path
                                                           : path::normalize(autosave_path);
    session_.project.last_autosave_at = now_ms();
    touch_activity();
    persist_running_marker_best_effort();
}

void LifecycleKernel::clear_autosave() {
    session_.project.last_autosave_at = 0;
    if (!session_.project.project_path.empty()) {
        const std::string base_name = std::string(path::stem(session_.project.project_path));
        session_.project.autosave_path = path::join(
            paths_.recovery_dir,
            sanitize_component(base_name) + "_" + session_.session_id.to_string() + ".hola.autosave");
    }
    touch_activity();
    persist_running_marker_best_effort();
}

void LifecycleKernel::note_recent_project(std::string_view project_path) {
    if (project_path.empty()) {
        return;
    }
    const std::string normalized = path::normalize(project_path);
    session_.recent_projects.erase(
        std::remove(session_.recent_projects.begin(), session_.recent_projects.end(), normalized),
        session_.recent_projects.end());
    session_.recent_projects.insert(session_.recent_projects.begin(), normalized);
    const size_t keep_count =
        static_cast<size_t>((std::max<i64>)(1, config_.get_i64("runtime.keep_recent_projects", 16)));
    if (session_.recent_projects.size() > keep_count) {
        session_.recent_projects.resize(keep_count);
    }
}

Result<void> LifecycleKernel::upsert_workspace_entry(SessionWorkspaceEntry entry) {
    if (entry.entry_id.is_nil()) {
        entry.entry_id = StableId::generate();
    }
    if (!entry.primary_path.empty()) {
        entry.primary_path = path::normalize(entry.primary_path);
    }
    if (!entry.recovery_path.empty()) {
        entry.recovery_path = path::normalize(entry.recovery_path);
    }
    if (entry.surface.empty()) {
        entry.surface = session_.active_surface.empty() ? "hola.app" : session_.active_surface;
    }
    if (entry.module.empty()) {
        entry.module = "core";
    }
    if (entry.kind.empty()) {
        entry.kind = "document";
    }
    if (entry.display_name.empty()) {
        if (!entry.primary_path.empty()) {
            entry.display_name = std::string(path::stem(entry.primary_path));
        } else if (!entry.recovery_path.empty()) {
            entry.display_name = std::string(path::stem(entry.recovery_path));
        } else {
            entry.display_name = entry.kind;
        }
    }
    entry.last_touched_at = now_ms();

    auto it = session_.workspace_entries.end();
    if (!entry.binding_key.empty()) {
        it = std::find_if(session_.workspace_entries.begin(), session_.workspace_entries.end(),
            [&](const SessionWorkspaceEntry& existing) {
                return existing.binding_key == entry.binding_key;
            });
    }
    if (it == session_.workspace_entries.end()) {
        it = std::find_if(session_.workspace_entries.begin(), session_.workspace_entries.end(),
            [&](const SessionWorkspaceEntry& existing) {
                return !existing.entry_id.is_nil() && existing.entry_id == entry.entry_id;
            });
    }

    if (it == session_.workspace_entries.end()) {
        session_.workspace_entries.push_back(std::move(entry));
    } else {
        *it = std::move(entry);
    }

    touch_activity();
    persist_running_marker_best_effort();
    return {};
}

Result<void> LifecycleKernel::remove_workspace_entry(std::string_view binding_key) {
    if (binding_key.empty()) {
        return Status::invalid_argument("workspace binding key is empty", std::string(kLifecycleDomain));
    }

    const auto before = session_.workspace_entries.size();
    session_.workspace_entries.erase(
        std::remove_if(session_.workspace_entries.begin(), session_.workspace_entries.end(),
            [&](const SessionWorkspaceEntry& entry) { return entry.binding_key == binding_key; }),
        session_.workspace_entries.end());
    if (session_.workspace_entries.size() == before) {
        return Status::not_found("workspace entry not found: " + std::string(binding_key),
                                 std::string(kLifecycleDomain));
    }

    touch_activity();
    persist_running_marker_best_effort();
    return {};
}

Result<void> LifecycleKernel::remove_workspace_entry(const StableId& entry_id) {
    if (entry_id.is_nil()) {
        return Status::invalid_argument("workspace entry id is nil", std::string(kLifecycleDomain));
    }

    const auto before = session_.workspace_entries.size();
    session_.workspace_entries.erase(
        std::remove_if(session_.workspace_entries.begin(), session_.workspace_entries.end(),
            [&](const SessionWorkspaceEntry& entry) { return entry.entry_id == entry_id; }),
        session_.workspace_entries.end());
    if (session_.workspace_entries.size() == before) {
        return Status::not_found("workspace entry not found", std::string(kLifecycleDomain));
    }

    touch_activity();
    persist_running_marker_best_effort();
    return {};
}

std::optional<SessionWorkspaceEntry> LifecycleKernel::workspace_entry(std::string_view binding_key) const {
    if (binding_key.empty()) {
        return std::nullopt;
    }

    const auto it = std::find_if(session_.workspace_entries.begin(), session_.workspace_entries.end(),
        [&](const SessionWorkspaceEntry& entry) { return entry.binding_key == binding_key; });
    if (it == session_.workspace_entries.end()) {
        return std::nullopt;
    }
    return *it;
}

std::vector<SessionWorkspaceEntry> LifecycleKernel::workspace_entries_for_module(
    std::string_view module) const {
    std::vector<SessionWorkspaceEntry> entries;
    for (const auto& entry : session_.workspace_entries) {
        if (module.empty() || entry.module == module) {
            entries.push_back(entry);
        }
    }
    return entries;
}

std::vector<SessionWorkspaceEntry> LifecycleKernel::workspace_entries_for_surface(
    std::string_view surface) const {
    std::vector<SessionWorkspaceEntry> entries;
    for (const auto& entry : session_.workspace_entries) {
        if (surface.empty() || entry.surface == surface) {
            entries.push_back(entry);
        }
    }
    return entries;
}

void LifecycleKernel::set_session_fact(std::string_view key, std::string_view value) {
    if (key.empty()) {
        return;
    }

    const auto it = std::find_if(session_.facts.begin(), session_.facts.end(),
        [&](const SessionFact& fact) { return fact.key == key; });
    if (it != session_.facts.end()) {
        const std::string next_value(value);
        if (it->value == next_value) {
            return;
        }
        it->value = next_value;
        it->updated_at = now_ms();
    } else {
        SessionFact fact;
        fact.key = std::string(key);
        fact.value = std::string(value);
        fact.updated_at = now_ms();
        session_.facts.push_back(std::move(fact));
    }

    touch_activity();
    persist_running_marker_best_effort();
}

void LifecycleKernel::clear_session_fact(std::string_view key) {
    if (key.empty()) {
        return;
    }

    const auto before = session_.facts.size();
    session_.facts.erase(
        std::remove_if(session_.facts.begin(), session_.facts.end(),
            [&](const SessionFact& fact) { return fact.key == key; }),
        session_.facts.end());
    if (session_.facts.size() == before) {
        return;
    }

    touch_activity();
    persist_running_marker_best_effort();
}

std::string LifecycleKernel::session_fact(std::string_view key) const {
    const auto it = std::find_if(session_.facts.begin(), session_.facts.end(),
        [&](const SessionFact& fact) { return fact.key == key; });
    return it == session_.facts.end() ? std::string{} : it->value;
}

Result<void> LifecycleKernel::note_service_state(std::string_view name,
                                                 ServiceState state,
                                                 std::string_view detail) {
    const auto result = services_.set_state(name, state, detail);
    if (!result.ok()) {
        return result.error();
    }

    const auto registry_result =
        service_registry_.set_availability(name, default_service_version(), service_state_is_discoverable(state));
    if (!registry_result.ok() && registry_result.error().code() != StatusCode::NotFound) {
        return registry_result.error();
    }
    sync_service_snapshot();
    persist_running_marker_best_effort();
    return {};
}

Result<void> LifecycleKernel::note_service_heartbeat(std::string_view name,
                                                     std::string_view detail) {
    if (!detail.empty()) {
        const auto detail_result = services_.set_detail(name, detail);
        if (!detail_result.ok()) {
            return detail_result.error();
        }
    }
    const auto heartbeat_result = services_.note_heartbeat(name);
    if (!heartbeat_result.ok()) {
        return heartbeat_result.error();
    }
    sync_service_snapshot();
    persist_running_marker_best_effort(false);
    return {};
}

Result<void> LifecycleKernel::advertise_service(ServiceRegistration registration) {
    const std::string name = registration.name;
    const SemanticVersion version = registration.version;
    const auto result = service_registry_.register_service(registration);
    if (!result.ok()) {
        if (result.error().code() != StatusCode::AlreadyExists) {
            return result.error();
        }

        HOLA_TRY(service_registry_.unregister_service(name, version));
        HOLA_TRY(service_registry_.register_service(std::move(registration)));
    }
    touch_activity();
    persist_running_marker_best_effort();
    return {};
}

Result<void> LifecycleKernel::withdraw_service(std::string_view name,
                                               const SemanticVersion& version) {
    HOLA_TRY(service_registry_.unregister_service(name, version));
    touch_activity();
    persist_running_marker_best_effort();
    return {};
}

Result<void> LifecycleKernel::set_service_availability(std::string_view name,
                                                       const SemanticVersion& version,
                                                       bool available) {
    HOLA_TRY(service_registry_.set_availability(name, version, available));
    touch_activity();
    persist_running_marker_best_effort(false);
    return {};
}

std::optional<ServiceRegistration> LifecycleKernel::resolve_service(
    std::string_view name,
    std::optional<SemanticVersion> minimum_version) const {
    return service_registry_.resolve(name, minimum_version);
}

std::vector<ServiceRegistration> LifecycleKernel::discover_services_by_contract(
    std::string_view contract,
    std::optional<SemanticVersion> minimum_version) const {
    return service_registry_.find_by_contract(contract, minimum_version);
}

std::vector<ServiceRegistration> LifecycleKernel::discover_services_by_capability(
    std::string_view capability) const {
    return service_registry_.find_by_capability(capability);
}

Result<void> LifecycleKernel::upsert_module_record(ModuleAssemblyRecord record) {
    if (record.key.empty()) {
        return Status::invalid_argument("module record key is empty", std::string(kLifecycleDomain));
    }

    if (record.module.empty()) {
        record.module = "core";
    }
    if (record.component.empty()) {
        record.component = record.key;
    }
    record.updated_at = now_ms();

    auto it = std::find_if(session_.module_records.begin(), session_.module_records.end(),
        [&](const ModuleAssemblyRecord& existing) {
            return existing.key == record.key;
        });
    if (it == session_.module_records.end()) {
        session_.module_records.push_back(std::move(record));
    } else {
        *it = std::move(record);
    }

    touch_activity();
    persist_running_marker_best_effort();
    return {};
}

Result<void> LifecycleKernel::remove_module_record(std::string_view key) {
    if (key.empty()) {
        return Status::invalid_argument("module record key is empty", std::string(kLifecycleDomain));
    }

    const auto before = session_.module_records.size();
    session_.module_records.erase(
        std::remove_if(session_.module_records.begin(), session_.module_records.end(),
            [&](const ModuleAssemblyRecord& record) { return record.key == key; }),
        session_.module_records.end());
    if (session_.module_records.size() == before) {
        return Status::not_found("module record not found: " + std::string(key),
                                 std::string(kLifecycleDomain));
    }

    touch_activity();
    persist_running_marker_best_effort();
    return {};
}

std::optional<ModuleAssemblyRecord> LifecycleKernel::module_record(std::string_view key) const {
    const auto it = std::find_if(session_.module_records.begin(), session_.module_records.end(),
        [&](const ModuleAssemblyRecord& record) { return record.key == key; });
    if (it == session_.module_records.end()) {
        return std::nullopt;
    }
    return *it;
}

std::vector<ModuleAssemblyRecord> LifecycleKernel::module_records_for_module(
    std::string_view module) const {
    std::vector<ModuleAssemblyRecord> records;
    for (const auto& record : session_.module_records) {
        if (module.empty() || record.module == module) {
            records.push_back(record);
        }
    }
    return records;
}

bool LifecycleKernel::should_autosave(i64 interval_seconds) const {
    if (!launch_started_) {
        return false;
    }
    if (!session_.project.modified || session_.project.autosave_path.empty()) {
        return false;
    }
    const i64 threshold_ms = (std::max<i64>)(1, interval_seconds) * 1000;
    const i64 last_write =
        (std::max)(session_.project.last_autosave_at, session_.project.last_saved_at);
    return now_ms() - last_write >= threshold_ms;
}

bool LifecycleKernel::has_recovery_work() const {
    return recovery_.unclean_shutdown ||
           !recovery_.recovery_project_path.empty() ||
           !recovery_.restore_entries.empty() ||
           !recovery_.crash_reports.empty();
}

bool LifecycleKernel::previous_session_was_unclean() const {
    return recovery_.unclean_shutdown;
}

std::string LifecycleKernel::suggest_restore_project_path() const {
    if (!launch_request_.requested_project_path.empty()) {
        return path::normalize(launch_request_.requested_project_path);
    }
    if (!launch_request_.restore_previous_session) {
        return {};
    }
    if (recovery_.restore_project_path.empty()) {
        if (const auto* entry = find_project_entry(recovery_.restore_entries, false)) {
            return path::normalize(entry->primary_path);
        }
    }
    return recovery_.restore_project_path;
}

std::string LifecycleKernel::suggest_recovery_project_path() const {
    if (launch_request_.suppress_recovery) {
        return {};
    }
    if (recovery_.recovery_project_path.empty()) {
        if (const auto* entry = find_project_entry(recovery_.restore_entries, true)) {
            return path::normalize(entry->recovery_path);
        }
    }
    return recovery_.recovery_project_path;
}

SessionRestorePlan LifecycleKernel::build_restore_plan() const {
    SessionRestorePlan plan;
    plan.surface = recovery_.restore_surface.empty()
        ? resolved_launch_surface(launch_request_, {})
        : resolved_launch_surface(launch_request_, recovery_.restore_surface);
    plan.previous_session_unclean = recovery_.unclean_shutdown;
    plan.workspace_entries = recovery_.restore_entries;
    plan.crash_reports = recovery_.crash_reports;
    plan.service_registry_snapshot_path = recovery_.service_registry_snapshot_path;
    plan.service_registrations = recovery_.service_registrations;
    plan.service_registry_load_error = recovery_.service_registry_load_error;

    if (!launch_request_.requested_project_path.empty()) {
        plan.startup_path = path::normalize(launch_request_.requested_project_path);
        return plan;
    }

    if (!launch_request_.suppress_recovery) {
        if (!recovery_.recovery_project_path.empty()) {
            plan.startup_path = recovery_.recovery_project_path;
            plan.fallback_path = recovery_.restore_project_path;
            plan.use_recovery = true;
            return plan;
        }
        if (const auto* entry = find_project_entry(recovery_.restore_entries, true)) {
            plan.startup_path = path::normalize(entry->recovery_path);
            plan.fallback_path = path::normalize(entry->primary_path);
            plan.use_recovery = !plan.startup_path.empty();
            if (plan.use_recovery) {
                return plan;
            }
        }
    }

    if (!launch_request_.restore_previous_session) {
        return plan;
    }

    if (!recovery_.restore_project_path.empty()) {
        plan.startup_path = recovery_.restore_project_path;
        return plan;
    }

    if (const auto* entry = find_project_entry(recovery_.restore_entries, false)) {
        plan.startup_path = path::normalize(entry->primary_path);
    }
    return plan;
}

const SessionSnapshot& LifecycleKernel::session() const {
    const_cast<LifecycleKernel*>(this)->sync_service_snapshot();
    return session_;
}

Result<void> LifecycleKernel::resolve_paths() {
    paths_.executable_path = detect_executable_path();
    paths_.executable_dir = paths_.executable_path.empty() ? detect_current_directory()
                                                           : std::string(path::parent(paths_.executable_path));
    paths_.working_dir = detect_current_directory();

    const std::string override_root = read_env("HOLA_HOME");
    const std::string portable_from_workdir = path::join(paths_.working_dir, ".hola_portable");
    const std::string portable_from_exe = path::join(paths_.executable_dir, ".hola_portable");

    if (!override_root.empty()) {
        paths_.runtime_root = path::normalize(override_root);
    } else if (path::is_directory(portable_from_workdir)) {
        paths_.runtime_root = portable_from_workdir;
    } else if (path::is_directory(portable_from_exe)) {
        paths_.runtime_root = portable_from_exe;
    } else {
#ifdef HOLA_PLATFORM_WINDOWS
        std::string local_app_data = read_env("LOCALAPPDATA");
        if (local_app_data.empty()) {
            local_app_data = paths_.working_dir;
        }
        paths_.runtime_root = path::join(local_app_data, "Hola");
#else
        std::string home = read_env("HOME");
        if (home.empty()) {
            home = paths_.working_dir;
        }
        paths_.runtime_root = path::join(home, ".hola");
#endif
    }

    paths_.config_dir = path::join(paths_.runtime_root, "config");
    paths_.state_dir = path::join(paths_.runtime_root, "state");
    paths_.cache_dir = path::join(paths_.runtime_root, "cache");
    paths_.recovery_dir = path::join(paths_.runtime_root, "recovery");
    paths_.crash_dir = path::join(paths_.runtime_root, "crash");

    HOLA_TRY(path::create_directories(paths_.runtime_root));
    HOLA_TRY(path::create_directories(paths_.config_dir));
    HOLA_TRY(path::create_directories(paths_.state_dir));
    HOLA_TRY(path::create_directories(paths_.cache_dir));
    HOLA_TRY(path::create_directories(paths_.recovery_dir));
    HOLA_TRY(path::create_directories(paths_.crash_dir));
    return {};
}

Result<void> LifecycleKernel::load_runtime_config() {
    set_default_runtime_config(config_);
    const std::string user_config_path = path::join(paths_.config_dir, kUserConfigName);
    if (path::is_file(user_config_path)) {
        HOLA_TRY(config_.load_file(user_config_path, Config::Layer::User));
    }
    return {};
}

void LifecycleKernel::apply_runtime_launch_defaults() {
    if (!launch_request_.restore_previous_session_overridden) {
        launch_request_.restore_previous_session =
            config_.get_bool("runtime.restore_previous_session",
                             launch_request_.restore_previous_session);
    }
}

Result<void> LifecycleKernel::inspect_previous_state() {
    recovery_ = {};

    const std::string session_file = path::join(paths_.state_dir, kSessionFileName);
    const std::string running_marker = path::join(paths_.state_dir, kRunningMarkerName);
    const std::string service_registry_snapshot =
        path::join(paths_.state_dir, kServiceRegistrySnapshotName);

    SessionSnapshot previous_session;
    bool has_previous_session = false;
    if (path::is_file(session_file)) {
        const auto data = io::read_text_file(session_file);
        if (data.ok()) {
            const auto parsed = deserialize_session_snapshot(data.value());
            if (parsed.ok()) {
                previous_session = parsed.value();
                has_previous_session = true;
            }
        }
    }

    SessionSnapshot running_session;
    bool has_running_session = false;
    if (path::is_file(running_marker)) {
        recovery_.unclean_shutdown = true;
        const auto data = io::read_text_file(running_marker);
        if (data.ok()) {
            const auto parsed = deserialize_session_snapshot(data.value());
            if (parsed.ok()) {
                running_session = parsed.value();
                has_running_session = true;
            }
        }
    }

    const SessionSnapshot* source = has_running_session ? &running_session :
                                    has_previous_session ? &previous_session : nullptr;
    if (source != nullptr) {
        recovery_.restore_project_path = source->project.project_path;
        recovery_.restore_surface = source->active_surface;
        recovery_.restore_entries = source->workspace_entries;
        recovery_.carried_session_facts = collect_recovery_session_facts(*source);
        if (recovery_.restore_project_path.empty()) {
            if (const auto* entry = find_project_entry(recovery_.restore_entries, false)) {
                recovery_.restore_project_path = path::normalize(entry->primary_path);
            }
        }
        if (recovery_.unclean_shutdown &&
            source->project.modified &&
            !source->project.autosave_path.empty() &&
            path::is_file(source->project.autosave_path)) {
            recovery_.recovery_project_path = source->project.autosave_path;
        } else if (recovery_.unclean_shutdown &&
                   recovery_.recovery_project_path.empty()) {
            if (const auto* entry = find_project_entry(recovery_.restore_entries, true)) {
                if (path::is_file(entry->recovery_path)) {
                    recovery_.recovery_project_path = path::normalize(entry->recovery_path);
                }
            }
        }
    }

    if (path::is_file(service_registry_snapshot)) {
        recovery_.service_registry_snapshot_path = path::normalize(service_registry_snapshot);
        const auto recovered_services =
            load_service_registry_snapshot_entries(service_registry_snapshot);
        if (recovered_services.ok()) {
            recovery_.service_registrations = std::move(recovered_services).value();
        } else {
            recovery_.service_registry_load_error =
                recovered_services.error().to_string();
        }
    }

    recovery_.crash_reports = list_json_files(paths_.crash_dir);
    return {};
}

Result<void> LifecycleKernel::claim_primary_instance() {
    HOLA_TRY(path::create_directories(launch_requests_directory(paths_)));
    HOLA_TRY(path::create_directories(launch_acks_directory(paths_)));
    cleanup_stale_launch_artifacts(paths_);

#ifdef HOLA_PLATFORM_WINDOWS
    const std::string mutex_name =
        "Local\\Hola.Instance." + hex_u64(hash_string(paths_.runtime_root + "|hola"));
    HANDLE handle = CreateMutexA(nullptr, FALSE, mutex_name.c_str());
    if (handle == nullptr) {
        return Status::io_error("failed to create primary instance mutex",
                                std::string(kLifecycleDomain));
    }
    primary_instance_handle_ = handle;
    primary_instance_ = GetLastError() != ERROR_ALREADY_EXISTS;
#else
    const std::string lock_path = path::join(paths_.state_dir, "primary_instance.lock");
    std::error_code ec;
    const bool created = std::filesystem::create_directory(std::filesystem::path(lock_path), ec);
    if (ec) {
        return Status::io_error("failed to create primary instance lock: " + ec.message(),
                                std::string(kLifecycleDomain));
    }
    primary_instance_ = created;
    primary_instance_handle_ = created ? this : nullptr;
#endif

    return {};
}

Result<LaunchDisposition> LifecycleKernel::forward_launch_to_primary() {
    LaunchActivationRequest request;
    request.request_id = StableId::generate();
    request.created_at = now_ms();
    request.sender_process_id = environment_.process_id;
    request.application_name = launch_request_.application_name.empty()
        ? "Hola"
        : launch_request_.application_name;
    request.working_dir = environment_.working_dir;
    request.requested_project_path = resolve_forwarded_project_path(
        launch_request_.requested_project_path,
        request.working_dir);
    request.command_line = launch_request_.command_line;
    request.restore_previous_session = launch_request_.restore_previous_session;
    request.suppress_recovery = launch_request_.suppress_recovery;
    request.safe_mode = launch_request_.safe_mode;
    request.headless = launch_request_.headless;

    const std::string request_path = launch_request_path(paths_, request.request_id);
    const auto write_result = io::write_text_file(request_path, launch_activation_request_to_json(request));
    if (!write_result.ok()) {
        release_primary_instance();
        return write_result.error();
    }

    const std::string ack_path = launch_ack_path(paths_, request.request_id);
    const i64 deadline = now_ms() + kLaunchAckWaitMs;
    while (now_ms() < deadline) {
        if (path::is_file(ack_path)) {
            const auto ack_data = io::read_text_file(ack_path);
            if (!ack_data.ok()) {
                release_primary_instance();
                return ack_data.error();
            }
            const auto ack = launch_activation_ack_from_json(ack_data.value());
            const auto remove_ack_result = remove_file_if_exists(ack_path);
            if (!remove_ack_result.ok()) {
                HOLA_WARN("LifecycleKernel: failed to clear launch ack '%s': %s",
                          ack_path.c_str(),
                          remove_ack_result.error().to_string().c_str());
            }
            release_primary_instance();
            if (!ack.ok()) {
                return ack.error();
            }
            if (!ack.value().accepted) {
                return Status::failed_precondition(
                    ack.value().detail.empty()
                        ? "primary instance rejected forwarded launch"
                        : ack.value().detail,
                    std::string(kLifecycleDomain));
            }
            return LaunchDisposition::ForwardedToPrimary;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }

    HOLA_INFO("LifecycleKernel: queued launch request %s for primary instance",
              request.request_id.to_string().c_str());
    release_primary_instance();
    return LaunchDisposition::ForwardedToPrimary;
}

Result<void> LifecycleKernel::write_running_marker() {
    sync_service_snapshot();
    const std::string marker_path = path::join(paths_.state_dir, kRunningMarkerName);
    const auto json = serialize_session_snapshot(session_);
    HOLA_TRY(json);
    HOLA_TRY(io::write_text_file(marker_path, json.value()));
    HOLA_TRY(write_service_registry_snapshot());
    last_running_marker_write_at_ = now_ms();
    return {};
}

Result<void> LifecycleKernel::write_session_snapshot() {
    sync_service_snapshot();
    const std::string session_path = path::join(paths_.state_dir, kSessionFileName);
    const auto json = serialize_session_snapshot(session_);
    HOLA_TRY(json);
    HOLA_TRY(io::write_text_file(session_path, json.value()));
    return write_service_registry_snapshot();
}

Result<void> LifecycleKernel::write_service_registry_snapshot() {
    const std::string snapshot_path = path::join(paths_.state_dir, kServiceRegistrySnapshotName);
    const auto json = service_registry_.save_snapshot();
    HOLA_TRY(json);
    return io::write_text_file(snapshot_path, json.value());
}

Result<void> LifecycleKernel::clear_running_marker() {
    const std::string marker_path = path::join(paths_.state_dir, kRunningMarkerName);
    if (!path::is_file(marker_path)) {
        last_running_marker_write_at_ = 0;
        return {};
    }

    std::error_code ec;
    std::filesystem::remove(std::filesystem::path(marker_path), ec);
    if (ec) {
        return Status::io_error("failed to remove running marker: " + ec.message(),
                                std::string(kLifecycleDomain));
    }
    last_running_marker_write_at_ = 0;
    return {};
}

void LifecycleKernel::release_primary_instance() {
#ifdef HOLA_PLATFORM_WINDOWS
    if (primary_instance_handle_ != nullptr) {
        CloseHandle(reinterpret_cast<HANDLE>(primary_instance_handle_));
        primary_instance_handle_ = nullptr;
    }
#else
    if (primary_instance_handle_ != nullptr) {
        const std::string lock_path = path::join(paths_.state_dir, "primary_instance.lock");
        std::error_code ec;
        std::filesystem::remove(std::filesystem::path(lock_path), ec);
        primary_instance_handle_ = nullptr;
    }
#endif
}

void LifecycleKernel::initialize_default_services() {
    const bool safe_mode = launch_request_.safe_mode;
    const std::vector<ServiceDescriptor> descriptors = {
        {"main", ServiceRole::MainProcess, true, false, ServiceState::Starting},
        {"render", ServiceRole::RenderProcess, true, true, ServiceState::Starting},
        {"audio", ServiceRole::AudioProcess, false, true, safe_mode ? ServiceState::Disabled : ServiceState::Planned},
        {"codec", ServiceRole::CodecProcess, false, true, safe_mode ? ServiceState::Disabled : ServiceState::Planned},
        {"ai", ServiceRole::AiProcess, false, true, safe_mode ? ServiceState::Disabled : ServiceState::Planned},
        {"collaboration", ServiceRole::CollaborationProcess, false, true, safe_mode ? ServiceState::Disabled : ServiceState::Planned},
    };

    for (const auto& descriptor : descriptors) {
        const auto result = services_.register_service(descriptor);
        if (!result.ok()) {
            HOLA_WARN("LifecycleKernel: service registration failed for '%s': %s",
                      descriptor.name.c_str(), result.error().to_string().c_str());
        }

        const auto advertise_result = service_registry_.register_service(
            default_service_registration(descriptor));
        if (!advertise_result.ok()) {
            HOLA_WARN("LifecycleKernel: service discovery registration failed for '%s': %s",
                      descriptor.name.c_str(), advertise_result.error().to_string().c_str());
        }
    }
}

void LifecycleKernel::sync_service_snapshot() {
    session_.services = services_.snapshot();
}

void LifecycleKernel::touch_activity() {
    session_.last_activity_at = now_ms();
}

void LifecycleKernel::persist_running_marker_best_effort(bool force) {
    if (!launch_started_ || shutdown_started_) {
        return;
    }
    if (!force) {
        const i64 checkpoint_interval_ms = (std::max<i64>)(
            0,
            config_.get_i64("runtime.session_checkpoint_interval_ms", 5000));
        if (checkpoint_interval_ms > 0 &&
            last_running_marker_write_at_ > 0 &&
            now_ms() - last_running_marker_write_at_ < checkpoint_interval_ms) {
            return;
        }
    }

    const auto result = write_running_marker();
    if (!result.ok()) {
        HOLA_WARN("LifecycleKernel: failed to update running marker: %s",
                  result.error().to_string().c_str());
    }
}

} // namespace hola::core
