// hola/ui/workbench_session.cpp - Formal workbench governance and lifecycle session
#include "hola/ui/workbench_session.h"

#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/core/path_utils.h"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <thread>
#include <unordered_set>
#include <utility>

namespace hola::ui {

namespace {

constexpr std::string_view kSessionDomain = "ui.workbench_session";
using Token = JsonReader::Token;

static std::string stable_id_to_string(const StableId& id) {
    return id.is_nil() ? std::string{} : id.to_string();
}

static Result<void> parse_stable_id_text(std::string_view text, StableId& out) {
    if (text.empty()) {
        out = {};
        return {};
    }

    auto parsed = StableId::parse(text, kSessionDomain.data());
    if (!parsed.ok()) {
        return parsed.error();
    }
    out = parsed.value();
    return {};
}

static Result<std::string> read_string(JsonReader& reader, std::string_view message) {
    if (reader.next() != Token::String) {
        return Status::parse_error(std::string(message), kSessionDomain.data());
    }
    return std::string(reader.string_value());
}

static Result<i64> read_i64(JsonReader& reader, std::string_view message) {
    if (reader.next() != Token::Number) {
        return Status::parse_error(std::string(message), kSessionDomain.data());
    }
    return reader.integer_value();
}

static Result<bool> read_bool(JsonReader& reader, std::string_view message) {
    if (reader.next() != Token::Bool) {
        return Status::parse_error(std::string(message), kSessionDomain.data());
    }
    return reader.bool_value();
}

static std::string workflow_kind_name(WorkbenchWorkflowKind kind) {
    switch (kind) {
        case WorkbenchWorkflowKind::LayoutMutation:
            return "layout_mutation";
        case WorkbenchWorkflowKind::BridgeMutation:
            return "bridge_mutation";
        case WorkbenchWorkflowKind::AutomationDispatch:
            return "automation_dispatch";
        case WorkbenchWorkflowKind::DeliveryHandoff:
            return "delivery_handoff";
        case WorkbenchWorkflowKind::DiagnosticsRecovery:
            return "diagnostics_recovery";
        case WorkbenchWorkflowKind::PluginLifecycle:
            return "plugin_lifecycle";
        case WorkbenchWorkflowKind::SceneSwitch:
            return "scene_switch";
        default:
            return "workflow";
    }
}

static std::string surface_layout_mutation_kind_name(WorkbenchSurfaceLayoutMutationKind kind) {
    switch (kind) {
        case WorkbenchSurfaceLayoutMutationKind::Dock:
            return "dock";
        case WorkbenchSurfaceLayoutMutationKind::Float:
            return "float";
        case WorkbenchSurfaceLayoutMutationKind::Suspend:
            return "suspend";
        case WorkbenchSurfaceLayoutMutationKind::Resume:
            return "resume";
        case WorkbenchSurfaceLayoutMutationKind::Focus:
            return "focus";
        case WorkbenchSurfaceLayoutMutationKind::Close:
            return "close";
        case WorkbenchSurfaceLayoutMutationKind::Reopen:
            return "reopen";
        default:
            return "layout";
    }
}

static std::string sanitize_path_component(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (char ch : text) {
        const unsigned char value = static_cast<unsigned char>(ch);
        if (std::isalnum(value) != 0 || ch == '_' || ch == '-' || ch == '.') {
            out.push_back(static_cast<char>(value));
        } else if (std::isspace(value) != 0) {
            out.push_back('_');
        }
    }
    if (out.empty()) {
        return "workbench";
    }
    return out;
}

static std::string default_surface_layout_workflow_key(
    const WorkbenchSurfaceLayoutMutationRequest& request) {
    return "layout_" + surface_layout_mutation_kind_name(request.kind) + "_" +
           sanitize_path_component(request.panel_key);
}

static std::string default_surface_layout_note(const WorkbenchSurfaceLayoutMutationRequest& request) {
    std::string note = surface_layout_mutation_kind_name(request.kind);
    note += " surface ";
    note += request.panel_key;
    if (request.kind == WorkbenchSurfaceLayoutMutationKind::Dock &&
        !request.relative_panel_key.empty()) {
        note += " relative_to ";
        note += request.relative_panel_key;
    }
    return note;
}

static bool workspace_key_needs_session_default(std::string_view workspace_key) {
    return workspace_key.empty() || workspace_key == "default";
}

static std::string effective_session_workspace_key(const WorkbenchSessionOptions& options,
                                                   const std::shared_ptr<Workbench>& workbench) {
    if (!workspace_key_needs_session_default(options.workspace_key)) {
        return options.workspace_key;
    }
    if (workbench != nullptr &&
        !workspace_key_needs_session_default(workbench->options().workspace_key)) {
        return workbench->options().workspace_key;
    }
    return "default";
}

static bool is_terminal_task_state(WorkbenchTaskState state) {
    switch (state) {
        case WorkbenchTaskState::Completed:
        case WorkbenchTaskState::Failed:
        case WorkbenchTaskState::Cancelled:
            return true;
        default:
            return false;
    }
}

struct WorkbenchRecoveryExecutionPlan {
    WorkbenchRecoveryPlan workbench_plan;
    std::vector<StableId> retry_task_ids;
};

static WorkbenchRecoveryExecutionPlan split_recovery_execution_plan(
    const WorkbenchRecoveryPlan& plan) {
    WorkbenchRecoveryExecutionPlan execution_plan;
    execution_plan.workbench_plan.plan_id = plan.plan_id;
    execution_plan.workbench_plan.report_id = plan.report_id;
    execution_plan.workbench_plan.actions.reserve(plan.actions.size());
    execution_plan.retry_task_ids.reserve(plan.actions.size());

    for (const auto& action : plan.actions) {
        if (action.kind == WorkbenchRecoveryActionKind::RetryTask) {
            execution_plan.retry_task_ids.push_back(action.subject_id);
            continue;
        }
        execution_plan.workbench_plan.actions.push_back(action);
    }

    return execution_plan;
}

static Status validate_session_workspace_key(std::string_view value,
                                             std::string_view session_workspace_key,
                                             std::string_view field_name) {
    if (workspace_key_needs_session_default(value) || value == session_workspace_key) {
        return {};
    }
    return Status::failed_precondition(std::string(field_name) +
                                           " must match the attached workbench session workspace",
                                       "ui.workbench_session");
}

static bool surface_descriptor_uses_relative_docking(const WorkbenchSurfaceDescriptor& descriptor) {
    return descriptor.initial_placement != WorkbenchDockPlacement::Root &&
           descriptor.initial_placement != WorkbenchDockPlacement::Floating;
}

static bool surface_descriptor_uses_hidden_lifecycle(const WorkbenchSurfaceDescriptor& descriptor) {
    return descriptor.panel.lifecycle == WorkbenchPanelLifecycle::Suspended ||
           descriptor.panel.lifecycle == WorkbenchPanelLifecycle::Closed;
}

static Result<StableId> resolve_surface_relative_panel_id(Workbench* workbench,
                                                          const WorkbenchSurfaceDescriptor& descriptor) {
    if (workbench == nullptr) {
        return Status::failed_precondition("workbench is not attached", "ui.workbench_session");
    }
    if (!surface_descriptor_uses_relative_docking(descriptor)) {
        return StableId{};
    }
    if (descriptor.relative_panel_key.empty()) {
        return Status::invalid_argument("surface relative_panel_key cannot be empty",
                                        "ui.workbench_session");
    }

    const auto* relative_panel = workbench->panel_by_key(descriptor.relative_panel_key);
    if (relative_panel == nullptr) {
        return Status::not_found("surface relative panel not found: " +
                                     descriptor.relative_panel_key,
                                 "ui.workbench_session");
    }
    if (relative_panel->dock_node_id.is_nil()) {
        return Status::failed_precondition("surface relative panel is not docked: " +
                                               descriptor.relative_panel_key,
                                           "ui.workbench_session");
    }
    return relative_panel->id;
}

static Status validate_surface_layout_preconditions(Workbench* workbench,
                                                    const WorkbenchSurfaceDescriptor& descriptor) {
    if (!descriptor.apply_layout_on_register) {
        return {};
    }
    if (descriptor.tab_index < -1) {
        return Status::invalid_argument("surface tab_index cannot be less than -1",
                                        "ui.workbench_session");
    }
    if (descriptor.tab_index >= 0 && surface_descriptor_uses_hidden_lifecycle(descriptor)) {
        return Status::failed_precondition("surface tab_index requires an active docked placement",
                                           "ui.workbench_session");
    }
    if (workbench == nullptr) {
        return Status::failed_precondition("workbench is not attached", "ui.workbench_session");
    }
    if (surface_descriptor_uses_hidden_lifecycle(descriptor)) {
        return {};
    }

    const bool requests_floating =
        descriptor.initial_placement == WorkbenchDockPlacement::Floating ||
        descriptor.panel.lifecycle == WorkbenchPanelLifecycle::Floating;
    if (requests_floating && !descriptor.panel.policy.floatable) {
        return Status::failed_precondition("surface panel is not floatable for floating placement",
                                           "ui.workbench_session");
    }
    if (requests_floating && descriptor.tab_index >= 0) {
        return Status::failed_precondition("surface tab_index requires a docked placement",
                                           "ui.workbench_session");
    }
    if (surface_descriptor_uses_relative_docking(descriptor)) {
        if (!descriptor.panel.policy.dockable) {
            return Status::failed_precondition("surface panel is not dockable for requested placement",
                                               "ui.workbench_session");
        }
        auto relative_panel_id = resolve_surface_relative_panel_id(workbench, descriptor);
        if (!relative_panel_id.ok()) {
            return relative_panel_id.error();
        }
    }
    return {};
}

static WorkbenchSurfaceCacheState normalize_surface_cache_state(WorkbenchSurfaceCacheState cache,
                                                                std::string_view primary_path,
                                                                std::string_view recovery_path,
                                                                bool modified,
                                                                bool restore_on_launch) {
    if (cache.primary_path.empty()) {
        cache.primary_path = std::string(primary_path);
    }
    if (cache.recovery_path.empty()) {
        cache.recovery_path = std::string(recovery_path);
    }
    if (!cache.modified.has_value()) {
        cache.modified = modified;
    }
    if (!cache.restore_on_launch.has_value()) {
        cache.restore_on_launch = restore_on_launch;
    }
    return cache;
}

static WorkbenchSurfaceCacheState materialize_surface_cache_state(
    WorkbenchSurfaceCacheState cache,
    const StableId& panel_id,
    const StableId& binding_entry_id,
    std::string_view binding_key,
    std::string_view workspace_key,
    i64 last_sync_ms,
    i64 layout_revision) {
    cache.panel_id = panel_id;
    cache.binding_entry_id = binding_entry_id;
    if (cache.kind.empty()) {
        cache.kind = "recovery";
    }
    if (cache.workspace_key.empty() || cache.workspace_key == "default") {
        cache.workspace_key = workspace_key.empty() ? "default" : std::string(workspace_key);
    }
    if (cache.cache_key.empty() && !binding_key.empty() && !cache.recovery_path.empty()) {
        cache.cache_key = std::string(binding_key) + ".recovery";
    }
    if (cache.last_sync_ms <= 0) {
        cache.last_sync_ms = last_sync_ms;
    }
    if (cache.layout_revision <= 0) {
        cache.layout_revision = layout_revision;
    }
    return cache;
}

template <typename T>
static void sync_legacy_cache_fields(T& value) {
    value.primary_path = value.cache.primary_path;
    value.recovery_path = value.cache.recovery_path;
    value.modified = value.cache.modified.value_or(false);
    value.restore_on_launch = value.cache.restore_on_launch.value_or(true);
}

static Status apply_surface_registration_tab_index(Workbench* workbench,
                                                   const WorkbenchSurfaceDescriptor& descriptor,
                                                   const StableId& panel_id,
                                                   StableId dock_node_id = {}) {
    if (descriptor.tab_index < 0) {
        return {};
    }
    if (workbench == nullptr) {
        return Status::failed_precondition("workbench is not attached", "ui.workbench_session");
    }

    if (dock_node_id.is_nil() || workbench->dock_node(dock_node_id) == nullptr) {
        const auto* panel = workbench->panel(panel_id);
        if (panel == nullptr) {
            return Status::not_found("surface panel not found while applying tab_index",
                                     "ui.workbench_session");
        }
        dock_node_id = panel->dock_node_id;
    }
    if (dock_node_id.is_nil()) {
        return Status::failed_precondition("surface tab_index requires a docked panel",
                                           "ui.workbench_session");
    }

    auto attach = workbench->attach_panel_to_tab_group(panel_id,
                                                       dock_node_id,
                                                       descriptor.tab_index);
    if (!attach.ok()) {
        return attach.error();
    }
    return {};
}

static Status apply_surface_registration_layout(Workbench* workbench,
                                                const WorkbenchSurfaceDescriptor& descriptor,
                                                const StableId& panel_id) {
    if (!descriptor.apply_layout_on_register) {
        return {};
    }
    if (workbench == nullptr) {
        return Status::failed_precondition("workbench is not attached", "ui.workbench_session");
    }
    if (surface_descriptor_uses_hidden_lifecycle(descriptor)) {
        return {};
    }

    StableId tab_group_id;
    const bool requests_floating =
        descriptor.initial_placement == WorkbenchDockPlacement::Floating ||
        descriptor.panel.lifecycle == WorkbenchPanelLifecycle::Floating;
    if (requests_floating) {
        HOLA_TRY(workbench->float_panel(panel_id, descriptor.panel.bounds));
    } else if (surface_descriptor_uses_relative_docking(descriptor)) {
        auto relative_panel_id = resolve_surface_relative_panel_id(workbench, descriptor);
        if (!relative_panel_id.ok()) {
            return relative_panel_id.error();
        }
        auto docked = workbench->dock_panel(panel_id,
                                            descriptor.initial_placement,
                                            relative_panel_id.value(),
                                            descriptor.split_ratio);
        if (!docked.ok()) {
            return docked.error();
        }
        tab_group_id = docked.value();
    }
    HOLA_TRY(apply_surface_registration_tab_index(workbench, descriptor, panel_id, tab_group_id));

    if (!descriptor.panel.visible) {
        HOLA_TRY(workbench->set_panel_visibility(panel_id, false));
    }
    if (descriptor.panel.focused && descriptor.panel.visible) {
        HOLA_TRY(workbench->focus_panel(panel_id));
    }
    return {};
}

static void write_surface_cache_state(JsonWriter& writer,
                                      const WorkbenchSurfaceCacheState& cache) {
    writer.begin_object();
    writer.write("panel_id", cache.panel_id.to_string());
    writer.write("binding_entry_id", cache.binding_entry_id.to_string());
    writer.write("cache_key", cache.cache_key);
    writer.write("workspace_key", cache.workspace_key);
    writer.write("kind", cache.kind);
    writer.write("primary_path", cache.primary_path);
    writer.write("recovery_path", cache.recovery_path);
    writer.write("last_sync_ms", cache.last_sync_ms);
    writer.write("layout_revision", cache.layout_revision);
    writer.write("modified", cache.modified.value_or(false));
    writer.write("restore_on_launch", cache.restore_on_launch.value_or(true));
    writer.end_object();
}

static void write_string_array(JsonWriter& writer, const std::vector<std::string>& values) {
    writer.begin_array();
    for (const auto& value : values) {
        writer.value_string(value);
    }
    writer.end_array();
}

static Result<std::vector<std::string>> parse_string_array_json(JsonReader& reader,
                                                                std::string_view field_name) {
    std::vector<std::string> values;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ArrayEnd) {
            break;
        }
        if (token != Token::String) {
            return Status::parse_error(std::string(field_name) + " array items must be strings",
                                       kSessionDomain.data());
        }
        values.emplace_back(reader.string_value());
    }
    return values;
}

static void write_scene_cache_state_json(JsonWriter& writer,
                                         const WorkbenchSurfaceCacheState& cache) {
    writer.begin_object();
    writer.write("primary_path", cache.primary_path);
    writer.write("recovery_path", cache.recovery_path);
    writer.write("workspace_key", cache.workspace_key);
    writer.write("modified", cache.modified.value_or(false));
    writer.write("restore_on_launch", cache.restore_on_launch.value_or(true));
    writer.end_object();
}

static Result<WorkbenchSurfaceCacheState> parse_scene_cache_state_json(JsonReader& reader) {
    WorkbenchSurfaceCacheState cache;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("cache expected key", kSessionDomain.data());
        }

        const std::string key(reader.string_value());
        if (key == "panel_id") {
            auto value = read_string(reader, "cache panel_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id_text(value.value(), cache.panel_id));
        } else if (key == "binding_entry_id") {
            auto value = read_string(reader, "cache binding_entry_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id_text(value.value(), cache.binding_entry_id));
        } else if (key == "cache_key") {
            auto value = read_string(reader, "cache cache_key must be a string");
            if (!value.ok()) return value.error();
            cache.cache_key = std::move(value.value());
        } else if (key == "workspace_key") {
            auto value = read_string(reader, "cache workspace_key must be a string");
            if (!value.ok()) return value.error();
            cache.workspace_key = std::move(value.value());
        } else if (key == "kind") {
            auto value = read_string(reader, "cache kind must be a string");
            if (!value.ok()) return value.error();
            cache.kind = std::move(value.value());
        } else if (key == "primary_path") {
            auto value = read_string(reader, "cache primary_path must be a string");
            if (!value.ok()) return value.error();
            cache.primary_path = std::move(value.value());
        } else if (key == "recovery_path") {
            auto value = read_string(reader, "cache recovery_path must be a string");
            if (!value.ok()) return value.error();
            cache.recovery_path = std::move(value.value());
        } else if (key == "last_sync_ms") {
            auto value = read_i64(reader, "cache last_sync_ms must be a number");
            if (!value.ok()) return value.error();
            cache.last_sync_ms = value.value();
        } else if (key == "layout_revision") {
            auto value = read_i64(reader, "cache layout_revision must be a number");
            if (!value.ok()) return value.error();
            cache.layout_revision = value.value();
        } else if (key == "modified") {
            auto value = read_bool(reader, "cache modified must be a bool");
            if (!value.ok()) return value.error();
            cache.modified = value.value();
        } else if (key == "restore_on_launch") {
            auto value = read_bool(reader, "cache restore_on_launch must be a bool");
            if (!value.ok()) return value.error();
            cache.restore_on_launch = value.value();
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }
    return cache;
}

static void write_scene_binding_json(JsonWriter& writer, const WorkbenchSceneBindingState& binding) {
    const auto cache = normalize_surface_cache_state(binding.cache,
                                                     binding.primary_path,
                                                     binding.recovery_path,
                                                     binding.modified,
                                                     binding.restore_on_launch);
    writer.begin_object();
    writer.write("entry_id", stable_id_to_string(binding.entry_id));
    writer.write("panel_key", binding.panel_key);
    writer.write("binding_key", binding.binding_key);
    writer.write("module", binding.module);
    writer.write("surface", binding.surface);
    writer.write("kind", binding.kind);
    writer.key("cache");
    write_scene_cache_state_json(writer, cache);
    writer.write("primary_path", cache.primary_path);
    writer.write("recovery_path", cache.recovery_path);
    writer.write("modified", cache.modified.value_or(false));
    writer.write("restore_on_launch", cache.restore_on_launch.value_or(true));
    writer.key("tags");
    write_string_array(writer, binding.tags);
    writer.end_object();
}

static Result<WorkbenchSceneBindingState> parse_scene_binding_json(JsonReader& reader) {
    WorkbenchSceneBindingState binding;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("scene binding expected key", kSessionDomain.data());
        }

        const std::string key(reader.string_value());
        if (key == "entry_id") {
            auto value = read_string(reader, "entry_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id_text(value.value(), binding.entry_id));
        } else if (key == "panel_key") {
            auto value = read_string(reader, "panel_key must be a string");
            if (!value.ok()) return value.error();
            binding.panel_key = std::move(value.value());
        } else if (key == "binding_key") {
            auto value = read_string(reader, "binding_key must be a string");
            if (!value.ok()) return value.error();
            binding.binding_key = std::move(value.value());
        } else if (key == "module") {
            auto value = read_string(reader, "module must be a string");
            if (!value.ok()) return value.error();
            binding.module = std::move(value.value());
        } else if (key == "surface") {
            auto value = read_string(reader, "surface must be a string");
            if (!value.ok()) return value.error();
            binding.surface = std::move(value.value());
        } else if (key == "kind") {
            auto value = read_string(reader, "kind must be a string");
            if (!value.ok()) return value.error();
            binding.kind = std::move(value.value());
        } else if (key == "cache") {
            if (reader.next() != Token::ObjectBegin) {
                return Status::parse_error("scene binding cache must be an object",
                                           kSessionDomain.data());
            }
            auto cache = parse_scene_cache_state_json(reader);
            if (!cache.ok()) return cache.error();
            binding.cache = std::move(cache.value());
        } else if (key == "primary_path") {
            auto value = read_string(reader, "primary_path must be a string");
            if (!value.ok()) return value.error();
            binding.primary_path = std::move(value.value());
        } else if (key == "recovery_path") {
            auto value = read_string(reader, "recovery_path must be a string");
            if (!value.ok()) return value.error();
            binding.recovery_path = std::move(value.value());
        } else if (key == "modified") {
            auto value = read_bool(reader, "modified must be a bool");
            if (!value.ok()) return value.error();
            binding.modified = value.value();
        } else if (key == "restore_on_launch") {
            auto value = read_bool(reader, "restore_on_launch must be a bool");
            if (!value.ok()) return value.error();
            binding.restore_on_launch = value.value();
        } else if (key == "tags") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("scene binding tags must be an array",
                                           kSessionDomain.data());
            }
            auto values = parse_string_array_json(reader, "scene binding tags");
            if (!values.ok()) return values.error();
            binding.tags = std::move(values.value());
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }

    binding.cache = normalize_surface_cache_state(std::move(binding.cache),
                                                  binding.primary_path,
                                                  binding.recovery_path,
                                                  binding.modified,
                                                  binding.restore_on_launch);
    binding.primary_path = binding.cache.primary_path;
    binding.recovery_path = binding.cache.recovery_path;
    binding.modified = binding.cache.modified.value_or(false);
    binding.restore_on_launch = binding.cache.restore_on_launch.value_or(true);
    return binding;
}

struct WorkbenchLifecycleBindingMetadata {
    std::string workspace_key = "default";
    StableId scene_id;
    std::string scene_key;
    std::string scene_display_name;
    StableId entry_id;
    StableId panel_id;
    std::string binding_key;
    std::string module = "ui";
    std::string surface = "hola.workbench.panel";
    std::string kind = "panel";
    WorkbenchSurfaceCacheState cache;
    std::string primary_path;
    std::string recovery_path;
    bool modified = false;
    bool restore_on_launch = true;
    i64 last_sync_ms = 0;
    i64 layout_revision = 0;
    std::string panel_key;
    std::string title;
    std::string plugin_key;
    std::vector<std::string> tags;
};

static Result<WorkbenchLifecycleBindingMetadata> parse_lifecycle_binding_metadata_json(
    std::string_view json) {
    JsonReader reader(json);
    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error("binding metadata JSON must start with an object",
                                   kSessionDomain.data());
    }

    WorkbenchLifecycleBindingMetadata metadata;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("binding metadata expected key", kSessionDomain.data());
        }

        const std::string key(reader.string_value());
        if (key == "workspace_key") {
            auto value = read_string(reader, "workspace_key must be a string");
            if (!value.ok()) return value.error();
            metadata.workspace_key = std::move(value.value());
        } else if (key == "scene_id") {
            auto value = read_string(reader, "scene_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id_text(value.value(), metadata.scene_id));
        } else if (key == "scene_key") {
            auto value = read_string(reader, "scene_key must be a string");
            if (!value.ok()) return value.error();
            metadata.scene_key = std::move(value.value());
        } else if (key == "scene_display_name") {
            auto value = read_string(reader, "scene_display_name must be a string");
            if (!value.ok()) return value.error();
            metadata.scene_display_name = std::move(value.value());
        } else if (key == "entry_id") {
            auto value = read_string(reader, "entry_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id_text(value.value(), metadata.entry_id));
        } else if (key == "panel_id") {
            auto value = read_string(reader, "panel_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id_text(value.value(), metadata.panel_id));
        } else if (key == "binding_key") {
            auto value = read_string(reader, "binding_key must be a string");
            if (!value.ok()) return value.error();
            metadata.binding_key = std::move(value.value());
        } else if (key == "module") {
            auto value = read_string(reader, "module must be a string");
            if (!value.ok()) return value.error();
            metadata.module = std::move(value.value());
        } else if (key == "surface") {
            auto value = read_string(reader, "surface must be a string");
            if (!value.ok()) return value.error();
            metadata.surface = std::move(value.value());
        } else if (key == "kind") {
            auto value = read_string(reader, "kind must be a string");
            if (!value.ok()) return value.error();
            metadata.kind = std::move(value.value());
        } else if (key == "cache") {
            if (reader.next() != Token::ObjectBegin) {
                return Status::parse_error("cache must be an object", kSessionDomain.data());
            }
            auto cache = parse_scene_cache_state_json(reader);
            if (!cache.ok()) return cache.error();
            metadata.cache = std::move(cache.value());
        } else if (key == "primary_path") {
            auto value = read_string(reader, "primary_path must be a string");
            if (!value.ok()) return value.error();
            metadata.primary_path = std::move(value.value());
        } else if (key == "recovery_path") {
            auto value = read_string(reader, "recovery_path must be a string");
            if (!value.ok()) return value.error();
            metadata.recovery_path = std::move(value.value());
        } else if (key == "modified") {
            auto value = read_bool(reader, "modified must be a bool");
            if (!value.ok()) return value.error();
            metadata.modified = value.value();
        } else if (key == "restore_on_launch") {
            auto value = read_bool(reader, "restore_on_launch must be a bool");
            if (!value.ok()) return value.error();
            metadata.restore_on_launch = value.value();
        } else if (key == "last_sync_ms") {
            auto value = read_i64(reader, "last_sync_ms must be a number");
            if (!value.ok()) return value.error();
            metadata.last_sync_ms = value.value();
        } else if (key == "layout_revision") {
            auto value = read_i64(reader, "layout_revision must be a number");
            if (!value.ok()) return value.error();
            metadata.layout_revision = value.value();
        } else if (key == "panel_key") {
            auto value = read_string(reader, "panel_key must be a string");
            if (!value.ok()) return value.error();
            metadata.panel_key = std::move(value.value());
        } else if (key == "title") {
            auto value = read_string(reader, "title must be a string");
            if (!value.ok()) return value.error();
            metadata.title = std::move(value.value());
        } else if (key == "plugin_key") {
            auto value = read_string(reader, "plugin_key must be a string");
            if (!value.ok()) return value.error();
            metadata.plugin_key = std::move(value.value());
        } else if (key == "tags") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("tags must be an array", kSessionDomain.data());
            }
            auto values = parse_string_array_json(reader, "binding metadata tags");
            if (!values.ok()) return values.error();
            metadata.tags = std::move(values.value());
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }

    metadata.cache = normalize_surface_cache_state(std::move(metadata.cache),
                                                   metadata.primary_path,
                                                   metadata.recovery_path,
                                                   metadata.modified,
                                                   metadata.restore_on_launch);
    metadata.primary_path = metadata.cache.primary_path;
    metadata.recovery_path = metadata.cache.recovery_path;
    metadata.modified = metadata.cache.modified.value_or(false);
    metadata.restore_on_launch = metadata.cache.restore_on_launch.value_or(true);
    return metadata;
}

static const WorkbenchPanelState* resolve_lifecycle_binding_panel(
    const Workbench* workbench,
    const WorkbenchLifecycleBindingMetadata& metadata) {
    if (workbench == nullptr) {
        return nullptr;
    }
    if (!metadata.panel_id.is_nil()) {
        if (const auto* panel = workbench->panel(metadata.panel_id)) {
            return panel;
        }
    }
    if (!metadata.panel_key.empty()) {
        return workbench->panel_by_key(metadata.panel_key);
    }
    return nullptr;
}

static std::vector<WorkbenchWorkspaceBinding> sorted_bindings_copy(
    const std::unordered_map<StableId, WorkbenchWorkspaceBinding, StableIdHash>& bindings) {
    std::vector<WorkbenchWorkspaceBinding> out;
    out.reserve(bindings.size());
    for (const auto& [panel_id, binding] : bindings) {
        (void)panel_id;
        out.push_back(binding);
    }
    std::sort(out.begin(), out.end(), [](const auto& lhs, const auto& rhs) {
        return lhs.binding_key < rhs.binding_key;
    });
    return out;
}

static std::vector<WorkbenchGovernanceRevision> sorted_revisions_copy(
    const std::vector<WorkbenchGovernanceRevision>& revisions) {
    auto out = revisions;
    std::sort(out.begin(), out.end(), [](const auto& lhs, const auto& rhs) {
        return lhs.revision < rhs.revision;
    });
    return out;
}

static bool recovery_plan_has_action(const WorkbenchRecoveryPlan& plan,
                                     WorkbenchRecoveryActionKind kind) {
    return std::any_of(plan.actions.begin(), plan.actions.end(), [kind](const auto& action) {
        return action.kind == kind;
    });
}

static WorkbenchDockTreeStructureStats capture_dock_tree_structure_stats(
    const WorkbenchLayoutSnapshot& snapshot) {
    WorkbenchDockTreeStructureStats stats;
    stats.root_dock_node_id = snapshot.root_dock_node_id;
    stats.dock_node_count = static_cast<i32>(snapshot.dock_nodes.size());
    for (const auto& panel : snapshot.panels) {
        switch (panel.lifecycle) {
            case WorkbenchPanelLifecycle::Docked:
                ++stats.docked_panel_count;
                break;
            case WorkbenchPanelLifecycle::Floating:
                ++stats.floating_panel_count;
                break;
            case WorkbenchPanelLifecycle::Suspended:
                ++stats.suspended_panel_count;
                break;
            case WorkbenchPanelLifecycle::Closed:
            default:
                break;
        }
    }
    return stats;
}

static std::optional<WorkbenchDockTreeRecoveryDiff> make_planned_dock_tree_recovery_diff(
    const WorkbenchLayoutSnapshot& snapshot,
    const WorkbenchRecoveryPlan& plan) {
    if (!recovery_plan_has_action(plan, WorkbenchRecoveryActionKind::RebuildDockTree)) {
        return std::nullopt;
    }

    WorkbenchDockTreeRecoveryDiff diff;
    diff.rebuild_planned = true;
    diff.before = capture_dock_tree_structure_stats(snapshot);
    diff.focused_panel_id_before = snapshot.focused_panel_id;
    return diff;
}

} // namespace

WorkbenchSession::WorkbenchSession(std::shared_ptr<Workbench> workbench,
                                   WorkbenchSessionOptions options)
    : workbench_(std::move(workbench))
    , options_(std::move(options))
    , automation_bridge_(workbench_)
    , script_bridge_(workbench_, &automation_bridge_) {
    if (workbench_ && workspace_key_needs_session_default(options_.workspace_key)) {
        options_.workspace_key = workbench_->options().workspace_key;
    }
    if (workbench_ &&
        !workspace_key_needs_session_default(options_.workspace_key) &&
        workspace_key_needs_session_default(workbench_->options().workspace_key)) {
        (void)workbench_->set_workspace_key(options_.workspace_key);
    }
}

const WorkbenchSessionOptions& WorkbenchSession::options() const {
    return options_;
}

bool WorkbenchSurfaceCacheState::present() const {
    return !cache_key.empty() && !recovery_path.empty();
}

std::shared_ptr<Workbench> WorkbenchSession::workbench() const {
    return workbench_;
}

void WorkbenchSession::attach_registry(ObjectRegistry* registry) {
    if (workbench_) {
        workbench_->attach_registry(registry);
    }
}

void WorkbenchSession::attach_metadata_store(IMetadataStore* metadata_store) {
    if (!workbench_) {
        return;
    }

    workbench_->attach_metadata_store(metadata_store);

    std::vector<WorkbenchWorkspaceBinding> emitted;
    {
        std::lock_guard lock(mutex_);
        (void)sync_all_bindings_locked(&emitted);
        sync_scene_metadata_locked();
        if (!revisions_.empty()) {
            mirror_revision_metadata_locked(revisions_.back());
        }
    }
    for (const auto& binding : emitted) {
        on_binding_changed.emit(binding);
    }
}

void WorkbenchSession::attach_undo_stack(UndoStack* undo_stack) {
    if (workbench_) {
        workbench_->attach_undo_stack(undo_stack);
    }
}

void WorkbenchSession::attach_lifecycle_kernel(core::LifecycleKernel* lifecycle) {
    std::vector<WorkbenchWorkspaceBinding> emitted;
    {
        std::lock_guard lock(mutex_);
        lifecycle_ = lifecycle;
        note_lifecycle_fact_locked("ui.workbench.surface", options_.lifecycle_surface);
        note_lifecycle_fact_locked("ui.workbench.schema_version", options_.schema_version.to_string());
        sync_scene_metadata_locked();
        (void)sync_all_bindings_locked(&emitted);
    }
    for (const auto& binding : emitted) {
        on_binding_changed.emit(binding);
    }
}

void WorkbenchSession::attach_task_queue(automation::TaskQueue* queue) {
    automation_bridge_.attach_queue(queue);
    task_runner_.attach_queue(queue);
}

void WorkbenchSession::attach_script_control_plane(WorkbenchControlPlane* control_plane) {
    script_bridge_.attach_control_plane(control_plane);
}

void WorkbenchSession::register_script_api(automation::ScriptAPI& api) {
    script_bridge_.register_functions(api);
}

automation::TaskRunner& WorkbenchSession::task_runner() {
    return task_runner_;
}

const automation::TaskRunner& WorkbenchSession::task_runner() const {
    return task_runner_;
}

WorkbenchAutomationBridge& WorkbenchSession::automation_bridge() {
    return automation_bridge_;
}

const WorkbenchAutomationBridge& WorkbenchSession::automation_bridge() const {
    return automation_bridge_;
}

Status WorkbenchSession::start_background_processing() {
    return task_runner_.start();
}

Status WorkbenchSession::stop_background_processing(bool drain) {
    return task_runner_.stop(drain);
}

Result<StableId> WorkbenchSession::register_surface(const WorkbenchSurfaceDescriptor& descriptor) {
    if (!workbench_) {
        return Status::failed_precondition("workbench is not attached", "ui.workbench_session");
    }
    if (descriptor.panel.panel_key.empty()) {
        return Status::invalid_argument("surface panel_key cannot be empty",
                                        "ui.workbench_session");
    }

    StableId existing_panel_id;
    std::optional<WorkbenchLayoutSnapshot> existing_panel_snapshot;
    std::optional<WorkbenchWorkspaceBinding> existing_panel_binding;
    if (const auto* panel = workbench_->panel_by_key(descriptor.panel.panel_key)) {
        existing_panel_id = panel->id;
        auto snapshot = workbench_->capture_snapshot("register_surface_" + descriptor.panel.panel_key);
        if (!snapshot.ok()) {
            return snapshot.error();
        }
        existing_panel_snapshot = std::move(snapshot.value());
        existing_panel_binding = binding_for_panel(existing_panel_id);
    }

    WorkbenchSurfaceDescriptor normalized = descriptor;
    if (workspace_key_needs_session_default(normalized.panel.workspace_key)) {
        normalized.panel.workspace_key = options_.workspace_key;
    }
    HOLA_TRY(validate_session_workspace_key(normalized.panel.workspace_key,
                                            options_.workspace_key,
                                            "surface panel workspace_key"));
    normalized.cache = normalize_surface_cache_state(std::move(normalized.cache),
                                                     normalized.primary_path,
                                                     normalized.recovery_path,
                                                     normalized.modified,
                                                     normalized.restore_on_launch);
    HOLA_TRY(validate_session_workspace_key(normalized.cache.workspace_key,
                                            options_.workspace_key,
                                            "surface cache workspace_key"));
    normalized.cache.workspace_key = options_.workspace_key;
    sync_legacy_cache_fields(normalized);
    HOLA_TRY(validate_surface_layout_preconditions(workbench_.get(), normalized));

    for (auto& bridge_spec : normalized.bridges) {
        HOLA_TRY(validate_session_workspace_key(bridge_spec.contract.workspace_key,
                                                options_.workspace_key,
                                                "surface bridge workspace_key"));
        bridge_spec.contract.workspace_key = options_.workspace_key;
    }

    auto panel_id = workbench_->register_panel(normalized.panel);
    if (!panel_id.ok()) {
        return panel_id.error();
    }

    auto rollback_surface = [this,
                             &existing_panel_id,
                             &existing_panel_snapshot,
                             &existing_panel_binding,
                             panel_id]() -> Status {
        if (!existing_panel_id.is_nil()) {
            if (!existing_panel_snapshot.has_value()) {
                return Status::data_loss("surface rollback baseline snapshot is missing",
                                         "ui.workbench_session");
            }

            auto restore_status = workbench_->restore_snapshot(existing_panel_snapshot.value(), false);
            if (!restore_status.ok()) {
                return restore_status.with_context(
                    "surface registration rollback failed while restoring workbench snapshot");
            }

            {
                std::lock_guard lock(mutex_);
                const auto binding_it = bindings_.find(existing_panel_id);
                if (binding_it != bindings_.end()) {
                    auto remove_status = remove_binding_locked(existing_panel_id, nullptr);
                    if (!remove_status.ok() &&
                        remove_status.code() != StatusCode::NotFound) {
                        return remove_status.with_context(
                            "surface registration rollback failed while clearing mutated binding");
                    }
                }

                if (existing_panel_binding.has_value()) {
                    bindings_[existing_panel_id] = existing_panel_binding.value();
                    binding_keys_[existing_panel_binding->binding_key] = existing_panel_id;

                    auto sync_status = sync_binding_locked(bindings_.at(existing_panel_id));
                    if (!sync_status.ok()) {
                        return sync_status.error().with_context(
                            "surface registration rollback failed while restoring binding");
                    }
                }
            }
            return {};
        }

        {
            std::lock_guard lock(mutex_);
            const auto binding_it = bindings_.find(panel_id.value());
            if (binding_it != bindings_.end()) {
                auto remove_status = remove_binding_locked(panel_id.value(), nullptr);
                if (!remove_status.ok() && remove_status.code() != StatusCode::NotFound) {
                    return remove_status.with_context(
                        "surface registration rollback failed while removing new binding");
                }
            }
        }

        if (workbench_->panel(panel_id.value()) != nullptr) {
            auto unregister_status = workbench_->unregister_panel(panel_id.value());
            if (!unregister_status.ok() &&
                unregister_status.code() != StatusCode::NotFound) {
                return unregister_status.with_context(
                    "surface registration rollback failed while removing new panel");
            }
        }
        return {};
    };

    auto rollback_failure = [&rollback_surface](Status failure) -> Result<StableId> {
        auto rollback_status = rollback_surface();
        if (!rollback_status.ok()) {
            return rollback_status.with_context("surface registration rollback failed after: " +
                                                failure.to_string());
        }
        return failure.with_context("surface registration rolled back");
    };

    for (auto bridge_spec : normalized.bridges) {
        if (bridge_spec.contract.workspace_key.empty() ||
            bridge_spec.contract.workspace_key == "default") {
            bridge_spec.contract.workspace_key = options_.workspace_key;
        }
        if (bridge_spec.contract.target_module.empty()) {
            bridge_spec.contract.target_module = bridge_spec.contract.channel == WorkbenchBridgeChannel::Plugin
                ? "plugin"
                : "core";
        }

        auto bridge_id = upsert_workbench_bridge_contract(*workbench_,
                                                          panel_id.value(),
                                                          bridge_spec.target_object_id,
                                                          std::move(bridge_spec.contract));
        if (!bridge_id.ok()) {
            return rollback_failure(bridge_id.error());
        }
    }

    WorkbenchWorkspaceBinding binding;
    Status binding_status;
    {
        std::lock_guard lock(mutex_);
        auto binding_result = upsert_binding_locked(normalized, panel_id.value());
        if (!binding_result.ok()) {
            binding_status = binding_result.error();
        } else {
            binding = binding_result.value();
            auto sync_status = sync_binding_locked(binding);
            binding_status = sync_status.ok() ? Status{} : sync_status.error();
        }
    }
    if (!binding_status.ok()) {
        return rollback_failure(binding_status);
    }

    if (normalized.apply_layout_on_register) {
        const auto layout_status =
            apply_surface_registration_layout(workbench_.get(), normalized, panel_id.value());
        if (!layout_status.ok()) {
            return rollback_failure(layout_status);
        }

        Status layout_binding_status;
        {
            std::lock_guard lock(mutex_);
            auto binding_it = bindings_.find(panel_id.value());
            if (binding_it != bindings_.end()) {
                binding_it->second.last_sync_ms = now_ms();
                binding_it->second.layout_revision =
                    workbench_ ? workbench_->layout_revision() : binding_it->second.layout_revision;
                binding_it->second.cache = materialize_surface_cache_state(
                    std::move(binding_it->second.cache),
                    binding_it->second.panel_id,
                    binding_it->second.entry_id,
                    binding_it->second.binding_key,
                    options_.workspace_key,
                    binding_it->second.last_sync_ms,
                    binding_it->second.layout_revision);
                sync_legacy_cache_fields(binding_it->second);
                auto sync_status = sync_binding_locked(binding_it->second);
                if (!sync_status.ok()) {
                    layout_binding_status = sync_status.error();
                } else {
                    binding = binding_it->second;
                }
            }
        }
        if (!layout_binding_status.ok()) {
            return rollback_failure(layout_binding_status);
        }
    }

    workbench_->record_audit(WorkbenchAuditSeverity::Info,
                             WorkbenchObjectKind::Panel,
                             panel_id.value(),
                             "session",
                             "register_surface",
                             "Registered workbench surface " + binding.binding_key);
    on_binding_changed.emit(binding);
    return panel_id.value();
}

Status WorkbenchSession::unregister_surface(const StableId& panel_id) {
    WorkbenchWorkspaceBinding removed_binding;
    bool had_binding = false;

    auto status = workbench_
        ? workbench_->unregister_panel(panel_id)
        : Status::failed_precondition("workbench is not attached", "ui.workbench_session");
    {
        std::lock_guard lock(mutex_);
        const auto remove_status = remove_binding_locked(panel_id, &removed_binding);
        had_binding = remove_status.ok();
    }

    if (status.ok() && had_binding) {
        on_binding_changed.emit(removed_binding);
    }
    if (!status.ok()) {
        return status;
    }
    return {};
}

Status WorkbenchSession::unregister_surface_by_key(std::string_view panel_key) {
    if (!workbench_) {
        return Status::failed_precondition("workbench is not attached", "ui.workbench_session");
    }

    if (const auto* panel = workbench_->panel_by_key(panel_key)) {
        return unregister_surface(panel->id);
    }

    auto binding = binding_by_key(panel_key);
    if (!binding.has_value()) {
        return Status::not_found("surface not found", "ui.workbench_session");
    }
    if (workbench_->panel(binding->panel_id) != nullptr) {
        return unregister_surface(binding->panel_id);
    }

    std::lock_guard lock(mutex_);
    return remove_binding_locked(binding->panel_id, nullptr);
}

std::optional<WorkbenchWorkspaceBinding> WorkbenchSession::binding_for_panel(const StableId& panel_id) const {
    std::lock_guard lock(mutex_);
    const auto it = bindings_.find(panel_id);
    if (it == bindings_.end()) {
        return std::nullopt;
    }
    return it->second;
}

std::optional<WorkbenchWorkspaceBinding> WorkbenchSession::binding_by_key(std::string_view binding_key) const {
    std::lock_guard lock(mutex_);
    const auto key_it = binding_keys_.find(std::string(binding_key));
    if (key_it == binding_keys_.end()) {
        return std::nullopt;
    }
    const auto binding_it = bindings_.find(key_it->second);
    if (binding_it == bindings_.end()) {
        return std::nullopt;
    }
    return binding_it->second;
}

std::vector<WorkbenchWorkspaceBinding> WorkbenchSession::bindings() const {
    std::lock_guard lock(mutex_);
    return sorted_bindings_copy(bindings_);
}

Status WorkbenchSession::replace_bindings(
    const std::vector<WorkbenchWorkspaceBinding>& bindings) {
    if (!workbench_) {
        return Status::failed_precondition("workbench is not attached", "ui.workbench_session");
    }

    std::vector<WorkbenchWorkspaceBinding> prepared;
    prepared.reserve(bindings.size());

    std::unordered_set<StableId, StableIdHash> seen_panel_ids;
    std::unordered_set<std::string> seen_binding_keys;
    const i64 last_sync_ms = now_ms();
    const i64 layout_revision = workbench_->layout_revision();

    for (auto binding : bindings) {
        if (binding.panel_id.is_nil()) {
            return Status::invalid_argument("binding panel_id cannot be nil",
                                            "ui.workbench_session");
        }

        const auto* panel = workbench_->panel(binding.panel_id);
        if (panel == nullptr) {
            return Status::not_found("binding panel not found", "ui.workbench_session");
        }

        binding.cache = normalize_surface_cache_state(std::move(binding.cache),
                                                      binding.primary_path,
                                                      binding.recovery_path,
                                                      binding.modified,
                                                      binding.restore_on_launch);
        HOLA_TRY(validate_session_workspace_key(binding.cache.workspace_key,
                                                options_.workspace_key,
                                                "binding cache workspace_key"));

        if (!seen_panel_ids.insert(binding.panel_id).second) {
            return Status(StatusCode::AlreadyExists,
                          "duplicate binding panel_id for panel " + panel->panel_key,
                          "ui.workbench_session");
        }

        if (binding.entry_id.is_nil()) {
            binding.entry_id = StableId::generate();
        }
        if (binding.binding_key.empty()) {
            binding.binding_key = panel->panel_key;
        }
        if (binding.binding_key.empty()) {
            return Status::invalid_argument("binding_key cannot be empty",
                                            "ui.workbench_session");
        }
        if (!seen_binding_keys.insert(binding.binding_key).second) {
            return Status(StatusCode::AlreadyExists,
                          "duplicate binding_key: " + binding.binding_key,
                          "ui.workbench_session");
        }

        binding.module = binding.module.empty() ? "ui" : binding.module;
        binding.surface = binding.surface.empty() ? options_.lifecycle_surface : binding.surface;
        binding.kind = binding.kind.empty() ? "panel" : binding.kind;
        binding.last_sync_ms = last_sync_ms;
        binding.layout_revision = layout_revision;
        binding.cache.workspace_key = options_.workspace_key;
        binding.cache = materialize_surface_cache_state(std::move(binding.cache),
                                                        binding.panel_id,
                                                        binding.entry_id,
                                                        binding.binding_key,
                                                        options_.workspace_key,
                                                        binding.last_sync_ms,
                                                        binding.layout_revision);
        sync_legacy_cache_fields(binding);
        prepared.push_back(std::move(binding));
    }

    std::vector<WorkbenchWorkspaceBinding> emitted;
    {
        std::lock_guard lock(mutex_);

        std::vector<StableId> stale_panel_ids;
        stale_panel_ids.reserve(bindings_.size());
        for (const auto& [panel_id, binding] : bindings_) {
            (void)binding;
            stale_panel_ids.push_back(panel_id);
        }
        for (const auto panel_id : stale_panel_ids) {
            (void)remove_binding_locked(panel_id, nullptr);
        }

        for (auto binding : prepared) {
            const StableId panel_id = binding.panel_id;
            const std::string binding_key = binding.binding_key;
            auto [it, inserted] = bindings_.insert_or_assign(panel_id, std::move(binding));
            (void)inserted;
            binding_keys_[binding_key] = panel_id;

            auto sync_status = sync_binding_locked(it->second);
            if (!sync_status.ok()) {
                return sync_status.error();
            }
            emitted.push_back(it->second);
        }
    }

    for (const auto& binding : emitted) {
        on_binding_changed.emit(binding);
    }
    return {};
}

Result<WorkbenchLifecycleBindingImportResult> WorkbenchSession::import_lifecycle_workspace_bindings() {
    if (!workbench_) {
        return Status::failed_precondition("workbench is not attached", "ui.workbench_session");
    }
    if (lifecycle_ == nullptr) {
        return Status::failed_precondition("lifecycle kernel is not attached",
                                           "ui.workbench_session");
    }

    const auto lifecycle_entries = lifecycle_->workspace_entries_for_module("ui");
    std::vector<WorkbenchWorkspaceBinding> imported;
    imported.reserve(lifecycle_entries.size());

    StableId imported_scene_id;
    std::string imported_scene_key;
    std::string imported_scene_display_name;
    i64 imported_scene_sync_ms = -1;
    i32 skipped_entries = 0;

    for (const auto& entry : lifecycle_entries) {
        if (entry.metadata_json.empty()) {
            ++skipped_entries;
            continue;
        }

        auto metadata = parse_lifecycle_binding_metadata_json(entry.metadata_json);
        if (!metadata.ok()) {
            ++skipped_entries;
            continue;
        }
        auto metadata_value = std::move(metadata.value());

        if (!workspace_key_needs_session_default(metadata_value.workspace_key) &&
            metadata_value.workspace_key != options_.workspace_key) {
            ++skipped_entries;
            continue;
        }

        const auto* panel = resolve_lifecycle_binding_panel(workbench_.get(), metadata_value);
        if (panel == nullptr) {
            ++skipped_entries;
            continue;
        }

        WorkbenchWorkspaceBinding binding;
        binding.entry_id = entry.entry_id.is_nil() ? metadata_value.entry_id : entry.entry_id;
        binding.panel_id = panel->id;
        binding.binding_key =
            entry.binding_key.empty() ? metadata_value.binding_key : entry.binding_key;
        binding.module = entry.module.empty() ? metadata_value.module : entry.module;
        binding.surface = entry.surface.empty() ? metadata_value.surface : entry.surface;
        binding.kind = entry.kind.empty() ? metadata_value.kind : entry.kind;
        binding.primary_path =
            entry.primary_path.empty() ? metadata_value.primary_path : entry.primary_path;
        binding.recovery_path =
            entry.recovery_path.empty() ? metadata_value.recovery_path : entry.recovery_path;
        binding.modified = entry.modified || metadata_value.modified;
        binding.restore_on_launch = entry.restore_on_launch;
        binding.last_sync_ms = metadata_value.last_sync_ms;
        binding.layout_revision = metadata_value.layout_revision;
        binding.tags = metadata_value.tags;
        binding.cache = normalize_surface_cache_state(std::move(metadata_value.cache),
                                                      binding.primary_path,
                                                      binding.recovery_path,
                                                      binding.modified,
                                                      binding.restore_on_launch);
        binding.cache.workspace_key = options_.workspace_key;
        sync_legacy_cache_fields(binding);

        imported.push_back(std::move(binding));

        if (metadata_value.last_sync_ms >= imported_scene_sync_ms &&
            (!metadata_value.scene_id.is_nil() || !metadata_value.scene_key.empty() ||
             !metadata_value.scene_display_name.empty())) {
            imported_scene_id = metadata_value.scene_id;
            imported_scene_key = metadata_value.scene_key;
            imported_scene_display_name = metadata_value.scene_display_name;
            imported_scene_sync_ms = metadata_value.last_sync_ms;
        }
    }

    WorkbenchLifecycleBindingImportResult result;
    result.skipped_stale_entry_count = skipped_entries;

    if (imported.empty()) {
        if (workbench_ != nullptr && skipped_entries > 0) {
            workbench_->record_audit(WorkbenchAuditSeverity::Info,
                                     WorkbenchObjectKind::Workbench,
                                     workbench_->id(),
                                     "session",
                                     "import_lifecycle_workspace_bindings",
                                     "Skipped " + std::to_string(skipped_entries) +
                                         " lifecycle workspace entries with no reusable workbench binding");
        }
        result.active_scene = active_scene();
        return result;
    }

    if (imported_scene_sync_ms >= 0) {
        std::lock_guard lock(mutex_);
        active_scene_id_ = imported_scene_id;
        active_scene_key_ = imported_scene_key;
        active_scene_display_name_ = imported_scene_display_name;
        sync_scene_metadata_locked();
    }

    HOLA_TRY(replace_bindings(imported));

    if (workbench_ != nullptr) {
        std::string message = "Imported " + std::to_string(imported.size()) +
            " lifecycle workspace bindings";
        if (skipped_entries > 0) {
            message += " and skipped " + std::to_string(skipped_entries) + " stale entries";
        }
        workbench_->record_audit(WorkbenchAuditSeverity::Info,
                                 WorkbenchObjectKind::Workbench,
                                 workbench_->id(),
                                 "session",
                                 "import_lifecycle_workspace_bindings",
                                 std::move(message));
    }

    result.imported_count = static_cast<i32>(imported.size());
    result.active_scene = active_scene();
    return result;
}

Result<WorkbenchTaskStateInfo> WorkbenchSession::task_state(const StableId& task_id) const {
    if (!workbench_) {
        return Status::failed_precondition("workbench is not attached", "ui.workbench_session");
    }
    const auto* task = workbench_->task(task_id);
    if (task == nullptr) {
        return Status::not_found("task not found", "ui.workbench_session");
    }
    return *task;
}

Result<WorkbenchTaskStateInfo> WorkbenchSession::wait_for_task(const StableId& task_id,
                                                               i64 timeout_ms) const {
    if (timeout_ms < 0) {
        return Status::invalid_argument("timeout_ms must be non-negative",
                                        "ui.workbench_session");
    }

    const auto started_at = std::chrono::steady_clock::now();
    const auto timeout = std::chrono::milliseconds(timeout_ms);
    while (true) {
        auto task = task_state(task_id);
        if (!task.ok()) {
            return task.error();
        }
        if (is_terminal_task_state(task.value().state)) {
            return task.value();
        }

        const auto elapsed = std::chrono::steady_clock::now() - started_at;
        if (elapsed >= timeout) {
            return Status::deadline_exceeded(
                "timed out waiting for workbench task to reach a terminal state",
                "ui.workbench_session");
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

Status WorkbenchSession::retry_task(const StableId& task_id) {
    auto task = task_state(task_id);
    if (!task.ok()) {
        return task.error();
    }

    HOLA_TRY(automation_bridge_.retry_task(task_id));

    if (task_runner_.queue() != nullptr && !task_runner_.running()) {
        auto start_status = task_runner_.start();
        if (!start_status.ok()) {
            return start_status.with_context(
                "workbench task was requeued but background processing did not start");
        }
    }

    if (workbench_) {
        workbench_->record_audit(WorkbenchAuditSeverity::Info,
                                 WorkbenchObjectKind::Task,
                                 task_id,
                                 "automation",
                                 "retry_task",
                                 "Requeued workbench task " + task.value().name);
    }
    {
        std::lock_guard lock(mutex_);
        note_lifecycle_fact_locked("ui.workbench.automation.last_task_id", task_id.to_string());
        note_lifecycle_fact_locked("ui.workbench.automation.last_retry_task_id",
                                   task_id.to_string());
    }
    return {};
}

Status WorkbenchSession::forget_task(const StableId& task_id) {
    auto task = task_state(task_id);
    if (!task.ok()) {
        return task.error();
    }
    if (!is_terminal_task_state(task.value().state)) {
        return Status::failed_precondition("only terminal workbench tasks can be forgotten",
                                           "ui.workbench_session");
    }
    return automation_bridge_.forget_task(task_id);
}

std::optional<WorkbenchSurfaceCacheState> WorkbenchSession::cache_for_panel(
    const StableId& panel_id) const {
    std::lock_guard lock(mutex_);
    const auto it = bindings_.find(panel_id);
    if (it == bindings_.end()) {
        return std::nullopt;
    }

    auto cache = materialize_surface_cache_state(it->second.cache,
                                                 it->second.panel_id,
                                                 it->second.entry_id,
                                                 it->second.binding_key,
                                                 options_.workspace_key,
                                                 it->second.last_sync_ms,
                                                 it->second.layout_revision);
    if (!cache.present()) {
        return std::nullopt;
    }
    return cache;
}

std::optional<WorkbenchSurfaceCacheState> WorkbenchSession::cache_by_key(
    std::string_view cache_key) const {
    std::lock_guard lock(mutex_);
    for (const auto& [panel_id, binding] : bindings_) {
        (void)panel_id;
        auto cache = materialize_surface_cache_state(binding.cache,
                                                     binding.panel_id,
                                                     binding.entry_id,
                                                     binding.binding_key,
                                                     options_.workspace_key,
                                                     binding.last_sync_ms,
                                                     binding.layout_revision);
        if (cache.present() && cache.cache_key == cache_key) {
            return cache;
        }
    }
    return std::nullopt;
}

std::vector<WorkbenchSurfaceCacheState> WorkbenchSession::caches() const {
    std::lock_guard lock(mutex_);
    std::vector<WorkbenchSurfaceCacheState> out;
    out.reserve(bindings_.size());
    for (const auto& [panel_id, binding] : bindings_) {
        (void)panel_id;
        auto cache = materialize_surface_cache_state(binding.cache,
                                                     binding.panel_id,
                                                     binding.entry_id,
                                                     binding.binding_key,
                                                     options_.workspace_key,
                                                     binding.last_sync_ms,
                                                     binding.layout_revision);
        if (cache.present()) {
            out.push_back(std::move(cache));
        }
    }
    std::sort(out.begin(), out.end(), [](const auto& lhs, const auto& rhs) {
        return lhs.cache_key < rhs.cache_key;
    });
    return out;
}

Result<WorkbenchSceneState> WorkbenchSession::capture_scene(std::string_view scene_key,
                                                            std::string_view display_name) const {
    if (!workbench_) {
        return Status::failed_precondition("workbench is not attached", "ui.workbench_session");
    }
    if (scene_key.empty()) {
        return Status::invalid_argument("scene_key cannot be empty", "ui.workbench_session");
    }

    auto snapshot = workbench_->capture_snapshot(display_name.empty() ? scene_key : display_name);
    if (!snapshot.ok()) {
        return snapshot.error();
    }

    WorkbenchSceneState scene;
    scene.scene_id = StableId::generate();
    scene.scene_key = std::string(scene_key);
    scene.display_name = display_name.empty() ? std::string(scene_key) : std::string(display_name);
    scene.workspace_key = snapshot.value().workspace_key.empty()
        ? workbench_->options().workspace_key
        : snapshot.value().workspace_key;
    scene.captured_at_ms = snapshot.value().captured_at_ms;
    scene.snapshot = snapshot.value();

    std::lock_guard lock(mutex_);
    for (const auto& binding : sorted_bindings_copy(bindings_)) {
        const auto* panel = workbench_->panel(binding.panel_id);
        if (panel == nullptr) {
            continue;
        }

        WorkbenchSceneBindingState scene_binding;
        scene_binding.cache = materialize_surface_cache_state(
            normalize_surface_cache_state(binding.cache,
                                          binding.primary_path,
                                          binding.recovery_path,
                                          binding.modified,
                                          binding.restore_on_launch),
            binding.panel_id,
            binding.entry_id,
            binding.binding_key,
            options_.workspace_key,
            binding.last_sync_ms,
            binding.layout_revision);
        scene_binding.entry_id = binding.entry_id;
        scene_binding.panel_key = panel->panel_key;
        scene_binding.binding_key = binding.binding_key;
        scene_binding.module = binding.module;
        scene_binding.surface = binding.surface;
        scene_binding.kind = binding.kind;
        sync_legacy_cache_fields(scene_binding);
        scene_binding.tags = binding.tags;
        scene.bindings.push_back(std::move(scene_binding));
    }

    return scene;
}

Result<std::string> WorkbenchSession::serialize_scene(const WorkbenchSceneState& scene) const {
    if (!workbench_) {
        return Status::failed_precondition("workbench is not attached", "ui.workbench_session");
    }

    auto snapshot_json = workbench_->serialize_snapshot(scene.snapshot);
    if (!snapshot_json.ok()) {
        return snapshot_json.error();
    }

    JsonWriter writer;
    writer.begin_object();
    writer.write("scene_id", stable_id_to_string(scene.scene_id));
    writer.write("scene_key", scene.scene_key);
    writer.write("display_name", scene.display_name);
    writer.write("workspace_key", scene.workspace_key);
    writer.write("captured_at_ms", scene.captured_at_ms);
    writer.write("binding_count", static_cast<i64>(scene.bindings.size()));
    writer.write("snapshot_json", snapshot_json.value());
    writer.key("bindings");
    writer.begin_array();
    for (const auto& binding : scene.bindings) {
        write_scene_binding_json(writer, binding);
    }
    writer.end_array();
    writer.end_object();
    return writer.to_string();
}

Result<WorkbenchSceneState> WorkbenchSession::deserialize_scene(std::string_view json) const {
    if (!workbench_) {
        return Status::failed_precondition("workbench is not attached", "ui.workbench_session");
    }

    JsonReader reader(json);
    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error("scene JSON must start with an object",
                                   kSessionDomain.data());
    }

    WorkbenchSceneState scene;
    bool has_snapshot = false;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("scene expected key", kSessionDomain.data());
        }

        const std::string key(reader.string_value());
        if (key == "scene_id") {
            auto value = read_string(reader, "scene_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id_text(value.value(), scene.scene_id));
        } else if (key == "scene_key") {
            auto value = read_string(reader, "scene_key must be a string");
            if (!value.ok()) return value.error();
            scene.scene_key = std::move(value.value());
        } else if (key == "display_name") {
            auto value = read_string(reader, "display_name must be a string");
            if (!value.ok()) return value.error();
            scene.display_name = std::move(value.value());
        } else if (key == "workspace_key") {
            auto value = read_string(reader, "workspace_key must be a string");
            if (!value.ok()) return value.error();
            scene.workspace_key = std::move(value.value());
        } else if (key == "captured_at_ms") {
            auto value = read_i64(reader, "captured_at_ms must be a number");
            if (!value.ok()) return value.error();
            scene.captured_at_ms = value.value();
        } else if (key == "binding_count") {
            auto value = read_i64(reader, "binding_count must be a number");
            if (!value.ok()) return value.error();
        } else if (key == "snapshot_json") {
            auto value = read_string(reader, "snapshot_json must be a string");
            if (!value.ok()) return value.error();
            auto snapshot = workbench_->deserialize_snapshot(value.value());
            if (!snapshot.ok()) return snapshot.error();
            scene.snapshot = std::move(snapshot.value());
            has_snapshot = true;
        } else if (key == "bindings") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("bindings must be an array", kSessionDomain.data());
            }
            while (true) {
                const auto item = reader.next();
                if (item == Token::ArrayEnd) {
                    break;
                }
                if (item != Token::ObjectBegin) {
                    return Status::parse_error("scene binding entries must be objects",
                                               kSessionDomain.data());
                }
                auto binding = parse_scene_binding_json(reader);
                if (!binding.ok()) return binding.error();
                scene.bindings.push_back(std::move(binding.value()));
            }
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }

    if (!has_snapshot) {
        return Status::parse_error("scene JSON is missing snapshot_json", kSessionDomain.data());
    }
    return scene;
}

Result<WorkbenchSceneSwitchResult> WorkbenchSession::switch_scene(const WorkbenchSceneState& scene) {
    if (!workbench_) {
        return Status::failed_precondition("workbench is not attached", "ui.workbench_session");
    }
    if (scene.scene_key.empty()) {
        return Status::invalid_argument("scene.scene_key cannot be empty",
                                        "ui.workbench_session");
    }

    std::string target_workspace_key = scene.workspace_key;
    if (workspace_key_needs_session_default(target_workspace_key)) {
        target_workspace_key = scene.snapshot.workspace_key;
    }
    if (workspace_key_needs_session_default(target_workspace_key)) {
        target_workspace_key = options_.workspace_key;
    }
    if (workspace_key_needs_session_default(target_workspace_key)) {
        target_workspace_key = workbench_->options().workspace_key;
    }
    if (target_workspace_key.empty()) {
        return Status::invalid_argument("scene workspace_key cannot be empty",
                                        "ui.workbench_session");
    }

    WorkbenchLayoutSnapshot snapshot = scene.snapshot;
    snapshot.workspace_key = target_workspace_key;
    std::unordered_set<std::string> snapshot_panel_keys;
    snapshot_panel_keys.reserve(snapshot.panels.size());
    for (auto& panel : snapshot.panels) {
        if (panel.panel_key.empty()) {
            return Status::invalid_argument("scene snapshot panel_key cannot be empty",
                                            "ui.workbench_session");
        }
        if (!snapshot_panel_keys.insert(panel.panel_key).second) {
            return Status(StatusCode::AlreadyExists,
                          "scene snapshot panel_key already exists: " + panel.panel_key,
                          "ui.workbench_session");
        }
        panel.workspace_key = target_workspace_key;
    }

    std::unordered_set<std::string> scene_binding_keys;
    std::unordered_set<std::string> scene_binding_panel_keys;
    scene_binding_keys.reserve(scene.bindings.size());
    scene_binding_panel_keys.reserve(scene.bindings.size());
    for (const auto& scene_binding : scene.bindings) {
        if (scene_binding.panel_key.empty()) {
            return Status::invalid_argument("scene binding panel_key cannot be empty",
                                            "ui.workbench_session");
        }
        if (snapshot_panel_keys.find(scene_binding.panel_key) == snapshot_panel_keys.end()) {
            return Status::not_found("scene binding panel is missing from scene snapshot: " +
                                         scene_binding.panel_key,
                                     "ui.workbench_session");
        }
        if (!scene_binding_panel_keys.insert(scene_binding.panel_key).second) {
            return Status(StatusCode::AlreadyExists,
                          "scene panel_key already exists: " + scene_binding.panel_key,
                          "ui.workbench_session");
        }

        const std::string binding_key = scene_binding.binding_key.empty()
            ? scene_binding.panel_key
            : scene_binding.binding_key;
        if (!scene_binding_keys.insert(binding_key).second) {
            return Status(StatusCode::AlreadyExists,
                          "scene binding_key already exists: " + binding_key,
                          "ui.workbench_session");
        }

        auto cache = normalize_surface_cache_state(scene_binding.cache,
                                                   scene_binding.primary_path,
                                                   scene_binding.recovery_path,
                                                   scene_binding.modified,
                                                   scene_binding.restore_on_launch);
        HOLA_TRY(validate_session_workspace_key(cache.workspace_key,
                                                target_workspace_key,
                                                "scene binding cache workspace_key"));
    }

    auto baseline_snapshot = workbench_->capture_snapshot("scene_switch_baseline");
    if (!baseline_snapshot.ok()) {
        return baseline_snapshot.error();
    }

    std::vector<WorkbenchWorkspaceBinding> previous_bindings;
    StableId previous_scene_id;
    std::string previous_scene_key;
    std::string previous_scene_display_name;
    std::string previous_session_workspace_key;
    {
        std::lock_guard lock(mutex_);
        previous_bindings = sorted_bindings_copy(bindings_);
        previous_scene_id = active_scene_id_;
        previous_scene_key = active_scene_key_;
        previous_scene_display_name = active_scene_display_name_;
        previous_session_workspace_key = options_.workspace_key;
    }

    std::string previous_workbench_workspace_key = workbench_->options().workspace_key;
    if (workspace_key_needs_session_default(previous_workbench_workspace_key)) {
        previous_workbench_workspace_key = previous_session_workspace_key;
    }
    if (workspace_key_needs_session_default(previous_workbench_workspace_key)) {
        previous_workbench_workspace_key = baseline_snapshot.value().workspace_key;
    }

    auto rollback_scene_switch = [&](const Status& failure) -> Status {
        auto rollback_status = workbench_->set_workspace_key(previous_workbench_workspace_key);
        if (!rollback_status.ok()) {
            return rollback_status.with_context("scene switch rollback failed while restoring workspace");
        }

        rollback_status = workbench_->restore_snapshot(baseline_snapshot.value(), false);
        if (!rollback_status.ok()) {
            return rollback_status.with_context("scene switch rollback failed while restoring snapshot");
        }

        {
            std::lock_guard lock(mutex_);
            std::vector<StableId> stale_panel_ids;
            stale_panel_ids.reserve(bindings_.size());
            for (const auto& [panel_id, binding] : bindings_) {
                (void)binding;
                stale_panel_ids.push_back(panel_id);
            }
            for (const auto panel_id : stale_panel_ids) {
                (void)remove_binding_locked(panel_id, nullptr);
            }

            options_.workspace_key = previous_session_workspace_key;
            active_scene_id_ = previous_scene_id;
            active_scene_key_ = previous_scene_key;
            active_scene_display_name_ = previous_scene_display_name;
            sync_scene_metadata_locked();

            for (const auto& binding : previous_bindings) {
                bindings_[binding.panel_id] = binding;
                binding_keys_[binding.binding_key] = binding.panel_id;
            }

            auto resync_status = sync_all_bindings_locked(nullptr);
            if (!resync_status.ok()) {
                return resync_status.error().with_context(
                    "scene switch rollback failed while restoring bindings");
            }
        }

        workbench_->record_audit(WorkbenchAuditSeverity::Warning,
                                 WorkbenchObjectKind::Workbench,
                                 workbench_->id(),
                                 "scene",
                                 "switch_rollback",
                                 "Rolled back failed workbench scene switch " + scene.scene_key);
        return failure.with_context("scene switch rolled back");
    };

    HOLA_TRY(workbench_->set_workspace_key(target_workspace_key));
    auto restore_status = workbench_->restore_snapshot(snapshot, false);
    if (!restore_status.ok()) {
        return rollback_scene_switch(restore_status);
    }

    WorkbenchSceneSwitchResult result;
    std::vector<WorkbenchWorkspaceBinding> emitted;
    Status apply_status;
    {
        std::lock_guard lock(mutex_);
        apply_status = [&]() -> Status {
            options_.workspace_key = target_workspace_key;
            active_scene_id_ = scene.scene_id.is_nil() ? StableId::generate() : scene.scene_id;
            active_scene_key_ = scene.scene_key;
            active_scene_display_name_ = scene.display_name.empty()
                ? scene.scene_key
                : scene.display_name;
            sync_scene_metadata_locked();

            std::vector<WorkbenchWorkspaceBinding> prepared;
            prepared.reserve(scene.bindings.size());
            std::unordered_set<StableId, StableIdHash> seen_panel_ids;
            seen_panel_ids.reserve(scene.bindings.size());
            const i64 binding_sync_ms = now_ms();
            const i64 layout_revision = workbench_->layout_revision();

            for (const auto& scene_binding : scene.bindings) {
                const auto* panel = workbench_->panel_by_key(scene_binding.panel_key);
                if (panel == nullptr) {
                    return Status::not_found(
                        "scene binding panel is missing from restored snapshot: " +
                            scene_binding.panel_key,
                        "ui.workbench_session");
                }
                if (!seen_panel_ids.insert(panel->id).second) {
                    return Status(StatusCode::AlreadyExists,
                                  "scene panel_id already exists for panel " + panel->panel_key,
                                  "ui.workbench_session");
                }

                WorkbenchWorkspaceBinding binding;
                binding.cache = normalize_surface_cache_state(scene_binding.cache,
                                                              scene_binding.primary_path,
                                                              scene_binding.recovery_path,
                                                              scene_binding.modified,
                                                              scene_binding.restore_on_launch);
                HOLA_TRY(validate_session_workspace_key(binding.cache.workspace_key,
                                                        options_.workspace_key,
                                                        "scene binding cache workspace_key"));
                binding.entry_id = scene_binding.entry_id.is_nil()
                    ? StableId::generate()
                    : scene_binding.entry_id;
                binding.panel_id = panel->id;
                binding.binding_key = scene_binding.binding_key.empty()
                    ? scene_binding.panel_key
                    : scene_binding.binding_key;
                binding.module = scene_binding.module.empty() ? "ui" : scene_binding.module;
                binding.surface = scene_binding.surface.empty()
                    ? options_.lifecycle_surface
                    : scene_binding.surface;
                binding.kind = scene_binding.kind.empty() ? "panel" : scene_binding.kind;
                sync_legacy_cache_fields(binding);
                binding.last_sync_ms = binding_sync_ms;
                binding.layout_revision = layout_revision;
                binding.cache.workspace_key = options_.workspace_key;
                binding.cache = materialize_surface_cache_state(std::move(binding.cache),
                                                                binding.panel_id,
                                                                binding.entry_id,
                                                                binding.binding_key,
                                                                options_.workspace_key,
                                                                binding.last_sync_ms,
                                                                binding.layout_revision);
                binding.tags = scene_binding.tags;
                prepared.push_back(std::move(binding));
            }

            std::vector<StableId> stale_panel_ids;
            stale_panel_ids.reserve(bindings_.size());
            for (const auto& [panel_id, binding] : bindings_) {
                (void)binding;
                stale_panel_ids.push_back(panel_id);
            }
            for (const auto panel_id : stale_panel_ids) {
                (void)remove_binding_locked(panel_id, nullptr);
            }

            for (auto& binding : prepared) {
                bindings_[binding.panel_id] = binding;
                binding_keys_[binding.binding_key] = binding.panel_id;
                auto sync_status = sync_binding_locked(binding);
                if (!sync_status.ok()) {
                    return sync_status.error();
                }
                emitted.push_back(binding);
            }

            sync_scene_metadata_locked();

            result.scene_id = active_scene_id_;
            result.scene_key = active_scene_key_;
            result.display_name = active_scene_display_name_;
            result.workspace_key = options_.workspace_key;
            result.switched_at_ms = now_ms();
            result.layout_revision = workbench_->layout_revision();
            result.binding_count = static_cast<i32>(bindings_.size());
            return {};
        }();
    }
    if (!apply_status.ok()) {
        return rollback_scene_switch(apply_status);
    }

    workbench_->record_audit(WorkbenchAuditSeverity::Info,
                             WorkbenchObjectKind::Workbench,
                             workbench_->id(),
                             "scene",
                             "switch",
                             "Switched workbench scene " + result.scene_key
                                 + " workspace=" + result.workspace_key
                                 + " bindings=" + std::to_string(result.binding_count));

    for (const auto& binding : emitted) {
        on_binding_changed.emit(binding);
    }
    return result;
}

std::optional<WorkbenchActiveSceneState> WorkbenchSession::active_scene() const {
    std::lock_guard lock(mutex_);
    if (active_scene_key_.empty()) {
        return std::nullopt;
    }

    WorkbenchActiveSceneState scene;
    scene.scene_id = active_scene_id_;
    scene.scene_key = active_scene_key_;
    scene.display_name = active_scene_display_name_.empty()
        ? active_scene_key_
        : active_scene_display_name_;
    scene.workspace_key = effective_session_workspace_key(options_, workbench_);
    return scene;
}

Status WorkbenchSession::restore_active_scene(
    const std::optional<WorkbenchActiveSceneState>& scene) {
    if (!workbench_) {
        return Status::failed_precondition("workbench is not attached", "ui.workbench_session");
    }

    std::lock_guard lock(mutex_);
    const StableId previous_scene_id = active_scene_id_;
    const std::string previous_scene_key = active_scene_key_;
    const std::string previous_scene_display_name = active_scene_display_name_;

    auto apply_scene = [&](const std::optional<WorkbenchActiveSceneState>& value) -> Status {
        if (!value.has_value()) {
            active_scene_id_ = {};
            active_scene_key_.clear();
            active_scene_display_name_.clear();
        } else {
            std::string workspace_key = value->workspace_key;
            if (workspace_key_needs_session_default(workspace_key)) {
                workspace_key = effective_session_workspace_key(options_, workbench_);
            }
            HOLA_TRY(validate_session_workspace_key(workspace_key,
                                                    effective_session_workspace_key(options_, workbench_),
                                                    "active_scene.workspace_key"));
            if (value->scene_key.empty()) {
                return Status::invalid_argument("active_scene.scene_key cannot be empty",
                                                "ui.workbench_session");
            }

            active_scene_id_ = value->scene_id;
            active_scene_key_ = value->scene_key;
            active_scene_display_name_ = value->display_name.empty()
                ? value->scene_key
                : value->display_name;
        }

        sync_scene_metadata_locked();
        auto sync_status = sync_all_bindings_locked(nullptr);
        if (!sync_status.ok()) {
            return sync_status.error();
        }
        return {};
    };

    const auto status = apply_scene(scene);
    if (status.ok()) {
        return {};
    }

    active_scene_id_ = previous_scene_id;
    active_scene_key_ = previous_scene_key;
    active_scene_display_name_ = previous_scene_display_name;
    sync_scene_metadata_locked();
    auto rollback_status = sync_all_bindings_locked(nullptr);
    if (!rollback_status.ok()) {
        return rollback_status.error().with_context("restore_active_scene rollback failed");
    }
    return status;
}

std::string WorkbenchSession::active_scene_key() const {
    std::lock_guard lock(mutex_);
    return active_scene_key_;
}

Result<WorkbenchSurfaceLayoutMutationResult> WorkbenchSession::apply_surface_layout_mutation(
    const WorkbenchSurfaceLayoutMutationRequest& request,
    std::string_view note,
    std::string_view bundle_path) {
    if (!workbench_) {
        return Status::failed_precondition("workbench is not attached", "ui.workbench_session");
    }
    if (request.panel_key.empty()) {
        return Status::invalid_argument("layout mutation panel_key cannot be empty",
                                        "ui.workbench_session");
    }
    if (request.tab_index < -1) {
        return Status::invalid_argument("layout mutation tab_index cannot be less than -1",
                                        "ui.workbench_session");
    }

    const auto* panel = workbench_->panel_by_key(request.panel_key);
    if (panel == nullptr) {
        return Status::not_found("layout mutation panel not found: " + request.panel_key,
                                 "ui.workbench_session");
    }

    const StableId panel_id = panel->id;
    StableId relative_panel_id;
    if (request.kind == WorkbenchSurfaceLayoutMutationKind::Dock) {
        if (request.placement == WorkbenchDockPlacement::Floating) {
            return Status::invalid_argument("dock layout mutation cannot use floating placement",
                                            "ui.workbench_session");
        }
        if (request.placement != WorkbenchDockPlacement::Root && request.relative_panel_key.empty()) {
            return Status::invalid_argument(
                "dock layout mutation requires relative_panel_key for non-root placement",
                "ui.workbench_session");
        }
        if (request.tab_index >= 0 &&
            request.placement != WorkbenchDockPlacement::Root &&
            request.placement != WorkbenchDockPlacement::Center &&
            request.placement != WorkbenchDockPlacement::Tab) {
            return Status::failed_precondition(
                "dock layout mutation tab_index requires root, center, or tab placement",
                "ui.workbench_session");
        }
        if (request.placement != WorkbenchDockPlacement::Root &&
            request.placement != WorkbenchDockPlacement::Center &&
            request.placement != WorkbenchDockPlacement::Tab &&
            (request.split_ratio <= 0.0f || request.split_ratio >= 1.0f)) {
            return Status::invalid_argument(
                "dock layout mutation split_ratio must be between 0 and 1",
                "ui.workbench_session");
        }
        if (!request.relative_panel_key.empty()) {
            const auto* relative_panel = workbench_->panel_by_key(request.relative_panel_key);
            if (relative_panel == nullptr) {
                return Status::not_found("layout mutation relative panel not found: " +
                                             request.relative_panel_key,
                                         "ui.workbench_session");
            }
            relative_panel_id = relative_panel->id;
        }
    }

    WorkbenchWorkflowRequest workflow_request;
    workflow_request.workflow_key = request.workflow_key.empty()
        ? default_surface_layout_workflow_key(request)
        : request.workflow_key;
    workflow_request.actor = request.actor.empty() ? "system" : request.actor;
    workflow_request.kind = WorkbenchWorkflowKind::LayoutMutation;
    workflow_request.capture_governance_bundle = request.capture_governance_bundle;
    workflow_request.persist_governance_bundle = request.persist_governance_bundle;
    workflow_request.subject_ids.push_back(panel_id);
    if (!relative_panel_id.is_nil() && relative_panel_id != panel_id) {
        workflow_request.subject_ids.push_back(relative_panel_id);
    }
    workflow_request.tags = request.tags;

    auto workflow = begin_workflow(workflow_request);
    if (!workflow.ok()) {
        return workflow.error();
    }
    auto workflow_session = workflow.value();

    const auto rollback_failure =
        [this, &workflow_session](Status failure) -> Result<WorkbenchSurfaceLayoutMutationResult> {
        auto rollback_status = rollback_workflow(workflow_session, "layout_mutation_failed");
        if (!rollback_status.ok()) {
            return rollback_status.with_context(
                "layout mutation rollback failed after: " + failure.to_string());
        }
        return failure.with_context("layout mutation rolled back");
    };

    Status mutation_status;
    switch (request.kind) {
        case WorkbenchSurfaceLayoutMutationKind::Dock: {
            auto docked = workbench_->dock_panel(panel_id,
                                                 request.placement,
                                                 relative_panel_id,
                                                 request.split_ratio);
            if (!docked.ok()) {
                return rollback_failure(docked.error());
            }
            if (request.tab_index >= 0) {
                auto attach = workbench_->attach_panel_to_tab_group(panel_id,
                                                                    docked.value(),
                                                                    request.tab_index);
                if (!attach.ok()) {
                    return rollback_failure(attach.error());
                }
            }
            break;
        }
        case WorkbenchSurfaceLayoutMutationKind::Float:
            mutation_status = workbench_->float_panel(panel_id, request.bounds);
            break;
        case WorkbenchSurfaceLayoutMutationKind::Suspend:
            mutation_status = workbench_->suspend_panel(panel_id, true);
            break;
        case WorkbenchSurfaceLayoutMutationKind::Resume:
            mutation_status = workbench_->suspend_panel(panel_id, false);
            break;
        case WorkbenchSurfaceLayoutMutationKind::Focus:
            mutation_status = workbench_->focus_panel(panel_id);
            break;
        case WorkbenchSurfaceLayoutMutationKind::Close:
            mutation_status = workbench_->close_panel(panel_id, true);
            break;
        case WorkbenchSurfaceLayoutMutationKind::Reopen:
            mutation_status = workbench_->close_panel(panel_id, false);
            break;
        default:
            mutation_status = Status::invalid_argument("unknown layout mutation kind",
                                                       "ui.workbench_session");
            break;
    }
    if (!mutation_status.ok()) {
        return rollback_failure(mutation_status);
    }

    const std::string commit_note = note.empty()
        ? default_surface_layout_note(request)
        : std::string(note);
    auto revision = commit_workflow(workflow_session, commit_note, bundle_path);
    if (!revision.ok()) {
        auto rollback_status = rollback_workflow(workflow_session, "layout_mutation_commit_failed");
        if (!rollback_status.ok()) {
            return rollback_status.with_context(
                "layout mutation commit failed after: " + revision.error().to_string());
        }
        return revision.error().with_context("layout mutation commit failed and was rolled back");
    }

    const auto* updated_panel = workbench_->panel(panel_id);
    if (updated_panel == nullptr) {
        return Status::internal("layout mutation panel disappeared after commit",
                                "ui.workbench_session");
    }

    WorkbenchSurfaceLayoutMutationResult result;
    result.panel_id = updated_panel->id;
    result.dock_node_id = updated_panel->dock_node_id;
    result.panel_key = updated_panel->panel_key;
    result.kind = request.kind;
    result.layout_revision = workbench_->layout_revision();
    result.lifecycle = updated_panel->lifecycle;
    result.visible = updated_panel->visible;
    result.focused = updated_panel->focused;
    if (!updated_panel->dock_node_id.is_nil()) {
        result.tab_group_panel_ids = workbench_->panels_in_tab_group(updated_panel->dock_node_id);
    }
    result.revision = revision.value();
    return result;
}

Result<WorkbenchWorkflowSession> WorkbenchSession::begin_workflow(const WorkbenchWorkflowRequest& request) {
    if (!workbench_) {
        return Status::failed_precondition("workbench is not attached", "ui.workbench_session");
    }

    WorkbenchWorkflowSession session;
    session.session_id = StableId::generate();
    session.workflow_key = request.workflow_key.empty()
        ? workflow_kind_name(request.kind)
        : request.workflow_key;
    session.actor = request.actor.empty() ? "system" : request.actor;
    session.kind = request.kind;
    session.non_destructive = request.non_destructive;
    session.capture_governance_bundle = request.capture_governance_bundle;
    session.persist_governance_bundle = request.persist_governance_bundle;
    session.subject_ids = request.subject_ids;
    session.tags = request.tags;
    session.started_at_ms = now_ms();
    session.active = true;

    auto snapshot = workbench_->capture_snapshot("workflow_begin_" + session.workflow_key);
    if (!snapshot.ok()) {
        return snapshot.error();
    }
    session.baseline_snapshot = snapshot.value();

    {
        std::lock_guard lock(mutex_);
        active_workflows_[session.session_id] = session;
        note_lifecycle_fact_locked("ui.workbench.workflow.active", session.session_id.to_string());
        note_lifecycle_fact_locked("ui.workbench.workflow.key", session.workflow_key);
    }

    workbench_->record_audit(WorkbenchAuditSeverity::Info,
                             WorkbenchObjectKind::Workbench,
                             workbench_->id(),
                             "workflow",
                             "begin",
                             "Began workbench workflow " + session.workflow_key);
    return session;
}

Result<WorkbenchGovernanceRevision> WorkbenchSession::commit_workflow(WorkbenchWorkflowSession& session,
                                                                      std::string_view note,
                                                                      std::string_view bundle_path) {
    if (!workbench_) {
        return Status::failed_precondition("workbench is not attached", "ui.workbench_session");
    }

    WorkbenchGovernanceBundle bundle;
    bool has_bundle = false;
    std::string resolved_bundle_path;
    if (session.capture_governance_bundle) {
        auto captured = capture_workbench_governance_bundle(*workbench_, session.workflow_key);
        if (!captured.ok()) {
            return captured.error();
        }
        bundle = std::move(captured.value());
        has_bundle = true;
    }

    if (has_bundle && (session.persist_governance_bundle || !bundle_path.empty())) {
        std::lock_guard lock(mutex_);
        auto resolved = resolve_bundle_path_locked(bundle_path, session.workflow_key);
        if (!resolved.ok()) {
            return resolved.error();
        }
        auto save_status = save_workbench_governance_bundle(*workbench_, bundle, resolved.value());
        if (!save_status.ok()) {
            return save_status.error();
        }
        resolved_bundle_path = std::move(resolved.value());
    }

    WorkbenchGovernanceRevision revision;
    std::vector<WorkbenchWorkspaceBinding> emitted;
    {
        std::lock_guard lock(mutex_);
        const auto active_it = active_workflows_.find(session.session_id);
        if (active_it == active_workflows_.end()) {
            return Status::failed_precondition("workflow session is not active",
                                               "ui.workbench_session");
        }

        active_workflows_.erase(active_it);
        (void)sync_all_bindings_locked(&emitted);

        revision.workflow_session_id = session.session_id;
        revision.workflow_key = session.workflow_key;
        revision.actor = session.actor;
        revision.kind = session.kind;
        revision.non_destructive = session.non_destructive;
        revision.layout_revision = workbench_->layout_revision();
        revision.bundle_path = resolved_bundle_path;
        revision.note = std::string(note);
        revision = append_revision_locked(std::move(revision));
        note_lifecycle_fact_locked("ui.workbench.workflow.active", "");
        note_lifecycle_fact_locked("ui.workbench.workflow.last_commit", revision.revision_id.to_string());
    }

    session.active = false;
    workbench_->record_audit(WorkbenchAuditSeverity::Info,
                             WorkbenchObjectKind::Workbench,
                             workbench_->id(),
                             "workflow",
                             "commit",
                             "Committed workbench workflow " + revision.workflow_key);

    for (const auto& binding : emitted) {
        on_binding_changed.emit(binding);
    }
    on_revision_committed.emit(revision);
    return revision;
}

Status WorkbenchSession::rollback_workflow(WorkbenchWorkflowSession& session,
                                           std::string_view note) {
    if (!workbench_) {
        return Status::failed_precondition("workbench is not attached", "ui.workbench_session");
    }

    auto restore = workbench_->restore_snapshot(session.baseline_snapshot, false);
    if (!restore.ok()) {
        return restore;
    }

    WorkbenchGovernanceRevision revision;
    std::vector<WorkbenchWorkspaceBinding> emitted;
    {
        std::lock_guard lock(mutex_);
        active_workflows_.erase(session.session_id);
        (void)sync_all_bindings_locked(&emitted);

        revision.workflow_session_id = session.session_id;
        revision.workflow_key = session.workflow_key;
        revision.actor = session.actor;
        revision.kind = session.kind;
        revision.non_destructive = session.non_destructive;
        revision.layout_revision = workbench_->layout_revision();
        revision.rolled_back = true;
        revision.note = note.empty() ? "rollback" : std::string(note);
        revision = append_revision_locked(std::move(revision));
        note_lifecycle_fact_locked("ui.workbench.workflow.active", "");
        note_lifecycle_fact_locked("ui.workbench.workflow.last_rollback", revision.revision_id.to_string());
    }

    session.active = false;
    workbench_->record_audit(WorkbenchAuditSeverity::Warning,
                             WorkbenchObjectKind::Workbench,
                             workbench_->id(),
                             "workflow",
                             "rollback",
                             "Rolled back workbench workflow " + revision.workflow_key);

    for (const auto& binding : emitted) {
        on_binding_changed.emit(binding);
    }
    on_revision_committed.emit(revision);
    return {};
}

Status WorkbenchSession::import_revisions(const std::vector<WorkbenchGovernanceRevision>& revisions) {
    if (revisions.empty()) {
        return {};
    }

    WorkbenchGovernanceRevision latest_revision;
    bool has_latest_revision = false;
    {
        std::lock_guard lock(mutex_);
        for (auto revision : revisions) {
            if (revision.revision_id.is_nil()) {
                revision.revision_id = StableId::generate();
            }
            if (revision.workflow_key.empty()) {
                revision.workflow_key = workflow_kind_name(revision.kind);
            }
            if (revision.actor.empty()) {
                revision.actor = "system";
            }
            if (revision.created_at_ms <= 0) {
                revision.created_at_ms = now_ms();
            }
            if (revision.layout_revision <= 0 && workbench_) {
                revision.layout_revision = workbench_->layout_revision();
            }

            if (revision.revision <= 0) {
                revision.revision = next_revision_++;
            } else if (revision.revision >= next_revision_) {
                next_revision_ = revision.revision + 1;
            }

            revisions_.erase(std::remove_if(revisions_.begin(),
                                            revisions_.end(),
                                            [&](const WorkbenchGovernanceRevision& existing) {
                                                return existing.revision_id == revision.revision_id ||
                                                       existing.revision == revision.revision;
                                            }),
                             revisions_.end());
            revisions_.push_back(revision);
        }

        std::sort(revisions_.begin(), revisions_.end(), [](const auto& lhs, const auto& rhs) {
            if (lhs.revision != rhs.revision) {
                return lhs.revision < rhs.revision;
            }
            return lhs.created_at_ms < rhs.created_at_ms;
        });
        if (options_.max_revision_records > 0 &&
            static_cast<i32>(revisions_.size()) > options_.max_revision_records) {
            revisions_.erase(revisions_.begin(),
                             revisions_.begin() + (revisions_.size() - options_.max_revision_records));
        }

        if (!revisions_.empty()) {
            latest_revision = revisions_.back();
            mirror_revision_metadata_locked(latest_revision);
            note_lifecycle_fact_locked("ui.workbench.revision", std::to_string(latest_revision.revision));
            note_lifecycle_fact_locked("ui.workbench.revision_id", latest_revision.revision_id.to_string());
            has_latest_revision = true;
        }
    }

    if (has_latest_revision && workbench_) {
        workbench_->record_audit(WorkbenchAuditSeverity::Info,
                                 WorkbenchObjectKind::Workbench,
                                 workbench_->id(),
                                 "workflow",
                                 "import_revisions",
                                 "Imported workbench governance revisions");
    }
    return {};
}

Result<StableId> WorkbenchSession::enqueue_batch(const automation::BatchTemplate& tmpl,
                                                 WorkbenchBatchRequest request,
                                                 std::string_view workflow_key) {
    auto task_id = automation_bridge_.enqueue_batch(tmpl, std::move(request));
    if (!task_id.ok()) {
        return task_id.error();
    }

    if (task_runner_.queue() != nullptr && !task_runner_.running()) {
        (void)task_runner_.start();
    }

    if (workbench_) {
        workbench_->record_audit(WorkbenchAuditSeverity::Info,
                                 WorkbenchObjectKind::Task,
                                 task_id.value(),
                                 "automation",
                                 "enqueue_batch",
                                 std::string("Queued background batch ")
                                     + (workflow_key.empty() ? tmpl.name() : std::string(workflow_key)));
    }
    {
        std::lock_guard lock(mutex_);
        note_lifecycle_fact_locked("ui.workbench.automation.last_task_id", task_id.value().to_string());
    }
    return task_id.value();
}

Result<WorkbenchGovernanceBundle> WorkbenchSession::export_governance_bundle(std::string_view label,
                                                                             std::string_view path) const {
    if (!workbench_) {
        return Status::failed_precondition("workbench is not attached", "ui.workbench_session");
    }

    auto bundle = capture_workbench_governance_bundle(*workbench_, label);
    if (!bundle.ok()) {
        return bundle.error();
    }

    if (!path.empty()) {
        auto save_status = save_workbench_governance_bundle(*workbench_, bundle.value(), path);
        if (!save_status.ok()) {
            return save_status.error();
        }
    }
    return bundle.value();
}

Result<WorkbenchRecoveryCycle> WorkbenchSession::run_recovery_cycle(bool apply_recovery,
                                                                    std::string_view label,
                                                                    std::string_view bundle_path) {
    if (!workbench_) {
        return Status::failed_precondition("workbench is not attached", "ui.workbench_session");
    }

    WorkbenchRecoveryCycle cycle;
    cycle.cycle_id = StableId::generate();
    cycle.started_at_ms = now_ms();
    cycle.apply_requested = apply_recovery;

    auto bundle = capture_workbench_governance_bundle(*workbench_, label.empty() ? "recovery_cycle" : label);
    if (!bundle.ok()) {
        return bundle.error();
    }
    cycle.governance = bundle.value();
    cycle.diagnostic = cycle.governance.diagnostic;
    cycle.recovery = cycle.governance.recovery;
    const auto recovery_execution = split_recovery_execution_plan(cycle.recovery);
    cycle.dock_tree_recovery =
        make_planned_dock_tree_recovery_diff(cycle.governance.snapshot, cycle.recovery);
    cycle.governance.dock_tree_recovery = cycle.dock_tree_recovery;

    std::string resolved_bundle_path;
    if (!bundle_path.empty()) {
        std::lock_guard lock(mutex_);
        auto resolved = resolve_bundle_path_locked(bundle_path,
                                                   label.empty() ? "recovery_cycle" : label);
        if (!resolved.ok()) {
            return resolved.error();
        }
        resolved_bundle_path = std::move(resolved.value());
    }

    if (apply_recovery) {
        WorkbenchDockTreeRecoveryDiff applied_dock_tree_recovery;
        for (const auto& task_id : recovery_execution.retry_task_ids) {
            const auto retry_status = automation_bridge_.validate_retry_task(task_id);
            if (!retry_status.ok()) {
                cycle.apply_status =
                    retry_status.with_context("recovery task retry preflight failed");
                break;
            }
        }
        if (cycle.apply_status.ok() && !recovery_execution.workbench_plan.actions.empty()) {
            cycle.apply_status = workbench_->apply_recovery_plan(
                recovery_execution.workbench_plan,
                cycle.dock_tree_recovery.has_value() ? &applied_dock_tree_recovery : nullptr);
        }
        if (cycle.apply_status.ok()) {
            for (const auto& task_id : recovery_execution.retry_task_ids) {
                const auto retry_status = retry_task(task_id);
                if (!retry_status.ok()) {
                    cycle.apply_status = retry_status;
                    break;
                }
            }
        }
        cycle.recovery_applied = cycle.apply_status.ok();
        if (cycle.dock_tree_recovery.has_value() &&
            (applied_dock_tree_recovery.rebuild_planned || applied_dock_tree_recovery.rebuild_executed)) {
            cycle.dock_tree_recovery = std::move(applied_dock_tree_recovery);
            cycle.governance.dock_tree_recovery = cycle.dock_tree_recovery;
        }
        if (cycle.apply_status.ok() &&
            recovery_execution.workbench_plan.actions.empty() &&
            !recovery_execution.retry_task_ids.empty()) {
            workbench_->record_audit(WorkbenchAuditSeverity::Info,
                                     WorkbenchObjectKind::Workbench,
                                     workbench_->id(),
                                     "recovery",
                                     "apply",
                                     "Applied workbench recovery plan by requeuing "
                                         + std::to_string(recovery_execution.retry_task_ids.size())
                                         + " task(s)");
        }
        cycle.governance.exported_at_ms = now_ms();
        cycle.governance.audits = workbench_->audit_records();
        cycle.governance.tasks = workbench_->tasks();
        if (cycle.apply_status.ok()) {
            std::lock_guard lock(mutex_);
            note_lifecycle_fact_locked("ui.workbench.recovery.last_cycle", cycle.cycle_id.to_string());
            note_lifecycle_fact_locked("ui.workbench.recovery.last_status", "applied");
        } else {
            std::lock_guard lock(mutex_);
            note_lifecycle_fact_locked("ui.workbench.recovery.last_cycle", cycle.cycle_id.to_string());
            note_lifecycle_fact_locked("ui.workbench.recovery.last_status",
                                       cycle.apply_status.to_string());
        }
    }

    if (!resolved_bundle_path.empty()) {
        auto save_status = save_workbench_governance_bundle(*workbench_,
                                                            cycle.governance,
                                                            resolved_bundle_path);
        if (!save_status.ok()) {
            return save_status.error();
        }
        cycle.bundle_path = resolved_bundle_path;
        std::lock_guard lock(mutex_);
        note_lifecycle_fact_locked("ui.workbench.recovery.last_bundle_path", cycle.bundle_path);
    }

    if (apply_recovery && cycle.apply_status.ok()) {
        WorkbenchGovernanceRevision revision;
        std::vector<WorkbenchWorkspaceBinding> emitted;
        {
            std::lock_guard lock(mutex_);
            (void)sync_all_bindings_locked(&emitted);
            revision.workflow_key = "recovery_cycle";
            revision.actor = "system";
            revision.kind = WorkbenchWorkflowKind::DiagnosticsRecovery;
            revision.layout_revision = workbench_->layout_revision();
            revision.recovery_applied = true;
            revision.bundle_path = cycle.bundle_path;
            revision.note = label.empty() ? "recovery_applied" : std::string(label);
            revision = append_revision_locked(std::move(revision));
        }
        for (const auto& binding : emitted) {
            on_binding_changed.emit(binding);
        }
        on_revision_committed.emit(revision);
    }

    cycle.finished_at_ms = now_ms();
    on_recovery_cycle_completed.emit(cycle);
    return cycle;
}

std::vector<WorkbenchGovernanceRevision> WorkbenchSession::revisions() const {
    std::lock_guard lock(mutex_);
    return sorted_revisions_copy(revisions_);
}

std::optional<WorkbenchGovernanceRevision> WorkbenchSession::latest_revision() const {
    std::lock_guard lock(mutex_);
    if (revisions_.empty()) {
        return std::nullopt;
    }
    return revisions_.back();
}

Result<WorkbenchWorkspaceBinding> WorkbenchSession::upsert_binding_locked(
    const WorkbenchSurfaceDescriptor& descriptor,
    const StableId& panel_id) {
    const std::string binding_key = descriptor.binding_key.empty()
        ? descriptor.panel.panel_key
        : descriptor.binding_key;
    if (binding_key.empty()) {
        return Status::invalid_argument("surface binding_key cannot be empty",
                                        "ui.workbench_session");
    }

    const auto duplicate_key_it = binding_keys_.find(binding_key);
    if (duplicate_key_it != binding_keys_.end() && duplicate_key_it->second != panel_id) {
        return Status(StatusCode::AlreadyExists,
                      "surface binding_key already exists: " + binding_key,
                      "ui.workbench_session");
    }

    WorkbenchWorkspaceBinding binding;
    const auto existing_it = bindings_.find(panel_id);
    if (existing_it != bindings_.end()) {
        binding = existing_it->second;
    } else if (duplicate_key_it != binding_keys_.end()) {
        const auto binding_it = bindings_.find(duplicate_key_it->second);
        if (binding_it != bindings_.end()) {
            binding = binding_it->second;
        }
    }

    if (binding.entry_id.is_nil()) {
        binding.entry_id = StableId::generate();
    }
    binding.panel_id = panel_id;
    binding.binding_key = binding_key;
    binding.module = descriptor.module.empty() ? "ui" : descriptor.module;
    binding.surface = descriptor.surface.empty() ? options_.lifecycle_surface : descriptor.surface;
    binding.kind = descriptor.kind.empty() ? "panel" : descriptor.kind;
    binding.cache = normalize_surface_cache_state(descriptor.cache,
                                                  descriptor.primary_path,
                                                  descriptor.recovery_path,
                                                  descriptor.modified,
                                                  descriptor.restore_on_launch);
    sync_legacy_cache_fields(binding);
    binding.last_sync_ms = now_ms();
    binding.layout_revision = workbench_ ? workbench_->layout_revision() : 0;
    binding.cache = materialize_surface_cache_state(std::move(binding.cache),
                                                    binding.panel_id,
                                                    binding.entry_id,
                                                    binding.binding_key,
                                                    options_.workspace_key,
                                                    binding.last_sync_ms,
                                                    binding.layout_revision);
    binding.tags = descriptor.tags;

    if (existing_it != bindings_.end() && existing_it->second.binding_key != binding.binding_key) {
        binding_keys_.erase(existing_it->second.binding_key);
    }
    bindings_[panel_id] = binding;
    binding_keys_[binding.binding_key] = panel_id;
    return binding;
}

Result<void> WorkbenchSession::sync_binding_locked(const WorkbenchWorkspaceBinding& binding) {
    if (!workbench_) {
        return Status::failed_precondition("workbench is not attached", "ui.workbench_session");
    }

    const auto* panel = workbench_->panel(binding.panel_id);
    if (panel == nullptr) {
        return Status::not_found("binding panel not found", "ui.workbench_session");
    }

    auto cache = materialize_surface_cache_state(
        normalize_surface_cache_state(binding.cache,
                                      binding.primary_path,
                                      binding.recovery_path,
                                      binding.modified,
                                      binding.restore_on_launch),
        binding.panel_id,
        binding.entry_id,
        binding.binding_key,
        options_.workspace_key,
        binding.last_sync_ms,
        binding.layout_revision);
    cache.modified = cache.modified.value_or(false) || panel->dirty;
    WorkbenchWorkspaceBinding effective_binding = binding;
    effective_binding.cache = cache;
    sync_legacy_cache_fields(effective_binding);

    const auto metadata_json = make_binding_metadata_locked(effective_binding);
    if (!metadata_json.ok()) {
        return metadata_json.error();
    }

    if (auto* metadata_store = workbench_->metadata_store()) {
        (void)metadata_store->set(binding.panel_id,
                                  "ui.workbench.session.binding_key",
                                  binding.binding_key,
                                  "ui.workbench_session");
        (void)metadata_store->set(binding.panel_id,
                                  "ui.workbench.session.entry_id",
                                  binding.entry_id.to_string(),
                                  "ui.workbench_session");
        (void)metadata_store->set(binding.panel_id,
                                  "ui.workbench.session.module",
                                  binding.module,
                                  "ui.workbench_session");
        (void)metadata_store->set(binding.panel_id,
                                  "ui.workbench.session.surface",
                                  binding.surface,
                                  "ui.workbench_session");
        (void)metadata_store->set(binding.panel_id,
                                  "ui.workbench.session.kind",
                                  binding.kind,
                                  "ui.workbench_session");
        (void)metadata_store->set(binding.panel_id,
                                  "ui.workbench.session.layout_revision",
                                  binding.layout_revision,
                                  "ui.workbench_session");
        (void)metadata_store->set(binding.panel_id,
                                  "ui.workbench.session.modified",
                                  cache.modified.value_or(false),
                                  "ui.workbench_session");
        (void)metadata_store->set(binding.panel_id,
                                  "ui.workbench.session.metadata_json",
                                  metadata_json.value(),
                                  "ui.workbench_session");
        if (cache.present()) {
            (void)metadata_store->set(binding.panel_id,
                                      "ui.workbench.session.cache_key",
                                      cache.cache_key,
                                      "ui.workbench_session");
            (void)metadata_store->set(binding.panel_id,
                                      "ui.workbench.session.cache_kind",
                                      cache.kind,
                                      "ui.workbench_session");
            (void)metadata_store->set(binding.panel_id,
                                      "ui.workbench.session.cache_primary_path",
                                      cache.primary_path,
                                      "ui.workbench_session");
            (void)metadata_store->set(binding.panel_id,
                                      "ui.workbench.session.cache_recovery_path",
                                      cache.recovery_path,
                                      "ui.workbench_session");
            (void)metadata_store->set(binding.panel_id,
                                      "ui.workbench.session.cache_layout_revision",
                                      cache.layout_revision,
                                      "ui.workbench_session");
        } else {
            (void)metadata_store->remove(binding.panel_id, "ui.workbench.session.cache_key");
            (void)metadata_store->remove(binding.panel_id, "ui.workbench.session.cache_kind");
            (void)metadata_store->remove(binding.panel_id,
                                         "ui.workbench.session.cache_primary_path");
            (void)metadata_store->remove(binding.panel_id,
                                         "ui.workbench.session.cache_recovery_path");
            (void)metadata_store->remove(binding.panel_id,
                                         "ui.workbench.session.cache_layout_revision");
        }
        (void)metadata_store->set(workbench_->id(),
                                  "ui.workbench.session.binding_count",
                                  static_cast<i64>(bindings_.size()),
                                  "ui.workbench_session");
    }

    if (lifecycle_ != nullptr && options_.auto_sync_workspace_entries) {
        core::SessionWorkspaceEntry entry;
        entry.entry_id = binding.entry_id;
        entry.binding_key = binding.binding_key;
        entry.module = binding.module;
        entry.surface = binding.surface;
        entry.kind = binding.kind;
        entry.display_name = panel->title.empty() ? panel->panel_key : panel->title;
        entry.primary_path = cache.primary_path;
        entry.recovery_path = cache.recovery_path;
        entry.modified = cache.modified.value_or(false);
        entry.restore_on_launch = cache.restore_on_launch.value_or(true);
        entry.last_touched_at = now_ms();
        entry.metadata_json = metadata_json.value();
        HOLA_TRY(lifecycle_->upsert_workspace_entry(std::move(entry)));
        note_lifecycle_fact_locked("ui.workbench.binding_count",
                                   std::to_string(bindings_.size()));
    }

    return {};
}

Result<void> WorkbenchSession::sync_all_bindings_locked(std::vector<WorkbenchWorkspaceBinding>* emitted) {
    Status first_error;
    for (auto& [panel_id, binding] : bindings_) {
        (void)panel_id;
        binding.last_sync_ms = now_ms();
        binding.layout_revision = workbench_ ? workbench_->layout_revision() : binding.layout_revision;
        binding.cache = materialize_surface_cache_state(std::move(binding.cache),
                                                        binding.panel_id,
                                                        binding.entry_id,
                                                        binding.binding_key,
                                                        options_.workspace_key,
                                                        binding.last_sync_ms,
                                                        binding.layout_revision);
        const auto status = sync_binding_locked(binding);
        if (!status.ok() && first_error.ok()) {
            first_error = status.error();
        }
        if (emitted != nullptr) {
            emitted->push_back(binding);
        }
    }
    return first_error.ok() ? Result<void>{} : Result<void>{first_error};
}

Status WorkbenchSession::remove_binding_locked(const StableId& panel_id,
                                               WorkbenchWorkspaceBinding* removed) {
    const auto binding_it = bindings_.find(panel_id);
    if (binding_it == bindings_.end()) {
        return Status::not_found("binding not found", "ui.workbench_session");
    }

    const WorkbenchWorkspaceBinding binding = binding_it->second;
    if (removed != nullptr) {
        *removed = binding;
    }
    binding_keys_.erase(binding.binding_key);
    bindings_.erase(binding_it);

    if (workbench_ != nullptr && workbench_->metadata_store() != nullptr) {
        auto* metadata_store = workbench_->metadata_store();
        (void)metadata_store->remove(binding.panel_id, "ui.workbench.session.binding_key");
        (void)metadata_store->remove(binding.panel_id, "ui.workbench.session.entry_id");
        (void)metadata_store->remove(binding.panel_id, "ui.workbench.session.module");
        (void)metadata_store->remove(binding.panel_id, "ui.workbench.session.surface");
        (void)metadata_store->remove(binding.panel_id, "ui.workbench.session.kind");
        (void)metadata_store->remove(binding.panel_id, "ui.workbench.session.layout_revision");
        (void)metadata_store->remove(binding.panel_id, "ui.workbench.session.modified");
        (void)metadata_store->remove(binding.panel_id, "ui.workbench.session.metadata_json");
        (void)metadata_store->remove(binding.panel_id, "ui.workbench.session.cache_key");
        (void)metadata_store->remove(binding.panel_id, "ui.workbench.session.cache_kind");
        (void)metadata_store->remove(binding.panel_id,
                                     "ui.workbench.session.cache_primary_path");
        (void)metadata_store->remove(binding.panel_id,
                                     "ui.workbench.session.cache_recovery_path");
        (void)metadata_store->remove(binding.panel_id,
                                     "ui.workbench.session.cache_layout_revision");
        (void)metadata_store->set(workbench_->id(),
                                  "ui.workbench.session.binding_count",
                                  static_cast<i64>(bindings_.size()),
                                  "ui.workbench_session");
    }

    if (lifecycle_ != nullptr) {
        (void)lifecycle_->remove_workspace_entry(binding.entry_id);
        (void)lifecycle_->remove_workspace_entry(binding.binding_key);
        note_lifecycle_fact_locked("ui.workbench.binding_count",
                                   std::to_string(bindings_.size()));
    }
    return {};
}

Result<std::string> WorkbenchSession::make_binding_metadata_locked(
    const WorkbenchWorkspaceBinding& binding) const {
    if (!workbench_) {
        return Status::failed_precondition("workbench is not attached", "ui.workbench_session");
    }

    const auto* panel = workbench_->panel(binding.panel_id);
    if (panel == nullptr) {
        return Status::not_found("binding panel not found", "ui.workbench_session");
    }

    const auto bridges = workbench_->bridges_for_panel(binding.panel_id);
    auto cache = normalize_surface_cache_state(binding.cache,
                                               binding.primary_path,
                                               binding.recovery_path,
                                               binding.modified,
                                               binding.restore_on_launch);
    cache.modified = cache.modified.value_or(false) || panel->dirty;

    JsonWriter writer;
    writer.begin_object();
    writer.write("schema_version", options_.schema_version.to_string());
    writer.write("workspace_key", options_.workspace_key);
    writer.write("scene_id", active_scene_id_.to_string());
    writer.write("scene_key", active_scene_key_);
    writer.write("scene_display_name", active_scene_display_name_);
    writer.write("entry_id", binding.entry_id.to_string());
    writer.write("panel_id", binding.panel_id.to_string());
    writer.write("binding_key", binding.binding_key);
    writer.write("module", binding.module);
    writer.write("surface", binding.surface);
    writer.write("kind", binding.kind);
    writer.key("cache");
    write_surface_cache_state(writer, cache);
    writer.write("primary_path", cache.primary_path);
    writer.write("recovery_path", cache.recovery_path);
    writer.write("modified", cache.modified.value_or(false));
    writer.write("restore_on_launch", cache.restore_on_launch.value_or(true));
    writer.write("last_sync_ms", binding.last_sync_ms);
    writer.write("layout_revision", binding.layout_revision);
    writer.write("panel_key", panel->panel_key);
    writer.write("title", panel->title);
    writer.write("plugin_key", panel->plugin_key);
    writer.write("lifecycle", static_cast<i64>(panel->lifecycle));
    writer.write("bridge_count", static_cast<i64>(bridges.size()));
    writer.key("bridge_endpoints");
    writer.begin_array();
    for (const auto& bridge : bridges) {
        writer.value_string(bridge.endpoint);
    }
    writer.end_array();
    writer.key("tags");
    writer.begin_array();
    for (const auto& tag : binding.tags) {
        writer.value_string(tag);
    }
    writer.end_array();
    writer.end_object();
    return writer.to_string();
}

Result<std::string> WorkbenchSession::resolve_bundle_path_locked(std::string_view preferred_path,
                                                                 std::string_view label) const {
    if (!preferred_path.empty()) {
        return path::normalize(preferred_path);
    }

    std::string base_dir = options_.governance_dir;
    if (base_dir.empty() && lifecycle_ != nullptr) {
        base_dir = path::join(lifecycle_->paths().state_dir, "workbench_governance");
    }
    if (base_dir.empty()) {
        base_dir = "workbench_governance";
    }

    HOLA_TRY(path::create_directories(base_dir));
    const std::string file_name = sanitize_path_component(label.empty() ? "governance" : label)
        + "_" + std::to_string(now_ms()) + ".json";
    return path::join(base_dir, file_name);
}

void WorkbenchSession::mirror_revision_metadata_locked(const WorkbenchGovernanceRevision& revision) {
    if (!options_.mirror_revision_to_metadata || !workbench_ || !workbench_->metadata_store()) {
        return;
    }

    auto* metadata_store = workbench_->metadata_store();
    (void)metadata_store->set(workbench_->id(),
                              "ui.workbench.session.revision",
                              revision.revision,
                              "ui.workbench_session");
    (void)metadata_store->set(workbench_->id(),
                              "ui.workbench.session.revision_id",
                              revision.revision_id.to_string(),
                              "ui.workbench_session");
    (void)metadata_store->set(workbench_->id(),
                              "ui.workbench.session.workflow_key",
                              revision.workflow_key,
                              "ui.workbench_session");
    (void)metadata_store->set(workbench_->id(),
                              "ui.workbench.session.actor",
                              revision.actor,
                              "ui.workbench_session");
    (void)metadata_store->set(workbench_->id(),
                              "ui.workbench.session.layout_revision",
                              revision.layout_revision,
                              "ui.workbench_session");
    (void)metadata_store->set(workbench_->id(),
                              "ui.workbench.session.bundle_path",
                              revision.bundle_path,
                              "ui.workbench_session");
}

void WorkbenchSession::sync_scene_metadata_locked() {
    if (workbench_ != nullptr && workbench_->metadata_store() != nullptr) {
        auto* metadata_store = workbench_->metadata_store();
        (void)metadata_store->set(workbench_->id(),
                                  "ui.workbench.session.workspace_key",
                                  options_.workspace_key,
                                  "ui.workbench_session");
        (void)metadata_store->set(workbench_->id(),
                                  "ui.workbench.session.scene_id",
                                  active_scene_id_.to_string(),
                                  "ui.workbench_session");
        (void)metadata_store->set(workbench_->id(),
                                  "ui.workbench.session.scene_key",
                                  active_scene_key_,
                                  "ui.workbench_session");
        (void)metadata_store->set(workbench_->id(),
                                  "ui.workbench.session.scene_display_name",
                                  active_scene_display_name_,
                                  "ui.workbench_session");
    }

    note_lifecycle_fact_locked("ui.workbench.workspace_key", options_.workspace_key);
    note_lifecycle_fact_locked("ui.workbench.scene_id", active_scene_id_.to_string());
    note_lifecycle_fact_locked("ui.workbench.scene_key", active_scene_key_);
    note_lifecycle_fact_locked("ui.workbench.scene_display_name", active_scene_display_name_);
}

void WorkbenchSession::note_lifecycle_fact_locked(std::string_view key, std::string_view value) {
    if (lifecycle_ != nullptr) {
        lifecycle_->set_session_fact(key, value);
    }
}

WorkbenchGovernanceRevision WorkbenchSession::append_revision_locked(WorkbenchGovernanceRevision revision) {
    if (revision.revision_id.is_nil()) {
        revision.revision_id = StableId::generate();
    }
    if (revision.created_at_ms <= 0) {
        revision.created_at_ms = now_ms();
    }
    if (revision.layout_revision <= 0 && workbench_) {
        revision.layout_revision = workbench_->layout_revision();
    }
    revision.revision = next_revision_++;

    revisions_.push_back(revision);
    if (options_.max_revision_records > 0 &&
        static_cast<i32>(revisions_.size()) > options_.max_revision_records) {
        revisions_.erase(revisions_.begin(),
                         revisions_.begin() + (revisions_.size() - options_.max_revision_records));
    }

    mirror_revision_metadata_locked(revision);
    note_lifecycle_fact_locked("ui.workbench.revision", std::to_string(revision.revision));
    note_lifecycle_fact_locked("ui.workbench.revision_id", revision.revision_id.to_string());
    return revision;
}

i64 WorkbenchSession::now_ms() {
    const auto now = std::chrono::system_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
}

} // namespace hola::ui
