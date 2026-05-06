#include "hola/colorscience/working_color_pipeline.h"

#include "hola/colorscience/convert.h"
#include "hola/colorscience/gamut.h"
#include "hola/colorscience/pipeline_bridge.h"
#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/core/object_registry.h"
#include "hola/core/type_meta.h"
#include "hola/img/convert.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <limits>
#include <mutex>
#include <sstream>
#include <unordered_set>
#include <utility>

namespace hola::color {

namespace {

const SemanticVersion kWorkingColorDocumentSchemaVersion{1, 3, 0};
constexpr char kWorkingColorDomain[] = "working_color_pipeline";

bool placement_matches_default_geometry(const WorkingColorNodePlacement& placement) {
    return std::abs(placement.x) <= 1.0e-4f &&
           std::abs(placement.y) <= 1.0e-4f &&
           placement.column == 0 &&
           placement.row == 0 &&
           placement.sort_key == 0 &&
           std::abs(placement.width - 240.0f) <= 1.0e-4f &&
           std::abs(placement.height - 120.0f) <= 1.0e-4f;
}

bool placement_has_manual_layout(const WorkingColorNodePlacement& placement) {
    return placement.mode == WorkingColorNodePlacementMode::Manual;
}

bool placement_has_assigned_layout(const WorkingColorNodePlacement& placement) {
    return placement_has_manual_layout(placement) ||
           !placement_matches_default_geometry(placement);
}

bool placement_matches_geometry(const WorkingColorNodePlacement& lhs,
                                const WorkingColorNodePlacement& rhs) {
    return std::abs(lhs.x - rhs.x) <= 1.0e-4f &&
           std::abs(lhs.y - rhs.y) <= 1.0e-4f &&
           std::abs(lhs.width - rhs.width) <= 1.0e-4f &&
           std::abs(lhs.height - rhs.height) <= 1.0e-4f &&
           lhs.column == rhs.column &&
           lhs.row == rhs.row &&
           lhs.sort_key == rhs.sort_key;
}

WorkingColorNodePlacement normalize_working_color_node_placement_mode(
    WorkingColorNodePlacement placement,
    const WorkingColorNodePlacement* canonical_auto_placement = nullptr) {
    if (placement.mode_explicit) {
        return placement;
    }
    if (placement.mode == WorkingColorNodePlacementMode::Manual) {
        placement.mode_explicit = true;
        return placement;
    }

    const bool matches_canonical_auto =
        canonical_auto_placement != nullptr &&
        placement_matches_geometry(placement, *canonical_auto_placement);
    placement.mode =
        (!placement_matches_default_geometry(placement) && !matches_canonical_auto)
            ? WorkingColorNodePlacementMode::Manual
            : WorkingColorNodePlacementMode::Auto;
    placement.mode_explicit = true;
    return placement;
}

template <typename T>
void register_named_type(std::string_view name) {
    auto status = TypeRegistry::instance().register_type(
        make_type_meta<T>(std::string(name)));
    if (!status.ok() && status.code() != StatusCode::AlreadyExists) {
        // Best-effort type metadata registration.
    }
}

i64 now_us() {
    using namespace std::chrono;
    return duration_cast<microseconds>(
        system_clock::now().time_since_epoch()).count();
}

std::string normalize_actor(std::string actor) {
    if (actor.empty()) {
        return "system";
    }
    return actor;
}

bool skip_if_nested(JsonReader& reader, JsonReader::Token tok) {
    if (tok == JsonReader::Token::ObjectBegin || tok == JsonReader::Token::ArrayBegin) {
        return reader.skip_value().ok();
    }
    return false;
}

template <typename Id>
Result<Id> parse_typed_id(std::string_view text, std::string_view domain) {
    auto parsed = Id::parse(text);
    if (!parsed.ok()) {
        return Status::parse_error(
            std::string("invalid typed id for ") + std::string(domain),
            kWorkingColorDomain);
    }
    return parsed.value();
}

Result<StableId> parse_stable_id(std::string_view text, std::string_view domain) {
    auto parsed = StableId::parse(text, domain);
    if (!parsed.ok()) {
        return Status::parse_error(
            std::string("invalid stable id for ") + std::string(domain),
            kWorkingColorDomain);
    }
    return parsed.value();
}

Result<SemanticVersion> parse_semantic_version(std::string_view text,
                                               std::string_view domain) {
    auto parsed = SemanticVersion::parse(text, domain);
    if (!parsed.ok()) {
        return Status::parse_error(
            std::string("invalid semantic version for ") + std::string(domain),
            kWorkingColorDomain);
    }
    return parsed.value();
}

Result<WorkingColorReferenceMode> parse_reference_mode(i64 value,
                                                       std::string_view domain) {
    if (value < static_cast<i64>(WorkingColorReferenceMode::Auto) ||
        value > static_cast<i64>(WorkingColorReferenceMode::Explicit)) {
        return Status::parse_error(
            std::string("invalid reference mode for ") + std::string(domain),
            kWorkingColorDomain);
    }
    return static_cast<WorkingColorReferenceMode>(value);
}

WorkingColorReferenceSemantics derive_working_color_reference_semantics(
    const WorkingColorGraph& graph);
void normalize_working_color_graph_reference_semantics(WorkingColorGraph& graph);
void ensure_layout_if_missing(WorkingColorGraph& graph);

bool graph_has_explicit_layout(const WorkingColorGraph& graph) {
    return std::any_of(
        graph.nodes.begin(),
        graph.nodes.end(),
        [](const WorkingColorNode& node) {
            return placement_has_assigned_layout(node.placement);
        });
}

bool placement_matches_for_audit(const WorkingColorNodePlacement& lhs,
                                 const WorkingColorNodePlacement& rhs) {
    return placement_matches_geometry(lhs, rhs) &&
           lhs.mode == rhs.mode;
}

void sort_graph_for_audit_comparison(WorkingColorGraph& graph) {
    std::sort(
        graph.nodes.begin(),
        graph.nodes.end(),
        [](const WorkingColorNode& lhs, const WorkingColorNode& rhs) {
            return lhs.id.to_string() < rhs.id.to_string();
        });
    std::sort(
        graph.edges.begin(),
        graph.edges.end(),
        [](const WorkingColorEdge& lhs, const WorkingColorEdge& rhs) {
            if (lhs.from != rhs.from) {
                return lhs.from.to_string() < rhs.from.to_string();
            }
            if (lhs.to != rhs.to) {
                return lhs.to.to_string() < rhs.to.to_string();
            }
            return static_cast<i32>(lhs.enabled) < static_cast<i32>(rhs.enabled);
        });
}

WorkingColorGraph normalize_graph_for_audit_classification(const WorkingColorGraph& graph) {
    WorkingColorGraph normalized = graph;
    normalize_working_color_graph_placement_modes(normalized);
    normalize_working_color_graph_reference_semantics(normalized);
    ensure_layout_if_missing(normalized);
    return normalized;
}

void strip_graph_layout_for_audit_classification(WorkingColorGraph& graph) {
    for (auto& node : graph.nodes) {
        node.placement = {};
        node.placement.mode = WorkingColorNodePlacementMode::Auto;
        node.placement.mode_explicit = true;
    }
}

std::string fingerprint_graph_for_audit_classification(WorkingColorGraph graph,
                                                       bool include_layout) {
    if (!include_layout) {
        strip_graph_layout_for_audit_classification(graph);
    }
    sort_graph_for_audit_comparison(graph);
    return fingerprint_working_color_graph(graph);
}

i32 count_layout_changed_nodes_for_audit(const WorkingColorGraph& before,
                                         const WorkingColorGraph& after) {
    i32 changed_nodes = 0;
    for (const auto& node : before.nodes) {
        const auto* updated = find_working_color_node(after, node.id);
        if (updated == nullptr) {
            continue;
        }
        if (!placement_matches_for_audit(node.placement, updated->placement)) {
            ++changed_nodes;
        }
    }
    return changed_nodes;
}

struct WorkingColorAuditClassification {
    WorkingColorAuditAction action = WorkingColorAuditAction::GraphUpdated;
    i32 layout_changed_nodes = 0;
};

WorkingColorAuditClassification classify_graph_update_for_audit(
    const WorkingColorGraph& before,
    const WorkingColorGraph& after) {
    WorkingColorAuditClassification classification;
    const WorkingColorGraph normalized_before =
        normalize_graph_for_audit_classification(before);
    const WorkingColorGraph normalized_after =
        normalize_graph_for_audit_classification(after);

    classification.layout_changed_nodes =
        count_layout_changed_nodes_for_audit(normalized_before, normalized_after);

    const bool same_without_layout =
        fingerprint_graph_for_audit_classification(normalized_before, false) ==
        fingerprint_graph_for_audit_classification(normalized_after, false);
    const bool same_with_layout =
        fingerprint_graph_for_audit_classification(normalized_before, true) ==
        fingerprint_graph_for_audit_classification(normalized_after, true);

    if (same_without_layout &&
        !same_with_layout &&
        classification.layout_changed_nodes > 0) {
        classification.action = WorkingColorAuditAction::LayoutUpdated;
    }
    return classification;
}

std::string summarize_layout_update(std::string summary, i32 changed_node_count) {
    const std::string suffix =
        changed_node_count == 1
            ? "layout-only update affecting 1 node"
            : "layout-only update affecting " + std::to_string(changed_node_count) + " nodes";
    if (summary.empty()) {
        return changed_node_count == 1
            ? "Updated working color layout for 1 node"
            : "Updated working color layout for " + std::to_string(changed_node_count) + " nodes";
    }
    return std::move(summary) + " (" + suffix + ")";
}

i32 count_implicit_working_color_placement_modes(const WorkingColorGraph& graph) {
    return static_cast<i32>(std::count_if(
        graph.nodes.begin(),
        graph.nodes.end(),
        [](const WorkingColorNode& node) {
            return !node.placement.mode_explicit;
        }));
}

WorkingColorIssue make_placement_mode_formalization_repair(i32 node_count) {
    WorkingColorIssue issue;
    issue.severity = WorkingColorIssueSeverity::Warning;
    issue.code = "layout.formalized_placement_modes";
    issue.message = node_count == 1
        ? "Formalized 1 working color node placement mode from layout context"
        : "Formalized " + std::to_string(node_count) +
              " working color node placement modes from layout context";
    return issue;
}

void append_placement_mode_formalization_repair(std::vector<WorkingColorIssue>& repairs,
                                                i32 node_count) {
    if (node_count <= 0) {
        return;
    }
    repairs.push_back(make_placement_mode_formalization_repair(node_count));
}

void ensure_layout_if_missing(WorkingColorGraph& graph) {
    if (!graph_has_explicit_layout(graph)) {
        assign_working_color_layout(graph);
    }
}

bool version_is_locked(WorkingColorVersionState state) {
    return state == WorkingColorVersionState::Approved ||
           state == WorkingColorVersionState::Published ||
           state == WorkingColorVersionState::Archived;
}

std::string summarize_validation_errors(const WorkingColorValidationReport& report) {
    std::ostringstream oss;
    i32 emitted = 0;
    for (const auto& issue : report.issues) {
        if (issue.severity != WorkingColorIssueSeverity::Error) {
            continue;
        }
        if (emitted > 0) {
            oss << "; ";
        }
        oss << issue.code << ": " << issue.message;
        ++emitted;
        if (emitted >= 3) {
            break;
        }
    }
    if (emitted == 0) {
        oss << "unknown validation failure";
    }
    return oss.str();
}

std::string hash_string(std::string_view text) {
    std::uint64_t hash = 1469598103934665603ull;
    for (unsigned char ch : text) {
        hash ^= static_cast<std::uint64_t>(ch);
        hash *= 1099511628211ull;
    }
    std::ostringstream oss;
    oss << std::hex << hash;
    return oss.str();
}

std::string lowercase_copy(std::string_view text) {
    std::string lower(text);
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return lower;
}

bool contains_token_ci(std::string_view text, std::string_view needle) {
    const std::string lower_text = lowercase_copy(text);
    const std::string lower_needle = lowercase_copy(needle);
    return !lower_needle.empty() &&
           lower_text.find(lower_needle) != std::string::npos;
}

std::string module_for_core_route(std::string_view route) {
    const std::string normalized = normalize_working_color_core_route(route);
    if (normalized == "core.project") {
        return "project";
    }
    if (normalized == "core.timeline") {
        return "timeline";
    }
    if (normalized == "core.history") {
        return "history";
    }
    if (normalized == "core.delivery") {
        return "delivery";
    }
    if (normalized == "core.color.working") {
        return "color";
    }
    return {};
}

WorkingColorNodeSettings default_settings_for_kind(WorkingColorNodeKind kind) {
    switch (kind) {
    case WorkingColorNodeKind::InputEndpoint:
    case WorkingColorNodeKind::OutputEndpoint:
        return WorkingColorEndpointSettings{};
    case WorkingColorNodeKind::ColorTransform:
        return WorkingColorTransformSettings{};
    case WorkingColorNodeKind::Grade:
        return WorkingColorGradeSettings{};
    case WorkingColorNodeKind::Lut1D:
        return WorkingColorLut1DSettings{};
    case WorkingColorNodeKind::Lut3D:
        return WorkingColorLut3DSettings{};
    case WorkingColorNodeKind::ToneMap:
        return ToneMapParams{};
    case WorkingColorNodeKind::DisplayTransform:
        return WorkingColorDisplaySettings{};
    case WorkingColorNodeKind::Bridge:
        return WorkingColorBridgeSettings{};
    }
    return std::monostate{};
}

void refresh_boundary(WorkingColorVersion& version,
                      const StableId& lineage_id,
                      const SemanticVersion& schema_version,
                      std::string_view label) {
    if (!version.boundary.is_valid()) {
        version.boundary = node::make_initial_version(label);
    } else {
        version.boundary = node::make_next_version(version.boundary, label);
    }
    version.boundary.lineage_id = lineage_id;
    version.boundary.schema_version = schema_version;
    version.boundary.locked = version_is_locked(version.state);
}

std::string default_version_name(size_t existing_count) {
    return "Version " + std::to_string(existing_count + 1);
}

std::string recovery_version_name(const WorkingColorVersion& source,
                                  std::string_view suffix = "Recovery") {
    std::string base = source.name.empty() ? "Recovered Version" : source.name;
    return base + " " + std::string(suffix);
}

void write_placement(JsonWriter& writer, const WorkingColorNodePlacement& placement) {
    writer.begin_object();
    writer.write("x", placement.x);
    writer.write("y", placement.y);
    writer.write("width", placement.width);
    writer.write("height", placement.height);
    writer.write("column", static_cast<i64>(placement.column));
    writer.write("row", static_cast<i64>(placement.row));
    writer.write("sort_key", static_cast<i64>(placement.sort_key));
    writer.write("mode", static_cast<i64>(placement.mode));
    writer.end_object();
}

Result<WorkingColorNodePlacement> read_placement(JsonReader& reader) {
    WorkingColorNodePlacement placement;
    bool mode_explicit = false;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("placement expected key", kWorkingColorDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "x" && tok == JsonReader::Token::Number) {
            placement.x = static_cast<f32>(reader.number_value());
        } else if (key == "y" && tok == JsonReader::Token::Number) {
            placement.y = static_cast<f32>(reader.number_value());
        } else if (key == "width" && tok == JsonReader::Token::Number) {
            placement.width = static_cast<f32>(reader.number_value());
        } else if (key == "height" && tok == JsonReader::Token::Number) {
            placement.height = static_cast<f32>(reader.number_value());
        } else if (key == "column" && tok == JsonReader::Token::Number) {
            placement.column = static_cast<i32>(reader.integer_value());
        } else if (key == "row" && tok == JsonReader::Token::Number) {
            placement.row = static_cast<i32>(reader.integer_value());
        } else if (key == "sort_key" && tok == JsonReader::Token::Number) {
            placement.sort_key = static_cast<i32>(reader.integer_value());
        } else if (key == "mode" && tok == JsonReader::Token::Number) {
            const auto mode = static_cast<i32>(reader.integer_value());
            if (mode != static_cast<i32>(WorkingColorNodePlacementMode::Auto) &&
                mode != static_cast<i32>(WorkingColorNodePlacementMode::Manual)) {
                return Status::parse_error(
                    "placement.mode expected a supported placement mode",
                    kWorkingColorDomain);
            }
            placement.mode = static_cast<WorkingColorNodePlacementMode>(mode);
            mode_explicit = true;
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    placement.mode_explicit = mode_explicit;
    return placement;
}

void write_endpoint_settings(JsonWriter& writer,
                             const WorkingColorEndpointSettings& settings) {
    writer.begin_object();
    writer.write("label", settings.label);
    writer.write("color_space", static_cast<i64>(settings.color_space));
    writer.write("transfer", static_cast<i64>(settings.transfer));
    writer.write("clamp_to_unit", settings.clamp_to_unit);
    writer.end_object();
}

Result<WorkingColorEndpointSettings> read_endpoint_settings(JsonReader& reader) {
    WorkingColorEndpointSettings settings;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("endpoint settings expected key", kWorkingColorDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "label" && tok == JsonReader::Token::String) {
            settings.label = std::string(reader.string_value());
        } else if (key == "color_space" && tok == JsonReader::Token::Number) {
            settings.color_space = static_cast<ColorSpace>(reader.integer_value());
        } else if (key == "transfer" && tok == JsonReader::Token::Number) {
            settings.transfer = static_cast<TransferFunction>(reader.integer_value());
        } else if (key == "clamp_to_unit" && tok == JsonReader::Token::Bool) {
            settings.clamp_to_unit = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return settings;
}

void write_transform_settings(JsonWriter& writer,
                              const WorkingColorTransformSettings& settings) {
    writer.begin_object();
    writer.write("src_color_space", static_cast<i64>(settings.src_color_space));
    writer.write("src_transfer", static_cast<i64>(settings.src_transfer));
    writer.write("dst_color_space", static_cast<i64>(settings.dst_color_space));
    writer.write("dst_transfer", static_cast<i64>(settings.dst_transfer));
    writer.write("clamp_output", settings.clamp_output);
    writer.end_object();
}

Result<WorkingColorTransformSettings> read_transform_settings(JsonReader& reader) {
    WorkingColorTransformSettings settings;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("transform settings expected key", kWorkingColorDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "src_color_space" && tok == JsonReader::Token::Number) {
            settings.src_color_space = static_cast<ColorSpace>(reader.integer_value());
        } else if (key == "src_transfer" && tok == JsonReader::Token::Number) {
            settings.src_transfer = static_cast<TransferFunction>(reader.integer_value());
        } else if (key == "dst_color_space" && tok == JsonReader::Token::Number) {
            settings.dst_color_space = static_cast<ColorSpace>(reader.integer_value());
        } else if (key == "dst_transfer" && tok == JsonReader::Token::Number) {
            settings.dst_transfer = static_cast<TransferFunction>(reader.integer_value());
        } else if (key == "clamp_output" && tok == JsonReader::Token::Bool) {
            settings.clamp_output = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return settings;
}

void write_grade_settings(JsonWriter& writer, const WorkingColorGradeSettings& settings) {
    writer.begin_object();
    writer.write("enable_cdl", settings.enable_cdl);
    writer.key("cdl");
    writer.begin_object();
    writer.write("slope_r", settings.cdl.slope[0]);
    writer.write("slope_g", settings.cdl.slope[1]);
    writer.write("slope_b", settings.cdl.slope[2]);
    writer.write("offset_r", settings.cdl.offset[0]);
    writer.write("offset_g", settings.cdl.offset[1]);
    writer.write("offset_b", settings.cdl.offset[2]);
    writer.write("power_r", settings.cdl.power[0]);
    writer.write("power_g", settings.cdl.power[1]);
    writer.write("power_b", settings.cdl.power[2]);
    writer.write("saturation", settings.cdl.saturation);
    writer.end_object();

    writer.write("enable_lgg", settings.enable_lift_gamma_gain);
    writer.key("lgg");
    writer.begin_object();
    writer.write("lift_r", settings.lift_gamma_gain.lift[0]);
    writer.write("lift_g", settings.lift_gamma_gain.lift[1]);
    writer.write("lift_b", settings.lift_gamma_gain.lift[2]);
    writer.write("gamma_r", settings.lift_gamma_gain.gamma[0]);
    writer.write("gamma_g", settings.lift_gamma_gain.gamma[1]);
    writer.write("gamma_b", settings.lift_gamma_gain.gamma[2]);
    writer.write("gain_r", settings.lift_gamma_gain.gain[0]);
    writer.write("gain_g", settings.lift_gamma_gain.gain[1]);
    writer.write("gain_b", settings.lift_gamma_gain.gain[2]);
    writer.end_object();

    writer.write("enable_color_balance", settings.enable_color_balance);
    writer.key("color_balance");
    writer.begin_object();
    writer.write("shadow_r", settings.color_balance.shadows[0]);
    writer.write("shadow_g", settings.color_balance.shadows[1]);
    writer.write("shadow_b", settings.color_balance.shadows[2]);
    writer.write("midtone_r", settings.color_balance.midtones[0]);
    writer.write("midtone_g", settings.color_balance.midtones[1]);
    writer.write("midtone_b", settings.color_balance.midtones[2]);
    writer.write("highlight_r", settings.color_balance.highlights[0]);
    writer.write("highlight_g", settings.color_balance.highlights[1]);
    writer.write("highlight_b", settings.color_balance.highlights[2]);
    writer.write("shadow_range", settings.color_balance.shadow_range);
    writer.write("highlight_range", settings.color_balance.highlight_range);
    writer.end_object();

    writer.write("enable_white_balance", settings.enable_white_balance);
    writer.write("temperature_k", settings.temperature_k);
    writer.write("tint", settings.tint);
    writer.write("exposure_ev", settings.exposure_ev);
    writer.write("contrast", settings.contrast);
    writer.write("contrast_pivot", settings.contrast_pivot);
    writer.write("saturation", settings.saturation);
    writer.write("hue_shift_degrees", settings.hue_shift_degrees);
    writer.write("clamp_output", settings.clamp_output);
    writer.end_object();
}

Result<WorkingColorGradeSettings> read_grade_settings(JsonReader& reader) {
    WorkingColorGradeSettings settings;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("grade settings expected key", kWorkingColorDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "enable_cdl" && tok == JsonReader::Token::Bool) {
            settings.enable_cdl = reader.bool_value();
        } else if (key == "cdl" && tok == JsonReader::Token::ObjectBegin) {
            while (true) {
                auto sub = reader.next();
                if (sub == JsonReader::Token::ObjectEnd) {
                    break;
                }
                if (sub != JsonReader::Token::Key) {
                    return Status::parse_error("cdl expected key", kWorkingColorDomain);
                }
                std::string sub_key(reader.string_value());
                sub = reader.next();
                if (sub_key == "slope_r" && sub == JsonReader::Token::Number) settings.cdl.slope[0] = static_cast<f32>(reader.number_value());
                else if (sub_key == "slope_g" && sub == JsonReader::Token::Number) settings.cdl.slope[1] = static_cast<f32>(reader.number_value());
                else if (sub_key == "slope_b" && sub == JsonReader::Token::Number) settings.cdl.slope[2] = static_cast<f32>(reader.number_value());
                else if (sub_key == "offset_r" && sub == JsonReader::Token::Number) settings.cdl.offset[0] = static_cast<f32>(reader.number_value());
                else if (sub_key == "offset_g" && sub == JsonReader::Token::Number) settings.cdl.offset[1] = static_cast<f32>(reader.number_value());
                else if (sub_key == "offset_b" && sub == JsonReader::Token::Number) settings.cdl.offset[2] = static_cast<f32>(reader.number_value());
                else if (sub_key == "power_r" && sub == JsonReader::Token::Number) settings.cdl.power[0] = static_cast<f32>(reader.number_value());
                else if (sub_key == "power_g" && sub == JsonReader::Token::Number) settings.cdl.power[1] = static_cast<f32>(reader.number_value());
                else if (sub_key == "power_b" && sub == JsonReader::Token::Number) settings.cdl.power[2] = static_cast<f32>(reader.number_value());
                else if (sub_key == "saturation" && sub == JsonReader::Token::Number) settings.cdl.saturation = static_cast<f32>(reader.number_value());
                else if (!skip_if_nested(reader, sub)) {
                    continue;
                }
            }
        } else if (key == "enable_lgg" && tok == JsonReader::Token::Bool) {
            settings.enable_lift_gamma_gain = reader.bool_value();
        } else if (key == "lgg" && tok == JsonReader::Token::ObjectBegin) {
            while (true) {
                auto sub = reader.next();
                if (sub == JsonReader::Token::ObjectEnd) {
                    break;
                }
                if (sub != JsonReader::Token::Key) {
                    return Status::parse_error("lgg expected key", kWorkingColorDomain);
                }
                std::string sub_key(reader.string_value());
                sub = reader.next();
                if (sub_key == "lift_r" && sub == JsonReader::Token::Number) settings.lift_gamma_gain.lift[0] = static_cast<f32>(reader.number_value());
                else if (sub_key == "lift_g" && sub == JsonReader::Token::Number) settings.lift_gamma_gain.lift[1] = static_cast<f32>(reader.number_value());
                else if (sub_key == "lift_b" && sub == JsonReader::Token::Number) settings.lift_gamma_gain.lift[2] = static_cast<f32>(reader.number_value());
                else if (sub_key == "gamma_r" && sub == JsonReader::Token::Number) settings.lift_gamma_gain.gamma[0] = static_cast<f32>(reader.number_value());
                else if (sub_key == "gamma_g" && sub == JsonReader::Token::Number) settings.lift_gamma_gain.gamma[1] = static_cast<f32>(reader.number_value());
                else if (sub_key == "gamma_b" && sub == JsonReader::Token::Number) settings.lift_gamma_gain.gamma[2] = static_cast<f32>(reader.number_value());
                else if (sub_key == "gain_r" && sub == JsonReader::Token::Number) settings.lift_gamma_gain.gain[0] = static_cast<f32>(reader.number_value());
                else if (sub_key == "gain_g" && sub == JsonReader::Token::Number) settings.lift_gamma_gain.gain[1] = static_cast<f32>(reader.number_value());
                else if (sub_key == "gain_b" && sub == JsonReader::Token::Number) settings.lift_gamma_gain.gain[2] = static_cast<f32>(reader.number_value());
                else if (!skip_if_nested(reader, sub)) {
                    continue;
                }
            }
        } else if (key == "enable_color_balance" && tok == JsonReader::Token::Bool) {
            settings.enable_color_balance = reader.bool_value();
        } else if (key == "color_balance" && tok == JsonReader::Token::ObjectBegin) {
            while (true) {
                auto sub = reader.next();
                if (sub == JsonReader::Token::ObjectEnd) {
                    break;
                }
                if (sub != JsonReader::Token::Key) {
                    return Status::parse_error("color balance expected key", kWorkingColorDomain);
                }
                std::string sub_key(reader.string_value());
                sub = reader.next();
                if (sub_key == "shadow_r" && sub == JsonReader::Token::Number) settings.color_balance.shadows[0] = static_cast<f32>(reader.number_value());
                else if (sub_key == "shadow_g" && sub == JsonReader::Token::Number) settings.color_balance.shadows[1] = static_cast<f32>(reader.number_value());
                else if (sub_key == "shadow_b" && sub == JsonReader::Token::Number) settings.color_balance.shadows[2] = static_cast<f32>(reader.number_value());
                else if (sub_key == "midtone_r" && sub == JsonReader::Token::Number) settings.color_balance.midtones[0] = static_cast<f32>(reader.number_value());
                else if (sub_key == "midtone_g" && sub == JsonReader::Token::Number) settings.color_balance.midtones[1] = static_cast<f32>(reader.number_value());
                else if (sub_key == "midtone_b" && sub == JsonReader::Token::Number) settings.color_balance.midtones[2] = static_cast<f32>(reader.number_value());
                else if (sub_key == "highlight_r" && sub == JsonReader::Token::Number) settings.color_balance.highlights[0] = static_cast<f32>(reader.number_value());
                else if (sub_key == "highlight_g" && sub == JsonReader::Token::Number) settings.color_balance.highlights[1] = static_cast<f32>(reader.number_value());
                else if (sub_key == "highlight_b" && sub == JsonReader::Token::Number) settings.color_balance.highlights[2] = static_cast<f32>(reader.number_value());
                else if (sub_key == "shadow_range" && sub == JsonReader::Token::Number) settings.color_balance.shadow_range = static_cast<f32>(reader.number_value());
                else if (sub_key == "highlight_range" && sub == JsonReader::Token::Number) settings.color_balance.highlight_range = static_cast<f32>(reader.number_value());
                else if (!skip_if_nested(reader, sub)) {
                    continue;
                }
            }
        } else if (key == "enable_white_balance" && tok == JsonReader::Token::Bool) {
            settings.enable_white_balance = reader.bool_value();
        } else if (key == "temperature_k" && tok == JsonReader::Token::Number) {
            settings.temperature_k = static_cast<f32>(reader.number_value());
        } else if (key == "tint" && tok == JsonReader::Token::Number) {
            settings.tint = static_cast<f32>(reader.number_value());
        } else if (key == "exposure_ev" && tok == JsonReader::Token::Number) {
            settings.exposure_ev = static_cast<f32>(reader.number_value());
        } else if (key == "contrast" && tok == JsonReader::Token::Number) {
            settings.contrast = static_cast<f32>(reader.number_value());
        } else if (key == "contrast_pivot" && tok == JsonReader::Token::Number) {
            settings.contrast_pivot = static_cast<f32>(reader.number_value());
        } else if (key == "saturation" && tok == JsonReader::Token::Number) {
            settings.saturation = static_cast<f32>(reader.number_value());
        } else if (key == "hue_shift_degrees" && tok == JsonReader::Token::Number) {
            settings.hue_shift_degrees = static_cast<f32>(reader.number_value());
        } else if (key == "clamp_output" && tok == JsonReader::Token::Bool) {
            settings.clamp_output = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return settings;
}

void write_lut1d_settings(JsonWriter& writer, const WorkingColorLut1DSettings& settings) {
    writer.begin_object();
    writer.write("asset_ref", settings.asset_ref);
    writer.write("bypass_if_missing", settings.bypass_if_missing);
    writer.end_object();
}

Result<WorkingColorLut1DSettings> read_lut1d_settings(JsonReader& reader) {
    WorkingColorLut1DSettings settings;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("lut1d settings expected key", kWorkingColorDomain);
        }
        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "asset_ref" && tok == JsonReader::Token::String) {
            settings.asset_ref = std::string(reader.string_value());
        } else if (key == "bypass_if_missing" && tok == JsonReader::Token::Bool) {
            settings.bypass_if_missing = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return settings;
}

void write_lut3d_settings(JsonWriter& writer, const WorkingColorLut3DSettings& settings) {
    writer.begin_object();
    writer.write("asset_ref", settings.asset_ref);
    writer.write("bypass_if_missing", settings.bypass_if_missing);
    writer.end_object();
}

Result<WorkingColorLut3DSettings> read_lut3d_settings(JsonReader& reader) {
    WorkingColorLut3DSettings settings;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("lut3d settings expected key", kWorkingColorDomain);
        }
        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "asset_ref" && tok == JsonReader::Token::String) {
            settings.asset_ref = std::string(reader.string_value());
        } else if (key == "bypass_if_missing" && tok == JsonReader::Token::Bool) {
            settings.bypass_if_missing = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return settings;
}

void write_tonemap_settings(JsonWriter& writer, const ToneMapParams& settings) {
    writer.begin_object();
    writer.write("op", static_cast<i64>(settings.op));
    writer.write("exposure", settings.exposure);
    writer.write("white_point", settings.white_point);
    writer.write("contrast", settings.contrast);
    writer.write("saturation", settings.saturation);
    writer.end_object();
}

Result<ToneMapParams> read_tonemap_settings(JsonReader& reader) {
    ToneMapParams settings;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("tonemap settings expected key", kWorkingColorDomain);
        }
        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "op" && tok == JsonReader::Token::Number) {
            settings.op = static_cast<ToneMapOperator>(reader.integer_value());
        } else if (key == "exposure" && tok == JsonReader::Token::Number) {
            settings.exposure = static_cast<f32>(reader.number_value());
        } else if (key == "white_point" && tok == JsonReader::Token::Number) {
            settings.white_point = static_cast<f32>(reader.number_value());
        } else if (key == "contrast" && tok == JsonReader::Token::Number) {
            settings.contrast = static_cast<f32>(reader.number_value());
        } else if (key == "saturation" && tok == JsonReader::Token::Number) {
            settings.saturation = static_cast<f32>(reader.number_value());
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return settings;
}

void write_display_settings(JsonWriter& writer,
                            const WorkingColorDisplaySettings& settings) {
    writer.begin_object();
    writer.write("profile_name", settings.profile_name);
    writer.write("color_space", static_cast<i64>(settings.color_space));
    writer.write("transfer", static_cast<i64>(settings.transfer));
    writer.write("peak_luminance", settings.peak_luminance);
    writer.write("min_luminance", settings.min_luminance);
    writer.write("white_point_x", settings.white_point_x);
    writer.write("white_point_y", settings.white_point_y);
    writer.write("is_hdr", settings.is_hdr);
    writer.write("apply_calibration_lut", settings.apply_calibration_lut);
    writer.write("apply_tone_map", settings.apply_tone_map);
    writer.write("calibration_lut_asset_ref", settings.calibration_lut_asset_ref);
    writer.key("tone_map");
    write_tonemap_settings(writer, settings.tone_map);
    writer.end_object();
}

Result<WorkingColorDisplaySettings> read_display_settings(JsonReader& reader) {
    WorkingColorDisplaySettings settings;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("display settings expected key", kWorkingColorDomain);
        }
        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "profile_name" && tok == JsonReader::Token::String) {
            settings.profile_name = std::string(reader.string_value());
        } else if (key == "color_space" && tok == JsonReader::Token::Number) {
            settings.color_space = static_cast<ColorSpace>(reader.integer_value());
        } else if (key == "transfer" && tok == JsonReader::Token::Number) {
            settings.transfer = static_cast<TransferFunction>(reader.integer_value());
        } else if (key == "peak_luminance" && tok == JsonReader::Token::Number) {
            settings.peak_luminance = static_cast<f32>(reader.number_value());
        } else if (key == "min_luminance" && tok == JsonReader::Token::Number) {
            settings.min_luminance = static_cast<f32>(reader.number_value());
        } else if (key == "white_point_x" && tok == JsonReader::Token::Number) {
            settings.white_point_x = static_cast<f32>(reader.number_value());
        } else if (key == "white_point_y" && tok == JsonReader::Token::Number) {
            settings.white_point_y = static_cast<f32>(reader.number_value());
        } else if (key == "is_hdr" && tok == JsonReader::Token::Bool) {
            settings.is_hdr = reader.bool_value();
        } else if (key == "apply_calibration_lut" && tok == JsonReader::Token::Bool) {
            settings.apply_calibration_lut = reader.bool_value();
        } else if (key == "apply_tone_map" && tok == JsonReader::Token::Bool) {
            settings.apply_tone_map = reader.bool_value();
        } else if (key == "calibration_lut_asset_ref" && tok == JsonReader::Token::String) {
            settings.calibration_lut_asset_ref = std::string(reader.string_value());
        } else if (key == "tone_map" && tok == JsonReader::Token::ObjectBegin) {
            auto tm = read_tonemap_settings(reader);
            if (!tm.ok()) {
                return tm.error();
            }
            settings.tone_map = tm.value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return settings;
}

void write_bridge_settings(JsonWriter& writer,
                           const WorkingColorBridgeSettings& settings) {
    writer.begin_object();
    writer.write("bridge_key", settings.bridge_key);
    writer.write("source_route", settings.source_route);
    writer.write("target_route", settings.target_route);
    writer.write("payload", settings.payload);
    writer.end_object();
}

Result<WorkingColorBridgeSettings> read_bridge_settings(JsonReader& reader) {
    WorkingColorBridgeSettings settings;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("bridge settings expected key", kWorkingColorDomain);
        }
        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "bridge_key" && tok == JsonReader::Token::String) {
            settings.bridge_key = std::string(reader.string_value());
        } else if (key == "source_route" && tok == JsonReader::Token::String) {
            settings.source_route = std::string(reader.string_value());
        } else if (key == "target_route" && tok == JsonReader::Token::String) {
            settings.target_route = std::string(reader.string_value());
        } else if (key == "payload" && tok == JsonReader::Token::String) {
            settings.payload = std::string(reader.string_value());
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return settings;
}

void write_scene_reference_config(JsonWriter& writer,
                                  const WorkingColorSceneReferenceConfig& config) {
    writer.begin_object();
    writer.write("mode", static_cast<i64>(config.mode));
    writer.write("source", static_cast<i64>(config.source));
    writer.write("source_node", config.source_node.to_string());
    writer.write("color_space", static_cast<i64>(config.color_space));
    writer.write("transfer", static_cast<i64>(config.transfer));
    writer.end_object();
}

Result<WorkingColorSceneReferenceConfig> read_scene_reference_config(JsonReader& reader) {
    WorkingColorSceneReferenceConfig config;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("scene reference expected key", kWorkingColorDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "mode" && tok == JsonReader::Token::Number) {
            auto parsed = parse_reference_mode(reader.integer_value(), "scene_reference.mode");
            if (!parsed.ok()) {
                return parsed.error();
            }
            config.mode = parsed.value();
        } else if (key == "source" && tok == JsonReader::Token::Number) {
            const auto source = static_cast<i32>(reader.integer_value());
            if (source < static_cast<i32>(WorkingColorReferenceSource::Unknown) ||
                source > static_cast<i32>(WorkingColorReferenceSource::OutputEndpoint)) {
                return Status::parse_error(
                    "scene reference source expected a supported source",
                    kWorkingColorDomain);
            }
            config.source = static_cast<WorkingColorReferenceSource>(source);
        } else if (key == "source_node" && tok == JsonReader::Token::String) {
            if (!reader.string_value().empty()) {
                auto parsed = parse_typed_id<WorkingColorNodeId>(
                    reader.string_value(),
                    "scene_reference.source_node");
                if (!parsed.ok()) {
                    return parsed.error();
                }
                config.source_node = parsed.value();
            }
        } else if (key == "color_space" && tok == JsonReader::Token::Number) {
            config.color_space = static_cast<ColorSpace>(reader.integer_value());
        } else if (key == "transfer" && tok == JsonReader::Token::Number) {
            config.transfer = static_cast<TransferFunction>(reader.integer_value());
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return config;
}

void write_display_reference_config(JsonWriter& writer,
                                    const WorkingColorDisplayReferenceConfig& config) {
    writer.begin_object();
    writer.write("mode", static_cast<i64>(config.mode));
    writer.write("source", static_cast<i64>(config.source));
    writer.write("source_node", config.source_node.to_string());
    writer.write("profile_name", config.profile_name);
    writer.write("color_space", static_cast<i64>(config.color_space));
    writer.write("transfer", static_cast<i64>(config.transfer));
    writer.write("peak_luminance", config.peak_luminance);
    writer.write("min_luminance", config.min_luminance);
    writer.write("white_point_x", config.white_point_x);
    writer.write("white_point_y", config.white_point_y);
    writer.write("is_hdr", config.is_hdr);
    writer.end_object();
}

Result<WorkingColorDisplayReferenceConfig> read_display_reference_config(JsonReader& reader) {
    WorkingColorDisplayReferenceConfig config;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("display reference expected key", kWorkingColorDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "mode" && tok == JsonReader::Token::Number) {
            auto parsed = parse_reference_mode(reader.integer_value(), "display_reference.mode");
            if (!parsed.ok()) {
                return parsed.error();
            }
            config.mode = parsed.value();
        } else if (key == "source" && tok == JsonReader::Token::Number) {
            const auto source = static_cast<i32>(reader.integer_value());
            if (source < static_cast<i32>(WorkingColorReferenceSource::Unknown) ||
                source > static_cast<i32>(WorkingColorReferenceSource::OutputEndpoint)) {
                return Status::parse_error(
                    "display reference source expected a supported source",
                    kWorkingColorDomain);
            }
            config.source = static_cast<WorkingColorReferenceSource>(source);
        } else if (key == "source_node" && tok == JsonReader::Token::String) {
            if (!reader.string_value().empty()) {
                auto parsed = parse_typed_id<WorkingColorNodeId>(
                    reader.string_value(),
                    "display_reference.source_node");
                if (!parsed.ok()) {
                    return parsed.error();
                }
                config.source_node = parsed.value();
            }
        } else if (key == "profile_name" && tok == JsonReader::Token::String) {
            config.profile_name = std::string(reader.string_value());
        } else if (key == "color_space" && tok == JsonReader::Token::Number) {
            config.color_space = static_cast<ColorSpace>(reader.integer_value());
        } else if (key == "transfer" && tok == JsonReader::Token::Number) {
            config.transfer = static_cast<TransferFunction>(reader.integer_value());
        } else if (key == "peak_luminance" && tok == JsonReader::Token::Number) {
            config.peak_luminance = static_cast<f32>(reader.number_value());
        } else if (key == "min_luminance" && tok == JsonReader::Token::Number) {
            config.min_luminance = static_cast<f32>(reader.number_value());
        } else if (key == "white_point_x" && tok == JsonReader::Token::Number) {
            config.white_point_x = static_cast<f32>(reader.number_value());
        } else if (key == "white_point_y" && tok == JsonReader::Token::Number) {
            config.white_point_y = static_cast<f32>(reader.number_value());
        } else if (key == "is_hdr" && tok == JsonReader::Token::Bool) {
            config.is_hdr = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return config;
}

void write_reference_semantics(JsonWriter& writer,
                               const WorkingColorReferenceSemantics& semantics) {
    writer.begin_object();
    writer.write("schema_version", semantics.schema_version.to_string());
    writer.key("scene");
    write_scene_reference_config(writer, semantics.scene);
    writer.key("display");
    write_display_reference_config(writer, semantics.display);
    writer.end_object();
}

Result<WorkingColorReferenceSemantics> read_reference_semantics(JsonReader& reader) {
    WorkingColorReferenceSemantics semantics;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("reference semantics expected key", kWorkingColorDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "schema_version" && tok == JsonReader::Token::String) {
            auto parsed = parse_semantic_version(
                reader.string_value(),
                "reference_semantics.schema_version");
            if (!parsed.ok()) {
                return parsed.error();
            }
            semantics.schema_version = parsed.value();
        } else if (key == "scene" && tok == JsonReader::Token::ObjectBegin) {
            auto scene = read_scene_reference_config(reader);
            if (!scene.ok()) {
                return scene.error();
            }
            semantics.scene = scene.value();
        } else if (key == "display" && tok == JsonReader::Token::ObjectBegin) {
            auto display = read_display_reference_config(reader);
            if (!display.ok()) {
                return display.error();
            }
            semantics.display = display.value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return semantics;
}

void write_node_settings(JsonWriter& writer,
                         WorkingColorNodeKind kind,
                         const WorkingColorNodeSettings& settings) {
    switch (kind) {
    case WorkingColorNodeKind::InputEndpoint:
    case WorkingColorNodeKind::OutputEndpoint:
        write_endpoint_settings(
            writer,
            std::holds_alternative<WorkingColorEndpointSettings>(settings)
                ? std::get<WorkingColorEndpointSettings>(settings)
                : WorkingColorEndpointSettings{});
        return;
    case WorkingColorNodeKind::ColorTransform:
        write_transform_settings(
            writer,
            std::holds_alternative<WorkingColorTransformSettings>(settings)
                ? std::get<WorkingColorTransformSettings>(settings)
                : WorkingColorTransformSettings{});
        return;
    case WorkingColorNodeKind::Grade:
        write_grade_settings(
            writer,
            std::holds_alternative<WorkingColorGradeSettings>(settings)
                ? std::get<WorkingColorGradeSettings>(settings)
                : WorkingColorGradeSettings{});
        return;
    case WorkingColorNodeKind::Lut1D:
        write_lut1d_settings(
            writer,
            std::holds_alternative<WorkingColorLut1DSettings>(settings)
                ? std::get<WorkingColorLut1DSettings>(settings)
                : WorkingColorLut1DSettings{});
        return;
    case WorkingColorNodeKind::Lut3D:
        write_lut3d_settings(
            writer,
            std::holds_alternative<WorkingColorLut3DSettings>(settings)
                ? std::get<WorkingColorLut3DSettings>(settings)
                : WorkingColorLut3DSettings{});
        return;
    case WorkingColorNodeKind::ToneMap:
        write_tonemap_settings(
            writer,
            std::holds_alternative<ToneMapParams>(settings)
                ? std::get<ToneMapParams>(settings)
                : ToneMapParams{});
        return;
    case WorkingColorNodeKind::DisplayTransform:
        write_display_settings(
            writer,
            std::holds_alternative<WorkingColorDisplaySettings>(settings)
                ? std::get<WorkingColorDisplaySettings>(settings)
                : WorkingColorDisplaySettings{});
        return;
    case WorkingColorNodeKind::Bridge:
        write_bridge_settings(
            writer,
            std::holds_alternative<WorkingColorBridgeSettings>(settings)
                ? std::get<WorkingColorBridgeSettings>(settings)
                : WorkingColorBridgeSettings{});
        return;
    }
    writer.begin_object();
    writer.end_object();
}

Result<WorkingColorNodeSettings> read_node_settings(JsonReader& reader,
                                                    WorkingColorNodeKind kind) {
    switch (kind) {
    case WorkingColorNodeKind::InputEndpoint:
    case WorkingColorNodeKind::OutputEndpoint: {
        auto settings = read_endpoint_settings(reader);
        if (!settings.ok()) return settings.error();
        return WorkingColorNodeSettings{settings.value()};
    }
    case WorkingColorNodeKind::ColorTransform: {
        auto settings = read_transform_settings(reader);
        if (!settings.ok()) return settings.error();
        return WorkingColorNodeSettings{settings.value()};
    }
    case WorkingColorNodeKind::Grade: {
        auto settings = read_grade_settings(reader);
        if (!settings.ok()) return settings.error();
        return WorkingColorNodeSettings{settings.value()};
    }
    case WorkingColorNodeKind::Lut1D: {
        auto settings = read_lut1d_settings(reader);
        if (!settings.ok()) return settings.error();
        return WorkingColorNodeSettings{settings.value()};
    }
    case WorkingColorNodeKind::Lut3D: {
        auto settings = read_lut3d_settings(reader);
        if (!settings.ok()) return settings.error();
        return WorkingColorNodeSettings{settings.value()};
    }
    case WorkingColorNodeKind::ToneMap: {
        auto settings = read_tonemap_settings(reader);
        if (!settings.ok()) return settings.error();
        return WorkingColorNodeSettings{settings.value()};
    }
    case WorkingColorNodeKind::DisplayTransform: {
        auto settings = read_display_settings(reader);
        if (!settings.ok()) return settings.error();
        return WorkingColorNodeSettings{settings.value()};
    }
    case WorkingColorNodeKind::Bridge: {
        auto settings = read_bridge_settings(reader);
        if (!settings.ok()) return settings.error();
        return WorkingColorNodeSettings{settings.value()};
    }
    }
    HOLA_TRY(reader.skip_value());
    return default_settings_for_kind(kind);
}

void write_node(JsonWriter& writer, const WorkingColorNode& node) {
    writer.begin_object();
    writer.write("id", node.id.to_string());
    writer.write("name", node.name);
    writer.write("kind", static_cast<i64>(node.kind));
    writer.write("enabled", node.enabled);
    writer.write("mix", node.mix);
    writer.write("notes", node.notes);
    writer.key("placement");
    write_placement(writer, node.placement);
    writer.key("settings");
    write_node_settings(writer, node.kind, node.settings);
    writer.end_object();
}

Result<WorkingColorNode> read_node(JsonReader& reader) {
    WorkingColorNode node;
    node.settings = default_settings_for_kind(node.kind);
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("node expected key", kWorkingColorDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id<WorkingColorNodeId>(reader.string_value(), "node.id");
            if (!parsed.ok()) return parsed.error();
            node.id = parsed.value();
        } else if (key == "name" && tok == JsonReader::Token::String) {
            node.name = std::string(reader.string_value());
        } else if (key == "kind" && tok == JsonReader::Token::Number) {
            node.kind = static_cast<WorkingColorNodeKind>(reader.integer_value());
            node.settings = default_settings_for_kind(node.kind);
        } else if (key == "enabled" && tok == JsonReader::Token::Bool) {
            node.enabled = reader.bool_value();
        } else if (key == "mix" && tok == JsonReader::Token::Number) {
            node.mix = static_cast<f32>(reader.number_value());
        } else if (key == "notes" && tok == JsonReader::Token::String) {
            node.notes = std::string(reader.string_value());
        } else if (key == "placement" && tok == JsonReader::Token::ObjectBegin) {
            auto placement = read_placement(reader);
            if (!placement.ok()) return placement.error();
            node.placement = placement.value();
        } else if (key == "settings" && tok == JsonReader::Token::ObjectBegin) {
            auto settings = read_node_settings(reader, node.kind);
            if (!settings.ok()) return settings.error();
            node.settings = std::move(settings.value());
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return node;
}

void write_edge(JsonWriter& writer, const WorkingColorEdge& edge) {
    writer.begin_object();
    writer.write("from", edge.from.to_string());
    writer.write("to", edge.to.to_string());
    writer.write("enabled", edge.enabled);
    writer.end_object();
}

Result<WorkingColorEdge> read_edge(JsonReader& reader) {
    WorkingColorEdge edge;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("edge expected key", kWorkingColorDomain);
        }
        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "from" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id<WorkingColorNodeId>(reader.string_value(), "edge.from");
            if (!parsed.ok()) return parsed.error();
            edge.from = parsed.value();
        } else if (key == "to" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id<WorkingColorNodeId>(reader.string_value(), "edge.to");
            if (!parsed.ok()) return parsed.error();
            edge.to = parsed.value();
        } else if (key == "enabled" && tok == JsonReader::Token::Bool) {
            edge.enabled = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return edge;
}

void write_graph(JsonWriter& writer, const WorkingColorGraph& graph) {
    const auto reference_semantics = effective_working_color_reference_semantics(graph);
    writer.begin_object();
    writer.write("input_node", graph.input_node.to_string());
    writer.write("output_node", graph.output_node.to_string());
    writer.key("reference_semantics");
    write_reference_semantics(writer, reference_semantics);
    writer.key("nodes");
    writer.begin_array();
    for (const auto& node : graph.nodes) {
        write_node(writer, node);
    }
    writer.end_array();
    writer.key("edges");
    writer.begin_array();
    for (const auto& edge : graph.edges) {
        write_edge(writer, edge);
    }
    writer.end_array();
    writer.end_object();
}

Result<WorkingColorGraph> read_graph(JsonReader& reader) {
    WorkingColorGraph graph;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("graph expected key", kWorkingColorDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "input_node" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id<WorkingColorNodeId>(reader.string_value(), "graph.input_node");
            if (!parsed.ok()) return parsed.error();
            graph.input_node = parsed.value();
        } else if (key == "output_node" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id<WorkingColorNodeId>(reader.string_value(), "graph.output_node");
            if (!parsed.ok()) return parsed.error();
            graph.output_node = parsed.value();
        } else if (key == "reference_semantics" && tok == JsonReader::Token::ObjectBegin) {
            auto semantics = read_reference_semantics(reader);
            if (!semantics.ok()) return semantics.error();
            graph.reference_semantics = semantics.value();
        } else if (key == "nodes" && tok == JsonReader::Token::ArrayBegin) {
            while (true) {
                auto node_tok = reader.next();
                if (node_tok == JsonReader::Token::ArrayEnd) {
                    break;
                }
                if (node_tok != JsonReader::Token::ObjectBegin) {
                    return Status::parse_error("graph.nodes expected object", kWorkingColorDomain);
                }
                auto node = read_node(reader);
                if (!node.ok()) return node.error();
                graph.nodes.push_back(std::move(node.value()));
            }
        } else if (key == "edges" && tok == JsonReader::Token::ArrayBegin) {
            while (true) {
                auto edge_tok = reader.next();
                if (edge_tok == JsonReader::Token::ArrayEnd) {
                    break;
                }
                if (edge_tok != JsonReader::Token::ObjectBegin) {
                    return Status::parse_error("graph.edges expected object", kWorkingColorDomain);
                }
                auto edge = read_edge(reader);
                if (!edge.ok()) return edge.error();
                graph.edges.push_back(std::move(edge.value()));
            }
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    normalize_working_color_graph_placement_modes(graph);
    normalize_working_color_graph_reference_semantics(graph);
    return graph;
}

using WorkingColorNodeIdSet =
    std::unordered_set<WorkingColorNodeId, TypedIdHash<WorkingColorNodeIdTag>>;
using WorkingColorNodeIdMap =
    std::unordered_map<WorkingColorNodeId, const WorkingColorNode*, TypedIdHash<WorkingColorNodeIdTag>>;
using WorkingColorNodeIdMutableMap =
    std::unordered_map<WorkingColorNodeId, WorkingColorNode*, TypedIdHash<WorkingColorNodeIdTag>>;
using WorkingColorAdjacency =
    std::unordered_map<WorkingColorNodeId,
                       std::vector<WorkingColorNodeId>,
                       TypedIdHash<WorkingColorNodeIdTag>>;

bool is_default_placement(const WorkingColorNodePlacement& placement) {
    return placement.mode == WorkingColorNodePlacementMode::Auto &&
           placement_matches_default_geometry(placement);
}

constexpr f32 kWorkingColorMinimumNodeWidth = 120.0f;
constexpr f32 kWorkingColorMinimumNodeHeight = 60.0f;

bool placement_is_finite(const WorkingColorNodePlacement& placement) {
    return std::isfinite(placement.x) &&
           std::isfinite(placement.y) &&
           std::isfinite(placement.width) &&
           std::isfinite(placement.height);
}

bool placement_is_structurally_valid(const WorkingColorNodePlacement& placement) {
    return placement_is_finite(placement) &&
           placement.column >= 0 &&
           placement.row >= 0 &&
           placement.width > 1.0f &&
           placement.height > 1.0f;
}

bool placement_is_undersized(const WorkingColorNodePlacement& placement) {
    if (!placement_is_finite(placement)) {
        return true;
    }
    return placement.width < kWorkingColorMinimumNodeWidth ||
           placement.height < kWorkingColorMinimumNodeHeight;
}

bool placements_overlap(const WorkingColorNodePlacement& lhs,
                        const WorkingColorNodePlacement& rhs) {
    if (!placement_is_structurally_valid(lhs) || !placement_is_structurally_valid(rhs)) {
        return false;
    }
    return lhs.x < (rhs.x + rhs.width) &&
           (lhs.x + lhs.width) > rhs.x &&
           lhs.y < (rhs.y + rhs.height) &&
           (lhs.y + lhs.height) > rhs.y;
}

bool edge_flows_forward(const WorkingColorNodePlacement& from,
                        const WorkingColorNodePlacement& to) {
    if (!placement_is_structurally_valid(from) || !placement_is_structurally_valid(to)) {
        return false;
    }
    if (to.column > from.column) {
        return true;
    }
    if (to.column < from.column) {
        return false;
    }
    if (to.row > from.row) {
        return true;
    }
    if (to.row < from.row) {
        return false;
    }
    return to.x > from.x;
}

WorkingColorAdjacency build_working_color_forward_adjacency(const WorkingColorGraph& graph) {
    WorkingColorAdjacency forward;
    for (const auto& edge : graph.edges) {
        forward[edge.from].push_back(edge.to);
    }
    return forward;
}

void shift_node_right_for_insert(WorkingColorNode& node,
                                 const WorkingColorLayoutConfig& config) {
    node.placement.column = std::max(0, node.placement.column + 1);
    node.placement.sort_key += 1;
    node.placement.x += config.column_gap;
    node.placement.mode_explicit = true;
}

std::string default_node_name(WorkingColorNodeKind kind) {
    switch (kind) {
    case WorkingColorNodeKind::InputEndpoint:
        return "Input";
    case WorkingColorNodeKind::ColorTransform:
        return "Transform";
    case WorkingColorNodeKind::Grade:
        return "Grade";
    case WorkingColorNodeKind::Lut1D:
        return "1D LUT";
    case WorkingColorNodeKind::Lut3D:
        return "3D LUT";
    case WorkingColorNodeKind::ToneMap:
        return "Tone Map";
    case WorkingColorNodeKind::DisplayTransform:
        return "Display";
    case WorkingColorNodeKind::OutputEndpoint:
        return "Output";
    case WorkingColorNodeKind::Bridge:
        return "Bridge";
    }
    return "Node";
}

bool settings_match_kind(WorkingColorNodeKind kind, const WorkingColorNodeSettings& settings) {
    switch (kind) {
    case WorkingColorNodeKind::InputEndpoint:
    case WorkingColorNodeKind::OutputEndpoint:
        return std::holds_alternative<WorkingColorEndpointSettings>(settings);
    case WorkingColorNodeKind::ColorTransform:
        return std::holds_alternative<WorkingColorTransformSettings>(settings);
    case WorkingColorNodeKind::Grade:
        return std::holds_alternative<WorkingColorGradeSettings>(settings);
    case WorkingColorNodeKind::Lut1D:
        return std::holds_alternative<WorkingColorLut1DSettings>(settings);
    case WorkingColorNodeKind::Lut3D:
        return std::holds_alternative<WorkingColorLut3DSettings>(settings);
    case WorkingColorNodeKind::ToneMap:
        return std::holds_alternative<ToneMapParams>(settings);
    case WorkingColorNodeKind::DisplayTransform:
        return std::holds_alternative<WorkingColorDisplaySettings>(settings);
    case WorkingColorNodeKind::Bridge:
        return std::holds_alternative<WorkingColorBridgeSettings>(settings);
    }
    return false;
}

void traverse_adjacency(const WorkingColorAdjacency& adjacency,
                        WorkingColorNodeId seed,
                        WorkingColorNodeIdSet* visited) {
    if (visited == nullptr || seed.is_nil()) {
        return;
    }

    std::vector<WorkingColorNodeId> stack{seed};
    while (!stack.empty()) {
        const auto id = stack.back();
        stack.pop_back();
        if (!visited->insert(id).second) {
            continue;
        }
        const auto it = adjacency.find(id);
        if (it == adjacency.end()) {
            continue;
        }
        for (const auto& next : it->second) {
            stack.push_back(next);
        }
    }
}

std::vector<WorkingColorNodeId> sort_nodes_for_linearization(const WorkingColorGraph& graph) {
    std::vector<WorkingColorNodeId> ids;
    ids.reserve(graph.nodes.size());
    for (const auto& node : graph.nodes) {
        ids.push_back(node.id);
    }
    std::stable_sort(ids.begin(), ids.end(), [&](WorkingColorNodeId lhs, WorkingColorNodeId rhs) {
        const auto* left = find_working_color_node(graph, lhs);
        const auto* right = find_working_color_node(graph, rhs);
        if (left == nullptr || right == nullptr) {
            return lhs.to_string() < rhs.to_string();
        }
        if (left->id == graph.input_node) {
            return true;
        }
        if (right->id == graph.input_node) {
            return false;
        }
        if (left->id == graph.output_node) {
            return false;
        }
        if (right->id == graph.output_node) {
            return true;
        }
        if (left->placement.column != right->placement.column) {
            return left->placement.column < right->placement.column;
        }
        if (left->placement.row != right->placement.row) {
            return left->placement.row < right->placement.row;
        }
        if (left->placement.sort_key != right->placement.sort_key) {
            return left->placement.sort_key < right->placement.sort_key;
        }
        if (std::abs(left->placement.x - right->placement.x) > 1.0e-4f) {
            return left->placement.x < right->placement.x;
        }
        if (std::abs(left->placement.y - right->placement.y) > 1.0e-4f) {
            return left->placement.y < right->placement.y;
        }
        return lhs.to_string() < rhs.to_string();
    });
    return ids;
}

template <typename T>
Result<std::shared_ptr<T>> make_shared_result(std::shared_ptr<T> value) {
    return Result<std::shared_ptr<T>>(std::move(value));
}

template <typename T, typename U>
Result<std::shared_ptr<T>> upcast_shared_result(std::shared_ptr<U> value) {
    return Result<std::shared_ptr<T>>(std::static_pointer_cast<T>(std::move(value)));
}

template <typename T>
Result<std::shared_ptr<T>> empty_shared_result() {
    return make_shared_result(std::shared_ptr<T>{});
}

Result<std::shared_ptr<::hola::ColorNode>> make_execution_node(
    const WorkingColorExecutionStep& step,
    const WorkingColorAssetResolver& assets) {
    switch (step.kind) {
    case WorkingColorNodeKind::ColorTransform: {
        const auto settings = std::get<WorkingColorTransformSettings>(step.settings);
        auto node = std::make_shared<::hola::CustomNode>();
        node->display_name = "Working Transform";
        node->mix = step.mix;
        node->processor = [settings](const ::hola::ColorRGB& input) {
            const ::hola::ColorRGB linear =
                ::hola::ColorSpaceConverter::linearize(input, settings.src_transfer);

            ::hola::ColorRGB converted = linear;
            if (settings.src_color_space != settings.dst_color_space) {
                f32 src[3] = {
                    static_cast<f32>(linear.r),
                    static_cast<f32>(linear.g),
                    static_cast<f32>(linear.b),
                };
                f32 dst[3] = {src[0], src[1], src[2]};
                convert_rgb(src, dst, 1, settings.src_color_space, settings.dst_color_space);
                converted = {
                    static_cast<f64>(dst[0]),
                    static_cast<f64>(dst[1]),
                    static_cast<f64>(dst[2]),
                };
            }

            auto output =
                ::hola::ColorSpaceConverter::delinearize(converted, settings.dst_transfer);
            return settings.clamp_output ? output.clamp01() : output;
        };
        return upcast_shared_result<::hola::ColorNode>(std::move(node));
    }
    case WorkingColorNodeKind::Grade: {
        const auto settings = std::get<WorkingColorGradeSettings>(step.settings);
        auto node = std::make_shared<::hola::CustomNode>();
        node->display_name = "Working Grade";
        node->mix = step.mix;
        node->processor = [settings](const ::hola::ColorRGB& input) {
            f32 r = static_cast<f32>(input.r);
            f32 g = static_cast<f32>(input.g);
            f32 b = static_cast<f32>(input.b);

            if (settings.enable_cdl) {
                apply_cdl(r, g, b, settings.cdl);
            }
            if (settings.enable_lift_gamma_gain) {
                apply_lift_gamma_gain(r, g, b, settings.lift_gamma_gain);
            }
            if (settings.enable_color_balance) {
                apply_color_balance(r, g, b, settings.color_balance);
            }
            if (settings.enable_white_balance) {
                apply_white_balance(r, g, b, settings.temperature_k, settings.tint);
            }
            if (std::abs(settings.exposure_ev) > 1.0e-6f) {
                const f32 gain = std::pow(2.0f, settings.exposure_ev);
                r *= gain;
                g *= gain;
                b *= gain;
            }
            if (std::abs(settings.contrast - 1.0f) > 1.0e-6f) {
                r = (r - settings.contrast_pivot) * settings.contrast + settings.contrast_pivot;
                g = (g - settings.contrast_pivot) * settings.contrast + settings.contrast_pivot;
                b = (b - settings.contrast_pivot) * settings.contrast + settings.contrast_pivot;
            }
            if (std::abs(settings.saturation - 1.0f) > 1.0e-6f ||
                std::abs(settings.hue_shift_degrees) > 1.0e-6f) {
                f32 h = 0.0f;
                f32 s = 0.0f;
                f32 l = 0.0f;
                rgb_to_hsl(r, g, b, h, s, l);
                h += settings.hue_shift_degrees / 360.0f;
                if (h < 0.0f) {
                    h += 1.0f;
                }
                if (h > 1.0f) {
                    h -= 1.0f;
                }
                s = std::clamp(s * settings.saturation, 0.0f, 1.0f);
                hsl_to_rgb(h, s, l, r, g, b);
            }

            ::hola::ColorRGB output{
                static_cast<f64>(r),
                static_cast<f64>(g),
                static_cast<f64>(b),
            };
            return settings.clamp_output ? output.clamp01() : output;
        };
        return upcast_shared_result<::hola::ColorNode>(std::move(node));
    }
    case WorkingColorNodeKind::Lut1D: {
        const auto settings = std::get<WorkingColorLut1DSettings>(step.settings);
        if (settings.asset_ref.empty()) {
            if (settings.bypass_if_missing) {
                return empty_shared_result<::hola::ColorNode>();
            }
            return Status::invalid_argument("Working color 1D LUT asset_ref cannot be empty",
                                            kWorkingColorDomain);
        }
        if (!assets.resolve_lut1d) {
            if (settings.bypass_if_missing) {
                return empty_shared_result<::hola::ColorNode>();
            }
            return Status::failed_precondition("Working color 1D LUT resolver missing",
                                               kWorkingColorDomain);
        }
        auto lut = assets.resolve_lut1d(settings.asset_ref);
        if (!lut) {
            if (settings.bypass_if_missing) {
                return empty_shared_result<::hola::ColorNode>();
            }
            return Status::not_found("Working color 1D LUT not found: " + settings.asset_ref,
                                     kWorkingColorDomain);
        }

        auto node = std::make_shared<::hola::CustomNode>();
        node->display_name = "Working 1D LUT";
        node->mix = step.mix;
        node->processor = [lut = std::move(lut)](const ::hola::ColorRGB& input) {
            f32 r = static_cast<f32>(input.r);
            f32 g = static_cast<f32>(input.g);
            f32 b = static_cast<f32>(input.b);
            lut->apply_rgb(r, g, b);
            return ::hola::ColorRGB{
                static_cast<f64>(r),
                static_cast<f64>(g),
                static_cast<f64>(b),
            };
        };
        return upcast_shared_result<::hola::ColorNode>(std::move(node));
    }
    case WorkingColorNodeKind::Lut3D: {
        const auto settings = std::get<WorkingColorLut3DSettings>(step.settings);
        if (settings.asset_ref.empty()) {
            if (settings.bypass_if_missing) {
                return empty_shared_result<::hola::ColorNode>();
            }
            return Status::invalid_argument("Working color 3D LUT asset_ref cannot be empty",
                                            kWorkingColorDomain);
        }
        if (!assets.resolve_lut3d) {
            if (settings.bypass_if_missing) {
                return empty_shared_result<::hola::ColorNode>();
            }
            return Status::failed_precondition("Working color 3D LUT resolver missing",
                                               kWorkingColorDomain);
        }
        auto lut = assets.resolve_lut3d(settings.asset_ref);
        if (!lut) {
            if (settings.bypass_if_missing) {
                return empty_shared_result<::hola::ColorNode>();
            }
            return Status::not_found("Working color 3D LUT not found: " + settings.asset_ref,
                                     kWorkingColorDomain);
        }

        auto node = std::make_shared<::hola::CustomNode>();
        node->display_name = "Working 3D LUT";
        node->mix = step.mix;
        node->processor = [lut = std::move(lut)](const ::hola::ColorRGB& input) {
            f32 r = static_cast<f32>(input.r);
            f32 g = static_cast<f32>(input.g);
            f32 b = static_cast<f32>(input.b);
            lut->apply_rgb(r, g, b);
            return ::hola::ColorRGB{
                static_cast<f64>(r),
                static_cast<f64>(g),
                static_cast<f64>(b),
            };
        };
        return upcast_shared_result<::hola::ColorNode>(std::move(node));
    }
    case WorkingColorNodeKind::ToneMap: {
        auto node = std::make_shared<::hola::ToneMapNode>();
        node->params = std::get<ToneMapParams>(step.settings);
        node->mix = step.mix;
        return upcast_shared_result<::hola::ColorNode>(std::move(node));
    }
    case WorkingColorNodeKind::DisplayTransform: {
        const auto settings = std::get<WorkingColorDisplaySettings>(step.settings);
        std::shared_ptr<Lut3D> calibration_lut;
        if (settings.apply_calibration_lut && !settings.calibration_lut_asset_ref.empty()) {
            if (!assets.resolve_lut3d) {
                return Status::failed_precondition(
                    "Working color display calibration LUT resolver missing",
                    kWorkingColorDomain);
            }
            calibration_lut = assets.resolve_lut3d(settings.calibration_lut_asset_ref);
            if (!calibration_lut) {
                return Status::not_found(
                    "Working color display calibration LUT not found: " +
                        settings.calibration_lut_asset_ref,
                    kWorkingColorDomain);
            }
        }

        auto node = std::make_shared<::hola::CustomNode>();
        node->display_name = "Working Display";
        node->mix = step.mix;
        node->processor = [settings,
                           calibration_lut = std::move(calibration_lut),
                           step](const ::hola::ColorRGB& input) {
            const ::hola::ColorRGB linear =
                ::hola::ColorSpaceConverter::linearize(input, step.input_transfer);

            ::hola::ColorRGB converted = linear;
            if (step.input_color_space != settings.color_space) {
                f32 src[3] = {
                    static_cast<f32>(linear.r),
                    static_cast<f32>(linear.g),
                    static_cast<f32>(linear.b),
                };
                f32 dst[3] = {src[0], src[1], src[2]};
                convert_rgb(src, dst, 1, step.input_color_space, settings.color_space);
                converted = {
                    static_cast<f64>(dst[0]),
                    static_cast<f64>(dst[1]),
                    static_cast<f64>(dst[2]),
                };
            }

            f32 r = static_cast<f32>(converted.r);
            f32 g = static_cast<f32>(converted.g);
            f32 b = static_cast<f32>(converted.b);
            if (settings.apply_tone_map) {
                tonemap_rgb(r, g, b, settings.tone_map);
            }

            auto output = ::hola::ColorSpaceConverter::delinearize(
                ::hola::ColorRGB{
                    static_cast<f64>(r),
                    static_cast<f64>(g),
                    static_cast<f64>(b),
                },
                settings.transfer);

            if (calibration_lut) {
                f32 lr = static_cast<f32>(output.r);
                f32 lg = static_cast<f32>(output.g);
                f32 lb = static_cast<f32>(output.b);
                calibration_lut->apply_rgb(lr, lg, lb);
                output = {
                    static_cast<f64>(lr),
                    static_cast<f64>(lg),
                    static_cast<f64>(lb),
                };
            }
            return settings.is_hdr ? output : output.clamp01();
        };
        return upcast_shared_result<::hola::ColorNode>(std::move(node));
    }
    case WorkingColorNodeKind::InputEndpoint:
    case WorkingColorNodeKind::OutputEndpoint:
    case WorkingColorNodeKind::Bridge:
        return empty_shared_result<::hola::ColorNode>();
    }

    return empty_shared_result<::hola::ColorNode>();
}

void write_version_boundary(JsonWriter& writer, const node::VersionBoundary& boundary) {
    writer.begin_object();
    writer.write("lineage_id", boundary.lineage_id.to_string());
    writer.write("version_id", boundary.version_id.to_string());
    writer.write("parent_version_id", boundary.parent_version_id.to_string());
    writer.write("schema_version", boundary.schema_version.to_string());
    writer.write("revision", static_cast<i64>(boundary.revision));
    writer.write("generation", boundary.generation);
    writer.write("locked", boundary.locked);
    writer.write("label", boundary.label);
    writer.end_object();
}

Result<node::VersionBoundary> read_version_boundary(JsonReader& reader) {
    node::VersionBoundary boundary;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("version boundary expected key", kWorkingColorDomain);
        }
        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "lineage_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_stable_id(reader.string_value(), "version_boundary.lineage_id");
            if (!parsed.ok()) return parsed.error();
            boundary.lineage_id = parsed.value();
        } else if (key == "version_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_stable_id(reader.string_value(), "version_boundary.version_id");
            if (!parsed.ok()) return parsed.error();
            boundary.version_id = parsed.value();
        } else if (key == "parent_version_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_stable_id(reader.string_value(), "version_boundary.parent_version_id");
            if (!parsed.ok()) return parsed.error();
            boundary.parent_version_id = parsed.value();
        } else if (key == "schema_version" && tok == JsonReader::Token::String) {
            auto parsed = parse_semantic_version(reader.string_value(), "version_boundary.schema_version");
            if (!parsed.ok()) return parsed.error();
            boundary.schema_version = parsed.value();
        } else if (key == "revision" && tok == JsonReader::Token::Number) {
            boundary.revision = static_cast<u32>(reader.integer_value());
        } else if (key == "generation" && tok == JsonReader::Token::Number) {
            boundary.generation = reader.integer_value();
        } else if (key == "locked" && tok == JsonReader::Token::Bool) {
            boundary.locked = reader.bool_value();
        } else if (key == "label" && tok == JsonReader::Token::String) {
            boundary.label = std::string(reader.string_value());
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return boundary;
}

void write_lifecycle_anchor(JsonWriter& writer, const node::LifecycleAnchor& anchor) {
    writer.begin_object();
    writer.write("kind", static_cast<i64>(anchor.kind));
    writer.write("object_id", anchor.object_id.to_string());
    writer.write("interface_name", anchor.interface_name);
    writer.write("external_locator", anchor.external_locator);
    writer.end_object();
}

Result<node::LifecycleAnchor> read_lifecycle_anchor(JsonReader& reader) {
    node::LifecycleAnchor anchor;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("lifecycle anchor expected key", kWorkingColorDomain);
        }
        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "kind" && tok == JsonReader::Token::Number) {
            anchor.kind = static_cast<node::ObjectKind>(reader.integer_value());
        } else if (key == "object_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_stable_id(reader.string_value(), "lifecycle_anchor.object_id");
            if (!parsed.ok()) return parsed.error();
            anchor.object_id = parsed.value();
        } else if (key == "interface_name" && tok == JsonReader::Token::String) {
            anchor.interface_name = std::string(reader.string_value());
        } else if (key == "external_locator" && tok == JsonReader::Token::String) {
            anchor.external_locator = std::string(reader.string_value());
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return anchor;
}

void write_lifecycle_route(JsonWriter& writer, const node::ObjectLifecycleRoute& route) {
    writer.begin_object();
    writer.key("project");
    write_lifecycle_anchor(writer, route.project);
    writer.key("timeline");
    write_lifecycle_anchor(writer, route.timeline);
    writer.key("history");
    write_lifecycle_anchor(writer, route.history);
    writer.key("delivery");
    write_lifecycle_anchor(writer, route.delivery);
    writer.end_object();
}

Result<node::ObjectLifecycleRoute> read_lifecycle_route(JsonReader& reader) {
    node::ObjectLifecycleRoute route;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("lifecycle route expected key", kWorkingColorDomain);
        }
        std::string key(reader.string_value());
        tok = reader.next();
        if (tok != JsonReader::Token::ObjectBegin) {
            if (!skip_if_nested(reader, tok)) {
                continue;
            }
            continue;
        }

        auto anchor = read_lifecycle_anchor(reader);
        if (!anchor.ok()) return anchor.error();
        if (key == "project") {
            route.project = anchor.value();
        } else if (key == "timeline") {
            route.timeline = anchor.value();
        } else if (key == "history") {
            route.history = anchor.value();
        } else if (key == "delivery") {
            route.delivery = anchor.value();
        }
    }
    return route;
}

void write_governance_rules(JsonWriter& writer, const WorkingColorGovernanceRules& rules) {
    writer.begin_object();
    writer.write("schema_version", rules.schema_version.to_string());
    writer.write("require_lifecycle_route", rules.require_lifecycle_route);
    writer.write("require_resolved_bridges_for_publish", rules.require_resolved_bridges_for_publish);
    writer.write("require_compilable_version_for_publish", rules.require_compilable_version_for_publish);
    writer.write("require_layout_stability_for_publish", rules.require_layout_stability_for_publish);
    writer.write("require_non_destructive_sessions", rules.require_non_destructive_sessions);
    writer.write("create_recovery_point_before_batch", rules.create_recovery_point_before_batch);
    writer.write("audit_background_tasks", rules.audit_background_tasks);
    writer.write("audit_batch_renders", rules.audit_batch_renders);
    writer.write("auto_recovery_on_failure", rules.auto_recovery_on_failure);
    writer.end_object();
}

Result<WorkingColorGovernanceRules> read_governance_rules(JsonReader& reader) {
    WorkingColorGovernanceRules rules;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("governance rules expected key", kWorkingColorDomain);
        }
        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "schema_version" && tok == JsonReader::Token::String) {
            auto parsed = parse_semantic_version(reader.string_value(), "governance.schema_version");
            if (!parsed.ok()) return parsed.error();
            rules.schema_version = parsed.value();
        } else if (key == "require_lifecycle_route" && tok == JsonReader::Token::Bool) {
            rules.require_lifecycle_route = reader.bool_value();
        } else if (key == "require_resolved_bridges_for_publish" && tok == JsonReader::Token::Bool) {
            rules.require_resolved_bridges_for_publish = reader.bool_value();
        } else if (key == "require_compilable_version_for_publish" && tok == JsonReader::Token::Bool) {
            rules.require_compilable_version_for_publish = reader.bool_value();
        } else if (key == "require_layout_stability_for_publish" && tok == JsonReader::Token::Bool) {
            rules.require_layout_stability_for_publish = reader.bool_value();
        } else if (key == "require_non_destructive_sessions" && tok == JsonReader::Token::Bool) {
            rules.require_non_destructive_sessions = reader.bool_value();
        } else if (key == "create_recovery_point_before_batch" && tok == JsonReader::Token::Bool) {
            rules.create_recovery_point_before_batch = reader.bool_value();
        } else if (key == "audit_background_tasks" && tok == JsonReader::Token::Bool) {
            rules.audit_background_tasks = reader.bool_value();
        } else if (key == "audit_batch_renders" && tok == JsonReader::Token::Bool) {
            rules.audit_batch_renders = reader.bool_value();
        } else if (key == "auto_recovery_on_failure" && tok == JsonReader::Token::Bool) {
            rules.auto_recovery_on_failure = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return rules;
}

node::LifecycleAnchor make_working_color_document_anchor(const WorkingColorPipelineDocument& document) {
    node::LifecycleAnchor anchor;
    anchor.kind = node::ObjectKind::NodeGraphDocument;
    anchor.object_id = document.id().raw();
    anchor.interface_name = "core.color.working";
    anchor.external_locator = document.to_ref().interface_name;
    return anchor;
}

std::optional<node::LifecycleAnchor> find_anchor_for_route(
    const WorkingColorPipelineDocument& document,
    const node::ObjectLifecycleRoute& route,
    std::string_view route_key) {
    const std::string normalized = normalize_working_color_core_route(route_key);

    const auto document_anchor = make_working_color_document_anchor(document);
    auto matches = [&normalized, route_key](const node::LifecycleAnchor& anchor, std::string_view canonical) {
        return route_key == canonical ||
               normalized == canonical ||
               (!anchor.interface_name.empty() &&
                (route_key == anchor.interface_name || normalized == anchor.interface_name)) ||
                (!anchor.external_locator.empty() && route_key == anchor.external_locator);
    };

    if (matches(document_anchor, "core.color.working")) {
        return document_anchor;
    }
    if (matches(route.project, "project") || matches(route.project, "core.project")) {
        return route.project;
    }
    if (matches(route.timeline, "timeline") || matches(route.timeline, "core.timeline")) {
        return route.timeline;
    }
    if (matches(route.history, "history") || matches(route.history, "core.history")) {
        return route.history;
    }
    if (matches(route.delivery, "delivery") || matches(route.delivery, "core.delivery")) {
        return route.delivery;
    }
    return std::nullopt;
}

void write_version(JsonWriter& writer, const WorkingColorVersion& version) {
    writer.begin_object();
    writer.write("id", version.id.to_string());
    writer.key("boundary");
    write_version_boundary(writer, version.boundary);
    writer.write("name", version.name);
    writer.key("graph");
    write_graph(writer, version.graph);
    writer.write("fingerprint", version.fingerprint);
    writer.write("state", static_cast<i64>(version.state));
    writer.write("created_at_us", version.created_at_us);
    writer.write("updated_at_us", version.updated_at_us);
    writer.write("summary", version.summary);
    writer.end_object();
}

Result<WorkingColorVersion> read_version(JsonReader& reader) {
    WorkingColorVersion version;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("version expected key", kWorkingColorDomain);
        }
        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id<WorkingColorVersionId>(reader.string_value(), "version.id");
            if (!parsed.ok()) return parsed.error();
            version.id = parsed.value();
        } else if (key == "boundary" && tok == JsonReader::Token::ObjectBegin) {
            auto boundary = read_version_boundary(reader);
            if (!boundary.ok()) return boundary.error();
            version.boundary = boundary.value();
        } else if (key == "name" && tok == JsonReader::Token::String) {
            version.name = std::string(reader.string_value());
        } else if (key == "graph" && tok == JsonReader::Token::ObjectBegin) {
            auto graph = read_graph(reader);
            if (!graph.ok()) return graph.error();
            version.graph = std::move(graph.value());
        } else if (key == "fingerprint" && tok == JsonReader::Token::String) {
            version.fingerprint = std::string(reader.string_value());
        } else if (key == "state" && tok == JsonReader::Token::Number) {
            version.state = static_cast<WorkingColorVersionState>(reader.integer_value());
        } else if (key == "created_at_us" && tok == JsonReader::Token::Number) {
            version.created_at_us = reader.integer_value();
        } else if (key == "updated_at_us" && tok == JsonReader::Token::Number) {
            version.updated_at_us = reader.integer_value();
        } else if (key == "summary" && tok == JsonReader::Token::String) {
            version.summary = std::string(reader.string_value());
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return version;
}

void write_audit_entry(JsonWriter& writer, const WorkingColorAuditEntry& audit) {
    writer.begin_object();
    writer.write("id", audit.id.to_string());
    writer.write("version_id", audit.version_id.to_string());
    writer.write("action", static_cast<i64>(audit.action));
    writer.write("actor", audit.actor);
    writer.write("summary", audit.summary);
    writer.write("timestamp_us", audit.timestamp_us);
    writer.write("fingerprint", audit.fingerprint);
    writer.end_object();
}

Result<WorkingColorAuditEntry> read_audit_entry(JsonReader& reader) {
    WorkingColorAuditEntry audit;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("audit entry expected key", kWorkingColorDomain);
        }
        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id<WorkingColorAuditId>(reader.string_value(), "audit.id");
            if (!parsed.ok()) return parsed.error();
            audit.id = parsed.value();
        } else if (key == "version_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id<WorkingColorVersionId>(reader.string_value(), "audit.version_id");
            if (!parsed.ok()) return parsed.error();
            audit.version_id = parsed.value();
        } else if (key == "action" && tok == JsonReader::Token::Number) {
            audit.action = static_cast<WorkingColorAuditAction>(reader.integer_value());
        } else if (key == "actor" && tok == JsonReader::Token::String) {
            audit.actor = std::string(reader.string_value());
        } else if (key == "summary" && tok == JsonReader::Token::String) {
            audit.summary = std::string(reader.string_value());
        } else if (key == "timestamp_us" && tok == JsonReader::Token::Number) {
            audit.timestamp_us = reader.integer_value();
        } else if (key == "fingerprint" && tok == JsonReader::Token::String) {
            audit.fingerprint = std::string(reader.string_value());
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return audit;
}

void write_recovery_point(JsonWriter& writer, const WorkingColorRecoveryPoint& recovery) {
    writer.begin_object();
    writer.write("id", recovery.id.to_string());
    writer.write("source_version_id", recovery.source_version_id.to_string());
    writer.write("reason", static_cast<i64>(recovery.reason));
    writer.write("actor", recovery.actor);
    writer.write("summary", recovery.summary);
    writer.write("created_at_us", recovery.created_at_us);
    writer.write("snapshot_json", recovery.snapshot_json);
    writer.write("fingerprint", recovery.fingerprint);
    writer.end_object();
}

Result<WorkingColorRecoveryPoint> read_recovery_point(JsonReader& reader) {
    WorkingColorRecoveryPoint recovery;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("recovery point expected key", kWorkingColorDomain);
        }
        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id<WorkingColorRecoveryId>(reader.string_value(), "recovery.id");
            if (!parsed.ok()) return parsed.error();
            recovery.id = parsed.value();
        } else if (key == "source_version_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id<WorkingColorVersionId>(reader.string_value(), "recovery.source_version_id");
            if (!parsed.ok()) return parsed.error();
            recovery.source_version_id = parsed.value();
        } else if (key == "reason" && tok == JsonReader::Token::Number) {
            recovery.reason = static_cast<WorkingColorRecoveryReason>(reader.integer_value());
        } else if (key == "actor" && tok == JsonReader::Token::String) {
            recovery.actor = std::string(reader.string_value());
        } else if (key == "summary" && tok == JsonReader::Token::String) {
            recovery.summary = std::string(reader.string_value());
        } else if (key == "created_at_us" && tok == JsonReader::Token::Number) {
            recovery.created_at_us = reader.integer_value();
        } else if (key == "snapshot_json" && tok == JsonReader::Token::String) {
            recovery.snapshot_json = std::string(reader.string_value());
        } else if (key == "fingerprint" && tok == JsonReader::Token::String) {
            recovery.fingerprint = std::string(reader.string_value());
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return recovery;
}

Result<WorkingColorIssueSeverity> parse_issue_severity(i64 value,
                                                       std::string_view domain) {
    switch (static_cast<WorkingColorIssueSeverity>(value)) {
    case WorkingColorIssueSeverity::Info:
    case WorkingColorIssueSeverity::Warning:
    case WorkingColorIssueSeverity::Error:
        return static_cast<WorkingColorIssueSeverity>(value);
    }

    return Status::parse_error(
        std::string("invalid issue severity for ") + std::string(domain),
        kWorkingColorDomain);
}

void write_issue(JsonWriter& writer, const WorkingColorIssue& issue) {
    writer.begin_object();
    writer.write("severity", static_cast<i64>(issue.severity));
    writer.write("code", issue.code);
    writer.write("message", issue.message);
    writer.write("context", issue.context);
    if (issue.node_id.has_value()) {
        writer.write("node_id", issue.node_id->to_string());
    } else {
        writer.write_null("node_id");
    }
    writer.end_object();
}

Result<WorkingColorIssue> read_issue(JsonReader& reader) {
    WorkingColorIssue issue;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("working color issue expected key", kWorkingColorDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "severity" && tok == JsonReader::Token::Number) {
            auto parsed = parse_issue_severity(reader.integer_value(), key);
            if (!parsed.ok()) return parsed.error();
            issue.severity = parsed.value();
        } else if (key == "code" && tok == JsonReader::Token::String) {
            issue.code = std::string(reader.string_value());
        } else if (key == "message" && tok == JsonReader::Token::String) {
            issue.message = std::string(reader.string_value());
        } else if (key == "context" && tok == JsonReader::Token::String) {
            issue.context = std::string(reader.string_value());
        } else if (key == "node_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id<WorkingColorNodeId>(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            issue.node_id = parsed.value();
        } else if (key == "node_id" && tok == JsonReader::Token::Null) {
            issue.node_id.reset();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return issue;
}

void write_validation_report(JsonWriter& writer,
                             const WorkingColorValidationReport& report) {
    writer.begin_object();
    writer.key("issues");
    writer.begin_array();
    for (const auto& issue : report.issues) {
        write_issue(writer, issue);
    }
    writer.end_array();
    writer.key("active_order");
    writer.begin_array();
    for (const auto& id : report.active_order) {
        writer.value_string(id.to_string());
    }
    writer.end_array();
    writer.write("node_count", static_cast<i64>(report.node_count));
    writer.write("edge_count", static_cast<i64>(report.edge_count));
    writer.end_object();
}

Result<WorkingColorValidationReport> read_validation_report(JsonReader& reader) {
    WorkingColorValidationReport report;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color validation report expected key",
                kWorkingColorDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "issues" && tok == JsonReader::Token::ArrayBegin) {
            while (true) {
                auto issue_tok = reader.next();
                if (issue_tok == JsonReader::Token::ArrayEnd) {
                    break;
                }
                if (issue_tok != JsonReader::Token::ObjectBegin) {
                    return Status::parse_error(
                        "working color validation issues expected object",
                        kWorkingColorDomain);
                }
                auto issue = read_issue(reader);
                if (!issue.ok()) return issue.error();
                report.issues.push_back(std::move(issue.value()));
            }
        } else if (key == "active_order" && tok == JsonReader::Token::ArrayBegin) {
            while (true) {
                auto id_tok = reader.next();
                if (id_tok == JsonReader::Token::ArrayEnd) {
                    break;
                }
                if (id_tok != JsonReader::Token::String) {
                    return Status::parse_error(
                        "working color validation active_order expected string",
                        kWorkingColorDomain);
                }
                auto parsed = parse_typed_id<WorkingColorNodeId>(
                    reader.string_value(),
                    "validation.active_order");
                if (!parsed.ok()) return parsed.error();
                report.active_order.push_back(parsed.value());
            }
        } else if (key == "node_count" && tok == JsonReader::Token::Number) {
            report.node_count = static_cast<i32>(reader.integer_value());
        } else if (key == "edge_count" && tok == JsonReader::Token::Number) {
            report.edge_count = static_cast<i32>(reader.integer_value());
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return report;
}

void write_layout_diagnostics(JsonWriter& writer,
                              const WorkingColorLayoutDiagnostics& diagnostics) {
    writer.begin_object();
    writer.write("node_count", static_cast<i64>(diagnostics.node_count));
    writer.write(
        "explicitly_positioned_nodes",
        static_cast<i64>(diagnostics.explicitly_positioned_nodes));
    writer.write(
        "auto_layout_candidates",
        static_cast<i64>(diagnostics.auto_layout_candidates));
    writer.write(
        "duplicate_grid_slots",
        static_cast<i64>(diagnostics.duplicate_grid_slots));
    writer.write(
        "overlapping_node_pairs",
        static_cast<i64>(diagnostics.overlapping_node_pairs));
    writer.write("backflow_edges", static_cast<i64>(diagnostics.backflow_edges));
    writer.write("undersized_nodes", static_cast<i64>(diagnostics.undersized_nodes));
    writer.write("requires_reflow", diagnostics.requires_reflow);
    writer.end_object();
}

Result<WorkingColorLayoutDiagnostics> read_layout_diagnostics(JsonReader& reader) {
    WorkingColorLayoutDiagnostics diagnostics;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color layout diagnostics expected key",
                kWorkingColorDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "node_count" && tok == JsonReader::Token::Number) {
            diagnostics.node_count = static_cast<i32>(reader.integer_value());
        } else if (key == "explicitly_positioned_nodes" && tok == JsonReader::Token::Number) {
            diagnostics.explicitly_positioned_nodes = static_cast<i32>(reader.integer_value());
        } else if (key == "auto_layout_candidates" && tok == JsonReader::Token::Number) {
            diagnostics.auto_layout_candidates = static_cast<i32>(reader.integer_value());
        } else if (key == "duplicate_grid_slots" && tok == JsonReader::Token::Number) {
            diagnostics.duplicate_grid_slots = static_cast<i32>(reader.integer_value());
        } else if (key == "overlapping_node_pairs" && tok == JsonReader::Token::Number) {
            diagnostics.overlapping_node_pairs = static_cast<i32>(reader.integer_value());
        } else if (key == "backflow_edges" && tok == JsonReader::Token::Number) {
            diagnostics.backflow_edges = static_cast<i32>(reader.integer_value());
        } else if (key == "undersized_nodes" && tok == JsonReader::Token::Number) {
            diagnostics.undersized_nodes = static_cast<i32>(reader.integer_value());
        } else if (key == "requires_reflow" && tok == JsonReader::Token::Bool) {
            diagnostics.requires_reflow = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return diagnostics;
}

void write_buffer_triplet(JsonWriter& writer,
                          std::string_view key,
                          const std::array<f32, 3>& values) {
    writer.key(key);
    writer.begin_array();
    for (f32 value : values) {
        writer.value_f64(value);
    }
    writer.end_array();
}

Result<std::array<f32, 3>> read_buffer_triplet(JsonReader& reader,
                                               std::string_view field_name) {
    std::array<f32, 3> values{0.0f, 0.0f, 0.0f};
    size_t index = 0;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ArrayEnd) {
            break;
        }
        if (tok != JsonReader::Token::Number || index >= values.size()) {
            return Status::parse_error(
                std::string("working color buffer triplet expected three numbers for ") +
                    std::string(field_name),
                kWorkingColorDomain);
        }
        values[index++] = static_cast<f32>(reader.number_value());
    }
    if (index != values.size()) {
        return Status::parse_error(
            std::string("working color buffer triplet expected three numbers for ") +
                std::string(field_name),
            kWorkingColorDomain);
    }
    return values;
}

void write_buffer_stats(JsonWriter& writer, const WorkingColorBufferStats& stats) {
    writer.begin_object();
    writer.write("pixel_count", static_cast<i64>(stats.pixel_count));
    writer.write("nan_pixels", static_cast<i64>(stats.nan_pixels));
    writer.write("inf_pixels", static_cast<i64>(stats.inf_pixels));
    writer.write("negative_pixels", static_cast<i64>(stats.negative_pixels));
    writer.write("above_unit_pixels", static_cast<i64>(stats.above_unit_pixels));
    write_buffer_triplet(writer, "min_rgb", stats.min_rgb);
    write_buffer_triplet(writer, "max_rgb", stats.max_rgb);
    write_buffer_triplet(writer, "mean_rgb", stats.mean_rgb);
    writer.end_object();
}

Result<WorkingColorBufferStats> read_buffer_stats(JsonReader& reader) {
    WorkingColorBufferStats stats;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color buffer stats expected key",
                kWorkingColorDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "pixel_count" && tok == JsonReader::Token::Number) {
            stats.pixel_count = static_cast<i32>(reader.integer_value());
        } else if (key == "nan_pixels" && tok == JsonReader::Token::Number) {
            stats.nan_pixels = static_cast<i32>(reader.integer_value());
        } else if (key == "inf_pixels" && tok == JsonReader::Token::Number) {
            stats.inf_pixels = static_cast<i32>(reader.integer_value());
        } else if (key == "negative_pixels" && tok == JsonReader::Token::Number) {
            stats.negative_pixels = static_cast<i32>(reader.integer_value());
        } else if (key == "above_unit_pixels" && tok == JsonReader::Token::Number) {
            stats.above_unit_pixels = static_cast<i32>(reader.integer_value());
        } else if ((key == "min_rgb" || key == "max_rgb" || key == "mean_rgb") &&
                   tok == JsonReader::Token::ArrayBegin) {
            auto parsed = read_buffer_triplet(reader, key);
            if (!parsed.ok()) return parsed.error();
            if (key == "min_rgb") {
                stats.min_rgb = parsed.value();
            } else if (key == "max_rgb") {
                stats.max_rgb = parsed.value();
            } else {
                stats.mean_rgb = parsed.value();
            }
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return stats;
}

void write_status(JsonWriter& writer, const Status& status) {
    writer.begin_object();
    writer.write("code", static_cast<i64>(status.code()));
    writer.write("message", status.message());
    writer.write("domain", status.domain());
    writer.end_object();
}

Result<void> read_status(JsonReader& reader, Status* status) {
    if (status == nullptr) {
        return Status::invalid_argument(
            "working color status output cannot be null",
            kWorkingColorDomain);
    }

    StatusCode code = StatusCode::Ok;
    std::string message;
    std::string domain;

    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color status expected key",
                kWorkingColorDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "code" && tok == JsonReader::Token::Number) {
            code = static_cast<StatusCode>(reader.integer_value());
        } else if (key == "message" && tok == JsonReader::Token::String) {
            message = std::string(reader.string_value());
        } else if (key == "domain" && tok == JsonReader::Token::String) {
            domain = std::string(reader.string_value());
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }

    if (code == StatusCode::Ok) {
        *status = Status{};
    } else {
        *status = Status(code, std::move(message), std::move(domain));
    }
    return {};
}

Result<std::string> serialize_graph_json(const WorkingColorGraph& graph) {
    JsonWriter writer;
    write_graph(writer, graph);
    return writer.to_string();
}

std::string hash_working_color_graph_json(const WorkingColorGraph& graph) {
    const auto json = serialize_graph_json(graph);
    return json.ok() ? hash_string(json.value()) : hash_string("working_color_graph");
}

std::string combine_working_color_fingerprints(std::string_view execution_fingerprint,
                                               std::string_view graph_fingerprint) {
    if (execution_fingerprint.empty()) {
        return std::string(graph_fingerprint);
    }
    if (graph_fingerprint.empty()) {
        return std::string(execution_fingerprint);
    }
    return hash_string(
        std::string(execution_fingerprint) + "|" + std::string(graph_fingerprint));
}

std::string compute_graph_fingerprint(const WorkingColorGraph& graph) {
    const std::string graph_fingerprint = hash_working_color_graph_json(graph);
    auto plan = compile_working_color_graph(graph);
    if (plan.ok()) {
        return combine_working_color_fingerprints(
            plan.value().fingerprint,
            graph_fingerprint);
    }
    return graph_fingerprint;
}

Result<std::string> serialize_version_snapshot(const WorkingColorVersion& version) {
    JsonWriter writer;
    write_version(writer, version);
    return writer.to_string();
}

Result<WorkingColorVersion> parse_version_snapshot(std::string_view json) {
    JsonReader reader(json);
    auto tok = reader.next();
    if (tok != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("version snapshot expected object", kWorkingColorDomain);
    }
    auto version = read_version(reader);
    if (!version.ok()) {
        return version.error();
    }
    if (reader.has_error()) {
        return Status::parse_error(reader.error_message(), kWorkingColorDomain);
    }
    return version;
}

Result<std::shared_ptr<img::Image>> render_plan_image(
    const WorkingColorExecutionPlan& plan,
    const img::Image& input,
    const WorkingColorAssetResolver& assets,
    CancelTokenPtr cancel) {
    if (cancel && cancel->is_cancelled()) {
        return Status::cancelled("Working color render cancelled", kWorkingColorDomain);
    }

    auto rgba32 = img::convert(input, PixelFormat::RGBA32F);
    if (!rgba32.ok()) {
        return rgba32.error();
    }

    auto working = rgba32.value()->clone();
    if (!working) {
        return Status::internal("Failed to clone render buffer", kWorkingColorDomain);
    }

    auto* data = reinterpret_cast<f32*>(working->data());
    const i32 pixel_count = working->width() * working->height();
    HOLA_TRY(execute_working_color_plan(plan, data, pixel_count, 4, assets));

    if (cancel && cancel->is_cancelled()) {
        return Status::cancelled("Working color render cancelled", kWorkingColorDomain);
    }

    if (input.format() == PixelFormat::RGBA32F) {
        return make_shared_result(std::move(working));
    }
    return img::convert(*working, input.format());
}

Result<WorkingColorBufferStats> analyze_plan_output(
    const WorkingColorExecutionPlan& plan,
    const img::Image& probe_image,
    const WorkingColorAssetResolver& assets) {
    auto rgba32 = img::convert(probe_image, PixelFormat::RGBA32F);
    if (!rgba32.ok()) {
        return rgba32.error();
    }
    auto working = rgba32.value()->clone();
    if (!working) {
        return Status::internal("Failed to clone probe image", kWorkingColorDomain);
    }

    auto* data = reinterpret_cast<f32*>(working->data());
    const i32 pixel_count = working->width() * working->height();
    HOLA_TRY(execute_working_color_plan(plan, data, pixel_count, 4, assets));
    return analyze_working_color_buffer(data, pixel_count, 4);
}

void add_grade_op(::hola::GradingStack& stack, ::hola::GradeOp op) {
    stack.add_op(std::move(op));
}

bool nearly_equal(f32 lhs, f32 rhs, f32 eps = 1.0e-6f) {
    return std::abs(lhs - rhs) <= eps;
}

Result<void> append_legacy_transform_ops(::hola::GradingStack& stack,
                                         const WorkingColorExecutionStep& step) {
    if (step.input_transfer != TransferFunction::Linear) {
        ::hola::GradeOp op;
        op.type = ::hola::GradeOp::Type::TransferIn;
        op.transfer_in = step.input_transfer;
        add_grade_op(stack, std::move(op));
    }
    if (step.input_color_space != step.output_color_space) {
        ::hola::GradeOp op;
        op.type = ::hola::GradeOp::Type::GamutConvert;
        op.src_gamut = step.input_color_space;
        op.dst_gamut = step.output_color_space;
        add_grade_op(stack, std::move(op));
    }
    if (step.output_transfer != TransferFunction::Linear) {
        ::hola::GradeOp op;
        op.type = ::hola::GradeOp::Type::TransferOut;
        op.transfer_out = step.output_transfer;
        add_grade_op(stack, std::move(op));
    }
    return {};
}

Result<void> append_legacy_grade_ops(::hola::GradingStack& stack,
                                     const WorkingColorGradeSettings& settings) {
    if (settings.enable_cdl) {
        ::hola::GradeOp op;
        op.type = ::hola::GradeOp::Type::CDL;
        op.cdl = settings.cdl;
        add_grade_op(stack, std::move(op));
    }
    if (settings.enable_lift_gamma_gain) {
        ::hola::GradeOp op;
        op.type = ::hola::GradeOp::Type::LiftGammaGain;
        op.lgg = settings.lift_gamma_gain;
        add_grade_op(stack, std::move(op));
    }
    if (settings.enable_color_balance) {
        ::hola::GradeOp op;
        op.type = ::hola::GradeOp::Type::ColorBalance;
        op.color_balance = settings.color_balance;
        add_grade_op(stack, std::move(op));
    }
    if (settings.enable_white_balance) {
        ::hola::GradeOp op;
        op.type = ::hola::GradeOp::Type::WhiteBalance;
        op.temperature_k = settings.temperature_k;
        op.tint = settings.tint;
        add_grade_op(stack, std::move(op));
    }
    if (!nearly_equal(settings.exposure_ev, 0.0f)) {
        ::hola::GradeOp op;
        op.type = ::hola::GradeOp::Type::Exposure;
        op.exposure_ev = settings.exposure_ev;
        add_grade_op(stack, std::move(op));
    }
    if (!nearly_equal(settings.contrast, 1.0f)) {
        ::hola::GradeOp op;
        op.type = ::hola::GradeOp::Type::Contrast;
        op.contrast = settings.contrast;
        add_grade_op(stack, std::move(op));
    }
    if (!nearly_equal(settings.saturation, 1.0f)) {
        ::hola::GradeOp op;
        op.type = ::hola::GradeOp::Type::Saturation;
        op.saturation = settings.saturation;
        add_grade_op(stack, std::move(op));
    }
    if (!nearly_equal(settings.hue_shift_degrees, 0.0f)) {
        ::hola::GradeOp op;
        op.type = ::hola::GradeOp::Type::HueSat;
        op.hue_shift = settings.hue_shift_degrees;
        add_grade_op(stack, std::move(op));
    }
    return {};
}

Result<void> append_legacy_display_ops(::hola::GradingStack& stack,
                                       const WorkingColorExecutionStep& step,
                                       const WorkingColorAssetResolver& assets) {
    const auto settings = std::get<WorkingColorDisplaySettings>(step.settings);
    if (step.input_transfer != TransferFunction::Linear) {
        ::hola::GradeOp op;
        op.type = ::hola::GradeOp::Type::TransferIn;
        op.transfer_in = step.input_transfer;
        add_grade_op(stack, std::move(op));
    }
    if (step.input_color_space != settings.color_space) {
        ::hola::GradeOp op;
        op.type = ::hola::GradeOp::Type::GamutConvert;
        op.src_gamut = step.input_color_space;
        op.dst_gamut = settings.color_space;
        add_grade_op(stack, std::move(op));
    }
    if (settings.apply_tone_map) {
        ::hola::GradeOp op;
        op.type = ::hola::GradeOp::Type::ToneMap;
        op.tonemap_params = settings.tone_map;
        add_grade_op(stack, std::move(op));
    }
    if (settings.is_hdr && settings.transfer == TransferFunction::PQ &&
        settings.peak_luminance > 0.0f &&
        !nearly_equal(settings.peak_luminance, 10000.0f)) {
        ::hola::GradeOp op;
        op.type = ::hola::GradeOp::Type::Exposure;
        op.exposure_ev = std::log2(settings.peak_luminance / 10000.0f);
        add_grade_op(stack, std::move(op));
    }
    if (settings.transfer != TransferFunction::Linear) {
        ::hola::GradeOp op;
        op.type = ::hola::GradeOp::Type::TransferOut;
        op.transfer_out = settings.transfer;
        add_grade_op(stack, std::move(op));
    }
    if (settings.apply_calibration_lut && !settings.calibration_lut_asset_ref.empty()) {
        if (!assets.resolve_lut3d) {
            return Status::failed_precondition(
                "Display calibration LUT resolver missing",
                kWorkingColorDomain);
        }
        auto lut = assets.resolve_lut3d(settings.calibration_lut_asset_ref);
        if (!lut) {
            return Status::not_found(
                "Display calibration LUT not found: " + settings.calibration_lut_asset_ref,
                kWorkingColorDomain);
        }
        ::hola::GradeOp op;
        op.type = ::hola::GradeOp::Type::Lut3D;
        op.lut_3d = std::make_shared<Lut3D>(*lut);
        add_grade_op(stack, std::move(op));
    }
    return {};
}

} // namespace

std::string fingerprint_working_color_graph(const WorkingColorGraph& graph) {
    return hash_working_color_graph_json(graph);
}

std::string fingerprint_working_color_graph_state(const WorkingColorGraph& graph) {
    return compute_graph_fingerprint(graph);
}

bool WorkingColorValidationReport::has_errors() const {
    return std::any_of(
        issues.begin(),
        issues.end(),
        [](const WorkingColorIssue& issue) {
            return issue.severity == WorkingColorIssueSeverity::Error;
        });
}

bool WorkingColorValidationReport::has_warnings() const {
    return std::any_of(
        issues.begin(),
        issues.end(),
        [](const WorkingColorIssue& issue) {
            return issue.severity == WorkingColorIssueSeverity::Warning;
        });
}

WorkingColorNodeSettings make_default_working_color_node_settings(
    WorkingColorNodeKind kind) {
    return default_settings_for_kind(kind);
}

WorkingColorGraph make_default_working_color_graph(
    ColorSpace input_color_space,
    TransferFunction input_transfer,
    ColorSpace working_color_space,
    TransferFunction working_transfer,
    ColorSpace output_color_space,
    TransferFunction output_transfer) {
    WorkingColorGraph graph;

    WorkingColorNode input;
    input.name = "Input";
    input.kind = WorkingColorNodeKind::InputEndpoint;
    input.settings = WorkingColorEndpointSettings{
        "Input",
        input_color_space,
        input_transfer,
        false,
    };
    input.placement.column = 0;

    WorkingColorNode to_working;
    to_working.name = "To Working";
    to_working.kind = WorkingColorNodeKind::ColorTransform;
    to_working.settings = WorkingColorTransformSettings{
        input_color_space,
        input_transfer,
        working_color_space,
        working_transfer,
        false,
    };
    to_working.placement.column = 1;

    WorkingColorNode to_output;
    to_output.name = "To Output";
    to_output.kind = WorkingColorNodeKind::ColorTransform;
    to_output.settings = WorkingColorTransformSettings{
        working_color_space,
        working_transfer,
        output_color_space,
        output_transfer,
        false,
    };
    to_output.placement.column = 2;

    WorkingColorNode output;
    output.name = "Output";
    output.kind = WorkingColorNodeKind::OutputEndpoint;
    output.settings = WorkingColorEndpointSettings{
        "Output",
        output_color_space,
        output_transfer,
        false,
    };
    output.placement.column = 3;

    graph.input_node = input.id;
    graph.output_node = output.id;
    graph.nodes = {input, to_working, to_output, output};
    graph.edges = {
        {input.id, to_working.id, true},
        {to_working.id, to_output.id, true},
        {to_output.id, output.id, true},
    };
    assign_working_color_layout(graph);
    normalize_working_color_graph_reference_semantics(graph);
    return graph;
}

WorkingColorNode* find_working_color_node(WorkingColorGraph& graph, WorkingColorNodeId id) {
    for (auto& node : graph.nodes) {
        if (node.id == id) {
            return &node;
        }
    }
    return nullptr;
}

const WorkingColorNode* find_working_color_node(const WorkingColorGraph& graph, WorkingColorNodeId id) {
    for (const auto& node : graph.nodes) {
        if (node.id == id) {
            return &node;
        }
    }
    return nullptr;
}

namespace {

std::vector<WorkingColorNodeId> reference_inference_order(const WorkingColorGraph& graph) {
    auto ordered = validate_working_color_graph(graph).active_order;
    if (!ordered.empty()) {
        return ordered;
    }

    ordered.reserve(graph.nodes.size());
    for (const auto& node : graph.nodes) {
        ordered.push_back(node.id);
    }
    return ordered;
}

bool is_zero_semantic_version(const SemanticVersion& version) {
    return version.major == 0 &&
           version.minor == 0 &&
           version.patch == 0;
}

WorkingColorReferenceSemantics merge_working_color_reference_semantics(
    const WorkingColorReferenceSemantics& explicit_semantics,
    const WorkingColorReferenceSemantics& derived_semantics) {
    WorkingColorReferenceSemantics merged = derived_semantics;
    if (is_zero_semantic_version(merged.schema_version)) {
        merged.schema_version = derived_semantics.schema_version;
    }
    if (explicit_semantics.scene.mode == WorkingColorReferenceMode::Explicit &&
        explicit_semantics.scene.source != WorkingColorReferenceSource::Unknown) {
        merged.scene = explicit_semantics.scene;
    }
    if (explicit_semantics.display.mode == WorkingColorReferenceMode::Explicit &&
        explicit_semantics.display.source != WorkingColorReferenceSource::Unknown) {
        merged.display = explicit_semantics.display;
    }
    if (is_zero_semantic_version(explicit_semantics.schema_version)) {
        merged.schema_version = derived_semantics.schema_version;
    } else {
        merged.schema_version = explicit_semantics.schema_version;
    }
    return merged;
}

WorkingColorReferenceSemantics derive_working_color_reference_semantics(
    const WorkingColorGraph& graph) {
    WorkingColorReferenceSemantics semantics;
    semantics.schema_version = SemanticVersion{1, 0, 0};
    semantics.scene.mode = WorkingColorReferenceMode::Auto;
    semantics.display.mode = WorkingColorReferenceMode::Auto;

    const auto ordered = reference_inference_order(graph);
    for (const auto& id : ordered) {
        const auto* node = find_working_color_node(graph, id);
        if (node == nullptr) {
            continue;
        }
        if (node->kind != WorkingColorNodeKind::ColorTransform) {
            continue;
        }
        if (const auto* settings = std::get_if<WorkingColorTransformSettings>(&node->settings);
            settings != nullptr) {
            semantics.scene.source = WorkingColorReferenceSource::ColorTransform;
            semantics.scene.source_node = node->id;
            semantics.scene.color_space = settings->dst_color_space;
            semantics.scene.transfer = settings->dst_transfer;
            break;
        }
    }

    if (semantics.scene.source == WorkingColorReferenceSource::Unknown) {
        const auto* input = find_working_color_node(graph, graph.input_node);
        if (input != nullptr) {
            if (const auto* settings = std::get_if<WorkingColorEndpointSettings>(&input->settings);
                settings != nullptr) {
                semantics.scene.source = WorkingColorReferenceSource::InputEndpoint;
                semantics.scene.source_node = input->id;
                semantics.scene.color_space = settings->color_space;
                semantics.scene.transfer = settings->transfer;
            }
        }
    }

    for (auto it = ordered.rbegin(); it != ordered.rend(); ++it) {
        const auto* node = find_working_color_node(graph, *it);
        if (node == nullptr) {
            continue;
        }
        if (node->kind != WorkingColorNodeKind::DisplayTransform) {
            continue;
        }
        if (const auto* settings = std::get_if<WorkingColorDisplaySettings>(&node->settings);
            settings != nullptr) {
            semantics.display.source = WorkingColorReferenceSource::DisplayTransform;
            semantics.display.source_node = node->id;
            semantics.display.profile_name = settings->profile_name;
            semantics.display.color_space = settings->color_space;
            semantics.display.transfer = settings->transfer;
            semantics.display.peak_luminance = settings->peak_luminance;
            semantics.display.min_luminance = settings->min_luminance;
            semantics.display.white_point_x = settings->white_point_x;
            semantics.display.white_point_y = settings->white_point_y;
            semantics.display.is_hdr = settings->is_hdr;
            break;
        }
    }

    if (semantics.display.source == WorkingColorReferenceSource::Unknown) {
        const auto* output = find_working_color_node(graph, graph.output_node);
        if (output != nullptr) {
            if (const auto* settings = std::get_if<WorkingColorEndpointSettings>(&output->settings);
                settings != nullptr) {
                semantics.display.source = WorkingColorReferenceSource::OutputEndpoint;
                semantics.display.source_node = output->id;
                semantics.display.profile_name =
                    settings->label.empty() ? "Output" : settings->label;
                semantics.display.color_space = settings->color_space;
                semantics.display.transfer = settings->transfer;
                semantics.display.is_hdr =
                    settings->transfer == TransferFunction::PQ ||
                    settings->transfer == TransferFunction::HLG;
                semantics.display.peak_luminance =
                    semantics.display.is_hdr ? 1000.0f : 100.0f;
                semantics.display.min_luminance =
                    semantics.display.is_hdr ? 0.0f : 0.05f;
            }
        }
    }

    return semantics;
}

void normalize_working_color_graph_reference_semantics(WorkingColorGraph& graph) {
    graph.reference_semantics = merge_working_color_reference_semantics(
        graph.reference_semantics,
        derive_working_color_reference_semantics(graph));
}

} // namespace

Result<std::string> serialize_working_color_graph_json(const WorkingColorGraph& graph) {
    return serialize_graph_json(graph);
}

Result<WorkingColorGraph> deserialize_working_color_graph_json(std::string_view json) {
    JsonReader reader(json);
    if (reader.next() != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("working color graph expected object", kWorkingColorDomain);
    }
    auto graph = read_graph(reader);
    if (!graph.ok()) {
        return graph.error();
    }
    if (reader.has_error()) {
        return Status::parse_error(reader.error_message(), kWorkingColorDomain);
    }
    return graph.value();
}

Result<std::string> serialize_working_color_diagnostics_snapshot_json(
    const WorkingColorDiagnosticsSnapshot& snapshot) {
    JsonWriter writer;
    writer.begin_object();
    writer.write("version_id", snapshot.version_id.to_string());
    writer.key("validation");
    write_validation_report(writer, snapshot.validation);
    writer.key("layout");
    write_layout_diagnostics(writer, snapshot.layout);
    if (snapshot.buffer_stats.has_value()) {
        writer.key("buffer_stats");
        write_buffer_stats(writer, snapshot.buffer_stats.value());
    } else {
        writer.write_null("buffer_stats");
    }
    writer.key("recovery_repairs");
    writer.begin_array();
    for (const auto& repair : snapshot.recovery_repairs) {
        write_issue(writer, repair);
    }
    writer.end_array();
    writer.key("status");
    write_status(writer, snapshot.status);
    writer.write("fingerprint", snapshot.fingerprint);
    writer.write("compiled", snapshot.compiled);
    writer.write("recovered", snapshot.recovered);
    writer.end_object();
    return writer.to_string();
}

Result<WorkingColorDiagnosticsSnapshot> deserialize_working_color_diagnostics_snapshot_json(
    std::string_view json) {
    JsonReader reader(json);
    if (reader.next() != JsonReader::Token::ObjectBegin) {
        return Status::parse_error(
            "working color diagnostics snapshot expected object",
            kWorkingColorDomain);
    }

    WorkingColorDiagnosticsSnapshot snapshot;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color diagnostics snapshot expected key",
                kWorkingColorDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "version_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id<WorkingColorVersionId>(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            snapshot.version_id = parsed.value();
        } else if (key == "validation" && tok == JsonReader::Token::ObjectBegin) {
            auto parsed = read_validation_report(reader);
            if (!parsed.ok()) return parsed.error();
            snapshot.validation = std::move(parsed.value());
        } else if (key == "layout" && tok == JsonReader::Token::ObjectBegin) {
            auto parsed = read_layout_diagnostics(reader);
            if (!parsed.ok()) return parsed.error();
            snapshot.layout = parsed.value();
        } else if (key == "buffer_stats" && tok == JsonReader::Token::ObjectBegin) {
            auto parsed = read_buffer_stats(reader);
            if (!parsed.ok()) return parsed.error();
            snapshot.buffer_stats = std::move(parsed.value());
        } else if (key == "buffer_stats" && tok == JsonReader::Token::Null) {
            snapshot.buffer_stats.reset();
        } else if (key == "recovery_repairs" && tok == JsonReader::Token::ArrayBegin) {
            while (true) {
                auto repair_tok = reader.next();
                if (repair_tok == JsonReader::Token::ArrayEnd) {
                    break;
                }
                if (repair_tok != JsonReader::Token::ObjectBegin) {
                    return Status::parse_error(
                        "working color diagnostics recovery_repairs expected object",
                        kWorkingColorDomain);
                }
                auto repair = read_issue(reader);
                if (!repair.ok()) return repair.error();
                snapshot.recovery_repairs.push_back(std::move(repair.value()));
            }
        } else if (key == "status" && tok == JsonReader::Token::ObjectBegin) {
            auto parsed = read_status(reader, &snapshot.status);
            if (!parsed.ok()) return parsed.error();
        } else if (key == "fingerprint" && tok == JsonReader::Token::String) {
            snapshot.fingerprint = std::string(reader.string_value());
        } else if (key == "compiled" && tok == JsonReader::Token::Bool) {
            snapshot.compiled = reader.bool_value();
        } else if (key == "recovered" && tok == JsonReader::Token::Bool) {
            snapshot.recovered = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }

    if (reader.has_error()) {
        return Status::parse_error(reader.error_message(), kWorkingColorDomain);
    }
    return snapshot;
}

WorkingColorReferenceSemantics effective_working_color_reference_semantics(
    const WorkingColorGraph& graph) {
    return merge_working_color_reference_semantics(
        graph.reference_semantics,
        derive_working_color_reference_semantics(graph));
}

void normalize_working_color_graph_placement_modes(
    WorkingColorGraph& graph,
    const WorkingColorLayoutConfig& config) {
    if (graph.nodes.empty()) {
        return;
    }

    if (count_implicit_working_color_placement_modes(graph) == 0) {
        return;
    }

    WorkingColorGraph canonical_auto_graph = graph;
    assign_working_color_layout(canonical_auto_graph, config);
    for (auto& node : graph.nodes) {
        const auto* canonical_auto = find_working_color_node(canonical_auto_graph, node.id);
        node.placement = normalize_working_color_node_placement_mode(
            std::move(node.placement),
            canonical_auto != nullptr ? &canonical_auto->placement : nullptr);
    }
}

WorkingColorNodePlacement suggest_working_color_node_placement(
    const WorkingColorGraph& graph,
    WorkingColorNodeKind kind,
    const WorkingColorLayoutConfig& config) {
    WorkingColorNodePlacement placement;
    placement.width = config.node_width;
    placement.height = config.node_height;

    i32 max_column = 0;
    i32 max_row = 0;
    for (const auto& node : graph.nodes) {
        max_column = std::max(max_column, node.placement.column);
        max_row = std::max(max_row, node.placement.row);
    }

    placement.column = kind == WorkingColorNodeKind::OutputEndpoint ? max_column + 1 : max_column;
    placement.row = kind == WorkingColorNodeKind::OutputEndpoint ? 0 : max_row + 1;
    placement.sort_key = static_cast<i32>(graph.nodes.size());
    placement.x = config.origin_x + static_cast<f32>(placement.column) * config.column_gap;
    placement.y = config.origin_y + static_cast<f32>(placement.row) * config.row_gap;
    placement.mode = WorkingColorNodePlacementMode::Auto;
    placement.mode_explicit = true;
    return placement;
}

WorkingColorLayoutNormalizationResult normalize_working_color_graph_layout(
    const WorkingColorGraph& graph,
    const WorkingColorLayoutConfig& config) {
    WorkingColorLayoutNormalizationResult result;
    result.graph = graph;
    result.original_layout = diagnose_working_color_layout(graph);

    const std::string original_fingerprint = fingerprint_working_color_graph_state(graph);
    const i32 implicit_placement_mode_count =
        count_implicit_working_color_placement_modes(result.graph);
    if (implicit_placement_mode_count > 0) {
        normalize_working_color_graph_placement_modes(result.graph, config);
        append_placement_mode_formalization_repair(
            result.repairs,
            implicit_placement_mode_count);
        result.formalized_placement_modes = true;
    }

    const auto layout = diagnose_working_color_layout(result.graph);
    if (layout.requires_reflow || !graph_has_explicit_layout(result.graph)) {
        assign_working_color_layout(result.graph, config);
        WorkingColorIssue issue;
        issue.severity = WorkingColorIssueSeverity::Warning;
        issue.code = "layout.reflowed";
        issue.message = "Reflowed the working color node layout into the canonical grid";
        result.repairs.push_back(std::move(issue));
        result.reflowed = true;
    }

    result.normalized_layout = diagnose_working_color_layout(result.graph);
    result.fingerprint = fingerprint_working_color_graph_state(result.graph);
    result.changed = result.fingerprint != original_fingerprint;
    return result;
}

Result<WorkingColorNodeId> add_working_color_node(
    WorkingColorGraph& graph,
    WorkingColorNodeKind kind,
    WorkingColorNodePlacement placement,
    std::string name) {
    const WorkingColorNodePlacement suggested_placement =
        suggest_working_color_node_placement(graph, kind);
    placement = normalize_working_color_node_placement_mode(
        std::move(placement),
        &suggested_placement);

    WorkingColorNode node;
    node.kind = kind;
    node.name = name.empty() ? default_node_name(kind) : std::move(name);
    node.settings = default_settings_for_kind(kind);
    node.placement = is_default_placement(placement)
        ? suggested_placement
        : std::move(placement);
    node.placement.mode_explicit = true;

    const auto id = node.id;
    graph.nodes.push_back(std::move(node));
    return id;
}

Result<void> connect_working_color_nodes(
    WorkingColorGraph& graph,
    WorkingColorNodeId from,
    WorkingColorNodeId to,
    bool enabled) {
    if (from.is_nil() || to.is_nil()) {
        return Status::invalid_argument("Working color edge endpoints cannot be nil",
                                        kWorkingColorDomain);
    }
    if (from == to) {
        return Status::invalid_argument("Working color graph cannot self-connect a node",
                                        kWorkingColorDomain);
    }
    if (find_working_color_node(graph, from) == nullptr ||
        find_working_color_node(graph, to) == nullptr) {
        return Status::not_found("Working color edge endpoint not found", kWorkingColorDomain);
    }
    for (const auto& edge : graph.edges) {
        if (edge.from == from && edge.to == to) {
            return Status::already_exists("Working color edge already exists",
                                          kWorkingColorDomain);
        }
    }
    graph.edges.push_back({from, to, enabled});
    return {};
}

Result<void> disconnect_working_color_nodes(
    WorkingColorGraph& graph,
    WorkingColorNodeId from,
    WorkingColorNodeId to) {
    const auto original_size = graph.edges.size();
    graph.edges.erase(
        std::remove_if(
            graph.edges.begin(),
            graph.edges.end(),
            [&](const WorkingColorEdge& edge) {
                return edge.from == from && edge.to == to;
            }),
        graph.edges.end());
    if (graph.edges.size() == original_size) {
        return Status::not_found("Working color edge not found", kWorkingColorDomain);
    }
    return {};
}

Result<WorkingColorNodeId> insert_working_color_node_between(
    WorkingColorGraph& graph,
    WorkingColorNodeId from,
    WorkingColorNodeId to,
    WorkingColorNodeKind kind,
    std::string name) {
    auto* from_node = find_working_color_node(graph, from);
    auto* to_node = find_working_color_node(graph, to);
    if (from_node == nullptr || to_node == nullptr) {
        return Status::not_found("Working color insertion endpoints not found",
                                 kWorkingColorDomain);
    }

    bool found_edge = false;
    bool inserted_edge_enabled = true;
    for (const auto& edge : graph.edges) {
        if (edge.from == from && edge.to == to) {
            found_edge = true;
            inserted_edge_enabled = edge.enabled;
            break;
        }
    }
    if (!found_edge) {
        return Status::not_found("Working color edge not found for insertion",
                                 kWorkingColorDomain);
    }

    const WorkingColorLayoutConfig layout_config;
    const WorkingColorNodePlacement from_placement = from_node->placement;
    const WorkingColorNodePlacement to_placement = to_node->placement;

    WorkingColorNodePlacement placement = suggest_working_color_node_placement(graph, kind);
    placement.column = from_placement.column + 1;
    placement.row = from_placement.row;
    placement.sort_key = from_placement.sort_key + 1;
    placement.x = from_placement.x + layout_config.column_gap;
    placement.y = from_placement.y;

    const bool slot_occupied = std::any_of(
        graph.nodes.begin(),
        graph.nodes.end(),
        [&](const WorkingColorNode& node) {
            return node.id != from &&
                   node.placement.column == placement.column &&
                   node.placement.row == placement.row;
        });
    const bool breaks_forward_flow = !edge_flows_forward(placement, to_placement);
    if (slot_occupied || breaks_forward_flow) {
        WorkingColorNodeIdSet affected_ids;
        auto forward = build_working_color_forward_adjacency(graph);
        traverse_adjacency(forward, to, &affected_ids);

        for (const auto& node : graph.nodes) {
            if (node.id == from) {
                continue;
            }
            if (node.placement.row == placement.row &&
                node.placement.column >= placement.column) {
                affected_ids.insert(node.id);
            }
        }

        i32 inserted_sort_key = placement.sort_key;
        for (const auto& node : graph.nodes) {
            if (!affected_ids.contains(node.id)) {
                continue;
            }
            inserted_sort_key = std::min(inserted_sort_key, node.placement.sort_key);
        }
        placement.sort_key = inserted_sort_key;

        for (auto& node : graph.nodes) {
            if (!affected_ids.contains(node.id)) {
                continue;
            }
            shift_node_right_for_insert(node, layout_config);
        }
    }

    auto inserted = add_working_color_node(graph, kind, placement, std::move(name));
    if (!inserted.ok()) {
        return inserted.error();
    }

    HOLA_TRY(disconnect_working_color_nodes(graph, from, to));
    HOLA_TRY(connect_working_color_nodes(graph, from, inserted.value(), inserted_edge_enabled));
    HOLA_TRY(connect_working_color_nodes(graph, inserted.value(), to, inserted_edge_enabled));
    return inserted.value();
}

Result<void> remove_working_color_node(
    WorkingColorGraph& graph,
    WorkingColorNodeId id,
    bool reconnect_neighbors) {
    if (id == graph.input_node || id == graph.output_node) {
        return Status::failed_precondition("Working color endpoints cannot be removed",
                                           kWorkingColorDomain);
    }
    if (find_working_color_node(graph, id) == nullptr) {
        return Status::not_found("Working color node not found", kWorkingColorDomain);
    }

    std::vector<WorkingColorNodeId> predecessors;
    std::vector<WorkingColorNodeId> successors;
    for (const auto& edge : graph.edges) {
        if (edge.to == id) {
            predecessors.push_back(edge.from);
        }
        if (edge.from == id) {
            successors.push_back(edge.to);
        }
    }

    graph.edges.erase(
        std::remove_if(
            graph.edges.begin(),
            graph.edges.end(),
            [&](const WorkingColorEdge& edge) {
                return edge.from == id || edge.to == id;
            }),
        graph.edges.end());
    graph.nodes.erase(
        std::remove_if(
            graph.nodes.begin(),
            graph.nodes.end(),
            [&](const WorkingColorNode& node) {
                return node.id == id;
            }),
        graph.nodes.end());

    if (reconnect_neighbors) {
        for (const auto& predecessor : predecessors) {
            for (const auto& successor : successors) {
                if (predecessor == successor) {
                    continue;
                }
                (void)connect_working_color_nodes(graph, predecessor, successor);
            }
        }
    }
    return {};
}

Result<void> move_working_color_node(
    WorkingColorGraph& graph,
    WorkingColorNodeId id,
    WorkingColorNodePlacement placement) {
    auto* node = find_working_color_node(graph, id);
    if (node == nullptr) {
        return Status::not_found("Working color node not found", kWorkingColorDomain);
    }
    placement.mode = WorkingColorNodePlacementMode::Manual;
    placement.mode_explicit = true;
    node->placement = normalize_working_color_node_placement_mode(std::move(placement));
    return {};
}

Result<void> apply_working_color_node_placements(
    WorkingColorGraph& graph,
    const std::vector<WorkingColorNodePlacementUpdate>& updates) {
    if (updates.empty()) {
        return {};
    }

    WorkingColorGraph updated_graph = graph;
    WorkingColorNodeIdSet seen_nodes;
    for (const auto& update : updates) {
        if (update.node_id.is_nil()) {
            return Status::invalid_argument(
                "Working color placement update node cannot be nil",
                kWorkingColorDomain);
        }
        if (!seen_nodes.insert(update.node_id).second) {
            return Status::invalid_argument(
                "Working color placement update contains a duplicate node",
                kWorkingColorDomain);
        }
        HOLA_TRY(move_working_color_node(
            updated_graph,
            update.node_id,
            update.placement));
    }

    graph = std::move(updated_graph);
    return {};
}

Result<void> rename_working_color_node(
    WorkingColorGraph& graph,
    WorkingColorNodeId id,
    std::string name) {
    auto* node = find_working_color_node(graph, id);
    if (node == nullptr) {
        return Status::not_found("Working color node not found", kWorkingColorDomain);
    }
    node->name = name.empty() ? default_node_name(node->kind) : std::move(name);
    return {};
}

Result<void> set_working_color_node_enabled(
    WorkingColorGraph& graph,
    WorkingColorNodeId id,
    bool enabled) {
    auto* node = find_working_color_node(graph, id);
    if (node == nullptr) {
        return Status::not_found("Working color node not found", kWorkingColorDomain);
    }
    node->enabled = enabled;
    return {};
}

Result<void> set_working_color_node_mix(
    WorkingColorGraph& graph,
    WorkingColorNodeId id,
    f32 mix) {
    auto* node = find_working_color_node(graph, id);
    if (node == nullptr) {
        return Status::not_found("Working color node not found", kWorkingColorDomain);
    }
    node->mix = std::clamp(mix, 0.0f, 1.0f);
    return {};
}

Result<void> update_working_color_node_settings(
    WorkingColorGraph& graph,
    WorkingColorNodeId id,
    WorkingColorNodeSettings settings) {
    auto* node = find_working_color_node(graph, id);
    if (node == nullptr) {
        return Status::not_found("Working color node not found", kWorkingColorDomain);
    }
    node->settings = std::move(settings);
    return {};
}

WorkingColorValidationReport validate_working_color_graph(const WorkingColorGraph& graph) {
    return validate_working_color_graph(graph, {});
}

WorkingColorValidationReport validate_working_color_graph(
    const WorkingColorGraph& graph,
    const WorkingColorAssetResolver& assets) {
    WorkingColorValidationReport report;
    report.node_count = static_cast<i32>(graph.nodes.size());
    report.edge_count = static_cast<i32>(graph.edges.size());

    auto append_issue = [&](WorkingColorIssueSeverity severity,
                            std::string code,
                            std::string message,
                            std::string context = {},
                            std::optional<WorkingColorNodeId> node_id = std::nullopt) {
        WorkingColorIssue issue;
        issue.severity = severity;
        issue.code = std::move(code);
        issue.message = std::move(message);
        issue.context = std::move(context);
        issue.node_id = node_id;
        report.issues.push_back(std::move(issue));
    };

    if (graph.nodes.empty()) {
        append_issue(WorkingColorIssueSeverity::Error,
                     "graph.empty",
                     "Working color graph must contain at least one node");
        return report;
    }

    WorkingColorNodeIdMap nodes_by_id;
    WorkingColorNodeIdSet enabled_nodes;
    for (const auto& node : graph.nodes) {
        if (!nodes_by_id.emplace(node.id, &node).second) {
            append_issue(WorkingColorIssueSeverity::Error,
                         "node.duplicate_id",
                         "Working color node IDs must be unique",
                         node.id.to_string(),
                         node.id);
        }
        if (!settings_match_kind(node.kind, node.settings)) {
            append_issue(WorkingColorIssueSeverity::Error,
                         "node.settings_mismatch",
                         "Working color node settings do not match node kind",
                         node.name,
                         node.id);
        }
        if (node.enabled) {
            enabled_nodes.insert(node.id);
        }
    }

    const auto* input_node = find_working_color_node(graph, graph.input_node);
    const auto* output_node = find_working_color_node(graph, graph.output_node);
    if (input_node == nullptr) {
        append_issue(WorkingColorIssueSeverity::Error,
                     "graph.missing_input",
                     "Working color graph input node is missing");
    } else if (input_node->kind != WorkingColorNodeKind::InputEndpoint) {
        append_issue(WorkingColorIssueSeverity::Error,
                     "graph.input_kind",
                     "Working color graph input node must be an input endpoint",
                     input_node->name,
                     input_node->id);
    }
    if (output_node == nullptr) {
        append_issue(WorkingColorIssueSeverity::Error,
                     "graph.missing_output",
                     "Working color graph output node is missing");
    } else if (output_node->kind != WorkingColorNodeKind::OutputEndpoint) {
        append_issue(WorkingColorIssueSeverity::Error,
                     "graph.output_kind",
                     "Working color graph output node must be an output endpoint",
                     output_node->name,
                     output_node->id);
    }

    WorkingColorAdjacency forward;
    WorkingColorAdjacency reverse;
    std::unordered_set<std::string> unique_edges;
    for (const auto& edge : graph.edges) {
        if (nodes_by_id.find(edge.from) == nodes_by_id.end() ||
            nodes_by_id.find(edge.to) == nodes_by_id.end()) {
            append_issue(WorkingColorIssueSeverity::Error,
                         "edge.missing_node",
                         "Working color edge references a missing node");
            continue;
        }
        if (edge.from == edge.to) {
            append_issue(WorkingColorIssueSeverity::Error,
                         "edge.self_loop",
                         "Working color graph cannot contain self-loop edges",
                         edge.from.to_string(),
                         edge.from);
            continue;
        }

        const std::string edge_key = edge.from.to_string() + "->" + edge.to.to_string();
        if (!unique_edges.insert(edge_key).second) {
            append_issue(WorkingColorIssueSeverity::Warning,
                         "edge.duplicate",
                         "Working color graph contains duplicate edges",
                         edge_key);
            continue;
        }

        if (!edge.enabled) {
            continue;
        }
        if (enabled_nodes.contains(edge.from) && enabled_nodes.contains(edge.to)) {
            forward[edge.from].push_back(edge.to);
            reverse[edge.to].push_back(edge.from);
        }
    }

    if (input_node != nullptr && !input_node->enabled) {
        append_issue(WorkingColorIssueSeverity::Error,
                     "graph.input_disabled",
                     "Working color graph input node must remain enabled",
                     input_node->name,
                     input_node->id);
    }
    if (output_node != nullptr && !output_node->enabled) {
        append_issue(WorkingColorIssueSeverity::Error,
                     "graph.output_disabled",
                     "Working color graph output node must remain enabled",
                     output_node->name,
                     output_node->id);
    }

    for (const auto& node : graph.nodes) {
        if (!node.enabled) {
            continue;
        }

        const i32 incoming =
            reverse.contains(node.id) ? static_cast<i32>(reverse.at(node.id).size()) : 0;
        const i32 outgoing =
            forward.contains(node.id) ? static_cast<i32>(forward.at(node.id).size()) : 0;

        if (node.id == graph.input_node) {
            if (incoming > 0) {
                append_issue(WorkingColorIssueSeverity::Error,
                             "graph.input_has_incoming",
                             "Working color input node cannot have incoming enabled edges",
                             node.name,
                             node.id);
            }
        } else if (incoming > 1) {
            append_issue(WorkingColorIssueSeverity::Error,
                         "graph.merge_not_supported",
                         "Working color graph does not support enabled merge branches",
                         node.name,
                         node.id);
        }

        if (node.id == graph.output_node) {
            if (outgoing > 0) {
                append_issue(WorkingColorIssueSeverity::Error,
                             "graph.output_has_outgoing",
                             "Working color output node cannot have outgoing enabled edges",
                             node.name,
                             node.id);
            }
        } else if (outgoing > 1) {
            append_issue(WorkingColorIssueSeverity::Error,
                         "graph.branch_not_supported",
                         "Working color graph does not support enabled branch splits",
                         node.name,
                         node.id);
        }

        switch (node.kind) {
        case WorkingColorNodeKind::Lut1D: {
            if (const auto* settings = std::get_if<WorkingColorLut1DSettings>(&node.settings);
                settings != nullptr) {
                if (settings->asset_ref.empty() && !settings->bypass_if_missing) {
                    append_issue(WorkingColorIssueSeverity::Warning,
                                 "node.lut1d_missing_asset",
                                 "Required working color 1D LUT asset is not set",
                                 node.name,
                                 node.id);
                } else if (!settings->asset_ref.empty() &&
                           !settings->bypass_if_missing &&
                           assets.resolve_lut1d &&
                           !assets.resolve_lut1d(settings->asset_ref)) {
                    append_issue(WorkingColorIssueSeverity::Warning,
                                 "node.lut1d_asset_unresolved",
                                 "Required working color 1D LUT asset could not be resolved",
                                 settings->asset_ref,
                                 node.id);
                }
            }
            break;
        }
        case WorkingColorNodeKind::Lut3D: {
            if (const auto* settings = std::get_if<WorkingColorLut3DSettings>(&node.settings);
                settings != nullptr) {
                if (settings->asset_ref.empty() && !settings->bypass_if_missing) {
                    append_issue(WorkingColorIssueSeverity::Warning,
                                 "node.lut3d_missing_asset",
                                 "Required working color 3D LUT asset is not set",
                                 node.name,
                                 node.id);
                } else if (!settings->asset_ref.empty() &&
                           !settings->bypass_if_missing &&
                           assets.resolve_lut3d &&
                           !assets.resolve_lut3d(settings->asset_ref)) {
                    append_issue(WorkingColorIssueSeverity::Warning,
                                 "node.lut3d_asset_unresolved",
                                 "Required working color 3D LUT asset could not be resolved",
                                 settings->asset_ref,
                                 node.id);
                }
            }
            break;
        }
        case WorkingColorNodeKind::Bridge: {
            if (const auto* settings = std::get_if<WorkingColorBridgeSettings>(&node.settings);
                settings != nullptr &&
                settings->target_route.empty()) {
                append_issue(WorkingColorIssueSeverity::Warning,
                             "node.bridge_missing_target",
                             "Working color bridge node has no target route",
                             node.name,
                             node.id);
            }
            break;
        }
        default:
            break;
        }
    }

    if (input_node == nullptr || output_node == nullptr ||
        !enabled_nodes.contains(graph.input_node) ||
        !enabled_nodes.contains(graph.output_node)) {
        return report;
    }

    WorkingColorNodeIdSet reachable_from_input;
    traverse_adjacency(forward, graph.input_node, &reachable_from_input);
    WorkingColorNodeIdSet reaches_output;
    traverse_adjacency(reverse, graph.output_node, &reaches_output);

    if (!reachable_from_input.contains(graph.output_node)) {
        append_issue(WorkingColorIssueSeverity::Error,
                     "graph.output_unreachable",
                     "Working color graph output is not reachable from the input");
    }

    for (const auto& node : graph.nodes) {
        if (!node.enabled || node.id == graph.input_node || node.id == graph.output_node) {
            continue;
        }
        const bool reached_from_input = reachable_from_input.contains(node.id);
        const bool reaches_graph_output = reaches_output.contains(node.id);
        if (!reached_from_input) {
            append_issue(WorkingColorIssueSeverity::Warning,
                         "node.unreachable_from_input",
                         "Enabled working color node is not reachable from the input",
                         node.name,
                         node.id);
        } else if (!reaches_graph_output) {
            append_issue(WorkingColorIssueSeverity::Warning,
                         "node.unreachable_to_output",
                         "Enabled working color node does not feed the output",
                         node.name,
                         node.id);
        }
    }

    WorkingColorNodeIdSet active_nodes;
    for (const auto& node : graph.nodes) {
        if (node.enabled &&
            reachable_from_input.contains(node.id) &&
            reaches_output.contains(node.id)) {
            active_nodes.insert(node.id);
        }
    }

    std::unordered_map<WorkingColorNodeId,
                       i32,
                       TypedIdHash<WorkingColorNodeIdTag>> indegree;
    for (const auto& id : active_nodes) {
        indegree.emplace(id, 0);
    }
    for (const auto& [from, outputs] : forward) {
        if (!active_nodes.contains(from)) {
            continue;
        }
        for (const auto& to : outputs) {
            if (active_nodes.contains(to)) {
                ++indegree[to];
            }
        }
    }

    std::vector<WorkingColorNodeId> ready;
    for (const auto& id : sort_nodes_for_linearization(graph)) {
        if (active_nodes.contains(id) && indegree[id] == 0) {
            ready.push_back(id);
        }
    }

    for (size_t index = 0; index < ready.size(); ++index) {
        const auto id = ready[index];
        report.active_order.push_back(id);
        const auto forward_it = forward.find(id);
        if (forward_it == forward.end()) {
            continue;
        }
        for (const auto& to : forward_it->second) {
            if (!active_nodes.contains(to)) {
                continue;
            }
            auto indegree_it = indegree.find(to);
            if (indegree_it == indegree.end()) {
                continue;
            }
            --indegree_it->second;
            if (indegree_it->second == 0) {
                ready.push_back(to);
            }
        }
    }

    if (report.active_order.size() != active_nodes.size()) {
        append_issue(WorkingColorIssueSeverity::Error,
                     "graph.cycle_detected",
                     "Working color graph contains a cycle in its active path");
        report.active_order.clear();
    }

    return report;
}

WorkingColorLayoutDiagnostics diagnose_working_color_layout(const WorkingColorGraph& graph) {
    WorkingColorLayoutDiagnostics diagnostics;
    diagnostics.node_count = static_cast<i32>(graph.nodes.size());

    std::unordered_map<std::string, i32> grid_occupancy;
    for (const auto& node : graph.nodes) {
        if (placement_has_manual_layout(node.placement)) {
            ++diagnostics.explicitly_positioned_nodes;
        }
        if (is_default_placement(node.placement) ||
            !placement_is_structurally_valid(node.placement)) {
            ++diagnostics.auto_layout_candidates;
        }
        if (placement_is_undersized(node.placement)) {
            ++diagnostics.undersized_nodes;
        }
        if (placement_is_structurally_valid(node.placement)) {
            const std::string slot_key =
                std::to_string(node.placement.column) + ":" + std::to_string(node.placement.row);
            ++grid_occupancy[slot_key];
        }
    }

    for (const auto& [slot_key, count] : grid_occupancy) {
        (void)slot_key;
        if (count > 1) {
            diagnostics.duplicate_grid_slots += count - 1;
        }
    }

    for (size_t i = 0; i < graph.nodes.size(); ++i) {
        for (size_t j = i + 1; j < graph.nodes.size(); ++j) {
            if (placements_overlap(graph.nodes[i].placement, graph.nodes[j].placement)) {
                ++diagnostics.overlapping_node_pairs;
            }
        }
    }

    for (const auto& edge : graph.edges) {
        if (!edge.enabled) {
            continue;
        }
        const auto* from = find_working_color_node(graph, edge.from);
        const auto* to = find_working_color_node(graph, edge.to);
        if (from == nullptr || to == nullptr) {
            continue;
        }
        if (!edge_flows_forward(from->placement, to->placement)) {
            ++diagnostics.backflow_edges;
        }
    }

    diagnostics.requires_reflow =
        diagnostics.auto_layout_candidates > 0 ||
        diagnostics.duplicate_grid_slots > 0 ||
        diagnostics.overlapping_node_pairs > 0 ||
        diagnostics.backflow_edges > 0 ||
        diagnostics.undersized_nodes > 0;
    return diagnostics;
}

void assign_working_color_layout(
    WorkingColorGraph& graph,
    const WorkingColorLayoutConfig& config) {
    if (graph.nodes.empty()) {
        return;
    }

    WorkingColorNodeIdMutableMap nodes_by_id;
    for (auto& node : graph.nodes) {
        nodes_by_id[node.id] = &node;
    }

    std::vector<WorkingColorNodeId> ordered = validate_working_color_graph(graph).active_order;
    if (ordered.empty()) {
        ordered = sort_nodes_for_linearization(graph);
    }

    WorkingColorNodeIdSet placed;
    auto apply_placement = [&](WorkingColorNodeId id, i32 column, i32 row, i32 sort_key) {
        const auto it = nodes_by_id.find(id);
        if (it == nodes_by_id.end() || it->second == nullptr) {
            return;
        }
        auto& placement = it->second->placement;
        placement.column = std::max(0, column);
        placement.row = std::max(0, row);
        placement.sort_key = sort_key;
        placement.width = config.node_width;
        placement.height = config.node_height;
        placement.x = config.origin_x + static_cast<f32>(placement.column) * config.column_gap;
        placement.y = config.origin_y + static_cast<f32>(placement.row) * config.row_gap;
        placement.mode = WorkingColorNodePlacementMode::Auto;
        placement.mode_explicit = true;
        placed.insert(id);
    };

    for (size_t i = 0; i < ordered.size(); ++i) {
        apply_placement(ordered[i], static_cast<i32>(i), 0, static_cast<i32>(i));
    }

    const i32 parking_span = std::max<i32>(1, static_cast<i32>(ordered.size()));
    i32 parking_index = 0;
    for (const auto& id : sort_nodes_for_linearization(graph)) {
        if (placed.contains(id)) {
            continue;
        }
        const i32 row = 1 + parking_index / parking_span;
        const i32 column = parking_index % parking_span;
        apply_placement(
            id,
            column,
            row,
            static_cast<i32>(ordered.size()) + parking_index);
        ++parking_index;
    }
}

WorkingColorSanitizeResult sanitize_working_color_graph(const WorkingColorGraph& graph) {
    WorkingColorSanitizeResult result;
    result.graph = graph;

    auto append_repair = [&](WorkingColorIssueSeverity severity,
                             std::string code,
                             std::string message,
                             std::string context = {},
                             std::optional<WorkingColorNodeId> node_id = std::nullopt) {
        WorkingColorIssue issue;
        issue.severity = severity;
        issue.code = std::move(code);
        issue.message = std::move(message);
        issue.context = std::move(context);
        issue.node_id = node_id;
        result.repairs.push_back(std::move(issue));
    };

    if (result.graph.nodes.empty()) {
        result.graph = make_default_working_color_graph();
        append_repair(WorkingColorIssueSeverity::Warning,
                      "graph.reset_default",
                      "Recovered empty working color graph with the default pipeline");
        return result;
    }

    WorkingColorNodeIdSet seen_ids;
    for (auto& node : result.graph.nodes) {
        if (node.id.is_nil() || seen_ids.contains(node.id)) {
            const auto previous_id = node.id;
            node.id = WorkingColorNodeId::generate();
            append_repair(WorkingColorIssueSeverity::Warning,
                          "node.regenerated_id",
                          "Regenerated a duplicate or nil working color node id",
                          previous_id.to_string(),
                          node.id);
        }
        seen_ids.insert(node.id);

        if (node.name.empty()) {
            node.name = default_node_name(node.kind);
        }
        node.mix = std::clamp(node.mix, 0.0f, 1.0f);

        if (!settings_match_kind(node.kind, node.settings)) {
            node.settings = default_settings_for_kind(node.kind);
            append_repair(WorkingColorIssueSeverity::Warning,
                          "node.reset_settings",
                          "Reset working color node settings to match the node kind",
                          node.name,
                          node.id);
        }

        if (auto* settings = std::get_if<WorkingColorLut1DSettings>(&node.settings);
            settings != nullptr &&
            settings->asset_ref.empty() &&
            !settings->bypass_if_missing) {
            settings->bypass_if_missing = true;
            append_repair(WorkingColorIssueSeverity::Warning,
                          "node.lut1d_bypass_enabled",
                          "Enabled bypass for a 1D LUT node with no asset reference",
                          node.name,
                          node.id);
        }

        if (auto* settings = std::get_if<WorkingColorLut3DSettings>(&node.settings);
            settings != nullptr &&
            settings->asset_ref.empty() &&
            !settings->bypass_if_missing) {
            settings->bypass_if_missing = true;
            append_repair(WorkingColorIssueSeverity::Warning,
                          "node.lut3d_bypass_enabled",
                          "Enabled bypass for a 3D LUT node with no asset reference",
                          node.name,
                          node.id);
        }

        if (auto* settings = std::get_if<WorkingColorBridgeSettings>(&node.settings);
            settings != nullptr) {
            if (settings->bridge_key.empty()) {
                settings->bridge_key = "working_color.bridge";
                append_repair(WorkingColorIssueSeverity::Warning,
                              "node.bridge_key_defaulted",
                              "Assigned a default bridge key to the bridge node",
                              node.name,
                              node.id);
            }
            if (settings->source_route.empty()) {
                settings->source_route = "core.color.working";
            }
        }
    }

    auto find_first_node_of_kind = [&](WorkingColorNodeKind kind) -> WorkingColorNode* {
        for (auto& node : result.graph.nodes) {
            if (node.kind == kind) {
                return &node;
            }
        }
        return nullptr;
    };

    auto ensure_endpoint = [&](WorkingColorNodeKind kind,
                               WorkingColorNodeId* endpoint_id,
                               std::string_view label) {
        auto* endpoint = find_working_color_node(result.graph, *endpoint_id);
        if (endpoint != nullptr && endpoint->kind == kind) {
            return;
        }

        if (auto* existing = find_first_node_of_kind(kind); existing != nullptr) {
            *endpoint_id = existing->id;
            append_repair(WorkingColorIssueSeverity::Warning,
                          kind == WorkingColorNodeKind::InputEndpoint
                              ? "graph.rebound_input"
                              : "graph.rebound_output",
                          std::string("Rebound working color ") + std::string(label) +
                              " endpoint to an existing node",
                          existing->name,
                          existing->id);
            return;
        }

        WorkingColorNode endpoint_node;
        endpoint_node.kind = kind;
        endpoint_node.name = default_node_name(kind);
        endpoint_node.settings = default_settings_for_kind(kind);
        if (auto* settings = std::get_if<WorkingColorEndpointSettings>(&endpoint_node.settings)) {
            settings->label = endpoint_node.name;
        }
        const auto id = endpoint_node.id;
        if (kind == WorkingColorNodeKind::InputEndpoint) {
            result.graph.nodes.insert(result.graph.nodes.begin(), std::move(endpoint_node));
        } else {
            result.graph.nodes.push_back(std::move(endpoint_node));
        }
        *endpoint_id = id;
        append_repair(WorkingColorIssueSeverity::Warning,
                      kind == WorkingColorNodeKind::InputEndpoint
                          ? "graph.created_input"
                          : "graph.created_output",
                      std::string("Created a missing working color ") + std::string(label) +
                          " endpoint");
    };

    ensure_endpoint(WorkingColorNodeKind::InputEndpoint, &result.graph.input_node, "input");
    ensure_endpoint(WorkingColorNodeKind::OutputEndpoint, &result.graph.output_node, "output");

    if (result.graph.input_node == result.graph.output_node) {
        WorkingColorNode output_node;
        output_node.kind = WorkingColorNodeKind::OutputEndpoint;
        output_node.name = "Output";
        output_node.settings = default_settings_for_kind(WorkingColorNodeKind::OutputEndpoint);
        if (auto* settings = std::get_if<WorkingColorEndpointSettings>(&output_node.settings)) {
            settings->label = output_node.name;
        }
        result.graph.output_node = output_node.id;
        result.graph.nodes.push_back(std::move(output_node));
        append_repair(WorkingColorIssueSeverity::Warning,
                      "graph.split_endpoints",
                      "Created a dedicated output endpoint to separate a collapsed endpoint id");
    }

    if (auto* input = find_working_color_node(result.graph, result.graph.input_node);
        input != nullptr && !input->enabled) {
        input->enabled = true;
        append_repair(WorkingColorIssueSeverity::Warning,
                      "graph.enabled_input",
                      "Re-enabled the working color input endpoint",
                      input->name,
                      input->id);
    }
    if (auto* output = find_working_color_node(result.graph, result.graph.output_node);
        output != nullptr && !output->enabled) {
        output->enabled = true;
        append_repair(WorkingColorIssueSeverity::Warning,
                      "graph.enabled_output",
                      "Re-enabled the working color output endpoint",
                      output->name,
                      output->id);
    }

    WorkingColorNodeIdSet valid_node_ids;
    for (const auto& node : result.graph.nodes) {
        valid_node_ids.insert(node.id);
    }

    std::vector<WorkingColorEdge> cleaned_edges;
    std::unordered_set<std::string> seen_edges;
    cleaned_edges.reserve(result.graph.edges.size());
    for (const auto& edge : result.graph.edges) {
        if (!valid_node_ids.contains(edge.from) || !valid_node_ids.contains(edge.to)) {
            append_repair(WorkingColorIssueSeverity::Warning,
                          "edge.removed_missing_node",
                          "Removed a working color edge that referenced a missing node");
            continue;
        }
        if (edge.from == edge.to) {
            append_repair(WorkingColorIssueSeverity::Warning,
                          "edge.removed_self_loop",
                          "Removed a self-loop working color edge",
                          edge.from.to_string(),
                          edge.from);
            continue;
        }

        const std::string edge_key = edge.from.to_string() + "->" + edge.to.to_string();
        if (!seen_edges.insert(edge_key).second) {
            append_repair(WorkingColorIssueSeverity::Warning,
                          "edge.removed_duplicate",
                          "Removed a duplicate working color edge",
                          edge_key);
            continue;
        }
        cleaned_edges.push_back(edge);
    }
    result.graph.edges = std::move(cleaned_edges);

    const i32 implicit_placement_mode_count =
        count_implicit_working_color_placement_modes(result.graph);
    if (implicit_placement_mode_count > 0) {
        normalize_working_color_graph_placement_modes(result.graph);
        append_placement_mode_formalization_repair(
            result.repairs,
            implicit_placement_mode_count);
    }

    normalize_working_color_graph_reference_semantics(result.graph);

    auto validation = validate_working_color_graph(result.graph);
    if (validation.has_errors()) {
        std::vector<WorkingColorNodeId> ordered_middle_nodes;
        for (const auto& id : sort_nodes_for_linearization(result.graph)) {
            if (id == result.graph.input_node || id == result.graph.output_node) {
                continue;
            }
            const auto* node = find_working_color_node(result.graph, id);
            if (node != nullptr && node->enabled) {
                ordered_middle_nodes.push_back(id);
            }
        }

        std::vector<WorkingColorEdge> linear_edges;
        linear_edges.reserve(ordered_middle_nodes.size() + 1);
        WorkingColorNodeId previous = result.graph.input_node;
        for (const auto& node_id : ordered_middle_nodes) {
            linear_edges.push_back({previous, node_id, true});
            previous = node_id;
        }
        linear_edges.push_back({previous, result.graph.output_node, true});
        result.graph.edges = std::move(linear_edges);

        append_repair(WorkingColorIssueSeverity::Warning,
                      "graph.rewired_linear_chain",
                      "Rewired the working color graph into a single active linear chain");
    }

    const auto layout = diagnose_working_color_layout(result.graph);
    if (layout.requires_reflow || !graph_has_explicit_layout(result.graph)) {
        assign_working_color_layout(result.graph);
        append_repair(WorkingColorIssueSeverity::Warning,
                      "layout.reflowed",
                      "Reflowed the working color node layout into the canonical grid");
    }

    if (validate_working_color_graph(result.graph).has_errors()) {
        result.graph = make_default_working_color_graph();
        append_repair(WorkingColorIssueSeverity::Warning,
                      "graph.reset_default",
                      "Reset the working color graph to the default pipeline after unrecoverable errors");
    }

    return result;
}

std::string normalize_working_color_core_route(std::string_view route) {
    if (route.empty()) {
        return {};
    }
    if (route == "project" || route == "core.project") {
        return "core.project";
    }
    if (route == "timeline" || route == "core.timeline") {
        return "core.timeline";
    }
    if (route == "history" || route == "core.history") {
        return "core.history";
    }
    if (route == "delivery" || route == "core.delivery") {
        return "core.delivery";
    }
    if (route == "color.working" ||
        route == "working_color" ||
        route == "hola.color.working" ||
        route == "core.color.working") {
        return "core.color.working";
    }
    return std::string(route);
}

std::vector<std::string> working_color_bridge_capability_names(
    WorkingColorBridgeCapabilities capabilities) {
    struct Entry {
        std::string_view name;
        WorkingColorBridgeCapability capability;
    };
    constexpr Entry kEntries[] = {
        {"observe_project", WorkingColorBridgeCapability::ObserveProject},
        {"observe_timeline", WorkingColorBridgeCapability::ObserveTimeline},
        {"append_history", WorkingColorBridgeCapability::AppendHistory},
        {"delivery_submit", WorkingColorBridgeCapability::DeliverySubmit},
        {"delivery_review", WorkingColorBridgeCapability::DeliveryReview},
        {"diagnostics_publish", WorkingColorBridgeCapability::DiagnosticsPublish},
        {"diagnostics_recover", WorkingColorBridgeCapability::DiagnosticsRecover},
        {"batch_render", WorkingColorBridgeCapability::BatchRender},
        {"audit_mirror", WorkingColorBridgeCapability::AuditMirror},
    };

    std::vector<std::string> names;
    for (const auto& entry : kEntries) {
        if (working_color_bridge_has_capability(capabilities, entry.capability)) {
            names.emplace_back(entry.name);
        }
    }
    return names;
}

WorkingColorBridgeCapabilities default_working_color_bridge_capabilities(
    std::string_view target_route,
    std::string_view bridge_key,
    std::string_view payload) {
    WorkingColorBridgeCapabilities capabilities =
        static_cast<WorkingColorBridgeCapabilities>(WorkingColorBridgeCapability::AuditMirror);

    const std::string normalized_target = normalize_working_color_core_route(target_route);
    if (normalized_target == "core.project") {
        capabilities = capabilities | WorkingColorBridgeCapability::ObserveProject;
    } else if (normalized_target == "core.timeline") {
        capabilities = capabilities | WorkingColorBridgeCapability::ObserveTimeline;
    } else if (normalized_target == "core.history") {
        capabilities = capabilities | WorkingColorBridgeCapability::AppendHistory;
    } else if (normalized_target == "core.delivery") {
        capabilities = capabilities | WorkingColorBridgeCapability::DeliverySubmit;
        capabilities = capabilities | WorkingColorBridgeCapability::DeliveryReview;
        capabilities = capabilities | WorkingColorBridgeCapability::BatchRender;
    }

    if (contains_token_ci(bridge_key, "diagnostic") || contains_token_ci(payload, "diagnostic")) {
        capabilities = capabilities | WorkingColorBridgeCapability::DiagnosticsPublish;
    }
    if (contains_token_ci(bridge_key, "recover") || contains_token_ci(payload, "recover")) {
        capabilities = capabilities | WorkingColorBridgeCapability::DiagnosticsRecover;
    }
    if (contains_token_ci(bridge_key, "batch") ||
        contains_token_ci(bridge_key, "render") ||
        contains_token_ci(payload, "batch")) {
        capabilities = capabilities | WorkingColorBridgeCapability::BatchRender;
    }
    return capabilities;
}

Status validate_working_color_bridge_contract(const WorkingColorBridgeContract& contract) {
    if (contract.bridge_key.empty()) {
        return Status::invalid_argument(
            "Working color bridge contract requires bridge_key",
            kWorkingColorDomain);
    }
    if (contract.contract_version.major == 0 &&
        contract.contract_version.minor == 0 &&
        contract.contract_version.patch == 0) {
        return Status::invalid_argument(
            "Working color bridge contract version cannot be 0.0.0",
            kWorkingColorDomain);
    }

    const std::string normalized_source = normalize_working_color_core_route(contract.source_route);
    const std::string normalized_target = normalize_working_color_core_route(contract.target_route);
    const bool source_supported =
        normalized_source == "core.color.working" ||
        normalized_source == "core.project" ||
        normalized_source == "core.timeline" ||
        normalized_source == "core.history" ||
        normalized_source == "core.delivery";
    const bool target_supported =
        normalized_target == "core.project" ||
        normalized_target == "core.timeline" ||
        normalized_target == "core.history" ||
        normalized_target == "core.delivery";

    if (!source_supported) {
        return Status::invalid_argument(
            "Working color bridge source route must use a supported core route",
            kWorkingColorDomain);
    }
    if (!target_supported) {
        return Status::invalid_argument(
            "Working color bridge target route must use a supported core route",
            kWorkingColorDomain);
    }
    if (contract.audit_required &&
        !working_color_bridge_has_capability(contract.capabilities,
                                             WorkingColorBridgeCapability::AuditMirror)) {
        return Status::invalid_argument(
            "Audit-required working color bridge contracts must include audit_mirror capability",
            kWorkingColorDomain);
    }
    if (contract.background_dispatch &&
        !working_color_bridge_has_capability(contract.capabilities,
                                             WorkingColorBridgeCapability::BatchRender)) {
        return Status::invalid_argument(
            "Background-dispatch working color bridge contracts must include batch_render capability",
            kWorkingColorDomain);
    }
    if (contract.non_destructive &&
        !contract.recoverable &&
        (working_color_bridge_has_capability(contract.capabilities,
                                             WorkingColorBridgeCapability::AppendHistory) ||
         working_color_bridge_has_capability(contract.capabilities,
                                             WorkingColorBridgeCapability::DeliverySubmit) ||
         working_color_bridge_has_capability(contract.capabilities,
                                             WorkingColorBridgeCapability::DiagnosticsRecover))) {
        return Status::invalid_argument(
            "Non-destructive working color bridge contracts that mutate downstream state must be recoverable",
            kWorkingColorDomain);
    }
    return {};
}

WorkingColorBridgeContract build_working_color_bridge_contract(
    const WorkingColorBridgeRecord& bridge) {
    WorkingColorBridgeContract contract;
    contract.bridge_key = bridge.bridge_key.empty()
        ? "working_color.bridge"
        : bridge.bridge_key;
    contract.contract_key = contract.bridge_key;
    contract.display_name = contract.bridge_key;
    contract.source_route = normalize_working_color_core_route(bridge.source_route);
    if (contract.source_route.empty()) {
        contract.source_route = "core.color.working";
    }
    contract.target_route = normalize_working_color_core_route(bridge.target_route);
    contract.target_module = module_for_core_route(contract.target_route);
    contract.capabilities = default_working_color_bridge_capabilities(
        contract.target_route,
        contract.bridge_key,
        bridge.payload);
    contract.background_dispatch = working_color_bridge_has_capability(
        contract.capabilities,
        WorkingColorBridgeCapability::BatchRender);
    contract.tags = working_color_bridge_capability_names(contract.capabilities);
    if (contains_token_ci(bridge.payload, "\"diagnostic\"") ||
        contains_token_ci(bridge.payload, "\"recovery\"")) {
        contract.metadata_keys.push_back("payload.intent");
    }
    return contract;
}

WorkingColorPipelineDocument::WorkingColorPipelineDocument(std::string name)
    : name_(name.empty() ? "Working Color Pipeline" : std::move(name)) {
    node::register_object_model_types();
    register_working_color_pipeline_types();
    governance_rules_.schema_version = schema_version_;

    WorkingColorVersion version;
    version.name = "Main";
    version.graph = make_default_working_color_graph();
    version.state = WorkingColorVersionState::Draft;
    version.created_at_us = now_us();
    version.updated_at_us = version.created_at_us;
    version.summary = "Initial working color pipeline";
    version.fingerprint = compute_graph_fingerprint(version.graph);
    refresh_boundary(version, id_.raw(), schema_version_, "initial");

    active_version_id_ = version.id;
    versions_.push_back(version);

    append_audit(
        version.id,
        WorkingColorAuditAction::DocumentCreated,
        "system",
        "Created working color pipeline document",
        version.fingerprint);
    append_audit(
        version.id,
        WorkingColorAuditAction::VersionCreated,
        "system",
        "Created initial working color version",
        version.fingerprint);
}

SemanticVersion WorkingColorPipelineDocument::document_schema_version() {
    return kWorkingColorDocumentSchemaVersion;
}

Result<void> WorkingColorPipelineDocument::bind_lifecycle_route(
    node::ObjectLifecycleRoute route,
    std::string actor,
    std::string summary) {
    if (route.is_bound()) {
        HOLA_TRY(route.validate());
    }

    lifecycle_route_ = std::move(route);
    const auto* version = active_version();
    if (version != nullptr) {
        append_audit(
            version->id,
            WorkingColorAuditAction::LifecycleRouteUpdated,
            std::move(actor),
            summary.empty()
                ? "Updated working color lifecycle route"
                : std::move(summary),
            version->fingerprint);
    }
    return {};
}

Result<void> WorkingColorPipelineDocument::update_governance_rules(
    WorkingColorGovernanceRules rules,
    std::string actor,
    std::string summary) {
    rules.schema_version = schema_version_;
    governance_rules_ = std::move(rules);

    const auto* version = active_version();
    if (version != nullptr) {
        append_audit(
            version->id,
            WorkingColorAuditAction::GovernanceRulesUpdated,
            std::move(actor),
            summary.empty()
                ? "Updated working color governance rules"
                : std::move(summary),
            version->fingerprint);
    }
    return {};
}

node::ObjectRef WorkingColorPipelineDocument::to_ref() const {
    node::ObjectRef ref;
    ref.kind = node::ObjectKind::NodeGraphDocument;
    ref.object_id = id_.raw();
    ref.type_name = "hola.color.WorkingColorPipelineDocument";
    ref.interface_name = "hola.color.working_color_pipeline";
    return ref;
}

Result<node::ObjectRef> WorkingColorPipelineDocument::version_ref(
    WorkingColorVersionId id) const {
    const auto* version = find_version(id);
    if (version == nullptr) {
        return Status::not_found(
            "Working color version not found",
            kWorkingColorDomain);
    }

    auto ref = to_ref();
    ref.version_id = version->boundary.version_id;
    ref.type_name = "hola.color.WorkingColorVersion";
    return ref;
}

Result<node::ObjectRef> WorkingColorPipelineDocument::active_version_ref() const {
    const auto* version = active_version();
    if (version == nullptr) {
        return Status::not_found(
            "Working color document has no active version",
            kWorkingColorDomain);
    }
    return version_ref(version->id);
}

WorkingColorVersion* WorkingColorPipelineDocument::find_version(WorkingColorVersionId id) {
    auto it = std::find_if(
        versions_.begin(),
        versions_.end(),
        [id](const WorkingColorVersion& version) {
            return version.id == id;
        });
    return it != versions_.end() ? &(*it) : nullptr;
}

const WorkingColorVersion* WorkingColorPipelineDocument::find_version(WorkingColorVersionId id) const {
    auto it = std::find_if(
        versions_.begin(),
        versions_.end(),
        [id](const WorkingColorVersion& version) {
            return version.id == id;
        });
    return it != versions_.end() ? &(*it) : nullptr;
}

WorkingColorVersion* WorkingColorPipelineDocument::active_version() {
    auto* version = find_version(active_version_id_);
    if (version != nullptr) {
        return version;
    }
    return versions_.empty() ? nullptr : &versions_.front();
}

const WorkingColorVersion* WorkingColorPipelineDocument::active_version() const {
    auto* version = find_version(active_version_id_);
    if (version != nullptr) {
        return version;
    }
    return versions_.empty() ? nullptr : &versions_.front();
}

Result<WorkingColorVersionId> WorkingColorPipelineDocument::create_version(
    std::string name,
    std::string actor,
    std::string summary) {
    WorkingColorVersion version;
    bool normalized_legacy_placement_modes = false;
    if (const auto* source = active_version(); source != nullptr) {
        version.graph = source->graph;
        normalized_legacy_placement_modes =
            count_implicit_working_color_placement_modes(version.graph) > 0;
        normalize_working_color_graph_placement_modes(version.graph);
        normalize_working_color_graph_reference_semantics(version.graph);
        ensure_layout_if_missing(version.graph);
        version.summary = summary.empty()
            ? "Forked from " + source->name
            : std::move(summary);
        version.boundary = source->boundary;
    } else {
        version.graph = make_default_working_color_graph();
        version.summary = summary.empty()
            ? "Created working color version"
            : std::move(summary);
    }

    version.name = name.empty()
        ? default_version_name(versions_.size())
        : std::move(name);
    version.state = WorkingColorVersionState::Draft;
    version.created_at_us = now_us();
    version.updated_at_us = version.created_at_us;
    if (normalized_legacy_placement_modes) {
        auto compiled = compile_working_color_graph(version.graph);
        version.fingerprint = compiled.ok()
            ? compiled.value().fingerprint
            : compute_graph_fingerprint(version.graph);
    } else {
        version.fingerprint = compute_graph_fingerprint(version.graph);
    }
    refresh_boundary(version, id_.raw(), schema_version_, version.name);

    const WorkingColorVersionId version_id = version.id;
    versions_.push_back(std::move(version));
    active_version_id_ = version_id;
    append_audit(
        version_id,
        WorkingColorAuditAction::VersionCreated,
        std::move(actor),
        versions_.back().summary,
        versions_.back().fingerprint);
    return version_id;
}

Result<void> WorkingColorPipelineDocument::replace_version_graph(
    WorkingColorVersionId version_id,
    WorkingColorGraph graph,
    std::string actor,
    std::string summary) {
    auto* version = find_version(version_id);
    if (version == nullptr) {
        return Status::not_found("Working color version not found", kWorkingColorDomain);
    }
    if (version->state != WorkingColorVersionState::Draft) {
        return Status::failed_precondition(
            "Only draft working color versions can be edited in place",
            kWorkingColorDomain);
    }

    normalize_working_color_graph_placement_modes(graph);
    normalize_working_color_graph_reference_semantics(graph);
    ensure_layout_if_missing(graph);
    const auto validation = validate_working_color_graph(graph);
    if (validation.has_errors()) {
        return Status::failed_precondition(
            "Working color graph is invalid: " + summarize_validation_errors(validation),
            kWorkingColorDomain);
    }

    const auto audit_classification =
        classify_graph_update_for_audit(version->graph, graph);
    version->graph = std::move(graph);
    version->updated_at_us = now_us();
    if (audit_classification.action == WorkingColorAuditAction::LayoutUpdated) {
        version->summary = summarize_layout_update(
            std::move(summary),
            audit_classification.layout_changed_nodes);
    } else {
        version->summary = summary.empty()
            ? "Updated working color graph"
            : std::move(summary);
    }
    version->fingerprint = compute_graph_fingerprint(version->graph);
    refresh_boundary(*version, id_.raw(), schema_version_, version->summary);
    append_audit(
        version->id,
        audit_classification.action,
        std::move(actor),
        version->summary,
        version->fingerprint);
    return {};
}

Result<void> WorkingColorPipelineDocument::set_active_version(
    WorkingColorVersionId version_id,
    std::string actor,
    std::string summary) {
    auto* version = find_version(version_id);
    if (version == nullptr) {
        return Status::not_found("Working color version not found", kWorkingColorDomain);
    }
    if (version->state == WorkingColorVersionState::Archived) {
        return Status::failed_precondition(
            "Archived working color versions cannot become active",
            kWorkingColorDomain);
    }

    active_version_id_ = version_id;
    append_audit(
        version_id,
        WorkingColorAuditAction::VersionActivated,
        std::move(actor),
        summary.empty() ? "Activated working color version" : std::move(summary),
        version->fingerprint);
    return {};
}

Result<void> WorkingColorPipelineDocument::approve_version(
    WorkingColorVersionId version_id,
    std::string actor,
    std::string summary) {
    auto* version = find_version(version_id);
    if (version == nullptr) {
        return Status::not_found("Working color version not found", kWorkingColorDomain);
    }
    if (version->state == WorkingColorVersionState::Approved) {
        return {};
    }
    if (version->state != WorkingColorVersionState::Draft) {
        return Status::failed_precondition(
            "Only draft working color versions can be approved",
            kWorkingColorDomain);
    }

    version->state = WorkingColorVersionState::Approved;
    version->updated_at_us = now_us();
    version->summary = summary.empty()
        ? "Approved working color version"
        : std::move(summary);
    refresh_boundary(*version, id_.raw(), schema_version_, version->summary);
    append_audit(
        version_id,
        WorkingColorAuditAction::VersionApproved,
        std::move(actor),
        version->summary,
        version->fingerprint);
    return {};
}

Result<void> WorkingColorPipelineDocument::publish_version(
    WorkingColorVersionId version_id,
    std::string actor,
    std::string summary) {
    auto* version = find_version(version_id);
    if (version == nullptr) {
        return Status::not_found("Working color version not found", kWorkingColorDomain);
    }
    if (version->state == WorkingColorVersionState::Published) {
        active_version_id_ = version_id;
        return {};
    }
    if (version->state != WorkingColorVersionState::Approved) {
        return Status::failed_precondition(
            "Working color version must be approved before publish",
            kWorkingColorDomain);
    }

    auto governance = governance_report(version_id);
    if (!governance.ok()) {
        return governance.error();
    }
    if (!governance.value().publish_ready) {
        std::ostringstream oss;
        oss << "Working color version is not publishable";
        if (!governance.value().compile_status.ok()) {
            oss << ": " << governance.value().compile_status.message();
        } else if (!governance.value().lifecycle_bound &&
                   governance_rules_.require_lifecycle_route) {
            oss << ": lifecycle route is not fully bound";
        } else if (!governance.value().layout_ready &&
                   governance_rules_.require_layout_stability_for_publish) {
            oss << ": node layout requires reflow";
        } else if (!governance.value().bridge_manifest_resolved &&
                   governance_rules_.require_resolved_bridges_for_publish) {
            oss << ": bridge routes are unresolved";
        }
        return Status::failed_precondition(oss.str(), kWorkingColorDomain);
    }

    version->state = WorkingColorVersionState::Published;
    version->updated_at_us = now_us();
    version->summary = summary.empty()
        ? "Published working color version"
        : std::move(summary);
    refresh_boundary(*version, id_.raw(), schema_version_, version->summary);
    active_version_id_ = version_id;
    append_audit(
        version_id,
        WorkingColorAuditAction::VersionPublished,
        std::move(actor),
        version->summary,
        version->fingerprint);
    return {};
}

Result<void> WorkingColorPipelineDocument::archive_version(
    WorkingColorVersionId version_id,
    std::string actor,
    std::string summary) {
    auto* version = find_version(version_id);
    if (version == nullptr) {
        return Status::not_found("Working color version not found", kWorkingColorDomain);
    }
    if (version->state == WorkingColorVersionState::Archived) {
        return {};
    }

    const auto has_alternative = std::any_of(
        versions_.begin(),
        versions_.end(),
        [version_id](const WorkingColorVersion& candidate) {
            return candidate.id != version_id &&
                   candidate.state != WorkingColorVersionState::Archived;
        });
    if (version_id == active_version_id_ && !has_alternative) {
        return Status::failed_precondition(
            "Cannot archive the last active working color version",
            kWorkingColorDomain);
    }

    version->state = WorkingColorVersionState::Archived;
    version->updated_at_us = now_us();
    version->summary = summary.empty()
        ? "Archived working color version"
        : std::move(summary);
    refresh_boundary(*version, id_.raw(), schema_version_, version->summary);

    if (version_id == active_version_id_) {
        const auto it = std::find_if(
            versions_.begin(),
            versions_.end(),
            [version_id](const WorkingColorVersion& candidate) {
                return candidate.id != version_id &&
                       candidate.state != WorkingColorVersionState::Archived;
            });
        if (it != versions_.end()) {
            active_version_id_ = it->id;
        }
    }

    append_audit(
        version_id,
        WorkingColorAuditAction::VersionArchived,
        std::move(actor),
        version->summary,
        version->fingerprint);
    return {};
}

Result<WorkingColorDiagnosticsSnapshot> WorkingColorPipelineDocument::diagnose_version(
    WorkingColorVersionId version_id,
    const WorkingColorAssetResolver& assets) const {
    auto* version = find_version(version_id);
    if (version == nullptr) {
        return Status::not_found("Working color version not found", kWorkingColorDomain);
    }

    WorkingColorDiagnosticsSnapshot snapshot;
    snapshot.version_id = version_id;
    snapshot.validation = validate_working_color_graph(version->graph, assets);
    snapshot.layout = diagnose_working_color_layout(version->graph);
    snapshot.fingerprint = version->fingerprint.empty()
        ? compute_graph_fingerprint(version->graph)
        : version->fingerprint;

    auto plan = compile_working_color_graph(version->graph);
    if (plan.ok()) {
        snapshot.compiled = true;
        if (snapshot.layout.requires_reflow) {
            auto recovery = plan_version_recovery(
                version_id,
                WorkingColorRecoveryReason::CompileFailure);
            if (recovery.ok()) {
                snapshot.recovered = true;
                snapshot.recovery_repairs = recovery.value().repairs;
            }
        }
        return snapshot;
    }

    snapshot.status = plan.error();
    auto recovery = plan_version_recovery(version_id, WorkingColorRecoveryReason::CompileFailure);
    if (recovery.ok()) {
        snapshot.recovered = true;
        snapshot.recovery_repairs = recovery.value().repairs;
    }
    return snapshot;
}

Result<WorkingColorDiagnosticsSnapshot> WorkingColorPipelineDocument::diagnose_version(
    WorkingColorVersionId version_id,
    const img::Image& probe_image,
    const WorkingColorAssetResolver& assets) const {
    auto* version = find_version(version_id);
    if (version == nullptr) {
        return Status::not_found("Working color version not found", kWorkingColorDomain);
    }

    WorkingColorDiagnosticsSnapshot snapshot;
    snapshot.version_id = version_id;
    snapshot.validation = validate_working_color_graph(version->graph, assets);
    snapshot.layout = diagnose_working_color_layout(version->graph);
    snapshot.fingerprint = version->fingerprint.empty()
        ? compute_graph_fingerprint(version->graph)
        : version->fingerprint;

    auto plan = compile_working_color_graph(version->graph);
    if (plan.ok()) {
        snapshot.compiled = true;
        auto stats = analyze_plan_output(plan.value(), probe_image, assets);
        if (stats.ok()) {
            snapshot.buffer_stats = stats.value();
        } else {
            snapshot.status = stats.error();
        }
        if (snapshot.layout.requires_reflow) {
            auto recovery = plan_version_recovery(
                version_id,
                WorkingColorRecoveryReason::RuntimeFailure);
            if (recovery.ok()) {
                snapshot.recovered = true;
                snapshot.recovery_repairs = recovery.value().repairs;
            }
        }
        return snapshot;
    }

    snapshot.status = plan.error();
    auto recovery = plan_version_recovery(version_id, WorkingColorRecoveryReason::RuntimeFailure);
    if (recovery.ok()) {
        snapshot.recovered = true;
        snapshot.recovery_repairs = recovery.value().repairs;
        auto recovered_plan = compile_working_color_graph(recovery.value().recovered_graph);
        if (recovered_plan.ok()) {
            auto stats = analyze_plan_output(recovered_plan.value(), probe_image, assets);
            if (stats.ok()) {
                snapshot.buffer_stats = stats.value();
            }
        }
    }
    return snapshot;
}

Result<std::shared_ptr<img::Image>> WorkingColorPipelineDocument::render_version(
    WorkingColorVersionId version_id,
    const img::Image& input,
    const WorkingColorAssetResolver& assets,
    CancelTokenPtr cancel) const {
    auto* version = find_version(version_id);
    if (version == nullptr) {
        return Status::not_found("Working color version not found", kWorkingColorDomain);
    }

    auto plan = compile_working_color_graph(version->graph);
    if (!plan.ok()) {
        return plan.error();
    }
    return render_plan_image(plan.value(), input, assets, cancel);
}

Result<::hola::GradingStack> WorkingColorPipelineDocument::build_legacy_grading_stack(
    WorkingColorVersionId version_id,
    const WorkingColorAssetResolver& assets) const {
    auto* version = find_version(version_id);
    if (version == nullptr) {
        return Status::not_found("Working color version not found", kWorkingColorDomain);
    }

    auto plan = compile_working_color_graph(version->graph);
    if (!plan.ok()) {
        return plan.error();
    }

    ::hola::GradingStack stack;
    for (const auto& step : plan.value().steps) {
        switch (step.kind) {
        case WorkingColorNodeKind::ColorTransform:
            HOLA_TRY(append_legacy_transform_ops(stack, step));
            break;
        case WorkingColorNodeKind::Grade:
            HOLA_TRY(append_legacy_grade_ops(stack, std::get<WorkingColorGradeSettings>(step.settings)));
            break;
        case WorkingColorNodeKind::Lut1D: {
            const auto settings = std::get<WorkingColorLut1DSettings>(step.settings);
            if (!assets.resolve_lut1d) {
                if (settings.bypass_if_missing) {
                    break;
                }
                return Status::failed_precondition("LUT 1D resolver missing", kWorkingColorDomain);
            }
            auto lut = assets.resolve_lut1d(settings.asset_ref);
            if (!lut) {
                if (settings.bypass_if_missing) {
                    break;
                }
                return Status::not_found("LUT 1D asset not found: " + settings.asset_ref, kWorkingColorDomain);
            }
            ::hola::GradeOp op;
            op.type = ::hola::GradeOp::Type::Lut1D;
            op.lut_1d = std::make_shared<Lut1D>(*lut);
            add_grade_op(stack, std::move(op));
            break;
        }
        case WorkingColorNodeKind::Lut3D: {
            const auto settings = std::get<WorkingColorLut3DSettings>(step.settings);
            if (!assets.resolve_lut3d) {
                if (settings.bypass_if_missing) {
                    break;
                }
                return Status::failed_precondition("LUT 3D resolver missing", kWorkingColorDomain);
            }
            auto lut = assets.resolve_lut3d(settings.asset_ref);
            if (!lut) {
                if (settings.bypass_if_missing) {
                    break;
                }
                return Status::not_found("LUT 3D asset not found: " + settings.asset_ref, kWorkingColorDomain);
            }
            ::hola::GradeOp op;
            op.type = ::hola::GradeOp::Type::Lut3D;
            op.lut_3d = std::make_shared<Lut3D>(*lut);
            add_grade_op(stack, std::move(op));
            break;
        }
        case WorkingColorNodeKind::ToneMap: {
            ::hola::GradeOp op;
            op.type = ::hola::GradeOp::Type::ToneMap;
            op.tonemap_params = std::get<ToneMapParams>(step.settings);
            add_grade_op(stack, std::move(op));
            break;
        }
        case WorkingColorNodeKind::DisplayTransform:
            HOLA_TRY(append_legacy_display_ops(stack, step, assets));
            break;
        case WorkingColorNodeKind::InputEndpoint:
        case WorkingColorNodeKind::OutputEndpoint:
        case WorkingColorNodeKind::Bridge:
            break;
        }
    }

    return stack;
}

Result<std::vector<WorkingColorBridgeRecord>> WorkingColorPipelineDocument::describe_bridge_records(
    WorkingColorVersionId version_id) const {
    auto* version = find_version(version_id);
    if (version == nullptr) {
        return Status::not_found("Working color version not found", kWorkingColorDomain);
    }

    auto plan = compile_working_color_graph(version->graph);
    if (!plan.ok()) {
        return plan.error();
    }
    return plan.value().bridges;
}

Result<WorkingColorBridgeManifest> WorkingColorPipelineDocument::build_bridge_manifest(
    WorkingColorVersionId version_id) const {
    auto* version = find_version(version_id);
    if (version == nullptr) {
        return Status::not_found("Working color version not found", kWorkingColorDomain);
    }

    auto plan = compile_working_color_graph(version->graph);
    if (!plan.ok()) {
        return plan.error();
    }

    WorkingColorBridgeManifest manifest;
    manifest.version_id = version_id;
    manifest.fully_resolved = true;
    for (const auto& bridge : plan.value().bridges) {
        WorkingColorBridgeBinding binding;
        binding.source_node = bridge.source_node;
        binding.bridge_key = bridge.bridge_key;
        binding.source_route = normalize_working_color_core_route(bridge.source_route);
        binding.target_route = normalize_working_color_core_route(bridge.target_route);
        binding.contract = build_working_color_bridge_contract(bridge);
        binding.payload = bridge.payload;
        binding.audit_required = binding.contract.audit_required;
        binding.recoverable = binding.contract.recoverable;

        const auto source_anchor = find_anchor_for_route(*this, lifecycle_route_, binding.source_route);
        const auto target_anchor = find_anchor_for_route(*this, lifecycle_route_, binding.target_route);
        if (source_anchor.has_value()) {
            binding.source_anchor = *source_anchor;
        }
        if (target_anchor.has_value()) {
            binding.target_anchor = *target_anchor;
        }
        binding.resolved = source_anchor.has_value() && target_anchor.has_value();
        binding.publish_blocking = !binding.resolved;
        binding.status = validate_working_color_bridge_contract(binding.contract);
        if (!binding.status.ok()) {
            manifest.contracts_valid = false;
            binding.publish_blocking = true;
        } else if (!binding.resolved) {
            binding.status = Status::failed_precondition(
                "Working color bridge routes could not be resolved against the lifecycle route",
                kWorkingColorDomain);
        }

        manifest.publish_blocking_count += binding.publish_blocking ? 1 : 0;
        manifest.audit_required_count += binding.audit_required ? 1 : 0;
        manifest.recoverable_count += binding.recoverable ? 1 : 0;
        manifest.fully_resolved = manifest.fully_resolved && binding.resolved;
        manifest.bindings.push_back(std::move(binding));
    }

    if (!manifest.bindings.empty() && !manifest.contracts_valid) {
        manifest.status = Status::failed_precondition(
            "One or more working color bridge contracts are invalid",
            kWorkingColorDomain);
    } else if (!manifest.fully_resolved && !manifest.bindings.empty()) {
        manifest.status = Status::failed_precondition(
            "One or more working color bridge routes could not be resolved",
            kWorkingColorDomain);
    }
    return manifest;
}

Result<WorkingColorGovernanceReport> WorkingColorPipelineDocument::governance_report(
    WorkingColorVersionId version_id) const {
    auto* version = find_version(version_id);
    if (version == nullptr) {
        return Status::not_found("Working color version not found", kWorkingColorDomain);
    }

    WorkingColorGovernanceReport report;
    report.version_id = version_id;
    report.validation = validate_working_color_graph(version->graph);
    report.layout = diagnose_working_color_layout(version->graph);
    report.layout_ready = !report.layout.requires_reflow;
    report.lifecycle_bound = lifecycle_route_.is_bound() && lifecycle_route_.validate().ok();
    report.compile_status = {};
    if (governance_rules_.require_compilable_version_for_publish) {
        auto plan = compile_working_color_graph(version->graph);
        if (!plan.ok()) {
            report.compile_status = plan.error();
        }
    }

    auto manifest = build_bridge_manifest(version_id);
    if (!manifest.ok()) {
        if (report.compile_status.ok()) {
            report.compile_status = manifest.error();
        }
    } else {
        report.bridge_manifest = manifest.value();
        report.bridge_manifest_resolved =
            manifest.value().fully_resolved && manifest.value().contracts_valid;
        report.bridge_contracts_valid = manifest.value().contracts_valid;
    }

    report.publish_ready =
        !report.validation.has_errors() &&
        (!governance_rules_.require_layout_stability_for_publish || report.layout_ready) &&
        (!governance_rules_.require_lifecycle_route || report.lifecycle_bound) &&
        (!governance_rules_.require_compilable_version_for_publish || report.compile_status.ok()) &&
        (!governance_rules_.require_resolved_bridges_for_publish ||
         report.bridge_manifest.bindings.empty() ||
         report.bridge_manifest_resolved);
    return report;
}

Result<WorkingColorRecoveryPlan> WorkingColorPipelineDocument::plan_version_recovery(
    WorkingColorVersionId version_id,
    WorkingColorRecoveryReason reason) const {
    auto* version = find_version(version_id);
    if (version == nullptr) {
        return Status::not_found("Working color version not found", kWorkingColorDomain);
    }

    WorkingColorGraph normalized_graph = version->graph;
    const i32 implicit_placement_mode_count =
        count_implicit_working_color_placement_modes(normalized_graph);
    if (implicit_placement_mode_count > 0) {
        normalize_working_color_graph_placement_modes(normalized_graph);
    }

    WorkingColorRecoveryPlan plan;
    plan.source_version_id = version_id;
    plan.reason = reason;
    plan.validation = validate_working_color_graph(normalized_graph);
    plan.original_layout = diagnose_working_color_layout(normalized_graph);

    const auto sanitized = sanitize_working_color_graph(normalized_graph);
    if (!plan.validation.has_errors() &&
        sanitized.repairs.empty() &&
        implicit_placement_mode_count == 0) {
        return Status::failed_precondition(
            "Working color version does not require recovery",
            kWorkingColorDomain);
    }

    const bool preserve_formalized_manual_layout =
        !plan.validation.has_errors() &&
        implicit_placement_mode_count > 0 &&
        std::all_of(
            sanitized.repairs.begin(),
            sanitized.repairs.end(),
            [](const WorkingColorIssue& repair) {
                return repair.code == "layout.reflowed";
            });
    if (preserve_formalized_manual_layout) {
        plan.recovered_graph = normalized_graph;
        plan.recovered_layout = diagnose_working_color_layout(plan.recovered_graph);
        plan.repairs = {
            make_placement_mode_formalization_repair(implicit_placement_mode_count)};
    } else {
        plan.recovered_graph = sanitized.graph;
        plan.recovered_layout = diagnose_working_color_layout(plan.recovered_graph);
        plan.repairs = sanitized.repairs;
        if (implicit_placement_mode_count > 0) {
            plan.repairs.insert(
                plan.repairs.begin(),
                make_placement_mode_formalization_repair(implicit_placement_mode_count));
        }
    }
    plan.fingerprint = compute_graph_fingerprint(plan.recovered_graph);
    plan.summary = plan.validation.has_errors()
        ? "Recovered invalid working color graph and layout"
        : "Normalized working color graph layout";
    return plan;
}

Result<void> WorkingColorPipelineDocument::record_audit_event(
    WorkingColorVersionId version_id,
    WorkingColorAuditAction action,
    std::string actor,
    std::string summary,
    std::string fingerprint) {
    if (find_version(version_id) == nullptr) {
        return Status::not_found("Working color version not found", kWorkingColorDomain);
    }
    append_audit(
        version_id,
        action,
        std::move(actor),
        std::move(summary),
        std::move(fingerprint));
    return {};
}

Result<WorkingColorRecoveryId> WorkingColorPipelineDocument::create_recovery_point(
    WorkingColorVersionId version_id,
    WorkingColorRecoveryReason reason,
    std::string actor,
    std::string summary) {
    auto* version = find_version(version_id);
    if (version == nullptr) {
        return Status::not_found("Working color version not found", kWorkingColorDomain);
    }

    WorkingColorVersion snapshot_version = *version;
    normalize_working_color_graph_placement_modes(snapshot_version.graph);
    ensure_layout_if_missing(snapshot_version.graph);

    auto snapshot_json = serialize_version_snapshot(snapshot_version);
    if (!snapshot_json.ok()) {
        return snapshot_json.error();
    }

    WorkingColorRecoveryPoint recovery;
    recovery.source_version_id = version_id;
    recovery.reason = reason;
    recovery.actor = normalize_actor(std::move(actor));
    recovery.summary = summary.empty()
        ? "Created working color recovery point"
        : std::move(summary);
    recovery.created_at_us = now_us();
    recovery.snapshot_json = std::move(snapshot_json.value());
    recovery.fingerprint = compute_graph_fingerprint(snapshot_version.graph);

    const auto recovery_id = recovery.id;
    recovery_points_.push_back(std::move(recovery));
    append_audit(
        version_id,
        WorkingColorAuditAction::RecoveryCreated,
        recovery_points_.back().actor,
        recovery_points_.back().summary,
        recovery_points_.back().fingerprint);
    return recovery_id;
}

Result<WorkingColorVersionId> WorkingColorPipelineDocument::restore_recovery_point(
    WorkingColorRecoveryId recovery_id,
    std::string actor,
    std::string summary) {
    auto it = std::find_if(
        recovery_points_.begin(),
        recovery_points_.end(),
        [recovery_id](const WorkingColorRecoveryPoint& point) {
            return point.id == recovery_id;
        });
    if (it == recovery_points_.end()) {
        return Status::not_found("Working color recovery point not found", kWorkingColorDomain);
    }

    auto restored = parse_version_snapshot(it->snapshot_json);
    if (!restored.ok()) {
        return restored.error();
    }

    WorkingColorVersion version = restored.value();
    const auto* source = find_version(it->source_version_id);
    version.id = WorkingColorVersionId::generate();
    version.name = source != nullptr
        ? recovery_version_name(*source, "Restore")
        : (version.name.empty() ? "Recovered Version" : version.name + " Restore");
    version.state = WorkingColorVersionState::Draft;
    version.created_at_us = now_us();
    version.updated_at_us = version.created_at_us;
    version.summary = summary.empty()
        ? "Restored working color version from recovery point"
        : std::move(summary);
    normalize_working_color_graph_placement_modes(version.graph);
    ensure_layout_if_missing(version.graph);
    version.fingerprint = compute_graph_fingerprint(version.graph);
    refresh_boundary(version, id_.raw(), schema_version_, version.summary);

    const auto version_id = version.id;
    versions_.push_back(std::move(version));
    active_version_id_ = version_id;
    append_audit(
        version_id,
        WorkingColorAuditAction::RecoveryRestored,
        std::move(actor),
        versions_.back().summary,
        versions_.back().fingerprint);
    return version_id;
}

Result<WorkingColorVersionId> WorkingColorPipelineDocument::apply_recovery_plan(
    const WorkingColorRecoveryPlan& plan,
    std::string actor,
    std::string summary) {
    auto* source = find_version(plan.source_version_id);
    if (source == nullptr) {
        return Status::not_found("Working color recovery source version not found", kWorkingColorDomain);
    }
    if (plan.recovered_graph.nodes.empty()) {
        return Status::failed_precondition(
            "Working color recovery plan does not contain a recovered graph",
            kWorkingColorDomain);
    }

    HOLA_TRY(create_recovery_point(
        plan.source_version_id,
        plan.reason,
        actor,
        "Automatic checkpoint before working color recovery"));

    WorkingColorVersion version;
    version.name = recovery_version_name(*source);
    version.graph = plan.recovered_graph;
    normalize_working_color_graph_placement_modes(version.graph);
    ensure_layout_if_missing(version.graph);
    version.state = WorkingColorVersionState::Draft;
    version.created_at_us = now_us();
    version.updated_at_us = version.created_at_us;
    version.summary = summary.empty() ? plan.summary : std::move(summary);
    version.fingerprint = compute_graph_fingerprint(version.graph);
    version.boundary = source->boundary;
    refresh_boundary(version, id_.raw(), schema_version_, version.summary);

    const auto version_id = version.id;
    versions_.push_back(std::move(version));
    active_version_id_ = version_id;
    append_audit(
        version_id,
        WorkingColorAuditAction::RecoveryRestored,
        std::move(actor),
        versions_.back().summary,
        versions_.back().fingerprint);
    return version_id;
}

Result<std::string> WorkingColorPipelineDocument::serialize_audit_log_json() const {
    JsonWriter writer;
    writer.begin_object();
    writer.write("schema_version", schema_version_.to_string());
    writer.write("document_id", id_.to_string());
    writer.write("active_version_id", active_version_id_.to_string());
    writer.write("audit_count", static_cast<i64>(audit_log_.size()));
    writer.key("audit_log");
    writer.begin_array();
    for (const auto& audit : audit_log_) {
        write_audit_entry(writer, audit);
    }
    writer.end_array();
    writer.end_object();
    return writer.to_string();
}

Result<std::string> WorkingColorPipelineDocument::serialize_recovery_log_json() const {
    JsonWriter writer;
    writer.begin_object();
    writer.write("schema_version", schema_version_.to_string());
    writer.write("document_id", id_.to_string());
    writer.write("active_version_id", active_version_id_.to_string());
    writer.write("recovery_point_count", static_cast<i64>(recovery_points_.size()));
    writer.key("recovery_points");
    writer.begin_array();
    for (const auto& recovery : recovery_points_) {
        write_recovery_point(writer, recovery);
    }
    writer.end_array();
    writer.end_object();
    return writer.to_string();
}

Result<std::string> WorkingColorPipelineDocument::serialize_json() const {
    JsonWriter writer;
    writer.begin_object();
    writer.write("schema_version", schema_version_.to_string());
    writer.write("document_id", id_.to_string());
    writer.write("name", name_);
    writer.write("active_version_id", active_version_id_.to_string());

    writer.key("lifecycle_route");
    write_lifecycle_route(writer, lifecycle_route_);

    writer.key("governance");
    write_governance_rules(writer, governance_rules_);

    writer.key("versions");
    writer.begin_array();
    for (const auto& version : versions_) {
        write_version(writer, version);
    }
    writer.end_array();

    writer.key("audit_log");
    writer.begin_array();
    for (const auto& audit : audit_log_) {
        write_audit_entry(writer, audit);
    }
    writer.end_array();

    writer.key("recovery_points");
    writer.begin_array();
    for (const auto& recovery : recovery_points_) {
        write_recovery_point(writer, recovery);
    }
    writer.end_array();

    writer.end_object();
    return writer.to_string();
}

Result<WorkingColorPipelineDocument> WorkingColorPipelineDocument::deserialize_json(
    std::string_view json) {
    JsonReader reader(json);
    if (reader.next() != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("working color document expected object", kWorkingColorDomain);
    }

    WorkingColorPipelineDocument document;
    document.versions_.clear();
    document.audit_log_.clear();
    document.recovery_points_.clear();
    document.active_version_id_ = {};
    document.lifecycle_route_ = {};
    document.governance_rules_ = {};

    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("working color document expected key", kWorkingColorDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "schema_version" && tok == JsonReader::Token::String) {
            auto parsed = parse_semantic_version(reader.string_value(), "document.schema_version");
            if (!parsed.ok()) return parsed.error();
            document.schema_version_ = parsed.value();
        } else if (key == "document_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id<WorkingColorDocumentId>(reader.string_value(), "document.id");
            if (!parsed.ok()) return parsed.error();
            document.id_ = parsed.value();
        } else if (key == "name" && tok == JsonReader::Token::String) {
            document.name_ = std::string(reader.string_value());
        } else if (key == "active_version_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id<WorkingColorVersionId>(reader.string_value(), "document.active_version_id");
            if (!parsed.ok()) return parsed.error();
            document.active_version_id_ = parsed.value();
        } else if (key == "lifecycle_route" && tok == JsonReader::Token::ObjectBegin) {
            auto route = read_lifecycle_route(reader);
            if (!route.ok()) return route.error();
            document.lifecycle_route_ = route.value();
        } else if (key == "governance" && tok == JsonReader::Token::ObjectBegin) {
            auto governance = read_governance_rules(reader);
            if (!governance.ok()) return governance.error();
            document.governance_rules_ = governance.value();
        } else if (key == "versions" && tok == JsonReader::Token::ArrayBegin) {
            while (true) {
                auto item_tok = reader.next();
                if (item_tok == JsonReader::Token::ArrayEnd) {
                    break;
                }
                if (item_tok != JsonReader::Token::ObjectBegin) {
                    return Status::parse_error("versions expected object", kWorkingColorDomain);
                }
                auto version = read_version(reader);
                if (!version.ok()) return version.error();
                document.versions_.push_back(std::move(version.value()));
            }
        } else if (key == "audit_log" && tok == JsonReader::Token::ArrayBegin) {
            while (true) {
                auto item_tok = reader.next();
                if (item_tok == JsonReader::Token::ArrayEnd) {
                    break;
                }
                if (item_tok != JsonReader::Token::ObjectBegin) {
                    return Status::parse_error("audit_log expected object", kWorkingColorDomain);
                }
                auto audit = read_audit_entry(reader);
                if (!audit.ok()) return audit.error();
                document.audit_log_.push_back(std::move(audit.value()));
            }
        } else if (key == "recovery_points" && tok == JsonReader::Token::ArrayBegin) {
            while (true) {
                auto item_tok = reader.next();
                if (item_tok == JsonReader::Token::ArrayEnd) {
                    break;
                }
                if (item_tok != JsonReader::Token::ObjectBegin) {
                    return Status::parse_error("recovery_points expected object", kWorkingColorDomain);
                }
                auto recovery = read_recovery_point(reader);
                if (!recovery.ok()) return recovery.error();
                document.recovery_points_.push_back(std::move(recovery.value()));
            }
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }

    if (reader.has_error()) {
        return Status::parse_error(reader.error_message(), kWorkingColorDomain);
    }

    if (document.name_.empty()) {
        document.name_ = "Working Color Pipeline";
    }
    if (document.governance_rules_.schema_version.major == 0 &&
        document.governance_rules_.schema_version.minor == 0 &&
        document.governance_rules_.schema_version.patch == 0) {
        document.governance_rules_.schema_version = kWorkingColorDocumentSchemaVersion;
    }

    if (document.versions_.empty()) {
        WorkingColorPipelineDocument fresh(document.name_);
        fresh.id_ = document.id_;
        fresh.schema_version_ = document.schema_version_;
        fresh.lifecycle_route_ = document.lifecycle_route_;
        fresh.governance_rules_ = document.governance_rules_;
        return fresh;
    }

    node::VersionBoundary previous_boundary;
    for (size_t i = 0; i < document.versions_.size(); ++i) {
        auto& version = document.versions_[i];
        ensure_layout_if_missing(version.graph);
        if (version.name.empty()) {
            version.name = default_version_name(i);
        }
        if (version.created_at_us == 0) {
            version.created_at_us = now_us();
        }
        if (version.updated_at_us == 0) {
            version.updated_at_us = version.created_at_us;
        }
        if (!version.boundary.is_valid()) {
            version.boundary = previous_boundary.is_valid()
                ? node::make_next_version(previous_boundary, version.name)
                : node::make_initial_version(version.name);
        }
        version.boundary.lineage_id = document.id_.raw();
        version.boundary.schema_version = document.schema_version_;
        version.boundary.locked = version_is_locked(version.state);
        version.fingerprint = compute_graph_fingerprint(version.graph);
        previous_boundary = version.boundary;
    }

    if (document.active_version_id_.is_nil() ||
        document.find_version(document.active_version_id_) == nullptr) {
        document.active_version_id_ = document.versions_.front().id;
    }

    return document;
}

void WorkingColorPipelineDocument::append_audit(
    WorkingColorVersionId version_id,
    WorkingColorAuditAction action,
    std::string actor,
    std::string summary,
    std::string fingerprint) {
    WorkingColorAuditEntry entry;
    entry.version_id = version_id;
    entry.action = action;
    entry.actor = normalize_actor(std::move(actor));
    entry.summary = std::move(summary);
    entry.timestamp_us = now_us();
    entry.fingerprint = std::move(fingerprint);
    audit_log_.push_back(std::move(entry));
}

Result<WorkingColorBatchReport> WorkingColorBatchProcessor::run(
    const WorkingColorPipelineDocument& document,
    WorkingColorVersionId version_id,
    const std::vector<WorkingColorBatchItem>& items,
    const WorkingColorAssetResolver& assets,
    CancelTokenPtr cancel) {
    progress_ = {};

    const auto* version = document.find_version(version_id);
    if (version == nullptr) {
        return Status::not_found("Working color version not found", kWorkingColorDomain);
    }

    auto plan = compile_working_color_graph(version->graph);
    if (!plan.ok()) {
        return plan.error();
    }

    WorkingColorBatchReport report;
    report.version_id = version_id;
    report.total_items = static_cast<i32>(items.size());
    progress_.total_items = report.total_items;

    bool cancelled = false;
    for (size_t i = 0; i < items.size(); ++i) {
        progress_.current_item = static_cast<i32>(i + 1);
        progress_.current_item_id = items[i].item_id;
        progress_.fraction = report.total_items > 0
            ? static_cast<f32>(i) / static_cast<f32>(report.total_items)
            : 1.0f;
        if (cancel) {
            cancel->report_progress(progress_.fraction);
        }

        if (cancel && cancel->is_cancelled()) {
            cancelled = true;
            for (size_t j = i; j < items.size(); ++j) {
                WorkingColorBatchItemResult item_result;
                item_result.item_id = items[j].item_id;
                item_result.status = Status::cancelled(
                    "Working color batch cancelled",
                    kWorkingColorDomain);
                report.items.push_back(std::move(item_result));
                ++report.failed;
            }
            break;
        }

        WorkingColorBatchItemResult item_result;
        item_result.item_id = items[i].item_id;
        if (!items[i].image) {
            item_result.status = Status::invalid_argument(
                "Working color batch item has no image",
                kWorkingColorDomain);
            report.items.push_back(std::move(item_result));
            ++report.failed;
            continue;
        }

        auto rendered = render_plan_image(plan.value(), *items[i].image, assets, cancel);
        if (!rendered.ok()) {
            item_result.status = rendered.error();
            report.items.push_back(std::move(item_result));
            ++report.failed;
            continue;
        }

        item_result.status = {};
        item_result.output = rendered.value();
        auto output32 = img::convert(*item_result.output, PixelFormat::RGBA32F);
        if (output32.ok()) {
            const auto* data = reinterpret_cast<const f32*>(output32.value()->data());
            item_result.output_stats = analyze_working_color_buffer(
                data,
                output32.value()->width() * output32.value()->height(),
                4);
        }
        report.items.push_back(std::move(item_result));
        ++report.succeeded;
    }

    progress_.fraction = cancelled || report.total_items == 0
        ? (report.total_items > 0
            ? static_cast<f32>(report.succeeded + report.failed) / static_cast<f32>(report.total_items)
            : 1.0f)
        : 1.0f;
    if (cancel) {
        cancel->report_progress(progress_.fraction);
    }

    if (cancelled) {
        report.status = Status::cancelled("Working color batch cancelled", kWorkingColorDomain);
    } else if (report.failed > 0) {
        report.status = Status::failed_precondition(
            "One or more working color batch items failed",
            kWorkingColorDomain);
    }

    return report;
}

WorkingColorTaskId WorkingColorBackgroundQueue::enqueue(
    std::string name,
    WorkingColorVersionId version_id,
    std::function<Result<void>(CancelTokenPtr)> fn) {
    PendingTask task;
    task.meta.name = name.empty() ? "working-color-task" : std::move(name);
    task.meta.version_id = version_id;
    task.meta.created_at_us = now_us();
    task.fn = std::move(fn);

    const auto task_id = task.meta.id;
    std::lock_guard<std::mutex> lock(mutex_);
    pending_.push_back(std::move(task));
    return task_id;
}

Result<void> WorkingColorBackgroundQueue::process_next(CancelTokenPtr cancel) {
    PendingTask task;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (pending_.empty()) {
            return Status::failed_precondition("No pending working color task", kWorkingColorDomain);
        }
        task = std::move(pending_.front());
        pending_.pop_front();
    }

    task.meta.state = WorkingColorBackgroundTaskState::Running;
    task.meta.started_at_us = now_us();

    if (cancel && cancel->is_cancelled()) {
        task.meta.state = WorkingColorBackgroundTaskState::Cancelled;
        task.meta.finished_at_us = now_us();
        task.meta.last_error = "Cancelled";
        task.meta.progress = cancel->progress();
        std::lock_guard<std::mutex> lock(mutex_);
        cancelled_.push_back(std::move(task.meta));
        return Status::cancelled("Working color task cancelled", kWorkingColorDomain);
    }

    auto result = task.fn(cancel);
    task.meta.finished_at_us = now_us();
    task.meta.progress = cancel ? cancel->progress() : task.meta.progress;

    if (result.ok()) {
        task.meta.state = WorkingColorBackgroundTaskState::Completed;
        task.meta.progress = 1.0f;
        std::lock_guard<std::mutex> lock(mutex_);
        completed_.push_back(std::move(task.meta));
        return {};
    }

    task.meta.last_error = result.error().message();
    if (result.error().code() == StatusCode::Cancelled) {
        task.meta.state = WorkingColorBackgroundTaskState::Cancelled;
        std::lock_guard<std::mutex> lock(mutex_);
        cancelled_.push_back(std::move(task.meta));
    } else {
        task.meta.state = WorkingColorBackgroundTaskState::Failed;
        std::lock_guard<std::mutex> lock(mutex_);
        failed_.push_back(std::move(task.meta));
    }
    return result.error();
}

Result<void> WorkingColorBackgroundQueue::process_all(CancelTokenPtr cancel) {
    while (true) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (pending_.empty()) {
                break;
            }
        }
        if (cancel && cancel->is_cancelled()) {
            return Status::cancelled("Working color queue cancelled", kWorkingColorDomain);
        }
        auto result = process_next(cancel);
        if (!result.ok() && result.error().code() == StatusCode::Cancelled) {
            return result.error();
        }
    }
    return {};
}

i32 WorkingColorBackgroundQueue::pending_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return static_cast<i32>(pending_.size());
}

std::vector<WorkingColorBackgroundTask> WorkingColorBackgroundQueue::pending_tasks() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<WorkingColorBackgroundTask> tasks;
    tasks.reserve(pending_.size());
    for (const auto& task : pending_) {
        tasks.push_back(task.meta);
    }
    return tasks;
}

std::shared_ptr<WorkingColorPipelineDocument> WorkingColorPipelineCatalog::create_document(
    std::string name) {
    node::register_object_model_types();
    register_working_color_pipeline_types();

    auto document = std::make_shared<WorkingColorPipelineDocument>(std::move(name));
    (void)upsert(document);
    return document;
}

Result<void> WorkingColorPipelineCatalog::upsert(
    std::shared_ptr<WorkingColorPipelineDocument> document) {
    if (!document) {
        return Status::invalid_argument("Working color document cannot be null", kWorkingColorDomain);
    }

    node::register_object_model_types();
    register_working_color_pipeline_types();

    {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        documents_[document->id()] = document;
    }
    ObjectRegistry::instance().register_object(document->id().raw(), document);
    return {};
}

std::shared_ptr<WorkingColorPipelineDocument> WorkingColorPipelineCatalog::find(
    WorkingColorDocumentId id) const {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    auto it = documents_.find(id);
    return it != documents_.end() ? it->second : nullptr;
}

Result<void> WorkingColorPipelineCatalog::remove(WorkingColorDocumentId id) {
    std::unique_lock<std::shared_mutex> lock(mutex_);
    auto it = documents_.find(id);
    if (it == documents_.end()) {
        return Status::not_found("Working color document not found", kWorkingColorDomain);
    }
    ObjectRegistry::instance().unregister(it->second->id().raw());
    documents_.erase(it);
    return {};
}

std::vector<std::shared_ptr<WorkingColorPipelineDocument>>
WorkingColorPipelineCatalog::all_documents() const {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    std::vector<std::shared_ptr<WorkingColorPipelineDocument>> result;
    result.reserve(documents_.size());
    for (const auto& [id, document] : documents_) {
        (void)id;
        result.push_back(document);
    }
    return result;
}

void register_working_color_pipeline_types() {
    static std::once_flag once;
    std::call_once(once, []() {
        node::register_object_model_types();
        register_named_type<WorkingColorNodePlacement>("hola.color.WorkingColorNodePlacement");
        register_named_type<WorkingColorEndpointSettings>("hola.color.WorkingColorEndpointSettings");
        register_named_type<WorkingColorTransformSettings>(
            "hola.color.WorkingColorTransformSettings");
        register_named_type<WorkingColorGradeSettings>("hola.color.WorkingColorGradeSettings");
        register_named_type<WorkingColorLut1DSettings>("hola.color.WorkingColorLut1DSettings");
        register_named_type<WorkingColorLut3DSettings>("hola.color.WorkingColorLut3DSettings");
        register_named_type<WorkingColorDisplaySettings>("hola.color.WorkingColorDisplaySettings");
        register_named_type<WorkingColorBridgeSettings>("hola.color.WorkingColorBridgeSettings");
        register_named_type<WorkingColorSceneReferenceConfig>(
            "hola.color.WorkingColorSceneReferenceConfig");
        register_named_type<WorkingColorDisplayReferenceConfig>(
            "hola.color.WorkingColorDisplayReferenceConfig");
        register_named_type<WorkingColorReferenceSemantics>(
            "hola.color.WorkingColorReferenceSemantics");
        register_named_type<WorkingColorNode>("hola.color.WorkingColorNode");
        register_named_type<WorkingColorEdge>("hola.color.WorkingColorEdge");
        register_named_type<WorkingColorGraph>("hola.color.WorkingColorGraph");
        register_named_type<WorkingColorIssue>("hola.color.WorkingColorIssue");
        register_named_type<WorkingColorValidationReport>(
            "hola.color.WorkingColorValidationReport");
        register_named_type<WorkingColorLayoutConfig>("hola.color.WorkingColorLayoutConfig");
        register_named_type<WorkingColorLayoutDiagnostics>(
            "hola.color.WorkingColorLayoutDiagnostics");
        register_named_type<WorkingColorLayoutNormalizationResult>(
            "hola.color.WorkingColorLayoutNormalizationResult");
        register_named_type<WorkingColorExecutionStep>("hola.color.WorkingColorExecutionStep");
        register_named_type<WorkingColorBridgeRecord>("hola.color.WorkingColorBridgeRecord");
        register_named_type<WorkingColorExecutionPlan>("hola.color.WorkingColorExecutionPlan");
        register_named_type<WorkingColorBufferStats>("hola.color.WorkingColorBufferStats");
        register_named_type<WorkingColorSanitizeResult>("hola.color.WorkingColorSanitizeResult");
        register_named_type<WorkingColorVersion>("hola.color.WorkingColorVersion");
        register_named_type<WorkingColorAuditEntry>("hola.color.WorkingColorAuditEntry");
        register_named_type<WorkingColorRecoveryPoint>("hola.color.WorkingColorRecoveryPoint");
        register_named_type<WorkingColorDiagnosticsSnapshot>(
            "hola.color.WorkingColorDiagnosticsSnapshot");
        register_named_type<WorkingColorRecoveryPlan>("hola.color.WorkingColorRecoveryPlan");
        register_named_type<WorkingColorBridgeContract>("hola.color.WorkingColorBridgeContract");
        register_named_type<WorkingColorBridgeBinding>("hola.color.WorkingColorBridgeBinding");
        register_named_type<WorkingColorBridgeManifest>("hola.color.WorkingColorBridgeManifest");
        register_named_type<WorkingColorGovernanceRules>("hola.color.WorkingColorGovernanceRules");
        register_named_type<WorkingColorGovernanceReport>(
            "hola.color.WorkingColorGovernanceReport");
        register_named_type<WorkingColorBatchItem>("hola.color.WorkingColorBatchItem");
        register_named_type<WorkingColorBatchItemResult>("hola.color.WorkingColorBatchItemResult");
        register_named_type<WorkingColorBatchProgress>("hola.color.WorkingColorBatchProgress");
        register_named_type<WorkingColorBatchReport>("hola.color.WorkingColorBatchReport");
        register_named_type<WorkingColorBackgroundTask>("hola.color.WorkingColorBackgroundTask");
        register_named_type<WorkingColorPipelineDocument>(
            "hola.color.WorkingColorPipelineDocument");
        register_named_type<WorkingColorPipelineCatalog>(
            "hola.color.WorkingColorPipelineCatalog");
    });
}

std::function<Result<void>(CancelTokenPtr)> make_working_color_batch_task(
    WorkingColorPipelineDocument document,
    WorkingColorVersionId version_id,
    std::vector<WorkingColorBatchItem> items,
    WorkingColorAssetResolver assets,
    std::shared_ptr<WorkingColorBatchReport> report_sink) {
    return [document = std::move(document),
            version_id,
            items = std::move(items),
            assets = std::move(assets),
            report_sink = std::move(report_sink)](CancelTokenPtr cancel) mutable -> Result<void> {
        WorkingColorBatchProcessor processor;
        auto report = processor.run(document, version_id, items, assets, cancel);
        if (!report.ok()) {
            return report.error();
        }
        if (report_sink) {
            *report_sink = report.value();
        }
        if (!report.value().status.ok()) {
            return report.value().status;
        }
        return {};
    };
}

} // namespace hola::color
