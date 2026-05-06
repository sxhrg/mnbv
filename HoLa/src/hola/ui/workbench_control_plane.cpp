#include "hola/ui/workbench_control_plane.h"

#include "hola/core/file_io.h"
#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/core/path_utils.h"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <unordered_set>
#include <utility>
#include <vector>

namespace hola::ui {

namespace {

using Token = JsonReader::Token;

constexpr std::string_view kMetadataDomain = "ui.workbench_control_plane";
constexpr std::string_view kPackageKind = "ui.workbench.delivery_bundle";
constexpr std::string_view kBundleAssetName = "workbench_delivery_bundle.json";

bool workspace_key_uses_default(std::string_view workspace_key) {
    return workspace_key.empty() || workspace_key == "default";
}

Status validate_manifest_surface_workspace_key(std::string_view workspace_key,
                                               std::string_view expected_workspace_key,
                                               std::string_view panel_key,
                                               std::string_view field_name) {
    if (workspace_key_uses_default(workspace_key) || workspace_key == expected_workspace_key) {
        return {};
    }

    std::string message = "manifest surface ";
    if (panel_key.empty()) {
        message += "<unknown>";
    } else {
        message += panel_key;
    }
    message += " field ";
    message += field_name;
    message += " must match control plane session workspace";
    return Status::failed_precondition(message, kMetadataDomain.data());
}

Status validate_manifest_workspace_consistency(const WorkbenchManifest& manifest,
                                               std::string_view expected_workspace_key) {
    for (const auto& surface : manifest.surfaces) {
        const auto panel_status = validate_manifest_surface_workspace_key(surface.panel.workspace_key,
                                                                          expected_workspace_key,
                                                                          surface.panel.panel_key,
                                                                          "panel.workspace_key");
        if (!panel_status.ok()) {
            return panel_status;
        }

        for (const auto& bridge : surface.bridges) {
            const auto bridge_status =
                validate_manifest_surface_workspace_key(bridge.contract.workspace_key,
                                                        expected_workspace_key,
                                                        surface.panel.panel_key,
                                                        "bridges[*].contract.workspace_key");
            if (!bridge_status.ok()) {
                return bridge_status;
            }
        }
    }

    return {};
}

Status validate_delivery_panel_workspace_key(std::string_view workspace_key,
                                             std::string_view expected_workspace_key,
                                             std::string_view panel_key,
                                             std::string_view field_name) {
    if (workspace_key_uses_default(workspace_key) || workspace_key == expected_workspace_key) {
        return {};
    }

    std::string message = "delivery bundle governance panel ";
    if (panel_key.empty()) {
        message += "<unknown>";
    } else {
        message += panel_key;
    }
    message += " field ";
    message += field_name;
    message += " must match delivery bundle workspace";
    return Status::failed_precondition(message, kMetadataDomain.data());
}

Status validate_delivery_binding_workspace_key(std::string_view workspace_key,
                                               std::string_view expected_workspace_key,
                                               std::string_view binding_key,
                                               std::string_view field_name) {
    if (workspace_key_uses_default(workspace_key) || workspace_key == expected_workspace_key) {
        return {};
    }

    std::string message = "delivery bundle binding ";
    if (binding_key.empty()) {
        message += "<unknown>";
    } else {
        message += binding_key;
    }
    message += " field ";
    message += field_name;
    message += " must match delivery bundle workspace";
    return Status::failed_precondition(message, kMetadataDomain.data());
}

std::string delivery_bridge_identifier(const WorkbenchLayoutSnapshot& snapshot,
                                       const WorkbenchBridgeState& bridge,
                                       const WorkbenchBridgeContract& contract) {
    if (!bridge.endpoint.empty()) {
        return bridge.endpoint;
    }
    if (!contract.endpoint_key.empty()) {
        return contract.endpoint_key;
    }

    const auto panel_it = std::find_if(snapshot.panels.begin(),
                                       snapshot.panels.end(),
                                       [&](const WorkbenchPanelState& panel) {
                                           return panel.id == bridge.source_panel_id;
                                       });
    if (panel_it != snapshot.panels.end()) {
        if (!panel_it->panel_key.empty()) {
            return "source panel " + panel_it->panel_key;
        }
        if (!panel_it->title.empty()) {
            return "source panel " + panel_it->title;
        }
    }

    if (!bridge.source_panel_id.is_nil()) {
        return "source panel " + bridge.source_panel_id.to_string();
    }
    return "source panel <unknown>";
}

Status validate_delivery_bridge_workspace_key(const WorkbenchLayoutSnapshot& snapshot,
                                              const WorkbenchBridgeState& bridge,
                                              std::string_view expected_workspace_key,
                                              std::string_view field_name) {
    auto contract = deserialize_workbench_bridge_contract(bridge.descriptor);
    if (!contract.ok()) {
        return contract.error().with_context(std::string(field_name));
    }

    const auto& parsed_contract = contract.value();
    if (workspace_key_uses_default(parsed_contract.workspace_key) ||
        parsed_contract.workspace_key == expected_workspace_key) {
        return {};
    }

    std::string message = "delivery bundle governance bridge ";
    message += delivery_bridge_identifier(snapshot, bridge, parsed_contract);
    message += " field ";
    message += field_name;
    message += " must match delivery bundle workspace";
    return Status::failed_precondition(message, kMetadataDomain.data());
}

Status validate_delivery_bundle_workspace_consistency(const WorkbenchDeliveryBundle& bundle) {
    for (const auto& panel : bundle.governance.snapshot.panels) {
        const auto panel_status = validate_delivery_panel_workspace_key(
            panel.workspace_key,
            bundle.workspace_key,
            panel.panel_key,
            "governance.snapshot.panels[*].workspace_key");
        if (!panel_status.ok()) {
            return panel_status;
        }
    }

    for (const auto& bridge : bundle.governance.snapshot.bridges) {
        const auto bridge_status = validate_delivery_bridge_workspace_key(
            bundle.governance.snapshot,
            bridge,
            bundle.workspace_key,
            "governance.snapshot.bridges[*].descriptor.workspace_key");
        if (!bridge_status.ok()) {
            return bridge_status;
        }
    }

    for (const auto& binding : bundle.bindings) {
        const auto binding_status = validate_delivery_binding_workspace_key(
            binding.cache.workspace_key,
            bundle.workspace_key,
            binding.binding_key,
            "bindings[*].cache.workspace_key");
        if (!binding_status.ok()) {
            return binding_status;
        }
    }

    return {};
}

i64 control_plane_now_ms() {
    const auto now = std::chrono::system_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
}

std::string stable_id_to_string(const StableId& id) {
    return id.is_nil() ? std::string{} : id.to_string();
}

Status parse_stable_id(std::string_view text, StableId& out, std::string_view domain) {
    if (text.empty()) {
        out = {};
        return {};
    }

    auto parsed = StableId::parse(text, domain);
    if (!parsed.ok()) {
        return parsed.error();
    }
    out = parsed.value();
    return {};
}

Result<std::string> read_string(JsonReader& reader, std::string_view message) {
    if (reader.next() != Token::String) {
        return Status::parse_error(std::string(message), kMetadataDomain.data());
    }
    return std::string(reader.string_value());
}

Result<i64> read_i64(JsonReader& reader, std::string_view message) {
    if (reader.next() != Token::Number) {
        return Status::parse_error(std::string(message), kMetadataDomain.data());
    }
    return reader.integer_value();
}

Result<bool> read_bool(JsonReader& reader, std::string_view message) {
    if (reader.next() != Token::Bool) {
        return Status::parse_error(std::string(message), kMetadataDomain.data());
    }
    return reader.bool_value();
}

void write_string_array(JsonWriter& writer, const std::vector<std::string>& values) {
    writer.begin_array();
    for (const auto& value : values) {
        writer.value_string(value);
    }
    writer.end_array();
}

Result<std::vector<std::string>> parse_string_array(JsonReader& reader) {
    std::vector<std::string> values;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ArrayEnd) {
            break;
        }
        if (token != Token::String) {
            return Status::parse_error("expected string array item", kMetadataDomain.data());
        }
        values.emplace_back(reader.string_value());
    }
    return values;
}

void write_id_array(JsonWriter& writer, const std::vector<StableId>& values) {
    writer.begin_array();
    for (const auto& value : values) {
        writer.value_string(value.to_string());
    }
    writer.end_array();
}

Result<std::vector<StableId>> parse_id_array(JsonReader& reader) {
    std::vector<StableId> values;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ArrayEnd) {
            break;
        }
        if (token != Token::String) {
            return Status::parse_error("expected stable id array item", kMetadataDomain.data());
        }
        StableId id;
        HOLA_TRY(parse_stable_id(reader.string_value(), id, kMetadataDomain));
        values.push_back(id);
    }
    return values;
}

void write_active_scene_state(JsonWriter& writer, const WorkbenchActiveSceneState& scene) {
    writer.begin_object();
    writer.write("scene_id", stable_id_to_string(scene.scene_id));
    writer.write("scene_key", scene.scene_key);
    writer.write("display_name", scene.display_name);
    writer.write("workspace_key", scene.workspace_key);
    writer.end_object();
}

Result<WorkbenchActiveSceneState> parse_active_scene_state(JsonReader& reader) {
    WorkbenchActiveSceneState scene;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("active_scene expected key", kMetadataDomain.data());
        }

        const std::string key(reader.string_value());
        if (key == "scene_id") {
            auto value = read_string(reader, "active_scene.scene_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), scene.scene_id, kMetadataDomain));
        } else if (key == "scene_key") {
            auto value = read_string(reader, "active_scene.scene_key must be a string");
            if (!value.ok()) return value.error();
            scene.scene_key = std::move(value.value());
        } else if (key == "display_name") {
            auto value = read_string(reader, "active_scene.display_name must be a string");
            if (!value.ok()) return value.error();
            scene.display_name = std::move(value.value());
        } else if (key == "workspace_key") {
            auto value = read_string(reader, "active_scene.workspace_key must be a string");
            if (!value.ok()) return value.error();
            scene.workspace_key = std::move(value.value());
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }
    return scene;
}

WorkbenchSurfaceCacheState normalize_binding_cache_state(WorkbenchSurfaceCacheState cache,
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

void write_surface_cache_state(JsonWriter& writer, const WorkbenchSurfaceCacheState& cache) {
    writer.begin_object();
    writer.write("primary_path", cache.primary_path);
    writer.write("recovery_path", cache.recovery_path);
    writer.write("workspace_key", cache.workspace_key);
    writer.write("modified", cache.modified.value_or(false));
    writer.write("restore_on_launch", cache.restore_on_launch.value_or(true));
    writer.end_object();
}

Result<WorkbenchSurfaceCacheState> parse_surface_cache_state(JsonReader& reader) {
    WorkbenchSurfaceCacheState cache;

    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("cache expected key", kMetadataDomain.data());
        }

        const std::string key(reader.string_value());
        if (key == "primary_path") {
            auto value = read_string(reader, "cache primary_path must be a string");
            if (!value.ok()) return value.error();
            cache.primary_path = std::move(value.value());
        } else if (key == "recovery_path") {
            auto value = read_string(reader, "cache recovery_path must be a string");
            if (!value.ok()) return value.error();
            cache.recovery_path = std::move(value.value());
        } else if (key == "workspace_key") {
            auto value = read_string(reader, "cache workspace_key must be a string");
            if (!value.ok()) return value.error();
            cache.workspace_key = std::move(value.value());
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

void write_binding(JsonWriter& writer, const WorkbenchWorkspaceBinding& binding) {
    const auto cache = normalize_binding_cache_state(binding.cache,
                                                     binding.primary_path,
                                                     binding.recovery_path,
                                                     binding.modified,
                                                     binding.restore_on_launch);
    writer.begin_object();
    writer.write("entry_id", stable_id_to_string(binding.entry_id));
    writer.write("panel_id", stable_id_to_string(binding.panel_id));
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
    writer.key("tags");
    write_string_array(writer, binding.tags);
    writer.end_object();
}

Result<WorkbenchWorkspaceBinding> parse_binding(JsonReader& reader) {
    WorkbenchWorkspaceBinding binding;

    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("binding expected key", kMetadataDomain.data());
        }

        const std::string key(reader.string_value());
        if (key == "entry_id") {
            auto value = read_string(reader, "entry_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), binding.entry_id, kMetadataDomain));
        } else if (key == "panel_id") {
            auto value = read_string(reader, "panel_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), binding.panel_id, kMetadataDomain));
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
                return Status::parse_error("binding cache must be an object", kMetadataDomain.data());
            }
            auto cache = parse_surface_cache_state(reader);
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
        } else if (key == "last_sync_ms") {
            auto value = read_i64(reader, "last_sync_ms must be a number");
            if (!value.ok()) return value.error();
            binding.last_sync_ms = value.value();
        } else if (key == "layout_revision") {
            auto value = read_i64(reader, "layout_revision must be a number");
            if (!value.ok()) return value.error();
            binding.layout_revision = value.value();
        } else if (key == "tags") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("binding tags must be an array", kMetadataDomain.data());
            }
            auto values = parse_string_array(reader);
            if (!values.ok()) return values.error();
            binding.tags = std::move(values.value());
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }

    binding.cache = normalize_binding_cache_state(std::move(binding.cache),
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

void write_revision(JsonWriter& writer, const WorkbenchGovernanceRevision& revision) {
    writer.begin_object();
    writer.write("revision_id", stable_id_to_string(revision.revision_id));
    writer.write("workflow_session_id", stable_id_to_string(revision.workflow_session_id));
    writer.write("revision", revision.revision);
    writer.write("created_at_ms", revision.created_at_ms);
    writer.write("layout_revision", revision.layout_revision);
    writer.write("workflow_key", revision.workflow_key);
    writer.write("actor", revision.actor);
    writer.write("kind", static_cast<i64>(revision.kind));
    writer.write("non_destructive", revision.non_destructive);
    writer.write("rolled_back", revision.rolled_back);
    writer.write("recovery_applied", revision.recovery_applied);
    writer.write("bundle_path", revision.bundle_path);
    writer.write("note", revision.note);
    writer.end_object();
}

Result<WorkbenchGovernanceRevision> parse_revision(JsonReader& reader) {
    WorkbenchGovernanceRevision revision;

    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("revision expected key", kMetadataDomain.data());
        }

        const std::string key(reader.string_value());
        if (key == "revision_id") {
            auto value = read_string(reader, "revision_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), revision.revision_id, kMetadataDomain));
        } else if (key == "workflow_session_id") {
            auto value = read_string(reader, "workflow_session_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), revision.workflow_session_id, kMetadataDomain));
        } else if (key == "revision") {
            auto value = read_i64(reader, "revision must be a number");
            if (!value.ok()) return value.error();
            revision.revision = value.value();
        } else if (key == "created_at_ms") {
            auto value = read_i64(reader, "created_at_ms must be a number");
            if (!value.ok()) return value.error();
            revision.created_at_ms = value.value();
        } else if (key == "layout_revision") {
            auto value = read_i64(reader, "layout_revision must be a number");
            if (!value.ok()) return value.error();
            revision.layout_revision = value.value();
        } else if (key == "workflow_key") {
            auto value = read_string(reader, "workflow_key must be a string");
            if (!value.ok()) return value.error();
            revision.workflow_key = std::move(value.value());
        } else if (key == "actor") {
            auto value = read_string(reader, "actor must be a string");
            if (!value.ok()) return value.error();
            revision.actor = std::move(value.value());
        } else if (key == "kind") {
            auto value = read_i64(reader, "kind must be a number");
            if (!value.ok()) return value.error();
            revision.kind = static_cast<WorkbenchWorkflowKind>(value.value());
        } else if (key == "non_destructive") {
            auto value = read_bool(reader, "non_destructive must be a bool");
            if (!value.ok()) return value.error();
            revision.non_destructive = value.value();
        } else if (key == "rolled_back") {
            auto value = read_bool(reader, "rolled_back must be a bool");
            if (!value.ok()) return value.error();
            revision.rolled_back = value.value();
        } else if (key == "recovery_applied") {
            auto value = read_bool(reader, "recovery_applied must be a bool");
            if (!value.ok()) return value.error();
            revision.recovery_applied = value.value();
        } else if (key == "bundle_path") {
            auto value = read_string(reader, "bundle_path must be a string");
            if (!value.ok()) return value.error();
            revision.bundle_path = std::move(value.value());
        } else if (key == "note") {
            auto value = read_string(reader, "note must be a string");
            if (!value.ok()) return value.error();
            revision.note = std::move(value.value());
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }

    return revision;
}

void write_deployment(JsonWriter& writer, const WorkbenchManifestDeployment& deployment) {
    writer.begin_object();
    writer.write("deployment_id", stable_id_to_string(deployment.deployment_id));
    writer.write("manifest_id", stable_id_to_string(deployment.manifest_id));
    writer.write("revision_id", stable_id_to_string(deployment.revision_id));
    writer.write("recovery_cycle_id", stable_id_to_string(deployment.recovery_cycle_id));
    writer.write("manifest_key", deployment.manifest_key);
    writer.write("actor", deployment.actor);
    writer.write("workspace_key", deployment.workspace_key);
    writer.write("manifest_version", deployment.manifest_version.to_string());
    writer.write("applied_at_ms", deployment.applied_at_ms);
    writer.write("layout_revision", deployment.layout_revision);
    writer.write("diagnostics_healthy", deployment.diagnostics_healthy);
    writer.write("recovery_applied", deployment.recovery_applied);
    writer.write("governance_bundle_path", deployment.governance_bundle_path);
    writer.key("panel_ids");
    write_id_array(writer, deployment.panel_ids);
    writer.key("bridge_ids");
    write_id_array(writer, deployment.bridge_ids);
    writer.key("task_ids");
    write_id_array(writer, deployment.task_ids);
    writer.key("diagnostics");
    write_string_array(writer, deployment.diagnostics);
    writer.end_object();
}

Result<WorkbenchManifestDeployment> parse_deployment(JsonReader& reader) {
    WorkbenchManifestDeployment deployment;

    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("deployment expected key", kMetadataDomain.data());
        }

        const std::string key(reader.string_value());
        if (key == "deployment_id") {
            auto value = read_string(reader, "deployment_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), deployment.deployment_id, kMetadataDomain));
        } else if (key == "manifest_id") {
            auto value = read_string(reader, "manifest_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), deployment.manifest_id, kMetadataDomain));
        } else if (key == "revision_id") {
            auto value = read_string(reader, "revision_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), deployment.revision_id, kMetadataDomain));
        } else if (key == "recovery_cycle_id") {
            auto value = read_string(reader, "recovery_cycle_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), deployment.recovery_cycle_id, kMetadataDomain));
        } else if (key == "manifest_key") {
            auto value = read_string(reader, "manifest_key must be a string");
            if (!value.ok()) return value.error();
            deployment.manifest_key = std::move(value.value());
        } else if (key == "actor") {
            auto value = read_string(reader, "actor must be a string");
            if (!value.ok()) return value.error();
            deployment.actor = std::move(value.value());
        } else if (key == "workspace_key") {
            auto value = read_string(reader, "workspace_key must be a string");
            if (!value.ok()) return value.error();
            deployment.workspace_key = std::move(value.value());
        } else if (key == "manifest_version") {
            auto value = read_string(reader, "manifest_version must be a string");
            if (!value.ok()) return value.error();
            auto version = SemanticVersion::parse(value.value(), kMetadataDomain.data());
            if (!version.ok()) return version.error();
            deployment.manifest_version = version.value();
        } else if (key == "applied_at_ms") {
            auto value = read_i64(reader, "applied_at_ms must be a number");
            if (!value.ok()) return value.error();
            deployment.applied_at_ms = value.value();
        } else if (key == "layout_revision") {
            auto value = read_i64(reader, "layout_revision must be a number");
            if (!value.ok()) return value.error();
            deployment.layout_revision = value.value();
        } else if (key == "diagnostics_healthy") {
            auto value = read_bool(reader, "diagnostics_healthy must be a bool");
            if (!value.ok()) return value.error();
            deployment.diagnostics_healthy = value.value();
        } else if (key == "recovery_applied") {
            auto value = read_bool(reader, "recovery_applied must be a bool");
            if (!value.ok()) return value.error();
            deployment.recovery_applied = value.value();
        } else if (key == "governance_bundle_path") {
            auto value = read_string(reader, "governance_bundle_path must be a string");
            if (!value.ok()) return value.error();
            deployment.governance_bundle_path = std::move(value.value());
        } else if (key == "panel_ids") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("panel_ids must be an array", kMetadataDomain.data());
            }
            auto values = parse_id_array(reader);
            if (!values.ok()) return values.error();
            deployment.panel_ids = std::move(values.value());
        } else if (key == "bridge_ids") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("bridge_ids must be an array", kMetadataDomain.data());
            }
            auto values = parse_id_array(reader);
            if (!values.ok()) return values.error();
            deployment.bridge_ids = std::move(values.value());
        } else if (key == "task_ids") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("task_ids must be an array", kMetadataDomain.data());
            }
            auto values = parse_id_array(reader);
            if (!values.ok()) return values.error();
            deployment.task_ids = std::move(values.value());
        } else if (key == "diagnostics") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("diagnostics must be an array", kMetadataDomain.data());
            }
            auto values = parse_string_array(reader);
            if (!values.ok()) return values.error();
            deployment.diagnostics = std::move(values.value());
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }

    return deployment;
}

std::string task_runner_state_name(automation::TaskRunnerState state) {
    switch (state) {
        case automation::TaskRunnerState::Stopped:
            return "stopped";
        case automation::TaskRunnerState::Starting:
            return "starting";
        case automation::TaskRunnerState::Idle:
            return "idle";
        case automation::TaskRunnerState::Busy:
            return "busy";
        case automation::TaskRunnerState::Stopping:
            return "stopping";
        case automation::TaskRunnerState::Faulted:
            return "faulted";
        default:
            return "stopped";
    }
}

Result<automation::TaskRunnerState> parse_task_runner_state(std::string_view name) {
    if (name == "stopped") return automation::TaskRunnerState::Stopped;
    if (name == "starting") return automation::TaskRunnerState::Starting;
    if (name == "idle") return automation::TaskRunnerState::Idle;
    if (name == "busy") return automation::TaskRunnerState::Busy;
    if (name == "stopping") return automation::TaskRunnerState::Stopping;
    if (name == "faulted") return automation::TaskRunnerState::Faulted;
    return Status::parse_error("unknown task runner state: " + std::string(name),
                               kMetadataDomain.data());
}

void write_runner_snapshot(JsonWriter& writer, const automation::TaskRunnerSnapshot& snapshot) {
    writer.begin_object();
    writer.write("state", task_runner_state_name(snapshot.state));
    writer.write("running", snapshot.running);
    writer.write("busy", snapshot.busy);
    writer.write("pending_count", static_cast<i64>(snapshot.pending_count));
    writer.write("completed_count", static_cast<i64>(snapshot.completed_count));
    writer.write("failed_count", static_cast<i64>(snapshot.failed_count));
    writer.write("active_task_name", snapshot.active_task_name);
    writer.write("last_error", snapshot.last_error);
    writer.write("last_transition_ms", snapshot.last_transition_ms);
    writer.end_object();
}

Result<automation::TaskRunnerSnapshot> parse_runner_snapshot(JsonReader& reader) {
    automation::TaskRunnerSnapshot snapshot;

    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("runner_snapshot expected key", kMetadataDomain.data());
        }

        const std::string key(reader.string_value());
        if (key == "state") {
            auto value = read_string(reader, "state must be a string");
            if (!value.ok()) return value.error();
            auto parsed = parse_task_runner_state(value.value());
            if (!parsed.ok()) return parsed.error();
            snapshot.state = parsed.value();
        } else if (key == "running") {
            auto value = read_bool(reader, "running must be a bool");
            if (!value.ok()) return value.error();
            snapshot.running = value.value();
        } else if (key == "busy") {
            auto value = read_bool(reader, "busy must be a bool");
            if (!value.ok()) return value.error();
            snapshot.busy = value.value();
        } else if (key == "pending_count") {
            auto value = read_i64(reader, "pending_count must be a number");
            if (!value.ok()) return value.error();
            snapshot.pending_count = static_cast<i32>(value.value());
        } else if (key == "completed_count") {
            auto value = read_i64(reader, "completed_count must be a number");
            if (!value.ok()) return value.error();
            snapshot.completed_count = static_cast<i32>(value.value());
        } else if (key == "failed_count") {
            auto value = read_i64(reader, "failed_count must be a number");
            if (!value.ok()) return value.error();
            snapshot.failed_count = static_cast<i32>(value.value());
        } else if (key == "active_task_name") {
            auto value = read_string(reader, "active_task_name must be a string");
            if (!value.ok()) return value.error();
            snapshot.active_task_name = std::move(value.value());
        } else if (key == "last_error") {
            auto value = read_string(reader, "last_error must be a string");
            if (!value.ok()) return value.error();
            snapshot.last_error = std::move(value.value());
        } else if (key == "last_transition_ms") {
            auto value = read_i64(reader, "last_transition_ms must be a number");
            if (!value.ok()) return value.error();
            snapshot.last_transition_ms = value.value();
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }

    return snapshot;
}

std::string sanitize_filename(std::string_view value) {
    std::string out;
    out.reserve(value.size());
    bool previous_separator = false;
    for (const char ch : value) {
        if (std::isalnum(static_cast<unsigned char>(ch))) {
            out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
            previous_separator = false;
        } else if (!previous_separator) {
            out.push_back('_');
            previous_separator = true;
        }
    }

    while (!out.empty() && out.front() == '_') {
        out.erase(out.begin());
    }
    while (!out.empty() && out.back() == '_') {
        out.pop_back();
    }
    return out;
}

std::string effective_workspace_key(const std::shared_ptr<Workbench>& workbench,
                                    const WorkbenchControlPlaneOptions& options) {
    if (!workspace_key_uses_default(options.session_options.workspace_key)) {
        return options.session_options.workspace_key;
    }
    if (workbench && !workspace_key_uses_default(workbench->options().workspace_key)) {
        return workbench->options().workspace_key;
    }
    if (!workspace_key_uses_default(options.workbench_options.workspace_key)) {
        return options.workbench_options.workspace_key;
    }
    return "default";
}

std::string automation_task_display_name(const WorkbenchTaskStateInfo& task) {
    if (!task.name.empty()) {
        return task.name;
    }
    if (!task.batch_key.empty()) {
        return task.batch_key;
    }
    return "Workbench Task";
}

std::string automation_task_thread_key(const WorkbenchTaskStateInfo& task) {
    std::string token = sanitize_filename(task.batch_key.empty() ? task.name : task.batch_key);
    if (token.empty()) {
        token = "task";
    }
    return "automation." + token + "." + task.id.to_string();
}

std::string automation_task_summary(const WorkbenchTaskStateInfo& task) {
    const auto display_name = automation_task_display_name(task);
    switch (task.state) {
        case WorkbenchTaskState::Queued:
            return "Queued automation task " + display_name;
        case WorkbenchTaskState::Running:
            return "Started automation task " + display_name;
        case WorkbenchTaskState::Completed:
            return "Completed automation task " + display_name;
        case WorkbenchTaskState::Failed:
            return "Failed automation task " + display_name;
        case WorkbenchTaskState::Cancelled:
            return "Cancelled automation task " + display_name;
        default:
            return "Updated automation task " + display_name;
    }
}

std::string automation_task_detail(const WorkbenchTaskStateInfo& task) {
    std::string detail;
    if (!task.batch_key.empty()) {
        detail += "batch_key=" + task.batch_key;
    }
    if (!task.detail.empty()) {
        if (!detail.empty()) {
            detail += "; ";
        }
        detail += task.detail;
    }
    if (!task.last_error.empty()) {
        if (!detail.empty()) {
            detail += "; ";
        }
        detail += "last_error=" + task.last_error;
    }
    return detail;
}

std::string automation_task_collaboration_fingerprint(const WorkbenchTaskStateInfo& task) {
    std::string fingerprint = automation_task_thread_key(task);
    fingerprint += '\n';
    fingerprint += automation_task_summary(task);
    fingerprint += '\n';
    fingerprint += automation_task_detail(task);
    return fingerprint;
}

WorkbenchCollaborationOptions make_collaboration_options(
    const std::shared_ptr<Workbench>& workbench,
    const WorkbenchControlPlaneOptions& options) {
    WorkbenchCollaborationOptions collaboration_options;
    collaboration_options.workspace_key = effective_workspace_key(workbench, options);
    collaboration_options.mirror_state_to_metadata = options.mirror_state_to_metadata;
    collaboration_options.mirror_state_to_lifecycle = options.mirror_state_to_lifecycle;
    return collaboration_options;
}

std::vector<WorkbenchManifest> sorted_manifests_copy(
    const std::unordered_map<StableId, WorkbenchManifest, StableIdHash>& manifests) {
    std::vector<WorkbenchManifest> out;
    out.reserve(manifests.size());
    for (const auto& [id, manifest] : manifests) {
        (void)id;
        out.push_back(manifest);
    }
    std::sort(out.begin(), out.end(), [](const auto& lhs, const auto& rhs) {
        if (lhs.manifest_key != rhs.manifest_key) {
            return lhs.manifest_key < rhs.manifest_key;
        }
        return lhs.manifest_id < rhs.manifest_id;
    });
    return out;
}

std::optional<WorkbenchManifestDeployment> latest_deployment_for_manifest_key(
    const WorkbenchManifestController& controller,
    std::string_view manifest_key) {
    const auto deployments = controller.deployments();
    for (auto it = deployments.rbegin(); it != deployments.rend(); ++it) {
        if (it->manifest_key == manifest_key) {
            return *it;
        }
    }
    return std::nullopt;
}

void sync_manifest_runtime_state(const std::shared_ptr<Workbench>& workbench,
                                 const WorkbenchManifest& manifest,
                                 const WorkbenchManifestController* controller = nullptr) {
    if (!workbench || manifest.manifest_id.is_nil()) {
        return;
    }

    if (auto* registry = workbench->registry(); registry != nullptr) {
        registry->register_object(manifest.manifest_id, std::make_shared<WorkbenchManifest>(manifest));
    }

    auto* metadata_store = workbench->metadata_store();
    if (metadata_store == nullptr) {
        return;
    }

    const auto latest_deployment =
        controller == nullptr
            ? std::optional<WorkbenchManifestDeployment>{}
            : latest_deployment_for_manifest_key(*controller, manifest.manifest_key);
    const std::string latest_deployment_id =
        latest_deployment.has_value() ? latest_deployment->deployment_id.to_string() : std::string{};
    const std::string latest_deployment_manifest_id =
        latest_deployment.has_value() ? latest_deployment->manifest_id.to_string() : std::string{};
    const std::string latest_deployment_revision_id =
        latest_deployment.has_value() ? latest_deployment->revision_id.to_string() : std::string{};
    const std::string latest_deployment_manifest_key =
        latest_deployment.has_value() ? latest_deployment->manifest_key : std::string{};

    (void)metadata_store->set(manifest.manifest_id,
                              "ui.workbench.manifest.object_kind",
                              std::string("manifest"),
                              kMetadataDomain.data());
    (void)metadata_store->set(manifest.manifest_id,
                              "ui.workbench.manifest.manifest_key",
                              manifest.manifest_key,
                              kMetadataDomain.data());
    (void)metadata_store->set(manifest.manifest_id,
                              "ui.workbench.manifest.display_name",
                              manifest.display_name,
                              kMetadataDomain.data());
    (void)metadata_store->set(manifest.manifest_id,
                              "ui.workbench.manifest.actor",
                              manifest.actor,
                              kMetadataDomain.data());
    (void)metadata_store->set(manifest.manifest_id,
                              "ui.workbench.manifest.workspace_key",
                              manifest.workspace_key,
                              kMetadataDomain.data());
    (void)metadata_store->set(manifest.manifest_id,
                              "ui.workbench.manifest.plugin_key",
                              manifest.plugin_key,
                              kMetadataDomain.data());
    (void)metadata_store->set(manifest.manifest_id,
                              "ui.workbench.manifest.schema_version",
                              manifest.schema_version.to_string(),
                              kMetadataDomain.data());
    (void)metadata_store->set(manifest.manifest_id,
                              "ui.workbench.manifest.version",
                              manifest.manifest_version.to_string(),
                              kMetadataDomain.data());
    (void)metadata_store->set(manifest.manifest_id,
                              "ui.workbench.manifest.workflow_kind",
                              static_cast<i64>(manifest.workflow_kind),
                              kMetadataDomain.data());
    (void)metadata_store->set(manifest.manifest_id,
                              "ui.workbench.manifest.non_destructive",
                              manifest.policy.non_destructive,
                              kMetadataDomain.data());
    (void)metadata_store->set(manifest.manifest_id,
                              "ui.workbench.manifest.auto_run_diagnostics",
                              manifest.policy.auto_run_diagnostics,
                              kMetadataDomain.data());
    (void)metadata_store->set(manifest.manifest_id,
                              "ui.workbench.manifest.auto_apply_recovery",
                              manifest.policy.auto_apply_recovery,
                              kMetadataDomain.data());
    (void)metadata_store->set(manifest.manifest_id,
                              "ui.workbench.manifest.capture_governance_bundle",
                              manifest.policy.capture_governance_bundle,
                              kMetadataDomain.data());
    (void)metadata_store->set(manifest.manifest_id,
                              "ui.workbench.manifest.persist_governance_bundle",
                              manifest.policy.persist_governance_bundle,
                              kMetadataDomain.data());
    (void)metadata_store->set(manifest.manifest_id,
                              "ui.workbench.manifest.surface_count",
                              static_cast<i64>(manifest.surfaces.size()),
                              kMetadataDomain.data());
    (void)metadata_store->set(manifest.manifest_id,
                              "ui.workbench.manifest.batch_count",
                              static_cast<i64>(manifest.batches.size()),
                              kMetadataDomain.data());
    (void)metadata_store->set(manifest.manifest_id,
                              "ui.workbench.manifest.tag_count",
                              static_cast<i64>(manifest.tags.size()),
                              kMetadataDomain.data());
    (void)metadata_store->set(manifest.manifest_id,
                              "ui.workbench.manifest.latest_deployment_id",
                              latest_deployment_id,
                              kMetadataDomain.data());
    (void)metadata_store->set(manifest.manifest_id,
                              "ui.workbench.manifest.latest_deployment_manifest_id",
                              latest_deployment_manifest_id,
                              kMetadataDomain.data());
    (void)metadata_store->set(manifest.manifest_id,
                              "ui.workbench.manifest.latest_deployment_revision_id",
                              latest_deployment_revision_id,
                              kMetadataDomain.data());
    (void)metadata_store->set(manifest.manifest_id,
                              "ui.workbench.manifest.latest_deployment_manifest_key",
                              latest_deployment_manifest_key,
                              kMetadataDomain.data());
}

void remove_manifest_runtime_state(const std::shared_ptr<Workbench>& workbench,
                                   const StableId& manifest_id) {
    if (!workbench || manifest_id.is_nil()) {
        return;
    }

    if (auto* registry = workbench->registry(); registry != nullptr) {
        registry->unregister(manifest_id);
    }

    if (auto* metadata_store = workbench->metadata_store(); metadata_store != nullptr) {
        (void)metadata_store->remove_all(manifest_id);
    }
}

struct PreparedDeliveryHandoff {
    WorkbenchCollaborationSnapshot bundle_snapshot;
    WorkbenchCollaborationSnapshot live_delta;
};

static StableId latest_bundle_revision_id(const WorkbenchDeliveryBundle& bundle) {
    if (bundle.deployment.has_value() && !bundle.deployment->revision_id.is_nil()) {
        return bundle.deployment->revision_id;
    }

    const auto it =
        std::max_element(bundle.revisions.begin(),
                         bundle.revisions.end(),
                         [](const WorkbenchGovernanceRevision& lhs,
                            const WorkbenchGovernanceRevision& rhs) {
                             return lhs.revision < rhs.revision;
                         });
    return it == bundle.revisions.end() ? StableId{} : it->revision_id;
}

template <typename CollaborationRecord>
void remap_bundle_related_collaboration_ids(CollaborationRecord& record,
                                            const StableId& bundle_id,
                                            const StableId& old_manifest_id,
                                            const StableId& new_manifest_id,
                                            const StableId& old_deployment_id,
                                            const StableId& new_deployment_id,
                                            const StableId& old_revision_id,
                                            const StableId& new_revision_id) {
    const bool bundle_match = !bundle_id.is_nil() && record.bundle_id == bundle_id;

    if (!new_manifest_id.is_nil() &&
        ((!old_manifest_id.is_nil() && record.manifest_id == old_manifest_id) ||
         (bundle_match && record.manifest_id.is_nil()))) {
        record.manifest_id = new_manifest_id;
    }

    if (!new_deployment_id.is_nil() &&
        ((!old_deployment_id.is_nil() && record.deployment_id == old_deployment_id) ||
         (bundle_match && record.deployment_id.is_nil()))) {
        record.deployment_id = new_deployment_id;
    }

    if (!new_revision_id.is_nil() &&
        ((!old_revision_id.is_nil() && record.revision_id == old_revision_id) ||
         (bundle_match && record.revision_id.is_nil()))) {
        record.revision_id = new_revision_id;
    }
}

void remap_bundle_collaboration_snapshot(WorkbenchCollaborationSnapshot& snapshot,
                                         const WorkbenchDeliveryBundle& original_bundle,
                                         const WorkbenchDeliveryBundle& resolved_bundle) {
    const StableId old_manifest_id =
        original_bundle.manifest.has_value() ? original_bundle.manifest->manifest_id : StableId{};
    const StableId new_manifest_id =
        resolved_bundle.manifest.has_value() ? resolved_bundle.manifest->manifest_id : StableId{};
    const StableId old_deployment_id =
        original_bundle.deployment.has_value() ? original_bundle.deployment->deployment_id : StableId{};
    const StableId new_deployment_id =
        resolved_bundle.deployment.has_value() ? resolved_bundle.deployment->deployment_id : StableId{};
    const StableId old_revision_id = latest_bundle_revision_id(original_bundle);
    const StableId new_revision_id = latest_bundle_revision_id(resolved_bundle);

    for (auto& thread : snapshot.threads) {
        remap_bundle_related_collaboration_ids(thread,
                                              original_bundle.bundle_id,
                                              old_manifest_id,
                                              new_manifest_id,
                                              old_deployment_id,
                                              new_deployment_id,
                                              old_revision_id,
                                              new_revision_id);
    }

    for (auto& entry : snapshot.entries) {
        remap_bundle_related_collaboration_ids(entry,
                                              original_bundle.bundle_id,
                                              old_manifest_id,
                                              new_manifest_id,
                                              old_deployment_id,
                                              new_deployment_id,
                                              old_revision_id,
                                              new_revision_id);
    }
}

int collaboration_thread_identity_match_rank(const WorkbenchCollaborationThread& existing,
                                             const WorkbenchCollaborationThread& incoming) {
    if (!existing.thread_id.is_nil() &&
        !incoming.thread_id.is_nil() &&
        existing.thread_id == incoming.thread_id) {
        return 5;
    }
    if (!existing.bundle_id.is_nil() &&
        !incoming.bundle_id.is_nil() &&
        existing.bundle_id == incoming.bundle_id) {
        return 4;
    }
    if (!existing.deployment_id.is_nil() &&
        !incoming.deployment_id.is_nil() &&
        existing.deployment_id == incoming.deployment_id) {
        return 3;
    }
    if (!existing.delivery_path.empty() &&
        !incoming.delivery_path.empty() &&
        existing.delivery_path == incoming.delivery_path) {
        return 2;
    }
    return !existing.manifest_id.is_nil() &&
           !incoming.manifest_id.is_nil() &&
           !existing.revision_id.is_nil() &&
           !incoming.revision_id.is_nil() &&
           existing.manifest_id == incoming.manifest_id &&
           existing.revision_id == incoming.revision_id
        ? 1
        : 0;
}

bool collaboration_thread_has_delivery_identity(const WorkbenchCollaborationThread& thread) {
    return !thread.bundle_id.is_nil() || !thread.delivery_path.empty();
}

std::optional<WorkbenchCollaborationThread> best_matching_collaboration_thread(
    const WorkbenchCollaborationController& collaboration,
    const WorkbenchCollaborationThread& incoming) {
    std::optional<WorkbenchCollaborationThread> best_match;
    int best_rank = 0;
    const bool incoming_has_delivery_identity =
        collaboration_thread_has_delivery_identity(incoming);
    for (const auto& existing : collaboration.threads()) {
        if (collaboration_thread_has_delivery_identity(existing) !=
            incoming_has_delivery_identity) {
            continue;
        }
        const int rank = collaboration_thread_identity_match_rank(existing, incoming);
        if (rank < best_rank) {
            continue;
        }
        if (rank == best_rank &&
            best_match.has_value() &&
            best_match->thread_key == incoming.thread_key) {
            continue;
        }
        if (rank > best_rank ||
            (rank == best_rank && existing.thread_key == incoming.thread_key)) {
            best_match = existing;
            best_rank = rank;
        }
    }
    return best_rank > 0 ? best_match : std::nullopt;
}

void remap_snapshot_thread_entries(WorkbenchCollaborationSnapshot& snapshot,
                                   const StableId& original_thread_id,
                                   const StableId& remapped_thread_id) {
    if (original_thread_id == remapped_thread_id) {
        return;
    }
    for (auto& entry : snapshot.entries) {
        if (entry.thread_id == original_thread_id) {
            entry.thread_id = remapped_thread_id;
        }
    }
}

void coalesce_duplicate_snapshot_threads(WorkbenchCollaborationSnapshot& snapshot) {
    std::unordered_map<StableId, std::size_t, StableIdHash> thread_ids;
    std::unordered_map<std::string, std::size_t> thread_keys;
    std::vector<WorkbenchCollaborationThread> deduped_threads;
    deduped_threads.reserve(snapshot.threads.size());

    for (const auto& thread : snapshot.threads) {
        std::optional<std::size_t> canonical_index;

        if (const auto id_it = thread_ids.find(thread.thread_id); id_it != thread_ids.end()) {
            canonical_index = id_it->second;
        }
        if (!canonical_index.has_value() && !thread.thread_key.empty()) {
            if (const auto key_it = thread_keys.find(thread.thread_key); key_it != thread_keys.end()) {
                canonical_index = key_it->second;
            }
        }

        if (!canonical_index.has_value()) {
            const auto index = deduped_threads.size();
            deduped_threads.push_back(thread);
            thread_ids.emplace(thread.thread_id, index);
            if (!thread.thread_key.empty()) {
                thread_keys.emplace(thread.thread_key, index);
            }
            continue;
        }

        auto& canonical = deduped_threads[canonical_index.value()];
        remap_snapshot_thread_entries(snapshot, thread.thread_id, canonical.thread_id);

        if (canonical.thread_key.empty() && !thread.thread_key.empty()) {
            canonical.thread_key = thread.thread_key;
            thread_keys[canonical.thread_key] = canonical_index.value();
        }
        if (canonical.title.empty() && !thread.title.empty()) {
            canonical.title = thread.title;
        }
        canonical.updated_at_ms = std::max(canonical.updated_at_ms, thread.updated_at_ms);
        canonical.last_activity_ms =
            std::max(canonical.last_activity_ms, thread.last_activity_ms);
        if (canonical.latest_summary.empty() && !thread.latest_summary.empty()) {
            canonical.latest_summary = thread.latest_summary;
        }
    }

    snapshot.threads = std::move(deduped_threads);
}

std::string imported_collaboration_thread_suffix(const WorkbenchCollaborationThread& thread) {
    if (!thread.bundle_id.is_nil()) {
        return thread.bundle_id.to_string();
    }
    if (!thread.deployment_id.is_nil()) {
        return thread.deployment_id.to_string();
    }
    if (!thread.thread_id.is_nil()) {
        return thread.thread_id.to_string();
    }
    if (!thread.delivery_path.empty()) {
        auto token = sanitize_filename(thread.delivery_path);
        if (!token.empty()) {
            return token;
        }
    }
    return "snapshot";
}

void disambiguate_bundle_collaboration_snapshot(
    const WorkbenchCollaborationController& collaboration,
    WorkbenchCollaborationSnapshot& snapshot) {
    std::unordered_set<std::string> used_keys;
    for (const auto& existing : collaboration.threads()) {
        if (!existing.thread_key.empty()) {
            used_keys.insert(existing.thread_key);
        }
    }

    for (auto& thread : snapshot.threads) {
        const StableId original_thread_id = thread.thread_id;
        if (const auto best_match = best_matching_collaboration_thread(collaboration, thread);
            best_match.has_value()) {
            thread.thread_id = best_match->thread_id;
            thread.thread_key = best_match->thread_key;
            remap_snapshot_thread_entries(snapshot, original_thread_id, thread.thread_id);
            used_keys.insert(thread.thread_key);
            continue;
        }

        if (thread.thread_key.empty()) {
            continue;
        }

        const auto existing = collaboration.thread_by_key(thread.thread_key);
        if (!existing.has_value()) {
            used_keys.insert(thread.thread_key);
            continue;
        }

        const std::string base_key = thread.thread_key;
        const std::string suffix = imported_collaboration_thread_suffix(thread);
        std::string candidate = base_key + ".imported." + suffix;
        i64 ordinal = 2;
        while (used_keys.find(candidate) != used_keys.end() ||
               collaboration.thread_by_key(candidate).has_value()) {
            candidate = base_key + ".imported." + suffix + "." + std::to_string(ordinal++);
        }

        thread.thread_key = std::move(candidate);
        used_keys.insert(thread.thread_key);
    }

    coalesce_duplicate_snapshot_threads(snapshot);
}

static WorkbenchDeliveryHandoffRecord make_saved_bundle_handoff_record(
    const WorkbenchDeliveryBundle& bundle,
    std::string_view saved_path) {
    WorkbenchDeliveryHandoffRecord record;
    record.title = bundle.label.empty() ? "Workbench Delivery Review" : std::string(bundle.label);
    record.actor = bundle.deployment.has_value() && !bundle.deployment->actor.empty()
        ? bundle.deployment->actor
        : bundle.manifest.has_value() && !bundle.manifest->actor.empty()
            ? bundle.manifest->actor
            : "system";
    record.manifest_key = bundle.deployment.has_value() && !bundle.deployment->manifest_key.empty()
        ? bundle.deployment->manifest_key
        : bundle.manifest.has_value() ? bundle.manifest->manifest_key : std::string{};
    record.bundle_label = record.title;
    record.delivery_path = std::string(saved_path);
    record.manifest_id = bundle.deployment.has_value() && !bundle.deployment->manifest_id.is_nil()
        ? bundle.deployment->manifest_id
        : bundle.manifest.has_value() ? bundle.manifest->manifest_id : StableId{};
    record.deployment_id =
        bundle.deployment.has_value() ? bundle.deployment->deployment_id : StableId{};
    record.bundle_id = bundle.bundle_id;
    record.revision_id = latest_bundle_revision_id(bundle);
    record.tags = {"delivery", "handoff"};
    record.summary = "Saved delivery bundle is ready for review";
    record.detail = "Saved workbench delivery package to " + std::string(saved_path);
    return record;
}

static Result<PreparedDeliveryHandoff> prepare_saved_bundle_handoff(
    const WorkbenchDeliveryBundle& bundle,
    std::string_view saved_path) {
    WorkbenchCollaborationOptions options;
    options.workspace_key =
        workspace_key_uses_default(bundle.workspace_key) ? "default" : bundle.workspace_key;
    options.mirror_state_to_metadata = false;
    options.mirror_state_to_lifecycle = false;

    WorkbenchCollaborationController controller(options);

    WorkbenchCollaborationSnapshot base_snapshot;
    if (bundle.collaboration.has_value()) {
        base_snapshot = bundle.collaboration.value();
    } else {
        base_snapshot.snapshot_id = StableId::generate();
        base_snapshot.workspace_key = options.workspace_key;
        base_snapshot.exported_at_ms = control_plane_now_ms();
    }

    if (!base_snapshot.threads.empty() || !base_snapshot.entries.empty()) {
        HOLA_TRY(controller.import_snapshot(base_snapshot));
    }

    std::unordered_set<StableId, StableIdHash> base_entry_ids;
    base_entry_ids.reserve(base_snapshot.entries.size());
    for (const auto& entry : base_snapshot.entries) {
        base_entry_ids.insert(entry.entry_id);
    }

    auto thread_id =
        controller.record_delivery_handoff(make_saved_bundle_handoff_record(bundle, saved_path));
    if (!thread_id.ok()) {
        return thread_id.error();
    }

    const auto thread = controller.thread(thread_id.value());
    if (!thread.has_value()) {
        return Status::internal("delivery handoff thread missing after recording",
                                kMetadataDomain.data());
    }

    const auto thread_entries = controller.entries_for_thread(thread_id.value());
    auto entry_it = std::find_if(thread_entries.rbegin(),
                                 thread_entries.rend(),
                                 [&](const WorkbenchCollaborationEntry& entry) {
                                     return base_entry_ids.find(entry.entry_id) == base_entry_ids.end() &&
                                            entry.kind == WorkbenchCollaborationEntryKind::Handoff;
                                 });
    if (entry_it == thread_entries.rend()) {
        return Status::internal("delivery handoff entry missing after recording",
                                kMetadataDomain.data());
    }

    PreparedDeliveryHandoff prepared;
    prepared.bundle_snapshot = controller.snapshot();
    prepared.live_delta.snapshot_id = StableId::generate();
    prepared.live_delta.workspace_key = prepared.bundle_snapshot.workspace_key;
    prepared.live_delta.exported_at_ms = control_plane_now_ms();
    prepared.live_delta.threads.push_back(thread.value());
    prepared.live_delta.entries.push_back(*entry_it);
    return prepared;
}

std::string manifest_version_label(std::string_view manifest_key,
                                   const SemanticVersion& version) {
    return std::string(manifest_key) + "@" + version.to_string();
}

Status validate_manifest_version_floor(
    std::string_view manifest_key,
    const SemanticVersion& manifest_version,
    const std::optional<WorkbenchManifestDeployment>& previous_deployment) {
    if (!previous_deployment.has_value()) {
        return {};
    }
    if (manifest_version < previous_deployment->manifest_version) {
        return Status::failed_precondition(
            "manifest_version cannot move backwards for " + std::string(manifest_key) +
                ": incoming " + manifest_version.to_string() +
                " is older than latest deployed " +
                previous_deployment->manifest_version.to_string(),
            kMetadataDomain.data());
    }
    return {};
}

Status reject_manifest_version_regression(const std::shared_ptr<Workbench>& workbench,
                                          const StableId& workbench_id,
                                          std::string_view manifest_key,
                                          const SemanticVersion& manifest_version,
                                          const WorkbenchManifestController& controller) {
    const auto previous_deployment = latest_deployment_for_manifest_key(controller, manifest_key);
    const auto version_status = validate_manifest_version_floor(manifest_key,
                                                                manifest_version,
                                                                previous_deployment);
    if (version_status.ok()) {
        return {};
    }

    if (workbench) {
        workbench->record_audit(WorkbenchAuditSeverity::Warning,
                                WorkbenchObjectKind::Workbench,
                                workbench_id,
                                "manifest",
                                "reject_version_regression",
                                "Rejected workbench manifest " +
                                    manifest_version_label(manifest_key, manifest_version) +
                                    " because latest deployed version is " +
                                    previous_deployment->manifest_version.to_string());
    }
    return version_status;
}

} // namespace

Status validate_workbench_delivery_bundle(const WorkbenchDeliveryBundle& bundle) {
    if (bundle.bundle_id.is_nil()) {
        return Status::invalid_argument("delivery bundle id cannot be nil", kMetadataDomain.data());
    }
    if (bundle.workspace_key.empty()) {
        return Status::invalid_argument("delivery bundle workspace_key cannot be empty",
                                        kMetadataDomain.data());
    }
    if (bundle.governance.snapshot.snapshot_id.is_nil()) {
        return Status::invalid_argument("delivery bundle snapshot id cannot be nil",
                                        kMetadataDomain.data());
    }
    if (bundle.governance.snapshot.workspace_key.empty()) {
        return Status::invalid_argument("delivery bundle governance workspace_key cannot be empty",
                                        kMetadataDomain.data());
    }
    if (bundle.workspace_key != bundle.governance.snapshot.workspace_key) {
        return Status::invalid_argument("delivery bundle workspace_key must match governance snapshot",
                                        kMetadataDomain.data());
    }
    const auto workspace_consistency = validate_delivery_bundle_workspace_consistency(bundle);
    if (!workspace_consistency.ok()) {
        return workspace_consistency;
    }
    if (bundle.active_scene.has_value()) {
        if (bundle.active_scene->scene_key.empty()) {
            return Status::invalid_argument("delivery bundle active_scene.scene_key cannot be empty",
                                            kMetadataDomain.data());
        }
        if (!workspace_key_uses_default(bundle.active_scene->workspace_key) &&
            bundle.active_scene->workspace_key != bundle.workspace_key) {
            return Status::failed_precondition(
                "delivery bundle active_scene.workspace_key must match delivery bundle workspace",
                kMetadataDomain.data());
        }
    }
    if (bundle.manifest.has_value()) {
        const auto manifest_status = validate_workbench_manifest(bundle.manifest.value());
        if (!manifest_status.ok()) {
            return manifest_status.error().with_context("delivery_bundle.manifest");
        }
        if (!workspace_key_uses_default(bundle.manifest->workspace_key) &&
            bundle.manifest->workspace_key != bundle.workspace_key) {
            return Status::invalid_argument("manifest workspace_key must match delivery bundle",
                                            kMetadataDomain.data());
        }
    }
    if (bundle.deployment.has_value()) {
        if (!workspace_key_uses_default(bundle.deployment->workspace_key) &&
            bundle.deployment->workspace_key != bundle.workspace_key) {
            return Status::invalid_argument("deployment workspace_key must match delivery bundle",
                                            kMetadataDomain.data());
        }
    }
    if (bundle.collaboration.has_value()) {
        const auto collaboration_status =
            validate_workbench_collaboration_snapshot(bundle.collaboration.value());
        if (!collaboration_status.ok()) {
            return collaboration_status.error().with_context("delivery_bundle.collaboration");
        }
        if (!workspace_key_uses_default(bundle.collaboration->workspace_key) &&
            bundle.collaboration->workspace_key != bundle.workspace_key) {
            return Status::invalid_argument("collaboration workspace_key must match delivery bundle",
                                            kMetadataDomain.data());
        }
    }
    return {};
}

Result<std::string> serialize_workbench_delivery_bundle(const Workbench& workbench,
                                                        const WorkbenchDeliveryBundle& bundle) {
    const auto validation = validate_workbench_delivery_bundle(bundle);
    if (!validation.ok()) {
        return validation;
    }

    auto governance_json = serialize_workbench_governance_bundle(workbench, bundle.governance);
    if (!governance_json.ok()) {
        return governance_json.error();
    }

    std::optional<std::string> manifest_json;
    if (bundle.manifest.has_value()) {
        auto serialized_manifest = serialize_workbench_manifest(bundle.manifest.value());
        if (!serialized_manifest.ok()) {
            return serialized_manifest.error();
        }
        manifest_json = std::move(serialized_manifest.value());
    }

    std::optional<std::string> collaboration_json;
    if (bundle.collaboration.has_value()) {
        auto serialized_collaboration =
            serialize_workbench_collaboration_snapshot(bundle.collaboration.value());
        if (!serialized_collaboration.ok()) {
            return serialized_collaboration.error();
        }
        collaboration_json = std::move(serialized_collaboration.value());
    }

    JsonWriter writer;
    writer.begin_object();
    writer.write("bundle_id", bundle.bundle_id.to_string());
    writer.write("label", bundle.label);
    writer.write("workspace_key", bundle.workspace_key);
    writer.write("exported_at_ms", bundle.exported_at_ms);
    writer.write("layout_revision", bundle.layout_revision);
    writer.write("schema_version", bundle.schema_version.to_string());
    writer.write("governance_json", governance_json.value());
    writer.write("result_card_json", bundle.result_card.to_json());

    writer.key("active_scene");
    if (bundle.active_scene.has_value()) {
        write_active_scene_state(writer, bundle.active_scene.value());
    } else {
        writer.value_null();
    }

    writer.key("bindings");
    writer.begin_array();
    for (const auto& binding : bundle.bindings) {
        write_binding(writer, binding);
    }
    writer.end_array();

    writer.key("revisions");
    writer.begin_array();
    for (const auto& revision : bundle.revisions) {
        write_revision(writer, revision);
    }
    writer.end_array();

    writer.key("bridge_contracts");
    writer.begin_array();
    for (const auto& contract : bundle.bridge_contracts) {
        auto serialized_contract = serialize_workbench_bridge_contract(contract);
        if (!serialized_contract.ok()) {
            return serialized_contract.error();
        }
        writer.value_string(serialized_contract.value());
    }
    writer.end_array();

    if (manifest_json.has_value()) {
        writer.write("manifest_json", manifest_json.value());
    } else {
        writer.write_null("manifest_json");
    }

    writer.key("deployment");
    if (bundle.deployment.has_value()) {
        write_deployment(writer, bundle.deployment.value());
    } else {
        writer.value_null();
    }

    if (collaboration_json.has_value()) {
        writer.write("collaboration_json", collaboration_json.value());
    } else {
        writer.write_null("collaboration_json");
    }

    writer.key("runner_snapshot");
    write_runner_snapshot(writer, bundle.runner_snapshot);
    writer.end_object();
    return writer.to_string();
}

Result<WorkbenchDeliveryBundle> deserialize_workbench_delivery_bundle(const Workbench& workbench,
                                                                      std::string_view json) {
    JsonReader reader(json);
    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error("delivery bundle JSON must start with an object",
                                   kMetadataDomain.data());
    }

    WorkbenchDeliveryBundle bundle;
    bundle.exported_at_ms = control_plane_now_ms();

    bool has_governance = false;
    bool has_result_card = false;

    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("delivery bundle expected key", kMetadataDomain.data());
        }

        const std::string key(reader.string_value());
        if (key == "bundle_id") {
            auto value = read_string(reader, "bundle_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), bundle.bundle_id, kMetadataDomain));
        } else if (key == "label") {
            auto value = read_string(reader, "label must be a string");
            if (!value.ok()) return value.error();
            bundle.label = std::move(value.value());
        } else if (key == "workspace_key") {
            auto value = read_string(reader, "workspace_key must be a string");
            if (!value.ok()) return value.error();
            bundle.workspace_key = std::move(value.value());
        } else if (key == "exported_at_ms") {
            auto value = read_i64(reader, "exported_at_ms must be a number");
            if (!value.ok()) return value.error();
            bundle.exported_at_ms = value.value();
        } else if (key == "layout_revision") {
            auto value = read_i64(reader, "layout_revision must be a number");
            if (!value.ok()) return value.error();
            bundle.layout_revision = value.value();
        } else if (key == "schema_version") {
            auto value = read_string(reader, "schema_version must be a string");
            if (!value.ok()) return value.error();
            auto version = SemanticVersion::parse(value.value(), kMetadataDomain.data());
            if (!version.ok()) return version.error();
            bundle.schema_version = version.value();
        } else if (key == "governance_json") {
            auto value = read_string(reader, "governance_json must be a string");
            if (!value.ok()) return value.error();
            auto governance = deserialize_workbench_governance_bundle(workbench, value.value());
            if (!governance.ok()) return governance.error();
            bundle.governance = std::move(governance.value());
            has_governance = true;
        } else if (key == "result_card_json") {
            auto value = read_string(reader, "result_card_json must be a string");
            if (!value.ok()) return value.error();
            bundle.result_card = vis::ResultCard::from_json(value.value());
            has_result_card = true;
        } else if (key == "active_scene") {
            const auto value_token = reader.next();
            if (value_token == Token::Null) {
                bundle.active_scene.reset();
            } else if (value_token == Token::ObjectBegin) {
                auto active_scene = parse_active_scene_state(reader);
                if (!active_scene.ok()) return active_scene.error();
                bundle.active_scene = std::move(active_scene.value());
            } else {
                return Status::parse_error("active_scene must be null or an object",
                                           kMetadataDomain.data());
            }
        } else if (key == "bindings") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("bindings must be an array", kMetadataDomain.data());
            }
            while (true) {
                const auto item = reader.next();
                if (item == Token::ArrayEnd) {
                    break;
                }
                if (item != Token::ObjectBegin) {
                    return Status::parse_error("binding entries must be objects",
                                               kMetadataDomain.data());
                }
                auto binding = parse_binding(reader);
                if (!binding.ok()) return binding.error();
                bundle.bindings.push_back(std::move(binding.value()));
            }
        } else if (key == "revisions") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("revisions must be an array", kMetadataDomain.data());
            }
            while (true) {
                const auto item = reader.next();
                if (item == Token::ArrayEnd) {
                    break;
                }
                if (item != Token::ObjectBegin) {
                    return Status::parse_error("revision entries must be objects",
                                               kMetadataDomain.data());
                }
                auto revision = parse_revision(reader);
                if (!revision.ok()) return revision.error();
                bundle.revisions.push_back(std::move(revision.value()));
            }
        } else if (key == "bridge_contracts") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("bridge_contracts must be an array",
                                           kMetadataDomain.data());
            }
            while (true) {
                const auto item = reader.next();
                if (item == Token::ArrayEnd) {
                    break;
                }
                if (item != Token::String) {
                    return Status::parse_error("bridge_contract entries must be strings",
                                               kMetadataDomain.data());
                }
                auto contract = deserialize_workbench_bridge_contract(reader.string_value());
                if (!contract.ok()) return contract.error();
                bundle.bridge_contracts.push_back(std::move(contract.value()));
            }
        } else if (key == "manifest_json") {
            const auto value_token = reader.next();
            if (value_token == Token::Null) {
                bundle.manifest.reset();
            } else if (value_token == Token::String) {
                auto manifest = deserialize_workbench_manifest(reader.string_value());
                if (!manifest.ok()) return manifest.error();
                bundle.manifest = std::move(manifest.value());
            } else {
                return Status::parse_error("manifest_json must be null or a string",
                                           kMetadataDomain.data());
            }
        } else if (key == "deployment") {
            const auto value_token = reader.next();
            if (value_token == Token::Null) {
                bundle.deployment.reset();
            } else if (value_token == Token::ObjectBegin) {
                auto deployment = parse_deployment(reader);
                if (!deployment.ok()) return deployment.error();
                bundle.deployment = std::move(deployment.value());
            } else {
                return Status::parse_error("deployment must be null or an object",
                                           kMetadataDomain.data());
            }
        } else if (key == "collaboration_json") {
            const auto value_token = reader.next();
            if (value_token == Token::Null) {
                bundle.collaboration.reset();
            } else if (value_token == Token::String) {
                auto collaboration =
                    deserialize_workbench_collaboration_snapshot(reader.string_value());
                if (!collaboration.ok()) return collaboration.error();
                bundle.collaboration = std::move(collaboration.value());
            } else {
                return Status::parse_error("collaboration_json must be null or a string",
                                           kMetadataDomain.data());
            }
        } else if (key == "runner_snapshot") {
            if (reader.next() != Token::ObjectBegin) {
                return Status::parse_error("runner_snapshot must be an object",
                                           kMetadataDomain.data());
            }
            auto runner_snapshot = parse_runner_snapshot(reader);
            if (!runner_snapshot.ok()) return runner_snapshot.error();
            bundle.runner_snapshot = std::move(runner_snapshot.value());
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }

    if (!has_governance) {
        return Status::parse_error("delivery bundle is missing governance_json",
                                   kMetadataDomain.data());
    }
    if (bundle.bundle_id.is_nil()) {
        bundle.bundle_id = StableId::generate();
    }
    if (bundle.label.empty()) {
        bundle.label = bundle.governance.label;
    }
    if (bundle.workspace_key.empty()) {
        bundle.workspace_key = bundle.governance.snapshot.workspace_key.empty()
            ? std::string("default")
            : bundle.governance.snapshot.workspace_key;
    }
    if (bundle.layout_revision <= 0) {
        bundle.layout_revision = bundle.governance.snapshot.revision;
    }
    if (!has_result_card || bundle.result_card.id.empty()) {
        bundle.result_card = make_workbench_result_card(bundle.governance);
    }

    const auto validation = validate_workbench_delivery_bundle(bundle);
    if (!validation.ok()) {
        return validation;
    }
    return bundle;
}

Result<media::ExchangePackage> build_workbench_delivery_package(const Workbench& workbench,
                                                                const WorkbenchDeliveryBundle& bundle) {
    const auto validation = validate_workbench_delivery_bundle(bundle);
    if (!validation.ok()) {
        return validation;
    }

    auto serialized_bundle = serialize_workbench_delivery_bundle(workbench, bundle);
    if (!serialized_bundle.ok()) {
        return serialized_bundle.error();
    }

    std::vector<u8> payload(serialized_bundle.value().begin(), serialized_bundle.value().end());
    media::ExchangePackage package;
    HOLA_TRY(package.add_asset(bundle.bundle_id, std::string(kBundleAssetName), std::move(payload)));
    package.set_metadata("kind", std::string(kPackageKind));
    package.set_metadata("bundle_asset_id", bundle.bundle_id.to_string());
    package.set_metadata("workspace_key", bundle.workspace_key);
    package.set_metadata("label", bundle.label);
    package.set_metadata("schema_version", bundle.schema_version.to_string());
    return package;
}

Result<WorkbenchDeliveryBundle> load_workbench_delivery_package(const Workbench& workbench,
                                                                const media::ExchangePackage& package) {
    if (const auto kind = package.get_metadata("kind");
        kind.has_value() && kind.value() != kPackageKind) {
        return Status::invalid_argument("exchange package is not a workbench delivery bundle",
                                        kMetadataDomain.data());
    }

    StableId asset_id;
    if (const auto asset_id_text = package.get_metadata("bundle_asset_id"); asset_id_text.has_value()) {
        HOLA_TRY(parse_stable_id(asset_id_text.value(), asset_id, kMetadataDomain));
    }

    Result<std::span<const u8>> asset = Status::not_found("bundle asset not found",
                                                          kMetadataDomain.data());
    if (!asset_id.is_nil()) {
        asset = package.get_asset(asset_id);
    }
    if (!asset.ok()) {
        const auto assets = package.list_assets();
        if (assets.empty()) {
            return Status::not_found("exchange package contains no assets", kMetadataDomain.data());
        }
        asset = package.get_asset(assets.front().first);
        if (!asset.ok()) {
            return asset.error();
        }
    }

    const auto bytes = asset.value();
    const std::string bundle_json(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    return deserialize_workbench_delivery_bundle(workbench, bundle_json);
}

WorkbenchControlPlane::WorkbenchControlPlane(std::shared_ptr<Workbench> workbench,
                                             WorkbenchControlPlaneOptions options)
    : workbench_(workbench ? std::move(workbench)
                           : std::make_shared<Workbench>(options.workbench_options))
    , options_(std::move(options))
    , session_(workbench_, options_.session_options)
    , manifest_controller_(&session_)
    , collaboration_(make_collaboration_options(workbench_, options_)) {
    options_.workbench_options = workbench_->options();
    options_.session_options = session_.options();
    collaboration_.set_anchor_object(workbench_->id());
    session_.attach_script_control_plane(this);

    manifest_applied_conn_ =
        manifest_controller_.on_manifest_applied.connect([this](const WorkbenchManifestDeployment& deployment) {
            {
                std::lock_guard lock(mutex_);
                mirror_metadata_locked(nullptr, &deployment, nullptr);
            }
            on_manifest_deployed.emit(deployment);
        });
    recovery_cycle_conn_ =
        session_.on_recovery_cycle_completed.connect([this](const WorkbenchRecoveryCycle& cycle) {
            {
                std::lock_guard lock(mutex_);
                mirror_metadata_locked();
            }
            on_recovery_cycle_completed.emit(cycle);
        });
    runner_state_conn_ =
        session_.task_runner().on_state_changed.connect([this](const automation::TaskRunnerSnapshot& snapshot) {
            {
                std::lock_guard lock(mutex_);
                mirror_metadata_locked();
            }
            on_runner_state_changed.emit(snapshot);
        });
    task_changed_conn_ =
        workbench_->on_task_changed.connect([this](const WorkbenchTaskStateInfo& task) {
            mirror_task_collaboration(task);
        });
    collaboration_thread_conn_ =
        collaboration_.on_thread_changed.connect([this](const WorkbenchCollaborationThread&) {
            std::lock_guard lock(mutex_);
            mirror_metadata_locked();
        });
    collaboration_entry_conn_ =
        collaboration_.on_entry_added.connect([this](const WorkbenchCollaborationEntry&) {
            std::lock_guard lock(mutex_);
            mirror_metadata_locked();
        });

    for (const auto& task : workbench_->tasks()) {
        mirror_task_collaboration(task);
    }

    std::lock_guard lock(mutex_);
    mirror_metadata_locked();
}

WorkbenchControlPlane::~WorkbenchControlPlane() {
    manifest_controller_.on_manifest_applied.disconnect(manifest_applied_conn_);
    session_.on_recovery_cycle_completed.disconnect(recovery_cycle_conn_);
    session_.task_runner().on_state_changed.disconnect(runner_state_conn_);
    workbench_->on_task_changed.disconnect(task_changed_conn_);
    collaboration_.on_thread_changed.disconnect(collaboration_thread_conn_);
    collaboration_.on_entry_added.disconnect(collaboration_entry_conn_);
}

const StableId& WorkbenchControlPlane::id() const {
    return id_;
}

const WorkbenchControlPlaneOptions& WorkbenchControlPlane::options() const {
    return options_;
}

std::shared_ptr<Workbench> WorkbenchControlPlane::workbench() const {
    return workbench_;
}

WorkbenchSession& WorkbenchControlPlane::session() {
    return session_;
}

const WorkbenchSession& WorkbenchControlPlane::session() const {
    return session_;
}

WorkbenchManifestController& WorkbenchControlPlane::manifest_controller() {
    return manifest_controller_;
}

const WorkbenchManifestController& WorkbenchControlPlane::manifest_controller() const {
    return manifest_controller_;
}

WorkbenchCollaborationController& WorkbenchControlPlane::collaboration() {
    return collaboration_;
}

const WorkbenchCollaborationController& WorkbenchControlPlane::collaboration() const {
    return collaboration_;
}

void WorkbenchControlPlane::attach_registry(ObjectRegistry* registry) {
    session_.attach_registry(registry);
    manifest_controller_.attach_session(&session_);
    collaboration_.attach_registry(registry);
    collaboration_.set_anchor_object(workbench_->id());

    std::lock_guard lock(mutex_);
    for (const auto& [manifest_id, manifest] : manifests_) {
        (void)manifest_id;
        sync_manifest_runtime_state(workbench_, manifest, &manifest_controller_);
    }
}

void WorkbenchControlPlane::attach_metadata_store(IMetadataStore* metadata_store) {
    session_.attach_metadata_store(metadata_store);
    manifest_controller_.attach_session(&session_);
    collaboration_.attach_metadata_store(metadata_store);
    std::lock_guard lock(mutex_);
    for (const auto& [manifest_id, manifest] : manifests_) {
        (void)manifest_id;
        sync_manifest_runtime_state(workbench_, manifest, &manifest_controller_);
    }
    mirror_metadata_locked();
}

void WorkbenchControlPlane::attach_undo_stack(UndoStack* undo_stack) {
    session_.attach_undo_stack(undo_stack);
}

void WorkbenchControlPlane::attach_lifecycle_kernel(core::LifecycleKernel* lifecycle) {
    session_.attach_lifecycle_kernel(lifecycle);
    collaboration_.attach_lifecycle_kernel(lifecycle);
    {
        std::lock_guard lock(mutex_);
        lifecycle_ = lifecycle;
        if (lifecycle_ != nullptr) {
            note_lifecycle_fact_locked("ui.workbench.control_plane.id", id_.to_string());
            note_lifecycle_fact_locked("ui.workbench.control_plane.workspace_key",
                                       options_.session_options.workspace_key);
        }
        mirror_metadata_locked();
    }
}

void WorkbenchControlPlane::attach_task_queue(automation::TaskQueue* queue) {
    session_.attach_task_queue(queue);
}

void WorkbenchControlPlane::register_script_api(automation::ScriptAPI& api) {
    session_.register_script_api(api);
}

Result<StableId> WorkbenchControlPlane::upsert_manifest(WorkbenchManifest manifest) {
    const auto validation = validate_workbench_manifest(manifest);
    if (!validation.ok()) {
        return validation;
    }

    if (manifest.actor.empty()) {
        manifest.actor = "system";
    }
    if (workspace_key_uses_default(manifest.workspace_key)) {
        manifest.workspace_key = options_.session_options.workspace_key;
    }
    if (manifest.workspace_key != options_.session_options.workspace_key) {
        return Status::failed_precondition("manifest workspace_key must match control plane session",
                                           kMetadataDomain.data());
    }
    const auto workspace_status = validate_manifest_workspace_consistency(manifest,
                                                                          manifest.workspace_key);
    if (!workspace_status.ok()) {
        return workspace_status;
    }

    const auto version_status = reject_manifest_version_regression(workbench_,
                                                                   workbench_ ? workbench_->id()
                                                                              : StableId{},
                                                                   manifest.manifest_key,
                                                                   manifest.manifest_version,
                                                                   manifest_controller_);
    if (!version_status.ok()) {
        return version_status;
    }

    WorkbenchManifest emitted;
    {
        std::lock_guard lock(mutex_);

        const auto existing_key = manifest_keys_.find(manifest.manifest_key);
        if (existing_key != manifest_keys_.end()) {
            const auto existing_it = manifests_.find(existing_key->second);
            if (existing_it != manifests_.end()) {
                manifest.manifest_id = existing_it->second.manifest_id;
            } else {
                manifest_keys_.erase(existing_key);
            }
        }

        if (manifest.manifest_id.is_nil()) {
            manifest.manifest_id = StableId::generate();
        }

        if (const auto id_it = manifests_.find(manifest.manifest_id); id_it != manifests_.end() &&
            id_it->second.manifest_key != manifest.manifest_key) {
            manifest_keys_.erase(id_it->second.manifest_key);
        }

        manifests_[manifest.manifest_id] = manifest;
        manifest_keys_[manifest.manifest_key] = manifest.manifest_id;
        emitted = manifest;
        sync_manifest_runtime_state(workbench_, emitted, &manifest_controller_);
        mirror_metadata_locked(&emitted, nullptr, nullptr);
    }

    if (workbench_) {
        workbench_->record_audit(WorkbenchAuditSeverity::Info,
                                 WorkbenchObjectKind::Workbench,
                                 workbench_->id(),
                                 "manifest",
                                 "upsert",
                                 "Upserted workbench manifest " + emitted.manifest_key);
    }
    on_manifest_changed.emit(emitted);
    return emitted.manifest_id;
}

Status WorkbenchControlPlane::remove_manifest(const StableId& manifest_id) {
    WorkbenchManifest removed;
    {
        std::lock_guard lock(mutex_);
        const auto it = manifests_.find(manifest_id);
        if (it == manifests_.end()) {
            return Status::not_found("manifest not found", kMetadataDomain.data());
        }
        removed = it->second;
        manifest_keys_.erase(removed.manifest_key);
        manifests_.erase(it);
        remove_manifest_runtime_state(workbench_, removed.manifest_id);
        mirror_metadata_locked();
    }

    if (workbench_) {
        workbench_->record_audit(WorkbenchAuditSeverity::Info,
                                 WorkbenchObjectKind::Workbench,
                                 workbench_->id(),
                                 "manifest",
                                 "remove",
                                 "Removed workbench manifest " + removed.manifest_key);
    }
    return {};
}

Status WorkbenchControlPlane::remove_manifest_by_key(std::string_view manifest_key) {
    StableId manifest_id;
    {
        std::lock_guard lock(mutex_);
        const auto key_it = manifest_keys_.find(std::string(manifest_key));
        if (key_it == manifest_keys_.end()) {
            return Status::not_found("manifest not found", kMetadataDomain.data());
        }
        manifest_id = key_it->second;
    }
    return remove_manifest(manifest_id);
}

std::optional<WorkbenchManifest> WorkbenchControlPlane::manifest(const StableId& manifest_id) const {
    std::lock_guard lock(mutex_);
    const auto it = manifests_.find(manifest_id);
    if (it == manifests_.end()) {
        return std::nullopt;
    }
    return it->second;
}

std::optional<WorkbenchManifest> WorkbenchControlPlane::manifest_by_key(std::string_view manifest_key) const {
    std::lock_guard lock(mutex_);
    const auto key_it = manifest_keys_.find(std::string(manifest_key));
    if (key_it == manifest_keys_.end()) {
        return std::nullopt;
    }
    const auto manifest_it = manifests_.find(key_it->second);
    if (manifest_it == manifests_.end()) {
        return std::nullopt;
    }
    return manifest_it->second;
}

std::vector<WorkbenchManifest> WorkbenchControlPlane::manifests() const {
    std::lock_guard lock(mutex_);
    return sorted_manifests_copy(manifests_);
}

Result<WorkbenchManifestDeployment> WorkbenchControlPlane::deploy_manifest(
    const WorkbenchManifest& manifest,
    std::string_view note,
    std::string_view governance_bundle_path) {
    auto manifest_id = upsert_manifest(manifest);
    if (!manifest_id.ok()) {
        return manifest_id.error();
    }

    auto stored_manifest = this->manifest(manifest_id.value());
    if (!stored_manifest.has_value()) {
        return Status::internal("manifest disappeared before deployment", kMetadataDomain.data());
    }

    auto deployment =
        manifest_controller_.apply_manifest(stored_manifest.value(), note, governance_bundle_path);
    if (!deployment.ok()) {
        return deployment.error();
    }

    {
        std::lock_guard lock(mutex_);
        mirror_metadata_locked(&stored_manifest.value(), &deployment.value(), nullptr);
    }
    return deployment.value();
}

Result<WorkbenchManifestDeployment> WorkbenchControlPlane::deploy_manifest_by_key(
    std::string_view manifest_key,
    std::string_view note,
    std::string_view governance_bundle_path) {
    auto stored_manifest = manifest_by_key(manifest_key);
    if (!stored_manifest.has_value()) {
        return Status::not_found("manifest not found", kMetadataDomain.data());
    }
    return deploy_manifest(stored_manifest.value(), note, governance_bundle_path);
}

Result<StableId> WorkbenchControlPlane::register_surface(const WorkbenchSurfaceDescriptor& descriptor) {
    return session_.register_surface(descriptor);
}

Status WorkbenchControlPlane::unregister_surface(const StableId& panel_id) {
    return session_.unregister_surface(panel_id);
}

Status WorkbenchControlPlane::unregister_surface_by_key(std::string_view panel_key) {
    return session_.unregister_surface_by_key(panel_key);
}

Result<StableId> WorkbenchControlPlane::enqueue_batch(const automation::BatchTemplate& tmpl,
                                                      WorkbenchBatchRequest request,
                                                      std::string_view workflow_key) {
    return session_.enqueue_batch(tmpl, std::move(request), workflow_key);
}

Status WorkbenchControlPlane::start_background_processing() {
    return session_.start_background_processing();
}

Status WorkbenchControlPlane::stop_background_processing(bool drain) {
    return session_.stop_background_processing(drain);
}

Result<WorkbenchRecoveryCycle> WorkbenchControlPlane::run_recovery_cycle(bool apply_recovery,
                                                                         std::string_view label,
                                                                         std::string_view bundle_path) {
    return session_.run_recovery_cycle(apply_recovery, label, bundle_path);
}

Result<WorkbenchDeliveryBundle> WorkbenchControlPlane::capture_delivery_bundle(
    const WorkbenchDeliveryRequest& request) const {
    if (!workbench_) {
        return Status::failed_precondition("workbench is not attached", kMetadataDomain.data());
    }

    const std::string label = request.label.empty()
        ? std::string("workbench_delivery")
        : request.label;

    auto governance = session_.export_governance_bundle(label);
    if (!governance.ok()) {
        return governance.error();
    }

    WorkbenchDeliveryBundle bundle;
    bundle.bundle_id = StableId::generate();
    bundle.label = label;
    bundle.workspace_key = options_.session_options.workspace_key;
    bundle.exported_at_ms = now_ms();
    bundle.layout_revision = workbench_->layout_revision();
    bundle.schema_version = options_.session_options.schema_version;
    bundle.governance = std::move(governance.value());
    bundle.result_card = make_workbench_result_card(bundle.governance);
    bundle.active_scene = session_.active_scene();

    if (request.include_bindings) {
        bundle.bindings = session_.bindings();
    }
    if (request.include_revisions) {
        bundle.revisions = session_.revisions();
    }
    if (request.include_bridge_contracts) {
        const auto bridges = workbench_->bridges();
        for (const auto& bridge : bridges) {
            auto contract = decode_workbench_bridge_contract(bridge);
            if (contract.ok()) {
                bundle.bridge_contracts.push_back(std::move(contract.value()));
            }
        }
    }
    if (request.include_runner_snapshot) {
        bundle.runner_snapshot = session_.task_runner().snapshot();
    }

    bundle.deployment = request.deployment.has_value()
        ? request.deployment
        : manifest_controller_.latest_deployment();
    bundle.manifest = request.manifest;
    if (!bundle.manifest.has_value() && bundle.deployment.has_value()) {
        bundle.manifest = manifest(bundle.deployment->manifest_id);
        if (!bundle.manifest.has_value() && !bundle.deployment->manifest_key.empty()) {
            bundle.manifest = manifest_by_key(bundle.deployment->manifest_key);
        }
    }
    if (!bundle.manifest.has_value()) {
        const auto manifest_list = manifests();
        if (!manifest_list.empty()) {
            bundle.manifest = manifest_list.back();
            if (!bundle.deployment.has_value()) {
                bundle.deployment =
                    latest_deployment_for_manifest_key(manifest_controller_, bundle.manifest->manifest_key);
            }
        }
    }

    bundle.collaboration = collaboration_.snapshot();

    const auto validation = validate_workbench_delivery_bundle(bundle);
    if (!validation.ok()) {
        return validation;
    }

    {
        std::lock_guard lock(mutex_);
        mirror_metadata_locked(bundle.manifest ? &bundle.manifest.value() : nullptr,
                               bundle.deployment ? &bundle.deployment.value() : nullptr,
                               &bundle);
    }
    on_delivery_bundle_captured.emit(bundle);

    if (workbench_) {
        workbench_->record_audit(WorkbenchAuditSeverity::Info,
                                 WorkbenchObjectKind::Workbench,
                                 workbench_->id(),
                                 "delivery",
                                 "capture_bundle",
                                 "Captured workbench delivery bundle " + bundle.label);
    }
    return bundle;
}

Result<std::string> WorkbenchControlPlane::serialize_delivery_bundle(
    const WorkbenchDeliveryBundle& bundle) const {
    if (!workbench_) {
        return Status::failed_precondition("workbench is not attached", kMetadataDomain.data());
    }
    return serialize_workbench_delivery_bundle(*workbench_, bundle);
}

Result<media::ExchangePackage> WorkbenchControlPlane::build_delivery_package(
    const WorkbenchDeliveryBundle& bundle) const {
    if (!workbench_) {
        return Status::failed_precondition("workbench is not attached", kMetadataDomain.data());
    }
    return build_workbench_delivery_package(*workbench_, bundle);
}

Result<std::string> WorkbenchControlPlane::save_delivery_package(const WorkbenchDeliveryBundle& bundle,
                                                                 std::string_view path) {
    Result<std::string> resolved_path = Status::internal("failed to resolve delivery path",
                                                         kMetadataDomain.data());
    {
        std::lock_guard lock(mutex_);
        resolved_path = resolve_delivery_path_locked(path, bundle.label);
    }
    if (!resolved_path.ok()) {
        return resolved_path.error();
    }

    auto handoff = prepare_saved_bundle_handoff(bundle, resolved_path.value());
    if (!handoff.ok()) {
        return handoff.error();
    }

    auto export_bundle = bundle;
    export_bundle.collaboration = handoff.value().bundle_snapshot;

    auto package = build_delivery_package(export_bundle);
    if (!package.ok()) {
        return package.error();
    }

    auto package_value = std::move(package).value();
    HOLA_TRY(package_value.save(resolved_path.value()));
    HOLA_TRY(collaboration_.import_snapshot(handoff.value().live_delta));

    if (workbench_) {
        workbench_->record_audit(WorkbenchAuditSeverity::Info,
                                 WorkbenchObjectKind::Workbench,
                                 workbench_->id(),
                                 "delivery",
                                 "save_package",
                                 "Saved workbench delivery package to " + resolved_path.value());
    }
    return resolved_path.value();
}

Result<WorkbenchDeliveryBundle> WorkbenchControlPlane::load_delivery_package(std::string_view path,
                                                                             bool restore_snapshot,
                                                                             bool apply_manifest) {
    if (!workbench_) {
        return Status::failed_precondition("workbench is not attached", kMetadataDomain.data());
    }
    if (path.empty()) {
        return Status::invalid_argument("delivery package path cannot be empty",
                                        kMetadataDomain.data());
    }

    media::ExchangePackage package;
    HOLA_TRY(package.load(path));

    auto loaded_bundle = load_workbench_delivery_package(*workbench_, package);
    if (!loaded_bundle.ok()) {
        return loaded_bundle.error();
    }

    auto bundle = loaded_bundle.value();
    const auto original_bundle = bundle;

    if (!workspace_key_uses_default(bundle.workspace_key) &&
        bundle.workspace_key != options_.session_options.workspace_key) {
        return Status::failed_precondition("delivery bundle workspace does not match control plane",
                                           kMetadataDomain.data());
    }

    if (apply_manifest && !bundle.manifest.has_value()) {
        return Status::failed_precondition("delivery bundle does not include a manifest",
                                           kMetadataDomain.data());
    }

    if (bundle.manifest.has_value()) {
        auto manifest_id = upsert_manifest(bundle.manifest.value());
        if (!manifest_id.ok()) {
            return manifest_id.error();
        }
        bundle.manifest = manifest(manifest_id.value());
    }

    if (!bundle.revisions.empty()) {
        HOLA_TRY(session_.import_revisions(bundle.revisions));
    }

    if (restore_snapshot) {
        HOLA_TRY(workbench_->restore_snapshot(bundle.governance.snapshot, false));
        HOLA_TRY(restore_bindings_from_bundle(bundle));
        HOLA_TRY(session_.restore_active_scene(bundle.active_scene));
    }

    if (apply_manifest) {
        auto deployment = deploy_manifest(bundle.manifest.value(),
                                          "load_delivery_package",
                                          bundle.deployment.has_value()
                                              ? bundle.deployment->governance_bundle_path
                                              : std::string_view{});
        if (!deployment.ok()) {
            return deployment.error();
        }
        bundle.deployment = deployment.value();
    } else if (bundle.deployment.has_value()) {
        HOLA_TRY(manifest_controller_.import_deployment(bundle.deployment.value()));
    }

    if (bundle.collaboration.has_value()) {
        remap_bundle_collaboration_snapshot(bundle.collaboration.value(), original_bundle, bundle);
        disambiguate_bundle_collaboration_snapshot(collaboration_, bundle.collaboration.value());
        HOLA_TRY(collaboration_.import_snapshot(bundle.collaboration.value()));
    }

    bundle.layout_revision = workbench_->layout_revision();

    {
        std::lock_guard lock(mutex_);
        mirror_metadata_locked(bundle.manifest ? &bundle.manifest.value() : nullptr,
                               bundle.deployment ? &bundle.deployment.value() : nullptr,
                               &bundle);
    }
    on_delivery_bundle_loaded.emit(bundle);

    if (workbench_) {
        workbench_->record_audit(WorkbenchAuditSeverity::Info,
                                 WorkbenchObjectKind::Workbench,
                                 workbench_->id(),
                                 "delivery",
                                 "load_package",
                                 "Loaded workbench delivery package from " + std::string(path));
    }
    return bundle;
}

void WorkbenchControlPlane::mirror_task_collaboration(const WorkbenchTaskStateInfo& task) {
    const auto fingerprint = automation_task_collaboration_fingerprint(task);
    bool should_publish = false;
    {
        std::lock_guard lock(mutex_);
        const auto published_it = published_task_collaboration_fingerprints_.find(task.id);
        should_publish = published_it == published_task_collaboration_fingerprints_.end() ||
                         published_it->second != fingerprint;
        published_task_collaboration_fingerprints_[task.id] = fingerprint;
        mirror_metadata_locked();
    }

    if (!should_publish) {
        return;
    }

    WorkbenchCollaborationThread thread;
    thread.thread_key = automation_task_thread_key(task);
    thread.title = "Automation " + automation_task_display_name(task);
    thread.actor = "system";
    thread.created_at_ms = std::max<i64>(1, task.created_at_ms);
    thread.updated_at_ms = std::max<i64>(thread.created_at_ms, task.updated_at_ms - 1);
    thread.last_activity_ms = thread.updated_at_ms;
    thread.review_state = WorkbenchReviewState::Draft;
    thread.latest_summary = automation_task_summary(task);
    thread.tags = {"automation", "batch"};
    if (!task.batch_key.empty()) {
        thread.tags.push_back(task.batch_key);
    }

    auto thread_id = collaboration_.open_thread(std::move(thread));
    if (!thread_id.ok()) {
        return;
    }

    WorkbenchCollaborationEntry entry;
    entry.actor = "system";
    entry.created_at_ms = std::max<i64>(1, task.updated_at_ms - 1);
    entry.kind = WorkbenchCollaborationEntryKind::Automation;
    entry.task_id = task.id;
    entry.summary = automation_task_summary(task);
    entry.detail = automation_task_detail(task);
    entry.tags = {"automation", "batch"};
    if (!task.batch_key.empty()) {
        entry.tags.push_back(task.batch_key);
    }
    (void)collaboration_.add_entry(thread_id.value(), std::move(entry));
}

WorkbenchControlPlaneSnapshot WorkbenchControlPlane::snapshot() const {
    WorkbenchControlPlaneSnapshot snapshot;
    snapshot.control_plane_id = id_;
    snapshot.workspace_key = options_.session_options.workspace_key;
    snapshot.layout_revision = workbench_ ? workbench_->layout_revision() : 0;

    {
        std::lock_guard lock(mutex_);
        snapshot.manifest_count = static_cast<i64>(manifests_.size());
    }

    snapshot.binding_count = static_cast<i64>(session_.bindings().size());
    snapshot.revision_count = static_cast<i64>(session_.revisions().size());
    snapshot.latest_revision = session_.latest_revision();

    const auto deployments = manifest_controller_.deployments();
    snapshot.deployment_count = static_cast<i64>(deployments.size());
    if (!deployments.empty()) {
        snapshot.latest_deployment = deployments.back();
    }

    if (workbench_) {
        snapshot.bridge_count = static_cast<i64>(workbench_->bridges().size());
        snapshot.task_count = static_cast<i64>(workbench_->tasks().size());
    }

    const auto collaboration_summary = collaboration_.summary();
    snapshot.collaboration_thread_count = collaboration_summary.thread_count;
    snapshot.collaboration_pending_review_count = collaboration_summary.pending_review_count;
    snapshot.collaboration_entry_count = collaboration_summary.entry_count;

    snapshot.runner_snapshot = session_.task_runner().snapshot();
    snapshot.background_running = snapshot.runner_snapshot.running;
    snapshot.background_busy = snapshot.runner_snapshot.busy;
    snapshot.last_runner_error = snapshot.runner_snapshot.last_error;
    return snapshot;
}

Result<std::string> WorkbenchControlPlane::resolve_delivery_path_locked(std::string_view preferred_path,
                                                                        std::string_view label) const {
    std::string resolved;
    if (!preferred_path.empty()) {
        resolved = path::normalize(preferred_path);
    } else {
        std::string base_dir = options_.delivery_dir;
        if (base_dir.empty()) {
            base_dir = lifecycle_ != nullptr
                ? path::join(lifecycle_->paths().state_dir, "workbench_delivery")
                : std::string("workbench_delivery");
        }
        HOLA_TRY(path::create_directories(base_dir));

        std::string stem = sanitize_filename(label.empty()
            ? std::string(options_.session_options.workspace_key)
            : std::string(label));
        if (stem.empty()) {
            stem = "delivery_" + std::to_string(now_ms());
        }
        resolved = path::join(base_dir, stem + ".hwbundle");
    }

    const auto parent = std::string(path::parent(resolved));
    if (!parent.empty()) {
        HOLA_TRY(path::create_directories(parent));
    }
    return resolved;
}

Result<void> WorkbenchControlPlane::restore_bindings_from_bundle(
    const WorkbenchDeliveryBundle& bundle) {
    return session_.replace_bindings(bundle.bindings);
}

void WorkbenchControlPlane::mirror_metadata_locked(const WorkbenchManifest* manifest,
                                                   const WorkbenchManifestDeployment* deployment,
                                                   const WorkbenchDeliveryBundle* bundle) const {
    if (!workbench_) {
        return;
    }

    auto* metadata_store = options_.mirror_state_to_metadata ? workbench_->metadata_store() : nullptr;
    const bool publish_metadata = metadata_store != nullptr;
    const bool publish_lifecycle = options_.mirror_state_to_lifecycle && lifecycle_ != nullptr;
    if (!publish_metadata && !publish_lifecycle) {
        return;
    }

    const auto deployments = manifest_controller_.deployments();
    const WorkbenchManifestDeployment* latest_deployment =
        deployments.empty() ? nullptr : &deployments.back();
    const std::string latest_deployment_id =
        latest_deployment == nullptr ? std::string{} : latest_deployment->deployment_id.to_string();
    const std::string latest_deployment_manifest_id =
        latest_deployment == nullptr ? std::string{} : latest_deployment->manifest_id.to_string();
    const std::string latest_deployment_revision_id =
        latest_deployment == nullptr ? std::string{} : latest_deployment->revision_id.to_string();
    const std::string latest_deployment_manifest_key =
        latest_deployment == nullptr ? std::string{} : latest_deployment->manifest_key;
    const auto latest_revision = session_.latest_revision();
    const auto bindings = session_.bindings();
    const auto revisions = session_.revisions();
    const auto collaboration_summary = collaboration_.summary();
    const auto runner_snapshot = session_.task_runner().snapshot();
    const auto bridge_count = workbench_ ? static_cast<i64>(workbench_->bridges().size()) : 0;
    const auto task_count = workbench_ ? static_cast<i64>(workbench_->tasks().size()) : 0;
    const StableId workbench_anchor_id = workbench_->id();

    const auto publish_control_plane_state = [&](std::string_view key,
                                                 const auto& metadata_value,
                                                 std::string_view lifecycle_value) {
        if (publish_metadata) {
            (void)metadata_store->set(id_, key, metadata_value, kMetadataDomain.data());
            if (workbench_anchor_id != id_) {
                (void)metadata_store->set(workbench_anchor_id,
                                          key,
                                          metadata_value,
                                          kMetadataDomain.data());
            }
        }
        if (publish_lifecycle) {
            note_lifecycle_fact_locked(key, lifecycle_value);
        }
    };

    publish_control_plane_state("ui.workbench.control_plane.workspace_key",
                                options_.session_options.workspace_key,
                                options_.session_options.workspace_key);
    publish_control_plane_state("ui.workbench.control_plane.manifest_count",
                                static_cast<i64>(manifests_.size()),
                                std::to_string(manifests_.size()));
    publish_control_plane_state("ui.workbench.control_plane.deployment_count",
                                static_cast<i64>(deployments.size()),
                                std::to_string(deployments.size()));
    publish_control_plane_state("ui.workbench.control_plane.binding_count",
                                static_cast<i64>(bindings.size()),
                                std::to_string(bindings.size()));
    publish_control_plane_state("ui.workbench.control_plane.revision_count",
                                static_cast<i64>(revisions.size()),
                                std::to_string(revisions.size()));
    publish_control_plane_state("ui.workbench.control_plane.bridge_count",
                                bridge_count,
                                std::to_string(bridge_count));
    publish_control_plane_state("ui.workbench.control_plane.task_count",
                                task_count,
                                std::to_string(task_count));
    publish_control_plane_state("ui.workbench.control_plane.collaboration_thread_count",
                                collaboration_summary.thread_count,
                                std::to_string(collaboration_summary.thread_count));
    publish_control_plane_state("ui.workbench.control_plane.collaboration_pending_review_count",
                                collaboration_summary.pending_review_count,
                                std::to_string(collaboration_summary.pending_review_count));
    publish_control_plane_state("ui.workbench.control_plane.collaboration_entry_count",
                                collaboration_summary.entry_count,
                                std::to_string(collaboration_summary.entry_count));
    publish_control_plane_state("ui.workbench.control_plane.runner_state",
                                task_runner_state_name(runner_snapshot.state),
                                task_runner_state_name(runner_snapshot.state));
    publish_control_plane_state("ui.workbench.control_plane.background_running",
                                runner_snapshot.running,
                                runner_snapshot.running ? "true" : "false");
    publish_control_plane_state("ui.workbench.control_plane.background_busy",
                                runner_snapshot.busy,
                                runner_snapshot.busy ? "true" : "false");
    publish_control_plane_state("ui.workbench.control_plane.runner_last_error",
                                runner_snapshot.last_error,
                                runner_snapshot.last_error);
    publish_control_plane_state("ui.workbench.control_plane.latest_deployment_id",
                                latest_deployment_id,
                                latest_deployment_id);
    publish_control_plane_state("ui.workbench.control_plane.latest_deployment_manifest_id",
                                latest_deployment_manifest_id,
                                latest_deployment_manifest_id);
    publish_control_plane_state("ui.workbench.control_plane.latest_deployment_revision_id",
                                latest_deployment_revision_id,
                                latest_deployment_revision_id);
    publish_control_plane_state("ui.workbench.control_plane.latest_deployment_manifest_key",
                                latest_deployment_manifest_key,
                                latest_deployment_manifest_key);

    if (latest_revision.has_value()) {
        publish_control_plane_state("ui.workbench.control_plane.latest_revision_id",
                                    latest_revision->revision_id.to_string(),
                                    latest_revision->revision_id.to_string());
        publish_control_plane_state("ui.workbench.control_plane.latest_layout_revision",
                                    latest_revision->layout_revision,
                                    std::to_string(latest_revision->layout_revision));
    }
    if (manifest != nullptr) {
        sync_manifest_runtime_state(workbench_, *manifest, &manifest_controller_);
    }
    if (deployment != nullptr) {
        std::optional<WorkbenchManifest> deployment_manifest;
        if (!deployment->manifest_id.is_nil()) {
            deployment_manifest = this->manifest(deployment->manifest_id);
        }
        if (!deployment_manifest.has_value() && !deployment->manifest_key.empty()) {
            deployment_manifest = this->manifest_by_key(deployment->manifest_key);
        }
        if (deployment_manifest.has_value()) {
            sync_manifest_runtime_state(workbench_, *deployment_manifest, &manifest_controller_);
        }
    }
    if (manifest != nullptr) {
        publish_control_plane_state("ui.workbench.control_plane.last_manifest_id",
                                    manifest->manifest_id.to_string(),
                                    manifest->manifest_id.to_string());
        publish_control_plane_state("ui.workbench.control_plane.last_manifest_key",
                                    manifest->manifest_key,
                                    manifest->manifest_key);
    }
    if (deployment != nullptr) {
        publish_control_plane_state("ui.workbench.control_plane.last_deployment_id",
                                    deployment->deployment_id.to_string(),
                                    deployment->deployment_id.to_string());
        publish_control_plane_state("ui.workbench.control_plane.last_deployment_manifest_key",
                                    deployment->manifest_key,
                                    deployment->manifest_key);
    }
    if (bundle != nullptr) {
        publish_control_plane_state("ui.workbench.control_plane.last_bundle_id",
                                    bundle->bundle_id.to_string(),
                                    bundle->bundle_id.to_string());
        publish_control_plane_state("ui.workbench.control_plane.last_bundle_label",
                                    bundle->label,
                                    bundle->label);
    }
}

void WorkbenchControlPlane::note_lifecycle_fact_locked(std::string_view key,
                                                       std::string_view value) const {
    if (!options_.mirror_state_to_lifecycle || lifecycle_ == nullptr) {
        return;
    }
    lifecycle_->set_session_fact(key, value);
}

i64 WorkbenchControlPlane::now_ms() {
    return control_plane_now_ms();
}

} // namespace hola::ui
