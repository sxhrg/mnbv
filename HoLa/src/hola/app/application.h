#pragma once

#include "hola/app/app_config.h"
#include "hola/color/color_manager.h"
#include "hola/app/workspace_restore.h"
#include "hola/core/asset_id.h"
#include "hola/core/logger.h"
#include "hola/core/semantic_version.h"
#include "hola/core/stable_id.h"
#include "hola/core/types.h"
#include "hola/ide/command_palette.h"
#include "hola/media/media_io.h"
#include "hola/node/graph.h"
#include "hola/ofx/ofx_host.h"
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hola {

namespace core {
class LifecycleKernel;
struct LaunchActivationRequest;
}

class GpuDevice;
class TimelineNode;
class UiManager;
class Window;
using WindowPtr = std::shared_ptr<Window>;

namespace app {
class SessionRuntime;
class PluginCatalog;

struct ForwardedForegroundActivationRequest {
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
    std::string reason;
};
}

class Project {
public:
    Project();
    ~Project();

    std::string name() const { return name_; }
    void set_name(const std::string& n) { name_ = n; }

    std::string path() const { return path_; }
    void set_path(const std::string& p) { path_ = p; }

    const StableId& project_id() const { return project_id_; }
    const SemanticVersion& file_version() const { return file_version_; }

    NodeGraph& graph() { return graph_; }
    const NodeGraph& graph() const { return graph_; }

    TimelineNode* timeline() { return timeline_.get(); }
    const TimelineNode* timeline() const { return timeline_.get(); }

    VideoParams video_params() const;
    AudioParams audio_params() const;
    Rational frame_rate() const;

    AssetRegistry& assets() { return assets_; }
    const AssetRegistry& assets() const { return assets_; }

    Result<StableId> import_asset_result(const std::string& path);
    bool import_asset(const std::string& path);

    Result<void> save_result(const std::string& path);
    Result<void> autosave_result(const std::string& path);
    Result<void> load_result(const std::string& path);
    bool save(const std::string& path);
    bool autosave(const std::string& path);
    bool load(const std::string& path);

    void reset();

    bool is_modified() const { return modified_; }
    void set_modified(bool v) { modified_ = v; }

    Signal<> project_changed;

private:
    Result<void> write_project_file(const std::string& path, bool commit_path, bool clear_modified);

    std::string name_ = "Untitled";
    std::string path_;
    StableId project_id_;
    SemanticVersion file_version_;
    AssetRegistry assets_;
    NodeGraph graph_;
    std::shared_ptr<TimelineNode> timeline_;
    bool modified_ = false;
};

class Application {
public:
    Application();
    ~Application();

    bool init(const AppConfig& config = {});
    int run();
    void shutdown();

    GpuDevice* gpu() { return gpu_.get(); }
    ColorManager* color_manager() { return &color_mgr_; }
    OfxHost* ofx_host() { return &ofx_host_; }
    UiManager* ui_manager() { return ui_mgr_; }
    Project* project() { return &project_; }
    core::LifecycleKernel* lifecycle();
    const core::LifecycleKernel* lifecycle() const;
    app::WorkspaceRestoreCatalog& workspace_restore() { return workspace_restore_; }
    const app::WorkspaceRestoreCatalog& workspace_restore() const { return workspace_restore_; }
    notebook::NotebookSessionContextHost& notebook_context_host() { return notebook_context_host_; }
    const notebook::NotebookSessionContextHost& notebook_context_host() const {
        return notebook_context_host_;
    }
    ide::EditorCommandContextHost& editor_command_context_host() {
        return editor_command_context_host_;
    }
    const ide::EditorCommandContextHost& editor_command_context_host() const {
        return editor_command_context_host_;
    }
    app::AnimationWorkspaceContextHost& animation_workspace_context_host() {
        return animation_workspace_context_host_;
    }
    const app::AnimationWorkspaceContextHost& animation_workspace_context_host() const {
        return animation_workspace_context_host_;
    }
    Result<void> activate_notebook_context(std::string_view binding_key,
                                           std::string_view panel_host);
    Result<void> activate_editor_context(std::string_view binding_key,
                                         std::string_view panel_host);
    Result<void> activate_animation_context(std::string_view binding_key,
                                            std::string_view panel_host);
    bool has_pending_forwarded_activation_request() const;
    std::optional<app::ForwardedForegroundActivationRequest>
    consume_pending_forwarded_activation_request();

    bool new_project();
    Result<void> open_project_result(const std::string& path);
    Result<void> save_project_result();
    Result<void> save_project_as_result(const std::string& path);
    Result<void> import_media_result(const std::string& path);
    Result<void> export_media_result(const Encoder::Config& config);
    bool open_project(const std::string& path);
    bool save_project();
    bool save_project_as(const std::string& path);

    bool import_media(const std::string& path);
    bool export_media(const Encoder::Config& config);

    void play();
    void pause();
    void stop();
    void seek(const Rational& time);
    void request_exit();
    bool is_playing() const { return playing_; }
    Rational playhead() const { return playhead_; }

    static Application& instance();

private:
    void main_loop_tick();
    void update_playback();
    void render_current_frame();
    void heartbeat_runtime_services();
    void maybe_publish_runtime_health_report();
    void sync_active_workspace_context_facts();
    void sync_lifecycle_state();
    void sync_crash_context();
    i64 effective_autosave_interval_seconds() const;
    i64 effective_session_checkpoint_interval_ms() const;
    i64 effective_health_report_interval_ms() const;
    i64 effective_run_until_idle_ms() const;
    i64 effective_run_loop_sleep_ms() const;
    void maybe_autosave_project();
    void maybe_checkpoint_session();
    void process_pending_forwarded_activation_request();
    void replay_active_workspace_context_for_forwarded_activation();
    Result<void> force_recovery_autosave(std::string_view action);
    void process_forwarded_launches();
    void sync_pending_forwarded_activation_facts();
    void restore_pending_forwarded_activation_request();
    void clear_pending_forwarded_activation_request();
    void queue_forwarded_activation_request(const core::LaunchActivationRequest& request,
                                            std::string_view reason);
    void clear_recovery_autosave();
    Result<void> import_restored_workspace_contexts();
    Result<void> discard_startup_restore_contexts();
    Result<void> sync_active_workspace_surface(std::string_view surface,
                                               std::string_view action);
    Result<void> sync_restored_workspace_runtime();
    void sync_restored_workspace_runtime_best_effort(std::string_view reason);

    AppConfig config_;
    std::unique_ptr<app::SessionRuntime> session_runtime_;
    std::unique_ptr<app::PluginCatalog> plugin_catalog_;
    std::unique_ptr<GpuDevice> gpu_;
    ColorManager color_mgr_;
    OfxHost ofx_host_;
    UiManager* ui_mgr_ = nullptr;
    WindowPtr window_;
    Project project_;
    app::WorkspaceRestoreCatalog workspace_restore_;
    notebook::NotebookSessionContextHost notebook_context_host_;
    ide::EditorCommandContextHost editor_command_context_host_;
    app::AnimationWorkspaceContextHost animation_workspace_context_host_;
    std::string active_surface_;
    std::string notebook_activation_source_;
    std::string editor_activation_source_;
    std::string animation_activation_source_;

    bool playing_ = false;
    Rational playhead_;
    Rational play_start_time_;

    bool glfw_initialized_ = false;
    bool render_initialized_ = false;
    bool ui_initialized_ = false;
    bool initialized_ = false;
    bool exit_requested_ = false;
    bool forwarded_to_primary_ = false;
    std::optional<app::ForwardedForegroundActivationRequest> pending_forwarded_activation_request_;
    i64 last_playback_tick_ms_ = 0;
    i64 last_forwarded_launch_poll_ms_ = 0;
    i64 last_session_checkpoint_ms_ = 0;
    i64 last_health_report_ms_ = 0;
};

} // namespace hola
