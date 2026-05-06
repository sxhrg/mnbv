#include "hola/app/application.h"

#include "hola/app/forwarded_launch_contract.h"
#include "hola/app/plugin_catalog.h"
#include "hola/app/session_runtime.h"
#include "hola/core/file_io.h"
#include "hola/core/json_reader.h"
#include "hola/core/launch_pipeline.h"
#include "hola/core/json_writer.h"
#include "hola/core/lifecycle_bridge.h"
#include "hola/core/lifecycle_kernel.h"
#include "hola/core/path_utils.h"
#include "hola/diag/crash_report.h"
#include "hola/diag/health_session_reporter.h"
#include "hola/gpu/gpu_device.h"
#include "hola/render/render_manager.h"
#include "hola/security/runtime_policy.h"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <filesystem>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace hola {

namespace {

namespace fs = std::filesystem;

constexpr std::string_view kApplicationDomain = "app.application";
constexpr std::string_view kProjectSchema = "hola.project";
constexpr i64 kProjectSchemaVersion = 1;
constexpr std::string_view kProjectWorkspaceBindingKey = "app.project";
constexpr std::string_view kDefaultSurface = "hola.workbench";
constexpr i64 kForwardLaunchPollIntervalMs = 250;
constexpr std::string_view kStartupNotebookRestorePanelHost =
    "hola.workbench.panel.startup_restore.notebook";
constexpr std::string_view kStartupEditorRestorePanelHost =
    "hola.workbench.panel.startup_restore.editor";
constexpr std::string_view kStartupAnimationRestorePanelHost =
    "hola.workbench.panel.startup_restore.animation";
constexpr std::string_view kPendingForwardedActivationFactPrefix =
    "launch.forwarded.pending_activation";
constexpr std::string_view kProcessedForwardedActivationFactPrefix =
    "launch.forwarded.processed_activation";
constexpr std::string_view kPluginCatalogServiceName = "app.plugin_catalog";
constexpr std::string_view kPluginCatalogServiceContract = "hola.app.plugin_catalog";

i64 now_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

std::string resolved_surface_name(std::string_view surface) {
    if (surface.empty() || surface == "hola.app") {
        return std::string(kDefaultSurface);
    }
    return std::string(surface);
}

Rational normalized_playhead(const Rational& playhead) {
    return playhead < Rational(0) ? Rational(0) : playhead;
}

bool should_restore_startup_transport(const AppConfig& config,
                                      const core::SessionRestorePlan& restore_plan) {
    if (!config.project_path.empty() || !config.restore_previous_session) {
        return false;
    }
    return !restore_plan.startup_path.empty() || !restore_plan.workspace_entries.empty();
}

std::string normalized_project_path(std::string_view path_text) {
    return path_text.empty() ? std::string{} : path::normalize(path_text);
}

bool is_same_project_path(std::string_view lhs, std::string_view rhs) {
    if (lhs.empty() || rhs.empty()) {
        return false;
    }
    return normalized_project_path(lhs) == normalized_project_path(rhs);
}

bool foreground_activation_available(const AppConfig& config) {
    return !config.headless;
}

bool is_generic_workspace_surface(std::string_view surface) {
    return surface.empty() ||
           surface == "hola.app" ||
           surface == "hola.workbench" ||
           surface == "hola.headless";
}

bool has_restored_workspace_contexts(const app::WorkspaceRestoreCatalog& workspace_restore) {
    return !workspace_restore.notebooks().empty() ||
           !workspace_restore.editors().empty() ||
           !workspace_restore.animations().empty();
}

bool service_supports_runtime_heartbeat(core::ServiceState state) {
    switch (state) {
        case core::ServiceState::Running:
        case core::ServiceState::Degraded:
            return true;
        case core::ServiceState::Planned:
        case core::ServiceState::Starting:
        case core::ServiceState::Failed:
        case core::ServiceState::Stopped:
        case core::ServiceState::Disabled:
        default:
            return false;
    }
}

std::string session_restore_summary_text(const app::WorkspaceRestoreSummary& summary) {
    const i32 restored_count = summary.restored_notebook_count +
        summary.restored_editor_count +
        summary.restored_animation_count;

    std::string detail =
        std::to_string(restored_count) + " workspace context" +
        (restored_count == 1 ? "" : "s") + " restored";
    if (summary.skipped_count > 0) {
        detail += ", " + std::to_string(summary.skipped_count) + " skipped";
    }
    if (summary.failed_count > 0) {
        detail += ", " + std::to_string(summary.failed_count) + " failed";
    }
    if (summary.removed_stale_count > 0) {
        detail += ", " + std::to_string(summary.removed_stale_count) + " stale removed";
    }
    return detail;
}

core::ModuleAssemblyState session_restore_component_state(
    const std::optional<app::WorkspaceRestoreSummary>& summary,
    std::string_view restore_warning) {
    if (!restore_warning.empty()) {
        return core::ModuleAssemblyState::Degraded;
    }
    if (summary.has_value() && summary->failed_count > 0) {
        return core::ModuleAssemblyState::Degraded;
    }
    return core::ModuleAssemblyState::Ready;
}

std::string session_restore_detail(
    const app::SessionRuntimeLaunchOutcome& outcome,
    const std::optional<app::WorkspaceRestoreSummary>& summary,
    std::string_view restore_warning) {
    std::string detail = "launch mode " +
        (outcome.restore_mode.empty() ? std::string("new_session") : outcome.restore_mode);

    if (outcome.opened_existing_project && !outcome.startup_path.empty()) {
        detail += ", project " + outcome.startup_path;
    } else if (!outcome.opened_existing_project) {
        detail += ", started new session";
    }

    if (summary.has_value()) {
        detail += ", " + session_restore_summary_text(*summary);
    }
    if (!restore_warning.empty()) {
        detail += ", workspace restore degraded: " + std::string(restore_warning);
    }
    return detail;
}

std::string dirty_forwarded_launch_detail(const Project& project) {
    std::string detail = "primary instance has unsaved changes";
    if (!project.name().empty()) {
        detail += " in '" + project.name() + "'";
    }
    detail += "; save or close the current project before opening another project";
    return detail;
}

std::string bool_text(bool value) {
    return value ? "true" : "false";
}

std::string join_csv_values(const std::vector<std::string>& values) {
    std::ostringstream stream;
    for (size_t index = 0; index < values.size(); ++index) {
        if (index > 0) {
            stream << ",";
        }
        stream << values[index];
    }
    return stream.str();
}

std::string plugin_catalog_issue_severity_name(app::PluginCatalogIssue::Severity severity) {
    switch (severity) {
        case app::PluginCatalogIssue::Severity::Warning: return "warning";
        case app::PluginCatalogIssue::Severity::Error: return "error";
    }
    return "unknown";
}

std::string restore_activation_source_text(bool from_persisted_context) {
    return from_persisted_context ? std::string("persisted") : std::string("preferred");
}

void set_or_clear_session_fact(core::LifecycleKernel& lifecycle,
                               std::string_view key,
                               std::string_view value) {
    if (value.empty()) {
        lifecycle.clear_session_fact(key);
        return;
    }
    lifecycle.set_session_fact(key, value);
}

void set_or_clear_pending_activation_fact(core::LifecycleKernel& lifecycle,
                                          std::string_view suffix,
                                          std::string_view value) {
    set_or_clear_session_fact(
        lifecycle,
        std::string(kPendingForwardedActivationFactPrefix) + "." + std::string(suffix),
        value);
}

void set_or_clear_processed_activation_fact(core::LifecycleKernel& lifecycle,
                                            std::string_view suffix,
                                            std::string_view value) {
    set_or_clear_session_fact(
        lifecycle,
        std::string(kProcessedForwardedActivationFactPrefix) + "." + std::string(suffix),
        value);
}

void clear_activation_command_line_facts(core::LifecycleKernel& lifecycle,
                                         std::string_view fact_prefix) {
    const std::string command_line_prefix = std::string(fact_prefix) + ".command_line.";
    std::vector<std::string> stale_keys;
    for (const auto& fact : lifecycle.session().facts) {
        if (fact.key.rfind(command_line_prefix, 0) == 0) {
            stale_keys.push_back(fact.key);
        }
    }

    for (const auto& key : stale_keys) {
        lifecycle.clear_session_fact(key);
    }
}

void clear_processed_activation_facts(core::LifecycleKernel& lifecycle) {
    clear_activation_command_line_facts(lifecycle, kProcessedForwardedActivationFactPrefix);
    set_or_clear_processed_activation_fact(lifecycle, "request_id", {});
    set_or_clear_processed_activation_fact(lifecycle, "created_at", {});
    set_or_clear_processed_activation_fact(lifecycle, "sender_process_id", {});
    set_or_clear_processed_activation_fact(lifecycle, "application_name", {});
    set_or_clear_processed_activation_fact(lifecycle, "requested_project_path", {});
    set_or_clear_processed_activation_fact(lifecycle, "working_dir", {});
    set_or_clear_processed_activation_fact(lifecycle, "restore_previous_session", {});
    set_or_clear_processed_activation_fact(lifecycle, "suppress_recovery", {});
    set_or_clear_processed_activation_fact(lifecycle, "safe_mode", {});
    set_or_clear_processed_activation_fact(lifecycle, "headless", {});
    set_or_clear_processed_activation_fact(lifecycle, "command_line_count", {});
    set_or_clear_processed_activation_fact(lifecycle, "reason", {});
    set_or_clear_processed_activation_fact(lifecycle, "processed_at", {});
}

std::string activation_command_line_fact_key(std::string_view fact_prefix, size_t index) {
    return std::string(fact_prefix) + ".command_line." + std::to_string(index);
}

std::string pending_activation_command_line_fact_key(size_t index) {
    return activation_command_line_fact_key(kPendingForwardedActivationFactPrefix, index);
}

std::string processed_activation_command_line_fact_key(size_t index) {
    return activation_command_line_fact_key(kProcessedForwardedActivationFactPrefix, index);
}

void sync_processed_activation_facts(core::LifecycleKernel& lifecycle,
                                     const app::ForwardedForegroundActivationRequest& request) {
    clear_activation_command_line_facts(lifecycle, kProcessedForwardedActivationFactPrefix);
    lifecycle.set_session_fact(std::string(kProcessedForwardedActivationFactPrefix) + ".request_id",
                               request.request_id.to_string());
    lifecycle.set_session_fact(std::string(kProcessedForwardedActivationFactPrefix) + ".created_at",
                               std::to_string(request.created_at));
    lifecycle.set_session_fact(
        std::string(kProcessedForwardedActivationFactPrefix) + ".sender_process_id",
        std::to_string(request.sender_process_id));
    set_or_clear_processed_activation_fact(lifecycle, "application_name", request.application_name);
    set_or_clear_processed_activation_fact(lifecycle,
                                           "requested_project_path",
                                           request.requested_project_path);
    set_or_clear_processed_activation_fact(lifecycle, "working_dir", request.working_dir);
    lifecycle.set_session_fact(
        std::string(kProcessedForwardedActivationFactPrefix) + ".restore_previous_session",
        bool_text(request.restore_previous_session));
    lifecycle.set_session_fact(
        std::string(kProcessedForwardedActivationFactPrefix) + ".suppress_recovery",
        bool_text(request.suppress_recovery));
    lifecycle.set_session_fact(std::string(kProcessedForwardedActivationFactPrefix) + ".safe_mode",
                               bool_text(request.safe_mode));
    lifecycle.set_session_fact(std::string(kProcessedForwardedActivationFactPrefix) + ".headless",
                               bool_text(request.headless));
    lifecycle.set_session_fact(
        std::string(kProcessedForwardedActivationFactPrefix) + ".command_line_count",
        std::to_string(request.command_line.size()));
    for (size_t index = 0; index < request.command_line.size(); ++index) {
        lifecycle.set_session_fact(processed_activation_command_line_fact_key(index),
                                   request.command_line[index]);
    }
    set_or_clear_processed_activation_fact(lifecycle, "reason", request.reason);
    lifecycle.set_session_fact(std::string(kProcessedForwardedActivationFactPrefix) + ".processed_at",
                               std::to_string(now_ms()));
}

std::optional<i64> parse_i64_text(std::string_view text) {
    if (text.empty()) {
        return std::nullopt;
    }

    i64 value = 0;
    const char* const begin = text.data();
    const char* const end = begin + text.size();
    const auto parse_result = std::from_chars(begin, end, value);
    if (parse_result.ec != std::errc{} || parse_result.ptr != end) {
        return std::nullopt;
    }
    return value;
}

std::optional<bool> parse_bool_text(std::string_view text) {
    if (text == "true") {
        return true;
    }
    if (text == "false") {
        return false;
    }
    return std::nullopt;
}

size_t pending_activation_command_line_count(const core::LifecycleKernel& lifecycle) {
    const auto count = parse_i64_text(
        lifecycle.session_fact(std::string(kPendingForwardedActivationFactPrefix) +
                               ".command_line_count"));
    if (!count.has_value() || *count <= 0) {
        return 0;
    }
    return static_cast<size_t>(*count);
}

void skip_scalar_or_nested_value(JsonReader& reader, JsonReader::Token token) {
    if (token == JsonReader::Token::ObjectBegin || token == JsonReader::Token::ArrayBegin) {
        (void)reader.skip_value();
    }
}

void clear_graph(NodeGraph& graph) {
    std::vector<Node*> nodes;
    nodes.reserve(graph.nodes().size());
    for (const auto& node : graph.nodes()) {
        nodes.push_back(node.get());
    }
    for (Node* node : nodes) {
        graph.remove_node(node);
    }
}

std::string pixel_format_name(PixelFormat format) {
    switch (format) {
        case PixelFormat::RGBA8:
            return "RGBA8";
        case PixelFormat::BGRA8:
            return "BGRA8";
        case PixelFormat::RGB8:
            return "RGB8";
        case PixelFormat::YUV420P:
            return "YUV420P";
        case PixelFormat::YUV422P:
            return "YUV422P";
        case PixelFormat::YUV444P:
            return "YUV444P";
        case PixelFormat::NV12:
            return "NV12";
        case PixelFormat::RGBA16F:
            return "RGBA16F";
        case PixelFormat::RGBA32F:
            return "RGBA32F";
        default:
            return {};
    }
}

std::string media_type_from_probe(const MediaInfo& info) {
    if (info.first_video_stream() != nullptr && info.first_audio_stream() != nullptr) {
        return "av";
    }
    if (info.first_video_stream() != nullptr) {
        return "video";
    }
    if (info.first_audio_stream() != nullptr) {
        return "audio";
    }
    return "data";
}

void update_project_facts(core::LifecycleKernel& lifecycle, const Project& project) {
    lifecycle.set_session_fact("project.name", project.name());
    lifecycle.set_session_fact("project.path", project.path());
    lifecycle.set_session_fact("project.modified", project.is_modified() ? "true" : "false");
    lifecycle.set_session_fact("project.asset_count",
                               std::to_string(project.assets().size()));

    const VideoParams video = project.video_params();
    lifecycle.set_session_fact("project.video.width", std::to_string(video.width));
    lifecycle.set_session_fact("project.video.height", std::to_string(video.height));

    const AudioParams audio = project.audio_params();
    lifecycle.set_session_fact("project.audio.sample_rate",
                               std::to_string(audio.sample_rate));
    lifecycle.set_session_fact("project.audio.channels", std::to_string(audio.channels));
}

void sync_crash_context_fact(core::LifecycleKernel& lifecycle,
                             std::string_view key,
                             std::string_view value) {
    lifecycle.set_session_fact(key, value);
    diag::set_crash_context_fact(key, value);
}

std::string plugin_catalog_endpoint(const core::LifecycleKernel& lifecycle) {
    return path::join(lifecycle.paths().runtime_root, "plugins");
}

void clear_plugin_catalog_entry_facts(core::LifecycleKernel& lifecycle) {
    std::vector<std::string> stale_keys;
    for (const auto& fact : lifecycle.session().facts) {
        if (fact.key.rfind("plugin_catalog.entries.", 0) == 0) {
            stale_keys.push_back(fact.key);
        }
    }

    for (const auto& key : stale_keys) {
        lifecycle.clear_session_fact(key);
    }
}

core::ServiceDescriptor plugin_catalog_service_descriptor() {
    core::ServiceDescriptor descriptor;
    descriptor.name = std::string(kPluginCatalogServiceName);
    descriptor.role = core::ServiceRole::MainProcess;
    descriptor.required = false;
    descriptor.restartable = false;
    descriptor.initial_state = core::ServiceState::Planned;
    return descriptor;
}

core::LifecycleComponentDescriptor plugin_catalog_component_descriptor(
    const core::LifecycleKernel& lifecycle) {
    core::LifecycleComponentDescriptor descriptor;
    descriptor.key = "app.plugin_catalog";
    descriptor.module = "app";
    descriptor.component = "plugin_catalog";
    descriptor.required = false;
    descriptor.service_name = std::string(kPluginCatalogServiceName);
    descriptor.service_contract = std::string(kPluginCatalogServiceContract);
    descriptor.service_endpoint = plugin_catalog_endpoint(lifecycle);
    descriptor.service_capabilities = {"scan", "manifest", "dependencies"};
    return descriptor;
}

Result<void> ensure_service_registered(core::LifecycleKernel& lifecycle,
                                       const core::ServiceDescriptor& descriptor) {
    const auto result = lifecycle.services().register_service(descriptor);
    if (result.ok() || result.error().code() == StatusCode::AlreadyExists) {
        return {};
    }
    return result.error();
}

void sync_plugin_catalog_entry_detail_facts(core::LifecycleKernel& lifecycle,
                                            const std::string& prefix,
                                            const app::PluginCatalogEntry& entry) {
    lifecycle.set_session_fact(prefix + ".api_version", entry.manifest.api_version.to_string());
    set_or_clear_session_fact(lifecycle, prefix + ".entry_point", entry.manifest.entry_point);
    lifecycle.set_session_fact(prefix + ".capability_count",
                               std::to_string(entry.manifest.capabilities.size()));
    lifecycle.set_session_fact(prefix + ".capabilities_csv",
                               join_csv_values(entry.manifest.capabilities));

    std::vector<std::string> dependency_ids;
    dependency_ids.reserve(entry.manifest.dependencies.size());
    for (size_t dependency_index = 0; dependency_index < entry.manifest.dependencies.size();
         ++dependency_index) {
        const auto& dependency = entry.manifest.dependencies[dependency_index];
        dependency_ids.push_back(dependency.plugin_id);

        const std::string dependency_prefix =
            prefix + ".dependencies." + std::to_string(dependency_index);
        lifecycle.set_session_fact(dependency_prefix + ".plugin_id", dependency.plugin_id);
        lifecycle.set_session_fact(dependency_prefix + ".min_version",
                                   dependency.minimum_version.to_string());
        lifecycle.set_session_fact(dependency_prefix + ".optional",
                                   bool_text(dependency.optional));
    }
    lifecycle.set_session_fact(prefix + ".dependencies_csv", join_csv_values(dependency_ids));

    for (size_t capability_index = 0; capability_index < entry.manifest.capabilities.size();
         ++capability_index) {
        lifecycle.set_session_fact(prefix + ".capabilities." + std::to_string(capability_index),
                                   entry.manifest.capabilities[capability_index]);
    }

    for (size_t issue_index = 0; issue_index < entry.issues.size(); ++issue_index) {
        const auto& issue = entry.issues[issue_index];
        const std::string issue_prefix = prefix + ".issues." + std::to_string(issue_index);
        lifecycle.set_session_fact(issue_prefix + ".severity",
                                   plugin_catalog_issue_severity_name(issue.severity));
        lifecycle.set_session_fact(issue_prefix + ".code", issue.code);
        lifecycle.set_session_fact(issue_prefix + ".message", issue.message);
    }
}

void sync_plugin_catalog_facts(core::LifecycleKernel& lifecycle,
                               const app::PluginCatalog& plugin_catalog) {
    const auto summary = plugin_catalog.summary();
    clear_plugin_catalog_entry_facts(lifecycle);
    lifecycle.set_session_fact("plugin_catalog.summary", plugin_catalog.summary_text());
    lifecycle.set_session_fact("plugin_catalog.total_entries",
                               std::to_string(summary.total_entries));
    lifecycle.set_session_fact("plugin_catalog.ready_entries",
                               std::to_string(summary.ready_entries));
    lifecycle.set_session_fact("plugin_catalog.disabled_entries",
                               std::to_string(summary.disabled_entries));
    lifecycle.set_session_fact("plugin_catalog.invalid_entries",
                               std::to_string(summary.invalid_entries));
    lifecycle.set_session_fact("plugin_catalog.signed_entries",
                               std::to_string(summary.signed_entries));
    lifecycle.set_session_fact("plugin_catalog.permission_blocked_entries",
                               std::to_string(summary.permission_blocked_entries));
    lifecycle.set_session_fact("plugin_catalog.dependency_blocked_entries",
                               std::to_string(summary.dependency_blocked_entries));
    lifecycle.set_session_fact("plugin_catalog.warning_count",
                               std::to_string(summary.warning_count));
    lifecycle.set_session_fact("plugin_catalog.scan_issue_count",
                               std::to_string(summary.scan_issue_count));
    lifecycle.set_session_fact("plugin_catalog.load_order", plugin_catalog.load_order_csv());
    lifecycle.set_session_fact("plugin_catalog.endpoint", plugin_catalog_endpoint(lifecycle));

    for (size_t index = 0; index < plugin_catalog.entries().size(); ++index) {
        const auto& entry = plugin_catalog.entries()[index];
        const std::string prefix = "plugin_catalog.entries." + std::to_string(index);
        i32 warning_count = 0;
        i32 error_count = 0;
        for (const auto& issue : entry.issues) {
            if (issue.severity == app::PluginCatalogIssue::Severity::Warning) {
                ++warning_count;
            } else {
                ++error_count;
            }
        }

        lifecycle.set_session_fact(prefix + ".plugin_id", entry.manifest.plugin_id);
        lifecycle.set_session_fact(prefix + ".name", entry.manifest.name);
        lifecycle.set_session_fact(prefix + ".type",
                                   std::string(app::plugin_type_name(entry.manifest.type)));
        lifecycle.set_session_fact(prefix + ".version", entry.manifest.version.to_string());
        lifecycle.set_session_fact(prefix + ".state",
                                   std::string(app::plugin_catalog_state_name(entry.state)));
        lifecycle.set_session_fact(prefix + ".loadable", bool_text(entry.loadable()));
        lifecycle.set_session_fact(prefix + ".manifest_path", entry.manifest_path);
        lifecycle.set_session_fact(prefix + ".resolved_library_path", entry.resolved_library_path);
        lifecycle.set_session_fact(prefix + ".dependency_count",
                                   std::to_string(entry.manifest.dependencies.size()));
        lifecycle.set_session_fact(prefix + ".issue_count",
                                   std::to_string(entry.issues.size()));
        lifecycle.set_session_fact(prefix + ".warning_count",
                                   std::to_string(warning_count));
        lifecycle.set_session_fact(prefix + ".error_count",
                                   std::to_string(error_count));
        lifecycle.set_session_fact(prefix + ".signature_present",
                                   bool_text(entry.validation.signature_present));
        lifecycle.set_session_fact(prefix + ".signature_valid",
                                   bool_text(entry.validation.signature_valid));
        lifecycle.set_session_fact(prefix + ".permissions_ok",
                                   bool_text(entry.validation.permissions_ok));
        sync_plugin_catalog_entry_detail_facts(lifecycle, prefix, entry);
    }
}

Result<void> sync_project_workspace(core::LifecycleKernel& lifecycle,
                                    const Project& project,
                                    std::string_view surface) {
    lifecycle.bind_project(project.project_id(), project.name(), project.path(), project.is_modified());
    update_project_facts(lifecycle, project);

    core::LifecycleBridge bridge(&lifecycle);
    core::LifecycleWorkspaceEntryDescriptor descriptor;
    descriptor.entry_id = project.project_id();
    descriptor.binding_key = std::string(kProjectWorkspaceBindingKey);
    descriptor.module = "app";
    descriptor.surface = resolved_surface_name(surface);
    descriptor.kind = "project";
    descriptor.display_name = project.name();
    descriptor.primary_path = project.path();
    descriptor.recovery_path = lifecycle.session().project.autosave_path;
    descriptor.modified = project.is_modified();
    descriptor.restore_on_launch = true;
    descriptor.metadata_json =
        std::string("{\"schema\":\"") + std::string(kProjectSchema) + "\"}";
    return bridge.sync_workspace_entry(descriptor);
}

Result<void> remove_file_if_exists(std::string_view file_path) {
    if (file_path.empty()) {
        return {};
    }

    std::error_code ec;
    const fs::path target{std::string(file_path)};
    if (!fs::exists(target, ec)) {
        return {};
    }
    fs::remove(target, ec);
    if (ec) {
        return Status::io_error("failed to remove file: " + std::string(file_path) + ": " + ec.message(),
                                std::string(kApplicationDomain));
    }
    return {};
}

Result<void> sync_shutdown_component_states(core::LifecycleKernel& lifecycle,
                                            const AppConfig& config) {
    core::LaunchPipeline pipeline(&lifecycle);
    const std::string shutdown_detail = "shutdown complete";

    HOLA_TRY(pipeline.update_step(
        core::LaunchPipelineStep{
            .key = "app.application",
            .module = "app",
            .component = "application",
            .required = true,
        },
        core::ModuleAssemblyState::Stopped,
        shutdown_detail));

    HOLA_TRY(pipeline.update_step(
        core::LaunchPipelineStep{
            .key = "app.color",
            .module = "app",
            .component = "color_management",
            .required = false,
        },
        core::ModuleAssemblyState::Stopped,
        shutdown_detail));

    HOLA_TRY(pipeline.update_step(
        core::LaunchPipelineStep{
            .key = "app.plugin_catalog",
            .module = "app",
            .component = "plugin_catalog",
            .service_name = std::string(kPluginCatalogServiceName),
            .service_contract = std::string(kPluginCatalogServiceContract),
            .service_endpoint = plugin_catalog_endpoint(lifecycle),
            .service_capabilities = {"scan", "manifest", "dependencies"},
            .required = false,
        },
        core::ModuleAssemblyState::Stopped,
        shutdown_detail));

    HOLA_TRY(pipeline.update_step(
        core::LaunchPipelineStep{
            .key = "app.session_restore",
            .module = "app",
            .component = "session_restore",
            .required = true,
        },
        core::ModuleAssemblyState::Stopped,
        shutdown_detail));

    HOLA_TRY(pipeline.update_step(
        core::LaunchPipelineStep{
            .key = "render.device",
            .module = "render",
            .component = "device",
            .service_name = "render",
            .required = false,
        },
        core::ModuleAssemblyState::Stopped,
        shutdown_detail,
        core::ServiceState::Stopped));

    const core::ModuleAssemblyState window_state = config.headless
        ? core::ModuleAssemblyState::Disabled
        : core::ModuleAssemblyState::Stopped;
    const std::string window_detail = config.headless
        ? "disabled by headless mode"
        : shutdown_detail;
    HOLA_TRY(pipeline.update_step(
        core::LaunchPipelineStep{
            .key = "ui.window_system",
            .module = "ui",
            .component = "window_system",
            .required = false,
        },
        window_state,
        window_detail));

    return {};
}

} // namespace

Project::Project()
    : project_id_(StableId::generate())
    , file_version_(1, 0, 0) {}

Project::~Project() = default;

VideoParams Project::video_params() const {
    for (const AssetInfo* asset : assets_.all_assets()) {
        if (asset != nullptr && asset->width > 0 && asset->height > 0) {
            VideoParams params;
            params.width = asset->width;
            params.height = asset->height;
            params.format = PixelFormat::RGBA8;
            params.color_space = ColorSpace::Rec709;
            params.transfer = TransferFunction::sRGB;
            params.bit_depth = 8;
            return params;
        }
    }

    VideoParams params;
    params.width = 1920;
    params.height = 1080;
    params.format = PixelFormat::RGBA8;
    params.color_space = ColorSpace::Rec709;
    params.transfer = TransferFunction::sRGB;
    params.bit_depth = 8;
    return params;
}

AudioParams Project::audio_params() const {
    for (const AssetInfo* asset : assets_.all_assets()) {
        if (asset != nullptr && asset->sample_rate > 0 && asset->channels > 0) {
            AudioParams params;
            params.sample_rate = asset->sample_rate;
            params.channels = asset->channels;
            params.format = SampleFormat::F32P;
            return params;
        }
    }

    AudioParams params;
    params.sample_rate = 48000;
    params.channels = 2;
    params.format = SampleFormat::F32P;
    return params;
}

Rational Project::frame_rate() const {
    for (const AssetInfo* asset : assets_.all_assets()) {
        if (asset != nullptr && asset->frame_rate > 0.0) {
            return Rational::from_double(asset->frame_rate);
        }
    }
    return Rational(24, 1);
}

Result<StableId> Project::import_asset_result(const std::string& path_text) {
    if (path_text.empty()) {
        return Status::invalid_argument("asset path is empty", std::string(kApplicationDomain));
    }

    const std::string normalized_path = path::normalize(path_text);
    if (!path::is_file(normalized_path)) {
        return Status::not_found("asset file not found: " + normalized_path,
                                 std::string(kApplicationDomain));
    }

    if (const AssetInfo* existing = assets_.find_by_path(normalized_path); existing != nullptr) {
        return existing->id;
    }

    AssetInfo info;
    info.name = std::string(path::filename(normalized_path));
    info.source_path = normalized_path;
    info.file_size = path::file_size(normalized_path);
    info.import_timestamp = now_ms();

    if (auto probe = MediaProbe::probe_result(normalized_path); probe.ok()) {
        const MediaInfo& media = probe.value();
        info.media_type = media_type_from_probe(media);
        if (const StreamInfo* video = media.first_video_stream(); video != nullptr) {
            info.width = video->width;
            info.height = video->height;
            info.frame_rate = video->frame_rate.to_double();
            info.codec = video->codec_name;
            info.pixel_format = pixel_format_name(video->pixel_format);
            info.duration_seconds = media.duration.to_double();
        }
        if (const StreamInfo* audio = media.first_audio_stream(); audio != nullptr) {
            info.sample_rate = audio->sample_rate;
            info.channels = audio->channels;
            if (info.codec.empty()) {
                info.codec = audio->codec_name;
            }
            if (info.duration_seconds <= 0.0) {
                info.duration_seconds = media.duration.to_double();
            }
        }
    } else {
        info.media_type = "file";
    }

    const StableId asset_id = assets_.register_asset(std::move(info));
    modified_ = true;
    project_changed.emit();
    return asset_id;
}

bool Project::import_asset(const std::string& path_text) {
    return import_asset_result(path_text).ok();
}

Result<void> Project::save_result(const std::string& path_text) {
    return write_project_file(path_text, true, true);
}

Result<void> Project::autosave_result(const std::string& path_text) {
    return write_project_file(path_text, false, false);
}

Result<void> Project::load_result(const std::string& path_text) {
    if (path_text.empty()) {
        return Status::invalid_argument("project path is empty", std::string(kApplicationDomain));
    }

    const auto text = io::read_text_file(path_text);
    if (!text.ok()) {
        return text.error();
    }

    clear_graph(graph_);
    timeline_.reset();
    assets_.clear();

    std::string embedded_project_path;
    std::string save_kind = "project";
    bool parsed_modified = false;

    JsonReader reader(text.value());
    if (reader.next() != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("project file must be a JSON object",
                                   std::string(kApplicationDomain));
    }

    name_ = "Untitled";
    path_.clear();
    project_id_ = StableId::generate();
    file_version_ = SemanticVersion{1, 0, 0};
    modified_ = false;

    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (token == JsonReader::Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kApplicationDomain));
        }
        if (token != JsonReader::Token::Key) {
            return Status::parse_error("expected key in project object",
                                       std::string(kApplicationDomain));
        }

        const std::string key(reader.string_value());
        const auto value_token = reader.next();

        if (key == "schema" && value_token == JsonReader::Token::String) {
            const std::string schema(reader.string_value());
            if (schema != kProjectSchema) {
                return Status::parse_error("unsupported project schema: " + schema,
                                           std::string(kApplicationDomain));
            }
        } else if (key == "schema_version" && value_token == JsonReader::Token::Number) {
            const i64 version = reader.integer_value();
            if (version <= 0 || version > kProjectSchemaVersion) {
                return Status::parse_error("unsupported project schema version",
                                           std::string(kApplicationDomain));
            }
        } else if (key == "name" && value_token == JsonReader::Token::String) {
            name_ = std::string(reader.string_value());
        } else if (key == "project_id" && value_token == JsonReader::Token::String) {
            auto id = StableId::parse(reader.string_value(), std::string(kApplicationDomain));
            if (!id.ok()) {
                return id.error();
            }
            project_id_ = id.value();
        } else if (key == "file_version" && value_token == JsonReader::Token::String) {
            auto version = SemanticVersion::parse(reader.string_value(),
                                                  std::string(kApplicationDomain));
            if (!version.ok()) {
                return version.error();
            }
            file_version_ = version.value();
        } else if (key == "project_path" && value_token == JsonReader::Token::String) {
            embedded_project_path = path::normalize(reader.string_value());
        } else if (key == "save_kind" && value_token == JsonReader::Token::String) {
            save_kind = std::string(reader.string_value());
        } else if (key == "modified" && value_token == JsonReader::Token::Bool) {
            parsed_modified = reader.bool_value();
        } else if (key == "assets" && value_token == JsonReader::Token::ObjectBegin) {
            HOLA_TRY(assets_.read_json(reader, true));
        } else {
            skip_scalar_or_nested_value(reader, value_token);
        }
    }

    if (name_.empty()) {
        name_ = std::string(path::stem(path_text));
    }

    if (save_kind == "autosave") {
        path_ = embedded_project_path;
        modified_ = true;
    } else if (!embedded_project_path.empty()) {
        path_ = embedded_project_path;
        modified_ = parsed_modified;
    } else {
        path_ = path::normalize(path_text);
        modified_ = false;
    }

    project_changed.emit();
    return {};
}

bool Project::save(const std::string& path_text) {
    return save_result(path_text).ok();
}

bool Project::autosave(const std::string& path_text) {
    return autosave_result(path_text).ok();
}

bool Project::load(const std::string& path_text) {
    return load_result(path_text).ok();
}

void Project::reset() {
    clear_graph(graph_);
    timeline_.reset();
    assets_.clear();
    name_ = "Untitled";
    path_.clear();
    project_id_ = StableId::generate();
    file_version_ = SemanticVersion{1, 0, 0};
    modified_ = false;
    project_changed.emit();
}

Result<void> Project::write_project_file(const std::string& path_text,
                                         bool commit_path,
                                         bool clear_modified) {
    if (path_text.empty()) {
        return Status::invalid_argument("project path is empty", std::string(kApplicationDomain));
    }

    const std::string normalized_output = path::normalize(path_text);
    const std::string parent = std::string(path::parent(normalized_output));
    if (!parent.empty()) {
        HOLA_TRY(path::create_directories(parent));
    }

    JsonWriter writer;
    writer.begin_object();
    writer.write("schema", kProjectSchema);
    writer.write("schema_version", kProjectSchemaVersion);
    writer.write("name", name_);
    writer.write("project_id", project_id_.to_string());
    writer.write("file_version", file_version_.to_string());
    writer.write("project_path", commit_path ? normalized_output : path_);
    writer.write("save_kind", commit_path ? "project" : "autosave");
    writer.write("modified", clear_modified ? false : modified_);
    writer.key("assets");
    assets_.write_json(writer);
    writer.end_object();

    HOLA_TRY(io::write_text_file(normalized_output, writer.to_string()));

    if (commit_path) {
        path_ = normalized_output;
    }
    if (clear_modified) {
        modified_ = false;
    }
    project_changed.emit();
    return {};
}

Application::Application() = default;

Application::~Application() {
    shutdown();
}

bool Application::init(const AppConfig& config) {
    if (initialized_) {
        return true;
    }

    config_ = config;
    forwarded_to_primary_ = false;
    active_surface_.clear();
    playing_ = false;
    playhead_ = Rational(0);
    play_start_time_ = Rational(0);
    last_playback_tick_ms_ = now_ms();
    last_forwarded_launch_poll_ms_ = 0;
    last_session_checkpoint_ms_ = 0;
    last_health_report_ms_ = 0;
    exit_requested_ = false;
    pending_forwarded_activation_request_.reset();
    workspace_restore_.clear();
    notebook_context_host_ = {};
    editor_command_context_host_ = ide::EditorCommandContextHost();
    animation_workspace_context_host_ = {};
    project_.reset();

    auto fail_init = [&](const Status& status) {
        HOLA_ERROR("Application init failed: %s", status.to_string().c_str());
        if (session_runtime_) {
            (void)session_runtime_->record_component("app.application",
                                                     "app",
                                                     "application",
                                                     core::ModuleAssemblyState::Failed,
                                                     true,
                                                     status.to_string());
            (void)session_runtime_->fail_launch(status.to_string());
        }
        ui_mgr_ = nullptr;
        ui_initialized_ = false;
        window_.reset();
        glfw_initialized_ = false;
        if (render_initialized_) {
            RenderManager::instance().shutdown();
            render_initialized_ = false;
        }
        gpu_.reset();
        plugin_catalog_.reset();
        notebook_context_host_ = {};
        editor_command_context_host_ = ide::EditorCommandContextHost();
        animation_workspace_context_host_ = {};
        exit_requested_ = false;
        forwarded_to_primary_ = false;
        pending_forwarded_activation_request_.reset();
        last_session_checkpoint_ms_ = 0;
        last_health_report_ms_ = 0;
        session_runtime_.reset();
        return false;
    };

    session_runtime_ = std::make_unique<app::SessionRuntime>();
    auto start_result = session_runtime_->begin(config_);
    if (!start_result.ok()) {
        session_runtime_.reset();
        HOLA_ERROR("Session runtime begin failed: %s", start_result.error().to_string().c_str());
        return false;
    }

    if (start_result.value().disposition == core::LaunchDisposition::ForwardedToPrimary) {
        forwarded_to_primary_ = true;
        exit_requested_ = false;
        pending_forwarded_activation_request_.reset();
        last_session_checkpoint_ms_ = 0;
        last_health_report_ms_ = 0;
        initialized_ = true;
        return true;
    }

    core::LifecycleKernel* lifecycle = this->lifecycle();
    if (lifecycle == nullptr) {
        return fail_init(Status::failed_precondition("session runtime did not provide a lifecycle kernel",
                                                     std::string(kApplicationDomain)));
    }
    lifecycle->set_session_fact("runtime.host_run_until_idle_ms",
                                std::to_string((std::max)(0, config_.run_until_idle_ms)));
    lifecycle->set_session_fact("runtime.host_run_loop_sleep_ms",
                                std::to_string((std::max)(1, config_.run_loop_sleep_ms)));
    restore_pending_forwarded_activation_request();
    sync_pending_forwarded_activation_facts();
    clear_processed_activation_facts(*lifecycle);

    core::LaunchPipeline launch_pipeline(lifecycle);
    const auto application_start_stage = launch_pipeline.update_step(
        core::LaunchPipelineStep{
            .key = "app.application",
            .module = "app",
            .component = "application",
            .required = true,
        },
        core::ModuleAssemblyState::Starting,
        "bootstrapping application shell");
    if (!application_start_stage.ok()) {
        return fail_init(application_start_stage.error());
    }

    const auto color_stage = launch_pipeline.run_step(
        core::LaunchPipelineStep{
            .key = "app.color",
            .module = "app",
            .component = "color_management",
            .required = false,
            .begin_detail = "loading color configuration",
        },
        [&]() -> Result<core::LaunchPipelineOutcome> {
            bool color_ok = false;
            if (!config_.ocio_config.empty()) {
                color_ok = color_mgr_.load_config(config_.ocio_config);
            }
            if (!color_ok) {
                color_ok = color_mgr_.load_builtin_config();
            }

            core::LaunchPipelineOutcome outcome;
            outcome.component_state = color_ok ? core::ModuleAssemblyState::Ready
                                               : core::ModuleAssemblyState::Degraded;
            outcome.detail = color_ok ? "color configuration loaded"
                                      : "falling back to default color behavior";
            return outcome;
        });
    if (!color_stage.ok()) {
        return fail_init(color_stage.error());
    }

    const auto graphics_stage = launch_pipeline.run_step(
        core::LaunchPipelineStep{
            .key = "render.device",
            .module = "render",
            .component = "device",
            .service_name = "render",
            .stage = core::BootStage::Graphics,
            .required = false,
            .begin_detail = "initializing graphics device",
        },
        [&]() -> Result<core::LaunchPipelineOutcome> {
            gpu_ = GpuDevice::create(config_.gpu_backend);
            RenderManager::instance().init(gpu_.get());
            render_initialized_ = true;
            ofx_host_.set_gpu_device(gpu_.get());

            core::LaunchPipelineOutcome outcome;
            outcome.component_state = gpu_ ? core::ModuleAssemblyState::Ready
                                           : core::ModuleAssemblyState::Degraded;
            outcome.service_state = gpu_ ? core::ServiceState::Running
                                         : core::ServiceState::Degraded;
            outcome.detail = gpu_ ? "graphics device ready"
                                  : "graphics device unavailable, running degraded";
            return outcome;
        });
    if (!graphics_stage.ok()) {
        return fail_init(graphics_stage.error());
    }

    const auto window_system_stage = launch_pipeline.run_step(
        core::LaunchPipelineStep{
            .key = "ui.window_system",
            .module = "ui",
            .component = "window_system",
            .stage = core::BootStage::WindowSystem,
            .required = false,
            .begin_detail = "initializing window system",
        },
        [&]() -> Result<core::LaunchPipelineOutcome> {
            core::LaunchPipelineOutcome outcome;
            outcome.component_state = config_.headless ? core::ModuleAssemblyState::Disabled
                                                       : core::ModuleAssemblyState::Degraded;
            outcome.detail = config_.headless
                ? "disabled by headless mode"
                : "ui runtime is not attached by the platform shell";
            return outcome;
        });
    if (!window_system_stage.ok()) {
        return fail_init(window_system_stage.error());
    }

    if (!config_.safe_mode) {
        if (!config_.ofx_plugin_path.empty()) {
            ofx_host_.scan_plugins(config_.ofx_plugin_path);
        } else {
            ofx_host_.scan_default_paths();
        }
    }

    app::PluginCatalogScanOptions plugin_options;
    const std::string plugin_root = path::join(lifecycle->paths().runtime_root, "plugins");
    if (path::is_directory(plugin_root)) {
        plugin_options.roots.push_back(plugin_root);
    }
    const auto plugin_catalog_stage = launch_pipeline.run_step(
        core::LaunchPipelineStep{
            .key = "app.plugin_catalog",
            .module = "app",
            .component = "plugin_catalog",
            .service_name = std::string(kPluginCatalogServiceName),
            .service_contract = std::string(kPluginCatalogServiceContract),
            .service_endpoint = plugin_catalog_endpoint(*lifecycle),
            .service_capabilities = {"scan", "manifest", "dependencies"},
            .stage = core::BootStage::Services,
            .required = false,
            .begin_detail = "scanning plugin manifests",
        },
        [&]() -> Result<core::LaunchPipelineOutcome> {
            HOLA_TRY(ensure_service_registered(*lifecycle, plugin_catalog_service_descriptor()));

            plugin_catalog_ = std::make_unique<app::PluginCatalog>();
            HOLA_TRY(plugin_catalog_->scan(plugin_options));
            sync_plugin_catalog_facts(*lifecycle, *plugin_catalog_);

            core::LaunchPipelineOutcome outcome;
            outcome.component_state = plugin_catalog_->summary().degraded()
                ? core::ModuleAssemblyState::Degraded
                : core::ModuleAssemblyState::Ready;
            outcome.service_state = plugin_catalog_->summary().degraded()
                ? core::ServiceState::Degraded
                : core::ServiceState::Running;
            outcome.detail = plugin_catalog_->summary_text();
            return outcome;
        });
    if (!plugin_catalog_stage.ok()) {
        return fail_init(plugin_catalog_stage.error());
    }

    app::WorkspaceRestorePolicy restore_policy;
    restore_policy.restore_previous_session =
        config_.project_path.empty() && config_.restore_previous_session;
    restore_policy.explicit_project_requested = !config_.project_path.empty();
    restore_policy.prefer_recovery = start_result.value().restore_plan.use_recovery;
    restore_policy.allow_recovery = !config_.suppress_recovery;
    const Rational restored_playhead =
        normalized_playhead(lifecycle->session().playhead);
    const bool restored_was_playing = lifecycle->session().was_playing;
    const bool restore_startup_transport =
        should_restore_startup_transport(config_, start_result.value().restore_plan);

    app::SessionRuntimeLaunchOutcome launch_outcome;
    std::optional<app::WorkspaceRestoreSummary> restore_summary;
    std::string restore_warning;
    const auto session_restore_stage = launch_pipeline.run_step(
        core::LaunchPipelineStep{
            .key = "app.session_restore",
            .module = "app",
            .component = "session_restore",
            .stage = core::BootStage::SessionRestore,
            .required = true,
            .begin_detail = "restoring session state",
        },
        [&]() -> Result<core::LaunchPipelineOutcome> {
            const auto restored =
                workspace_restore_.restore(start_result.value().restore_plan, restore_policy, *lifecycle);
            if (!restored.ok()) {
                restore_warning = restored.error().to_string();
                HOLA_WARN("Workspace restore failed: %s", restore_warning.c_str());
            } else {
                restore_summary = restored.value();
            }

            const std::string startup_surface = workspace_restore_.preferred_surface().empty()
                ? start_result.value().restore_plan.surface
                : std::string(workspace_restore_.preferred_surface());
            active_surface_ =
                !has_restored_workspace_contexts(workspace_restore_) &&
                    !is_generic_workspace_surface(startup_surface)
                ? std::string(kDefaultSurface)
                : resolved_surface_name(startup_surface);

            if (!config_.project_path.empty()) {
                HOLA_TRY(open_project_result(config_.project_path));
                launch_outcome.startup_path = project_.path();
                launch_outcome.restore_mode = "project";
                launch_outcome.opened_existing_project = true;
            } else if (!start_result.value().restore_plan.startup_path.empty()) {
                bool opened_recovery_autosave =
                    start_result.value().restore_plan.use_recovery;
                auto open_result = open_project_result(start_result.value().restore_plan.startup_path);
                if (!open_result.ok() && !start_result.value().restore_plan.fallback_path.empty() &&
                    start_result.value().restore_plan.fallback_path !=
                        start_result.value().restore_plan.startup_path) {
                    HOLA_WARN("Primary restore source failed, retrying fallback project: %s",
                              open_result.error().to_string().c_str());
                    open_result = open_project_result(start_result.value().restore_plan.fallback_path);
                    opened_recovery_autosave = false;
                }

                if (open_result.ok()) {
                    launch_outcome.startup_path = project_.path();
                    launch_outcome.used_recovery_autosave = opened_recovery_autosave;
                    launch_outcome.opened_existing_project = !project_.path().empty();
                    launch_outcome.restore_mode = opened_recovery_autosave
                        ? "autosave"
                        : "restore";
                } else {
                    HOLA_WARN("Restore project open failed, starting new project instead: %s",
                              open_result.error().to_string().c_str());
                    if (!new_project()) {
                        return Status::internal("failed to create fallback project",
                                                std::string(kApplicationDomain));
                    }
                    launch_outcome.restore_mode = "new_session";
                }
            } else {
                if (!new_project()) {
                    return Status::internal("failed to create initial project",
                                            std::string(kApplicationDomain));
                }
                launch_outcome.restore_mode = "new_session";
            }

            if (!project_.path().empty()) {
                launch_outcome.startup_path = project_.path();
            }

            if (restore_startup_transport) {
                playhead_ = restored_playhead;
                playing_ = restored_was_playing;
                play_start_time_ = playhead_;
                lifecycle->set_playback_state(playhead_, playing_);
            }

            HOLA_TRY(sync_project_workspace(*lifecycle, project_, active_surface_));
            HOLA_TRY(import_restored_workspace_contexts());
            sync_active_workspace_context_facts();
            sync_crash_context();

            launch_outcome.active_surface = active_surface_;

            core::LaunchPipelineOutcome outcome;
            outcome.component_state =
                session_restore_component_state(restore_summary, restore_warning);
            outcome.detail = session_restore_detail(launch_outcome, restore_summary, restore_warning);
            return outcome;
        });
    if (!session_restore_stage.ok()) {
        return fail_init(session_restore_stage.error());
    }

    const auto complete_result = session_runtime_->complete_launch(launch_outcome);
    if (!complete_result.ok()) {
        return fail_init(complete_result.error());
    }
    last_session_checkpoint_ms_ = now_ms();
    last_health_report_ms_ = last_session_checkpoint_ms_;

    const auto application_ready_stage = launch_pipeline.update_step(
        core::LaunchPipelineStep{
            .key = "app.application",
            .module = "app",
            .component = "application",
            .required = true,
        },
        core::ModuleAssemblyState::Ready,
        "application ready");
    if (!application_ready_stage.ok()) {
        return fail_init(application_ready_stage.error());
    }

    initialized_ = true;
    return true;
}

int Application::run() {
    if (!initialized_) {
        return 1;
    }
    if (forwarded_to_primary_) {
        return 0;
    }

    const i64 run_until_idle_ms = effective_run_until_idle_ms();
    if (run_until_idle_ms <= 0) {
        main_loop_tick();
        return 0;
    }

    const i64 sleep_ms = effective_run_loop_sleep_ms();
    i64 last_activity_at = now_ms();
    if (const core::LifecycleKernel* lifecycle = this->lifecycle(); lifecycle != nullptr) {
        last_activity_at = (std::max)(last_activity_at, lifecycle->session().last_activity_at);
    }

    while (!exit_requested_) {
        main_loop_tick();

        if (const core::LifecycleKernel* lifecycle = this->lifecycle(); lifecycle != nullptr) {
            last_activity_at = (std::max)(last_activity_at, lifecycle->session().last_activity_at);
        } else {
            last_activity_at = now_ms();
        }

        if (now_ms() - last_activity_at >= run_until_idle_ms) {
            if (core::LifecycleKernel* lifecycle = this->lifecycle(); lifecycle != nullptr) {
                lifecycle->note_action("application.run.idle_exit");
            }
            break;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(sleep_ms));
    }

    return 0;
}

void Application::shutdown() {
    if (!session_runtime_ && !initialized_) {
        return;
    }

    if (session_runtime_ && !forwarded_to_primary_) {
        if (project_.is_modified()) {
            const auto autosave_result = force_recovery_autosave("shutdown");
            if (!autosave_result.ok()) {
                HOLA_WARN("Recovery autosave before shutdown failed: %s",
                          autosave_result.error().to_string().c_str());
            }
        } else {
            clear_recovery_autosave();
        }

        // Keep any queued foreground activation in the final session snapshot so the next
        // primary launch can resume it after a clean shutdown.
        sync_crash_context();
        sync_lifecycle_state();
        const auto shutdown_begin =
            session_runtime_->begin_shutdown(core::ExitKind::Clean, "app.shutdown");
        if (!shutdown_begin.ok()) {
            HOLA_WARN("Session runtime begin_shutdown failed: %s",
                      shutdown_begin.error().to_string().c_str());
        }
    }

    ui_mgr_ = nullptr;
    ui_initialized_ = false;
    window_.reset();
    glfw_initialized_ = false;

    if (render_initialized_) {
        RenderManager::instance().shutdown();
        render_initialized_ = false;
    }

    if (gpu_) {
        gpu_->wait_idle();
        gpu_.reset();
    }

    plugin_catalog_.reset();
    diag::clear_crash_context();

    if (session_runtime_) {
        if (!forwarded_to_primary_) {
            if (core::LifecycleKernel* lifecycle = this->lifecycle(); lifecycle != nullptr) {
                const auto shutdown_sync = sync_shutdown_component_states(*lifecycle, config_);
                if (!shutdown_sync.ok()) {
                    HOLA_WARN("Application shutdown component sync failed: %s",
                              shutdown_sync.error().to_string().c_str());
                }
            }
        }

        const auto shutdown_finish = session_runtime_->finish_shutdown();
        if (!shutdown_finish.ok()) {
            HOLA_WARN("Session runtime finish_shutdown failed: %s",
                      shutdown_finish.error().to_string().c_str());
        }
        session_runtime_.reset();
    }

    notebook_context_host_ = {};
    editor_command_context_host_ = ide::EditorCommandContextHost();
    animation_workspace_context_host_ = {};
    workspace_restore_.clear();
    project_.reset();
    playing_ = false;
    playhead_ = Rational(0);
    play_start_time_ = Rational(0);
    active_surface_.clear();
    notebook_activation_source_.clear();
    editor_activation_source_.clear();
    animation_activation_source_.clear();
    exit_requested_ = false;
    forwarded_to_primary_ = false;
    pending_forwarded_activation_request_.reset();
    initialized_ = false;
    last_session_checkpoint_ms_ = 0;
    last_health_report_ms_ = 0;
}

core::LifecycleKernel* Application::lifecycle() {
    return session_runtime_ ? session_runtime_->lifecycle() : nullptr;
}

const core::LifecycleKernel* Application::lifecycle() const {
    return session_runtime_ ? session_runtime_->lifecycle() : nullptr;
}

Result<void> Application::import_restored_workspace_contexts() {
    notebook_context_host_ = {};
    editor_command_context_host_ = ide::EditorCommandContextHost();
    animation_workspace_context_host_ = {};
    notebook_activation_source_.clear();
    editor_activation_source_.clear();
    animation_activation_source_.clear();
    core::LifecycleKernel* lifecycle = this->lifecycle();

    if (!workspace_restore_.notebooks().empty()) {
        const app::WorkspaceRestoreActivationTarget target =
            workspace_restore_.resolve_notebook_activation_target(
                lifecycle,
                kStartupNotebookRestorePanelHost);
        HOLA_TRY(workspace_restore_.import_restored_notebooks(
            notebook_context_host_, target.binding_key, target.panel_host));
        notebook_activation_source_ =
            restore_activation_source_text(target.from_persisted_context);
    }

    if (!workspace_restore_.editors().empty()) {
        const app::WorkspaceRestoreActivationTarget target =
            workspace_restore_.resolve_editor_activation_target(
                lifecycle,
                kStartupEditorRestorePanelHost);
        HOLA_TRY(workspace_restore_.import_restored_editors(
            editor_command_context_host_, target.binding_key, target.panel_host));
        editor_activation_source_ =
            restore_activation_source_text(target.from_persisted_context);
    }

    if (!workspace_restore_.animations().empty()) {
        const app::WorkspaceRestoreActivationTarget target =
            workspace_restore_.resolve_animation_activation_target(
                lifecycle,
                kStartupAnimationRestorePanelHost);
        HOLA_TRY(workspace_restore_.import_restored_animations(
            animation_workspace_context_host_, target.binding_key, target.panel_host));
        animation_activation_source_ =
            restore_activation_source_text(target.from_persisted_context);
    }

    return {};
}

Result<void> Application::discard_startup_restore_contexts() {
    auto ignore_not_found = [](Result<void> result) -> Result<void> {
        if (result.ok() || result.error().code() == StatusCode::NotFound) {
            return {};
        }
        return result.error();
    };
    auto binding_key_of = [](const auto& restored) -> std::string_view {
        return restored.binding_key.empty()
            ? std::string_view(restored.source_entry.binding_key)
            : std::string_view(restored.binding_key);
    };

    for (const auto& restored : workspace_restore_.notebooks()) {
        const std::string_view binding_key = binding_key_of(restored);
        if (!binding_key.empty()) {
            HOLA_TRY(ignore_not_found(notebook_context_host_.remove_notebook(binding_key)));
        }
    }

    for (const auto& restored : workspace_restore_.editors()) {
        const std::string_view binding_key = binding_key_of(restored);
        if (!binding_key.empty()) {
            HOLA_TRY(ignore_not_found(editor_command_context_host_.remove_editor(binding_key)));
        }
    }

    for (const auto& restored : workspace_restore_.animations()) {
        const std::string_view binding_key = binding_key_of(restored);
        if (!binding_key.empty()) {
            HOLA_TRY(ignore_not_found(animation_workspace_context_host_.remove_animation(binding_key)));
        }
    }

    if (core::LifecycleKernel* lifecycle = this->lifecycle(); lifecycle != nullptr) {
        HOLA_TRY(workspace_restore_.discard_restored_runtime(*lifecycle));
    } else {
        workspace_restore_.clear();
    }

    notebook_activation_source_.clear();
    editor_activation_source_.clear();
    animation_activation_source_.clear();
    sync_active_workspace_context_facts();
    return {};
}

Result<void> Application::sync_restored_workspace_runtime() {
    core::LifecycleKernel* lifecycle = this->lifecycle();
    if (lifecycle == nullptr) {
        return {};
    }

    HOLA_TRY(workspace_restore_.sync_restored_runtime(*lifecycle));
    sync_active_workspace_context_facts();
    sync_crash_context();
    return {};
}

void Application::sync_restored_workspace_runtime_best_effort(std::string_view reason) {
    const auto result = sync_restored_workspace_runtime();
    if (result.ok()) {
        return;
    }

    const std::string reason_text =
        reason.empty() ? std::string("lifecycle boundary") : std::string(reason);
    HOLA_WARN("Workspace runtime sync before %s failed: %s",
              reason_text.c_str(),
              result.error().to_string().c_str());
}

Result<void> Application::activate_notebook_context(std::string_view binding_key,
                                                    std::string_view panel_host) {
    HOLA_TRY(notebook_context_host_.take_over_panel(binding_key, panel_host));
    notebook_activation_source_ = "interactive";
    return sync_active_workspace_surface("hola.notebook", "workspace.context.activate_notebook");
}

Result<void> Application::activate_editor_context(std::string_view binding_key,
                                                  std::string_view panel_host) {
    HOLA_TRY(editor_command_context_host_.take_over_panel(binding_key, panel_host));
    editor_activation_source_ = "interactive";
    return sync_active_workspace_surface("hola.ide", "workspace.context.activate_editor");
}

Result<void> Application::activate_animation_context(std::string_view binding_key,
                                                     std::string_view panel_host) {
    HOLA_TRY(animation_workspace_context_host_.take_over_panel(binding_key, panel_host));
    animation_activation_source_ = "interactive";
    return sync_active_workspace_surface("hola.animation",
                                         "workspace.context.activate_animation");
}

bool Application::has_pending_forwarded_activation_request() const {
    return pending_forwarded_activation_request_.has_value();
}

std::optional<app::ForwardedForegroundActivationRequest>
Application::consume_pending_forwarded_activation_request() {
    if (!pending_forwarded_activation_request_.has_value()) {
        return std::nullopt;
    }

    const auto request = *pending_forwarded_activation_request_;
    pending_forwarded_activation_request_.reset();
    if (core::LifecycleKernel* lifecycle = this->lifecycle(); lifecycle != nullptr) {
        lifecycle->note_action("launch.forwarded.consume_foreground_activation");
        sync_processed_activation_facts(*lifecycle, request);
    }
    sync_pending_forwarded_activation_facts();
    return request;
}

void Application::restore_pending_forwarded_activation_request() {
    pending_forwarded_activation_request_.reset();

    const core::LifecycleKernel* lifecycle = this->lifecycle();
    if (lifecycle == nullptr) {
        return;
    }

    const std::string request_id_text =
        lifecycle->session_fact(std::string(kPendingForwardedActivationFactPrefix) + ".request_id");
    if (request_id_text.empty()) {
        return;
    }

    const auto parsed_request_id =
        StableId::parse(request_id_text, std::string(kApplicationDomain));
    if (!parsed_request_id.ok()) {
        HOLA_WARN("Discarding persisted pending activation request: %s",
                  parsed_request_id.error().to_string().c_str());
        return;
    }

    std::vector<std::string> command_line;
    const size_t command_line_count = pending_activation_command_line_count(*lifecycle);
    command_line.reserve(command_line_count);
    for (size_t index = 0; index < command_line_count; ++index) {
        command_line.push_back(lifecycle->session_fact(
            pending_activation_command_line_fact_key(index)));
    }

    pending_forwarded_activation_request_ = app::ForwardedForegroundActivationRequest{
        .request_id = parsed_request_id.value(),
        .created_at = parse_i64_text(
                          lifecycle->session_fact(
                              std::string(kPendingForwardedActivationFactPrefix) + ".created_at"))
                          .value_or(0),
        .sender_process_id =
            parse_i64_text(lifecycle->session_fact(
                               std::string(kPendingForwardedActivationFactPrefix) +
                               ".sender_process_id"))
                .value_or(0),
        .application_name =
            lifecycle->session_fact(std::string(kPendingForwardedActivationFactPrefix) +
                                    ".application_name"),
        .requested_project_path =
            normalized_project_path(lifecycle->session_fact(
                std::string(kPendingForwardedActivationFactPrefix) + ".requested_project_path")),
        .working_dir =
            lifecycle->session_fact(std::string(kPendingForwardedActivationFactPrefix) +
                                    ".working_dir"),
        .command_line = std::move(command_line),
        .restore_previous_session =
            parse_bool_text(lifecycle->session_fact(
                                std::string(kPendingForwardedActivationFactPrefix) +
                                ".restore_previous_session"))
                .value_or(true),
        .suppress_recovery =
            parse_bool_text(lifecycle->session_fact(
                                std::string(kPendingForwardedActivationFactPrefix) +
                                ".suppress_recovery"))
                .value_or(false),
        .safe_mode =
            parse_bool_text(lifecycle->session_fact(
                                std::string(kPendingForwardedActivationFactPrefix) + ".safe_mode"))
                .value_or(false),
        .headless =
            parse_bool_text(lifecycle->session_fact(
                                std::string(kPendingForwardedActivationFactPrefix) + ".headless"))
                .value_or(false),
        .reason = lifecycle->session_fact(std::string(kPendingForwardedActivationFactPrefix) +
                                          ".reason"),
    };
}

void Application::sync_pending_forwarded_activation_facts() {
    core::LifecycleKernel* lifecycle = this->lifecycle();
    if (lifecycle == nullptr) {
        return;
    }

    const size_t previous_command_line_count = pending_activation_command_line_count(*lifecycle);
    auto clear_stale_command_line_facts = [&](size_t keep_count) {
        for (size_t index = keep_count; index < previous_command_line_count; ++index) {
            lifecycle->clear_session_fact(pending_activation_command_line_fact_key(index));
        }
    };

    if (!pending_forwarded_activation_request_.has_value()) {
        set_or_clear_pending_activation_fact(*lifecycle, "request_id", {});
        set_or_clear_pending_activation_fact(*lifecycle, "created_at", {});
        set_or_clear_pending_activation_fact(*lifecycle, "sender_process_id", {});
        set_or_clear_pending_activation_fact(*lifecycle, "application_name", {});
        set_or_clear_pending_activation_fact(*lifecycle, "requested_project_path", {});
        set_or_clear_pending_activation_fact(*lifecycle, "working_dir", {});
        set_or_clear_pending_activation_fact(*lifecycle, "restore_previous_session", {});
        set_or_clear_pending_activation_fact(*lifecycle, "suppress_recovery", {});
        set_or_clear_pending_activation_fact(*lifecycle, "safe_mode", {});
        set_or_clear_pending_activation_fact(*lifecycle, "headless", {});
        set_or_clear_pending_activation_fact(*lifecycle, "command_line_count", {});
        clear_stale_command_line_facts(0);
        set_or_clear_pending_activation_fact(*lifecycle, "reason", {});
        return;
    }

    const auto& pending = *pending_forwarded_activation_request_;
    lifecycle->set_session_fact(std::string(kPendingForwardedActivationFactPrefix) + ".request_id",
                                pending.request_id.to_string());
    lifecycle->set_session_fact(std::string(kPendingForwardedActivationFactPrefix) + ".created_at",
                                std::to_string(pending.created_at));
    lifecycle->set_session_fact(
        std::string(kPendingForwardedActivationFactPrefix) + ".sender_process_id",
        std::to_string(pending.sender_process_id));
    set_or_clear_pending_activation_fact(*lifecycle, "application_name", pending.application_name);
    set_or_clear_pending_activation_fact(*lifecycle,
                                         "requested_project_path",
                                         pending.requested_project_path);
    set_or_clear_pending_activation_fact(*lifecycle, "working_dir", pending.working_dir);
    lifecycle->set_session_fact(
        std::string(kPendingForwardedActivationFactPrefix) + ".restore_previous_session",
        bool_text(pending.restore_previous_session));
    lifecycle->set_session_fact(
        std::string(kPendingForwardedActivationFactPrefix) + ".suppress_recovery",
        bool_text(pending.suppress_recovery));
    lifecycle->set_session_fact(
        std::string(kPendingForwardedActivationFactPrefix) + ".safe_mode",
        bool_text(pending.safe_mode));
    lifecycle->set_session_fact(
        std::string(kPendingForwardedActivationFactPrefix) + ".headless",
        bool_text(pending.headless));
    lifecycle->set_session_fact(
        std::string(kPendingForwardedActivationFactPrefix) + ".command_line_count",
        std::to_string(pending.command_line.size()));
    for (size_t index = 0; index < pending.command_line.size(); ++index) {
        lifecycle->set_session_fact(pending_activation_command_line_fact_key(index),
                                    pending.command_line[index]);
    }
    clear_stale_command_line_facts(pending.command_line.size());
    set_or_clear_pending_activation_fact(*lifecycle, "reason", pending.reason);
}

void Application::clear_pending_forwarded_activation_request() {
    pending_forwarded_activation_request_.reset();
    sync_pending_forwarded_activation_facts();
}

void Application::queue_forwarded_activation_request(
    const core::LaunchActivationRequest& request,
    std::string_view reason) {
    pending_forwarded_activation_request_ = app::ForwardedForegroundActivationRequest{
        .request_id = request.request_id,
        .created_at = request.created_at,
        .sender_process_id = request.sender_process_id,
        .application_name = request.application_name,
        .requested_project_path = normalized_project_path(request.requested_project_path),
        .working_dir = request.working_dir,
        .command_line = request.command_line,
        .restore_previous_session = request.restore_previous_session,
        .suppress_recovery = request.suppress_recovery,
        .safe_mode = request.safe_mode,
        .headless = request.headless,
        .reason = std::string(reason),
    };
    sync_pending_forwarded_activation_facts();
}

Result<void> Application::sync_active_workspace_surface(std::string_view surface,
                                                        std::string_view action) {
    active_surface_ = resolved_surface_name(surface);

    core::LifecycleKernel* lifecycle = this->lifecycle();
    if (lifecycle == nullptr) {
        return {};
    }

    lifecycle->set_active_surface(active_surface_);
    if (!action.empty()) {
        lifecycle->note_action(action);
    }
    HOLA_TRY(sync_project_workspace(*lifecycle, project_, active_surface_));
    sync_active_workspace_context_facts();
    sync_crash_context();
    return {};
}

bool Application::new_project() {
    project_.reset();
    playing_ = false;
    playhead_ = Rational(0);
    play_start_time_ = Rational(0);
    active_surface_ = resolved_surface_name(active_surface_);

    if (initialized_) {
        const auto discard_result = discard_startup_restore_contexts();
        if (!discard_result.ok()) {
            HOLA_WARN("Failed to discard startup restore contexts for new project: %s",
                      discard_result.error().to_string().c_str());
            return false;
        }
    }

    if (core::LifecycleKernel* lifecycle = this->lifecycle(); lifecycle != nullptr) {
        lifecycle->note_action("project.new");
        lifecycle->set_playback_state(playhead_, playing_);
        if (auto result = sync_project_workspace(*lifecycle, project_, active_surface_); !result.ok()) {
            HOLA_WARN("Project workspace sync failed after new project: %s",
                      result.error().to_string().c_str());
        }
        sync_active_workspace_context_facts();
        sync_crash_context();
    }
    return true;
}

Result<void> Application::open_project_result(const std::string& path_text) {
    HOLA_TRY(project_.load_result(path_text));

    active_surface_ = resolved_surface_name(active_surface_);
    playing_ = false;
    playhead_ = Rational(0);
    play_start_time_ = Rational(0);

    if (initialized_) {
        HOLA_TRY(discard_startup_restore_contexts());
    }

    if (core::LifecycleKernel* lifecycle = this->lifecycle(); lifecycle != nullptr) {
        lifecycle->note_action("project.open");
        lifecycle->set_playback_state(playhead_, playing_);
        HOLA_TRY(sync_project_workspace(*lifecycle, project_, active_surface_));
        sync_active_workspace_context_facts();
        sync_crash_context();
        if (!project_.is_modified()) {
            clear_recovery_autosave();
        }
    }
    return {};
}

Result<void> Application::save_project_result() {
    if (project_.path().empty()) {
        return Status::failed_precondition("project has no save path",
                                           std::string(kApplicationDomain));
    }

    HOLA_TRY(project_.save_result(project_.path()));
    clear_recovery_autosave();

    if (core::LifecycleKernel* lifecycle = this->lifecycle(); lifecycle != nullptr) {
        lifecycle->note_action("project.save");
        lifecycle->note_project_saved(project_.path());
        HOLA_TRY(sync_project_workspace(*lifecycle, project_, active_surface_));
        sync_crash_context();
    }
    return {};
}

Result<void> Application::save_project_as_result(const std::string& path_text) {
    HOLA_TRY(project_.save_result(path_text));
    clear_recovery_autosave();

    if (core::LifecycleKernel* lifecycle = this->lifecycle(); lifecycle != nullptr) {
        lifecycle->note_action("project.save_as");
        lifecycle->note_project_saved(project_.path());
        HOLA_TRY(sync_project_workspace(*lifecycle, project_, active_surface_));
        sync_crash_context();
    }
    return {};
}

Result<void> Application::import_media_result(const std::string& path_text) {
    HOLA_TRY(project_.import_asset_result(path_text));

    if (core::LifecycleKernel* lifecycle = this->lifecycle(); lifecycle != nullptr) {
        lifecycle->note_action("project.import_media");
        HOLA_TRY(sync_project_workspace(*lifecycle, project_, active_surface_));
        sync_crash_context();
    }
    return {};
}

Result<void> Application::export_media_result(const Encoder::Config& config) {
    if (!initialized_) {
        return Status::failed_precondition("application is not initialized",
                                           std::string(kApplicationDomain));
    }
    if (config.path.empty()) {
        return Status::invalid_argument("export path is empty", std::string(kApplicationDomain));
    }
    if (project_.assets().size() == 0) {
        return Status::failed_precondition("project has no media to export",
                                           std::string(kApplicationDomain));
    }

    return Status::unsupported("application export pipeline is not wired to timeline rendering yet",
                               std::string(kApplicationDomain));
}

bool Application::open_project(const std::string& path_text) {
    return open_project_result(path_text).ok();
}

bool Application::save_project() {
    return save_project_result().ok();
}

bool Application::save_project_as(const std::string& path_text) {
    return save_project_as_result(path_text).ok();
}

bool Application::import_media(const std::string& path_text) {
    return import_media_result(path_text).ok();
}

bool Application::export_media(const Encoder::Config& config) {
    return export_media_result(config).ok();
}

void Application::play() {
    playing_ = true;
    last_playback_tick_ms_ = now_ms();
    if (core::LifecycleKernel* lifecycle = this->lifecycle(); lifecycle != nullptr) {
        lifecycle->note_action("transport.play");
        lifecycle->set_playback_state(playhead_, true);
    }
    sync_crash_context();
}

void Application::pause() {
    playing_ = false;
    if (core::LifecycleKernel* lifecycle = this->lifecycle(); lifecycle != nullptr) {
        lifecycle->note_action("transport.pause");
        lifecycle->set_playback_state(playhead_, false);
    }
    sync_crash_context();
}

void Application::stop() {
    playing_ = false;
    playhead_ = Rational(0);
    play_start_time_ = Rational(0);
    if (core::LifecycleKernel* lifecycle = this->lifecycle(); lifecycle != nullptr) {
        lifecycle->note_action("transport.stop");
        lifecycle->set_playback_state(playhead_, false);
    }
    sync_crash_context();
}

void Application::seek(const Rational& time) {
    playhead_ = time < Rational(0) ? Rational(0) : time;
    if (core::LifecycleKernel* lifecycle = this->lifecycle(); lifecycle != nullptr) {
        lifecycle->note_action("transport.seek");
        lifecycle->set_playback_state(playhead_, playing_);
    }
}

void Application::request_exit() {
    exit_requested_ = true;
    if (core::LifecycleKernel* lifecycle = this->lifecycle(); lifecycle != nullptr) {
        lifecycle->note_action("application.run.exit_requested");
    }
}

Application& Application::instance() {
    static Application s_instance;
    return s_instance;
}

void Application::process_pending_forwarded_activation_request() {
    if (!pending_forwarded_activation_request_.has_value() ||
        !foreground_activation_available(config_)) {
        return;
    }

    core::LifecycleKernel* lifecycle = this->lifecycle();
    if (lifecycle == nullptr || !lifecycle->is_primary_instance()) {
        return;
    }

    const auto request = *pending_forwarded_activation_request_;
    replay_active_workspace_context_for_forwarded_activation();
    if (const auto sync_result =
            sync_active_workspace_surface(active_surface_,
                                          "launch.forwarded.process_foreground_activation");
        !sync_result.ok()) {
        HOLA_WARN("Forwarded foreground activation surface sync failed: %s",
                  sync_result.error().to_string().c_str());
    }
    sync_processed_activation_facts(*lifecycle, request);
    clear_pending_forwarded_activation_request();
}

void Application::replay_active_workspace_context_for_forwarded_activation() {
    auto log_replay_failure = [](std::string_view surface, const Status& status) {
        HOLA_WARN("Forwarded foreground activation could not replay %s context: %s",
                  std::string(surface).c_str(),
                  status.to_string().c_str());
    };

    auto replay_notebook = [&](std::string_view binding_key, std::string_view panel_host) {
        if (binding_key.empty() || panel_host.empty()) {
            return false;
        }

        if (const auto take_over =
                notebook_context_host_.take_over_panel(binding_key, panel_host);
            !take_over.ok()) {
            log_replay_failure("hola.notebook", take_over.error());
            return false;
        }

        notebook_activation_source_ = "forwarded";
        active_surface_ = "hola.notebook";
        return true;
    };
    auto replay_editor = [&](std::string_view binding_key, std::string_view panel_host) {
        if (binding_key.empty() || panel_host.empty()) {
            return false;
        }

        if (const auto take_over =
                editor_command_context_host_.take_over_panel(binding_key, panel_host);
            !take_over.ok()) {
            log_replay_failure("hola.ide", take_over.error());
            return false;
        }

        editor_activation_source_ = "forwarded";
        active_surface_ = "hola.ide";
        return true;
    };
    auto replay_animation = [&](std::string_view binding_key, std::string_view panel_host) {
        if (binding_key.empty() || panel_host.empty()) {
            return false;
        }

        if (const auto take_over =
                animation_workspace_context_host_.take_over_panel(binding_key, panel_host);
            !take_over.ok()) {
            log_replay_failure("hola.animation", take_over.error());
            return false;
        }

        animation_activation_source_ = "forwarded";
        active_surface_ = "hola.animation";
        return true;
    };

    const std::string surface = resolved_surface_name(active_surface_);
    if (surface == "hola.notebook" &&
        replay_notebook(notebook_context_host_.current_notebook_context(),
                        notebook_context_host_.active_panel_host())) {
        return;
    }

    if (surface == "hola.ide" &&
        replay_editor(editor_command_context_host_.current_command_context(),
                      editor_command_context_host_.active_panel_host())) {
        return;
    }

    if (surface == "hola.animation" &&
        replay_animation(animation_workspace_context_host_.current_animation_context(),
                         animation_workspace_context_host_.active_panel_host())) {
        return;
    }

    core::LifecycleKernel* lifecycle = this->lifecycle();
    bool notebook_target_tried = false;
    bool editor_target_tried = false;
    bool animation_target_tried = false;
    auto try_restore_target_for_surface = [&](std::string_view target_surface) {
        if (target_surface == "hola.notebook") {
            notebook_target_tried = true;
            const app::WorkspaceRestoreActivationTarget target =
                workspace_restore_.resolve_notebook_activation_target(
                    lifecycle,
                    kStartupNotebookRestorePanelHost);
            return replay_notebook(target.binding_key, target.panel_host);
        }

        if (target_surface == "hola.ide") {
            editor_target_tried = true;
            const app::WorkspaceRestoreActivationTarget target =
                workspace_restore_.resolve_editor_activation_target(
                    lifecycle,
                    kStartupEditorRestorePanelHost);
            return replay_editor(target.binding_key, target.panel_host);
        }

        if (target_surface == "hola.animation") {
            animation_target_tried = true;
            const app::WorkspaceRestoreActivationTarget target =
                workspace_restore_.resolve_animation_activation_target(
                    lifecycle,
                    kStartupAnimationRestorePanelHost);
            return replay_animation(target.binding_key, target.panel_host);
        }

        return false;
    };

    if (surface == "hola.notebook" && try_restore_target_for_surface(surface)) {
        return;
    }
    if (surface == "hola.ide" && try_restore_target_for_surface(surface)) {
        return;
    }
    if (surface == "hola.animation" && try_restore_target_for_surface(surface)) {
        return;
    }

    if (notebook_activation_source_ == "persisted" &&
        !notebook_target_tried &&
        try_restore_target_for_surface("hola.notebook")) {
        return;
    }
    if (editor_activation_source_ == "persisted" &&
        !editor_target_tried &&
        try_restore_target_for_surface("hola.ide")) {
        return;
    }
    if (animation_activation_source_ == "persisted" &&
        !animation_target_tried &&
        try_restore_target_for_surface("hola.animation")) {
        return;
    }

    const std::string preferred_surface = resolved_surface_name(workspace_restore_.preferred_surface());
    if (!is_generic_workspace_surface(preferred_surface)) {
        if (preferred_surface == "hola.notebook" &&
            !notebook_target_tried &&
            try_restore_target_for_surface(preferred_surface)) {
            return;
        }
        if (preferred_surface == "hola.ide" &&
            !editor_target_tried &&
            try_restore_target_for_surface(preferred_surface)) {
            return;
        }
        if (preferred_surface == "hola.animation" &&
            !animation_target_tried &&
            try_restore_target_for_surface(preferred_surface)) {
            return;
        }
    }

    if (!notebook_target_tried && try_restore_target_for_surface("hola.notebook")) {
        return;
    }
    if (!editor_target_tried && try_restore_target_for_surface("hola.ide")) {
        return;
    }
    if (!animation_target_tried && try_restore_target_for_surface("hola.animation")) {
        return;
    }
}

void Application::main_loop_tick() {
    process_pending_forwarded_activation_request();
    process_forwarded_launches();
    update_playback();
    maybe_autosave_project();
    render_current_frame();

    sync_lifecycle_state();
    heartbeat_runtime_services();
    maybe_publish_runtime_health_report();
    maybe_checkpoint_session();
}

void Application::update_playback() {
    if (!playing_) {
        last_playback_tick_ms_ = now_ms();
        return;
    }

    const i64 now = now_ms();
    const i64 delta_ms = now - last_playback_tick_ms_;
    last_playback_tick_ms_ = now;
    if (delta_ms <= 0) {
        return;
    }

    playhead_ += Rational(delta_ms, 1000);
}

void Application::render_current_frame() {
    if (!initialized_) {
        return;
    }
}

void Application::heartbeat_runtime_services() {
    core::LifecycleKernel* lifecycle = this->lifecycle();
    if (lifecycle == nullptr) {
        return;
    }

    for (const auto& service : lifecycle->services().snapshot()) {
        if (!service_supports_runtime_heartbeat(service.state)) {
            continue;
        }

        const auto heartbeat_result = lifecycle->note_service_heartbeat(service.name);
        if (!heartbeat_result.ok() &&
            heartbeat_result.error().code() != StatusCode::NotFound) {
            HOLA_WARN("Runtime service heartbeat failed for '%s': %s",
                      service.name.c_str(),
                      heartbeat_result.error().to_string().c_str());
        }
    }
}

void Application::maybe_publish_runtime_health_report() {
    core::LifecycleKernel* lifecycle = this->lifecycle();
    if (lifecycle == nullptr) {
        return;
    }

    const i64 interval_ms = effective_health_report_interval_ms();
    if (interval_ms <= 0) {
        return;
    }

    const i64 now = now_ms();
    if (last_health_report_ms_ > 0 && now - last_health_report_ms_ < interval_ms) {
        return;
    }

    diag::HealthSessionReporter reporter(lifecycle);
    reporter.register_default_checks(lifecycle->paths());
    const auto snapshot = reporter.publish("diag.health", false);
    if (!snapshot.publish_status.ok()) {
        HOLA_WARN("Runtime health report publish failed: %s",
                  snapshot.publish_status.to_string().c_str());
        return;
    }

    lifecycle->set_session_fact("diag.health.last_runtime_publish_at", std::to_string(now));
    last_health_report_ms_ = now;
}

void Application::sync_active_workspace_context_facts() {
    core::LifecycleKernel* lifecycle = this->lifecycle();
    if (lifecycle == nullptr) {
        return;
    }

    lifecycle->set_session_fact("workspace.context.active.surface",
                                resolved_surface_name(active_surface_));
    set_or_clear_session_fact(*lifecycle,
                              "workspace.context.active.notebook_binding_key",
                              notebook_context_host_.current_notebook_context());
    set_or_clear_session_fact(*lifecycle,
                              "workspace.context.active.notebook_panel_host",
                              notebook_context_host_.active_panel_host());
    set_or_clear_session_fact(*lifecycle,
                              "workspace.context.active.notebook_activation_source",
                              notebook_activation_source_);
    set_or_clear_session_fact(*lifecycle,
                              "workspace.context.active.editor_binding_key",
                              editor_command_context_host_.current_command_context());
    set_or_clear_session_fact(*lifecycle,
                              "workspace.context.active.editor_panel_host",
                              editor_command_context_host_.active_panel_host());
    set_or_clear_session_fact(*lifecycle,
                              "workspace.context.active.editor_activation_source",
                              editor_activation_source_);
    set_or_clear_session_fact(*lifecycle,
                              "workspace.context.active.animation_binding_key",
                              animation_workspace_context_host_.current_animation_context());
    set_or_clear_session_fact(*lifecycle,
                              "workspace.context.active.animation_panel_host",
                              animation_workspace_context_host_.active_panel_host());
    set_or_clear_session_fact(*lifecycle,
                              "workspace.context.active.animation_activation_source",
                              animation_activation_source_);
}

void Application::sync_lifecycle_state() {
    if (core::LifecycleKernel* lifecycle = this->lifecycle(); lifecycle != nullptr) {
        lifecycle->set_playback_state(playhead_, playing_);
    }
}

void Application::sync_crash_context() {
    if (core::LifecycleKernel* lifecycle = this->lifecycle(); lifecycle != nullptr) {
        update_project_facts(*lifecycle, project_);
        const std::string surface = resolved_surface_name(active_surface_);
        const std::string playing = playing_ ? "true" : "false";
        sync_crash_context_fact(*lifecycle, "crash_context.active_surface", surface);
        sync_crash_context_fact(*lifecycle, "crash_context.playing", playing);
    }
}

i64 Application::effective_autosave_interval_seconds() const {
    if (config_.autosave_interval_seconds_overridden) {
        return (std::max<i64>)(1, static_cast<i64>(config_.autosave_interval_seconds));
    }
    const core::LifecycleKernel* lifecycle = this->lifecycle();
    if (lifecycle == nullptr) {
        return 300;
    }
    return (std::max<i64>)(1, lifecycle->config().get_i64("runtime.autosave_interval_seconds", 300));
}

i64 Application::effective_session_checkpoint_interval_ms() const {
    const core::LifecycleKernel* lifecycle = this->lifecycle();
    if (lifecycle == nullptr) {
        return 0;
    }
    return (std::max<i64>)(0,
                           lifecycle->config().get_i64("runtime.session_checkpoint_interval_ms",
                                                       5000));
}

i64 Application::effective_health_report_interval_ms() const {
    const core::LifecycleKernel* lifecycle = this->lifecycle();
    if (lifecycle == nullptr) {
        return 0;
    }
    return (std::max<i64>)(0,
                           lifecycle->config().get_i64("runtime.health_report_interval_ms",
                                                       30000));
}

i64 Application::effective_run_until_idle_ms() const {
    return (std::max<i64>)(0, static_cast<i64>(config_.run_until_idle_ms));
}

i64 Application::effective_run_loop_sleep_ms() const {
    return (std::max<i64>)(1, static_cast<i64>(config_.run_loop_sleep_ms));
}

void Application::maybe_autosave_project() {
    if (!project_.is_modified()) {
        return;
    }

    core::LifecycleKernel* lifecycle = this->lifecycle();
    if (lifecycle == nullptr) {
        return;
    }
    if (!lifecycle->should_autosave(effective_autosave_interval_seconds())) {
        return;
    }

    const auto autosave_result = force_recovery_autosave("autosave.timer");
    if (!autosave_result.ok()) {
        HOLA_WARN("Project autosave failed: %s", autosave_result.error().to_string().c_str());
    }
}

void Application::maybe_checkpoint_session() {
    core::LifecycleKernel* lifecycle = this->lifecycle();
    if (lifecycle == nullptr) {
        return;
    }

    const i64 interval_ms = effective_session_checkpoint_interval_ms();
    if (interval_ms <= 0) {
        return;
    }

    const i64 now = now_ms();
    if (last_session_checkpoint_ms_ > 0 &&
        now - last_session_checkpoint_ms_ < interval_ms) {
        return;
    }

    const auto sync_workspace_result = sync_restored_workspace_runtime();
    if (!sync_workspace_result.ok()) {
        HOLA_WARN("Workspace runtime sync before checkpoint failed: %s",
                  sync_workspace_result.error().to_string().c_str());
        return;
    }

    const auto checkpoint_result = lifecycle->checkpoint_session();
    if (!checkpoint_result.ok()) {
        HOLA_WARN("Session checkpoint failed: %s",
                  checkpoint_result.error().to_string().c_str());
        return;
    }

    last_session_checkpoint_ms_ = now;
}

Result<void> Application::force_recovery_autosave(std::string_view action) {
    core::LifecycleKernel* lifecycle = this->lifecycle();
    if (lifecycle == nullptr) {
        return {};
    }
    if (!project_.is_modified()) {
        return {};
    }

    sync_restored_workspace_runtime_best_effort("recovery autosave");

    const std::string autosave_path = lifecycle->session().project.autosave_path;
    if (autosave_path.empty()) {
        return Status::failed_precondition("lifecycle did not provide an autosave path",
                                           std::string(kApplicationDomain));
    }

    HOLA_TRY(project_.autosave_result(autosave_path));
    lifecycle->note_autosave(autosave_path);
    lifecycle->note_action(action);
    HOLA_TRY(sync_project_workspace(*lifecycle, project_, active_surface_));
    sync_crash_context();
    return {};
}

void Application::process_forwarded_launches() {
    core::LifecycleKernel* lifecycle = this->lifecycle();
    if (lifecycle == nullptr || !lifecycle->is_primary_instance()) {
        return;
    }
    const bool activation_available = foreground_activation_available(config_);

    const i64 now = now_ms();
    if (last_forwarded_launch_poll_ms_ > 0 &&
        now - last_forwarded_launch_poll_ms_ < kForwardLaunchPollIntervalMs) {
        return;
    }
    last_forwarded_launch_poll_ms_ = now;

    auto requests = lifecycle->poll_launch_requests();
    if (!requests.ok()) {
        HOLA_WARN("Forwarded launch polling failed: %s", requests.error().to_string().c_str());
        return;
    }

    struct PendingBatchActivationRequest {
        core::LaunchActivationRequest request;
        std::string reason;
    };

    // Batch processing publishes only the terminal foreground-activation outcome.
    std::optional<PendingBatchActivationRequest> pending_batch_activation_request;
    bool batch_activation_state_touched = false;

    for (const auto& request : requests.value()) {
        const std::string requested_project_path =
            normalized_project_path(request.requested_project_path);
        const app::ForwardedLaunchContract contract =
            app::evaluate_forwarded_launch_contract(request.safe_mode,
                                                    request.headless,
                                                    config_.safe_mode,
                                                    config_.headless);
        const bool compatible = contract.compatible;

        bool accepted = compatible;
        bool queue_activation = false;
        std::string status;
        std::string activation_reason;
        std::string detail = compatible
                                 ? "primary instance acknowledged forwarded launch"
                                 : contract.incompatible_detail;

        lifecycle->set_session_fact("launch.forwarded.last_request_id",
                                    request.request_id.to_string());
        lifecycle->set_session_fact("launch.forwarded.last_sender_process_id",
                                    std::to_string(request.sender_process_id));
        lifecycle->set_session_fact("launch.forwarded.last_requested_project_path",
                                    requested_project_path);
        lifecycle->set_session_fact("launch.forwarded.last_requested_safe_mode",
                                    bool_text(request.safe_mode));
        lifecycle->set_session_fact("launch.forwarded.last_requested_headless",
                                    bool_text(request.headless));
        lifecycle->set_session_fact("launch.forwarded.primary_safe_mode",
                                    bool_text(config_.safe_mode));
        lifecycle->set_session_fact("launch.forwarded.primary_headless",
                                    bool_text(config_.headless));
        lifecycle->set_session_fact("launch.forwarded.primary_foreground_activation_available",
                                    bool_text(activation_available));
        lifecycle->set_session_fact("launch.forwarded.last_compatibility",
                                    contract.compatibility);

        if (!compatible) {
            const app::ForwardedLaunchDecision decision =
                app::reject_forwarded_launch_incompatible_semantics(contract);
            lifecycle->note_action(decision.action);
            accepted = decision.accepted;
            status = decision.status;
            detail = decision.detail;
        } else if (!requested_project_path.empty()) {
            if (is_same_project_path(requested_project_path, project_.path())) {
                lifecycle->note_action("launch.forwarded.project_already_open");
                detail = "project already active in primary instance";
                queue_activation = activation_available;
                activation_reason = "project_already_open";
            } else if (project_.is_modified()) {
                lifecycle->note_action("launch.forwarded.rejected_dirty_project");
                accepted = false;
                detail = dirty_forwarded_launch_detail(project_);
            } else {
                const auto open_result = open_project_result(requested_project_path);
                accepted = open_result.ok();
                if (accepted) {
                    lifecycle->note_action("launch.forwarded.opened_project");
                    detail = "project opened in primary instance";
                    queue_activation = activation_available;
                    activation_reason = "project_opened";
                } else {
                    lifecycle->note_action("launch.forwarded.rejected_project_open_failed");
                    detail = open_result.error().to_string();
                }
            }
        } else {
            const app::ForwardedLaunchDecision decision = activation_available
                ? app::accept_forwarded_launch_foreground_activation_requested()
                : app::reject_forwarded_launch_no_project_activation_unavailable();
            lifecycle->note_action(decision.action);
            accepted = decision.accepted;
            status = decision.status;
            detail = decision.detail;
            queue_activation = accepted;
            activation_reason = accepted ? "no_project_path" : std::string{};
        }

        if (accepted && queue_activation) {
            pending_batch_activation_request = PendingBatchActivationRequest{
                .request = request,
                .reason = activation_reason,
            };
            batch_activation_state_touched = true;
        } else if (batch_activation_state_touched) {
            pending_batch_activation_request.reset();
        }

        if (status.empty()) {
            status = accepted ? "accepted" : "rejected";
        }
        lifecycle->set_session_fact("launch.forwarded.last_status", status);
        lifecycle->set_session_fact("launch.forwarded.last_detail", detail);

        const auto ack = lifecycle->acknowledge_launch_request(request.request_id, accepted, detail);
        if (!ack.ok()) {
            HOLA_WARN("Forwarded launch acknowledgement failed: %s",
                      ack.error().to_string().c_str());
        }
    }

    if (!batch_activation_state_touched) {
        return;
    }

    if (pending_batch_activation_request.has_value()) {
        queue_forwarded_activation_request(pending_batch_activation_request->request,
                                           pending_batch_activation_request->reason);
    } else {
        clear_pending_forwarded_activation_request();
    }
}

void Application::clear_recovery_autosave() {
    core::LifecycleKernel* lifecycle = this->lifecycle();
    if (lifecycle == nullptr) {
        return;
    }

    sync_restored_workspace_runtime_best_effort("clearing recovery autosave");

    const std::string autosave_path = lifecycle->session().project.autosave_path;
    const auto remove_result = remove_file_if_exists(autosave_path);
    if (!remove_result.ok()) {
        HOLA_WARN("Failed to clear recovery autosave '%s': %s",
                  autosave_path.c_str(),
                  remove_result.error().to_string().c_str());
    }

    lifecycle->clear_autosave();
    if (auto sync_result = sync_project_workspace(*lifecycle, project_, active_surface_);
        !sync_result.ok()) {
        HOLA_WARN("Project workspace sync failed after clearing recovery autosave: %s",
                  sync_result.error().to_string().c_str());
    }
}

} // namespace hola
