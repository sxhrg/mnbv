#include "hola/colorscience/working_color_workspace.h"
#include "hola/colorscience/working_color_production.h"

#include "hola/core/file_io.h"
#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/core/path_utils.h"
#include "hola/core/type_meta.h"

#include <chrono>
#include <cctype>
#include <mutex>
#include <optional>
#include <utility>

namespace hola::color {

namespace {

constexpr char kWorkingColorWorkspaceDomain[] = "working_color_workspace";

template <typename T>
void register_named_type(std::string_view name) {
    auto status = TypeRegistry::instance().register_type(
        make_type_meta<T>(std::string(name)));
    if (!status.ok() && status.code() != StatusCode::AlreadyExists) {
        // Best-effort type metadata registration.
    }
}

i64 workspace_now_us() {
    using namespace std::chrono;
    return duration_cast<microseconds>(
        system_clock::now().time_since_epoch()).count();
}

bool is_virtual_workspace_path(std::string_view path_value);

std::string normalize_actor(std::string actor) {
    return actor.empty() ? "system" : actor;
}

std::string normalize_optional_path(std::string path_value) {
    if (path_value.empty()) {
        return {};
    }
    if (is_virtual_workspace_path(path_value)) {
        return path_value;
    }
    return path::normalize(path_value);
}

bool is_virtual_workspace_path(std::string_view path_value) {
    return path_value.find("://") != std::string_view::npos;
}

WorkingColorWorkspaceBindingOptions normalize_binding_options_impl(
    WorkingColorWorkspaceBindingOptions options) {
    if (options.binding_key.empty()) {
        options.binding_key = "color.working";
    }
    options.primary_path = normalize_optional_path(std::move(options.primary_path));
    options.recovery_path = normalize_optional_path(std::move(options.recovery_path));
    if (options.module.empty()) {
        options.module = "color";
    }
    if (options.surface.empty()) {
        options.surface = "hola.color.working";
    }
    if (options.kind.empty()) {
        options.kind = "working_color_pipeline";
    }
    options.actor = normalize_actor(std::move(options.actor));

    if (options.primary_path.empty() || is_virtual_workspace_path(options.primary_path)) {
        options.write_primary_copy = false;
    }
    if (options.recovery_path.empty() || is_virtual_workspace_path(options.recovery_path)) {
        options.write_recovery_copy = false;
    }
    return options;
}

WorkingColorWorkspaceBindingOptions binding_options_from_descriptor(
    const WorkingColorWorkspaceDescriptor& descriptor) {
    WorkingColorWorkspaceBindingOptions options;
    options.binding_key = descriptor.binding_key;
    options.display_name = descriptor.display_name;
    options.primary_path = descriptor.primary_path;
    options.recovery_path = descriptor.recovery_path;
    options.module = descriptor.module;
    options.surface = descriptor.surface;
    options.kind = descriptor.kind;
    options.actor = descriptor.actor;
    options.modified = descriptor.modified;
    options.restore_on_launch = descriptor.restore_on_launch;
    options.write_primary_copy = descriptor.write_primary_copy;
    options.write_recovery_copy = descriptor.write_recovery_copy;
    return options;
}

void synchronize_descriptor_reference_semantics(WorkingColorWorkspaceDescriptor& descriptor);

void apply_binding_options_to_descriptor(
    WorkingColorWorkspaceDescriptor& descriptor,
    const WorkingColorWorkspaceBindingOptions& options) {
    descriptor.binding_key = options.binding_key;
    descriptor.display_name = options.display_name;
    descriptor.primary_path = options.primary_path;
    descriptor.recovery_path = options.recovery_path;
    descriptor.module = options.module;
    descriptor.surface = options.surface;
    descriptor.kind = options.kind;
    descriptor.actor = options.actor;
    descriptor.modified = options.modified;
    descriptor.restore_on_launch = options.restore_on_launch;
    descriptor.write_primary_copy = options.write_primary_copy;
    descriptor.write_recovery_copy = options.write_recovery_copy;
}

WorkingColorWorkspaceDescriptor normalize_descriptor_binding(
    WorkingColorWorkspaceDescriptor descriptor) {
    synchronize_descriptor_reference_semantics(descriptor);
    descriptor.active_bridge_manifest_resolved =
        descriptor.active_bridge_manifest_resolved &&
        descriptor.active_bridge_contracts_valid;
    if (descriptor.active_governance_status.empty()) {
        if (descriptor.publish_ready) {
            descriptor.active_governance_status = "publish_ready";
        } else if (!descriptor.active_bridge_contracts_valid) {
            descriptor.active_governance_status = "bridge_contract_invalid";
        } else if (!descriptor.active_bridge_manifest_resolved) {
            descriptor.active_governance_status = "bridge_manifest_unresolved";
        } else if (!descriptor.lifecycle_bound) {
            descriptor.active_governance_status = "lifecycle_route_unbound";
        } else if (descriptor.layout_requires_reflow) {
            descriptor.active_governance_status = "layout_requires_reflow";
        } else if (descriptor.diagnostic_error_count > 0) {
            descriptor.active_governance_status = "validation_failed";
        } else {
            descriptor.active_governance_status = "governance_blocked";
        }
    }
    apply_binding_options_to_descriptor(
        descriptor,
        normalize_binding_options_impl(binding_options_from_descriptor(descriptor)));
    descriptor.modified =
        descriptor.modified || descriptor.dirty_session_count > 0;
    return descriptor;
}

bool should_write_primary_copy(const WorkingColorWorkspaceDescriptor& descriptor) {
    return descriptor.write_primary_copy && !descriptor.primary_path.empty();
}

bool should_write_recovery_copy(const WorkingColorWorkspaceDescriptor& descriptor) {
    return descriptor.write_recovery_copy && !descriptor.recovery_path.empty();
}

bool has_persistable_copy(const WorkingColorWorkspaceDescriptor& descriptor) {
    return should_write_primary_copy(descriptor) || should_write_recovery_copy(descriptor);
}

Result<void> ensure_parent_directory(std::string_view file_path) {
    if (file_path.empty()) {
        return {};
    }
    const std::string parent_dir(path::parent(file_path));
    if (parent_dir.empty()) {
        return {};
    }
    return path::create_directories(parent_dir);
}

bool skip_if_nested(JsonReader& reader, JsonReader::Token tok) {
    if (tok == JsonReader::Token::ObjectBegin || tok == JsonReader::Token::ArrayBegin) {
        return reader.skip_value().ok();
    }
    return false;
}

template <typename Id>
Result<Id> parse_typed_id(std::string_view text, std::string_view field_name) {
    auto parsed = Id::parse(text);
    if (!parsed.ok()) {
        return Status::parse_error(
            std::string("invalid typed id for ") + std::string(field_name),
            kWorkingColorWorkspaceDomain);
    }
    return parsed.value();
}

Result<SemanticVersion> parse_semantic_version(std::string_view text,
                                               std::string_view field_name) {
    auto parsed = SemanticVersion::parse(text, kWorkingColorWorkspaceDomain);
    if (!parsed.ok()) {
        return Status::parse_error(
            std::string("invalid semantic version for ") + std::string(field_name),
            kWorkingColorWorkspaceDomain);
    }
    return parsed.value();
}

Result<StableId> parse_stable_id(std::string_view text, std::string_view field_name) {
    auto parsed = StableId::parse(text, kWorkingColorWorkspaceDomain);
    if (!parsed.ok()) {
        return Status::parse_error(
            std::string("invalid stable id for ") + std::string(field_name),
            kWorkingColorWorkspaceDomain);
    }
    return parsed.value();
}

bool is_blank_text(std::string_view text) {
    for (const unsigned char ch : text) {
        if (!std::isspace(ch)) {
            return false;
        }
    }
    return true;
}

bool lifecycle_anchor_has_identity(const node::LifecycleAnchor& anchor) {
    return anchor.kind != node::ObjectKind{} ||
           !anchor.object_id.is_nil() ||
           !anchor.interface_name.empty() ||
           !anchor.external_locator.empty();
}

bool lifecycle_route_has_identity(const node::ObjectLifecycleRoute& route) {
    return lifecycle_anchor_has_identity(route.project) ||
           lifecycle_anchor_has_identity(route.timeline) ||
           lifecycle_anchor_has_identity(route.history) ||
           lifecycle_anchor_has_identity(route.delivery);
}

void synchronize_descriptor_lifecycle_route(WorkingColorWorkspaceDescriptor& descriptor) {
    auto synchronize_anchor = [](node::LifecycleAnchor& anchor, StableId& object_id) {
        if (anchor.object_id.is_nil() && !object_id.is_nil()) {
            anchor.object_id = object_id;
        }
        if (object_id.is_nil() && !anchor.object_id.is_nil()) {
            object_id = anchor.object_id;
        }
    };

    synchronize_anchor(descriptor.lifecycle_route.project, descriptor.project_id);
    synchronize_anchor(descriptor.lifecycle_route.timeline, descriptor.timeline_id);
    synchronize_anchor(descriptor.lifecycle_route.history, descriptor.history_id);
    synchronize_anchor(descriptor.lifecycle_route.delivery, descriptor.delivery_id);
}

node::LifecycleAnchor merge_lifecycle_anchor(node::LifecycleAnchor primary,
                                             const node::LifecycleAnchor& fallback) {
    if (primary.kind == node::ObjectKind{} && fallback.kind != node::ObjectKind{}) {
        primary.kind = fallback.kind;
    }
    if (primary.object_id.is_nil()) {
        primary.object_id = fallback.object_id;
    }
    if (primary.interface_name.empty()) {
        primary.interface_name = fallback.interface_name;
    }
    if (primary.external_locator.empty()) {
        primary.external_locator = fallback.external_locator;
    }
    return primary;
}

node::ObjectLifecycleRoute merge_lifecycle_route(node::ObjectLifecycleRoute primary,
                                                 const node::ObjectLifecycleRoute& fallback) {
    primary.project = merge_lifecycle_anchor(std::move(primary.project), fallback.project);
    primary.timeline = merge_lifecycle_anchor(std::move(primary.timeline), fallback.timeline);
    primary.history = merge_lifecycle_anchor(std::move(primary.history), fallback.history);
    primary.delivery = merge_lifecycle_anchor(std::move(primary.delivery), fallback.delivery);
    return primary;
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
            return Status::parse_error(
                "working color workspace lifecycle anchor expected key",
                kWorkingColorWorkspaceDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "kind" && tok == JsonReader::Token::Number) {
            anchor.kind = static_cast<node::ObjectKind>(reader.integer_value());
        } else if (key == "object_id" && tok == JsonReader::Token::String) {
            const std::string_view text = reader.string_value();
            if (!text.empty() && !is_blank_text(text)) {
                auto parsed = parse_stable_id(text, "lifecycle_route.object_id");
                if (!parsed.ok()) {
                    return parsed.error();
                }
                anchor.object_id = parsed.value();
            }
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
            return Status::parse_error(
                "working color workspace lifecycle route expected key",
                kWorkingColorWorkspaceDomain);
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
        if (!anchor.ok()) {
            return anchor.error();
        }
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

bool looks_like_working_color_restore_metadata(std::string_view metadata_json) {
    return metadata_json.find("\"workspace_descriptor_json\"") != std::string_view::npos ||
           metadata_json.find("\"workspace_summary\"") != std::string_view::npos ||
           metadata_json.find("\"session_state_json\"") != std::string_view::npos ||
           metadata_json.find("\"document_json\"") != std::string_view::npos;
}

Result<bool> read_optional_stable_id(JsonReader& reader,
                                     JsonReader::Token tok,
                                     std::string_view field_name,
                                     StableId& target) {
    if (tok == JsonReader::Token::Null) {
        target = {};
        return true;
    }
    if (tok != JsonReader::Token::String) {
        return false;
    }

    const std::string_view text = reader.string_value();
    if (text.empty() || is_blank_text(text)) {
        target = {};
        return true;
    }

    auto id = parse_stable_id(text, field_name);
    if (!id.ok()) {
        return id.error();
    }
    target = id.value();
    return true;
}

bool is_zero_semantic_version(const SemanticVersion& version) {
    return version.major == 0 && version.minor == 0 && version.patch == 0;
}

i32 count_unresolved_descriptor_bindings(const WorkingColorBridgeManifest& manifest) {
    i32 count = 0;
    for (const auto& binding : manifest.bindings) {
        if (!binding.resolved) {
            ++count;
        }
    }
    return count;
}

i32 count_validation_error_issues(const WorkingColorValidationReport& report) {
    i32 count = 0;
    for (const auto& issue : report.issues) {
        if (issue.severity == WorkingColorIssueSeverity::Error) {
            ++count;
        }
    }
    return count;
}

std::string workspace_governance_status_message(const WorkingColorGovernanceReport& report) {
    if (report.publish_ready) {
        return "publish_ready";
    }
    if (!report.compile_status.ok()) {
        return report.compile_status.message();
    }
    if (!report.bridge_contracts_valid) {
        return "bridge_contract_invalid";
    }
    if (!report.bridge_manifest_resolved) {
        return "bridge_manifest_unresolved";
    }
    if (!report.lifecycle_bound) {
        return "lifecycle_route_unbound";
    }
    if (report.layout.requires_reflow) {
        return "layout_requires_reflow";
    }
    if (report.validation.has_errors()) {
        return "validation_failed";
    }
    return "governance_blocked";
}

Result<WorkingColorReferenceMode> parse_reference_mode(i64 value,
                                                       std::string_view field_name) {
    const auto mode = static_cast<WorkingColorReferenceMode>(value);
    switch (mode) {
    case WorkingColorReferenceMode::Auto:
    case WorkingColorReferenceMode::Explicit:
        return mode;
    }
    return Status::parse_error(
        std::string("invalid reference mode for ") + std::string(field_name),
        kWorkingColorWorkspaceDomain);
}

Result<WorkingColorReferenceSource> parse_reference_source(i64 value,
                                                           std::string_view field_name) {
    const auto source = static_cast<WorkingColorReferenceSource>(value);
    switch (source) {
    case WorkingColorReferenceSource::Unknown:
    case WorkingColorReferenceSource::InputEndpoint:
    case WorkingColorReferenceSource::ColorTransform:
    case WorkingColorReferenceSource::DisplayTransform:
    case WorkingColorReferenceSource::OutputEndpoint:
        return source;
    }
    return Status::parse_error(
        std::string("invalid reference source for ") + std::string(field_name),
        kWorkingColorWorkspaceDomain);
}

void synchronize_descriptor_reference_semantics(WorkingColorWorkspaceDescriptor& descriptor) {
    if (is_zero_semantic_version(descriptor.active_reference_semantics.schema_version) &&
        (descriptor.active_reference_semantics.scene.source !=
             WorkingColorReferenceSource::Unknown ||
         descriptor.active_reference_semantics.display.source !=
             WorkingColorReferenceSource::Unknown)) {
        descriptor.active_reference_semantics.schema_version = SemanticVersion{1, 0, 0};
    }
    synchronize_descriptor_lifecycle_route(descriptor);
}

void write_scene_reference_summary(JsonWriter& writer,
                                   const WorkingColorSceneReferenceConfig& scene) {
    writer.begin_object();
    writer.write("mode", static_cast<i64>(scene.mode));
    writer.write("source", static_cast<i64>(scene.source));
    writer.write("source_node", scene.source_node.to_string());
    writer.write("color_space", static_cast<i64>(scene.color_space));
    writer.write("transfer", static_cast<i64>(scene.transfer));
    writer.end_object();
}

Result<WorkingColorSceneReferenceConfig> read_scene_reference_summary(JsonReader& reader) {
    WorkingColorSceneReferenceConfig scene;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color workspace scene reference expected key",
                kWorkingColorWorkspaceDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "mode" && tok == JsonReader::Token::Number) {
            auto parsed = parse_reference_mode(reader.integer_value(), "scene.mode");
            if (!parsed.ok()) return parsed.error();
            scene.mode = parsed.value();
        } else if (key == "source" && tok == JsonReader::Token::Number) {
            auto parsed = parse_reference_source(reader.integer_value(), "scene.source");
            if (!parsed.ok()) return parsed.error();
            scene.source = parsed.value();
        } else if (key == "source_node" && tok == JsonReader::Token::String) {
            auto parsed =
                parse_typed_id<WorkingColorNodeId>(reader.string_value(), "scene.source_node");
            if (!parsed.ok()) return parsed.error();
            scene.source_node = parsed.value();
        } else if (key == "color_space" && tok == JsonReader::Token::Number) {
            scene.color_space = static_cast<ColorSpace>(reader.integer_value());
        } else if (key == "transfer" && tok == JsonReader::Token::Number) {
            scene.transfer = static_cast<TransferFunction>(reader.integer_value());
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return scene;
}

void write_display_reference_summary(JsonWriter& writer,
                                     const WorkingColorDisplayReferenceConfig& display) {
    writer.begin_object();
    writer.write("mode", static_cast<i64>(display.mode));
    writer.write("source", static_cast<i64>(display.source));
    writer.write("source_node", display.source_node.to_string());
    writer.write("profile_name", display.profile_name);
    writer.write("color_space", static_cast<i64>(display.color_space));
    writer.write("transfer", static_cast<i64>(display.transfer));
    writer.write("peak_luminance", display.peak_luminance);
    writer.write("min_luminance", display.min_luminance);
    writer.write("white_point_x", display.white_point_x);
    writer.write("white_point_y", display.white_point_y);
    writer.write("is_hdr", display.is_hdr);
    writer.end_object();
}

Result<WorkingColorDisplayReferenceConfig> read_display_reference_summary(JsonReader& reader) {
    WorkingColorDisplayReferenceConfig display;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color workspace display reference expected key",
                kWorkingColorWorkspaceDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "mode" && tok == JsonReader::Token::Number) {
            auto parsed = parse_reference_mode(reader.integer_value(), "display.mode");
            if (!parsed.ok()) return parsed.error();
            display.mode = parsed.value();
        } else if (key == "source" && tok == JsonReader::Token::Number) {
            auto parsed = parse_reference_source(reader.integer_value(), "display.source");
            if (!parsed.ok()) return parsed.error();
            display.source = parsed.value();
        } else if (key == "source_node" && tok == JsonReader::Token::String) {
            auto parsed =
                parse_typed_id<WorkingColorNodeId>(reader.string_value(), "display.source_node");
            if (!parsed.ok()) return parsed.error();
            display.source_node = parsed.value();
        } else if (key == "profile_name" && tok == JsonReader::Token::String) {
            display.profile_name = std::string(reader.string_value());
        } else if (key == "color_space" && tok == JsonReader::Token::Number) {
            display.color_space = static_cast<ColorSpace>(reader.integer_value());
        } else if (key == "transfer" && tok == JsonReader::Token::Number) {
            display.transfer = static_cast<TransferFunction>(reader.integer_value());
        } else if (key == "peak_luminance" && tok == JsonReader::Token::Number) {
            display.peak_luminance = static_cast<f32>(reader.number_value());
        } else if (key == "min_luminance" && tok == JsonReader::Token::Number) {
            display.min_luminance = static_cast<f32>(reader.number_value());
        } else if (key == "white_point_x" && tok == JsonReader::Token::Number) {
            display.white_point_x = static_cast<f32>(reader.number_value());
        } else if (key == "white_point_y" && tok == JsonReader::Token::Number) {
            display.white_point_y = static_cast<f32>(reader.number_value());
        } else if (key == "is_hdr" && tok == JsonReader::Token::Bool) {
            display.is_hdr = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return display;
}

void write_reference_semantics_summary(JsonWriter& writer,
                                       const WorkingColorReferenceSemantics& semantics) {
    writer.begin_object();
    writer.write("schema_version", semantics.schema_version.to_string());
    writer.key("scene");
    write_scene_reference_summary(writer, semantics.scene);
    writer.key("display");
    write_display_reference_summary(writer, semantics.display);
    writer.end_object();
}

Result<WorkingColorReferenceSemantics> read_reference_semantics_summary(JsonReader& reader) {
    WorkingColorReferenceSemantics semantics;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color workspace reference semantics expected key",
                kWorkingColorWorkspaceDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "schema_version" && tok == JsonReader::Token::String) {
            auto parsed = parse_semantic_version(
                reader.string_value(),
                "active_reference_semantics.schema_version");
            if (!parsed.ok()) return parsed.error();
            semantics.schema_version = parsed.value();
        } else if (key == "scene" && tok == JsonReader::Token::ObjectBegin) {
            auto parsed = read_scene_reference_summary(reader);
            if (!parsed.ok()) return parsed.error();
            semantics.scene = std::move(parsed.value());
        } else if (key == "display" && tok == JsonReader::Token::ObjectBegin) {
            auto parsed = read_display_reference_summary(reader);
            if (!parsed.ok()) return parsed.error();
            semantics.display = std::move(parsed.value());
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return semantics;
}

Result<core::SessionWorkspaceEntry> make_workspace_entry_from_restore_metadata(
    const WorkingColorWorkspaceRestoreMetadata& metadata) {
    const auto& descriptor = metadata.descriptor;
    if (descriptor.binding_key.empty()) {
        return Status::invalid_argument(
            "Working color workspace binding key cannot be empty",
            kWorkingColorWorkspaceDomain);
    }

    auto metadata_json = serialize_working_color_workspace_restore_metadata_json(metadata);
    if (!metadata_json.ok()) {
        return metadata_json.error();
    }

    core::SessionWorkspaceEntry entry;
    entry.entry_id = descriptor.document_id.raw();
    entry.binding_key = descriptor.binding_key;
    entry.module = descriptor.module;
    entry.surface = descriptor.surface;
    entry.kind = descriptor.kind;
    entry.display_name = descriptor.display_name;
    entry.primary_path = descriptor.primary_path;
    entry.recovery_path = descriptor.recovery_path;
    entry.modified = descriptor.modified;
    entry.restore_on_launch = descriptor.restore_on_launch;
    entry.last_touched_at = descriptor.active_updated_at_us != 0
        ? descriptor.active_updated_at_us
        : workspace_now_us();
    entry.metadata_json = std::move(metadata_json.value());
    return entry;
}

Result<core::SessionWorkspaceEntry> make_workspace_entry_from_descriptor(
    const WorkingColorWorkspaceDescriptor& descriptor) {
    WorkingColorWorkspaceRestoreMetadata metadata;
    metadata.descriptor = descriptor;
    return make_workspace_entry_from_restore_metadata(metadata);
}

Result<void> persist_document_from_descriptor(
    const WorkingColorPipelineDocument& document,
    const WorkingColorWorkspaceDescriptor& descriptor) {
    if (!has_persistable_copy(descriptor)) {
        return Status::invalid_argument(
            "Working color workspace persistence requires a primary or recovery path",
            kWorkingColorWorkspaceDomain);
    }

    if (should_write_primary_copy(descriptor)) {
        HOLA_TRY(WorkingColorWorkspaceBridge::save_document(document, descriptor.primary_path));
    }
    if (should_write_recovery_copy(descriptor)
        && (!should_write_primary_copy(descriptor)
            || descriptor.recovery_path != descriptor.primary_path)) {
        HOLA_TRY(WorkingColorWorkspaceBridge::save_document(document, descriptor.recovery_path));
    }
    return {};
}

void write_descriptor(JsonWriter& writer, const WorkingColorWorkspaceDescriptor& descriptor) {
    writer.begin_object();
    writer.write("document_id", descriptor.document_id.to_string());
    writer.write("active_version_id", descriptor.active_version_id.to_string());
    writer.write("schema_version", descriptor.schema_version.to_string());
    writer.key("active_reference_semantics");
    write_reference_semantics_summary(writer, descriptor.active_reference_semantics);
    writer.key("lifecycle_route");
    write_lifecycle_route(writer, descriptor.lifecycle_route);
    writer.write("project_id", descriptor.project_id.to_string());
    writer.write("timeline_id", descriptor.timeline_id.to_string());
    writer.write("history_id", descriptor.history_id.to_string());
    writer.write("delivery_id", descriptor.delivery_id.to_string());
    writer.write("binding_key", descriptor.binding_key);
    writer.write("display_name", descriptor.display_name);
    writer.write("primary_path", descriptor.primary_path);
    writer.write("recovery_path", descriptor.recovery_path);
    writer.write("module", descriptor.module);
    writer.write("surface", descriptor.surface);
    writer.write("kind", descriptor.kind);
    writer.write("actor", descriptor.actor);
    writer.write("active_fingerprint", descriptor.active_fingerprint);
    writer.write("version_count", static_cast<i64>(descriptor.version_count));
    writer.write("audit_count", static_cast<i64>(descriptor.audit_count));
    writer.write("recovery_point_count", static_cast<i64>(descriptor.recovery_point_count));
    writer.write("active_updated_at_us", descriptor.active_updated_at_us);
    writer.write("session_count", static_cast<i64>(descriptor.session_count));
    writer.write(
        "dirty_session_count",
        static_cast<i64>(descriptor.dirty_session_count));
    writer.write(
        "recoverable_session_count",
        static_cast<i64>(descriptor.recoverable_session_count));
    writer.write(
        "pending_task_count",
        static_cast<i64>(descriptor.pending_task_count));
    writer.write(
        "failed_task_count",
        static_cast<i64>(descriptor.failed_task_count));
    writer.write(
        "completed_task_count",
        static_cast<i64>(descriptor.completed_task_count));
    writer.write(
        "cancelled_task_count",
        static_cast<i64>(descriptor.cancelled_task_count));
    writer.write(
        "diagnostic_error_count",
        static_cast<i64>(descriptor.diagnostic_error_count));
    writer.write(
        "unresolved_bridge_count",
        static_cast<i64>(descriptor.unresolved_bridge_count));
    writer.write("layout_explicit_node_count",
                 static_cast<i64>(descriptor.layout_explicit_node_count));
    writer.write("layout_auto_candidate_count",
                 static_cast<i64>(descriptor.layout_auto_candidate_count));
    writer.write("layout_duplicate_slot_count",
                 static_cast<i64>(descriptor.layout_duplicate_slot_count));
    writer.write("layout_overlap_count", static_cast<i64>(descriptor.layout_overlap_count));
    writer.write("layout_backflow_edge_count",
                 static_cast<i64>(descriptor.layout_backflow_edge_count));
    writer.write("layout_undersized_node_count",
                 static_cast<i64>(descriptor.layout_undersized_node_count));
    writer.write("active_governance_status", descriptor.active_governance_status);
    writer.write("modified", descriptor.modified);
    writer.write("restore_on_launch", descriptor.restore_on_launch);
    writer.write("write_primary_copy", descriptor.write_primary_copy);
    writer.write("write_recovery_copy", descriptor.write_recovery_copy);
    writer.write("lifecycle_bound", descriptor.lifecycle_bound);
    writer.write("publish_ready", descriptor.publish_ready);
    writer.write(
        "active_bridge_manifest_resolved",
        descriptor.active_bridge_manifest_resolved);
    writer.write(
        "active_bridge_contracts_valid",
        descriptor.active_bridge_contracts_valid);
    writer.write("has_recovery_points", descriptor.has_recovery_points);
    writer.write("layout_requires_reflow", descriptor.layout_requires_reflow);
    writer.end_object();
}

Result<WorkingColorWorkspaceDescriptor> read_descriptor(JsonReader& reader) {
    WorkingColorWorkspaceDescriptor descriptor;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color workspace descriptor expected key",
                kWorkingColorWorkspaceDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "document_id" && tok == JsonReader::Token::String) {
            auto id = parse_typed_id<WorkingColorDocumentId>(reader.string_value(), key);
            if (!id.ok()) {
                return id.error();
            }
            descriptor.document_id = id.value();
        } else if (key == "active_version_id" && tok == JsonReader::Token::String) {
            auto id = parse_typed_id<WorkingColorVersionId>(reader.string_value(), key);
            if (!id.ok()) {
                return id.error();
            }
            descriptor.active_version_id = id.value();
        } else if (key == "schema_version" && tok == JsonReader::Token::String) {
            auto version = parse_semantic_version(reader.string_value(), key);
            if (!version.ok()) {
                return version.error();
            }
            descriptor.schema_version = version.value();
        } else if (key == "active_reference_semantics" && tok == JsonReader::Token::ObjectBegin) {
            auto semantics = read_reference_semantics_summary(reader);
            if (!semantics.ok()) {
                return semantics.error();
            }
            descriptor.active_reference_semantics = std::move(semantics.value());
        } else if (key == "lifecycle_route" && tok == JsonReader::Token::ObjectBegin) {
            auto route = read_lifecycle_route(reader);
            if (!route.ok()) {
                return route.error();
            }
            descriptor.lifecycle_route = std::move(route.value());
        } else if (key == "project_id" || key == "project_route_id") {
            auto parsed = read_optional_stable_id(reader, tok, key, descriptor.project_id);
            if (!parsed.ok()) {
                return parsed.error();
            }
            if (!parsed.value() && !skip_if_nested(reader, tok)) {
                continue;
            }
        } else if (key == "timeline_id" || key == "timeline_route_id") {
            auto parsed = read_optional_stable_id(reader, tok, key, descriptor.timeline_id);
            if (!parsed.ok()) {
                return parsed.error();
            }
            if (!parsed.value() && !skip_if_nested(reader, tok)) {
                continue;
            }
        } else if (key == "history_id" || key == "history_route_id") {
            auto parsed = read_optional_stable_id(reader, tok, key, descriptor.history_id);
            if (!parsed.ok()) {
                return parsed.error();
            }
            if (!parsed.value() && !skip_if_nested(reader, tok)) {
                continue;
            }
        } else if (key == "delivery_id" || key == "delivery_route_id") {
            auto parsed = read_optional_stable_id(reader, tok, key, descriptor.delivery_id);
            if (!parsed.ok()) {
                return parsed.error();
            }
            if (!parsed.value() && !skip_if_nested(reader, tok)) {
                continue;
            }
        } else if (key == "binding_key" && tok == JsonReader::Token::String) {
            descriptor.binding_key = std::string(reader.string_value());
        } else if (key == "display_name" && tok == JsonReader::Token::String) {
            descriptor.display_name = std::string(reader.string_value());
        } else if (key == "primary_path" && tok == JsonReader::Token::String) {
            descriptor.primary_path = normalize_optional_path(std::string(reader.string_value()));
        } else if (key == "recovery_path" && tok == JsonReader::Token::String) {
            descriptor.recovery_path = normalize_optional_path(std::string(reader.string_value()));
        } else if (key == "module" && tok == JsonReader::Token::String) {
            descriptor.module = std::string(reader.string_value());
        } else if (key == "surface" && tok == JsonReader::Token::String) {
            descriptor.surface = std::string(reader.string_value());
        } else if (key == "kind" && tok == JsonReader::Token::String) {
            descriptor.kind = std::string(reader.string_value());
        } else if (key == "actor" && tok == JsonReader::Token::String) {
            descriptor.actor = std::string(reader.string_value());
        } else if (key == "active_fingerprint" && tok == JsonReader::Token::String) {
            descriptor.active_fingerprint = std::string(reader.string_value());
        } else if (key == "version_count" && tok == JsonReader::Token::Number) {
            descriptor.version_count = reader.integer_value();
        } else if (key == "audit_count" && tok == JsonReader::Token::Number) {
            descriptor.audit_count = reader.integer_value();
        } else if (key == "recovery_point_count" && tok == JsonReader::Token::Number) {
            descriptor.recovery_point_count = reader.integer_value();
        } else if (key == "active_updated_at_us" && tok == JsonReader::Token::Number) {
            descriptor.active_updated_at_us = reader.integer_value();
        } else if (key == "session_count" && tok == JsonReader::Token::Number) {
            descriptor.session_count = static_cast<i32>(reader.integer_value());
        } else if (key == "dirty_session_count" && tok == JsonReader::Token::Number) {
            descriptor.dirty_session_count = static_cast<i32>(reader.integer_value());
        } else if (key == "recoverable_session_count" && tok == JsonReader::Token::Number) {
            descriptor.recoverable_session_count = static_cast<i32>(reader.integer_value());
        } else if (key == "pending_task_count" && tok == JsonReader::Token::Number) {
            descriptor.pending_task_count = static_cast<i32>(reader.integer_value());
        } else if (key == "failed_task_count" && tok == JsonReader::Token::Number) {
            descriptor.failed_task_count = static_cast<i32>(reader.integer_value());
        } else if (key == "completed_task_count" && tok == JsonReader::Token::Number) {
            descriptor.completed_task_count = static_cast<i32>(reader.integer_value());
        } else if (key == "cancelled_task_count" && tok == JsonReader::Token::Number) {
            descriptor.cancelled_task_count = static_cast<i32>(reader.integer_value());
        } else if (key == "diagnostic_error_count" && tok == JsonReader::Token::Number) {
            descriptor.diagnostic_error_count = static_cast<i32>(reader.integer_value());
        } else if (key == "unresolved_bridge_count" && tok == JsonReader::Token::Number) {
            descriptor.unresolved_bridge_count = static_cast<i32>(reader.integer_value());
        } else if (key == "layout_explicit_node_count" && tok == JsonReader::Token::Number) {
            descriptor.layout_explicit_node_count = static_cast<i32>(reader.integer_value());
        } else if (key == "layout_auto_candidate_count" && tok == JsonReader::Token::Number) {
            descriptor.layout_auto_candidate_count = static_cast<i32>(reader.integer_value());
        } else if (key == "layout_duplicate_slot_count" && tok == JsonReader::Token::Number) {
            descriptor.layout_duplicate_slot_count = static_cast<i32>(reader.integer_value());
        } else if (key == "layout_overlap_count" && tok == JsonReader::Token::Number) {
            descriptor.layout_overlap_count = static_cast<i32>(reader.integer_value());
        } else if (key == "layout_backflow_edge_count" && tok == JsonReader::Token::Number) {
            descriptor.layout_backflow_edge_count = static_cast<i32>(reader.integer_value());
        } else if (key == "layout_undersized_node_count" && tok == JsonReader::Token::Number) {
            descriptor.layout_undersized_node_count = static_cast<i32>(reader.integer_value());
        } else if (key == "active_governance_status" && tok == JsonReader::Token::String) {
            descriptor.active_governance_status = std::string(reader.string_value());
        } else if (key == "modified" && tok == JsonReader::Token::Bool) {
            descriptor.modified = reader.bool_value();
        } else if (key == "restore_on_launch" && tok == JsonReader::Token::Bool) {
            descriptor.restore_on_launch = reader.bool_value();
        } else if (key == "write_primary_copy" && tok == JsonReader::Token::Bool) {
            descriptor.write_primary_copy = reader.bool_value();
        } else if (key == "write_recovery_copy" && tok == JsonReader::Token::Bool) {
            descriptor.write_recovery_copy = reader.bool_value();
        } else if (key == "lifecycle_bound" && tok == JsonReader::Token::Bool) {
            descriptor.lifecycle_bound = reader.bool_value();
        } else if (key == "publish_ready" && tok == JsonReader::Token::Bool) {
            descriptor.publish_ready = reader.bool_value();
        } else if (key == "active_bridge_manifest_resolved" &&
                   tok == JsonReader::Token::Bool) {
            descriptor.active_bridge_manifest_resolved = reader.bool_value();
        } else if (key == "active_bridge_contracts_valid" &&
                   tok == JsonReader::Token::Bool) {
            descriptor.active_bridge_contracts_valid = reader.bool_value();
        } else if (key == "has_recovery_points" && tok == JsonReader::Token::Bool) {
            descriptor.has_recovery_points = reader.bool_value();
        } else if (key == "layout_requires_reflow" && tok == JsonReader::Token::Bool) {
            descriptor.layout_requires_reflow = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return normalize_descriptor_binding(std::move(descriptor));
}

} // namespace

Result<void> WorkingColorWorkspaceBridge::save_document(
    const WorkingColorPipelineDocument& document,
    std::string_view path_value) {
    register_working_color_workspace_types();

    if (path_value.empty()) {
        return Status::invalid_argument(
            "Working color workspace path cannot be empty",
            kWorkingColorWorkspaceDomain);
    }

    auto json = document.serialize_json();
    if (!json.ok()) {
        return json.error();
    }

    const std::string normalized_path = path::normalize(path_value);
    HOLA_TRY(ensure_parent_directory(normalized_path));
    return io::write_text_file(normalized_path, json.value());
}

Result<WorkingColorPipelineDocument> WorkingColorWorkspaceBridge::load_document(
    std::string_view path_value) {
    register_working_color_workspace_types();

    if (path_value.empty()) {
        return Status::invalid_argument(
            "Working color workspace path cannot be empty",
            kWorkingColorWorkspaceDomain);
    }

    auto text = io::read_text_file(path::normalize(path_value));
    if (!text.ok()) {
        return text.error();
    }
    return WorkingColorPipelineDocument::deserialize_json(text.value());
}

Result<WorkingColorWorkspaceDescriptor> WorkingColorWorkspaceBridge::describe_document(
    const WorkingColorPipelineDocument& document,
    WorkingColorWorkspaceBindingOptions options) {
    register_working_color_workspace_types();
    options = normalize_binding_options(std::move(options));

    const auto* active_version = document.active_version();
    if (active_version == nullptr) {
        return Status::not_found(
            "Working color document has no active version",
            kWorkingColorWorkspaceDomain);
    }

    WorkingColorWorkspaceDescriptor descriptor;
    descriptor.document_id = document.id();
    descriptor.active_version_id = active_version->id;
    descriptor.schema_version = document.schema_version();
    descriptor.active_reference_semantics =
        effective_working_color_reference_semantics(active_version->graph);
    descriptor.lifecycle_route = document.lifecycle_route();
    const auto& route = descriptor.lifecycle_route;
    descriptor.project_id = route.project.object_id;
    descriptor.timeline_id = route.timeline.object_id;
    descriptor.history_id = route.history.object_id;
    descriptor.delivery_id = route.delivery.object_id;
    apply_binding_options_to_descriptor(descriptor, options);
    if (descriptor.display_name.empty()) {
        descriptor.display_name = document.name();
    }
    descriptor.active_fingerprint = active_version->fingerprint;
    descriptor.version_count = static_cast<i64>(document.versions().size());
    descriptor.audit_count = static_cast<i64>(document.audit_log().size());
    descriptor.recovery_point_count = static_cast<i64>(document.recovery_points().size());
    descriptor.active_updated_at_us = active_version->updated_at_us;
    descriptor.modified = options.modified;
    descriptor.restore_on_launch = options.restore_on_launch;
    descriptor.has_recovery_points = !document.recovery_points().empty();

    const auto governance = document.governance_report(active_version->id);
    if (governance.ok()) {
        descriptor.lifecycle_bound = governance.value().lifecycle_bound;
        descriptor.publish_ready = governance.value().publish_ready;
        descriptor.active_bridge_contracts_valid =
            governance.value().bridge_contracts_valid;
        descriptor.active_bridge_manifest_resolved =
            governance.value().bridge_manifest_resolved;
        descriptor.unresolved_bridge_count =
            count_unresolved_descriptor_bindings(governance.value().bridge_manifest);
        descriptor.diagnostic_error_count =
            count_validation_error_issues(governance.value().validation);
        descriptor.active_governance_status =
            workspace_governance_status_message(governance.value());
    } else {
        descriptor.lifecycle_bound = document.lifecycle_route().is_bound();
        descriptor.publish_ready = false;
        descriptor.active_governance_status = governance.error().message();

        const auto manifest = document.build_bridge_manifest(active_version->id);
        if (manifest.ok()) {
            descriptor.active_bridge_contracts_valid = manifest.value().contracts_valid;
            descriptor.active_bridge_manifest_resolved =
                manifest.value().fully_resolved &&
                manifest.value().contracts_valid;
            descriptor.unresolved_bridge_count =
                count_unresolved_descriptor_bindings(manifest.value());
        }
    }

    const auto layout = diagnose_working_color_layout(active_version->graph);
    descriptor.layout_explicit_node_count = layout.explicitly_positioned_nodes;
    descriptor.layout_auto_candidate_count = layout.auto_layout_candidates;
    descriptor.layout_duplicate_slot_count = layout.duplicate_grid_slots;
    descriptor.layout_overlap_count = layout.overlapping_node_pairs;
    descriptor.layout_backflow_edge_count = layout.backflow_edges;
    descriptor.layout_undersized_node_count = layout.undersized_nodes;
    descriptor.layout_requires_reflow = layout.requires_reflow;
    return normalize_descriptor_binding(std::move(descriptor));
}

WorkingColorWorkspaceBindingOptions WorkingColorWorkspaceBridge::normalize_binding_options(
    WorkingColorWorkspaceBindingOptions options) {
    return normalize_binding_options_impl(std::move(options));
}

Result<std::string> WorkingColorWorkspaceBridge::serialize_descriptor_json(
    const WorkingColorWorkspaceDescriptor& descriptor) {
    register_working_color_workspace_types();

    JsonWriter writer;
    write_descriptor(writer, descriptor);
    return writer.to_string();
}

Result<WorkingColorWorkspaceDescriptor> WorkingColorWorkspaceBridge::deserialize_descriptor_json(
    std::string_view json) {
    register_working_color_workspace_types();

    JsonReader reader(json);
    if (reader.next() != JsonReader::Token::ObjectBegin) {
        return Status::parse_error(
            "working color workspace descriptor expected object",
            kWorkingColorWorkspaceDomain);
    }
    return read_descriptor(reader);
}

Result<core::SessionWorkspaceEntry> WorkingColorWorkspaceBridge::make_workspace_entry(
    const WorkingColorPipelineDocument& document,
    WorkingColorWorkspaceBindingOptions options) {
    register_working_color_workspace_types();

    auto descriptor = describe_document(document, std::move(options));
    if (!descriptor.ok()) {
        return descriptor.error();
    }
    auto document_json = document.serialize_json();
    if (!document_json.ok()) {
        return document_json.error();
    }

    WorkingColorWorkspaceRestoreMetadata metadata;
    metadata.descriptor = descriptor.value();
    metadata.document_json = std::move(document_json.value());
    return make_workspace_entry_from_restore_metadata(metadata);
}

Result<core::SessionWorkspaceEntry> WorkingColorWorkspaceBridge::make_workspace_entry(
    const WorkingColorWorkspaceDescriptor& descriptor) {
    register_working_color_workspace_types();
    return make_workspace_entry_from_descriptor(descriptor);
}

Result<core::SessionWorkspaceEntry> WorkingColorWorkspaceBridge::make_workspace_entry(
    const WorkingColorWorkspaceRestoreMetadata& metadata) {
    register_working_color_workspace_types();
    return make_workspace_entry_from_restore_metadata(metadata);
}

WorkingColorWorkspaceBindingOptions WorkingColorWorkspaceBridge::restore_binding_options(
    const core::SessionWorkspaceEntry& entry) {
    register_working_color_workspace_types();

    WorkingColorWorkspaceBindingOptions options;
    if (!entry.metadata_json.empty()) {
        auto descriptor = deserialize_descriptor_json(entry.metadata_json);
        if (descriptor.ok()) {
            options = binding_options_from_descriptor(descriptor.value());
        } else {
            auto restore_metadata =
                deserialize_working_color_workspace_restore_metadata_json(
                    entry.metadata_json);
            if (restore_metadata.ok()) {
                options = binding_options_from_descriptor(restore_metadata.value());
            }
        }
    }

    if (!entry.binding_key.empty()) {
        options.binding_key = entry.binding_key;
    }
    if (!entry.display_name.empty()) {
        options.display_name = entry.display_name;
    }
    if (!entry.primary_path.empty()) {
        options.primary_path = normalize_optional_path(entry.primary_path);
    }
    if (!entry.recovery_path.empty()) {
        options.recovery_path = normalize_optional_path(entry.recovery_path);
    }
    if (!entry.module.empty()) {
        options.module = entry.module;
    }
    if (!entry.surface.empty()) {
        options.surface = entry.surface;
    }
    if (!entry.kind.empty()) {
        options.kind = entry.kind;
    }
    options.modified = entry.modified;
    options.restore_on_launch = entry.restore_on_launch;
    return normalize_binding_options(std::move(options));
}

Result<void> WorkingColorWorkspaceBridge::persist_workspace(
    const WorkingColorPipelineDocument& document,
    WorkingColorWorkspaceBindingOptions options) {
    register_working_color_workspace_types();

    auto descriptor = describe_document(document, std::move(options));
    if (!descriptor.ok()) {
        return descriptor.error();
    }
    return persist_document_from_descriptor(document, descriptor.value());
}

Result<void> WorkingColorWorkspaceBridge::sync_workspace(
    core::LifecycleKernel& lifecycle,
    const WorkingColorPipelineDocument& document,
    WorkingColorWorkspaceBindingOptions options) {
    register_working_color_workspace_types();

    auto descriptor = describe_document(document, std::move(options));
    if (!descriptor.ok()) {
        return descriptor.error();
    }

    if (has_persistable_copy(descriptor.value())) {
        HOLA_TRY(persist_document_from_descriptor(document, descriptor.value()));
    }

    auto document_json = document.serialize_json();
    if (!document_json.ok()) {
        return document_json.error();
    }

    WorkingColorWorkspaceRestoreMetadata metadata;
    metadata.descriptor = descriptor.value();
    metadata.document_json = std::move(document_json.value());
    auto entry = make_workspace_entry_from_restore_metadata(metadata);
    if (!entry.ok()) {
        return entry.error();
    }
    return lifecycle.upsert_workspace_entry(std::move(entry.value()));
}

Result<WorkingColorPipelineDocument> WorkingColorWorkspaceBridge::restore_document(
    const core::SessionWorkspaceEntry& entry,
    bool prefer_recovery) {
    register_working_color_workspace_types();

    auto descriptor_from_metadata = [&entry]()
        -> Result<std::optional<WorkingColorWorkspaceDescriptor>> {
        if (entry.metadata_json.empty() || is_blank_text(entry.metadata_json)) {
            return std::optional<WorkingColorWorkspaceDescriptor>{};
        }

        auto descriptor = WorkingColorWorkspaceBridge::deserialize_descriptor_json(
            entry.metadata_json);
        if (descriptor.ok()) {
            return std::optional<WorkingColorWorkspaceDescriptor>(std::move(descriptor.value()));
        }

        if (!looks_like_working_color_restore_metadata(entry.metadata_json)) {
            return std::optional<WorkingColorWorkspaceDescriptor>{};
        }

        auto metadata = deserialize_working_color_workspace_restore_metadata_record_json(
            entry.metadata_json);
        if (!metadata.ok()) {
            return metadata.error();
        }
        return std::optional<WorkingColorWorkspaceDescriptor>(std::move(metadata.value().descriptor));
    }();
    if (!descriptor_from_metadata.ok()) {
        return descriptor_from_metadata.error();
    }
    const auto workspace_descriptor = std::move(descriptor_from_metadata.value());

    auto options = restore_binding_options(entry);
    const std::string primary_path = options.primary_path;
    const std::string recovery_path = options.recovery_path;

    auto apply_workspace_descriptor =
        [&workspace_descriptor](WorkingColorPipelineDocument& document) -> Result<void> {
        if (!workspace_descriptor.has_value()) {
            return {};
        }

        const auto& descriptor = workspace_descriptor.value();
        if (!descriptor.document_id.is_nil() && document.id() != descriptor.document_id) {
            return Status::failed_precondition(
                "Working color workspace descriptor does not match restored document id",
                kWorkingColorWorkspaceDomain);
        }

        const auto merged_route = merge_lifecycle_route(
            document.lifecycle_route(),
            descriptor.lifecycle_route);
        if (lifecycle_route_has_identity(merged_route)) {
            document.set_lifecycle_route(merged_route);
        }
        return {};
    };

    auto try_load = [&](const std::string& candidate_path)
        -> Result<WorkingColorPipelineDocument> {
        if (candidate_path.empty() || !path::is_file(candidate_path)) {
            return Status::not_found(
                "Working color workspace file not found: " + candidate_path,
                kWorkingColorWorkspaceDomain);
        }
        auto loaded = WorkingColorWorkspaceBridge::load_document(candidate_path);
        if (!loaded.ok()) {
            return loaded.error();
        }
        auto document = std::move(loaded.value());
        HOLA_TRY(apply_workspace_descriptor(document));
        return document;
    };

    Status last_error = Status::not_found(
        "Working color workspace entry does not reference a readable document",
        kWorkingColorWorkspaceDomain);

    auto attempt = [&](const std::string& candidate_path)
        -> std::optional<WorkingColorPipelineDocument> {
        auto loaded = try_load(candidate_path);
        if (loaded.ok()) {
            return loaded.value();
        }
        last_error = loaded.error();
        return std::nullopt;
    };

    if (prefer_recovery) {
        if (auto restored = attempt(recovery_path); restored.has_value()) {
            return std::move(restored.value());
        }
        if (auto restored = attempt(primary_path); restored.has_value()) {
            return std::move(restored.value());
        }
    } else {
        if (auto restored = attempt(primary_path); restored.has_value()) {
            return std::move(restored.value());
        }
        if (auto restored = attempt(recovery_path); restored.has_value()) {
            return std::move(restored.value());
        }
    }

    if (!entry.metadata_json.empty() &&
        !is_blank_text(entry.metadata_json) &&
        looks_like_working_color_restore_metadata(entry.metadata_json)) {
        auto metadata =
            deserialize_working_color_workspace_restore_metadata_record_json(
                entry.metadata_json);
        if (!metadata.ok()) {
            return metadata.error();
        }
        if (!metadata.value().document_json.empty() &&
            !is_blank_text(metadata.value().document_json)) {
            auto restored =
                WorkingColorPipelineDocument::deserialize_json(
                    metadata.value().document_json);
            if (!restored.ok()) {
                return restored.error();
            }
            auto document = std::move(restored.value());
            HOLA_TRY(apply_workspace_descriptor(document));
            return document;
        }
    }

    return last_error;
}

void register_working_color_workspace_types() {
    static std::once_flag once;
    std::call_once(once, []() {
        register_working_color_pipeline_types();
        register_named_type<WorkingColorWorkspaceBindingOptions>(
            "hola.color.WorkingColorWorkspaceBindingOptions");
        register_named_type<WorkingColorWorkspaceDescriptor>(
            "hola.color.WorkingColorWorkspaceDescriptor");
        register_named_type<WorkingColorWorkspaceBridge>(
            "hola.color.WorkingColorWorkspaceBridge");
    });
}

} // namespace hola::color
