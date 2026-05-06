#include "hola/ui/workbench_bridge.h"

#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace hola::ui {

namespace {

using Token = JsonReader::Token;

struct CapabilityEntry {
    std::string_view name;
    WorkbenchBridgeCapability value;
};

constexpr std::array<CapabilityEntry, 16> kCapabilityEntries{{
    {"read_project", WorkbenchBridgeCapability::ReadProject},
    {"write_project", WorkbenchBridgeCapability::WriteProject},
    {"observe_timeline", WorkbenchBridgeCapability::ObserveTimeline},
    {"mutate_timeline", WorkbenchBridgeCapability::MutateTimeline},
    {"observe_history", WorkbenchBridgeCapability::ObserveHistory},
    {"append_history", WorkbenchBridgeCapability::AppendHistory},
    {"delivery_submit", WorkbenchBridgeCapability::DeliverySubmit},
    {"delivery_review", WorkbenchBridgeCapability::DeliveryReview},
    {"automation_dispatch", WorkbenchBridgeCapability::AutomationDispatch},
    {"automation_monitor", WorkbenchBridgeCapability::AutomationMonitor},
    {"diagnostics_publish", WorkbenchBridgeCapability::DiagnosticsPublish},
    {"diagnostics_recover", WorkbenchBridgeCapability::DiagnosticsRecover},
    {"plugin_host", WorkbenchBridgeCapability::PluginHost},
    {"plugin_message_bus", WorkbenchBridgeCapability::PluginMessageBus},
    {"plugin_state_access", WorkbenchBridgeCapability::PluginStateAccess},
    {"audit_mirror", WorkbenchBridgeCapability::AuditMirror},
}};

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
        return Status::parse_error(std::string(message), "ui.workbench_bridge");
    }
    return std::string(reader.string_value());
}

static Result<i64> read_i64(JsonReader& reader, std::string_view message) {
    if (reader.next() != Token::Number) {
        return Status::parse_error(std::string(message), "ui.workbench_bridge");
    }
    return reader.integer_value();
}

static Result<bool> read_bool(JsonReader& reader, std::string_view message) {
    if (reader.next() != Token::Bool) {
        return Status::parse_error(std::string(message), "ui.workbench_bridge");
    }
    return reader.bool_value();
}

static std::string default_contract_key(const WorkbenchBridgeContract& contract) {
    if (!contract.contract_key.empty()) {
        return contract.contract_key;
    }
    if (!contract.endpoint_key.empty()) {
        return contract.endpoint_key;
    }
    if (!contract.display_name.empty()) {
        return contract.display_name;
    }
    return "workbench.bridge";
}

static std::string default_display_name(const WorkbenchBridgeContract& contract) {
    if (!contract.display_name.empty()) {
        return contract.display_name;
    }
    if (!contract.endpoint_key.empty()) {
        return contract.endpoint_key;
    }
    return default_contract_key(contract);
}

static Result<WorkbenchBridgeCapabilities> parse_capability_names(const std::vector<std::string>& names) {
    WorkbenchBridgeCapabilities capabilities = 0;
    for (const auto& name : names) {
        bool matched = false;
        for (const auto& entry : kCapabilityEntries) {
            if (entry.name == name) {
                capabilities |= static_cast<WorkbenchBridgeCapabilities>(entry.value);
                matched = true;
                break;
            }
        }
        if (!matched) {
            return Status::parse_error("unknown bridge capability: " + name, "ui.workbench_bridge");
        }
    }
    return capabilities;
}

static void write_string_array(JsonWriter& writer, const std::vector<std::string>& values) {
    writer.begin_array();
    for (const auto& value : values) {
        writer.value_string(value);
    }
    writer.end_array();
}

static void write_id_array(JsonWriter& writer, const std::vector<StableId>& ids) {
    writer.begin_array();
    for (const auto& id : ids) {
        writer.value_string(id.to_string());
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
            return Status::parse_error("expected string array item", "ui.workbench_bridge");
        }
        values.emplace_back(reader.string_value());
    }
    return values;
}

static Result<std::vector<StableId>> parse_id_array(JsonReader& reader) {
    std::vector<StableId> ids;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ArrayEnd) {
            break;
        }
        if (token != Token::String) {
            return Status::parse_error("expected stable id array item", "ui.workbench_bridge");
        }
        StableId id;
        const auto status = parse_stable_id(reader.string_value(), id, "ui.workbench_bridge");
        if (!status.ok()) {
            return status;
        }
        ids.push_back(id);
    }
    return ids;
}

} // namespace

Status validate_workbench_bridge_contract(const WorkbenchBridgeContract& contract) {
    if (contract.endpoint_key.empty()) {
        return Status::invalid_argument("bridge contract endpoint_key cannot be empty",
                                        "ui.workbench_bridge");
    }
    if (contract.source_module.empty()) {
        return Status::invalid_argument("bridge contract source_module cannot be empty",
                                        "ui.workbench_bridge");
    }
    if (contract.contract_version.major == 0 &&
        contract.contract_version.minor == 0 &&
        contract.contract_version.patch == 0) {
        return Status::invalid_argument("bridge contract version cannot be 0.0.0",
                                        "ui.workbench_bridge");
    }
    if (contract.audit_required &&
        !workbench_bridge_has_capability(contract.capabilities, WorkbenchBridgeCapability::AuditMirror)) {
        return Status::invalid_argument("audit-required bridge contracts must include audit_mirror capability",
                                        "ui.workbench_bridge");
    }
    if (contract.channel == WorkbenchBridgeChannel::Plugin &&
        !workbench_bridge_has_capability(contract.capabilities, WorkbenchBridgeCapability::PluginHost) &&
        !workbench_bridge_has_capability(contract.capabilities, WorkbenchBridgeCapability::PluginMessageBus)) {
        return Status::invalid_argument("plugin bridge contracts must declare plugin_host or plugin_message_bus capability",
                                        "ui.workbench_bridge");
    }
    if (contract.non_destructive &&
        !contract.recoverable &&
        (workbench_bridge_has_capability(contract.capabilities, WorkbenchBridgeCapability::WriteProject) ||
         workbench_bridge_has_capability(contract.capabilities, WorkbenchBridgeCapability::MutateTimeline) ||
         workbench_bridge_has_capability(contract.capabilities, WorkbenchBridgeCapability::AppendHistory))) {
        return Status::invalid_argument("non-destructive bridge contracts that can mutate state must be recoverable",
                                        "ui.workbench_bridge");
    }
    return {};
}

std::vector<std::string> workbench_bridge_capability_names(WorkbenchBridgeCapabilities capabilities) {
    std::vector<std::string> names;
    for (const auto& entry : kCapabilityEntries) {
        if (workbench_bridge_has_capability(capabilities, entry.value)) {
            names.emplace_back(entry.name);
        }
    }
    return names;
}

Result<std::string> serialize_workbench_bridge_contract(const WorkbenchBridgeContract& contract) {
    const auto validation = validate_workbench_bridge_contract(contract);
    if (!validation.ok()) {
        return validation;
    }

    JsonWriter writer;
    writer.begin_object();
    writer.write("contract_key", default_contract_key(contract));
    writer.write("display_name", default_display_name(contract));
    writer.write("endpoint_key", contract.endpoint_key);
    writer.write("descriptor_kind", contract.descriptor_kind);
    writer.write("source_module", contract.source_module);
    writer.write("target_module", contract.target_module);
    writer.write("workspace_key", contract.workspace_key);
    writer.write("plugin_key", contract.plugin_key);
    writer.write("contract_version", contract.contract_version.to_string());
    writer.write("channel", static_cast<i64>(contract.channel));
    writer.write("capabilities", static_cast<i64>(contract.capabilities));
    writer.write("non_destructive", contract.non_destructive);
    writer.write("audit_required", contract.audit_required);
    writer.write("recoverable", contract.recoverable);

    writer.key("capability_names");
    write_string_array(writer, workbench_bridge_capability_names(contract.capabilities));

    writer.key("related_object_ids");
    write_id_array(writer, contract.related_object_ids);

    writer.key("metadata_keys");
    write_string_array(writer, contract.metadata_keys);

    writer.key("tags");
    write_string_array(writer, contract.tags);

    writer.end_object();
    return writer.to_string();
}

Result<WorkbenchBridgeContract> deserialize_workbench_bridge_contract(std::string_view json) {
    JsonReader reader(json);
    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error("bridge contract JSON must start with an object",
                                   "ui.workbench_bridge");
    }

    WorkbenchBridgeContract contract;
    std::vector<std::string> capability_names;

    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("bridge contract expected key", "ui.workbench_bridge");
        }

        const std::string key(reader.string_value());
        if (key == "contract_key") {
            auto value = read_string(reader, "bridge contract contract_key must be a string");
            if (!value.ok()) return value.error();
            contract.contract_key = std::move(value.value());
        } else if (key == "display_name") {
            auto value = read_string(reader, "bridge contract display_name must be a string");
            if (!value.ok()) return value.error();
            contract.display_name = std::move(value.value());
        } else if (key == "endpoint_key") {
            auto value = read_string(reader, "bridge contract endpoint_key must be a string");
            if (!value.ok()) return value.error();
            contract.endpoint_key = std::move(value.value());
        } else if (key == "descriptor_kind") {
            auto value = read_string(reader, "bridge contract descriptor_kind must be a string");
            if (!value.ok()) return value.error();
            contract.descriptor_kind = std::move(value.value());
        } else if (key == "source_module") {
            auto value = read_string(reader, "bridge contract source_module must be a string");
            if (!value.ok()) return value.error();
            contract.source_module = std::move(value.value());
        } else if (key == "target_module") {
            auto value = read_string(reader, "bridge contract target_module must be a string");
            if (!value.ok()) return value.error();
            contract.target_module = std::move(value.value());
        } else if (key == "workspace_key") {
            auto value = read_string(reader, "bridge contract workspace_key must be a string");
            if (!value.ok()) return value.error();
            contract.workspace_key = std::move(value.value());
        } else if (key == "plugin_key") {
            auto value = read_string(reader, "bridge contract plugin_key must be a string");
            if (!value.ok()) return value.error();
            contract.plugin_key = std::move(value.value());
        } else if (key == "contract_version") {
            auto value = read_string(reader, "bridge contract version must be a string");
            if (!value.ok()) return value.error();
            auto version = SemanticVersion::parse(value.value(), "ui.workbench_bridge");
            if (!version.ok()) return version.error();
            contract.contract_version = version.value();
        } else if (key == "channel") {
            auto value = read_i64(reader, "bridge contract channel must be a number");
            if (!value.ok()) return value.error();
            contract.channel = static_cast<WorkbenchBridgeChannel>(value.value());
        } else if (key == "capabilities") {
            auto value = read_i64(reader, "bridge contract capabilities must be a number");
            if (!value.ok()) return value.error();
            contract.capabilities = static_cast<WorkbenchBridgeCapabilities>(value.value());
        } else if (key == "capability_names") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("bridge contract capability_names must be an array",
                                           "ui.workbench_bridge");
            }
            auto value = parse_string_array(reader);
            if (!value.ok()) return value.error();
            capability_names = std::move(value.value());
        } else if (key == "related_object_ids") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("bridge contract related_object_ids must be an array",
                                           "ui.workbench_bridge");
            }
            auto value = parse_id_array(reader);
            if (!value.ok()) return value.error();
            contract.related_object_ids = std::move(value.value());
        } else if (key == "metadata_keys") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("bridge contract metadata_keys must be an array",
                                           "ui.workbench_bridge");
            }
            auto value = parse_string_array(reader);
            if (!value.ok()) return value.error();
            contract.metadata_keys = std::move(value.value());
        } else if (key == "tags") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("bridge contract tags must be an array",
                                           "ui.workbench_bridge");
            }
            auto value = parse_string_array(reader);
            if (!value.ok()) return value.error();
            contract.tags = std::move(value.value());
        } else if (key == "non_destructive") {
            auto value = read_bool(reader, "bridge contract non_destructive must be a bool");
            if (!value.ok()) return value.error();
            contract.non_destructive = value.value();
        } else if (key == "audit_required") {
            auto value = read_bool(reader, "bridge contract audit_required must be a bool");
            if (!value.ok()) return value.error();
            contract.audit_required = value.value();
        } else if (key == "recoverable") {
            auto value = read_bool(reader, "bridge contract recoverable must be a bool");
            if (!value.ok()) return value.error();
            contract.recoverable = value.value();
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }

    if (!capability_names.empty()) {
        auto parsed = parse_capability_names(capability_names);
        if (!parsed.ok()) return parsed.error();
        contract.capabilities |= parsed.value();
    }
    if (contract.workspace_key.empty()) {
        contract.workspace_key = "default";
    }

    const auto validation = validate_workbench_bridge_contract(contract);
    if (!validation.ok()) {
        return validation;
    }
    return contract;
}

Result<WorkbenchBridgeContract> decode_workbench_bridge_contract(const WorkbenchBridgeState& bridge) {
    if (bridge.descriptor.empty()) {
        return Status::failed_precondition("bridge descriptor is empty", "ui.workbench_bridge");
    }

    auto contract = deserialize_workbench_bridge_contract(bridge.descriptor);
    if (!contract.ok()) {
        return contract.error();
    }

    auto decoded = std::move(contract.value());
    if (decoded.endpoint_key.empty()) {
        decoded.endpoint_key = bridge.endpoint;
    }
    return decoded;
}

Result<WorkbenchBridgeState> build_workbench_bridge_state(const StableId& source_panel_id,
                                                          const StableId& target_object_id,
                                                          WorkbenchBridgeContract contract) {
    const auto validation = validate_workbench_bridge_contract(contract);
    if (!validation.ok()) {
        return validation;
    }

    auto descriptor = serialize_workbench_bridge_contract(contract);
    if (!descriptor.ok()) {
        return descriptor.error();
    }

    WorkbenchBridgeState bridge;
    bridge.source_panel_id = source_panel_id;
    bridge.target_object_id = target_object_id;
    bridge.channel = contract.channel;
    bridge.endpoint = contract.endpoint_key;
    bridge.descriptor = descriptor.value();
    bridge.healthy = true;
    bridge.revision = 1;
    return bridge;
}

Result<StableId> upsert_workbench_bridge_contract(Workbench& workbench,
                                                  const StableId& source_panel_id,
                                                  const StableId& target_object_id,
                                                  WorkbenchBridgeContract contract) {
    auto bridge = build_workbench_bridge_state(source_panel_id, target_object_id, std::move(contract));
    if (!bridge.ok()) {
        return bridge.error();
    }
    return workbench.upsert_bridge(std::move(bridge.value()));
}

} // namespace hola::ui
