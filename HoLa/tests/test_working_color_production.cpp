#include "test_framework.h"

#include "hola/automation/task_queue.h"
#include "hola/color/working_color_capability.h"
#include "hola/color/working_color_production.h"
#include "hola/core/cancel_token.h"

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

using namespace hola;
using namespace hola::color;

namespace {

bool object_ref_equal(const node::ObjectRef& lhs, const node::ObjectRef& rhs) {
    return lhs.kind == rhs.kind &&
           lhs.object_id == rhs.object_id &&
           lhs.version_id == rhs.version_id &&
           lhs.type_name == rhs.type_name &&
           lhs.interface_name == rhs.interface_name &&
           lhs.external_locator == rhs.external_locator;
}

bool lifecycle_anchor_equal(const node::LifecycleAnchor& lhs,
                            const node::LifecycleAnchor& rhs) {
    return lhs.kind == rhs.kind &&
           lhs.object_id == rhs.object_id &&
           lhs.interface_name == rhs.interface_name &&
           lhs.external_locator == rhs.external_locator;
}

bool bridge_contract_equal(const WorkingColorBridgeContract& lhs,
                           const WorkingColorBridgeContract& rhs) {
    return lhs.contract_key == rhs.contract_key &&
           lhs.display_name == rhs.display_name &&
           lhs.bridge_key == rhs.bridge_key &&
           lhs.source_route == rhs.source_route &&
           lhs.target_route == rhs.target_route &&
           lhs.source_module == rhs.source_module &&
           lhs.target_module == rhs.target_module &&
           lhs.payload_kind == rhs.payload_kind &&
           lhs.contract_version == rhs.contract_version &&
           lhs.capabilities == rhs.capabilities &&
           lhs.metadata_keys == rhs.metadata_keys &&
           lhs.tags == rhs.tags &&
           lhs.non_destructive == rhs.non_destructive &&
           lhs.audit_required == rhs.audit_required &&
           lhs.recoverable == rhs.recoverable &&
           lhs.background_dispatch == rhs.background_dispatch;
}

bool bridge_binding_equal(const WorkingColorBridgeBinding& lhs,
                          const WorkingColorBridgeBinding& rhs) {
    return lhs.source_node == rhs.source_node &&
           lhs.bridge_key == rhs.bridge_key &&
           lhs.source_route == rhs.source_route &&
           lhs.target_route == rhs.target_route &&
           lifecycle_anchor_equal(lhs.source_anchor, rhs.source_anchor) &&
           lifecycle_anchor_equal(lhs.target_anchor, rhs.target_anchor) &&
           bridge_contract_equal(lhs.contract, rhs.contract) &&
           lhs.status == rhs.status &&
           lhs.payload == rhs.payload &&
           lhs.resolved == rhs.resolved &&
           lhs.publish_blocking == rhs.publish_blocking &&
           lhs.audit_required == rhs.audit_required &&
           lhs.recoverable == rhs.recoverable;
}

struct ScopedTempJsonFile {
    explicit ScopedTempJsonFile(std::string_view prefix) {
        path = std::filesystem::temp_directory_path() /
            (std::string(prefix) + "_" + StableId::generate().to_string() + ".json");
    }

    ~ScopedTempJsonFile() {
        std::error_code ec;
        std::filesystem::remove(path, ec);
    }

    std::string string() const {
        return path.string();
    }

    std::filesystem::path path;
};

WorkingColorBridgeContract make_contract(std::string bridge_key,
                                         std::string target_route,
                                         std::string target_module) {
    WorkingColorBridgeContract contract;
    contract.contract_key = bridge_key + ".contract";
    contract.display_name = bridge_key + ".display";
    contract.bridge_key = std::move(bridge_key);
    contract.source_route = "core.color.working";
    contract.target_route = std::move(target_route);
    contract.source_module = "color";
    contract.target_module = std::move(target_module);
    contract.payload_kind = "json";
    contract.contract_version = SemanticVersion{1, 2, 3};
    contract.capabilities =
        WorkingColorBridgeCapability::AuditMirror |
        WorkingColorBridgeCapability::ObserveProject;
    contract.metadata_keys = {"payload.intent", "payload.hash"};
    contract.tags = {"audit_mirror", "observe_project"};
    contract.non_destructive = true;
    contract.audit_required = true;
    contract.recoverable = true;
    contract.background_dispatch = false;
    return contract;
}

WorkingColorBridgeBinding make_resolved_binding() {
    WorkingColorBridgeBinding binding;
    binding.source_node = WorkingColorNodeId::generate();
    binding.bridge_key = "project.observe";
    binding.source_route = "core.color.working";
    binding.target_route = "core.project";
    binding.source_anchor = node::make_internal_anchor(
        node::ObjectKind::NodeGraphDocument,
        StableId::generate(),
        "hola.color.working");
    binding.source_anchor.external_locator = "workspace://working-color";
    binding.target_anchor = node::make_internal_anchor(
        node::ObjectKind::Project,
        StableId::generate(),
        "hola.project");
    binding.target_anchor.external_locator = "project://current";
    binding.contract = make_contract(binding.bridge_key, binding.target_route, "project");
    binding.status = {};
    binding.payload = R"({"intent":"publish","grade":"hero"})";
    binding.resolved = true;
    binding.publish_blocking = false;
    binding.audit_required = true;
    binding.recoverable = true;
    return binding;
}

WorkingColorBridgeBinding make_unresolved_binding_with_empty_ids() {
    WorkingColorBridgeBinding binding;
    binding.source_node = {};
    binding.bridge_key = "timeline.batch";
    binding.source_route = "core.color.working";
    binding.target_route = "core.timeline";
    binding.source_anchor = {};
    binding.target_anchor = {};
    binding.contract = make_contract(binding.bridge_key, binding.target_route, "timeline");
    binding.contract.audit_required = false;
    binding.contract.metadata_keys = {"payload.intent"};
    binding.contract.tags = {"observe_timeline"};
    binding.status = Status::failed_precondition("bridge unresolved", "tests");
    binding.payload = R"({"intent":"batch"})";
    binding.resolved = false;
    binding.publish_blocking = true;
    binding.audit_required = false;
    binding.recoverable = true;
    return binding;
}

WorkingColorBridgeBinding make_invalid_contract_binding() {
    WorkingColorBridgeBinding binding;
    binding.source_node = WorkingColorNodeId::generate();
    binding.bridge_key = "delivery.invalid";
    binding.source_route = "core.color.working";
    binding.target_route = "core.delivery";
    binding.source_anchor = node::make_internal_anchor(
        node::ObjectKind::NodeGraphDocument,
        StableId::generate(),
        "hola.color.working");
    binding.target_anchor = node::make_internal_anchor(
        node::ObjectKind::DeliveryPackage,
        StableId::generate(),
        "hola.delivery");
    binding.target_anchor.external_locator = "delivery://current";
    binding.contract = make_contract(binding.bridge_key, binding.target_route, "delivery");
    binding.contract.contract_version = SemanticVersion{0, 0, 0};
    binding.contract.capabilities = static_cast<WorkingColorBridgeCapabilities>(
        WorkingColorBridgeCapability::DeliverySubmit);
    binding.contract.tags = {"delivery_submit"};
    binding.status = validate_working_color_bridge_contract(binding.contract);
    binding.payload = R"({"intent":"delivery"})";
    binding.resolved = true;
    binding.publish_blocking = true;
    binding.audit_required = true;
    binding.recoverable = false;
    return binding;
}

void erase_all(std::string& text, std::string_view needle) {
    size_t pos = 0;
    while ((pos = text.find(needle, pos)) != std::string::npos) {
        text.erase(pos, needle.size());
    }
}

size_t find_matching_json_object_end(std::string_view json, size_t object_begin) {
    int depth = 0;
    bool in_string = false;
    bool escaped = false;
    for (size_t i = object_begin; i < json.size(); ++i) {
        const char ch = json[i];
        if (in_string) {
            if (escaped) {
                escaped = false;
            } else if (ch == '\\') {
                escaped = true;
            } else if (ch == '"') {
                in_string = false;
            }
            continue;
        }

        if (ch == '"') {
            in_string = true;
            continue;
        }
        if (ch == '{') {
            ++depth;
            continue;
        }
        if (ch == '}') {
            --depth;
            if (depth == 0) {
                return i;
            }
        }
    }
    return std::string::npos;
}

size_t find_json_string_end(std::string_view json, size_t opening_quote) {
    bool escaped = false;
    for (size_t i = opening_quote + 1; i < json.size(); ++i) {
        const char ch = json[i];
        if (escaped) {
            escaped = false;
            continue;
        }
        if (ch == '\\') {
            escaped = true;
            continue;
        }
        if (ch == '"') {
            return i;
        }
    }
    return std::string::npos;
}

std::string strip_json_object_field(std::string json, std::string_view field_name) {
    const std::string needle = std::string(field_name) + ":";
    size_t pos = 0;
    while ((pos = json.find(needle, pos)) != std::string::npos) {
        const size_t object_begin = pos + needle.size();
        if (object_begin >= json.size() || json[object_begin] != '{') {
            pos += needle.size();
            continue;
        }

        const size_t object_end = find_matching_json_object_end(json, object_begin);
        if (object_end == std::string::npos) {
            break;
        }

        size_t erase_begin = pos;
        size_t erase_end = object_end + 1;
        if (erase_end < json.size() && json[erase_end] == ',') {
            ++erase_end;
        } else if (erase_begin > 0 && json[erase_begin - 1] == ',') {
            --erase_begin;
        }
        json.erase(erase_begin, erase_end - erase_begin);
        pos = erase_begin;
    }
    return json;
}

std::string replace_json_string_field_contents(std::string json,
                                               std::string_view field_name,
                                               std::string_view replacement) {
    const std::string needle = std::string(field_name) + ":\"";
    const size_t field_pos = json.find(needle);
    if (field_pos == std::string::npos) {
        return json;
    }

    const size_t value_begin = field_pos + needle.size();
    const size_t opening_quote = value_begin - 1;
    const size_t value_end = find_json_string_end(json, opening_quote);
    if (value_end == std::string::npos) {
        return json;
    }

    json.replace(value_begin, value_end - value_begin, replacement);
    return json;
}

std::string replace_json_scalar_field_contents(std::string json,
                                               std::string_view field_name,
                                               std::string_view replacement) {
    const std::string needle = std::string(field_name) + ":";
    const size_t field_pos = json.find(needle);
    if (field_pos == std::string::npos) {
        return json;
    }

    const size_t value_begin = field_pos + needle.size();
    size_t value_end = value_begin;
    while (value_end < json.size() &&
           json[value_end] != ',' &&
           json[value_end] != '}' &&
           json[value_end] != ']') {
        ++value_end;
    }
    json.replace(value_begin, value_end - value_begin, replacement);
    return json;
}

std::string replace_json_field_key(std::string json,
                                   std::string_view field_name,
                                   std::string_view replacement) {
    const std::string needle = std::string(field_name) + ":";
    const std::string replacement_text = std::string(replacement) + ":";
    size_t pos = 0;
    while ((pos = json.find(needle, pos)) != std::string::npos) {
        json.replace(pos, needle.size(), replacement_text);
        pos += replacement_text.size();
    }
    return json;
}

std::string strip_placement_mode_fields(std::string json) {
    erase_all(json, ",\"mode\":0");
    erase_all(json, ",\"mode\":1");
    return json;
}

std::string strip_reference_semantics_fields(std::string json) {
    return strip_json_object_field(std::move(json), "\"reference_semantics\"");
}

std::string make_partial_legacy_reference_snapshot_json(
    const WorkingColorProductionSnapshot& snapshot) {
    const auto& version = snapshot.versions.front();
    std::string json = "{";
    json += "\"document_id\":\"" + snapshot.document_id.to_string() + "\",";
    json += "\"active_version_id\":\"" + snapshot.active_version_id.to_string() + "\",";
    json += "\"versions\":[{";
    json += "\"version_id\":\"" + version.version_id.to_string() + "\",";
    json += "\"reference_semantics\":{\"schema_version\":\"1.0.0\"},";
    json += "\"scene\":{";
    json += "\"source\":" + std::to_string(static_cast<int>(version.scene.source)) + ",";
    json += "\"source_node\":\"" + version.scene.source_node.to_string() + "\",";
    json += "\"color_space\":" + std::to_string(static_cast<int>(version.scene.color_space)) + ",";
    json += "\"transfer\":" + std::to_string(static_cast<int>(version.scene.transfer));
    json += "},";
    json += "\"display\":{";
    json += "\"source\":" + std::to_string(static_cast<int>(version.display.source)) + ",";
    json += "\"source_node\":\"" + version.display.source_node.to_string() + "\",";
    json += "\"profile_name\":\"" + version.display.profile_name + "\",";
    json += "\"color_space\":" + std::to_string(static_cast<int>(version.display.color_space)) + ",";
    json += "\"transfer\":" + std::to_string(static_cast<int>(version.display.transfer)) + ",";
    json += "\"peak_luminance\":" + std::to_string(version.display.peak_luminance) + ",";
    json += "\"min_luminance\":" + std::to_string(version.display.min_luminance) + ",";
    json += "\"white_point_x\":" + std::to_string(version.display.white_point_x) + ",";
    json += "\"white_point_y\":" + std::to_string(version.display.white_point_y) + ",";
    json += std::string("\"is_hdr\":") + (version.display.is_hdr ? "true" : "false");
    json += "},";
    json += "\"active\":true";
    json += "}]}";
    return json;
}

WorkingColorGraph make_graph_with_explicit_reference_semantics(
    std::string_view display_profile = "Client Review Monitor") {
    WorkingColorGraph graph = make_default_working_color_graph(
        ColorSpace::Rec709,
        TransferFunction::Gamma22,
        ColorSpace::ACES2065_1,
        TransferFunction::Linear,
        ColorSpace::Rec709,
        TransferFunction::Gamma22);

    auto* input = find_working_color_node(graph, graph.input_node);
    if (input != nullptr) {
        auto* input_settings = std::get_if<WorkingColorEndpointSettings>(&input->settings);
        if (input_settings != nullptr) {
            input_settings->label = "Camera Input";
            input_settings->color_space = ColorSpace::Rec2020;
            input_settings->transfer = TransferFunction::HLG;
        }
    }

    auto* output = find_working_color_node(graph, graph.output_node);
    if (output != nullptr) {
        auto* output_settings = std::get_if<WorkingColorEndpointSettings>(&output->settings);
        if (output_settings != nullptr) {
            output_settings->label = "Pipeline Output";
            output_settings->color_space = ColorSpace::Rec2020;
            output_settings->transfer = TransferFunction::HLG;
        }
    }

    graph.reference_semantics.schema_version = SemanticVersion{1, 0, 0};
    graph.reference_semantics.scene.mode = WorkingColorReferenceMode::Explicit;
    graph.reference_semantics.scene.source = WorkingColorReferenceSource::InputEndpoint;
    graph.reference_semantics.scene.source_node = graph.input_node;
    graph.reference_semantics.scene.color_space = ColorSpace::Rec2020;
    graph.reference_semantics.scene.transfer = TransferFunction::HLG;
    graph.reference_semantics.display.mode = WorkingColorReferenceMode::Explicit;
    graph.reference_semantics.display.source = WorkingColorReferenceSource::OutputEndpoint;
    graph.reference_semantics.display.source_node = graph.output_node;
    graph.reference_semantics.display.profile_name = std::string(display_profile);
    graph.reference_semantics.display.color_space = ColorSpace::DCI_P3;
    graph.reference_semantics.display.transfer = TransferFunction::PQ;
    graph.reference_semantics.display.peak_luminance = 600.0f;
    graph.reference_semantics.display.min_luminance = 0.005f;
    graph.reference_semantics.display.white_point_x = 0.3140f;
    graph.reference_semantics.display.white_point_y = 0.3510f;
    graph.reference_semantics.display.is_hdr = true;
    return graph;
}

Result<WorkingColorGraph> make_graph_with_bridge_target(std::string bridge_key,
                                                        std::string target_route,
                                                        std::string payload = {},
                                                        std::string source_route = "core.color.working") {
    WorkingColorGraph graph = make_default_working_color_graph();

    WorkingColorNodeId upstream_node;
    for (const auto& edge : graph.edges) {
        if (edge.to == graph.output_node) {
            upstream_node = edge.from;
            break;
        }
    }
    if (upstream_node.is_nil()) {
        return Status::failed_precondition(
            "default graph missing upstream edge into output node",
            "tests");
    }

    auto inserted = insert_working_color_node_between(
        graph,
        upstream_node,
        graph.output_node,
        WorkingColorNodeKind::Bridge,
        "Governance Bridge");
    if (!inserted.ok()) {
        return inserted.error();
    }

    auto* bridge = find_working_color_node(graph, inserted.value());
    if (bridge == nullptr) {
        return Status::failed_precondition(
            "inserted bridge node missing from working color graph",
            "tests");
    }

    auto* settings = std::get_if<WorkingColorBridgeSettings>(&bridge->settings);
    if (settings == nullptr) {
        return Status::failed_precondition(
            "inserted bridge node is missing bridge settings",
            "tests");
    }

    settings->bridge_key = std::move(bridge_key);
    settings->source_route = std::move(source_route);
    settings->target_route = std::move(target_route);
    settings->payload = std::move(payload);
    return graph;
}

} // namespace

TEST(working_color_production_snapshot_json_roundtrip_preserves_bridge_manifest_model) {
    WorkingColorProductionSnapshot snapshot;
    snapshot.document_id = {};
    snapshot.active_version_id = {};
    snapshot.document_ref = {};
    snapshot.active_version_ref = {};
    snapshot.active_governance_status = "bridge_manifest_blocked";
    snapshot.unresolved_bridge_count = 1;
    snapshot.audit_count = 9;
    snapshot.recovery_point_count = 2;
    snapshot.captured_at_us = 424242;
    snapshot.lifecycle_attached = true;
    snapshot.queue_attached = false;

    WorkingColorBridgeManifest manifest;
    manifest.version_id = {};
    manifest.bindings = {
        make_resolved_binding(),
        make_unresolved_binding_with_empty_ids(),
        make_invalid_contract_binding(),
    };
    manifest.status = Status::failed_precondition("bridge manifest blocked", "tests");
    manifest.publish_blocking_count = 2;
    manifest.audit_required_count = 2;
    manifest.recoverable_count = 2;
    manifest.fully_resolved = false;
    manifest.contracts_valid = false;

    snapshot.active_bridge_manifest = manifest;
    snapshot.active_bridge_manifest_resolved = false;
    snapshot.active_bridge_contracts_valid = false;

    const auto json = serialize_working_color_production_snapshot_json(snapshot);
    ASSERT_TRUE(json.ok());
    ASSERT_TRUE(json.value().find("\"bindings\"") != std::string::npos);
    ASSERT_TRUE(json.value().find("\"source_anchor\"") != std::string::npos);
    ASSERT_TRUE(json.value().find("\"contract_version\":\"0.0.0\"") != std::string::npos);

    const auto restored = deserialize_working_color_production_snapshot_json(json.value());
    ASSERT_TRUE(restored.ok());

    const auto& roundtrip = restored.value();
    ASSERT_TRUE(roundtrip.document_id.is_nil());
    ASSERT_TRUE(roundtrip.active_version_id.is_nil());
    ASSERT_TRUE(object_ref_equal(roundtrip.document_ref, snapshot.document_ref));
    ASSERT_TRUE(object_ref_equal(roundtrip.active_version_ref, snapshot.active_version_ref));
    ASSERT_TRUE(roundtrip.active_bridge_manifest.version_id.is_nil());
    ASSERT_EQ(roundtrip.active_bridge_manifest.bindings.size(), static_cast<size_t>(3));
    ASSERT_TRUE(bridge_binding_equal(
        roundtrip.active_bridge_manifest.bindings[0],
        snapshot.active_bridge_manifest.bindings[0]));
    ASSERT_TRUE(bridge_binding_equal(
        roundtrip.active_bridge_manifest.bindings[1],
        snapshot.active_bridge_manifest.bindings[1]));
    ASSERT_TRUE(bridge_binding_equal(
        roundtrip.active_bridge_manifest.bindings[2],
        snapshot.active_bridge_manifest.bindings[2]));
    ASSERT_TRUE(roundtrip.active_bridge_manifest.status == snapshot.active_bridge_manifest.status);
    ASSERT_EQ(roundtrip.active_bridge_manifest.publish_blocking_count, 2);
    ASSERT_EQ(roundtrip.active_bridge_manifest.audit_required_count, 2);
    ASSERT_EQ(roundtrip.active_bridge_manifest.recoverable_count, 2);
    ASSERT_TRUE(!roundtrip.active_bridge_manifest.fully_resolved);
    ASSERT_TRUE(!roundtrip.active_bridge_manifest.contracts_valid);
    ASSERT_TRUE(!roundtrip.active_bridge_manifest_resolved);
    ASSERT_TRUE(!roundtrip.active_bridge_contracts_valid);
    ASSERT_TRUE(roundtrip.active_bridge_manifest.bindings[1].source_node.is_nil());
    ASSERT_TRUE(roundtrip.active_bridge_manifest.bindings[1].source_anchor.object_id.is_nil());
    ASSERT_TRUE(roundtrip.active_bridge_manifest.bindings[1].target_anchor.object_id.is_nil());
    return true;
}

TEST(working_color_production_snapshot_json_roundtrip_normalizes_manifest_resolved_semantics) {
    WorkingColorProductionSnapshot snapshot;
    snapshot.active_bridge_manifest.bindings = {make_invalid_contract_binding()};
    snapshot.active_bridge_manifest.fully_resolved = true;
    snapshot.active_bridge_manifest.contracts_valid = false;
    snapshot.active_bridge_manifest.publish_blocking_count = 1;
    snapshot.active_bridge_manifest.audit_required_count = 1;
    snapshot.active_bridge_manifest.recoverable_count = 0;
    snapshot.active_bridge_manifest.status =
        Status::failed_precondition("contract invalid", "tests");
    snapshot.active_bridge_manifest_resolved = true;
    snapshot.active_bridge_contracts_valid = true;

    const auto json = serialize_working_color_production_snapshot_json(snapshot);
    ASSERT_TRUE(json.ok());
    ASSERT_TRUE(json.value().find("\"active_bridge_manifest_resolved\":true") != std::string::npos);
    ASSERT_TRUE(json.value().find("\"active_bridge_contracts_valid\":true") != std::string::npos);

    const auto restored = deserialize_working_color_production_snapshot_json(json.value());
    ASSERT_TRUE(restored.ok());
    ASSERT_TRUE(!restored.value().active_bridge_manifest_resolved);
    ASSERT_TRUE(!restored.value().active_bridge_contracts_valid);
    ASSERT_TRUE(restored.value().active_bridge_manifest.fully_resolved);
    ASSERT_TRUE(!restored.value().active_bridge_manifest.contracts_valid);
    return true;
}

TEST(working_color_production_snapshot_import_preserves_active_bridge_flags_when_manifest_missing) {
    WorkingColorProductionSnapshot snapshot;
    snapshot.active_governance_status = "publish_ready";
    snapshot.active_publish_ready = true;
    snapshot.active_bridge_manifest_resolved = true;
    snapshot.active_bridge_contracts_valid = true;

    const auto json = serialize_working_color_production_snapshot_json(snapshot);
    ASSERT_TRUE(json.ok());
    const auto legacy_json =
        strip_json_object_field(json.value(), "\"active_bridge_manifest\"");
    ASSERT_TRUE(legacy_json.find("\"active_bridge_manifest\"") == std::string::npos);
    ASSERT_TRUE(
        legacy_json.find("\"active_bridge_manifest_resolved\":true") != std::string::npos);
    ASSERT_TRUE(
        legacy_json.find("\"active_bridge_contracts_valid\":true") != std::string::npos);

    const auto restored = deserialize_working_color_production_snapshot_json(legacy_json);
    ASSERT_TRUE(restored.ok());
    ASSERT_TRUE(restored.value().active_publish_ready);
    ASSERT_TRUE(restored.value().active_bridge_manifest_resolved);
    ASSERT_TRUE(restored.value().active_bridge_contracts_valid);
    ASSERT_TRUE(restored.value().active_bridge_manifest.bindings.empty());
    return true;
}

TEST(working_color_production_snapshot_import_backfills_active_governance_status_from_diagnostics) {
    auto document = std::make_shared<WorkingColorPipelineDocument>("Legacy Governance Status");
    WorkingColorProductionCoordinator coordinator(document);

    auto invalid_graph = make_graph_with_bridge_target(
        "delivery.invalid",
        "core.unsupported.delivery",
        R"({"intent":"delivery"})");
    ASSERT_TRUE(invalid_graph.ok());
    ASSERT_TRUE(document->replace_version_graph(
        document->active_version_id(),
        invalid_graph.value(),
        "tester",
        "Add invalid bridge contract").ok());

    const auto snapshot = coordinator.snapshot();
    ASSERT_TRUE(snapshot.ok());
    ASSERT_EQ(
        snapshot.value().active_governance_status,
        std::string("bridge_contract_invalid"));

    const auto json = serialize_working_color_production_snapshot_json(snapshot.value());
    ASSERT_TRUE(json.ok());
    const auto legacy_json = replace_json_string_field_contents(
        json.value(),
        "\"active_governance_status\"",
        "");
    ASSERT_TRUE(
        legacy_json.find("\"active_governance_status\":\"\"") != std::string::npos);

    const auto restored = deserialize_working_color_production_snapshot_json(legacy_json);
    ASSERT_TRUE(restored.ok());
    ASSERT_EQ(
        restored.value().active_governance_status,
        std::string("bridge_contract_invalid"));
    ASSERT_TRUE(!restored.value().diagnostics.empty());
    ASSERT_EQ(
        restored.value().diagnostics.front().status_message,
        std::string("bridge_contract_invalid"));
    return true;
}

TEST(working_color_production_snapshot_import_backfills_active_layout_and_workspace_summary) {
    auto document = std::make_shared<WorkingColorPipelineDocument>("Legacy Active Layout");
    auto* active_version = document->active_version();
    ASSERT_TRUE(active_version != nullptr);

    WorkingColorGraph graph = make_graph_with_explicit_reference_semantics("Layout Backfill HDR");
    graph.nodes[1].placement.x += 96.0f;
    graph.nodes[1].placement.y += 28.0f;
    graph.nodes[1].placement.mode = WorkingColorNodePlacementMode::Manual;
    graph.nodes[1].placement.mode_explicit = true;
    ASSERT_TRUE(document->replace_version_graph(active_version->id, graph, "tester").ok());

    WorkingColorProductionCoordinator coordinator(document);
    const auto snapshot = coordinator.snapshot();
    ASSERT_TRUE(snapshot.ok());
    ASSERT_TRUE(!snapshot.value().active_layout.nodes.empty());
    ASSERT_TRUE(!snapshot.value().active_layout.fingerprint.empty());

    const auto json = serialize_working_color_production_snapshot_json(snapshot.value());
    ASSERT_TRUE(json.ok());

    std::string legacy_json = strip_json_object_field(json.value(), "\"active_layout\"");
    ASSERT_TRUE(legacy_json.find("\"active_layout\"") == std::string::npos);
    legacy_json = replace_json_string_field_contents(
        std::move(legacy_json),
        "\"active_fingerprint\"",
        "");
    legacy_json = replace_json_scalar_field_contents(
        std::move(legacy_json),
        "\"layout_explicit_node_count\"",
        "0");
    legacy_json = replace_json_scalar_field_contents(
        std::move(legacy_json),
        "\"layout_auto_candidate_count\"",
        "0");
    legacy_json = replace_json_scalar_field_contents(
        std::move(legacy_json),
        "\"layout_duplicate_slot_count\"",
        "0");
    legacy_json = replace_json_scalar_field_contents(
        std::move(legacy_json),
        "\"layout_overlap_count\"",
        "0");
    legacy_json = replace_json_scalar_field_contents(
        std::move(legacy_json),
        "\"layout_backflow_edge_count\"",
        "0");
    legacy_json = replace_json_scalar_field_contents(
        std::move(legacy_json),
        "\"layout_undersized_node_count\"",
        "0");
    legacy_json = replace_json_scalar_field_contents(
        std::move(legacy_json),
        "\"layout_requires_reflow\"",
        snapshot.value().active_layout.diagnostics.requires_reflow ? "false" : "true");
    legacy_json = replace_json_scalar_field_contents(
        std::move(legacy_json),
        "\"publish_ready\"",
        snapshot.value().active_publish_ready ? "false" : "true");

    const auto restored = deserialize_working_color_production_snapshot_json(legacy_json);
    ASSERT_TRUE(restored.ok());
    ASSERT_EQ(
        restored.value().active_layout.version_id,
        snapshot.value().active_layout.version_id);
    ASSERT_EQ(
        restored.value().active_layout.fingerprint,
        snapshot.value().active_layout.fingerprint);
    ASSERT_EQ(
        restored.value().active_layout.nodes.size(),
        snapshot.value().active_layout.nodes.size());
    ASSERT_EQ(
        restored.value().workspace.active_fingerprint,
        snapshot.value().active_layout.fingerprint);
    ASSERT_EQ(
        restored.value().workspace.layout_explicit_node_count,
        snapshot.value().active_layout.diagnostics.explicitly_positioned_nodes);
    ASSERT_EQ(
        restored.value().workspace.layout_auto_candidate_count,
        snapshot.value().active_layout.diagnostics.auto_layout_candidates);
    ASSERT_EQ(
        restored.value().workspace.layout_requires_reflow,
        snapshot.value().active_layout.diagnostics.requires_reflow);
    ASSERT_EQ(
        restored.value().workspace.publish_ready,
        snapshot.value().active_publish_ready);
    return true;
}

TEST(working_color_workflow_manual_edits_formalize_manual_placement_mode) {
    auto document = std::make_shared<WorkingColorPipelineDocument>("Placement Session");
    WorkingColorWorkflowSession session(document);

    WorkingColorNodePlacement add_placement;
    add_placement.x = 910.0f;
    add_placement.y = 235.0f;
    add_placement.column = 3;
    add_placement.row = 1;
    add_placement.sort_key = 8;

    const auto added = session.add_node(WorkingColorNodeKind::Grade, add_placement, "Manual Grade");
    ASSERT_TRUE(added.ok());

    auto* added_node = find_working_color_node(session.staged_graph(), added.value());
    ASSERT_TRUE(added_node != nullptr);
    ASSERT_TRUE(added_node->placement.mode == WorkingColorNodePlacementMode::Manual);
    ASSERT_TRUE(added_node->placement.mode_explicit);

    WorkingColorNodePlacement moved = added_node->placement;
    moved.x += 32.0f;
    moved.y += 18.0f;
    moved.mode = WorkingColorNodePlacementMode::Auto;
    moved.mode_explicit = false;
    ASSERT_TRUE(session.move_node(added.value(), moved).ok());

    added_node = find_working_color_node(session.staged_graph(), added.value());
    ASSERT_TRUE(added_node != nullptr);
    ASSERT_TRUE(added_node->placement.mode == WorkingColorNodePlacementMode::Manual);
    ASSERT_TRUE(added_node->placement.mode_explicit);
    return true;
}

TEST(working_color_replace_graph_entrypoints_normalize_missing_mode_from_layout_context) {
    WorkingColorPipelineDocument document("Whole Graph Import");
    WorkingColorGraph auto_graph = make_default_working_color_graph();
    for (auto& node : auto_graph.nodes) {
        node.placement.mode_explicit = false;
    }

    ASSERT_TRUE(document.replace_version_graph(
        document.active_version_id(),
        auto_graph,
        "tester",
        "Import canonical auto layout").ok());
    const auto* imported_version = document.active_version();
    ASSERT_TRUE(imported_version != nullptr);
    for (const auto& node : imported_version->graph.nodes) {
        ASSERT_TRUE(node.placement.mode == WorkingColorNodePlacementMode::Auto);
        ASSERT_TRUE(node.placement.mode_explicit);
    }

    auto session_document = std::make_shared<WorkingColorPipelineDocument>("Staged Graph Import");
    WorkingColorWorkflowSession session(session_document);
    WorkingColorGraph manual_graph = make_default_working_color_graph();
    manual_graph.nodes[1].placement.x += 77.0f;
    manual_graph.nodes[1].placement.y += 21.0f;
    manual_graph.nodes[1].placement.mode = WorkingColorNodePlacementMode::Auto;
    manual_graph.nodes[1].placement.mode_explicit = false;

    ASSERT_TRUE(session.replace_staged_graph(manual_graph).ok());
    const auto* manual_node = find_working_color_node(
        session.staged_graph(),
        manual_graph.nodes[1].id);
    ASSERT_TRUE(manual_node != nullptr);
    ASSERT_TRUE(manual_node->placement.mode == WorkingColorNodePlacementMode::Manual);
    ASSERT_TRUE(manual_node->placement.mode_explicit);
    return true;
}

TEST(working_color_replace_graph_layout_only_move_emits_layout_updated_audit) {
    WorkingColorPipelineDocument document("Layout Audit");
    const auto version_id = document.active_version_id();
    const auto* active_version = document.active_version();
    ASSERT_TRUE(active_version != nullptr);

    WorkingColorGraph graph = active_version->graph;
    graph.nodes[1].placement.x += 96.0f;
    graph.nodes[1].placement.y += 28.0f;
    graph.nodes[1].placement.mode = WorkingColorNodePlacementMode::Manual;
    graph.nodes[1].placement.mode_explicit = true;

    ASSERT_TRUE(document.replace_version_graph(version_id, graph, "tester").ok());

    const auto* updated_version = document.active_version();
    ASSERT_TRUE(updated_version != nullptr);
    ASSERT_EQ(
        updated_version->fingerprint,
        fingerprint_working_color_graph_state(updated_version->graph));

    const auto& audit_entry = document.audit_log().back();
    ASSERT_EQ(audit_entry.version_id, version_id);
    ASSERT_EQ(audit_entry.action, WorkingColorAuditAction::LayoutUpdated);
    ASSERT_EQ(audit_entry.fingerprint, updated_version->fingerprint);
    ASSERT_TRUE(audit_entry.summary.find("layout") != std::string::npos);
    ASSERT_TRUE(audit_entry.summary.find("1 node") != std::string::npos);

    const auto json = document.serialize_json();
    ASSERT_TRUE(json.ok());
    const auto restored = WorkingColorPipelineDocument::deserialize_json(json.value());
    ASSERT_TRUE(restored.ok());
    ASSERT_TRUE(!restored.value().audit_log().empty());
    const auto& restored_entry = restored.value().audit_log().back();
    ASSERT_EQ(restored_entry.action, WorkingColorAuditAction::LayoutUpdated);
    ASSERT_EQ(restored_entry.fingerprint, updated_version->fingerprint);
    return true;
}

TEST(working_color_replace_graph_non_layout_edit_emits_graph_updated_audit) {
    WorkingColorPipelineDocument document("Graph Audit");
    const auto version_id = document.active_version_id();
    const auto* active_version = document.active_version();
    ASSERT_TRUE(active_version != nullptr);

    WorkingColorGraph graph = active_version->graph;
    auto* transform_node = find_working_color_node(graph, graph.nodes[1].id);
    ASSERT_TRUE(transform_node != nullptr);
    auto* transform_settings =
        std::get_if<WorkingColorTransformSettings>(&transform_node->settings);
    ASSERT_TRUE(transform_settings != nullptr);
    transform_settings->dst_color_space = ColorSpace::Rec2020;

    ASSERT_TRUE(document.replace_version_graph(version_id, graph, "tester").ok());

    const auto* updated_version = document.active_version();
    ASSERT_TRUE(updated_version != nullptr);
    const auto& audit_entry = document.audit_log().back();
    ASSERT_EQ(audit_entry.version_id, version_id);
    ASSERT_EQ(audit_entry.action, WorkingColorAuditAction::GraphUpdated);
    ASSERT_EQ(audit_entry.fingerprint, updated_version->fingerprint);
    ASSERT_TRUE(audit_entry.summary.find("graph") != std::string::npos);
    return true;
}

TEST(working_color_production_audit_summary_tracks_layout_updated_action_roundtrip) {
    auto document = std::make_shared<WorkingColorPipelineDocument>("Layout Summary");
    const auto version_id = document->active_version_id();
    const auto* active_version = document->active_version();
    ASSERT_TRUE(active_version != nullptr);

    WorkingColorGraph graph = active_version->graph;
    graph.nodes[1].placement.x += 72.0f;
    graph.nodes[1].placement.y += 24.0f;
    graph.nodes[1].placement.mode = WorkingColorNodePlacementMode::Manual;
    graph.nodes[1].placement.mode_explicit = true;
    ASSERT_TRUE(document->replace_version_graph(version_id, graph, "tester").ok());

    WorkingColorProductionCoordinator coordinator(document);
    const auto summary = coordinator.audit_summary();
    ASSERT_EQ(summary.event_count, static_cast<i64>(document->audit_log().size()));
    ASSERT_EQ(summary.last_action, WorkingColorAuditAction::LayoutUpdated);
    ASSERT_EQ(summary.last_version_id, version_id);
    ASSERT_EQ(summary.layout_update_count, 1);

    WorkingColorProductionSnapshot snapshot;
    snapshot.audit_summary = summary;
    const auto json = serialize_working_color_production_snapshot_json(snapshot);
    ASSERT_TRUE(json.ok());
    const auto restored = deserialize_working_color_production_snapshot_json(json.value());
    ASSERT_TRUE(restored.ok());
    ASSERT_EQ(restored.value().audit_summary.last_action, WorkingColorAuditAction::LayoutUpdated);
    ASSERT_EQ(restored.value().audit_summary.layout_update_count, 1);
    return true;
}

TEST(working_color_create_version_normalizes_legacy_manual_placement_before_fingerprint_and_audit) {
    WorkingColorPipelineDocument document("Fork Placement Version");
    auto* source_version = document.active_version();
    ASSERT_TRUE(source_version != nullptr);

    WorkingColorGraph legacy_graph = source_version->graph;
    const auto manual_node_id = legacy_graph.nodes[1].id;
    legacy_graph.nodes[1].placement.x += 63.0f;
    legacy_graph.nodes[1].placement.y += 19.0f;
    legacy_graph.nodes[1].placement.mode = WorkingColorNodePlacementMode::Auto;
    legacy_graph.nodes[1].placement.mode_explicit = false;

    source_version->graph = legacy_graph;
    source_version->fingerprint.clear();

    const auto created = document.create_version(
        "Fork Placement Child",
        "tester",
        "Fork legacy implicit manual placement");
    ASSERT_TRUE(created.ok());

    const auto* child_version = document.find_version(created.value());
    ASSERT_TRUE(child_version != nullptr);

    const auto* child_node = find_working_color_node(
        child_version->graph,
        manual_node_id);
    ASSERT_TRUE(child_node != nullptr);
    ASSERT_TRUE(child_node->placement.mode == WorkingColorNodePlacementMode::Manual);
    ASSERT_TRUE(child_node->placement.mode_explicit);

    const auto compiled_child = compile_working_color_graph(child_version->graph);
    ASSERT_TRUE(compiled_child.ok());
    ASSERT_EQ(child_version->fingerprint, compiled_child.value().fingerprint);

    bool saw_version_created = false;
    for (const auto& entry : document.audit_log()) {
        if (entry.action == WorkingColorAuditAction::VersionCreated &&
            entry.version_id == child_version->id) {
            saw_version_created = true;
            ASSERT_EQ(entry.fingerprint, compiled_child.value().fingerprint);
            break;
        }
    }
    ASSERT_TRUE(saw_version_created);
    return true;
}

TEST(working_color_graph_json_import_derives_missing_mode_using_layout_context) {
    WorkingColorGraph auto_graph = make_default_working_color_graph();
    const auto auto_json = serialize_working_color_graph_json(auto_graph);
    ASSERT_TRUE(auto_json.ok());

    const auto restored_auto = deserialize_working_color_graph_json(
        strip_placement_mode_fields(auto_json.value()));
    ASSERT_TRUE(restored_auto.ok());
    for (const auto& node : restored_auto.value().nodes) {
        ASSERT_TRUE(node.placement.mode == WorkingColorNodePlacementMode::Auto);
        ASSERT_TRUE(node.placement.mode_explicit);
    }

    WorkingColorGraph manual_graph = make_default_working_color_graph();
    const auto manual_node_id = manual_graph.nodes[1].id;
    manual_graph.nodes[1].placement.x += 91.0f;
    manual_graph.nodes[1].placement.y += 27.0f;

    const auto manual_json = serialize_working_color_graph_json(manual_graph);
    ASSERT_TRUE(manual_json.ok());

    const auto restored_manual = deserialize_working_color_graph_json(
        strip_placement_mode_fields(manual_json.value()));
    ASSERT_TRUE(restored_manual.ok());
    const auto* restored_manual_node = find_working_color_node(
        restored_manual.value(),
        manual_node_id);
    ASSERT_TRUE(restored_manual_node != nullptr);
    ASSERT_TRUE(restored_manual_node->placement.mode == WorkingColorNodePlacementMode::Manual);
    ASSERT_TRUE(restored_manual_node->placement.mode_explicit);
    ASSERT_TRUE(restored_manual.value().nodes.front().placement.mode ==
                WorkingColorNodePlacementMode::Auto);
    return true;
}

TEST(working_color_document_json_import_formalizes_legacy_scene_and_display_reference_semantics) {
    WorkingColorPipelineDocument document("Reference Semantics Import");
    auto* source_version = document.active_version();
    ASSERT_TRUE(source_version != nullptr);

    WorkingColorGraph graph = make_default_working_color_graph(
        ColorSpace::Rec709,
        TransferFunction::Gamma22,
        ColorSpace::ACES2065_1,
        TransferFunction::Linear,
        ColorSpace::Rec709,
        TransferFunction::Gamma22);
    const auto scene_node_id = graph.nodes[1].id;
    const auto display_node = insert_working_color_node_between(
        graph,
        graph.nodes[2].id,
        graph.output_node,
        WorkingColorNodeKind::DisplayTransform,
        "Cinema Display");
    ASSERT_TRUE(display_node.ok());

    auto* display = find_working_color_node(graph, display_node.value());
    ASSERT_TRUE(display != nullptr);
    WorkingColorDisplaySettings display_settings;
    display_settings.profile_name = "Cinema HDR";
    display_settings.color_space = ColorSpace::DCI_P3;
    display_settings.transfer = TransferFunction::PQ;
    display_settings.peak_luminance = 1200.0f;
    display_settings.min_luminance = 0.01f;
    display_settings.white_point_x = 0.3140f;
    display_settings.white_point_y = 0.3510f;
    display_settings.is_hdr = true;
    display_settings.apply_calibration_lut = false;
    display->settings = display_settings;

    auto* output = find_working_color_node(graph, graph.output_node);
    ASSERT_TRUE(output != nullptr);
    auto* output_settings = std::get_if<WorkingColorEndpointSettings>(&output->settings);
    ASSERT_TRUE(output_settings != nullptr);
    output_settings->label = "Legacy Output SDR";
    output_settings->color_space = ColorSpace::sRGB;
    output_settings->transfer = TransferFunction::sRGB;

    source_version->graph = graph;
    source_version->fingerprint.clear();

    const auto canonical_fingerprint = fingerprint_working_color_graph(source_version->graph);
    const auto json = document.serialize_json();
    ASSERT_TRUE(json.ok());
    ASSERT_TRUE(json.value().find("\"reference_semantics\"") != std::string::npos);

    const auto legacy_json = strip_reference_semantics_fields(json.value());
    ASSERT_TRUE(legacy_json.find("\"reference_semantics\"") == std::string::npos);

    auto restored = WorkingColorPipelineDocument::deserialize_json(legacy_json);
    ASSERT_TRUE(restored.ok());
    auto restored_document = restored.value();
    const auto* restored_version = restored_document.active_version();
    ASSERT_TRUE(restored_version != nullptr);

    const auto& semantics = restored_version->graph.reference_semantics;
    const SemanticVersion expected_semantics_version{1, 0, 0};
    ASSERT_EQ(semantics.schema_version, expected_semantics_version);
    ASSERT_EQ(semantics.scene.source, WorkingColorReferenceSource::ColorTransform);
    ASSERT_EQ(semantics.scene.source_node, scene_node_id);
    ASSERT_EQ(semantics.scene.color_space, ColorSpace::ACES2065_1);
    ASSERT_EQ(semantics.scene.transfer, TransferFunction::Linear);
    ASSERT_EQ(semantics.display.source, WorkingColorReferenceSource::DisplayTransform);
    ASSERT_EQ(semantics.display.source_node, display_node.value());
    ASSERT_EQ(semantics.display.profile_name, std::string("Cinema HDR"));
    ASSERT_EQ(semantics.display.color_space, ColorSpace::DCI_P3);
    ASSERT_EQ(semantics.display.transfer, TransferFunction::PQ);
    ASSERT_NEAR(semantics.display.peak_luminance, 1200.0f, 1.0e-6f);
    ASSERT_NEAR(semantics.display.min_luminance, 0.01f, 1.0e-6f);
    ASSERT_NEAR(semantics.display.white_point_x, 0.3140f, 1.0e-6f);
    ASSERT_NEAR(semantics.display.white_point_y, 0.3510f, 1.0e-6f);
    ASSERT_TRUE(semantics.display.is_hdr);

    ASSERT_EQ(
        fingerprint_working_color_graph(restored_version->graph),
        canonical_fingerprint);

    const auto exported = restored_document.serialize_json();
    ASSERT_TRUE(exported.ok());
    ASSERT_TRUE(exported.value().find("\"reference_semantics\"") != std::string::npos);
    ASSERT_TRUE(exported.value().find("\"profile_name\":\"Cinema HDR\"") != std::string::npos);
    return true;
}

TEST(working_color_production_snapshot_roundtrip_preserves_reference_semantics_in_version_record) {
    auto document = std::make_shared<WorkingColorPipelineDocument>("Reference Snapshot");
    auto* active_version = document->active_version();
    ASSERT_TRUE(active_version != nullptr);

    WorkingColorGraph graph = make_default_working_color_graph(
        ColorSpace::Rec709,
        TransferFunction::Gamma22,
        ColorSpace::ACES2065_1,
        TransferFunction::Linear,
        ColorSpace::Rec709,
        TransferFunction::Gamma22);
    const auto scene_node_id = graph.nodes[1].id;

    const auto display_node = insert_working_color_node_between(
        graph,
        graph.nodes[2].id,
        graph.output_node,
        WorkingColorNodeKind::DisplayTransform,
        "Cinema Display");
    ASSERT_TRUE(display_node.ok());

    auto* display = find_working_color_node(graph, display_node.value());
    ASSERT_TRUE(display != nullptr);
    auto* display_settings = std::get_if<WorkingColorDisplaySettings>(&display->settings);
    ASSERT_TRUE(display_settings != nullptr);
    display_settings->profile_name = "Cinema HDR";
    display_settings->color_space = ColorSpace::DCI_P3;
    display_settings->transfer = TransferFunction::PQ;
    display_settings->peak_luminance = 1200.0f;
    display_settings->min_luminance = 0.01f;
    display_settings->white_point_x = 0.3140f;
    display_settings->white_point_y = 0.3510f;
    display_settings->is_hdr = true;
    display_settings->apply_calibration_lut = false;

    ASSERT_TRUE(document->replace_version_graph(active_version->id, graph, "tester").ok());

    WorkingColorProductionCoordinator coordinator(document);
    const auto snapshot = coordinator.snapshot();
    ASSERT_TRUE(snapshot.ok());
    ASSERT_EQ(snapshot.value().versions.size(), 1u);

    const auto& version_record = snapshot.value().versions.front();
    ASSERT_EQ(version_record.version_id, active_version->id);
    ASSERT_EQ(version_record.reference_semantics.scene.source, WorkingColorReferenceSource::ColorTransform);
    ASSERT_EQ(version_record.reference_semantics.scene.source_node, scene_node_id);
    ASSERT_EQ(version_record.reference_semantics.display.source, WorkingColorReferenceSource::DisplayTransform);
    ASSERT_EQ(version_record.reference_semantics.display.source_node, display_node.value());
    ASSERT_EQ(version_record.scene.source, WorkingColorReferenceSource::ColorTransform);
    ASSERT_EQ(version_record.scene.source_node, scene_node_id);
    ASSERT_EQ(version_record.scene.color_space, ColorSpace::ACES2065_1);
    ASSERT_EQ(version_record.scene.transfer, TransferFunction::Linear);
    ASSERT_EQ(version_record.display.source, WorkingColorReferenceSource::DisplayTransform);
    ASSERT_EQ(version_record.display.source_node, display_node.value());
    ASSERT_EQ(version_record.display.profile_name, std::string("Cinema HDR"));
    ASSERT_EQ(version_record.display.color_space, ColorSpace::DCI_P3);
    ASSERT_EQ(version_record.display.transfer, TransferFunction::PQ);
    ASSERT_NEAR(version_record.display.peak_luminance, 1200.0f, 1.0e-6f);
    ASSERT_NEAR(version_record.display.min_luminance, 0.01f, 1.0e-6f);
    ASSERT_NEAR(version_record.display.white_point_x, 0.3140f, 1.0e-6f);
    ASSERT_NEAR(version_record.display.white_point_y, 0.3510f, 1.0e-6f);
    ASSERT_TRUE(version_record.display.is_hdr);
    ASSERT_TRUE(version_record.bridge_contracts_valid);
    ASSERT_TRUE(version_record.bridge_manifest_resolved);
    ASSERT_EQ(
        snapshot.value().active_reference_semantics.display.profile_name,
        std::string("Cinema HDR"));

    const auto json = serialize_working_color_production_snapshot_json(snapshot.value());
    ASSERT_TRUE(json.ok());
    ASSERT_TRUE(json.value().find("\"reference_semantics\"") != std::string::npos);
    ASSERT_TRUE(json.value().find("\"active_reference_semantics\"") != std::string::npos);
    ASSERT_TRUE(json.value().find("}},\"scene\":{") == std::string::npos);
    ASSERT_TRUE(json.value().find("\"profile_name\":\"Cinema HDR\"") != std::string::npos);

    const auto restored = deserialize_working_color_production_snapshot_json(json.value());
    ASSERT_TRUE(restored.ok());
    ASSERT_EQ(restored.value().versions.size(), 1u);
    ASSERT_EQ(
        restored.value().active_reference_semantics.display.profile_name,
        std::string("Cinema HDR"));
    ASSERT_EQ(
        restored.value().active_reference_semantics.scene.source_node,
        scene_node_id);

    const auto& roundtrip = restored.value().versions.front();
    ASSERT_EQ(roundtrip.version_id, version_record.version_id);
    ASSERT_EQ(roundtrip.reference_semantics.scene.source, version_record.reference_semantics.scene.source);
    ASSERT_EQ(
        roundtrip.reference_semantics.scene.source_node,
        version_record.reference_semantics.scene.source_node);
    ASSERT_EQ(
        roundtrip.reference_semantics.display.profile_name,
        version_record.reference_semantics.display.profile_name);
    ASSERT_EQ(roundtrip.scene.source, version_record.scene.source);
    ASSERT_EQ(roundtrip.scene.source_node, version_record.scene.source_node);
    ASSERT_EQ(roundtrip.scene.color_space, version_record.scene.color_space);
    ASSERT_EQ(roundtrip.scene.transfer, version_record.scene.transfer);
    ASSERT_EQ(roundtrip.display.source, version_record.display.source);
    ASSERT_EQ(roundtrip.display.source_node, version_record.display.source_node);
    ASSERT_EQ(roundtrip.display.profile_name, version_record.display.profile_name);
    ASSERT_EQ(roundtrip.display.color_space, version_record.display.color_space);
    ASSERT_EQ(roundtrip.display.transfer, version_record.display.transfer);
    ASSERT_NEAR(roundtrip.display.peak_luminance, version_record.display.peak_luminance, 1.0e-6f);
    ASSERT_NEAR(roundtrip.display.min_luminance, version_record.display.min_luminance, 1.0e-6f);
    ASSERT_NEAR(roundtrip.display.white_point_x, version_record.display.white_point_x, 1.0e-6f);
    ASSERT_NEAR(roundtrip.display.white_point_y, version_record.display.white_point_y, 1.0e-6f);
    ASSERT_EQ(roundtrip.display.is_hdr, version_record.display.is_hdr);
    ASSERT_EQ(roundtrip.bridge_contracts_valid, version_record.bridge_contracts_valid);
    ASSERT_EQ(roundtrip.bridge_manifest_resolved, version_record.bridge_manifest_resolved);
    return true;
}

TEST(working_color_production_snapshot_json_import_formalizes_partial_reference_semantics_payload) {
    auto document = std::make_shared<WorkingColorPipelineDocument>("Legacy Reference Snapshot");
    auto* active_version = document->active_version();
    ASSERT_TRUE(active_version != nullptr);

    WorkingColorGraph graph = make_default_working_color_graph(
        ColorSpace::Rec709,
        TransferFunction::Gamma22,
        ColorSpace::ACES2065_1,
        TransferFunction::Linear,
        ColorSpace::Rec709,
        TransferFunction::Gamma22);

    const auto display_node = insert_working_color_node_between(
        graph,
        graph.nodes[2].id,
        graph.output_node,
        WorkingColorNodeKind::DisplayTransform,
        "Cinema Display");
    ASSERT_TRUE(display_node.ok());

    auto* display = find_working_color_node(graph, display_node.value());
    ASSERT_TRUE(display != nullptr);
    auto* display_settings = std::get_if<WorkingColorDisplaySettings>(&display->settings);
    ASSERT_TRUE(display_settings != nullptr);
    display_settings->profile_name = "Cinema HDR";
    display_settings->color_space = ColorSpace::DCI_P3;
    display_settings->transfer = TransferFunction::PQ;
    display_settings->peak_luminance = 1200.0f;
    display_settings->min_luminance = 0.01f;
    display_settings->white_point_x = 0.3140f;
    display_settings->white_point_y = 0.3510f;
    display_settings->is_hdr = true;
    display_settings->apply_calibration_lut = false;

    ASSERT_TRUE(document->replace_version_graph(active_version->id, graph, "tester").ok());

    WorkingColorProductionCoordinator coordinator(document);
    const auto snapshot = coordinator.snapshot();
    ASSERT_TRUE(snapshot.ok());
    ASSERT_EQ(snapshot.value().versions.size(), 1u);

    const auto legacy_json = make_partial_legacy_reference_snapshot_json(snapshot.value());
    ASSERT_TRUE(legacy_json.find("\"active_reference_semantics\"") == std::string::npos);
    ASSERT_TRUE(legacy_json.find("\"reference_semantics\":{\"schema_version\":\"1.0.0\"}") !=
                std::string::npos);

    const auto restored = deserialize_working_color_production_snapshot_json(legacy_json);
    ASSERT_TRUE(restored.ok());
    ASSERT_EQ(restored.value().versions.size(), 1u);

    const auto& restored_version = restored.value().versions.front();
    ASSERT_EQ(
        restored_version.reference_semantics.scene.source,
        snapshot.value().versions.front().scene.source);
    ASSERT_EQ(
        restored_version.reference_semantics.scene.source_node,
        snapshot.value().versions.front().scene.source_node);
    ASSERT_EQ(
        restored_version.reference_semantics.display.profile_name,
        snapshot.value().versions.front().display.profile_name);
    ASSERT_EQ(
        restored.value().active_reference_semantics.display.profile_name,
        snapshot.value().versions.front().display.profile_name);
    ASSERT_EQ(
        restored.value().active_reference_semantics.scene.source_node,
        snapshot.value().versions.front().scene.source_node);

    const auto canonical = serialize_working_color_production_snapshot_json(restored.value());
    ASSERT_TRUE(canonical.ok());
    ASSERT_TRUE(canonical.value().find("\"active_reference_semantics\"") != std::string::npos);
    ASSERT_TRUE(canonical.value().find("\"reference_semantics\"") != std::string::npos);
    ASSERT_TRUE(canonical.value().find("}},\"scene\":{") == std::string::npos);
    ASSERT_TRUE(canonical.value().find("\"profile_name\":\"Cinema HDR\"") != std::string::npos);
    return true;
}

TEST(working_color_graph_roundtrip_preserves_explicit_scene_and_display_reference_modes) {
    auto document = std::make_shared<WorkingColorPipelineDocument>("Reference Mode Roundtrip");
    auto* active_version = document->active_version();
    ASSERT_TRUE(active_version != nullptr);

    WorkingColorGraph graph = make_default_working_color_graph(
        ColorSpace::Rec709,
        TransferFunction::Gamma22,
        ColorSpace::ACES2065_1,
        TransferFunction::Linear,
        ColorSpace::Rec709,
        TransferFunction::Gamma22);

    auto* input = find_working_color_node(graph, graph.input_node);
    ASSERT_TRUE(input != nullptr);
    auto* input_settings = std::get_if<WorkingColorEndpointSettings>(&input->settings);
    ASSERT_TRUE(input_settings != nullptr);
    input_settings->label = "Camera Input";
    input_settings->color_space = ColorSpace::Rec2020;
    input_settings->transfer = TransferFunction::HLG;

    auto* output = find_working_color_node(graph, graph.output_node);
    ASSERT_TRUE(output != nullptr);
    auto* output_settings = std::get_if<WorkingColorEndpointSettings>(&output->settings);
    ASSERT_TRUE(output_settings != nullptr);
    output_settings->label = "Pipeline Output";
    output_settings->color_space = ColorSpace::Rec2020;
    output_settings->transfer = TransferFunction::HLG;

    graph.reference_semantics.schema_version = SemanticVersion{1, 0, 0};
    graph.reference_semantics.scene.mode = WorkingColorReferenceMode::Explicit;
    graph.reference_semantics.scene.source = WorkingColorReferenceSource::InputEndpoint;
    graph.reference_semantics.scene.source_node = graph.input_node;
    graph.reference_semantics.scene.color_space = ColorSpace::Rec2020;
    graph.reference_semantics.scene.transfer = TransferFunction::HLG;
    graph.reference_semantics.display.mode = WorkingColorReferenceMode::Explicit;
    graph.reference_semantics.display.source = WorkingColorReferenceSource::OutputEndpoint;
    graph.reference_semantics.display.source_node = graph.output_node;
    graph.reference_semantics.display.profile_name = "Client Review Monitor";
    graph.reference_semantics.display.color_space = ColorSpace::DCI_P3;
    graph.reference_semantics.display.transfer = TransferFunction::PQ;
    graph.reference_semantics.display.peak_luminance = 600.0f;
    graph.reference_semantics.display.min_luminance = 0.005f;
    graph.reference_semantics.display.white_point_x = 0.3140f;
    graph.reference_semantics.display.white_point_y = 0.3510f;
    graph.reference_semantics.display.is_hdr = true;

    const auto json = serialize_working_color_graph_json(graph);
    ASSERT_TRUE(json.ok());
    ASSERT_TRUE(json.value().find("\"profile_name\":\"Client Review Monitor\"") !=
                std::string::npos);

    const auto restored = deserialize_working_color_graph_json(json.value());
    ASSERT_TRUE(restored.ok());
    const SemanticVersion expected_semantics_version{1, 0, 0};
    ASSERT_EQ(restored.value().reference_semantics.schema_version, expected_semantics_version);
    ASSERT_EQ(
        restored.value().reference_semantics.scene.mode,
        WorkingColorReferenceMode::Explicit);
    ASSERT_EQ(
        restored.value().reference_semantics.scene.source,
        WorkingColorReferenceSource::InputEndpoint);
    ASSERT_EQ(restored.value().reference_semantics.scene.source_node, graph.input_node);
    ASSERT_EQ(restored.value().reference_semantics.scene.color_space, ColorSpace::Rec2020);
    ASSERT_EQ(restored.value().reference_semantics.scene.transfer, TransferFunction::HLG);
    ASSERT_EQ(
        restored.value().reference_semantics.display.mode,
        WorkingColorReferenceMode::Explicit);
    ASSERT_EQ(
        restored.value().reference_semantics.display.source,
        WorkingColorReferenceSource::OutputEndpoint);
    ASSERT_EQ(restored.value().reference_semantics.display.source_node, graph.output_node);
    ASSERT_EQ(
        restored.value().reference_semantics.display.profile_name,
        std::string("Client Review Monitor"));
    ASSERT_EQ(restored.value().reference_semantics.display.color_space, ColorSpace::DCI_P3);
    ASSERT_EQ(restored.value().reference_semantics.display.transfer, TransferFunction::PQ);
    ASSERT_NEAR(
        restored.value().reference_semantics.display.peak_luminance,
        600.0f,
        1.0e-6f);
    ASSERT_NEAR(
        restored.value().reference_semantics.display.min_luminance,
        0.005f,
        1.0e-6f);
    ASSERT_NEAR(
        restored.value().reference_semantics.display.white_point_x,
        0.3140f,
        1.0e-6f);
    ASSERT_NEAR(
        restored.value().reference_semantics.display.white_point_y,
        0.3510f,
        1.0e-6f);
    ASSERT_TRUE(restored.value().reference_semantics.display.is_hdr);

    ASSERT_TRUE(document->replace_version_graph(active_version->id, restored.value(), "tester").ok());

    WorkingColorProductionCoordinator coordinator(document);
    const auto snapshot = coordinator.snapshot();
    ASSERT_TRUE(snapshot.ok());
    ASSERT_EQ(
        snapshot.value().active_reference_semantics.scene.source,
        WorkingColorReferenceSource::InputEndpoint);
    ASSERT_EQ(
        snapshot.value().active_reference_semantics.scene.mode,
        WorkingColorReferenceMode::Explicit);
    ASSERT_EQ(
        snapshot.value().active_reference_semantics.scene.source_node,
        graph.input_node);
    ASSERT_EQ(
        snapshot.value().active_reference_semantics.display.profile_name,
        std::string("Client Review Monitor"));
    ASSERT_EQ(
        snapshot.value().active_reference_semantics.display.mode,
        WorkingColorReferenceMode::Explicit);
    ASSERT_EQ(
        snapshot.value().active_reference_semantics.display.transfer,
        TransferFunction::PQ);
    ASSERT_NEAR(
        snapshot.value().active_reference_semantics.display.peak_luminance,
        600.0f,
        1.0e-6f);
    ASSERT_EQ(snapshot.value().versions.size(), 1u);
    ASSERT_EQ(
        snapshot.value().versions.front().reference_semantics.scene.source,
        WorkingColorReferenceSource::InputEndpoint);
    ASSERT_EQ(
        snapshot.value().versions.front().reference_semantics.display.profile_name,
        std::string("Client Review Monitor"));
    return true;
}

TEST(working_color_production_snapshot_import_restores_workspace_from_summary_when_descriptor_blank) {
    auto document = std::make_shared<WorkingColorPipelineDocument>("Workspace Summary Restore");
    auto* active_version = document->active_version();
    ASSERT_TRUE(active_version != nullptr);

    WorkingColorGraph graph =
        make_graph_with_explicit_reference_semantics("Workspace Summary HDR");
    ASSERT_TRUE(document->replace_version_graph(active_version->id, graph, "tester").ok());

    const ScopedTempJsonFile primary_path("hola_working_color_snapshot_summary_primary");
    const ScopedTempJsonFile recovery_path("hola_working_color_snapshot_summary_recovery");

    WorkingColorProductionCoordinator coordinator(document);
    WorkingColorProductionSyncOptions options;
    options.workspace.binding_key = "color.working.snapshot.summary";
    options.workspace.display_name = "Workspace Summary Restore";
    options.workspace.primary_path = primary_path.string();
    options.workspace.recovery_path = recovery_path.string();
    options.workspace.surface = "hola.color.working.summary";
    options.workspace.kind = "working_color_pipeline_snapshot_summary";
    options.workspace.modified = true;
    options.workspace.restore_on_launch = false;

    const auto snapshot = coordinator.snapshot(options);
    ASSERT_TRUE(snapshot.ok());
    ASSERT_EQ(snapshot.value().workspace.binding_key, options.workspace.binding_key);

    const auto json = serialize_working_color_production_snapshot_json(snapshot.value());
    ASSERT_TRUE(json.ok());
    ASSERT_TRUE(json.value().find("\"workspace_summary\"") != std::string::npos);

    const auto blank_descriptor_json = replace_json_string_field_contents(
        json.value(),
        "\"workspace_descriptor_json\"",
        "   ");
    ASSERT_TRUE(blank_descriptor_json.find("\"workspace_descriptor_json\":\"   \"") !=
                std::string::npos);

    const auto restored =
        deserialize_working_color_production_snapshot_json(blank_descriptor_json);
    ASSERT_TRUE(restored.ok());
    ASSERT_EQ(restored.value().workspace.document_id, snapshot.value().workspace.document_id);
    ASSERT_EQ(
        restored.value().workspace.active_version_id,
        snapshot.value().workspace.active_version_id);
    ASSERT_EQ(restored.value().workspace.binding_key, options.workspace.binding_key);
    ASSERT_EQ(restored.value().workspace.display_name, options.workspace.display_name);
    ASSERT_EQ(restored.value().workspace.primary_path, snapshot.value().workspace.primary_path);
    ASSERT_EQ(restored.value().workspace.recovery_path, snapshot.value().workspace.recovery_path);
    ASSERT_EQ(restored.value().workspace.surface, options.workspace.surface);
    ASSERT_EQ(restored.value().workspace.kind, options.workspace.kind);
    ASSERT_TRUE(restored.value().workspace.modified);
    ASSERT_TRUE(!restored.value().workspace.restore_on_launch);
    ASSERT_EQ(
        restored.value().workspace.active_reference_semantics.scene.source_node,
        graph.input_node);
    ASSERT_EQ(
        restored.value().workspace.active_reference_semantics.display.profile_name,
        std::string("Workspace Summary HDR"));
    ASSERT_EQ(
        restored.value().active_reference_semantics.display.profile_name,
        std::string("Workspace Summary HDR"));
    return true;
}

TEST(working_color_production_snapshot_import_restores_workspace_legacy_route_aliases_from_summary_when_descriptor_blank) {
    auto document = std::make_shared<WorkingColorPipelineDocument>("Workspace Summary Route Alias Restore");
    auto* active_version = document->active_version();
    ASSERT_TRUE(active_version != nullptr);

    WorkingColorGraph graph =
        make_graph_with_explicit_reference_semantics("Workspace Route Alias HDR");
    ASSERT_TRUE(document->replace_version_graph(active_version->id, graph, "tester").ok());

    WorkingColorProductionCoordinator coordinator(document);
    WorkingColorProductionSyncOptions options;
    options.workspace.binding_key = "color.working.snapshot.route_alias";
    options.workspace.display_name = "Workspace Summary Route Alias Restore";
    options.workspace.primary_path = "workspace://working-color-route-alias-primary";
    options.workspace.recovery_path = "workspace://working-color-route-alias-recovery";
    options.workspace.surface = "hola.color.working.route_alias";
    options.workspace.kind = "working_color_pipeline_snapshot_route_alias";
    options.workspace.modified = true;
    options.workspace.restore_on_launch = false;

    node::ObjectLifecycleRoute route;
    route.project = node::make_internal_anchor(
        node::ObjectKind::Project,
        StableId::generate(),
        "core.project");
    route.timeline = node::make_internal_anchor(
        node::ObjectKind::Timeline,
        StableId::generate(),
        "core.timeline");
    route.history = node::make_internal_anchor(
        node::ObjectKind::HistoryRecord,
        StableId::generate(),
        "core.history");
    route.delivery = node::make_internal_anchor(
        node::ObjectKind::DeliveryPackage,
        StableId::generate(),
        "core.delivery");
    ASSERT_TRUE(document->bind_lifecycle_route(route, "tester").ok());

    const auto snapshot = coordinator.snapshot(options);
    ASSERT_TRUE(snapshot.ok());

    const auto json = serialize_working_color_production_snapshot_json(snapshot.value());
    ASSERT_TRUE(json.ok());

    std::string legacy_summary_json = replace_json_string_field_contents(
        json.value(),
        "\"workspace_descriptor_json\"",
        "   ");
    legacy_summary_json = replace_json_field_key(
        std::move(legacy_summary_json),
        "\"project_id\"",
        "\"project_route_id\"");
    legacy_summary_json = replace_json_field_key(
        std::move(legacy_summary_json),
        "\"timeline_id\"",
        "\"timeline_route_id\"");
    legacy_summary_json = replace_json_field_key(
        std::move(legacy_summary_json),
        "\"history_id\"",
        "\"history_route_id\"");
    legacy_summary_json = replace_json_field_key(
        std::move(legacy_summary_json),
        "\"delivery_id\"",
        "\"delivery_route_id\"");

    ASSERT_TRUE(legacy_summary_json.find("\"workspace_descriptor_json\":\"   \"") !=
                std::string::npos);
    ASSERT_TRUE(legacy_summary_json.find("\"project_route_id\"") != std::string::npos);
    ASSERT_TRUE(legacy_summary_json.find("\"timeline_route_id\"") != std::string::npos);
    ASSERT_TRUE(legacy_summary_json.find("\"history_route_id\"") != std::string::npos);
    ASSERT_TRUE(legacy_summary_json.find("\"delivery_route_id\"") != std::string::npos);

    const auto restored =
        deserialize_working_color_production_snapshot_json(legacy_summary_json);
    ASSERT_TRUE(restored.ok());
    ASSERT_EQ(restored.value().workspace.project_id, route.project.object_id);
    ASSERT_EQ(restored.value().workspace.timeline_id, route.timeline.object_id);
    ASSERT_EQ(restored.value().workspace.history_id, route.history.object_id);
    ASSERT_EQ(restored.value().workspace.delivery_id, route.delivery.object_id);
    ASSERT_EQ(
        restored.value().workspace.active_reference_semantics.display.profile_name,
        std::string("Workspace Route Alias HDR"));
    return true;
}

TEST(working_color_production_snapshot_import_falls_back_to_workspace_summary_when_descriptor_malformed) {
    auto document = std::make_shared<WorkingColorPipelineDocument>(
        "Workspace Summary Malformed Descriptor Restore");
    auto* active_version = document->active_version();
    ASSERT_TRUE(active_version != nullptr);

    WorkingColorGraph graph =
        make_graph_with_explicit_reference_semantics("Workspace Summary Malformed HDR");
    ASSERT_TRUE(document->replace_version_graph(active_version->id, graph, "tester").ok());

    WorkingColorProductionCoordinator coordinator(document);
    WorkingColorProductionSyncOptions options;
    options.workspace.binding_key = "color.working.snapshot.malformed_descriptor";
    options.workspace.display_name = "Workspace Summary Malformed Descriptor Restore";
    options.workspace.primary_path = "workspace://working-color-malformed-descriptor-primary";
    options.workspace.recovery_path = "workspace://working-color-malformed-descriptor-recovery";
    options.workspace.surface = "hola.color.working.malformed_descriptor";
    options.workspace.kind = "working_color_pipeline_snapshot_malformed_descriptor";
    options.workspace.modified = true;
    options.workspace.restore_on_launch = false;

    const auto snapshot = coordinator.snapshot(options);
    ASSERT_TRUE(snapshot.ok());

    const auto json = serialize_working_color_production_snapshot_json(snapshot.value());
    ASSERT_TRUE(json.ok());
    ASSERT_TRUE(json.value().find("\"workspace_summary\"") != std::string::npos);

    const auto malformed_descriptor_json = replace_json_string_field_contents(
        json.value(),
        "\"workspace_descriptor_json\"",
        "{");
    ASSERT_TRUE(malformed_descriptor_json.find("\"workspace_descriptor_json\":\"{\"") !=
                std::string::npos);

    const auto restored =
        deserialize_working_color_production_snapshot_json(malformed_descriptor_json);
    ASSERT_TRUE(restored.ok());
    ASSERT_EQ(restored.value().workspace.document_id, snapshot.value().workspace.document_id);
    ASSERT_EQ(
        restored.value().workspace.active_version_id,
        snapshot.value().workspace.active_version_id);
    ASSERT_EQ(restored.value().workspace.binding_key, options.workspace.binding_key);
    ASSERT_EQ(restored.value().workspace.display_name, options.workspace.display_name);
    ASSERT_EQ(
        restored.value().workspace.primary_path,
        snapshot.value().workspace.primary_path);
    ASSERT_EQ(
        restored.value().workspace.recovery_path,
        snapshot.value().workspace.recovery_path);
    ASSERT_EQ(restored.value().workspace.surface, options.workspace.surface);
    ASSERT_EQ(restored.value().workspace.kind, options.workspace.kind);
    ASSERT_TRUE(restored.value().workspace.modified);
    ASSERT_TRUE(!restored.value().workspace.restore_on_launch);
    ASSERT_EQ(
        restored.value().workspace.active_reference_semantics.scene.source_node,
        graph.input_node);
    ASSERT_EQ(
        restored.value().workspace.active_reference_semantics.display.profile_name,
        std::string("Workspace Summary Malformed HDR"));
    ASSERT_EQ(
        restored.value().active_reference_semantics.display.profile_name,
        std::string("Workspace Summary Malformed HDR"));
    return true;
}

TEST(working_color_production_snapshot_import_normalizes_workspace_summary_binding_when_descriptor_blank) {
    auto document = std::make_shared<WorkingColorPipelineDocument>(
        "Workspace Summary Binding Normalize");
    auto* active_version = document->active_version();
    ASSERT_TRUE(active_version != nullptr);

    WorkingColorGraph graph =
        make_graph_with_explicit_reference_semantics("Workspace Summary Binding HDR");
    ASSERT_TRUE(document->replace_version_graph(active_version->id, graph, "tester").ok());

    WorkingColorProductionCoordinator coordinator(document);
    WorkingColorProductionSyncOptions options;
    options.workspace.primary_path = "workspace://working-color-summary-normalize-primary";
    options.workspace.recovery_path = "workspace://working-color-summary-normalize-recovery";
    options.workspace.modified = true;
    options.workspace.restore_on_launch = false;

    const auto snapshot = coordinator.snapshot(options);
    ASSERT_TRUE(snapshot.ok());
    ASSERT_TRUE(!snapshot.value().workspace.write_primary_copy);
    ASSERT_TRUE(!snapshot.value().workspace.write_recovery_copy);

    const auto json = serialize_working_color_production_snapshot_json(snapshot.value());
    ASSERT_TRUE(json.ok());
    ASSERT_TRUE(json.value().find("\"write_primary_copy\":false") != std::string::npos);
    ASSERT_TRUE(json.value().find("\"write_recovery_copy\":false") != std::string::npos);

    std::string legacy_summary_json = replace_json_string_field_contents(
        json.value(),
        "\"workspace_descriptor_json\"",
        "   ");
    legacy_summary_json = replace_json_string_field_contents(
        std::move(legacy_summary_json),
        "\"binding_key\"",
        "");
    legacy_summary_json = replace_json_string_field_contents(
        std::move(legacy_summary_json),
        "\"module\"",
        "");
    legacy_summary_json = replace_json_string_field_contents(
        std::move(legacy_summary_json),
        "\"surface\"",
        "");
    legacy_summary_json = replace_json_string_field_contents(
        std::move(legacy_summary_json),
        "\"kind\"",
        "");
    legacy_summary_json = replace_json_string_field_contents(
        std::move(legacy_summary_json),
        "\"actor\"",
        "");

    const std::string write_primary_false = "\"write_primary_copy\":false";
    const size_t write_primary_pos = legacy_summary_json.find(write_primary_false);
    ASSERT_TRUE(write_primary_pos != std::string::npos);
    legacy_summary_json.replace(
        write_primary_pos,
        write_primary_false.size(),
        "\"write_primary_copy\":true");

    const std::string write_recovery_false = "\"write_recovery_copy\":false";
    const size_t write_recovery_pos = legacy_summary_json.find(write_recovery_false);
    ASSERT_TRUE(write_recovery_pos != std::string::npos);
    legacy_summary_json.replace(
        write_recovery_pos,
        write_recovery_false.size(),
        "\"write_recovery_copy\":true");

    const auto restored =
        deserialize_working_color_production_snapshot_json(legacy_summary_json);
    ASSERT_TRUE(restored.ok());
    ASSERT_EQ(restored.value().workspace.binding_key, std::string("color.working"));
    ASSERT_EQ(restored.value().workspace.module, std::string("color"));
    ASSERT_EQ(restored.value().workspace.surface, std::string("hola.color.working"));
    ASSERT_EQ(restored.value().workspace.kind, std::string("working_color_pipeline"));
    ASSERT_EQ(restored.value().workspace.actor, std::string("system"));
    ASSERT_EQ(
        restored.value().workspace.primary_path,
        std::string("workspace://working-color-summary-normalize-primary"));
    ASSERT_EQ(
        restored.value().workspace.recovery_path,
        std::string("workspace://working-color-summary-normalize-recovery"));
    ASSERT_TRUE(restored.value().workspace.modified);
    ASSERT_TRUE(!restored.value().workspace.restore_on_launch);
    ASSERT_TRUE(!restored.value().workspace.write_primary_copy);
    ASSERT_TRUE(!restored.value().workspace.write_recovery_copy);
    ASSERT_EQ(
        restored.value().workspace.active_reference_semantics.display.profile_name,
        std::string("Workspace Summary Binding HDR"));
    return true;
}

TEST(working_color_workspace_descriptor_roundtrip_preserves_active_reference_semantics) {
    WorkingColorPipelineDocument document("Workspace Reference Descriptor");
    auto* active_version = document.active_version();
    ASSERT_TRUE(active_version != nullptr);

    WorkingColorGraph graph = make_graph_with_explicit_reference_semantics("Workspace Review HDR");
    ASSERT_TRUE(document.replace_version_graph(active_version->id, graph, "tester").ok());

    WorkingColorWorkspaceBindingOptions options;
    options.binding_key = "color.working.workspace.reference";
    options.display_name = "Workspace Reference Descriptor";
    options.primary_path = "workspace://working-color";

    const auto descriptor = WorkingColorWorkspaceBridge::describe_document(document, options);
    ASSERT_TRUE(descriptor.ok());
    ASSERT_EQ(
        descriptor.value().active_reference_semantics.schema_version,
        SemanticVersion(1, 0, 0));
    ASSERT_EQ(
        descriptor.value().active_reference_semantics.scene.mode,
        WorkingColorReferenceMode::Explicit);
    ASSERT_EQ(
        descriptor.value().active_reference_semantics.scene.source,
        WorkingColorReferenceSource::InputEndpoint);
    ASSERT_EQ(
        descriptor.value().active_reference_semantics.scene.source_node,
        graph.input_node);
    ASSERT_EQ(
        descriptor.value().active_reference_semantics.display.mode,
        WorkingColorReferenceMode::Explicit);
    ASSERT_EQ(
        descriptor.value().active_reference_semantics.display.source,
        WorkingColorReferenceSource::OutputEndpoint);
    ASSERT_EQ(
        descriptor.value().active_reference_semantics.display.source_node,
        graph.output_node);
    ASSERT_EQ(
        descriptor.value().active_reference_semantics.display.profile_name,
        std::string("Workspace Review HDR"));

    const auto json = WorkingColorWorkspaceBridge::serialize_descriptor_json(descriptor.value());
    ASSERT_TRUE(json.ok());
    ASSERT_TRUE(json.value().find("\"active_reference_semantics\"") != std::string::npos);
    ASSERT_TRUE(json.value().find("\"profile_name\":\"Workspace Review HDR\"") !=
                std::string::npos);

    const auto restored = WorkingColorWorkspaceBridge::deserialize_descriptor_json(json.value());
    ASSERT_TRUE(restored.ok());
    ASSERT_EQ(
        restored.value().active_reference_semantics.schema_version,
        SemanticVersion(1, 0, 0));
    ASSERT_EQ(
        restored.value().active_reference_semantics.scene.mode,
        WorkingColorReferenceMode::Explicit);
    ASSERT_EQ(
        restored.value().active_reference_semantics.scene.source_node,
        graph.input_node);
    ASSERT_EQ(
        restored.value().active_reference_semantics.display.mode,
        WorkingColorReferenceMode::Explicit);
    ASSERT_EQ(
        restored.value().active_reference_semantics.display.source_node,
        graph.output_node);
    ASSERT_EQ(
        restored.value().active_reference_semantics.display.profile_name,
        std::string("Workspace Review HDR"));
    return true;
}

TEST(working_color_workspace_restore_document_accepts_blank_metadata_payload) {
    WorkingColorPipelineDocument document("Workspace Restore Blank Metadata");
    auto* active_version = document.active_version();
    ASSERT_TRUE(active_version != nullptr);

    WorkingColorGraph graph = make_graph_with_explicit_reference_semantics("Workspace Restore HDR");
    ASSERT_TRUE(document.replace_version_graph(active_version->id, graph, "tester").ok());

    const ScopedTempJsonFile primary_path("hola_working_color_workspace_restore_blank_metadata");

    WorkingColorWorkspaceBindingOptions options;
    options.binding_key = "color.working.workspace.restore";
    options.display_name = "Workspace Restore Blank Metadata";
    options.primary_path = primary_path.string();
    options.modified = true;
    options.restore_on_launch = false;

    ASSERT_TRUE(WorkingColorWorkspaceBridge::persist_workspace(document, options).ok());

    auto entry = WorkingColorWorkspaceBridge::make_workspace_entry(document, options);
    ASSERT_TRUE(entry.ok());

    entry.value().metadata_json = " \n\t";

    const auto restored_options =
        WorkingColorWorkspaceBridge::restore_binding_options(entry.value());
    ASSERT_EQ(restored_options.binding_key, options.binding_key);
    ASSERT_EQ(restored_options.display_name, options.display_name);
    ASSERT_EQ(restored_options.primary_path, entry.value().primary_path);
    ASSERT_TRUE(restored_options.modified);
    ASSERT_TRUE(!restored_options.restore_on_launch);

    const auto restored_document =
        WorkingColorWorkspaceBridge::restore_document(entry.value(), false);
    ASSERT_TRUE(restored_document.ok());

    auto restored_descriptor = WorkingColorWorkspaceBridge::describe_document(
        restored_document.value(),
        restored_options);
    ASSERT_TRUE(restored_descriptor.ok());
    ASSERT_EQ(
        restored_descriptor.value().active_reference_semantics.scene.mode,
        WorkingColorReferenceMode::Explicit);
    ASSERT_EQ(
        restored_descriptor.value().active_reference_semantics.scene.source,
        WorkingColorReferenceSource::InputEndpoint);
    ASSERT_EQ(
        restored_descriptor.value().active_reference_semantics.display.mode,
        WorkingColorReferenceMode::Explicit);
    ASSERT_EQ(
        restored_descriptor.value().active_reference_semantics.display.source,
        WorkingColorReferenceSource::OutputEndpoint);
    ASSERT_EQ(
        restored_descriptor.value().active_reference_semantics.display.profile_name,
        std::string("Workspace Restore HDR"));
    return true;
}

TEST(working_color_workspace_entry_metadata_uses_restore_metadata_envelope) {
    WorkingColorPipelineDocument document("Workspace Entry Metadata Envelope");
    auto* active_version = document.active_version();
    ASSERT_TRUE(active_version != nullptr);

    WorkingColorGraph graph = make_graph_with_explicit_reference_semantics(
        "Workspace Entry Envelope HDR");
    ASSERT_TRUE(document.replace_version_graph(active_version->id, graph, "tester").ok());

    WorkingColorWorkspaceBindingOptions options;
    options.binding_key = "color.working.workspace.entry.envelope";
    options.display_name = "Workspace Entry Metadata Envelope";
    options.primary_path = "workspace://working-color-entry-envelope-primary";
    options.recovery_path = "workspace://working-color-entry-envelope-recovery";
    options.surface = "hola.color.working.entry_envelope";
    options.kind = "working_color_workspace_entry_envelope";
    options.modified = true;
    options.restore_on_launch = false;

    auto entry = WorkingColorWorkspaceBridge::make_workspace_entry(document, options);
    ASSERT_TRUE(entry.ok());
    ASSERT_TRUE(entry.value().metadata_json.find("\"workspace_descriptor_json\"") !=
                std::string::npos);
    ASSERT_TRUE(entry.value().metadata_json.find("\"workspace_summary\"") !=
                std::string::npos);

    const auto metadata_descriptor =
        deserialize_working_color_workspace_restore_metadata_json(entry.value().metadata_json);
    ASSERT_TRUE(metadata_descriptor.ok());
    ASSERT_EQ(metadata_descriptor.value().binding_key, options.binding_key);
    ASSERT_EQ(metadata_descriptor.value().display_name, options.display_name);
    ASSERT_EQ(metadata_descriptor.value().primary_path, options.primary_path);
    ASSERT_EQ(metadata_descriptor.value().recovery_path, options.recovery_path);
    ASSERT_EQ(metadata_descriptor.value().surface, options.surface);
    ASSERT_EQ(metadata_descriptor.value().kind, options.kind);
    ASSERT_TRUE(metadata_descriptor.value().modified);
    ASSERT_TRUE(!metadata_descriptor.value().restore_on_launch);
    ASSERT_EQ(
        metadata_descriptor.value().active_reference_semantics.display.profile_name,
        std::string("Workspace Entry Envelope HDR"));

    const auto restored_options =
        WorkingColorWorkspaceBridge::restore_binding_options(entry.value());
    ASSERT_EQ(restored_options.binding_key, options.binding_key);
    ASSERT_EQ(restored_options.display_name, options.display_name);
    ASSERT_EQ(restored_options.primary_path, options.primary_path);
    ASSERT_EQ(restored_options.recovery_path, options.recovery_path);
    ASSERT_EQ(restored_options.surface, options.surface);
    ASSERT_EQ(restored_options.kind, options.kind);
    ASSERT_TRUE(restored_options.modified);
    ASSERT_TRUE(!restored_options.restore_on_launch);
    return true;
}

TEST(working_color_production_restore_from_workspace_entry_accepts_blank_metadata_payload) {
    WorkingColorPipelineDocument document("Production Restore Blank Metadata");
    auto* active_version = document.active_version();
    ASSERT_TRUE(active_version != nullptr);

    WorkingColorGraph graph = make_graph_with_explicit_reference_semantics("Production Restore HDR");
    ASSERT_TRUE(document.replace_version_graph(active_version->id, graph, "tester").ok());

    const ScopedTempJsonFile primary_path("hola_working_color_production_restore_blank_metadata");

    WorkingColorWorkspaceBindingOptions options;
    options.binding_key = "color.working.production.restore";
    options.display_name = "Production Restore Blank Metadata";
    options.primary_path = primary_path.string();
    options.modified = true;
    options.restore_on_launch = false;

    ASSERT_TRUE(WorkingColorWorkspaceBridge::persist_workspace(document, options).ok());

    auto entry = WorkingColorWorkspaceBridge::make_workspace_entry(document, options);
    ASSERT_TRUE(entry.ok());
    entry.value().metadata_json = " \n\t";

    const auto restored_document =
        WorkingColorProductionCoordinator::restore_from_workspace_entry(entry.value(), false);
    ASSERT_TRUE(restored_document.ok());

    auto restored_descriptor = WorkingColorWorkspaceBridge::describe_document(
        restored_document.value(),
        options);
    ASSERT_TRUE(restored_descriptor.ok());
    ASSERT_EQ(
        restored_descriptor.value().active_reference_semantics.scene.mode,
        WorkingColorReferenceMode::Explicit);
    ASSERT_EQ(
        restored_descriptor.value().active_reference_semantics.scene.source,
        WorkingColorReferenceSource::InputEndpoint);
    ASSERT_EQ(
        restored_descriptor.value().active_reference_semantics.display.mode,
        WorkingColorReferenceMode::Explicit);
    ASSERT_EQ(
        restored_descriptor.value().active_reference_semantics.display.source,
        WorkingColorReferenceSource::OutputEndpoint);
    ASSERT_EQ(
        restored_descriptor.value().active_reference_semantics.display.profile_name,
        std::string("Production Restore HDR"));
    return true;
}

TEST(working_color_runtime_restore_from_workspace_entry_without_launch_preserves_active_recoverable_layout_state) {
    WorkingColorPipelineDocument document("Runtime Restore Recoverable Layout");
    auto* active_version = document.active_version();
    ASSERT_TRUE(active_version != nullptr);

    WorkingColorGraph graph = make_graph_with_explicit_reference_semantics("Runtime Restore HDR");
    ASSERT_TRUE(graph.nodes.size() >= 2);
    graph.nodes[1].placement = graph.nodes.front().placement;
    graph.nodes[1].placement.mode = WorkingColorNodePlacementMode::Manual;
    graph.nodes[1].placement.mode_explicit = true;
    ASSERT_TRUE(document.replace_version_graph(active_version->id, graph, "tester").ok());

    const ScopedTempJsonFile primary_path("hola_working_color_runtime_restore_recoverable_layout");

    WorkingColorWorkspaceBindingOptions options;
    options.binding_key = "color.working.runtime.restore";
    options.display_name = "Runtime Restore Recoverable Layout";
    options.primary_path = primary_path.string();
    options.modified = true;
    options.restore_on_launch = false;

    ASSERT_TRUE(WorkingColorWorkspaceBridge::persist_workspace(document, options).ok());

    auto entry = WorkingColorWorkspaceBridge::make_workspace_entry(document, options);
    ASSERT_TRUE(entry.ok());
    entry.value().metadata_json = " \n\t";

    const auto runtime =
        WorkingColorProductionRuntime::restore_from_workspace_entry(entry.value(), {}, false);
    ASSERT_TRUE(runtime.ok());
    ASSERT_TRUE(!runtime.value().has_session());

    const auto snapshot = runtime.value().capture_state(true, false);
    ASSERT_TRUE(snapshot.ok());
    ASSERT_TRUE(!snapshot.value().session.has_value());
    ASSERT_TRUE(!snapshot.value().session_layout_snapshot.has_value());
    ASSERT_TRUE(snapshot.value().workspace.has_value());
    ASSERT_TRUE(snapshot.value().production.has_value());
    ASSERT_EQ(snapshot.value().active_governance_status, std::string("layout_requires_reflow"));
    ASSERT_TRUE(snapshot.value().active_layout.requires_reflow);
    ASSERT_TRUE(snapshot.value().workspace->layout_requires_reflow);
    ASSERT_TRUE(!snapshot.value().publish_ready);
    ASSERT_TRUE(!snapshot.value().production->active_publish_ready);
    ASSERT_EQ(snapshot.value().workspace->primary_path, entry.value().primary_path);
    ASSERT_EQ(
        snapshot.value().active_reference_semantics.display.profile_name,
        std::string("Runtime Restore HDR"));
    ASSERT_EQ(snapshot.value().dirty_session_count, 0);
    ASSERT_EQ(snapshot.value().recoverable_session_count, 0);
    ASSERT_TRUE(snapshot.value().session_records.empty());
    ASSERT_TRUE(snapshot.value().session_layout_snapshots.empty());
    ASSERT_TRUE(snapshot.value().production->workspace.layout_requires_reflow);
    ASSERT_TRUE(snapshot.value().production->active_layout.diagnostics.requires_reflow);
    ASSERT_EQ(
        snapshot.value().production->active_reference_semantics.display.profile_name,
        std::string("Runtime Restore HDR"));
    return true;
}

TEST(working_color_runtime_restore_from_workspace_entry_preserves_explicit_absent_session) {
    const ScopedTempJsonFile primary_path(
        "hola_working_color_runtime_restore_explicit_absent_session");

    WorkingColorCapabilityConfig config;
    config.workspace.binding_key = "color.working.runtime.restore.absent";
    config.workspace.display_name = "Runtime Restore Explicit Absent Session";
    config.workspace.primary_path = primary_path.string();
    config.workspace.modified = true;
    config.workspace.restore_on_launch = true;

    auto runtime = WorkingColorProductionRuntime::create(
        "Runtime Restore Explicit Absent Session",
        config);
    ASSERT_TRUE(runtime.ok());
    ASSERT_TRUE(runtime.value().has_session());

    ASSERT_TRUE(runtime.value().discard_session().ok());
    ASSERT_TRUE(!runtime.value().has_session());

    const auto descriptor = runtime.value().workspace_descriptor();
    ASSERT_TRUE(descriptor.ok());
    ASSERT_EQ(descriptor.value().session_count, 0);
    ASSERT_EQ(descriptor.value().dirty_session_count, 0);
    ASSERT_EQ(descriptor.value().recoverable_session_count, 0);
    ASSERT_EQ(descriptor.value().primary_path, config.workspace.primary_path);
    ASSERT_TRUE(descriptor.value().restore_on_launch);

    auto entry = WorkingColorWorkspaceBridge::make_workspace_entry(descriptor.value());
    ASSERT_TRUE(entry.ok());

    const auto restored = WorkingColorProductionRuntime::restore_from_workspace_entry(
        entry.value(),
        config,
        false);
    ASSERT_TRUE(restored.ok());
    ASSERT_TRUE(!restored.value().has_session());

    const auto snapshot = restored.value().capture_state(true, false);
    ASSERT_TRUE(snapshot.ok());
    ASSERT_TRUE(!snapshot.value().session.has_value());
    ASSERT_TRUE(snapshot.value().workspace.has_value());
    ASSERT_EQ(snapshot.value().workspace->session_count, 0);
    ASSERT_TRUE(snapshot.value().session_records.empty());
    ASSERT_EQ(snapshot.value().dirty_session_count, 0);
    ASSERT_EQ(snapshot.value().recoverable_session_count, 0);
    return true;
}

TEST(working_color_runtime_restore_from_workspace_entry_rehydrates_clean_diagnosed_session) {
    const ScopedTempJsonFile primary_path(
        "hola_working_color_runtime_restore_clean_diagnosed_session");

    WorkingColorCapabilityConfig config;
    config.workspace.binding_key = "color.working.runtime.restore.diagnosed";
    config.workspace.display_name = "Runtime Restore Clean Diagnosed Session";
    config.workspace.primary_path = primary_path.string();
    config.workspace.modified = true;
    config.workspace.restore_on_launch = true;

    auto runtime = WorkingColorProductionRuntime::create(
        "Runtime Restore Clean Diagnosed Session",
        config);
    ASSERT_TRUE(runtime.ok());
    ASSERT_TRUE(runtime.value().has_session());

    const auto diagnostics = runtime.value().diagnose_session();
    ASSERT_TRUE(diagnostics.ok());

    const auto persisted_session = runtime.value().session_snapshot();
    ASSERT_TRUE(persisted_session.ok());
    ASSERT_EQ(persisted_session.value().state, WorkingColorSessionState::Diagnosed);
    ASSERT_TRUE(!persisted_session.value().dirty);
    ASSERT_TRUE(persisted_session.value().diagnostics.has_value());

    ASSERT_TRUE(runtime.value().persist_workspace("tester").ok());

    auto entry = WorkingColorWorkspaceBridge::make_workspace_entry(
        *runtime.value().document(),
        config.workspace);
    ASSERT_TRUE(entry.ok());

    const auto restored = WorkingColorProductionRuntime::restore_from_workspace_entry(
        entry.value(),
        config,
        false);
    ASSERT_TRUE(restored.ok());
    ASSERT_TRUE(restored.value().has_session());

    const auto restored_session = restored.value().session_snapshot();
    ASSERT_TRUE(restored_session.ok());
    ASSERT_EQ(restored_session.value().state, WorkingColorSessionState::Diagnosed);
    ASSERT_TRUE(!restored_session.value().dirty);
    ASSERT_TRUE(restored_session.value().diagnostics.has_value());
    ASSERT_TRUE(restored_session.value().diagnostics->status.ok());
    ASSERT_EQ(
        restored_session.value().diagnostics->fingerprint,
        persisted_session.value().diagnostics->fingerprint);

    const auto snapshot = restored.value().capture_state(true, false);
    ASSERT_TRUE(snapshot.ok());
    ASSERT_TRUE(snapshot.value().session.has_value());
    ASSERT_EQ(snapshot.value().session->state, WorkingColorSessionState::Diagnosed);
    ASSERT_EQ(snapshot.value().session_records.size(), 1u);
    ASSERT_EQ(snapshot.value().session_records.front().state, WorkingColorSessionState::Diagnosed);
    ASSERT_TRUE(!snapshot.value().session_records.front().dirty);
    return true;
}

TEST(working_color_runtime_diagnose_session_persists_sidecar_without_explicit_workspace_sync) {
    const ScopedTempJsonFile primary_path(
        "hola_working_color_runtime_diagnose_session_persists_sidecar");

    WorkingColorCapabilityConfig config;
    config.workspace.binding_key = "color.working.runtime.diagnose.persist_sidecar";
    config.workspace.display_name = "Runtime Diagnose Session Persists Sidecar";
    config.workspace.primary_path = primary_path.string();
    config.workspace.modified = true;
    config.workspace.restore_on_launch = true;

    auto runtime = WorkingColorProductionRuntime::create(
        "Runtime Diagnose Session Persists Sidecar",
        config);
    ASSERT_TRUE(runtime.ok());
    ASSERT_TRUE(runtime.value().has_session());

    ASSERT_TRUE(WorkingColorWorkspaceBridge::persist_workspace(
                    *runtime.value().document(),
                    config.workspace)
                    .ok());

    const auto diagnostics = runtime.value().diagnose_session();
    ASSERT_TRUE(diagnostics.ok());

    const auto diagnosed_session = runtime.value().session_snapshot();
    ASSERT_TRUE(diagnosed_session.ok());
    ASSERT_EQ(diagnosed_session.value().state, WorkingColorSessionState::Diagnosed);
    ASSERT_TRUE(!diagnosed_session.value().dirty);
    ASSERT_TRUE(diagnosed_session.value().diagnostics.has_value());

    const auto descriptor = runtime.value().workspace_descriptor();
    ASSERT_TRUE(descriptor.ok());
    ASSERT_EQ(descriptor.value().session_count, 1);
    ASSERT_EQ(descriptor.value().dirty_session_count, 0);
    ASSERT_EQ(descriptor.value().recoverable_session_count, 0);
    ASSERT_EQ(descriptor.value().primary_path, config.workspace.primary_path);
    ASSERT_TRUE(descriptor.value().restore_on_launch);

    auto entry = WorkingColorWorkspaceBridge::make_workspace_entry(descriptor.value());
    ASSERT_TRUE(entry.ok());

    const auto restored = WorkingColorProductionRuntime::restore_from_workspace_entry(
        entry.value(),
        config,
        false);
    ASSERT_TRUE(restored.ok());
    ASSERT_TRUE(restored.value().has_session());

    const auto restored_session = restored.value().session_snapshot();
    ASSERT_TRUE(restored_session.ok());
    ASSERT_EQ(restored_session.value().state, WorkingColorSessionState::Diagnosed);
    ASSERT_TRUE(restored_session.value().diagnostics.has_value());
    ASSERT_TRUE(restored_session.value().diagnostics->status.ok());
    ASSERT_EQ(
        restored_session.value().diagnostics->fingerprint,
        diagnosed_session.value().diagnostics->fingerprint);
    return true;
}

TEST(working_color_session_snapshot_exposes_reference_semantics) {
    auto runtime = WorkingColorProductionRuntime::create("Session Reference Snapshot");
    ASSERT_TRUE(runtime.ok());
    ASSERT_TRUE(runtime.value().has_session());

    WorkingColorGraph graph = make_graph_with_explicit_reference_semantics("Session Review HDR");
    ASSERT_TRUE(runtime.value().session()->replace_staged_graph(graph).ok());

    const auto snapshot = runtime.value().session_snapshot();
    ASSERT_TRUE(snapshot.ok());
    ASSERT_EQ(
        snapshot.value().reference_semantics.schema_version,
        SemanticVersion(1, 0, 0));
    ASSERT_EQ(
        snapshot.value().reference_semantics.scene.mode,
        WorkingColorReferenceMode::Explicit);
    ASSERT_EQ(
        snapshot.value().reference_semantics.scene.source,
        WorkingColorReferenceSource::InputEndpoint);
    ASSERT_EQ(
        snapshot.value().reference_semantics.scene.source_node,
        graph.input_node);
    ASSERT_EQ(
        snapshot.value().reference_semantics.display.mode,
        WorkingColorReferenceMode::Explicit);
    ASSERT_EQ(
        snapshot.value().reference_semantics.display.source,
        WorkingColorReferenceSource::OutputEndpoint);
    ASSERT_EQ(
        snapshot.value().reference_semantics.display.source_node,
        graph.output_node);
    ASSERT_EQ(
        snapshot.value().reference_semantics.display.profile_name,
        std::string("Session Review HDR"));

    const auto capability = runtime.value().capture_state(true, false);
    ASSERT_TRUE(capability.ok());
    ASSERT_TRUE(capability.value().session.has_value());
    ASSERT_EQ(
        capability.value().session->reference_semantics.scene.source_node,
        graph.input_node);
    ASSERT_EQ(
        capability.value().session->reference_semantics.display.profile_name,
        std::string("Session Review HDR"));
    return true;
}

TEST(working_color_session_snapshot_exposes_bridge_governance_summary) {
    auto runtime = WorkingColorProductionRuntime::create("Session Bridge Governance Snapshot");
    ASSERT_TRUE(runtime.ok());
    ASSERT_TRUE(runtime.value().has_session());

    auto invalid_graph = make_graph_with_bridge_target(
        "delivery.invalid",
        "core.unsupported.delivery",
        R"({"intent":"delivery"})");
    ASSERT_TRUE(invalid_graph.ok());
    ASSERT_TRUE(runtime.value().session()->replace_staged_graph(invalid_graph.value()).ok());

    const auto snapshot = runtime.value().session_snapshot();
    ASSERT_TRUE(snapshot.ok());
    ASSERT_TRUE(snapshot.value().governance.has_value());
    ASSERT_TRUE(!snapshot.value().publish_ready);
    ASSERT_TRUE(!snapshot.value().bridge_contracts_valid);
    ASSERT_TRUE(!snapshot.value().bridge_manifest_resolved);
    ASSERT_EQ(snapshot.value().unresolved_bridge_count, 1);
    ASSERT_EQ(
        snapshot.value().governance_status,
        std::string("bridge_contract_invalid"));
    ASSERT_TRUE(!snapshot.value().governance->publish_ready);
    ASSERT_TRUE(!snapshot.value().governance->bridge_contracts_valid);
    ASSERT_TRUE(!snapshot.value().governance->bridge_manifest_resolved);

    const auto capability = runtime.value().capture_state(true, false);
    ASSERT_TRUE(capability.ok());
    ASSERT_TRUE(capability.value().session.has_value());
    ASSERT_TRUE(capability.value().session->governance.has_value());
    ASSERT_TRUE(!capability.value().session->bridge_contracts_valid);
    ASSERT_TRUE(!capability.value().session->bridge_manifest_resolved);
    ASSERT_EQ(capability.value().session->unresolved_bridge_count, 1);
    ASSERT_EQ(
        capability.value().session->governance_status,
        std::string("bridge_contract_invalid"));
    return true;
}

TEST(working_color_capability_capture_state_exposes_active_reference_semantics) {
    WorkingColorCapabilityConfig config;
    config.open_session_on_create = false;

    auto runtime = WorkingColorProductionRuntime::create(
        "Capability Reference Snapshot",
        config);
    ASSERT_TRUE(runtime.ok());

    auto document = runtime.value().document();
    ASSERT_TRUE(document != nullptr);
    auto* active_version = document->active_version();
    ASSERT_TRUE(active_version != nullptr);

    WorkingColorGraph graph = make_graph_with_explicit_reference_semantics("Capability Review HDR");
    ASSERT_TRUE(document->replace_version_graph(active_version->id, graph, "tester").ok());

    const auto snapshot = runtime.value().capture_state(false, false);
    ASSERT_TRUE(snapshot.ok());
    ASSERT_EQ(
        snapshot.value().active_reference_semantics.schema_version,
        SemanticVersion(1, 0, 0));
    ASSERT_EQ(
        snapshot.value().active_reference_semantics.scene.mode,
        WorkingColorReferenceMode::Explicit);
    ASSERT_EQ(
        snapshot.value().active_reference_semantics.scene.source_node,
        graph.input_node);
    ASSERT_EQ(
        snapshot.value().active_reference_semantics.display.mode,
        WorkingColorReferenceMode::Explicit);
    ASSERT_EQ(
        snapshot.value().active_reference_semantics.display.source_node,
        graph.output_node);
    ASSERT_EQ(
        snapshot.value().active_reference_semantics.display.profile_name,
        std::string("Capability Review HDR"));
    ASSERT_TRUE(snapshot.value().workspace.has_value());
    ASSERT_EQ(
        snapshot.value().workspace->active_reference_semantics.scene.source_node,
        graph.input_node);
    ASSERT_EQ(
        snapshot.value().workspace->active_reference_semantics.display.mode,
        WorkingColorReferenceMode::Explicit);
    ASSERT_EQ(
        snapshot.value().workspace->active_reference_semantics.display.profile_name,
        std::string("Capability Review HDR"));
    return true;
}

TEST(working_color_capability_capture_state_exposes_active_bridge_governance_summary) {
    WorkingColorCapabilityConfig config;
    config.open_session_on_create = false;

    auto runtime = WorkingColorProductionRuntime::create(
        "Capability Bridge Governance Snapshot",
        config);
    ASSERT_TRUE(runtime.ok());

    auto document = runtime.value().document();
    ASSERT_TRUE(document != nullptr);

    auto invalid_graph = make_graph_with_bridge_target(
        "delivery.invalid",
        "core.unsupported.delivery",
        R"({"intent":"delivery"})");
    ASSERT_TRUE(invalid_graph.ok());
    ASSERT_TRUE(document->replace_version_graph(
        document->active_version_id(),
        invalid_graph.value(),
        "tester",
        "Add invalid bridge contract").ok());

    const auto snapshot = runtime.value().capture_state(false, false);
    ASSERT_TRUE(snapshot.ok());
    ASSERT_TRUE(snapshot.value().production.has_value());
    ASSERT_TRUE(!snapshot.value().publish_ready);
    ASSERT_TRUE(!snapshot.value().active_bridge_contracts_valid);
    ASSERT_TRUE(!snapshot.value().active_bridge_manifest_resolved);
    ASSERT_EQ(snapshot.value().unresolved_bridge_count, 1);
    ASSERT_EQ(
        snapshot.value().active_governance_status,
        std::string("bridge_contract_invalid"));
    ASSERT_TRUE(!snapshot.value().production->active_bridge_contracts_valid);
    ASSERT_TRUE(!snapshot.value().production->active_bridge_manifest_resolved);
    ASSERT_EQ(snapshot.value().production->unresolved_bridge_count, 1);
    ASSERT_EQ(
        snapshot.value().active_governance_status,
        snapshot.value().production->active_governance_status);
    return true;
}

TEST(working_color_capability_capture_state_exposes_active_and_session_bridge_manifests) {
    auto runtime = WorkingColorProductionRuntime::create("Capability Bridge Manifest Snapshot");
    ASSERT_TRUE(runtime.ok());
    ASSERT_TRUE(runtime.value().has_session());

    auto document = runtime.value().document();
    ASSERT_TRUE(document != nullptr);

    auto active_graph = make_graph_with_bridge_target(
        "delivery.invalid",
        "core.unsupported.delivery",
        R"({"intent":"delivery"})");
    ASSERT_TRUE(active_graph.ok());
    ASSERT_TRUE(document->replace_version_graph(
        document->active_version_id(),
        active_graph.value(),
        "tester",
        "Add active bridge manifest").ok());

    auto session_graph = make_graph_with_bridge_target(
        "timeline.preview",
        "core.unsupported.timeline",
        R"({"intent":"preview"})");
    ASSERT_TRUE(session_graph.ok());
    ASSERT_TRUE(runtime.value().session()->replace_staged_graph(session_graph.value()).ok());

    const auto session_manifest = runtime.value().session()->build_bridge_manifest();
    ASSERT_TRUE(session_manifest.ok());

    const auto snapshot = runtime.value().capture_state(true, false);
    ASSERT_TRUE(snapshot.ok());
    ASSERT_TRUE(snapshot.value().production.has_value());
    ASSERT_TRUE(snapshot.value().active_bridge_manifest.has_value());
    ASSERT_TRUE(snapshot.value().session_bridge_manifest.has_value());

    ASSERT_EQ(snapshot.value().active_bridge_manifest->bindings.size(), 1u);
    ASSERT_EQ(
        snapshot.value().active_bridge_manifest->bindings.front().bridge_key,
        std::string("delivery.invalid"));
    ASSERT_TRUE(bridge_binding_equal(
        snapshot.value().active_bridge_manifest->bindings.front(),
        snapshot.value().production->active_bridge_manifest.bindings.front()));
    ASSERT_TRUE(
        snapshot.value().active_bridge_manifest->status ==
        snapshot.value().production->active_bridge_manifest.status);
    ASSERT_EQ(
        snapshot.value().active_bridge_manifest->contracts_valid,
        snapshot.value().production->active_bridge_manifest.contracts_valid);
    ASSERT_EQ(
        snapshot.value().active_bridge_manifest->publish_blocking_count,
        snapshot.value().production->active_bridge_manifest.publish_blocking_count);

    ASSERT_EQ(snapshot.value().session_bridge_manifest->bindings.size(), 1u);
    ASSERT_EQ(
        snapshot.value().session_bridge_manifest->bindings.front().bridge_key,
        std::string("timeline.preview"));
    ASSERT_EQ(
        snapshot.value().session_bridge_manifest->bindings.front().source_node,
        session_manifest.value().bindings.front().source_node);
    ASSERT_EQ(
        snapshot.value().session_bridge_manifest->bindings.front().source_route,
        session_manifest.value().bindings.front().source_route);
    ASSERT_EQ(
        snapshot.value().session_bridge_manifest->bindings.front().target_route,
        session_manifest.value().bindings.front().target_route);
    ASSERT_EQ(
        snapshot.value().session_bridge_manifest->bindings.front().payload,
        session_manifest.value().bindings.front().payload);
    ASSERT_TRUE(
        snapshot.value().session_bridge_manifest->bindings.front().status ==
        session_manifest.value().bindings.front().status);
    ASSERT_EQ(
        snapshot.value().session_bridge_manifest->bindings.front().resolved,
        session_manifest.value().bindings.front().resolved);
    ASSERT_TRUE(
        snapshot.value().session_bridge_manifest->status ==
        session_manifest.value().status);
    ASSERT_EQ(
        snapshot.value().session_bridge_manifest->contracts_valid,
        session_manifest.value().contracts_valid);
    ASSERT_EQ(
        snapshot.value().session_bridge_manifest->publish_blocking_count,
        session_manifest.value().publish_blocking_count);
    return true;
}

TEST(working_color_capability_capture_state_exposes_audit_summary_and_task_counts) {
    automation::TaskQueue queue;
    core::LifecycleKernel lifecycle;

    WorkingColorCapabilityConfig config;
    config.automation_queue = &queue;
    config.open_session_on_create = false;

    auto runtime = WorkingColorProductionRuntime::create(
        "Capability Audit Summary Snapshot",
        config);
    ASSERT_TRUE(runtime.ok());

    WorkingColorDiagnosticTaskRequest request;
    request.task_name = "cancelled diagnostics";
    request.actor = "tester";

    const auto submission = runtime.value().enqueue_diagnostics(request);
    ASSERT_TRUE(submission.ok());

    auto cancel = std::make_shared<CancelToken>();
    cancel->cancel_with_reason("cancelled before execution");
    const auto processed = queue.process_next(cancel);
    ASSERT_TRUE(!processed.ok());
    ASSERT_EQ(processed.error().code(), StatusCode::Cancelled);

    ASSERT_TRUE(runtime.value().sync_workspace(
        lifecycle,
        "tester",
        "Sync after cancelled diagnostics").ok());

    const auto snapshot = runtime.value().capture_state(false, false);
    ASSERT_TRUE(snapshot.ok());
    ASSERT_TRUE(snapshot.value().production.has_value());
    ASSERT_EQ(snapshot.value().pending_task_count, 0);
    ASSERT_EQ(snapshot.value().failed_task_count, 0);
    ASSERT_EQ(snapshot.value().completed_task_count, 0);
    ASSERT_EQ(snapshot.value().cancelled_task_count, 1);
    ASSERT_EQ(
        snapshot.value().pending_task_count,
        snapshot.value().production->pending_task_count);
    ASSERT_EQ(
        snapshot.value().failed_task_count,
        snapshot.value().production->failed_task_count);
    ASSERT_EQ(
        snapshot.value().completed_task_count,
        snapshot.value().production->completed_task_count);
    ASSERT_EQ(
        snapshot.value().cancelled_task_count,
        snapshot.value().production->cancelled_task_count);
    ASSERT_EQ(snapshot.value().audit_summary.queued_task_count, 1);
    ASSERT_EQ(snapshot.value().audit_summary.workspace_sync_count, 1);
    ASSERT_EQ(
        snapshot.value().audit_summary.event_count,
        snapshot.value().production->audit_summary.event_count);
    ASSERT_EQ(
        snapshot.value().audit_summary.last_action,
        snapshot.value().production->audit_summary.last_action);
    ASSERT_EQ(
        snapshot.value().audit_summary.queued_task_count,
        snapshot.value().production->audit_summary.queued_task_count);
    ASSERT_EQ(
        snapshot.value().audit_summary.workspace_sync_count,
        snapshot.value().production->audit_summary.workspace_sync_count);
    return true;
}

TEST(working_color_production_snapshot_roundtrip_preserves_session_record_reference_semantics) {
    auto document = std::make_shared<WorkingColorPipelineDocument>("Session Record Reference");
    WorkingColorProductionCoordinator coordinator(document);

    auto session = coordinator.open_session();
    ASSERT_TRUE(session.ok());

    WorkingColorGraph graph = make_graph_with_explicit_reference_semantics("Session Record HDR");
    ASSERT_TRUE(session.value()->replace_staged_graph(graph).ok());

    const auto snapshot = coordinator.snapshot();
    ASSERT_TRUE(snapshot.ok());
    ASSERT_EQ(snapshot.value().sessions.size(), 1u);

    const auto& record = snapshot.value().sessions.front();
    ASSERT_EQ(
        record.reference_semantics.schema_version,
        SemanticVersion(1, 0, 0));
    ASSERT_EQ(
        record.reference_semantics.scene.mode,
        WorkingColorReferenceMode::Explicit);
    ASSERT_EQ(
        record.reference_semantics.scene.source_node,
        graph.input_node);
    ASSERT_EQ(
        record.reference_semantics.display.mode,
        WorkingColorReferenceMode::Explicit);
    ASSERT_EQ(
        record.reference_semantics.display.source_node,
        graph.output_node);
    ASSERT_EQ(
        record.reference_semantics.display.profile_name,
        std::string("Session Record HDR"));

    const auto json = serialize_working_color_production_snapshot_json(snapshot.value());
    ASSERT_TRUE(json.ok());
    ASSERT_TRUE(json.value().find("\"sessions\"") != std::string::npos);
    ASSERT_TRUE(json.value().find("\"reference_semantics\"") != std::string::npos);
    ASSERT_TRUE(json.value().find("\"profile_name\":\"Session Record HDR\"") !=
                std::string::npos);

    const auto restored = deserialize_working_color_production_snapshot_json(json.value());
    ASSERT_TRUE(restored.ok());
    ASSERT_EQ(restored.value().sessions.size(), 1u);

    const auto& roundtrip = restored.value().sessions.front();
    ASSERT_EQ(
        roundtrip.reference_semantics.schema_version,
        SemanticVersion(1, 0, 0));
    ASSERT_EQ(
        roundtrip.reference_semantics.scene.mode,
        WorkingColorReferenceMode::Explicit);
    ASSERT_EQ(
        roundtrip.reference_semantics.scene.source_node,
        graph.input_node);
    ASSERT_EQ(
        roundtrip.reference_semantics.display.mode,
        WorkingColorReferenceMode::Explicit);
    ASSERT_EQ(
        roundtrip.reference_semantics.display.source_node,
        graph.output_node);
    ASSERT_EQ(
        roundtrip.reference_semantics.display.profile_name,
        std::string("Session Record HDR"));
    return true;
}

TEST(working_color_production_sync_workspace_exposes_cancelled_task_count) {
    auto document = std::make_shared<WorkingColorPipelineDocument>("Cancelled Task Sync");
    automation::TaskQueue queue;
    core::LifecycleKernel lifecycle;
    WorkingColorProductionCoordinator coordinator(document, &lifecycle, &queue);

    WorkingColorDiagnosticTaskRequest request;
    request.task_name = "cancelled diagnostics";
    request.actor = "tester";

    const auto submission = coordinator.enqueue_diagnostics(request);
    ASSERT_TRUE(submission.ok());

    auto cancel = std::make_shared<CancelToken>();
    cancel->cancel_with_reason("cancelled before execution");
    const auto processed = queue.process_next(cancel);
    ASSERT_TRUE(!processed.ok());
    ASSERT_EQ(processed.error().code(), StatusCode::Cancelled);

    ASSERT_TRUE(coordinator.sync_workspace().ok());

    const auto snapshot = coordinator.snapshot();
    ASSERT_TRUE(snapshot.ok());
    ASSERT_EQ(snapshot.value().pending_task_count, 0);
    ASSERT_EQ(snapshot.value().failed_task_count, 0);
    ASSERT_EQ(snapshot.value().completed_task_count, 0);
    ASSERT_EQ(snapshot.value().cancelled_task_count, 1);
    ASSERT_EQ(snapshot.value().tasks.size(), 1u);
    ASSERT_EQ(
        snapshot.value().tasks.front().state,
        WorkingColorBackgroundTaskState::Cancelled);

    ASSERT_EQ(
        lifecycle.session_fact("color.working.cancelled_task_count"),
        std::string("1"));

    const auto module_record = lifecycle.module_record("color.working.production");
    ASSERT_TRUE(module_record.has_value());
    ASSERT_EQ(module_record->state, core::ModuleAssemblyState::Degraded);
    ASSERT_TRUE(module_record->detail.find("cancelled=1") != std::string::npos);
    return true;
}

TEST(working_color_production_sync_workspace_exposes_bridge_contract_validity_facts) {
    auto document = std::make_shared<WorkingColorPipelineDocument>("Bridge Governance Sync");
    core::LifecycleKernel lifecycle;
    WorkingColorProductionCoordinator coordinator(document, &lifecycle, nullptr);

    auto invalid_graph = make_graph_with_bridge_target(
        "delivery.invalid",
        "core.unsupported.delivery",
        R"({"intent":"delivery"})");
    ASSERT_TRUE(invalid_graph.ok());
    ASSERT_TRUE(document->replace_version_graph(
        document->active_version_id(),
        invalid_graph.value(),
        "tester",
        "Add invalid bridge contract").ok());

    ASSERT_TRUE(coordinator.sync_workspace().ok());

    auto invalid_snapshot = coordinator.snapshot();
    ASSERT_TRUE(invalid_snapshot.ok());
    ASSERT_TRUE(!invalid_snapshot.value().active_bridge_contracts_valid);
    ASSERT_TRUE(!invalid_snapshot.value().active_bridge_manifest_resolved);
    ASSERT_EQ(invalid_snapshot.value().unresolved_bridge_count, 1);
    ASSERT_EQ(invalid_snapshot.value().versions.size(), 1u);
    ASSERT_TRUE(!invalid_snapshot.value().versions.front().bridge_contracts_valid);
    ASSERT_TRUE(!invalid_snapshot.value().versions.front().bridge_manifest_resolved);
    ASSERT_EQ(invalid_snapshot.value().versions.front().unresolved_bridge_count, 1);
    ASSERT_TRUE(!invalid_snapshot.value().diagnostics.empty());
    ASSERT_EQ(invalid_snapshot.value().diagnostics.front().unresolved_bridge_count, 1);
    ASSERT_TRUE(!invalid_snapshot.value().diagnostics.front().bridge_contracts_valid);
    ASSERT_TRUE(!invalid_snapshot.value().diagnostics.front().bridge_manifest_resolved);
    ASSERT_EQ(
        invalid_snapshot.value().active_governance_status,
        std::string("bridge_contract_invalid"));
    ASSERT_EQ(
        lifecycle.session_fact("color.working.bridge_contracts_valid"),
        std::string("false"));
    ASSERT_EQ(
        lifecycle.session_fact("color.working.bridge_manifest_resolved"),
        std::string("false"));
    ASSERT_EQ(
        lifecycle.session_fact("color.working.active_governance_status"),
        std::string("bridge_contract_invalid"));
    const auto invalid_module_record = lifecycle.module_record("color.working.production");
    ASSERT_TRUE(invalid_module_record.has_value());
    ASSERT_TRUE(
        invalid_module_record->detail.find("unresolved_bridges=1") != std::string::npos);
    ASSERT_TRUE(
        invalid_module_record->detail.find("bridge_contracts_valid=false") !=
        std::string::npos);

    const auto json = serialize_working_color_production_snapshot_json(invalid_snapshot.value());
    ASSERT_TRUE(json.ok());
    const auto restored = deserialize_working_color_production_snapshot_json(json.value());
    ASSERT_TRUE(restored.ok());
    ASSERT_EQ(restored.value().versions.size(), 1u);
    ASSERT_TRUE(!restored.value().versions.front().bridge_contracts_valid);
    ASSERT_TRUE(!restored.value().versions.front().bridge_manifest_resolved);
    ASSERT_EQ(restored.value().versions.front().unresolved_bridge_count, 1);
    ASSERT_TRUE(!restored.value().diagnostics.empty());
    ASSERT_EQ(restored.value().diagnostics.front().unresolved_bridge_count, 1);
    ASSERT_TRUE(!restored.value().diagnostics.front().bridge_contracts_valid);
    ASSERT_TRUE(!restored.value().diagnostics.front().bridge_manifest_resolved);
    return true;
}

TEST(working_color_recovery_plan_formalizes_missing_manual_placement_mode) {
    WorkingColorPipelineDocument document("Recovery Placement Plan");
    auto* source_version = document.active_version();
    ASSERT_TRUE(source_version != nullptr);

    WorkingColorGraph graph = make_default_working_color_graph();
    const auto manual_node_id = graph.nodes[1].id;
    graph.nodes[1].placement.x += 84.0f;
    graph.nodes[1].placement.y += 26.0f;
    graph.nodes[1].placement.mode = WorkingColorNodePlacementMode::Auto;
    graph.nodes[1].placement.mode_explicit = false;

    source_version->graph = graph;
    source_version->fingerprint.clear();

    const auto plan = document.plan_version_recovery(
        source_version->id,
        WorkingColorRecoveryReason::CompileFailure);
    ASSERT_TRUE(plan.ok());

    bool saw_formalized_repair = false;
    for (const auto& repair : plan.value().repairs) {
        if (repair.code == "layout.formalized_placement_modes") {
            saw_formalized_repair = true;
            break;
        }
    }
    ASSERT_TRUE(saw_formalized_repair);

    const auto* planned_node = find_working_color_node(
        plan.value().recovered_graph,
        manual_node_id);
    ASSERT_TRUE(planned_node != nullptr);
    ASSERT_TRUE(planned_node->placement.mode == WorkingColorNodePlacementMode::Manual);
    ASSERT_TRUE(planned_node->placement.mode_explicit);

    const auto applied = document.apply_recovery_plan(
        plan.value(),
        "tester",
        "Apply placement mode recovery");
    ASSERT_TRUE(applied.ok());

    const auto* restored_version = document.find_version(applied.value());
    ASSERT_TRUE(restored_version != nullptr);
    const auto* restored_node = find_working_color_node(
        restored_version->graph,
        manual_node_id);
    ASSERT_TRUE(restored_node != nullptr);
    ASSERT_TRUE(restored_node->placement.mode == WorkingColorNodePlacementMode::Manual);
    ASSERT_TRUE(restored_node->placement.mode_explicit);
    ASSERT_EQ(restored_version->fingerprint, plan.value().fingerprint);
    return true;
}

TEST(working_color_recovery_point_restore_preserves_manual_placement_mode_and_audit_fingerprint) {
    WorkingColorPipelineDocument document("Recovery Placement Restore");
    auto* source_version = document.active_version();
    ASSERT_TRUE(source_version != nullptr);

    const auto source_version_id = source_version->id;
    WorkingColorGraph graph = make_default_working_color_graph();
    const auto manual_node_id = graph.nodes[1].id;
    graph.nodes[1].placement.x += 97.0f;
    graph.nodes[1].placement.y += 33.0f;
    graph.nodes[1].placement.mode = WorkingColorNodePlacementMode::Auto;
    graph.nodes[1].placement.mode_explicit = false;

    source_version->graph = graph;
    source_version->fingerprint.clear();

    const auto recovery = document.create_recovery_point(
        source_version_id,
        WorkingColorRecoveryReason::OperatorCheckpoint,
        "tester",
        "Manual placement checkpoint");
    ASSERT_TRUE(recovery.ok());
    ASSERT_EQ(static_cast<i32>(document.recovery_points().size()), 1);
    const auto& recovery_point = document.recovery_points().back();
    ASSERT_EQ(recovery_point.id, recovery.value());

    const auto restored = document.restore_recovery_point(
        recovery.value(),
        "tester",
        "Restore manual placement checkpoint");
    ASSERT_TRUE(restored.ok());

    const auto* restored_version = document.find_version(restored.value());
    ASSERT_TRUE(restored_version != nullptr);
    const auto* restored_node = find_working_color_node(
        restored_version->graph,
        manual_node_id);
    ASSERT_TRUE(restored_node != nullptr);
    ASSERT_TRUE(restored_node->placement.mode == WorkingColorNodePlacementMode::Manual);
    ASSERT_TRUE(restored_node->placement.mode_explicit);

    const auto restored_json = serialize_working_color_graph_json(restored_version->graph);
    ASSERT_TRUE(restored_json.ok());
    const auto restored_roundtrip = deserialize_working_color_graph_json(restored_json.value());
    ASSERT_TRUE(restored_roundtrip.ok());
    const auto* roundtrip_node = find_working_color_node(
        restored_roundtrip.value(),
        manual_node_id);
    ASSERT_TRUE(roundtrip_node != nullptr);
    ASSERT_TRUE(roundtrip_node->placement.mode == WorkingColorNodePlacementMode::Manual);
    ASSERT_TRUE(roundtrip_node->placement.mode_explicit);

    ASSERT_EQ(recovery_point.fingerprint, restored_version->fingerprint);

    bool saw_recovery_created = false;
    bool saw_recovery_restored = false;
    for (const auto& entry : document.audit_log()) {
        if (entry.action == WorkingColorAuditAction::RecoveryCreated &&
            entry.version_id == source_version_id) {
            saw_recovery_created = true;
            ASSERT_EQ(entry.fingerprint, restored_version->fingerprint);
        }
        if (entry.action == WorkingColorAuditAction::RecoveryRestored &&
            entry.version_id == restored.value()) {
            saw_recovery_restored = true;
            ASSERT_EQ(entry.fingerprint, restored_version->fingerprint);
        }
    }
    ASSERT_TRUE(saw_recovery_created);
    ASSERT_TRUE(saw_recovery_restored);
    return true;
}
