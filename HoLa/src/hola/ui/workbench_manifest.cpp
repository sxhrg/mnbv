#include "hola/ui/workbench_manifest.h"

#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/ui/workbench_bridge.h"

#include <algorithm>
#include <chrono>
#include <functional>
#include <unordered_set>
#include <utility>

namespace hola::ui {

namespace {

using Token = JsonReader::Token;

static i64 manifest_now_ms() {
    const auto now = std::chrono::system_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
}

static Status parse_stable_id(std::string_view text,
                              StableId& out,
                              std::string_view domain) {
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

static Result<std::string> read_string(JsonReader& reader, std::string_view message) {
    if (reader.next() != Token::String) {
        return Status::parse_error(std::string(message), "ui.workbench_manifest");
    }
    return std::string(reader.string_value());
}

static Result<i64> read_i64(JsonReader& reader, std::string_view message) {
    if (reader.next() != Token::Number) {
        return Status::parse_error(std::string(message), "ui.workbench_manifest");
    }
    return reader.integer_value();
}

static Result<f64> read_f64(JsonReader& reader, std::string_view message) {
    if (reader.next() != Token::Number) {
        return Status::parse_error(std::string(message), "ui.workbench_manifest");
    }
    return reader.number_value();
}

static Result<bool> read_bool(JsonReader& reader, std::string_view message) {
    if (reader.next() != Token::Bool) {
        return Status::parse_error(std::string(message), "ui.workbench_manifest");
    }
    return reader.bool_value();
}

static void write_string_array(JsonWriter& writer, const std::vector<std::string>& values) {
    writer.begin_array();
    for (const auto& value : values) {
        writer.value_string(value);
    }
    writer.end_array();
}

static Result<std::vector<std::string>> parse_string_array(JsonReader& reader) {
    std::vector<std::string> values;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ArrayEnd) {
            break;
        }
        if (token != Token::String) {
            return Status::parse_error("expected string array item", "ui.workbench_manifest");
        }
        values.emplace_back(reader.string_value());
    }
    return values;
}

static void write_string_map(JsonWriter& writer,
                             const std::unordered_map<std::string, std::string>& values) {
    writer.begin_object();
    for (const auto& [key, value] : values) {
        writer.write(key, value);
    }
    writer.end_object();
}

static Result<std::unordered_map<std::string, std::string>> parse_string_map(JsonReader& reader) {
    std::unordered_map<std::string, std::string> values;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("expected string map key", "ui.workbench_manifest");
        }
        const std::string key(reader.string_value());
        auto value = read_string(reader, "string map value must be a string");
        if (!value.ok()) {
            return value.error();
        }
        values.emplace(key, std::move(value.value()));
    }
    return values;
}

static void write_panel_policy(JsonWriter& writer, const WorkbenchPanelPolicy& policy) {
    writer.begin_object();
    writer.write("closable", policy.closable);
    writer.write("dockable", policy.dockable);
    writer.write("floatable", policy.floatable);
    writer.write("singleton", policy.singleton);
    writer.write("restorable", policy.restorable);
    writer.write("allow_plugin_bridge", policy.allow_plugin_bridge);
    writer.end_object();
}

static Result<WorkbenchPanelPolicy> parse_panel_policy(JsonReader& reader) {
    WorkbenchPanelPolicy policy;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("panel policy expected key", "ui.workbench_manifest");
        }
        const std::string key(reader.string_value());
        if (key == "closable") {
            auto value = read_bool(reader, "panel policy closable must be a bool");
            if (!value.ok()) return value.error();
            policy.closable = value.value();
        } else if (key == "dockable") {
            auto value = read_bool(reader, "panel policy dockable must be a bool");
            if (!value.ok()) return value.error();
            policy.dockable = value.value();
        } else if (key == "floatable") {
            auto value = read_bool(reader, "panel policy floatable must be a bool");
            if (!value.ok()) return value.error();
            policy.floatable = value.value();
        } else if (key == "singleton") {
            auto value = read_bool(reader, "panel policy singleton must be a bool");
            if (!value.ok()) return value.error();
            policy.singleton = value.value();
        } else if (key == "restorable") {
            auto value = read_bool(reader, "panel policy restorable must be a bool");
            if (!value.ok()) return value.error();
            policy.restorable = value.value();
        } else if (key == "allow_plugin_bridge") {
            auto value = read_bool(reader, "panel policy allow_plugin_bridge must be a bool");
            if (!value.ok()) return value.error();
            policy.allow_plugin_bridge = value.value();
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }
    return policy;
}

static void write_rect(JsonWriter& writer, const WorkbenchRect& rect) {
    writer.begin_object();
    writer.write("x", static_cast<f64>(rect.x));
    writer.write("y", static_cast<f64>(rect.y));
    writer.write("w", static_cast<f64>(rect.w));
    writer.write("h", static_cast<f64>(rect.h));
    writer.end_object();
}

static Result<WorkbenchRect> parse_rect(JsonReader& reader) {
    WorkbenchRect rect;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("rect expected key", "ui.workbench_manifest");
        }
        const std::string key(reader.string_value());
        if (key == "x") {
            auto value = read_f64(reader, "rect x must be a number");
            if (!value.ok()) return value.error();
            rect.x = static_cast<f32>(value.value());
        } else if (key == "y") {
            auto value = read_f64(reader, "rect y must be a number");
            if (!value.ok()) return value.error();
            rect.y = static_cast<f32>(value.value());
        } else if (key == "w") {
            auto value = read_f64(reader, "rect w must be a number");
            if (!value.ok()) return value.error();
            rect.w = static_cast<f32>(value.value());
        } else if (key == "h") {
            auto value = read_f64(reader, "rect h must be a number");
            if (!value.ok()) return value.error();
            rect.h = static_cast<f32>(value.value());
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }
    return rect;
}

static void write_bridge_spec(JsonWriter& writer, const WorkbenchSurfaceBridgeSpec& spec) {
    writer.begin_object();
    writer.write("target_object_id", spec.target_object_id.to_string());
    auto contract_json = serialize_workbench_bridge_contract(spec.contract);
    writer.write("contract_json", contract_json.ok() ? contract_json.value() : std::string{});
    writer.end_object();
}

static Result<WorkbenchSurfaceBridgeSpec> parse_bridge_spec(JsonReader& reader) {
    WorkbenchSurfaceBridgeSpec spec;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("bridge spec expected key", "ui.workbench_manifest");
        }
        const std::string key(reader.string_value());
        if (key == "target_object_id") {
            auto value = read_string(reader, "bridge target_object_id must be a string");
            if (!value.ok()) return value.error();
            const auto status =
                parse_stable_id(value.value(), spec.target_object_id, "ui.workbench_manifest");
            if (!status.ok()) {
                return status;
            }
        } else if (key == "contract_json") {
            auto value = read_string(reader, "bridge contract_json must be a string");
            if (!value.ok()) return value.error();
            auto contract = deserialize_workbench_bridge_contract(value.value());
            if (!contract.ok()) {
                return contract.error();
            }
            spec.contract = std::move(contract.value());
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }
    return spec;
}

static void write_manifest_surface(JsonWriter& writer, const WorkbenchManifestSurface& surface) {
    writer.begin_object();
    writer.write("panel_key", surface.panel.panel_key);
    writer.write("title", surface.panel.title);
    writer.write("workspace_key", surface.panel.workspace_key);
    writer.write("plugin_key", surface.panel.plugin_key);
    writer.write("lifecycle", static_cast<i64>(surface.panel.lifecycle));
    writer.write("initial_placement", static_cast<i64>(surface.initial_placement));
    writer.write("relative_panel_key", surface.relative_panel_key);
    writer.write("split_ratio", static_cast<f64>(surface.split_ratio));
    writer.write("tab_index", static_cast<i64>(surface.tab_index));
    writer.write("visible", surface.panel.visible);
    writer.write("focused", surface.panel.focused);
    writer.write("dirty", surface.panel.dirty);
    writer.write("pinned", surface.panel.pinned);
    writer.write("binding_key", surface.binding_key);
    writer.write("module", surface.module);
    writer.write("surface", surface.surface);
    writer.write("kind", surface.kind);
    writer.write("primary_path", surface.primary_path);
    writer.write("recovery_path", surface.recovery_path);
    writer.write("modified", surface.modified);
    writer.write("restore_on_launch", surface.restore_on_launch);

    writer.key("policy");
    write_panel_policy(writer, surface.panel.policy);

    writer.key("bounds");
    write_rect(writer, surface.panel.bounds);

    writer.key("tags");
    write_string_array(writer, surface.tags);

    writer.key("bridges");
    writer.begin_array();
    for (const auto& bridge : surface.bridges) {
        write_bridge_spec(writer, bridge);
    }
    writer.end_array();
    writer.end_object();
}

static Result<WorkbenchManifestSurface> parse_manifest_surface(JsonReader& reader) {
    WorkbenchManifestSurface surface;
    surface.panel.visible = true;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("manifest surface expected key", "ui.workbench_manifest");
        }
        const std::string key(reader.string_value());
        if (key == "panel_key") {
            auto value = read_string(reader, "surface panel_key must be a string");
            if (!value.ok()) return value.error();
            surface.panel.panel_key = std::move(value.value());
        } else if (key == "title") {
            auto value = read_string(reader, "surface title must be a string");
            if (!value.ok()) return value.error();
            surface.panel.title = std::move(value.value());
        } else if (key == "workspace_key") {
            auto value = read_string(reader, "surface workspace_key must be a string");
            if (!value.ok()) return value.error();
            surface.panel.workspace_key = std::move(value.value());
        } else if (key == "plugin_key") {
            auto value = read_string(reader, "surface plugin_key must be a string");
            if (!value.ok()) return value.error();
            surface.panel.plugin_key = std::move(value.value());
        } else if (key == "lifecycle") {
            auto value = read_i64(reader, "surface lifecycle must be a number");
            if (!value.ok()) return value.error();
            surface.panel.lifecycle = static_cast<WorkbenchPanelLifecycle>(value.value());
        } else if (key == "initial_placement") {
            auto value = read_i64(reader, "surface initial_placement must be a number");
            if (!value.ok()) return value.error();
            surface.initial_placement = static_cast<WorkbenchDockPlacement>(value.value());
        } else if (key == "relative_panel_key") {
            auto value = read_string(reader, "surface relative_panel_key must be a string");
            if (!value.ok()) return value.error();
            surface.relative_panel_key = std::move(value.value());
        } else if (key == "split_ratio") {
            auto value = read_f64(reader, "surface split_ratio must be a number");
            if (!value.ok()) return value.error();
            surface.split_ratio = static_cast<f32>(value.value());
        } else if (key == "tab_index") {
            auto value = read_i64(reader, "surface tab_index must be a number");
            if (!value.ok()) return value.error();
            surface.tab_index = static_cast<i32>(value.value());
        } else if (key == "visible") {
            auto value = read_bool(reader, "surface visible must be a bool");
            if (!value.ok()) return value.error();
            surface.panel.visible = value.value();
        } else if (key == "focused") {
            auto value = read_bool(reader, "surface focused must be a bool");
            if (!value.ok()) return value.error();
            surface.panel.focused = value.value();
        } else if (key == "dirty") {
            auto value = read_bool(reader, "surface dirty must be a bool");
            if (!value.ok()) return value.error();
            surface.panel.dirty = value.value();
        } else if (key == "pinned") {
            auto value = read_bool(reader, "surface pinned must be a bool");
            if (!value.ok()) return value.error();
            surface.panel.pinned = value.value();
        } else if (key == "binding_key") {
            auto value = read_string(reader, "surface binding_key must be a string");
            if (!value.ok()) return value.error();
            surface.binding_key = std::move(value.value());
        } else if (key == "module") {
            auto value = read_string(reader, "surface module must be a string");
            if (!value.ok()) return value.error();
            surface.module = std::move(value.value());
        } else if (key == "surface") {
            auto value = read_string(reader, "surface surface must be a string");
            if (!value.ok()) return value.error();
            surface.surface = std::move(value.value());
        } else if (key == "kind") {
            auto value = read_string(reader, "surface kind must be a string");
            if (!value.ok()) return value.error();
            surface.kind = std::move(value.value());
        } else if (key == "primary_path") {
            auto value = read_string(reader, "surface primary_path must be a string");
            if (!value.ok()) return value.error();
            surface.primary_path = std::move(value.value());
        } else if (key == "recovery_path") {
            auto value = read_string(reader, "surface recovery_path must be a string");
            if (!value.ok()) return value.error();
            surface.recovery_path = std::move(value.value());
        } else if (key == "modified") {
            auto value = read_bool(reader, "surface modified must be a bool");
            if (!value.ok()) return value.error();
            surface.modified = value.value();
        } else if (key == "restore_on_launch") {
            auto value = read_bool(reader, "surface restore_on_launch must be a bool");
            if (!value.ok()) return value.error();
            surface.restore_on_launch = value.value();
        } else if (key == "policy") {
            if (reader.next() != Token::ObjectBegin) {
                return Status::parse_error("surface policy must be an object", "ui.workbench_manifest");
            }
            auto value = parse_panel_policy(reader);
            if (!value.ok()) return value.error();
            surface.panel.policy = value.value();
        } else if (key == "bounds") {
            if (reader.next() != Token::ObjectBegin) {
                return Status::parse_error("surface bounds must be an object", "ui.workbench_manifest");
            }
            auto value = parse_rect(reader);
            if (!value.ok()) return value.error();
            surface.panel.bounds = value.value();
        } else if (key == "tags") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("surface tags must be an array", "ui.workbench_manifest");
            }
            auto value = parse_string_array(reader);
            if (!value.ok()) return value.error();
            surface.tags = std::move(value.value());
        } else if (key == "bridges") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("surface bridges must be an array", "ui.workbench_manifest");
            }
            while (true) {
                const auto item = reader.next();
                if (item == Token::ArrayEnd) {
                    break;
                }
                if (item != Token::ObjectBegin) {
                    return Status::parse_error("surface bridge entries must be objects",
                                               "ui.workbench_manifest");
                }
                auto bridge = parse_bridge_spec(reader);
                if (!bridge.ok()) return bridge.error();
                surface.bridges.push_back(std::move(bridge.value()));
            }
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }
    return surface;
}

static void write_manifest_batch_spec(JsonWriter& writer, const WorkbenchManifestBatchSpec& batch) {
    writer.begin_object();
    writer.write("template_key", batch.template_key);
    writer.write("template_source", static_cast<i64>(batch.template_source));
    writer.write("template_path", batch.template_path);
    writer.write("task_name", batch.task_name);
    writer.write("batch_key", batch.batch_key);
    writer.write("retryable", batch.retryable);
    writer.write("dispatch_on_apply", batch.dispatch_on_apply);

    writer.key("scope_panel_keys");
    write_string_array(writer, batch.scope_panel_keys);

    writer.key("input_files");
    write_string_array(writer, batch.input_files);

    writer.key("variables");
    write_string_map(writer, batch.variables);
    writer.end_object();
}

static Result<WorkbenchManifestBatchSpec> parse_manifest_batch_spec(JsonReader& reader) {
    WorkbenchManifestBatchSpec batch;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("manifest batch expected key", "ui.workbench_manifest");
        }
        const std::string key(reader.string_value());
        if (key == "template_key") {
            auto value = read_string(reader, "batch template_key must be a string");
            if (!value.ok()) return value.error();
            batch.template_key = std::move(value.value());
        } else if (key == "template_source") {
            auto value = read_i64(reader, "batch template_source must be a number");
            if (!value.ok()) return value.error();
            batch.template_source = static_cast<WorkbenchBatchTemplateSource>(value.value());
        } else if (key == "template_path") {
            auto value = read_string(reader, "batch template_path must be a string");
            if (!value.ok()) return value.error();
            batch.template_path = std::move(value.value());
        } else if (key == "task_name") {
            auto value = read_string(reader, "batch task_name must be a string");
            if (!value.ok()) return value.error();
            batch.task_name = std::move(value.value());
        } else if (key == "batch_key") {
            auto value = read_string(reader, "batch batch_key must be a string");
            if (!value.ok()) return value.error();
            batch.batch_key = std::move(value.value());
        } else if (key == "retryable") {
            auto value = read_bool(reader, "batch retryable must be a bool");
            if (!value.ok()) return value.error();
            batch.retryable = value.value();
        } else if (key == "dispatch_on_apply") {
            auto value = read_bool(reader, "batch dispatch_on_apply must be a bool");
            if (!value.ok()) return value.error();
            batch.dispatch_on_apply = value.value();
        } else if (key == "scope_panel_keys") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("batch scope_panel_keys must be an array",
                                           "ui.workbench_manifest");
            }
            auto value = parse_string_array(reader);
            if (!value.ok()) return value.error();
            batch.scope_panel_keys = std::move(value.value());
        } else if (key == "input_files") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("batch input_files must be an array",
                                           "ui.workbench_manifest");
            }
            auto value = parse_string_array(reader);
            if (!value.ok()) return value.error();
            batch.input_files = std::move(value.value());
        } else if (key == "variables") {
            if (reader.next() != Token::ObjectBegin) {
                return Status::parse_error("batch variables must be an object",
                                           "ui.workbench_manifest");
            }
            auto value = parse_string_map(reader);
            if (!value.ok()) return value.error();
            batch.variables = std::move(value.value());
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }
    return batch;
}

static void write_manifest_policy(JsonWriter& writer, const WorkbenchManifestPolicy& policy) {
    writer.begin_object();
    writer.write("non_destructive", policy.non_destructive);
    writer.write("auto_run_diagnostics", policy.auto_run_diagnostics);
    writer.write("auto_apply_recovery", policy.auto_apply_recovery);
    writer.write("capture_governance_bundle", policy.capture_governance_bundle);
    writer.write("persist_governance_bundle", policy.persist_governance_bundle);
    writer.end_object();
}

static Result<WorkbenchManifestPolicy> parse_manifest_policy(JsonReader& reader) {
    WorkbenchManifestPolicy policy;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("manifest policy expected key", "ui.workbench_manifest");
        }
        const std::string key(reader.string_value());
        if (key == "non_destructive") {
            auto value = read_bool(reader, "manifest policy non_destructive must be a bool");
            if (!value.ok()) return value.error();
            policy.non_destructive = value.value();
        } else if (key == "auto_run_diagnostics") {
            auto value = read_bool(reader, "manifest policy auto_run_diagnostics must be a bool");
            if (!value.ok()) return value.error();
            policy.auto_run_diagnostics = value.value();
        } else if (key == "auto_apply_recovery") {
            auto value = read_bool(reader, "manifest policy auto_apply_recovery must be a bool");
            if (!value.ok()) return value.error();
            policy.auto_apply_recovery = value.value();
        } else if (key == "capture_governance_bundle") {
            auto value = read_bool(reader, "manifest policy capture_governance_bundle must be a bool");
            if (!value.ok()) return value.error();
            policy.capture_governance_bundle = value.value();
        } else if (key == "persist_governance_bundle") {
            auto value = read_bool(reader, "manifest policy persist_governance_bundle must be a bool");
            if (!value.ok()) return value.error();
            policy.persist_governance_bundle = value.value();
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }
    return policy;
}

} // namespace

Status validate_workbench_manifest(const WorkbenchManifest& manifest) {
    if (manifest.manifest_key.empty()) {
        return Status::invalid_argument("manifest_key cannot be empty", "ui.workbench_manifest");
    }
    if (manifest.schema_version.major == 0 &&
        manifest.schema_version.minor == 0 &&
        manifest.schema_version.patch == 0) {
        return Status::invalid_argument("manifest schema_version cannot be 0.0.0",
                                        "ui.workbench_manifest");
    }
    if (manifest.manifest_version.major == 0 &&
        manifest.manifest_version.minor == 0 &&
        manifest.manifest_version.patch == 0) {
        return Status::invalid_argument("manifest version cannot be 0.0.0",
                                        "ui.workbench_manifest");
    }
    if (manifest.surfaces.empty() && manifest.batches.empty()) {
        return Status::invalid_argument("manifest must include at least one surface or batch",
                                        "ui.workbench_manifest");
    }

    std::unordered_set<std::string> panel_keys;
    std::unordered_set<std::string> binding_keys;
    for (const auto& surface : manifest.surfaces) {
        if (surface.panel.panel_key.empty()) {
            return Status::invalid_argument("manifest surface panel_key cannot be empty",
                                            "ui.workbench_manifest");
        }
        if (!panel_keys.insert(surface.panel.panel_key).second) {
            return Status::invalid_argument("duplicate manifest surface panel_key: " + surface.panel.panel_key,
                                            "ui.workbench_manifest");
        }
        if (!surface.binding_key.empty() && !binding_keys.insert(surface.binding_key).second) {
            return Status::invalid_argument("duplicate manifest binding_key: " + surface.binding_key,
                                            "ui.workbench_manifest");
        }
        if (surface.initial_placement != WorkbenchDockPlacement::Root &&
            surface.initial_placement != WorkbenchDockPlacement::Floating &&
            surface.relative_panel_key.empty()) {
            return Status::invalid_argument(
                "manifest surface requires relative_panel_key for non-root docking placement: "
                    + surface.panel.panel_key,
                "ui.workbench_manifest");
        }
        if (surface.initial_placement != WorkbenchDockPlacement::Root &&
            surface.initial_placement != WorkbenchDockPlacement::Floating &&
            surface.initial_placement != WorkbenchDockPlacement::Center &&
            surface.initial_placement != WorkbenchDockPlacement::Tab &&
            (surface.split_ratio <= 0.0f || surface.split_ratio >= 1.0f)) {
            return Status::invalid_argument("manifest surface split_ratio must be between 0 and 1: "
                                                + surface.panel.panel_key,
                                            "ui.workbench_manifest");
        }
        if (surface.tab_index < -1) {
            return Status::invalid_argument("manifest surface tab_index cannot be less than -1: " +
                                                surface.panel.panel_key,
                                            "ui.workbench_manifest");
        }
        if (surface.tab_index >= 0 &&
            (surface.initial_placement == WorkbenchDockPlacement::Floating ||
             surface.panel.lifecycle == WorkbenchPanelLifecycle::Floating ||
             surface.panel.lifecycle == WorkbenchPanelLifecycle::Suspended ||
             surface.panel.lifecycle == WorkbenchPanelLifecycle::Closed)) {
            return Status::invalid_argument("manifest surface tab_index requires active docked placement: " +
                                                surface.panel.panel_key,
                                            "ui.workbench_manifest");
        }
        for (const auto& bridge : surface.bridges) {
            auto validation = validate_workbench_bridge_contract(bridge.contract);
            if (!validation.ok()) {
                return validation.with_context("manifest surface bridge validation failed for " +
                                               surface.panel.panel_key);
            }
            if (bridge.contract.channel == WorkbenchBridgeChannel::Plugin &&
                bridge.contract.plugin_key.empty() &&
                surface.panel.plugin_key.empty() &&
                manifest.plugin_key.empty()) {
                return Status::invalid_argument(
                    "plugin bridge contract requires plugin_key at manifest or panel scope for "
                        + surface.panel.panel_key,
                    "ui.workbench_manifest");
            }
        }
    }

    for (const auto& batch : manifest.batches) {
        if (batch.template_key.empty() && batch.template_path.empty()) {
            return Status::invalid_argument("manifest batch requires template_key or template_path",
                                            "ui.workbench_manifest");
        }
        if (batch.template_source == WorkbenchBatchTemplateSource::TemplateFile &&
            batch.template_path.empty()) {
            return Status::invalid_argument(
                "file-backed manifest batches require template_path",
                "ui.workbench_manifest");
        }
    }

    return {};
}

Result<std::string> serialize_workbench_manifest(const WorkbenchManifest& manifest) {
    const auto validation = validate_workbench_manifest(manifest);
    if (!validation.ok()) {
        return validation;
    }

    JsonWriter writer;
    writer.begin_object();
    writer.write("manifest_id", manifest.manifest_id.to_string());
    writer.write("manifest_key", manifest.manifest_key);
    writer.write("display_name", manifest.display_name);
    writer.write("actor", manifest.actor);
    writer.write("workspace_key", manifest.workspace_key);
    writer.write("plugin_key", manifest.plugin_key);
    writer.write("schema_version", manifest.schema_version.to_string());
    writer.write("manifest_version", manifest.manifest_version.to_string());
    writer.write("workflow_kind", static_cast<i64>(manifest.workflow_kind));

    writer.key("policy");
    write_manifest_policy(writer, manifest.policy);

    writer.key("tags");
    write_string_array(writer, manifest.tags);

    writer.key("surfaces");
    writer.begin_array();
    for (const auto& surface : manifest.surfaces) {
        write_manifest_surface(writer, surface);
    }
    writer.end_array();

    writer.key("batches");
    writer.begin_array();
    for (const auto& batch : manifest.batches) {
        write_manifest_batch_spec(writer, batch);
    }
    writer.end_array();

    writer.end_object();
    return writer.to_string();
}

Result<WorkbenchManifest> deserialize_workbench_manifest(std::string_view json) {
    JsonReader reader(json);
    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error("manifest JSON must start with an object",
                                   "ui.workbench_manifest");
    }

    WorkbenchManifest manifest;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("manifest JSON expected key", "ui.workbench_manifest");
        }

        const std::string key(reader.string_value());
        if (key == "manifest_id") {
            auto value = read_string(reader, "manifest_id must be a string");
            if (!value.ok()) return value.error();
            const auto status =
                parse_stable_id(value.value(), manifest.manifest_id, "ui.workbench_manifest");
            if (!status.ok()) {
                return status;
            }
        } else if (key == "manifest_key") {
            auto value = read_string(reader, "manifest_key must be a string");
            if (!value.ok()) return value.error();
            manifest.manifest_key = std::move(value.value());
        } else if (key == "display_name") {
            auto value = read_string(reader, "display_name must be a string");
            if (!value.ok()) return value.error();
            manifest.display_name = std::move(value.value());
        } else if (key == "actor") {
            auto value = read_string(reader, "actor must be a string");
            if (!value.ok()) return value.error();
            manifest.actor = std::move(value.value());
        } else if (key == "workspace_key") {
            auto value = read_string(reader, "workspace_key must be a string");
            if (!value.ok()) return value.error();
            manifest.workspace_key = std::move(value.value());
        } else if (key == "plugin_key") {
            auto value = read_string(reader, "plugin_key must be a string");
            if (!value.ok()) return value.error();
            manifest.plugin_key = std::move(value.value());
        } else if (key == "schema_version") {
            auto value = read_string(reader, "schema_version must be a string");
            if (!value.ok()) return value.error();
            auto version = SemanticVersion::parse(value.value(), "ui.workbench_manifest");
            if (!version.ok()) return version.error();
            manifest.schema_version = version.value();
        } else if (key == "manifest_version") {
            auto value = read_string(reader, "manifest_version must be a string");
            if (!value.ok()) return value.error();
            auto version = SemanticVersion::parse(value.value(), "ui.workbench_manifest");
            if (!version.ok()) return version.error();
            manifest.manifest_version = version.value();
        } else if (key == "workflow_kind") {
            auto value = read_i64(reader, "workflow_kind must be a number");
            if (!value.ok()) return value.error();
            manifest.workflow_kind = static_cast<WorkbenchWorkflowKind>(value.value());
        } else if (key == "policy") {
            if (reader.next() != Token::ObjectBegin) {
                return Status::parse_error("manifest policy must be an object",
                                           "ui.workbench_manifest");
            }
            auto value = parse_manifest_policy(reader);
            if (!value.ok()) return value.error();
            manifest.policy = value.value();
        } else if (key == "tags") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("manifest tags must be an array",
                                           "ui.workbench_manifest");
            }
            auto value = parse_string_array(reader);
            if (!value.ok()) return value.error();
            manifest.tags = std::move(value.value());
        } else if (key == "surfaces") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("manifest surfaces must be an array",
                                           "ui.workbench_manifest");
            }
            while (true) {
                const auto item = reader.next();
                if (item == Token::ArrayEnd) {
                    break;
                }
                if (item != Token::ObjectBegin) {
                    return Status::parse_error("manifest surfaces entries must be objects",
                                               "ui.workbench_manifest");
                }
                auto surface = parse_manifest_surface(reader);
                if (!surface.ok()) return surface.error();
                manifest.surfaces.push_back(std::move(surface.value()));
            }
        } else if (key == "batches") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("manifest batches must be an array",
                                           "ui.workbench_manifest");
            }
            while (true) {
                const auto item = reader.next();
                if (item == Token::ArrayEnd) {
                    break;
                }
                if (item != Token::ObjectBegin) {
                    return Status::parse_error("manifest batches entries must be objects",
                                               "ui.workbench_manifest");
                }
                auto batch = parse_manifest_batch_spec(reader);
                if (!batch.ok()) return batch.error();
                manifest.batches.push_back(std::move(batch.value()));
            }
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }

    const auto validation = validate_workbench_manifest(manifest);
    if (!validation.ok()) {
        return validation;
    }
    return manifest;
}

namespace {

static Result<StableId> resolve_panel_id(std::shared_ptr<Workbench> workbench,
                                         const std::unordered_map<std::string, StableId>& manifest_panels,
                                         std::string_view panel_key) {
    if (panel_key.empty()) {
        return Status::invalid_argument("panel key cannot be empty", "ui.workbench_manifest");
    }

    const auto manifest_it = manifest_panels.find(std::string(panel_key));
    if (manifest_it != manifest_panels.end()) {
        return manifest_it->second;
    }
    if (!workbench) {
        return Status::failed_precondition("workbench is not attached", "ui.workbench_manifest");
    }
    if (const auto* panel = workbench->panel_by_key(panel_key)) {
        return panel->id;
    }
    return Status::not_found("panel not found: " + std::string(panel_key), "ui.workbench_manifest");
}

static std::string manifest_version_label(std::string_view manifest_key,
                                          const SemanticVersion& version) {
    return std::string(manifest_key) + "@" + version.to_string();
}

static std::optional<WorkbenchManifestDeployment> latest_deployment_for_manifest_key(
    const std::vector<WorkbenchManifestDeployment>& deployments,
    std::string_view manifest_key,
    const StableId& ignored_deployment_id = {}) {
    for (auto it = deployments.rbegin(); it != deployments.rend(); ++it) {
        if (it->manifest_key != manifest_key) {
            continue;
        }
        if (!ignored_deployment_id.is_nil() && it->deployment_id == ignored_deployment_id) {
            continue;
        }
        return *it;
    }
    return std::nullopt;
}

static Status validate_manifest_deployment_record(const WorkbenchManifestDeployment& deployment) {
    if (deployment.manifest_key.empty()) {
        return Status::invalid_argument("deployment manifest_key cannot be empty",
                                        "ui.workbench_manifest");
    }
    if (deployment.manifest_version.major == 0 &&
        deployment.manifest_version.minor == 0 &&
        deployment.manifest_version.patch == 0) {
        return Status::invalid_argument("deployment manifest_version cannot be 0.0.0",
                                        "ui.workbench_manifest");
    }
    return {};
}

static Status validate_manifest_version_floor(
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
            "ui.workbench_manifest");
    }
    return {};
}

static WorkbenchSurfaceDescriptor make_surface_descriptor(const WorkbenchManifestSurface& surface,
                                                          std::string_view workspace_key,
                                                          std::string_view plugin_key) {
    WorkbenchSurfaceDescriptor descriptor;
    descriptor.panel = surface.panel;
    if (descriptor.panel.workspace_key.empty() || descriptor.panel.workspace_key == "default") {
        descriptor.panel.workspace_key = std::string(workspace_key);
    }
    if (descriptor.panel.plugin_key.empty()) {
        descriptor.panel.plugin_key = std::string(plugin_key);
    }
    descriptor.binding_key = surface.binding_key;
    descriptor.module = surface.module;
    descriptor.surface = surface.surface;
    descriptor.kind = surface.kind;
    descriptor.initial_placement = surface.initial_placement;
    descriptor.relative_panel_key = surface.relative_panel_key;
    descriptor.split_ratio = surface.split_ratio;
    descriptor.tab_index = surface.tab_index;
    descriptor.apply_layout_on_register = false;
    descriptor.primary_path = surface.primary_path;
    descriptor.recovery_path = surface.recovery_path;
    descriptor.modified = surface.modified;
    descriptor.restore_on_launch = surface.restore_on_launch;
    descriptor.tags = surface.tags;
    descriptor.bridges = surface.bridges;
    return descriptor;
}

struct ManifestReconcileSummary {
    i32 removed_panels = 0;
    i32 removed_bridges = 0;
    i32 retired_panels = 0;
    i32 retained_bridges = 0;

    bool empty() const {
        return removed_panels == 0 &&
               removed_bridges == 0 &&
               retired_panels == 0 &&
               retained_bridges == 0;
    }
};

static bool contains_stable_id(const std::vector<StableId>& values, const StableId& id) {
    return std::find(values.begin(), values.end(), id) != values.end();
}

static std::vector<StableId> collect_stale_ids(const std::vector<StableId>& previous,
                                               const std::vector<StableId>& current) {
    std::vector<StableId> stale;
    stale.reserve(previous.size());
    for (const auto& id : previous) {
        if (!contains_stable_id(current, id)) {
            stale.push_back(id);
        }
    }
    return stale;
}

static Result<void> retire_manifest_surface(const std::shared_ptr<Workbench>& workbench,
                                            const StableId& panel_id) {
    if (!workbench) {
        return {};
    }

    const auto* panel = workbench->panel(panel_id);
    if (panel == nullptr) {
        return Status::not_found("panel not found", "ui.workbench_manifest");
    }

    if (!panel->dock_node_id.is_nil()) {
        HOLA_TRY(workbench->float_panel(panel_id, panel->bounds));
    }
    HOLA_TRY(workbench->suspend_panel(panel_id, true));
    return {};
}

static bool manifest_surface_uses_relative_docking(const WorkbenchManifestSurface& surface) {
    return surface.initial_placement != WorkbenchDockPlacement::Root &&
           surface.initial_placement != WorkbenchDockPlacement::Floating;
}

static bool manifest_surface_uses_hidden_lifecycle(const WorkbenchManifestSurface& surface) {
    return surface.panel.lifecycle == WorkbenchPanelLifecycle::Suspended ||
           surface.panel.lifecycle == WorkbenchPanelLifecycle::Closed;
}

static Result<void> apply_manifest_surface_placement(
    const std::shared_ptr<Workbench>& workbench,
    const std::unordered_map<std::string, StableId>& manifest_panels,
    const WorkbenchManifestSurface& surface,
    const StableId& panel_id) {
    if (!workbench) {
        return {};
    }
    if (manifest_surface_uses_hidden_lifecycle(surface)) {
        return {};
    }

    StableId tab_group_id;
    const bool requests_floating =
        surface.initial_placement == WorkbenchDockPlacement::Floating ||
        surface.panel.lifecycle == WorkbenchPanelLifecycle::Floating;
    if (requests_floating) {
        HOLA_TRY(workbench->float_panel(panel_id, surface.panel.bounds));
    } else if (manifest_surface_uses_relative_docking(surface)) {
        auto relative = resolve_panel_id(workbench, manifest_panels, surface.relative_panel_key);
        if (!relative.ok()) {
            return relative.error();
        }

        auto dock = workbench->dock_panel(panel_id,
                                          surface.initial_placement,
                                          relative.value(),
                                          surface.split_ratio);
        if (!dock.ok()) {
            return dock.error();
        }
        tab_group_id = dock.value();
    }

    if (surface.tab_index >= 0) {
        if (tab_group_id.is_nil() || workbench->dock_node(tab_group_id) == nullptr) {
            const auto* panel = workbench->panel(panel_id);
            if (panel == nullptr) {
                return Status::not_found("manifest surface panel not found while applying tab_index: " +
                                             surface.panel.panel_key,
                                         "ui.workbench_manifest");
            }
            tab_group_id = panel->dock_node_id;
        }
        if (tab_group_id.is_nil()) {
            return Status::failed_precondition(
                "manifest surface tab_index requires a docked panel: " + surface.panel.panel_key,
                "ui.workbench_manifest");
        }

        auto attach = workbench->attach_panel_to_tab_group(panel_id,
                                                           tab_group_id,
                                                           surface.tab_index);
        if (!attach.ok()) {
            return attach.error();
        }
    }
    return {};
}

static Result<void> apply_manifest_surface_placements(
    const std::shared_ptr<Workbench>& workbench,
    const std::vector<WorkbenchManifestSurface>& surfaces,
    const std::vector<StableId>& panel_ids,
    const std::unordered_map<std::string, StableId>& manifest_panels) {
    if (surfaces.size() != panel_ids.size()) {
        return Status::failed_precondition("manifest surface registration state is inconsistent",
                                           "ui.workbench_manifest");
    }

    std::unordered_map<std::string, size_t> surface_indices;
    surface_indices.reserve(surfaces.size());
    for (size_t index = 0; index < surfaces.size(); ++index) {
        surface_indices.emplace(surfaces[index].panel.panel_key, index);
    }

    std::vector<u8> visit_state(surfaces.size(), 0);
    std::function<Result<void>(size_t)> visit_surface = [&](size_t index) -> Result<void> {
        if (visit_state[index] == 2) {
            return {};
        }
        if (visit_state[index] == 1) {
            return Status::invalid_argument(
                "manifest surface relative_panel_key introduces a docking cycle: " +
                    surfaces[index].panel.panel_key,
                "ui.workbench_manifest");
        }

        visit_state[index] = 1;
        const auto& surface = surfaces[index];
        if (manifest_surface_uses_relative_docking(surface)) {
            const auto dependency = surface_indices.find(surface.relative_panel_key);
            if (dependency != surface_indices.end()) {
                auto status = visit_surface(dependency->second);
                if (!status.ok()) {
                    return status.error();
                }
            }
        }

        auto status = apply_manifest_surface_placement(workbench,
                                                       manifest_panels,
                                                       surface,
                                                       panel_ids[index]);
        if (!status.ok()) {
            return status.error();
        }

        visit_state[index] = 2;
        return {};
    };

    for (size_t index = 0; index < surfaces.size(); ++index) {
        auto status = visit_surface(index);
        if (!status.ok()) {
            return status.error();
        }
    }

    return {};
}

static Result<ManifestReconcileSummary> reconcile_manifest_resources(
    WorkbenchSession* session,
    const std::shared_ptr<Workbench>& workbench,
    const std::vector<StableId>& stale_bridge_ids,
    const std::vector<StableId>& stale_panel_ids,
    bool non_destructive) {
    ManifestReconcileSummary summary;
    if (session == nullptr || !workbench) {
        return summary;
    }

    std::unordered_set<StableId, StableIdHash> retired_panel_ids;
    retired_panel_ids.reserve(stale_panel_ids.size());
    if (non_destructive) {
        for (const auto& panel_id : stale_panel_ids) {
            retired_panel_ids.insert(panel_id);
        }
    }

    for (const auto& bridge_id : stale_bridge_ids) {
        const auto* bridge = workbench->bridge(bridge_id);
        if (bridge == nullptr) {
            continue;
        }
        if (non_destructive &&
            retired_panel_ids.find(bridge->source_panel_id) != retired_panel_ids.end()) {
            ++summary.retained_bridges;
            continue;
        }

        const auto status = workbench->remove_bridge(bridge_id);
        if (!status.ok()) {
            if (status.code() == StatusCode::NotFound) {
                continue;
            }
            return status;
        }
        ++summary.removed_bridges;
    }

    for (const auto& panel_id : stale_panel_ids) {
        if (non_destructive) {
            auto status = retire_manifest_surface(workbench, panel_id);
            if (!status.ok()) {
                if (status.error().code() == StatusCode::NotFound) {
                    continue;
                }
                return status.error();
            }
            ++summary.retired_panels;
            continue;
        }

        const auto status = session->unregister_surface(panel_id);
        if (!status.ok()) {
            if (status.code() == StatusCode::NotFound) {
                continue;
            }
            return status;
        }
        ++summary.removed_panels;
    }

    return summary;
}

static Status stamp_manifest_panel_governance(
    const std::shared_ptr<Workbench>& workbench,
    const WorkbenchManifestDeployment& deployment) {
    if (!workbench) {
        return Status::failed_precondition("workbench is not attached", "ui.workbench_manifest");
    }

    WorkbenchPanelGovernanceStamp governance;
    governance.manifest_id = deployment.manifest_id;
    governance.deployment_id = deployment.deployment_id;
    governance.revision_id = deployment.revision_id;
    governance.recovery_cycle_id = deployment.recovery_cycle_id;
    governance.manifest_key = deployment.manifest_key;
    governance.manifest_version = deployment.manifest_version.to_string();
    governance.governance_bundle_path = deployment.governance_bundle_path;
    governance.applied_at_ms = deployment.applied_at_ms;

    for (const auto& panel_id : deployment.panel_ids) {
        HOLA_TRY(workbench->stamp_panel_governance(panel_id, governance));
    }
    return {};
}

} // namespace

WorkbenchManifestController::WorkbenchManifestController(WorkbenchSession* session)
    : session_(session) {}

void WorkbenchManifestController::attach_session(WorkbenchSession* session) {
    std::lock_guard lock(mutex_);
    session_ = session;
    for (const auto& deployment : deployments_) {
        mirror_deployment_metadata_locked(deployment);
    }
}

WorkbenchSession* WorkbenchManifestController::session() const {
    return session_;
}

Result<WorkbenchManifestDeployment> WorkbenchManifestController::apply_manifest(
    const WorkbenchManifest& manifest,
    std::string_view note,
    std::string_view governance_bundle_path) {
    const auto validation = validate_workbench_manifest(manifest);
    if (!validation.ok()) {
        return validation;
    }
    if (session_ == nullptr) {
        return Status::failed_precondition("manifest controller session is not attached",
                                           "ui.workbench_manifest");
    }

    auto workbench = session_->workbench();
    if (!workbench) {
        return Status::failed_precondition("manifest controller workbench is not attached",
                                           "ui.workbench_manifest");
    }

    WorkbenchManifest normalized = manifest;
    if (normalized.manifest_id.is_nil()) {
        normalized.manifest_id = StableId::generate();
    }
    if (normalized.actor.empty()) {
        normalized.actor = "system";
    }
    if (normalized.workspace_key.empty() || normalized.workspace_key == "default") {
        normalized.workspace_key = session_->options().workspace_key;
    }
    if (normalized.workspace_key != session_->options().workspace_key) {
        return Status::failed_precondition(
            "manifest workspace_key must match the attached workbench session workspace",
            "ui.workbench_manifest");
    }

    std::optional<WorkbenchManifestDeployment> previous_deployment;
    {
        std::lock_guard lock(mutex_);
        previous_deployment = latest_deployment_for_manifest_key(deployments_, normalized.manifest_key);
    }

    const auto version_status = validate_manifest_version_floor(normalized.manifest_key,
                                                                normalized.manifest_version,
                                                                previous_deployment);
    if (!version_status.ok()) {
        workbench->record_audit(WorkbenchAuditSeverity::Warning,
                                WorkbenchObjectKind::Workbench,
                                workbench->id(),
                                "manifest",
                                "reject_version_regression",
                                "Rejected workbench manifest " +
                                    manifest_version_label(normalized.manifest_key,
                                                           normalized.manifest_version) +
                                    " because latest deployed version is " +
                                    previous_deployment->manifest_version.to_string());
        return version_status;
    }

    WorkbenchWorkflowRequest workflow_request;
    workflow_request.workflow_key = normalized.manifest_key;
    workflow_request.actor = normalized.actor;
    workflow_request.kind = normalized.workflow_kind;
    workflow_request.non_destructive = normalized.policy.non_destructive;
    workflow_request.capture_governance_bundle = normalized.policy.capture_governance_bundle;
    workflow_request.persist_governance_bundle = normalized.policy.persist_governance_bundle;
    workflow_request.tags = normalized.tags;

    auto workflow = session_->begin_workflow(workflow_request);
    if (!workflow.ok()) {
        return workflow.error();
    }

    auto workflow_session = workflow.value();
    std::unordered_map<std::string, StableId> manifest_panels;
    std::vector<WorkbenchManifestSurface> resolved_surfaces;
    std::vector<StableId> panel_ids;
    std::vector<StableId> bridge_ids;
    std::vector<StableId> task_ids;

    const auto rollback_and_return = [this, &workflow_session](Status status) -> Result<WorkbenchManifestDeployment> {
        (void)session_->rollback_workflow(workflow_session, "manifest_apply_failed");
        return status;
    };

    for (const auto& surface : normalized.surfaces) {
        WorkbenchManifestSurface resolved_surface = surface;
        if (resolved_surface.panel.workspace_key.empty() || resolved_surface.panel.workspace_key == "default") {
            resolved_surface.panel.workspace_key = normalized.workspace_key;
        }
        if (resolved_surface.panel.plugin_key.empty()) {
            resolved_surface.panel.plugin_key = normalized.plugin_key;
        }
        for (auto& bridge : resolved_surface.bridges) {
            if (bridge.contract.workspace_key.empty() || bridge.contract.workspace_key == "default") {
                bridge.contract.workspace_key = normalized.workspace_key;
            }
            if (bridge.contract.plugin_key.empty()) {
                bridge.contract.plugin_key = resolved_surface.panel.plugin_key;
            }
        }

        auto panel_id = session_->register_surface(
            make_surface_descriptor(resolved_surface, normalized.workspace_key, normalized.plugin_key));
        if (!panel_id.ok()) {
            return rollback_and_return(panel_id.error());
        }

        manifest_panels[resolved_surface.panel.panel_key] = panel_id.value();
        resolved_surfaces.push_back(resolved_surface);
        panel_ids.push_back(panel_id.value());

        const auto panel_bridges = workbench->bridges_for_panel(panel_id.value());
        for (const auto& bridge : panel_bridges) {
            bridge_ids.push_back(bridge.id);
        }
    }

    auto placement_status = apply_manifest_surface_placements(workbench,
                                                              resolved_surfaces,
                                                              panel_ids,
                                                              manifest_panels);
    if (!placement_status.ok()) {
        return rollback_and_return(placement_status.error());
    }

    for (size_t index = 0; index < resolved_surfaces.size(); ++index) {
        const auto& resolved_surface = resolved_surfaces[index];
        const auto panel_id = panel_ids[index];

        if (manifest_surface_uses_hidden_lifecycle(resolved_surface)) {
            continue;
        }
        if (!resolved_surface.panel.visible) {
            const auto status = workbench->set_panel_visibility(panel_id, false);
            if (!status.ok()) {
                return rollback_and_return(status);
            }
        }
        if (resolved_surface.panel.focused && resolved_surface.panel.visible) {
            const auto status = workbench->focus_panel(panel_id);
            if (!status.ok()) {
                return rollback_and_return(status);
            }
        }
    }

    if (previous_deployment.has_value()) {
        auto reconcile = reconcile_manifest_resources(session_,
                                                      workbench,
                                                      collect_stale_ids(previous_deployment->bridge_ids,
                                                                        bridge_ids),
                                                      collect_stale_ids(previous_deployment->panel_ids,
                                                                        panel_ids),
                                                      normalized.policy.non_destructive);
        if (!reconcile.ok()) {
            return rollback_and_return(reconcile.error());
        }
        if (!reconcile.value().empty()) {
            std::string message = "Reconciled workbench manifest " + normalized.manifest_key;
            if (normalized.policy.non_destructive) {
                message += " non-destructively by retiring " +
                           std::to_string(reconcile.value().retired_panels) +
                           " stale panels";
                if (reconcile.value().removed_bridges > 0) {
                    message += ", removing " +
                               std::to_string(reconcile.value().removed_bridges) +
                               " superseded bridges";
                }
                if (reconcile.value().retained_bridges > 0) {
                    message += ", and retaining " +
                               std::to_string(reconcile.value().retained_bridges) +
                               " retired panel bridges";
                }
            } else {
                message += " by removing " +
                           std::to_string(reconcile.value().removed_panels) +
                           " stale panels and " +
                           std::to_string(reconcile.value().removed_bridges) +
                           " stale bridges";
            }

            workbench->record_audit(WorkbenchAuditSeverity::Info,
                                    WorkbenchObjectKind::Workbench,
                                    workbench->id(),
                                    "manifest",
                                    "reconcile",
                                    message);
        }
    }

    for (const auto& batch : normalized.batches) {
        if (!batch.dispatch_on_apply) {
            continue;
        }

        auto tmpl = load_workbench_batch_template(batch.template_key,
                                                  batch.template_source,
                                                  batch.template_path);
        if (!tmpl.ok()) {
            return rollback_and_return(tmpl.error());
        }

        WorkbenchBatchRequest request;
        request.task_name = batch.task_name.empty() ? tmpl.value().name() : batch.task_name;
        request.batch_key = batch.batch_key.empty() ? tmpl.value().name() : batch.batch_key;
        request.input_files = batch.input_files;
        request.variables = batch.variables;
        request.retryable = batch.retryable;

        for (const auto& panel_key : batch.scope_panel_keys) {
            auto panel_id = resolve_panel_id(workbench, manifest_panels, panel_key);
            if (!panel_id.ok()) {
                return rollback_and_return(panel_id.error());
            }
            request.scope_panel_ids.push_back(panel_id.value());
        }

        auto task_id = session_->enqueue_batch(tmpl.value(), std::move(request), normalized.manifest_key);
        if (!task_id.ok()) {
            return rollback_and_return(task_id.error());
        }
        task_ids.push_back(task_id.value());
    }

    auto revision = session_->commit_workflow(workflow_session,
                                              note.empty() ? normalized.display_name : std::string(note),
                                              governance_bundle_path);
    if (!revision.ok()) {
        (void)session_->rollback_workflow(workflow_session, "manifest_commit_failed");
        return revision.error();
    }

    WorkbenchManifestDeployment deployment;
    deployment.deployment_id = StableId::generate();
    deployment.manifest_id = normalized.manifest_id;
    deployment.revision_id = revision.value().revision_id;
    deployment.manifest_key = normalized.manifest_key;
    deployment.actor = normalized.actor;
    deployment.workspace_key = normalized.workspace_key;
    deployment.manifest_version = normalized.manifest_version;
    deployment.applied_at_ms = now_ms();
    deployment.layout_revision = workbench->layout_revision();
    deployment.governance_bundle_path = revision.value().bundle_path;
    deployment.panel_ids = panel_ids;
    deployment.bridge_ids = bridge_ids;
    deployment.task_ids = task_ids;

    if (normalized.policy.auto_run_diagnostics || normalized.policy.auto_apply_recovery) {
        auto cycle = session_->run_recovery_cycle(normalized.policy.auto_apply_recovery,
                                                  normalized.manifest_key);
        if (cycle.ok()) {
            deployment.recovery_cycle_id = cycle.value().cycle_id;
            deployment.diagnostics_healthy = cycle.value().diagnostic.healthy();
            deployment.recovery_applied = cycle.value().recovery_applied;
            for (const auto& issue : cycle.value().diagnostic.issues) {
                deployment.diagnostics.push_back(issue.code + ": " + issue.message);
            }
        } else {
            deployment.diagnostics_healthy = false;
            deployment.diagnostics.push_back("diagnostic_cycle_failed: " + cycle.error().to_string());
        }

        const auto latest_revision = session_->latest_revision();
        if (latest_revision.has_value()) {
            deployment.revision_id = latest_revision->revision_id;
            if (!latest_revision->bundle_path.empty()) {
                deployment.governance_bundle_path = latest_revision->bundle_path;
            }
            deployment.layout_revision = latest_revision->layout_revision;
        } else {
            deployment.layout_revision = workbench->layout_revision();
        }
    }

    HOLA_TRY(stamp_manifest_panel_governance(workbench, deployment));

    {
        std::lock_guard lock(mutex_);
        deployments_.push_back(deployment);
        mirror_deployment_metadata_locked(deployment);
    }

    workbench->record_audit(deployment.diagnostics_healthy
                                ? WorkbenchAuditSeverity::Info
                                : WorkbenchAuditSeverity::Warning,
                            WorkbenchObjectKind::Workbench,
                            workbench->id(),
                            "manifest",
                            "apply",
                            "Applied workbench manifest " +
                                manifest_version_label(deployment.manifest_key,
                                                       deployment.manifest_version));
    on_manifest_applied.emit(deployment);
    return deployment;
}

Status WorkbenchManifestController::import_deployment(const WorkbenchManifestDeployment& deployment) {
    WorkbenchManifestDeployment normalized = deployment;
    const auto validation = validate_manifest_deployment_record(normalized);
    if (!validation.ok()) {
        return validation;
    }
    if (normalized.deployment_id.is_nil()) {
        normalized.deployment_id = StableId::generate();
    }
    if (normalized.actor.empty()) {
        normalized.actor = "system";
    }
    if (normalized.applied_at_ms <= 0) {
        normalized.applied_at_ms = now_ms();
    }
    if (normalized.workspace_key.empty() || normalized.workspace_key == "default") {
        if (session_ != nullptr) {
            normalized.workspace_key = session_->options().workspace_key;
        } else {
            normalized.workspace_key = "default";
        }
    }
    if (normalized.layout_revision <= 0 && session_ != nullptr && session_->workbench()) {
        normalized.layout_revision = session_->workbench()->layout_revision();
    }

    {
        std::lock_guard lock(mutex_);
        const auto version_status = validate_manifest_version_floor(
            normalized.manifest_key,
            normalized.manifest_version,
            latest_deployment_for_manifest_key(deployments_,
                                               normalized.manifest_key,
                                               normalized.deployment_id));
        if (!version_status.ok()) {
            // Reject stale imported deployment records so mirrored metadata cannot regress.
            return version_status;
        }

        deployments_.erase(std::remove_if(deployments_.begin(),
                                          deployments_.end(),
                                          [&](const WorkbenchManifestDeployment& existing) {
                                              return existing.deployment_id == normalized.deployment_id;
                                          }),
                           deployments_.end());
        deployments_.push_back(normalized);
        std::sort(deployments_.begin(), deployments_.end(), [](const auto& lhs, const auto& rhs) {
            if (lhs.applied_at_ms != rhs.applied_at_ms) {
                return lhs.applied_at_ms < rhs.applied_at_ms;
            }
            return lhs.deployment_id < rhs.deployment_id;
        });
        mirror_deployment_metadata_locked(deployments_.back());
    }

    if (session_ != nullptr) {
        if (auto workbench = session_->workbench()) {
            workbench->record_audit(WorkbenchAuditSeverity::Info,
                                    WorkbenchObjectKind::Workbench,
                                    workbench->id(),
                                    "manifest",
                                    "import_deployment",
                                    "Imported workbench manifest deployment " +
                                        manifest_version_label(normalized.manifest_key,
                                                               normalized.manifest_version));
        }
    }
    return {};
}

std::optional<WorkbenchManifestDeployment> WorkbenchManifestController::deployment(
    const StableId& deployment_id) const {
    if (deployment_id.is_nil()) {
        return std::nullopt;
    }

    std::lock_guard lock(mutex_);
    for (const auto& deployment : deployments_) {
        if (deployment.deployment_id == deployment_id) {
            return deployment;
        }
    }
    return std::nullopt;
}

std::vector<WorkbenchManifestDeployment> WorkbenchManifestController::deployments() const {
    std::lock_guard lock(mutex_);
    return deployments_;
}

std::optional<WorkbenchManifestDeployment> WorkbenchManifestController::latest_deployment() const {
    std::lock_guard lock(mutex_);
    if (deployments_.empty()) {
        return std::nullopt;
    }
    return deployments_.back();
}

void WorkbenchManifestController::sync_deployment_runtime_state_locked(
    const WorkbenchManifestDeployment& deployment) const {
    if (session_ == nullptr || deployment.deployment_id.is_nil()) {
        return;
    }

    auto workbench = session_->workbench();
    if (!workbench) {
        return;
    }

    if (auto* registry = workbench->registry(); registry != nullptr) {
        registry->register_object(
            deployment.deployment_id,
            std::make_shared<WorkbenchManifestDeployment>(deployment));
    }

    auto* metadata_store = workbench->metadata_store();
    if (metadata_store == nullptr) {
        return;
    }

    (void)metadata_store->set(deployment.deployment_id,
                              "ui.workbench.manifest.object_kind",
                              std::string("deployment"),
                              "ui.workbench_manifest");
    (void)metadata_store->set(deployment.deployment_id,
                              "ui.workbench.manifest.manifest_id",
                              deployment.manifest_id.to_string(),
                              "ui.workbench_manifest");
    (void)metadata_store->set(deployment.deployment_id,
                              "ui.workbench.manifest.revision_id",
                              deployment.revision_id.to_string(),
                              "ui.workbench_manifest");
    (void)metadata_store->set(deployment.deployment_id,
                              "ui.workbench.manifest.recovery_cycle_id",
                              deployment.recovery_cycle_id.to_string(),
                              "ui.workbench_manifest");
    (void)metadata_store->set(deployment.deployment_id,
                              "ui.workbench.manifest.manifest_key",
                              deployment.manifest_key,
                              "ui.workbench_manifest");
    (void)metadata_store->set(deployment.deployment_id,
                              "ui.workbench.manifest.actor",
                              deployment.actor,
                              "ui.workbench_manifest");
    (void)metadata_store->set(deployment.deployment_id,
                              "ui.workbench.manifest.workspace_key",
                              deployment.workspace_key,
                              "ui.workbench_manifest");
    (void)metadata_store->set(deployment.deployment_id,
                              "ui.workbench.manifest.version",
                              deployment.manifest_version.to_string(),
                              "ui.workbench_manifest");
    (void)metadata_store->set(deployment.deployment_id,
                              "ui.workbench.manifest.applied_at_ms",
                              deployment.applied_at_ms,
                              "ui.workbench_manifest");
    (void)metadata_store->set(deployment.deployment_id,
                              "ui.workbench.manifest.layout_revision",
                              deployment.layout_revision,
                              "ui.workbench_manifest");
    (void)metadata_store->set(deployment.deployment_id,
                              "ui.workbench.manifest.diagnostics_healthy",
                              deployment.diagnostics_healthy,
                              "ui.workbench_manifest");
    (void)metadata_store->set(deployment.deployment_id,
                              "ui.workbench.manifest.recovery_applied",
                              deployment.recovery_applied,
                              "ui.workbench_manifest");
    (void)metadata_store->set(deployment.deployment_id,
                              "ui.workbench.manifest.governance_bundle_path",
                              deployment.governance_bundle_path,
                              "ui.workbench_manifest");
    (void)metadata_store->set(deployment.deployment_id,
                              "ui.workbench.manifest.panel_count",
                              static_cast<i64>(deployment.panel_ids.size()),
                              "ui.workbench_manifest");
    (void)metadata_store->set(deployment.deployment_id,
                              "ui.workbench.manifest.bridge_count",
                              static_cast<i64>(deployment.bridge_ids.size()),
                              "ui.workbench_manifest");
    (void)metadata_store->set(deployment.deployment_id,
                              "ui.workbench.manifest.task_count",
                              static_cast<i64>(deployment.task_ids.size()),
                              "ui.workbench_manifest");
    (void)metadata_store->set(deployment.deployment_id,
                              "ui.workbench.manifest.diagnostic_count",
                              static_cast<i64>(deployment.diagnostics.size()),
                              "ui.workbench_manifest");
}

void WorkbenchManifestController::mirror_deployment_metadata_locked(
    const WorkbenchManifestDeployment& deployment) {
    if (session_ == nullptr) {
        return;
    }

    auto workbench = session_->workbench();
    if (!workbench) {
        return;
    }

    sync_deployment_runtime_state_locked(deployment);

    auto* metadata_store = workbench->metadata_store();
    if (metadata_store == nullptr) {
        return;
    }
    const auto workbench_id = workbench->id();

    (void)metadata_store->set(workbench_id,
                              "ui.workbench.manifest.last_deployment_id",
                              deployment.deployment_id.to_string(),
                              "ui.workbench_manifest");
    (void)metadata_store->set(workbench_id,
                              "ui.workbench.manifest.last_manifest_id",
                              deployment.manifest_id.to_string(),
                              "ui.workbench_manifest");
    (void)metadata_store->set(workbench_id,
                              "ui.workbench.manifest.last_manifest_key",
                              deployment.manifest_key,
                              "ui.workbench_manifest");
    (void)metadata_store->set(workbench_id,
                              "ui.workbench.manifest.last_actor",
                              deployment.actor,
                              "ui.workbench_manifest");
    (void)metadata_store->set(workbench_id,
                              "ui.workbench.manifest.last_workspace_key",
                              deployment.workspace_key,
                              "ui.workbench_manifest");
    (void)metadata_store->set(workbench_id,
                              "ui.workbench.manifest.last_version",
                              deployment.manifest_version.to_string(),
                              "ui.workbench_manifest");
    (void)metadata_store->set(workbench_id,
                              "ui.workbench.manifest.last_layout_revision",
                              deployment.layout_revision,
                              "ui.workbench_manifest");
    (void)metadata_store->set(workbench_id,
                              "ui.workbench.manifest.last_diagnostics_healthy",
                              deployment.diagnostics_healthy,
                              "ui.workbench_manifest");
    (void)metadata_store->set(workbench_id,
                              "ui.workbench.manifest.last_recovery_applied",
                              deployment.recovery_applied,
                              "ui.workbench_manifest");
    (void)metadata_store->set(workbench_id,
                              "ui.workbench.manifest.last_governance_bundle_path",
                              deployment.governance_bundle_path,
                              "ui.workbench_manifest");
    (void)metadata_store->set(workbench_id,
                              "ui.workbench.manifest.deployment_count",
                              static_cast<i64>(deployments_.size()),
                              "ui.workbench_manifest");

    for (const auto& panel_id : deployment.panel_ids) {
        (void)metadata_store->set(panel_id,
                                  "ui.workbench.manifest.deployment_id",
                                  deployment.deployment_id.to_string(),
                                  "ui.workbench_manifest");
        (void)metadata_store->set(panel_id,
                                  "ui.workbench.manifest.manifest_key",
                                  deployment.manifest_key,
                                  "ui.workbench_manifest");
    }
}

i64 WorkbenchManifestController::now_ms() {
    return manifest_now_ms();
}

} // namespace hola::ui
