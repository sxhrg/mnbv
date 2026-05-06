#include "hola/img/document.h"
#include "hola/img/pixel.h"
#include "hola/img/resolution.h"

#include "hola/core/file_io.h"
#include "hola/core/logger.h"
#include "hola/core/object_registry.h"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <mutex>
#include <unordered_set>
#include <utility>

namespace hola::img {

namespace {

using Token = JsonReader::Token;

constexpr i64 kLargeCanvasAreaPixels = 100'000'000;
constexpr i64 kLargeWorkingSetBytes = 2LL * 1024LL * 1024LL * 1024LL;
constexpr i64 kHeavyDependencyBytes = 512LL * 1024LL * 1024LL;
constexpr i64 kStrictCanvasAreaPixels = 400'000'000;
constexpr i32 kStrictCanvasCount = 8;
constexpr i32 kStrictDependencyCount = 16;
constexpr i32 kElevatedCanvasCount = 4;
constexpr i32 kElevatedCanvasDependencyReferences = 8;

i64 now_us() {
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

std::string normalize_tag(std::string_view text) {
    return lower_copy(trim_copy(text));
}

std::string normalize_text(std::string_view text) {
    return trim_copy(text);
}

void normalize_tags(std::vector<std::string>& tags) {
    std::vector<std::string> normalized;
    normalized.reserve(tags.size());
    for (const auto& tag : tags) {
        auto clean = normalize_tag(tag);
        if (clean.empty()) {
            continue;
        }
        if (std::find(normalized.begin(), normalized.end(), clean) == normalized.end()) {
            normalized.push_back(std::move(clean));
        }
    }
    tags = std::move(normalized);
}

const char* length_unit_name(units::LengthUnit unit) {
    switch (unit) {
        case units::LengthUnit::Pixel: return "pixel";
        case units::LengthUnit::Point: return "point";
        case units::LengthUnit::Millimeter: return "millimeter";
        case units::LengthUnit::Centimeter: return "centimeter";
        case units::LengthUnit::Inch: return "inch";
        case units::LengthUnit::Meter: return "meter";
        default: return "unknown";
    }
}

bool is_valid_length_unit(units::LengthUnit unit) {
    switch (unit) {
        case units::LengthUnit::Pixel:
        case units::LengthUnit::Point:
        case units::LengthUnit::Millimeter:
        case units::LengthUnit::Centimeter:
        case units::LengthUnit::Inch:
        case units::LengthUnit::Meter:
            return true;
        default:
            return false;
    }
}

bool is_valid_pixel_geometry(PixelGeometry geometry) {
    switch (geometry) {
        case PixelGeometry::Stored:
        case PixelGeometry::Display:
            return true;
        default:
            return false;
    }
}

bool is_valid_canvas_layer_role(CanvasLayerRole role) {
    switch (role) {
        case CanvasLayerRole::Content:
        case CanvasLayerRole::Group:
        case CanvasLayerRole::Mask:
        case CanvasLayerRole::Reference:
        case CanvasLayerRole::Output:
            return true;
        default:
            return false;
    }
}

bool canvas_layer_role_has_pixel_storage(CanvasLayerRole role) {
    switch (role) {
        case CanvasLayerRole::Content:
        case CanvasLayerRole::Mask:
        case CanvasLayerRole::Reference:
        case CanvasLayerRole::Output:
            return true;
        case CanvasLayerRole::Group:
        default:
            return false;
    }
}

i64 accumulate_canvas_surface_area_pixels(const std::vector<CanvasRegion>& canvases,
                                          bool enabled_only) {
    i64 total = 0;
    for (const auto& canvas : canvases) {
        if (enabled_only && !canvas.enabled) {
            continue;
        }
        if (!canvas_layer_role_has_pixel_storage(canvas.layer_role)) {
            continue;
        }
        total += canvas.boundaries.canvas.area();
    }
    return total;
}

template <typename IdT>
std::string id_to_string(const IdT& id) {
    return id.is_nil() ? std::string{} : id.to_string();
}

std::string stable_id_to_string(const StableId& id) {
    return id.is_nil() ? std::string{} : id.to_string();
}

u64 mix_hash(u64 seed, u64 value) {
    seed ^= value + 0x9e3779b97f4a7c15ULL + (seed << 6) + (seed >> 2);
    return seed;
}

u64 fnv1a64(std::string_view text) {
    u64 hash = 1469598103934665603ULL;
    for (unsigned char ch : text) {
        hash ^= static_cast<u64>(ch);
        hash *= 1099511628211ULL;
    }
    return hash;
}

StableId make_derived_object_id(const StableId& owner,
                                std::string_view category,
                                std::string_view discriminator) {
    u64 high = fnv1a64(category);
    high = mix_hash(high, owner.high());
    high = mix_hash(high, owner.low());
    high = mix_hash(high, fnv1a64(discriminator));

    u64 low = fnv1a64(discriminator);
    low = mix_hash(low, owner.low());
    low = mix_hash(low, owner.high());
    low = mix_hash(low, fnv1a64(category));
    if (high == 0 && low == 0) {
        low = 1;
    }
    return StableId(high, low);
}

void append_unique_id(std::vector<StableId>& ids, const StableId& id) {
    if (id.is_nil()) {
        return;
    }
    if (std::find(ids.begin(), ids.end(), id) == ids.end()) {
        ids.push_back(id);
    }
}

Result<void> write_rect_metadata(IMetadataStore& metadata_store,
                                 const StableId& object_id,
                                 std::string_view prefix,
                                 const PixelRect& rect) {
    const std::string base(prefix);
    auto write_value = [&](std::string_view key, i64 value) -> Result<void> {
        auto status = metadata_store.set(object_id, key, value, "img.document");
        if (!status.ok()) {
            return status;
        }
        return {};
    };

    HOLA_TRY(write_value(base + ".x", static_cast<i64>(rect.x)));
    HOLA_TRY(write_value(base + ".y", static_cast<i64>(rect.y)));
    HOLA_TRY(write_value(base + ".width", static_cast<i64>(rect.width)));
    HOLA_TRY(write_value(base + ".height", static_cast<i64>(rect.height)));
    HOLA_TRY(write_value(base + ".area", rect.area()));
    return {};
}

Result<StableId> parse_stable_id_or_nil(std::string_view text) {
    if (text.empty()) {
        return StableId{};
    }
    return StableId::parse(text, "img.document");
}

template <typename IdT>
Result<IdT> parse_typed_id_or_nil(std::string_view text) {
    if (text.empty()) {
        return IdT{};
    }
    return IdT::parse(text);
}

template <typename IdT>
void normalize_typed_ids(std::vector<IdT>& ids) {
    std::vector<IdT> normalized;
    normalized.reserve(ids.size());
    for (const auto& id : ids) {
        if (id.is_nil()) {
            continue;
        }
        if (std::find(normalized.begin(), normalized.end(), id) == normalized.end()) {
            normalized.push_back(id);
        }
    }
    ids = std::move(normalized);
}

void normalize_dependency_ids(std::vector<StableId>& ids) {
    std::vector<StableId> normalized;
    normalized.reserve(ids.size());
    for (const auto& id : ids) {
        if (id.is_nil()) {
            continue;
        }
        if (std::find(normalized.begin(), normalized.end(), id) == normalized.end()) {
            normalized.push_back(id);
        }
    }
    ids = std::move(normalized);
}

bool is_editable_state(DocumentState state) {
    return state == DocumentState::Draft || state == DocumentState::Review;
}

bool is_allowed_transition(DocumentState from, DocumentState to) {
    if (from == DocumentState::Invalidated) {
        return to == DocumentState::Invalidated;
    }

    switch (from) {
        case DocumentState::Draft:
            return to == DocumentState::Draft ||
                   to == DocumentState::Review ||
                   to == DocumentState::Archived ||
                   to == DocumentState::Invalidated;
        case DocumentState::Review:
            return to == DocumentState::Draft ||
                   to == DocumentState::Review ||
                   to == DocumentState::Approved ||
                   to == DocumentState::Archived ||
                   to == DocumentState::Invalidated;
        case DocumentState::Approved:
            return to == DocumentState::Review ||
                   to == DocumentState::Approved ||
                   to == DocumentState::Locked ||
                   to == DocumentState::Archived ||
                   to == DocumentState::Invalidated;
        case DocumentState::Locked:
            return to == DocumentState::Review ||
                   to == DocumentState::Locked ||
                   to == DocumentState::Archived ||
                   to == DocumentState::Invalidated;
        case DocumentState::Archived:
            return to == DocumentState::Draft ||
                   to == DocumentState::Review ||
                   to == DocumentState::Archived ||
                   to == DocumentState::Invalidated;
        case DocumentState::Invalidated:
        default:
            return false;
    }
}

bool is_recovery_snapshot_state_mutable(RecoveryState state) {
    return state == RecoveryState::Discarded ||
           state == RecoveryState::Corrupted;
}

Result<void> require_restorable_snapshot_state(RecoveryState state) {
    switch (state) {
        case RecoveryState::Captured:
        case RecoveryState::Restored:
            return {};
        case RecoveryState::Pending:
            return Status::failed_precondition(
                "Pending recovery snapshot cannot be restored",
                "img.document");
        case RecoveryState::Discarded:
            return Status::failed_precondition(
                "Discarded recovery snapshot cannot be restored",
                "img.document");
        case RecoveryState::Corrupted:
            return Status::failed_precondition(
                "Corrupted recovery snapshot cannot be restored",
                "img.document");
        default:
            return Status::failed_precondition(
                "Unknown recovery snapshot state cannot be restored",
                "img.document");
    }
}

Result<void> require_editable(DocumentState state) {
    if (is_editable_state(state)) {
        return {};
    }
    return Status::failed_precondition(
        "Document is not editable in state: " + std::string(document_state_name(state)),
        "img.document");
}

Result<void> expect_object_begin(JsonReader& r, const char* label) {
    if (r.next() != Token::ObjectBegin) {
        return Status::parse_error(std::string(label) + ": expected object", "img.document");
    }
    return {};
}

std::string join_strings(const std::vector<std::string>& values, std::string_view separator) {
    std::string out;
    for (size_t i = 0; i < values.size(); ++i) {
        if (i > 0) {
            out += separator;
        }
        out += values[i];
    }
    return out;
}

template <typename T>
bool contains_value(const std::vector<T>& values, const T& needle) {
    return std::find(values.begin(), values.end(), needle) != values.end();
}

bool query_explicitly_includes_state(const ImageDocumentQuery& query,
                                     DocumentState state) {
    return contains_value(query.states, state);
}

template <typename QueryT>
bool owner_query_explicitly_includes_state(const QueryT& query,
                                           DocumentState state) {
    return contains_value(query.owner_document_states, state);
}

template <typename QueryT>
bool has_lifecycle_binding_requirements(const QueryT& query) {
    return query.require_lifecycle_bound ||
           query.require_project_binding ||
           query.require_timeline_binding ||
           query.require_history_binding ||
           query.require_delivery_binding;
}

template <typename QueryT>
bool lifecycle_route_matches_requirements(const node::ObjectLifecycleRoute& route,
                                          const QueryT& query) {
    if (query.require_lifecycle_bound && !route.is_bound()) {
        return false;
    }
    if (query.require_project_binding && !route.has_project_binding()) {
        return false;
    }
    if (query.require_timeline_binding && !route.has_timeline_binding()) {
        return false;
    }
    if (query.require_history_binding && !route.has_history_binding()) {
        return false;
    }
    if (query.require_delivery_binding && !route.has_delivery_binding()) {
        return false;
    }
    return true;
}

template <typename ResultT>
void assign_lifecycle_binding_flags(ResultT& result,
                                    const node::ObjectLifecycleRoute& route) {
    result.lifecycle_bound = route.is_bound();
    result.project_bound = route.has_project_binding();
    result.timeline_bound = route.has_timeline_binding();
    result.history_bound = route.has_history_binding();
    result.delivery_bound = route.has_delivery_binding();
}

template <typename QueryT>
void append_lifecycle_binding_metadata_filters(MetadataObjectQuery& metadata_query,
                                               std::string_view prefix,
                                               const QueryT& query) {
    const std::string base(prefix);
    if (query.require_lifecycle_bound) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{base + ".lifecycle_bound",
                               MetadataValue(true)});
    }
    if (query.require_project_binding) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{base + ".lifecycle_project_bound",
                               MetadataValue(true)});
    }
    if (query.require_timeline_binding) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{base + ".lifecycle_timeline_bound",
                               MetadataValue(true)});
    }
    if (query.require_history_binding) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{base + ".lifecycle_history_bound",
                               MetadataValue(true)});
    }
    if (query.require_delivery_binding) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{base + ".lifecycle_delivery_bound",
                               MetadataValue(true)});
    }
}

void append_search_token(std::string& haystack, std::string_view token) {
    const auto normalized = lower_copy(trim_copy(token));
    if (normalized.empty()) {
        return;
    }
    if (!haystack.empty()) {
        haystack.push_back(' ');
    }
    haystack += normalized;
}

template <typename IdT>
void append_id_search_token(std::string& haystack, const IdT& id) {
    if (!id.is_nil()) {
        append_search_token(haystack, id.to_string());
    }
}

void append_stable_id_search_token(std::string& haystack, const StableId& id) {
    if (!id.is_nil()) {
        append_search_token(haystack, id.to_string());
    }
}

const char* color_space_search_name(ColorSpace color_space) {
    switch (color_space) {
        case ColorSpace::Linear: return "Linear";
        case ColorSpace::sRGB: return "sRGB";
        case ColorSpace::Rec709: return "Rec.709";
        case ColorSpace::Rec2020: return "Rec.2020";
        case ColorSpace::ACEScg: return "ACEScg";
        case ColorSpace::ACES2065_1: return "ACES2065-1";
        case ColorSpace::DCI_P3: return "DCI-P3";
        case ColorSpace::Log_C: return "Log C";
        case ColorSpace::S_Log3: return "S-Log3";
        case ColorSpace::V_Log: return "V-Log";
        case ColorSpace::Custom: return "Custom";
        case ColorSpace::None:
        case ColorSpace::Count:
        default: return "";
    }
}

const char* transfer_function_search_name(TransferFunction transfer) {
    switch (transfer) {
        case TransferFunction::Linear: return "Linear";
        case TransferFunction::sRGB: return "sRGB";
        case TransferFunction::Gamma22: return "Gamma 2.2";
        case TransferFunction::Gamma26: return "Gamma 2.6";
        case TransferFunction::PQ: return "PQ";
        case TransferFunction::HLG: return "HLG";
        case TransferFunction::Log: return "Log";
        case TransferFunction::None:
        case TransferFunction::Count:
        default: return "";
    }
}

void append_version_search_text(std::string& haystack,
                                const DocumentVersionDescriptor& version) {
    append_search_token(haystack, version.label);
    append_stable_id_search_token(haystack, version.version_id);
    append_stable_id_search_token(haystack, version.lineage_id);
    append_stable_id_search_token(haystack, version.parent_version_id);
}

bool canvas_matches_source_query(const CanvasRegion& canvas,
                                 StableId source_asset_id,
                                 SourceFrameId source_frame_id,
                                 SourceVersionId source_version_id) {
    if (!source_asset_id.is_nil() && canvas.source_asset_id != source_asset_id) {
        return false;
    }
    if (!source_frame_id.is_nil() && canvas.source_frame_id != source_frame_id) {
        return false;
    }
    if (!source_version_id.is_nil() && canvas.source_version_id != source_version_id) {
        return false;
    }
    return true;
}

const DocumentLineageNode* find_lineage_node(const DocumentLineageGraph& graph,
                                             const StableId& synthetic_id) {
    auto it = std::find_if(graph.nodes.begin(), graph.nodes.end(),
                           [&](const DocumentLineageNode& node) {
                               return node.synthetic_id == synthetic_id;
                           });
    return it == graph.nodes.end() ? nullptr : &(*it);
}

bool graph_has_version_parent_edge(const DocumentLineageGraph& graph,
                                   LineageNodeKind kind,
                                   const StableId& parent_object_id,
                                   const StableId& child_object_id) {
    if (parent_object_id.is_nil() || child_object_id.is_nil()) {
        return false;
    }

    return std::any_of(graph.edges.begin(), graph.edges.end(),
                       [&](const DocumentLineageEdge& edge) {
                           if (edge.kind != LineageEdgeKind::VersionParent) {
                               return false;
                           }
                           const auto* from_node = find_lineage_node(graph, edge.from_node_id);
                           const auto* to_node = find_lineage_node(graph, edge.to_node_id);
                           return from_node != nullptr &&
                                  to_node != nullptr &&
                                  from_node->kind == kind &&
                                  to_node->kind == kind &&
                                  from_node->object_id == parent_object_id &&
                                  to_node->object_id == child_object_id;
                       });
}

bool document_matches_source_version_query(const ImageDocument& document,
                                           const ImageDocumentQuery& query) {
    const auto& genealogy = document.genealogy();
    const auto& source_version = genealogy.source_version;

    if (!query.source_version_id.is_nil() &&
        genealogy.source_version_id != query.source_version_id) {
        return false;
    }
    if (!query.source_version_lineage_id.is_nil() &&
        source_version.lineage_id != query.source_version_lineage_id) {
        return false;
    }
    if (!query.source_version_parent_version_id.is_nil()) {
        if (genealogy.source_version_id.is_nil()) {
            return false;
        }
        const auto lineage = document.lineage_graph();
        if (!graph_has_version_parent_edge(lineage,
                                           LineageNodeKind::SourceVersion,
                                           query.source_version_parent_version_id.raw(),
                                           genealogy.source_version_id.raw())) {
            return false;
        }
    }
    return true;
}

bool output_version_matches_query(const DocumentVersionDescriptor& version,
                                  const ImageDocumentQuery& query) {
    if (!query.output_version_id.is_nil() &&
        version.version_id != query.output_version_id.raw()) {
        return false;
    }
    if (!query.output_version_lineage_id.is_nil() &&
        version.lineage_id != query.output_version_lineage_id) {
        return false;
    }
    if (!query.output_version_parent_version_id.is_nil() &&
        version.parent_version_id != query.output_version_parent_version_id.raw()) {
        return false;
    }
    return true;
}

bool document_matches_output_version_query(const ImageDocument& document,
                                           const ImageDocumentQuery& query) {
    const bool has_output_version_filters =
        !query.output_version_id.is_nil() ||
        !query.output_version_lineage_id.is_nil() ||
        !query.output_version_parent_version_id.is_nil();
    if (!has_output_version_filters) {
        return true;
    }

    if (!query.output_version_id.is_nil() &&
        query.output_version_lineage_id.is_nil() &&
        query.output_version_parent_version_id.is_nil() &&
        document.genealogy().output_version_id == query.output_version_id) {
        return true;
    }

    if (output_version_matches_query(document.genealogy().output_version, query)) {
        return true;
    }

    return std::any_of(document.archived_output_versions().begin(),
                       document.archived_output_versions().end(),
                       [&](const DocumentVersionDescriptor& version) {
                           return output_version_matches_query(version, query);
                       });
}

template <typename F>
PixelRect aggregate_bounds(const std::vector<CanvasRegion>& canvases,
                           F&& selector,
                           bool enabled_only,
                           bool fallback_to_all) {
    PixelRect bounds;
    bool initialized = false;

    auto accumulate = [&](bool require_enabled) {
        for (const auto& canvas : canvases) {
            if (require_enabled && !canvas.enabled) {
                continue;
            }
            const auto rect = selector(canvas);
            bounds = initialized ? unite_pixel_rects(bounds, rect) : rect;
            initialized = true;
        }
    };

    accumulate(enabled_only);
    if (!initialized && enabled_only && fallback_to_all) {
        accumulate(false);
    }
    return initialized ? bounds : PixelRect{};
}

PixelRect active_export_bounds(const std::vector<CanvasRegion>& canvases) {
    return aggregate_bounds(
        canvases,
        [](const CanvasRegion& canvas) { return canvas.boundaries.export_region; },
        true,
        false);
}

bool pixel_rects_equal(const PixelRect& a, const PixelRect& b) {
    return a.x == b.x &&
           a.y == b.y &&
           a.width == b.width &&
           a.height == b.height;
}

bool canvas_boundaries_equal(const CanvasBoundaries& a, const CanvasBoundaries& b) {
    return pixel_rects_equal(a.canvas, b.canvas) &&
           pixel_rects_equal(a.crop, b.crop) &&
           pixel_rects_equal(a.visible, b.visible) &&
           pixel_rects_equal(a.export_region, b.export_region);
}

bool boundary_provenance_equal(const BoundaryProvenanceSet& a,
                               const BoundaryProvenanceSet& b) {
    return a.canvas == b.canvas &&
           a.crop == b.crop &&
           a.visible == b.visible &&
           a.export_region == b.export_region;
}

bool canvas_regions_equal_except_lock(const CanvasRegion& a, const CanvasRegion& b) {
    return a.id == b.id &&
           a.name == b.name &&
           canvas_boundaries_equal(a.boundaries, b.boundaries) &&
           boundary_provenance_equal(a.boundaries.provenance, b.boundaries.provenance) &&
           a.order == b.order &&
           a.enabled == b.enabled &&
           a.usage == b.usage &&
           a.source_asset_id == b.source_asset_id &&
           a.source_asset_name == b.source_asset_name &&
           a.source_asset_path == b.source_asset_path &&
           a.source_frame_id == b.source_frame_id &&
           a.source_version_id == b.source_version_id &&
           a.source_version_lineage_id == b.source_version_lineage_id &&
           a.source_version_parent_version_id == b.source_version_parent_version_id &&
           a.source_version_label == b.source_version_label &&
           a.dependency_ids == b.dependency_ids;
}

Result<void> require_locked_canvas_preserved(const CanvasRegion& existing,
                                             const CanvasRegion* updated) {
    if (!existing.locked) {
        return {};
    }
    if (updated == nullptr) {
        return Status::failed_precondition(
            "Locked canvas region cannot be removed until it is unlocked: " +
                id_to_string(existing.id),
            "img.document");
    }
    if (!canvas_regions_equal_except_lock(existing, *updated)) {
        return Status::failed_precondition(
            "Locked canvas region cannot be modified until it is unlocked: " +
                id_to_string(existing.id),
            "img.document");
    }
    return {};
}

Result<void> require_locked_canvases_preserved(
    const std::vector<CanvasRegion>& existing_canvases,
    const std::vector<CanvasRegion>& updated_canvases) {
    for (const auto& existing : existing_canvases) {
        if (!existing.locked) {
            continue;
        }

        auto it = std::find_if(updated_canvases.begin(), updated_canvases.end(),
                               [&](const CanvasRegion& candidate) {
                                   return candidate.id == existing.id;
                               });
        const CanvasRegion* updated = it == updated_canvases.end() ? nullptr : &(*it);
        HOLA_TRY(require_locked_canvas_preserved(existing, updated));
    }
    return {};
}

void normalize_version_descriptor(DocumentVersionDescriptor& descriptor,
                                  std::string_view fallback_label);

void normalize_genealogy(DocumentGenealogy& genealogy, ImageDocumentId owner_document_id) {
    genealogy.source_path = normalize_text(genealogy.source_path);
    genealogy.source_label = normalize_text(genealogy.source_label);
    genealogy.source_version_label = normalize_text(genealogy.source_version_label);
    genealogy.output_label = normalize_text(genealogy.output_label);
    normalize_version_descriptor(genealogy.source_version, genealogy.source_version_label);
    normalize_version_descriptor(genealogy.output_version, genealogy.output_label);

    if (!genealogy.source_version.version_id.is_nil() && genealogy.source_version_id.is_nil()) {
        genealogy.source_version_id = SourceVersionId(genealogy.source_version.version_id);
    }
    if (!genealogy.source_version_id.is_nil() && genealogy.source_version.version_id.is_nil()) {
        genealogy.source_version.version_id = genealogy.source_version_id.raw();
        normalize_version_descriptor(genealogy.source_version, genealogy.source_version_label);
    }
    if (!genealogy.output_version.version_id.is_nil() && genealogy.output_version_id.is_nil()) {
        genealogy.output_version_id = OutputVersionId(genealogy.output_version.version_id);
    }
    if (!genealogy.output_version_id.is_nil() && genealogy.output_version.version_id.is_nil()) {
        genealogy.output_version.version_id = genealogy.output_version_id.raw();
        normalize_version_descriptor(genealogy.output_version, genealogy.output_label);
    }
    if (genealogy.source_version_label.empty() && !genealogy.source_version.label.empty()) {
        genealogy.source_version_label = genealogy.source_version.label;
    }
    if (genealogy.output_label.empty() && !genealogy.output_version.label.empty()) {
        genealogy.output_label = genealogy.output_version.label;
    }
    if (genealogy.source_version.label.empty()) {
        genealogy.source_version.label = genealogy.source_version_label;
    }
    if (genealogy.output_version.label.empty()) {
        genealogy.output_version.label = genealogy.output_label;
    }

    normalize_typed_ids(genealogy.ancestor_document_ids);

    if (!genealogy.parent_document_id.is_nil()) {
        genealogy.ancestor_document_ids.erase(
            std::remove(genealogy.ancestor_document_ids.begin(),
                        genealogy.ancestor_document_ids.end(),
                        genealogy.parent_document_id),
            genealogy.ancestor_document_ids.end());
    }
    if (!owner_document_id.is_nil()) {
        genealogy.ancestor_document_ids.erase(
            std::remove(genealogy.ancestor_document_ids.begin(),
                        genealogy.ancestor_document_ids.end(),
                        owner_document_id),
            genealogy.ancestor_document_ids.end());
    }
}

Result<void> normalize_canvas_region(CanvasRegion& canvas, size_t index) {
    if (canvas.id.is_nil()) {
        canvas.id = CanvasRegionId::generate();
    }
    if (trim_copy(canvas.name).empty()) {
        canvas.name = "Canvas " + std::to_string(index + 1);
    } else {
        canvas.name = trim_copy(canvas.name);
    }
    if (!is_valid_canvas_layer_role(canvas.layer_role)) {
        return Status::invalid_argument(
            "Canvas layer_role is invalid",
            "img.document");
    }
    canvas.usage = normalize_text(canvas.usage);
    canvas.source_asset_name = normalize_text(canvas.source_asset_name);
    canvas.source_asset_path = normalize_text(canvas.source_asset_path);
    canvas.source_version_label = normalize_text(canvas.source_version_label);
    if (canvas.source_asset_id.is_nil()) {
        canvas.source_asset_name.clear();
        canvas.source_asset_path.clear();
    }
    if (canvas.source_version_id.is_nil()) {
        canvas.source_version_lineage_id = StableId{};
        canvas.source_version_parent_version_id = StableId{};
        canvas.source_version_label.clear();
    } else if (canvas.source_version_lineage_id.is_nil()) {
        canvas.source_version_lineage_id = canvas.source_version_id.raw();
    }
    normalize_dependency_ids(canvas.dependency_ids);
    HOLA_TRY(canvas.boundaries.validate_and_normalize());
    if (!canvas.source_frame_id.is_nil() && canvas.source_asset_id.is_nil()) {
        return Status::invalid_argument(
            "Canvas source_frame_id requires a source_asset_id",
            "img.document");
    }
    if (!canvas.source_version_id.is_nil() && canvas.source_asset_id.is_nil()) {
        return Status::invalid_argument(
            "Canvas source_version_id requires a source_asset_id",
            "img.document");
    }
    return {};
}

bool canvas_layer_role_requires_export(CanvasLayerRole role) {
    return role != CanvasLayerRole::Mask &&
           role != CanvasLayerRole::Reference;
}

struct CanvasHierarchySummary {
    i32 root_canvas_count = 0;
    i32 nested_canvas_count = 0;
    i32 leaf_canvas_count = 0;
    i32 leaf_export_gap_count = 0;
    i32 max_depth = 0;
};

CanvasHierarchySummary summarize_canvas_hierarchy(
    const std::vector<CanvasRegion>& canvases) {
    CanvasHierarchySummary summary;
    std::unordered_map<CanvasRegionId, const CanvasRegion*> canvas_lookup;
    std::unordered_map<CanvasRegionId, i32> child_counts;
    canvas_lookup.reserve(canvases.size());
    child_counts.reserve(canvases.size());

    for (const auto& canvas : canvases) {
        canvas_lookup.insert_or_assign(canvas.id, &canvas);
        child_counts.insert_or_assign(canvas.id, 0);
        if (canvas.parent_canvas_id.is_nil()) {
            ++summary.root_canvas_count;
        } else {
            ++summary.nested_canvas_count;
            auto child_count_it = child_counts.find(canvas.parent_canvas_id);
            if (child_count_it == child_counts.end()) {
                child_counts.insert_or_assign(canvas.parent_canvas_id, 1);
            } else {
                ++child_count_it->second;
            }
        }
    }

    for (const auto& canvas : canvases) {
        i32 depth = 0;
        auto parent_id = canvas.parent_canvas_id;
        while (!parent_id.is_nil()) {
            auto parent_it = canvas_lookup.find(parent_id);
            if (parent_it == canvas_lookup.end()) {
                break;
            }
            ++depth;
            parent_id = parent_it->second->parent_canvas_id;
        }
        summary.max_depth = std::max(summary.max_depth, depth);

        const auto child_count_it = child_counts.find(canvas.id);
        const bool is_leaf = child_count_it == child_counts.end() ||
                             child_count_it->second == 0;
        if (!is_leaf) {
            continue;
        }

        ++summary.leaf_canvas_count;
        if (canvas.enabled &&
            canvas_layer_role_requires_export(canvas.layer_role) &&
            canvas.boundaries.export_region.is_empty()) {
            ++summary.leaf_export_gap_count;
        }
    }

    return summary;
}

std::pair<std::string, std::string> resolve_canvas_source_asset_descriptor(
    const ImageDocument& document,
    const CanvasRegion& canvas,
    const AssetRegistry* asset_registry) {
    std::pair<std::string, std::string> descriptor;
    if (!canvas.source_asset_id.is_nil() && asset_registry != nullptr) {
        if (const auto* asset = asset_registry->find(canvas.source_asset_id)) {
            descriptor.first = asset->name;
            descriptor.second = asset->source_path;
        }
    }

    if (descriptor.first.empty()) {
        descriptor.first = canvas.source_asset_name;
    }
    if (descriptor.second.empty()) {
        descriptor.second = canvas.source_asset_path;
    }

    if (descriptor.first.empty() &&
        (canvas.source_asset_id.is_nil() ||
         canvas.source_asset_id == document.genealogy().source_asset_id)) {
        descriptor.first = document.genealogy().source_label;
    }
    if (descriptor.second.empty() &&
        (canvas.source_asset_id.is_nil() ||
         canvas.source_asset_id == document.genealogy().source_asset_id)) {
        descriptor.second = document.genealogy().source_path;
    }

    return descriptor;
}

DocumentVersionDescriptor resolve_canvas_source_version_descriptor(
    const ImageDocument& document,
    const CanvasRegion& canvas) {
    if (canvas.source_version_id.is_nil()) {
        return {};
    }

    const auto& source_version = document.genealogy().source_version;
    if (source_version.is_valid() &&
        ((!document.genealogy().source_version_id.is_nil() &&
          canvas.source_version_id == document.genealogy().source_version_id) ||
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

bool canvas_matches_source_version_query(const ImageDocument& document,
                                         const CanvasRegion& canvas,
                                         const ImageCanvasQuery& query) {
    if (!canvas_matches_source_query(canvas,
                                     query.source_asset_id,
                                     query.source_frame_id,
                                     query.source_version_id)) {
        return false;
    }
    if (query.source_version_lineage_id.is_nil() &&
        query.source_version_parent_version_id.is_nil()) {
        return true;
    }

    const auto source_version = resolve_canvas_source_version_descriptor(document, canvas);
    if (!query.source_version_lineage_id.is_nil() &&
        source_version.lineage_id != query.source_version_lineage_id) {
        return false;
    }
    if (!query.source_version_parent_version_id.is_nil() &&
        source_version.parent_version_id != query.source_version_parent_version_id) {
        return false;
    }
    return true;
}

bool canvas_matches_owner_output_version_query(const ImageDocument& document,
                                               const ImageCanvasQuery& query) {
    if (!query.owner_output_version_id.is_nil() &&
        document.genealogy().output_version_id != query.owner_output_version_id) {
        return false;
    }

    const auto& output_version = document.genealogy().output_version;
    if (!query.owner_output_version_lineage_id.is_nil() &&
        output_version.lineage_id != query.owner_output_version_lineage_id) {
        return false;
    }
    if (!query.owner_output_version_parent_version_id.is_nil() &&
        output_version.parent_version_id != query.owner_output_version_parent_version_id) {
        return false;
    }
    return true;
}

Result<void> normalize_dependency(DocumentDependency& dependency) {
    dependency.role = normalize_text(dependency.role);
    dependency.locator = normalize_text(dependency.locator);
    dependency.version_label = normalize_text(dependency.version_label);
    dependency.checksum = normalize_text(dependency.checksum);
    if (dependency.object_id.is_nil() && dependency.locator.empty()) {
        return Status::invalid_argument(
            "DocumentDependency must reference an object or locator",
            "img.document");
    }
    if (dependency.estimated_bytes < 0) {
        return Status::invalid_argument(
            "Dependency estimated bytes cannot be negative",
            "img.document");
    }
    return {};
}

bool dependency_object_is_resolved(const StableId& object_id,
                                   DependencyKind kind,
                                   const AssetRegistry* asset_registry) {
    if (object_id.is_nil()) {
        return false;
    }

    switch (kind) {
        case DependencyKind::Asset:
            return asset_registry == nullptr || asset_registry->find(object_id) != nullptr;
        case DependencyKind::SourceFrame:
        case DependencyKind::SourceVersion:
        case DependencyKind::OutputVersion:
        case DependencyKind::ExternalObject:
            return ObjectRegistry::instance().contains(object_id);
        default:
            return true;
    }
}

void normalize_version_descriptor(DocumentVersionDescriptor& descriptor,
                                  std::string_view fallback_label) {
    descriptor.label = normalize_text(descriptor.label);
    if (descriptor.label.empty()) {
        descriptor.label = normalize_text(fallback_label);
    }
    if (!descriptor.version_id.is_nil() && descriptor.lineage_id.is_nil()) {
        descriptor.lineage_id = descriptor.version_id;
    }
    if (descriptor.revision == 0) {
        descriptor.revision = 1;
    }
    if (descriptor.generation < 0) {
        descriptor.generation = 0;
    }
    if (descriptor.created_at_us < 0) {
        descriptor.created_at_us = 0;
    }
}

DocumentVersionDescriptor make_version_descriptor(const StableId& version_id,
                                                  std::string_view label,
                                                  i64 created_at_us,
                                                  bool locked) {
    if (version_id.is_nil()) {
        auto boundary = node::make_initial_version(label);
        boundary.locked = locked;
        return DocumentVersionDescriptor::from_boundary(boundary, created_at_us);
    }

    DocumentVersionDescriptor descriptor;
    descriptor.version_id = version_id;
    descriptor.lineage_id = version_id;
    descriptor.revision = 1;
    descriptor.generation = 0;
    descriptor.locked = locked;
    descriptor.created_at_us = created_at_us;
    descriptor.label = normalize_text(label);
    return descriptor;
}

DocumentVersionDescriptor fork_version_descriptor(
    const DocumentVersionDescriptor& current,
    std::string_view label,
    i64 created_at_us,
    bool locked) {
    auto boundary = current.is_valid() && !current.version_id.is_nil()
        ? node::make_next_version(current.to_boundary(), label)
        : node::make_initial_version(label);
    boundary.locked = locked;
    return DocumentVersionDescriptor::from_boundary(boundary, created_at_us);
}

void merge_archived_output_version(std::vector<DocumentVersionDescriptor>& versions,
                                   const DocumentVersionDescriptor& version) {
    if (!version.is_valid() || version.version_id.is_nil()) {
        return;
    }

    auto it = std::find_if(versions.begin(), versions.end(),
                           [&](const DocumentVersionDescriptor& existing) {
                               return existing.version_id == version.version_id;
                           });
    if (it == versions.end()) {
        versions.push_back(version);
        return;
    }
    *it = version;
}

void normalize_lifecycle_route(node::ObjectLifecycleRoute& route,
                               ProjectId project_id) {
    if (!project_id.is_nil() && !route.project.is_valid()) {
        route.project = node::make_internal_anchor(
            node::ObjectKind::Project,
            project_id.raw(),
            "hola.img.document");
    }
}

bool same_anchor(const node::LifecycleAnchor& a, const node::LifecycleAnchor& b) {
    return a.kind == b.kind &&
           a.object_id == b.object_id &&
           a.interface_name == b.interface_name &&
           a.external_locator == b.external_locator;
}

bool same_route(const node::ObjectLifecycleRoute& a,
                const node::ObjectLifecycleRoute& b) {
    return same_anchor(a.project, b.project) &&
           same_anchor(a.timeline, b.timeline) &&
           same_anchor(a.history, b.history) &&
           same_anchor(a.delivery, b.delivery);
}

Status serialize_lifecycle_anchor(const node::LifecycleAnchor& anchor,
                                  JsonWriter& w) {
    w.begin_object();
    w.write("kind", static_cast<i64>(anchor.kind));
    w.write("object_id", stable_id_to_string(anchor.object_id));
    w.write("interface_name", std::string_view(anchor.interface_name));
    w.write("external_locator", std::string_view(anchor.external_locator));
    w.end_object();
    return {};
}

Result<node::LifecycleAnchor> deserialize_lifecycle_anchor(JsonReader& r,
                                                           const char* label) {
    HOLA_TRY(expect_object_begin(r, label));

    node::LifecycleAnchor anchor;
    while (true) {
        auto tok = r.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error(std::string(label) + ": expected key",
                                       "img.document");
        }

        std::string key(r.string_value());
        tok = r.next();
        if (key == "kind") {
            anchor.kind = static_cast<node::ObjectKind>(r.integer_value());
        } else if (key == "object_id") {
            auto parsed = parse_stable_id_or_nil(r.string_value());
            if (!parsed.ok()) return parsed.error();
            anchor.object_id = parsed.value();
        } else if (key == "interface_name") {
            anchor.interface_name = std::string(r.string_value());
        } else if (key == "external_locator") {
            anchor.external_locator = std::string(r.string_value());
        } else {
            r.skip_value();
        }
    }

    if (anchor.is_valid()) {
        HOLA_TRY(anchor.validate());
    }
    return anchor;
}

Status serialize_lifecycle_route(const node::ObjectLifecycleRoute& route,
                                 JsonWriter& w) {
    w.begin_object();
    w.key("project");
    serialize_lifecycle_anchor(route.project, w);
    w.key("timeline");
    serialize_lifecycle_anchor(route.timeline, w);
    w.key("history");
    serialize_lifecycle_anchor(route.history, w);
    w.key("delivery");
    serialize_lifecycle_anchor(route.delivery, w);
    w.end_object();
    return {};
}

Result<node::ObjectLifecycleRoute> deserialize_lifecycle_route(JsonReader& r) {
    HOLA_TRY(expect_object_begin(r, "ObjectLifecycleRoute"));

    node::ObjectLifecycleRoute route;
    while (true) {
        auto tok = r.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error("ObjectLifecycleRoute: expected key",
                                       "img.document");
        }

        std::string key(r.string_value());
        if (key == "project") {
            auto anchor = deserialize_lifecycle_anchor(r, "ObjectLifecycleRoute.project");
            if (!anchor.ok()) return anchor.error();
            route.project = anchor.value();
        } else if (key == "timeline") {
            auto anchor = deserialize_lifecycle_anchor(r, "ObjectLifecycleRoute.timeline");
            if (!anchor.ok()) return anchor.error();
            route.timeline = anchor.value();
        } else if (key == "history") {
            auto anchor = deserialize_lifecycle_anchor(r, "ObjectLifecycleRoute.history");
            if (!anchor.ok()) return anchor.error();
            route.history = anchor.value();
        } else if (key == "delivery") {
            auto anchor = deserialize_lifecycle_anchor(r, "ObjectLifecycleRoute.delivery");
            if (!anchor.ok()) return anchor.error();
            route.delivery = anchor.value();
        } else {
            r.skip_value();
        }
    }

    HOLA_TRY(route.validate());
    return route;
}

void sort_canvases(std::vector<CanvasRegion>& canvases) {
    std::stable_sort(canvases.begin(), canvases.end(),
                     [](const CanvasRegion& a, const CanvasRegion& b) {
                         if (a.order != b.order) {
                            return a.order < b.order;
                         }
                         return a.name < b.name;
                     });
}

void append_boundary_provenance_search_text(std::string& text,
                                            const CanvasBoundaries& boundaries) {
    append_search_token(text, boundary_provenance_name(boundaries.provenance.canvas));
    append_search_token(text, boundary_provenance_name(boundaries.provenance.crop));
    append_search_token(text, boundary_provenance_name(boundaries.provenance.visible));
    append_search_token(text, boundary_provenance_name(boundaries.provenance.export_region));
}

std::string build_search_text(const ImageDocument& document, const AssetRegistry* asset_registry) {
    std::string text;
    append_search_token(text, document.name());
    append_search_token(text, document.description());
    append_search_token(text, document_state_name(document.state()));
    append_search_token(text, join_strings(document.tags(), " "));
    append_search_token(text, document.genealogy().source_label);
    append_search_token(text, document.genealogy().source_path);
    append_search_token(text, document.genealogy().source_version_label);
    append_search_token(text, document.genealogy().output_label);
    append_stable_id_search_token(text, document.genealogy().source_asset_id);
    append_id_search_token(text, document.genealogy().source_frame_id);
    append_id_search_token(text, document.genealogy().source_version_id);
    append_id_search_token(text, document.genealogy().output_version_id);
    append_id_search_token(text, document.genealogy().parent_document_id);
    append_version_search_text(text, document.genealogy().source_version);
    append_version_search_text(text, document.genealogy().output_version);
    append_search_token(text, get_format_info(document.resolution().pixel_format).name);
    append_search_token(text, color_space_search_name(document.resolution().color_space));
    append_search_token(text, transfer_function_search_name(document.resolution().transfer));
    append_search_token(text, length_unit_name(document.size_semantics().default_length_unit));
    append_search_token(text,
                        pixel_geometry_name(
                            document.size_semantics().default_measurement_geometry));
    append_boundary_provenance_search_text(text, document.document_boundaries());
    for (const auto& ancestor_id : document.genealogy().ancestor_document_ids) {
        append_id_search_token(text, ancestor_id);
    }
    for (const auto& version : document.archived_output_versions()) {
        append_version_search_text(text, version);
    }

    for (const auto& canvas : document.canvases()) {
        append_search_token(text, canvas.name);
        append_search_token(text, canvas.usage);
        append_stable_id_search_token(text, canvas.source_asset_id);
        append_id_search_token(text, canvas.source_frame_id);
        append_id_search_token(text, canvas.source_version_id);
        append_version_search_text(text,
                                   resolve_canvas_source_version_descriptor(document, canvas));
        const auto canvas_source_asset =
            resolve_canvas_source_asset_descriptor(document, canvas, asset_registry);
        append_search_token(text, canvas_source_asset.first);
        append_search_token(text, canvas_source_asset.second);
        append_boundary_provenance_search_text(text, canvas.boundaries);
    }

    for (const auto& dependency : document.dependencies()) {
        append_search_token(text, dependency_kind_name(dependency.kind));
        append_search_token(text, dependency.role);
        append_search_token(text, dependency.locator);
        append_search_token(text, dependency.version_label);
        append_stable_id_search_token(text, dependency.object_id);
        if (!dependency.object_id.is_nil() && asset_registry != nullptr &&
            dependency.kind == DependencyKind::Asset) {
            if (const auto* asset = asset_registry->find(dependency.object_id)) {
                append_search_token(text, asset->name);
                append_search_token(text, asset->source_path);
            }
        }
    }

    if (!document.genealogy().source_asset_id.is_nil() && asset_registry != nullptr) {
        if (const auto* asset = asset_registry->find(document.genealogy().source_asset_id)) {
            append_search_token(text, asset->name);
            append_search_token(text, asset->source_path);
        }
    }

    return text;
}

std::string build_canvas_search_text(const ImageDocument& document,
                                     const CanvasRegion& canvas,
                                     const AssetRegistry* asset_registry) {
    std::string text;
    append_search_token(text, canvas.name);
    append_search_token(text, canvas.usage);
    append_search_token(text, canvas_layer_role_name(canvas.layer_role));
    append_search_token(text, canvas.parent_canvas_id.is_nil() ? "root" : "child");
    append_search_token(text, document.name());
    append_search_token(text, document.description());
    append_search_token(text, document_state_name(document.state()));
    append_search_token(text, join_strings(document.tags(), " "));
    append_search_token(text, document.genealogy().source_label);
    append_search_token(text, document.genealogy().source_path);
    append_search_token(text, document.genealogy().source_version_label);
    append_search_token(text, document.genealogy().output_label);
    append_id_search_token(text, canvas.id);
    append_stable_id_search_token(text, canvas.source_asset_id);
    append_id_search_token(text, canvas.source_frame_id);
    append_id_search_token(text, canvas.source_version_id);
    append_id_search_token(text, canvas.parent_canvas_id);
    append_id_search_token(text, document.id());
    append_id_search_token(text, document.genealogy().parent_document_id);
    append_id_search_token(text, document.genealogy().output_version_id);
    append_version_search_text(text, document.genealogy().source_version);
    append_version_search_text(text, document.genealogy().output_version);
    append_boundary_provenance_search_text(text, canvas.boundaries);

    for (const auto& dependency_id : canvas.dependency_ids) {
        append_stable_id_search_token(text, dependency_id);
    }

    const auto canvas_source_asset =
        resolve_canvas_source_asset_descriptor(document, canvas, asset_registry);
    append_version_search_text(text,
                               resolve_canvas_source_version_descriptor(document, canvas));
    append_search_token(text, canvas_source_asset.first);
    append_search_token(text, canvas_source_asset.second);

    return text;
}

std::string build_version_search_text(const ImageDocument& document,
                                      const DocumentVersionDescriptor& version,
                                      DocumentVersionScope scope) {
    std::string text;
    append_search_token(text, document.name());
    append_search_token(text, document.description());
    append_search_token(text, document_state_name(document.state()));
    append_search_token(text, join_strings(document.tags(), " "));
    append_search_token(text, document.genealogy().source_label);
    append_search_token(text, document.genealogy().source_path);
    append_search_token(text, document.genealogy().source_version_label);
    append_search_token(text, document.genealogy().output_label);
    append_search_token(text, document_version_scope_name(scope));
    append_id_search_token(text, document.id());
    append_id_search_token(text, document.genealogy().parent_document_id);
    append_id_search_token(text, document.genealogy().source_version_id);
    append_id_search_token(text, document.genealogy().output_version_id);
    append_version_search_text(text, version);
    return text;
}

std::pair<std::string, std::string> resolve_dependency_asset_descriptor(
    const DependencyHealthRecord& record,
    const AssetRegistry* asset_registry) {
    if (record.object_id.is_nil() || record.kind != DependencyKind::Asset ||
        asset_registry == nullptr) {
        return {};
    }

    if (const auto* asset = asset_registry->find(record.object_id)) {
        return {asset->name, asset->source_path};
    }
    return {};
}

std::string build_dependency_search_text(const ImageDocument& document,
                                         const DependencyHealthRecord& dependency,
                                         std::string_view asset_name,
                                         std::string_view asset_path) {
    std::string text;
    append_search_token(text, document.name());
    append_search_token(text, document.description());
    append_search_token(text, document_state_name(document.state()));
    append_search_token(text, join_strings(document.tags(), " "));
    append_search_token(text, dependency_kind_name(dependency.kind));
    append_search_token(text, dependency_state_name(dependency.state));
    append_search_token(text, dependency.role);
    append_search_token(text, dependency.locator);
    append_search_token(text, dependency.version_label);
    append_search_token(text, asset_name);
    append_search_token(text, asset_path);
    append_stable_id_search_token(text, dependency.object_id);
    append_id_search_token(text, document.id());
    return text;
}

ImageCanvasSearchResult make_canvas_search_result(
    const ImageDocument& document,
    const CanvasRegion& canvas,
    const DocumentGovernanceProfile& governance,
    const AssetRegistry* asset_registry) {
    const auto source_version = resolve_canvas_source_version_descriptor(document, canvas);
    const auto source_asset = resolve_canvas_source_asset_descriptor(document,
                                                                     canvas,
                                                                     asset_registry);

    ImageCanvasSearchResult result;
    result.canvas_id = canvas.id;
    result.parent_canvas_id = canvas.parent_canvas_id;
    result.owner_document_id = document.id();
    result.owner_parent_document_id = document.genealogy().parent_document_id;
    result.project_id = document.project_id();
    result.source_asset_id = canvas.source_asset_id;
    result.source_asset_name = source_asset.first;
    result.source_asset_path = source_asset.second;
    result.source_frame_id = canvas.source_frame_id;
    result.source_version_id = canvas.source_version_id;
    result.source_version_lineage_id = source_version.lineage_id;
    result.source_version_parent_version_id = source_version.parent_version_id;
    result.owner_output_version_id = document.genealogy().output_version_id;
    result.owner_output_version_lineage_id = document.genealogy().output_version.lineage_id;
    result.owner_output_version_parent_version_id =
        document.genealogy().output_version.parent_version_id;
    result.document_name = document.name();
    result.canvas_name = canvas.name;
    result.usage = canvas.usage;
    result.source_version_label = source_version.label;
    result.layer_role = canvas.layer_role;
    if (result.source_version_label.empty() && canvas.source_version_id.is_nil()) {
        result.source_version_label = document.genealogy().source_version.label.empty()
            ? document.genealogy().source_version_label
            : document.genealogy().source_version.label;
    }
    result.canvas_bounds = canvas.boundaries.canvas;
    result.crop_bounds = canvas.boundaries.crop;
    result.visible_bounds = canvas.boundaries.visible;
    result.export_bounds = canvas.boundaries.export_region;
    result.order = canvas.order;
    result.dependency_count = static_cast<i64>(canvas.dependency_ids.size());
    result.revision = static_cast<i64>(document.revision());
    result.created_at_us = document.created_at_us();
    result.modified_at_us = document.modified_at_us();
    result.enabled = canvas.enabled;
    result.locked = canvas.locked;
    result.root_canvas = canvas.parent_canvas_id.is_nil();
    result.owner_export_ready = governance.export_ready;
    result.owner_heavyweight_governance = document.requires_heavyweight_governance();
    result.lifecycle_bound = document.lifecycle_route().is_bound();
    result.project_bound = document.lifecycle_route().has_project_binding();
    result.timeline_bound = document.lifecycle_route().has_timeline_binding();
    result.history_bound = document.lifecycle_route().has_history_binding();
    result.delivery_bound = document.lifecycle_route().has_delivery_binding();
    result.owner_document_state = document.state();
    result.owner_governance_tier = governance.tier;
    result.owner_governance_health = governance.health;
    return result;
}

ImageDocumentVersionSearchResult make_version_search_result(
    const ImageDocument& document,
    const DocumentVersionDescriptor& version,
    DocumentVersionScope scope,
    bool current,
    const DocumentGovernanceProfile& governance) {
    ImageDocumentVersionSearchResult result;
    result.owner_document_id = document.id();
    result.project_id = document.project_id();
    result.owner_output_version_id = document.genealogy().output_version_id;
    result.version_id = version.version_id;
    result.lineage_id = version.lineage_id;
    result.parent_version_id = version.parent_version_id;
    result.scope = scope;
    result.document_name = document.name();
    result.label = version.label;
    result.revision = version.revision;
    result.generation = version.generation;
    result.created_at_us = version.created_at_us;
    result.current = current;
    result.locked = version.locked;
    result.owner_document_state = document.state();
    result.owner_governance_tier = governance.tier;
    result.owner_governance_health = governance.health;
    result.lifecycle_bound = document.lifecycle_route().is_bound();
    result.project_bound = document.lifecycle_route().has_project_binding();
    result.timeline_bound = document.lifecycle_route().has_timeline_binding();
    result.history_bound = document.lifecycle_route().has_history_binding();
    result.delivery_bound = document.lifecycle_route().has_delivery_binding();
    return result;
}

DocumentDependencySearchResult make_dependency_search_result(
    const ImageDocument& document,
    const DependencyHealthRecord& dependency,
    const DocumentGovernanceProfile& governance,
    std::string asset_name,
    std::string asset_path) {
    DocumentDependencySearchResult result;
    result.synthetic_id = dependency.synthetic_id;
    result.owner_document_id = document.id();
    result.project_id = document.project_id();
    result.object_id = dependency.object_id;
    result.document_name = document.name();
    result.asset_name = std::move(asset_name);
    result.asset_path = std::move(asset_path);
    result.kind = dependency.kind;
    result.state = dependency.state;
    result.role = dependency.role;
    result.locator = dependency.locator;
    result.version_label = dependency.version_label;
    result.estimated_bytes = dependency.estimated_bytes;
    result.reference_count = dependency.reference_count;
    result.created_at_us = document.created_at_us();
    result.modified_at_us = document.modified_at_us();
    result.revision = static_cast<i64>(document.revision());
    result.required = dependency.required;
    result.owner_export_ready = governance.export_ready;
    result.owner_heavyweight_governance = document.requires_heavyweight_governance();
    assign_lifecycle_binding_flags(result, document.lifecycle_route());
    result.owner_document_state = document.state();
    result.owner_governance_tier = governance.tier;
    result.owner_governance_health = governance.health;
    return result;
}

std::string build_lineage_node_search_text(const ImageDocument& document,
                                           const DocumentLineageNode& node) {
    std::string text;
    append_search_token(text, document.name());
    append_search_token(text, document.description());
    append_search_token(text, document_state_name(document.state()));
    append_search_token(text, join_strings(document.tags(), " "));
    append_search_token(text, lineage_node_kind_name(node.kind));
    append_search_token(text, node.scope);
    append_search_token(text, node.label);
    append_stable_id_search_token(text, node.synthetic_id);
    append_stable_id_search_token(text, node.object_id);
    append_id_search_token(text, document.id());
    append_id_search_token(text, document.genealogy().parent_document_id);
    if (node.kind == LineageNodeKind::CanvasRegion) {
        auto canvas_it = std::find_if(document.canvases().begin(),
                                      document.canvases().end(),
                                      [&](const CanvasRegion& canvas) {
                                          return canvas.id.raw() == node.object_id;
                                      });
        if (canvas_it != document.canvases().end()) {
            append_search_token(text, canvas_it->usage);
            append_search_token(text, canvas_it->enabled ? "enabled" : "disabled");
            append_search_token(text, canvas_it->locked ? "locked" : "unlocked");
            append_stable_id_search_token(text, canvas_it->source_asset_id);
            append_id_search_token(text, canvas_it->source_frame_id);
            append_id_search_token(text, canvas_it->source_version_id);
            append_search_token(text, canvas_it->source_asset_name);
            append_search_token(text, canvas_it->source_asset_path);
            append_search_token(text, canvas_it->source_version_label);
            append_version_search_text(text,
                                       resolve_canvas_source_version_descriptor(
                                           document,
                                           *canvas_it));
            const auto source_asset = resolve_canvas_source_asset_descriptor(document,
                                                                            *canvas_it,
                                                                            nullptr);
            append_search_token(text, source_asset.first);
            append_search_token(text, source_asset.second);
        }
    }
    return text;
}

std::string build_lineage_edge_search_text(const ImageDocument& document,
                                           const DocumentLineageGraph& graph,
                                           const DocumentLineageEdge& edge) {
    std::string text;
    append_search_token(text, document.name());
    append_search_token(text, document.description());
    append_search_token(text, document_state_name(document.state()));
    append_search_token(text, join_strings(document.tags(), " "));
    append_search_token(text, lineage_edge_kind_name(edge.kind));
    append_search_token(text, edge.note);
    append_stable_id_search_token(text, edge.synthetic_id);
    append_stable_id_search_token(text, edge.from_node_id);
    append_stable_id_search_token(text, edge.to_node_id);
    append_id_search_token(text, document.id());

    if (const auto* from_node = find_lineage_node(graph, edge.from_node_id)) {
        append_search_token(text, lineage_node_kind_name(from_node->kind));
        append_search_token(text, from_node->scope);
        append_search_token(text, from_node->label);
        append_stable_id_search_token(text, from_node->object_id);
    }
    if (const auto* to_node = find_lineage_node(graph, edge.to_node_id)) {
        append_search_token(text, lineage_node_kind_name(to_node->kind));
        append_search_token(text, to_node->scope);
        append_search_token(text, to_node->label);
        append_stable_id_search_token(text, to_node->object_id);
    }

    return text;
}

DocumentLineageNodeSearchResult make_lineage_node_search_result(
    const ImageDocument& document,
    const DocumentLineageNode& node,
    const DocumentGovernanceProfile& governance) {
    DocumentLineageNodeSearchResult result;
    result.synthetic_id = node.synthetic_id;
    result.owner_document_id = document.id();
    result.project_id = document.project_id();
    result.object_id = node.object_id;
    result.kind = node.kind;
    result.document_name = document.name();
    result.scope = node.scope;
    result.label = node.label;
    result.created_at_us = document.created_at_us();
    result.modified_at_us = document.modified_at_us();
    result.revision = static_cast<i64>(document.revision());
    result.primary = node.primary;
    result.terminal = node.terminal;
    result.owner_export_ready = governance.export_ready;
    result.owner_heavyweight_governance = document.requires_heavyweight_governance();
    assign_lifecycle_binding_flags(result, document.lifecycle_route());
    result.owner_document_state = document.state();
    result.owner_governance_tier = governance.tier;
    result.owner_governance_health = governance.health;
    return result;
}

DocumentLineageEdgeSearchResult make_lineage_edge_search_result(
    const ImageDocument& document,
    const DocumentLineageGraph& graph,
    const DocumentLineageEdge& edge,
    const DocumentGovernanceProfile& governance) {
    DocumentLineageEdgeSearchResult result;
    result.synthetic_id = edge.synthetic_id;
    result.owner_document_id = document.id();
    result.project_id = document.project_id();
    result.from_node_id = edge.from_node_id;
    result.to_node_id = edge.to_node_id;
    result.document_name = document.name();
    result.kind = edge.kind;
    result.note = edge.note;
    result.created_at_us = document.created_at_us();
    result.modified_at_us = document.modified_at_us();
    result.revision = static_cast<i64>(document.revision());
    result.required = edge.required;
    result.owner_export_ready = governance.export_ready;
    result.owner_heavyweight_governance = document.requires_heavyweight_governance();
    assign_lifecycle_binding_flags(result, document.lifecycle_route());
    result.owner_document_state = document.state();
    result.owner_governance_tier = governance.tier;
    result.owner_governance_health = governance.health;

    if (const auto* from_node = find_lineage_node(graph, edge.from_node_id)) {
        result.from_object_id = from_node->object_id;
        result.from_kind = from_node->kind;
        result.from_scope = from_node->scope;
        result.from_label = from_node->label;
    }
    if (const auto* to_node = find_lineage_node(graph, edge.to_node_id)) {
        result.to_object_id = to_node->object_id;
        result.to_kind = to_node->kind;
        result.to_scope = to_node->scope;
        result.to_label = to_node->label;
    }

    return result;
}

bool matches_query_text(const ImageDocument& document,
                        const AssetRegistry* asset_registry,
                        std::string_view text) {
    if (text.empty()) {
        return true;
    }
    auto haystack = build_search_text(document, asset_registry);
    auto needle = lower_copy(text);
    return haystack.find(needle) != std::string::npos;
}

bool matches_interval(i64 value, i64 from, i64 to) {
    if (from > 0 && value < from) {
        return false;
    }
    if (to > 0 && value > to) {
        return false;
    }
    return true;
}

bool matches_exact_token(std::string_view value, std::string_view needle) {
    if (needle.empty()) {
        return true;
    }
    return normalize_text(value) == normalize_text(needle) ||
           lower_copy(normalize_text(value)) == lower_copy(normalize_text(needle));
}

bool contains_case_insensitive(std::string_view haystack, std::string_view needle) {
    if (needle.empty()) {
        return true;
    }
    return lower_copy(haystack).find(lower_copy(trim_copy(needle))) != std::string::npos;
}

bool same_size_semantics(const DocumentSizeSemantics& a,
                         const DocumentSizeSemantics& b) {
    return a.default_length_unit == b.default_length_unit &&
           a.default_measurement_geometry == b.default_measurement_geometry;
}

bool matches_numeric_range(f64 value, const MetadataNumericRange& range) {
    if (range.minimum.has_value() && value < *range.minimum) {
        return false;
    }
    if (range.maximum.has_value() && value > *range.maximum) {
        return false;
    }
    return true;
}

bool matches_boundary_provenance(BoundaryProvenance value,
                                 const std::optional<BoundaryProvenance>& filter) {
    return !filter.has_value() || value == *filter;
}

bool has_active_canvas_extent_filters(const ImageCanvasQuery& query) {
    return query.canvas_boundary_provenance.has_value() ||
           query.crop_boundary_provenance.has_value() ||
           query.visible_boundary_provenance.has_value() ||
           query.export_boundary_provenance.has_value() ||
           query.canvas_print_width_range.active() ||
           query.canvas_print_height_range.active() ||
           query.crop_print_width_range.active() ||
           query.crop_print_height_range.active() ||
           query.visible_print_width_range.active() ||
           query.visible_print_height_range.active() ||
           query.export_print_width_range.active() ||
           query.export_print_height_range.active();
}

bool canvas_matches_extent_filters(const ImageDocument& document,
                                   const CanvasRegion& canvas,
                                   const ImageCanvasQuery& query) {
    if (!matches_boundary_provenance(canvas.boundaries.provenance.canvas,
                                     query.canvas_boundary_provenance) ||
        !matches_boundary_provenance(canvas.boundaries.provenance.crop,
                                     query.crop_boundary_provenance) ||
        !matches_boundary_provenance(canvas.boundaries.provenance.visible,
                                     query.visible_boundary_provenance) ||
        !matches_boundary_provenance(canvas.boundaries.provenance.export_region,
                                     query.export_boundary_provenance)) {
        return false;
    }

    auto matches_extent = [&](DocumentExtentKind kind,
                              const MetadataNumericRange& width_range,
                              const MetadataNumericRange& height_range) {
        if (!width_range.active() && !height_range.active()) {
            return true;
        }

        auto measured = measure_canvas_extent(canvas,
                                              document.resolution(),
                                              kind,
                                              document.size_semantics().default_length_unit,
                                              document.size_semantics()
                                                  .default_measurement_geometry);
        if (!measured.ok()) {
            return false;
        }

        return matches_numeric_range(measured.value().width, width_range) &&
               matches_numeric_range(measured.value().height, height_range);
    };

    return matches_extent(DocumentExtentKind::Canvas,
                          query.canvas_print_width_range,
                          query.canvas_print_height_range) &&
           matches_extent(DocumentExtentKind::Crop,
                          query.crop_print_width_range,
                          query.crop_print_height_range) &&
           matches_extent(DocumentExtentKind::Visible,
                          query.visible_print_width_range,
                          query.visible_print_height_range) &&
           matches_extent(DocumentExtentKind::Export,
                          query.export_print_width_range,
                          query.export_print_height_range);
}

PixelRect bounds_for_extent_kind(const std::vector<CanvasRegion>& canvases,
                                 DocumentExtentKind kind) {
    auto bounds = aggregate_canvas_extent_bounds(canvases, kind, true, true);
    return bounds.ok() ? bounds.value() : PixelRect{};
}

Result<CanvasBoundaries> derive_document_boundaries(
    const std::vector<CanvasRegion>& canvases) {
    CanvasBoundaries boundaries;
    auto canvas_bounds =
        aggregate_canvas_extent_bounds(canvases, DocumentExtentKind::Canvas, false, false);
    if (!canvas_bounds.ok() || canvas_bounds.value().is_empty()) {
        return Status::invalid_argument(
            "Document must define explicit document boundaries or at least one canvas region",
            "img.document");
    }

    auto crop_bounds =
        aggregate_canvas_extent_bounds(canvases, DocumentExtentKind::Crop, false, false);
    auto visible_bounds =
        aggregate_canvas_extent_bounds(canvases, DocumentExtentKind::Visible, false, false);
    auto export_bounds =
        aggregate_canvas_extent_bounds(canvases, DocumentExtentKind::Export, false, false);
    if (!crop_bounds.ok() || !visible_bounds.ok() || !export_bounds.ok()) {
        return Status::invalid_argument(
            "Unable to derive document boundaries from canvas regions",
            "img.document");
    }

    boundaries.canvas = canvas_bounds.value();
    boundaries.crop = crop_bounds.value();
    boundaries.visible = visible_bounds.value();
    boundaries.export_region = export_bounds.value();
    boundaries.provenance.mark_all(BoundaryProvenance::Derived);
    HOLA_TRY(boundaries.validate_and_normalize());
    return boundaries;
}

Result<void> validate_document_boundary_coverage(
    const CanvasBoundaries& document_boundaries,
    const std::vector<CanvasRegion>& canvases) {
    for (const auto& canvas : canvases) {
        if (!contains_pixel_rect(document_boundaries.canvas, canvas.boundaries.canvas)) {
            return Status::invalid_argument(
                "Canvas region canvas boundary must stay within document canvas boundary",
                "img.document");
        }
        if (!contains_pixel_rect(document_boundaries.crop, canvas.boundaries.crop)) {
            return Status::invalid_argument(
                "Canvas region crop boundary must stay within document crop boundary",
                "img.document");
        }
        if (!contains_pixel_rect(document_boundaries.visible, canvas.boundaries.visible)) {
            return Status::invalid_argument(
                "Canvas region visible boundary must stay within document visible boundary",
                "img.document");
        }
        if (!contains_pixel_rect(document_boundaries.export_region,
                                 canvas.boundaries.export_region)) {
            return Status::invalid_argument(
                "Canvas region export boundary must stay within document export boundary",
                "img.document");
        }
    }
    return {};
}

bool infer_document_boundaries_explicit(
    const CanvasBoundaries& document_boundaries,
    const std::vector<CanvasRegion>& canvases) {
    if (!document_boundaries.canvas.is_valid() ||
        document_boundaries.canvas.is_empty()) {
        return false;
    }

    auto derived_boundaries = derive_document_boundaries(canvases);
    if (!derived_boundaries.ok()) {
        return true;
    }
    return !canvas_boundaries_equal(document_boundaries,
                                    derived_boundaries.value());
}

Result<void> normalize_document_boundaries_with_provenance(
    CanvasBoundaries& document_boundaries,
    bool& document_boundaries_explicit,
    bool provenance_known,
    const std::vector<CanvasRegion>& canvases) {
    if (!provenance_known) {
        document_boundaries_explicit =
            infer_document_boundaries_explicit(document_boundaries, canvases);
    }

    if (document_boundaries_explicit) {
        if (!document_boundaries.canvas.is_valid() ||
            document_boundaries.canvas.is_empty()) {
            document_boundaries_explicit = false;
        } else {
            HOLA_TRY(document_boundaries.validate_and_normalize());
            HOLA_TRY(validate_document_boundary_coverage(document_boundaries,
                                                        canvases));
            return {};
        }
    }

    auto derived_boundaries = derive_document_boundaries(canvases);
    if (!derived_boundaries.ok()) {
        return derived_boundaries.error();
    }
    document_boundaries = derived_boundaries.value();
    document_boundaries.provenance.mark_all(BoundaryProvenance::Derived);
    return {};
}

Result<void> validate_document_boundary_provenance(
    const CanvasBoundaries& document_boundaries,
    bool document_boundaries_explicit,
    const std::vector<CanvasRegion>& canvases) {
    if (document_boundaries_explicit) {
        return {};
    }

    auto derived_boundaries = derive_document_boundaries(canvases);
    if (!derived_boundaries.ok()) {
        return derived_boundaries.error();
    }
    if (!canvas_boundaries_equal(document_boundaries,
                                 derived_boundaries.value())) {
        return Status::failed_precondition(
            "Derived document boundaries are out of sync with canvas regions",
            "img.document");
    }
    if (document_boundaries.provenance.canvas != BoundaryProvenance::Derived ||
        document_boundaries.provenance.crop != BoundaryProvenance::Derived ||
        document_boundaries.provenance.visible != BoundaryProvenance::Derived ||
        document_boundaries.provenance.export_region != BoundaryProvenance::Derived) {
        return Status::failed_precondition(
            "Derived document boundaries must preserve derived provenance",
            "img.document");
    }
    return {};
}

Result<MeasuredSize> measure_rect_in_semantic_unit(const PixelRect& rect,
                                                   const DocumentResolution& resolution,
                                                   const DocumentSizeSemantics& semantics,
                                                   std::string_view label) {
    if (!semantics.is_valid()) {
        return Status::invalid_argument("DocumentSizeSemantics is invalid", "img.document");
    }

    const auto size = pixel_size_from_rect(rect);
    if (!size.is_valid() || size.is_empty()) {
        return Status::invalid_argument(
            std::string(label) + " extent is empty",
            "img.document");
    }

    return measure_pixels(size,
                          resolution,
                          semantics.default_length_unit,
                          semantics.default_measurement_geometry);
}

bool has_resolution_metadata_filters(const ImageDocumentQuery& query) {
    return query.dpi_x_range.active() ||
           query.dpi_y_range.active() ||
           query.bit_depth_range.active() ||
           query.pixel_aspect_num_range.active() ||
           query.pixel_aspect_den_range.active() ||
           query.tiled_storage.has_value() ||
           query.premultiplied_alpha.has_value() ||
           query.pixel_format != PixelFormat::None ||
           query.color_space != ColorSpace::None ||
           query.transfer != TransferFunction::None ||
           query.tile_width_range.active() ||
           query.tile_height_range.active();
}

bool has_size_semantics_metadata_filters(const ImageDocumentQuery& query) {
    return query.default_length_unit.has_value() ||
           query.default_measurement_geometry.has_value() ||
           query.canvas_print_width_range.active() ||
           query.canvas_print_height_range.active() ||
           query.crop_print_width_range.active() ||
           query.crop_print_height_range.active() ||
           query.visible_print_width_range.active() ||
           query.visible_print_height_range.active() ||
           query.export_print_width_range.active() ||
           query.export_print_height_range.active();
}

bool has_source_genealogy_metadata_filters(const ImageDocumentQuery& query) {
    return !query.source_asset_id.is_nil() ||
           !query.source_frame_id.is_nil() ||
           !query.source_version_id.is_nil() ||
           !query.source_version_lineage_id.is_nil() ||
           !query.source_version_parent_version_id.is_nil();
}

bool has_output_version_metadata_filters(const ImageDocumentQuery& query) {
    return !query.output_version_id.is_nil() ||
           !query.output_version_lineage_id.is_nil() ||
           !query.output_version_parent_version_id.is_nil();
}

bool has_indexed_metadata_filters(const ImageDocumentQuery& query) {
    return has_resolution_metadata_filters(query) ||
           has_size_semantics_metadata_filters(query) ||
           has_source_genealogy_metadata_filters(query);
}

MetadataObjectQuery build_indexed_metadata_query(const ImageDocumentQuery& query) {
    MetadataObjectQuery metadata_query;
    metadata_query.exact_matches.push_back(
        MetadataExactMatch{std::string("img.document.object_type"),
                           MetadataValue(std::string("image_document"))});

    if (!query.source_asset_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.document.source_asset_id"),
                               MetadataValue(stable_id_to_string(query.source_asset_id))});
    }
    if (!query.source_frame_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.document.source_frame_id"),
                               MetadataValue(id_to_string(query.source_frame_id))});
    }
    if (!query.source_version_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.document.source_version"),
                               MetadataValue(id_to_string(query.source_version_id))});
    }
    if (!query.source_version_lineage_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.document.source_version_lineage_id"),
                               MetadataValue(
                                   stable_id_to_string(query.source_version_lineage_id))});
    }
    if (!query.source_version_parent_version_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.document.source_version_parent_id"),
                MetadataValue(
                    stable_id_to_string(query.source_version_parent_version_id.raw()))});
    }
    if (query.default_length_unit.has_value()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.document.size_semantics.default_length_unit"),
                               MetadataValue(static_cast<i64>(*query.default_length_unit))});
    }
    if (query.default_measurement_geometry.has_value()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.document.size_semantics.default_measurement_geometry"),
                MetadataValue(static_cast<i64>(*query.default_measurement_geometry))});
    }
    if (query.pixel_format != PixelFormat::None) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.document.pixel_format"),
                               MetadataValue(static_cast<i64>(query.pixel_format))});
    }
    if (query.color_space != ColorSpace::None) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.document.color_space"),
                               MetadataValue(static_cast<i64>(query.color_space))});
    }
    if (query.transfer != TransferFunction::None) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.document.transfer"),
                               MetadataValue(static_cast<i64>(query.transfer))});
    }
    if (query.dpi_x_range.active()) {
        metadata_query.numeric_range_matches.push_back(
            MetadataNumericRangeMatch{std::string("img.document.dpi_x"),
                                      query.dpi_x_range});
    }
    if (query.dpi_y_range.active()) {
        metadata_query.numeric_range_matches.push_back(
            MetadataNumericRangeMatch{std::string("img.document.dpi_y"),
                                      query.dpi_y_range});
    }
    if (query.bit_depth_range.active()) {
        metadata_query.numeric_range_matches.push_back(
            MetadataNumericRangeMatch{std::string("img.document.bit_depth"),
                                      query.bit_depth_range});
    }
    if (query.pixel_aspect_num_range.active()) {
        metadata_query.numeric_range_matches.push_back(
            MetadataNumericRangeMatch{std::string("img.document.pixel_aspect_num"),
                                      query.pixel_aspect_num_range});
    }
    if (query.pixel_aspect_den_range.active()) {
        metadata_query.numeric_range_matches.push_back(
            MetadataNumericRangeMatch{std::string("img.document.pixel_aspect_den"),
                                      query.pixel_aspect_den_range});
    }
    if (query.tiled_storage.has_value()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.document.tiled_storage"),
                               MetadataValue(*query.tiled_storage)});
    }
    if (query.premultiplied_alpha.has_value()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.document.premultiplied_alpha"),
                               MetadataValue(*query.premultiplied_alpha)});
    }
    if (query.tile_width_range.active()) {
        metadata_query.numeric_range_matches.push_back(
            MetadataNumericRangeMatch{std::string("img.document.tile_width"),
                                      query.tile_width_range});
    }
    if (query.tile_height_range.active()) {
        metadata_query.numeric_range_matches.push_back(
            MetadataNumericRangeMatch{std::string("img.document.tile_height"),
                                      query.tile_height_range});
    }
    if (query.canvas_print_width_range.active()) {
        metadata_query.numeric_range_matches.push_back(
            MetadataNumericRangeMatch{std::string("img.document.canvas_print_width"),
                                      query.canvas_print_width_range});
    }
    if (query.canvas_print_height_range.active()) {
        metadata_query.numeric_range_matches.push_back(
            MetadataNumericRangeMatch{std::string("img.document.canvas_print_height"),
                                      query.canvas_print_height_range});
    }
    if (query.crop_print_width_range.active()) {
        metadata_query.numeric_range_matches.push_back(
            MetadataNumericRangeMatch{std::string("img.document.crop_print_width"),
                                      query.crop_print_width_range});
    }
    if (query.crop_print_height_range.active()) {
        metadata_query.numeric_range_matches.push_back(
            MetadataNumericRangeMatch{std::string("img.document.crop_print_height"),
                                      query.crop_print_height_range});
    }
    if (query.visible_print_width_range.active()) {
        metadata_query.numeric_range_matches.push_back(
            MetadataNumericRangeMatch{std::string("img.document.visible_print_width"),
                                      query.visible_print_width_range});
    }
    if (query.visible_print_height_range.active()) {
        metadata_query.numeric_range_matches.push_back(
            MetadataNumericRangeMatch{std::string("img.document.visible_print_height"),
                                      query.visible_print_height_range});
    }
    if (query.export_print_width_range.active()) {
        metadata_query.numeric_range_matches.push_back(
            MetadataNumericRangeMatch{std::string("img.document.export_print_width"),
                                      query.export_print_width_range});
    }
    if (query.export_print_height_range.active()) {
        metadata_query.numeric_range_matches.push_back(
            MetadataNumericRangeMatch{std::string("img.document.export_print_height"),
                                      query.export_print_height_range});
    }
    return metadata_query;
}

MetadataObjectQuery build_output_version_metadata_query(const ImageDocumentQuery& query,
                                                        std::string_view scope) {
    MetadataObjectQuery metadata_query;
    metadata_query.exact_matches.push_back(
        MetadataExactMatch{std::string("img.version.object_type"),
                           MetadataValue(std::string("image_document_version"))});
    metadata_query.exact_matches.push_back(
        MetadataExactMatch{std::string("img.version.scope"),
                           MetadataValue(std::string(scope))});
    if (!query.output_version_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.version.version_id"),
                               MetadataValue(
                                   stable_id_to_string(query.output_version_id.raw()))});
    }
    if (!query.output_version_lineage_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.version.lineage_id"),
                               MetadataValue(
                                   stable_id_to_string(query.output_version_lineage_id))});
    }
    if (!query.output_version_parent_version_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.version.parent_version_id"),
                MetadataValue(
                    stable_id_to_string(query.output_version_parent_version_id.raw()))});
    }
    return metadata_query;
}

Result<std::unordered_set<StableId, StableIdHash>> collect_output_version_metadata_candidates(
    IMetadataStore& metadata_store,
    const ImageDocumentQuery& query) {
    std::unordered_set<StableId, StableIdHash> candidates;

    auto collect_scope = [&](std::string_view scope) -> Result<void> {
        auto matches = query_metadata_objects(metadata_store,
                                              build_output_version_metadata_query(query, scope));
        if (!matches.ok()) {
            return matches.error();
        }

        for (const auto& version_object_id : matches.value()) {
            auto owner_document_value = metadata_store.get(version_object_id,
                                                           "img.version.owner_document_id");
            if (!owner_document_value.ok()) {
                return owner_document_value.error();
            }

            const auto* owner_document_id =
                std::get_if<std::string>(&owner_document_value.value());
            if (owner_document_id == nullptr) {
                return Status::invalid_argument(
                    "img.version.owner_document_id must be a string",
                    "img.document");
            }

            auto parsed_owner_document_id =
                parse_typed_id_or_nil<ImageDocumentId>(*owner_document_id);
            if (!parsed_owner_document_id.ok()) {
                return parsed_owner_document_id.error();
            }
            if (!parsed_owner_document_id.value().is_nil()) {
                candidates.insert(parsed_owner_document_id.value().raw());
            }
        }

        return {};
    };

    HOLA_TRY(collect_scope("output.current"));
    HOLA_TRY(collect_scope("output.archived"));
    return candidates;
}

struct MetadataMatchCandidates {
    std::unordered_set<StableId, StableIdHash> object_ids;
    std::unordered_set<StableId, StableIdHash> owner_document_ids;
};

void intersect_metadata_candidate_ids(
    std::unordered_set<StableId, StableIdHash>& candidates,
    bool& has_candidate_filter,
    std::unordered_set<StableId, StableIdHash> incoming_candidates) {
    if (!has_candidate_filter) {
        candidates = std::move(incoming_candidates);
        has_candidate_filter = true;
        return;
    }

    for (auto it = candidates.begin(); it != candidates.end();) {
        if (incoming_candidates.count(*it) == 0) {
            it = candidates.erase(it);
        } else {
            ++it;
        }
    }
}

Result<MetadataMatchCandidates> collect_metadata_match_candidates(
    IMetadataStore& metadata_store,
    const MetadataObjectQuery& query,
    std::string_view owner_document_key) {
    MetadataMatchCandidates candidates;
    auto matches = query_metadata_objects(metadata_store, query);
    if (!matches.ok()) {
        return matches.error();
    }

    for (const auto& object_id : matches.value()) {
        candidates.object_ids.insert(object_id);
        if (owner_document_key.empty()) {
            continue;
        }

        auto owner_document_value = metadata_store.get(object_id, owner_document_key);
        if (!owner_document_value.ok()) {
            return owner_document_value.error();
        }

        const auto* owner_document_id =
            std::get_if<std::string>(&owner_document_value.value());
        if (owner_document_id == nullptr) {
            return Status::invalid_argument(
                std::string(owner_document_key) + " must be a string",
                "img.document");
        }

        auto parsed_owner_document_id =
            parse_typed_id_or_nil<ImageDocumentId>(*owner_document_id);
        if (!parsed_owner_document_id.ok()) {
            return parsed_owner_document_id.error();
        }

        if (!parsed_owner_document_id.value().is_nil()) {
            candidates.owner_document_ids.insert(
                parsed_owner_document_id.value().raw());
        }
    }

    return candidates;
}

void merge_metadata_match_candidates(MetadataMatchCandidates& candidates,
                                     MetadataMatchCandidates incoming) {
    candidates.object_ids.insert(incoming.object_ids.begin(),
                                 incoming.object_ids.end());
    candidates.owner_document_ids.insert(incoming.owner_document_ids.begin(),
                                         incoming.owner_document_ids.end());
}

template <typename QueryT, typename BuildQueryFn>
Result<MetadataMatchCandidates> collect_owner_metadata_candidates(
    IMetadataStore& metadata_store,
    const QueryT& query,
    BuildQueryFn build_query,
    std::string_view owner_document_key) {
    MetadataMatchCandidates candidates;

    const size_t state_count =
        query.owner_document_states.empty() ? 1 : query.owner_document_states.size();
    const size_t tier_count =
        query.owner_governance_tiers.empty() ? 1 : query.owner_governance_tiers.size();
    const size_t health_count = query.owner_governance_health_states.empty()
        ? 1
        : query.owner_governance_health_states.size();

    for (size_t state_index = 0; state_index < state_count; ++state_index) {
        for (size_t tier_index = 0; tier_index < tier_count; ++tier_index) {
            for (size_t health_index = 0; health_index < health_count; ++health_index) {
                QueryT variant = query;
                if (!query.owner_document_states.empty()) {
                    variant.owner_document_states = {
                        query.owner_document_states[state_index]};
                }
                if (!query.owner_governance_tiers.empty()) {
                    variant.owner_governance_tiers = {
                        query.owner_governance_tiers[tier_index]};
                }
                if (!query.owner_governance_health_states.empty()) {
                    variant.owner_governance_health_states = {
                        query.owner_governance_health_states[health_index]};
                }

                auto matches = collect_metadata_match_candidates(
                    metadata_store,
                    build_query(variant),
                    owner_document_key);
                if (!matches.ok()) {
                    return matches.error();
                }
                merge_metadata_match_candidates(candidates, std::move(matches.value()));
            }
        }
    }

    return candidates;
}

const char* version_scope_storage_name(DocumentVersionScope scope) {
    switch (scope) {
        case DocumentVersionScope::Source: return "source";
        case DocumentVersionScope::OutputCurrent: return "output.current";
        case DocumentVersionScope::OutputArchived: return "output.archived";
        default: return "unknown";
    }
}

StableId make_version_object_id(const StableId& owner_document_object_id,
                                const DocumentVersionDescriptor& version,
                                DocumentVersionScope scope) {
    return make_derived_object_id(
        owner_document_object_id,
        "img.version",
        stable_id_to_string(version.version_id) + "|" +
            version_scope_storage_name(scope));
}

MetadataNumericRange make_metadata_numeric_range(i64 from, i64 to) {
    MetadataNumericRange range;
    if (from > 0) {
        range.minimum = static_cast<f64>(from);
    }
    if (to > 0) {
        range.maximum = static_cast<f64>(to);
    }
    return range;
}

bool has_canvas_source_metadata_filters(const ImageDocumentQuery& query) {
    return !query.canvas_source_asset_id.is_nil() ||
           !query.canvas_source_frame_id.is_nil() ||
           !query.canvas_source_version_id.is_nil();
}

MetadataObjectQuery build_canvas_source_metadata_query(const ImageDocumentQuery& query) {
    MetadataObjectQuery metadata_query;
    metadata_query.exact_matches.push_back(
        MetadataExactMatch{std::string("img.canvas.object_type"),
                           MetadataValue(std::string("image_canvas_region"))});
    if (!query.project_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.canvas.project_id"),
                               MetadataValue(id_to_string(query.project_id))});
    }
    if (!query.canvas_source_asset_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.canvas.source_asset_id"),
                               MetadataValue(
                                   stable_id_to_string(query.canvas_source_asset_id))});
    }
    if (!query.canvas_source_frame_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.canvas.source_frame_id"),
                               MetadataValue(id_to_string(query.canvas_source_frame_id))});
    }
    if (!query.canvas_source_version_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.canvas.source_version_id"),
                               MetadataValue(
                                   id_to_string(query.canvas_source_version_id))});
    }
    return metadata_query;
}

bool has_canvas_metadata_filters(const ImageCanvasQuery& query) {
    return !query.project_id.is_nil() ||
           !query.owner_document_id.is_nil() ||
           !query.owner_parent_document_id.is_nil() ||
           !query.parent_canvas_id.is_nil() ||
           !query.source_asset_id.is_nil() ||
           !query.source_frame_id.is_nil() ||
           !query.source_version_id.is_nil() ||
           !query.source_version_lineage_id.is_nil() ||
           !query.source_version_parent_version_id.is_nil() ||
           !query.owner_output_version_id.is_nil() ||
           !query.owner_output_version_lineage_id.is_nil() ||
           !query.owner_output_version_parent_version_id.is_nil() ||
           !query.owner_document_states.empty() ||
           !query.owner_governance_tiers.empty() ||
           !query.owner_governance_health_states.empty() ||
           query.layer_role.has_value() ||
           query.enabled.has_value() ||
           query.locked.has_value() ||
           query.root_canvas.has_value() ||
           has_active_canvas_extent_filters(query) ||
           query.require_owner_export_ready ||
           query.require_owner_heavyweight_governance ||
           query.require_lifecycle_bound ||
           query.require_project_binding ||
           query.require_timeline_binding ||
           query.require_history_binding ||
           query.require_delivery_binding;
}

MetadataObjectQuery build_canvas_metadata_query(const ImageCanvasQuery& query) {
    MetadataObjectQuery metadata_query;
    metadata_query.exact_matches.push_back(
        MetadataExactMatch{std::string("img.canvas.object_type"),
                           MetadataValue(std::string("image_canvas_region"))});
    if (!query.project_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.canvas.project_id"),
                               MetadataValue(id_to_string(query.project_id))});
    }
    if (!query.owner_document_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.canvas.owner_document_id"),
                               MetadataValue(id_to_string(query.owner_document_id))});
    }
    if (!query.owner_parent_document_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.canvas.owner_parent_document_id"),
                               MetadataValue(
                                   id_to_string(query.owner_parent_document_id))});
    }
    if (!query.parent_canvas_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.canvas.parent_canvas_id"),
                               MetadataValue(id_to_string(query.parent_canvas_id))});
    }
    if (!query.source_asset_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.canvas.source_asset_id"),
                               MetadataValue(stable_id_to_string(query.source_asset_id))});
    }
    if (!query.source_frame_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.canvas.source_frame_id"),
                               MetadataValue(id_to_string(query.source_frame_id))});
    }
    if (!query.source_version_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.canvas.source_version_id"),
                               MetadataValue(id_to_string(query.source_version_id))});
    }
    if (!query.source_version_lineage_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.canvas.source_version_lineage_id"),
                MetadataValue(stable_id_to_string(query.source_version_lineage_id))});
    }
    if (!query.source_version_parent_version_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.canvas.source_version_parent_version_id"),
                MetadataValue(
                    stable_id_to_string(query.source_version_parent_version_id))});
    }
    if (!query.owner_output_version_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.canvas.owner_output_version_id"),
                MetadataValue(id_to_string(query.owner_output_version_id))});
    }
    if (!query.owner_output_version_lineage_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.canvas.owner_output_version_lineage_id"),
                MetadataValue(
                    stable_id_to_string(query.owner_output_version_lineage_id))});
    }
    if (!query.owner_output_version_parent_version_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.canvas.owner_output_version_parent_version_id"),
                MetadataValue(
                    stable_id_to_string(
                        query.owner_output_version_parent_version_id))});
    }
    if (query.owner_document_states.size() == 1) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.canvas.owner_document_state"),
                MetadataValue(std::string(
                    document_state_name(query.owner_document_states.front())))});
    }
    if (query.owner_governance_tiers.size() == 1) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.canvas.owner_governance_tier"),
                MetadataValue(std::string(
                    governance_tier_name(query.owner_governance_tiers.front())))});
    }
    if (query.owner_governance_health_states.size() == 1) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.canvas.owner_governance_health"),
                MetadataValue(std::string(
                    governance_health_name(
                        query.owner_governance_health_states.front())))});
    }
    if (query.enabled.has_value()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.canvas.enabled"),
                               MetadataValue(*query.enabled)});
    }
    if (query.locked.has_value()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.canvas.locked"),
                               MetadataValue(*query.locked)});
    }
    if (query.root_canvas.has_value()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.canvas.root_canvas"),
                               MetadataValue(*query.root_canvas)});
    }
    if (query.layer_role.has_value()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.canvas.layer_role"),
                               MetadataValue(
                                   std::string(canvas_layer_role_name(*query.layer_role)))});
    }
    if (query.canvas_boundary_provenance.has_value()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.canvas.canvas_provenance"),
                MetadataValue(
                    std::string(boundary_provenance_name(*query.canvas_boundary_provenance)))});
    }
    if (query.crop_boundary_provenance.has_value()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.canvas.crop_provenance"),
                MetadataValue(
                    std::string(boundary_provenance_name(*query.crop_boundary_provenance)))});
    }
    if (query.visible_boundary_provenance.has_value()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.canvas.visible_provenance"),
                MetadataValue(std::string(
                    boundary_provenance_name(*query.visible_boundary_provenance)))});
    }
    if (query.export_boundary_provenance.has_value()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.canvas.export_provenance"),
                MetadataValue(std::string(
                    boundary_provenance_name(*query.export_boundary_provenance)))});
    }
    if (query.canvas_print_width_range.active()) {
        metadata_query.numeric_range_matches.push_back(
            MetadataNumericRangeMatch{std::string("img.canvas.canvas_print_width"),
                                      query.canvas_print_width_range});
    }
    if (query.canvas_print_height_range.active()) {
        metadata_query.numeric_range_matches.push_back(
            MetadataNumericRangeMatch{std::string("img.canvas.canvas_print_height"),
                                      query.canvas_print_height_range});
    }
    if (query.crop_print_width_range.active()) {
        metadata_query.numeric_range_matches.push_back(
            MetadataNumericRangeMatch{std::string("img.canvas.crop_print_width"),
                                      query.crop_print_width_range});
    }
    if (query.crop_print_height_range.active()) {
        metadata_query.numeric_range_matches.push_back(
            MetadataNumericRangeMatch{std::string("img.canvas.crop_print_height"),
                                      query.crop_print_height_range});
    }
    if (query.visible_print_width_range.active()) {
        metadata_query.numeric_range_matches.push_back(
            MetadataNumericRangeMatch{std::string("img.canvas.visible_print_width"),
                                      query.visible_print_width_range});
    }
    if (query.visible_print_height_range.active()) {
        metadata_query.numeric_range_matches.push_back(
            MetadataNumericRangeMatch{std::string("img.canvas.visible_print_height"),
                                      query.visible_print_height_range});
    }
    if (query.export_print_width_range.active()) {
        metadata_query.numeric_range_matches.push_back(
            MetadataNumericRangeMatch{std::string("img.canvas.export_print_width"),
                                      query.export_print_width_range});
    }
    if (query.export_print_height_range.active()) {
        metadata_query.numeric_range_matches.push_back(
            MetadataNumericRangeMatch{std::string("img.canvas.export_print_height"),
                                      query.export_print_height_range});
    }
    if (query.require_owner_export_ready) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.canvas.owner_export_ready"),
                               MetadataValue(true)});
    }
    if (query.require_owner_heavyweight_governance) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.canvas.owner_heavyweight_governance"),
                MetadataValue(true)});
    }
    if (query.require_lifecycle_bound) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.canvas.lifecycle_bound"),
                               MetadataValue(true)});
    }
    if (query.require_project_binding) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.canvas.lifecycle_project_bound"),
                MetadataValue(true)});
    }
    if (query.require_timeline_binding) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.canvas.lifecycle_timeline_bound"),
                MetadataValue(true)});
    }
    if (query.require_history_binding) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.canvas.lifecycle_history_bound"),
                MetadataValue(true)});
    }
    if (query.require_delivery_binding) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.canvas.lifecycle_delivery_bound"),
                MetadataValue(true)});
    }
    return metadata_query;
}

Result<MetadataMatchCandidates> collect_canvas_metadata_candidates(
    IMetadataStore& metadata_store,
    const ImageCanvasQuery& query) {
    return collect_owner_metadata_candidates(
        metadata_store,
        query,
        [](const ImageCanvasQuery& variant) {
            return build_canvas_metadata_query(variant);
        },
        "img.canvas.owner_document_id");
}

bool has_version_metadata_filters(const ImageDocumentVersionQuery& query) {
    return !query.project_id.is_nil() ||
           !query.owner_document_id.is_nil() ||
           !query.version_id.is_nil() ||
           !query.lineage_id.is_nil() ||
           !query.parent_version_id.is_nil() ||
           query.scopes.size() == 1 ||
           !query.owner_document_states.empty() ||
           !query.owner_governance_tiers.empty() ||
           !query.owner_governance_health_states.empty() ||
           query.current.has_value() ||
           query.locked.has_value() ||
           query.require_owner_export_ready ||
           query.require_owner_heavyweight_governance ||
           query.require_lifecycle_bound ||
           query.require_project_binding ||
           query.require_timeline_binding ||
           query.require_history_binding ||
           query.require_delivery_binding;
}

MetadataObjectQuery build_version_metadata_query(const ImageDocumentVersionQuery& query) {
    MetadataObjectQuery metadata_query;
    metadata_query.exact_matches.push_back(
        MetadataExactMatch{std::string("img.version.object_type"),
                           MetadataValue(std::string("image_document_version"))});
    if (!query.project_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.version.project_id"),
                               MetadataValue(id_to_string(query.project_id))});
    }
    if (!query.owner_document_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.version.owner_document_id"),
                               MetadataValue(id_to_string(query.owner_document_id))});
    }
    if (query.scopes.size() == 1) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.version.scope"),
                MetadataValue(std::string(
                    version_scope_storage_name(query.scopes.front())))});
    }
    if (!query.version_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.version.version_id"),
                               MetadataValue(stable_id_to_string(query.version_id))});
    }
    if (!query.lineage_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.version.lineage_id"),
                               MetadataValue(stable_id_to_string(query.lineage_id))});
    }
    if (!query.parent_version_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.version.parent_version_id"),
                MetadataValue(stable_id_to_string(query.parent_version_id))});
    }
    if (query.owner_document_states.size() == 1) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.version.owner_document_state"),
                MetadataValue(std::string(
                    document_state_name(query.owner_document_states.front())))});
    }
    if (query.owner_governance_tiers.size() == 1) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.version.owner_governance_tier"),
                MetadataValue(std::string(
                    governance_tier_name(query.owner_governance_tiers.front())))});
    }
    if (query.owner_governance_health_states.size() == 1) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.version.owner_governance_health"),
                MetadataValue(std::string(
                    governance_health_name(
                        query.owner_governance_health_states.front())))});
    }
    if (query.current.has_value()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.version.current"),
                               MetadataValue(*query.current)});
    }
    if (query.locked.has_value()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.version.locked"),
                               MetadataValue(*query.locked)});
    }
    if (query.require_owner_export_ready) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.version.owner_export_ready"),
                               MetadataValue(true)});
    }
    if (query.require_owner_heavyweight_governance) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.version.owner_heavyweight_governance"),
                MetadataValue(true)});
    }
    if (query.require_lifecycle_bound) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.version.lifecycle_bound"),
                               MetadataValue(true)});
    }
    if (query.require_project_binding) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.version.lifecycle_project_bound"),
                MetadataValue(true)});
    }
    if (query.require_timeline_binding) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.version.lifecycle_timeline_bound"),
                MetadataValue(true)});
    }
    if (query.require_history_binding) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.version.lifecycle_history_bound"),
                MetadataValue(true)});
    }
    if (query.require_delivery_binding) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.version.lifecycle_delivery_bound"),
                MetadataValue(true)});
    }
    return metadata_query;
}

bool has_journal_metadata_filters(const DocumentJournalQuery& query) {
    return !query.project_id.is_nil() ||
           !query.document_id.is_nil() ||
           query.from_states.size() == 1 ||
           query.to_states.size() == 1 ||
           has_lifecycle_binding_requirements(query) ||
           query.timestamp_from_us > 0 ||
           query.timestamp_to_us > 0;
}

MetadataObjectQuery build_journal_metadata_query(const DocumentJournalQuery& query) {
    MetadataObjectQuery metadata_query;
    metadata_query.exact_matches.push_back(
        MetadataExactMatch{std::string("img.journal.object_type"),
                           MetadataValue(std::string("image_document_journal"))});
    if (!query.project_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.journal.project_id"),
                               MetadataValue(id_to_string(query.project_id))});
    }
    if (!query.document_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.journal.owner_document_id"),
                               MetadataValue(id_to_string(query.document_id))});
    }
    if (query.from_states.size() == 1) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.journal.from_state"),
                MetadataValue(std::string(
                    document_state_name(query.from_states.front())))});
    }
    if (query.to_states.size() == 1) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.journal.to_state"),
                MetadataValue(std::string(
                    document_state_name(query.to_states.front())))});
    }
    append_lifecycle_binding_metadata_filters(metadata_query, "img.journal", query);
    if (query.timestamp_from_us > 0 || query.timestamp_to_us > 0) {
        metadata_query.numeric_range_matches.push_back(
            MetadataNumericRangeMatch{
                std::string("img.journal.timestamp_us"),
                make_metadata_numeric_range(query.timestamp_from_us,
                                            query.timestamp_to_us)});
    }
    return metadata_query;
}

bool has_recovery_metadata_filters(const DocumentRecoveryQuery& query) {
    return !query.project_id.is_nil() ||
           !query.document_id.is_nil() ||
           query.reasons.size() == 1 ||
           query.states.size() == 1 ||
           query.document_states.size() == 1 ||
           has_lifecycle_binding_requirements(query) ||
           query.created_from_us > 0 ||
           query.created_to_us > 0;
}

MetadataObjectQuery build_recovery_metadata_query(const DocumentRecoveryQuery& query) {
    MetadataObjectQuery metadata_query;
    metadata_query.exact_matches.push_back(
        MetadataExactMatch{
            std::string("img.snapshot.object_type"),
            MetadataValue(std::string("image_document_recovery_snapshot"))});
    if (!query.project_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.snapshot.project_id"),
                               MetadataValue(id_to_string(query.project_id))});
    }
    if (!query.document_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.snapshot.owner_document_id"),
                               MetadataValue(id_to_string(query.document_id))});
    }
    if (query.reasons.size() == 1) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.snapshot.reason"),
                MetadataValue(std::string(
                    recovery_reason_name(query.reasons.front())))});
    }
    if (query.states.size() == 1) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.snapshot.state"),
                MetadataValue(std::string(
                    recovery_state_name(query.states.front())))});
    }
    if (query.document_states.size() == 1) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.snapshot.document_state"),
                MetadataValue(std::string(
                    document_state_name(query.document_states.front())))});
    }
    append_lifecycle_binding_metadata_filters(metadata_query, "img.snapshot", query);
    if (query.created_from_us > 0 || query.created_to_us > 0) {
        metadata_query.numeric_range_matches.push_back(
            MetadataNumericRangeMatch{
                std::string("img.snapshot.created_at_us"),
                make_metadata_numeric_range(query.created_from_us,
                                            query.created_to_us)});
    }
    return metadata_query;
}

bool has_dependency_metadata_filters(const DocumentDependencyQuery& query) {
    return !query.project_id.is_nil() ||
           !query.owner_document_id.is_nil() ||
           !query.object_id.is_nil() ||
           query.kinds.size() == 1 ||
           query.states.size() == 1 ||
           !query.owner_document_states.empty() ||
           !query.owner_governance_tiers.empty() ||
           !query.owner_governance_health_states.empty() ||
           query.required.has_value() ||
           query.require_owner_export_ready ||
           query.require_owner_heavyweight_governance ||
           has_lifecycle_binding_requirements(query) ||
           query.estimated_bytes_range.active() ||
           query.reference_count_range.active();
}

MetadataObjectQuery build_dependency_metadata_query(const DocumentDependencyQuery& query) {
    MetadataObjectQuery metadata_query;
    metadata_query.exact_matches.push_back(
        MetadataExactMatch{
            std::string("img.dependency.object_type"),
            MetadataValue(std::string("image_document_dependency"))});
    if (!query.project_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.dependency.project_id"),
                               MetadataValue(id_to_string(query.project_id))});
    }
    if (!query.owner_document_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.dependency.owner_document_id"),
                               MetadataValue(id_to_string(query.owner_document_id))});
    }
    if (!query.object_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.dependency.object_id"),
                               MetadataValue(stable_id_to_string(query.object_id))});
    }
    if (query.kinds.size() == 1) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.dependency.kind"),
                MetadataValue(std::string(
                    dependency_kind_name(query.kinds.front())))});
    }
    if (query.states.size() == 1) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.dependency.state"),
                MetadataValue(std::string(
                    dependency_state_name(query.states.front())))}); 
    }
    if (query.owner_document_states.size() == 1) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.dependency.owner_document_state"),
                MetadataValue(std::string(
                    document_state_name(query.owner_document_states.front())))});
    }
    if (query.owner_governance_tiers.size() == 1) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.dependency.owner_governance_tier"),
                MetadataValue(std::string(
                    governance_tier_name(query.owner_governance_tiers.front())))});
    }
    if (query.owner_governance_health_states.size() == 1) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.dependency.owner_governance_health"),
                MetadataValue(std::string(
                    governance_health_name(
                        query.owner_governance_health_states.front())))});
    }
    if (query.required.has_value()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.dependency.required"),
                               MetadataValue(*query.required)});
    }
    if (query.require_owner_export_ready) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.dependency.owner_export_ready"),
                               MetadataValue(true)});
    }
    if (query.require_owner_heavyweight_governance) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.dependency.owner_heavyweight_governance"),
                MetadataValue(true)});
    }
    append_lifecycle_binding_metadata_filters(metadata_query, "img.dependency", query);
    if (query.estimated_bytes_range.active()) {
        metadata_query.numeric_range_matches.push_back(
            MetadataNumericRangeMatch{std::string("img.dependency.estimated_bytes"),
                                      query.estimated_bytes_range});
    }
    if (query.reference_count_range.active()) {
        metadata_query.numeric_range_matches.push_back(
            MetadataNumericRangeMatch{std::string("img.dependency.reference_count"),
                                      query.reference_count_range});
    }
    return metadata_query;
}

bool has_lineage_node_metadata_filters(const DocumentLineageNodeQuery& query) {
    return !query.project_id.is_nil() ||
           !query.owner_document_id.is_nil() ||
           !query.object_id.is_nil() ||
           query.kinds.size() == 1 ||
           !query.owner_document_states.empty() ||
           !query.owner_governance_tiers.empty() ||
           !query.owner_governance_health_states.empty() ||
           !query.scope.empty() ||
           !query.label.empty() ||
           query.primary.has_value() ||
           query.terminal.has_value() ||
           query.require_owner_export_ready ||
           query.require_owner_heavyweight_governance ||
           has_lifecycle_binding_requirements(query);
}

MetadataObjectQuery build_lineage_node_metadata_query(const DocumentLineageNodeQuery& query) {
    MetadataObjectQuery metadata_query;
    metadata_query.exact_matches.push_back(
        MetadataExactMatch{
            std::string("img.lineage.object_type"),
            MetadataValue(std::string("image_document_lineage_node"))});
    if (!query.project_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.lineage.project_id"),
                               MetadataValue(id_to_string(query.project_id))});
    }
    if (!query.owner_document_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.lineage.owner_document_id"),
                               MetadataValue(id_to_string(query.owner_document_id))});
    }
    if (!query.object_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.lineage.object_id"),
                               MetadataValue(stable_id_to_string(query.object_id))});
    }
    if (query.kinds.size() == 1) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.lineage.kind"),
                MetadataValue(std::string(lineage_node_kind_name(query.kinds.front())))});
    }
    if (query.owner_document_states.size() == 1) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.lineage.owner_document_state"),
                MetadataValue(std::string(
                    document_state_name(query.owner_document_states.front())))});
    }
    if (query.owner_governance_tiers.size() == 1) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.lineage.owner_governance_tier"),
                MetadataValue(std::string(
                    governance_tier_name(query.owner_governance_tiers.front())))});
    }
    if (query.owner_governance_health_states.size() == 1) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.lineage.owner_governance_health"),
                MetadataValue(std::string(
                    governance_health_name(
                        query.owner_governance_health_states.front())))});
    }
    if (!query.scope.empty()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.lineage.scope"),
                               MetadataValue(query.scope)});
    }
    if (!query.label.empty()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.lineage.label"),
                               MetadataValue(query.label)});
    }
    if (query.primary.has_value()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.lineage.primary"),
                               MetadataValue(*query.primary)});
    }
    if (query.terminal.has_value()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.lineage.terminal"),
                               MetadataValue(*query.terminal)});
    }
    if (query.require_owner_export_ready) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.lineage.owner_export_ready"),
                               MetadataValue(true)});
    }
    if (query.require_owner_heavyweight_governance) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.lineage.owner_heavyweight_governance"),
                MetadataValue(true)});
    }
    append_lifecycle_binding_metadata_filters(metadata_query, "img.lineage", query);
    return metadata_query;
}

bool has_lineage_edge_metadata_filters(const DocumentLineageEdgeQuery& query) {
    return !query.project_id.is_nil() ||
           !query.owner_document_id.is_nil() ||
           !query.from_node_id.is_nil() ||
           !query.to_node_id.is_nil() ||
           query.kinds.size() == 1 ||
           !query.owner_document_states.empty() ||
           !query.owner_governance_tiers.empty() ||
           !query.owner_governance_health_states.empty() ||
           !query.note.empty() ||
           query.required.has_value() ||
           query.require_owner_export_ready ||
           query.require_owner_heavyweight_governance ||
           has_lifecycle_binding_requirements(query);
}

MetadataObjectQuery build_lineage_edge_metadata_query(const DocumentLineageEdgeQuery& query) {
    MetadataObjectQuery metadata_query;
    metadata_query.exact_matches.push_back(
        MetadataExactMatch{
            std::string("img.lineage_edge.object_type"),
            MetadataValue(std::string("image_document_lineage_edge"))});
    if (!query.project_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.lineage_edge.project_id"),
                               MetadataValue(id_to_string(query.project_id))});
    }
    if (!query.owner_document_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.lineage_edge.owner_document_id"),
                               MetadataValue(id_to_string(query.owner_document_id))});
    }
    if (!query.from_node_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.lineage_edge.from_node_id"),
                               MetadataValue(stable_id_to_string(query.from_node_id))});
    }
    if (!query.to_node_id.is_nil()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.lineage_edge.to_node_id"),
                               MetadataValue(stable_id_to_string(query.to_node_id))});
    }
    if (query.kinds.size() == 1) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.lineage_edge.kind"),
                MetadataValue(std::string(lineage_edge_kind_name(query.kinds.front())))});
    }
    if (query.owner_document_states.size() == 1) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.lineage_edge.owner_document_state"),
                MetadataValue(std::string(
                    document_state_name(query.owner_document_states.front())))});
    }
    if (query.owner_governance_tiers.size() == 1) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.lineage_edge.owner_governance_tier"),
                MetadataValue(std::string(
                    governance_tier_name(query.owner_governance_tiers.front())))});
    }
    if (query.owner_governance_health_states.size() == 1) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.lineage_edge.owner_governance_health"),
                MetadataValue(std::string(
                    governance_health_name(
                        query.owner_governance_health_states.front())))});
    }
    if (!query.note.empty()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.lineage_edge.note"),
                               MetadataValue(query.note)});
    }
    if (query.required.has_value()) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.lineage_edge.required"),
                               MetadataValue(*query.required)});
    }
    if (query.require_owner_export_ready) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{std::string("img.lineage_edge.owner_export_ready"),
                               MetadataValue(true)});
    }
    if (query.require_owner_heavyweight_governance) {
        metadata_query.exact_matches.push_back(
            MetadataExactMatch{
                std::string("img.lineage_edge.owner_heavyweight_governance"),
                MetadataValue(true)});
    }
    append_lifecycle_binding_metadata_filters(metadata_query, "img.lineage_edge", query);
    return metadata_query;
}

bool matches_resolution_filters(const ImageDocument& document,
                                const ImageDocumentQuery& query) {
    const auto& resolution = document.resolution();
    if (query.dpi_x_range.active() &&
        !matches_numeric_range(static_cast<f64>(resolution.dpi_x), query.dpi_x_range)) {
        return false;
    }
    if (query.dpi_y_range.active() &&
        !matches_numeric_range(static_cast<f64>(resolution.dpi_y), query.dpi_y_range)) {
        return false;
    }
    if (query.bit_depth_range.active() &&
        !matches_numeric_range(static_cast<f64>(resolution.bit_depth), query.bit_depth_range)) {
        return false;
    }
    if (query.tiled_storage.has_value() &&
        resolution.tiled_storage != *query.tiled_storage) {
        return false;
    }
    if (query.premultiplied_alpha.has_value() &&
        resolution.premultiplied_alpha != *query.premultiplied_alpha) {
        return false;
    }
    if (query.pixel_format != PixelFormat::None &&
        resolution.pixel_format != query.pixel_format) {
        return false;
    }
    if (query.color_space != ColorSpace::None &&
        resolution.color_space != query.color_space) {
        return false;
    }
    if (query.transfer != TransferFunction::None &&
        resolution.transfer != query.transfer) {
        return false;
    }
    if (query.pixel_aspect_num_range.active() &&
        !matches_numeric_range(static_cast<f64>(resolution.pixel_aspect_num),
                               query.pixel_aspect_num_range)) {
        return false;
    }
    if (query.pixel_aspect_den_range.active() &&
        !matches_numeric_range(static_cast<f64>(resolution.pixel_aspect_den),
                               query.pixel_aspect_den_range)) {
        return false;
    }
    if (query.tile_width_range.active() &&
        !matches_numeric_range(static_cast<f64>(resolution.tile_width), query.tile_width_range)) {
        return false;
    }
    if (query.tile_height_range.active() &&
        !matches_numeric_range(static_cast<f64>(resolution.tile_height), query.tile_height_range)) {
        return false;
    }
    return true;
}

bool matches_size_semantics_filters(const ImageDocument& document,
                                    const ImageDocumentQuery& query) {
    const auto& semantics = document.size_semantics();
    if (query.default_length_unit.has_value() &&
        semantics.default_length_unit != *query.default_length_unit) {
        return false;
    }
    if (query.default_measurement_geometry.has_value() &&
        semantics.default_measurement_geometry != *query.default_measurement_geometry) {
        return false;
    }

    const auto matches_extent_filters =
        [&](const PixelRect& rect,
            const MetadataNumericRange& width_range,
            const MetadataNumericRange& height_range,
            std::string_view label) {
            if (!width_range.active() && !height_range.active()) {
                return true;
            }

            auto measured = measure_rect_in_semantic_unit(rect,
                                                          document.resolution(),
                                                          semantics,
                                                          label);
            if (!measured.ok()) {
                return false;
            }

            return matches_numeric_range(measured.value().width, width_range) &&
                   matches_numeric_range(measured.value().height, height_range);
        };

    return matches_extent_filters(document.canvas_bounds(),
                                  query.canvas_print_width_range,
                                  query.canvas_print_height_range,
                                  "canvas") &&
           matches_extent_filters(document.crop_bounds(),
                                  query.crop_print_width_range,
                                  query.crop_print_height_range,
                                  "crop") &&
           matches_extent_filters(document.visible_bounds(),
                                  query.visible_print_width_range,
                                  query.visible_print_height_range,
                                  "visible") &&
           matches_extent_filters(document.export_bounds(),
                                  query.export_print_width_range,
                                  query.export_print_height_range,
                                  "export");
}

bool matches_indexed_metadata_filters(const ImageDocument& document,
                                      const ImageDocumentQuery& query) {
    if (!query.source_asset_id.is_nil() &&
        document.genealogy().source_asset_id != query.source_asset_id) {
        return false;
    }
    if (!query.source_frame_id.is_nil() &&
        document.genealogy().source_frame_id != query.source_frame_id) {
        return false;
    }
    if (has_source_genealogy_metadata_filters(query) &&
        !document_matches_source_version_query(document, query)) {
        return false;
    }
    return matches_resolution_filters(document, query) &&
           matches_size_semantics_filters(document, query);
}

std::string build_journal_search_text(const ImageDocument& document,
                                      const DocumentJournalEntry& entry) {
    std::string text;
    append_search_token(text, document.name());
    append_search_token(text, entry.actor);
    append_search_token(text, entry.action);
    append_search_token(text, entry.message);
    append_search_token(text, document_state_name(entry.from_state));
    append_search_token(text, document_state_name(entry.to_state));
    return text;
}

std::string build_recovery_search_text(const ImageDocument& document,
                                       const DocumentRecoverySnapshot& snapshot) {
    std::string text;
    append_search_token(text, snapshot.name.empty() ? document.name() : snapshot.name);
    append_search_token(text, snapshot.description);
    append_search_token(text, join_strings(snapshot.tags, " "));
    append_search_token(text, snapshot.note);
    append_search_token(text, recovery_reason_name(snapshot.reason));
    append_search_token(text, recovery_state_name(snapshot.state));
    append_search_token(text, document_state_name(snapshot.document_state));
    append_search_token(text, snapshot.genealogy.source_label);
    append_search_token(text, snapshot.genealogy.source_path);
    append_search_token(text, snapshot.genealogy.source_version_label);
    append_search_token(text, snapshot.genealogy.output_label);
    append_stable_id_search_token(text, snapshot.genealogy.source_asset_id);
    append_id_search_token(text, snapshot.genealogy.source_frame_id);
    append_id_search_token(text, snapshot.genealogy.source_version_id);
    append_id_search_token(text, snapshot.genealogy.output_version_id);
    append_id_search_token(text, snapshot.genealogy.parent_document_id);
    append_id_search_token(text, snapshot.source_version_id);
    append_id_search_token(text, snapshot.output_version_id);
    append_version_search_text(text, snapshot.genealogy.source_version);
    append_version_search_text(text, snapshot.genealogy.output_version);
    append_boundary_provenance_search_text(text, snapshot.document_boundaries);
    for (const auto& canvas : snapshot.canvases) {
        append_boundary_provenance_search_text(text, canvas.boundaries);
    }
    for (const auto& ancestor_id : snapshot.genealogy.ancestor_document_ids) {
        append_id_search_token(text, ancestor_id);
    }
    for (const auto& version : snapshot.archived_output_versions) {
        append_version_search_text(text, version);
    }
    return text;
}

} // namespace

const char* document_state_name(DocumentState state) {
    switch (state) {
        case DocumentState::Draft: return "draft";
        case DocumentState::Review: return "review";
        case DocumentState::Approved: return "approved";
        case DocumentState::Locked: return "locked";
        case DocumentState::Archived: return "archived";
        case DocumentState::Invalidated: return "invalidated";
        default: return "unknown";
    }
}

const char* dependency_kind_name(DependencyKind kind) {
    switch (kind) {
        case DependencyKind::Asset: return "asset";
        case DependencyKind::SourceFrame: return "source_frame";
        case DependencyKind::SourceVersion: return "source_version";
        case DependencyKind::OutputVersion: return "output_version";
        case DependencyKind::ExternalObject: return "external_object";
        default: return "unknown";
    }
}

const char* recovery_reason_name(RecoveryReason reason) {
    switch (reason) {
        case RecoveryReason::Checkpoint: return "checkpoint";
        case RecoveryReason::AutoSave: return "autosave";
        case RecoveryReason::BeforeStateChange: return "before_state_change";
        case RecoveryReason::BeforeExport: return "before_export";
        case RecoveryReason::ManualRestore: return "manual_restore";
        default: return "unknown";
    }
}

const char* recovery_state_name(RecoveryState state) {
    switch (state) {
        case RecoveryState::Pending: return "pending";
        case RecoveryState::Captured: return "captured";
        case RecoveryState::Restored: return "restored";
        case RecoveryState::Discarded: return "discarded";
        case RecoveryState::Corrupted: return "corrupted";
        default: return "unknown";
    }
}

const char* boundary_provenance_name(BoundaryProvenance provenance) {
    switch (provenance) {
        case BoundaryProvenance::Unknown: return "unknown";
        case BoundaryProvenance::Explicit: return "explicit";
        case BoundaryProvenance::Inherited: return "inherited";
        case BoundaryProvenance::Intersected: return "intersected";
        case BoundaryProvenance::Derived: return "derived";
        default: return "unknown";
    }
}

const char* dependency_state_name(DependencyState state) {
    switch (state) {
        case DependencyState::Resolved: return "resolved";
        case DependencyState::MissingRequired: return "missing_required";
        case DependencyState::MissingOptional: return "missing_optional";
        case DependencyState::ExternalLocator: return "external_locator";
        default: return "unknown";
    }
}

const char* governance_tier_name(GovernanceTier tier) {
    switch (tier) {
        case GovernanceTier::Lightweight: return "lightweight";
        case GovernanceTier::Managed: return "managed";
        case GovernanceTier::Elevated: return "elevated";
        case GovernanceTier::Strict: return "strict";
        default: return "unknown";
    }
}

const char* governance_health_name(GovernanceHealth health) {
    switch (health) {
        case GovernanceHealth::Nominal: return "nominal";
        case GovernanceHealth::AttentionNeeded: return "attention_needed";
        case GovernanceHealth::Blocked: return "blocked";
        default: return "unknown";
    }
}

const char* lineage_node_kind_name(LineageNodeKind kind) {
    switch (kind) {
        case LineageNodeKind::Document: return "document";
        case LineageNodeKind::Asset: return "asset";
        case LineageNodeKind::SourceFrame: return "source_frame";
        case LineageNodeKind::SourceVersion: return "source_version";
        case LineageNodeKind::OutputVersion: return "output_version";
        case LineageNodeKind::CanvasRegion: return "canvas_region";
        case LineageNodeKind::ExternalObject: return "external_object";
        default: return "unknown";
    }
}

const char* lineage_edge_kind_name(LineageEdgeKind kind) {
    switch (kind) {
        case LineageEdgeKind::ParentDocument: return "parent_document";
        case LineageEdgeKind::AncestorDocument: return "ancestor_document";
        case LineageEdgeKind::SourceAsset: return "source_asset";
        case LineageEdgeKind::SourceFrame: return "source_frame";
        case LineageEdgeKind::SourceVersion: return "source_version";
        case LineageEdgeKind::OutputVersion: return "output_version";
        case LineageEdgeKind::VersionParent: return "version_parent";
        case LineageEdgeKind::CanvasSourceAsset: return "canvas_source_asset";
        case LineageEdgeKind::CanvasSourceFrame: return "canvas_source_frame";
        case LineageEdgeKind::CanvasSourceVersion: return "canvas_source_version";
        case LineageEdgeKind::DocumentCanvas: return "document_canvas";
        case LineageEdgeKind::CanvasParent: return "canvas_parent";
        case LineageEdgeKind::DocumentDependency: return "document_dependency";
        case LineageEdgeKind::CanvasDependency: return "canvas_dependency";
        default: return "unknown";
    }
}

const char* canvas_layer_role_name(CanvasLayerRole role) {
    switch (role) {
        case CanvasLayerRole::Content: return "content";
        case CanvasLayerRole::Group: return "group";
        case CanvasLayerRole::Mask: return "mask";
        case CanvasLayerRole::Reference: return "reference";
        case CanvasLayerRole::Output: return "output";
        default: return "unknown";
    }
}

const char* document_version_scope_name(DocumentVersionScope scope) {
    switch (scope) {
        case DocumentVersionScope::Source: return "source";
        case DocumentVersionScope::OutputCurrent: return "output_current";
        case DocumentVersionScope::OutputArchived: return "output_archived";
        default: return "unknown";
    }
}

bool PixelRect::is_valid() const {
    return width >= 0 && height >= 0;
}

bool PixelRect::is_empty() const {
    return width == 0 || height == 0;
}

i32 PixelRect::right() const {
    return x + width;
}

i32 PixelRect::bottom() const {
    return y + height;
}

i64 PixelRect::area() const {
    if (!is_valid() || is_empty()) {
        return 0;
    }
    return static_cast<i64>(width) * static_cast<i64>(height);
}

Status PixelRect::serialize(JsonWriter& w) const {
    w.begin_object();
    w.write("x", static_cast<i64>(x));
    w.write("y", static_cast<i64>(y));
    w.write("width", static_cast<i64>(width));
    w.write("height", static_cast<i64>(height));
    w.end_object();
    return {};
}

Result<PixelRect> PixelRect::deserialize(JsonReader& r) {
    HOLA_TRY(expect_object_begin(r, "PixelRect"));

    PixelRect rect;
    while (true) {
        auto tok = r.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error("PixelRect: expected key", "img.document");
        }

        std::string key(r.string_value());
        tok = r.next();
        if (key == "x") {
            rect.x = static_cast<i32>(r.integer_value());
        } else if (key == "y") {
            rect.y = static_cast<i32>(r.integer_value());
        } else if (key == "width") {
            rect.width = static_cast<i32>(r.integer_value());
        } else if (key == "height") {
            rect.height = static_cast<i32>(r.integer_value());
        } else {
            r.skip_value();
        }
    }

    if (!rect.is_valid()) {
        return Status::invalid_argument("PixelRect must have non-negative extent", "img.document");
    }
    return rect;
}

PixelRect intersect_pixel_rects(const PixelRect& a, const PixelRect& b) {
    if (!a.is_valid() || !b.is_valid()) {
        return {};
    }

    const i32 nx = std::max(a.x, b.x);
    const i32 ny = std::max(a.y, b.y);
    const i32 nr = std::min(a.right(), b.right());
    const i32 nb = std::min(a.bottom(), b.bottom());
    if (nr <= nx || nb <= ny) {
        return PixelRect{nx, ny, 0, 0};
    }
    return PixelRect{nx, ny, nr - nx, nb - ny};
}

PixelRect unite_pixel_rects(const PixelRect& a, const PixelRect& b) {
    if (!a.is_valid()) {
        return b;
    }
    if (!b.is_valid()) {
        return a;
    }
    if (a.is_empty()) {
        return b;
    }
    if (b.is_empty()) {
        return a;
    }

    const i32 nx = std::min(a.x, b.x);
    const i32 ny = std::min(a.y, b.y);
    const i32 nr = std::max(a.right(), b.right());
    const i32 nb = std::max(a.bottom(), b.bottom());
    return PixelRect{nx, ny, nr - nx, nb - ny};
}

bool contains_pixel_rect(const PixelRect& outer, const PixelRect& inner) {
    if (!outer.is_valid() || !inner.is_valid()) {
        return false;
    }
    return inner.x >= outer.x &&
           inner.y >= outer.y &&
           inner.right() <= outer.right() &&
           inner.bottom() <= outer.bottom();
}

bool DocumentSizeSemantics::is_valid() const {
    return is_valid_length_unit(default_length_unit) &&
           is_valid_pixel_geometry(default_measurement_geometry);
}

Status DocumentSizeSemantics::serialize(JsonWriter& w) const {
    w.begin_object();
    w.write("default_length_unit", static_cast<i64>(default_length_unit));
    w.write("default_measurement_geometry",
            static_cast<i64>(default_measurement_geometry));
    w.end_object();
    return {};
}

Result<DocumentSizeSemantics> DocumentSizeSemantics::deserialize(JsonReader& r) {
    HOLA_TRY(expect_object_begin(r, "DocumentSizeSemantics"));

    DocumentSizeSemantics semantics;
    while (true) {
        auto tok = r.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error("DocumentSizeSemantics: expected key",
                                       "img.document");
        }

        std::string key(r.string_value());
        tok = r.next();
        if (key == "default_length_unit") {
            semantics.default_length_unit =
                static_cast<units::LengthUnit>(r.integer_value());
        } else if (key == "default_measurement_geometry") {
            semantics.default_measurement_geometry =
                static_cast<PixelGeometry>(r.integer_value());
        } else {
            r.skip_value();
        }
    }

    if (!semantics.is_valid()) {
        return Status::invalid_argument("DocumentSizeSemantics is invalid",
                                        "img.document");
    }
    return semantics;
}

bool DocumentResolution::is_valid() const {
    if (dpi_x <= 0 || dpi_y <= 0 || bit_depth <= 0 ||
        pixel_aspect_num <= 0 || pixel_aspect_den <= 0 ||
        pixel_format == PixelFormat::None ||
        color_space == ColorSpace::None || transfer == TransferFunction::None) {
        return false;
    }

    const auto& format_info = get_format_info(pixel_format);
    if (format_info.format == PixelFormat::None || format_info.channels <= 0) {
        return false;
    }
    if (bit_depth != format_info.bits_per_channel) {
        return false;
    }

    if (tiled_storage && (tile_width <= 0 || tile_height <= 0)) {
        return false;
    }
    if (!tiled_storage && (tile_width < 0 || tile_height < 0)) {
        return false;
    }
    return true;
}

i64 DocumentResolution::bytes_per_pixel_estimate() const {
    switch (pixel_format) {
        case PixelFormat::RGBA8:
        case PixelFormat::BGRA8:
            return 4;
        case PixelFormat::RGB8:
            return 3;
        case PixelFormat::Alpha8:
            return 1;
        case PixelFormat::YUV420P:
        case PixelFormat::NV12:
        case PixelFormat::YUV422P:
            return 2;
        case PixelFormat::YUV444P:
            return 3;
        case PixelFormat::YUV420P10:
        case PixelFormat::YUV422P10:
        case PixelFormat::YUV444P10:
            return 4;
        case PixelFormat::RGBA16F:
            return 8;
        case PixelFormat::RGB16F:
            return 6;
        case PixelFormat::RGBA32F:
            return 16;
        case PixelFormat::RGB32F:
            return 12;
        case PixelFormat::R32F:
            return 4;
        case PixelFormat::Alpha16F:
            return 2;
        case PixelFormat::None:
        case PixelFormat::Count:
        default:
            return std::max<i64>(1, (bit_depth + 7) / 8);
    }
}

Status DocumentResolution::serialize(JsonWriter& w) const {
    w.begin_object();
    w.write("dpi_x", static_cast<i64>(dpi_x));
    w.write("dpi_y", static_cast<i64>(dpi_y));
    w.write("bit_depth", static_cast<i64>(bit_depth));
    w.write("pixel_aspect_num", static_cast<i64>(pixel_aspect_num));
    w.write("pixel_aspect_den", static_cast<i64>(pixel_aspect_den));
    w.write("pixel_format", static_cast<i64>(pixel_format));
    w.write("color_space", static_cast<i64>(color_space));
    w.write("transfer", static_cast<i64>(transfer));
    w.write("tile_width", static_cast<i64>(tile_width));
    w.write("tile_height", static_cast<i64>(tile_height));
    w.write("tiled_storage", tiled_storage);
    w.write("premultiplied_alpha", premultiplied_alpha);
    w.end_object();
    return {};
}

Result<DocumentResolution> DocumentResolution::deserialize(JsonReader& r) {
    HOLA_TRY(expect_object_begin(r, "DocumentResolution"));

    DocumentResolution resolution;
    while (true) {
        auto tok = r.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error("DocumentResolution: expected key", "img.document");
        }

        std::string key(r.string_value());
        tok = r.next();
        if (key == "dpi_x") {
            resolution.dpi_x = static_cast<i32>(r.integer_value());
        } else if (key == "dpi_y") {
            resolution.dpi_y = static_cast<i32>(r.integer_value());
        } else if (key == "bit_depth") {
            resolution.bit_depth = static_cast<i32>(r.integer_value());
        } else if (key == "pixel_aspect_num") {
            resolution.pixel_aspect_num = static_cast<i32>(r.integer_value());
        } else if (key == "pixel_aspect_den") {
            resolution.pixel_aspect_den = static_cast<i32>(r.integer_value());
        } else if (key == "pixel_format") {
            resolution.pixel_format = static_cast<PixelFormat>(r.integer_value());
        } else if (key == "color_space") {
            resolution.color_space = static_cast<ColorSpace>(r.integer_value());
        } else if (key == "transfer") {
            resolution.transfer = static_cast<TransferFunction>(r.integer_value());
        } else if (key == "tile_width") {
            resolution.tile_width = static_cast<i32>(r.integer_value());
        } else if (key == "tile_height") {
            resolution.tile_height = static_cast<i32>(r.integer_value());
        } else if (key == "tiled_storage") {
            resolution.tiled_storage = r.bool_value();
        } else if (key == "premultiplied_alpha") {
            resolution.premultiplied_alpha = r.bool_value();
        } else {
            r.skip_value();
        }
    }

    if (!resolution.is_valid()) {
        return Status::invalid_argument("DocumentResolution is invalid", "img.document");
    }
    return resolution;
}

namespace {

bool is_valid_boundary_provenance(BoundaryProvenance provenance) {
    switch (provenance) {
        case BoundaryProvenance::Unknown:
        case BoundaryProvenance::Explicit:
        case BoundaryProvenance::Inherited:
        case BoundaryProvenance::Intersected:
        case BoundaryProvenance::Derived:
            return true;
        default:
            return false;
    }
}

Result<BoundaryProvenance> parse_boundary_provenance(std::string_view text) {
    if (text == "unknown") {
        return BoundaryProvenance::Unknown;
    }
    if (text == "explicit") {
        return BoundaryProvenance::Explicit;
    }
    if (text == "inherited") {
        return BoundaryProvenance::Inherited;
    }
    if (text == "intersected") {
        return BoundaryProvenance::Intersected;
    }
    if (text == "derived") {
        return BoundaryProvenance::Derived;
    }
    return Status::parse_error("Unknown BoundaryProvenance value", "img.document");
}

} // namespace

bool BoundaryProvenanceSet::is_valid() const {
    return is_valid_boundary_provenance(canvas) &&
           is_valid_boundary_provenance(crop) &&
           is_valid_boundary_provenance(visible) &&
           is_valid_boundary_provenance(export_region);
}

void BoundaryProvenanceSet::mark_all(BoundaryProvenance value) {
    canvas = value;
    crop = value;
    visible = value;
    export_region = value;
}

Status BoundaryProvenanceSet::serialize(JsonWriter& w) const {
    w.begin_object();
    w.write("canvas", boundary_provenance_name(canvas));
    w.write("crop", boundary_provenance_name(crop));
    w.write("visible", boundary_provenance_name(visible));
    w.write("export_region", boundary_provenance_name(export_region));
    w.end_object();
    return {};
}

Result<BoundaryProvenanceSet> BoundaryProvenanceSet::deserialize(JsonReader& r) {
    HOLA_TRY(expect_object_begin(r, "BoundaryProvenanceSet"));

    BoundaryProvenanceSet provenance;
    while (true) {
        auto tok = r.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error(
                "BoundaryProvenanceSet: expected key",
                "img.document");
        }

        std::string key(r.string_value());
        tok = r.next();
        if (tok != Token::String) {
            if (tok == Token::ObjectBegin || tok == Token::ArrayBegin) {
                r.skip_value();
            }
            continue;
        }

        auto parsed = parse_boundary_provenance(r.string_value());
        if (!parsed.ok()) {
            return parsed.error();
        }
        if (key == "canvas") {
            provenance.canvas = parsed.value();
        } else if (key == "crop") {
            provenance.crop = parsed.value();
        } else if (key == "visible") {
            provenance.visible = parsed.value();
        } else if (key == "export_region") {
            provenance.export_region = parsed.value();
        }
    }

    if (!provenance.is_valid()) {
        return Status::invalid_argument(
            "BoundaryProvenanceSet is invalid",
            "img.document");
    }
    return provenance;
}

Result<void> CanvasBoundaries::validate_and_normalize() {
    if (!canvas.is_valid() || canvas.is_empty()) {
        return Status::invalid_argument("Canvas boundary must be non-empty", "img.document");
    }

    if (!crop.is_valid() || !visible.is_valid() || !export_region.is_valid()) {
        return Status::invalid_argument("Canvas boundaries must use non-negative extents", "img.document");
    }

    if (!provenance.is_valid()) {
        return Status::invalid_argument(
            "Canvas boundary provenance is invalid",
            "img.document");
    }

    const auto raw_crop = crop;
    const auto raw_visible = visible;
    const auto raw_export = export_region;
    const auto rects_equal = [](const PixelRect& a, const PixelRect& b) {
        return a.x == b.x &&
               a.y == b.y &&
               a.width == b.width &&
               a.height == b.height;
    };

    if (crop.is_empty()) {
        crop = canvas;
    } else {
        crop = intersect_pixel_rects(canvas, crop);
        if (crop.is_empty()) {
            return Status::invalid_argument("Crop boundary must intersect canvas", "img.document");
        }
    }

    if (visible.is_empty()) {
        visible = crop;
    } else {
        visible = intersect_pixel_rects(crop, visible);
        if (visible.is_empty()) {
            return Status::invalid_argument("Visible boundary must intersect crop", "img.document");
        }
    }

    if (export_region.is_empty()) {
        export_region = crop;
    } else {
        export_region = intersect_pixel_rects(crop, export_region);
        if (export_region.is_empty()) {
            return Status::invalid_argument("Export boundary must intersect crop", "img.document");
        }
    }

    if (provenance.canvas == BoundaryProvenance::Unknown) {
        provenance.canvas = BoundaryProvenance::Explicit;
    }
    if (provenance.crop == BoundaryProvenance::Unknown) {
        provenance.crop = raw_crop.is_empty()
            ? BoundaryProvenance::Inherited
            : (rects_equal(crop, raw_crop)
                   ? BoundaryProvenance::Explicit
                   : BoundaryProvenance::Intersected);
    }
    if (provenance.visible == BoundaryProvenance::Unknown) {
        provenance.visible = raw_visible.is_empty()
            ? BoundaryProvenance::Inherited
            : (rects_equal(visible, raw_visible)
                   ? BoundaryProvenance::Explicit
                   : BoundaryProvenance::Intersected);
    }
    if (provenance.export_region == BoundaryProvenance::Unknown) {
        provenance.export_region = raw_export.is_empty()
            ? BoundaryProvenance::Inherited
            : (rects_equal(export_region, raw_export)
                   ? BoundaryProvenance::Explicit
                   : BoundaryProvenance::Intersected);
    }

    return {};
}

Result<PixelRect> CanvasBoundaries::extent_bounds(DocumentExtentKind kind) const {
    switch (kind) {
        case DocumentExtentKind::Canvas:
            return canvas;
        case DocumentExtentKind::Crop:
            return crop;
        case DocumentExtentKind::Visible:
            return visible;
        case DocumentExtentKind::Export:
            return export_region;
        default:
            return Status::invalid_argument("Unknown DocumentExtentKind", "img.document");
    }
}

Status CanvasBoundaries::serialize(JsonWriter& w) const {
    w.begin_object();
    w.key("canvas");
    canvas.serialize(w);
    w.key("crop");
    crop.serialize(w);
    w.key("visible");
    visible.serialize(w);
    w.key("export_region");
    export_region.serialize(w);
    w.key("provenance");
    provenance.serialize(w);
    w.end_object();
    return {};
}

Result<CanvasBoundaries> CanvasBoundaries::deserialize(JsonReader& r) {
    HOLA_TRY(expect_object_begin(r, "CanvasBoundaries"));

    CanvasBoundaries boundaries;
    while (true) {
        auto tok = r.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error("CanvasBoundaries: expected key", "img.document");
        }

        std::string key(r.string_value());
        if (key == "canvas") {
            auto rect = PixelRect::deserialize(r);
            if (!rect.ok()) return rect.error();
            boundaries.canvas = rect.value();
        } else if (key == "crop") {
            auto rect = PixelRect::deserialize(r);
            if (!rect.ok()) return rect.error();
            boundaries.crop = rect.value();
        } else if (key == "visible") {
            auto rect = PixelRect::deserialize(r);
            if (!rect.ok()) return rect.error();
            boundaries.visible = rect.value();
        } else if (key == "export_region") {
            auto rect = PixelRect::deserialize(r);
            if (!rect.ok()) return rect.error();
            boundaries.export_region = rect.value();
        } else if (key == "provenance") {
            auto parsed = BoundaryProvenanceSet::deserialize(r);
            if (!parsed.ok()) return parsed.error();
            boundaries.provenance = parsed.value();
        } else {
            r.skip_value();
        }
    }

    HOLA_TRY(boundaries.validate_and_normalize());
    return boundaries;
}

Status CanvasRegion::serialize(JsonWriter& w) const {
    w.begin_object();
    w.write("id", id_to_string(id));
    w.write("parent_canvas_id", id_to_string(parent_canvas_id));
    w.write("name", std::string_view(name));
    w.key("boundaries");
    boundaries.serialize(w);
    w.write("order", static_cast<i64>(order));
    w.write("enabled", enabled);
    w.write("locked", locked);
    w.write("layer_role", static_cast<i64>(layer_role));
    w.write("usage", std::string_view(usage));
    w.write("source_asset_id", stable_id_to_string(source_asset_id));
    w.write("source_asset_name", std::string_view(source_asset_name));
    w.write("source_asset_path", std::string_view(source_asset_path));
    w.write("source_frame_id", id_to_string(source_frame_id));
    w.write("source_version_id", id_to_string(source_version_id));
    w.write("source_version_lineage_id", stable_id_to_string(source_version_lineage_id));
    w.write("source_version_parent_version_id",
            stable_id_to_string(source_version_parent_version_id));
    w.write("source_version_label", std::string_view(source_version_label));

    w.key("dependency_ids");
    w.begin_array();
    for (const auto& dependency_id : dependency_ids) {
        w.value_string(stable_id_to_string(dependency_id));
    }
    w.end_array();
    w.end_object();
    return {};
}

Result<CanvasRegion> CanvasRegion::deserialize(JsonReader& r) {
    CanvasRegion canvas;
    while (true) {
        auto tok = r.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error("CanvasRegion: expected key", "img.document");
        }

        std::string key(r.string_value());
        if (key == "boundaries") {
            auto boundaries_result = CanvasBoundaries::deserialize(r);
            if (!boundaries_result.ok()) return boundaries_result.error();
            canvas.boundaries = boundaries_result.value();
            continue;
        }

        tok = r.next();
        if (key == "id") {
            auto parsed = parse_typed_id_or_nil<CanvasRegionId>(r.string_value());
            if (!parsed.ok()) return parsed.error();
            canvas.id = parsed.value();
        } else if (key == "parent_canvas_id") {
            auto parsed = parse_typed_id_or_nil<CanvasRegionId>(r.string_value());
            if (!parsed.ok()) return parsed.error();
            canvas.parent_canvas_id = parsed.value();
        } else if (key == "name") {
            canvas.name = std::string(r.string_value());
        } else if (key == "order") {
            canvas.order = static_cast<i32>(r.integer_value());
        } else if (key == "enabled") {
            canvas.enabled = r.bool_value();
        } else if (key == "locked") {
            canvas.locked = r.bool_value();
        } else if (key == "layer_role") {
            canvas.layer_role = static_cast<CanvasLayerRole>(r.integer_value());
        } else if (key == "usage") {
            canvas.usage = std::string(r.string_value());
        } else if (key == "source_asset_id") {
            auto parsed = parse_stable_id_or_nil(r.string_value());
            if (!parsed.ok()) return parsed.error();
            canvas.source_asset_id = parsed.value();
        } else if (key == "source_asset_name") {
            canvas.source_asset_name = std::string(r.string_value());
        } else if (key == "source_asset_path") {
            canvas.source_asset_path = std::string(r.string_value());
        } else if (key == "source_frame_id") {
            auto parsed = parse_typed_id_or_nil<SourceFrameId>(r.string_value());
            if (!parsed.ok()) return parsed.error();
            canvas.source_frame_id = parsed.value();
        } else if (key == "source_version_id") {
            auto parsed = parse_typed_id_or_nil<SourceVersionId>(r.string_value());
            if (!parsed.ok()) return parsed.error();
            canvas.source_version_id = parsed.value();
        } else if (key == "source_version_lineage_id") {
            auto parsed = parse_stable_id_or_nil(r.string_value());
            if (!parsed.ok()) return parsed.error();
            canvas.source_version_lineage_id = parsed.value();
        } else if (key == "source_version_parent_version_id") {
            auto parsed = parse_stable_id_or_nil(r.string_value());
            if (!parsed.ok()) return parsed.error();
            canvas.source_version_parent_version_id = parsed.value();
        } else if (key == "source_version_label") {
            canvas.source_version_label = std::string(r.string_value());
        } else if (key == "dependency_ids") {
            if (tok != Token::ArrayBegin) {
                return Status::parse_error("CanvasRegion.dependency_ids: expected array", "img.document");
            }
            while (true) {
                tok = r.next();
                if (tok == Token::ArrayEnd) {
                    break;
                }
                if (tok != Token::String) {
                    return Status::parse_error("CanvasRegion.dependency_ids: expected string", "img.document");
                }
                auto parsed = parse_stable_id_or_nil(r.string_value());
                if (!parsed.ok()) return parsed.error();
                if (!parsed.value().is_nil()) {
                    canvas.dependency_ids.push_back(parsed.value());
                }
            }
        } else {
            r.skip_value();
        }
    }

    if (canvas.id.is_nil()) {
        canvas.id = CanvasRegionId::generate();
    }
    if (canvas.name.empty()) {
        canvas.name = "Canvas";
    }
    HOLA_TRY(normalize_canvas_region(canvas, 0));
    return canvas;
}

Result<PixelRect> aggregate_canvas_extent_bounds(const std::vector<CanvasRegion>& canvases,
                                                 DocumentExtentKind kind,
                                                 bool enabled_only,
                                                 bool fallback_to_all) {
    switch (kind) {
        case DocumentExtentKind::Canvas:
            return aggregate_bounds(
                canvases,
                [](const CanvasRegion& canvas) { return canvas.boundaries.canvas; },
                enabled_only,
                fallback_to_all);
        case DocumentExtentKind::Crop:
            return aggregate_bounds(
                canvases,
                [](const CanvasRegion& canvas) { return canvas.boundaries.crop; },
                enabled_only,
                fallback_to_all);
        case DocumentExtentKind::Visible:
            return aggregate_bounds(
                canvases,
                [](const CanvasRegion& canvas) { return canvas.boundaries.visible; },
                enabled_only,
                fallback_to_all);
        case DocumentExtentKind::Export:
            return aggregate_bounds(
                canvases,
                [](const CanvasRegion& canvas) { return canvas.boundaries.export_region; },
                enabled_only,
                fallback_to_all);
        default:
            return Status::invalid_argument("Unknown DocumentExtentKind", "img.document");
    }
}

Status DocumentDependency::serialize(JsonWriter& w) const {
    w.begin_object();
    w.write("object_id", stable_id_to_string(object_id));
    w.write("kind", static_cast<i64>(kind));
    w.write("role", std::string_view(role));
    w.write("locator", std::string_view(locator));
    w.write("version_label", std::string_view(version_label));
    w.write("checksum", std::string_view(checksum));
    w.write("required", required);
    w.write("estimated_bytes", estimated_bytes);
    w.end_object();
    return {};
}

Result<DocumentDependency> DocumentDependency::deserialize(JsonReader& r) {
    DocumentDependency dependency;
    while (true) {
        auto tok = r.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error("DocumentDependency: expected key", "img.document");
        }

        std::string key(r.string_value());
        tok = r.next();
        if (key == "object_id") {
            auto parsed = parse_stable_id_or_nil(r.string_value());
            if (!parsed.ok()) return parsed.error();
            dependency.object_id = parsed.value();
        } else if (key == "kind") {
            dependency.kind = static_cast<DependencyKind>(r.integer_value());
        } else if (key == "role") {
            dependency.role = std::string(r.string_value());
        } else if (key == "locator") {
            dependency.locator = std::string(r.string_value());
        } else if (key == "version_label") {
            dependency.version_label = std::string(r.string_value());
        } else if (key == "checksum") {
            dependency.checksum = std::string(r.string_value());
        } else if (key == "required") {
            dependency.required = r.bool_value();
        } else if (key == "estimated_bytes") {
            dependency.estimated_bytes = r.integer_value();
        } else {
            r.skip_value();
        }
    }

    HOLA_TRY(normalize_dependency(dependency));
    return dependency;
}

bool DocumentVersionDescriptor::is_empty() const {
    return version_id.is_nil() &&
           lineage_id.is_nil() &&
           parent_version_id.is_nil() &&
           revision == 1 &&
           generation == 0 &&
           !locked &&
           created_at_us == 0 &&
           label.empty();
}

bool DocumentVersionDescriptor::is_valid() const {
    if (is_empty()) {
        return true;
    }
    if (version_id.is_nil() || lineage_id.is_nil() || revision == 0 || generation < 0) {
        return false;
    }
    return to_boundary().is_valid();
}

node::VersionBoundary DocumentVersionDescriptor::to_boundary() const {
    node::VersionBoundary boundary;
    boundary.lineage_id = lineage_id;
    boundary.version_id = version_id;
    boundary.parent_version_id = parent_version_id;
    boundary.revision = revision;
    boundary.generation = generation;
    boundary.locked = locked;
    boundary.label = label;
    return boundary;
}

Status DocumentVersionDescriptor::serialize(JsonWriter& w) const {
    w.begin_object();
    w.write("version_id", stable_id_to_string(version_id));
    w.write("lineage_id", stable_id_to_string(lineage_id));
    w.write("parent_version_id", stable_id_to_string(parent_version_id));
    w.write("revision", static_cast<i64>(revision));
    w.write("generation", generation);
    w.write("locked", locked);
    w.write("created_at_us", created_at_us);
    w.write("label", std::string_view(label));
    w.end_object();
    return {};
}

Result<DocumentVersionDescriptor> deserialize_version_descriptor_body_impl(JsonReader& r) {
    DocumentVersionDescriptor descriptor;
    while (true) {
        auto tok = r.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error("DocumentVersionDescriptor: expected key",
                                       "img.document");
        }

        std::string key(r.string_value());
        tok = r.next();
        if (key == "version_id") {
            auto parsed = parse_stable_id_or_nil(r.string_value());
            if (!parsed.ok()) return parsed.error();
            descriptor.version_id = parsed.value();
        } else if (key == "lineage_id") {
            auto parsed = parse_stable_id_or_nil(r.string_value());
            if (!parsed.ok()) return parsed.error();
            descriptor.lineage_id = parsed.value();
        } else if (key == "parent_version_id") {
            auto parsed = parse_stable_id_or_nil(r.string_value());
            if (!parsed.ok()) return parsed.error();
            descriptor.parent_version_id = parsed.value();
        } else if (key == "revision") {
            descriptor.revision = static_cast<u32>(std::max<i64>(0, r.integer_value()));
        } else if (key == "generation") {
            descriptor.generation = r.integer_value();
        } else if (key == "locked") {
            descriptor.locked = r.bool_value();
        } else if (key == "created_at_us") {
            descriptor.created_at_us = r.integer_value();
        } else if (key == "label") {
            descriptor.label = std::string(r.string_value());
        } else {
            r.skip_value();
        }
    }

    normalize_version_descriptor(descriptor, {});
    if (!descriptor.is_valid()) {
        return Status::invalid_argument("DocumentVersionDescriptor is invalid",
                                        "img.document");
    }
    return descriptor;
}

Result<DocumentVersionDescriptor> DocumentVersionDescriptor::deserialize(JsonReader& r) {
    HOLA_TRY(expect_object_begin(r, "DocumentVersionDescriptor"));
    return deserialize_version_descriptor_body_impl(r);
}

DocumentVersionDescriptor DocumentVersionDescriptor::from_boundary(
    const node::VersionBoundary& boundary,
    i64 created_at_us) {
    DocumentVersionDescriptor descriptor;
    descriptor.version_id = boundary.version_id;
    descriptor.lineage_id = boundary.lineage_id;
    descriptor.parent_version_id = boundary.parent_version_id;
    descriptor.revision = boundary.revision;
    descriptor.generation = boundary.generation;
    descriptor.locked = boundary.locked;
    descriptor.created_at_us = created_at_us;
    descriptor.label = boundary.label;
    return descriptor;
}

Status DocumentGenealogy::serialize(JsonWriter& w) const {
    w.begin_object();
    w.write("source_asset_id", stable_id_to_string(source_asset_id));
    w.write("source_frame_id", id_to_string(source_frame_id));
    w.write("source_version_id", id_to_string(source_version_id));
    w.write("output_version_id", id_to_string(output_version_id));
    w.write("parent_document_id", id_to_string(parent_document_id));
    w.write("source_path", std::string_view(source_path));
    w.write("source_label", std::string_view(source_label));
    w.write("source_version_label", std::string_view(source_version_label));
    w.write("output_label", std::string_view(output_label));
    w.key("source_version");
    source_version.serialize(w);
    w.key("output_version");
    output_version.serialize(w);

    w.key("ancestor_document_ids");
    w.begin_array();
    for (const auto& ancestor_id : ancestor_document_ids) {
        w.value_string(id_to_string(ancestor_id));
    }
    w.end_array();
    w.end_object();
    return {};
}

Result<DocumentGenealogy> deserialize_genealogy_impl(JsonReader& r, bool normalize) {
    HOLA_TRY(expect_object_begin(r, "DocumentGenealogy"));

    DocumentGenealogy genealogy;
    while (true) {
        auto tok = r.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error("DocumentGenealogy: expected key", "img.document");
        }

        std::string key(r.string_value());
        if (key == "source_version") {
            auto descriptor = DocumentVersionDescriptor::deserialize(r);
            if (!descriptor.ok()) return descriptor.error();
            genealogy.source_version = descriptor.value();
            continue;
        }
        if (key == "output_version") {
            auto descriptor = DocumentVersionDescriptor::deserialize(r);
            if (!descriptor.ok()) return descriptor.error();
            genealogy.output_version = descriptor.value();
            continue;
        }
        tok = r.next();
        if (key == "source_asset_id") {
            auto parsed = parse_stable_id_or_nil(r.string_value());
            if (!parsed.ok()) return parsed.error();
            genealogy.source_asset_id = parsed.value();
        } else if (key == "source_frame_id") {
            auto parsed = parse_typed_id_or_nil<SourceFrameId>(r.string_value());
            if (!parsed.ok()) return parsed.error();
            genealogy.source_frame_id = parsed.value();
        } else if (key == "source_version_id") {
            auto parsed = parse_typed_id_or_nil<SourceVersionId>(r.string_value());
            if (!parsed.ok()) return parsed.error();
            genealogy.source_version_id = parsed.value();
        } else if (key == "output_version_id") {
            auto parsed = parse_typed_id_or_nil<OutputVersionId>(r.string_value());
            if (!parsed.ok()) return parsed.error();
            genealogy.output_version_id = parsed.value();
        } else if (key == "parent_document_id") {
            auto parsed = parse_typed_id_or_nil<ImageDocumentId>(r.string_value());
            if (!parsed.ok()) return parsed.error();
            genealogy.parent_document_id = parsed.value();
        } else if (key == "source_path") {
            genealogy.source_path = std::string(r.string_value());
        } else if (key == "source_label") {
            genealogy.source_label = std::string(r.string_value());
        } else if (key == "source_version_label") {
            genealogy.source_version_label = std::string(r.string_value());
        } else if (key == "output_label") {
            genealogy.output_label = std::string(r.string_value());
        } else if (key == "ancestor_document_ids") {
            if (tok != Token::ArrayBegin) {
                return Status::parse_error("DocumentGenealogy.ancestor_document_ids: expected array", "img.document");
            }
            while (true) {
                tok = r.next();
                if (tok == Token::ArrayEnd) {
                    break;
                }
                if (tok != Token::String) {
                    return Status::parse_error("DocumentGenealogy.ancestor_document_ids: expected string", "img.document");
                }
                auto parsed = parse_typed_id_or_nil<ImageDocumentId>(r.string_value());
                if (!parsed.ok()) return parsed.error();
                if (!parsed.value().is_nil()) {
                    genealogy.ancestor_document_ids.push_back(parsed.value());
                }
            }
        } else {
            r.skip_value();
        }
    }

    if (normalize) {
        normalize_genealogy(genealogy, {});
    }
    return genealogy;
}

Result<DocumentGenealogy> DocumentGenealogy::deserialize(JsonReader& r) {
    return deserialize_genealogy_impl(r, true);
}

Status DocumentJournalEntry::serialize(JsonWriter& w) const {
    w.begin_object();
    w.write("id", id_to_string(id));
    w.write("document_id", id_to_string(document_id));
    w.write("timestamp_us", timestamp_us);
    w.write("revision", static_cast<i64>(revision));
    w.write("actor", std::string_view(actor));
    w.write("action", std::string_view(action));
    w.write("message", std::string_view(message));
    w.write("from_state", static_cast<i64>(from_state));
    w.write("to_state", static_cast<i64>(to_state));
    w.end_object();
    return {};
}

Result<DocumentJournalEntry> DocumentJournalEntry::deserialize(JsonReader& r) {
    DocumentJournalEntry entry;
    while (true) {
        auto tok = r.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error("DocumentJournalEntry: expected key", "img.document");
        }

        std::string key(r.string_value());
        tok = r.next();
        if (key == "id") {
            auto parsed = parse_typed_id_or_nil<DocumentJournalId>(r.string_value());
            if (!parsed.ok()) return parsed.error();
            entry.id = parsed.value();
        } else if (key == "document_id") {
            auto parsed = parse_typed_id_or_nil<ImageDocumentId>(r.string_value());
            if (!parsed.ok()) return parsed.error();
            entry.document_id = parsed.value();
        } else if (key == "timestamp_us") {
            entry.timestamp_us = r.integer_value();
        } else if (key == "revision") {
            entry.revision = static_cast<u64>(r.integer_value());
        } else if (key == "actor") {
            entry.actor = std::string(r.string_value());
        } else if (key == "action") {
            entry.action = std::string(r.string_value());
        } else if (key == "message") {
            entry.message = std::string(r.string_value());
        } else if (key == "from_state") {
            entry.from_state = static_cast<DocumentState>(r.integer_value());
        } else if (key == "to_state") {
            entry.to_state = static_cast<DocumentState>(r.integer_value());
        } else {
            r.skip_value();
        }
    }

    if (entry.id.is_nil()) {
        entry.id = DocumentJournalId::generate();
    }
    return entry;
}

Status DocumentRecoverySnapshot::serialize(JsonWriter& w) const {
    w.begin_object();
    w.write("id", id_to_string(id));
    w.write("document_id", id_to_string(document_id));
    w.write("reason", static_cast<i64>(reason));
    w.write("state", static_cast<i64>(state));
    w.write("created_at_us", created_at_us);
    w.write("revision", static_cast<i64>(revision));
    w.write("document_state", static_cast<i64>(document_state));
    w.write("output_version_id", id_to_string(output_version_id));
    w.write("source_version_id", id_to_string(source_version_id));
    w.write("name", std::string_view(name));
    w.write("description", std::string_view(description));
    w.key("tags");
    w.begin_array();
    for (const auto& tag : tags) {
        w.value_string(tag);
    }
    w.end_array();
    w.write("note", std::string_view(note));

    w.key("size_semantics");
    size_semantics.serialize(w);
    w.key("resolution");
    resolution.serialize(w);
    w.key("genealogy");
    genealogy.serialize(w);
    w.key("lifecycle_route");
    serialize_lifecycle_route(lifecycle_route, w);
    w.key("document_boundaries");
    document_boundaries.serialize(w);
    w.write("document_boundaries_explicit", document_boundaries_explicit);

    w.key("canvases");
    w.begin_array();
    for (const auto& canvas : canvases) {
        canvas.serialize(w);
    }
    w.end_array();

    w.key("dependencies");
    w.begin_array();
    for (const auto& dependency : dependencies) {
        dependency.serialize(w);
    }
    w.end_array();

    w.key("archived_output_versions");
    w.begin_array();
    for (const auto& version : archived_output_versions) {
        version.serialize(w);
    }
    w.end_array();
    w.end_object();
    return {};
}

Result<DocumentRecoverySnapshot> DocumentRecoverySnapshot::deserialize(JsonReader& r) {
    DocumentRecoverySnapshot snapshot;
    bool has_document_boundaries_explicit = false;
    while (true) {
        auto tok = r.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error("DocumentRecoverySnapshot: expected key", "img.document");
        }

        std::string key(r.string_value());
        if (key == "size_semantics") {
            auto size_semantics = DocumentSizeSemantics::deserialize(r);
            if (!size_semantics.ok()) return size_semantics.error();
            snapshot.size_semantics = size_semantics.value();
            continue;
        }
        if (key == "resolution") {
            auto resolution = DocumentResolution::deserialize(r);
            if (!resolution.ok()) return resolution.error();
            snapshot.resolution = resolution.value();
            continue;
        }
        if (key == "genealogy") {
            auto genealogy = deserialize_genealogy_impl(r, false);
            if (!genealogy.ok()) return genealogy.error();
            snapshot.genealogy = genealogy.value();
            continue;
        }
        if (key == "lifecycle_route") {
            auto route = deserialize_lifecycle_route(r);
            if (!route.ok()) return route.error();
            snapshot.lifecycle_route = route.value();
            continue;
        }
        if (key == "document_boundaries") {
            auto boundaries = CanvasBoundaries::deserialize(r);
            if (!boundaries.ok()) return boundaries.error();
            snapshot.document_boundaries = boundaries.value();
            continue;
        }

        tok = r.next();
        if (key == "id") {
            auto parsed = parse_typed_id_or_nil<RecoverySnapshotId>(r.string_value());
            if (!parsed.ok()) return parsed.error();
            snapshot.id = parsed.value();
        } else if (key == "document_id") {
            auto parsed = parse_typed_id_or_nil<ImageDocumentId>(r.string_value());
            if (!parsed.ok()) return parsed.error();
            snapshot.document_id = parsed.value();
        } else if (key == "reason") {
            snapshot.reason = static_cast<RecoveryReason>(r.integer_value());
        } else if (key == "state") {
            snapshot.state = static_cast<RecoveryState>(r.integer_value());
        } else if (key == "created_at_us") {
            snapshot.created_at_us = r.integer_value();
        } else if (key == "revision") {
            snapshot.revision = static_cast<u64>(r.integer_value());
        } else if (key == "document_state") {
            snapshot.document_state = static_cast<DocumentState>(r.integer_value());
        } else if (key == "output_version_id") {
            auto parsed = parse_typed_id_or_nil<OutputVersionId>(r.string_value());
            if (!parsed.ok()) return parsed.error();
            snapshot.output_version_id = parsed.value();
        } else if (key == "source_version_id") {
            auto parsed = parse_typed_id_or_nil<SourceVersionId>(r.string_value());
            if (!parsed.ok()) return parsed.error();
            snapshot.source_version_id = parsed.value();
        } else if (key == "name") {
            snapshot.name = std::string(r.string_value());
        } else if (key == "description") {
            snapshot.description = std::string(r.string_value());
        } else if (key == "tags") {
            if (tok != Token::ArrayBegin) {
                return Status::parse_error(
                    "DocumentRecoverySnapshot.tags: expected array",
                    "img.document");
            }
            while (true) {
                tok = r.next();
                if (tok == Token::ArrayEnd) {
                    break;
                }
                if (tok != Token::String) {
                    return Status::parse_error(
                        "DocumentRecoverySnapshot.tags: expected string",
                        "img.document");
                }
                snapshot.tags.push_back(std::string(r.string_value()));
            }
        } else if (key == "note") {
            snapshot.note = std::string(r.string_value());
        } else if (key == "document_boundaries_explicit") {
            snapshot.document_boundaries_explicit = r.bool_value();
            has_document_boundaries_explicit = true;
        } else if (key == "canvases") {
            if (tok != Token::ArrayBegin) {
                return Status::parse_error("DocumentRecoverySnapshot.canvases: expected array", "img.document");
            }
            while (true) {
                tok = r.next();
                if (tok == Token::ArrayEnd) {
                    break;
                }
                if (tok != Token::ObjectBegin) {
                    return Status::parse_error("DocumentRecoverySnapshot.canvases: expected object", "img.document");
                }
                auto canvas = CanvasRegion::deserialize(r);
                if (!canvas.ok()) return canvas.error();
                snapshot.canvases.push_back(canvas.value());
            }
        } else if (key == "dependencies") {
            if (tok != Token::ArrayBegin) {
                return Status::parse_error("DocumentRecoverySnapshot.dependencies: expected array", "img.document");
            }
            while (true) {
                tok = r.next();
                if (tok == Token::ArrayEnd) {
                    break;
                }
                if (tok != Token::ObjectBegin) {
                    return Status::parse_error("DocumentRecoverySnapshot.dependencies: expected object", "img.document");
                }
                auto dependency = DocumentDependency::deserialize(r);
                if (!dependency.ok()) return dependency.error();
                snapshot.dependencies.push_back(dependency.value());
            }
        } else if (key == "archived_output_versions") {
            if (tok != Token::ArrayBegin) {
                return Status::parse_error(
                    "DocumentRecoverySnapshot.archived_output_versions: expected array",
                    "img.document");
            }
            while (true) {
                tok = r.next();
                if (tok == Token::ArrayEnd) {
                    break;
                }
                if (tok != Token::ObjectBegin) {
                    return Status::parse_error(
                        "DocumentRecoverySnapshot.archived_output_versions: expected object",
                        "img.document");
                }
                auto version = deserialize_version_descriptor_body_impl(r);
                if (!version.ok()) return version.error();
                snapshot.archived_output_versions.push_back(version.value());
            }
        } else {
            r.skip_value();
        }
    }

    if (snapshot.id.is_nil()) {
        snapshot.id = RecoverySnapshotId::generate();
    }
    snapshot.name = trim_copy(snapshot.name);
    snapshot.description = normalize_text(snapshot.description);
    normalize_tags(snapshot.tags);
    if (!snapshot.size_semantics.is_valid()) {
        return Status::invalid_argument("DocumentRecoverySnapshot size semantics is invalid",
                                        "img.document");
    }
    if (!snapshot.resolution.is_valid()) {
        return Status::invalid_argument("DocumentRecoverySnapshot resolution is invalid", "img.document");
    }
    auto normalize_status = normalize_document_boundaries_with_provenance(
        snapshot.document_boundaries,
        snapshot.document_boundaries_explicit,
        has_document_boundaries_explicit,
        snapshot.canvases);
    if (!normalize_status.ok()) {
        return normalize_status.error().with_context(
            "DocumentRecoverySnapshot.document_boundaries");
    }
    return snapshot;
}

Result<std::shared_ptr<ImageDocument>> ImageDocument::create(const ImageDocumentCreateInfo& info) {
    if (trim_copy(info.name).empty()) {
        return Status::invalid_argument("ImageDocument name cannot be empty", "img.document");
    }
    if (!info.size_semantics.is_valid()) {
        return Status::invalid_argument("ImageDocument size semantics is invalid", "img.document");
    }
    if (!info.resolution.is_valid()) {
        return Status::invalid_argument("ImageDocument resolution is invalid", "img.document");
    }

    auto document = std::shared_ptr<ImageDocument>(new ImageDocument());
    document->id_ = ImageDocumentId::generate();
    document->project_id_ = info.project_id;
    document->name_ = trim_copy(info.name);
    document->description_ = normalize_text(info.description);
    document->state_ = DocumentState::Draft;
    document->size_semantics_ = info.size_semantics;
    document->resolution_ = info.resolution;
    document->created_at_us_ = now_us();
    document->modified_at_us_ = document->created_at_us_;
    document->revision_ = 1;
    document->genealogy_.source_asset_id = info.source_asset_id;
    document->genealogy_.source_frame_id = info.source_frame_id;
    document->genealogy_.source_version_id = info.source_version_id;
    document->genealogy_.parent_document_id = info.parent_document_id;
    document->genealogy_.ancestor_document_ids = info.ancestor_document_ids;
    document->genealogy_.output_version_id = info.output_version_id;
    document->genealogy_.source_path = info.source_path;
    document->genealogy_.source_label = info.source_label;
    document->genealogy_.source_version_label = info.source_version_label;
    document->genealogy_.output_label = info.output_label;
    document->genealogy_.source_version = info.source_version;
    document->genealogy_.output_version = info.output_version;
    normalize_genealogy(document->genealogy_, document->id_);
    if (document->genealogy_.source_version.version_id.is_nil() &&
        !document->genealogy_.source_version_id.is_nil()) {
        document->genealogy_.source_version = make_version_descriptor(
            document->genealogy_.source_version_id.raw(),
            document->genealogy_.source_version.label.empty()
                ? document->genealogy_.source_version_label
                : document->genealogy_.source_version.label,
            document->created_at_us_,
            false);
    }
    if (document->genealogy_.output_version.version_id.is_nil()) {
        const StableId existing_output_id = document->genealogy_.output_version_id.is_nil()
            ? StableId{}
            : document->genealogy_.output_version_id.raw();
        document->genealogy_.output_version = make_version_descriptor(
            existing_output_id,
            document->genealogy_.output_version.label.empty()
                ? (document->genealogy_.output_label.empty() ? document->name_
                                                             : document->genealogy_.output_label)
                : document->genealogy_.output_version.label,
            document->created_at_us_,
            false);
    }
    document->genealogy_.output_version_id =
        OutputVersionId(document->genealogy_.output_version.version_id);
    if (document->genealogy_.output_label.empty()) {
        document->genealogy_.output_label = document->genealogy_.output_version.label;
    }
    document->lifecycle_route_ = info.lifecycle_route;
    normalize_lifecycle_route(document->lifecycle_route_, document->project_id_);
    document->canvases_ = info.canvases;
    for (size_t i = 0; i < document->canvases_.size(); ++i) {
        HOLA_TRY(normalize_canvas_region(document->canvases_[i], i));
    }
    sort_canvases(document->canvases_);
    if (info.document_boundaries.has_value()) {
        document->document_boundaries_ = *info.document_boundaries;
        document->document_boundaries_explicit_ = true;
        HOLA_TRY(document->document_boundaries_.validate_and_normalize());
    } else {
        auto derived_boundaries = derive_document_boundaries(document->canvases_);
        if (!derived_boundaries.ok()) {
            return derived_boundaries.error().with_context("ImageDocument.document_boundaries");
        }
        document->document_boundaries_ = derived_boundaries.value();
        document->document_boundaries_explicit_ = false;
    }
    document->dependencies_ = info.dependencies;
    for (auto& dependency : document->dependencies_) {
        HOLA_TRY(normalize_dependency(dependency));
    }
    document->tags_ = info.tags;
    normalize_tags(document->tags_);
    document->append_journal("create", "image document created", DocumentState::Draft, DocumentState::Draft);

    auto validation = document->validate_invariants();
    if (!validation.ok()) {
        return validation.error();
    }
    for (auto& snapshot : document->recovery_snapshots_) {
        normalize_genealogy(snapshot.genealogy, document->id_);
    }
    return document;
}

Result<std::shared_ptr<ImageDocument>> ImageDocument::deserialize(JsonReader& r) {
    auto document = std::shared_ptr<ImageDocument>(new ImageDocument());
    bool has_document_boundaries_explicit = false;
    while (true) {
        auto tok = r.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error("ImageDocument: expected key", "img.document");
        }

        std::string key(r.string_value());
        if (key == "size_semantics") {
            auto size_semantics = DocumentSizeSemantics::deserialize(r);
            if (!size_semantics.ok()) return size_semantics.error();
            document->size_semantics_ = size_semantics.value();
            continue;
        }
        if (key == "resolution") {
            auto resolution = DocumentResolution::deserialize(r);
            if (!resolution.ok()) return resolution.error();
            document->resolution_ = resolution.value();
            continue;
        }
        if (key == "genealogy") {
            auto genealogy = DocumentGenealogy::deserialize(r);
            if (!genealogy.ok()) return genealogy.error();
            document->genealogy_ = genealogy.value();
            continue;
        }
        if (key == "lifecycle_route") {
            auto route = deserialize_lifecycle_route(r);
            if (!route.ok()) return route.error();
            document->lifecycle_route_ = route.value();
            continue;
        }
        if (key == "document_boundaries") {
            auto boundaries = CanvasBoundaries::deserialize(r);
            if (!boundaries.ok()) return boundaries.error();
            document->document_boundaries_ = boundaries.value();
            continue;
        }

        tok = r.next();
        if (key == "id") {
            auto parsed = parse_typed_id_or_nil<ImageDocumentId>(r.string_value());
            if (!parsed.ok()) return parsed.error();
            document->id_ = parsed.value();
        } else if (key == "project_id") {
            auto parsed = parse_typed_id_or_nil<ProjectId>(r.string_value());
            if (!parsed.ok()) return parsed.error();
            document->project_id_ = parsed.value();
        } else if (key == "name") {
            document->name_ = std::string(r.string_value());
        } else if (key == "description") {
            document->description_ = std::string(r.string_value());
        } else if (key == "state") {
            document->state_ = static_cast<DocumentState>(r.integer_value());
        } else if (key == "tags") {
            if (tok != Token::ArrayBegin) {
                return Status::parse_error("ImageDocument.tags: expected array", "img.document");
            }
            while (true) {
                tok = r.next();
                if (tok == Token::ArrayEnd) {
                    break;
                }
                if (tok != Token::String) {
                    return Status::parse_error("ImageDocument.tags: expected string", "img.document");
                }
                document->tags_.push_back(std::string(r.string_value()));
            }
        } else if (key == "canvases") {
            if (tok != Token::ArrayBegin) {
                return Status::parse_error("ImageDocument.canvases: expected array", "img.document");
            }
            while (true) {
                tok = r.next();
                if (tok == Token::ArrayEnd) {
                    break;
                }
                if (tok != Token::ObjectBegin) {
                    return Status::parse_error("ImageDocument.canvases: expected object", "img.document");
                }
                auto canvas = CanvasRegion::deserialize(r);
                if (!canvas.ok()) return canvas.error();
                document->canvases_.push_back(canvas.value());
            }
        } else if (key == "dependencies") {
            if (tok != Token::ArrayBegin) {
                return Status::parse_error("ImageDocument.dependencies: expected array", "img.document");
            }
            while (true) {
                tok = r.next();
                if (tok == Token::ArrayEnd) {
                    break;
                }
                if (tok != Token::ObjectBegin) {
                    return Status::parse_error("ImageDocument.dependencies: expected object", "img.document");
                }
                auto dependency = DocumentDependency::deserialize(r);
                if (!dependency.ok()) return dependency.error();
                document->dependencies_.push_back(dependency.value());
            }
        } else if (key == "journal") {
            if (tok != Token::ArrayBegin) {
                return Status::parse_error("ImageDocument.journal: expected array", "img.document");
            }
            while (true) {
                tok = r.next();
                if (tok == Token::ArrayEnd) {
                    break;
                }
                if (tok != Token::ObjectBegin) {
                    return Status::parse_error("ImageDocument.journal: expected object", "img.document");
                }
                auto entry = DocumentJournalEntry::deserialize(r);
                if (!entry.ok()) return entry.error();
                document->journal_.push_back(entry.value());
            }
        } else if (key == "recovery_snapshots") {
            if (tok != Token::ArrayBegin) {
                return Status::parse_error("ImageDocument.recovery_snapshots: expected array", "img.document");
            }
            while (true) {
                tok = r.next();
                if (tok == Token::ArrayEnd) {
                    break;
                }
                if (tok != Token::ObjectBegin) {
                    return Status::parse_error("ImageDocument.recovery_snapshots: expected object", "img.document");
                }
                auto snapshot = DocumentRecoverySnapshot::deserialize(r);
                if (!snapshot.ok()) return snapshot.error();
                document->recovery_snapshots_.push_back(snapshot.value());
            }
        } else if (key == "archived_output_versions") {
            if (tok != Token::ArrayBegin) {
                return Status::parse_error(
                    "ImageDocument.archived_output_versions: expected array",
                    "img.document");
            }
            while (true) {
                tok = r.next();
                if (tok == Token::ArrayEnd) {
                    break;
                }
                if (tok != Token::ObjectBegin) {
                    return Status::parse_error(
                        "ImageDocument.archived_output_versions: expected object",
                        "img.document");
                }
                auto version = deserialize_version_descriptor_body_impl(r);
                if (!version.ok()) return version.error();
                document->archived_output_versions_.push_back(version.value());
            }
        } else if (key == "created_at_us") {
            document->created_at_us_ = r.integer_value();
        } else if (key == "modified_at_us") {
            document->modified_at_us_ = r.integer_value();
        } else if (key == "revision") {
            document->revision_ = static_cast<u64>(r.integer_value());
        } else if (key == "document_boundaries_explicit") {
            document->document_boundaries_explicit_ = r.bool_value();
            has_document_boundaries_explicit = true;
        } else {
            r.skip_value();
        }
    }

    if (document->id_.is_nil()) {
        document->id_ = ImageDocumentId::generate();
    }
    if (document->created_at_us_ == 0) {
        document->created_at_us_ = now_us();
    }
    if (document->modified_at_us_ == 0) {
        document->modified_at_us_ = document->created_at_us_;
    }
    if (document->revision_ == 0) {
        document->revision_ = 1;
    }
    normalize_genealogy(document->genealogy_, document->id_);
    if (document->genealogy_.source_version.version_id.is_nil() &&
        !document->genealogy_.source_version_id.is_nil()) {
        document->genealogy_.source_version = make_version_descriptor(
            document->genealogy_.source_version_id.raw(),
            document->genealogy_.source_version.label.empty()
                ? document->genealogy_.source_version_label
                : document->genealogy_.source_version.label,
            document->created_at_us_,
            false);
    }
    if (document->genealogy_.output_version.version_id.is_nil()) {
        const StableId existing_output_id = document->genealogy_.output_version_id.is_nil()
            ? StableId{}
            : document->genealogy_.output_version_id.raw();
        document->genealogy_.output_version = make_version_descriptor(
            existing_output_id,
            document->genealogy_.output_version.label.empty()
                ? (document->genealogy_.output_label.empty() ? document->name_
                                                             : document->genealogy_.output_label)
                : document->genealogy_.output_version.label,
            document->modified_at_us_,
            document->state_ == DocumentState::Locked ||
                document->state_ == DocumentState::Archived);
    }
    document->genealogy_.output_version_id =
        OutputVersionId(document->genealogy_.output_version.version_id);
    if (document->genealogy_.output_label.empty()) {
        document->genealogy_.output_label = document->genealogy_.output_version.label;
    }
    normalize_lifecycle_route(document->lifecycle_route_, document->project_id_);
    normalize_tags(document->tags_);
    for (size_t i = 0; i < document->canvases_.size(); ++i) {
        HOLA_TRY(normalize_canvas_region(document->canvases_[i], i));
    }
    for (auto& dependency : document->dependencies_) {
        HOLA_TRY(normalize_dependency(dependency));
    }
    for (auto& version : document->archived_output_versions_) {
        normalize_version_descriptor(version, document->genealogy_.output_label);
    }
    for (auto& entry : document->journal_) {
        if (entry.revision == 0) {
            entry.revision = document->revision_;
        }
    }
    for (auto& snapshot : document->recovery_snapshots_) {
        if (snapshot.revision == 0) {
            snapshot.revision = document->revision_;
        }
        normalize_lifecycle_route(snapshot.lifecycle_route, document->project_id_);
    }
    sort_canvases(document->canvases_);
    auto normalize_status = normalize_document_boundaries_with_provenance(
        document->document_boundaries_,
        document->document_boundaries_explicit_,
        has_document_boundaries_explicit,
        document->canvases_);
    if (!normalize_status.ok()) {
        return normalize_status.error().with_context(
            "ImageDocument.document_boundaries");
    }

    auto validation = document->validate_invariants();
    if (!validation.ok()) {
        return validation.error();
    }
    return document;
}

Result<void> ImageDocument::rename(std::string name) {
    HOLA_TRY(require_editable(state_));
    auto clean = trim_copy(name);
    if (clean.empty()) {
        return Status::invalid_argument("ImageDocument name cannot be empty", "img.document");
    }
    if (clean == name_) {
        return {};
    }
    name_ = std::move(clean);
    touch(false);
    append_journal("rename", "document renamed", state_, state_);
    return {};
}

Result<void> ImageDocument::set_description(std::string description) {
    HOLA_TRY(require_editable(state_));
    description = normalize_text(description);
    if (description == description_) {
        return {};
    }
    description_ = std::move(description);
    touch(false);
    append_journal("describe", "document description updated", state_, state_);
    return {};
}

Result<void> ImageDocument::set_tags(std::vector<std::string> tags) {
    HOLA_TRY(require_editable(state_));
    normalize_tags(tags);
    if (tags == tags_) {
        return {};
    }
    tags_ = std::move(tags);
    touch(false);
    append_journal("tag", "document tags updated", state_, state_);
    return {};
}

Result<void> ImageDocument::add_tag(std::string tag) {
    HOLA_TRY(require_editable(state_));
    auto clean = normalize_tag(tag);
    if (clean.empty()) {
        return Status::invalid_argument("Tag cannot be empty", "img.document");
    }
    if (contains_value(tags_, clean)) {
        return {};
    }
    tags_.push_back(std::move(clean));
    touch(false);
    append_journal("tag_add", "document tag added", state_, state_);
    return {};
}

Result<void> ImageDocument::remove_tag(std::string_view tag) {
    HOLA_TRY(require_editable(state_));
    auto clean = normalize_tag(tag);
    auto it = std::find(tags_.begin(), tags_.end(), clean);
    if (it == tags_.end()) {
        return Status::not_found("Tag not found", "img.document");
    }
    tags_.erase(it);
    touch(false);
    append_journal("tag_remove", "document tag removed", state_, state_);
    return {};
}

Result<void> ImageDocument::set_document_boundaries(const CanvasBoundaries& boundaries) {
    HOLA_TRY(require_editable(state_));
    auto normalized = boundaries;
    HOLA_TRY(normalized.validate_and_normalize());
    if (canvas_boundaries_equal(normalized, document_boundaries_) &&
        boundary_provenance_equal(normalized.provenance, document_boundaries_.provenance) &&
        document_boundaries_explicit_) {
        return {};
    }

    const auto old_boundaries = document_boundaries_;
    const auto old_document_boundaries_explicit = document_boundaries_explicit_;
    document_boundaries_ = normalized;
    document_boundaries_explicit_ = true;
    auto validation = validate_invariants();
    if (!validation.ok()) {
        document_boundaries_ = old_boundaries;
        document_boundaries_explicit_ = old_document_boundaries_explicit;
        return validation.error();
    }
    touch(true);
    append_journal("document_boundaries",
                   "document root boundaries updated",
                   state_,
                   state_);
    return {};
}

Result<void> ImageDocument::derive_document_boundaries_from_canvases() {
    HOLA_TRY(require_editable(state_));

    auto derived_boundaries = derive_document_boundaries(canvases_);
    if (!derived_boundaries.ok()) {
        return derived_boundaries.error();
    }

    if (!document_boundaries_explicit_ &&
        canvas_boundaries_equal(derived_boundaries.value(), document_boundaries_) &&
        boundary_provenance_equal(derived_boundaries.value().provenance,
                                  document_boundaries_.provenance)) {
        return {};
    }

    const auto old_boundaries = document_boundaries_;
    const auto old_document_boundaries_explicit = document_boundaries_explicit_;
    document_boundaries_ = derived_boundaries.value();
    document_boundaries_explicit_ = false;
    auto validation = validate_invariants();
    if (!validation.ok()) {
        document_boundaries_ = old_boundaries;
        document_boundaries_explicit_ = old_document_boundaries_explicit;
        return validation.error();
    }
    touch(true);
    append_journal("document_boundaries_derive",
                   "document root boundaries derived from canvas regions",
                   state_,
                   state_);
    return {};
}

Result<void> ImageDocument::set_size_semantics(const DocumentSizeSemantics& size_semantics) {
    HOLA_TRY(require_editable(state_));
    if (!size_semantics.is_valid()) {
        return Status::invalid_argument("DocumentSizeSemantics is invalid", "img.document");
    }
    if (same_size_semantics(size_semantics, size_semantics_)) {
        return {};
    }

    const auto old_size_semantics = size_semantics_;
    size_semantics_ = size_semantics;
    auto validation = validate_invariants();
    if (!validation.ok()) {
        size_semantics_ = old_size_semantics;
        return validation.error();
    }
    touch(false);
    append_journal("size_semantics", "document size semantics updated", state_, state_);
    return {};
}

Result<void> ImageDocument::set_resolution(const DocumentResolution& resolution) {
    HOLA_TRY(require_editable(state_));
    if (!resolution.is_valid()) {
        return Status::invalid_argument("DocumentResolution is invalid", "img.document");
    }
    const auto old_resolution = resolution_;
    resolution_ = resolution;
    auto validation = validate_invariants();
    if (!validation.ok()) {
        resolution_ = old_resolution;
        return validation.error();
    }
    touch(true);
    append_journal("resolution", "document resolution updated", state_, state_);
    return {};
}

Result<void> ImageDocument::set_genealogy(DocumentGenealogy genealogy) {
    HOLA_TRY(require_editable(state_));
    normalize_genealogy(genealogy, id_);
    if (genealogy.source_version.version_id.is_nil() &&
        !genealogy.source_version_id.is_nil()) {
        genealogy.source_version = make_version_descriptor(
            genealogy.source_version_id.raw(),
            genealogy.source_version.label.empty()
                ? genealogy.source_version_label
                : genealogy.source_version.label,
            modified_at_us_,
            false);
    }
    if (genealogy.output_version.version_id.is_nil()) {
        const StableId existing_output_id = genealogy.output_version_id.is_nil()
            ? StableId{}
            : genealogy.output_version_id.raw();
        genealogy.output_version = make_version_descriptor(
            existing_output_id,
            genealogy.output_version.label.empty()
                ? (genealogy.output_label.empty() ? name_ : genealogy.output_label)
                : genealogy.output_version.label,
            modified_at_us_,
            state_ == DocumentState::Locked || state_ == DocumentState::Archived);
    }
    genealogy.output_version_id = OutputVersionId(genealogy.output_version.version_id);
    const auto old_genealogy = genealogy_;
    genealogy_ = std::move(genealogy);
    auto validation = validate_invariants();
    if (!validation.ok()) {
        genealogy_ = old_genealogy;
        return validation.error();
    }
    touch(true);
    append_journal("genealogy", "document genealogy updated", state_, state_);
    return {};
}

Result<DocumentVersionDescriptor> ImageDocument::fork_output_version(std::string label,
                                                                     std::string actor,
                                                                     std::string reason) {
    HOLA_TRY(require_editable(state_));
    if (!genealogy_.output_version.is_valid() ||
        genealogy_.output_version.version_id.is_nil()) {
        return Status::failed_precondition(
            "Document must have a current output version before it can be forked",
            "img.document");
    }

    const auto old_genealogy = genealogy_;
    const auto old_archived_output_versions = archived_output_versions_;
    const std::string normalized_label = normalize_text(label);
    const std::string next_label = normalized_label.empty()
        ? (genealogy_.output_label.empty() ? name_ : genealogy_.output_label)
        : normalized_label;

    merge_archived_output_version(archived_output_versions_, genealogy_.output_version);
    genealogy_.output_version = fork_version_descriptor(genealogy_.output_version,
                                                        next_label,
                                                        now_us(),
                                                        false);
    normalize_version_descriptor(genealogy_.output_version, next_label);
    genealogy_.output_version.locked = false;
    genealogy_.output_version_id = OutputVersionId(genealogy_.output_version.version_id);
    genealogy_.output_label = genealogy_.output_version.label;

    auto validation = validate_invariants();
    if (!validation.ok()) {
        genealogy_ = old_genealogy;
        archived_output_versions_ = old_archived_output_versions;
        return validation.error();
    }

    touch(false);

    std::string message = normalize_text(reason);
    if (message.empty()) {
        message = "forked output version " +
            old_genealogy.output_version.version_id.to_string() +
            " -> " + genealogy_.output_version.version_id.to_string();
    }
    append_journal("output_version_fork",
                   std::move(message),
                   state_,
                   state_,
                   std::move(actor));
    return genealogy_.output_version;
}

Result<DocumentVersionDescriptor> ImageDocument::promote_archived_output_version(
    OutputVersionId id,
    std::string actor,
    std::string reason) {
    HOLA_TRY(require_editable(state_));
    if (id.is_nil()) {
        return Status::invalid_argument("Output version id cannot be nil", "img.document");
    }
    if (genealogy_.output_version_id == id) {
        return genealogy_.output_version;
    }

    auto it = std::find_if(
        archived_output_versions_.begin(),
        archived_output_versions_.end(),
        [&](const DocumentVersionDescriptor& version) {
            return version.version_id == id.raw();
        });
    if (it == archived_output_versions_.end()) {
        return Status::not_found("Archived output version was not found",
                                 "img.document");
    }

    const auto old_genealogy = genealogy_;
    const auto old_archived_output_versions = archived_output_versions_;
    auto promoted_version = *it;
    archived_output_versions_.erase(it);
    merge_archived_output_version(archived_output_versions_, old_genealogy.output_version);

    normalize_version_descriptor(promoted_version,
                                 promoted_version.label.empty()
                                     ? (genealogy_.output_label.empty()
                                            ? name_
                                            : genealogy_.output_label)
                                     : promoted_version.label);
    promoted_version.locked = false;
    genealogy_.output_version = promoted_version;
    genealogy_.output_version_id = OutputVersionId(promoted_version.version_id);
    genealogy_.output_label = genealogy_.output_version.label;

    auto validation = validate_invariants();
    if (!validation.ok()) {
        genealogy_ = old_genealogy;
        archived_output_versions_ = old_archived_output_versions;
        return validation.error();
    }

    touch(false);

    std::string message = normalize_text(reason);
    if (message.empty()) {
        message = "promoted archived output version " +
            id.to_string() +
            " as current";
    }
    append_journal("output_version_promote",
                   std::move(message),
                   state_,
                   state_,
                   std::move(actor));
    return genealogy_.output_version;
}

Result<void> ImageDocument::set_lifecycle_route(node::ObjectLifecycleRoute route) {
    HOLA_TRY(require_editable(state_));
    normalize_lifecycle_route(route, project_id_);
    HOLA_TRY(route.validate());
    if (same_route(route, lifecycle_route_)) {
        return {};
    }

    const auto old_route = lifecycle_route_;
    lifecycle_route_ = std::move(route);
    auto validation = validate_invariants();
    if (!validation.ok()) {
        lifecycle_route_ = old_route;
        return validation.error();
    }
    touch(false);
    append_journal("lifecycle", "document lifecycle route updated", state_, state_);
    return {};
}

Result<void> ImageDocument::set_canvas_regions(std::vector<CanvasRegion> canvases) {
    HOLA_TRY(require_editable(state_));

    for (size_t i = 0; i < canvases.size(); ++i) {
        HOLA_TRY(normalize_canvas_region(canvases[i], i));
    }

    sort_canvases(canvases);
    HOLA_TRY(require_locked_canvases_preserved(canvases_, canvases));
    const auto old_canvases = canvases_;
    const auto old_document_boundaries = document_boundaries_;
    canvases_ = std::move(canvases);
    auto refresh_status = refresh_document_boundaries_from_canvases_if_derived();
    if (!refresh_status.ok()) {
        canvases_ = old_canvases;
        document_boundaries_ = old_document_boundaries;
        return refresh_status.error();
    }
    auto validation = validate_invariants();
    if (!validation.ok()) {
        canvases_ = old_canvases;
        document_boundaries_ = old_document_boundaries;
        return validation.error();
    }
    touch(true);
    append_journal("canvas_set", "document canvas regions replaced", state_, state_);
    return {};
}

Result<void> ImageDocument::upsert_canvas(CanvasRegion canvas) {
    HOLA_TRY(require_editable(state_));

    HOLA_TRY(normalize_canvas_region(canvas, canvases_.size()));
    const auto old_canvases = canvases_;
    const auto old_document_boundaries = document_boundaries_;

    auto it = std::find_if(canvases_.begin(), canvases_.end(),
                           [&](const CanvasRegion& existing) {
                               return existing.id == canvas.id;
                           });
    if (it == canvases_.end()) {
        canvases_.push_back(std::move(canvas));
    } else {
        HOLA_TRY(require_locked_canvas_preserved(*it, &canvas));
        *it = std::move(canvas);
    }

    sort_canvases(canvases_);
    auto refresh_status = refresh_document_boundaries_from_canvases_if_derived();
    if (!refresh_status.ok()) {
        canvases_ = old_canvases;
        document_boundaries_ = old_document_boundaries;
        return refresh_status.error();
    }
    auto validation = validate_invariants();
    if (!validation.ok()) {
        canvases_ = old_canvases;
        document_boundaries_ = old_document_boundaries;
        return validation.error();
    }
    touch(true);
    append_journal("canvas_upsert", "canvas region updated", state_, state_);
    return {};
}

Result<void> ImageDocument::remove_canvas(CanvasRegionId id) {
    HOLA_TRY(require_editable(state_));
    const auto old_canvases = canvases_;
    const auto old_document_boundaries = document_boundaries_;
    auto it = std::find_if(canvases_.begin(), canvases_.end(),
                           [&](const CanvasRegion& canvas) {
                               return canvas.id == id;
                           });
    if (it == canvases_.end()) {
        return Status::not_found("Canvas region not found", "img.document");
    }
    HOLA_TRY(require_locked_canvas_preserved(*it, nullptr));
    canvases_.erase(it);
    auto refresh_status = refresh_document_boundaries_from_canvases_if_derived();
    if (!refresh_status.ok()) {
        canvases_ = old_canvases;
        document_boundaries_ = old_document_boundaries;
        return refresh_status.error();
    }
    auto validation = validate_invariants();
    if (!validation.ok()) {
        canvases_ = old_canvases;
        document_boundaries_ = old_document_boundaries;
        return validation.error();
    }
    touch(true);
    append_journal("canvas_remove", "canvas region removed", state_, state_);
    return {};
}

const CanvasRegion* ImageDocument::find_canvas(CanvasRegionId id) const {
    auto it = std::find_if(canvases_.begin(), canvases_.end(),
                           [&](const CanvasRegion& canvas) {
                               return canvas.id == id;
                           });
    return it == canvases_.end() ? nullptr : &(*it);
}

Result<void> ImageDocument::add_dependency(DocumentDependency dependency) {
    HOLA_TRY(require_editable(state_));
    HOLA_TRY(normalize_dependency(dependency));
    const auto old_dependencies = dependencies_;

    auto it = std::find_if(dependencies_.begin(), dependencies_.end(),
                           [&](const DocumentDependency& existing) {
                               return existing.kind == dependency.kind &&
                                      existing.object_id == dependency.object_id &&
                                      existing.role == dependency.role &&
                                      existing.locator == dependency.locator;
                           });
    if (it == dependencies_.end()) {
        dependencies_.push_back(std::move(dependency));
    } else {
        *it = std::move(dependency);
    }

    auto validation = validate_invariants();
    if (!validation.ok()) {
        dependencies_ = old_dependencies;
        return validation.error();
    }
    touch(true);
    append_journal("dependency_upsert", "document dependency updated", state_, state_);
    return {};
}

Result<void> ImageDocument::remove_dependency(const StableId& object_id, DependencyKind kind) {
    HOLA_TRY(require_editable(state_));
    const auto old_dependencies = dependencies_;
    auto it = std::find_if(dependencies_.begin(), dependencies_.end(),
                           [&](const DocumentDependency& dependency) {
                               return dependency.kind == kind && dependency.object_id == object_id;
                           });
    if (it == dependencies_.end()) {
        return Status::not_found("Document dependency not found", "img.document");
    }
    dependencies_.erase(it);
    auto validation = validate_invariants();
    if (!validation.ok()) {
        dependencies_ = old_dependencies;
        return validation.error();
    }
    touch(true);
    append_journal("dependency_remove", "document dependency removed", state_, state_);
    return {};
}

Result<void> ImageDocument::remove_dependency(std::string_view locator, DependencyKind kind) {
    HOLA_TRY(require_editable(state_));
    const auto normalized_locator = normalize_text(locator);
    if (normalized_locator.empty()) {
        return Status::invalid_argument("Dependency locator cannot be empty", "img.document");
    }

    const auto old_dependencies = dependencies_;
    auto it = std::find_if(dependencies_.begin(), dependencies_.end(),
                           [&](const DocumentDependency& dependency) {
                               return dependency.kind == kind &&
                                      dependency.locator == normalized_locator;
                           });
    if (it == dependencies_.end()) {
        return Status::not_found("Document dependency not found", "img.document");
    }
    dependencies_.erase(it);
    auto validation = validate_invariants();
    if (!validation.ok()) {
        dependencies_ = old_dependencies;
        return validation.error();
    }
    touch(true);
    append_journal("dependency_remove", "document dependency removed", state_, state_);
    return {};
}

bool ImageDocument::depends_on(const StableId& object_id) const {
    if (object_id.is_nil()) {
        return false;
    }
    if (genealogy_.source_asset_id == object_id) {
        return true;
    }
    for (const auto& canvas : canvases_) {
        if (canvas.source_asset_id == object_id) {
            return true;
        }
        if (contains_value(canvas.dependency_ids, object_id)) {
            return true;
        }
    }
    for (const auto& dependency : dependencies_) {
        if (dependency.object_id == object_id) {
            return true;
        }
    }
    return false;
}

Result<void> ImageDocument::transition_state(DocumentState target,
                                             std::string actor,
                                             std::string reason) {
    if (target == state_) {
        return {};
    }
    if (!is_allowed_transition(state_, target)) {
        return Status::failed_precondition(
            "Invalid document state transition from " +
            std::string(document_state_name(state_)) + " to " +
            std::string(document_state_name(target)),
            "img.document");
    }

    if (target == DocumentState::Approved || target == DocumentState::Locked) {
        const auto dependency_records = dependency_health(nullptr);
        const auto active_canvas_count = std::count_if(
            canvases_.begin(),
            canvases_.end(),
            [](const CanvasRegion& canvas) { return canvas.enabled; });
        if (active_canvas_count == 0) {
            return Status::failed_precondition(
                "Governed document must contain at least one enabled canvas region",
                "img.document");
        }
        if (document_boundaries_.export_region.is_empty()) {
            return Status::failed_precondition(
                "Governed document must expose a non-empty document export boundary",
                "img.document");
        }
        for (const auto& record : dependency_records) {
            if (record.state == DependencyState::MissingRequired) {
                return Status::failed_precondition(
                    "Governed document contains unresolved required dependency",
                    "img.document");
            }
            if (record.role == "canvas_reference" &&
                record.state == DependencyState::MissingRequired) {
                return Status::failed_precondition(
                    "Governed document contains dangling canvas dependency references",
                    "img.document");
            }
        }
    }

    HOLA_TRY(create_recovery_snapshot(
        RecoveryReason::BeforeStateChange,
        "pre-state transition: " + std::string(document_state_name(state_)) +
            " -> " + std::string(document_state_name(target))));

    auto from_state = state_;
    const bool fork_output_version =
        (from_state == DocumentState::Locked ||
         from_state == DocumentState::Archived) &&
        is_editable_state(target);
    if (fork_output_version &&
        genealogy_.output_version.is_valid() &&
        !genealogy_.output_version.version_id.is_nil()) {
        // Governed reopen preserves the frozen deliverable and forks a writable successor.
        genealogy_.output_version.locked = true;
    }

    state_ = target;
    touch(fork_output_version);
    genealogy_.output_version.locked =
        state_ == DocumentState::Locked || state_ == DocumentState::Archived;

    std::string message = reason.empty()
        ? ("state changed to " + std::string(document_state_name(target)))
        : reason;
    append_journal("state", std::move(message), from_state, target, std::move(actor));
    return {};
}

Result<DocumentRecoverySnapshot> ImageDocument::create_recovery_snapshot(RecoveryReason reason,
                                                                         std::string note) {
    if (state_ == DocumentState::Invalidated) {
        return Status::failed_precondition(
            "Invalidated document cannot create recovery snapshots",
            "img.document");
    }

    DocumentRecoverySnapshot snapshot;
    snapshot.id = RecoverySnapshotId::generate();
    snapshot.document_id = id_;
    snapshot.reason = reason;
    snapshot.state = RecoveryState::Captured;
    snapshot.created_at_us = now_us();
    snapshot.revision = revision_;
    snapshot.document_state = state_;
    snapshot.output_version_id = genealogy_.output_version_id;
    snapshot.source_version_id = genealogy_.source_version_id;
    snapshot.name = name_;
    snapshot.description = description_;
    snapshot.tags = tags_;
    snapshot.note = std::move(note);
    snapshot.size_semantics = size_semantics_;
    snapshot.resolution = resolution_;
    snapshot.genealogy = genealogy_;
    snapshot.lifecycle_route = lifecycle_route_;
    snapshot.document_boundaries = document_boundaries_;
    snapshot.document_boundaries_explicit = document_boundaries_explicit_;
    snapshot.canvases = canvases_;
    snapshot.dependencies = dependencies_;
    snapshot.archived_output_versions = archived_output_versions_;
    recovery_snapshots_.push_back(snapshot);
    touch(false);

    std::string message = "recovery snapshot captured: " +
        std::string(recovery_reason_name(reason));
    if (!snapshot.note.empty()) {
        message += " (" + snapshot.note + ")";
    }
    append_journal("snapshot",
                   std::move(message),
                   state_,
                   state_);
    return snapshot;
}

Result<void> ImageDocument::set_recovery_snapshot_state(const RecoverySnapshotId& id,
                                                        RecoveryState target_state,
                                                        std::string actor,
                                                        std::string note) {
    if (id.is_nil()) {
        return Status::invalid_argument("Recovery snapshot id cannot be nil", "img.document");
    }
    if (!is_recovery_snapshot_state_mutable(target_state)) {
        return Status::invalid_argument(
            "Recovery snapshot state can only be marked discarded or corrupted",
            "img.document");
    }

    auto it = std::find_if(recovery_snapshots_.begin(), recovery_snapshots_.end(),
                           [&](const DocumentRecoverySnapshot& snapshot) {
                               return snapshot.id == id;
                           });
    if (it == recovery_snapshots_.end()) {
        return Status::not_found("Recovery snapshot not found", "img.document");
    }
    if (it->state == target_state) {
        return {};
    }
    if (it->state == RecoveryState::Restored &&
        target_state == RecoveryState::Discarded) {
        return Status::failed_precondition(
            "Restored recovery snapshot cannot be discarded",
            "img.document");
    }

    const auto clean_note = normalize_text(note);
    it->state = target_state;
    if (!clean_note.empty()) {
        if (!it->note.empty()) {
            it->note += "\n";
        }
        it->note += std::string(recovery_state_name(target_state)) + ": " + clean_note;
    }

    touch(false);

    std::string message = "recovery snapshot ";
    message += id.to_string();
    message += " marked ";
    message += recovery_state_name(target_state);
    if (!clean_note.empty()) {
        message += ": ";
        message += clean_note;
    }
    append_journal("snapshot_state",
                   std::move(message),
                   state_,
                   state_,
                   std::move(actor));
    return {};
}

Result<void> ImageDocument::restore_recovery_snapshot(const RecoverySnapshotId& id,
                                                      std::string actor) {
    auto it = std::find_if(recovery_snapshots_.begin(), recovery_snapshots_.end(),
                           [&](const DocumentRecoverySnapshot& snapshot) {
                               return snapshot.id == id;
                           });
    if (it == recovery_snapshots_.end()) {
        return Status::not_found("Recovery snapshot not found", "img.document");
    }
    HOLA_TRY(require_restorable_snapshot_state(it->state));
    return restore_recovery_snapshot(*it, std::move(actor));
}

Result<void> ImageDocument::restore_recovery_snapshot(const DocumentRecoverySnapshot& snapshot,
                                                      std::string actor) {
    if (state_ == DocumentState::Invalidated) {
        return Status::failed_precondition(
            "Invalidated document cannot be restored",
            "img.document");
    }
    if (state_ == DocumentState::Locked) {
        return Status::failed_precondition(
            "Locked document must be reopened before restore",
            "img.document");
    }
    HOLA_TRY(require_restorable_snapshot_state(snapshot.state));

    const auto snapshot_copy = snapshot;

    const auto old_state = state_;
    const auto old_name = name_;
    const auto old_description = description_;
    const auto old_size_semantics = size_semantics_;
    const auto old_resolution = resolution_;
    const auto old_genealogy = genealogy_;
    const auto old_lifecycle_route = lifecycle_route_;
    const auto old_document_boundaries = document_boundaries_;
    const auto old_document_boundaries_explicit = document_boundaries_explicit_;
    const auto old_tags = tags_;
    const auto old_canvases = canvases_;
    const auto old_dependencies = dependencies_;
    const auto old_archived_output_versions = archived_output_versions_;
    const auto old_current_output_version = genealogy_.output_version;
    const auto old_journal = journal_;
    const auto old_recovery_snapshots = recovery_snapshots_;
    const auto old_revision = revision_;
    const auto old_modified_at_us = modified_at_us_;

    auto rollback_restore = [&]() {
        state_ = old_state;
        name_ = old_name;
        description_ = old_description;
        size_semantics_ = old_size_semantics;
        resolution_ = old_resolution;
        genealogy_ = old_genealogy;
        lifecycle_route_ = old_lifecycle_route;
        document_boundaries_ = old_document_boundaries;
        document_boundaries_explicit_ = old_document_boundaries_explicit;
        tags_ = old_tags;
        canvases_ = old_canvases;
        dependencies_ = old_dependencies;
        archived_output_versions_ = old_archived_output_versions;
        journal_ = old_journal;
        recovery_snapshots_ = old_recovery_snapshots;
        revision_ = old_revision;
        modified_at_us_ = old_modified_at_us;
    };

    auto guard_snapshot = create_recovery_snapshot(RecoveryReason::ManualRestore,
                                                   "pre-restore guard snapshot");
    if (!guard_snapshot.ok()) {
        return guard_snapshot.error();
    }

    state_ = snapshot_copy.document_state;
    const auto snapshot_name = trim_copy(snapshot_copy.name);
    if (!snapshot_name.empty()) {
        name_ = snapshot_name;
        description_ = normalize_text(snapshot_copy.description);
        tags_ = snapshot_copy.tags;
        normalize_tags(tags_);
    }
    size_semantics_ = snapshot_copy.size_semantics;
    resolution_ = snapshot_copy.resolution;
    genealogy_ = snapshot_copy.genealogy;
    normalize_genealogy(genealogy_, id_);
    if (genealogy_.source_version.version_id.is_nil() &&
        !genealogy_.source_version_id.is_nil()) {
        genealogy_.source_version = make_version_descriptor(
            genealogy_.source_version_id.raw(),
            genealogy_.source_version.label.empty()
                ? genealogy_.source_version_label
                : genealogy_.source_version.label,
            snapshot_copy.created_at_us,
            false);
    }
    if (genealogy_.output_version.version_id.is_nil()) {
        const StableId existing_output_id = genealogy_.output_version_id.is_nil()
            ? StableId{}
            : genealogy_.output_version_id.raw();
        genealogy_.output_version = make_version_descriptor(
            existing_output_id,
            genealogy_.output_version.label.empty()
                ? (genealogy_.output_label.empty() ? name_ : genealogy_.output_label)
                : genealogy_.output_version.label,
            snapshot_copy.created_at_us,
            state_ == DocumentState::Locked || state_ == DocumentState::Archived);
    }
    genealogy_.output_version_id = OutputVersionId(genealogy_.output_version.version_id);
    lifecycle_route_ = snapshot_copy.lifecycle_route;
    normalize_lifecycle_route(lifecycle_route_, project_id_);
    document_boundaries_ = snapshot_copy.document_boundaries;
    document_boundaries_explicit_ = snapshot_copy.document_boundaries_explicit;
    auto normalize_document_boundaries_status =
        normalize_document_boundaries_with_provenance(
            document_boundaries_,
            document_boundaries_explicit_,
            true,
            snapshot_copy.canvases);
    if (!normalize_document_boundaries_status.ok()) {
        rollback_restore();
        return normalize_document_boundaries_status.error().with_context(
            "restore_recovery_snapshot");
    }
    canvases_ = snapshot_copy.canvases;
    for (size_t i = 0; i < canvases_.size(); ++i) {
        auto normalize_status = normalize_canvas_region(canvases_[i], i);
        if (!normalize_status.ok()) {
            rollback_restore();
            return normalize_status.error().with_context("restore_recovery_snapshot");
        }
    }
    dependencies_ = snapshot_copy.dependencies;
    for (auto& dependency : dependencies_) {
        auto normalize_status = normalize_dependency(dependency);
        if (!normalize_status.ok()) {
            rollback_restore();
            return normalize_status.error().with_context("restore_recovery_snapshot");
        }
    }
    archived_output_versions_.clear();
    archived_output_versions_.reserve(snapshot_copy.archived_output_versions.size() +
                                      old_archived_output_versions.size() + 2);
    for (const auto& version : snapshot_copy.archived_output_versions) {
        auto normalized_version = version;
        normalize_version_descriptor(normalized_version, genealogy_.output_label);
        merge_archived_output_version(archived_output_versions_, normalized_version);
    }
    for (const auto& version : old_archived_output_versions) {
        if (version.version_id == genealogy_.output_version.version_id) {
            continue;
        }
        auto normalized_version = version;
        normalize_version_descriptor(normalized_version, genealogy_.output_label);
        merge_archived_output_version(archived_output_versions_, normalized_version);
    }
    if (old_current_output_version.is_valid() &&
        !old_current_output_version.version_id.is_nil() &&
        old_current_output_version.version_id != genealogy_.output_version.version_id) {
        auto normalized_version = old_current_output_version;
        normalize_version_descriptor(normalized_version, old_genealogy.output_label);
        merge_archived_output_version(archived_output_versions_, normalized_version);
    }
    for (auto& version : archived_output_versions_) {
        normalize_version_descriptor(version, genealogy_.output_label);
    }
    sort_canvases(canvases_);

    touch(false);
    std::vector<DocumentVersionDescriptor> deduplicated_archived_output_versions;
    deduplicated_archived_output_versions.reserve(archived_output_versions_.size());
    for (const auto& version : archived_output_versions_) {
        auto normalized_version = version;
        normalize_version_descriptor(normalized_version, genealogy_.output_label);
        merge_archived_output_version(deduplicated_archived_output_versions, normalized_version);
    }
    archived_output_versions_ = std::move(deduplicated_archived_output_versions);

    auto validation = validate_invariants();
    if (!validation.ok()) {
        rollback_restore();
        return validation.error().with_context("restore_recovery_snapshot");
    }

    bool found = false;
    for (auto& existing : recovery_snapshots_) {
        if (existing.id == snapshot_copy.id) {
            existing.state = RecoveryState::Restored;
            found = true;
        }
    }
    if (!found) {
        auto stored = snapshot_copy;
        stored.state = RecoveryState::Restored;
        recovery_snapshots_.push_back(std::move(stored));
    }

    append_journal("restore",
                   "recovery snapshot restored",
                   old_state,
                   state_,
                   std::move(actor));
    return {};
}

PixelRect ImageDocument::canvas_bounds() const {
    return document_boundaries_.canvas;
}

PixelRect ImageDocument::crop_bounds() const {
    return document_boundaries_.crop;
}

PixelRect ImageDocument::visible_bounds() const {
    return document_boundaries_.visible;
}

PixelRect ImageDocument::export_bounds() const {
    return document_boundaries_.export_region;
}

Result<PixelRect> ImageDocument::extent_bounds(DocumentExtentKind kind) const {
    return document_boundaries_.extent_bounds(kind);
}

DocumentResourceSummary ImageDocument::resource_summary() const {
    DocumentResourceSummary summary;
    summary.bytes_per_pixel = resolution_.bytes_per_pixel_estimate();
    summary.tiled_storage = resolution_.tiled_storage;
    summary.high_bit_depth = resolution_.bit_depth > 8;
    summary.canvas_area_pixels = document_boundaries_.canvas.area();
    summary.crop_area_pixels = document_boundaries_.crop.area();
    summary.visible_area_pixels = document_boundaries_.visible.area();
    summary.export_area_pixels = document_boundaries_.export_region.area();
    summary.active_canvas_surface_area_pixels =
        accumulate_canvas_surface_area_pixels(canvases_, true);
    summary.stored_canvas_surface_area_pixels =
        accumulate_canvas_surface_area_pixels(canvases_, false);
    summary.max_canvas_area_pixels = summary.canvas_area_pixels;
    summary.max_export_area_pixels = summary.export_area_pixels;

    for (const auto& canvas : canvases_) {
        ++summary.canvas_count;
        if (canvas.enabled) {
            ++summary.enabled_canvas_count;
        }
        if (canvas.locked) {
            ++summary.locked_canvas_count;
        }

        summary.canvas_dependency_reference_count +=
            static_cast<i32>(canvas.dependency_ids.size());
        summary.max_canvas_area_pixels =
            std::max(summary.max_canvas_area_pixels, canvas.boundaries.canvas.area());
        summary.max_export_area_pixels =
            std::max(summary.max_export_area_pixels, canvas.boundaries.export_region.area());
    }

    for (const auto& dependency : dependencies_) {
        ++summary.dependency_count;
        if (dependency.required) {
            ++summary.required_dependency_count;
        }
        summary.dependency_bytes += dependency.estimated_bytes;
    }

    const i64 working_surface_area_pixels =
        std::max(summary.canvas_area_pixels, summary.active_canvas_surface_area_pixels);
    const i64 recovery_surface_area_pixels =
        std::max(summary.canvas_area_pixels, summary.stored_canvas_surface_area_pixels);
    summary.estimated_working_set_bytes =
        working_surface_area_pixels * summary.bytes_per_pixel +
        summary.dependency_bytes;
    summary.estimated_export_bytes = summary.export_area_pixels * summary.bytes_per_pixel;
    summary.estimated_recovery_bytes =
        recovery_surface_area_pixels * summary.bytes_per_pixel +
        summary.dependency_bytes;
    summary.large_canvas =
        summary.canvas_area_pixels >= kLargeCanvasAreaPixels ||
        summary.max_canvas_area_pixels >= kLargeCanvasAreaPixels ||
        summary.active_canvas_surface_area_pixels >= kLargeCanvasAreaPixels ||
        summary.stored_canvas_surface_area_pixels >= kLargeCanvasAreaPixels ||
        summary.export_area_pixels >= kLargeCanvasAreaPixels ||
        summary.max_export_area_pixels >= kLargeCanvasAreaPixels ||
        summary.estimated_working_set_bytes >= kLargeWorkingSetBytes ||
        summary.estimated_recovery_bytes >= kLargeWorkingSetBytes;
    summary.heavy_dependency_graph =
        summary.dependency_count >= 8 ||
        summary.canvas_dependency_reference_count >= kElevatedCanvasDependencyReferences ||
        summary.dependency_bytes >= kHeavyDependencyBytes;
    return summary;
}

std::vector<DependencyHealthRecord> ImageDocument::dependency_health(
    const AssetRegistry* asset_registry) const {
    std::unordered_map<StableId, i32, StableIdHash> canvas_reference_counts;
    std::unordered_set<StableId, StableIdHash> declared_object_ids;
    std::unordered_map<StableId, i32, StableIdHash> canvas_source_asset_counts;
    std::unordered_map<StableId, bool, StableIdHash> canvas_source_asset_required;
    std::vector<DependencyHealthRecord> records;
    records.reserve(dependencies_.size() + canvases_.size() + 1);

    auto append_asset_record = [&](const StableId& object_id,
                                   std::string role,
                                   bool required,
                                   i32 reference_count) {
        if (object_id.is_nil()) {
            return;
        }

        DependencyHealthRecord record;
        record.synthetic_id = make_derived_object_id(
            id_.raw(),
            "dependency.asset_source",
            role + "|" + stable_id_to_string(object_id));
        record.object_id = object_id;
        record.kind = DependencyKind::Asset;
        record.state = dependency_object_is_resolved(object_id,
                                                    DependencyKind::Asset,
                                                    asset_registry)
            ? DependencyState::Resolved
            : (required ? DependencyState::MissingRequired
                        : DependencyState::MissingOptional);
        record.role = std::move(role);
        record.required = required;
        record.reference_count = reference_count;
        records.push_back(std::move(record));
    };

    if (!genealogy_.source_asset_id.is_nil()) {
        declared_object_ids.insert(genealogy_.source_asset_id);
        append_asset_record(genealogy_.source_asset_id,
                            "document_source_asset",
                            true,
                            1);
    }
    for (const auto& canvas : canvases_) {
        if (!canvas.source_asset_id.is_nil()) {
            declared_object_ids.insert(canvas.source_asset_id);
            ++canvas_source_asset_counts[canvas.source_asset_id];
            auto required_it = canvas_source_asset_required.find(canvas.source_asset_id);
            if (required_it == canvas_source_asset_required.end()) {
                canvas_source_asset_required.emplace(canvas.source_asset_id, canvas.enabled);
            } else {
                required_it->second = required_it->second || canvas.enabled;
            }
        }
        for (const auto& dependency_id : canvas.dependency_ids) {
            ++canvas_reference_counts[dependency_id];
        }
    }

    for (size_t i = 0; i < dependencies_.size(); ++i) {
        const auto& dependency = dependencies_[i];
        DependencyHealthRecord record;
        record.synthetic_id = make_derived_object_id(
            id_.raw(),
            "dependency",
            std::to_string(static_cast<i32>(dependency.kind)) + "|" +
                stable_id_to_string(dependency.object_id) + "|" +
                dependency.role + "|" + dependency.locator + "|" +
                std::to_string(i));
        record.object_id = dependency.object_id;
        record.kind = dependency.kind;
        record.role = dependency.role;
        record.locator = dependency.locator;
        record.version_label = dependency.version_label;
        record.required = dependency.required;
        record.estimated_bytes = dependency.estimated_bytes;
        if (!dependency.object_id.is_nil()) {
            declared_object_ids.insert(dependency.object_id);
            auto it = canvas_reference_counts.find(dependency.object_id);
            record.reference_count = it == canvas_reference_counts.end() ? 0 : it->second;
        }

        if (dependency.object_id.is_nil()) {
            record.state = DependencyState::ExternalLocator;
        } else if (!dependency_object_is_resolved(dependency.object_id,
                                                  dependency.kind,
                                                  asset_registry)) {
            record.state = dependency.required ? DependencyState::MissingRequired
                                              : DependencyState::MissingOptional;
        } else {
            record.state = DependencyState::Resolved;
        }
        records.push_back(std::move(record));
    }

    for (const auto& [asset_id, reference_count] : canvas_source_asset_counts) {
        const auto required_it = canvas_source_asset_required.find(asset_id);
        const bool required = required_it != canvas_source_asset_required.end() &&
                              required_it->second;
        append_asset_record(asset_id,
                            "canvas_source_asset",
                            required,
                            reference_count);
    }

    for (const auto& [dependency_id, reference_count] : canvas_reference_counts) {
        if (declared_object_ids.find(dependency_id) != declared_object_ids.end()) {
            continue;
        }

        DependencyHealthRecord record;
        record.synthetic_id = make_derived_object_id(
            id_.raw(),
            "dependency.canvas_reference",
            stable_id_to_string(dependency_id));
        record.object_id = dependency_id;
        record.kind = DependencyKind::ExternalObject;
        record.state = DependencyState::MissingRequired;
        record.role = "canvas_reference";
        record.required = true;
        record.reference_count = reference_count;
        records.push_back(std::move(record));
    }

    return records;
}

DocumentLineageGraph ImageDocument::lineage_graph() const {
    DocumentLineageGraph graph;
    std::unordered_map<StableId, size_t, StableIdHash> node_index;
    std::unordered_set<StableId, StableIdHash> edge_ids;

    auto add_node = [&](LineageNodeKind kind,
                        const StableId& object_id,
                        std::string scope,
                        std::string label,
                        bool primary,
                        bool terminal) -> StableId {
        if (label.empty()) {
            label = std::string(lineage_node_kind_name(kind));
            if (!object_id.is_nil()) {
                label += " " + stable_id_to_string(object_id);
            }
        }

        const auto synthetic_id = make_derived_object_id(
            id_.raw(),
            "lineage.node",
            std::to_string(static_cast<i32>(kind)) + "|" +
                stable_id_to_string(object_id) + "|" + scope + "|" + label);
        auto it = node_index.find(synthetic_id);
        if (it != node_index.end()) {
            auto& existing = graph.nodes[it->second];
            existing.primary = existing.primary || primary;
            existing.terminal = existing.terminal || terminal;
            return synthetic_id;
        }

        DocumentLineageNode node;
        node.synthetic_id = synthetic_id;
        node.object_id = object_id;
        node.kind = kind;
        node.scope = std::move(scope);
        node.label = std::move(label);
        node.primary = primary;
        node.terminal = terminal;
        node_index[synthetic_id] = graph.nodes.size();
        graph.nodes.push_back(std::move(node));
        return synthetic_id;
    };

    auto add_edge = [&](const StableId& from_node_id,
                        const StableId& to_node_id,
                        LineageEdgeKind kind,
                        bool required,
                        std::string note) {
        if (from_node_id.is_nil() || to_node_id.is_nil()) {
            return;
        }
        const auto synthetic_id = make_derived_object_id(
            id_.raw(),
            "lineage.edge",
            stable_id_to_string(from_node_id) + "|" +
                stable_id_to_string(to_node_id) + "|" +
                std::to_string(static_cast<i32>(kind)) + "|" + note);
        if (!edge_ids.insert(synthetic_id).second) {
            return;
        }

        DocumentLineageEdge edge;
        edge.synthetic_id = synthetic_id;
        edge.from_node_id = from_node_id;
        edge.to_node_id = to_node_id;
        edge.kind = kind;
        edge.required = required;
        edge.note = std::move(note);
        graph.edges.push_back(std::move(edge));
    };

    auto add_source_branch = [&](LineageEdgeKind asset_edge_kind,
                                 LineageEdgeKind frame_edge_kind,
                                 LineageEdgeKind version_edge_kind,
                                 std::string_view scope,
                                 const StableId& source_asset_id,
                                 std::string asset_label,
                                 SourceFrameId source_frame_id,
                                 std::string frame_label,
                                 const DocumentVersionDescriptor& source_version,
                                 std::string version_label,
                                 const StableId& sink_node_id,
                                 bool required,
                                 std::string note) -> StableId {
        StableId source_asset_node_id;
        StableId source_frame_node_id;
        StableId source_version_node_id;

        if (!source_asset_id.is_nil()) {
            source_asset_node_id = add_node(LineageNodeKind::Asset,
                                            source_asset_id,
                                            std::string(scope),
                                            std::move(asset_label),
                                            false,
                                            true);
            graph.rooted_in_source_asset = true;
        }

        if (!source_frame_id.is_nil()) {
            source_frame_node_id = add_node(LineageNodeKind::SourceFrame,
                                            source_frame_id.raw(),
                                            std::string(scope),
                                            std::move(frame_label),
                                            false,
                                            true);
            if (!source_asset_node_id.is_nil()) {
                add_edge(source_asset_node_id,
                         source_frame_node_id,
                         asset_edge_kind,
                         required,
                         note + " asset");
            }
        }

        if (source_version.is_valid() && !source_version.version_id.is_nil()) {
            source_version_node_id = add_node(LineageNodeKind::SourceVersion,
                                              source_version.version_id,
                                              std::string(scope),
                                              std::move(version_label),
                                              false,
                                              true);
            if (!source_frame_node_id.is_nil()) {
                add_edge(source_frame_node_id,
                         source_version_node_id,
                         frame_edge_kind,
                         required,
                         note + " frame");
            } else if (!source_asset_node_id.is_nil()) {
                add_edge(source_asset_node_id,
                         source_version_node_id,
                         asset_edge_kind,
                         required,
                         note + " asset");
            }
        }

        const auto terminal_node_id = !source_version_node_id.is_nil()
            ? source_version_node_id
            : (!source_frame_node_id.is_nil() ? source_frame_node_id
                                              : source_asset_node_id);
        const auto terminal_edge_kind = !source_version_node_id.is_nil()
            ? version_edge_kind
            : (!source_frame_node_id.is_nil() ? frame_edge_kind
                                              : asset_edge_kind);
        if (!terminal_node_id.is_nil()) {
            add_edge(terminal_node_id,
                     sink_node_id,
                     terminal_edge_kind,
                     required,
                     std::move(note));
        }

        return source_version_node_id;
    };

    auto add_source_version_parent = [&](const StableId& child_node_id,
                                         const DocumentVersionDescriptor& source_version,
                                         std::string_view scope,
                                         std::string label,
                                         bool required,
                                         std::string note) {
        if (child_node_id.is_nil() ||
            source_version.parent_version_id.is_nil() ||
            source_version.parent_version_id == source_version.version_id) {
            return;
        }

        const auto parent_node_id = add_node(LineageNodeKind::SourceVersion,
                                             source_version.parent_version_id,
                                             std::string(scope),
                                             std::move(label),
                                             false,
                                             true);
        add_edge(parent_node_id,
                 child_node_id,
                 LineageEdgeKind::VersionParent,
                 required,
                 std::move(note));
    };

    auto recompute_graph_max_depth = [&]() -> i32 {
        if (graph.nodes.empty()) {
            return 0;
        }

        std::vector<i32> indegree(graph.nodes.size(), 0);
        std::vector<std::vector<size_t>> adjacency(graph.nodes.size());
        for (const auto& edge : graph.edges) {
            const auto from_it = node_index.find(edge.from_node_id);
            const auto to_it = node_index.find(edge.to_node_id);
            if (from_it == node_index.end() || to_it == node_index.end()) {
                continue;
            }
            adjacency[from_it->second].push_back(to_it->second);
            ++indegree[to_it->second];
        }

        std::vector<size_t> frontier;
        frontier.reserve(graph.nodes.size());
        for (size_t i = 0; i < indegree.size(); ++i) {
            if (indegree[i] == 0) {
                frontier.push_back(i);
            }
        }

        std::vector<i32> depth(graph.nodes.size(), 0);
        size_t cursor = 0;
        size_t visited = 0;
        i32 max_depth = 0;
        while (cursor < frontier.size()) {
            const size_t index = frontier[cursor++];
            ++visited;
            max_depth = std::max(max_depth, depth[index]);
            for (const auto neighbor : adjacency[index]) {
                depth[neighbor] = std::max(depth[neighbor], depth[index] + 1);
                --indegree[neighbor];
                if (indegree[neighbor] == 0) {
                    frontier.push_back(neighbor);
                }
            }
        }

        return visited == graph.nodes.size() ? max_depth : graph.max_depth;
    };

    const auto document_node_id = add_node(
        LineageNodeKind::Document,
        id_.raw(),
        "document",
        name_,
        true,
        false);

    if (!genealogy_.parent_document_id.is_nil()) {
        const auto parent_node_id = add_node(
            LineageNodeKind::Document,
            genealogy_.parent_document_id.raw(),
            "parent",
            "Parent Document",
            false,
            true);
        add_edge(parent_node_id,
                 document_node_id,
                 LineageEdgeKind::ParentDocument,
                 true,
                 "parent document");
    }

    for (const auto& ancestor_id : genealogy_.ancestor_document_ids) {
        const auto ancestor_node_id = add_node(
            LineageNodeKind::Document,
            ancestor_id.raw(),
            "ancestor",
            "Ancestor Document",
            false,
            true);
        add_edge(ancestor_node_id,
                 document_node_id,
                 LineageEdgeKind::AncestorDocument,
                 false,
                 "ancestor document");
    }
    const auto source_version_label = genealogy_.source_version.label.empty()
        ? (genealogy_.source_version_label.empty()
               ? "Source Version"
               : genealogy_.source_version_label)
        : genealogy_.source_version.label;
    const auto source_version_node_id = add_source_branch(
        LineageEdgeKind::SourceAsset,
        LineageEdgeKind::SourceFrame,
        LineageEdgeKind::SourceVersion,
        "document",
        genealogy_.source_asset_id,
        genealogy_.source_label.empty() ? "Source Asset" : genealogy_.source_label,
        genealogy_.source_frame_id,
        "Source Frame",
        genealogy_.source_version,
        source_version_label,
        document_node_id,
        true,
        "document source version");
    add_source_version_parent(source_version_node_id,
                              genealogy_.source_version,
                              "document.source.parent",
                              "Previous Source Version",
                              true,
                              "source version lineage");

    std::unordered_map<StableId, StableId, StableIdHash> output_version_node_ids;
    auto add_output_version = [&](const DocumentVersionDescriptor& version,
                                  bool current) {
        if (!version.is_valid() || version.version_id.is_nil()) {
            return;
        }
        const auto label = version.label.empty()
            ? (current ? (genealogy_.output_label.empty() ? "Output Version"
                                                          : genealogy_.output_label)
                       : "Archived Output Version")
            : version.label;
        const auto scope = current ? std::string("document.output.current")
                                   : std::string("document.output.archived");
        const auto version_node_id = add_node(
            LineageNodeKind::OutputVersion,
            version.version_id,
            scope,
            label,
            current,
            true);
        output_version_node_ids.insert_or_assign(version.version_id, version_node_id);
        add_edge(document_node_id,
                 version_node_id,
                 LineageEdgeKind::OutputVersion,
                 current,
                 current ? "current output version" : "archived output version");
    };

    for (const auto& version : archived_output_versions_) {
        add_output_version(version, false);
    }
    if (!genealogy_.output_version_id.is_nil()) {
        add_output_version(genealogy_.output_version, true);
        graph.has_output_version = true;
    }

    for (const auto& version : archived_output_versions_) {
        if (version.parent_version_id.is_nil()) {
            continue;
        }
        const auto child_it = output_version_node_ids.find(version.version_id);
        if (child_it == output_version_node_ids.end()) {
            continue;
        }
        auto parent_it = output_version_node_ids.find(version.parent_version_id);
        if (parent_it == output_version_node_ids.end()) {
            const auto parent_node_id = add_node(
                LineageNodeKind::OutputVersion,
                version.parent_version_id,
                "document.output.parent",
                "Previous Output Version",
                false,
                true);
            parent_it = output_version_node_ids.emplace(version.parent_version_id,
                                                        parent_node_id).first;
        }
        add_edge(parent_it->second,
                 child_it->second,
                 LineageEdgeKind::VersionParent,
                 true,
                 "output version lineage");
    }

    if (!genealogy_.output_version.parent_version_id.is_nil() &&
        !genealogy_.output_version.version_id.is_nil()) {
        const auto child_it = output_version_node_ids.find(genealogy_.output_version.version_id);
        if (child_it != output_version_node_ids.end()) {
            auto parent_it =
                output_version_node_ids.find(genealogy_.output_version.parent_version_id);
            if (parent_it == output_version_node_ids.end()) {
                const auto parent_node_id = add_node(
                    LineageNodeKind::OutputVersion,
                    genealogy_.output_version.parent_version_id,
                    "document.output.parent",
                    "Previous Output Version",
                    false,
                    true);
                parent_it = output_version_node_ids.emplace(
                    genealogy_.output_version.parent_version_id,
                    parent_node_id).first;
            }
            add_edge(parent_it->second,
                     child_it->second,
                     LineageEdgeKind::VersionParent,
                     true,
                     "output version lineage");
        }
    }

    auto dependency_node_kind = [](DependencyKind kind) {
        switch (kind) {
            case DependencyKind::Asset:
                return LineageNodeKind::Asset;
            case DependencyKind::SourceFrame:
                return LineageNodeKind::SourceFrame;
            case DependencyKind::SourceVersion:
                return LineageNodeKind::SourceVersion;
            case DependencyKind::OutputVersion:
                return LineageNodeKind::OutputVersion;
            case DependencyKind::ExternalObject:
            default:
                return LineageNodeKind::ExternalObject;
        }
    };

    auto dependency_label = [](const DocumentDependency& dependency) {
        if (!dependency.role.empty()) {
            return dependency.role;
        }
        if (!dependency.version_label.empty()) {
            return dependency.version_label;
        }
        if (!dependency.locator.empty()) {
            return dependency.locator;
        }
        return std::string(dependency_kind_name(dependency.kind));
    };

    std::unordered_map<StableId, StableId, StableIdHash> dependency_node_ids;
    for (const auto& dependency : dependencies_) {
        StableId dependency_object_id = dependency.object_id;
        if (dependency_object_id.is_nil() && !dependency.locator.empty()) {
            dependency_object_id = make_derived_object_id(
                id_.raw(),
                "lineage.dependency.locator",
                dependency.locator + "|" + dependency.role);
        }
        if (dependency_object_id.is_nil()) {
            continue;
        }

        const auto node_id = add_node(dependency_node_kind(dependency.kind),
                                      dependency_object_id,
                                      "document.dependency",
                                      dependency_label(dependency),
                                      false,
                                      true);
        if (!dependency.object_id.is_nil()) {
            dependency_node_ids.emplace(dependency.object_id, node_id);
        }
        add_edge(node_id,
                 document_node_id,
                 LineageEdgeKind::DocumentDependency,
                 dependency.required,
                 dependency.role.empty() ? std::string("document dependency")
                                         : dependency.role);
    }

    std::unordered_map<CanvasRegionId, StableId> canvas_node_ids;
    std::unordered_map<CanvasRegionId, const CanvasRegion*> canvas_lookup;
    canvas_node_ids.reserve(canvases_.size());
    canvas_lookup.reserve(canvases_.size());
    for (const auto& canvas : canvases_) {
        canvas_lookup.insert_or_assign(canvas.id, &canvas);
    }

    for (const auto& canvas : canvases_) {
        const auto scope = canvas.name.empty() ? std::string("canvas") : canvas.name;
        const auto canvas_node_label = canvas.name.empty()
            ? std::string("Canvas Region")
            : canvas.name;
        std::string canvas_membership_note = canvas.usage.empty()
            ? std::string("canvas region")
            : canvas.usage;
        if (!canvas.enabled) {
            canvas_membership_note += canvas_membership_note.empty()
                ? std::string("disabled")
                : std::string(" disabled");
        }
        if (canvas.locked) {
            canvas_membership_note += canvas_membership_note.empty()
                ? std::string("locked")
                : std::string(" locked");
        }
        const auto canvas_node_id = add_node(
            LineageNodeKind::CanvasRegion,
            canvas.id.raw(),
            "canvas_region",
            canvas_node_label,
            canvas.enabled,
            false);
        canvas_node_ids.insert_or_assign(canvas.id, canvas_node_id);
        add_edge(canvas_node_id,
                 document_node_id,
                 LineageEdgeKind::DocumentCanvas,
                 canvas.enabled,
                 std::move(canvas_membership_note));
        const auto canvas_source_version =
            resolve_canvas_source_version_descriptor(*this, canvas);
        const auto canvas_source_asset_label = !canvas.source_asset_name.empty()
            ? canvas.source_asset_name
            : (canvas.source_asset_id == genealogy_.source_asset_id &&
               !genealogy_.source_label.empty()
                   ? genealogy_.source_label
                   : scope + " Source Asset");
        const auto canvas_source_version_label = canvas_source_version.label.empty()
            ? (canvas.source_version_label.empty()
                   ? scope + " Source Version"
                   : canvas.source_version_label)
            : canvas_source_version.label;
        const auto canvas_source_version_node_id = add_source_branch(
            LineageEdgeKind::CanvasSourceAsset,
            LineageEdgeKind::CanvasSourceFrame,
            LineageEdgeKind::CanvasSourceVersion,
            scope,
            canvas.source_asset_id,
            canvas_source_asset_label,
            canvas.source_frame_id,
            scope + " Source Frame",
            canvas_source_version,
            canvas_source_version_label,
            canvas_node_id,
            canvas.enabled,
            scope);
        add_source_version_parent(canvas_source_version_node_id,
                                  canvas_source_version,
                                  scope + ".source.parent",
                                  scope + " Previous Source Version",
                                  canvas.enabled,
                                  scope + " source version lineage");

        for (const auto& dependency_id : canvas.dependency_ids) {
            StableId dependency_node_id;
            const auto dependency_node_it = dependency_node_ids.find(dependency_id);
            if (dependency_node_it != dependency_node_ids.end()) {
                dependency_node_id = dependency_node_it->second;
            } else {
                const bool references_known_asset =
                    dependency_id == canvas.source_asset_id ||
                    dependency_id == genealogy_.source_asset_id;
                dependency_node_id = add_node(
                    references_known_asset ? LineageNodeKind::Asset
                                           : LineageNodeKind::ExternalObject,
                    dependency_id,
                    scope + ".dependency",
                    references_known_asset ? scope + " Asset Dependency"
                                           : scope + " Dependency",
                    false,
                    true);
                dependency_node_ids.emplace(dependency_id, dependency_node_id);
            }
            add_edge(dependency_node_id,
                     canvas_node_id,
                     LineageEdgeKind::CanvasDependency,
                     canvas.enabled,
                     scope + " dependency");
        }
    }

    for (const auto& canvas : canvases_) {
        if (canvas.parent_canvas_id.is_nil()) {
            continue;
        }
        const auto child_it = canvas_node_ids.find(canvas.id);
        const auto parent_it = canvas_node_ids.find(canvas.parent_canvas_id);
        if (child_it == canvas_node_ids.end() || parent_it == canvas_node_ids.end()) {
            continue;
        }
        const auto parent_canvas_lookup = canvas_lookup.find(canvas.parent_canvas_id);
        const std::string parent_note =
            parent_canvas_lookup != canvas_lookup.end() &&
                    !parent_canvas_lookup->second->name.empty()
                ? parent_canvas_lookup->second->name
                : std::string("parent canvas");
        add_edge(child_it->second,
                 parent_it->second,
                 LineageEdgeKind::CanvasParent,
                 canvas.enabled,
                 std::string(canvas_layer_role_name(canvas.layer_role)) +
                     " child of " + parent_note);
    }

    graph.max_depth = recompute_graph_max_depth();
    return graph;
}

DocumentGovernanceProfile ImageDocument::governance_profile(
    const AssetRegistry* asset_registry) const {
    const auto summary = resource_summary();
    const auto dependency_records = dependency_health(asset_registry);
    const auto lineage = lineage_graph();
    const auto hierarchy = summarize_canvas_hierarchy(canvases_);

    DocumentGovernanceProfile profile;
    profile.active_canvas_count = summary.enabled_canvas_count;
    profile.root_canvas_count = hierarchy.root_canvas_count;
    profile.nested_canvas_count = hierarchy.nested_canvas_count;
    profile.leaf_canvas_count = hierarchy.leaf_canvas_count;
    profile.leaf_export_gap_count = hierarchy.leaf_export_gap_count;
    profile.lineage_node_count = static_cast<i32>(lineage.nodes.size());
    profile.lineage_edge_count = static_cast<i32>(lineage.edges.size());
    profile.ancestry_depth = lineage.max_depth;
    profile.max_canvas_depth = hierarchy.max_depth;
    profile.peak_canvas_area_pixels =
        std::max({summary.canvas_area_pixels,
                  summary.max_canvas_area_pixels,
                  summary.active_canvas_surface_area_pixels,
                  summary.stored_canvas_surface_area_pixels});
    profile.projected_export_bytes = summary.estimated_export_bytes;
    profile.projected_recovery_bytes = summary.estimated_recovery_bytes;

    for (const auto& record : dependency_records) {
        switch (record.state) {
            case DependencyState::MissingRequired:
                if (record.role == "canvas_reference") {
                    ++profile.dangling_canvas_dependency_references;
                } else {
                    ++profile.unresolved_required_dependencies;
                }
                break;
            case DependencyState::MissingOptional:
                ++profile.unresolved_optional_dependencies;
                break;
            case DependencyState::ExternalLocator:
                ++profile.external_locator_dependencies;
                break;
            case DependencyState::Resolved:
            default:
                break;
        }
    }

    profile.export_ready =
        state_ != DocumentState::Invalidated &&
        profile.active_canvas_count > 0 &&
        !document_boundaries_.export_region.is_empty() &&
        profile.unresolved_required_dependencies == 0 &&
        profile.dangling_canvas_dependency_references == 0 &&
        profile.leaf_export_gap_count == 0;

    if (resolution_.tiled_storage ||
        resolution_.bit_depth > 16 ||
        summary.max_canvas_area_pixels >= kStrictCanvasAreaPixels ||
        summary.stored_canvas_surface_area_pixels >= kStrictCanvasAreaPixels ||
        summary.dependency_count >= kStrictDependencyCount ||
        summary.canvas_count >= kStrictCanvasCount ||
        profile.max_canvas_depth >= 3) {
        profile.tier = GovernanceTier::Strict;
    } else if (summary.large_canvas ||
               summary.heavy_dependency_graph ||
               summary.canvas_count >= kElevatedCanvasCount ||
               profile.external_locator_dependencies > 0 ||
               profile.lineage_node_count >= 8 ||
               profile.nested_canvas_count > 0 ||
               profile.max_canvas_depth >= 2) {
        profile.tier = GovernanceTier::Elevated;
    } else if (summary.canvas_count > 1 ||
               summary.dependency_count > 0 ||
               !genealogy_.parent_document_id.is_nil() ||
               !genealogy_.ancestor_document_ids.empty() ||
               profile.nested_canvas_count > 0) {
        profile.tier = GovernanceTier::Managed;
    } else {
        profile.tier = GovernanceTier::Lightweight;
    }

    if (!profile.export_ready) {
        profile.health = GovernanceHealth::Blocked;
    } else if (profile.unresolved_optional_dependencies > 0 ||
               profile.external_locator_dependencies > 0 ||
               summary.locked_canvas_count > 0 ||
               profile.max_canvas_depth >= 2) {
        profile.health = GovernanceHealth::AttentionNeeded;
    } else {
        profile.health = GovernanceHealth::Nominal;
    }

    return profile;
}

bool ImageDocument::is_export_ready(const AssetRegistry* asset_registry) const {
    return governance_profile(asset_registry).export_ready;
}

bool ImageDocument::requires_heavyweight_governance() const {
    const auto summary = resource_summary();
    return summary.tiled_storage ||
           summary.high_bit_depth ||
           summary.large_canvas ||
           summary.heavy_dependency_graph ||
           summary.canvas_count >= kElevatedCanvasCount ||
           summary.canvas_dependency_reference_count >= kElevatedCanvasDependencyReferences;
}

i64 ImageDocument::estimated_working_set_bytes() const {
    return resource_summary().estimated_working_set_bytes;
}

Status ImageDocument::serialize(JsonWriter& w) const {
    w.begin_object();
    w.write("id", id_to_string(id_));
    w.write("project_id", id_to_string(project_id_));
    w.write("name", std::string_view(name_));
    w.write("description", std::string_view(description_));
    w.write("state", static_cast<i64>(state_));
    w.key("size_semantics");
    size_semantics_.serialize(w);
    w.key("resolution");
    resolution_.serialize(w);
    w.key("genealogy");
    genealogy_.serialize(w);
    w.key("lifecycle_route");
    serialize_lifecycle_route(lifecycle_route_, w);
    w.key("document_boundaries");
    document_boundaries_.serialize(w);
    w.write("document_boundaries_explicit", document_boundaries_explicit_);

    w.key("tags");
    w.begin_array();
    for (const auto& tag : tags_) {
        w.value_string(tag);
    }
    w.end_array();

    w.key("canvases");
    w.begin_array();
    for (const auto& canvas : canvases_) {
        canvas.serialize(w);
    }
    w.end_array();

    w.key("dependencies");
    w.begin_array();
    for (const auto& dependency : dependencies_) {
        dependency.serialize(w);
    }
    w.end_array();

    w.key("journal");
    w.begin_array();
    for (const auto& entry : journal_) {
        entry.serialize(w);
    }
    w.end_array();

    w.key("recovery_snapshots");
    w.begin_array();
    for (const auto& snapshot : recovery_snapshots_) {
        snapshot.serialize(w);
    }
    w.end_array();

    w.key("archived_output_versions");
    w.begin_array();
    for (const auto& version : archived_output_versions_) {
        version.serialize(w);
    }
    w.end_array();

    w.write("created_at_us", created_at_us_);
    w.write("modified_at_us", modified_at_us_);
    w.write("revision", static_cast<i64>(revision_));
    w.end_object();
    return {};
}

Result<void> ImageDocument::validate_invariants() const {
    const auto validate_document_payload =
        [&](std::string_view name,
            DocumentState state,
            const DocumentSizeSemantics& size_semantics,
            const DocumentResolution& resolution,
            const CanvasBoundaries& document_boundaries,
            bool document_boundaries_explicit,
            const DocumentGenealogy& genealogy,
            const node::ObjectLifecycleRoute& lifecycle_route,
            const std::vector<DocumentVersionDescriptor>& archived_output_versions,
            const std::vector<CanvasRegion>& canvases,
            const std::vector<DocumentDependency>& dependencies) -> Result<void> {
            if (trim_copy(name).empty()) {
                return Status::invalid_argument("Document name cannot be empty",
                                                "img.document");
            }
            if (!size_semantics.is_valid()) {
                return Status::invalid_argument("Document size semantics is invalid",
                                                "img.document");
            }
            if (!resolution.is_valid()) {
                return Status::invalid_argument("Document resolution is invalid",
                                                "img.document");
            }
            auto normalized_document_boundaries = document_boundaries;
            HOLA_TRY(normalized_document_boundaries.validate_and_normalize());
            if (genealogy.output_version_id.is_nil()) {
                return Status::invalid_argument("Document must have an output version id",
                                                "img.document");
            }
            if (!genealogy.source_version.is_valid()) {
                return Status::invalid_argument(
                    "Document source version descriptor is invalid",
                    "img.document");
            }
            if (!genealogy.output_version.is_valid() ||
                genealogy.output_version.version_id.is_nil()) {
                return Status::invalid_argument(
                    "Document output version descriptor is invalid",
                    "img.document");
            }
            if (!genealogy.source_version.version_id.is_nil() &&
                genealogy.source_version.version_id != genealogy.source_version_id.raw()) {
                return Status::invalid_argument(
                    "Document source version descriptor must match source_version_id",
                    "img.document");
            }
            if (genealogy.output_version.version_id != genealogy.output_version_id.raw()) {
                return Status::invalid_argument(
                    "Document output version descriptor must match output_version_id",
                    "img.document");
            }
            if (genealogy.output_label.empty()) {
                return Status::invalid_argument("Document output label cannot be empty",
                                                "img.document");
            }
            if (!genealogy.source_frame_id.is_nil() && genealogy.source_asset_id.is_nil()) {
                return Status::invalid_argument(
                    "Document source_frame_id requires a source_asset_id",
                    "img.document");
            }
            if (!genealogy.source_version_id.is_nil() && genealogy.source_asset_id.is_nil()) {
                return Status::invalid_argument(
                    "Document source_version_id requires a source_asset_id",
                    "img.document");
            }
            if (!genealogy.parent_document_id.is_nil() && genealogy.parent_document_id == id_) {
                return Status::invalid_argument(
                    "Document parent_document_id cannot reference the document itself",
                    "img.document");
            }
            if (lifecycle_route.is_bound()) {
                HOLA_TRY(lifecycle_route.validate());
                if (!project_id_.is_nil() &&
                    lifecycle_route.project.is_valid() &&
                    !lifecycle_route.project.object_id.is_nil() &&
                    lifecycle_route.project.object_id != project_id_.raw()) {
                    return Status::invalid_argument(
                        "Lifecycle project anchor must match document project_id",
                        "img.document");
                }
            }

            std::unordered_set<StableId, StableIdHash> seen_archived_output_versions;
            for (const auto& version : archived_output_versions) {
                if (!version.is_valid() || version.version_id.is_nil()) {
                    return Status::invalid_argument("Archived output version is invalid",
                                                    "img.document");
                }
                if (version.version_id == genealogy.output_version.version_id) {
                    return Status::invalid_argument(
                        "Archived output versions cannot contain the current output version",
                        "img.document");
                }
                if (!seen_archived_output_versions.insert(version.version_id).second) {
                    return Status(StatusCode::AlreadyExists,
                                  "Duplicate archived output version id",
                                  "img.document");
                }
                if (!genealogy.output_version.lineage_id.is_nil() &&
                    version.lineage_id != genealogy.output_version.lineage_id) {
                    return Status::invalid_argument(
                        "Archived output versions must remain in the same lineage",
                        "img.document");
                }
            }

            std::unordered_set<ImageDocumentId> seen_ancestor_ids;
            for (const auto& ancestor_id : genealogy.ancestor_document_ids) {
                if (ancestor_id.is_nil()) {
                    return Status::invalid_argument("Ancestor document id cannot be nil",
                                                    "img.document");
                }
                if (ancestor_id == id_) {
                    return Status::invalid_argument(
                        "Ancestor document id cannot reference the document itself",
                        "img.document");
                }
                if (!genealogy.parent_document_id.is_nil() &&
                    ancestor_id == genealogy.parent_document_id) {
                    return Status::invalid_argument(
                        "Ancestor document id cannot duplicate parent_document_id",
                        "img.document");
                }
                if (!seen_ancestor_ids.insert(ancestor_id).second) {
                    return Status(StatusCode::AlreadyExists,
                                  "Duplicate ancestor document id",
                                  "img.document");
                }
            }

            std::unordered_map<CanvasRegionId, bool> seen_canvas_ids;
            std::unordered_map<CanvasRegionId, const CanvasRegion*> canvas_lookup;
            std::unordered_map<StableId, i32, StableIdHash> canvas_dependency_references;
            canvas_lookup.reserve(canvases.size());
            for (const auto& canvas : canvases) {
                if (canvas.id.is_nil()) {
                    return Status::invalid_argument("Canvas region id cannot be nil",
                                                    "img.document");
                }
                if (trim_copy(canvas.name).empty()) {
                    return Status::invalid_argument("Canvas region name cannot be empty",
                                                    "img.document");
                }
                if (seen_canvas_ids.find(canvas.id) != seen_canvas_ids.end()) {
                    return Status(StatusCode::AlreadyExists,
                                  "Duplicate canvas region id",
                                  "img.document");
                }
                seen_canvas_ids[canvas.id] = true;
                canvas_lookup.insert_or_assign(canvas.id, &canvas);

                auto boundaries = canvas.boundaries;
                HOLA_TRY(boundaries.validate_and_normalize());
                if (!is_valid_canvas_layer_role(canvas.layer_role)) {
                    return Status::invalid_argument("Canvas layer_role is invalid",
                                                    "img.document");
                }
                if (!canvas.parent_canvas_id.is_nil() &&
                    canvas.parent_canvas_id == canvas.id) {
                    return Status::invalid_argument(
                        "Canvas parent_canvas_id cannot reference the canvas itself",
                        "img.document");
                }
                if (!canvas.source_frame_id.is_nil() && canvas.source_asset_id.is_nil()) {
                    return Status::invalid_argument(
                        "Canvas source_frame_id requires a source_asset_id",
                        "img.document");
                }
                if (!canvas.source_version_id.is_nil() && canvas.source_asset_id.is_nil()) {
                    return Status::invalid_argument(
                        "Canvas source_version_id requires a source_asset_id",
                        "img.document");
                }
                std::unordered_set<StableId, StableIdHash> seen_dependency_ids;
                for (const auto& dependency_id : canvas.dependency_ids) {
                    if (dependency_id.is_nil()) {
                        return Status::invalid_argument(
                            "Canvas dependency id cannot be nil",
                            "img.document");
                    }
                    if (!seen_dependency_ids.insert(dependency_id).second) {
                        return Status(StatusCode::AlreadyExists,
                                      "Duplicate canvas dependency id",
                                      "img.document");
                    }
                    ++canvas_dependency_references[dependency_id];
                }
            }
            for (const auto& canvas : canvases) {
                if (canvas.parent_canvas_id.is_nil()) {
                    continue;
                }

                const auto parent_it = canvas_lookup.find(canvas.parent_canvas_id);
                if (parent_it == canvas_lookup.end()) {
                    return Status::failed_precondition(
                        "Canvas parent_canvas_id does not resolve to an existing canvas",
                        "img.document");
                }

                auto ensure_parent_contains = [&](const PixelRect& child_bounds,
                                                  const PixelRect& parent_bounds,
                                                  std::string_view extent_name)
                    -> Result<void> {
                        if (child_bounds.is_empty()) {
                            return {};
                        }
                        if (parent_bounds.is_empty() ||
                            !contains_pixel_rect(parent_bounds, child_bounds)) {
                            return Status::failed_precondition(
                                "Canvas " + canvas.name +
                                    " has a " + std::string(extent_name) +
                                    " boundary outside its parent canvas",
                                "img.document");
                        }
                        return {};
                    };
                HOLA_TRY(ensure_parent_contains(
                    canvas.boundaries.canvas,
                    parent_it->second->boundaries.canvas,
                    "canvas"));
                HOLA_TRY(ensure_parent_contains(
                    canvas.boundaries.crop,
                    parent_it->second->boundaries.crop,
                    "crop"));
                HOLA_TRY(ensure_parent_contains(
                    canvas.boundaries.visible,
                    parent_it->second->boundaries.visible,
                    "visible"));
                HOLA_TRY(ensure_parent_contains(
                    canvas.boundaries.export_region,
                    parent_it->second->boundaries.export_region,
                    "export"));

                std::unordered_set<CanvasRegionId> visited_parent_ids;
                visited_parent_ids.insert(canvas.id);
                auto current_parent_id = canvas.parent_canvas_id;
                while (!current_parent_id.is_nil()) {
                    if (!visited_parent_ids.insert(current_parent_id).second) {
                        return Status::invalid_argument(
                            "Canvas hierarchy cannot contain cycles",
                            "img.document");
                    }
                    const auto current_parent_it = canvas_lookup.find(current_parent_id);
                    if (current_parent_it == canvas_lookup.end()) {
                        return Status::failed_precondition(
                            "Canvas hierarchy references a missing parent canvas",
                            "img.document");
                    }
                    current_parent_id = current_parent_it->second->parent_canvas_id;
                }
            }
            HOLA_TRY(validate_document_boundary_coverage(normalized_document_boundaries,
                                                        canvases));
            HOLA_TRY(validate_document_boundary_provenance(
                normalized_document_boundaries,
                document_boundaries_explicit,
                canvases));

            std::unordered_set<std::string> seen_dependency_keys;
            std::unordered_set<StableId, StableIdHash> declared_dependency_ids;
            if (!genealogy.source_asset_id.is_nil()) {
                declared_dependency_ids.insert(genealogy.source_asset_id);
            }
            for (const auto& canvas : canvases) {
                if (!canvas.source_asset_id.is_nil()) {
                    declared_dependency_ids.insert(canvas.source_asset_id);
                }
            }
            for (const auto& dependency : dependencies) {
                if (dependency.object_id.is_nil() && dependency.locator.empty()) {
                    return Status::invalid_argument(
                        "Dependency must reference an object or locator",
                        "img.document");
                }
                if (dependency.estimated_bytes < 0) {
                    return Status::invalid_argument(
                        "Dependency estimated bytes cannot be negative",
                        "img.document");
                }
                const auto dependency_key =
                    std::to_string(static_cast<i32>(dependency.kind)) + "|" +
                    stable_id_to_string(dependency.object_id) + "|" +
                    dependency.role + "|" + dependency.locator;
                if (!seen_dependency_keys.insert(dependency_key).second) {
                    return Status(StatusCode::AlreadyExists,
                                  "Duplicate document dependency",
                                  "img.document");
                }
                if (!dependency.object_id.is_nil()) {
                    declared_dependency_ids.insert(dependency.object_id);
                }
            }

            for (const auto& [dependency_id, _] : canvas_dependency_references) {
                if (declared_dependency_ids.find(dependency_id) ==
                    declared_dependency_ids.end()) {
                    return Status::failed_precondition(
                        "Canvas dependency reference does not resolve to a declared dependency",
                        "img.document");
                }
            }

            if (state == DocumentState::Approved || state == DocumentState::Locked) {
                if (std::none_of(canvases.begin(), canvases.end(),
                                 [](const CanvasRegion& canvas) { return canvas.enabled; })) {
                    return Status::failed_precondition(
                        "Governed document must contain at least one enabled canvas region",
                        "img.document");
                }
                if (normalized_document_boundaries.export_region.is_empty()) {
                    return Status::failed_precondition(
                        "Governed document must expose a non-empty document export boundary",
                        "img.document");
                }
                for (const auto& dependency : dependencies) {
                    if (dependency.required &&
                        dependency.object_id.is_nil() &&
                        dependency.locator.empty()) {
                        return Status::failed_precondition(
                            "Approved document contains unresolved required dependency",
                            "img.document");
                    }
                }
            }

            return {};
        };

    HOLA_TRY(validate_document_payload(name_,
                                       state_,
                                       size_semantics_,
                                       resolution_,
                                       document_boundaries_,
                                       document_boundaries_explicit_,
                                       genealogy_,
                                       lifecycle_route_,
                                       archived_output_versions_,
                                       canvases_,
                                       dependencies_));

    std::unordered_set<RecoverySnapshotId> seen_snapshot_ids;
    for (const auto& snapshot : recovery_snapshots_) {
        if (snapshot.id.is_nil()) {
            return Status::invalid_argument("Recovery snapshot id cannot be nil",
                                            "img.document");
        }
        if (!seen_snapshot_ids.insert(snapshot.id).second) {
            return Status(StatusCode::AlreadyExists,
                          "Duplicate recovery snapshot id",
                          "img.document");
        }
        if (snapshot.document_id != id_) {
            return Status::invalid_argument(
                "Recovery snapshot document_id must match document id",
                "img.document");
        }
        if (!snapshot.size_semantics.is_valid()) {
            return Status::invalid_argument(
                "Recovery snapshot size semantics is invalid",
                "img.document");
        }

        const auto& raw_snapshot_genealogy = snapshot.genealogy;
        auto snapshot_genealogy = raw_snapshot_genealogy;
        normalize_genealogy(snapshot_genealogy, id_);
        if (!snapshot_genealogy.source_version.is_valid()) {
            return Status::invalid_argument(
                "Recovery snapshot source version descriptor is invalid",
                "img.document");
        }
        if (!snapshot_genealogy.output_version.is_valid()) {
            return Status::invalid_argument(
                "Recovery snapshot output version descriptor is invalid",
                "img.document");
        }
        if (!snapshot_genealogy.source_version.version_id.is_nil() &&
            snapshot_genealogy.source_version.version_id !=
                snapshot_genealogy.source_version_id.raw()) {
            return Status::invalid_argument(
                "Recovery snapshot source_version_id must match genealogy source_version_id",
                "img.document");
        }
        if (!snapshot_genealogy.output_version.version_id.is_nil() &&
            snapshot_genealogy.output_version.version_id !=
                snapshot_genealogy.output_version_id.raw()) {
            return Status::invalid_argument(
                "Recovery snapshot output_version_id must match genealogy output_version_id",
                "img.document");
        }
        if (!snapshot_genealogy.source_frame_id.is_nil() &&
            snapshot_genealogy.source_asset_id.is_nil()) {
            return Status::invalid_argument(
                "Recovery snapshot source_frame_id requires a source_asset_id",
                "img.document");
        }
        if (!snapshot_genealogy.source_version_id.is_nil() &&
            snapshot_genealogy.source_asset_id.is_nil()) {
            return Status::invalid_argument(
                "Recovery snapshot source_version_id requires a source_asset_id",
                "img.document");
        }
        if (!raw_snapshot_genealogy.parent_document_id.is_nil() &&
            raw_snapshot_genealogy.parent_document_id == id_) {
            return Status::invalid_argument(
                "Recovery snapshot parent_document_id cannot reference the document itself",
                "img.document");
        }
        std::unordered_set<ImageDocumentId> seen_snapshot_ancestor_ids;
        for (const auto& ancestor_id : raw_snapshot_genealogy.ancestor_document_ids) {
            if (ancestor_id.is_nil()) {
                return Status::invalid_argument(
                    "Recovery snapshot ancestor document id cannot be nil",
                    "img.document");
            }
            if (ancestor_id == id_) {
                return Status::invalid_argument(
                    "Recovery snapshot ancestor document id cannot reference the document itself",
                    "img.document");
            }
            if (!raw_snapshot_genealogy.parent_document_id.is_nil() &&
                ancestor_id == raw_snapshot_genealogy.parent_document_id) {
                return Status::invalid_argument(
                    "Recovery snapshot ancestor document id cannot duplicate parent_document_id",
                    "img.document");
            }
            if (!seen_snapshot_ancestor_ids.insert(ancestor_id).second) {
                return Status(StatusCode::AlreadyExists,
                              "Duplicate recovery snapshot ancestor document id",
                              "img.document");
            }
        }
        if (snapshot.source_version_id != snapshot_genealogy.source_version_id) {
            return Status::invalid_argument(
                "Recovery snapshot source_version_id must match normalized genealogy source_version_id",
                "img.document");
        }
        if (snapshot.output_version_id != snapshot_genealogy.output_version_id) {
            return Status::invalid_argument(
                "Recovery snapshot output_version_id must match normalized genealogy output_version_id",
                "img.document");
        }

        if (snapshot.state == RecoveryState::Captured ||
            snapshot.state == RecoveryState::Restored) {
            const auto normalized_snapshot_name = trim_copy(snapshot.name);
            const std::string restored_name =
                normalized_snapshot_name.empty() ? name_ : normalized_snapshot_name;
            auto restored_genealogy = snapshot_genealogy;
            if (restored_genealogy.source_version.version_id.is_nil() &&
                !restored_genealogy.source_version_id.is_nil()) {
                restored_genealogy.source_version = make_version_descriptor(
                    restored_genealogy.source_version_id.raw(),
                    restored_genealogy.source_version.label.empty()
                        ? restored_genealogy.source_version_label
                        : restored_genealogy.source_version.label,
                    snapshot.created_at_us,
                    false);
            }
            if (restored_genealogy.output_version.version_id.is_nil()) {
                const StableId existing_output_id = restored_genealogy.output_version_id.is_nil()
                    ? StableId{}
                    : restored_genealogy.output_version_id.raw();
                restored_genealogy.output_version = make_version_descriptor(
                    existing_output_id,
                    restored_genealogy.output_version.label.empty()
                        ? (restored_genealogy.output_label.empty()
                               ? restored_name
                               : restored_genealogy.output_label)
                        : restored_genealogy.output_version.label,
                    snapshot.created_at_us,
                    snapshot.document_state == DocumentState::Locked ||
                        snapshot.document_state == DocumentState::Archived);
            }
            restored_genealogy.output_version_id =
                OutputVersionId(restored_genealogy.output_version.version_id);

            auto restored_lifecycle_route = snapshot.lifecycle_route;
            normalize_lifecycle_route(restored_lifecycle_route, project_id_);

            auto restored_canvases = snapshot.canvases;
            for (size_t i = 0; i < restored_canvases.size(); ++i) {
                auto normalize_status = normalize_canvas_region(restored_canvases[i], i);
                if (!normalize_status.ok()) {
                    return normalize_status.error().with_context("recovery_snapshot");
                }
            }
            sort_canvases(restored_canvases);

            auto restored_dependencies = snapshot.dependencies;
            for (auto& dependency : restored_dependencies) {
                auto normalize_status = normalize_dependency(dependency);
                if (!normalize_status.ok()) {
                    return normalize_status.error().with_context("recovery_snapshot");
                }
            }

            auto restored_archived_output_versions = snapshot.archived_output_versions;
            for (auto& version : restored_archived_output_versions) {
                normalize_version_descriptor(version, restored_genealogy.output_label);
            }

            auto restored_document_boundaries = snapshot.document_boundaries;
            auto restored_document_boundaries_explicit =
                snapshot.document_boundaries_explicit;
            auto normalize_document_boundaries_status =
                normalize_document_boundaries_with_provenance(
                    restored_document_boundaries,
                    restored_document_boundaries_explicit,
                    true,
                    restored_canvases);
            if (!normalize_document_boundaries_status.ok()) {
                return normalize_document_boundaries_status.error().with_context(
                    "recovery_snapshot");
            }

            auto validation = validate_document_payload(
                restored_name,
                snapshot.document_state,
                snapshot.size_semantics,
                snapshot.resolution,
                restored_document_boundaries,
                restored_document_boundaries_explicit,
                restored_genealogy,
                restored_lifecycle_route,
                restored_archived_output_versions,
                restored_canvases,
                restored_dependencies);
            if (!validation.ok()) {
                return validation.error().with_context("recovery_snapshot");
            }
        }
    }

    return {};
}

void ImageDocument::touch(bool content_changed) {
    ++revision_;
    modified_at_us_ = now_us();
    if (content_changed || genealogy_.output_version.version_id.is_nil()) {
        const bool lock_output =
            state_ == DocumentState::Locked || state_ == DocumentState::Archived;
        const std::string version_label =
            genealogy_.output_label.empty() ? name_ : genealogy_.output_label;
        if (!genealogy_.output_version.version_id.is_nil() &&
            genealogy_.output_version.is_valid() &&
            !genealogy_.output_version.version_id.is_nil()) {
            archived_output_versions_.push_back(genealogy_.output_version);
            genealogy_.output_version = fork_version_descriptor(
                genealogy_.output_version,
                version_label,
                modified_at_us_,
                lock_output);
        } else {
            genealogy_.output_version = make_version_descriptor(
                StableId{},
                version_label,
                modified_at_us_,
                lock_output);
        }
        genealogy_.output_version_id = OutputVersionId(genealogy_.output_version.version_id);
        genealogy_.output_label = genealogy_.output_version.label;
    }
}

Result<bool> ImageDocument::refresh_document_boundaries_from_canvases_if_derived() {
    if (document_boundaries_explicit_) {
        return false;
    }

    auto derived_boundaries = derive_document_boundaries(canvases_);
    if (!derived_boundaries.ok()) {
        return derived_boundaries.error();
    }
    if (canvas_boundaries_equal(document_boundaries_, derived_boundaries.value())) {
        return false;
    }
    document_boundaries_ = derived_boundaries.value();
    return true;
}

void ImageDocument::append_journal(std::string action,
                                   std::string message,
                                   DocumentState from_state,
                                   DocumentState to_state,
                                   std::string actor) {
    DocumentJournalEntry entry;
    entry.id = DocumentJournalId::generate();
    entry.document_id = id_;
    entry.timestamp_us = now_us();
    entry.revision = revision_;
    entry.actor = std::move(actor);
    entry.action = std::move(action);
    entry.message = std::move(message);
    entry.from_state = from_state;
    entry.to_state = to_state;
    journal_.push_back(entry);

    const auto doc_id = id_.to_string();
    HOLA_INFO("img.document[%s] %s", doc_id.c_str(), entry.action.c_str());
}

OutputVersionId ImageDocument::generate_output_version() {
    return OutputVersionId::generate();
}

ImageDocumentRepository::ImageDocumentRepository()
    : ImageDocumentRepository(std::make_shared<InMemoryMetadataStore>(), nullptr) {}

ImageDocumentRepository::ImageDocumentRepository(std::shared_ptr<AssetRegistry> asset_registry)
    : ImageDocumentRepository(std::make_shared<InMemoryMetadataStore>(), std::move(asset_registry)) {}

ImageDocumentRepository::ImageDocumentRepository(std::shared_ptr<IMetadataStore> metadata_store,
                                                 std::shared_ptr<AssetRegistry> asset_registry)
    : metadata_store_(metadata_store ? std::move(metadata_store)
                                     : std::make_shared<InMemoryMetadataStore>())
    , asset_registry_(std::move(asset_registry)) {}

Result<void> ImageDocumentRepository::clear_indexed_metadata(ImageDocumentId id) {
    if (!metadata_store_) {
        return {};
    }

    std::vector<StableId> stale_ids;
    append_unique_id(stale_ids, id.raw());

    {
        std::unique_lock lock(mutex_);
        auto it = indexed_object_ids_.find(id);
        if (it != indexed_object_ids_.end()) {
            for (const auto& object_id : it->second) {
                append_unique_id(stale_ids, object_id);
            }
            indexed_object_ids_.erase(it);
        }
    }

    for (const auto& object_id : stale_ids) {
        const auto status = metadata_store_->remove_all(object_id);
        if (!status.ok() && status.code() != StatusCode::NotFound) {
            return status;
        }
    }
    return {};
}

Result<std::shared_ptr<ImageDocument>> ImageDocumentRepository::create_document(const ImageDocumentCreateInfo& info) {
    auto document = ImageDocument::create(info);
    if (!document.ok()) {
        return document.error();
    }
    HOLA_TRY(upsert(document.value()));
    return document.value();
}

Result<void> ImageDocumentRepository::upsert(std::shared_ptr<ImageDocument> document) {
    if (!document) {
        return Status::invalid_argument("Cannot upsert null ImageDocument", "img.document");
    }
    const bool require_resolved =
        document->state() == DocumentState::Approved ||
        document->state() == DocumentState::Locked;
    HOLA_TRY(validate_dependencies(*document, require_resolved));

    {
        std::unique_lock lock(mutex_);
        documents_[document->id()] = document;
    }

    ObjectRegistry::instance().register_object(document->id().raw(), document);
    HOLA_TRY(index_document(*document));
    return {};
}

std::shared_ptr<ImageDocument> ImageDocumentRepository::find(ImageDocumentId id) const {
    std::shared_lock lock(mutex_);
    auto it = documents_.find(id);
    return it == documents_.end() ? nullptr : it->second;
}

std::vector<std::shared_ptr<ImageDocument>> ImageDocumentRepository::all_documents() const {
    std::shared_lock lock(mutex_);
    std::vector<std::shared_ptr<ImageDocument>> result;
    result.reserve(documents_.size());
    for (const auto& [_, document] : documents_) {
        result.push_back(document);
    }
    return result;
}

std::vector<std::shared_ptr<ImageDocument>> ImageDocumentRepository::search(const ImageDocumentQuery& query) const {
    auto result = all_documents();
    std::vector<std::string> normalized_tags = query.required_tags;
    normalize_tags(normalized_tags);
    const bool has_document_metadata_query = has_indexed_metadata_filters(query);
    const bool has_output_version_metadata_query = has_output_version_metadata_filters(query);
    const bool has_canvas_source_query = has_canvas_source_metadata_filters(query);
    std::unordered_set<StableId, StableIdHash> metadata_candidates;
    bool has_metadata_candidate_filter = false;
    std::shared_ptr<ImageDocument> descendant_document;
    if (!query.descendant_document_id.is_nil()) {
        descendant_document = find(query.descendant_document_id);
        if (!descendant_document) {
            return {};
        }
    }
    if (has_document_metadata_query && metadata_store_) {
        auto metadata_query = build_indexed_metadata_query(query);
        auto matches = query_metadata_objects(*metadata_store_, metadata_query);
        if (matches.ok()) {
            std::unordered_set<StableId, StableIdHash> document_candidates(
                matches.value().begin(),
                matches.value().end());
            intersect_metadata_candidate_ids(metadata_candidates,
                                             has_metadata_candidate_filter,
                                             std::move(document_candidates));
        } else {
            HOLA_WARN("img.document metadata query failed during search: %s",
                      matches.error().to_string().c_str());
        }
    }
    if (has_output_version_metadata_query && metadata_store_) {
        auto version_candidates = collect_output_version_metadata_candidates(*metadata_store_,
                                                                            query);
        if (version_candidates.ok()) {
            intersect_metadata_candidate_ids(metadata_candidates,
                                             has_metadata_candidate_filter,
                                             std::move(version_candidates.value()));
        } else {
            HOLA_WARN("img.document output-version metadata query failed during search: %s",
                      version_candidates.error().to_string().c_str());
        }
    }
    if (has_canvas_source_query && metadata_store_) {
        auto canvas_candidates = collect_metadata_match_candidates(
            *metadata_store_,
            build_canvas_source_metadata_query(query),
            "img.canvas.owner_document_id");
        if (canvas_candidates.ok()) {
            intersect_metadata_candidate_ids(
                metadata_candidates,
                has_metadata_candidate_filter,
                std::move(canvas_candidates.value().owner_document_ids));
        } else {
            HOLA_WARN("img.document canvas-source metadata query failed during search: %s",
                      canvas_candidates.error().to_string().c_str());
        }
    }

    result.erase(std::remove_if(result.begin(), result.end(),
                                [&](const std::shared_ptr<ImageDocument>& document) {
                                    if (!document) return true;
                                    if (has_metadata_candidate_filter &&
                                        metadata_candidates.count(document->id().raw()) == 0) {
                                        return true;
                                    }
                                    if (!has_metadata_candidate_filter &&
                                        has_document_metadata_query &&
                                        !matches_indexed_metadata_filters(*document, query)) {
                                        return true;
                                    }
                                    if (!query.project_id.is_nil() &&
                                        document->project_id() != query.project_id) {
                                        return true;
                                    }
                                    if (!query.parent_document_id.is_nil() &&
                                        document->genealogy().parent_document_id != query.parent_document_id) {
                                        return true;
                                    }
                                    if (!query.ancestor_document_id.is_nil() &&
                                        !contains_value(document->genealogy().ancestor_document_ids,
                                                        query.ancestor_document_id)) {
                                        return true;
                                    }
                                    if (descendant_document) {
                                        const auto& descendant_genealogy = descendant_document->genealogy();
                                        const bool is_descendant_ancestor =
                                            document->id() == descendant_genealogy.parent_document_id ||
                                            contains_value(descendant_genealogy.ancestor_document_ids,
                                                           document->id());
                                        if (!is_descendant_ancestor) {
                                            return true;
                                        }
                                    }
                                    if (!query.source_asset_id.is_nil() &&
                                        document->genealogy().source_asset_id != query.source_asset_id) {
                                        return true;
                                    }
                                    if (!query.source_frame_id.is_nil() &&
                                        document->genealogy().source_frame_id != query.source_frame_id) {
                                        return true;
                                    }
                                    if (!document_matches_source_version_query(*document, query)) {
                                        return true;
                                    }
                                    if (!document_matches_output_version_query(*document, query)) {
                                        return true;
                                    }
                                    if (has_canvas_source_query &&
                                        std::none_of(document->canvases().begin(),
                                                     document->canvases().end(),
                                                     [&](const CanvasRegion& canvas) {
                                                         return canvas_matches_source_query(
                                                             canvas,
                                                             query.canvas_source_asset_id,
                                                             query.canvas_source_frame_id,
                                                             query.canvas_source_version_id);
                                                     })) {
                                        return true;
                                    }
                                    if (!query.include_archived &&
                                        !query_explicitly_includes_state(query,
                                                                         DocumentState::Archived) &&
                                        document->state() == DocumentState::Archived) {
                                        return true;
                                    }
                                    if (!query.include_invalidated &&
                                        !query_explicitly_includes_state(
                                            query,
                                            DocumentState::Invalidated) &&
                                        document->state() == DocumentState::Invalidated) {
                                        return true;
                                    }
                                    if (!query.states.empty() &&
                                        !contains_value(query.states, document->state())) {
                                        return true;
                                    }
                                    for (const auto& tag : normalized_tags) {
                                        if (!contains_value(document->tags(), tag)) {
                                            return true;
                                        }
                                    }
                                    if (query.require_recovery_snapshots &&
                                        document->recovery_snapshots().empty()) {
                                        return true;
                                    }
                                    const auto& route = document->lifecycle_route();
                                    if (query.require_lifecycle_bound && !route.is_bound()) {
                                        return true;
                                    }
                                    if (query.require_project_binding && !route.has_project_binding()) {
                                        return true;
                                    }
                                    if (query.require_timeline_binding && !route.has_timeline_binding()) {
                                        return true;
                                    }
                                    if (query.require_history_binding && !route.has_history_binding()) {
                                        return true;
                                    }
                                    if (query.require_delivery_binding && !route.has_delivery_binding()) {
                                        return true;
                                    }
                                    if (!query.dependency_id.is_nil() &&
                                        !document->depends_on(query.dependency_id)) {
                                        return true;
                                    }
                                    DocumentGovernanceProfile governance;
                                    bool governance_computed = false;
                                    auto current_governance = [&]() -> const DocumentGovernanceProfile& {
                                        if (!governance_computed) {
                                            governance = document->governance_profile(asset_registry_.get());
                                            governance_computed = true;
                                        }
                                        return governance;
                                    };
                                    if (!query.governance_tiers.empty() &&
                                        !contains_value(query.governance_tiers,
                                                        current_governance().tier)) {
                                        return true;
                                    }
                                    if (!query.governance_health_states.empty() &&
                                        !contains_value(query.governance_health_states,
                                                        current_governance().health)) {
                                        return true;
                                    }
                                    if (query.require_export_ready &&
                                        !current_governance().export_ready) {
                                        return true;
                                    }
                                    if (query.require_heavyweight_governance &&
                                        !document->requires_heavyweight_governance()) {
                                        return true;
                                    }
                                    if (!matches_query_text(*document, asset_registry_.get(), query.text)) {
                                        return true;
                                    }
                                    return false;
                                }),
                 result.end());

    switch (query.sort) {
        case SearchSort::CreatedAsc:
            std::sort(result.begin(), result.end(),
                      [](const auto& a, const auto& b) {
                          return a->created_at_us() < b->created_at_us();
                      });
            break;
        case SearchSort::NameAsc:
            std::sort(result.begin(), result.end(),
                      [](const auto& a, const auto& b) {
                          return a->name() < b->name();
                      });
            break;
        case SearchSort::ModifiedDesc:
        default:
            std::sort(result.begin(), result.end(),
                      [](const auto& a, const auto& b) {
                          return a->modified_at_us() > b->modified_at_us();
                      });
            break;
    }

    return result;
}

std::vector<ImageCanvasSearchResult> ImageDocumentRepository::search_canvases(
    const ImageCanvasQuery& query) const {
    std::vector<ImageCanvasSearchResult> result;
    MetadataMatchCandidates canvas_candidates;
    bool has_canvas_candidate_filter = false;

    if (metadata_store_ && has_canvas_metadata_filters(query)) {
        auto matches = collect_canvas_metadata_candidates(*metadata_store_, query);
        if (matches.ok()) {
            canvas_candidates = std::move(matches.value());
            has_canvas_candidate_filter = true;
        } else {
            HOLA_WARN("img.canvas metadata query failed during search: %s",
                      matches.error().to_string().c_str());
        }
    }

    for (const auto& document : all_documents()) {
        if (!document) {
            continue;
        }
        if (has_canvas_candidate_filter &&
            canvas_candidates.owner_document_ids.count(document->id().raw()) == 0) {
            continue;
        }
        if (!query.project_id.is_nil() && document->project_id() != query.project_id) {
            continue;
        }
        if (!query.owner_document_id.is_nil() &&
            document->id() != query.owner_document_id) {
            continue;
        }
        if (!query.owner_parent_document_id.is_nil() &&
            document->genealogy().parent_document_id != query.owner_parent_document_id) {
            continue;
        }
        if (!query.include_archived_owner_documents &&
            !owner_query_explicitly_includes_state(query, DocumentState::Archived) &&
            document->state() == DocumentState::Archived) {
            continue;
        }
        if (!query.include_invalidated_owner_documents &&
            !owner_query_explicitly_includes_state(query, DocumentState::Invalidated) &&
            document->state() == DocumentState::Invalidated) {
            continue;
        }
        if (!query.owner_document_states.empty() &&
            !contains_value(query.owner_document_states, document->state())) {
            continue;
        }

        const auto& route = document->lifecycle_route();
        if (query.require_lifecycle_bound && !route.is_bound()) {
            continue;
        }
        if (query.require_project_binding && !route.has_project_binding()) {
            continue;
        }
        if (query.require_timeline_binding && !route.has_timeline_binding()) {
            continue;
        }
        if (query.require_history_binding && !route.has_history_binding()) {
            continue;
        }
        if (query.require_delivery_binding && !route.has_delivery_binding()) {
            continue;
        }

        const auto governance = document->governance_profile(asset_registry_.get());
        if (!query.owner_governance_tiers.empty() &&
            !contains_value(query.owner_governance_tiers, governance.tier)) {
            continue;
        }
        if (!query.owner_governance_health_states.empty() &&
            !contains_value(query.owner_governance_health_states, governance.health)) {
            continue;
        }
        if (query.require_owner_export_ready && !governance.export_ready) {
            continue;
        }

        const bool owner_heavyweight_governance =
            document->requires_heavyweight_governance();
        if (query.require_owner_heavyweight_governance &&
            !owner_heavyweight_governance) {
            continue;
        }

        for (const auto& canvas : document->canvases()) {
            if (has_canvas_candidate_filter &&
                canvas_candidates.object_ids.count(canvas.id.raw()) == 0) {
                continue;
            }
            if (!query.canvas_id.is_nil() && canvas.id != query.canvas_id) {
                continue;
            }
            if (!query.parent_canvas_id.is_nil() &&
                canvas.parent_canvas_id != query.parent_canvas_id) {
                continue;
            }
            if (!canvas_matches_source_version_query(*document, canvas, query)) {
                continue;
            }
            if (!canvas_matches_owner_output_version_query(*document, query)) {
                continue;
            }
            if (!matches_exact_token(canvas.usage, query.usage)) {
                continue;
            }
            if (query.layer_role.has_value() && canvas.layer_role != *query.layer_role) {
                continue;
            }
            if (query.enabled.has_value() && canvas.enabled != *query.enabled) {
                continue;
            }
            if (query.locked.has_value() && canvas.locked != *query.locked) {
                continue;
            }
            if (query.root_canvas.has_value() &&
                canvas.parent_canvas_id.is_nil() != *query.root_canvas) {
                continue;
            }
            if (!canvas_matches_extent_filters(*document, canvas, query)) {
                continue;
            }
            if (!query.text.empty() &&
                !contains_case_insensitive(
                    build_canvas_search_text(*document, canvas, asset_registry_.get()),
                    query.text)) {
                continue;
            }

            auto record = make_canvas_search_result(*document,
                                                    canvas,
                                                    governance,
                                                    asset_registry_.get());
            record.owner_heavyweight_governance = owner_heavyweight_governance;
            result.push_back(std::move(record));
        }
    }

    switch (query.sort) {
        case SearchSort::CreatedAsc:
            std::sort(result.begin(), result.end(),
                      [](const ImageCanvasSearchResult& a,
                         const ImageCanvasSearchResult& b) {
                          if (a.created_at_us != b.created_at_us) {
                              return a.created_at_us < b.created_at_us;
                          }
                          if (a.owner_document_id != b.owner_document_id) {
                              return a.owner_document_id < b.owner_document_id;
                          }
                          return a.order < b.order;
                      });
            break;
        case SearchSort::NameAsc:
            std::sort(result.begin(), result.end(),
                      [](const ImageCanvasSearchResult& a,
                         const ImageCanvasSearchResult& b) {
                          if (a.canvas_name != b.canvas_name) {
                              return a.canvas_name < b.canvas_name;
                          }
                          if (a.document_name != b.document_name) {
                              return a.document_name < b.document_name;
                          }
                          return a.order < b.order;
                      });
            break;
        case SearchSort::ModifiedDesc:
        default:
            std::sort(result.begin(), result.end(),
                      [](const ImageCanvasSearchResult& a,
                         const ImageCanvasSearchResult& b) {
                          if (a.modified_at_us != b.modified_at_us) {
                              return a.modified_at_us > b.modified_at_us;
                          }
                          if (a.owner_document_id != b.owner_document_id) {
                              return a.owner_document_id < b.owner_document_id;
                          }
                          return a.order < b.order;
                      });
            break;
    }

    return result;
}

std::vector<ImageDocumentVersionSearchResult> ImageDocumentRepository::search_versions(
    const ImageDocumentVersionQuery& query) const {
    std::vector<ImageDocumentVersionSearchResult> result;
    MetadataMatchCandidates version_candidates;
    bool has_version_candidate_filter = false;

    if (metadata_store_ && has_version_metadata_filters(query)) {
        auto matches = collect_owner_metadata_candidates(
            *metadata_store_,
            query,
            [](const ImageDocumentVersionQuery& variant) {
                return build_version_metadata_query(variant);
            },
            "img.version.owner_document_id");
        if (matches.ok()) {
            version_candidates = std::move(matches.value());
            has_version_candidate_filter = true;
        } else {
            HOLA_WARN("img.version metadata query failed during search: %s",
                      matches.error().to_string().c_str());
        }
    }

    for (const auto& document : all_documents()) {
        if (!document) {
            continue;
        }
        if (has_version_candidate_filter &&
            version_candidates.owner_document_ids.count(document->id().raw()) == 0) {
            continue;
        }
        if (!query.project_id.is_nil() && document->project_id() != query.project_id) {
            continue;
        }
        if (!query.owner_document_id.is_nil() &&
            document->id() != query.owner_document_id) {
            continue;
        }
        if (!query.include_archived_owner_documents &&
            !owner_query_explicitly_includes_state(query, DocumentState::Archived) &&
            document->state() == DocumentState::Archived) {
            continue;
        }
        if (!query.include_invalidated_owner_documents &&
            !owner_query_explicitly_includes_state(query, DocumentState::Invalidated) &&
            document->state() == DocumentState::Invalidated) {
            continue;
        }
        if (!query.owner_document_states.empty() &&
            !contains_value(query.owner_document_states, document->state())) {
            continue;
        }

        const auto& route = document->lifecycle_route();
        if (query.require_lifecycle_bound && !route.is_bound()) {
            continue;
        }
        if (query.require_project_binding && !route.has_project_binding()) {
            continue;
        }
        if (query.require_timeline_binding && !route.has_timeline_binding()) {
            continue;
        }
        if (query.require_history_binding && !route.has_history_binding()) {
            continue;
        }
        if (query.require_delivery_binding && !route.has_delivery_binding()) {
            continue;
        }

        const auto governance = document->governance_profile(asset_registry_.get());
        if (!query.owner_governance_tiers.empty() &&
            !contains_value(query.owner_governance_tiers, governance.tier)) {
            continue;
        }
        if (!query.owner_governance_health_states.empty() &&
            !contains_value(query.owner_governance_health_states, governance.health)) {
            continue;
        }
        if (query.require_owner_export_ready && !governance.export_ready) {
            continue;
        }

        const bool owner_heavyweight_governance =
            document->requires_heavyweight_governance();
        if (query.require_owner_heavyweight_governance &&
            !owner_heavyweight_governance) {
            continue;
        }

        auto maybe_append_version =
            [&](const DocumentVersionDescriptor& version,
                DocumentVersionScope scope,
                bool current) {
                if (!version.is_valid() || version.version_id.is_nil()) {
                    return;
                }
                if (has_version_candidate_filter &&
                    version_candidates.object_ids.count(
                        make_version_object_id(document->id().raw(),
                                               version,
                                               scope)) == 0) {
                    return;
                }
                if (!query.scopes.empty() &&
                    !contains_value(query.scopes, scope)) {
                    return;
                }
                if (!query.version_id.is_nil() &&
                    version.version_id != query.version_id) {
                    return;
                }
                if (!query.lineage_id.is_nil() &&
                    version.lineage_id != query.lineage_id) {
                    return;
                }
                if (!query.parent_version_id.is_nil() &&
                    version.parent_version_id != query.parent_version_id) {
                    return;
                }
                if (query.current.has_value() && current != *query.current) {
                    return;
                }
                if (query.locked.has_value() && version.locked != *query.locked) {
                    return;
                }
                if (!query.text.empty() &&
                    !contains_case_insensitive(
                        build_version_search_text(*document, version, scope),
                        query.text)) {
                    return;
                }

                auto record = make_version_search_result(*document,
                                                         version,
                                                         scope,
                                                         current,
                                                         governance);
                result.push_back(std::move(record));
            };

        maybe_append_version(document->genealogy().source_version,
                             DocumentVersionScope::Source,
                             true);
        maybe_append_version(document->genealogy().output_version,
                             DocumentVersionScope::OutputCurrent,
                             true);
        for (const auto& version : document->archived_output_versions()) {
            maybe_append_version(version,
                                 DocumentVersionScope::OutputArchived,
                                 false);
        }
    }

    switch (query.sort) {
        case SearchSort::CreatedAsc:
            std::sort(result.begin(), result.end(),
                      [](const ImageDocumentVersionSearchResult& a,
                         const ImageDocumentVersionSearchResult& b) {
                          if (a.created_at_us != b.created_at_us) {
                              return a.created_at_us < b.created_at_us;
                          }
                          if (a.document_name != b.document_name) {
                              return a.document_name < b.document_name;
                          }
                          return a.label < b.label;
                      });
            break;
        case SearchSort::NameAsc:
            std::sort(result.begin(), result.end(),
                      [](const ImageDocumentVersionSearchResult& a,
                         const ImageDocumentVersionSearchResult& b) {
                          if (a.label != b.label) {
                              return a.label < b.label;
                          }
                          if (a.document_name != b.document_name) {
                              return a.document_name < b.document_name;
                          }
                          return a.created_at_us < b.created_at_us;
                      });
            break;
        case SearchSort::ModifiedDesc:
        default:
            std::sort(result.begin(), result.end(),
                      [](const ImageDocumentVersionSearchResult& a,
                         const ImageDocumentVersionSearchResult& b) {
                          if (a.created_at_us != b.created_at_us) {
                              return a.created_at_us > b.created_at_us;
                          }
                          if (a.document_name != b.document_name) {
                              return a.document_name < b.document_name;
                          }
                          return a.label < b.label;
                      });
            break;
    }

    return result;
}

std::vector<DocumentDependencySearchResult> ImageDocumentRepository::search_dependencies(
    const DocumentDependencyQuery& query) const {
    std::vector<DocumentDependencySearchResult> result;
    MetadataMatchCandidates dependency_candidates;
    bool has_dependency_candidate_filter = false;

    if (metadata_store_ && has_dependency_metadata_filters(query)) {
        auto matches = collect_owner_metadata_candidates(
            *metadata_store_,
            query,
            [](const DocumentDependencyQuery& variant) {
                return build_dependency_metadata_query(variant);
            },
            "img.dependency.owner_document_id");
        if (matches.ok()) {
            dependency_candidates = std::move(matches.value());
            has_dependency_candidate_filter = true;
        } else {
            HOLA_WARN("img.dependency metadata query failed during search: %s",
                      matches.error().to_string().c_str());
        }
    }

    for (const auto& document : all_documents()) {
        if (!document) {
            continue;
        }
        if (has_dependency_candidate_filter &&
            dependency_candidates.owner_document_ids.count(document->id().raw()) == 0) {
            continue;
        }
        if (!query.project_id.is_nil() && document->project_id() != query.project_id) {
            continue;
        }
        if (!query.owner_document_id.is_nil() &&
            document->id() != query.owner_document_id) {
            continue;
        }
        if (!query.include_archived_owner_documents &&
            !owner_query_explicitly_includes_state(query, DocumentState::Archived) &&
            document->state() == DocumentState::Archived) {
            continue;
        }
        if (!query.include_invalidated_owner_documents &&
            !owner_query_explicitly_includes_state(query, DocumentState::Invalidated) &&
            document->state() == DocumentState::Invalidated) {
            continue;
        }
        if (!query.owner_document_states.empty() &&
            !contains_value(query.owner_document_states, document->state())) {
            continue;
        }
        if (!lifecycle_route_matches_requirements(document->lifecycle_route(), query)) {
            continue;
        }

        const auto governance = document->governance_profile(asset_registry_.get());
        if (!query.owner_governance_tiers.empty() &&
            !contains_value(query.owner_governance_tiers, governance.tier)) {
            continue;
        }
        if (!query.owner_governance_health_states.empty() &&
            !contains_value(query.owner_governance_health_states, governance.health)) {
            continue;
        }
        if (query.require_owner_export_ready && !governance.export_ready) {
            continue;
        }

        const bool owner_heavyweight_governance =
            document->requires_heavyweight_governance();
        if (query.require_owner_heavyweight_governance &&
            !owner_heavyweight_governance) {
            continue;
        }

        for (const auto& dependency : document->dependency_health(asset_registry_.get())) {
            if (has_dependency_candidate_filter &&
                dependency_candidates.object_ids.count(dependency.synthetic_id) == 0) {
                continue;
            }
            if (!query.object_id.is_nil() &&
                dependency.object_id != query.object_id) {
                continue;
            }
            if (!query.kinds.empty() &&
                !contains_value(query.kinds, dependency.kind)) {
                continue;
            }
            if (!query.states.empty() &&
                !contains_value(query.states, dependency.state)) {
                continue;
            }
            if (!matches_exact_token(dependency.role, query.role)) {
                continue;
            }
            if (!matches_exact_token(dependency.locator, query.locator)) {
                continue;
            }
            if (!matches_exact_token(dependency.version_label, query.version_label)) {
                continue;
            }
            if (query.required.has_value() &&
                dependency.required != *query.required) {
                continue;
            }
            if (query.estimated_bytes_range.active() &&
                !matches_numeric_range(static_cast<f64>(dependency.estimated_bytes),
                                       query.estimated_bytes_range)) {
                continue;
            }
            if (query.reference_count_range.active() &&
                !matches_numeric_range(static_cast<f64>(dependency.reference_count),
                                       query.reference_count_range)) {
                continue;
            }

            const auto asset = resolve_dependency_asset_descriptor(
                dependency,
                asset_registry_.get());
            if (!matches_exact_token(asset.first, query.asset_name)) {
                continue;
            }
            if (!matches_exact_token(asset.second, query.asset_path)) {
                continue;
            }
            if (!contains_case_insensitive(
                    build_dependency_search_text(*document,
                                                 dependency,
                                                 asset.first,
                                                 asset.second),
                    query.text)) {
                continue;
            }

            result.push_back(
                make_dependency_search_result(*document,
                                              dependency,
                                              governance,
                                              asset.first,
                                              asset.second));
        }
    }

    switch (query.sort) {
        case SearchSort::CreatedAsc:
            std::sort(result.begin(), result.end(),
                      [](const DocumentDependencySearchResult& a,
                         const DocumentDependencySearchResult& b) {
                          if (a.created_at_us != b.created_at_us) {
                              return a.created_at_us < b.created_at_us;
                          }
                          if (a.document_name != b.document_name) {
                              return a.document_name < b.document_name;
                          }
                          if (a.role != b.role) {
                              return a.role < b.role;
                          }
                          return a.locator < b.locator;
                      });
            break;
        case SearchSort::NameAsc:
            std::sort(result.begin(), result.end(),
                      [](const DocumentDependencySearchResult& a,
                         const DocumentDependencySearchResult& b) {
                          if (a.role != b.role) {
                              return a.role < b.role;
                          }
                          if (a.document_name != b.document_name) {
                              return a.document_name < b.document_name;
                          }
                          if (a.asset_name != b.asset_name) {
                              return a.asset_name < b.asset_name;
                          }
                          return a.locator < b.locator;
                      });
            break;
        case SearchSort::ModifiedDesc:
        default:
            std::sort(result.begin(), result.end(),
                      [](const DocumentDependencySearchResult& a,
                         const DocumentDependencySearchResult& b) {
                          if (a.modified_at_us != b.modified_at_us) {
                              return a.modified_at_us > b.modified_at_us;
                          }
                          if (a.document_name != b.document_name) {
                              return a.document_name < b.document_name;
                          }
                          if (a.role != b.role) {
                              return a.role < b.role;
                          }
                          return a.locator < b.locator;
                      });
            break;
    }

    return result;
}

std::vector<DocumentLineageNodeSearchResult> ImageDocumentRepository::search_lineage_nodes(
    const DocumentLineageNodeQuery& query) const {
    std::vector<DocumentLineageNodeSearchResult> result;
    MetadataMatchCandidates node_candidates;
    bool has_node_candidate_filter = false;

    if (metadata_store_ && has_lineage_node_metadata_filters(query)) {
        auto matches = collect_owner_metadata_candidates(
            *metadata_store_,
            query,
            [](const DocumentLineageNodeQuery& variant) {
                return build_lineage_node_metadata_query(variant);
            },
            "img.lineage.owner_document_id");
        if (matches.ok()) {
            node_candidates = std::move(matches.value());
            has_node_candidate_filter = true;
        } else {
            HOLA_WARN("img.lineage metadata query failed during search: %s",
                      matches.error().to_string().c_str());
        }
    }

    for (const auto& document : all_documents()) {
        if (!document) {
            continue;
        }
        if (has_node_candidate_filter &&
            node_candidates.owner_document_ids.count(document->id().raw()) == 0) {
            continue;
        }
        if (!query.project_id.is_nil() && document->project_id() != query.project_id) {
            continue;
        }
        if (!query.owner_document_id.is_nil() &&
            document->id() != query.owner_document_id) {
            continue;
        }
        if (!query.include_archived_owner_documents &&
            !owner_query_explicitly_includes_state(query, DocumentState::Archived) &&
            document->state() == DocumentState::Archived) {
            continue;
        }
        if (!query.include_invalidated_owner_documents &&
            !owner_query_explicitly_includes_state(query, DocumentState::Invalidated) &&
            document->state() == DocumentState::Invalidated) {
            continue;
        }
        if (!query.owner_document_states.empty() &&
            !contains_value(query.owner_document_states, document->state())) {
            continue;
        }
        if (!lifecycle_route_matches_requirements(document->lifecycle_route(), query)) {
            continue;
        }

        const auto governance = document->governance_profile(asset_registry_.get());
        if (!query.owner_governance_tiers.empty() &&
            !contains_value(query.owner_governance_tiers, governance.tier)) {
            continue;
        }
        if (!query.owner_governance_health_states.empty() &&
            !contains_value(query.owner_governance_health_states, governance.health)) {
            continue;
        }
        if (query.require_owner_export_ready && !governance.export_ready) {
            continue;
        }

        const bool owner_heavyweight_governance =
            document->requires_heavyweight_governance();
        if (query.require_owner_heavyweight_governance &&
            !owner_heavyweight_governance) {
            continue;
        }

        const auto graph = document->lineage_graph();
        for (const auto& node : graph.nodes) {
            if (has_node_candidate_filter &&
                node_candidates.object_ids.count(node.synthetic_id) == 0) {
                continue;
            }
            if (!query.object_id.is_nil() && node.object_id != query.object_id) {
                continue;
            }
            if (!query.kinds.empty() &&
                !contains_value(query.kinds, node.kind)) {
                continue;
            }
            if (!matches_exact_token(node.scope, query.scope)) {
                continue;
            }
            if (!matches_exact_token(node.label, query.label)) {
                continue;
            }
            if (query.primary.has_value() && node.primary != *query.primary) {
                continue;
            }
            if (query.terminal.has_value() && node.terminal != *query.terminal) {
                continue;
            }
            if (!contains_case_insensitive(build_lineage_node_search_text(*document, node),
                                           query.text)) {
                continue;
            }

            result.push_back(
                make_lineage_node_search_result(*document, node, governance));
        }
    }

    switch (query.sort) {
        case SearchSort::CreatedAsc:
            std::sort(result.begin(), result.end(),
                      [](const DocumentLineageNodeSearchResult& a,
                         const DocumentLineageNodeSearchResult& b) {
                          if (a.created_at_us != b.created_at_us) {
                              return a.created_at_us < b.created_at_us;
                          }
                          if (a.document_name != b.document_name) {
                              return a.document_name < b.document_name;
                          }
                          if (a.label != b.label) {
                              return a.label < b.label;
                          }
                          return a.scope < b.scope;
                      });
            break;
        case SearchSort::NameAsc:
            std::sort(result.begin(), result.end(),
                      [](const DocumentLineageNodeSearchResult& a,
                         const DocumentLineageNodeSearchResult& b) {
                          if (a.label != b.label) {
                              return a.label < b.label;
                          }
                          if (a.scope != b.scope) {
                              return a.scope < b.scope;
                          }
                          return a.document_name < b.document_name;
                      });
            break;
        case SearchSort::ModifiedDesc:
        default:
            std::sort(result.begin(), result.end(),
                      [](const DocumentLineageNodeSearchResult& a,
                         const DocumentLineageNodeSearchResult& b) {
                          if (a.modified_at_us != b.modified_at_us) {
                              return a.modified_at_us > b.modified_at_us;
                          }
                          if (a.document_name != b.document_name) {
                              return a.document_name < b.document_name;
                          }
                          if (a.label != b.label) {
                              return a.label < b.label;
                          }
                          return a.scope < b.scope;
                      });
            break;
    }

    return result;
}

std::vector<DocumentLineageEdgeSearchResult> ImageDocumentRepository::search_lineage_edges(
    const DocumentLineageEdgeQuery& query) const {
    std::vector<DocumentLineageEdgeSearchResult> result;
    MetadataMatchCandidates edge_candidates;
    bool has_edge_candidate_filter = false;

    if (metadata_store_ && has_lineage_edge_metadata_filters(query)) {
        auto matches = collect_owner_metadata_candidates(
            *metadata_store_,
            query,
            [](const DocumentLineageEdgeQuery& variant) {
                return build_lineage_edge_metadata_query(variant);
            },
            "img.lineage_edge.owner_document_id");
        if (matches.ok()) {
            edge_candidates = std::move(matches.value());
            has_edge_candidate_filter = true;
        } else {
            HOLA_WARN("img.lineage_edge metadata query failed during search: %s",
                      matches.error().to_string().c_str());
        }
    }

    for (const auto& document : all_documents()) {
        if (!document) {
            continue;
        }
        if (has_edge_candidate_filter &&
            edge_candidates.owner_document_ids.count(document->id().raw()) == 0) {
            continue;
        }
        if (!query.project_id.is_nil() && document->project_id() != query.project_id) {
            continue;
        }
        if (!query.owner_document_id.is_nil() &&
            document->id() != query.owner_document_id) {
            continue;
        }
        if (!query.include_archived_owner_documents &&
            !owner_query_explicitly_includes_state(query, DocumentState::Archived) &&
            document->state() == DocumentState::Archived) {
            continue;
        }
        if (!query.include_invalidated_owner_documents &&
            !owner_query_explicitly_includes_state(query, DocumentState::Invalidated) &&
            document->state() == DocumentState::Invalidated) {
            continue;
        }
        if (!query.owner_document_states.empty() &&
            !contains_value(query.owner_document_states, document->state())) {
            continue;
        }
        if (!lifecycle_route_matches_requirements(document->lifecycle_route(), query)) {
            continue;
        }

        const auto governance = document->governance_profile(asset_registry_.get());
        if (!query.owner_governance_tiers.empty() &&
            !contains_value(query.owner_governance_tiers, governance.tier)) {
            continue;
        }
        if (!query.owner_governance_health_states.empty() &&
            !contains_value(query.owner_governance_health_states, governance.health)) {
            continue;
        }
        if (query.require_owner_export_ready && !governance.export_ready) {
            continue;
        }

        const bool owner_heavyweight_governance =
            document->requires_heavyweight_governance();
        if (query.require_owner_heavyweight_governance &&
            !owner_heavyweight_governance) {
            continue;
        }

        const auto graph = document->lineage_graph();
        for (const auto& edge : graph.edges) {
            if (has_edge_candidate_filter &&
                edge_candidates.object_ids.count(edge.synthetic_id) == 0) {
                continue;
            }
            if (!query.from_node_id.is_nil() &&
                edge.from_node_id != query.from_node_id) {
                continue;
            }
            if (!query.to_node_id.is_nil() &&
                edge.to_node_id != query.to_node_id) {
                continue;
            }
            if (!query.kinds.empty() &&
                !contains_value(query.kinds, edge.kind)) {
                continue;
            }
            if (!matches_exact_token(edge.note, query.note)) {
                continue;
            }
            if (query.required.has_value() && edge.required != *query.required) {
                continue;
            }
            if (!contains_case_insensitive(build_lineage_edge_search_text(*document,
                                                                          graph,
                                                                          edge),
                                           query.text)) {
                continue;
            }

            result.push_back(
                make_lineage_edge_search_result(*document, graph, edge, governance));
        }
    }

    switch (query.sort) {
        case SearchSort::CreatedAsc:
            std::sort(result.begin(), result.end(),
                      [](const DocumentLineageEdgeSearchResult& a,
                         const DocumentLineageEdgeSearchResult& b) {
                          if (a.created_at_us != b.created_at_us) {
                              return a.created_at_us < b.created_at_us;
                          }
                          if (a.document_name != b.document_name) {
                              return a.document_name < b.document_name;
                          }
                          if (a.from_label != b.from_label) {
                              return a.from_label < b.from_label;
                          }
                          return a.to_label < b.to_label;
                      });
            break;
        case SearchSort::NameAsc:
            std::sort(result.begin(), result.end(),
                      [](const DocumentLineageEdgeSearchResult& a,
                         const DocumentLineageEdgeSearchResult& b) {
                          if (a.from_label != b.from_label) {
                              return a.from_label < b.from_label;
                          }
                          if (a.to_label != b.to_label) {
                              return a.to_label < b.to_label;
                          }
                          return a.document_name < b.document_name;
                      });
            break;
        case SearchSort::ModifiedDesc:
        default:
            std::sort(result.begin(), result.end(),
                      [](const DocumentLineageEdgeSearchResult& a,
                         const DocumentLineageEdgeSearchResult& b) {
                          if (a.modified_at_us != b.modified_at_us) {
                              return a.modified_at_us > b.modified_at_us;
                          }
                          if (a.document_name != b.document_name) {
                              return a.document_name < b.document_name;
                          }
                          if (a.from_label != b.from_label) {
                              return a.from_label < b.from_label;
                          }
                          return a.to_label < b.to_label;
                      });
            break;
    }

    return result;
}

Result<DocumentJournalEntry> ImageDocumentRepository::find_journal_entry(DocumentJournalId id) const {
    if (id.is_nil()) {
        return Status::invalid_argument("Document journal id cannot be nil", "img.document");
    }

    for (const auto& document : all_documents()) {
        if (!document) {
            continue;
        }
        auto it = std::find_if(document->journal().begin(),
                               document->journal().end(),
                               [&](const DocumentJournalEntry& entry) {
                                   return entry.id == id;
                               });
        if (it != document->journal().end()) {
            return *it;
        }
    }

    return Status::not_found("Document journal entry not found", "img.document");
}

std::vector<DocumentJournalEntry> ImageDocumentRepository::search_journal(
    const DocumentJournalQuery& query) const {
    std::vector<DocumentJournalEntry> result;
    MetadataMatchCandidates journal_candidates;
    bool has_journal_candidate_filter = false;

    if (metadata_store_ && has_journal_metadata_filters(query)) {
        auto matches = collect_metadata_match_candidates(*metadata_store_,
                                                         build_journal_metadata_query(query),
                                                         "img.journal.owner_document_id");
        if (matches.ok()) {
            journal_candidates = std::move(matches.value());
            has_journal_candidate_filter = true;
        } else {
            HOLA_WARN("img.journal metadata query failed during search: %s",
                      matches.error().to_string().c_str());
        }
    }

    for (const auto& document : all_documents()) {
        if (!document) {
            continue;
        }
        if (has_journal_candidate_filter &&
            journal_candidates.owner_document_ids.count(document->id().raw()) == 0) {
            continue;
        }
        if (!query.project_id.is_nil() && document->project_id() != query.project_id) {
            continue;
        }
        if (!query.document_id.is_nil() && document->id() != query.document_id) {
            continue;
        }
        if (!lifecycle_route_matches_requirements(document->lifecycle_route(), query)) {
            continue;
        }

        for (const auto& entry : document->journal()) {
            if (has_journal_candidate_filter &&
                journal_candidates.object_ids.count(entry.id.raw()) == 0) {
                continue;
            }
            if (!matches_exact_token(entry.actor, query.actor)) {
                continue;
            }
            if (!matches_exact_token(entry.action, query.action)) {
                continue;
            }
            if (!query.from_states.empty() &&
                !contains_value(query.from_states, entry.from_state)) {
                continue;
            }
            if (!query.to_states.empty() &&
                !contains_value(query.to_states, entry.to_state)) {
                continue;
            }
            if (!matches_interval(entry.timestamp_us,
                                  query.timestamp_from_us,
                                  query.timestamp_to_us)) {
                continue;
            }
            if (!contains_case_insensitive(build_journal_search_text(*document, entry),
                                           query.text)) {
                continue;
            }
            result.push_back(entry);
        }
    }

    std::sort(result.begin(),
              result.end(),
              [&](const DocumentJournalEntry& a, const DocumentJournalEntry& b) {
                  if (a.timestamp_us != b.timestamp_us) {
                      return query.newest_first ? (a.timestamp_us > b.timestamp_us)
                                                : (a.timestamp_us < b.timestamp_us);
                  }
                  return query.newest_first ? (a.revision > b.revision)
                                            : (a.revision < b.revision);
              });
    return result;
}

Result<DocumentRecoverySnapshot> ImageDocumentRepository::find_recovery_snapshot(
    RecoverySnapshotId id) const {
    if (id.is_nil()) {
        return Status::invalid_argument("Recovery snapshot id cannot be nil", "img.document");
    }

    for (const auto& document : all_documents()) {
        if (!document) {
            continue;
        }
        auto it = std::find_if(document->recovery_snapshots().begin(),
                               document->recovery_snapshots().end(),
                               [&](const DocumentRecoverySnapshot& snapshot) {
                                   return snapshot.id == id;
                               });
        if (it != document->recovery_snapshots().end()) {
            return *it;
        }
    }

    return Status::not_found("Recovery snapshot not found", "img.document");
}

std::vector<DocumentRecoverySnapshot> ImageDocumentRepository::search_recovery_snapshots(
    const DocumentRecoveryQuery& query) const {
    std::vector<DocumentRecoverySnapshot> result;
    MetadataMatchCandidates recovery_candidates;
    bool has_recovery_candidate_filter = false;

    if (metadata_store_ && has_recovery_metadata_filters(query)) {
        auto matches = collect_metadata_match_candidates(*metadata_store_,
                                                         build_recovery_metadata_query(query),
                                                         "img.snapshot.owner_document_id");
        if (matches.ok()) {
            recovery_candidates = std::move(matches.value());
            has_recovery_candidate_filter = true;
        } else {
            HOLA_WARN("img.snapshot metadata query failed during search: %s",
                      matches.error().to_string().c_str());
        }
    }

    for (const auto& document : all_documents()) {
        if (!document) {
            continue;
        }
        if (has_recovery_candidate_filter &&
            recovery_candidates.owner_document_ids.count(document->id().raw()) == 0) {
            continue;
        }
        if (!query.project_id.is_nil() && document->project_id() != query.project_id) {
            continue;
        }
        if (!query.document_id.is_nil() && document->id() != query.document_id) {
            continue;
        }

        for (const auto& snapshot : document->recovery_snapshots()) {
            if (has_recovery_candidate_filter &&
                recovery_candidates.object_ids.count(snapshot.id.raw()) == 0) {
                continue;
            }
            if (!lifecycle_route_matches_requirements(snapshot.lifecycle_route, query)) {
                continue;
            }
            if (!query.reasons.empty() &&
                !contains_value(query.reasons, snapshot.reason)) {
                continue;
            }
            if (!query.states.empty() &&
                !contains_value(query.states, snapshot.state)) {
                continue;
            }
            if (!query.document_states.empty() &&
                !contains_value(query.document_states, snapshot.document_state)) {
                continue;
            }
            if (!matches_interval(snapshot.created_at_us,
                                  query.created_from_us,
                                  query.created_to_us)) {
                continue;
            }
            if (!contains_case_insensitive(build_recovery_search_text(*document, snapshot),
                                           query.text)) {
                continue;
            }
            result.push_back(snapshot);
        }
    }

    std::sort(result.begin(),
              result.end(),
              [&](const DocumentRecoverySnapshot& a, const DocumentRecoverySnapshot& b) {
                  if (a.created_at_us != b.created_at_us) {
                      return query.newest_first ? (a.created_at_us > b.created_at_us)
                                                : (a.created_at_us < b.created_at_us);
                  }
                  return query.newest_first ? (a.revision > b.revision)
                                            : (a.revision < b.revision);
              });
    return result;
}

Result<void> ImageDocumentRepository::erase(ImageDocumentId id) {
    {
        std::unique_lock lock(mutex_);
        auto it = documents_.find(id);
        if (it == documents_.end()) {
            return Status::not_found("ImageDocument not found", "img.document");
        }
        documents_.erase(it);
    }

    ObjectRegistry::instance().unregister(id.raw());
    return clear_indexed_metadata(id);
}

Result<void> ImageDocumentRepository::transition(ImageDocumentId id,
                                                 DocumentState target,
                                                 std::string actor,
                                                 std::string reason) {
    auto document = find(id);
    if (!document) {
        return Status::not_found("ImageDocument not found", "img.document");
    }

    const bool require_resolved =
        target == DocumentState::Approved ||
        target == DocumentState::Locked;
    HOLA_TRY(validate_dependencies(*document, require_resolved));
    HOLA_TRY(document->transition_state(target, std::move(actor), std::move(reason)));
    HOLA_TRY(index_document(*document));
    return {};
}

Result<DocumentVersionDescriptor> ImageDocumentRepository::fork_output_version(
    ImageDocumentId id,
    std::string label,
    std::string actor,
    std::string reason) {
    auto document = find(id);
    if (!document) {
        return Status::not_found("Image document not found", "img.document");
    }

    auto version = document->fork_output_version(std::move(label),
                                                 std::move(actor),
                                                 std::move(reason));
    if (!version.ok()) {
        return version.error();
    }
    HOLA_TRY(index_document(*document));
    return version.value();
}

Result<DocumentVersionDescriptor> ImageDocumentRepository::promote_archived_output_version(
    ImageDocumentId id,
    OutputVersionId version_id,
    std::string actor,
    std::string reason) {
    auto document = find(id);
    if (!document) {
        return Status::not_found("Image document not found", "img.document");
    }

    auto version = document->promote_archived_output_version(version_id,
                                                             std::move(actor),
                                                             std::move(reason));
    if (!version.ok()) {
        return version.error();
    }
    HOLA_TRY(index_document(*document));
    return version.value();
}

Result<DocumentRecoverySnapshot> ImageDocumentRepository::checkpoint(ImageDocumentId id,
                                                                    RecoveryReason reason,
                                                                    std::string note) {
    auto document = find(id);
    if (!document) {
        return Status::not_found("ImageDocument not found", "img.document");
    }

    auto snapshot = document->create_recovery_snapshot(reason, std::move(note));
    if (!snapshot.ok()) {
        return snapshot.error();
    }

    HOLA_TRY(index_document(*document));
    return snapshot.value();
}

Result<void> ImageDocumentRepository::set_recovery_snapshot_state(ImageDocumentId id,
                                                                  RecoverySnapshotId snapshot_id,
                                                                  RecoveryState state,
                                                                  std::string actor,
                                                                  std::string note) {
    auto document = find(id);
    if (!document) {
        return Status::not_found("ImageDocument not found", "img.document");
    }

    HOLA_TRY(document->set_recovery_snapshot_state(snapshot_id,
                                                   state,
                                                   std::move(actor),
                                                   std::move(note)));
    HOLA_TRY(index_document(*document));
    return {};
}

Result<void> ImageDocumentRepository::restore(ImageDocumentId id,
                                              RecoverySnapshotId snapshot_id,
                                              std::string actor) {
    auto document = find(id);
    if (!document) {
        return Status::not_found("ImageDocument not found", "img.document");
    }

    JsonWriter probe_writer;
    HOLA_TRY(document->serialize(probe_writer));

    const auto probe_json = probe_writer.to_string();
    JsonReader probe_reader(probe_json);
    if (probe_reader.next() != Token::ObjectBegin) {
        return Status::parse_error("ImageDocumentRepository.restore: expected object",
                                   "img.document");
    }

    auto probe_document = ImageDocument::deserialize(probe_reader);
    if (!probe_document.ok()) {
        return probe_document.error();
    }

    const std::string probe_actor = actor;
    HOLA_TRY(probe_document.value()->restore_recovery_snapshot(snapshot_id, probe_actor));
    const bool require_resolved =
        probe_document.value()->state() == DocumentState::Approved ||
        probe_document.value()->state() == DocumentState::Locked;
    HOLA_TRY(validate_dependencies(*probe_document.value(), require_resolved));

    HOLA_TRY(document->restore_recovery_snapshot(snapshot_id, std::move(actor)));
    HOLA_TRY(index_document(*document));
    return {};
}

Result<void> ImageDocumentRepository::rebuild_index() {
    for (const auto& document : all_documents()) {
        if (!document) continue;
        HOLA_TRY(index_document(*document));
    }
    return {};
}

Result<void> ImageDocumentRepository::load(std::string_view path) {
    auto text = io::read_text_file(path);
    if (!text.ok()) {
        return text.error();
    }

    JsonReader r(text.value());
    if (r.next() != Token::ObjectBegin) {
        return Status::parse_error("ImageDocumentRepository: expected object", "img.document");
    }

    std::vector<std::shared_ptr<ImageDocument>> loaded_documents;
    while (true) {
        auto tok = r.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error("ImageDocumentRepository: expected key", "img.document");
        }

        std::string key(r.string_value());
        tok = r.next();
        if (key == "schema") {
            continue;
        }
        if (key == "documents") {
            if (tok != Token::ArrayBegin) {
                return Status::parse_error("ImageDocumentRepository.documents: expected array", "img.document");
            }
            while (true) {
                tok = r.next();
                if (tok == Token::ArrayEnd) {
                    break;
                }
                if (tok != Token::ObjectBegin) {
                    return Status::parse_error("ImageDocumentRepository.documents: expected object", "img.document");
                }
                auto document = ImageDocument::deserialize(r);
                if (!document.ok()) {
                    return document.error();
                }
                loaded_documents.push_back(document.value());
            }
        } else {
            if (tok == Token::ObjectBegin || tok == Token::ArrayBegin) {
                r.skip_value();
            }
        }
    }

    auto existing_documents = all_documents();
    for (const auto& document : existing_documents) {
        if (!document) continue;
        ObjectRegistry::instance().unregister(document->id().raw());
        HOLA_TRY(clear_indexed_metadata(document->id()));
    }

    {
        std::unique_lock lock(mutex_);
        documents_.clear();
        indexed_object_ids_.clear();
    }

    for (const auto& document : loaded_documents) {
        HOLA_TRY(upsert(document));
    }
    return {};
}

Result<void> ImageDocumentRepository::save(std::string_view path) const {
    JsonWriter w;
    w.begin_object();
    w.write("schema", static_cast<i64>(3));
    w.key("documents");
    w.begin_array();
    for (const auto& document : all_documents()) {
        if (document) {
            document->serialize(w);
        }
    }
    w.end_array();
    w.end_object();
    return io::write_text_file(path, w.to_string());
}

Result<void> ImageDocumentRepository::validate_dependencies(const ImageDocument& document,
                                                            bool require_resolved) const {
    for (const auto& record : document.dependency_health(asset_registry_.get())) {
        if (record.role == "canvas_reference" &&
            record.state == DependencyState::MissingRequired) {
            return Status::failed_precondition(
                "Canvas dependency reference is not declared by the document",
                "img.document");
        }
        if (!require_resolved || record.state != DependencyState::MissingRequired) {
            continue;
        }

        std::string message = "Required document dependency is not registered";
        if (!record.role.empty()) {
            message += ": " + record.role;
        }
        if (!record.object_id.is_nil()) {
            message += " [" + record.object_id.to_string() + "]";
        }
        return Status::not_found(std::move(message), "img.document");
    }

    return {};
}

Result<void> ImageDocumentRepository::index_document(const ImageDocument& document) {
    if (!metadata_store_) {
        return {};
    }

    HOLA_TRY(clear_indexed_metadata(document.id()));

    const auto object_id = document.id().raw();
    std::vector<StableId> indexed_ids;
    append_unique_id(indexed_ids, object_id);

    const auto document_id = id_to_string(document.id());
    const auto project_id = id_to_string(document.project_id());
    const auto parent_document_id = id_to_string(document.genealogy().parent_document_id);
    const auto source_asset_id = stable_id_to_string(document.genealogy().source_asset_id);
    const auto source_frame_id = id_to_string(document.genealogy().source_frame_id);
    const auto output_version = id_to_string(document.genealogy().output_version_id);
    const auto source_version = id_to_string(document.genealogy().source_version_id);
    const auto state_name = std::string(document_state_name(document.state()));
    const auto tags_joined = join_strings(document.tags(), " ");
    const auto search_text = build_search_text(document, asset_registry_.get());
    const auto bounds = document.canvas_bounds();
    const auto crop_bounds = document.crop_bounds();
    const auto visible_bounds = document.visible_bounds();
    const auto export_bounds = document.export_bounds();
    const auto& size_semantics = document.size_semantics();
    const auto summary = document.resource_summary();
    const auto governance = document.governance_profile(asset_registry_.get());
    const auto governance_tier = std::string(governance_tier_name(governance.tier));
    const auto governance_health = std::string(governance_health_name(governance.health));
    const bool heavyweight_governance = document.requires_heavyweight_governance();
    const auto dependency_records = document.dependency_health(asset_registry_.get());
    const auto lineage = document.lineage_graph();

    std::vector<std::string> ancestor_document_ids;
    ancestor_document_ids.reserve(document.genealogy().ancestor_document_ids.size());
    for (const auto& ancestor_id : document.genealogy().ancestor_document_ids) {
        if (!ancestor_id.is_nil()) {
            ancestor_document_ids.push_back(id_to_string(ancestor_id));
        }
    }
    std::vector<std::string> archived_output_version_ids;
    std::vector<std::string> archived_output_version_labels;
    archived_output_version_ids.reserve(document.archived_output_versions().size());
    archived_output_version_labels.reserve(document.archived_output_versions().size());
    for (const auto& version : document.archived_output_versions()) {
        if (!version.version_id.is_nil()) {
            archived_output_version_ids.push_back(stable_id_to_string(version.version_id));
        }
        if (!version.label.empty()) {
            archived_output_version_labels.push_back(version.label);
        }
    }

    auto set_object_value = [&](const StableId& target_id,
                                std::string_view key,
                                MetadataValue value) -> Result<void> {
        auto status = metadata_store_->set(target_id, key, std::move(value), "img.document");
        if (!status.ok()) {
            return status;
        }
        return {};
    };

    auto write_anchor_metadata = [&](const StableId& target_id,
                                     std::string_view prefix,
                                     const node::LifecycleAnchor& anchor) -> Result<void> {
        const std::string base(prefix);
        HOLA_TRY(set_object_value(target_id, base + ".kind",
                                  std::string(node::object_kind_name(anchor.kind))));
        HOLA_TRY(set_object_value(target_id, base + ".object_id",
                                  stable_id_to_string(anchor.object_id)));
        HOLA_TRY(set_object_value(target_id, base + ".interface_name",
                                  anchor.interface_name));
        HOLA_TRY(set_object_value(target_id, base + ".external_locator",
                                  anchor.external_locator));
        HOLA_TRY(set_object_value(target_id, base + ".bound",
                                  anchor.is_valid()));
        return {};
    };

    auto write_lifecycle_route_metadata = [&](const StableId& target_id,
                                              std::string_view prefix,
                                              const node::ObjectLifecycleRoute& route)
        -> Result<void> {
        const std::string base(prefix);
        HOLA_TRY(set_object_value(target_id, base + ".lifecycle_bound", route.is_bound()));
        HOLA_TRY(set_object_value(target_id,
                                  base + ".lifecycle_project_bound",
                                  route.has_project_binding()));
        HOLA_TRY(set_object_value(target_id,
                                  base + ".lifecycle_timeline_bound",
                                  route.has_timeline_binding()));
        HOLA_TRY(set_object_value(target_id,
                                  base + ".lifecycle_history_bound",
                                  route.has_history_binding()));
        HOLA_TRY(set_object_value(target_id,
                                  base + ".lifecycle_delivery_bound",
                                  route.has_delivery_binding()));
        HOLA_TRY(write_anchor_metadata(target_id, base + ".lifecycle.project", route.project));
        HOLA_TRY(write_anchor_metadata(target_id, base + ".lifecycle.timeline", route.timeline));
        HOLA_TRY(write_anchor_metadata(target_id, base + ".lifecycle.history", route.history));
        HOLA_TRY(write_anchor_metadata(target_id, base + ".lifecycle.delivery", route.delivery));
        return {};
    };

    auto write_extent_size_metadata = [&](const StableId& target_id,
                                          std::string_view prefix,
                                          const PixelRect& rect,
                                          const DocumentResolution& resolution,
                                          const DocumentSizeSemantics& semantics) -> Result<void> {
        auto measured = measure_rect_in_semantic_unit(rect,
                                                      resolution,
                                                      semantics,
                                                      prefix);
        if (!measured.ok()) {
            return measured.error();
        }

        const std::string base(prefix);
        HOLA_TRY(set_object_value(target_id, base + "_width", measured.value().width));
        HOLA_TRY(set_object_value(target_id, base + "_height", measured.value().height));
        return {};
    };

    HOLA_TRY(set_object_value(object_id, "img.document.object_type", std::string("image_document")));
    HOLA_TRY(set_object_value(object_id, "img.document.name", document.name()));
    HOLA_TRY(set_object_value(object_id, "img.document.description", document.description()));
    HOLA_TRY(set_object_value(object_id, "img.document.state", state_name));
    HOLA_TRY(set_object_value(object_id, "img.document.project_id", project_id));
    HOLA_TRY(set_object_value(object_id, "img.document.tags", tags_joined));
    HOLA_TRY(set_object_value(object_id, "img.document.search_text", search_text));
    HOLA_TRY(set_object_value(object_id, "img.document.parent_document_id", parent_document_id));
    HOLA_TRY(set_object_value(object_id, "img.document.ancestor_document_ids",
                              join_strings(ancestor_document_ids, " ")));
    HOLA_TRY(set_object_value(object_id, "img.document.source_asset_id", source_asset_id));
    HOLA_TRY(set_object_value(object_id, "img.document.source_frame_id", source_frame_id));
    HOLA_TRY(set_object_value(object_id, "img.document.output_version", output_version));
    HOLA_TRY(set_object_value(object_id, "img.document.source_version", source_version));
    HOLA_TRY(set_object_value(object_id, "img.document.source_path", document.genealogy().source_path));
    HOLA_TRY(set_object_value(object_id, "img.document.source_label", document.genealogy().source_label));
    HOLA_TRY(set_object_value(object_id, "img.document.source_version_label",
                              document.genealogy().source_version_label));
    HOLA_TRY(set_object_value(object_id, "img.document.output_label",
                              document.genealogy().output_label));
    HOLA_TRY(set_object_value(object_id, "img.document.source_version_lineage_id",
                              stable_id_to_string(document.genealogy().source_version.lineage_id)));
    HOLA_TRY(set_object_value(object_id, "img.document.source_version_parent_id",
                              stable_id_to_string(document.genealogy().source_version.parent_version_id)));
    HOLA_TRY(set_object_value(object_id, "img.document.source_version_revision",
                              static_cast<i64>(document.genealogy().source_version.revision)));
    HOLA_TRY(set_object_value(object_id, "img.document.source_version_generation",
                              document.genealogy().source_version.generation));
    HOLA_TRY(set_object_value(object_id, "img.document.source_version_locked",
                              document.genealogy().source_version.locked));
    HOLA_TRY(set_object_value(object_id, "img.document.output_version_lineage_id",
                              stable_id_to_string(document.genealogy().output_version.lineage_id)));
    HOLA_TRY(set_object_value(object_id, "img.document.output_version_parent_id",
                              stable_id_to_string(document.genealogy().output_version.parent_version_id)));
    HOLA_TRY(set_object_value(object_id, "img.document.output_version_revision",
                              static_cast<i64>(document.genealogy().output_version.revision)));
    HOLA_TRY(set_object_value(object_id, "img.document.output_version_generation",
                              document.genealogy().output_version.generation));
    HOLA_TRY(set_object_value(object_id, "img.document.output_version_locked",
                              document.genealogy().output_version.locked));
    HOLA_TRY(set_object_value(object_id, "img.document.output_version_created_at_us",
                              document.genealogy().output_version.created_at_us));
    HOLA_TRY(set_object_value(object_id, "img.document.archived_output_version_count",
                              static_cast<i64>(document.archived_output_versions().size())));
    HOLA_TRY(set_object_value(object_id, "img.document.archived_output_version_ids",
                              join_strings(archived_output_version_ids, " ")));
    HOLA_TRY(set_object_value(object_id, "img.document.archived_output_version_labels",
                              join_strings(archived_output_version_labels, " ")));
    HOLA_TRY(write_lifecycle_route_metadata(object_id,
                                            "img.document",
                                            document.lifecycle_route()));
    HOLA_TRY(set_object_value(object_id, "img.document.canvas_count", static_cast<i64>(summary.canvas_count)));
    HOLA_TRY(set_object_value(object_id, "img.document.enabled_canvas_count",
                              static_cast<i64>(summary.enabled_canvas_count)));
    HOLA_TRY(set_object_value(object_id, "img.document.locked_canvas_count",
                              static_cast<i64>(summary.locked_canvas_count)));
    HOLA_TRY(set_object_value(object_id, "img.document.dependency_count",
                              static_cast<i64>(summary.dependency_count)));
    HOLA_TRY(set_object_value(object_id, "img.document.required_dependency_count",
                              static_cast<i64>(summary.required_dependency_count)));
    HOLA_TRY(set_object_value(object_id, "img.document.revision", static_cast<i64>(document.revision())));
    HOLA_TRY(set_object_value(object_id, "img.document.modified_at_us", document.modified_at_us()));
    HOLA_TRY(set_object_value(object_id, "img.document.created_at_us", document.created_at_us()));
    HOLA_TRY(set_object_value(object_id, "img.document.working_set_bytes",
                              summary.estimated_working_set_bytes));
    HOLA_TRY(set_object_value(object_id, "img.document.dependency_bytes", summary.dependency_bytes));
    HOLA_TRY(set_object_value(object_id, "img.document.bytes_per_pixel", summary.bytes_per_pixel));
    const auto& resolution = document.resolution();
    HOLA_TRY(set_object_value(object_id, "img.document.dpi_x",
                              static_cast<i64>(resolution.dpi_x)));
    HOLA_TRY(set_object_value(object_id, "img.document.dpi_y",
                              static_cast<i64>(resolution.dpi_y)));
    HOLA_TRY(set_object_value(object_id, "img.document.bit_depth",
                              static_cast<i64>(resolution.bit_depth)));
    HOLA_TRY(set_object_value(object_id, "img.document.pixel_aspect_num",
                              static_cast<i64>(resolution.pixel_aspect_num)));
    HOLA_TRY(set_object_value(object_id, "img.document.pixel_aspect_den",
                              static_cast<i64>(resolution.pixel_aspect_den)));
    HOLA_TRY(set_object_value(object_id, "img.document.pixel_format",
                              static_cast<i64>(resolution.pixel_format)));
    HOLA_TRY(set_object_value(object_id, "img.document.pixel_format_name",
                              std::string(get_format_info(resolution.pixel_format).name)));
    HOLA_TRY(set_object_value(object_id, "img.document.color_space",
                              static_cast<i64>(resolution.color_space)));
    HOLA_TRY(set_object_value(object_id, "img.document.color_space_name",
                              std::string(color_space_search_name(resolution.color_space))));
    HOLA_TRY(set_object_value(object_id, "img.document.transfer",
                              static_cast<i64>(resolution.transfer)));
    HOLA_TRY(set_object_value(object_id, "img.document.transfer_name",
                              std::string(transfer_function_search_name(resolution.transfer))));
    HOLA_TRY(set_object_value(object_id, "img.document.tile_width",
                              static_cast<i64>(resolution.tile_width)));
    HOLA_TRY(set_object_value(object_id, "img.document.tile_height",
                              static_cast<i64>(resolution.tile_height)));
    HOLA_TRY(set_object_value(object_id, "img.document.premultiplied_alpha",
                              resolution.premultiplied_alpha));
    HOLA_TRY(set_object_value(object_id, "img.document.tiled_storage",
                              resolution.tiled_storage));
    HOLA_TRY(set_object_value(object_id, "img.document.size_semantics.default_length_unit",
                              static_cast<i64>(size_semantics.default_length_unit)));
    HOLA_TRY(set_object_value(object_id, "img.document.size_semantics.default_length_unit_name",
                              std::string(length_unit_name(size_semantics.default_length_unit))));
    HOLA_TRY(set_object_value(object_id,
                              "img.document.size_semantics.default_measurement_geometry",
                              static_cast<i64>(size_semantics.default_measurement_geometry)));
    HOLA_TRY(set_object_value(object_id,
                              "img.document.size_semantics.default_measurement_geometry_name",
                              std::string(
                                  pixel_geometry_name(
                                      size_semantics.default_measurement_geometry))));
    HOLA_TRY(set_object_value(object_id, "img.document.high_bit_depth",
                              summary.high_bit_depth));
    HOLA_TRY(set_object_value(object_id, "img.document.large_canvas", summary.large_canvas));
    HOLA_TRY(set_object_value(object_id, "img.document.heavy_dependency_graph",
                              summary.heavy_dependency_graph));
    HOLA_TRY(set_object_value(object_id, "img.document.requires_heavyweight_governance",
                              heavyweight_governance));
    HOLA_TRY(set_object_value(object_id, "img.document.canvas_area_pixels",
                              summary.canvas_area_pixels));
    HOLA_TRY(set_object_value(object_id, "img.document.crop_area_pixels",
                              summary.crop_area_pixels));
    HOLA_TRY(set_object_value(object_id, "img.document.visible_area_pixels",
                              summary.visible_area_pixels));
    HOLA_TRY(set_object_value(object_id, "img.document.export_area_pixels",
                              summary.export_area_pixels));
    HOLA_TRY(set_object_value(object_id, "img.document.active_canvas_surface_area_pixels",
                              summary.active_canvas_surface_area_pixels));
    HOLA_TRY(set_object_value(object_id, "img.document.stored_canvas_surface_area_pixels",
                              summary.stored_canvas_surface_area_pixels));
    HOLA_TRY(set_object_value(object_id, "img.document.canvas_dependency_reference_count",
                              static_cast<i64>(summary.canvas_dependency_reference_count)));
    HOLA_TRY(set_object_value(object_id, "img.document.estimated_export_bytes",
                              summary.estimated_export_bytes));
    HOLA_TRY(set_object_value(object_id, "img.document.estimated_recovery_bytes",
                              summary.estimated_recovery_bytes));
    HOLA_TRY(set_object_value(object_id, "img.document.max_canvas_area_pixels",
                              summary.max_canvas_area_pixels));
    HOLA_TRY(set_object_value(object_id, "img.document.max_export_area_pixels",
                              summary.max_export_area_pixels));
    HOLA_TRY(set_object_value(object_id, "img.document.journal_count",
                              static_cast<i64>(document.journal().size())));
    HOLA_TRY(set_object_value(object_id, "img.document.recovery_snapshot_count",
                              static_cast<i64>(document.recovery_snapshots().size())));
    HOLA_TRY(set_object_value(object_id, "img.document.governance_tier",
                              std::string(governance_tier_name(governance.tier))));
    HOLA_TRY(set_object_value(object_id, "img.document.governance_health",
                              std::string(governance_health_name(governance.health))));
    HOLA_TRY(set_object_value(object_id, "img.document.export_ready",
                              governance.export_ready));
    HOLA_TRY(set_object_value(object_id, "img.document.unresolved_required_dependencies",
                              static_cast<i64>(governance.unresolved_required_dependencies)));
    HOLA_TRY(set_object_value(object_id, "img.document.unresolved_optional_dependencies",
                              static_cast<i64>(governance.unresolved_optional_dependencies)));
    HOLA_TRY(set_object_value(object_id, "img.document.external_locator_dependencies",
                              static_cast<i64>(governance.external_locator_dependencies)));
    HOLA_TRY(set_object_value(object_id, "img.document.dangling_canvas_dependency_references",
                              static_cast<i64>(governance.dangling_canvas_dependency_references)));
    HOLA_TRY(set_object_value(object_id, "img.document.active_canvas_count",
                              static_cast<i64>(governance.active_canvas_count)));
    HOLA_TRY(set_object_value(object_id, "img.document.lineage_node_count",
                              static_cast<i64>(governance.lineage_node_count)));
    HOLA_TRY(set_object_value(object_id, "img.document.lineage_edge_count",
                              static_cast<i64>(governance.lineage_edge_count)));
    HOLA_TRY(set_object_value(object_id, "img.document.ancestry_depth",
                              static_cast<i64>(governance.ancestry_depth)));
    HOLA_TRY(set_object_value(object_id, "img.document.projected_export_bytes",
                              governance.projected_export_bytes));
    HOLA_TRY(set_object_value(object_id, "img.document.projected_recovery_bytes",
                              governance.projected_recovery_bytes));
    HOLA_TRY(write_rect_metadata(*metadata_store_, object_id, "img.document.canvas_bounds", bounds));
    HOLA_TRY(write_rect_metadata(*metadata_store_, object_id, "img.document.crop_bounds", crop_bounds));
    HOLA_TRY(write_rect_metadata(*metadata_store_, object_id, "img.document.visible_bounds", visible_bounds));
    HOLA_TRY(write_rect_metadata(*metadata_store_, object_id, "img.document.export_bounds", export_bounds));
    HOLA_TRY(write_extent_size_metadata(object_id,
                                        "img.document.canvas_print",
                                        bounds,
                                        resolution,
                                        size_semantics));
    HOLA_TRY(write_extent_size_metadata(object_id,
                                        "img.document.crop_print",
                                        crop_bounds,
                                        resolution,
                                        size_semantics));
    HOLA_TRY(write_extent_size_metadata(object_id,
                                        "img.document.visible_print",
                                        visible_bounds,
                                        resolution,
                                        size_semantics));
    HOLA_TRY(write_extent_size_metadata(object_id,
                                        "img.document.export_print",
                                        export_bounds,
                                        resolution,
                                        size_semantics));

    if (!document.journal().empty()) {
        const auto& latest = document.journal().back();
        HOLA_TRY(set_object_value(object_id, "img.document.latest_action", latest.action));
        HOLA_TRY(set_object_value(object_id, "img.document.latest_actor", latest.actor));
        HOLA_TRY(set_object_value(object_id, "img.document.latest_action_at_us", latest.timestamp_us));
    }

    auto index_version_record = [&](const DocumentVersionDescriptor& version,
                                    std::string_view scope,
                                    bool current) -> Result<void> {
        if (!version.is_valid() || version.version_id.is_nil()) {
            return {};
        }
        const auto version_object_id = make_derived_object_id(
            object_id,
            "img.version",
            stable_id_to_string(version.version_id) + "|" + std::string(scope));
        append_unique_id(indexed_ids, version_object_id);

        HOLA_TRY(set_object_value(version_object_id, "img.version.object_type",
                                  std::string("image_document_version")));
        HOLA_TRY(set_object_value(version_object_id, "img.version.owner_document_id", document_id));
        HOLA_TRY(set_object_value(version_object_id, "img.version.project_id", project_id));
        HOLA_TRY(set_object_value(version_object_id, "img.version.owner_document_state",
                                  std::string(document_state_name(document.state()))));
        HOLA_TRY(set_object_value(version_object_id, "img.version.owner_governance_tier",
                                  std::string(governance_tier_name(governance.tier))));
        HOLA_TRY(set_object_value(version_object_id, "img.version.owner_governance_health",
                                  std::string(governance_health_name(governance.health))));
        HOLA_TRY(set_object_value(version_object_id, "img.version.owner_export_ready",
                                  governance.export_ready));
        HOLA_TRY(set_object_value(version_object_id,
                                  "img.version.owner_heavyweight_governance",
                                  heavyweight_governance));
        HOLA_TRY(set_object_value(version_object_id, "img.version.scope", std::string(scope)));
        HOLA_TRY(set_object_value(version_object_id, "img.version.current", current));
        HOLA_TRY(set_object_value(version_object_id, "img.version.version_id",
                                  stable_id_to_string(version.version_id)));
        HOLA_TRY(set_object_value(version_object_id, "img.version.lineage_id",
                                  stable_id_to_string(version.lineage_id)));
        HOLA_TRY(set_object_value(version_object_id, "img.version.parent_version_id",
                                  stable_id_to_string(version.parent_version_id)));
        HOLA_TRY(set_object_value(version_object_id, "img.version.revision",
                                  static_cast<i64>(version.revision)));
        HOLA_TRY(set_object_value(version_object_id, "img.version.generation",
                                  version.generation));
        HOLA_TRY(set_object_value(version_object_id, "img.version.locked",
                                  version.locked));
        HOLA_TRY(set_object_value(version_object_id, "img.version.created_at_us",
                                  version.created_at_us));
        HOLA_TRY(set_object_value(version_object_id, "img.version.label", version.label));
        HOLA_TRY(set_object_value(version_object_id, "img.version.search_text",
                                  lower_copy(std::string(scope) + " " + version.label + " " +
                                             stable_id_to_string(version.version_id))));
        HOLA_TRY(write_lifecycle_route_metadata(version_object_id,
                                                "img.version",
                                                document.lifecycle_route()));
        return {};
    };

    HOLA_TRY(index_version_record(document.genealogy().source_version, "source", true));
    HOLA_TRY(index_version_record(document.genealogy().output_version, "output.current", true));
    for (const auto& version : document.archived_output_versions()) {
        HOLA_TRY(index_version_record(version, "output.archived", false));
    }

    for (const auto& canvas : document.canvases()) {
        const auto canvas_object_id = canvas.id.raw();
        append_unique_id(indexed_ids, canvas_object_id);

        HOLA_TRY(set_object_value(canvas_object_id, "img.canvas.object_type",
                                  std::string("image_canvas_region")));
        HOLA_TRY(set_object_value(canvas_object_id, "img.canvas.owner_document_id", document_id));
        HOLA_TRY(set_object_value(canvas_object_id, "img.canvas.project_id", project_id));
        HOLA_TRY(set_object_value(canvas_object_id, "img.canvas.name", canvas.name));
        HOLA_TRY(set_object_value(canvas_object_id, "img.canvas.order",
                                  static_cast<i64>(canvas.order)));
        HOLA_TRY(set_object_value(canvas_object_id, "img.canvas.enabled", canvas.enabled));
        HOLA_TRY(set_object_value(canvas_object_id, "img.canvas.locked", canvas.locked));
        HOLA_TRY(set_object_value(canvas_object_id, "img.canvas.usage", canvas.usage));
        HOLA_TRY(set_object_value(canvas_object_id, "img.canvas.source_asset_id",
                                  stable_id_to_string(canvas.source_asset_id)));
        HOLA_TRY(set_object_value(canvas_object_id, "img.canvas.source_frame_id",
                                  id_to_string(canvas.source_frame_id)));
        HOLA_TRY(set_object_value(canvas_object_id, "img.canvas.source_version_id",
                                  id_to_string(canvas.source_version_id)));
        const auto canvas_source_version =
            resolve_canvas_source_version_descriptor(document, canvas);
        const auto canvas_source_asset =
            resolve_canvas_source_asset_descriptor(document, canvas, asset_registry_.get());
        HOLA_TRY(set_object_value(
            canvas_object_id,
            "img.canvas.source_version_lineage_id",
            stable_id_to_string(canvas_source_version.lineage_id)));
        HOLA_TRY(set_object_value(
            canvas_object_id,
            "img.canvas.source_version_parent_version_id",
            stable_id_to_string(canvas_source_version.parent_version_id)));
        HOLA_TRY(set_object_value(
            canvas_object_id,
            "img.canvas.source_version_label",
            canvas_source_version.label));
        HOLA_TRY(set_object_value(canvas_object_id, "img.canvas.dependency_count",
                                  static_cast<i64>(canvas.dependency_ids.size())));
        HOLA_TRY(set_object_value(canvas_object_id, "img.canvas.owner_parent_document_id",
                                  id_to_string(document.genealogy().parent_document_id)));
        HOLA_TRY(set_object_value(canvas_object_id, "img.canvas.owner_output_version_id",
                                  id_to_string(document.genealogy().output_version_id)));
        HOLA_TRY(set_object_value(
            canvas_object_id,
            "img.canvas.owner_output_version_lineage_id",
            stable_id_to_string(document.genealogy().output_version.lineage_id)));
        HOLA_TRY(set_object_value(
            canvas_object_id,
            "img.canvas.owner_output_version_parent_version_id",
            stable_id_to_string(document.genealogy().output_version.parent_version_id)));
        HOLA_TRY(set_object_value(canvas_object_id, "img.canvas.owner_ancestor_count",
                                  static_cast<i64>(document.genealogy()
                                                       .ancestor_document_ids.size())));
        HOLA_TRY(set_object_value(
            canvas_object_id,
            "img.canvas.owner_archived_output_version_count",
            static_cast<i64>(document.archived_output_versions().size())));
        HOLA_TRY(set_object_value(canvas_object_id, "img.canvas.owner_export_ready",
                                  governance.export_ready));
        HOLA_TRY(set_object_value(canvas_object_id,
                                  "img.canvas.owner_heavyweight_governance",
                                  heavyweight_governance));
        HOLA_TRY(set_object_value(canvas_object_id, "img.canvas.owner_document_state",
                                  std::string(document_state_name(document.state()))));
        HOLA_TRY(set_object_value(canvas_object_id, "img.canvas.owner_governance_tier",
                                  std::string(governance_tier_name(governance.tier))));
        HOLA_TRY(set_object_value(canvas_object_id, "img.canvas.owner_governance_health",
                                  std::string(governance_health_name(governance.health))));
        HOLA_TRY(set_object_value(canvas_object_id, "img.canvas.search_text",
                                  build_canvas_search_text(document,
                                                           canvas,
                                                           asset_registry_.get())));
        HOLA_TRY(write_lifecycle_route_metadata(canvas_object_id,
                                                "img.canvas",
                                                document.lifecycle_route()));
        HOLA_TRY(write_rect_metadata(*metadata_store_, canvas_object_id,
                                     "img.canvas.canvas", canvas.boundaries.canvas));
        HOLA_TRY(write_rect_metadata(*metadata_store_, canvas_object_id,
                                     "img.canvas.crop", canvas.boundaries.crop));
        HOLA_TRY(write_rect_metadata(*metadata_store_, canvas_object_id,
                                     "img.canvas.visible", canvas.boundaries.visible));
        HOLA_TRY(write_rect_metadata(*metadata_store_, canvas_object_id,
                                     "img.canvas.export", canvas.boundaries.export_region));
        HOLA_TRY(write_extent_size_metadata(canvas_object_id,
                                            "img.canvas.canvas_print",
                                            canvas.boundaries.canvas,
                                            resolution,
                                            size_semantics));
        HOLA_TRY(write_extent_size_metadata(canvas_object_id,
                                            "img.canvas.crop_print",
                                            canvas.boundaries.crop,
                                            resolution,
                                            size_semantics));
        HOLA_TRY(write_extent_size_metadata(canvas_object_id,
                                            "img.canvas.visible_print",
                                            canvas.boundaries.visible,
                                            resolution,
                                            size_semantics));
        HOLA_TRY(write_extent_size_metadata(canvas_object_id,
                                            "img.canvas.export_print",
                                            canvas.boundaries.export_region,
                                            resolution,
                                            size_semantics));
        HOLA_TRY(set_object_value(canvas_object_id,
                                  "img.canvas.canvas_provenance",
                                  std::string(
                                      boundary_provenance_name(
                                          canvas.boundaries.provenance.canvas))));
        HOLA_TRY(set_object_value(canvas_object_id,
                                  "img.canvas.crop_provenance",
                                  std::string(
                                      boundary_provenance_name(
                                          canvas.boundaries.provenance.crop))));
        HOLA_TRY(set_object_value(canvas_object_id,
                                  "img.canvas.visible_provenance",
                                  std::string(
                                      boundary_provenance_name(
                                          canvas.boundaries.provenance.visible))));
        HOLA_TRY(set_object_value(canvas_object_id,
                                  "img.canvas.export_provenance",
                                  std::string(
                                      boundary_provenance_name(
                                          canvas.boundaries.provenance.export_region))));
        HOLA_TRY(set_object_value(canvas_object_id, "img.canvas.source_asset_name",
                                  canvas_source_asset.first));
        HOLA_TRY(set_object_value(canvas_object_id, "img.canvas.source_asset_path",
                                  canvas_source_asset.second));
    }

    for (const auto& entry : document.journal()) {
        const auto journal_object_id = entry.id.raw();
        append_unique_id(indexed_ids, journal_object_id);

        HOLA_TRY(set_object_value(journal_object_id, "img.journal.object_type",
                                  std::string("image_document_journal")));
        HOLA_TRY(set_object_value(journal_object_id, "img.journal.owner_document_id", document_id));
        HOLA_TRY(set_object_value(journal_object_id, "img.journal.project_id", project_id));
        HOLA_TRY(set_object_value(journal_object_id, "img.journal.timestamp_us", entry.timestamp_us));
        HOLA_TRY(set_object_value(journal_object_id, "img.journal.revision",
                                  static_cast<i64>(entry.revision)));
        HOLA_TRY(set_object_value(journal_object_id, "img.journal.actor", entry.actor));
        HOLA_TRY(set_object_value(journal_object_id, "img.journal.action", entry.action));
        HOLA_TRY(set_object_value(journal_object_id, "img.journal.message", entry.message));
        HOLA_TRY(set_object_value(journal_object_id, "img.journal.from_state",
                                  std::string(document_state_name(entry.from_state))));
        HOLA_TRY(set_object_value(journal_object_id, "img.journal.to_state",
                                  std::string(document_state_name(entry.to_state))));
        HOLA_TRY(write_lifecycle_route_metadata(journal_object_id,
                                                "img.journal",
                                                document.lifecycle_route()));
        HOLA_TRY(set_object_value(journal_object_id, "img.journal.search_text",
                                  build_journal_search_text(document, entry)));
    }

    for (const auto& snapshot : document.recovery_snapshots()) {
        const auto snapshot_object_id = snapshot.id.raw();
        append_unique_id(indexed_ids, snapshot_object_id);

        i64 snapshot_canvas_area = snapshot.document_boundaries.canvas.area();
        const i64 snapshot_active_canvas_surface_area =
            accumulate_canvas_surface_area_pixels(snapshot.canvases, true);
        const i64 snapshot_stored_canvas_surface_area =
            accumulate_canvas_surface_area_pixels(snapshot.canvases, false);
        i64 snapshot_dependency_bytes = 0;
        const auto snapshot_canvas_bounds = snapshot.document_boundaries.canvas;
        const auto snapshot_crop_bounds = snapshot.document_boundaries.crop;
        const auto snapshot_visible_bounds = snapshot.document_boundaries.visible;
        const auto snapshot_export_bounds = snapshot.document_boundaries.export_region;
        for (const auto& dependency : snapshot.dependencies) {
            snapshot_dependency_bytes += dependency.estimated_bytes;
        }

        HOLA_TRY(set_object_value(snapshot_object_id, "img.snapshot.object_type",
                                  std::string("image_document_recovery_snapshot")));
        HOLA_TRY(set_object_value(snapshot_object_id, "img.snapshot.owner_document_id",
                                  document_id));
        HOLA_TRY(set_object_value(snapshot_object_id, "img.snapshot.project_id", project_id));
        HOLA_TRY(set_object_value(snapshot_object_id, "img.snapshot.reason",
                                  std::string(recovery_reason_name(snapshot.reason))));
        HOLA_TRY(set_object_value(snapshot_object_id, "img.snapshot.state",
                                  std::string(recovery_state_name(snapshot.state))));
        HOLA_TRY(set_object_value(snapshot_object_id, "img.snapshot.document_state",
                                  std::string(document_state_name(snapshot.document_state))));
        HOLA_TRY(set_object_value(snapshot_object_id, "img.snapshot.created_at_us",
                                  snapshot.created_at_us));
        HOLA_TRY(set_object_value(snapshot_object_id, "img.snapshot.revision",
                                  static_cast<i64>(snapshot.revision)));
        HOLA_TRY(set_object_value(snapshot_object_id, "img.snapshot.output_version",
                                  id_to_string(snapshot.output_version_id)));
        HOLA_TRY(set_object_value(snapshot_object_id, "img.snapshot.source_version",
                                  id_to_string(snapshot.source_version_id)));
        HOLA_TRY(set_object_value(snapshot_object_id, "img.snapshot.note", snapshot.note));
        HOLA_TRY(write_lifecycle_route_metadata(snapshot_object_id,
                                                "img.snapshot",
                                                snapshot.lifecycle_route));
        HOLA_TRY(set_object_value(snapshot_object_id,
                                  "img.snapshot.size_semantics.default_length_unit",
                                  static_cast<i64>(snapshot.size_semantics.default_length_unit)));
        HOLA_TRY(set_object_value(snapshot_object_id,
                                  "img.snapshot.size_semantics.default_length_unit_name",
                                  std::string(length_unit_name(
                                      snapshot.size_semantics.default_length_unit))));
        HOLA_TRY(set_object_value(snapshot_object_id,
                                  "img.snapshot.size_semantics.default_measurement_geometry",
                                  static_cast<i64>(
                                      snapshot.size_semantics.default_measurement_geometry)));
        HOLA_TRY(set_object_value(snapshot_object_id,
                                  "img.snapshot.size_semantics.default_measurement_geometry_name",
                                  std::string(pixel_geometry_name(
                                      snapshot.size_semantics.default_measurement_geometry))));
        HOLA_TRY(set_object_value(snapshot_object_id, "img.snapshot.canvas_count",
                                  static_cast<i64>(snapshot.canvases.size())));
        HOLA_TRY(set_object_value(snapshot_object_id, "img.snapshot.dependency_count",
                                  static_cast<i64>(snapshot.dependencies.size())));
        HOLA_TRY(set_object_value(snapshot_object_id, "img.snapshot.archived_output_version_count",
                                  static_cast<i64>(snapshot.archived_output_versions.size())));
        HOLA_TRY(set_object_value(snapshot_object_id, "img.snapshot.search_text",
                                  build_recovery_search_text(document, snapshot)));
        HOLA_TRY(set_object_value(snapshot_object_id,
                                  "img.snapshot.active_canvas_surface_area_pixels",
                                  snapshot_active_canvas_surface_area));
        HOLA_TRY(set_object_value(snapshot_object_id,
                                  "img.snapshot.stored_canvas_surface_area_pixels",
                                  snapshot_stored_canvas_surface_area));
        HOLA_TRY(set_object_value(snapshot_object_id, "img.snapshot.working_set_bytes",
                                  std::max(snapshot_canvas_area,
                                           snapshot_active_canvas_surface_area) *
                                      snapshot.resolution.bytes_per_pixel_estimate() +
                                      snapshot_dependency_bytes));
        HOLA_TRY(set_object_value(snapshot_object_id, "img.snapshot.projected_recovery_bytes",
                                  std::max(snapshot_canvas_area,
                                           snapshot_stored_canvas_surface_area) *
                                      snapshot.resolution.bytes_per_pixel_estimate() +
                                      snapshot_dependency_bytes));
        HOLA_TRY(write_extent_size_metadata(snapshot_object_id,
                                            "img.snapshot.canvas_print",
                                            snapshot_canvas_bounds,
                                            snapshot.resolution,
                                            snapshot.size_semantics));
        HOLA_TRY(write_extent_size_metadata(snapshot_object_id,
                                            "img.snapshot.crop_print",
                                            snapshot_crop_bounds,
                                            snapshot.resolution,
                                            snapshot.size_semantics));
        HOLA_TRY(write_extent_size_metadata(snapshot_object_id,
                                            "img.snapshot.visible_print",
                                            snapshot_visible_bounds,
                                            snapshot.resolution,
                                            snapshot.size_semantics));
        HOLA_TRY(write_extent_size_metadata(snapshot_object_id,
                                            "img.snapshot.export_print",
                                            snapshot_export_bounds,
                                            snapshot.resolution,
                                            snapshot.size_semantics));
    }

    for (const auto& record : dependency_records) {
        append_unique_id(indexed_ids, record.synthetic_id);

        HOLA_TRY(set_object_value(record.synthetic_id, "img.dependency.object_type",
                                  std::string("image_document_dependency")));
        HOLA_TRY(set_object_value(record.synthetic_id, "img.dependency.owner_document_id",
                                  document_id));
        HOLA_TRY(set_object_value(record.synthetic_id, "img.dependency.project_id", project_id));
        HOLA_TRY(set_object_value(record.synthetic_id, "img.dependency.object_id",
                                  stable_id_to_string(record.object_id)));
        HOLA_TRY(set_object_value(record.synthetic_id, "img.dependency.kind",
                                  std::string(dependency_kind_name(record.kind))));
        HOLA_TRY(set_object_value(record.synthetic_id, "img.dependency.state",
                                  std::string(dependency_state_name(record.state))));
        HOLA_TRY(set_object_value(record.synthetic_id, "img.dependency.role", record.role));
        HOLA_TRY(set_object_value(record.synthetic_id, "img.dependency.locator", record.locator));
        HOLA_TRY(set_object_value(record.synthetic_id, "img.dependency.version_label",
                                  record.version_label));
        HOLA_TRY(set_object_value(record.synthetic_id, "img.dependency.required",
                                  record.required));
        HOLA_TRY(set_object_value(record.synthetic_id, "img.dependency.owner_document_state",
                                  state_name));
        HOLA_TRY(set_object_value(record.synthetic_id, "img.dependency.owner_governance_tier",
                                  governance_tier));
        HOLA_TRY(set_object_value(record.synthetic_id, "img.dependency.owner_governance_health",
                                  governance_health));
        HOLA_TRY(set_object_value(record.synthetic_id, "img.dependency.owner_export_ready",
                                  governance.export_ready));
        HOLA_TRY(set_object_value(record.synthetic_id,
                                  "img.dependency.owner_heavyweight_governance",
                                  heavyweight_governance));
        HOLA_TRY(write_lifecycle_route_metadata(record.synthetic_id,
                                                "img.dependency",
                                                document.lifecycle_route()));
        HOLA_TRY(set_object_value(record.synthetic_id, "img.dependency.estimated_bytes",
                                  record.estimated_bytes));
        HOLA_TRY(set_object_value(record.synthetic_id, "img.dependency.reference_count",
                                  static_cast<i64>(record.reference_count)));
        HOLA_TRY(set_object_value(record.synthetic_id, "img.dependency.search_text",
                                  lower_copy(record.role + " " + record.locator + " " +
                                             record.version_label + " " +
                                             stable_id_to_string(record.object_id))));

        if (!record.object_id.is_nil() && asset_registry_ &&
            record.kind == DependencyKind::Asset) {
            if (const auto* asset = asset_registry_->find(record.object_id)) {
                HOLA_TRY(set_object_value(record.synthetic_id, "img.dependency.asset_name",
                                          asset->name));
                HOLA_TRY(set_object_value(record.synthetic_id, "img.dependency.asset_path",
                                          asset->source_path));
            }
        }
    }

    for (const auto& node : lineage.nodes) {
        append_unique_id(indexed_ids, node.synthetic_id);

        HOLA_TRY(set_object_value(node.synthetic_id, "img.lineage.object_type",
                                  std::string("image_document_lineage_node")));
        HOLA_TRY(set_object_value(node.synthetic_id, "img.lineage.owner_document_id",
                                  document_id));
        HOLA_TRY(set_object_value(node.synthetic_id, "img.lineage.project_id", project_id));
        HOLA_TRY(set_object_value(node.synthetic_id, "img.lineage.object_id",
                                  stable_id_to_string(node.object_id)));
        HOLA_TRY(set_object_value(node.synthetic_id, "img.lineage.kind",
                                  std::string(lineage_node_kind_name(node.kind))));
        HOLA_TRY(set_object_value(node.synthetic_id, "img.lineage.scope", node.scope));
        HOLA_TRY(set_object_value(node.synthetic_id, "img.lineage.label", node.label));
        HOLA_TRY(set_object_value(node.synthetic_id, "img.lineage.primary", node.primary));
        HOLA_TRY(set_object_value(node.synthetic_id, "img.lineage.terminal", node.terminal));
        HOLA_TRY(set_object_value(node.synthetic_id, "img.lineage.owner_document_state",
                                  state_name));
        HOLA_TRY(set_object_value(node.synthetic_id, "img.lineage.owner_governance_tier",
                                  governance_tier));
        HOLA_TRY(set_object_value(node.synthetic_id, "img.lineage.owner_governance_health",
                                  governance_health));
        HOLA_TRY(set_object_value(node.synthetic_id, "img.lineage.owner_export_ready",
                                  governance.export_ready));
        HOLA_TRY(set_object_value(node.synthetic_id,
                                  "img.lineage.owner_heavyweight_governance",
                                  heavyweight_governance));
        HOLA_TRY(write_lifecycle_route_metadata(node.synthetic_id,
                                                "img.lineage",
                                                document.lifecycle_route()));
        HOLA_TRY(set_object_value(node.synthetic_id, "img.lineage.search_text",
                                  lower_copy(build_lineage_node_search_text(document, node))));
    }

    for (const auto& edge : lineage.edges) {
        append_unique_id(indexed_ids, edge.synthetic_id);

        HOLA_TRY(set_object_value(edge.synthetic_id, "img.lineage_edge.object_type",
                                  std::string("image_document_lineage_edge")));
        HOLA_TRY(set_object_value(edge.synthetic_id, "img.lineage_edge.owner_document_id",
                                  document_id));
        HOLA_TRY(set_object_value(edge.synthetic_id, "img.lineage_edge.project_id", project_id));
        HOLA_TRY(set_object_value(edge.synthetic_id, "img.lineage_edge.from_node_id",
                                  stable_id_to_string(edge.from_node_id)));
        HOLA_TRY(set_object_value(edge.synthetic_id, "img.lineage_edge.to_node_id",
                                  stable_id_to_string(edge.to_node_id)));
        HOLA_TRY(set_object_value(edge.synthetic_id, "img.lineage_edge.kind",
                                  std::string(lineage_edge_kind_name(edge.kind))));
        HOLA_TRY(set_object_value(edge.synthetic_id, "img.lineage_edge.required",
                                  edge.required));
        HOLA_TRY(set_object_value(edge.synthetic_id, "img.lineage_edge.note", edge.note));
        HOLA_TRY(set_object_value(edge.synthetic_id, "img.lineage_edge.owner_document_state",
                                  state_name));
        HOLA_TRY(set_object_value(edge.synthetic_id, "img.lineage_edge.owner_governance_tier",
                                  governance_tier));
        HOLA_TRY(set_object_value(edge.synthetic_id, "img.lineage_edge.owner_governance_health",
                                  governance_health));
        HOLA_TRY(set_object_value(edge.synthetic_id, "img.lineage_edge.owner_export_ready",
                                  governance.export_ready));
        HOLA_TRY(set_object_value(edge.synthetic_id,
                                  "img.lineage_edge.owner_heavyweight_governance",
                                  heavyweight_governance));
        HOLA_TRY(write_lifecycle_route_metadata(edge.synthetic_id,
                                                "img.lineage_edge",
                                                document.lifecycle_route()));
        HOLA_TRY(set_object_value(edge.synthetic_id, "img.lineage_edge.search_text",
                                  lower_copy(build_lineage_edge_search_text(document,
                                                                           lineage,
                                                                           edge))));
    }

    {
        std::unique_lock lock(mutex_);
        indexed_object_ids_[document.id()] = std::move(indexed_ids);
    }

    return {};
}

} // namespace hola::img
