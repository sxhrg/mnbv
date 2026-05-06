#include "hola/ui/workbench.h"
#include "hola/ui/workbench_bridge.h"

#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"

#include <algorithm>
#include <chrono>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace hola::ui {

namespace {

using Token = JsonReader::Token;

constexpr std::string_view kMetadataDomain = "ui.workbench";

static bool workspace_key_uses_default(std::string_view workspace_key) {
    return workspace_key.empty() || workspace_key == "default";
}

static f32 clamp_ratio(f32 value) {
    return std::clamp(value, 0.05f, 0.95f);
}

static bool rect_is_empty(const WorkbenchRect& rect) {
    return rect.w <= 0.0f || rect.h <= 0.0f;
}

static WorkbenchRect default_floating_panel_bounds() {
    return {32.0f, 32.0f, 640.0f, 360.0f};
}

static bool panel_lifecycle_uses_hidden_state(WorkbenchPanelLifecycle lifecycle) {
    return lifecycle == WorkbenchPanelLifecycle::Suspended ||
           lifecycle == WorkbenchPanelLifecycle::Closed;
}

static WorkbenchPanelLifecycle enforce_panel_policy_lifecycle(WorkbenchPanelLifecycle lifecycle,
                                                              const WorkbenchPanelPolicy& policy) {
    switch (lifecycle) {
        case WorkbenchPanelLifecycle::Docked:
            if (policy.dockable) {
                return WorkbenchPanelLifecycle::Docked;
            }
            return policy.floatable
                ? WorkbenchPanelLifecycle::Floating
                : WorkbenchPanelLifecycle::Suspended;
        case WorkbenchPanelLifecycle::Floating:
            if (policy.floatable) {
                return WorkbenchPanelLifecycle::Floating;
            }
            return policy.dockable
                ? WorkbenchPanelLifecycle::Docked
                : WorkbenchPanelLifecycle::Suspended;
        case WorkbenchPanelLifecycle::Suspended:
        case WorkbenchPanelLifecycle::Closed:
        default:
            return lifecycle;
    }
}

static bool panel_can_receive_focus(const WorkbenchPanelState& panel) {
    return panel.visible &&
           panel.lifecycle != WorkbenchPanelLifecycle::Suspended &&
           panel.lifecycle != WorkbenchPanelLifecycle::Closed;
}

static StableId first_focusable_panel_id(
    const std::vector<StableId>& panel_ids,
    const std::unordered_map<StableId, WorkbenchPanelState, StableIdHash>& panels) {
    for (const auto& panel_id : panel_ids) {
        const auto panel_it = panels.find(panel_id);
        if (panel_it != panels.end() && panel_can_receive_focus(panel_it->second)) {
            return panel_id;
        }
    }
    return panel_ids.empty() ? StableId{} : panel_ids.front();
}

static std::string stable_id_to_string(const StableId& id) {
    return id.is_nil() ? std::string{} : id.to_string();
}

static Status validate_snapshot_panel_workspace_key(std::string_view workspace_key,
                                                    std::string_view expected_workspace_key,
                                                    std::string_view panel_key,
                                                    std::string_view field_name) {
    if (workspace_key_uses_default(workspace_key) || workspace_key == expected_workspace_key) {
        return {};
    }

    std::string message = "snapshot panel ";
    if (panel_key.empty()) {
        message += "<unknown>";
    } else {
        message += panel_key;
    }
    message += " field ";
    message += field_name;
    message += " must match workbench workspace";
    return Status::failed_precondition(message, kMetadataDomain.data());
}

static std::string snapshot_bridge_identifier(const WorkbenchBridgeState& bridge) {
    if (!bridge.endpoint.empty()) {
        return bridge.endpoint;
    }
    if (!bridge.source_panel_id.is_nil()) {
        return bridge.source_panel_id.to_string();
    }
    return "<unknown>";
}

static Status validate_snapshot_bridge_workspace_key(const WorkbenchBridgeState& bridge,
                                                     std::string_view expected_workspace_key,
                                                     std::string_view field_name) {
    auto contract = deserialize_workbench_bridge_contract(bridge.descriptor);
    if (!contract.ok()) {
        return contract.error().with_context("snapshot bridge " +
                                             snapshot_bridge_identifier(bridge) +
                                             " field " + std::string(field_name));
    }

    if (workspace_key_uses_default(contract.value().workspace_key) ||
        contract.value().workspace_key == expected_workspace_key) {
        return {};
    }

    std::string message = "snapshot bridge ";
    message += snapshot_bridge_identifier(bridge);
    message += " field ";
    message += field_name;
    message += " must match workbench workspace";
    return Status::failed_precondition(message, kMetadataDomain.data());
}

static Result<void> parse_stable_id(std::string_view text,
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
        return Status::parse_error(std::string(message), "ui.workbench");
    }
    return std::string(reader.string_value());
}

static Result<i64> read_i64(JsonReader& reader, std::string_view message) {
    if (reader.next() != Token::Number) {
        return Status::parse_error(std::string(message), "ui.workbench");
    }
    return reader.integer_value();
}

static Result<f64> read_f64(JsonReader& reader, std::string_view message) {
    if (reader.next() != Token::Number) {
        return Status::parse_error(std::string(message), "ui.workbench");
    }
    return reader.number_value();
}

static Result<bool> read_bool(JsonReader& reader, std::string_view message) {
    if (reader.next() != Token::Bool) {
        return Status::parse_error(std::string(message), "ui.workbench");
    }
    return reader.bool_value();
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
            return Status::parse_error("rect expected key", "ui.workbench");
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
            return Status::parse_error("panel policy expected key", "ui.workbench");
        }
        const std::string key(reader.string_value());
        if (key == "closable") {
            auto value = read_bool(reader, "closable must be a bool");
            if (!value.ok()) return value.error();
            policy.closable = value.value();
        } else if (key == "dockable") {
            auto value = read_bool(reader, "dockable must be a bool");
            if (!value.ok()) return value.error();
            policy.dockable = value.value();
        } else if (key == "floatable") {
            auto value = read_bool(reader, "floatable must be a bool");
            if (!value.ok()) return value.error();
            policy.floatable = value.value();
        } else if (key == "singleton") {
            auto value = read_bool(reader, "singleton must be a bool");
            if (!value.ok()) return value.error();
            policy.singleton = value.value();
        } else if (key == "restorable") {
            auto value = read_bool(reader, "restorable must be a bool");
            if (!value.ok()) return value.error();
            policy.restorable = value.value();
        } else if (key == "allow_plugin_bridge") {
            auto value = read_bool(reader, "allow_plugin_bridge must be a bool");
            if (!value.ok()) return value.error();
            policy.allow_plugin_bridge = value.value();
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }
    return policy;
}

static void write_id_array(JsonWriter& writer, const std::vector<StableId>& values) {
    writer.begin_array();
    for (const auto& value : values) {
        writer.value_string(value.to_string());
    }
    writer.end_array();
}

static Result<std::vector<StableId>> parse_id_array(JsonReader& reader) {
    std::vector<StableId> values;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ArrayEnd) {
            break;
        }
        if (token != Token::String) {
            return Status::parse_error("expected stable id array", "ui.workbench");
        }
        StableId value;
        HOLA_TRY(parse_stable_id(reader.string_value(), value, "ui.workbench"));
        values.push_back(value);
    }
    return values;
}

static void write_panel_governance(JsonWriter& writer,
                                   const WorkbenchPanelGovernanceStamp& governance) {
    writer.begin_object();
    writer.write("manifest_id", stable_id_to_string(governance.manifest_id));
    writer.write("deployment_id", stable_id_to_string(governance.deployment_id));
    writer.write("revision_id", stable_id_to_string(governance.revision_id));
    writer.write("recovery_cycle_id", stable_id_to_string(governance.recovery_cycle_id));
    writer.write("manifest_key", governance.manifest_key);
    writer.write("manifest_version", governance.manifest_version);
    writer.write("governance_bundle_path", governance.governance_bundle_path);
    writer.write("applied_at_ms", governance.applied_at_ms);
    writer.end_object();
}

static Result<WorkbenchPanelGovernanceStamp> parse_panel_governance(JsonReader& reader) {
    WorkbenchPanelGovernanceStamp governance;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("panel governance expected key", "ui.workbench");
        }
        const std::string key(reader.string_value());
        if (key == "manifest_id") {
            auto value = read_string(reader, "manifest_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), governance.manifest_id, "ui.workbench"));
        } else if (key == "deployment_id") {
            auto value = read_string(reader, "deployment_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), governance.deployment_id, "ui.workbench"));
        } else if (key == "revision_id") {
            auto value = read_string(reader, "revision_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), governance.revision_id, "ui.workbench"));
        } else if (key == "recovery_cycle_id") {
            auto value = read_string(reader, "recovery_cycle_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), governance.recovery_cycle_id, "ui.workbench"));
        } else if (key == "manifest_key") {
            auto value = read_string(reader, "manifest_key must be a string");
            if (!value.ok()) return value.error();
            governance.manifest_key = std::move(value.value());
        } else if (key == "manifest_version") {
            auto value = read_string(reader, "manifest_version must be a string");
            if (!value.ok()) return value.error();
            governance.manifest_version = std::move(value.value());
        } else if (key == "governance_bundle_path") {
            auto value = read_string(reader, "governance_bundle_path must be a string");
            if (!value.ok()) return value.error();
            governance.governance_bundle_path = std::move(value.value());
        } else if (key == "applied_at_ms") {
            auto value = read_i64(reader, "applied_at_ms must be a number");
            if (!value.ok()) return value.error();
            governance.applied_at_ms = value.value();
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }
    return governance;
}

static void write_panel(JsonWriter& writer, const WorkbenchPanelState& panel) {
    writer.begin_object();
    writer.write("id", stable_id_to_string(panel.id));
    writer.write("dock_node_id", stable_id_to_string(panel.dock_node_id));
    writer.write("bridge_id", stable_id_to_string(panel.bridge_id));
    writer.write("panel_key", panel.panel_key);
    writer.write("title", panel.title);
    writer.write("workspace_key", panel.workspace_key);
    writer.write("plugin_key", panel.plugin_key);
    writer.write("lifecycle", static_cast<i64>(panel.lifecycle));
    writer.write("visible", panel.visible);
    writer.write("focused", panel.focused);
    writer.write("dirty", panel.dirty);
    writer.write("pinned", panel.pinned);
    writer.key("policy");
    write_panel_policy(writer, panel.policy);
    writer.key("governance");
    write_panel_governance(writer, panel.governance);
    writer.key("bounds");
    write_rect(writer, panel.bounds);
    writer.end_object();
}

static Result<WorkbenchPanelState> parse_panel(JsonReader& reader) {
    WorkbenchPanelState panel;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("panel expected key", "ui.workbench");
        }
        const std::string key(reader.string_value());
        if (key == "id") {
            auto value = read_string(reader, "panel id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), panel.id, "ui.workbench"));
        } else if (key == "dock_node_id") {
            auto value = read_string(reader, "panel dock_node_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), panel.dock_node_id, "ui.workbench"));
        } else if (key == "bridge_id") {
            auto value = read_string(reader, "panel bridge_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), panel.bridge_id, "ui.workbench"));
        } else if (key == "panel_key") {
            auto value = read_string(reader, "panel_key must be a string");
            if (!value.ok()) return value.error();
            panel.panel_key = std::move(value.value());
        } else if (key == "title") {
            auto value = read_string(reader, "title must be a string");
            if (!value.ok()) return value.error();
            panel.title = std::move(value.value());
        } else if (key == "workspace_key") {
            auto value = read_string(reader, "workspace_key must be a string");
            if (!value.ok()) return value.error();
            panel.workspace_key = std::move(value.value());
        } else if (key == "plugin_key") {
            auto value = read_string(reader, "plugin_key must be a string");
            if (!value.ok()) return value.error();
            panel.plugin_key = std::move(value.value());
        } else if (key == "lifecycle") {
            auto value = read_i64(reader, "lifecycle must be a number");
            if (!value.ok()) return value.error();
            panel.lifecycle = static_cast<WorkbenchPanelLifecycle>(value.value());
        } else if (key == "visible") {
            auto value = read_bool(reader, "visible must be a bool");
            if (!value.ok()) return value.error();
            panel.visible = value.value();
        } else if (key == "focused") {
            auto value = read_bool(reader, "focused must be a bool");
            if (!value.ok()) return value.error();
            panel.focused = value.value();
        } else if (key == "dirty") {
            auto value = read_bool(reader, "dirty must be a bool");
            if (!value.ok()) return value.error();
            panel.dirty = value.value();
        } else if (key == "pinned") {
            auto value = read_bool(reader, "pinned must be a bool");
            if (!value.ok()) return value.error();
            panel.pinned = value.value();
        } else if (key == "policy") {
            if (reader.next() != Token::ObjectBegin) {
                return Status::parse_error("policy must be an object", "ui.workbench");
            }
            auto value = parse_panel_policy(reader);
            if (!value.ok()) return value.error();
            panel.policy = value.value();
        } else if (key == "governance") {
            if (reader.next() != Token::ObjectBegin) {
                return Status::parse_error("governance must be an object", "ui.workbench");
            }
            auto value = parse_panel_governance(reader);
            if (!value.ok()) return value.error();
            panel.governance = value.value();
        } else if (key == "bounds") {
            if (reader.next() != Token::ObjectBegin) {
                return Status::parse_error("bounds must be an object", "ui.workbench");
            }
            auto value = parse_rect(reader);
            if (!value.ok()) return value.error();
            panel.bounds = value.value();
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }
    return panel;
}

static void write_dock_node(JsonWriter& writer, const WorkbenchDockNodeState& node) {
    writer.begin_object();
    writer.write("id", stable_id_to_string(node.id));
    writer.write("parent_id", stable_id_to_string(node.parent_id));
    writer.write("kind", static_cast<i64>(node.kind));
    writer.write("split_axis", static_cast<i64>(node.split_axis));
    writer.write("split_ratio", static_cast<f64>(node.split_ratio));
    writer.write("first_child_id", stable_id_to_string(node.first_child_id));
    writer.write("second_child_id", stable_id_to_string(node.second_child_id));
    writer.write("active_panel_id", stable_id_to_string(node.active_panel_id));
    writer.key("panel_ids");
    write_id_array(writer, node.panel_ids);
    writer.key("bounds");
    write_rect(writer, node.bounds);
    writer.end_object();
}

static Result<WorkbenchDockNodeState> parse_dock_node(JsonReader& reader) {
    WorkbenchDockNodeState node;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("dock node expected key", "ui.workbench");
        }
        const std::string key(reader.string_value());
        if (key == "id") {
            auto value = read_string(reader, "dock node id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), node.id, "ui.workbench"));
        } else if (key == "parent_id") {
            auto value = read_string(reader, "dock node parent_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), node.parent_id, "ui.workbench"));
        } else if (key == "kind") {
            auto value = read_i64(reader, "dock node kind must be a number");
            if (!value.ok()) return value.error();
            node.kind = static_cast<WorkbenchDockNodeKind>(value.value());
        } else if (key == "split_axis") {
            auto value = read_i64(reader, "dock node split_axis must be a number");
            if (!value.ok()) return value.error();
            node.split_axis = static_cast<WorkbenchDockSplitAxis>(value.value());
        } else if (key == "split_ratio") {
            auto value = read_f64(reader, "dock node split_ratio must be a number");
            if (!value.ok()) return value.error();
            node.split_ratio = static_cast<f32>(value.value());
        } else if (key == "first_child_id") {
            auto value = read_string(reader, "dock node first_child_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), node.first_child_id, "ui.workbench"));
        } else if (key == "second_child_id") {
            auto value = read_string(reader, "dock node second_child_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), node.second_child_id, "ui.workbench"));
        } else if (key == "active_panel_id") {
            auto value = read_string(reader, "dock node active_panel_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), node.active_panel_id, "ui.workbench"));
        } else if (key == "panel_ids") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("panel_ids must be an array", "ui.workbench");
            }
            auto values = parse_id_array(reader);
            if (!values.ok()) return values.error();
            node.panel_ids = std::move(values.value());
        } else if (key == "bounds") {
            if (reader.next() != Token::ObjectBegin) {
                return Status::parse_error("dock node bounds must be an object", "ui.workbench");
            }
            auto value = parse_rect(reader);
            if (!value.ok()) return value.error();
            node.bounds = value.value();
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }
    return node;
}

static void write_bridge(JsonWriter& writer, const WorkbenchBridgeState& bridge) {
    writer.begin_object();
    writer.write("id", stable_id_to_string(bridge.id));
    writer.write("source_panel_id", stable_id_to_string(bridge.source_panel_id));
    writer.write("target_object_id", stable_id_to_string(bridge.target_object_id));
    writer.write("channel", static_cast<i64>(bridge.channel));
    writer.write("endpoint", bridge.endpoint);
    writer.write("descriptor", bridge.descriptor);
    writer.write("healthy", bridge.healthy);
    writer.write("revision", bridge.revision);
    writer.write("created_at_ms", bridge.created_at_ms);
    writer.write("updated_at_ms", bridge.updated_at_ms);
    writer.write("last_error", bridge.last_error);
    writer.end_object();
}

static Result<WorkbenchBridgeState> parse_bridge(JsonReader& reader) {
    WorkbenchBridgeState bridge;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("bridge expected key", "ui.workbench");
        }
        const std::string key(reader.string_value());
        if (key == "id") {
            auto value = read_string(reader, "bridge id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), bridge.id, "ui.workbench"));
        } else if (key == "source_panel_id") {
            auto value = read_string(reader, "bridge source_panel_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), bridge.source_panel_id, "ui.workbench"));
        } else if (key == "target_object_id") {
            auto value = read_string(reader, "bridge target_object_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), bridge.target_object_id, "ui.workbench"));
        } else if (key == "channel") {
            auto value = read_i64(reader, "bridge channel must be a number");
            if (!value.ok()) return value.error();
            bridge.channel = static_cast<WorkbenchBridgeChannel>(value.value());
        } else if (key == "endpoint") {
            auto value = read_string(reader, "bridge endpoint must be a string");
            if (!value.ok()) return value.error();
            bridge.endpoint = std::move(value.value());
        } else if (key == "descriptor") {
            auto value = read_string(reader, "bridge descriptor must be a string");
            if (!value.ok()) return value.error();
            bridge.descriptor = std::move(value.value());
        } else if (key == "healthy") {
            auto value = read_bool(reader, "bridge healthy must be a bool");
            if (!value.ok()) return value.error();
            bridge.healthy = value.value();
        } else if (key == "revision") {
            auto value = read_i64(reader, "bridge revision must be a number");
            if (!value.ok()) return value.error();
            bridge.revision = value.value();
        } else if (key == "created_at_ms") {
            auto value = read_i64(reader, "bridge created_at_ms must be a number");
            if (!value.ok()) return value.error();
            bridge.created_at_ms = value.value();
        } else if (key == "updated_at_ms") {
            auto value = read_i64(reader, "bridge updated_at_ms must be a number");
            if (!value.ok()) return value.error();
            bridge.updated_at_ms = value.value();
        } else if (key == "last_error") {
            auto value = read_string(reader, "bridge last_error must be a string");
            if (!value.ok()) return value.error();
            bridge.last_error = std::move(value.value());
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }
    return bridge;
}

static std::vector<WorkbenchPanelState> sort_panels(
    const std::unordered_map<StableId, WorkbenchPanelState, StableIdHash>& panels) {
    std::vector<WorkbenchPanelState> out;
    out.reserve(panels.size());
    for (const auto& [id, panel] : panels) {
        (void)id;
        out.push_back(panel);
    }
    std::sort(out.begin(), out.end(), [](const auto& lhs, const auto& rhs) {
        if (lhs.panel_key != rhs.panel_key) {
            return lhs.panel_key < rhs.panel_key;
        }
        return lhs.id < rhs.id;
    });
    return out;
}

static std::vector<WorkbenchBridgeState> sort_bridges(
    const std::unordered_map<StableId, WorkbenchBridgeState, StableIdHash>& bridges) {
    std::vector<WorkbenchBridgeState> out;
    out.reserve(bridges.size());
    for (const auto& [id, bridge] : bridges) {
        (void)id;
        out.push_back(bridge);
    }
    std::sort(out.begin(), out.end(), [](const auto& lhs, const auto& rhs) {
        if (lhs.endpoint != rhs.endpoint) {
            return lhs.endpoint < rhs.endpoint;
        }
        return lhs.id < rhs.id;
    });
    return out;
}

static std::vector<WorkbenchTaskStateInfo> sort_tasks(
    const std::unordered_map<StableId, WorkbenchTaskStateInfo, StableIdHash>& tasks) {
    std::vector<WorkbenchTaskStateInfo> out;
    out.reserve(tasks.size());
    for (const auto& [id, task] : tasks) {
        (void)id;
        out.push_back(task);
    }
    std::sort(out.begin(), out.end(), [](const auto& lhs, const auto& rhs) {
        if (lhs.created_at_ms != rhs.created_at_ms) {
            return lhs.created_at_ms < rhs.created_at_ms;
        }
        return lhs.id < rhs.id;
    });
    return out;
}

static void collect_nodes_preorder(
    const std::unordered_map<StableId, WorkbenchDockNodeState, StableIdHash>& nodes,
    const StableId& node_id,
    std::vector<WorkbenchDockNodeState>& out) {
    if (node_id.is_nil()) {
        return;
    }
    const auto it = nodes.find(node_id);
    if (it == nodes.end()) {
        return;
    }
    out.push_back(it->second);
    if (it->second.kind == WorkbenchDockNodeKind::Split) {
        collect_nodes_preorder(nodes, it->second.first_child_id, out);
        collect_nodes_preorder(nodes, it->second.second_child_id, out);
    }
}

static bool stable_id_vector_contains(const std::vector<StableId>& values, const StableId& target) {
    return std::find(values.begin(), values.end(), target) != values.end();
}

static void append_diagnostic_issue(WorkbenchDiagnosticReport& report,
                                    WorkbenchDiagnosticSeverity severity,
                                    WorkbenchRecoveryActionKind suggested_action,
                                    WorkbenchObjectKind object_kind,
                                    const StableId& object_id,
                                    std::string_view code,
                                    std::string message) {
    WorkbenchDiagnosticIssue issue;
    issue.issue_id = StableId::generate();
    issue.severity = severity;
    issue.suggested_action = suggested_action;
    issue.object_kind = object_kind;
    issue.object_id = object_id;
    issue.code = std::string(code);
    issue.message = std::move(message);
    report.issues.push_back(std::move(issue));
}

struct DockTreeRecoverySnapshot {
    StableId root_dock_node_id;
    StableId focused_panel_id;
    std::unordered_map<StableId, WorkbenchPanelState, StableIdHash> panels;
    std::unordered_map<StableId, WorkbenchDockNodeState, StableIdHash> dock_nodes;
};

static WorkbenchDockTreeStructureStats capture_dock_tree_structure_stats(
    const DockTreeRecoverySnapshot& snapshot) {
    WorkbenchDockTreeStructureStats stats;
    stats.root_dock_node_id = snapshot.root_dock_node_id;
    stats.dock_node_count = static_cast<i32>(snapshot.dock_nodes.size());
    for (const auto& [panel_id, panel] : snapshot.panels) {
        (void)panel_id;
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

static bool panel_binding_is_stale(
    const WorkbenchPanelState& panel,
    const std::unordered_map<StableId, WorkbenchDockNodeState, StableIdHash>& dock_nodes) {
    if (panel.lifecycle == WorkbenchPanelLifecycle::Docked) {
        if (panel.dock_node_id.is_nil()) {
            return true;
        }
        const auto node_it = dock_nodes.find(panel.dock_node_id);
        if (node_it == dock_nodes.end()) {
            return true;
        }
        if (node_it->second.kind != WorkbenchDockNodeKind::Stack) {
            return true;
        }
        return !stable_id_vector_contains(node_it->second.panel_ids, panel.id);
    }
    return !panel.dock_node_id.is_nil();
}

static bool panel_is_root_attached(
    const WorkbenchPanelState& panel,
    const StableId& root_dock_node_id,
    const std::unordered_map<StableId, WorkbenchDockNodeState, StableIdHash>& dock_nodes) {
    if (panel.lifecycle != WorkbenchPanelLifecycle::Docked ||
        panel.dock_node_id.is_nil() ||
        panel.dock_node_id != root_dock_node_id) {
        return false;
    }
    const auto node_it = dock_nodes.find(panel.dock_node_id);
    return node_it != dock_nodes.end() &&
           node_it->second.kind == WorkbenchDockNodeKind::Stack &&
           stable_id_vector_contains(node_it->second.panel_ids, panel.id);
}

static std::unordered_set<StableId, StableIdHash> collect_stale_dock_node_ids(
    const DockTreeRecoverySnapshot& snapshot) {
    std::unordered_set<StableId, StableIdHash> stale_node_ids;
    if (snapshot.dock_nodes.empty()) {
        return stale_node_ids;
    }

    const bool root_present = !snapshot.root_dock_node_id.is_nil() &&
        snapshot.dock_nodes.find(snapshot.root_dock_node_id) != snapshot.dock_nodes.end();
    if (!root_present) {
        for (const auto& [dock_node_id, node_state] : snapshot.dock_nodes) {
            (void)node_state;
            stale_node_ids.insert(dock_node_id);
        }
        return stale_node_ids;
    }

    std::unordered_set<StableId, StableIdHash> visited_node_ids;
    std::unordered_set<StableId, StableIdHash> visiting_node_ids;

    const auto visit_node = [&](auto&& self,
                                const StableId& node_id,
                                const StableId& expected_parent_id) -> void {
        const auto node_it = snapshot.dock_nodes.find(node_id);
        if (node_it == snapshot.dock_nodes.end()) {
            return;
        }
        if (visiting_node_ids.contains(node_id) || visited_node_ids.contains(node_id)) {
            stale_node_ids.insert(node_id);
            return;
        }

        visiting_node_ids.insert(node_id);
        visited_node_ids.insert(node_id);

        const auto& node = node_it->second;
        bool node_is_stale = (node.parent_id != expected_parent_id);
        if (node.kind == WorkbenchDockNodeKind::Stack) {
            if (!node.first_child_id.is_nil() || !node.second_child_id.is_nil()) {
                node_is_stale = true;
            }
        } else {
            if (!node.panel_ids.empty() || !node.active_panel_id.is_nil()) {
                node_is_stale = true;
            }
            if (node.first_child_id.is_nil() ||
                node.second_child_id.is_nil() ||
                node.first_child_id == node.second_child_id) {
                node_is_stale = true;
            } else {
                if (snapshot.dock_nodes.find(node.first_child_id) == snapshot.dock_nodes.end() ||
                    snapshot.dock_nodes.find(node.second_child_id) == snapshot.dock_nodes.end()) {
                    node_is_stale = true;
                } else {
                    self(self, node.first_child_id, node_id);
                    self(self, node.second_child_id, node_id);
                }
            }
        }

        if (node_is_stale) {
            stale_node_ids.insert(node_id);
        }
        visiting_node_ids.erase(node_id);
    };

    visit_node(visit_node, snapshot.root_dock_node_id, {});

    for (const auto& [dock_node_id, node_state] : snapshot.dock_nodes) {
        (void)node_state;
        if (!visited_node_ids.contains(dock_node_id)) {
            stale_node_ids.insert(dock_node_id);
        }
    }

    return stale_node_ids;
}

static WorkbenchDockTreeRecoveryDiff build_dock_tree_recovery_diff(
    const DockTreeRecoverySnapshot& before,
    const DockTreeRecoverySnapshot& after,
    bool rebuild_planned,
    bool rebuild_executed) {
    WorkbenchDockTreeRecoveryDiff diff;
    diff.rebuild_planned = rebuild_planned;
    diff.rebuild_executed = rebuild_executed;
    diff.before = capture_dock_tree_structure_stats(before);
    diff.focused_panel_id_before = before.focused_panel_id;
    diff.stale_node_count = static_cast<i32>(collect_stale_dock_node_ids(before).size());

    if (!rebuild_executed) {
        return diff;
    }

    diff.after = capture_dock_tree_structure_stats(after);
    diff.focused_panel_id_after = after.focused_panel_id;
    diff.focused_panel_changed = (diff.focused_panel_id_before != diff.focused_panel_id_after);

    const auto ordered_after_panels = sort_panels(after.panels);
    for (const auto& after_panel : ordered_after_panels) {
        const auto before_it = before.panels.find(after_panel.id);
        if (before_it == before.panels.end()) {
            continue;
        }

        const auto& before_panel = before_it->second;
        if (panel_is_root_attached(after_panel, after.root_dock_node_id, after.dock_nodes) &&
            !panel_is_root_attached(before_panel, before.root_dock_node_id, before.dock_nodes)) {
            diff.reattached_root_panel_ids.push_back(after_panel.id);
        }

        if (before_panel.lifecycle == WorkbenchPanelLifecycle::Docked &&
            after_panel.lifecycle == WorkbenchPanelLifecycle::Floating &&
            !after_panel.policy.dockable &&
            after_panel.policy.floatable) {
            diff.policy_floating_panel_ids.push_back(after_panel.id);
        }

        if (before_panel.lifecycle == WorkbenchPanelLifecycle::Docked &&
            after_panel.lifecycle == WorkbenchPanelLifecycle::Suspended &&
            !after_panel.policy.dockable &&
            !after_panel.policy.floatable) {
            diff.policy_suspended_panel_ids.push_back(after_panel.id);
        }

        if (panel_binding_is_stale(before_panel, before.dock_nodes) &&
            !panel_binding_is_stale(after_panel, after.dock_nodes)) {
            ++diff.repaired_stale_panel_binding_count;
        }
    }

    return diff;
}

static std::string summarize_dock_tree_recovery_diff(const WorkbenchDockTreeRecoveryDiff& diff) {
    if (!diff.rebuild_executed) {
        return "Applied workbench recovery plan";
    }

    return "Applied workbench recovery plan (dock_nodes " +
        std::to_string(diff.before.dock_node_count) + "->" +
        std::to_string(diff.after.dock_node_count) + ", root_panels=" +
        std::to_string(diff.reattached_root_panel_ids.size()) + ", focus_changed=" +
        std::string(diff.focused_panel_changed ? "true" : "false") + ")";
}

class RestoreSnapshotUndoCommand final : public UndoCommand {
public:
    RestoreSnapshotUndoCommand(Workbench* workbench,
                               WorkbenchLayoutSnapshot before,
                               WorkbenchLayoutSnapshot after)
        : workbench_(workbench)
        , before_(std::move(before))
        , after_(std::move(after)) {}

    void execute() override {
        if (workbench_ != nullptr) {
            (void)workbench_->restore_snapshot(after_, false);
        }
    }

    void undo() override {
        if (workbench_ != nullptr) {
            (void)workbench_->restore_snapshot(before_, false);
        }
    }

    void redo() override {
        execute();
    }

    std::string description() const override {
        return after_.label.empty()
            ? std::string("Restore Workbench Snapshot")
            : std::string("Restore Workbench Snapshot: ") + after_.label;
    }

private:
    Workbench* workbench_ = nullptr;
    WorkbenchLayoutSnapshot before_;
    WorkbenchLayoutSnapshot after_;
};

} // namespace

struct Workbench::RegistryEntry {
    WorkbenchObjectKind kind = WorkbenchObjectKind::Workbench;
    StableId object_id;
    std::string key;
};

bool WorkbenchDiagnosticReport::healthy() const {
    return std::none_of(issues.begin(), issues.end(), [](const auto& issue) {
        return issue.severity == WorkbenchDiagnosticSeverity::Warning ||
               issue.severity == WorkbenchDiagnosticSeverity::Error ||
               issue.severity == WorkbenchDiagnosticSeverity::Critical;
    });
}

Workbench::Workbench(WorkbenchOptions options)
    : options_(std::move(options)) {
    if (options_.workspace_key.empty()) {
        options_.workspace_key = "default";
    }
    if (options_.schema_version.major == 0 &&
        options_.schema_version.minor == 0 &&
        options_.schema_version.patch == 0) {
        options_.schema_version = {1, 0, 0};
    }

    std::lock_guard lock(mutex_);
    ensure_root_node_locked();
}

const StableId& Workbench::id() const {
    return id_;
}

const WorkbenchOptions& Workbench::options() const {
    return options_;
}

Status Workbench::set_workspace_key(std::string_view workspace_key) {
    if (workspace_key.empty()) {
        return Status::invalid_argument("workspace_key cannot be empty", "ui.workbench");
    }

    std::vector<WorkbenchPanelState> changed_panels;
    {
        std::lock_guard lock(mutex_);
        if (options_.workspace_key == workspace_key) {
            return {};
        }

        const std::string previous_workspace_key = options_.workspace_key;
        options_.workspace_key = std::string(workspace_key);

        for (auto& [panel_id, panel] : panels_) {
            (void)panel_id;
            if (!panel.workspace_key.empty() &&
                panel.workspace_key != "default" &&
                panel.workspace_key != previous_workspace_key) {
                continue;
            }
            panel.workspace_key = options_.workspace_key;
            sync_panel_metadata_locked(panel);
            changed_panels.push_back(panel);
        }

        sync_workbench_metadata_locked();
        sync_runtime_objects_locked();
    }

    for (const auto& panel : changed_panels) {
        on_panel_changed.emit(panel);
    }
    return {};
}

void Workbench::attach_registry(ObjectRegistry* registry) {
    std::lock_guard lock(mutex_);
    registry_ = registry;
    sync_runtime_objects_locked();
}

void Workbench::attach_metadata_store(IMetadataStore* metadata_store) {
    std::lock_guard lock(mutex_);
    metadata_store_ = metadata_store;
    sync_workbench_metadata_locked();
    for (const auto& [id, panel] : panels_) {
        (void)id;
        sync_panel_metadata_locked(panel);
    }
    for (const auto& [id, bridge] : bridges_) {
        (void)id;
        sync_bridge_metadata_locked(bridge);
    }
    for (const auto& [id, task] : tasks_) {
        (void)id;
        sync_task_metadata_locked(task);
    }
}

void Workbench::attach_undo_stack(UndoStack* undo_stack) {
    std::lock_guard lock(mutex_);
    undo_stack_ = undo_stack;
}

ObjectRegistry* Workbench::registry() const {
    std::lock_guard lock(mutex_);
    return registry_;
}

IMetadataStore* Workbench::metadata_store() const {
    std::lock_guard lock(mutex_);
    return metadata_store_;
}

UndoStack* Workbench::undo_stack() const {
    std::lock_guard lock(mutex_);
    return undo_stack_;
}

Result<StableId> Workbench::register_panel(WorkbenchPanelState panel) {
    if (panel.panel_key.empty()) {
        return Status::invalid_argument("panel_key cannot be empty", "ui.workbench");
    }

    WorkbenchPanelState emitted;
    bool created = false;
    {
        std::lock_guard lock(mutex_);
        ensure_root_node_locked();

        const auto existing_key = panel_keys_.find(panel.panel_key);
        if (existing_key != panel_keys_.end()) {
            auto it = panels_.find(existing_key->second);
            if (it != panels_.end()) {
                const auto previous_lifecycle = it->second.lifecycle;
                const auto previous_dock_node_id = it->second.dock_node_id;
                const auto previous_bounds = it->second.bounds;

                if (!panel.title.empty()) {
                    it->second.title = panel.title;
                }
                if (!panel.workspace_key.empty() && panel.workspace_key != "default") {
                    it->second.workspace_key = panel.workspace_key;
                }
                if (!panel.plugin_key.empty()) {
                    it->second.plugin_key = panel.plugin_key;
                }
                it->second.dirty = panel.dirty;
                it->second.pinned = panel.pinned;
                it->second.policy = panel.policy;

                const auto requested_lifecycle =
                    enforce_panel_policy_lifecycle(panel.lifecycle, it->second.policy);
                if (requested_lifecycle == WorkbenchPanelLifecycle::Docked) {
                    if (it->second.dock_node_id.is_nil()) {
                        auto attach =
                            attach_panel_to_leaf_locked(it->second.id,
                                                        first_leaf_locked(root_dock_node_id_),
                                                        -1);
                        if (!attach.ok()) {
                            return attach.error();
                        }
                    }
                    it->second.lifecycle = WorkbenchPanelLifecycle::Docked;
                } else {
                    const auto detach_status = detach_panel_from_layout_locked(it->second.id);
                    if (!detach_status.ok()) {
                        return detach_status;
                    }

                    it->second.lifecycle = requested_lifecycle;
                    if (requested_lifecycle == WorkbenchPanelLifecycle::Floating) {
                        if (!rect_is_empty(panel.bounds)) {
                            it->second.bounds = panel.bounds;
                        } else if (previous_lifecycle != WorkbenchPanelLifecycle::Floating ||
                                   rect_is_empty(it->second.bounds)) {
                            it->second.bounds = default_floating_panel_bounds();
                        }
                    } else if (!rect_is_empty(panel.bounds)) {
                        it->second.bounds = panel.bounds;
                    }
                }

                if (panel_lifecycle_uses_hidden_state(it->second.lifecycle)) {
                    it->second.visible = false;
                    it->second.focused = false;
                } else {
                    it->second.visible = panel.visible;
                }

                if (!panel_can_receive_focus(it->second)) {
                    if (focused_panel_id_ == it->second.id) {
                        focused_panel_id_ = {};
                    }
                } else if (panel.focused) {
                    focused_panel_id_ = it->second.id;
                } else if (focused_panel_id_ == it->second.id) {
                    focused_panel_id_ = {};
                }

                for (auto& [id, existing_panel] : panels_) {
                    const bool focused = !focused_panel_id_.is_nil() &&
                                         focused_panel_id_ == id &&
                                         panel_can_receive_focus(existing_panel);
                    existing_panel.focused = focused;
                    sync_panel_metadata_locked(existing_panel);
                }

                if (previous_lifecycle != it->second.lifecycle ||
                    previous_dock_node_id != it->second.dock_node_id ||
                    previous_bounds.x != it->second.bounds.x ||
                    previous_bounds.y != it->second.bounds.y ||
                    previous_bounds.w != it->second.bounds.w ||
                    previous_bounds.h != it->second.bounds.h) {
                    bump_layout_revision_locked();
                }

                emitted = it->second;
                sync_panel_metadata_locked(emitted);
                sync_workbench_metadata_locked();
            } else {
                panel_keys_.erase(existing_key);
            }
        }

        if (emitted.id.is_nil()) {
            if (!panel.id.is_nil() && panels_.find(panel.id) != panels_.end()) {
                return Status(StatusCode::AlreadyExists,
                              "panel id already exists",
                              "ui.workbench");
            }

            if (panel.id.is_nil()) {
                panel.id = StableId::generate();
            }
            if (panel.title.empty()) {
                panel.title = panel.panel_key;
            }
            if (panel.workspace_key.empty() || panel.workspace_key == "default") {
                panel.workspace_key = options_.workspace_key;
            }
            panel.lifecycle = enforce_panel_policy_lifecycle(panel.lifecycle, panel.policy);
            if (panel.lifecycle == WorkbenchPanelLifecycle::Floating &&
                rect_is_empty(panel.bounds)) {
                panel.bounds = default_floating_panel_bounds();
            }
            if (panel_lifecycle_uses_hidden_state(panel.lifecycle)) {
                panel.visible = false;
                panel.focused = false;
            }

            panels_[panel.id] = panel;
            panel_keys_[panel.panel_key] = panel.id;

            if (panel.lifecycle == WorkbenchPanelLifecycle::Docked) {
                const auto attach =
                    attach_panel_to_leaf_locked(panel.id, first_leaf_locked(root_dock_node_id_), -1);
                if (!attach.ok()) {
                    panels_.erase(panel.id);
                    panel_keys_.erase(panel.panel_key);
                    return attach.error();
                }
            }

            if (panel_can_receive_focus(panel) &&
                (focused_panel_id_.is_nil() || panel.focused)) {
                focused_panel_id_ = panel.id;
                for (auto& [id, existing] : panels_) {
                    existing.focused = (id == panel.id);
                }
            } else {
                panels_.at(panel.id).focused = false;
            }

            bump_layout_revision_locked();
            emitted = panels_.at(panel.id);
            sync_panel_metadata_locked(emitted);
            sync_workbench_metadata_locked();
            register_runtime_object_locked(panel.id, WorkbenchObjectKind::Panel, emitted.panel_key);
            created = true;
        }
    }

    on_panel_changed.emit(emitted);
    if (created) {
        (void)record_audit(WorkbenchAuditSeverity::Info,
                           WorkbenchObjectKind::Panel,
                           emitted.id,
                           "panel",
                           "register",
                           "Registered workbench panel " + emitted.panel_key);
    }
    return emitted.id;
}

Status Workbench::unregister_panel(const StableId& panel_id) {
    WorkbenchPanelState removed;
    std::vector<StableId> bridge_ids;
    {
        std::lock_guard lock(mutex_);
        const auto it = panels_.find(panel_id);
        if (it == panels_.end()) {
            return Status::not_found("panel not found", "ui.workbench");
        }

        removed = it->second;
        for (const auto& [bridge_id, bridge] : bridges_) {
            if (bridge.source_panel_id == panel_id) {
                bridge_ids.push_back(bridge_id);
            }
        }

        const auto detach_status = detach_panel_from_layout_locked(panel_id);
        if (!detach_status.ok()) {
            return detach_status;
        }
        for (const auto bridge_id : bridge_ids) {
            const auto bridge_it = bridges_.find(bridge_id);
            if (bridge_it != bridges_.end()) {
                remove_object_metadata_locked(bridge_id);
                unregister_runtime_object_locked(bridge_id);
                bridges_.erase(bridge_it);
            }
        }

        for (auto& [task_id, task] : tasks_) {
            (void)task_id;
            task.scope_panel_ids.erase(std::remove(task.scope_panel_ids.begin(),
                                                   task.scope_panel_ids.end(),
                                                   panel_id),
                                       task.scope_panel_ids.end());
            sync_task_metadata_locked(task);
        }

        panel_keys_.erase(removed.panel_key);
        panels_.erase(it);
        if (focused_panel_id_ == panel_id) {
            focused_panel_id_ = {};
        }
        bump_layout_revision_locked();

        remove_object_metadata_locked(panel_id);
        unregister_runtime_object_locked(panel_id);
        sync_workbench_metadata_locked();
    }

    on_panel_changed.emit(removed);
    (void)record_audit(WorkbenchAuditSeverity::Info,
                       WorkbenchObjectKind::Panel,
                       panel_id,
                       "panel",
                       "unregister",
                       "Unregistered workbench panel " + removed.panel_key);
    return {};
}

const WorkbenchPanelState* Workbench::panel(const StableId& panel_id) const {
    std::lock_guard lock(mutex_);
    const auto it = panels_.find(panel_id);
    return it == panels_.end() ? nullptr : &it->second;
}

const WorkbenchPanelState* Workbench::panel_by_key(std::string_view panel_key) const {
    std::lock_guard lock(mutex_);
    const auto key_it = panel_keys_.find(std::string(panel_key));
    if (key_it == panel_keys_.end()) {
        return nullptr;
    }
    const auto panel_it = panels_.find(key_it->second);
    return panel_it == panels_.end() ? nullptr : &panel_it->second;
}

std::vector<WorkbenchPanelState> Workbench::panels() const {
    std::lock_guard lock(mutex_);
    return sort_panels(panels_);
}

const WorkbenchDockNodeState* Workbench::dock_node(const StableId& dock_node_id) const {
    std::lock_guard lock(mutex_);
    const auto it = dock_nodes_.find(dock_node_id);
    return it == dock_nodes_.end() ? nullptr : &it->second;
}

std::vector<WorkbenchDockNodeState> Workbench::dock_nodes() const {
    std::lock_guard lock(mutex_);
    std::vector<WorkbenchDockNodeState> out;
    out.reserve(dock_nodes_.size());
    collect_nodes_preorder(dock_nodes_, root_dock_node_id_, out);
    return out;
}

i64 Workbench::layout_revision() const {
    std::lock_guard lock(mutex_);
    return layout_revision_;
}

Result<StableId> Workbench::dock_panel(const StableId& panel_id,
                                       WorkbenchDockPlacement placement,
                                       const StableId& relative_panel_id,
                                       f32 split_ratio) {
    if (placement == WorkbenchDockPlacement::Floating) {
        const auto status = float_panel(panel_id, {});
        return status.ok() ? Result<StableId>{StableId{}} : Result<StableId>{status};
    }

    StableId dock_node_id;
    WorkbenchPanelState emitted;
    {
        std::lock_guard lock(mutex_);
        ensure_root_node_locked();

        auto panel_it = panels_.find(panel_id);
        if (panel_it == panels_.end()) {
            return Status::not_found("panel not found", "ui.workbench");
        }
        if (!panel_it->second.policy.dockable) {
            return Status::failed_precondition("panel is not dockable", "ui.workbench");
        }

        if (!relative_panel_id.is_nil() && panel_id == relative_panel_id &&
            placement != WorkbenchDockPlacement::Root &&
            placement != WorkbenchDockPlacement::Tab &&
            placement != WorkbenchDockPlacement::Center) {
            return Status::invalid_argument("panel cannot split relative to itself", "ui.workbench");
        }

        StableId target_leaf_id;
        if (placement == WorkbenchDockPlacement::Root) {
            target_leaf_id = first_leaf_locked(root_dock_node_id_);
        } else {
            const auto relative_it = panels_.find(relative_panel_id);
            if (relative_it == panels_.end()) {
                return Status::not_found("relative panel not found", "ui.workbench");
            }
            target_leaf_id = relative_it->second.dock_node_id;
            if (target_leaf_id.is_nil()) {
                return Status::failed_precondition("relative panel is not docked", "ui.workbench");
            }
        }

        const auto detach_status = detach_panel_from_layout_locked(panel_id);
        if (!detach_status.ok()) {
            return detach_status;
        }

        if (placement == WorkbenchDockPlacement::Root ||
            placement == WorkbenchDockPlacement::Center ||
            placement == WorkbenchDockPlacement::Tab) {
            auto attach = attach_panel_to_leaf_locked(panel_id, target_leaf_id, -1);
            if (!attach.ok()) {
                return attach.error();
            }
            dock_node_id = target_leaf_id;
        } else {
            auto target_it = dock_nodes_.find(target_leaf_id);
            if (target_it == dock_nodes_.end() || target_it->second.kind != WorkbenchDockNodeKind::Stack) {
                return Status::failed_precondition("target dock node is not a tab stack", "ui.workbench");
            }

            WorkbenchDockNodeState new_leaf;
            new_leaf.id = StableId::generate();
            new_leaf.kind = WorkbenchDockNodeKind::Stack;
            new_leaf.panel_ids.push_back(panel_id);
            new_leaf.active_panel_id = panel_id;

            WorkbenchDockNodeState split_node;
            split_node.id = StableId::generate();
            split_node.kind = WorkbenchDockNodeKind::Split;
            split_node.parent_id = target_it->second.parent_id;
            split_node.split_axis = (placement == WorkbenchDockPlacement::Left ||
                                     placement == WorkbenchDockPlacement::Right)
                ? WorkbenchDockSplitAxis::Horizontal
                : WorkbenchDockSplitAxis::Vertical;

            const f32 new_panel_share = clamp_ratio(split_ratio);
            const bool new_panel_first = (placement == WorkbenchDockPlacement::Left ||
                                          placement == WorkbenchDockPlacement::Top);
            split_node.split_ratio = new_panel_first ? new_panel_share : 1.0f - new_panel_share;

            if (new_panel_first) {
                split_node.first_child_id = new_leaf.id;
                split_node.second_child_id = target_leaf_id;
            } else {
                split_node.first_child_id = target_leaf_id;
                split_node.second_child_id = new_leaf.id;
            }

            if (split_node.parent_id.is_nil()) {
                root_dock_node_id_ = split_node.id;
            } else {
                auto parent_it = dock_nodes_.find(split_node.parent_id);
                if (parent_it == dock_nodes_.end()) {
                    return Status::data_loss("dock tree parent missing", "ui.workbench");
                }
                if (parent_it->second.first_child_id == target_leaf_id) {
                    parent_it->second.first_child_id = split_node.id;
                } else if (parent_it->second.second_child_id == target_leaf_id) {
                    parent_it->second.second_child_id = split_node.id;
                } else {
                    return Status::data_loss("dock tree parent does not reference child", "ui.workbench");
                }
            }

            target_it->second.parent_id = split_node.id;
            new_leaf.parent_id = split_node.id;
            dock_nodes_[split_node.id] = split_node;
            dock_nodes_[new_leaf.id] = new_leaf;

            auto attach = attach_panel_to_leaf_locked(panel_id, new_leaf.id, -1);
            if (!attach.ok()) {
                dock_nodes_.erase(new_leaf.id);
                dock_nodes_.erase(split_node.id);
                return attach.error();
            }
            dock_node_id = new_leaf.id;
        }

        panels_.at(panel_id).visible = true;
        bump_layout_revision_locked();
        emitted = panels_.at(panel_id);
        sync_panel_metadata_locked(emitted);
        sync_workbench_metadata_locked();
    }

    on_panel_changed.emit(emitted);
    (void)record_audit(WorkbenchAuditSeverity::Info,
                       WorkbenchObjectKind::Panel,
                       panel_id,
                       "layout",
                       "dock",
                       "Docked workbench panel " + emitted.panel_key);
    return dock_node_id;
}

Status Workbench::float_panel(const StableId& panel_id, const WorkbenchRect& bounds) {
    WorkbenchPanelState emitted;
    {
        std::lock_guard lock(mutex_);
        auto it = panels_.find(panel_id);
        if (it == panels_.end()) {
            return Status::not_found("panel not found", "ui.workbench");
        }
        if (!it->second.policy.floatable) {
            return Status::failed_precondition("panel is not floatable", "ui.workbench");
        }

        const auto detach_status = detach_panel_from_layout_locked(panel_id);
        if (!detach_status.ok()) {
            return detach_status;
        }
        it->second.lifecycle = WorkbenchPanelLifecycle::Floating;
        it->second.visible = true;
        it->second.bounds = rect_is_empty(bounds)
            ? default_floating_panel_bounds()
            : bounds;
        emitted = it->second;
        bump_layout_revision_locked();
        sync_panel_metadata_locked(emitted);
        sync_workbench_metadata_locked();
    }

    on_panel_changed.emit(emitted);
    (void)record_audit(WorkbenchAuditSeverity::Info,
                       WorkbenchObjectKind::Panel,
                       panel_id,
                       "layout",
                       "float",
                       "Floated workbench panel " + emitted.panel_key);
    return {};
}

Status Workbench::suspend_panel(const StableId& panel_id, bool suspend) {
    WorkbenchPanelState emitted;
    {
        std::lock_guard lock(mutex_);
        auto it = panels_.find(panel_id);
        if (it == panels_.end()) {
            return Status::not_found("panel not found", "ui.workbench");
        }

        const auto previous_lifecycle = it->second.lifecycle;
        const auto previous_dock_node_id = it->second.dock_node_id;
        const auto previous_bounds = it->second.bounds;
        if (suspend) {
            const auto detach_status = detach_panel_from_layout_locked(panel_id);
            if (!detach_status.ok()) {
                return detach_status;
            }
            it->second.lifecycle = WorkbenchPanelLifecycle::Suspended;
            it->second.visible = false;
            it->second.focused = false;
            if (focused_panel_id_ == panel_id) {
                focused_panel_id_ = {};
            }
        } else {
            const auto resumed_lifecycle =
                enforce_panel_policy_lifecycle(WorkbenchPanelLifecycle::Docked, it->second.policy);
            if (resumed_lifecycle == WorkbenchPanelLifecycle::Docked) {
                if (it->second.dock_node_id.is_nil()) {
                    auto attach =
                        attach_panel_to_leaf_locked(it->second.id,
                                                    first_leaf_locked(root_dock_node_id_),
                                                    -1);
                    if (!attach.ok()) {
                        return attach.error();
                    }
                }
                it->second.lifecycle = WorkbenchPanelLifecycle::Docked;
            } else if (resumed_lifecycle == WorkbenchPanelLifecycle::Floating) {
                it->second.lifecycle = WorkbenchPanelLifecycle::Floating;
                if (rect_is_empty(it->second.bounds)) {
                    it->second.bounds = default_floating_panel_bounds();
                }
            } else {
                return Status::failed_precondition(
                    "panel policy does not allow leaving suspended lifecycle",
                    "ui.workbench");
            }
            it->second.visible = true;
        }

        if (previous_lifecycle != it->second.lifecycle ||
            previous_dock_node_id != it->second.dock_node_id ||
            previous_bounds.x != it->second.bounds.x ||
            previous_bounds.y != it->second.bounds.y ||
            previous_bounds.w != it->second.bounds.w ||
            previous_bounds.h != it->second.bounds.h) {
            bump_layout_revision_locked();
        }
        emitted = it->second;
        sync_panel_metadata_locked(emitted);
        sync_workbench_metadata_locked();
    }

    on_panel_changed.emit(emitted);
    return {};
}

Status Workbench::close_panel(const StableId& panel_id, bool close) {
    WorkbenchPanelState emitted;
    {
        std::lock_guard lock(mutex_);
        auto it = panels_.find(panel_id);
        if (it == panels_.end()) {
            return Status::not_found("panel not found", "ui.workbench");
        }
        if (close && !it->second.policy.closable) {
            return Status::failed_precondition("panel is not closable", "ui.workbench");
        }

        const auto previous_lifecycle = it->second.lifecycle;
        const auto previous_dock_node_id = it->second.dock_node_id;
        const auto previous_bounds = it->second.bounds;
        if (close) {
            const auto detach_status = detach_panel_from_layout_locked(panel_id);
            if (!detach_status.ok()) {
                return detach_status;
            }
            it->second.lifecycle = WorkbenchPanelLifecycle::Closed;
            it->second.visible = false;
            it->second.focused = false;
            if (focused_panel_id_ == panel_id) {
                focused_panel_id_ = {};
            }
        } else {
            const auto reopened_lifecycle =
                enforce_panel_policy_lifecycle(WorkbenchPanelLifecycle::Docked, it->second.policy);
            if (reopened_lifecycle == WorkbenchPanelLifecycle::Docked) {
                if (it->second.dock_node_id.is_nil()) {
                    auto attach =
                        attach_panel_to_leaf_locked(it->second.id,
                                                    first_leaf_locked(root_dock_node_id_),
                                                    -1);
                    if (!attach.ok()) {
                        return attach.error();
                    }
                }
                it->second.lifecycle = WorkbenchPanelLifecycle::Docked;
            } else if (reopened_lifecycle == WorkbenchPanelLifecycle::Floating) {
                it->second.lifecycle = WorkbenchPanelLifecycle::Floating;
                if (rect_is_empty(it->second.bounds)) {
                    it->second.bounds = default_floating_panel_bounds();
                }
            } else {
                return Status::failed_precondition(
                    "panel policy does not allow reopening closed lifecycle",
                    "ui.workbench");
            }
            it->second.visible = true;
        }

        if (previous_lifecycle != it->second.lifecycle ||
            previous_dock_node_id != it->second.dock_node_id ||
            previous_bounds.x != it->second.bounds.x ||
            previous_bounds.y != it->second.bounds.y ||
            previous_bounds.w != it->second.bounds.w ||
            previous_bounds.h != it->second.bounds.h) {
            bump_layout_revision_locked();
        }
        emitted = it->second;
        sync_panel_metadata_locked(emitted);
        sync_workbench_metadata_locked();
    }

    on_panel_changed.emit(emitted);
    (void)record_audit(WorkbenchAuditSeverity::Info,
                       WorkbenchObjectKind::Panel,
                       panel_id,
                       "layout",
                       close ? "close" : "reopen",
                       (close ? "Closed workbench panel " : "Reopened workbench panel ") +
                           emitted.panel_key);
    return {};
}

Status Workbench::set_panel_visibility(const StableId& panel_id, bool visible) {
    WorkbenchPanelState emitted;
    {
        std::lock_guard lock(mutex_);
        auto it = panels_.find(panel_id);
        if (it == panels_.end()) {
            return Status::not_found("panel not found", "ui.workbench");
        }
        if (visible && panel_lifecycle_uses_hidden_state(it->second.lifecycle)) {
            return Status::failed_precondition("hidden lifecycle panel cannot be shown directly",
                                               "ui.workbench");
        }

        it->second.visible = visible;
        if (!visible) {
            it->second.focused = false;
            if (focused_panel_id_ == panel_id) {
                focused_panel_id_ = {};
            }
        }
        emitted = it->second;
        sync_panel_metadata_locked(emitted);
    }

    on_panel_changed.emit(emitted);
    return {};
}

Status Workbench::focus_panel(const StableId& panel_id) {
    std::vector<WorkbenchPanelState> changed;
    {
        std::lock_guard lock(mutex_);
        auto it = panels_.find(panel_id);
        if (it == panels_.end()) {
            return Status::not_found("panel not found", "ui.workbench");
        }
        if (!panel_can_receive_focus(it->second)) {
            return Status::failed_precondition("panel cannot receive focus in its current state",
                                               "ui.workbench");
        }

        focused_panel_id_ = panel_id;
        for (auto& [id, panel] : panels_) {
            const bool focused = (id == panel_id);
            if (panel.focused != focused) {
                panel.focused = focused;
                sync_panel_metadata_locked(panel);
                changed.push_back(panel);
            }
        }

        if (!it->second.dock_node_id.is_nil()) {
            auto dock_it = dock_nodes_.find(it->second.dock_node_id);
            if (dock_it != dock_nodes_.end()) {
                dock_it->second.active_panel_id = panel_id;
            }
        }
    }

    for (const auto& panel : changed) {
        on_panel_changed.emit(panel);
    }
    return {};
}

Result<void> Workbench::attach_panel_to_tab_group(const StableId& panel_id,
                                                  const StableId& dock_node_id,
                                                  i32 index) {
    WorkbenchPanelState emitted;
    {
        std::lock_guard lock(mutex_);
        auto panel_it = panels_.find(panel_id);
        if (panel_it == panels_.end()) {
            return Status::not_found("panel not found", "ui.workbench");
        }

        const auto detach_status = detach_panel_from_layout_locked(panel_id);
        if (!detach_status.ok()) {
            return detach_status;
        }
        HOLA_TRY(attach_panel_to_leaf_locked(panel_id, dock_node_id, index));
        bump_layout_revision_locked();
        emitted = panels_.at(panel_id);
        sync_panel_metadata_locked(emitted);
        sync_workbench_metadata_locked();
    }

    on_panel_changed.emit(emitted);
    return {};
}

Status Workbench::stamp_panel_governance(const StableId& panel_id,
                                         const WorkbenchPanelGovernanceStamp& governance) {
    WorkbenchPanelState emitted;
    {
        std::lock_guard lock(mutex_);
        auto it = panels_.find(panel_id);
        if (it == panels_.end()) {
            return Status::not_found("panel not found", "ui.workbench");
        }

        it->second.governance = governance;
        emitted = it->second;
        sync_panel_metadata_locked(emitted);
    }

    on_panel_changed.emit(emitted);
    return {};
}

Status Workbench::set_active_tab(const StableId& dock_node_id, const StableId& panel_id) {
    {
        std::lock_guard lock(mutex_);
        auto node_it = dock_nodes_.find(dock_node_id);
        if (node_it == dock_nodes_.end()) {
            return Status::not_found("dock node not found", "ui.workbench");
        }
        if (node_it->second.kind != WorkbenchDockNodeKind::Stack) {
            return Status::failed_precondition("dock node is not a tab stack", "ui.workbench");
        }
        const auto present = std::find(node_it->second.panel_ids.begin(),
                                       node_it->second.panel_ids.end(),
                                       panel_id);
        if (present == node_it->second.panel_ids.end()) {
            return Status::not_found("panel is not in the requested tab group", "ui.workbench");
        }
        node_it->second.active_panel_id = panel_id;
    }
    return focus_panel(panel_id);
}

std::vector<StableId> Workbench::panels_in_tab_group(const StableId& dock_node_id) const {
    std::lock_guard lock(mutex_);
    const auto node_it = dock_nodes_.find(dock_node_id);
    if (node_it == dock_nodes_.end() || node_it->second.kind != WorkbenchDockNodeKind::Stack) {
        return {};
    }
    return node_it->second.panel_ids;
}

Result<StableId> Workbench::upsert_bridge(WorkbenchBridgeState bridge) {
    if (bridge.source_panel_id.is_nil()) {
        return Status::invalid_argument("bridge source_panel_id cannot be nil", "ui.workbench");
    }
    if (bridge.endpoint.empty()) {
        return Status::invalid_argument("bridge endpoint cannot be empty", "ui.workbench");
    }

    WorkbenchBridgeState emitted;
    WorkbenchPanelState source_panel;
    {
        std::lock_guard lock(mutex_);
        auto panel_it = panels_.find(bridge.source_panel_id);
        if (panel_it == panels_.end()) {
            return Status::not_found("bridge source panel not found", "ui.workbench");
        }
        if (bridge.channel == WorkbenchBridgeChannel::Plugin &&
            !panel_it->second.policy.allow_plugin_bridge) {
            return Status::failed_precondition("panel does not allow plugin bridges", "ui.workbench");
        }

        StableId bridge_id = bridge.id;
        if (bridge_id.is_nil()) {
            for (const auto& [existing_id, existing] : bridges_) {
                if (existing.source_panel_id == bridge.source_panel_id &&
                    existing.endpoint == bridge.endpoint) {
                    bridge_id = existing_id;
                    break;
                }
            }
        }

        const auto now = now_ms();
        if (!bridge_id.is_nil() && bridges_.find(bridge_id) != bridges_.end()) {
            auto& existing = bridges_.at(bridge_id);
            existing.target_object_id = bridge.target_object_id;
            existing.channel = bridge.channel;
            existing.endpoint = bridge.endpoint;
            existing.descriptor = bridge.descriptor;
            existing.healthy = bridge.healthy;
            existing.updated_at_ms = now;
            existing.last_error = bridge.last_error;
            existing.revision = std::max<i64>(existing.revision + 1, bridge.revision);
            emitted = existing;
        } else {
            if (bridge_id.is_nil()) {
                bridge_id = StableId::generate();
            }
            bridge.id = bridge_id;
            bridge.created_at_ms = bridge.created_at_ms <= 0 ? now : bridge.created_at_ms;
            bridge.updated_at_ms = bridge.updated_at_ms <= 0 ? now : bridge.updated_at_ms;
            bridge.revision = bridge.revision <= 0 ? 1 : bridge.revision;
            bridges_[bridge_id] = bridge;
            emitted = bridge;
        }

        panel_it->second.bridge_id = emitted.id;
        source_panel = panel_it->second;
        sync_bridge_metadata_locked(emitted);
        sync_panel_metadata_locked(source_panel);
        sync_workbench_metadata_locked();
        register_runtime_object_locked(emitted.id, WorkbenchObjectKind::Bridge, emitted.endpoint);
    }

    on_bridge_changed.emit(emitted);
    on_panel_changed.emit(source_panel);
    (void)record_audit(WorkbenchAuditSeverity::Info,
                       WorkbenchObjectKind::Bridge,
                       emitted.id,
                       "bridge",
                       "upsert",
                       "Upserted workbench bridge " + emitted.endpoint);
    return emitted.id;
}

Status Workbench::remove_bridge(const StableId& bridge_id) {
    WorkbenchBridgeState removed;
    std::optional<WorkbenchPanelState> source_panel;
    {
        std::lock_guard lock(mutex_);
        auto it = bridges_.find(bridge_id);
        if (it == bridges_.end()) {
            return Status::not_found("bridge not found", "ui.workbench");
        }

        removed = it->second;
        auto panel_it = panels_.find(removed.source_panel_id);
        if (panel_it != panels_.end()) {
            if (panel_it->second.bridge_id == bridge_id) {
                panel_it->second.bridge_id = {};
                for (const auto& [other_id, other] : bridges_) {
                    if (other_id != bridge_id && other.source_panel_id == removed.source_panel_id) {
                        panel_it->second.bridge_id = other_id;
                        break;
                    }
                }
            }
            source_panel = panel_it->second;
            sync_panel_metadata_locked(panel_it->second);
        }

        remove_object_metadata_locked(bridge_id);
        unregister_runtime_object_locked(bridge_id);
        bridges_.erase(it);
        sync_workbench_metadata_locked();
    }

    on_bridge_changed.emit(removed);
    if (source_panel.has_value()) {
        on_panel_changed.emit(source_panel.value());
    }
    return {};
}

Status Workbench::mark_bridge_health(const StableId& bridge_id,
                                     bool healthy,
                                     std::string_view message) {
    WorkbenchBridgeState emitted;
    {
        std::lock_guard lock(mutex_);
        auto it = bridges_.find(bridge_id);
        if (it == bridges_.end()) {
            return Status::not_found("bridge not found", "ui.workbench");
        }

        it->second.healthy = healthy;
        it->second.updated_at_ms = now_ms();
        it->second.revision = std::max<i64>(1, it->second.revision + 1);
        it->second.last_error = healthy ? std::string{} : std::string(message);
        emitted = it->second;
        sync_bridge_metadata_locked(emitted);
    }

    on_bridge_changed.emit(emitted);
    return {};
}

const WorkbenchBridgeState* Workbench::bridge(const StableId& bridge_id) const {
    std::lock_guard lock(mutex_);
    const auto it = bridges_.find(bridge_id);
    return it == bridges_.end() ? nullptr : &it->second;
}

std::vector<WorkbenchBridgeState> Workbench::bridges() const {
    std::lock_guard lock(mutex_);
    return sort_bridges(bridges_);
}

std::vector<WorkbenchBridgeState> Workbench::bridges_for_panel(const StableId& panel_id) const {
    std::lock_guard lock(mutex_);
    auto out = sort_bridges(bridges_);
    out.erase(std::remove_if(out.begin(), out.end(), [&](const auto& bridge_state) {
        return bridge_state.source_panel_id != panel_id;
    }), out.end());
    return out;
}

Result<StableId> Workbench::register_task(WorkbenchTaskStateInfo task) {
    if (task.id.is_nil()) {
        task.id = StableId::generate();
    }
    if (task.created_at_ms <= 0) {
        task.created_at_ms = now_ms();
    }
    if (task.updated_at_ms <= 0) {
        task.updated_at_ms = task.created_at_ms;
    }
    if ((task.state == WorkbenchTaskState::Completed ||
         task.state == WorkbenchTaskState::Failed ||
         task.state == WorkbenchTaskState::Cancelled) &&
        task.completed_at_ms <= 0) {
        task.completed_at_ms = task.updated_at_ms;
    }

    {
        std::lock_guard lock(mutex_);
        if (tasks_.find(task.id) != tasks_.end()) {
            return Status(StatusCode::AlreadyExists, "task id already exists", "ui.workbench");
        }
        tasks_[task.id] = task;
        sync_task_metadata_locked(task);
        sync_workbench_metadata_locked();
        register_runtime_object_locked(task.id, WorkbenchObjectKind::Task, task.name);
    }

    on_task_changed.emit(task);
    (void)record_audit(WorkbenchAuditSeverity::Info,
                       WorkbenchObjectKind::Task,
                       task.id,
                       "task",
                       "register",
                       "Registered workbench task " + task.name);
    return task.id;
}

Status Workbench::update_task_state(const StableId& task_id,
                                    WorkbenchTaskState state,
                                    f32 progress,
                                    std::string_view detail,
                                    std::string_view last_error) {
    WorkbenchTaskStateInfo emitted;
    {
        std::lock_guard lock(mutex_);
        auto it = tasks_.find(task_id);
        if (it == tasks_.end()) {
            return Status::not_found("task not found", "ui.workbench");
        }

        it->second.state = state;
        it->second.progress = std::clamp(progress, 0.0f, 1.0f);
        if (!detail.empty() || state == WorkbenchTaskState::Queued) {
            it->second.detail = std::string(detail);
        }
        it->second.last_error = std::string(last_error);
        it->second.updated_at_ms = now_ms();
        if (state == WorkbenchTaskState::Completed ||
            state == WorkbenchTaskState::Failed ||
            state == WorkbenchTaskState::Cancelled) {
            it->second.completed_at_ms = it->second.updated_at_ms;
        } else {
            it->second.completed_at_ms = 0;
        }
        emitted = it->second;
        sync_task_metadata_locked(emitted);
    }

    on_task_changed.emit(emitted);
    return {};
}

Status Workbench::remove_task(const StableId& task_id) {
    WorkbenchTaskStateInfo removed;
    {
        std::lock_guard lock(mutex_);
        auto it = tasks_.find(task_id);
        if (it == tasks_.end()) {
            return Status::not_found("task not found", "ui.workbench");
        }
        removed = it->second;
        remove_object_metadata_locked(task_id);
        unregister_runtime_object_locked(task_id);
        tasks_.erase(it);
        sync_workbench_metadata_locked();
    }

    on_task_changed.emit(removed);
    return {};
}

const WorkbenchTaskStateInfo* Workbench::task(const StableId& task_id) const {
    std::lock_guard lock(mutex_);
    const auto it = tasks_.find(task_id);
    return it == tasks_.end() ? nullptr : &it->second;
}

std::vector<WorkbenchTaskStateInfo> Workbench::tasks() const {
    std::lock_guard lock(mutex_);
    return sort_tasks(tasks_);
}

std::vector<WorkbenchTaskStateInfo> Workbench::tasks_for_panel(const StableId& panel_id) const {
    std::lock_guard lock(mutex_);
    auto out = sort_tasks(tasks_);
    out.erase(std::remove_if(out.begin(), out.end(), [&](const auto& task_state) {
        return std::find(task_state.scope_panel_ids.begin(),
                         task_state.scope_panel_ids.end(),
                         panel_id) == task_state.scope_panel_ids.end();
    }), out.end());
    return out;
}

WorkbenchAuditRecord Workbench::record_audit(WorkbenchAuditSeverity severity,
                                             WorkbenchObjectKind object_kind,
                                             const StableId& object_id,
                                             std::string_view category,
                                             std::string_view action,
                                             std::string_view message) {
    WorkbenchAuditRecord audit;
    {
        std::lock_guard lock(mutex_);
        audit.sequence = next_audit_sequence_++;
        audit.timestamp_ms = now_ms();
        audit.severity = severity;
        audit.object_kind = object_kind;
        audit.object_id = object_id;
        audit.category = std::string(category);
        audit.action = std::string(action);
        audit.message = std::string(message);

        audits_.push_back(audit);
        if (options_.max_audit_records > 0 &&
            static_cast<i32>(audits_.size()) > options_.max_audit_records) {
            audits_.erase(audits_.begin(),
                          audits_.begin() + (audits_.size() - options_.max_audit_records));
        }
        sync_workbench_metadata_locked();
    }

    on_audit_recorded.emit(audit);
    return audit;
}

std::vector<WorkbenchAuditRecord> Workbench::audit_records() const {
    std::lock_guard lock(mutex_);
    return audits_;
}

WorkbenchDiagnosticReport Workbench::diagnose() const {
    std::lock_guard lock(mutex_);

    WorkbenchDiagnosticReport report;
    report.report_id = StableId::generate();
    report.generated_at_ms = now_ms();
    report.layout_revision = layout_revision_;

    const auto report_dock_tree_issue = [&](WorkbenchDiagnosticSeverity severity,
                                            std::string_view code,
                                            std::string message) {
        append_diagnostic_issue(report,
                                severity,
                                WorkbenchRecoveryActionKind::RebuildDockTree,
                                WorkbenchObjectKind::Workbench,
                                id_,
                                code,
                                std::move(message));
    };

    std::unordered_map<StableId, i32, StableIdHash> docked_panel_reference_counts;

    const bool root_present =
        !root_dock_node_id_.is_nil() && dock_nodes_.find(root_dock_node_id_) != dock_nodes_.end();
    if (!root_present) {
        report_dock_tree_issue(WorkbenchDiagnosticSeverity::Critical,
                               "dock.root_missing",
                               "Workbench root dock node is missing");
    } else {
        std::set<StableId> visiting_nodes;
        std::set<StableId> visited_nodes;

        auto visit_dock_node = [&](auto&& self,
                                   const StableId& node_id,
                                   const StableId& expected_parent_id) -> void {
            const auto node_it = dock_nodes_.find(node_id);
            if (node_it == dock_nodes_.end()) {
                report_dock_tree_issue(WorkbenchDiagnosticSeverity::Error,
                                       "dock.child_missing",
                                       "Dock tree references a missing child node");
                return;
            }
            if (visiting_nodes.contains(node_id)) {
                report_dock_tree_issue(WorkbenchDiagnosticSeverity::Critical,
                                       "dock.cycle_detected",
                                       "Dock tree contains a cycle at node " + node_id.to_string());
                return;
            }
            if (visited_nodes.contains(node_id)) {
                report_dock_tree_issue(WorkbenchDiagnosticSeverity::Error,
                                       "dock.node_reused",
                                       "Dock node is referenced multiple times: " + node_id.to_string());
                return;
            }

            visiting_nodes.insert(node_id);
            visited_nodes.insert(node_id);

            const auto& node = node_it->second;
            if (node.parent_id != expected_parent_id) {
                report_dock_tree_issue(WorkbenchDiagnosticSeverity::Error,
                                       "dock.parent_mismatch",
                                       "Dock node parent link is inconsistent for node " +
                                           node_id.to_string());
            }

            if (node.kind == WorkbenchDockNodeKind::Stack) {
                if (!node.first_child_id.is_nil() || !node.second_child_id.is_nil()) {
                    report_dock_tree_issue(WorkbenchDiagnosticSeverity::Error,
                                           "dock.stack_children_set",
                                           "Stack node unexpectedly references split children: " +
                                               node_id.to_string());
                }

                if (!node.panel_ids.empty() && node.active_panel_id.is_nil()) {
                    append_diagnostic_issue(report,
                                            WorkbenchDiagnosticSeverity::Warning,
                                            WorkbenchRecoveryActionKind::RebuildDockTree,
                                            WorkbenchObjectKind::DockNode,
                                            node_id,
                                            "dock.active_panel_missing",
                                            "Tab stack has panels but no active panel: " +
                                                node_id.to_string());
                }

                std::unordered_set<StableId, StableIdHash> stack_panel_ids;
                for (const auto panel_id : node.panel_ids) {
                    if (panel_id.is_nil()) {
                        report_dock_tree_issue(WorkbenchDiagnosticSeverity::Error,
                                               "dock.stack_panel_nil",
                                               "Stack node contains a nil panel reference");
                        continue;
                    }

                    const bool duplicate_in_stack = !stack_panel_ids.insert(panel_id).second;

                    const auto panel_it = panels_.find(panel_id);
                    if (panel_it == panels_.end()) {
                        report_dock_tree_issue(WorkbenchDiagnosticSeverity::Error,
                                               "dock.stack_panel_missing",
                                               "Stack node references a missing panel " +
                                                   panel_id.to_string());
                        continue;
                    }
                    ++docked_panel_reference_counts[panel_id];

                    if (duplicate_in_stack) {
                        append_diagnostic_issue(report,
                                                WorkbenchDiagnosticSeverity::Error,
                                                WorkbenchRecoveryActionKind::RebuildDockTree,
                                                WorkbenchObjectKind::Panel,
                                                panel_id,
                                                "dock.stack_panel_duplicate",
                                                "Stack node contains duplicate panel reference: " +
                                                    panel_it->second.panel_key);
                    }
                    if (panel_it->second.dock_node_id != node_id) {
                        report_dock_tree_issue(WorkbenchDiagnosticSeverity::Error,
                                               "dock.stack_panel_mismatch",
                                               "Stack membership is inconsistent for panel " +
                                                   panel_it->second.panel_key);
                    }
                }
                if (!node.active_panel_id.is_nil() &&
                    !stable_id_vector_contains(node.panel_ids, node.active_panel_id)) {
                    report_dock_tree_issue(WorkbenchDiagnosticSeverity::Warning,
                                           "dock.active_panel_invalid",
                                           "Tab stack active panel is not present in the stack");
                }
            } else {
                if (!node.panel_ids.empty() || !node.active_panel_id.is_nil()) {
                    report_dock_tree_issue(WorkbenchDiagnosticSeverity::Error,
                                           "dock.split_contains_tabs",
                                           "Split node contains tab state: " + node_id.to_string());
                }
                if (node.first_child_id.is_nil() || node.second_child_id.is_nil()) {
                    report_dock_tree_issue(WorkbenchDiagnosticSeverity::Critical,
                                           "dock.split_child_missing",
                                           "Split node is missing a child: " + node_id.to_string());
                } else if (node.first_child_id == node.second_child_id) {
                    report_dock_tree_issue(WorkbenchDiagnosticSeverity::Critical,
                                           "dock.split_child_duplicate",
                                           "Split node references the same child twice: " +
                                               node_id.to_string());
                } else {
                    self(self, node.first_child_id, node_id);
                    self(self, node.second_child_id, node_id);
                }
            }

            visiting_nodes.erase(node_id);
        };

        visit_dock_node(visit_dock_node, root_dock_node_id_, {});

        for (const auto& [dock_node_id, node_state] : dock_nodes_) {
            (void)node_state;
            if (!visited_nodes.contains(dock_node_id)) {
                report_dock_tree_issue(WorkbenchDiagnosticSeverity::Error,
                                       "dock.node_orphaned",
                                       "Dock node is unreachable from the root: " +
                                           dock_node_id.to_string());
            }
        }
    }

    i32 focused_panel_flag_count = 0;
    bool focused_panel_id_points_to_focusable_panel = false;
    for (const auto& [panel_id, panel] : panels_) {
        if (panel.focused) {
            ++focused_panel_flag_count;
            if (focused_panel_id_ != panel_id) {
                append_diagnostic_issue(report,
                                        WorkbenchDiagnosticSeverity::Error,
                                        WorkbenchRecoveryActionKind::RebuildDockTree,
                                        WorkbenchObjectKind::Panel,
                                        panel_id,
                                        "panel.focus_mismatch",
                                        "Panel focus flag does not match the workbench focused panel: " +
                                            panel.panel_key);
            }
            if (!panel_can_receive_focus(panel)) {
                append_diagnostic_issue(report,
                                        WorkbenchDiagnosticSeverity::Error,
                                        WorkbenchRecoveryActionKind::RebuildDockTree,
                                        WorkbenchObjectKind::Panel,
                                        panel_id,
                                        "panel.focus_unreceivable",
                                        "Panel is focused but cannot receive focus: " +
                                            panel.panel_key);
            }
        }

        if (panel.lifecycle == WorkbenchPanelLifecycle::Docked &&
            !panel.policy.dockable) {
            report_dock_tree_issue(WorkbenchDiagnosticSeverity::Error,
                                   "panel.lifecycle_dock_disallowed",
                                   "Docked panel violates dock policy: " + panel.panel_key);
        }
        if (panel.lifecycle == WorkbenchPanelLifecycle::Floating &&
            !panel.policy.floatable) {
            report_dock_tree_issue(WorkbenchDiagnosticSeverity::Error,
                                   "panel.lifecycle_float_disallowed",
                                   "Floating panel violates float policy: " + panel.panel_key);
        }

        const bool hidden_lifecycle = panel_lifecycle_uses_hidden_state(panel.lifecycle);
        if (hidden_lifecycle && panel.visible) {
            append_diagnostic_issue(report,
                                    WorkbenchDiagnosticSeverity::Error,
                                    WorkbenchRecoveryActionKind::RebuildDockTree,
                                    WorkbenchObjectKind::Panel,
                                    panel_id,
                                    "panel.lifecycle_hidden_visible",
                                    "Hidden lifecycle panel is still visible: " + panel.panel_key);
        }
        if (hidden_lifecycle && panel.focused) {
            append_diagnostic_issue(report,
                                    WorkbenchDiagnosticSeverity::Error,
                                    WorkbenchRecoveryActionKind::RebuildDockTree,
                                    WorkbenchObjectKind::Panel,
                                    panel_id,
                                    "panel.lifecycle_hidden_focused",
                                    "Hidden lifecycle panel still owns focus: " + panel.panel_key);
        }

        if (panel.lifecycle == WorkbenchPanelLifecycle::Docked &&
            (panel.dock_node_id.is_nil() || dock_nodes_.find(panel.dock_node_id) == dock_nodes_.end())) {
            append_diagnostic_issue(report,
                                    WorkbenchDiagnosticSeverity::Error,
                                    WorkbenchRecoveryActionKind::RedockPanel,
                                    WorkbenchObjectKind::Panel,
                                    panel_id,
                                    "panel.dock_node_missing",
                                    "Docked panel is missing its dock node");
            continue;
        }

        if (panel.lifecycle == WorkbenchPanelLifecycle::Docked) {
            const auto node_it = dock_nodes_.find(panel.dock_node_id);
            if (node_it != dock_nodes_.end() && node_it->second.kind != WorkbenchDockNodeKind::Stack) {
                append_diagnostic_issue(report,
                                        WorkbenchDiagnosticSeverity::Error,
                                        WorkbenchRecoveryActionKind::RedockPanel,
                                        WorkbenchObjectKind::Panel,
                                        panel_id,
                                        "panel.dock_node_not_stack",
                                        "Docked panel is attached to a non-stack dock node");
                continue;
            }
            if (node_it != dock_nodes_.end() &&
                !stable_id_vector_contains(node_it->second.panel_ids, panel_id)) {
                append_diagnostic_issue(report,
                                        WorkbenchDiagnosticSeverity::Error,
                                        WorkbenchRecoveryActionKind::RedockPanel,
                                        WorkbenchObjectKind::Panel,
                                        panel_id,
                                        "panel.tab_membership_missing",
                                        "Docked panel is not present in its tab stack");
            }
            const auto reference_count = docked_panel_reference_counts.find(panel_id);
            if (reference_count != docked_panel_reference_counts.end() &&
                reference_count->second > 1) {
                append_diagnostic_issue(report,
                                        WorkbenchDiagnosticSeverity::Error,
                                        WorkbenchRecoveryActionKind::RebuildDockTree,
                                        WorkbenchObjectKind::Panel,
                                        panel_id,
                                        "panel.tab_membership_duplicate",
                                        "Docked panel appears more than once in dock stacks: " +
                                            panel.panel_key);
            }
        } else if (!panel.dock_node_id.is_nil()) {
            report_dock_tree_issue(WorkbenchDiagnosticSeverity::Error,
                                   "panel.lifecycle_dock_link_stale",
                                   "Non-docked panel still references a dock node: " +
                                       panel.panel_key);
        }

        if (focused_panel_id_ == panel_id) {
            focused_panel_id_points_to_focusable_panel = panel_can_receive_focus(panel);
            if (!focused_panel_id_points_to_focusable_panel) {
                append_diagnostic_issue(report,
                                        WorkbenchDiagnosticSeverity::Error,
                                        WorkbenchRecoveryActionKind::RebuildDockTree,
                                        WorkbenchObjectKind::Panel,
                                        panel_id,
                                        "focus.panel_unfocusable",
                                        "Workbench focused panel cannot receive focus: " +
                                            panel.panel_key);
            } else if (!panel.focused) {
                append_diagnostic_issue(report,
                                        WorkbenchDiagnosticSeverity::Error,
                                        WorkbenchRecoveryActionKind::RebuildDockTree,
                                        WorkbenchObjectKind::Panel,
                                        panel_id,
                                        "focus.flag_missing",
                                        "Workbench focused panel is missing its focused flag: " +
                                            panel.panel_key);
            }
        }
    }

    if (!focused_panel_id_.is_nil() && panels_.find(focused_panel_id_) == panels_.end()) {
        append_diagnostic_issue(report,
                                WorkbenchDiagnosticSeverity::Critical,
                                WorkbenchRecoveryActionKind::RebuildDockTree,
                                WorkbenchObjectKind::Workbench,
                                id_,
                                "focus.panel_missing",
                                "Workbench focused panel is missing from the panel registry");
    }
    if (focused_panel_flag_count > 1) {
        append_diagnostic_issue(report,
                                WorkbenchDiagnosticSeverity::Error,
                                WorkbenchRecoveryActionKind::RebuildDockTree,
                                WorkbenchObjectKind::Workbench,
                                id_,
                                "focus.multiple_panels",
                                "More than one panel is marked focused");
    }
    if (!focused_panel_id_.is_nil() &&
        focused_panel_id_points_to_focusable_panel &&
        focused_panel_flag_count == 0) {
        append_diagnostic_issue(report,
                                WorkbenchDiagnosticSeverity::Error,
                                WorkbenchRecoveryActionKind::RebuildDockTree,
                                WorkbenchObjectKind::Workbench,
                                id_,
                                "focus.no_panel_flagged",
                                "Workbench focused panel is set but no panel carries the focus flag");
    }

    for (const auto& [bridge_id, bridge_state] : bridges_) {
        if (panels_.find(bridge_state.source_panel_id) == panels_.end()) {
            append_diagnostic_issue(report,
                                    WorkbenchDiagnosticSeverity::Critical,
                                    WorkbenchRecoveryActionKind::DropBrokenBridge,
                                    WorkbenchObjectKind::Bridge,
                                    bridge_id,
                                    "bridge.source_panel_missing",
                                    "Bridge source panel is missing");
            continue;
        }

        if (!bridge_state.healthy) {
            append_diagnostic_issue(report,
                                    WorkbenchDiagnosticSeverity::Warning,
                                    WorkbenchRecoveryActionKind::DropBrokenBridge,
                                    WorkbenchObjectKind::Bridge,
                                    bridge_id,
                                    "bridge.unhealthy",
                                    bridge_state.last_error.empty()
                                        ? std::string("Bridge reported unhealthy state")
                                        : bridge_state.last_error);
        }

        if (!bridge_state.target_object_id.is_nil() &&
            registry_ != nullptr &&
            !registry_->contains(bridge_state.target_object_id)) {
            append_diagnostic_issue(report,
                                    WorkbenchDiagnosticSeverity::Error,
                                    WorkbenchRecoveryActionKind::DropBrokenBridge,
                                    WorkbenchObjectKind::Bridge,
                                    bridge_id,
                                    "bridge.target_missing",
                                    "Bridge target object is not registered");
        }
    }

    for (const auto& [task_id, task_state] : tasks_) {
        if (task_state.state != WorkbenchTaskState::Failed) {
            continue;
        }

        append_diagnostic_issue(report,
                                task_state.retryable
                                    ? WorkbenchDiagnosticSeverity::Warning
                                    : WorkbenchDiagnosticSeverity::Error,
                                task_state.retryable
                                    ? WorkbenchRecoveryActionKind::RetryTask
                                    : WorkbenchRecoveryActionKind::None,
                                WorkbenchObjectKind::Task,
                                task_id,
                                task_state.retryable ? "task.failed.retryable" : "task.failed",
                                task_state.last_error.empty()
                                    ? std::string("Task failed")
                                    : task_state.last_error);
    }

    return report;
}

WorkbenchRecoveryPlan Workbench::build_recovery_plan(const WorkbenchDiagnosticReport& report) const {
    WorkbenchRecoveryPlan plan;
    plan.plan_id = StableId::generate();
    plan.report_id = report.report_id;

    std::set<std::pair<i32, StableId>> seen;
    for (const auto& issue : report.issues) {
        if (issue.suggested_action == WorkbenchRecoveryActionKind::None || issue.object_id.is_nil()) {
            continue;
        }

        const auto key = std::make_pair(static_cast<i32>(issue.suggested_action), issue.object_id);
        if (!seen.insert(key).second) {
            continue;
        }

        WorkbenchRecoveryAction action;
        action.kind = issue.suggested_action;
        action.subject_id = issue.object_id;
        action.note = issue.code;
        plan.actions.push_back(std::move(action));
    }

    return plan;
}

Status Workbench::apply_recovery_plan(const WorkbenchRecoveryPlan& plan,
                                      WorkbenchDockTreeRecoveryDiff* dock_tree_recovery_diff) {
    bool rebuild_executed = false;
    if (dock_tree_recovery_diff != nullptr) {
        *dock_tree_recovery_diff = {};
    }
    if (std::any_of(plan.actions.begin(), plan.actions.end(), [](const auto& action) {
            return action.kind == WorkbenchRecoveryActionKind::RetryTask;
        })) {
        return Status::failed_precondition(
            "task retry recovery requires WorkbenchSession automation replay",
            "ui.workbench");
    }
    if (std::any_of(plan.actions.begin(), plan.actions.end(), [](const auto& action) {
            return action.kind == WorkbenchRecoveryActionKind::RebuildDockTree;
        })) {
        std::vector<WorkbenchPanelState> changed_panels;
        WorkbenchDockTreeRecoveryDiff recovery_diff;
        {
            std::lock_guard lock(mutex_);
            auto status = rebuild_dock_tree_locked(&changed_panels, &recovery_diff);
            if (!status.ok()) {
                return status;
            }
        }
        for (const auto& panel_state : changed_panels) {
            on_panel_changed.emit(panel_state);
        }
        rebuild_executed = true;
        if (dock_tree_recovery_diff != nullptr) {
            *dock_tree_recovery_diff = std::move(recovery_diff);
        }
    }

    for (const auto& action : plan.actions) {
        switch (action.kind) {
            case WorkbenchRecoveryActionKind::DropBrokenBridge: {
                auto status = remove_bridge(action.subject_id);
                if (!status.ok()) {
                    return status;
                }
                break;
            }
            case WorkbenchRecoveryActionKind::RetryTask: {
                break;
            }
            case WorkbenchRecoveryActionKind::RedockPanel: {
                if (rebuild_executed) {
                    break;
                }
                auto result = dock_panel(action.subject_id, WorkbenchDockPlacement::Root);
                if (!result.ok()) {
                    return result.error();
                }
                break;
            }
            case WorkbenchRecoveryActionKind::RebuildDockTree:
                break;
            case WorkbenchRecoveryActionKind::None:
            default:
                break;
        }
    }

    (void)record_audit(WorkbenchAuditSeverity::Info,
                       WorkbenchObjectKind::Workbench,
                       id_,
                       "recovery",
                       "apply",
                       dock_tree_recovery_diff == nullptr
                           ? std::string("Applied workbench recovery plan")
                           : summarize_dock_tree_recovery_diff(*dock_tree_recovery_diff));
    return {};
}

Result<WorkbenchLayoutSnapshot> Workbench::capture_snapshot(std::string_view label) const {
    std::lock_guard lock(mutex_);

    WorkbenchLayoutSnapshot snapshot;
    snapshot.snapshot_id = StableId::generate();
    snapshot.schema_version = options_.schema_version;
    snapshot.label = std::string(label);
    snapshot.workspace_key = options_.workspace_key;
    snapshot.captured_at_ms = now_ms();
    snapshot.revision = layout_revision_;
    snapshot.root_dock_node_id = root_dock_node_id_;
    snapshot.focused_panel_id = focused_panel_id_;
    snapshot.panels = sort_panels(panels_);
    collect_nodes_preorder(dock_nodes_, root_dock_node_id_, snapshot.dock_nodes);
    snapshot.bridges = sort_bridges(bridges_);
    return snapshot;
}

Result<std::string> Workbench::serialize_snapshot(const WorkbenchLayoutSnapshot& snapshot) const {
    JsonWriter writer;
    writer.begin_object();
    writer.write("snapshot_id", stable_id_to_string(snapshot.snapshot_id));
    writer.write("schema_version", snapshot.schema_version.to_string());
    writer.write("label", snapshot.label);
    writer.write("workspace_key", snapshot.workspace_key);
    writer.write("captured_at_ms", snapshot.captured_at_ms);
    writer.write("revision", snapshot.revision);
    writer.write("root_dock_node_id", stable_id_to_string(snapshot.root_dock_node_id));
    writer.write("focused_panel_id", stable_id_to_string(snapshot.focused_panel_id));

    writer.key("panels");
    writer.begin_array();
    for (const auto& panel_state : snapshot.panels) {
        write_panel(writer, panel_state);
    }
    writer.end_array();

    writer.key("dock_nodes");
    writer.begin_array();
    for (const auto& node_state : snapshot.dock_nodes) {
        write_dock_node(writer, node_state);
    }
    writer.end_array();

    writer.key("bridges");
    writer.begin_array();
    for (const auto& bridge_state : snapshot.bridges) {
        write_bridge(writer, bridge_state);
    }
    writer.end_array();

    writer.end_object();
    return writer.to_string();
}

Result<WorkbenchLayoutSnapshot> Workbench::deserialize_snapshot(std::string_view json) const {
    JsonReader reader(json);
    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error("snapshot JSON must start with an object", "ui.workbench");
    }

    WorkbenchLayoutSnapshot snapshot;
    snapshot.schema_version = options_.schema_version;
    snapshot.workspace_key = options_.workspace_key;
    snapshot.captured_at_ms = now_ms();

    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("snapshot expected key", "ui.workbench");
        }

        const std::string key(reader.string_value());
        if (key == "snapshot_id") {
            auto value = read_string(reader, "snapshot_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), snapshot.snapshot_id, "ui.workbench"));
        } else if (key == "schema_version") {
            auto value = read_string(reader, "schema_version must be a string");
            if (!value.ok()) return value.error();
            auto version = SemanticVersion::parse(value.value(), "ui.workbench");
            if (!version.ok()) return version.error();
            snapshot.schema_version = version.value();
        } else if (key == "label") {
            auto value = read_string(reader, "label must be a string");
            if (!value.ok()) return value.error();
            snapshot.label = std::move(value.value());
        } else if (key == "workspace_key") {
            auto value = read_string(reader, "workspace_key must be a string");
            if (!value.ok()) return value.error();
            snapshot.workspace_key = std::move(value.value());
        } else if (key == "captured_at_ms") {
            auto value = read_i64(reader, "captured_at_ms must be a number");
            if (!value.ok()) return value.error();
            snapshot.captured_at_ms = value.value();
        } else if (key == "revision") {
            auto value = read_i64(reader, "revision must be a number");
            if (!value.ok()) return value.error();
            snapshot.revision = value.value();
        } else if (key == "root_dock_node_id") {
            auto value = read_string(reader, "root_dock_node_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), snapshot.root_dock_node_id, "ui.workbench"));
        } else if (key == "focused_panel_id") {
            auto value = read_string(reader, "focused_panel_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), snapshot.focused_panel_id, "ui.workbench"));
        } else if (key == "panels") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("panels must be an array", "ui.workbench");
            }
            while (true) {
                const auto item = reader.next();
                if (item == Token::ArrayEnd) {
                    break;
                }
                if (item != Token::ObjectBegin) {
                    return Status::parse_error("panel entries must be objects", "ui.workbench");
                }
                auto panel_state = parse_panel(reader);
                if (!panel_state.ok()) return panel_state.error();
                snapshot.panels.push_back(std::move(panel_state.value()));
            }
        } else if (key == "dock_nodes") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("dock_nodes must be an array", "ui.workbench");
            }
            while (true) {
                const auto item = reader.next();
                if (item == Token::ArrayEnd) {
                    break;
                }
                if (item != Token::ObjectBegin) {
                    return Status::parse_error("dock node entries must be objects", "ui.workbench");
                }
                auto node_state = parse_dock_node(reader);
                if (!node_state.ok()) return node_state.error();
                snapshot.dock_nodes.push_back(std::move(node_state.value()));
            }
        } else if (key == "bridges") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("bridges must be an array", "ui.workbench");
            }
            while (true) {
                const auto item = reader.next();
                if (item == Token::ArrayEnd) {
                    break;
                }
                if (item != Token::ObjectBegin) {
                    return Status::parse_error("bridge entries must be objects", "ui.workbench");
                }
                auto bridge_state = parse_bridge(reader);
                if (!bridge_state.ok()) return bridge_state.error();
                snapshot.bridges.push_back(std::move(bridge_state.value()));
            }
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }

    return snapshot;
}

Status Workbench::restore_snapshot(const WorkbenchLayoutSnapshot& snapshot, bool push_undo_command) {
    if (push_undo_command) {
        UndoStack* undo_stack = nullptr;
        auto before = capture_snapshot("before_restore");
        if (!before.ok()) {
            return before.error();
        }
        {
            std::lock_guard lock(mutex_);
            undo_stack = undo_stack_;
        }
        if (undo_stack != nullptr) {
            undo_stack->push(std::make_unique<RestoreSnapshotUndoCommand>(this,
                                                                         before.value(),
                                                                         snapshot));
            return {};
        }
    }

    std::vector<WorkbenchPanelState> changed_panels;
    {
        std::lock_guard lock(mutex_);
        auto status = restore_snapshot_locked(snapshot);
        if (!status.ok()) {
            return status;
        }
        changed_panels = sort_panels(panels_);
    }

    for (const auto& panel_state : changed_panels) {
        on_panel_changed.emit(panel_state);
    }
    (void)record_audit(WorkbenchAuditSeverity::Info,
                       WorkbenchObjectKind::Workbench,
                       id_,
                       "layout",
                       "restore_snapshot",
                       snapshot.label.empty()
                           ? "Restored workbench snapshot"
                           : "Restored workbench snapshot " + snapshot.label);
    return {};
}

void Workbench::ensure_root_node_locked() {
    if (!root_dock_node_id_.is_nil() && dock_nodes_.find(root_dock_node_id_) != dock_nodes_.end()) {
        return;
    }

    WorkbenchDockNodeState root;
    root.id = StableId::generate();
    root.kind = WorkbenchDockNodeKind::Stack;
    root.bounds = {0.0f, 0.0f, 1.0f, 1.0f};
    root_dock_node_id_ = root.id;
    dock_nodes_[root.id] = root;
    register_runtime_object_locked(root.id, WorkbenchObjectKind::DockNode, "root");
}

StableId Workbench::first_leaf_locked(const StableId& node_id) const {
    const auto it = dock_nodes_.find(node_id);
    if (it == dock_nodes_.end()) {
        return {};
    }
    if (it->second.kind == WorkbenchDockNodeKind::Stack) {
        return node_id;
    }

    auto first = first_leaf_locked(it->second.first_child_id);
    if (!first.is_nil()) {
        return first;
    }
    return first_leaf_locked(it->second.second_child_id);
}

Status Workbench::detach_panel_from_layout_locked(const StableId& panel_id) {
    auto panel_it = panels_.find(panel_id);
    if (panel_it == panels_.end()) {
        return Status::not_found("panel not found", "ui.workbench");
    }

    const auto dock_node_id = panel_it->second.dock_node_id;
    if (dock_node_id.is_nil()) {
        return {};
    }

    auto node_it = dock_nodes_.find(dock_node_id);
    if (node_it == dock_nodes_.end()) {
        panel_it->second.dock_node_id = {};
        return {};
    }

    auto& panel_ids = node_it->second.panel_ids;
    panel_ids.erase(std::remove(panel_ids.begin(), panel_ids.end(), panel_id), panel_ids.end());
    if (node_it->second.active_panel_id == panel_id) {
        node_it->second.active_panel_id = panel_ids.empty() ? StableId{} : panel_ids.front();
    }

    panel_it->second.dock_node_id = {};
    collapse_if_empty_locked(dock_node_id);
    recompute_layout_bounds_locked();
    return {};
}

Result<void> Workbench::attach_panel_to_leaf_locked(const StableId& panel_id,
                                                    const StableId& dock_node_id,
                                                    i32 index) {
    auto panel_it = panels_.find(panel_id);
    if (panel_it == panels_.end()) {
        return Status::not_found("panel not found", "ui.workbench");
    }

    auto node_it = dock_nodes_.find(dock_node_id);
    if (node_it == dock_nodes_.end()) {
        return Status::not_found("dock node not found", "ui.workbench");
    }
    if (node_it->second.kind != WorkbenchDockNodeKind::Stack) {
        return Status::failed_precondition("dock node is not a stack", "ui.workbench");
    }

    auto& ids = node_it->second.panel_ids;
    ids.erase(std::remove(ids.begin(), ids.end(), panel_id), ids.end());
    const auto insert_index = (index < 0 || index >= static_cast<i32>(ids.size()))
        ? static_cast<i32>(ids.size())
        : index;
    ids.insert(ids.begin() + insert_index, panel_id);
    node_it->second.active_panel_id = panel_id;

    panel_it->second.dock_node_id = dock_node_id;
    panel_it->second.lifecycle = WorkbenchPanelLifecycle::Docked;
    panel_it->second.bounds = node_it->second.bounds;

    recompute_layout_bounds_locked();
    return {};
}

void Workbench::collapse_if_empty_locked(const StableId& dock_node_id) {
    auto node_it = dock_nodes_.find(dock_node_id);
    if (node_it == dock_nodes_.end() || node_it->second.kind != WorkbenchDockNodeKind::Stack) {
        return;
    }
    if (!node_it->second.panel_ids.empty()) {
        return;
    }
    if (node_it->second.parent_id.is_nil()) {
        node_it->second.active_panel_id = {};
        return;
    }

    const StableId parent_id = node_it->second.parent_id;
    auto parent_it = dock_nodes_.find(parent_id);
    if (parent_it == dock_nodes_.end()) {
        node_it->second.parent_id = {};
        return;
    }

    const StableId sibling_id =
        parent_it->second.first_child_id == dock_node_id
            ? parent_it->second.second_child_id
            : parent_it->second.first_child_id;

    if (sibling_id.is_nil()) {
        dock_nodes_.erase(parent_it);
        ensure_root_node_locked();
        return;
    }

    auto sibling_it = dock_nodes_.find(sibling_id);
    if (sibling_it == dock_nodes_.end()) {
        dock_nodes_.erase(parent_it);
        ensure_root_node_locked();
        return;
    }

    const StableId grand_parent_id = parent_it->second.parent_id;
    if (grand_parent_id.is_nil()) {
        root_dock_node_id_ = sibling_id;
        sibling_it->second.parent_id = {};
    } else {
        auto grand_parent_it = dock_nodes_.find(grand_parent_id);
        if (grand_parent_it != dock_nodes_.end()) {
            if (grand_parent_it->second.first_child_id == parent_id) {
                grand_parent_it->second.first_child_id = sibling_id;
            } else if (grand_parent_it->second.second_child_id == parent_id) {
                grand_parent_it->second.second_child_id = sibling_id;
            }
        }
        sibling_it->second.parent_id = grand_parent_id;
    }

    unregister_runtime_object_locked(parent_id);
    unregister_runtime_object_locked(dock_node_id);
    remove_object_metadata_locked(parent_id);
    remove_object_metadata_locked(dock_node_id);

    dock_nodes_.erase(parent_it);
    dock_nodes_.erase(node_it);

    if (dock_nodes_.empty()) {
        ensure_root_node_locked();
    }
}

void Workbench::recompute_layout_bounds_locked() {
    ensure_root_node_locked();
    recompute_layout_bounds_recursive_locked(root_dock_node_id_, {0.0f, 0.0f, 1.0f, 1.0f});
}

void Workbench::recompute_layout_bounds_recursive_locked(const StableId& dock_node_id,
                                                         const WorkbenchRect& bounds) {
    auto node_it = dock_nodes_.find(dock_node_id);
    if (node_it == dock_nodes_.end()) {
        return;
    }

    node_it->second.bounds = bounds;
    if (node_it->second.kind == WorkbenchDockNodeKind::Stack) {
        for (const auto panel_id : node_it->second.panel_ids) {
            auto panel_it = panels_.find(panel_id);
            if (panel_it != panels_.end()) {
                panel_it->second.bounds = bounds;
            }
        }
        return;
    }

    WorkbenchRect first = bounds;
    WorkbenchRect second = bounds;
    const f32 ratio = clamp_ratio(node_it->second.split_ratio);
    if (node_it->second.split_axis == WorkbenchDockSplitAxis::Horizontal) {
        first.w = bounds.w * ratio;
        second.x = bounds.x + first.w;
        second.w = bounds.w - first.w;
    } else {
        first.h = bounds.h * ratio;
        second.y = bounds.y + first.h;
        second.h = bounds.h - first.h;
    }

    recompute_layout_bounds_recursive_locked(node_it->second.first_child_id, first);
    recompute_layout_bounds_recursive_locked(node_it->second.second_child_id, second);
}

void Workbench::bump_layout_revision_locked() {
    ++layout_revision_;
    recompute_layout_bounds_locked();
}

Status Workbench::rebuild_dock_tree_locked(std::vector<WorkbenchPanelState>* emitted_panels,
                                           WorkbenchDockTreeRecoveryDiff* recovery_diff) {
    DockTreeRecoverySnapshot before;
    before.root_dock_node_id = root_dock_node_id_;
    before.focused_panel_id = focused_panel_id_;
    before.panels = panels_;
    before.dock_nodes = dock_nodes_;

    std::vector<StableId> stale_node_ids;
    stale_node_ids.reserve(dock_nodes_.size());
    for (const auto& [dock_node_id, node_state] : dock_nodes_) {
        (void)node_state;
        stale_node_ids.push_back(dock_node_id);
    }

    for (const auto dock_node_id : stale_node_ids) {
        remove_object_metadata_locked(dock_node_id);
        unregister_runtime_object_locked(dock_node_id);
    }

    dock_nodes_.clear();
    root_dock_node_id_ = {};
    ensure_root_node_locked();

    auto& root_node = dock_nodes_.at(root_dock_node_id_);
    root_node.kind = WorkbenchDockNodeKind::Stack;
    root_node.parent_id = {};
    root_node.split_axis = WorkbenchDockSplitAxis::Horizontal;
    root_node.split_ratio = 0.5f;
    root_node.first_child_id = {};
    root_node.second_child_id = {};
    root_node.panel_ids.clear();
    root_node.active_panel_id = {};

    if (!focused_panel_id_.is_nil()) {
        const auto focused_it = panels_.find(focused_panel_id_);
        if (focused_it == panels_.end() ||
            focused_it->second.lifecycle == WorkbenchPanelLifecycle::Suspended ||
            focused_it->second.lifecycle == WorkbenchPanelLifecycle::Closed ||
            !focused_it->second.visible) {
            focused_panel_id_ = {};
        }
    }

    const auto ordered_panels = sort_panels(panels_);
    for (const auto& ordered_panel : ordered_panels) {
        auto panel_it = panels_.find(ordered_panel.id);
        if (panel_it == panels_.end()) {
            continue;
        }

        auto& panel = panel_it->second;
        panel.dock_node_id = {};
        panel.lifecycle = enforce_panel_policy_lifecycle(panel.lifecycle, panel.policy);

        if (panel.lifecycle == WorkbenchPanelLifecycle::Docked) {
            panel.dock_node_id = root_dock_node_id_;
            root_node.panel_ids.push_back(panel.id);
        } else if (panel.lifecycle == WorkbenchPanelLifecycle::Floating) {
            if (rect_is_empty(panel.bounds)) {
                panel.bounds = default_floating_panel_bounds();
            }
        } else if (panel.lifecycle == WorkbenchPanelLifecycle::Suspended ||
                   panel.lifecycle == WorkbenchPanelLifecycle::Closed) {
            panel.visible = false;
        }
    }

    if (!root_node.panel_ids.empty()) {
        const StableId fallback_focus_id = first_focusable_panel_id(root_node.panel_ids, panels_);
        if (focused_panel_id_.is_nil() ||
            !stable_id_vector_contains(root_node.panel_ids, focused_panel_id_) ||
            !panel_can_receive_focus(panels_.at(focused_panel_id_))) {
            focused_panel_id_ = fallback_focus_id;
        }
        root_node.active_panel_id = stable_id_vector_contains(root_node.panel_ids, focused_panel_id_)
            ? focused_panel_id_
            : fallback_focus_id;
    } else if (!focused_panel_id_.is_nil() && panels_.find(focused_panel_id_) == panels_.end()) {
        focused_panel_id_ = {};
    }

    bump_layout_revision_locked();

    for (auto& [panel_id, panel_state] : panels_) {
        panel_state.focused = (panel_id == focused_panel_id_);
        sync_panel_metadata_locked(panel_state);
    }
    sync_runtime_objects_locked();
    sync_workbench_metadata_locked();

    if (recovery_diff != nullptr) {
        DockTreeRecoverySnapshot after;
        after.root_dock_node_id = root_dock_node_id_;
        after.focused_panel_id = focused_panel_id_;
        after.panels = panels_;
        after.dock_nodes = dock_nodes_;
        *recovery_diff = build_dock_tree_recovery_diff(before, after, true, true);
    }

    if (emitted_panels != nullptr) {
        *emitted_panels = sort_panels(panels_);
    }
    return {};
}

void Workbench::sync_workbench_metadata_locked() const {
    if (metadata_store_ == nullptr) {
        return;
    }

    (void)metadata_store_->set(id_, "ui.workbench.workspace_key", options_.workspace_key, kMetadataDomain);
    (void)metadata_store_->set(id_, "ui.workbench.schema_version", options_.schema_version.to_string(), kMetadataDomain);
    (void)metadata_store_->set(id_, "ui.workbench.layout_revision", layout_revision_, kMetadataDomain);
    (void)metadata_store_->set(id_, "ui.workbench.panel_count", static_cast<i64>(panels_.size()), kMetadataDomain);
    (void)metadata_store_->set(id_, "ui.workbench.bridge_count", static_cast<i64>(bridges_.size()), kMetadataDomain);
    (void)metadata_store_->set(id_, "ui.workbench.task_count", static_cast<i64>(tasks_.size()), kMetadataDomain);
    (void)metadata_store_->set(id_, "ui.workbench.audit_count", static_cast<i64>(audits_.size()), kMetadataDomain);
    (void)metadata_store_->set(id_, "ui.workbench.root_dock_node_id", stable_id_to_string(root_dock_node_id_), kMetadataDomain);
}

void Workbench::sync_panel_metadata_locked(const WorkbenchPanelState& panel) const {
    if (metadata_store_ == nullptr) {
        return;
    }

    (void)metadata_store_->set(panel.id, "ui.workbench.panel_key", panel.panel_key, kMetadataDomain);
    (void)metadata_store_->set(panel.id, "ui.workbench.title", panel.title, kMetadataDomain);
    (void)metadata_store_->set(panel.id, "ui.workbench.workspace_key", panel.workspace_key, kMetadataDomain);
    (void)metadata_store_->set(panel.id, "ui.workbench.plugin_key", panel.plugin_key, kMetadataDomain);
    (void)metadata_store_->set(panel.id, "ui.workbench.lifecycle", static_cast<i64>(panel.lifecycle), kMetadataDomain);
    (void)metadata_store_->set(panel.id, "ui.workbench.visible", panel.visible, kMetadataDomain);
    (void)metadata_store_->set(panel.id, "ui.workbench.focused", panel.focused, kMetadataDomain);
    (void)metadata_store_->set(panel.id, "ui.workbench.dirty", panel.dirty, kMetadataDomain);
    (void)metadata_store_->set(panel.id, "ui.workbench.pinned", panel.pinned, kMetadataDomain);
    (void)metadata_store_->set(panel.id, "ui.workbench.dock_node_id", stable_id_to_string(panel.dock_node_id), kMetadataDomain);
    (void)metadata_store_->set(panel.id, "ui.workbench.bridge_id", stable_id_to_string(panel.bridge_id), kMetadataDomain);
    (void)metadata_store_->set(panel.id,
                               "ui.workbench.manifest.manifest_id",
                               stable_id_to_string(panel.governance.manifest_id),
                               kMetadataDomain);
    (void)metadata_store_->set(panel.id,
                               "ui.workbench.manifest.deployment_id",
                               stable_id_to_string(panel.governance.deployment_id),
                               kMetadataDomain);
    (void)metadata_store_->set(panel.id,
                               "ui.workbench.manifest.revision_id",
                               stable_id_to_string(panel.governance.revision_id),
                               kMetadataDomain);
    (void)metadata_store_->set(panel.id,
                               "ui.workbench.manifest.recovery_cycle_id",
                               stable_id_to_string(panel.governance.recovery_cycle_id),
                               kMetadataDomain);
    (void)metadata_store_->set(panel.id,
                               "ui.workbench.manifest.manifest_key",
                               panel.governance.manifest_key,
                               kMetadataDomain);
    (void)metadata_store_->set(panel.id,
                               "ui.workbench.manifest.version",
                               panel.governance.manifest_version,
                               kMetadataDomain);
    (void)metadata_store_->set(panel.id,
                               "ui.workbench.manifest.governance_bundle_path",
                               panel.governance.governance_bundle_path,
                               kMetadataDomain);
    (void)metadata_store_->set(panel.id,
                               "ui.workbench.manifest.applied_at_ms",
                               panel.governance.applied_at_ms,
                               kMetadataDomain);
}

void Workbench::sync_bridge_metadata_locked(const WorkbenchBridgeState& bridge) const {
    if (metadata_store_ == nullptr) {
        return;
    }

    (void)metadata_store_->set(bridge.id, "ui.workbench.source_panel_id", stable_id_to_string(bridge.source_panel_id), kMetadataDomain);
    (void)metadata_store_->set(bridge.id, "ui.workbench.target_object_id", stable_id_to_string(bridge.target_object_id), kMetadataDomain);
    (void)metadata_store_->set(bridge.id, "ui.workbench.endpoint", bridge.endpoint, kMetadataDomain);
    (void)metadata_store_->set(bridge.id, "ui.workbench.channel", static_cast<i64>(bridge.channel), kMetadataDomain);
    (void)metadata_store_->set(bridge.id, "ui.workbench.healthy", bridge.healthy, kMetadataDomain);
    (void)metadata_store_->set(bridge.id, "ui.workbench.revision", bridge.revision, kMetadataDomain);
    (void)metadata_store_->set(bridge.id, "ui.workbench.last_error", bridge.last_error, kMetadataDomain);
}

void Workbench::sync_task_metadata_locked(const WorkbenchTaskStateInfo& task) const {
    if (metadata_store_ == nullptr) {
        return;
    }

    (void)metadata_store_->set(task.id, "ui.workbench.name", task.name, kMetadataDomain);
    (void)metadata_store_->set(task.id, "ui.workbench.batch_key", task.batch_key, kMetadataDomain);
    (void)metadata_store_->set(task.id, "ui.workbench.state", static_cast<i64>(task.state), kMetadataDomain);
    (void)metadata_store_->set(task.id, "ui.workbench.progress", static_cast<f64>(task.progress), kMetadataDomain);
    (void)metadata_store_->set(task.id, "ui.workbench.retryable", task.retryable, kMetadataDomain);
    (void)metadata_store_->set(task.id, "ui.workbench.detail", task.detail, kMetadataDomain);
    (void)metadata_store_->set(task.id, "ui.workbench.last_error", task.last_error, kMetadataDomain);
}

void Workbench::remove_object_metadata_locked(const StableId& object_id) const {
    if (metadata_store_ != nullptr && !object_id.is_nil()) {
        (void)metadata_store_->remove_all(object_id);
    }
}

void Workbench::register_runtime_object_locked(const StableId& object_id,
                                               WorkbenchObjectKind kind,
                                               std::string_view key) const {
    if (registry_ == nullptr || object_id.is_nil()) {
        return;
    }
    auto entry = std::make_shared<RegistryEntry>();
    entry->kind = kind;
    entry->object_id = object_id;
    entry->key = std::string(key);
    registry_->register_object(object_id, std::move(entry));
}

void Workbench::unregister_runtime_object_locked(const StableId& object_id) const {
    if (registry_ != nullptr && !object_id.is_nil()) {
        registry_->unregister(object_id);
    }
}

void Workbench::sync_runtime_objects_locked() const {
    if (registry_ == nullptr) {
        return;
    }

    register_runtime_object_locked(id_, WorkbenchObjectKind::Workbench, options_.workspace_key);
    for (const auto& [dock_node_id, node] : dock_nodes_) {
        (void)node;
        register_runtime_object_locked(dock_node_id, WorkbenchObjectKind::DockNode, "dock_node");
    }
    for (const auto& [panel_id, panel_state] : panels_) {
        register_runtime_object_locked(panel_id, WorkbenchObjectKind::Panel, panel_state.panel_key);
    }
    for (const auto& [bridge_id, bridge_state] : bridges_) {
        register_runtime_object_locked(bridge_id, WorkbenchObjectKind::Bridge, bridge_state.endpoint);
    }
    for (const auto& [task_id, task_state] : tasks_) {
        register_runtime_object_locked(task_id, WorkbenchObjectKind::Task, task_state.name);
    }
}

Status Workbench::restore_snapshot_locked(const WorkbenchLayoutSnapshot& snapshot) {
    if (!snapshot.workspace_key.empty() &&
        snapshot.workspace_key != options_.workspace_key &&
        options_.workspace_key != "default") {
        return Status::failed_precondition("snapshot workspace_key does not match workbench",
                                           "ui.workbench");
    }

    for (const auto& panel_state : snapshot.panels) {
        auto status = validate_snapshot_panel_workspace_key(panel_state.workspace_key,
                                                            options_.workspace_key,
                                                            panel_state.panel_key,
                                                            "snapshot.panels[*].workspace_key");
        if (!status.ok()) {
            return status;
        }
    }

    for (const auto& bridge_state : snapshot.bridges) {
        auto status = validate_snapshot_bridge_workspace_key(
            bridge_state,
            options_.workspace_key,
            "snapshot.bridges[*].descriptor.workspace_key");
        if (!status.ok()) {
            return status;
        }
    }

    std::vector<StableId> stale_ids;
    stale_ids.reserve(panels_.size() + dock_nodes_.size() + bridges_.size());
    for (const auto& [panel_id, panel_state] : panels_) {
        (void)panel_state;
        stale_ids.push_back(panel_id);
    }
    for (const auto& [dock_node_id, node_state] : dock_nodes_) {
        (void)node_state;
        stale_ids.push_back(dock_node_id);
    }
    for (const auto& [bridge_id, bridge_state] : bridges_) {
        (void)bridge_state;
        stale_ids.push_back(bridge_id);
    }

    for (const auto id : stale_ids) {
        remove_object_metadata_locked(id);
        unregister_runtime_object_locked(id);
    }

    const i64 previous_revision = layout_revision_;
    panels_.clear();
    panel_keys_.clear();
    dock_nodes_.clear();
    bridges_.clear();
    focused_panel_id_ = {};
    root_dock_node_id_ = {};

    for (auto panel_state : snapshot.panels) {
        if (panel_state.id.is_nil()) {
            panel_state.id = StableId::generate();
        }
        if (panel_state.panel_key.empty()) {
            return Status::parse_error("snapshot panel_key cannot be empty", "ui.workbench");
        }
        if (panel_state.title.empty()) {
            panel_state.title = panel_state.panel_key;
        }
        if (panel_state.workspace_key.empty() || panel_state.workspace_key == "default") {
            panel_state.workspace_key = options_.workspace_key;
        }
        panel_keys_[panel_state.panel_key] = panel_state.id;
        panels_[panel_state.id] = std::move(panel_state);
    }

    for (auto node_state : snapshot.dock_nodes) {
        if (node_state.id.is_nil()) {
            node_state.id = StableId::generate();
        }
        dock_nodes_[node_state.id] = std::move(node_state);
    }

    for (auto bridge_state : snapshot.bridges) {
        if (bridge_state.id.is_nil()) {
            bridge_state.id = StableId::generate();
        }
        bridges_[bridge_state.id] = std::move(bridge_state);
    }

    root_dock_node_id_ = snapshot.root_dock_node_id;
    if (root_dock_node_id_.is_nil() || dock_nodes_.find(root_dock_node_id_) == dock_nodes_.end()) {
        if (!dock_nodes_.empty()) {
            root_dock_node_id_ = snapshot.dock_nodes.empty()
                ? dock_nodes_.begin()->first
                : snapshot.dock_nodes.front().id;
        }
    }
    ensure_root_node_locked();

    focused_panel_id_ = snapshot.focused_panel_id;
    if (panels_.find(focused_panel_id_) == panels_.end()) {
        focused_panel_id_ = {};
    }
    for (auto& [panel_id, panel_state] : panels_) {
        panel_state.focused = (panel_id == focused_panel_id_);
        if (!panel_state.bridge_id.is_nil() && bridges_.find(panel_state.bridge_id) == bridges_.end()) {
            panel_state.bridge_id = {};
        }
    }
    for (const auto& [bridge_id, bridge_state] : bridges_) {
        auto panel_it = panels_.find(bridge_state.source_panel_id);
        if (panel_it != panels_.end() && panel_it->second.bridge_id.is_nil()) {
            panel_it->second.bridge_id = bridge_id;
        }
    }

    recompute_layout_bounds_locked();
    layout_revision_ = std::max(previous_revision + 1,
                                snapshot.revision <= 0 ? previous_revision + 1 : snapshot.revision);

    sync_runtime_objects_locked();
    sync_workbench_metadata_locked();
    for (const auto& [panel_id, panel_state] : panels_) {
        (void)panel_id;
        sync_panel_metadata_locked(panel_state);
    }
    for (const auto& [bridge_id, bridge_state] : bridges_) {
        (void)bridge_id;
        sync_bridge_metadata_locked(bridge_state);
    }

    return {};
}

i64 Workbench::now_ms() {
    const auto now = std::chrono::system_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
}

} // namespace hola::ui
