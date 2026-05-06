#include "hola/img/document_workspace_bridge.h"

#include "hola/core/file_io.h"
#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/core/object_registry.h"
#include "hola/core/path_utils.h"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <optional>
#include <utility>

namespace hola::img {

namespace {

using Token = JsonReader::Token;

constexpr char kImageDocumentWorkspaceDomain[] = "img.document_workspace_bridge";
const SemanticVersion kImageDocumentWorkspaceSchemaVersion{1, 10, 0};

i64 workspace_now_us() {
    using namespace std::chrono;
    return duration_cast<microseconds>(
        system_clock::now().time_since_epoch()).count();
}

std::string trim_copy(std::string_view text) {
    size_t begin = 0;
    while (begin < text.size() &&
           std::isspace(static_cast<unsigned char>(text[begin])) != 0) {
        ++begin;
    }

    size_t end = text.size();
    while (end > begin &&
           std::isspace(static_cast<unsigned char>(text[end - 1])) != 0) {
        --end;
    }

    return std::string(text.substr(begin, end - begin));
}

std::string lower_copy(std::string_view text) {
    std::string result;
    result.reserve(text.size());
    for (char ch : text) {
        result.push_back(static_cast<char>(
            std::tolower(static_cast<unsigned char>(ch))));
    }
    return result;
}

std::string normalize_actor(std::string actor) {
    actor = trim_copy(actor);
    return actor.empty() ? "system" : actor;
}

bool is_virtual_workspace_path(std::string_view path_value) {
    return path_value.find("://") != std::string_view::npos;
}

bool is_normalized_virtual_workspace_path(std::string_view path_value) {
    const auto scheme_sep = path_value.find(":/");
    if (scheme_sep == std::string_view::npos || scheme_sep == 0) {
        return false;
    }
    if (scheme_sep == 1 &&
        std::isalpha(static_cast<unsigned char>(path_value.front())) != 0) {
        return false;
    }
    if (scheme_sep + 2 < path_value.size() && path_value[scheme_sep + 2] == '/') {
        return false;
    }
    for (size_t index = 0; index < scheme_sep; ++index) {
        const unsigned char ch = static_cast<unsigned char>(path_value[index]);
        if (!(std::isalnum(ch) != 0 || ch == '+' || ch == '-' || ch == '.')) {
            return false;
        }
    }
    return true;
}

std::string normalize_optional_path(std::string path_value) {
    path_value = trim_copy(path_value);
    if (path_value.empty()) {
        return {};
    }
    if (is_virtual_workspace_path(path_value)) {
        return path_value;
    }
    if (is_normalized_virtual_workspace_path(path_value)) {
        const auto scheme_sep = path_value.find(":/");
        path_value.insert(scheme_sep + 1, "/");
        return path_value;
    }
    return path::normalize(path_value);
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

bool skip_if_nested(JsonReader& reader, Token tok) {
    if (tok == Token::ObjectBegin || tok == Token::ArrayBegin) {
        return reader.skip_value().ok();
    }
    return false;
}

template <typename Id>
std::string typed_id_to_string(const Id& id) {
    return id.is_nil() ? std::string{} : id.to_string();
}

std::string stable_id_to_string(const StableId& id) {
    return id.is_nil() ? std::string{} : id.to_string();
}

Result<void> expect_measurement_object(JsonReader& reader, std::string_view label) {
    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error(
            std::string(label) + ": expected object",
            kImageDocumentWorkspaceDomain);
    }
    return {};
}

Status serialize_measured_size(const MeasuredSize& size, JsonWriter& writer) {
    writer.begin_object();
    writer.write("width", size.width);
    writer.write("height", size.height);
    writer.write("unit", static_cast<i64>(size.unit));
    writer.end_object();
    return {};
}

Result<MeasuredSize> deserialize_measured_size(JsonReader& reader,
                                               std::string_view label) {
    HOLA_TRY(expect_measurement_object(reader, label));

    MeasuredSize size;
    while (true) {
        auto tok = reader.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error(
                std::string(label) + ": expected key",
                kImageDocumentWorkspaceDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "width" && tok == Token::Number) {
            size.width = reader.number_value();
        } else if (key == "height" && tok == Token::Number) {
            size.height = reader.number_value();
        } else if (key == "unit" && tok == Token::Number) {
            size.unit = static_cast<units::LengthUnit>(reader.integer_value());
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }

    if (!size.is_valid()) {
        return Status::parse_error(
            std::string(label) + ": invalid measured size",
            kImageDocumentWorkspaceDomain);
    }
    return size;
}

template <typename Id>
Result<Id> parse_typed_id_or_nil(std::string_view text, std::string_view field_name) {
    if (text.empty()) {
        return Id{};
    }
    auto parsed = Id::parse(text);
    if (!parsed.ok()) {
        return Status::parse_error(
            std::string("invalid typed id for ") + std::string(field_name),
            kImageDocumentWorkspaceDomain);
    }
    return parsed.value();
}

Result<StableId> parse_stable_id_or_nil(std::string_view text,
                                        std::string_view field_name) {
    if (text.empty()) {
        return StableId{};
    }
    auto parsed = StableId::parse(text, kImageDocumentWorkspaceDomain);
    if (!parsed.ok()) {
        return Status::parse_error(
            std::string("invalid stable id for ") + std::string(field_name),
            kImageDocumentWorkspaceDomain);
    }
    return parsed.value();
}

Result<SemanticVersion> parse_semantic_version(std::string_view text,
                                               std::string_view field_name) {
    auto parsed = SemanticVersion::parse(text, kImageDocumentWorkspaceDomain);
    if (!parsed.ok()) {
        return Status::parse_error(
            std::string("invalid semantic version for ") + std::string(field_name),
            kImageDocumentWorkspaceDomain);
    }
    return parsed.value();
}

std::string default_binding_key(const ImageDocument& document) {
    return "img.document." + document.id().to_string();
}

std::string default_canvas_binding_key(const CanvasRegion& canvas) {
    return "img.canvas." + canvas.id.to_string();
}

DocumentVersionDescriptor resolve_canvas_source_version_descriptor(
    const ImageDocument& document,
    const CanvasRegion& canvas) {
    if (canvas.source_version_id.is_nil()) {
        return {};
    }

    const auto& genealogy = document.genealogy();
    const auto& source_version = genealogy.source_version;
    if (source_version.is_valid() &&
        ((!genealogy.source_version_id.is_nil() &&
          canvas.source_version_id == genealogy.source_version_id) ||
         (!source_version.version_id.is_nil() &&
          canvas.source_version_id.raw() == source_version.version_id))) {
        return source_version;
    }

    DocumentVersionDescriptor descriptor;
    descriptor.version_id = canvas.source_version_id.raw();
    descriptor.lineage_id = canvas.source_version_lineage_id.is_nil()
        ? canvas.source_version_id.raw()
        : canvas.source_version_lineage_id;
    descriptor.parent_version_id = canvas.source_version_parent_version_id;
    descriptor.label = canvas.source_version_label;
    return descriptor;
}

struct CanvasSourceAssetDescriptor {
    std::string name;
    std::string path;
};

CanvasSourceAssetDescriptor resolve_canvas_source_asset_descriptor(
    const ImageDocument& document,
    const CanvasRegion& canvas,
    const AssetRegistry* asset_registry) {
    CanvasSourceAssetDescriptor descriptor;
    if (!canvas.source_asset_id.is_nil() && asset_registry != nullptr) {
        if (const auto* asset = asset_registry->find(canvas.source_asset_id)) {
            descriptor.name = asset->name;
            descriptor.path = asset->source_path;
        }
    }

    if (descriptor.name.empty()) {
        descriptor.name = canvas.source_asset_name;
    }
    if (descriptor.path.empty()) {
        descriptor.path = canvas.source_asset_path;
    }

    if (descriptor.name.empty() &&
        canvas.source_asset_id == document.genealogy().source_asset_id) {
        descriptor.name = document.genealogy().source_label;
    }
    if (descriptor.path.empty() &&
        canvas.source_asset_id == document.genealogy().source_asset_id) {
        descriptor.path = document.genealogy().source_path;
    }

    return descriptor;
}

bool canvas_uses_owner_source_asset_identity(
    const ImageCanvasWorkspaceDescriptor& descriptor) {
    if (!descriptor.source_asset_id.is_nil()) {
        return !descriptor.owner_source_asset_id.is_nil() &&
               descriptor.source_asset_id == descriptor.owner_source_asset_id;
    }
    if (!descriptor.source_frame_id.is_nil()) {
        return !descriptor.owner_source_frame_id.is_nil() &&
               descriptor.source_frame_id == descriptor.owner_source_frame_id;
    }
    if (!descriptor.source_version_id.is_nil()) {
        return !descriptor.owner_source_version_id.is_nil() &&
               descriptor.source_version_id == descriptor.owner_source_version_id;
    }
    if (!descriptor.source_version_lineage_id.is_nil()) {
        return !descriptor.owner_source_version_lineage_id.is_nil() &&
               descriptor.source_version_lineage_id ==
                   descriptor.owner_source_version_lineage_id;
    }
    return false;
}

bool canvas_uses_owner_source_version_identity(
    const ImageCanvasWorkspaceDescriptor& descriptor) {
    if (!descriptor.source_version_id.is_nil()) {
        return !descriptor.owner_source_version_id.is_nil() &&
               descriptor.source_version_id == descriptor.owner_source_version_id;
    }
    if (!descriptor.source_version_lineage_id.is_nil()) {
        return !descriptor.owner_source_version_lineage_id.is_nil() &&
               descriptor.source_version_lineage_id ==
                   descriptor.owner_source_version_lineage_id;
    }
    // Unknown source identity should not be treated as an owner-source match.
    return false;
}

void apply_canvas_source_text_fallbacks(ImageCanvasWorkspaceDescriptor& descriptor) {
    if (descriptor.source_asset_name.empty() &&
        canvas_uses_owner_source_asset_identity(descriptor)) {
        descriptor.source_asset_name = descriptor.owner_source_label;
    }
    if (descriptor.source_asset_path.empty() &&
        canvas_uses_owner_source_asset_identity(descriptor)) {
        descriptor.source_asset_path = descriptor.owner_source_path;
    }
    if (descriptor.source_version_label.empty() &&
        canvas_uses_owner_source_version_identity(descriptor)) {
        descriptor.source_version_label = descriptor.owner_source_version_label;
    }
}

void apply_document_boundaries(ImageDocumentWorkspaceDescriptor& descriptor,
                               const CanvasBoundaries& boundaries) {
    descriptor.document_boundaries = boundaries;
    descriptor.canvas_bounds = boundaries.canvas;
    descriptor.crop_bounds = boundaries.crop;
    descriptor.visible_bounds = boundaries.visible;
    descriptor.export_bounds = boundaries.export_region;
}

bool descriptor_has_document_boundaries(
    const ImageDocumentWorkspaceDescriptor& descriptor) {
    return !descriptor.document_boundaries.canvas.is_empty() ||
           !descriptor.document_boundaries.crop.is_empty() ||
           !descriptor.document_boundaries.visible.is_empty() ||
           !descriptor.document_boundaries.export_region.is_empty();
}

Result<void> normalize_document_boundaries(
    ImageDocumentWorkspaceDescriptor& descriptor) {
    CanvasBoundaries normalized = descriptor_has_document_boundaries(descriptor)
        ? descriptor.document_boundaries
        : CanvasBoundaries{descriptor.canvas_bounds,
                           descriptor.crop_bounds,
                           descriptor.visible_bounds,
                           descriptor.export_bounds};
    HOLA_TRY(normalized.validate_and_normalize());
    apply_document_boundaries(descriptor, normalized);
    return {};
}

void apply_canvas_boundaries(ImageCanvasWorkspaceDescriptor& descriptor,
                             const CanvasBoundaries& boundaries) {
    descriptor.canvas_boundaries = boundaries;
    descriptor.canvas_bounds = boundaries.canvas;
    descriptor.crop_bounds = boundaries.crop;
    descriptor.visible_bounds = boundaries.visible;
    descriptor.export_bounds = boundaries.export_region;
}

bool descriptor_has_canvas_boundaries(const ImageCanvasWorkspaceDescriptor& descriptor) {
    return !descriptor.canvas_boundaries.canvas.is_empty() ||
           !descriptor.canvas_boundaries.crop.is_empty() ||
           !descriptor.canvas_boundaries.visible.is_empty() ||
           !descriptor.canvas_boundaries.export_region.is_empty();
}

Result<void> normalize_canvas_boundaries(ImageCanvasWorkspaceDescriptor& descriptor) {
    CanvasBoundaries normalized = descriptor_has_canvas_boundaries(descriptor)
        ? descriptor.canvas_boundaries
        : CanvasBoundaries{descriptor.canvas_bounds,
                           descriptor.crop_bounds,
                           descriptor.visible_bounds,
                           descriptor.export_bounds};
    HOLA_TRY(normalized.validate_and_normalize());
    apply_canvas_boundaries(descriptor, normalized);
    return {};
}

ImageDocumentWorkspaceBindingOptions binding_options_from_descriptor(
    const ImageDocumentWorkspaceDescriptor& descriptor) {
    ImageDocumentWorkspaceBindingOptions options;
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

ImageCanvasWorkspaceBindingOptions binding_options_from_descriptor(
    const ImageCanvasWorkspaceDescriptor& descriptor) {
    ImageCanvasWorkspaceBindingOptions options;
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

ImageDocumentWorkspaceBindingOptions normalize_binding_options(
    ImageDocumentWorkspaceBindingOptions options) {
    options.binding_key = trim_copy(options.binding_key);
    options.display_name = trim_copy(options.display_name);
    options.primary_path = normalize_optional_path(std::move(options.primary_path));
    options.recovery_path = normalize_optional_path(std::move(options.recovery_path));
    options.module = trim_copy(options.module);
    options.surface = trim_copy(options.surface);
    options.kind = trim_copy(options.kind);
    options.actor = normalize_actor(std::move(options.actor));
    if (options.module.empty()) {
        options.module = "img";
    }
    if (options.surface.empty()) {
        options.surface = "hola.img.document";
    }
    if (options.kind.empty()) {
        options.kind = "image_document";
    }
    if (options.primary_path.empty() || is_virtual_workspace_path(options.primary_path)) {
        options.write_primary_copy = false;
    }
    if (options.recovery_path.empty() || is_virtual_workspace_path(options.recovery_path)) {
        options.write_recovery_copy = false;
    }
    return options;
}

ImageCanvasWorkspaceBindingOptions normalize_canvas_binding_options(
    ImageCanvasWorkspaceBindingOptions options) {
    options.binding_key = trim_copy(options.binding_key);
    options.display_name = trim_copy(options.display_name);
    options.primary_path = normalize_optional_path(std::move(options.primary_path));
    options.recovery_path = normalize_optional_path(std::move(options.recovery_path));
    options.module = trim_copy(options.module);
    options.surface = trim_copy(options.surface);
    options.kind = trim_copy(options.kind);
    options.actor = normalize_actor(std::move(options.actor));
    if (options.module.empty()) {
        options.module = "img";
    }
    if (options.surface.empty()) {
        options.surface = "hola.img.canvas";
    }
    if (options.kind.empty()) {
        options.kind = "image_canvas_region";
    }
    if (options.primary_path.empty() || is_virtual_workspace_path(options.primary_path)) {
        options.write_primary_copy = false;
    }
    if (options.recovery_path.empty() || is_virtual_workspace_path(options.recovery_path)) {
        options.write_recovery_copy = false;
    }
    return options;
}

struct ParsedDocumentWorkspaceEntry {
    ImageDocumentWorkspaceBindingOptions options;
    std::optional<ImageDocumentWorkspaceDescriptor> descriptor;
    ImageDocumentId document_id;
    std::optional<ImageDocumentId> alternate_document_id;
};

template <typename Id>
void merge_workspace_entry_id(Id& primary_id,
                              std::optional<Id>& alternate_id,
                              Id descriptor_id) {
    if (descriptor_id.is_nil()) {
        return;
    }
    if (primary_id.is_nil()) {
        primary_id = descriptor_id;
        return;
    }
    if (descriptor_id != primary_id) {
        alternate_id = descriptor_id;
    }
}

struct ParsedCanvasWorkspaceEntry {
    ImageCanvasWorkspaceBindingOptions options;
    std::optional<ImageCanvasWorkspaceDescriptor> descriptor;
    CanvasRegionId canvas_id;
    std::optional<CanvasRegionId> alternate_canvas_id;
    ImageDocumentId owner_document_id;
    std::string source_asset_name;
    std::string source_asset_path;
    std::string source_version_label;
};

ParsedDocumentWorkspaceEntry parse_document_workspace_entry(
    const core::SessionWorkspaceEntry& entry) {
    ParsedDocumentWorkspaceEntry parsed;
    parsed.document_id = ImageDocumentId(entry.entry_id);

    if (!entry.metadata_json.empty()) {
        auto descriptor =
            ImageDocumentWorkspaceBridge::deserialize_descriptor_json(entry.metadata_json);
        if (descriptor.ok()) {
            parsed.options = binding_options_from_descriptor(descriptor.value());
            merge_workspace_entry_id(parsed.document_id,
                                     parsed.alternate_document_id,
                                     descriptor.value().document_id);
            parsed.descriptor = std::move(descriptor.value());
        }
    }

    if (!entry.binding_key.empty()) {
        parsed.options.binding_key = entry.binding_key;
    }
    if (!entry.display_name.empty()) {
        parsed.options.display_name = entry.display_name;
    }
    if (!entry.primary_path.empty()) {
        parsed.options.primary_path = entry.primary_path;
    }
    if (!entry.recovery_path.empty()) {
        parsed.options.recovery_path = entry.recovery_path;
    }
    if (!entry.module.empty()) {
        parsed.options.module = entry.module;
    }
    if (!entry.surface.empty()) {
        parsed.options.surface = entry.surface;
    }
    if (!entry.kind.empty()) {
        parsed.options.kind = entry.kind;
    }
    parsed.options.modified = entry.modified;
    parsed.options.restore_on_launch = entry.restore_on_launch;
    parsed.options = normalize_binding_options(std::move(parsed.options));
    return parsed;
}

ParsedCanvasWorkspaceEntry parse_canvas_workspace_entry(
    const core::SessionWorkspaceEntry& entry) {
    ParsedCanvasWorkspaceEntry parsed;
    parsed.canvas_id = CanvasRegionId(entry.entry_id);

    if (!entry.metadata_json.empty()) {
        auto descriptor =
            ImageDocumentWorkspaceBridge::deserialize_canvas_descriptor_json(
                entry.metadata_json);
        if (descriptor.ok()) {
            parsed.options = binding_options_from_descriptor(descriptor.value());
            merge_workspace_entry_id(parsed.canvas_id,
                                     parsed.alternate_canvas_id,
                                     descriptor.value().canvas_id);
            parsed.owner_document_id = descriptor.value().owner_document_id;
            parsed.source_asset_name = descriptor.value().source_asset_name;
            parsed.source_asset_path = descriptor.value().source_asset_path;
            parsed.source_version_label = descriptor.value().source_version_label;
            parsed.descriptor = std::move(descriptor.value());
        }
    }

    if (!entry.binding_key.empty()) {
        parsed.options.binding_key = entry.binding_key;
    }
    if (!entry.display_name.empty()) {
        parsed.options.display_name = entry.display_name;
    }
    if (!entry.primary_path.empty()) {
        parsed.options.primary_path = entry.primary_path;
    }
    if (!entry.recovery_path.empty()) {
        parsed.options.recovery_path = entry.recovery_path;
    }
    if (!entry.module.empty()) {
        parsed.options.module = entry.module;
    }
    if (!entry.surface.empty()) {
        parsed.options.surface = entry.surface;
    }
    if (!entry.kind.empty()) {
        parsed.options.kind = entry.kind;
    }
    parsed.options.modified = entry.modified;
    parsed.options.restore_on_launch = entry.restore_on_launch;
    parsed.options = normalize_canvas_binding_options(std::move(parsed.options));
    return parsed;
}

ImageDocumentWorkspaceDescriptor owner_document_descriptor_from_canvas_descriptor(
    const ImageCanvasWorkspaceDescriptor& descriptor) {
    ImageDocumentWorkspaceDescriptor owner_descriptor;
    owner_descriptor.document_id = descriptor.owner_document_id;
    owner_descriptor.parent_document_id = descriptor.owner_parent_document_id;
    owner_descriptor.project_id = descriptor.project_id;
    owner_descriptor.source_asset_id = descriptor.owner_source_asset_id;
    owner_descriptor.source_frame_id = descriptor.owner_source_frame_id;
    owner_descriptor.source_version_id = descriptor.owner_source_version_id;
    owner_descriptor.source_version_lineage_id =
        descriptor.owner_source_version_lineage_id;
    owner_descriptor.source_version_parent_version_id =
        descriptor.owner_source_version_parent_version_id;
    owner_descriptor.output_version_id = descriptor.owner_output_version_id;
    owner_descriptor.output_version_lineage_id =
        descriptor.owner_output_version_lineage_id;
    owner_descriptor.output_version_parent_version_id =
        descriptor.owner_output_version_parent_version_id;
    owner_descriptor.schema_version = descriptor.schema_version;
    owner_descriptor.binding_key = descriptor.binding_key;
    owner_descriptor.display_name = descriptor.document_name.empty()
        ? descriptor.display_name
        : descriptor.document_name;
    owner_descriptor.primary_path = descriptor.primary_path;
    owner_descriptor.recovery_path = descriptor.recovery_path;
    owner_descriptor.module = descriptor.module;
    owner_descriptor.surface = "hola.img.document";
    owner_descriptor.kind = "image_document";
    owner_descriptor.actor = descriptor.actor;
    owner_descriptor.document_name = descriptor.document_name;
    owner_descriptor.source_label = descriptor.owner_source_label;
    owner_descriptor.source_path = descriptor.owner_source_path;
    owner_descriptor.source_version_label = descriptor.owner_source_version_label;
    owner_descriptor.size_semantics = descriptor.owner_size_semantics;
    owner_descriptor.resolution = descriptor.owner_resolution;
    apply_document_boundaries(owner_descriptor, descriptor.owner_document_boundaries);
    owner_descriptor.document_boundaries_explicit =
        descriptor.owner_document_boundaries_explicit;
    owner_descriptor.lifecycle_route = descriptor.lifecycle_route;
    owner_descriptor.revision = descriptor.revision;
    owner_descriptor.created_at_us = descriptor.created_at_us;
    owner_descriptor.modified_at_us = descriptor.modified_at_us;
    owner_descriptor.canvas_count = descriptor.owner_canvas_count;
    owner_descriptor.ancestor_count = descriptor.owner_ancestor_count;
    owner_descriptor.archived_output_version_count =
        descriptor.owner_archived_output_version_count;
    owner_descriptor.modified = descriptor.modified;
    owner_descriptor.restore_on_launch = descriptor.restore_on_launch;
    owner_descriptor.write_primary_copy = descriptor.write_primary_copy;
    owner_descriptor.write_recovery_copy = descriptor.write_recovery_copy;
    owner_descriptor.export_ready = descriptor.owner_export_ready;
    owner_descriptor.heavyweight_governance =
        descriptor.owner_heavyweight_governance;
    owner_descriptor.lifecycle_bound = descriptor.lifecycle_bound;
    owner_descriptor.project_bound = descriptor.project_bound;
    owner_descriptor.timeline_bound = descriptor.timeline_bound;
    owner_descriptor.history_bound = descriptor.history_bound;
    owner_descriptor.delivery_bound = descriptor.delivery_bound;
    owner_descriptor.document_state = descriptor.owner_document_state;
    owner_descriptor.governance_tier = descriptor.owner_governance_tier;
    owner_descriptor.governance_health = descriptor.owner_governance_health;
    return owner_descriptor;
}

std::shared_ptr<ImageDocument> find_registered_document(ImageDocumentId document_id) {
    if (document_id.is_nil()) {
        return nullptr;
    }
    return ObjectRegistry::instance().find<ImageDocument>(document_id.raw());
}

bool pixel_rects_equal(const PixelRect& a, const PixelRect& b);
bool matches_normalized_text(std::string_view a, std::string_view b);

bool same_document_size_semantics(const DocumentSizeSemantics& a,
                                  const DocumentSizeSemantics& b) {
    return a.default_length_unit == b.default_length_unit &&
           a.default_measurement_geometry == b.default_measurement_geometry;
}

bool same_document_resolution(const DocumentResolution& a,
                              const DocumentResolution& b) {
    return a.dpi_x == b.dpi_x &&
           a.dpi_y == b.dpi_y &&
           a.bit_depth == b.bit_depth &&
           a.pixel_aspect_num == b.pixel_aspect_num &&
           a.pixel_aspect_den == b.pixel_aspect_den &&
           a.pixel_format == b.pixel_format &&
           a.color_space == b.color_space &&
           a.transfer == b.transfer &&
           a.tile_width == b.tile_width &&
           a.tile_height == b.tile_height &&
           a.tiled_storage == b.tiled_storage &&
           a.premultiplied_alpha == b.premultiplied_alpha;
}

struct OutputVersionRestoreMatchScore {
    i32 score = 0;
    i32 identity_matches = 0;
    bool current = false;
};

OutputVersionRestoreMatchScore score_document_output_version_restore_candidate(
    const ImageDocumentWorkspaceDescriptor& descriptor,
    const ImageDocument& candidate,
    const DocumentVersionDescriptor& version,
    bool current) {
    OutputVersionRestoreMatchScore result;
    result.current = current;

    auto add_identity_match = [&](bool condition, i32 points) {
        if (!condition) {
            return;
        }
        result.score += points;
        ++result.identity_matches;
    };

    add_identity_match(!descriptor.output_version_id.is_nil() &&
                           descriptor.output_version_id.raw() == version.version_id,
                       160);
    add_identity_match(!descriptor.output_version_lineage_id.is_nil() &&
                           descriptor.output_version_lineage_id == version.lineage_id,
                       128);
    add_identity_match(
        !descriptor.output_version_parent_version_id.is_nil() &&
            descriptor.output_version_parent_version_id == version.parent_version_id,
        96);

    const std::string_view label = version.label.empty()
        ? std::string_view(candidate.genealogy().output_label)
        : std::string_view(version.label);
    if (matches_normalized_text(descriptor.output_label, label)) {
        result.score += current ? 64 : 48;
    }
    if (current && result.score > 0) {
        result.score += 16;
    }

    return result;
}

OutputVersionRestoreMatchScore best_document_output_version_restore_match(
    const ImageDocumentWorkspaceDescriptor& descriptor,
    const ImageDocument& candidate) {
    auto best = score_document_output_version_restore_candidate(descriptor,
                                                                candidate,
                                                                candidate.genealogy().output_version,
                                                                true);
    auto is_better_match = [](const OutputVersionRestoreMatchScore& lhs,
                              const OutputVersionRestoreMatchScore& rhs) {
        if (lhs.identity_matches != rhs.identity_matches) {
            return lhs.identity_matches > rhs.identity_matches;
        }
        if (lhs.score != rhs.score) {
            return lhs.score > rhs.score;
        }
        return lhs.current && !rhs.current;
    };

    for (const auto& archived_version : candidate.archived_output_versions()) {
        auto scored = score_document_output_version_restore_candidate(descriptor,
                                                                      candidate,
                                                                      archived_version,
                                                                      false);
        if (is_better_match(scored, best)) {
            best = scored;
        }
    }

    return best;
}

struct DocumentRestoreCandidateScore {
    i32 score = 0;
    i32 identity_matches = 0;
};

DocumentRestoreCandidateScore score_document_restore_candidate(
    const ImageDocumentWorkspaceDescriptor& descriptor,
    const ImageDocument& candidate) {
    DocumentRestoreCandidateScore result;
    const auto& genealogy = candidate.genealogy();

    auto add_identity_match = [&](bool condition, i32 points) {
        if (!condition) {
            return;
        }
        result.score += points;
        ++result.identity_matches;
    };

    if (matches_normalized_text(descriptor.document_name, candidate.name())) {
        result.score += 160;
    }
    if (!descriptor.project_id.is_nil() &&
        descriptor.project_id == candidate.project_id()) {
        result.score += 96;
    }

    add_identity_match(!descriptor.parent_document_id.is_nil() &&
                           descriptor.parent_document_id == genealogy.parent_document_id,
                       192);
    add_identity_match(!descriptor.source_asset_id.is_nil() &&
                           descriptor.source_asset_id == genealogy.source_asset_id,
                       192);
    add_identity_match(!descriptor.source_frame_id.is_nil() &&
                           descriptor.source_frame_id == genealogy.source_frame_id,
                       160);
    add_identity_match(!descriptor.source_version_id.is_nil() &&
                           descriptor.source_version_id == genealogy.source_version_id,
                       192);
    add_identity_match(!descriptor.source_version_lineage_id.is_nil() &&
                           descriptor.source_version_lineage_id ==
                               genealogy.source_version.lineage_id,
                       128);
    add_identity_match(
        !descriptor.source_version_parent_version_id.is_nil() &&
            descriptor.source_version_parent_version_id ==
                genealogy.source_version.parent_version_id,
        96);

    const auto output_version_match =
        best_document_output_version_restore_match(descriptor, candidate);
    result.score += output_version_match.score;
    result.identity_matches += output_version_match.identity_matches;

    if (matches_normalized_text(descriptor.source_label, genealogy.source_label)) {
        result.score += 64;
    }
    if (matches_normalized_text(descriptor.source_path, genealogy.source_path)) {
        result.score += 96;
    }
    if (matches_normalized_text(descriptor.source_version_label,
                                genealogy.source_version.label.empty()
                                    ? genealogy.source_version_label
                                    : genealogy.source_version.label)) {
        result.score += 64;
    }

    if (pixel_rects_equal(descriptor.canvas_bounds, candidate.canvas_bounds())) {
        result.score += 64;
    }
    if (pixel_rects_equal(descriptor.crop_bounds, candidate.crop_bounds())) {
        result.score += 64;
    }
    if (pixel_rects_equal(descriptor.visible_bounds, candidate.visible_bounds())) {
        result.score += 64;
    }
    if (pixel_rects_equal(descriptor.export_bounds, candidate.export_bounds())) {
        result.score += 64;
    }
    if (descriptor.canvas_count > 0 &&
        descriptor.canvas_count == static_cast<i64>(candidate.canvases().size())) {
        result.score += 32;
    }
    if (descriptor.dependency_count > 0 &&
        descriptor.dependency_count ==
            static_cast<i64>(candidate.dependencies().size())) {
        result.score += 16;
    }
    if (descriptor.archived_output_version_count >= 0 &&
        descriptor.archived_output_version_count ==
            static_cast<i64>(candidate.archived_output_versions().size())) {
        result.score += 16;
    }
    if (same_document_size_semantics(descriptor.size_semantics,
                                     candidate.size_semantics())) {
        result.score += 32;
    }
    if (same_document_resolution(descriptor.resolution, candidate.resolution())) {
        result.score += 48;
    }
    if (descriptor.document_state == candidate.state()) {
        result.score += 16;
    }

    const auto& lifecycle_route = candidate.lifecycle_route();
    if (descriptor.lifecycle_bound && lifecycle_route.is_bound()) {
        result.score += 8;
    }
    if (descriptor.project_bound && lifecycle_route.has_project_binding()) {
        result.score += 8;
    }
    if (descriptor.timeline_bound && lifecycle_route.has_timeline_binding()) {
        result.score += 8;
    }
    if (descriptor.history_bound && lifecycle_route.has_history_binding()) {
        result.score += 8;
    }
    if (descriptor.delivery_bound && lifecycle_route.has_delivery_binding()) {
        result.score += 8;
    }

    return result;
}

bool matches_document_restore_descriptor(const ImageDocumentWorkspaceDescriptor& descriptor,
                                         const std::shared_ptr<ImageDocument>& candidate) {
    if (candidate == nullptr) {
        return false;
    }

    const auto scored = score_document_restore_candidate(descriptor, *candidate);
    if (scored.score >= 768) {
        return true;
    }
    if (scored.identity_matches >= 2 && scored.score >= 320) {
        return true;
    }
    return scored.identity_matches >= 1 && scored.score >= 512;
}

Result<std::shared_ptr<ImageDocument>> restore_document_from_workspace_paths(
    const std::string& primary_path,
    const std::string& recovery_path,
    bool prefer_recovery,
    ImageDocumentId expected_document_id = {},
    ImageDocumentId alternate_document_id = {},
    const ImageDocumentWorkspaceDescriptor* expected_descriptor = nullptr) {
    auto try_load = [](const std::string& candidate_path)
        -> Result<std::shared_ptr<ImageDocument>> {
        if (candidate_path.empty() || !path::is_file(candidate_path)) {
            return Status::not_found(
                "image document workspace file not found: " + candidate_path,
                kImageDocumentWorkspaceDomain);
        }
        return ImageDocumentWorkspaceBridge::load_document(candidate_path);
    };

    Status last_error = Status::not_found(
        "image document workspace entry does not reference a readable document",
        kImageDocumentWorkspaceDomain);
    const auto matches_expected_document =
        [&](const std::shared_ptr<ImageDocument>& document) {
            if (document == nullptr) {
                return false;
            }
            if (expected_document_id.is_nil() && alternate_document_id.is_nil()) {
                return expected_descriptor == nullptr ||
                       matches_document_restore_descriptor(*expected_descriptor,
                                                           document);
            }
            if ((!expected_document_id.is_nil() &&
                 document->id() == expected_document_id) ||
                (!alternate_document_id.is_nil() &&
                 document->id() == alternate_document_id)) {
                return true;
            }
            return expected_descriptor != nullptr &&
                   matches_document_restore_descriptor(*expected_descriptor, document);
        };

    auto attempt = [&](const std::string& candidate_path)
        -> std::optional<std::shared_ptr<ImageDocument>> {
        auto loaded = try_load(candidate_path);
        if (loaded.ok()) {
            if (!matches_expected_document(loaded.value())) {
                last_error = Status::not_found(
                    "image document workspace restored a different document",
                    kImageDocumentWorkspaceDomain);
                return std::nullopt;
            }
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

    if (auto registered = find_registered_document(expected_document_id);
        registered != nullptr) {
        return registered;
    }
    if (!alternate_document_id.is_nil() &&
        alternate_document_id != expected_document_id) {
        if (auto registered = find_registered_document(alternate_document_id);
            registered != nullptr) {
            return registered;
        }
    }

    return last_error;
}

bool pixel_rects_equal(const PixelRect& a, const PixelRect& b) {
    return a.x == b.x &&
           a.y == b.y &&
           a.width == b.width &&
           a.height == b.height;
}

bool matches_normalized_text(std::string_view a, std::string_view b) {
    if (a.empty() || b.empty()) {
        return false;
    }
    return lower_copy(trim_copy(a)) == lower_copy(trim_copy(b));
}

bool canvas_descriptor_has_hierarchy_context(
    const ImageCanvasWorkspaceDescriptor& descriptor) {
    return descriptor.schema_version >= SemanticVersion{1, 10, 0};
}

struct CanvasRestoreCandidateScore {
    i32 score = 0;
    i32 identity_matches = 0;
    i32 source_context_matches = 0;
    i32 structural_matches = 0;
    bool name_match = false;
};

bool canvas_restore_score_is_better(const CanvasRestoreCandidateScore& candidate,
                                    const CanvasRestoreCandidateScore& current_best) {
    if (candidate.score != current_best.score) {
        return candidate.score > current_best.score;
    }
    if (candidate.identity_matches != current_best.identity_matches) {
        return candidate.identity_matches > current_best.identity_matches;
    }
    if (candidate.source_context_matches != current_best.source_context_matches) {
        return candidate.source_context_matches > current_best.source_context_matches;
    }
    if (candidate.structural_matches != current_best.structural_matches) {
        return candidate.structural_matches > current_best.structural_matches;
    }
    if (candidate.name_match != current_best.name_match) {
        return candidate.name_match && !current_best.name_match;
    }
    return false;
}

bool canvas_restore_score_is_equivalent(const CanvasRestoreCandidateScore& a,
                                        const CanvasRestoreCandidateScore& b) {
    return a.score == b.score &&
           a.identity_matches == b.identity_matches &&
           a.source_context_matches == b.source_context_matches &&
           a.structural_matches == b.structural_matches &&
           a.name_match == b.name_match;
}

CanvasRestoreCandidateScore score_canvas_restore_candidate(
    const ImageCanvasWorkspaceDescriptor& descriptor,
    const ImageCanvasSearchResult& candidate) {
    CanvasRestoreCandidateScore result;

    auto add_identity_match = [&](bool condition, i32 points) {
        if (!condition) {
            return;
        }
        result.score += points;
        ++result.identity_matches;
    };
    auto add_source_context_match = [&](bool condition, i32 points) {
        if (!condition) {
            return;
        }
        result.score += points;
        ++result.source_context_matches;
    };
    auto add_structural_match = [&](bool condition, i32 points) {
        if (!condition) {
            return;
        }
        result.score += points;
        ++result.structural_matches;
    };

    if (matches_normalized_text(descriptor.canvas_name, candidate.canvas_name)) {
        result.score += 1024;
        result.name_match = true;
    }
    add_source_context_match(matches_normalized_text(descriptor.source_version_label,
                                                     candidate.source_version_label),
                             128);
    add_identity_match(!descriptor.source_version_id.is_nil() &&
                           descriptor.source_version_id == candidate.source_version_id,
                       512);
    add_identity_match(
        !descriptor.source_version_lineage_id.is_nil() &&
            descriptor.source_version_lineage_id == candidate.source_version_lineage_id,
        256);
    add_identity_match(!descriptor.source_asset_id.is_nil() &&
                           descriptor.source_asset_id == candidate.source_asset_id,
                       192);
    add_source_context_match(matches_normalized_text(descriptor.source_asset_path,
                                                     candidate.source_asset_path),
                             96);
    add_source_context_match(matches_normalized_text(descriptor.source_asset_name,
                                                     candidate.source_asset_name),
                             64);
    add_identity_match(!descriptor.source_frame_id.is_nil() &&
                           descriptor.source_frame_id == candidate.source_frame_id,
                       160);
    add_identity_match(
        !descriptor.source_version_parent_version_id.is_nil() &&
            descriptor.source_version_parent_version_id ==
                candidate.source_version_parent_version_id,
        128);
    if (!descriptor.owner_output_version_id.is_nil() &&
        descriptor.owner_output_version_id == candidate.owner_output_version_id) {
        result.score += 96;
    }
    if (!descriptor.owner_output_version_lineage_id.is_nil() &&
        descriptor.owner_output_version_lineage_id ==
            candidate.owner_output_version_lineage_id) {
        result.score += 72;
    }
    if (!descriptor.owner_output_version_parent_version_id.is_nil() &&
        descriptor.owner_output_version_parent_version_id ==
            candidate.owner_output_version_parent_version_id) {
        result.score += 48;
    }
    add_structural_match(matches_normalized_text(descriptor.usage, candidate.usage),
                         32);
    if (matches_normalized_text(descriptor.document_name, candidate.document_name)) {
        result.score += 16;
    }
    add_structural_match(pixel_rects_equal(descriptor.canvas_bounds,
                                           candidate.canvas_bounds),
                         64);
    add_structural_match(pixel_rects_equal(descriptor.crop_bounds,
                                           candidate.crop_bounds),
                         48);
    add_structural_match(pixel_rects_equal(descriptor.visible_bounds,
                                           candidate.visible_bounds),
                         48);
    add_structural_match(pixel_rects_equal(descriptor.export_bounds,
                                           candidate.export_bounds),
                         48);
    add_structural_match(descriptor.dependency_count > 0 &&
                             descriptor.dependency_count == candidate.dependency_count,
                         16);
    add_structural_match(descriptor.order == candidate.order, 8);
    add_structural_match(descriptor.enabled == candidate.enabled, 4);
    add_structural_match(descriptor.locked == candidate.locked, 4);
    if (canvas_descriptor_has_hierarchy_context(descriptor)) {
        add_structural_match(descriptor.parent_canvas_id == candidate.parent_canvas_id,
                             48);
        add_structural_match(descriptor.layer_role == candidate.layer_role, 32);
        add_structural_match(descriptor.root_canvas == candidate.root_canvas, 24);
    }

    return result;
}

std::optional<CanvasRegionId> resolve_canvas_id_from_candidates(
    const std::vector<ImageCanvasSearchResult>& candidates,
    const ImageCanvasWorkspaceDescriptor& descriptor) {
    const ImageCanvasSearchResult* best = nullptr;
    CanvasRestoreCandidateScore best_score;
    bool has_best = false;
    i32 best_count = 0;
    for (const auto& candidate : candidates) {
        const auto score = score_canvas_restore_candidate(descriptor, candidate);
        if (!has_best || canvas_restore_score_is_better(score, best_score)) {
            best = &candidate;
            best_score = score;
            best_count = 1;
            has_best = true;
        } else if (canvas_restore_score_is_equivalent(score, best_score)) {
            ++best_count;
        }
    }

    if (best == nullptr || best_score.score < 160 || best_count > 1) {
        return std::nullopt;
    }

    // Canvas remap should require real canvas evidence, not just a strong name hit.
    if (best_score.identity_matches == 0 &&
        (best_score.source_context_matches == 0 ||
         best_score.structural_matches == 0) &&
        !best_score.name_match) {
        return std::nullopt;
    }
    if (best_score.identity_matches == 0 &&
        (best_score.source_context_matches == 0 ||
         best_score.structural_matches == 0)) {
        return std::nullopt;
    }

    return best->canvas_id;
}

std::optional<CanvasRegionId> resolve_canvas_id_from_descriptor(
    const std::shared_ptr<ImageDocument>& document,
    const ImageCanvasWorkspaceDescriptor& descriptor) {
    if (document == nullptr) {
        return std::nullopt;
    }

    const bool was_registered =
        ObjectRegistry::instance().contains(document->id().raw());
    ImageDocumentRepository repository;
    if (!repository.upsert(document).ok()) {
        return std::nullopt;
    }

    const auto cleanup_registration = [&]() {
        if (!was_registered) {
            (void) repository.erase(document->id());
        }
    };

    const bool include_archived_owner_document =
        document->state() == DocumentState::Archived;
    const bool include_invalidated_owner_document =
        document->state() == DocumentState::Invalidated;

    bool filter_current_output_version = false;
    if (!descriptor.owner_output_version_id.is_nil() ||
        !descriptor.owner_output_version_lineage_id.is_nil() ||
        !descriptor.owner_output_version_parent_version_id.is_nil()) {
        ImageDocumentVersionQuery version_query;
        version_query.owner_document_id = document->id();
        version_query.include_archived_owner_documents =
            include_archived_owner_document;
        version_query.include_invalidated_owner_documents =
            include_invalidated_owner_document;
        version_query.sort = SearchSort::ModifiedDesc;
        if (!descriptor.owner_output_version_id.is_nil()) {
            version_query.version_id = descriptor.owner_output_version_id.raw();
        }
        if (!descriptor.owner_output_version_lineage_id.is_nil()) {
            version_query.lineage_id = descriptor.owner_output_version_lineage_id;
        }
        if (!descriptor.owner_output_version_parent_version_id.is_nil()) {
            version_query.parent_version_id =
                descriptor.owner_output_version_parent_version_id;
        }

        const auto versions = repository.search_versions(version_query);
        filter_current_output_version = std::any_of(
            versions.begin(),
            versions.end(),
            [](const ImageDocumentVersionSearchResult& version) {
                return version.scope == DocumentVersionScope::OutputCurrent;
            });
    }

    ImageCanvasQuery canvas_query;
    canvas_query.project_id = descriptor.project_id.is_nil()
        ? document->project_id()
        : descriptor.project_id;
    canvas_query.owner_document_id = document->id();
    canvas_query.owner_parent_document_id = descriptor.owner_parent_document_id;
    canvas_query.include_archived_owner_documents = include_archived_owner_document;
    canvas_query.include_invalidated_owner_documents =
        include_invalidated_owner_document;
    canvas_query.sort = SearchSort::ModifiedDesc;
    const bool has_source_identity_filters =
        !descriptor.source_asset_id.is_nil() ||
        !descriptor.source_frame_id.is_nil() ||
        !descriptor.source_version_id.is_nil() ||
        !descriptor.source_version_lineage_id.is_nil() ||
        !descriptor.source_version_parent_version_id.is_nil();
    const bool has_hierarchy_filters =
        canvas_descriptor_has_hierarchy_context(descriptor);
    if (!descriptor.source_asset_id.is_nil()) {
        canvas_query.source_asset_id = descriptor.source_asset_id;
    }
    if (!descriptor.source_frame_id.is_nil()) {
        canvas_query.source_frame_id = descriptor.source_frame_id;
    }
    if (!descriptor.source_version_id.is_nil()) {
        canvas_query.source_version_id = descriptor.source_version_id;
    }
    if (!descriptor.source_version_lineage_id.is_nil()) {
        canvas_query.source_version_lineage_id = descriptor.source_version_lineage_id;
    }
    if (!descriptor.source_version_parent_version_id.is_nil()) {
        canvas_query.source_version_parent_version_id =
            descriptor.source_version_parent_version_id;
    }
    if (has_hierarchy_filters) {
        canvas_query.parent_canvas_id = descriptor.parent_canvas_id;
        canvas_query.layer_role = descriptor.layer_role;
        canvas_query.root_canvas = descriptor.root_canvas;
    }
    if (filter_current_output_version &&
        !descriptor.owner_output_version_id.is_nil()) {
        canvas_query.owner_output_version_id = descriptor.owner_output_version_id;
    }
    if (filter_current_output_version &&
        !descriptor.owner_output_version_lineage_id.is_nil()) {
        canvas_query.owner_output_version_lineage_id =
            descriptor.owner_output_version_lineage_id;
    }
    if (filter_current_output_version &&
        !descriptor.owner_output_version_parent_version_id.is_nil()) {
        canvas_query.owner_output_version_parent_version_id =
            descriptor.owner_output_version_parent_version_id;
    }
    auto try_resolve_canvas = [&](const ImageCanvasQuery& query) {
        return resolve_canvas_id_from_candidates(repository.search_canvases(query),
                                                 descriptor);
    };
    auto clear_source_identity_filters = [](ImageCanvasQuery& query) {
        query.source_asset_id = StableId{};
        query.source_frame_id = SourceFrameId{};
        query.source_version_id = SourceVersionId{};
        query.source_version_lineage_id = StableId{};
        query.source_version_parent_version_id = StableId{};
    };
    auto clear_hierarchy_filters = [](ImageCanvasQuery& query) {
        query.parent_canvas_id = CanvasRegionId{};
        query.layer_role.reset();
        query.root_canvas.reset();
    };
    auto use_current_owner_context = [&](ImageCanvasQuery query) {
        query.project_id = document->project_id();
        query.owner_parent_document_id = document->genealogy().parent_document_id;
        return query;
    };
    const bool has_stale_owner_context_filters =
        (!descriptor.project_id.is_nil() &&
         descriptor.project_id != document->project_id()) ||
        (!descriptor.owner_parent_document_id.is_nil() &&
         descriptor.owner_parent_document_id !=
             document->genealogy().parent_document_id);

    // Descriptor text often lags behind renamed canvases or custom workspace labels.
    // Keep candidate collection broad and disambiguate with restore scoring instead.
    auto resolved_canvas_id = try_resolve_canvas(canvas_query);
    if (!resolved_canvas_id.has_value() && has_stale_owner_context_filters) {
        // The owner document is already restored; stale project/parent context
        // should not prevent resolving a canvas within that document.
        resolved_canvas_id = try_resolve_canvas(
            use_current_owner_context(canvas_query));
    }
    if (!resolved_canvas_id.has_value() && has_hierarchy_filters) {
        ImageCanvasQuery fallback_query = canvas_query;
        clear_hierarchy_filters(fallback_query);
        resolved_canvas_id = try_resolve_canvas(fallback_query);
        if (!resolved_canvas_id.has_value() && has_stale_owner_context_filters) {
            resolved_canvas_id = try_resolve_canvas(
                use_current_owner_context(fallback_query));
        }
    }
    if (!resolved_canvas_id.has_value() && has_source_identity_filters) {
        ImageCanvasQuery fallback_query = canvas_query;
        clear_source_identity_filters(fallback_query);
        resolved_canvas_id = try_resolve_canvas(fallback_query);
        if (!resolved_canvas_id.has_value() && has_stale_owner_context_filters) {
            resolved_canvas_id = try_resolve_canvas(
                use_current_owner_context(fallback_query));
        }
        if (!resolved_canvas_id.has_value() && has_hierarchy_filters) {
            clear_hierarchy_filters(fallback_query);
            resolved_canvas_id = try_resolve_canvas(fallback_query);
            if (!resolved_canvas_id.has_value() && has_stale_owner_context_filters) {
                resolved_canvas_id = try_resolve_canvas(
                    use_current_owner_context(fallback_query));
            }
        }
    }
    cleanup_registration();
    return resolved_canvas_id;
}

Result<DocumentState> parse_document_state(std::string_view text) {
    const std::string value = lower_copy(trim_copy(text));
    if (value == "draft") {
        return DocumentState::Draft;
    }
    if (value == "review") {
        return DocumentState::Review;
    }
    if (value == "approved") {
        return DocumentState::Approved;
    }
    if (value == "locked") {
        return DocumentState::Locked;
    }
    if (value == "archived") {
        return DocumentState::Archived;
    }
    if (value == "invalidated") {
        return DocumentState::Invalidated;
    }
    return Status::parse_error("unknown image document state",
                               kImageDocumentWorkspaceDomain);
}

Result<CanvasLayerRole> parse_canvas_layer_role(std::string_view text) {
    const std::string value = lower_copy(trim_copy(text));
    if (value == "content") {
        return CanvasLayerRole::Content;
    }
    if (value == "group") {
        return CanvasLayerRole::Group;
    }
    if (value == "mask") {
        return CanvasLayerRole::Mask;
    }
    if (value == "reference") {
        return CanvasLayerRole::Reference;
    }
    if (value == "output") {
        return CanvasLayerRole::Output;
    }
    return Status::parse_error("unknown image canvas layer role",
                               kImageDocumentWorkspaceDomain);
}

Result<GovernanceTier> parse_governance_tier(std::string_view text) {
    const std::string value = lower_copy(trim_copy(text));
    if (value == "lightweight") {
        return GovernanceTier::Lightweight;
    }
    if (value == "managed") {
        return GovernanceTier::Managed;
    }
    if (value == "elevated") {
        return GovernanceTier::Elevated;
    }
    if (value == "strict") {
        return GovernanceTier::Strict;
    }
    return Status::parse_error("unknown image governance tier",
                               kImageDocumentWorkspaceDomain);
}

Result<GovernanceHealth> parse_governance_health(std::string_view text) {
    const std::string value = lower_copy(trim_copy(text));
    if (value == "nominal") {
        return GovernanceHealth::Nominal;
    }
    if (value == "attention_needed") {
        return GovernanceHealth::AttentionNeeded;
    }
    if (value == "blocked") {
        return GovernanceHealth::Blocked;
    }
    return Status::parse_error("unknown image governance health",
                               kImageDocumentWorkspaceDomain);
}

Result<void> expect_object_begin(JsonReader& reader, std::string_view label) {
    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error(
            std::string(label) + ": expected object",
            kImageDocumentWorkspaceDomain);
    }
    return {};
}

Status serialize_lifecycle_anchor(const node::LifecycleAnchor& anchor,
                                  JsonWriter& writer) {
    writer.begin_object();
    writer.write("kind", static_cast<i64>(anchor.kind));
    writer.write("object_id", stable_id_to_string(anchor.object_id));
    writer.write("interface_name", std::string_view(anchor.interface_name));
    writer.write("external_locator", std::string_view(anchor.external_locator));
    writer.end_object();
    return {};
}

Result<node::LifecycleAnchor> deserialize_lifecycle_anchor(JsonReader& reader,
                                                           std::string_view label) {
    HOLA_TRY(expect_object_begin(reader, label));

    node::LifecycleAnchor anchor;
    while (true) {
        auto tok = reader.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error(
                std::string(label) + ": expected key",
                kImageDocumentWorkspaceDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "kind" && tok == Token::Number) {
            anchor.kind = static_cast<node::ObjectKind>(reader.integer_value());
        } else if (key == "object_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            anchor.object_id = parsed.value();
        } else if (key == "interface_name" && tok == Token::String) {
            anchor.interface_name = std::string(reader.string_value());
        } else if (key == "external_locator" && tok == Token::String) {
            anchor.external_locator = std::string(reader.string_value());
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }

    if (anchor.is_valid()) {
        HOLA_TRY(anchor.validate());
    }
    return anchor;
}

Status serialize_lifecycle_route(const node::ObjectLifecycleRoute& route,
                                 JsonWriter& writer) {
    writer.begin_object();
    writer.key("project");
    serialize_lifecycle_anchor(route.project, writer);
    writer.key("timeline");
    serialize_lifecycle_anchor(route.timeline, writer);
    writer.key("history");
    serialize_lifecycle_anchor(route.history, writer);
    writer.key("delivery");
    serialize_lifecycle_anchor(route.delivery, writer);
    writer.end_object();
    return {};
}

Result<node::ObjectLifecycleRoute> deserialize_lifecycle_route(JsonReader& reader) {
    HOLA_TRY(expect_object_begin(reader, "ImageDocumentWorkspaceDescriptor.lifecycle_route"));

    node::ObjectLifecycleRoute route;
    while (true) {
        auto tok = reader.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error(
                "image document workspace lifecycle route expected key",
                kImageDocumentWorkspaceDomain);
        }

        std::string key(reader.string_value());
        if (key == "project") {
            auto anchor = deserialize_lifecycle_anchor(
                reader,
                "ImageDocumentWorkspaceDescriptor.lifecycle_route.project");
            if (!anchor.ok()) {
                return anchor.error();
            }
            route.project = anchor.value();
        } else if (key == "timeline") {
            auto anchor = deserialize_lifecycle_anchor(
                reader,
                "ImageDocumentWorkspaceDescriptor.lifecycle_route.timeline");
            if (!anchor.ok()) {
                return anchor.error();
            }
            route.timeline = anchor.value();
        } else if (key == "history") {
            auto anchor = deserialize_lifecycle_anchor(
                reader,
                "ImageDocumentWorkspaceDescriptor.lifecycle_route.history");
            if (!anchor.ok()) {
                return anchor.error();
            }
            route.history = anchor.value();
        } else if (key == "delivery") {
            auto anchor = deserialize_lifecycle_anchor(
                reader,
                "ImageDocumentWorkspaceDescriptor.lifecycle_route.delivery");
            if (!anchor.ok()) {
                return anchor.error();
            }
            route.delivery = anchor.value();
        } else {
            reader.skip_value();
        }
    }

    HOLA_TRY(route.validate());
    return route;
}

void write_descriptor(JsonWriter& writer,
                      const ImageDocumentWorkspaceDescriptor& descriptor) {
    writer.begin_object();
    writer.write("document_id", typed_id_to_string(descriptor.document_id));
    writer.write("project_id", typed_id_to_string(descriptor.project_id));
    writer.write("source_asset_id", stable_id_to_string(descriptor.source_asset_id));
    writer.write("source_frame_id", typed_id_to_string(descriptor.source_frame_id));
    writer.write("source_version_id", typed_id_to_string(descriptor.source_version_id));
    writer.write("source_version_lineage_id",
                 stable_id_to_string(descriptor.source_version_lineage_id));
    writer.write("source_version_parent_version_id",
                 stable_id_to_string(descriptor.source_version_parent_version_id));
    writer.write("output_version_id", typed_id_to_string(descriptor.output_version_id));
    writer.write("output_version_lineage_id",
                 stable_id_to_string(descriptor.output_version_lineage_id));
    writer.write("output_version_parent_version_id",
                 stable_id_to_string(descriptor.output_version_parent_version_id));
    writer.write("parent_document_id", typed_id_to_string(descriptor.parent_document_id));
    writer.write("schema_version", descriptor.schema_version.to_string());
    writer.write("binding_key", descriptor.binding_key);
    writer.write("display_name", descriptor.display_name);
    writer.write("primary_path", descriptor.primary_path);
    writer.write("recovery_path", descriptor.recovery_path);
    writer.write("module", descriptor.module);
    writer.write("surface", descriptor.surface);
    writer.write("kind", descriptor.kind);
    writer.write("actor", descriptor.actor);
    writer.write("document_name", descriptor.document_name);
    writer.write("source_label", descriptor.source_label);
    writer.write("source_version_label", descriptor.source_version_label);
    writer.write("output_label", descriptor.output_label);
    writer.write("source_path", descriptor.source_path);
    writer.write("document_state", document_state_name(descriptor.document_state));
    writer.write("governance_tier", governance_tier_name(descriptor.governance_tier));
    writer.write("governance_health", governance_health_name(descriptor.governance_health));
    writer.key("size_semantics");
    descriptor.size_semantics.serialize(writer);
    writer.key("resolution");
    descriptor.resolution.serialize(writer);
    writer.key("document_boundaries");
    descriptor.document_boundaries.serialize(writer);
    writer.write("document_boundaries_explicit",
                 descriptor.document_boundaries_explicit);
    writer.key("lifecycle_route");
    serialize_lifecycle_route(descriptor.lifecycle_route, writer);
    writer.key("canvas_bounds");
    descriptor.canvas_bounds.serialize(writer);
    writer.key("crop_bounds");
    descriptor.crop_bounds.serialize(writer);
    writer.key("visible_bounds");
    descriptor.visible_bounds.serialize(writer);
    writer.key("export_bounds");
    descriptor.export_bounds.serialize(writer);
    writer.key("canvas_semantic_size");
    serialize_measured_size(descriptor.canvas_semantic_size, writer);
    writer.key("crop_semantic_size");
    serialize_measured_size(descriptor.crop_semantic_size, writer);
    writer.key("visible_semantic_size");
    serialize_measured_size(descriptor.visible_semantic_size, writer);
    writer.key("export_semantic_size");
    serialize_measured_size(descriptor.export_semantic_size, writer);
    writer.write("revision", descriptor.revision);
    writer.write("created_at_us", descriptor.created_at_us);
    writer.write("modified_at_us", descriptor.modified_at_us);
    writer.write("ancestor_count", descriptor.ancestor_count);
    writer.write("archived_output_version_count", descriptor.archived_output_version_count);
    writer.write("journal_count", descriptor.journal_count);
    writer.write("recovery_snapshot_count", descriptor.recovery_snapshot_count);
    writer.write("canvas_count", descriptor.canvas_count);
    writer.write("active_canvas_count", descriptor.active_canvas_count);
    writer.write("dependency_count", descriptor.dependency_count);
    writer.write("unresolved_required_dependencies",
                 descriptor.unresolved_required_dependencies);
    writer.write("unresolved_optional_dependencies",
                 descriptor.unresolved_optional_dependencies);
    writer.write("external_locator_dependencies",
                 descriptor.external_locator_dependencies);
    writer.write("dangling_canvas_dependency_references",
                 descriptor.dangling_canvas_dependency_references);
    writer.write("estimated_working_set_bytes", descriptor.estimated_working_set_bytes);
    writer.write("projected_recovery_bytes", descriptor.projected_recovery_bytes);
    writer.write("projected_export_bytes", descriptor.projected_export_bytes);
    writer.write("peak_canvas_area_pixels", descriptor.peak_canvas_area_pixels);
    writer.write("lineage_node_count", descriptor.lineage_node_count);
    writer.write("lineage_edge_count", descriptor.lineage_edge_count);
    writer.write("lineage_depth", descriptor.lineage_depth);
    writer.write("modified", descriptor.modified);
    writer.write("restore_on_launch", descriptor.restore_on_launch);
    writer.write("write_primary_copy", descriptor.write_primary_copy);
    writer.write("write_recovery_copy", descriptor.write_recovery_copy);
    writer.write("export_ready", descriptor.export_ready);
    writer.write("heavyweight_governance", descriptor.heavyweight_governance);
    writer.write("lifecycle_bound", descriptor.lifecycle_bound);
    writer.write("project_bound", descriptor.project_bound);
    writer.write("timeline_bound", descriptor.timeline_bound);
    writer.write("history_bound", descriptor.history_bound);
    writer.write("delivery_bound", descriptor.delivery_bound);
    writer.end_object();
}

void write_canvas_descriptor(JsonWriter& writer,
                             const ImageCanvasWorkspaceDescriptor& descriptor) {
    writer.begin_object();
    writer.write("canvas_id", typed_id_to_string(descriptor.canvas_id));
    writer.write("parent_canvas_id", typed_id_to_string(descriptor.parent_canvas_id));
    writer.write("owner_document_id", typed_id_to_string(descriptor.owner_document_id));
    writer.write("owner_parent_document_id",
                 typed_id_to_string(descriptor.owner_parent_document_id));
    writer.write("project_id", typed_id_to_string(descriptor.project_id));
    writer.write("owner_source_asset_id",
                 stable_id_to_string(descriptor.owner_source_asset_id));
    writer.write("owner_source_frame_id",
                 typed_id_to_string(descriptor.owner_source_frame_id));
    writer.write("owner_source_version_id",
                 typed_id_to_string(descriptor.owner_source_version_id));
    writer.write("owner_source_version_lineage_id",
                 stable_id_to_string(descriptor.owner_source_version_lineage_id));
    writer.write("owner_source_version_parent_version_id",
                 stable_id_to_string(descriptor.owner_source_version_parent_version_id));
    writer.write("owner_source_label", descriptor.owner_source_label);
    writer.write("owner_source_path", descriptor.owner_source_path);
    writer.write("owner_source_version_label",
                 descriptor.owner_source_version_label);
    writer.write("source_asset_id", stable_id_to_string(descriptor.source_asset_id));
    writer.write("source_asset_name", descriptor.source_asset_name);
    writer.write("source_asset_path", descriptor.source_asset_path);
    writer.write("source_frame_id", typed_id_to_string(descriptor.source_frame_id));
    writer.write("source_version_id", typed_id_to_string(descriptor.source_version_id));
    writer.write("source_version_lineage_id",
                 stable_id_to_string(descriptor.source_version_lineage_id));
    writer.write("source_version_parent_version_id",
                 stable_id_to_string(descriptor.source_version_parent_version_id));
    writer.write("owner_output_version_id",
                 typed_id_to_string(descriptor.owner_output_version_id));
    writer.write("owner_output_version_lineage_id",
                 stable_id_to_string(descriptor.owner_output_version_lineage_id));
    writer.write("owner_output_version_parent_version_id",
                 stable_id_to_string(descriptor.owner_output_version_parent_version_id));
    writer.write("schema_version", descriptor.schema_version.to_string());
    writer.write("binding_key", descriptor.binding_key);
    writer.write("display_name", descriptor.display_name);
    writer.write("primary_path", descriptor.primary_path);
    writer.write("recovery_path", descriptor.recovery_path);
    writer.write("module", descriptor.module);
    writer.write("surface", descriptor.surface);
    writer.write("kind", descriptor.kind);
    writer.write("actor", descriptor.actor);
    writer.write("document_name", descriptor.document_name);
    writer.write("canvas_name", descriptor.canvas_name);
    writer.write("usage", descriptor.usage);
    writer.write("source_version_label", descriptor.source_version_label);
    writer.write("layer_role", static_cast<i64>(descriptor.layer_role));
    writer.key("owner_size_semantics");
    descriptor.owner_size_semantics.serialize(writer);
    writer.key("owner_resolution");
    descriptor.owner_resolution.serialize(writer);
    writer.key("owner_document_boundaries");
    descriptor.owner_document_boundaries.serialize(writer);
    writer.write("owner_document_boundaries_explicit",
                 descriptor.owner_document_boundaries_explicit);
    writer.key("lifecycle_route");
    serialize_lifecycle_route(descriptor.lifecycle_route, writer);
    writer.key("canvas_boundaries");
    descriptor.canvas_boundaries.serialize(writer);
    writer.key("canvas_bounds");
    descriptor.canvas_bounds.serialize(writer);
    writer.key("crop_bounds");
    descriptor.crop_bounds.serialize(writer);
    writer.key("visible_bounds");
    descriptor.visible_bounds.serialize(writer);
    writer.key("export_bounds");
    descriptor.export_bounds.serialize(writer);
    writer.key("canvas_semantic_size");
    serialize_measured_size(descriptor.canvas_semantic_size, writer);
    writer.key("crop_semantic_size");
    serialize_measured_size(descriptor.crop_semantic_size, writer);
    writer.key("visible_semantic_size");
    serialize_measured_size(descriptor.visible_semantic_size, writer);
    writer.key("export_semantic_size");
    serialize_measured_size(descriptor.export_semantic_size, writer);
    writer.write("order", descriptor.order);
    writer.write("dependency_count", descriptor.dependency_count);
    writer.write("revision", descriptor.revision);
    writer.write("created_at_us", descriptor.created_at_us);
    writer.write("modified_at_us", descriptor.modified_at_us);
    writer.write("owner_canvas_count", descriptor.owner_canvas_count);
    writer.write("owner_ancestor_count", descriptor.owner_ancestor_count);
    writer.write("owner_archived_output_version_count",
                 descriptor.owner_archived_output_version_count);
    writer.write("enabled", descriptor.enabled);
    writer.write("locked", descriptor.locked);
    writer.write("root_canvas", descriptor.root_canvas);
    writer.write("modified", descriptor.modified);
    writer.write("restore_on_launch", descriptor.restore_on_launch);
    writer.write("write_primary_copy", descriptor.write_primary_copy);
    writer.write("write_recovery_copy", descriptor.write_recovery_copy);
    writer.write("owner_export_ready", descriptor.owner_export_ready);
    writer.write("owner_heavyweight_governance",
                 descriptor.owner_heavyweight_governance);
    writer.write("lifecycle_bound", descriptor.lifecycle_bound);
    writer.write("project_bound", descriptor.project_bound);
    writer.write("timeline_bound", descriptor.timeline_bound);
    writer.write("history_bound", descriptor.history_bound);
    writer.write("delivery_bound", descriptor.delivery_bound);
    writer.write("owner_document_state",
                 static_cast<i64>(descriptor.owner_document_state));
    writer.write("owner_governance_tier",
                 static_cast<i64>(descriptor.owner_governance_tier));
    writer.write("owner_governance_health",
                 static_cast<i64>(descriptor.owner_governance_health));
    writer.end_object();
}

Result<ImageDocumentWorkspaceDescriptor> read_descriptor(JsonReader& reader) {
    ImageDocumentWorkspaceDescriptor descriptor;
    while (true) {
        auto tok = reader.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error(
                "image document workspace descriptor expected key",
                kImageDocumentWorkspaceDomain);
        }

        std::string key(reader.string_value());
        if (key == "resolution") {
            auto resolution = DocumentResolution::deserialize(reader);
            if (!resolution.ok()) {
                return resolution.error();
            }
            descriptor.resolution = resolution.value();
            continue;
        }
        if (key == "document_boundaries") {
            auto boundaries = CanvasBoundaries::deserialize(reader);
            if (!boundaries.ok()) {
                return boundaries.error();
            }
            descriptor.document_boundaries = boundaries.value();
            continue;
        }
        if (key == "size_semantics") {
            auto size_semantics = DocumentSizeSemantics::deserialize(reader);
            if (!size_semantics.ok()) {
                return size_semantics.error();
            }
            descriptor.size_semantics = size_semantics.value();
            continue;
        }
        if (key == "lifecycle_route") {
            auto route = deserialize_lifecycle_route(reader);
            if (!route.ok()) {
                return route.error();
            }
            descriptor.lifecycle_route = route.value();
            continue;
        }
        if (key == "resolution") {
            auto resolution = DocumentResolution::deserialize(reader);
            if (!resolution.ok()) {
                return resolution.error();
            }
            descriptor.resolution = resolution.value();
            continue;
        }
        if (key == "document_boundaries") {
            auto boundaries = CanvasBoundaries::deserialize(reader);
            if (!boundaries.ok()) {
                return boundaries.error();
            }
            descriptor.document_boundaries = boundaries.value();
            continue;
        }
        if (key == "size_semantics") {
            auto size_semantics = DocumentSizeSemantics::deserialize(reader);
            if (!size_semantics.ok()) {
                return size_semantics.error();
            }
            descriptor.size_semantics = size_semantics.value();
            continue;
        }
        if (key == "canvas_bounds") {
            auto rect = PixelRect::deserialize(reader);
            if (!rect.ok()) {
                return rect.error();
            }
            descriptor.canvas_bounds = rect.value();
            continue;
        }
        if (key == "crop_bounds") {
            auto rect = PixelRect::deserialize(reader);
            if (!rect.ok()) {
                return rect.error();
            }
            descriptor.crop_bounds = rect.value();
            continue;
        }
        if (key == "visible_bounds") {
            auto rect = PixelRect::deserialize(reader);
            if (!rect.ok()) {
                return rect.error();
            }
            descriptor.visible_bounds = rect.value();
            continue;
        }
        if (key == "export_bounds") {
            auto rect = PixelRect::deserialize(reader);
            if (!rect.ok()) {
                return rect.error();
            }
            descriptor.export_bounds = rect.value();
            continue;
        }
        if (key == "canvas_semantic_size") {
            auto size = deserialize_measured_size(reader, key);
            if (!size.ok()) {
                return size.error();
            }
            descriptor.canvas_semantic_size = size.value();
            continue;
        }
        if (key == "crop_semantic_size") {
            auto size = deserialize_measured_size(reader, key);
            if (!size.ok()) {
                return size.error();
            }
            descriptor.crop_semantic_size = size.value();
            continue;
        }
        if (key == "visible_semantic_size") {
            auto size = deserialize_measured_size(reader, key);
            if (!size.ok()) {
                return size.error();
            }
            descriptor.visible_semantic_size = size.value();
            continue;
        }
        if (key == "export_semantic_size") {
            auto size = deserialize_measured_size(reader, key);
            if (!size.ok()) {
                return size.error();
            }
            descriptor.export_semantic_size = size.value();
            continue;
        }

        tok = reader.next();
        if (key == "document_id" && tok == Token::String) {
            auto parsed = parse_typed_id_or_nil<ImageDocumentId>(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.document_id = parsed.value();
        } else if (key == "project_id" && tok == Token::String) {
            auto parsed = parse_typed_id_or_nil<ProjectId>(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.project_id = parsed.value();
        } else if (key == "owner_source_asset_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.source_asset_id = parsed.value();
        } else if (key == "owner_source_frame_id" && tok == Token::String) {
            auto parsed =
                parse_typed_id_or_nil<SourceFrameId>(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.source_frame_id = parsed.value();
        } else if (key == "owner_source_version_id" && tok == Token::String) {
            auto parsed =
                parse_typed_id_or_nil<SourceVersionId>(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.source_version_id = parsed.value();
        } else if (key == "owner_source_version_lineage_id" &&
                   tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.source_version_lineage_id = parsed.value();
        } else if (key == "owner_source_version_parent_version_id" &&
                   tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.source_version_parent_version_id = parsed.value();
        } else if (key == "owner_source_label" && tok == Token::String) {
            descriptor.source_label = std::string(reader.string_value());
        } else if (key == "owner_source_path" && tok == Token::String) {
            descriptor.source_path = std::string(reader.string_value());
        } else if (key == "owner_source_version_label" &&
                   tok == Token::String) {
            descriptor.source_version_label = std::string(reader.string_value());
        } else if (key == "source_asset_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.source_asset_id = parsed.value();
        } else if (key == "source_frame_id" && tok == Token::String) {
            auto parsed = parse_typed_id_or_nil<SourceFrameId>(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.source_frame_id = parsed.value();
        } else if (key == "source_version_id" && tok == Token::String) {
            auto parsed = parse_typed_id_or_nil<SourceVersionId>(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.source_version_id = parsed.value();
        } else if (key == "source_version_lineage_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.source_version_lineage_id = parsed.value();
        } else if (key == "source_version_parent_version_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.source_version_parent_version_id = parsed.value();
        } else if (key == "output_version_id" && tok == Token::String) {
            auto parsed = parse_typed_id_or_nil<OutputVersionId>(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.output_version_id = parsed.value();
        } else if (key == "output_version_lineage_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.output_version_lineage_id = parsed.value();
        } else if (key == "output_version_parent_version_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.output_version_parent_version_id = parsed.value();
        } else if (key == "parent_document_id" && tok == Token::String) {
            auto parsed = parse_typed_id_or_nil<ImageDocumentId>(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.parent_document_id = parsed.value();
        } else if (key == "schema_version" && tok == Token::String) {
            auto parsed = parse_semantic_version(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.schema_version = parsed.value();
        } else if (key == "binding_key" && tok == Token::String) {
            descriptor.binding_key = std::string(reader.string_value());
        } else if (key == "display_name" && tok == Token::String) {
            descriptor.display_name = std::string(reader.string_value());
        } else if (key == "primary_path" && tok == Token::String) {
            descriptor.primary_path = normalize_optional_path(std::string(reader.string_value()));
        } else if (key == "recovery_path" && tok == Token::String) {
            descriptor.recovery_path = normalize_optional_path(std::string(reader.string_value()));
        } else if (key == "module" && tok == Token::String) {
            descriptor.module = std::string(reader.string_value());
        } else if (key == "surface" && tok == Token::String) {
            descriptor.surface = std::string(reader.string_value());
        } else if (key == "kind" && tok == Token::String) {
            descriptor.kind = std::string(reader.string_value());
        } else if (key == "actor" && tok == Token::String) {
            descriptor.actor = std::string(reader.string_value());
        } else if (key == "document_name" && tok == Token::String) {
            descriptor.document_name = std::string(reader.string_value());
        } else if (key == "source_label" && tok == Token::String) {
            descriptor.source_label = std::string(reader.string_value());
        } else if (key == "source_version_label" && tok == Token::String) {
            descriptor.source_version_label = std::string(reader.string_value());
        } else if (key == "output_label" && tok == Token::String) {
            descriptor.output_label = std::string(reader.string_value());
        } else if (key == "source_path" && tok == Token::String) {
            descriptor.source_path = std::string(reader.string_value());
        } else if (key == "document_state") {
            if (tok == Token::String) {
                auto parsed = parse_document_state(reader.string_value());
                if (!parsed.ok()) {
                    return parsed.error();
                }
                descriptor.document_state = parsed.value();
            } else if (tok == Token::Number) {
                descriptor.document_state =
                    static_cast<DocumentState>(reader.integer_value());
            } else if (!skip_if_nested(reader, tok)) {
                continue;
            }
        } else if (key == "governance_tier") {
            if (tok == Token::String) {
                auto parsed = parse_governance_tier(reader.string_value());
                if (!parsed.ok()) {
                    return parsed.error();
                }
                descriptor.governance_tier = parsed.value();
            } else if (tok == Token::Number) {
                descriptor.governance_tier =
                    static_cast<GovernanceTier>(reader.integer_value());
            } else if (!skip_if_nested(reader, tok)) {
                continue;
            }
        } else if (key == "governance_health") {
            if (tok == Token::String) {
                auto parsed = parse_governance_health(reader.string_value());
                if (!parsed.ok()) {
                    return parsed.error();
                }
                descriptor.governance_health = parsed.value();
            } else if (tok == Token::Number) {
                descriptor.governance_health =
                    static_cast<GovernanceHealth>(reader.integer_value());
            } else if (!skip_if_nested(reader, tok)) {
                continue;
            }
        } else if (key == "revision" && tok == Token::Number) {
            descriptor.revision = reader.integer_value();
        } else if (key == "created_at_us" && tok == Token::Number) {
            descriptor.created_at_us = reader.integer_value();
        } else if (key == "modified_at_us" && tok == Token::Number) {
            descriptor.modified_at_us = reader.integer_value();
        } else if (key == "ancestor_count" && tok == Token::Number) {
            descriptor.ancestor_count = reader.integer_value();
        } else if (key == "archived_output_version_count" && tok == Token::Number) {
            descriptor.archived_output_version_count = reader.integer_value();
        } else if (key == "journal_count" && tok == Token::Number) {
            descriptor.journal_count = reader.integer_value();
        } else if (key == "recovery_snapshot_count" && tok == Token::Number) {
            descriptor.recovery_snapshot_count = reader.integer_value();
        } else if (key == "canvas_count" && tok == Token::Number) {
            descriptor.canvas_count = reader.integer_value();
        } else if (key == "active_canvas_count" && tok == Token::Number) {
            descriptor.active_canvas_count = reader.integer_value();
        } else if (key == "dependency_count" && tok == Token::Number) {
            descriptor.dependency_count = reader.integer_value();
        } else if (key == "unresolved_required_dependencies" && tok == Token::Number) {
            descriptor.unresolved_required_dependencies = reader.integer_value();
        } else if (key == "unresolved_optional_dependencies" && tok == Token::Number) {
            descriptor.unresolved_optional_dependencies = reader.integer_value();
        } else if (key == "external_locator_dependencies" && tok == Token::Number) {
            descriptor.external_locator_dependencies = reader.integer_value();
        } else if (key == "dangling_canvas_dependency_references" && tok == Token::Number) {
            descriptor.dangling_canvas_dependency_references = reader.integer_value();
        } else if (key == "estimated_working_set_bytes" && tok == Token::Number) {
            descriptor.estimated_working_set_bytes = reader.integer_value();
        } else if (key == "projected_recovery_bytes" && tok == Token::Number) {
            descriptor.projected_recovery_bytes = reader.integer_value();
        } else if (key == "projected_export_bytes" && tok == Token::Number) {
            descriptor.projected_export_bytes = reader.integer_value();
        } else if (key == "peak_canvas_area_pixels" && tok == Token::Number) {
            descriptor.peak_canvas_area_pixels = reader.integer_value();
        } else if (key == "lineage_node_count" && tok == Token::Number) {
            descriptor.lineage_node_count = reader.integer_value();
        } else if (key == "lineage_edge_count" && tok == Token::Number) {
            descriptor.lineage_edge_count = reader.integer_value();
        } else if (key == "lineage_depth" && tok == Token::Number) {
            descriptor.lineage_depth = reader.integer_value();
        } else if (key == "modified" && tok == Token::Bool) {
            descriptor.modified = reader.bool_value();
        } else if (key == "restore_on_launch" && tok == Token::Bool) {
            descriptor.restore_on_launch = reader.bool_value();
        } else if (key == "write_primary_copy" && tok == Token::Bool) {
            descriptor.write_primary_copy = reader.bool_value();
        } else if (key == "write_recovery_copy" && tok == Token::Bool) {
            descriptor.write_recovery_copy = reader.bool_value();
        } else if (key == "document_boundaries_explicit" && tok == Token::Bool) {
            descriptor.document_boundaries_explicit = reader.bool_value();
        } else if (key == "export_ready" && tok == Token::Bool) {
            descriptor.export_ready = reader.bool_value();
        } else if (key == "heavyweight_governance" && tok == Token::Bool) {
            descriptor.heavyweight_governance = reader.bool_value();
        } else if (key == "lifecycle_bound" && tok == Token::Bool) {
            descriptor.lifecycle_bound = reader.bool_value();
        } else if (key == "project_bound" && tok == Token::Bool) {
            descriptor.project_bound = reader.bool_value();
        } else if (key == "timeline_bound" && tok == Token::Bool) {
            descriptor.timeline_bound = reader.bool_value();
        } else if (key == "history_bound" && tok == Token::Bool) {
            descriptor.history_bound = reader.bool_value();
        } else if (key == "delivery_bound" && tok == Token::Bool) {
            descriptor.delivery_bound = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }

    descriptor.binding_key = trim_copy(descriptor.binding_key);
    descriptor.display_name = trim_copy(descriptor.display_name);
    descriptor.primary_path = normalize_optional_path(std::move(descriptor.primary_path));
    descriptor.recovery_path = normalize_optional_path(std::move(descriptor.recovery_path));
    descriptor.module = trim_copy(descriptor.module);
    descriptor.surface = trim_copy(descriptor.surface);
    descriptor.kind = trim_copy(descriptor.kind);
    descriptor.actor = normalize_actor(std::move(descriptor.actor));
    descriptor.document_name = trim_copy(descriptor.document_name);
    descriptor.source_label = trim_copy(descriptor.source_label);
    descriptor.source_version_label = trim_copy(descriptor.source_version_label);
    descriptor.output_label = trim_copy(descriptor.output_label);
    descriptor.source_path = trim_copy(descriptor.source_path);
    if (descriptor.primary_path.empty() || is_virtual_workspace_path(descriptor.primary_path)) {
        descriptor.write_primary_copy = false;
    }
    if (descriptor.recovery_path.empty() || is_virtual_workspace_path(descriptor.recovery_path)) {
        descriptor.write_recovery_copy = false;
    }
    if (!descriptor.size_semantics.is_valid()) {
        return Status::parse_error(
            "invalid image document workspace size semantics",
            kImageDocumentWorkspaceDomain);
    }
    auto normalize_status = normalize_document_boundaries(descriptor);
    if (!normalize_status.ok()) {
        return normalize_status.error().with_context(
            "image_document_workspace_descriptor");
    }
    return descriptor;
}

Result<ImageCanvasWorkspaceDescriptor> read_canvas_descriptor(JsonReader& reader) {
    ImageCanvasWorkspaceDescriptor descriptor;
    bool has_parent_canvas_id = false;
    bool has_layer_role = false;
    bool has_root_canvas = false;
    while (true) {
        auto tok = reader.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error(
                "image canvas workspace descriptor expected key",
                kImageDocumentWorkspaceDomain);
        }

        std::string key(reader.string_value());
        if (key == "owner_size_semantics") {
            auto size_semantics = DocumentSizeSemantics::deserialize(reader);
            if (!size_semantics.ok()) {
                return size_semantics.error();
            }
            descriptor.owner_size_semantics = size_semantics.value();
            continue;
        }
        if (key == "owner_resolution") {
            auto resolution = DocumentResolution::deserialize(reader);
            if (!resolution.ok()) {
                return resolution.error();
            }
            descriptor.owner_resolution = resolution.value();
            continue;
        }
        if (key == "owner_document_boundaries") {
            auto boundaries = CanvasBoundaries::deserialize(reader);
            if (!boundaries.ok()) {
                return boundaries.error();
            }
            descriptor.owner_document_boundaries = boundaries.value();
            continue;
        }
        if (key == "lifecycle_route") {
            auto route = deserialize_lifecycle_route(reader);
            if (!route.ok()) {
                return route.error();
            }
            descriptor.lifecycle_route = route.value();
            continue;
        }
        if (key == "canvas_boundaries") {
            auto bounds = CanvasBoundaries::deserialize(reader);
            if (!bounds.ok()) {
                return bounds.error();
            }
            descriptor.canvas_boundaries = bounds.value();
            continue;
        }
        if (key == "canvas_bounds") {
            auto bounds = PixelRect::deserialize(reader);
            if (!bounds.ok()) {
                return bounds.error();
            }
            descriptor.canvas_bounds = bounds.value();
            continue;
        }
        if (key == "crop_bounds") {
            auto bounds = PixelRect::deserialize(reader);
            if (!bounds.ok()) {
                return bounds.error();
            }
            descriptor.crop_bounds = bounds.value();
            continue;
        }
        if (key == "visible_bounds") {
            auto bounds = PixelRect::deserialize(reader);
            if (!bounds.ok()) {
                return bounds.error();
            }
            descriptor.visible_bounds = bounds.value();
            continue;
        }
        if (key == "export_bounds") {
            auto bounds = PixelRect::deserialize(reader);
            if (!bounds.ok()) {
                return bounds.error();
            }
            descriptor.export_bounds = bounds.value();
            continue;
        }
        if (key == "canvas_semantic_size") {
            auto size = deserialize_measured_size(reader, key);
            if (!size.ok()) {
                return size.error();
            }
            descriptor.canvas_semantic_size = size.value();
            continue;
        }
        if (key == "crop_semantic_size") {
            auto size = deserialize_measured_size(reader, key);
            if (!size.ok()) {
                return size.error();
            }
            descriptor.crop_semantic_size = size.value();
            continue;
        }
        if (key == "visible_semantic_size") {
            auto size = deserialize_measured_size(reader, key);
            if (!size.ok()) {
                return size.error();
            }
            descriptor.visible_semantic_size = size.value();
            continue;
        }
        if (key == "export_semantic_size") {
            auto size = deserialize_measured_size(reader, key);
            if (!size.ok()) {
                return size.error();
            }
            descriptor.export_semantic_size = size.value();
            continue;
        }

        tok = reader.next();
        if (key == "canvas_id" && tok == Token::String) {
            auto parsed = parse_typed_id_or_nil<CanvasRegionId>(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.canvas_id = parsed.value();
        } else if (key == "parent_canvas_id" && tok == Token::String) {
            auto parsed = parse_typed_id_or_nil<CanvasRegionId>(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.parent_canvas_id = parsed.value();
            has_parent_canvas_id = true;
        } else if (key == "owner_document_id" && tok == Token::String) {
            auto parsed =
                parse_typed_id_or_nil<ImageDocumentId>(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.owner_document_id = parsed.value();
        } else if (key == "owner_parent_document_id" && tok == Token::String) {
            auto parsed =
                parse_typed_id_or_nil<ImageDocumentId>(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.owner_parent_document_id = parsed.value();
        } else if (key == "project_id" && tok == Token::String) {
            auto parsed = parse_typed_id_or_nil<ProjectId>(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.project_id = parsed.value();
        } else if (key == "owner_source_asset_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.owner_source_asset_id = parsed.value();
        } else if (key == "owner_source_frame_id" && tok == Token::String) {
            auto parsed = parse_typed_id_or_nil<SourceFrameId>(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.owner_source_frame_id = parsed.value();
        } else if (key == "owner_source_version_id" && tok == Token::String) {
            auto parsed =
                parse_typed_id_or_nil<SourceVersionId>(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.owner_source_version_id = parsed.value();
        } else if (key == "owner_source_version_lineage_id" &&
                   tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.owner_source_version_lineage_id = parsed.value();
        } else if (key == "owner_source_version_parent_version_id" &&
                   tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.owner_source_version_parent_version_id = parsed.value();
        } else if (key == "source_asset_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.source_asset_id = parsed.value();
        } else if (key == "source_asset_name" && tok == Token::String) {
            descriptor.source_asset_name = std::string(reader.string_value());
        } else if (key == "source_asset_path" && tok == Token::String) {
            descriptor.source_asset_path = std::string(reader.string_value());
        } else if (key == "source_frame_id" && tok == Token::String) {
            auto parsed = parse_typed_id_or_nil<SourceFrameId>(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.source_frame_id = parsed.value();
        } else if (key == "source_version_id" && tok == Token::String) {
            auto parsed = parse_typed_id_or_nil<SourceVersionId>(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.source_version_id = parsed.value();
        } else if (key == "source_version_lineage_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.source_version_lineage_id = parsed.value();
        } else if (key == "source_version_parent_version_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.source_version_parent_version_id = parsed.value();
        } else if (key == "owner_output_version_id" && tok == Token::String) {
            auto parsed =
                parse_typed_id_or_nil<OutputVersionId>(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.owner_output_version_id = parsed.value();
        } else if (key == "owner_output_version_lineage_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.owner_output_version_lineage_id = parsed.value();
        } else if (key == "owner_output_version_parent_version_id" &&
                   tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.owner_output_version_parent_version_id = parsed.value();
        } else if (key == "schema_version" && tok == Token::String) {
            auto parsed = parse_semantic_version(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.schema_version = parsed.value();
        } else if (key == "binding_key" && tok == Token::String) {
            descriptor.binding_key = std::string(reader.string_value());
        } else if (key == "display_name" && tok == Token::String) {
            descriptor.display_name = std::string(reader.string_value());
        } else if (key == "primary_path" && tok == Token::String) {
            descriptor.primary_path =
                normalize_optional_path(std::string(reader.string_value()));
        } else if (key == "recovery_path" && tok == Token::String) {
            descriptor.recovery_path =
                normalize_optional_path(std::string(reader.string_value()));
        } else if (key == "module" && tok == Token::String) {
            descriptor.module = std::string(reader.string_value());
        } else if (key == "surface" && tok == Token::String) {
            descriptor.surface = std::string(reader.string_value());
        } else if (key == "kind" && tok == Token::String) {
            descriptor.kind = std::string(reader.string_value());
        } else if (key == "actor" && tok == Token::String) {
            descriptor.actor = normalize_actor(std::string(reader.string_value()));
        } else if (key == "document_name" && tok == Token::String) {
            descriptor.document_name = std::string(reader.string_value());
        } else if (key == "canvas_name" && tok == Token::String) {
            descriptor.canvas_name = std::string(reader.string_value());
        } else if (key == "usage" && tok == Token::String) {
            descriptor.usage = std::string(reader.string_value());
        } else if (key == "owner_source_label" && tok == Token::String) {
            descriptor.owner_source_label = std::string(reader.string_value());
        } else if (key == "owner_source_path" && tok == Token::String) {
            descriptor.owner_source_path = std::string(reader.string_value());
        } else if (key == "owner_source_version_label" && tok == Token::String) {
            descriptor.owner_source_version_label = std::string(reader.string_value());
        } else if (key == "source_version_label" && tok == Token::String) {
            descriptor.source_version_label = std::string(reader.string_value());
        } else if (key == "layer_role") {
            if (tok == Token::String) {
                auto parsed = parse_canvas_layer_role(reader.string_value());
                if (!parsed.ok()) {
                    return parsed.error();
                }
                descriptor.layer_role = parsed.value();
                has_layer_role = true;
            } else if (tok == Token::Number) {
                descriptor.layer_role =
                    static_cast<CanvasLayerRole>(reader.integer_value());
                has_layer_role = true;
            } else if (!skip_if_nested(reader, tok)) {
                continue;
            }
        } else if (key == "order" && tok == Token::Number) {
            descriptor.order = reader.integer_value();
        } else if (key == "dependency_count" && tok == Token::Number) {
            descriptor.dependency_count = reader.integer_value();
        } else if (key == "revision" && tok == Token::Number) {
            descriptor.revision = reader.integer_value();
        } else if (key == "created_at_us" && tok == Token::Number) {
            descriptor.created_at_us = reader.integer_value();
        } else if (key == "modified_at_us" && tok == Token::Number) {
            descriptor.modified_at_us = reader.integer_value();
        } else if (key == "owner_canvas_count" && tok == Token::Number) {
            descriptor.owner_canvas_count = reader.integer_value();
        } else if (key == "owner_ancestor_count" && tok == Token::Number) {
            descriptor.owner_ancestor_count = reader.integer_value();
        } else if (key == "owner_archived_output_version_count" &&
                   tok == Token::Number) {
            descriptor.owner_archived_output_version_count = reader.integer_value();
        } else if (key == "enabled" && tok == Token::Bool) {
            descriptor.enabled = reader.bool_value();
        } else if (key == "locked" && tok == Token::Bool) {
            descriptor.locked = reader.bool_value();
        } else if (key == "root_canvas" && tok == Token::Bool) {
            descriptor.root_canvas = reader.bool_value();
            has_root_canvas = true;
        } else if (key == "modified" && tok == Token::Bool) {
            descriptor.modified = reader.bool_value();
        } else if (key == "restore_on_launch" && tok == Token::Bool) {
            descriptor.restore_on_launch = reader.bool_value();
        } else if (key == "write_primary_copy" && tok == Token::Bool) {
            descriptor.write_primary_copy = reader.bool_value();
        } else if (key == "write_recovery_copy" && tok == Token::Bool) {
            descriptor.write_recovery_copy = reader.bool_value();
        } else if (key == "owner_document_boundaries_explicit" &&
                   tok == Token::Bool) {
            descriptor.owner_document_boundaries_explicit = reader.bool_value();
        } else if (key == "owner_export_ready" && tok == Token::Bool) {
            descriptor.owner_export_ready = reader.bool_value();
        } else if (key == "owner_heavyweight_governance" && tok == Token::Bool) {
            descriptor.owner_heavyweight_governance = reader.bool_value();
        } else if (key == "lifecycle_bound" && tok == Token::Bool) {
            descriptor.lifecycle_bound = reader.bool_value();
        } else if (key == "project_bound" && tok == Token::Bool) {
            descriptor.project_bound = reader.bool_value();
        } else if (key == "timeline_bound" && tok == Token::Bool) {
            descriptor.timeline_bound = reader.bool_value();
        } else if (key == "history_bound" && tok == Token::Bool) {
            descriptor.history_bound = reader.bool_value();
        } else if (key == "delivery_bound" && tok == Token::Bool) {
            descriptor.delivery_bound = reader.bool_value();
        } else if (key == "owner_document_state" && tok == Token::Number) {
            descriptor.owner_document_state =
                static_cast<DocumentState>(reader.integer_value());
        } else if (key == "owner_governance_tier" && tok == Token::Number) {
            descriptor.owner_governance_tier =
                static_cast<GovernanceTier>(reader.integer_value());
        } else if (key == "owner_governance_health" && tok == Token::Number) {
            descriptor.owner_governance_health =
                static_cast<GovernanceHealth>(reader.integer_value());
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    descriptor.binding_key = trim_copy(descriptor.binding_key);
    descriptor.display_name = trim_copy(descriptor.display_name);
    descriptor.primary_path = normalize_optional_path(std::move(descriptor.primary_path));
    descriptor.recovery_path = normalize_optional_path(std::move(descriptor.recovery_path));
    descriptor.module = trim_copy(descriptor.module);
    descriptor.surface = trim_copy(descriptor.surface);
    descriptor.kind = trim_copy(descriptor.kind);
    descriptor.actor = normalize_actor(std::move(descriptor.actor));
    descriptor.owner_source_label = trim_copy(descriptor.owner_source_label);
    descriptor.owner_source_path = trim_copy(descriptor.owner_source_path);
    descriptor.owner_source_version_label =
        trim_copy(descriptor.owner_source_version_label);
    descriptor.document_name = trim_copy(descriptor.document_name);
    descriptor.canvas_name = trim_copy(descriptor.canvas_name);
    descriptor.usage = trim_copy(descriptor.usage);
    descriptor.source_asset_name = trim_copy(descriptor.source_asset_name);
    descriptor.source_asset_path = trim_copy(descriptor.source_asset_path);
    descriptor.source_version_label = trim_copy(descriptor.source_version_label);
    if (!has_parent_canvas_id && !has_layer_role && !has_root_canvas &&
        descriptor.schema_version >= SemanticVersion{1, 10, 0}) {
        descriptor.schema_version = SemanticVersion{1, 9, 0};
    }
    if (canvas_descriptor_has_hierarchy_context(descriptor) && !has_root_canvas) {
        descriptor.root_canvas = descriptor.parent_canvas_id.is_nil();
    }
    apply_canvas_source_text_fallbacks(descriptor);
    auto normalize_canvas_status = normalize_canvas_boundaries(descriptor);
    if (!normalize_canvas_status.ok()) {
        return normalize_canvas_status.error();
    }
    if (descriptor.primary_path.empty() || is_virtual_workspace_path(descriptor.primary_path)) {
        descriptor.write_primary_copy = false;
    }
    if (descriptor.recovery_path.empty() || is_virtual_workspace_path(descriptor.recovery_path)) {
        descriptor.write_recovery_copy = false;
    }
    return descriptor;
}

} // namespace

Result<void> ImageDocumentWorkspaceBridge::save_document(
    const ImageDocument& document,
    std::string_view path_value) {
    const std::string normalized_path = normalize_optional_path(std::string(path_value));
    if (normalized_path.empty()) {
        return Status::invalid_argument(
            "image document workspace path cannot be empty",
            kImageDocumentWorkspaceDomain);
    }

    JsonWriter writer;
    const auto serialize_status = document.serialize(writer);
    if (!serialize_status.ok()) {
        return serialize_status;
    }
    HOLA_TRY(ensure_parent_directory(normalized_path));
    return io::write_text_file(normalized_path, writer.to_string());
}

Result<std::shared_ptr<ImageDocument>> ImageDocumentWorkspaceBridge::load_document(
    std::string_view path_value) {
    const std::string normalized_path = normalize_optional_path(std::string(path_value));
    if (normalized_path.empty()) {
        return Status::invalid_argument(
            "image document workspace path cannot be empty",
            kImageDocumentWorkspaceDomain);
    }

    auto text = io::read_text_file(normalized_path);
    if (!text.ok()) {
        return text.error();
    }

    JsonReader reader(text.value());
    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error(
            "image document workspace expected object",
            kImageDocumentWorkspaceDomain);
    }
    return ImageDocument::deserialize(reader);
}

Result<ImageDocumentWorkspaceDescriptor> ImageDocumentWorkspaceBridge::describe_document(
    const ImageDocument& document,
    ImageDocumentWorkspaceBindingOptions options,
    const AssetRegistry* asset_registry) {
    options = normalize_binding_options(std::move(options));
    const auto summary = document.resource_summary();
    const auto governance = document.governance_profile(asset_registry);
    const auto& genealogy = document.genealogy();
    const auto& lifecycle_route = document.lifecycle_route();

    const std::string primary_path = options.primary_path;
    const std::string recovery_path = options.recovery_path;
    const bool modified = options.modified.value_or(false);
    const bool restore_on_launch = options.restore_on_launch.value_or(
        modified || !primary_path.empty() || !recovery_path.empty());
    const bool write_primary_copy = options.write_primary_copy;
    const bool write_recovery_copy = options.write_recovery_copy;

    ImageDocumentWorkspaceDescriptor descriptor;
    descriptor.document_id = document.id();
    descriptor.project_id = document.project_id();
    descriptor.source_asset_id = genealogy.source_asset_id;
    descriptor.source_frame_id = genealogy.source_frame_id;
    descriptor.source_version_id = genealogy.source_version_id;
    descriptor.source_version_lineage_id = genealogy.source_version.lineage_id;
    descriptor.source_version_parent_version_id =
        genealogy.source_version.parent_version_id;
    descriptor.output_version_id = genealogy.output_version_id;
    descriptor.output_version_lineage_id = genealogy.output_version.lineage_id;
    descriptor.output_version_parent_version_id =
        genealogy.output_version.parent_version_id;
    descriptor.parent_document_id = genealogy.parent_document_id;
    descriptor.schema_version = kImageDocumentWorkspaceSchemaVersion;
    descriptor.binding_key = options.binding_key.empty()
        ? default_binding_key(document)
        : options.binding_key;
    descriptor.display_name = options.display_name.empty()
        ? document.name()
        : options.display_name;
    descriptor.primary_path = primary_path;
    descriptor.recovery_path = recovery_path;
    descriptor.module = options.module;
    descriptor.surface = options.surface;
    descriptor.kind = options.kind;
    descriptor.actor = options.actor;
    descriptor.document_name = document.name();
    descriptor.source_label = genealogy.source_label;
    descriptor.source_version_label = genealogy.source_version_label;
    descriptor.output_label = genealogy.output_label;
    descriptor.source_path = genealogy.source_path;
    descriptor.document_state = document.state();
    descriptor.governance_tier = governance.tier;
    descriptor.governance_health = governance.health;
    descriptor.size_semantics = document.size_semantics();
    descriptor.resolution = document.resolution();
    descriptor.document_boundaries = document.document_boundaries();
    descriptor.document_boundaries_explicit = document.document_boundaries_explicit();
    descriptor.lifecycle_route = lifecycle_route;
    apply_document_boundaries(descriptor, descriptor.document_boundaries);
    auto measure_extent = [&](DocumentExtentKind kind) -> Result<MeasuredSize> {
        return measure_document_extent(document,
                                       kind,
                                       descriptor.size_semantics.default_length_unit,
                                       descriptor.size_semantics.default_measurement_geometry);
    };
    auto canvas_size = measure_extent(DocumentExtentKind::Canvas);
    if (!canvas_size.ok()) {
        return canvas_size.error();
    }
    auto crop_size = measure_extent(DocumentExtentKind::Crop);
    if (!crop_size.ok()) {
        return crop_size.error();
    }
    auto visible_size = measure_extent(DocumentExtentKind::Visible);
    if (!visible_size.ok()) {
        return visible_size.error();
    }
    auto export_size = measure_extent(DocumentExtentKind::Export);
    if (!export_size.ok()) {
        return export_size.error();
    }
    descriptor.canvas_semantic_size = canvas_size.value();
    descriptor.crop_semantic_size = crop_size.value();
    descriptor.visible_semantic_size = visible_size.value();
    descriptor.export_semantic_size = export_size.value();
    descriptor.revision = static_cast<i64>(document.revision());
    descriptor.created_at_us = document.created_at_us();
    descriptor.modified_at_us = document.modified_at_us();
    descriptor.ancestor_count = static_cast<i64>(genealogy.ancestor_document_ids.size());
    descriptor.archived_output_version_count =
        static_cast<i64>(document.archived_output_versions().size());
    descriptor.journal_count = static_cast<i64>(document.journal().size());
    descriptor.recovery_snapshot_count =
        static_cast<i64>(document.recovery_snapshots().size());
    descriptor.canvas_count = static_cast<i64>(summary.canvas_count);
    descriptor.active_canvas_count = static_cast<i64>(governance.active_canvas_count);
    descriptor.dependency_count = static_cast<i64>(summary.dependency_count);
    descriptor.unresolved_required_dependencies =
        static_cast<i64>(governance.unresolved_required_dependencies);
    descriptor.unresolved_optional_dependencies =
        static_cast<i64>(governance.unresolved_optional_dependencies);
    descriptor.external_locator_dependencies =
        static_cast<i64>(governance.external_locator_dependencies);
    descriptor.dangling_canvas_dependency_references =
        static_cast<i64>(governance.dangling_canvas_dependency_references);
    descriptor.estimated_working_set_bytes = summary.estimated_working_set_bytes;
    descriptor.projected_recovery_bytes = governance.projected_recovery_bytes;
    descriptor.projected_export_bytes = governance.projected_export_bytes;
    descriptor.peak_canvas_area_pixels = governance.peak_canvas_area_pixels;
    descriptor.lineage_node_count = static_cast<i64>(governance.lineage_node_count);
    descriptor.lineage_edge_count = static_cast<i64>(governance.lineage_edge_count);
    descriptor.lineage_depth = static_cast<i64>(governance.ancestry_depth);
    descriptor.modified = modified;
    descriptor.restore_on_launch = restore_on_launch;
    descriptor.write_primary_copy = write_primary_copy;
    descriptor.write_recovery_copy = write_recovery_copy;
    descriptor.export_ready = governance.export_ready;
    descriptor.heavyweight_governance = document.requires_heavyweight_governance();
    descriptor.lifecycle_bound = lifecycle_route.is_bound();
    descriptor.project_bound = lifecycle_route.has_project_binding();
    descriptor.timeline_bound = lifecycle_route.has_timeline_binding();
    descriptor.history_bound = lifecycle_route.has_history_binding();
    descriptor.delivery_bound = lifecycle_route.has_delivery_binding();
    return descriptor;
}

Result<ImageCanvasWorkspaceDescriptor> ImageDocumentWorkspaceBridge::describe_canvas(
    const ImageDocument& document,
    CanvasRegionId canvas_id,
    ImageCanvasWorkspaceBindingOptions options,
    const AssetRegistry* asset_registry) {
    options = normalize_canvas_binding_options(std::move(options));
    const auto* canvas = document.find_canvas(canvas_id);
    if (canvas == nullptr) {
        return Status::not_found("image canvas region was not found",
                                 kImageDocumentWorkspaceDomain);
    }

    const auto& lifecycle_route = document.lifecycle_route();
    const auto& genealogy = document.genealogy();
    const auto governance = document.governance_profile(asset_registry);
    const std::string primary_path = options.primary_path;
    const std::string recovery_path = options.recovery_path;
    const bool modified = options.modified.value_or(false);
    const bool restore_on_launch = options.restore_on_launch.value_or(
        modified || !primary_path.empty() || !recovery_path.empty());
    const bool write_primary_copy = options.write_primary_copy;
    const bool write_recovery_copy = options.write_recovery_copy;
    const auto source_version = resolve_canvas_source_version_descriptor(document, *canvas);
    const auto source_asset = resolve_canvas_source_asset_descriptor(document,
                                                                     *canvas,
                                                                     asset_registry);

    ImageCanvasWorkspaceDescriptor descriptor;
    descriptor.canvas_id = canvas->id;
    descriptor.parent_canvas_id = canvas->parent_canvas_id;
    descriptor.owner_document_id = document.id();
    descriptor.owner_parent_document_id = genealogy.parent_document_id;
    descriptor.project_id = document.project_id();
    descriptor.owner_source_asset_id = genealogy.source_asset_id;
    descriptor.owner_source_frame_id = genealogy.source_frame_id;
    descriptor.owner_source_version_id = genealogy.source_version_id;
    descriptor.owner_source_version_lineage_id = genealogy.source_version.lineage_id;
    descriptor.owner_source_version_parent_version_id =
        genealogy.source_version.parent_version_id;
    descriptor.owner_source_label = genealogy.source_label;
    descriptor.owner_source_path = genealogy.source_path;
    descriptor.owner_source_version_label = genealogy.source_version.label.empty()
        ? genealogy.source_version_label
        : genealogy.source_version.label;
    descriptor.source_asset_id = canvas->source_asset_id;
    descriptor.source_asset_name = source_asset.name;
    descriptor.source_asset_path = source_asset.path;
    descriptor.source_frame_id = canvas->source_frame_id;
    descriptor.source_version_id = canvas->source_version_id;
    descriptor.source_version_lineage_id = source_version.lineage_id;
    descriptor.source_version_parent_version_id = source_version.parent_version_id;
    descriptor.owner_output_version_id = genealogy.output_version_id;
    descriptor.owner_output_version_lineage_id = genealogy.output_version.lineage_id;
    descriptor.owner_output_version_parent_version_id =
        genealogy.output_version.parent_version_id;
    descriptor.schema_version = kImageDocumentWorkspaceSchemaVersion;
    descriptor.binding_key = options.binding_key.empty()
        ? default_canvas_binding_key(*canvas)
        : options.binding_key;
    descriptor.display_name = options.display_name.empty()
        ? document.name() + " / " + canvas->name
        : options.display_name;
    descriptor.primary_path = primary_path;
    descriptor.recovery_path = recovery_path;
    descriptor.module = options.module;
    descriptor.surface = options.surface;
    descriptor.kind = options.kind;
    descriptor.actor = options.actor;
    descriptor.document_name = document.name();
    descriptor.canvas_name = canvas->name;
    descriptor.usage = canvas->usage;
    descriptor.source_version_label = source_version.label;
    descriptor.layer_role = canvas->layer_role;
    descriptor.owner_size_semantics = document.size_semantics();
    descriptor.owner_resolution = document.resolution();
    descriptor.owner_document_boundaries = document.document_boundaries();
    descriptor.owner_document_boundaries_explicit =
        document.document_boundaries_explicit();
    descriptor.lifecycle_route = lifecycle_route;
    apply_canvas_boundaries(descriptor, canvas->boundaries);
    auto measure_region_extent = [&](DocumentExtentKind kind) -> Result<MeasuredSize> {
        return measure_canvas_extent(*canvas,
                                     document.resolution(),
                                     kind,
                                     document.size_semantics().default_length_unit,
                                     document.size_semantics().default_measurement_geometry);
    };
    auto canvas_size = measure_region_extent(DocumentExtentKind::Canvas);
    if (!canvas_size.ok()) {
        return canvas_size.error();
    }
    auto crop_size = measure_region_extent(DocumentExtentKind::Crop);
    if (!crop_size.ok()) {
        return crop_size.error();
    }
    auto visible_size = measure_region_extent(DocumentExtentKind::Visible);
    if (!visible_size.ok()) {
        return visible_size.error();
    }
    auto export_size = measure_region_extent(DocumentExtentKind::Export);
    if (!export_size.ok()) {
        return export_size.error();
    }
    descriptor.canvas_semantic_size = canvas_size.value();
    descriptor.crop_semantic_size = crop_size.value();
    descriptor.visible_semantic_size = visible_size.value();
    descriptor.export_semantic_size = export_size.value();
    descriptor.order = static_cast<i64>(canvas->order);
    descriptor.dependency_count = static_cast<i64>(canvas->dependency_ids.size());
    descriptor.revision = static_cast<i64>(document.revision());
    descriptor.created_at_us = document.created_at_us();
    descriptor.modified_at_us = document.modified_at_us();
    descriptor.owner_canvas_count = static_cast<i64>(document.canvases().size());
    descriptor.owner_ancestor_count =
        static_cast<i64>(genealogy.ancestor_document_ids.size());
    descriptor.owner_archived_output_version_count =
        static_cast<i64>(document.archived_output_versions().size());
    descriptor.enabled = canvas->enabled;
    descriptor.locked = canvas->locked;
    descriptor.root_canvas = canvas->parent_canvas_id.is_nil();
    descriptor.modified = modified;
    descriptor.restore_on_launch = restore_on_launch;
    descriptor.write_primary_copy = write_primary_copy;
    descriptor.write_recovery_copy = write_recovery_copy;
    descriptor.owner_export_ready = governance.export_ready;
    descriptor.owner_heavyweight_governance =
        document.requires_heavyweight_governance();
    descriptor.lifecycle_bound = lifecycle_route.is_bound();
    descriptor.project_bound = lifecycle_route.has_project_binding();
    descriptor.timeline_bound = lifecycle_route.has_timeline_binding();
    descriptor.history_bound = lifecycle_route.has_history_binding();
    descriptor.delivery_bound = lifecycle_route.has_delivery_binding();
    descriptor.owner_document_state = document.state();
    descriptor.owner_governance_tier = governance.tier;
    descriptor.owner_governance_health = governance.health;
    apply_canvas_source_text_fallbacks(descriptor);
    return descriptor;
}

Result<std::string> ImageDocumentWorkspaceBridge::serialize_descriptor_json(
    const ImageDocumentWorkspaceDescriptor& descriptor) {
    JsonWriter writer;
    write_descriptor(writer, descriptor);
    return writer.to_string();
}

Result<std::string> ImageDocumentWorkspaceBridge::serialize_canvas_descriptor_json(
    const ImageCanvasWorkspaceDescriptor& descriptor) {
    JsonWriter writer;
    write_canvas_descriptor(writer, descriptor);
    return writer.to_string();
}

Result<ImageDocumentWorkspaceDescriptor>
ImageDocumentWorkspaceBridge::deserialize_descriptor_json(std::string_view json) {
    JsonReader reader(json);
    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error(
            "image document workspace descriptor expected object",
            kImageDocumentWorkspaceDomain);
    }
    return read_descriptor(reader);
}

Result<ImageCanvasWorkspaceDescriptor>
ImageDocumentWorkspaceBridge::deserialize_canvas_descriptor_json(std::string_view json) {
    JsonReader reader(json);
    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error(
            "image canvas workspace descriptor expected object",
            kImageDocumentWorkspaceDomain);
    }
    return read_canvas_descriptor(reader);
}

Result<core::SessionWorkspaceEntry> ImageDocumentWorkspaceBridge::make_workspace_entry(
    const ImageDocument& document,
    ImageDocumentWorkspaceBindingOptions options,
    const AssetRegistry* asset_registry) {
    auto descriptor = describe_document(document, std::move(options), asset_registry);
    if (!descriptor.ok()) {
        return descriptor.error();
    }

    if (descriptor.value().binding_key.empty()) {
        return Status::invalid_argument(
            "image document workspace binding key cannot be empty",
            kImageDocumentWorkspaceDomain);
    }

    auto metadata_json = serialize_descriptor_json(descriptor.value());
    if (!metadata_json.ok()) {
        return metadata_json.error();
    }

    core::SessionWorkspaceEntry entry;
    entry.entry_id = descriptor.value().document_id.raw();
    entry.binding_key = descriptor.value().binding_key;
    entry.module = descriptor.value().module;
    entry.surface = descriptor.value().surface;
    entry.kind = descriptor.value().kind;
    entry.display_name = descriptor.value().display_name;
    entry.primary_path = descriptor.value().primary_path;
    entry.recovery_path = descriptor.value().recovery_path;
    entry.modified = descriptor.value().modified;
    entry.restore_on_launch = descriptor.value().restore_on_launch;
    entry.last_touched_at = descriptor.value().modified_at_us != 0
        ? descriptor.value().modified_at_us
        : workspace_now_us();
    entry.metadata_json = std::move(metadata_json.value());
    return entry;
}

ImageDocumentWorkspaceBindingOptions
ImageDocumentWorkspaceBridge::restore_document_binding_options(
    const core::SessionWorkspaceEntry& entry) {
    return parse_document_workspace_entry(entry).options;
}

Result<core::SessionWorkspaceEntry> ImageDocumentWorkspaceBridge::make_canvas_workspace_entry(
    const ImageDocument& document,
    CanvasRegionId canvas_id,
    ImageCanvasWorkspaceBindingOptions options,
    const AssetRegistry* asset_registry) {
    auto descriptor = describe_canvas(document,
                                      canvas_id,
                                      std::move(options),
                                      asset_registry);
    if (!descriptor.ok()) {
        return descriptor.error();
    }

    if (descriptor.value().binding_key.empty()) {
        return Status::invalid_argument(
            "image canvas workspace binding key cannot be empty",
            kImageDocumentWorkspaceDomain);
    }

    auto metadata_json = serialize_canvas_descriptor_json(descriptor.value());
    if (!metadata_json.ok()) {
        return metadata_json.error();
    }

    core::SessionWorkspaceEntry entry;
    entry.entry_id = descriptor.value().canvas_id.raw();
    entry.binding_key = descriptor.value().binding_key;
    entry.module = descriptor.value().module;
    entry.surface = descriptor.value().surface;
    entry.kind = descriptor.value().kind;
    entry.display_name = descriptor.value().display_name;
    entry.primary_path = descriptor.value().primary_path;
    entry.recovery_path = descriptor.value().recovery_path;
    entry.modified = descriptor.value().modified;
    entry.restore_on_launch = descriptor.value().restore_on_launch;
    entry.last_touched_at = descriptor.value().modified_at_us != 0
        ? descriptor.value().modified_at_us
        : workspace_now_us();
    entry.metadata_json = std::move(metadata_json.value());
    return entry;
}

ImageCanvasWorkspaceBindingOptions
ImageDocumentWorkspaceBridge::restore_canvas_binding_options(
    const core::SessionWorkspaceEntry& entry) {
    return parse_canvas_workspace_entry(entry).options;
}

Result<void> ImageDocumentWorkspaceBridge::persist_workspace(
    const ImageDocument& document,
    ImageDocumentWorkspaceBindingOptions options) {
    options = normalize_binding_options(std::move(options));
    const std::string primary_path = options.primary_path;
    const std::string recovery_path = options.recovery_path;
    const bool write_primary = options.write_primary_copy && !primary_path.empty();
    const bool write_recovery = options.write_recovery_copy && !recovery_path.empty();
    if (!write_primary && !write_recovery) {
        return Status::invalid_argument(
            "image document workspace persistence requires a primary or recovery path",
            kImageDocumentWorkspaceDomain);
    }

    if (write_primary) {
        HOLA_TRY(save_document(document, primary_path));
    }
    if (write_recovery && (!write_primary || recovery_path != primary_path)) {
        HOLA_TRY(save_document(document, recovery_path));
    }
    return {};
}

Result<void> ImageDocumentWorkspaceBridge::sync_workspace(
    core::LifecycleKernel& lifecycle,
    const ImageDocument& document,
    ImageDocumentWorkspaceBindingOptions options,
    const AssetRegistry* asset_registry) {
    options = normalize_binding_options(std::move(options));
    const bool write_primary = options.write_primary_copy && !options.primary_path.empty();
    const bool write_recovery = options.write_recovery_copy && !options.recovery_path.empty();
    if (write_primary || write_recovery) {
        HOLA_TRY(persist_workspace(document, options));
    }

    auto entry = make_workspace_entry(document, std::move(options), asset_registry);
    if (!entry.ok()) {
        return entry.error();
    }
    return lifecycle.upsert_workspace_entry(std::move(entry.value()));
}

Result<void> ImageDocumentWorkspaceBridge::sync_canvas_workspace(
    core::LifecycleKernel& lifecycle,
    const ImageDocument& document,
    CanvasRegionId canvas_id,
    ImageCanvasWorkspaceBindingOptions options,
    const AssetRegistry* asset_registry) {
    options = normalize_canvas_binding_options(std::move(options));
    const bool write_primary = options.write_primary_copy && !options.primary_path.empty();
    const bool write_recovery = options.write_recovery_copy && !options.recovery_path.empty();
    if (write_primary || write_recovery) {
        ImageDocumentWorkspaceBindingOptions persist_options;
        persist_options.primary_path = options.primary_path;
        persist_options.recovery_path = options.recovery_path;
        persist_options.write_primary_copy = options.write_primary_copy;
        persist_options.write_recovery_copy = options.write_recovery_copy;
        HOLA_TRY(persist_workspace(document, std::move(persist_options)));
    }

    auto entry = make_canvas_workspace_entry(document,
                                            canvas_id,
                                            std::move(options),
                                            asset_registry);
    if (!entry.ok()) {
        return entry.error();
    }
    return lifecycle.upsert_workspace_entry(std::move(entry.value()));
}

Result<std::shared_ptr<ImageDocument>> ImageDocumentWorkspaceBridge::restore_document(
    const core::SessionWorkspaceEntry& entry,
    bool prefer_recovery) {
    const auto parsed_entry = parse_document_workspace_entry(entry);
    return restore_document_from_workspace_paths(parsed_entry.options.primary_path,
                                                parsed_entry.options.recovery_path,
                                                prefer_recovery,
                                                parsed_entry.document_id,
                                                parsed_entry.alternate_document_id.value_or(
                                                    ImageDocumentId{}),
                                                parsed_entry.descriptor.has_value()
                                                    ? &parsed_entry.descriptor.value()
                                                    : nullptr);
}

Result<RestoredImageCanvasWorkspace> ImageDocumentWorkspaceBridge::restore_canvas(
    const core::SessionWorkspaceEntry& entry,
    bool prefer_recovery) {
    const auto parsed_entry = parse_canvas_workspace_entry(entry);
    CanvasRegionId canvas_id = parsed_entry.canvas_id;
    ImageDocumentId owner_document_id = parsed_entry.owner_document_id;
    std::string source_asset_name = parsed_entry.source_asset_name;
    std::string source_asset_path = parsed_entry.source_asset_path;
    std::string source_version_label = parsed_entry.source_version_label;
    std::optional<ImageDocumentWorkspaceDescriptor> owner_document_descriptor;

    if (canvas_id.is_nil()) {
        return Status::invalid_argument(
            "image canvas workspace entry is missing a canvas id",
            kImageDocumentWorkspaceDomain);
    }
    if (parsed_entry.descriptor.has_value()) {
        owner_document_descriptor =
            owner_document_descriptor_from_canvas_descriptor(
                parsed_entry.descriptor.value());
        if (owner_document_id.is_nil()) {
            owner_document_id = owner_document_descriptor.value().document_id;
        }
        if (source_asset_name.empty() &&
            canvas_uses_owner_source_asset_identity(parsed_entry.descriptor.value())) {
            source_asset_name = owner_document_descriptor.value().source_label;
        }
        if (source_asset_path.empty() &&
            canvas_uses_owner_source_asset_identity(parsed_entry.descriptor.value())) {
            source_asset_path = owner_document_descriptor.value().source_path;
        }
        if (source_version_label.empty() &&
            canvas_uses_owner_source_version_identity(parsed_entry.descriptor.value())) {
            source_version_label =
                owner_document_descriptor.value().source_version_label;
        }
    }

    auto document = restore_document_from_workspace_paths(
        parsed_entry.options.primary_path,
        parsed_entry.options.recovery_path,
        prefer_recovery,
        owner_document_id,
        {},
        owner_document_descriptor.has_value()
            ? &owner_document_descriptor.value()
            : nullptr);
    if (!document.ok()) {
        return document.error();
    }

    const CanvasRegion* restored_canvas = document.value()->find_canvas(canvas_id);
    if (restored_canvas == nullptr && parsed_entry.alternate_canvas_id.has_value() &&
        parsed_entry.alternate_canvas_id.value() != canvas_id) {
        canvas_id = parsed_entry.alternate_canvas_id.value();
        restored_canvas = document.value()->find_canvas(canvas_id);
    }
    if (restored_canvas == nullptr && parsed_entry.descriptor.has_value()) {
        if (auto resolved_canvas_id =
                resolve_canvas_id_from_descriptor(document.value(),
                                                  parsed_entry.descriptor.value());
            resolved_canvas_id.has_value()) {
            canvas_id = resolved_canvas_id.value();
            restored_canvas = document.value()->find_canvas(canvas_id);
        }
    }
    if (restored_canvas == nullptr) {
        return Status::not_found(
            "image canvas workspace entry does not reference a readable canvas region",
            kImageDocumentWorkspaceDomain);
    }

    RestoredImageCanvasWorkspace restored;
    restored.document = std::move(document.value());
    restored.owner_document_id = restored.document->id();
    restored.canvas_id = canvas_id;
    restored.source_asset_name = restored_canvas->source_asset_name.empty()
        ? std::move(source_asset_name)
        : restored_canvas->source_asset_name;
    restored.source_asset_path = restored_canvas->source_asset_path.empty()
        ? std::move(source_asset_path)
        : restored_canvas->source_asset_path;
    restored.source_version_label = restored_canvas->source_version_label.empty()
        ? std::move(source_version_label)
        : restored_canvas->source_version_label;
    return restored;
}

} // namespace hola::img
