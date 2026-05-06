#pragma once

#include "hola/core/config.h"
#include "hola/core/rational.h"
#include "hola/core/service_registry.h"
#include "hola/core/stable_id.h"
#include "hola/core/status.h"
#include "hola/core/types.h"

#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hola::core {

enum class BootStage : i32 {
    Idle = 0,
    Paths,
    Environment,
    Config,
    Recovery,
    Services,
    Graphics,
    WindowSystem,
    SessionRestore,
    Running,
    Shutdown,
};

enum class ExitKind : i32 {
    Unknown = 0,
    Clean,
    Crash,
    Forced,
    Restart,
};

enum class LaunchDisposition : i32 {
    Primary = 0,
    ForwardedToPrimary,
};

enum class ServiceRole : i32 {
    MainProcess = 0,
    RenderProcess,
    AudioProcess,
    CodecProcess,
    AiProcess,
    CollaborationProcess,
};

enum class ServiceState : i32 {
    Planned = 0,
    Starting,
    Running,
    Degraded,
    Failed,
    Stopped,
    Disabled,
};

enum class ModuleAssemblyState : i32 {
    Planned = 0,
    Starting,
    Ready,
    Degraded,
    Failed,
    Stopped,
    Disabled,
};

struct BootRecord {
    BootStage stage = BootStage::Idle;
    i64 started_at = 0;
    i64 finished_at = 0;
    bool success = false;
    std::string detail;
};

struct RuntimePaths {
    std::string executable_path;
    std::string executable_dir;
    std::string working_dir;
    std::string runtime_root;
    std::string config_dir;
    std::string state_dir;
    std::string cache_dir;
    std::string recovery_dir;
    std::string crash_dir;
};

struct EnvironmentSnapshot {
    i64 launch_timestamp = 0;
    i64 process_id = 0;
    i32 cpu_count = 0;
    std::string os_name;
    std::string user_name;
    std::string host_name;
    std::string executable_path;
    std::string working_dir;
    bool portable_mode = false;
    bool debugger_attached = false;
    std::vector<std::string> command_line;
};

struct LaunchRequest {
    std::string application_name = "Hola";
    std::string requested_project_path;
    std::vector<std::string> command_line;
    bool restore_previous_session = true;
    bool restore_previous_session_overridden = false;
    bool suppress_recovery = false;
    bool safe_mode = false;
    bool headless = false;
};

struct LaunchActivationRequest {
    StableId request_id;
    i64 created_at = 0;
    i64 sender_process_id = 0;
    std::string application_name = "Hola";
    std::string requested_project_path;
    std::string working_dir;
    std::vector<std::string> command_line;
    bool restore_previous_session = true;
    bool suppress_recovery = false;
    bool safe_mode = false;
    bool headless = false;
};

struct ServiceDescriptor {
    std::string name;
    ServiceRole role = ServiceRole::MainProcess;
    bool required = true;
    bool restartable = true;
    ServiceState initial_state = ServiceState::Planned;
};

struct ServiceRecord {
    std::string name;
    ServiceRole role = ServiceRole::MainProcess;
    ServiceState state = ServiceState::Planned;
    bool required = true;
    bool restartable = true;
    i32 restart_count = 0;
    i64 last_heartbeat_at = 0;
    std::string detail;
};

struct ModuleAssemblyRecord {
    std::string key;
    std::string module;
    std::string component;
    ModuleAssemblyState state = ModuleAssemblyState::Planned;
    bool required = true;
    i64 updated_at = 0;
    std::string detail;
};

struct ProjectSessionState {
    StableId project_id;
    std::string name = "Untitled";
    std::string project_path;
    std::string autosave_path;
    bool modified = false;
    i64 last_saved_at = 0;
    i64 last_autosave_at = 0;
};

struct SessionFact {
    std::string key;
    std::string value;
    i64 updated_at = 0;
};

struct SessionWorkspaceEntry {
    StableId entry_id;
    std::string binding_key;
    std::string module;
    std::string surface;
    std::string kind;
    std::string display_name;
    std::string primary_path;
    std::string recovery_path;
    bool modified = false;
    bool restore_on_launch = true;
    u32 last_recovered = 0;
    i64 last_touched_at = 0;
    std::string metadata_json;
};

struct RecoveryState {
    bool unclean_shutdown = false;
    std::string restore_project_path;
    std::string recovery_project_path;
    std::string restore_surface;
    std::vector<SessionWorkspaceEntry> restore_entries;
    std::vector<SessionFact> carried_session_facts;
    std::vector<std::string> crash_reports;
    std::string service_registry_snapshot_path;
    std::vector<ServiceRegistration> service_registrations;
    std::string service_registry_load_error;
};

struct SessionRestorePlan {
    std::string surface = "hola.app";
    std::string startup_path;
    std::string fallback_path;
    bool use_recovery = false;
    bool previous_session_unclean = false;
    std::vector<SessionWorkspaceEntry> workspace_entries;
    std::vector<std::string> crash_reports;
    std::string service_registry_snapshot_path;
    std::vector<ServiceRegistration> service_registrations;
    std::string service_registry_load_error;
};

struct SessionSnapshot {
    StableId session_id;
    i64 schema_version = 3;
    i64 launch_started_at = 0;
    i64 last_activity_at = 0;
    ExitKind last_exit = ExitKind::Unknown;
    std::string last_action = "launch.begin";
    std::string active_surface = "hola.app";
    Rational playhead;
    bool was_playing = false;
    ProjectSessionState project;
    std::vector<std::string> recent_projects;
    std::vector<SessionWorkspaceEntry> workspace_entries;
    std::vector<SessionFact> facts;
    std::vector<ServiceRecord> services;
    std::vector<ModuleAssemblyRecord> module_records;
    std::vector<BootRecord> boot_records;
};

Result<std::string> serialize_session_snapshot(const SessionSnapshot& session);
Result<SessionSnapshot> deserialize_session_snapshot(std::string_view json);

class ProcessSupervisor {
public:
    Result<void> register_service(const ServiceDescriptor& descriptor);
    Result<void> set_state(std::string_view name, ServiceState state, std::string_view detail = {});
    Result<void> set_detail(std::string_view name, std::string_view detail);
    Result<void> note_heartbeat(std::string_view name);
    Result<void> request_restart(std::string_view name, std::string_view detail = {});
    std::optional<ServiceRecord> find_service(std::string_view name) const;
    std::vector<ServiceRecord> services_for_role(ServiceRole role) const;
    std::vector<ServiceRecord> snapshot() const;
    bool has_service(std::string_view name) const;
    void clear();

private:
    ServiceRecord* find_unlocked(std::string_view name);
    const ServiceRecord* find_unlocked(std::string_view name) const;

    mutable std::mutex mutex_;
    std::vector<ServiceRecord> services_;
};

class LifecycleKernel {
public:
    LifecycleKernel();
    ~LifecycleKernel();

    Result<LaunchDisposition> begin_launch(const LaunchRequest& request);
    Result<void> finish_launch();
    Result<void> begin_shutdown(ExitKind exit_kind, std::string_view last_action = {});
    Result<void> finish_shutdown();

    bool is_primary_instance() const { return primary_instance_; }
    Result<std::vector<LaunchActivationRequest>> poll_launch_requests();
    Result<void> acknowledge_launch_request(const StableId& request_id,
                                           bool accepted,
                                           std::string_view detail = {});

    void begin_boot_stage(BootStage stage, std::string_view detail = {});
    void end_boot_stage(bool success, std::string_view detail = {});

    void note_action(std::string_view action);
    void set_active_surface(std::string_view surface);
    void set_playback_state(const Rational& playhead, bool is_playing);
    Result<void> checkpoint_session();
    void bind_project(const StableId& project_id,
                      std::string_view name,
                      std::string_view project_path,
                      bool modified);
    void clear_project();
    void note_project_modified(bool modified);
    void note_project_saved(std::string_view project_path);
    void note_autosave(std::string_view autosave_path);
    void clear_autosave();
    void note_recent_project(std::string_view project_path);
    Result<void> upsert_workspace_entry(SessionWorkspaceEntry entry);
    Result<void> remove_workspace_entry(std::string_view binding_key);
    Result<void> remove_workspace_entry(const StableId& entry_id);
    std::optional<SessionWorkspaceEntry> workspace_entry(std::string_view binding_key) const;
    std::vector<SessionWorkspaceEntry> workspace_entries_for_module(std::string_view module) const;
    std::vector<SessionWorkspaceEntry> workspace_entries_for_surface(std::string_view surface) const;
    void set_session_fact(std::string_view key, std::string_view value);
    void clear_session_fact(std::string_view key);
    std::string session_fact(std::string_view key) const;
    Result<void> note_service_state(std::string_view name,
                                    ServiceState state,
                                    std::string_view detail = {});
    Result<void> note_service_heartbeat(std::string_view name,
                                        std::string_view detail = {});
    Result<void> advertise_service(ServiceRegistration registration);
    Result<void> withdraw_service(std::string_view name, const SemanticVersion& version);
    Result<void> set_service_availability(std::string_view name,
                                          const SemanticVersion& version,
                                          bool available);
    std::optional<ServiceRegistration> resolve_service(
        std::string_view name,
        std::optional<SemanticVersion> minimum_version = std::nullopt) const;
    std::vector<ServiceRegistration> discover_services_by_contract(
        std::string_view contract,
        std::optional<SemanticVersion> minimum_version = std::nullopt) const;
    std::vector<ServiceRegistration> discover_services_by_capability(
        std::string_view capability) const;
    Result<void> upsert_module_record(ModuleAssemblyRecord record);
    Result<void> remove_module_record(std::string_view key);
    std::optional<ModuleAssemblyRecord> module_record(std::string_view key) const;
    std::vector<ModuleAssemblyRecord> module_records_for_module(std::string_view module) const;

    bool should_autosave(i64 interval_seconds) const;
    bool has_recovery_work() const;
    bool previous_session_was_unclean() const;
    std::string suggest_restore_project_path() const;
    std::string suggest_recovery_project_path() const;
    SessionRestorePlan build_restore_plan() const;

    const RuntimePaths& paths() const { return paths_; }
    const EnvironmentSnapshot& environment() const { return environment_; }
    const RecoveryState& recovery() const { return recovery_; }
    const SessionSnapshot& session() const;
    const Config& config() const { return config_; }
    Config& config() { return config_; }
    ProcessSupervisor& services() { return services_; }
    const ProcessSupervisor& services() const { return services_; }
    ServiceRegistry& service_registry() { return service_registry_; }
    const ServiceRegistry& service_registry() const { return service_registry_; }

private:
    Result<void> resolve_paths();
    Result<void> load_runtime_config();
    void apply_runtime_launch_defaults();
    Result<void> inspect_previous_state();
    Result<void> claim_primary_instance();
    Result<void> write_running_marker();
    Result<void> write_session_snapshot();
    Result<void> write_service_registry_snapshot();
    Result<void> clear_running_marker();
    Result<LaunchDisposition> forward_launch_to_primary();
    void release_primary_instance();

    void initialize_default_services();
    void sync_service_snapshot();
    void touch_activity();
    void persist_running_marker_best_effort(bool force = true);

    RuntimePaths paths_;
    EnvironmentSnapshot environment_;
    LaunchRequest launch_request_;
    RecoveryState recovery_;
    SessionSnapshot session_;
    Config config_;
    ProcessSupervisor services_;
    ServiceRegistry service_registry_;
    i32 active_boot_index_ = -1;
    i64 last_running_marker_write_at_ = 0;
    bool launch_started_ = false;
    bool shutdown_started_ = false;
    bool primary_instance_ = true;
    void* primary_instance_handle_ = nullptr;
};

} // namespace hola::core
