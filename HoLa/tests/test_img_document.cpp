#include "test_framework.h"

#include "hola/core/object_registry.h"
#define private public
#include "hola/img/document.h"
#undef private
#include "hola/img/document_workspace_bridge.h"
#include "hola/img/resolution.h"

#include <algorithm>
#include <variant>
#include <utility>

using namespace hola;
using namespace hola::img;

namespace {

DocumentResolution make_resolution(i32 dpi_x = 300,
                                   i32 dpi_y = 300,
                                   i32 par_num = 1,
                                   i32 par_den = 1) {
    DocumentResolution resolution;
    resolution.dpi_x = dpi_x;
    resolution.dpi_y = dpi_y;
    resolution.pixel_aspect_num = par_num;
    resolution.pixel_aspect_den = par_den;
    resolution.bit_depth = 8;
    resolution.pixel_format = PixelFormat::RGBA8;
    resolution.color_space = ColorSpace::sRGB;
    resolution.transfer = TransferFunction::sRGB;
    resolution.tiled_storage = false;
    resolution.tile_width = 0;
    resolution.tile_height = 0;
    resolution.premultiplied_alpha = true;
    return resolution;
}

node::ObjectLifecycleRoute make_test_route(const StableId& project_id,
                                           const StableId& timeline_id,
                                           const StableId& history_id,
                                           const StableId& delivery_id) {
    node::ObjectLifecycleRoute route;
    route.project = node::make_internal_anchor(
        node::ObjectKind::Project,
        project_id,
        "hola.project");
    route.timeline = node::make_internal_anchor(
        node::ObjectKind::Timeline,
        timeline_id,
        "hola.timeline");
    route.history = node::make_internal_anchor(
        node::ObjectKind::HistoryRecord,
        history_id,
        "hola.history");
    route.delivery = node::make_internal_anchor(
        node::ObjectKind::DeliveryPackage,
        delivery_id,
        "hola.delivery");
    return route;
}

DocumentSizeSemantics make_size_semantics(
    units::LengthUnit unit = units::LengthUnit::Inch,
    PixelGeometry geometry = PixelGeometry::Stored) {
    DocumentSizeSemantics semantics;
    semantics.default_length_unit = unit;
    semantics.default_measurement_geometry = geometry;
    return semantics;
}

CanvasRegion make_canvas(i32 x,
                         i32 y,
                         i32 width,
                         i32 height,
                         PixelRect crop = {},
                         PixelRect visible = {},
                         PixelRect export_region = {}) {
    CanvasRegion canvas;
    canvas.name = "Main";
    canvas.boundaries.canvas = PixelRect{x, y, width, height};
    canvas.boundaries.crop = crop;
    canvas.boundaries.visible = visible;
    canvas.boundaries.export_region = export_region;
    return canvas;
}

std::shared_ptr<ImageDocument> make_document() {
    ImageDocumentCreateInfo info;
    info.name = "Poster";
    info.resolution = make_resolution(200, 200, 4, 3);
    info.canvases.push_back(make_canvas(
        100,
        50,
        1000,
        500,
        PixelRect{150, 100, 400, 200},
        PixelRect{180, 120, 200, 100},
        PixelRect{200, 120, 300, 100}));

    auto result = ImageDocument::create(info);
    return result.ok() ? result.value() : nullptr;
}

Result<std::shared_ptr<ImageDocument>> deserialize_document_for_validation(
    const ImageDocument& document) {
    JsonWriter writer;
    auto status = document.serialize(writer);
    if (!status.ok()) {
        return status;
    }

    const auto json = writer.to_string();
    JsonReader reader(json);
    if (reader.next() != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("ImageDocument validation probe: expected object",
                                   "img.document.test");
    }
    return ImageDocument::deserialize(reader);
}

std::shared_ptr<ImageDocument> make_document_with_recovery_snapshot(const char* note) {
    auto document = make_document();
    if (document == nullptr) {
        return nullptr;
    }

    auto snapshot = document->create_recovery_snapshot(RecoveryReason::Checkpoint, note);
    return snapshot.ok() ? document : nullptr;
}

bool status_message_contains(const Status& status, const char* needle) {
    return status.message().find(needle) != std::string::npos;
}

ImageDocumentCreateInfo make_document_info(std::string name) {
    ImageDocumentCreateInfo info;
    info.name = std::move(name);
    info.resolution = make_resolution();
    info.canvases.push_back(make_canvas(0, 0, 256, 256));
    return info;
}

bool contains_document_id(const std::vector<std::shared_ptr<ImageDocument>>& documents,
                          ImageDocumentId id) {
    return std::any_of(documents.begin(), documents.end(),
                       [&](const std::shared_ptr<ImageDocument>& document) {
                           return document && document->id() == id;
                       });
}

bool contains_stable_id(const std::vector<StableId>& ids, const StableId& needle) {
    return std::find(ids.begin(), ids.end(), needle) != ids.end();
}

bool contains_version_id(const std::vector<DocumentVersionDescriptor>& versions,
                         const StableId& version_id) {
    return std::any_of(versions.begin(), versions.end(),
                       [&](const DocumentVersionDescriptor& version) {
                           return version.version_id == version_id;
                       });
}

const DocumentLineageNode* find_lineage_node(const DocumentLineageGraph& graph,
                                             const StableId& synthetic_id) {
    auto it = std::find_if(graph.nodes.begin(), graph.nodes.end(),
                           [&](const DocumentLineageNode& node) {
                               return node.synthetic_id == synthetic_id;
                           });
    return it == graph.nodes.end() ? nullptr : &(*it);
}

bool lineage_has_edge(const DocumentLineageGraph& graph,
                      LineageEdgeKind kind,
                      const StableId& from_object_id,
                      const StableId& to_object_id) {
    return std::any_of(graph.edges.begin(), graph.edges.end(),
                       [&](const DocumentLineageEdge& edge) {
                           if (edge.kind != kind) {
                               return false;
                           }
                           const auto* from_node = find_lineage_node(graph, edge.from_node_id);
                           const auto* to_node = find_lineage_node(graph, edge.to_node_id);
                           return from_node != nullptr &&
                                  to_node != nullptr &&
                                  from_node->object_id == from_object_id &&
                                  to_node->object_id == to_object_id;
                       });
}

bool metadata_string_contains(const std::shared_ptr<IMetadataStore>& metadata_store,
                              const StableId& object_id,
                              std::string_view key,
                              std::string_view needle) {
    if (!metadata_store) {
        return false;
    }
    auto value = metadata_store->get(object_id, key);
    if (!value.ok()) {
        return false;
    }
    const auto* text = std::get_if<std::string>(&value.value());
    if (text == nullptr) {
        return false;
    }
    return text->find(needle) != std::string::npos;
}

bool metadata_i64_equals(const std::shared_ptr<IMetadataStore>& metadata_store,
                         const StableId& object_id,
                         std::string_view key,
                         i64 expected) {
    if (!metadata_store) {
        return false;
    }
    auto value = metadata_store->get(object_id, key);
    if (!value.ok()) {
        return false;
    }
    const auto* integer = std::get_if<i64>(&value.value());
    return integer != nullptr && *integer == expected;
}

bool metadata_bool_equals(const std::shared_ptr<IMetadataStore>& metadata_store,
                          const StableId& object_id,
                          std::string_view key,
                          bool expected) {
    if (!metadata_store) {
        return false;
    }
    auto value = metadata_store->get(object_id, key);
    if (!value.ok()) {
        return false;
    }
    const auto* boolean = std::get_if<bool>(&value.value());
    return boolean != nullptr && *boolean == expected;
}

bool metadata_number_near(const std::shared_ptr<IMetadataStore>& metadata_store,
                          const StableId& object_id,
                          std::string_view key,
                          f64 expected,
                          f64 tolerance = 1e-6) {
    if (!metadata_store) {
        return false;
    }
    auto value = metadata_store->get(object_id, key);
    if (!value.ok()) {
        return false;
    }
    if (const auto* number = std::get_if<f64>(&value.value())) {
        return std::abs(*number - expected) <= tolerance;
    }
    if (const auto* integer = std::get_if<i64>(&value.value())) {
        return std::abs(static_cast<f64>(*integer) - expected) <= tolerance;
    }
    return false;
}

struct ObjectRegistryGuard {
    StableId id;

    ~ObjectRegistryGuard() {
        if (!id.is_nil()) {
            ObjectRegistry::instance().unregister(id);
        }
    }
};

} // namespace

TEST(img_document_measure_pixels_stored_inches) {
    const auto resolution = make_resolution(300, 300);
    const PixelSize size{3000, 1500};

    auto measured = measure_pixels(size, resolution, units::LengthUnit::Inch);
    ASSERT_TRUE(measured.ok());
    ASSERT_NEAR(measured.value().width, 10.0, 1e-6);
    ASSERT_NEAR(measured.value().height, 5.0, 1e-6);
    ASSERT_TRUE(measured.value().unit == units::LengthUnit::Inch);
    return true;
}

TEST(img_document_resolution_non_square_pixel_summary) {
    const auto resolution = make_resolution(300, 300, 4, 3);
    const PixelSize size{900, 600};

    auto metrics = summarize_resolution(size, resolution, units::LengthUnit::Inch);
    ASSERT_TRUE(metrics.ok());
    ASSERT_NEAR(metrics.value().pixel_aspect_ratio, 4.0 / 3.0, 1e-6);
    ASSERT_NEAR(metrics.value().display_width_pixels, 1200.0, 1e-6);
    ASSERT_NEAR(metrics.value().display_height_pixels, 600.0, 1e-6);
    ASSERT_NEAR(metrics.value().stored_size_in_unit.width, 3.0, 1e-6);
    ASSERT_NEAR(metrics.value().display_size_in_unit.width, 4.0, 1e-6);
    ASSERT_NEAR(metrics.value().display_aspect_ratio, 2.0, 1e-6);
    return true;
}

TEST(img_document_resolution_display_roundtrip) {
    const auto resolution = make_resolution(300, 300, 2, 1);
    const MeasuredSize display_size{4.0, 2.0, units::LengthUnit::Inch};

    auto pixels = measured_size_to_pixels(display_size, resolution, PixelGeometry::Display);
    ASSERT_TRUE(pixels.ok());
    ASSERT_EQ(pixels.value().width, 600);
    ASSERT_EQ(pixels.value().height, 600);

    auto measured = measure_pixels(
        pixels.value(), resolution, units::LengthUnit::Inch, PixelGeometry::Display);
    ASSERT_TRUE(measured.ok());
    ASSERT_NEAR(measured.value().width, 4.0, 1e-6);
    ASSERT_NEAR(measured.value().height, 2.0, 1e-6);
    return true;
}

TEST(img_document_extent_bridge_export_measurement) {
    auto document = make_document();
    ASSERT_TRUE(document != nullptr);

    auto crop_size = document_extent_size(*document, DocumentExtentKind::Crop);
    ASSERT_TRUE(crop_size.ok());
    ASSERT_EQ(crop_size.value().width, 400);
    ASSERT_EQ(crop_size.value().height, 200);

    auto export_size = measure_document_extent(
        *document,
        DocumentExtentKind::Export,
        units::LengthUnit::Inch,
        PixelGeometry::Stored);
    ASSERT_TRUE(export_size.ok());
    ASSERT_NEAR(export_size.value().width, 1.5, 1e-6);
    ASSERT_NEAR(export_size.value().height, 0.5, 1e-6);

    auto visible_metrics = summarize_document_resolution(
        *document,
        DocumentExtentKind::Visible,
        units::LengthUnit::Inch);
    ASSERT_TRUE(visible_metrics.ok());
    ASSERT_NEAR(visible_metrics.value().display_width_pixels, 266.6666667, 1e-4);
    ASSERT_NEAR(visible_metrics.value().stored_size_in_unit.width, 1.0, 1e-6);
    ASSERT_NEAR(visible_metrics.value().display_size_in_unit.width, 4.0 / 3.0, 1e-6);
    return true;
}

TEST(img_document_ruler_layout_pixel_ticks) {
    RulerLayoutRequest request;
    request.resolution = make_resolution(100, 100);
    request.axis = RulerAxis::Horizontal;
    request.unit = units::LengthUnit::Pixel;
    request.geometry = PixelGeometry::Stored;
    request.viewport_origin_pixels = 0.0;
    request.viewport_span_pixels = 1000.0;
    request.ruler_length_pixels = 500.0;
    request.minimum_major_tick_spacing = 100.0;
    request.max_major_ticks = 10;

    auto layout = build_ruler_layout(request);
    ASSERT_TRUE(layout.ok());
    ASSERT_NEAR(layout.value().major_step, 200.0, 1e-6);
    ASSERT_NEAR(layout.value().minor_step, 50.0, 1e-6);

    auto it = std::find_if(
        layout.value().ticks.begin(),
        layout.value().ticks.end(),
        [](const RulerTick& tick) {
            return tick.major && std::abs(tick.value - 600.0) < 1e-6;
        });
    ASSERT_TRUE(it != layout.value().ticks.end());
    ASSERT_NEAR(it->position_pixels, 300.0, 1e-6);
    ASSERT_EQ(it->label, "600");
    return true;
}

TEST(img_document_ruler_layout_display_inches) {
    RulerLayoutRequest request;
    request.resolution = make_resolution(300, 300, 2, 1);
    request.axis = RulerAxis::Horizontal;
    request.unit = units::LengthUnit::Inch;
    request.geometry = PixelGeometry::Display;
    request.viewport_origin_pixels = 0.0;
    request.viewport_span_pixels = 600.0;
    request.ruler_length_pixels = 600.0;
    request.minimum_major_tick_spacing = 100.0;
    request.max_major_ticks = 8;

    auto layout = build_ruler_layout(request);
    ASSERT_TRUE(layout.ok());
    ASSERT_NEAR(layout.value().start_value, 0.0, 1e-6);
    ASSERT_NEAR(layout.value().end_value, 4.0, 1e-6);
    ASSERT_NEAR(layout.value().major_step, 1.0, 1e-6);

    auto it = std::find_if(
        layout.value().ticks.begin(),
        layout.value().ticks.end(),
        [](const RulerTick& tick) {
            return tick.major && std::abs(tick.value - 2.0) < 1e-6;
        });
    ASSERT_TRUE(it != layout.value().ticks.end());
    ASSERT_NEAR(it->position_pixels, 300.0, 1e-6);
    ASSERT_EQ(it->label, "2");
    return true;
}

TEST(img_document_repository_search_by_ancestor_document_id) {
    ImageDocumentRepository repository;

    auto root = repository.create_document(make_document_info("Root"));
    ASSERT_TRUE(root.ok());

    auto child_info = make_document_info("Child");
    child_info.parent_document_id = root.value()->id();
    auto child = repository.create_document(child_info);
    ASSERT_TRUE(child.ok());

    auto grandchild_info = make_document_info("Grandchild");
    grandchild_info.parent_document_id = child.value()->id();
    grandchild_info.ancestor_document_ids.push_back(root.value()->id());
    auto grandchild = repository.create_document(grandchild_info);
    ASSERT_TRUE(grandchild.ok());

    ImageDocumentQuery query;
    query.ancestor_document_id = root.value()->id();

    const auto results = repository.search(query);
    ASSERT_EQ(results.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(results, grandchild.value()->id()));
    ASSERT_TRUE(!contains_document_id(results, child.value()->id()));
    return true;
}

TEST(img_document_repository_search_by_descendant_document_id) {
    ImageDocumentRepository repository;

    auto root = repository.create_document(make_document_info("Root"));
    ASSERT_TRUE(root.ok());

    auto child_info = make_document_info("Child");
    child_info.parent_document_id = root.value()->id();
    auto child = repository.create_document(child_info);
    ASSERT_TRUE(child.ok());

    auto grandchild_info = make_document_info("Grandchild");
    grandchild_info.parent_document_id = child.value()->id();
    grandchild_info.ancestor_document_ids.push_back(root.value()->id());
    auto grandchild = repository.create_document(grandchild_info);
    ASSERT_TRUE(grandchild.ok());

    ImageDocumentQuery query;
    query.descendant_document_id = grandchild.value()->id();

    const auto results = repository.search(query);
    ASSERT_EQ(results.size(), static_cast<size_t>(2));
    ASSERT_TRUE(contains_document_id(results, root.value()->id()));
    ASSERT_TRUE(contains_document_id(results, child.value()->id()));
    ASSERT_TRUE(!contains_document_id(results, grandchild.value()->id()));
    return true;
}

TEST(img_document_repository_search_by_canvas_source) {
    ImageDocumentRepository repository;

    const StableId matching_asset_id = StableId::generate();
    const SourceFrameId matching_frame_id = SourceFrameId::generate();
    const SourceVersionId matching_version_id = SourceVersionId::generate();

    auto canvas_match_info = make_document_info("CanvasMatch");
    canvas_match_info.canvases[0].source_asset_id = StableId::generate();
    canvas_match_info.canvases.push_back(make_canvas(32, 32, 128, 128));
    canvas_match_info.canvases.back().source_asset_id = matching_asset_id;
    canvas_match_info.canvases.back().source_frame_id = matching_frame_id;
    canvas_match_info.canvases.back().source_version_id = matching_version_id;
    auto canvas_match = repository.create_document(canvas_match_info);
    ASSERT_TRUE(canvas_match.ok());

    auto genealogy_only_info = make_document_info("GenealogyOnly");
    genealogy_only_info.source_asset_id = matching_asset_id;
    auto genealogy_only = repository.create_document(genealogy_only_info);
    ASSERT_TRUE(genealogy_only.ok());

    auto other_canvas_info = make_document_info("OtherCanvas");
    other_canvas_info.canvases[0].source_asset_id = StableId::generate();
    other_canvas_info.canvases[0].source_frame_id = SourceFrameId::generate();
    other_canvas_info.canvases[0].source_version_id = SourceVersionId::generate();
    auto other_canvas = repository.create_document(other_canvas_info);
    ASSERT_TRUE(other_canvas.ok());

    ImageDocumentQuery asset_query;
    asset_query.canvas_source_asset_id = matching_asset_id;
    const auto asset_results = repository.search(asset_query);
    ASSERT_EQ(asset_results.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(asset_results, canvas_match.value()->id()));
    ASSERT_TRUE(!contains_document_id(asset_results, genealogy_only.value()->id()));

    ImageDocumentQuery frame_query;
    frame_query.canvas_source_frame_id = matching_frame_id;
    const auto frame_results = repository.search(frame_query);
    ASSERT_EQ(frame_results.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(frame_results, canvas_match.value()->id()));

    ImageDocumentQuery version_query;
    version_query.canvas_source_version_id = matching_version_id;
    const auto version_results = repository.search(version_query);
    ASSERT_EQ(version_results.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(version_results, canvas_match.value()->id()));

    ImageDocumentQuery combined_query;
    combined_query.canvas_source_asset_id = matching_asset_id;
    combined_query.canvas_source_frame_id = matching_frame_id;
    combined_query.canvas_source_version_id = matching_version_id;
    const auto combined_results = repository.search(combined_query);
    ASSERT_EQ(combined_results.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(combined_results, canvas_match.value()->id()));
    ASSERT_TRUE(!contains_document_id(combined_results, other_canvas.value()->id()));

    return true;
}

TEST(img_document_repository_search_by_resolution_metadata_query) {
    auto metadata_store = std::make_shared<InMemoryMetadataStore>();
    ImageDocumentRepository repository(metadata_store, nullptr);

    auto tiled_info = make_document_info("Tiled Plate");
    tiled_info.resolution = make_resolution(300, 300);
    tiled_info.resolution.pixel_format = PixelFormat::RGBA16F;
    tiled_info.resolution.bit_depth = 16;
    tiled_info.resolution.tiled_storage = true;
    tiled_info.resolution.tile_width = 512;
    tiled_info.resolution.tile_height = 512;
    auto tiled_plate = repository.create_document(tiled_info);
    ASSERT_TRUE(tiled_plate.ok());

    auto proxy_info = make_document_info("Proxy Plate");
    proxy_info.resolution = make_resolution(144, 144);
    proxy_info.resolution.pixel_format = PixelFormat::RGBA16F;
    proxy_info.resolution.bit_depth = 16;
    proxy_info.resolution.tiled_storage = true;
    proxy_info.resolution.tile_width = 256;
    proxy_info.resolution.tile_height = 256;
    auto proxy_plate = repository.create_document(proxy_info);
    ASSERT_TRUE(proxy_plate.ok());

    auto matte_info = make_document_info("Matte");
    matte_info.resolution = make_resolution(300, 300);
    matte_info.resolution.pixel_format = PixelFormat::RGBA16F;
    matte_info.resolution.bit_depth = 16;
    matte_info.resolution.tiled_storage = false;
    matte_info.resolution.premultiplied_alpha = false;
    matte_info.resolution.tile_width = 0;
    matte_info.resolution.tile_height = 0;
    auto matte = repository.create_document(matte_info);
    ASSERT_TRUE(matte.ok());

    MetadataObjectQuery metadata_query;
    metadata_query.exact_matches.push_back(
        MetadataExactMatch{"img.document.object_type", std::string("image_document")});
    metadata_query.exact_matches.push_back(
        MetadataExactMatch{"img.document.pixel_format",
                           static_cast<i64>(PixelFormat::RGBA16F)});
    metadata_query.numeric_range_matches.push_back(
        MetadataNumericRangeMatch{"img.document.dpi_x",
                                  MetadataNumericRange{250.0, 320.0}});
    metadata_query.numeric_range_matches.push_back(
        MetadataNumericRangeMatch{"img.document.dpi_y",
                                  MetadataNumericRange{250.0, 320.0}});
    metadata_query.numeric_range_matches.push_back(
        MetadataNumericRangeMatch{"img.document.tile_width",
                                  MetadataNumericRange{512.0, 512.0}});
    metadata_query.numeric_range_matches.push_back(
        MetadataNumericRangeMatch{"img.document.tile_height",
                                  MetadataNumericRange{512.0, 512.0}});

    auto metadata_hits = query_metadata_objects(*metadata_store, metadata_query);
    ASSERT_TRUE(metadata_hits.ok());
    ASSERT_EQ(metadata_hits.value().size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_stable_id(metadata_hits.value(), tiled_plate.value()->id().raw()));
    ASSERT_TRUE(!contains_stable_id(metadata_hits.value(), proxy_plate.value()->id().raw()));
    ASSERT_TRUE(!contains_stable_id(metadata_hits.value(), matte.value()->id().raw()));

    ImageDocumentQuery query;
    query.dpi_x_range.minimum = 250.0;
    query.dpi_x_range.maximum = 320.0;
    query.dpi_y_range.minimum = 250.0;
    query.dpi_y_range.maximum = 320.0;
    query.pixel_format = PixelFormat::RGBA16F;
    query.tile_width_range.minimum = 512.0;
    query.tile_width_range.maximum = 512.0;
    query.tile_height_range.minimum = 512.0;
    query.tile_height_range.maximum = 512.0;

    const auto results = repository.search(query);
    ASSERT_EQ(results.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(results, tiled_plate.value()->id()));
    ASSERT_TRUE(!contains_document_id(results, proxy_plate.value()->id()));
    ASSERT_TRUE(!contains_document_id(results, matte.value()->id()));

    MetadataObjectQuery untiled_metadata_query;
    untiled_metadata_query.exact_matches.push_back(
        MetadataExactMatch{"img.document.object_type", std::string("image_document")});
    untiled_metadata_query.exact_matches.push_back(
        MetadataExactMatch{"img.document.pixel_format",
                           static_cast<i64>(PixelFormat::RGBA16F)});
    untiled_metadata_query.exact_matches.push_back(
        MetadataExactMatch{"img.document.tiled_storage", false});

    auto untiled_metadata_hits = query_metadata_objects(*metadata_store, untiled_metadata_query);
    ASSERT_TRUE(untiled_metadata_hits.ok());
    ASSERT_EQ(untiled_metadata_hits.value().size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_stable_id(untiled_metadata_hits.value(), matte.value()->id().raw()));
    ASSERT_TRUE(!contains_stable_id(untiled_metadata_hits.value(), tiled_plate.value()->id().raw()));
    ASSERT_TRUE(!contains_stable_id(untiled_metadata_hits.value(), proxy_plate.value()->id().raw()));

    ImageDocumentQuery untiled_query;
    untiled_query.pixel_format = PixelFormat::RGBA16F;
    untiled_query.tiled_storage = false;

    const auto untiled_results = repository.search(untiled_query);
    ASSERT_EQ(untiled_results.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(untiled_results, matte.value()->id()));
    ASSERT_TRUE(!contains_document_id(untiled_results, tiled_plate.value()->id()));
    ASSERT_TRUE(!contains_document_id(untiled_results, proxy_plate.value()->id()));

    MetadataObjectQuery unpremultiplied_metadata_query;
    unpremultiplied_metadata_query.exact_matches.push_back(
        MetadataExactMatch{"img.document.object_type", std::string("image_document")});
    unpremultiplied_metadata_query.exact_matches.push_back(
        MetadataExactMatch{"img.document.premultiplied_alpha", false});

    auto unpremultiplied_metadata_hits =
        query_metadata_objects(*metadata_store, unpremultiplied_metadata_query);
    ASSERT_TRUE(unpremultiplied_metadata_hits.ok());
    ASSERT_EQ(unpremultiplied_metadata_hits.value().size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_stable_id(unpremultiplied_metadata_hits.value(),
                                   matte.value()->id().raw()));
    ASSERT_TRUE(!contains_stable_id(unpremultiplied_metadata_hits.value(),
                                    tiled_plate.value()->id().raw()));
    ASSERT_TRUE(!contains_stable_id(unpremultiplied_metadata_hits.value(),
                                    proxy_plate.value()->id().raw()));

    ImageDocumentQuery unpremultiplied_query;
    unpremultiplied_query.premultiplied_alpha = false;

    const auto unpremultiplied_results = repository.search(unpremultiplied_query);
    ASSERT_EQ(unpremultiplied_results.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(unpremultiplied_results, matte.value()->id()));
    ASSERT_TRUE(!contains_document_id(unpremultiplied_results, tiled_plate.value()->id()));
    ASSERT_TRUE(!contains_document_id(unpremultiplied_results, proxy_plate.value()->id()));
    return true;
}

TEST(img_document_repository_indexes_pixel_aspect_metadata_query) {
    auto metadata_store = std::make_shared<InMemoryMetadataStore>();
    ImageDocumentRepository indexed_repository(metadata_store, nullptr);

    auto wide_info = make_document_info("Wide Pixels");
    wide_info.resolution = make_resolution(300, 300, 4, 3);
    auto wide = indexed_repository.create_document(wide_info);
    ASSERT_TRUE(wide.ok());

    auto square_info = make_document_info("Square Pixels");
    square_info.resolution = make_resolution(300, 300, 1, 1);
    auto square = indexed_repository.create_document(square_info);
    ASSERT_TRUE(square.ok());

    auto tall_info = make_document_info("Tall Pixels");
    tall_info.resolution = make_resolution(300, 300, 3, 4);
    auto tall = indexed_repository.create_document(tall_info);
    ASSERT_TRUE(tall.ok());

    MetadataObjectQuery metadata_query;
    metadata_query.exact_matches.push_back(
        MetadataExactMatch{"img.document.object_type", std::string("image_document")});
    metadata_query.numeric_range_matches.push_back(
        MetadataNumericRangeMatch{"img.document.pixel_aspect_num",
                                  MetadataNumericRange{3.5, 4.5}});
    metadata_query.numeric_range_matches.push_back(
        MetadataNumericRangeMatch{"img.document.pixel_aspect_den",
                                  MetadataNumericRange{2.5, 3.5}});

    auto metadata_hits = query_metadata_objects(*metadata_store, metadata_query);
    ASSERT_TRUE(metadata_hits.ok());
    ASSERT_EQ(metadata_hits.value().size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_stable_id(metadata_hits.value(), wide.value()->id().raw()));
    ASSERT_TRUE(!contains_stable_id(metadata_hits.value(), square.value()->id().raw()));
    ASSERT_TRUE(!contains_stable_id(metadata_hits.value(), tall.value()->id().raw()));
    return true;
}

TEST(img_document_repository_search_by_color_space_query) {
    auto metadata_store = std::make_shared<InMemoryMetadataStore>();
    ImageDocumentRepository repository(metadata_store, nullptr);

    auto scene_linear_info = make_document_info("Scene Linear");
    scene_linear_info.resolution.pixel_format = PixelFormat::RGBA16F;
    scene_linear_info.resolution.bit_depth = 16;
    scene_linear_info.resolution.color_space = ColorSpace::ACEScg;
    scene_linear_info.resolution.transfer = TransferFunction::Linear;
    auto scene_linear = repository.create_document(scene_linear_info);
    ASSERT_TRUE(scene_linear.ok());

    auto display_info = make_document_info("Display Plate");
    display_info.resolution.pixel_format = PixelFormat::RGBA16F;
    display_info.resolution.bit_depth = 16;
    display_info.resolution.color_space = ColorSpace::sRGB;
    display_info.resolution.transfer = TransferFunction::sRGB;
    auto display_plate = repository.create_document(display_info);
    ASSERT_TRUE(display_plate.ok());

    MetadataObjectQuery metadata_query;
    metadata_query.exact_matches.push_back(
        MetadataExactMatch{"img.document.object_type", std::string("image_document")});
    metadata_query.exact_matches.push_back(
        MetadataExactMatch{"img.document.color_space",
                           static_cast<i64>(ColorSpace::ACEScg)});

    auto metadata_hits = query_metadata_objects(*metadata_store, metadata_query);
    ASSERT_TRUE(metadata_hits.ok());
    ASSERT_EQ(metadata_hits.value().size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_stable_id(metadata_hits.value(), scene_linear.value()->id().raw()));
    ASSERT_TRUE(!contains_stable_id(metadata_hits.value(), display_plate.value()->id().raw()));

    ImageDocumentQuery query;
    query.color_space = ColorSpace::ACEScg;

    const auto results = repository.search(query);
    ASSERT_EQ(results.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(results, scene_linear.value()->id()));
    ASSERT_TRUE(!contains_document_id(results, display_plate.value()->id()));

    ImageDocumentRepository fallback_repository(nullptr, nullptr);
    auto fallback_scene_linear = fallback_repository.create_document(scene_linear_info);
    auto fallback_display = fallback_repository.create_document(display_info);
    ASSERT_TRUE(fallback_scene_linear.ok());
    ASSERT_TRUE(fallback_display.ok());

    const auto fallback_results = fallback_repository.search(query);
    ASSERT_EQ(fallback_results.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(fallback_results, fallback_scene_linear.value()->id()));
    ASSERT_TRUE(!contains_document_id(fallback_results, fallback_display.value()->id()));
    return true;
}

TEST(img_document_repository_search_by_color_space_and_transfer_name_text) {
    auto metadata_store = std::make_shared<InMemoryMetadataStore>();
    ImageDocumentRepository repository(metadata_store, nullptr);

    auto scene_linear_info = make_document_info("Plate A");
    scene_linear_info.resolution.pixel_format = PixelFormat::RGBA16F;
    scene_linear_info.resolution.bit_depth = 16;
    scene_linear_info.resolution.color_space = ColorSpace::ACEScg;
    scene_linear_info.resolution.transfer = TransferFunction::Linear;
    auto scene_linear = repository.create_document(scene_linear_info);
    ASSERT_TRUE(scene_linear.ok());

    auto display_info = make_document_info("Plate B");
    display_info.resolution.pixel_format = PixelFormat::RGBA16F;
    display_info.resolution.bit_depth = 16;
    display_info.resolution.color_space = ColorSpace::sRGB;
    display_info.resolution.transfer = TransferFunction::sRGB;
    auto display_plate = repository.create_document(display_info);
    ASSERT_TRUE(display_plate.ok());

    MetadataObjectQuery metadata_query;
    metadata_query.exact_matches.push_back(
        MetadataExactMatch{"img.document.object_type", std::string("image_document")});
    metadata_query.exact_matches.push_back(
        MetadataExactMatch{"img.document.color_space_name", std::string("ACEScg")});
    metadata_query.exact_matches.push_back(
        MetadataExactMatch{"img.document.transfer_name", std::string("Linear")});

    auto metadata_hits = query_metadata_objects(*metadata_store, metadata_query);
    ASSERT_TRUE(metadata_hits.ok());
    ASSERT_EQ(metadata_hits.value().size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_stable_id(metadata_hits.value(), scene_linear.value()->id().raw()));
    ASSERT_TRUE(!contains_stable_id(metadata_hits.value(), display_plate.value()->id().raw()));

    ImageDocumentQuery query;
    query.text = "acescg linear";

    const auto results = repository.search(query);
    ASSERT_EQ(results.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(results, scene_linear.value()->id()));
    ASSERT_TRUE(!contains_document_id(results, display_plate.value()->id()));
    return true;
}

TEST(img_document_repository_search_by_pixel_format_name_text) {
    auto metadata_store = std::make_shared<InMemoryMetadataStore>();
    ImageDocumentRepository repository(metadata_store, nullptr);

    auto rgba16_info = make_document_info("FloatPlate");
    rgba16_info.resolution.pixel_format = PixelFormat::RGBA16F;
    rgba16_info.resolution.bit_depth = 16;
    rgba16_info.resolution.tiled_storage = true;
    rgba16_info.resolution.tile_width = 256;
    rgba16_info.resolution.tile_height = 256;
    auto rgba16_document = repository.create_document(rgba16_info);
    ASSERT_TRUE(rgba16_document.ok());

    auto rgba8_info = make_document_info("PreviewPlate");
    rgba8_info.resolution.pixel_format = PixelFormat::RGBA8;
    auto rgba8_document = repository.create_document(rgba8_info);
    ASSERT_TRUE(rgba8_document.ok());

    ImageDocumentQuery query;
    query.text = "rgba16f";

    const auto results = repository.search(query);
    ASSERT_TRUE(contains_document_id(results, rgba16_document.value()->id()));
    ASSERT_TRUE(!contains_document_id(results, rgba8_document.value()->id()));
    ASSERT_EQ(results.size(), static_cast<size_t>(1));
    return true;
}

TEST(img_document_size_semantics_roundtrip_recovery_and_repository_search) {
    auto metadata_store = std::make_shared<InMemoryMetadataStore>();
    ImageDocumentRepository repository(metadata_store, nullptr);

    ImageDocumentCreateInfo info;
    info.name = "PrintSemantics";
    info.resolution = make_resolution(300, 150, 2, 1);
    info.size_semantics = make_size_semantics(units::LengthUnit::Millimeter,
                                              PixelGeometry::Stored);
    info.canvases.push_back(make_canvas(0,
                                        0,
                                        600,
                                        300,
                                        PixelRect{50, 25, 450, 200},
                                        {},
                                        PixelRect{75, 35, 300, 100}));

    auto document_result = repository.create_document(info);
    ASSERT_TRUE(document_result.ok());
    auto document = document_result.value();

    ASSERT_EQ(document->size_semantics().default_length_unit,
              units::LengthUnit::Millimeter);
    ASSERT_EQ(document->size_semantics().default_measurement_geometry,
              PixelGeometry::Stored);
    ASSERT_TRUE(metadata_i64_equals(
        metadata_store,
        document->id().raw(),
        "img.document.size_semantics.default_length_unit",
        static_cast<i64>(units::LengthUnit::Millimeter)));
    ASSERT_TRUE(metadata_i64_equals(
        metadata_store,
        document->id().raw(),
        "img.document.size_semantics.default_measurement_geometry",
        static_cast<i64>(PixelGeometry::Stored)));
    ASSERT_TRUE(metadata_number_near(metadata_store,
                                     document->id().raw(),
                                     "img.document.canvas_print_width",
                                     50.8,
                                     1e-4));
    ASSERT_TRUE(metadata_number_near(metadata_store,
                                     document->id().raw(),
                                     "img.document.canvas_print_height",
                                     50.8,
                                     1e-4));
    ASSERT_TRUE(metadata_number_near(metadata_store,
                                     document->id().raw(),
                                     "img.document.crop_print_width",
                                     38.1,
                                     1e-4));
    ASSERT_TRUE(metadata_number_near(metadata_store,
                                     document->id().raw(),
                                     "img.document.crop_print_height",
                                     33.8666666667,
                                     1e-4));
    ASSERT_TRUE(metadata_number_near(metadata_store,
                                     document->id().raw(),
                                     "img.document.visible_print_width",
                                     38.1,
                                     1e-4));
    ASSERT_TRUE(metadata_number_near(metadata_store,
                                     document->id().raw(),
                                     "img.document.visible_print_height",
                                     33.8666666667,
                                     1e-4));
    ASSERT_TRUE(metadata_number_near(metadata_store,
                                     document->id().raw(),
                                     "img.document.export_print_width",
                                     25.4,
                                     1e-4));
    ASSERT_TRUE(metadata_number_near(metadata_store,
                                     document->id().raw(),
                                     "img.document.export_print_height",
                                     16.9333333333,
                                     1e-4));

    auto baseline_snapshot = repository.checkpoint(document->id(),
                                                   RecoveryReason::Checkpoint,
                                                   "size semantics baseline");
    ASSERT_TRUE(baseline_snapshot.ok());
    ASSERT_EQ(baseline_snapshot.value().size_semantics.default_length_unit,
              units::LengthUnit::Millimeter);
    ASSERT_EQ(baseline_snapshot.value().size_semantics.default_measurement_geometry,
              PixelGeometry::Stored);
    ASSERT_TRUE(metadata_i64_equals(
        metadata_store,
        baseline_snapshot.value().id.raw(),
        "img.snapshot.size_semantics.default_length_unit",
        static_cast<i64>(units::LengthUnit::Millimeter)));
    ASSERT_TRUE(metadata_i64_equals(
        metadata_store,
        baseline_snapshot.value().id.raw(),
        "img.snapshot.size_semantics.default_measurement_geometry",
        static_cast<i64>(PixelGeometry::Stored)));
    ASSERT_TRUE(metadata_number_near(metadata_store,
                                     baseline_snapshot.value().id.raw(),
                                     "img.snapshot.canvas_print_width",
                                     50.8,
                                     1e-4));
    ASSERT_TRUE(metadata_number_near(metadata_store,
                                     baseline_snapshot.value().id.raw(),
                                     "img.snapshot.visible_print_width",
                                     38.1,
                                     1e-4));
    ASSERT_TRUE(metadata_number_near(metadata_store,
                                     baseline_snapshot.value().id.raw(),
                                     "img.snapshot.visible_print_height",
                                     33.8666666667,
                                     1e-4));

    auto roundtrip = deserialize_document_for_validation(*document);
    ASSERT_TRUE(roundtrip.ok());
    ASSERT_EQ(roundtrip.value()->size_semantics().default_length_unit,
              units::LengthUnit::Millimeter);
    ASSERT_EQ(roundtrip.value()->size_semantics().default_measurement_geometry,
              PixelGeometry::Stored);
    ASSERT_EQ(roundtrip.value()->recovery_snapshots().size(), static_cast<size_t>(1));
    ASSERT_EQ(roundtrip.value()->recovery_snapshots()[0].size_semantics.default_length_unit,
              units::LengthUnit::Millimeter);
    ASSERT_EQ(
        roundtrip.value()->recovery_snapshots()[0].size_semantics.default_measurement_geometry,
        PixelGeometry::Stored);

    const auto updated_semantics = make_size_semantics(units::LengthUnit::Inch,
                                                       PixelGeometry::Display);
    ASSERT_TRUE(document->set_size_semantics(updated_semantics).ok());
    ASSERT_EQ(document->journal().back().action, "size_semantics");
    ASSERT_TRUE(repository.upsert(document).ok());

    ASSERT_EQ(document->size_semantics().default_length_unit, units::LengthUnit::Inch);
    ASSERT_EQ(document->size_semantics().default_measurement_geometry,
              PixelGeometry::Display);
    ASSERT_TRUE(metadata_i64_equals(
        metadata_store,
        document->id().raw(),
        "img.document.size_semantics.default_length_unit",
        static_cast<i64>(units::LengthUnit::Inch)));
    ASSERT_TRUE(metadata_i64_equals(
        metadata_store,
        document->id().raw(),
        "img.document.size_semantics.default_measurement_geometry",
        static_cast<i64>(PixelGeometry::Display)));
    ASSERT_TRUE(metadata_number_near(metadata_store,
                                     document->id().raw(),
                                     "img.document.canvas_print_width",
                                     4.0,
                                     1e-6));
    ASSERT_TRUE(metadata_number_near(metadata_store,
                                     document->id().raw(),
                                     "img.document.canvas_print_height",
                                     2.0,
                                     1e-6));
    ASSERT_TRUE(metadata_number_near(metadata_store,
                                     document->id().raw(),
                                     "img.document.crop_print_width",
                                     3.0,
                                     1e-6));
    ASSERT_TRUE(metadata_number_near(metadata_store,
                                     document->id().raw(),
                                     "img.document.crop_print_height",
                                     1.3333333333,
                                     1e-6));
    ASSERT_TRUE(metadata_number_near(metadata_store,
                                     document->id().raw(),
                                     "img.document.visible_print_width",
                                     3.0,
                                     1e-6));
    ASSERT_TRUE(metadata_number_near(metadata_store,
                                     document->id().raw(),
                                     "img.document.visible_print_height",
                                     1.3333333333,
                                     1e-6));
    ASSERT_TRUE(metadata_number_near(metadata_store,
                                     document->id().raw(),
                                     "img.document.export_print_width",
                                     2.0,
                                     1e-6));
    ASSERT_TRUE(metadata_number_near(metadata_store,
                                     document->id().raw(),
                                     "img.document.export_print_height",
                                     0.6666666667,
                                     1e-6));

    ImageDocumentQuery geometry_query;
    geometry_query.default_measurement_geometry = PixelGeometry::Display;
    const auto geometry_results = repository.search(geometry_query);
    ASSERT_EQ(geometry_results.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(geometry_results, document->id()));

    ImageDocumentQuery display_query;
    display_query.default_length_unit = units::LengthUnit::Inch;
    display_query.default_measurement_geometry = PixelGeometry::Display;
    display_query.canvas_print_width_range = MetadataNumericRange{3.9, 4.1};
    display_query.canvas_print_height_range = MetadataNumericRange{1.9, 2.1};
    const auto display_results = repository.search(display_query);
    ASSERT_EQ(display_results.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(display_results, document->id()));

    ImageDocumentQuery crop_query;
    crop_query.default_length_unit = units::LengthUnit::Inch;
    crop_query.default_measurement_geometry = PixelGeometry::Display;
    crop_query.crop_print_width_range = MetadataNumericRange{2.9, 3.1};
    crop_query.crop_print_height_range = MetadataNumericRange{1.32, 1.34};
    const auto crop_results = repository.search(crop_query);
    ASSERT_EQ(crop_results.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(crop_results, document->id()));

    ImageDocumentQuery visible_query;
    visible_query.default_length_unit = units::LengthUnit::Inch;
    visible_query.default_measurement_geometry = PixelGeometry::Display;
    visible_query.visible_print_width_range = MetadataNumericRange{2.9, 3.1};
    visible_query.visible_print_height_range = MetadataNumericRange{1.32, 1.34};
    const auto visible_results = repository.search(visible_query);
    ASSERT_EQ(visible_results.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(visible_results, document->id()));

    ImageDocumentQuery export_query;
    export_query.default_length_unit = units::LengthUnit::Inch;
    export_query.default_measurement_geometry = PixelGeometry::Display;
    export_query.export_print_width_range = MetadataNumericRange{1.9, 2.1};
    export_query.export_print_height_range = MetadataNumericRange{0.66, 0.67};
    const auto export_results = repository.search(export_query);
    ASSERT_EQ(export_results.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(export_results, document->id()));

    ASSERT_TRUE(repository.restore(document->id(),
                                   baseline_snapshot.value().id,
                                   "restore-bot").ok());

    document = repository.find(document->id());
    ASSERT_TRUE(document != nullptr);
    ASSERT_EQ(document->size_semantics().default_length_unit,
              units::LengthUnit::Millimeter);
    ASSERT_EQ(document->size_semantics().default_measurement_geometry,
              PixelGeometry::Stored);
    ASSERT_EQ(document->journal().back().action, "restore");
    ASSERT_TRUE(metadata_i64_equals(
        metadata_store,
        document->id().raw(),
        "img.document.size_semantics.default_length_unit",
        static_cast<i64>(units::LengthUnit::Millimeter)));
    ASSERT_TRUE(metadata_i64_equals(
        metadata_store,
        document->id().raw(),
        "img.document.size_semantics.default_measurement_geometry",
        static_cast<i64>(PixelGeometry::Stored)));
    ASSERT_TRUE(metadata_number_near(metadata_store,
                                     document->id().raw(),
                                     "img.document.canvas_print_width",
                                     50.8,
                                     1e-4));
    ASSERT_TRUE(metadata_number_near(metadata_store,
                                     document->id().raw(),
                                     "img.document.canvas_print_height",
                                     50.8,
                                     1e-4));
    ASSERT_TRUE(metadata_number_near(metadata_store,
                                     document->id().raw(),
                                     "img.document.crop_print_width",
                                     38.1,
                                     1e-4));
    ASSERT_TRUE(metadata_number_near(metadata_store,
                                     document->id().raw(),
                                     "img.document.crop_print_height",
                                     33.8666666667,
                                     1e-4));
    ASSERT_TRUE(metadata_number_near(metadata_store,
                                     document->id().raw(),
                                     "img.document.visible_print_width",
                                     38.1,
                                     1e-4));
    ASSERT_TRUE(metadata_number_near(metadata_store,
                                     document->id().raw(),
                                     "img.document.visible_print_height",
                                     33.8666666667,
                                     1e-4));
    ASSERT_TRUE(metadata_number_near(metadata_store,
                                     document->id().raw(),
                                     "img.document.export_print_width",
                                     25.4,
                                     1e-4));
    ASSERT_TRUE(metadata_number_near(metadata_store,
                                     document->id().raw(),
                                     "img.document.export_print_height",
                                     16.9333333333,
                                     1e-4));

    auto restored_roundtrip = deserialize_document_for_validation(*document);
    ASSERT_TRUE(restored_roundtrip.ok());
    ASSERT_EQ(restored_roundtrip.value()->size_semantics().default_length_unit,
              units::LengthUnit::Millimeter);
    ASSERT_EQ(restored_roundtrip.value()->size_semantics().default_measurement_geometry,
              PixelGeometry::Stored);

    auto restored_snapshot = repository.find_recovery_snapshot(baseline_snapshot.value().id);
    ASSERT_TRUE(restored_snapshot.ok());
    ASSERT_EQ(restored_snapshot.value().state, RecoveryState::Restored);
    ASSERT_EQ(restored_snapshot.value().size_semantics.default_length_unit,
              units::LengthUnit::Millimeter);

    ImageDocumentQuery stored_geometry_query;
    stored_geometry_query.default_measurement_geometry = PixelGeometry::Stored;
    const auto stored_geometry_results = repository.search(stored_geometry_query);
    ASSERT_EQ(stored_geometry_results.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(stored_geometry_results, document->id()));

    ImageDocumentQuery millimeter_query;
    millimeter_query.default_length_unit = units::LengthUnit::Millimeter;
    millimeter_query.default_measurement_geometry = PixelGeometry::Stored;
    millimeter_query.canvas_print_width_range = MetadataNumericRange{50.7, 50.9};
    millimeter_query.canvas_print_height_range = MetadataNumericRange{50.7, 50.9};
    const auto millimeter_results = repository.search(millimeter_query);
    ASSERT_EQ(millimeter_results.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(millimeter_results, document->id()));

    ImageDocumentQuery millimeter_crop_query;
    millimeter_crop_query.default_length_unit = units::LengthUnit::Millimeter;
    millimeter_crop_query.default_measurement_geometry = PixelGeometry::Stored;
    millimeter_crop_query.crop_print_width_range = MetadataNumericRange{38.0, 38.2};
    millimeter_crop_query.crop_print_height_range = MetadataNumericRange{33.8, 33.9};
    const auto millimeter_crop_results = repository.search(millimeter_crop_query);
    ASSERT_EQ(millimeter_crop_results.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(millimeter_crop_results, document->id()));

    ImageDocumentQuery millimeter_visible_query;
    millimeter_visible_query.default_length_unit = units::LengthUnit::Millimeter;
    millimeter_visible_query.default_measurement_geometry = PixelGeometry::Stored;
    millimeter_visible_query.visible_print_width_range = MetadataNumericRange{38.0, 38.2};
    millimeter_visible_query.visible_print_height_range = MetadataNumericRange{33.8, 33.9};
    const auto millimeter_visible_results = repository.search(millimeter_visible_query);
    ASSERT_EQ(millimeter_visible_results.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(millimeter_visible_results, document->id()));

    ImageDocumentQuery millimeter_export_query;
    millimeter_export_query.default_length_unit = units::LengthUnit::Millimeter;
    millimeter_export_query.default_measurement_geometry = PixelGeometry::Stored;
    millimeter_export_query.export_print_width_range = MetadataNumericRange{25.3, 25.5};
    millimeter_export_query.export_print_height_range = MetadataNumericRange{16.9, 17.0};
    const auto millimeter_export_results = repository.search(millimeter_export_query);
    ASSERT_EQ(millimeter_export_results.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(millimeter_export_results, document->id()));

    const auto display_geometry_results_after_restore = repository.search(geometry_query);
    ASSERT_EQ(display_geometry_results_after_restore.size(), static_cast<size_t>(0));

    const auto inch_results = repository.search(display_query);
    ASSERT_EQ(inch_results.size(), static_cast<size_t>(0));
    const auto inch_crop_results = repository.search(crop_query);
    ASSERT_EQ(inch_crop_results.size(), static_cast<size_t>(0));
    const auto inch_visible_results = repository.search(visible_query);
    ASSERT_EQ(inch_visible_results.size(), static_cast<size_t>(0));
    const auto inch_export_results = repository.search(export_query);
    ASSERT_EQ(inch_export_results.size(), static_cast<size_t>(0));
    return true;
}

TEST(img_document_multicanvas_boundary_normalization_and_extent) {
    ImageDocumentCreateInfo info;
    info.name = "Atlas";
    info.resolution = make_resolution();

    auto first = make_canvas(0, 0, 100, 100,
                             PixelRect{10, 10, 200, 50},
                             PixelRect{50, 0, 80, 80},
                             PixelRect{0, 20, 80, 120});
    first.name = "A";

    auto second = make_canvas(80, -10, 100, 60,
                              {},
                              PixelRect{90, -5, 50, 30},
                              {});
    second.name = "B";

    auto disabled = make_canvas(1000, 1000, 25, 25);
    disabled.name = "Disabled";
    disabled.enabled = false;

    info.canvases = {first, second, disabled};

    auto document_result = ImageDocument::create(info);
    ASSERT_TRUE(document_result.ok());
    auto document = document_result.value();

    ASSERT_EQ(document->canvases().size(), static_cast<size_t>(3));
    ASSERT_EQ(document->canvases()[0].boundaries.crop.x, 10);
    ASSERT_EQ(document->canvases()[0].boundaries.crop.y, 10);
    ASSERT_EQ(document->canvases()[0].boundaries.crop.width, 90);
    ASSERT_EQ(document->canvases()[0].boundaries.crop.height, 50);
    ASSERT_EQ(document->canvases()[0].boundaries.visible.x, 50);
    ASSERT_EQ(document->canvases()[0].boundaries.visible.y, 10);
    ASSERT_EQ(document->canvases()[0].boundaries.visible.width, 50);
    ASSERT_EQ(document->canvases()[0].boundaries.visible.height, 50);
    ASSERT_EQ(document->canvases()[0].boundaries.export_region.x, 10);
    ASSERT_EQ(document->canvases()[0].boundaries.export_region.y, 20);
    ASSERT_EQ(document->canvases()[0].boundaries.export_region.width, 70);
    ASSERT_EQ(document->canvases()[0].boundaries.export_region.height, 40);

    const auto canvas_bounds = document->canvas_bounds();
    ASSERT_EQ(canvas_bounds.x, 0);
    ASSERT_EQ(canvas_bounds.y, -10);
    ASSERT_EQ(canvas_bounds.width, 180);
    ASSERT_EQ(canvas_bounds.height, 110);

    const auto crop_bounds = document->crop_bounds();
    ASSERT_EQ(crop_bounds.x, 10);
    ASSERT_EQ(crop_bounds.y, -10);
    ASSERT_EQ(crop_bounds.width, 170);
    ASSERT_EQ(crop_bounds.height, 70);

    const auto visible_bounds = document->visible_bounds();
    ASSERT_EQ(visible_bounds.x, 50);
    ASSERT_EQ(visible_bounds.y, -5);
    ASSERT_EQ(visible_bounds.width, 90);
    ASSERT_EQ(visible_bounds.height, 65);

    const auto export_bounds = document->export_bounds();
    ASSERT_EQ(export_bounds.x, 10);
    ASSERT_EQ(export_bounds.y, -10);
    ASSERT_EQ(export_bounds.width, 170);
    ASSERT_EQ(export_bounds.height, 70);

    auto export_extent = document_extent_size(*document, DocumentExtentKind::Export);
    ASSERT_TRUE(export_extent.ok());
    ASSERT_EQ(export_extent.value().width, 170);
    ASSERT_EQ(export_extent.value().height, 70);

    ImageDocumentCreateInfo fallback_info;
    fallback_info.name = "Fallback";
    fallback_info.resolution = make_resolution();
    auto fallback_canvas = make_canvas(200, 200, 30, 40);
    fallback_canvas.enabled = false;
    fallback_info.canvases.push_back(fallback_canvas);

    auto fallback_result = ImageDocument::create(fallback_info);
    ASSERT_TRUE(fallback_result.ok());
    auto fallback = fallback_result.value();
    ASSERT_EQ(fallback->canvas_bounds().x, 200);
    ASSERT_EQ(fallback->canvas_bounds().y, 200);
    ASSERT_EQ(fallback->canvas_bounds().width, 30);
    ASSERT_EQ(fallback->canvas_bounds().height, 40);
    ASSERT_EQ(fallback->export_bounds().x, 200);
    ASSERT_EQ(fallback->export_bounds().y, 200);
    ASSERT_EQ(fallback->export_bounds().width, 30);
    ASSERT_EQ(fallback->export_bounds().height, 40);
    return true;
}

TEST(img_document_upsert_canvas_rejects_locked_canvas_rewrite) {
    ImageDocumentCreateInfo info = make_document_info("LockedCanvas");
    info.canvases[0].name = "Locked";
    info.canvases[0].locked = true;
    info.canvases[0].usage = "baseline";
    info.canvases[0].boundaries.crop = PixelRect{16, 16, 128, 128};
    info.canvases[0].boundaries.visible = PixelRect{32, 32, 96, 96};
    info.canvases[0].boundaries.export_region = PixelRect{16, 16, 128, 128};

    auto document_result = ImageDocument::create(info);
    ASSERT_TRUE(document_result.ok());
    auto document = document_result.value();

    ASSERT_EQ(document->canvases().size(), static_cast<size_t>(1));
    const auto original = document->canvases()[0];

    auto updated = original;
    updated.name = "UnlockedEdit";
    updated.usage = "rewritten";
    updated.boundaries.crop = PixelRect{32, 32, 64, 64};
    updated.boundaries.visible = PixelRect{32, 32, 64, 64};
    updated.boundaries.export_region = PixelRect{32, 32, 64, 64};

    auto status = document->upsert_canvas(updated);
    ASSERT_TRUE(!status.ok());
    ASSERT_TRUE(status_message_contains(status.error(),
                                       "Locked canvas region cannot be modified"));

    ASSERT_EQ(document->canvases().size(), static_cast<size_t>(1));
    const auto& preserved = document->canvases()[0];
    ASSERT_EQ(preserved.id, original.id);
    ASSERT_EQ(preserved.name, original.name);
    ASSERT_EQ(preserved.locked, original.locked);
    ASSERT_EQ(preserved.usage, original.usage);
    ASSERT_EQ(preserved.boundaries.canvas.x, original.boundaries.canvas.x);
    ASSERT_EQ(preserved.boundaries.canvas.y, original.boundaries.canvas.y);
    ASSERT_EQ(preserved.boundaries.canvas.width, original.boundaries.canvas.width);
    ASSERT_EQ(preserved.boundaries.canvas.height, original.boundaries.canvas.height);
    ASSERT_EQ(preserved.boundaries.crop.x, original.boundaries.crop.x);
    ASSERT_EQ(preserved.boundaries.crop.y, original.boundaries.crop.y);
    ASSERT_EQ(preserved.boundaries.crop.width, original.boundaries.crop.width);
    ASSERT_EQ(preserved.boundaries.crop.height, original.boundaries.crop.height);
    ASSERT_EQ(preserved.boundaries.visible.x, original.boundaries.visible.x);
    ASSERT_EQ(preserved.boundaries.visible.y, original.boundaries.visible.y);
    ASSERT_EQ(preserved.boundaries.visible.width, original.boundaries.visible.width);
    ASSERT_EQ(preserved.boundaries.visible.height, original.boundaries.visible.height);
    ASSERT_EQ(preserved.boundaries.export_region.x, original.boundaries.export_region.x);
    ASSERT_EQ(preserved.boundaries.export_region.y, original.boundaries.export_region.y);
    ASSERT_EQ(preserved.boundaries.export_region.width, original.boundaries.export_region.width);
    ASSERT_EQ(preserved.boundaries.export_region.height, original.boundaries.export_region.height);
    return true;
}

TEST(img_document_remove_canvas_rejects_locked_canvas_delete) {
    ImageDocumentCreateInfo info = make_document_info("LockedCanvasDelete");
    info.canvases[0].name = "Locked";
    info.canvases[0].locked = true;
    info.canvases[0].usage = "baseline";
    info.canvases[0].boundaries.crop = PixelRect{16, 16, 128, 128};
    info.canvases[0].boundaries.visible = PixelRect{32, 32, 96, 96};
    info.canvases[0].boundaries.export_region = PixelRect{16, 16, 128, 128};

    auto document_result = ImageDocument::create(info);
    ASSERT_TRUE(document_result.ok());
    auto document = document_result.value();

    ASSERT_EQ(document->canvases().size(), static_cast<size_t>(1));
    const auto original = document->canvases()[0];

    auto status = document->remove_canvas(original.id);
    ASSERT_TRUE(!status.ok());
    ASSERT_TRUE(status_message_contains(status.error(),
                                       "Locked canvas region cannot be removed"));

    ASSERT_EQ(document->canvases().size(), static_cast<size_t>(1));
    const auto* preserved = document->find_canvas(original.id);
    ASSERT_TRUE(preserved != nullptr);
    ASSERT_EQ(preserved->id, original.id);
    ASSERT_EQ(preserved->name, original.name);
    ASSERT_EQ(preserved->locked, original.locked);
    ASSERT_EQ(preserved->usage, original.usage);
    ASSERT_EQ(preserved->boundaries.canvas.x, original.boundaries.canvas.x);
    ASSERT_EQ(preserved->boundaries.canvas.y, original.boundaries.canvas.y);
    ASSERT_EQ(preserved->boundaries.canvas.width, original.boundaries.canvas.width);
    ASSERT_EQ(preserved->boundaries.canvas.height, original.boundaries.canvas.height);
    ASSERT_EQ(preserved->boundaries.crop.x, original.boundaries.crop.x);
    ASSERT_EQ(preserved->boundaries.crop.y, original.boundaries.crop.y);
    ASSERT_EQ(preserved->boundaries.crop.width, original.boundaries.crop.width);
    ASSERT_EQ(preserved->boundaries.crop.height, original.boundaries.crop.height);
    ASSERT_EQ(preserved->boundaries.visible.x, original.boundaries.visible.x);
    ASSERT_EQ(preserved->boundaries.visible.y, original.boundaries.visible.y);
    ASSERT_EQ(preserved->boundaries.visible.width, original.boundaries.visible.width);
    ASSERT_EQ(preserved->boundaries.visible.height, original.boundaries.visible.height);
    ASSERT_EQ(preserved->boundaries.export_region.x, original.boundaries.export_region.x);
    ASSERT_EQ(preserved->boundaries.export_region.y, original.boundaries.export_region.y);
    ASSERT_EQ(preserved->boundaries.export_region.width, original.boundaries.export_region.width);
    ASSERT_EQ(preserved->boundaries.export_region.height, original.boundaries.export_region.height);
    return true;
}

TEST(img_document_genealogy_versions_archives_and_search) {
    auto metadata_store = std::make_shared<InMemoryMetadataStore>();
    auto asset_registry = std::make_shared<AssetRegistry>();

    const StableId source_asset_id = StableId::generate();
    const StableId source_version_lineage_id = StableId::generate();
    const SourceVersionId parent_source_version_id = SourceVersionId::generate();
    AssetInfo asset;
    asset.id = source_asset_id;
    asset.name = "HeroPlate";
    asset.source_path = "shots/hero_plate.exr";
    asset_registry->register_asset(asset);

    ImageDocumentRepository repository(metadata_store, asset_registry);

    auto parent = repository.create_document(make_document_info("Parent"));
    ASSERT_TRUE(parent.ok());

    auto ancestor = repository.create_document(make_document_info("Ancestor"));
    ASSERT_TRUE(ancestor.ok());

    auto info = make_document_info("Composite");
    info.source_asset_id = source_asset_id;
    info.source_frame_id = SourceFrameId::generate();
    info.source_version_id = SourceVersionId::generate();
    info.source_version.version_id = info.source_version_id.raw();
    info.source_version.lineage_id = source_version_lineage_id;
    info.source_version.parent_version_id = parent_source_version_id.raw();
    info.source_version.revision = 7;
    info.source_version.generation = 6;
    info.parent_document_id = parent.value()->id();
    info.ancestor_document_ids = {
        ancestor.value()->id(),
        parent.value()->id(),
        ancestor.value()->id(),
    };
    info.source_label = "HeroPlate";
    info.source_path = "shots/hero_plate.exr";
    info.source_version_label = "plate-v7";
    info.output_label = "comp-v1";

    auto document_result = repository.create_document(info);
    ASSERT_TRUE(document_result.ok());
    auto document = document_result.value();

    ASSERT_EQ(document->genealogy().ancestor_document_ids.size(), static_cast<size_t>(1));
    ASSERT_EQ(document->genealogy().ancestor_document_ids[0], ancestor.value()->id());

    auto updated_resolution = document->resolution();
    updated_resolution.dpi_x = 240;
    updated_resolution.dpi_y = 240;
    ASSERT_TRUE(document->set_resolution(updated_resolution).ok());

    auto canvases = document->canvases();
    canvases[0].boundaries.crop = PixelRect{16, 16, 128, 128};
    ASSERT_TRUE(document->set_canvas_regions(canvases).ok());
    ASSERT_TRUE(repository.upsert(document).ok());

    ASSERT_EQ(document->archived_output_versions().size(), static_cast<size_t>(2));
    const auto& archived_v1 = document->archived_output_versions()[0];
    const auto& archived_v2 = document->archived_output_versions()[1];
    const auto& current_version = document->genealogy().output_version;

    ASSERT_EQ(archived_v2.parent_version_id, archived_v1.version_id);
    ASSERT_EQ(current_version.parent_version_id, archived_v2.version_id);
    ASSERT_EQ(current_version.lineage_id, archived_v1.lineage_id);
    ASSERT_EQ(current_version.lineage_id, archived_v2.lineage_id);

    const auto lineage = document->lineage_graph();
    ASSERT_TRUE(lineage.has_output_version);
    ASSERT_TRUE(lineage.max_depth >= 3);
    ASSERT_TRUE(lineage_has_edge(lineage,
                                 LineageEdgeKind::ParentDocument,
                                 parent.value()->id().raw(),
                                 document->id().raw()));
    ASSERT_TRUE(lineage_has_edge(lineage,
                                 LineageEdgeKind::AncestorDocument,
                                 ancestor.value()->id().raw(),
                                 document->id().raw()));
    ASSERT_TRUE(lineage_has_edge(lineage,
                                 LineageEdgeKind::SourceAsset,
                                 source_asset_id,
                                 document->id().raw()));
    ASSERT_TRUE(lineage_has_edge(lineage,
                                 LineageEdgeKind::SourceFrame,
                                 info.source_frame_id.raw(),
                                 document->id().raw()));
    ASSERT_TRUE(lineage_has_edge(lineage,
                                 LineageEdgeKind::SourceVersion,
                                 info.source_version_id.raw(),
                                 document->id().raw()));
    ASSERT_TRUE(lineage_has_edge(lineage,
                                 LineageEdgeKind::VersionParent,
                                 parent_source_version_id.raw(),
                                 info.source_version_id.raw()));
    ASSERT_TRUE(lineage_has_edge(lineage,
                                 LineageEdgeKind::OutputVersion,
                                 document->id().raw(),
                                 archived_v1.version_id));
    ASSERT_TRUE(lineage_has_edge(lineage,
                                 LineageEdgeKind::OutputVersion,
                                 document->id().raw(),
                                 archived_v2.version_id));
    ASSERT_TRUE(lineage_has_edge(lineage,
                                 LineageEdgeKind::OutputVersion,
                                 document->id().raw(),
                                 current_version.version_id));
    ASSERT_TRUE(lineage_has_edge(lineage,
                                 LineageEdgeKind::VersionParent,
                                 archived_v1.version_id,
                                 archived_v2.version_id));
    ASSERT_TRUE(lineage_has_edge(lineage,
                                 LineageEdgeKind::VersionParent,
                                 archived_v2.version_id,
                                 current_version.version_id));

    ImageDocumentQuery source_query;
    source_query.source_version_id = info.source_version_id;
    const auto source_results = repository.search(source_query);
    ASSERT_EQ(source_results.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(source_results, document->id()));

    ImageDocumentQuery source_asset_query;
    source_asset_query.source_asset_id = source_asset_id;
    const auto source_asset_results = repository.search(source_asset_query);
    ASSERT_EQ(source_asset_results.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(source_asset_results, document->id()));

    ImageDocumentQuery source_frame_query;
    source_frame_query.source_frame_id = info.source_frame_id;
    const auto source_frame_results = repository.search(source_frame_query);
    ASSERT_EQ(source_frame_results.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(source_frame_results, document->id()));

    ImageDocumentQuery source_lineage_query;
    source_lineage_query.source_version_lineage_id = source_version_lineage_id;
    const auto source_lineage_results = repository.search(source_lineage_query);
    ASSERT_EQ(source_lineage_results.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(source_lineage_results, document->id()));

    ImageDocumentQuery source_parent_query;
    source_parent_query.source_version_parent_version_id = parent_source_version_id;
    const auto source_parent_results = repository.search(source_parent_query);
    ASSERT_EQ(source_parent_results.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(source_parent_results, document->id()));

    ImageDocumentQuery archived_output_query;
    archived_output_query.output_version_id = OutputVersionId(archived_v2.version_id);
    const auto archived_output_results = repository.search(archived_output_query);
    ASSERT_TRUE(contains_document_id(archived_output_results, document->id()));

    ImageDocumentQuery text_query;
    text_query.text = archived_v1.label;
    const auto text_results = repository.search(text_query);
    ASSERT_TRUE(contains_document_id(text_results, document->id()));

    ASSERT_TRUE(metadata_string_contains(metadata_store,
                                         document->id().raw(),
                                         "img.document.archived_output_version_ids",
                                         archived_v1.version_id.to_string()));
    ASSERT_TRUE(metadata_string_contains(metadata_store,
                                         document->id().raw(),
                                         "img.document.source_asset_id",
                                         source_asset_id.to_string()));
    ASSERT_TRUE(metadata_string_contains(metadata_store,
                                         document->id().raw(),
                                         "img.document.source_frame_id",
                                         info.source_frame_id.to_string()));
    ASSERT_TRUE(metadata_string_contains(metadata_store,
                                         document->id().raw(),
                                         "img.document.source_version_lineage_id",
                                         source_version_lineage_id.to_string()));
    ASSERT_TRUE(metadata_string_contains(metadata_store,
                                         document->id().raw(),
                                         "img.document.output_version",
                                         current_version.version_id.to_string()));
    ASSERT_TRUE(metadata_string_contains(metadata_store,
                                         document->id().raw(),
                                         "img.document.source_version_parent_id",
                                         parent_source_version_id.to_string()));
    ASSERT_TRUE(metadata_string_contains(metadata_store,
                                         document->id().raw(),
                                         "img.document.archived_output_version_labels",
                                         archived_v2.label));
    return true;
}

TEST(img_document_repository_search_canvases_by_source_and_owner_version_genealogy) {
    auto metadata_store = std::make_shared<InMemoryMetadataStore>();
    ImageDocumentRepository repository(metadata_store, nullptr);

    const auto project_id = ProjectId::generate();
    const auto source_asset_id = StableId::generate();
    const auto source_frame_id = SourceFrameId::generate();

    auto build_info = [&](std::string name,
                          StableId source_lineage_id,
                          StableId source_parent_version_id) {
        auto info = make_document_info(std::move(name));
        info.project_id = project_id;
        info.source_asset_id = source_asset_id;
        info.source_frame_id = source_frame_id;
        info.source_version_id = SourceVersionId::generate();
        info.source_version.version_id = info.source_version_id.raw();
        info.source_version.lineage_id = source_lineage_id;
        info.source_version.parent_version_id = source_parent_version_id;
        info.source_version.label = "plate";
        info.source_version.created_at_us = 1;
        info.canvases[0].source_asset_id = source_asset_id;
        info.canvases[0].source_frame_id = source_frame_id;
        info.canvases[0].source_version_id = info.source_version_id;
        info.canvases[0].name = "Plate";
        info.canvases[0].usage = "plate";
        return info;
    };

    auto target = repository.create_document(
        build_info("CanvasGenealogyTarget",
                   StableId::generate(),
                   SourceVersionId::generate().raw()));
    ASSERT_TRUE(target.ok());
    ASSERT_TRUE(target.value()->set_description("fork-target-output-version").ok());
    ASSERT_TRUE(repository.upsert(target.value()).ok());

    auto other = repository.create_document(
        build_info("CanvasGenealogyOther",
                   StableId::generate(),
                   SourceVersionId::generate().raw()));
    ASSERT_TRUE(other.ok());
    ASSERT_TRUE(other.value()->set_description("fork-other-output-version").ok());
    ASSERT_TRUE(repository.upsert(other.value()).ok());

    ASSERT_TRUE(!target.value()->genealogy().output_version.parent_version_id.is_nil());
    ASSERT_TRUE(!other.value()->genealogy().output_version.parent_version_id.is_nil());

    ImageCanvasQuery query;
    query.project_id = project_id;
    query.source_version_lineage_id = target.value()->genealogy().source_version.lineage_id;
    query.source_version_parent_version_id =
        target.value()->genealogy().source_version.parent_version_id;
    query.owner_output_version_lineage_id =
        target.value()->genealogy().output_version.lineage_id;
    query.owner_output_version_parent_version_id =
        target.value()->genealogy().output_version.parent_version_id;

    const auto results = repository.search_canvases(query);
    ASSERT_EQ(results.size(), static_cast<size_t>(1));
    ASSERT_EQ(results.front().owner_document_id, target.value()->id());
    ASSERT_EQ(results.front().canvas_id, target.value()->canvases().front().id);
    ASSERT_EQ(results.front().source_version_lineage_id,
              target.value()->genealogy().source_version.lineage_id);
    ASSERT_EQ(results.front().owner_output_version_lineage_id,
              target.value()->genealogy().output_version.lineage_id);
    return true;
}

TEST(img_document_repository_search_versions_respects_owner_lifecycle_filters) {
    auto metadata_store = std::make_shared<InMemoryMetadataStore>();
    ImageDocumentRepository repository(metadata_store, nullptr);

    const auto project_id = ProjectId::generate();

    auto fully_bound_info = make_document_info("VersionLifecycleFull");
    fully_bound_info.project_id = project_id;
    fully_bound_info.lifecycle_route = make_test_route(project_id.raw(),
                                                       StableId::generate(),
                                                       StableId::generate(),
                                                       StableId::generate());
    auto fully_bound = repository.create_document(fully_bound_info);
    ASSERT_TRUE(fully_bound.ok());
    auto fully_bound_document = fully_bound.value();

    node::ObjectLifecycleRoute partial_route;
    partial_route.project = node::make_internal_anchor(node::ObjectKind::Project,
                                                       project_id.raw(),
                                                       "hola.project");
    partial_route.timeline = node::make_internal_anchor(node::ObjectKind::Timeline,
                                                        StableId::generate(),
                                                        "hola.timeline");

    auto partially_bound_info = make_document_info("VersionLifecyclePartial");
    partially_bound_info.project_id = project_id;
    partially_bound_info.lifecycle_route = partial_route;
    auto partially_bound = repository.create_document(partially_bound_info);
    ASSERT_TRUE(partially_bound.ok());
    auto partially_bound_document = partially_bound.value();

    auto project_only_info = make_document_info("VersionLifecycleProjectOnly");
    project_only_info.project_id = project_id;
    auto project_only = repository.create_document(project_only_info);
    ASSERT_TRUE(project_only.ok());
    auto project_only_document = project_only.value();

    ImageDocumentVersionQuery strict_query;
    strict_query.project_id = project_id;
    strict_query.scopes.push_back(DocumentVersionScope::OutputCurrent);
    strict_query.require_lifecycle_bound = true;
    strict_query.require_history_binding = true;
    strict_query.require_delivery_binding = true;

    const auto strict_results = repository.search_versions(strict_query);
    ASSERT_EQ(strict_results.size(), static_cast<size_t>(1));
    ASSERT_EQ(strict_results.front().owner_document_id, fully_bound_document->id());
    ASSERT_EQ(strict_results.front().scope, DocumentVersionScope::OutputCurrent);
    ASSERT_TRUE(strict_results.front().lifecycle_bound);
    ASSERT_TRUE(strict_results.front().project_bound);
    ASSERT_TRUE(strict_results.front().timeline_bound);
    ASSERT_TRUE(strict_results.front().history_bound);
    ASSERT_TRUE(strict_results.front().delivery_bound);

    ImageDocumentVersionQuery timeline_query;
    timeline_query.project_id = project_id;
    timeline_query.scopes.push_back(DocumentVersionScope::OutputCurrent);
    timeline_query.require_timeline_binding = true;

    const auto timeline_results = repository.search_versions(timeline_query);
    ASSERT_EQ(timeline_results.size(), static_cast<size_t>(2));
    ASSERT_TRUE(std::all_of(timeline_results.begin(), timeline_results.end(),
                            [](const ImageDocumentVersionSearchResult& result) {
                                return result.project_bound && result.timeline_bound;
                            }));
    ASSERT_TRUE(std::any_of(timeline_results.begin(), timeline_results.end(),
                            [&](const ImageDocumentVersionSearchResult& result) {
                                return result.owner_document_id ==
                                    fully_bound_document->id();
                            }));
    ASSERT_TRUE(std::any_of(timeline_results.begin(), timeline_results.end(),
                            [&](const ImageDocumentVersionSearchResult& result) {
                                return result.owner_document_id ==
                                           partially_bound_document->id() &&
                                       !result.history_bound &&
                                       !result.delivery_bound;
                            }));
    ASSERT_TRUE(std::none_of(timeline_results.begin(), timeline_results.end(),
                             [&](const ImageDocumentVersionSearchResult& result) {
                                 return result.owner_document_id ==
                                     project_only_document->id();
                             }));
    return true;
}

TEST(img_document_validate_invariants_accepts_valid_recovery_snapshot) {
    auto document = make_document();
    ASSERT_TRUE(document != nullptr);

    auto snapshot = document->create_recovery_snapshot(RecoveryReason::Checkpoint,
                                                       "validate baseline");
    ASSERT_TRUE(snapshot.ok());

    auto validation = deserialize_document_for_validation(*document);
    if (!validation.ok()) {
        std::fprintf(stderr, "  validate error: %s\n",
                     validation.error().to_string().c_str());
        return false;
    }
    return true;
}

TEST(img_document_validate_invariants_rejects_duplicate_recovery_snapshot_id) {
    auto document = make_document();
    ASSERT_TRUE(document != nullptr);

    auto snapshot = document->create_recovery_snapshot(RecoveryReason::Checkpoint,
                                                       "duplicate id");
    ASSERT_TRUE(snapshot.ok());

    document->recovery_snapshots_.push_back(snapshot.value());

    auto validation = deserialize_document_for_validation(*document);
    ASSERT_TRUE(!validation.ok());
    ASSERT_EQ(validation.error().code(), StatusCode::AlreadyExists);
    return true;
}

TEST(img_document_validate_invariants_rejects_recovery_snapshot_document_id_mismatch) {
    auto document = make_document();
    ASSERT_TRUE(document != nullptr);

    auto snapshot = document->create_recovery_snapshot(RecoveryReason::Checkpoint,
                                                       "wrong owner");
    ASSERT_TRUE(snapshot.ok());

    document->recovery_snapshots_[0].document_id = ImageDocumentId::generate();

    auto validation = deserialize_document_for_validation(*document);
    ASSERT_TRUE(!validation.ok());
    ASSERT_EQ(validation.error().code(), StatusCode::InvalidArgument);
    return true;
}

TEST(img_document_validate_invariants_rejects_recovery_snapshot_parent_document_self_reference) {
    auto document = make_document_with_recovery_snapshot("parent self reference");
    ASSERT_TRUE(document != nullptr);

    document->recovery_snapshots_[0].genealogy.parent_document_id = document->id();

    auto validation = deserialize_document_for_validation(*document);
    ASSERT_TRUE(!validation.ok());
    ASSERT_EQ(validation.error().code(), StatusCode::InvalidArgument);
    ASSERT_TRUE(status_message_contains(
        validation.error(),
        "Recovery snapshot parent_document_id cannot reference the document itself"));
    return true;
}

TEST(img_document_validate_invariants_rejects_recovery_snapshot_ancestor_self_reference) {
    auto document = make_document_with_recovery_snapshot("ancestor self reference");
    ASSERT_TRUE(document != nullptr);

    document->recovery_snapshots_[0].genealogy.ancestor_document_ids.push_back(document->id());

    auto validation = deserialize_document_for_validation(*document);
    ASSERT_TRUE(!validation.ok());
    ASSERT_EQ(validation.error().code(), StatusCode::InvalidArgument);
    ASSERT_TRUE(status_message_contains(
        validation.error(),
        "Recovery snapshot ancestor document id cannot reference the document itself"));
    return true;
}

TEST(img_document_validate_invariants_rejects_duplicate_recovery_snapshot_ancestor_document_id) {
    auto document = make_document_with_recovery_snapshot("duplicate ancestor id");
    ASSERT_TRUE(document != nullptr);

    const auto ancestor_id = ImageDocumentId::generate();
    document->recovery_snapshots_[0].genealogy.ancestor_document_ids = {
        ancestor_id,
        ancestor_id,
    };

    auto validation = deserialize_document_for_validation(*document);
    ASSERT_TRUE(!validation.ok());
    ASSERT_EQ(validation.error().code(), StatusCode::AlreadyExists);
    ASSERT_TRUE(status_message_contains(validation.error(),
                                        "Duplicate recovery snapshot ancestor document id"));
    return true;
}

TEST(img_document_validate_invariants_rejects_recovery_snapshot_source_version_id_mismatch) {
    auto document = make_document_with_recovery_snapshot("source version mismatch");
    ASSERT_TRUE(document != nullptr);

    document->recovery_snapshots_[0].source_version_id = SourceVersionId::generate();

    auto validation = deserialize_document_for_validation(*document);
    ASSERT_TRUE(!validation.ok());
    ASSERT_EQ(validation.error().code(), StatusCode::InvalidArgument);
    ASSERT_TRUE(status_message_contains(
        validation.error(),
        "Recovery snapshot source_version_id must match normalized genealogy source_version_id"));
    return true;
}

TEST(img_document_validate_invariants_rejects_recovery_snapshot_output_version_id_mismatch) {
    auto document = make_document_with_recovery_snapshot("output version mismatch");
    ASSERT_TRUE(document != nullptr);

    document->recovery_snapshots_[0].output_version_id = OutputVersionId::generate();

    auto validation = deserialize_document_for_validation(*document);
    ASSERT_TRUE(!validation.ok());
    ASSERT_EQ(validation.error().code(), StatusCode::InvalidArgument);
    ASSERT_TRUE(status_message_contains(
        validation.error(),
        "Recovery snapshot output_version_id must match normalized genealogy output_version_id"));
    return true;
}

TEST(img_document_validate_invariants_rejects_recovery_snapshot_missing_source_asset_for_frame_and_version) {
    auto document = make_document_with_recovery_snapshot("missing source asset");
    ASSERT_TRUE(document != nullptr);

    const auto source_version_id = SourceVersionId::generate();
    document->recovery_snapshots_[0].genealogy.source_asset_id = StableId{};
    document->recovery_snapshots_[0].genealogy.source_frame_id = SourceFrameId::generate();
    document->recovery_snapshots_[0].genealogy.source_version_id = source_version_id;
    document->recovery_snapshots_[0].source_version_id = source_version_id;

    auto validation = deserialize_document_for_validation(*document);
    ASSERT_TRUE(!validation.ok());
    ASSERT_EQ(validation.error().code(), StatusCode::InvalidArgument);
    ASSERT_TRUE(status_message_contains(
        validation.error(),
        "Recovery snapshot source_frame_id requires a source_asset_id"));
    return true;
}

TEST(img_document_validate_invariants_rejects_restorable_snapshot_missing_governed_canvas) {
    auto document = make_document();
    ASSERT_TRUE(document != nullptr);

    auto snapshot = document->create_recovery_snapshot(RecoveryReason::Checkpoint,
                                                       "missing governed canvas");
    ASSERT_TRUE(snapshot.ok());

    document->recovery_snapshots_[0].document_state = DocumentState::Approved;
    document->recovery_snapshots_[0].canvases.clear();

    auto validation = deserialize_document_for_validation(*document);
    ASSERT_TRUE(!validation.ok());
    ASSERT_EQ(validation.error().code(), StatusCode::FailedPrecondition);
    return true;
}

TEST(img_document_transition_state_matrix_snapshot_journal_and_recovery_search) {
    ImageDocumentRepository repository(std::make_shared<InMemoryMetadataStore>(), nullptr);

    auto document_result = repository.create_document(make_document_info("StateMachine"));
    ASSERT_TRUE(document_result.ok());
    auto document = document_result.value();

    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Review,
                                      "artist",
                                      "submit for review").ok());
    document = repository.find(document->id());
    ASSERT_TRUE(document != nullptr);
    ASSERT_EQ(document->state(), DocumentState::Review);
    ASSERT_EQ(document->recovery_snapshots().size(), static_cast<size_t>(1));
    ASSERT_EQ(document->recovery_snapshots()[0].reason, RecoveryReason::BeforeStateChange);
    ASSERT_EQ(document->recovery_snapshots()[0].document_state, DocumentState::Draft);
    ASSERT_TRUE(document->recovery_snapshots()[0].note.find("draft -> review") !=
                std::string::npos);

    DocumentJournalQuery snapshot_journal_query;
    snapshot_journal_query.document_id = document->id();
    snapshot_journal_query.action = "snapshot";
    snapshot_journal_query.text = "draft -> review";
    const auto snapshot_journal = repository.search_journal(snapshot_journal_query);
    ASSERT_EQ(snapshot_journal.size(), static_cast<size_t>(1));
    ASSERT_EQ(snapshot_journal[0].from_state, DocumentState::Draft);
    ASSERT_EQ(snapshot_journal[0].to_state, DocumentState::Draft);

    DocumentJournalQuery state_journal_query;
    state_journal_query.document_id = document->id();
    state_journal_query.action = "state";
    state_journal_query.from_states.push_back(DocumentState::Draft);
    state_journal_query.to_states.push_back(DocumentState::Review);
    state_journal_query.text = "submit for review";
    const auto state_journal = repository.search_journal(state_journal_query);
    ASSERT_EQ(state_journal.size(), static_cast<size_t>(1));
    ASSERT_EQ(state_journal[0].actor, "artist");
    ASSERT_EQ(state_journal[0].from_state, DocumentState::Draft);
    ASSERT_EQ(state_journal[0].to_state, DocumentState::Review);

    DocumentRecoveryQuery draft_recovery_query;
    draft_recovery_query.document_id = document->id();
    draft_recovery_query.reasons.push_back(RecoveryReason::BeforeStateChange);
    draft_recovery_query.document_states.push_back(DocumentState::Draft);
    draft_recovery_query.text = "draft -> review";
    const auto draft_recovery_hits =
        repository.search_recovery_snapshots(draft_recovery_query);
    ASSERT_EQ(draft_recovery_hits.size(), static_cast<size_t>(1));
    ASSERT_EQ(draft_recovery_hits[0].id, document->recovery_snapshots()[0].id);

    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Approved,
                                      "lead",
                                      "approve").ok());
    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Locked,
                                      "lead",
                                      "lock").ok());
    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Review,
                                      "lead",
                                      "reopen for edits").ok());
    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Archived,
                                      "ops",
                                      "archive").ok());
    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Draft,
                                      "ops",
                                      "return to draft").ok());
    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Invalidated,
                                      "ops",
                                      "invalidate").ok());

    document = repository.find(document->id());
    ASSERT_TRUE(document != nullptr);
    ASSERT_EQ(document->state(), DocumentState::Invalidated);
    ASSERT_EQ(document->recovery_snapshots().size(), static_cast<size_t>(7));

    DocumentRecoveryQuery all_guard_snapshots_query;
    all_guard_snapshots_query.document_id = document->id();
    all_guard_snapshots_query.reasons.push_back(RecoveryReason::BeforeStateChange);
    const auto all_guard_snapshots =
        repository.search_recovery_snapshots(all_guard_snapshots_query);
    ASSERT_EQ(all_guard_snapshots.size(), static_cast<size_t>(7));

    auto invalid_transition = repository.transition(document->id(),
                                                    DocumentState::Review,
                                                    "ops",
                                                    "should fail");
    ASSERT_TRUE(!invalid_transition.ok());
    return true;
}

TEST(img_document_transition_rejects_direct_locking_and_locked_to_approved) {
    ImageDocumentRepository repository(std::make_shared<InMemoryMetadataStore>(), nullptr);

    auto info = make_document_info("LifecycleRejects");
    info.canvases[0].boundaries.export_region = PixelRect{0, 0, 256, 256};

    auto document_result = repository.create_document(info);
    ASSERT_TRUE(document_result.ok());
    auto document = document_result.value();

    const auto draft_snapshot_count = document->recovery_snapshots().size();
    auto draft_to_locked = repository.transition(document->id(),
                                                 DocumentState::Locked,
                                                 "lead",
                                                 "skip review");
    ASSERT_TRUE(!draft_to_locked.ok());
    ASSERT_TRUE(status_message_contains(draft_to_locked.error(),
                                        "Invalid document state transition"));
    document = repository.find(document->id());
    ASSERT_TRUE(document != nullptr);
    ASSERT_EQ(document->state(), DocumentState::Draft);
    ASSERT_EQ(document->recovery_snapshots().size(), draft_snapshot_count);

    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Review,
                                      "artist",
                                      "submit for review").ok());
    document = repository.find(document->id());
    ASSERT_TRUE(document != nullptr);
    ASSERT_EQ(document->state(), DocumentState::Review);

    const auto review_snapshot_count = document->recovery_snapshots().size();
    auto review_to_locked = repository.transition(document->id(),
                                                  DocumentState::Locked,
                                                  "lead",
                                                  "skip approval");
    ASSERT_TRUE(!review_to_locked.ok());
    ASSERT_TRUE(status_message_contains(review_to_locked.error(),
                                        "Invalid document state transition"));
    document = repository.find(document->id());
    ASSERT_TRUE(document != nullptr);
    ASSERT_EQ(document->state(), DocumentState::Review);
    ASSERT_EQ(document->recovery_snapshots().size(), review_snapshot_count);

    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Approved,
                                      "lead",
                                      "approve").ok());
    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Locked,
                                      "lead",
                                      "lock").ok());
    document = repository.find(document->id());
    ASSERT_TRUE(document != nullptr);
    ASSERT_EQ(document->state(), DocumentState::Locked);

    const auto locked_snapshot_count = document->recovery_snapshots().size();
    auto locked_to_approved = repository.transition(document->id(),
                                                    DocumentState::Approved,
                                                    "lead",
                                                    "reapprove");
    ASSERT_TRUE(!locked_to_approved.ok());
    ASSERT_TRUE(status_message_contains(locked_to_approved.error(),
                                        "Invalid document state transition"));
    document = repository.find(document->id());
    ASSERT_TRUE(document != nullptr);
    ASSERT_EQ(document->state(), DocumentState::Locked);
    ASSERT_EQ(document->recovery_snapshots().size(), locked_snapshot_count);
    return true;
}

TEST(img_document_transition_allows_reopen_and_archive_paths) {
    ImageDocumentRepository repository(std::make_shared<InMemoryMetadataStore>(), nullptr);

    auto reopen_info = make_document_info("LifecycleReopen");
    reopen_info.canvases[0].boundaries.export_region = PixelRect{0, 0, 256, 256};
    auto reopen_result = repository.create_document(reopen_info);
    ASSERT_TRUE(reopen_result.ok());
    auto reopen_document = reopen_result.value();

    ASSERT_TRUE(repository.transition(reopen_document->id(),
                                      DocumentState::Review,
                                      "artist",
                                      "submit for review").ok());
    ASSERT_TRUE(repository.transition(reopen_document->id(),
                                      DocumentState::Approved,
                                      "lead",
                                      "approve").ok());
    ASSERT_TRUE(repository.transition(reopen_document->id(),
                                      DocumentState::Locked,
                                      "lead",
                                      "lock").ok());
    ASSERT_TRUE(repository.transition(reopen_document->id(),
                                      DocumentState::Review,
                                      "lead",
                                      "reopen for edits").ok());

    reopen_document = repository.find(reopen_document->id());
    ASSERT_TRUE(reopen_document != nullptr);
    ASSERT_EQ(reopen_document->state(), DocumentState::Review);
    ASSERT_EQ(reopen_document->recovery_snapshots().size(), static_cast<size_t>(4));

    auto archive_info = make_document_info("LifecycleArchive");
    archive_info.canvases[0].boundaries.export_region = PixelRect{0, 0, 256, 256};
    auto archive_result = repository.create_document(archive_info);
    ASSERT_TRUE(archive_result.ok());
    auto archive_document = archive_result.value();

    ASSERT_TRUE(repository.transition(archive_document->id(),
                                      DocumentState::Review,
                                      "artist",
                                      "submit for review").ok());
    ASSERT_TRUE(repository.transition(archive_document->id(),
                                      DocumentState::Approved,
                                      "lead",
                                      "approve").ok());
    ASSERT_TRUE(repository.transition(archive_document->id(),
                                      DocumentState::Locked,
                                      "lead",
                                      "lock").ok());
    ASSERT_TRUE(repository.transition(archive_document->id(),
                                      DocumentState::Archived,
                                      "ops",
                                      "archive").ok());
    ASSERT_TRUE(repository.transition(archive_document->id(),
                                      DocumentState::Draft,
                                      "ops",
                                      "restore draft").ok());
    ASSERT_TRUE(repository.transition(archive_document->id(),
                                      DocumentState::Archived,
                                      "ops",
                                      "archive again").ok());
    ASSERT_TRUE(repository.transition(archive_document->id(),
                                      DocumentState::Review,
                                      "ops",
                                      "reopen archived").ok());

    archive_document = repository.find(archive_document->id());
    ASSERT_TRUE(archive_document != nullptr);
    ASSERT_EQ(archive_document->state(), DocumentState::Review);
    ASSERT_EQ(archive_document->recovery_snapshots().size(), static_cast<size_t>(7));
    return true;
}

TEST(img_document_reopen_from_locked_forks_output_version) {
    ImageDocumentRepository repository(std::make_shared<InMemoryMetadataStore>(), nullptr);

    auto info = make_document_info("LockedReopenFork");
    info.canvases[0].boundaries.export_region = PixelRect{0, 0, 256, 256};
    auto document_result = repository.create_document(info);
    ASSERT_TRUE(document_result.ok());
    auto document = document_result.value();

    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Review,
                                      "artist",
                                      "submit for review").ok());
    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Approved,
                                      "lead",
                                      "approve").ok());
    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Locked,
                                      "lead",
                                      "lock").ok());

    document = repository.find(document->id());
    ASSERT_TRUE(document != nullptr);
    const auto frozen_output_version = document->genealogy().output_version;
    const auto frozen_output_version_id = document->genealogy().output_version_id;
    ASSERT_TRUE(frozen_output_version.locked);
    ASSERT_EQ(document->archived_output_versions().size(), static_cast<size_t>(0));

    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Review,
                                      "lead",
                                      "reopen for edits").ok());

    document = repository.find(document->id());
    ASSERT_TRUE(document != nullptr);
    ASSERT_EQ(document->state(), DocumentState::Review);
    ASSERT_EQ(document->recovery_snapshots().size(), static_cast<size_t>(4));
    ASSERT_EQ(document->recovery_snapshots().back().document_state, DocumentState::Locked);
    ASSERT_EQ(document->recovery_snapshots().back().output_version_id,
              frozen_output_version_id);

    ASSERT_TRUE(document->genealogy().output_version_id != frozen_output_version_id);
    ASSERT_EQ(document->archived_output_versions().size(), static_cast<size_t>(1));
    const auto& archived_output_version = document->archived_output_versions()[0];
    const auto& current_output_version = document->genealogy().output_version;

    ASSERT_EQ(archived_output_version.version_id, frozen_output_version.version_id);
    ASSERT_EQ(archived_output_version.parent_version_id,
              frozen_output_version.parent_version_id);
    ASSERT_EQ(archived_output_version.lineage_id, frozen_output_version.lineage_id);
    ASSERT_TRUE(archived_output_version.locked);
    ASSERT_EQ(current_output_version.parent_version_id,
              archived_output_version.version_id);
    ASSERT_EQ(current_output_version.lineage_id,
              archived_output_version.lineage_id);
    ASSERT_EQ(document->genealogy().output_version_id.raw(),
              current_output_version.version_id);
    ASSERT_TRUE(!current_output_version.locked);
    return true;
}

TEST(img_document_reopen_from_archived_forks_output_version_for_draft_and_review) {
    ImageDocumentRepository repository(std::make_shared<InMemoryMetadataStore>(), nullptr);

    auto info = make_document_info("ArchivedReopenFork");
    info.canvases[0].boundaries.export_region = PixelRect{0, 0, 256, 256};
    auto document_result = repository.create_document(info);
    ASSERT_TRUE(document_result.ok());
    auto document = document_result.value();

    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Review,
                                      "artist",
                                      "submit for review").ok());
    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Approved,
                                      "lead",
                                      "approve").ok());
    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Locked,
                                      "lead",
                                      "lock").ok());
    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Archived,
                                      "ops",
                                      "archive").ok());

    document = repository.find(document->id());
    ASSERT_TRUE(document != nullptr);
    const auto archived_frozen_version = document->genealogy().output_version;
    const auto archived_frozen_version_id = document->genealogy().output_version_id;
    ASSERT_TRUE(archived_frozen_version.locked);
    ASSERT_EQ(document->archived_output_versions().size(), static_cast<size_t>(0));

    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Draft,
                                      "ops",
                                      "restore draft").ok());

    document = repository.find(document->id());
    ASSERT_TRUE(document != nullptr);
    ASSERT_EQ(document->state(), DocumentState::Draft);
    ASSERT_EQ(document->recovery_snapshots().size(), static_cast<size_t>(5));
    ASSERT_EQ(document->recovery_snapshots().back().document_state, DocumentState::Archived);
    ASSERT_EQ(document->recovery_snapshots().back().output_version_id,
              archived_frozen_version_id);

    ASSERT_TRUE(document->genealogy().output_version_id != archived_frozen_version_id);
    ASSERT_EQ(document->archived_output_versions().size(), static_cast<size_t>(1));
    const auto archived_output_v1 = document->archived_output_versions()[0];
    const auto draft_output_version = document->genealogy().output_version;

    ASSERT_EQ(archived_output_v1.version_id, archived_frozen_version.version_id);
    ASSERT_EQ(archived_output_v1.parent_version_id,
              archived_frozen_version.parent_version_id);
    ASSERT_EQ(archived_output_v1.lineage_id, archived_frozen_version.lineage_id);
    ASSERT_TRUE(archived_output_v1.locked);
    ASSERT_EQ(draft_output_version.parent_version_id, archived_output_v1.version_id);
    ASSERT_EQ(draft_output_version.lineage_id, archived_output_v1.lineage_id);
    ASSERT_TRUE(!draft_output_version.locked);

    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Archived,
                                      "ops",
                                      "archive again").ok());

    document = repository.find(document->id());
    ASSERT_TRUE(document != nullptr);
    const auto review_frozen_version = document->genealogy().output_version;
    const auto review_frozen_version_id = document->genealogy().output_version_id;
    ASSERT_TRUE(review_frozen_version.locked);
    ASSERT_EQ(review_frozen_version.version_id, draft_output_version.version_id);

    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Review,
                                      "ops",
                                      "reopen archived").ok());

    document = repository.find(document->id());
    ASSERT_TRUE(document != nullptr);
    ASSERT_EQ(document->state(), DocumentState::Review);
    ASSERT_EQ(document->recovery_snapshots().size(), static_cast<size_t>(7));
    ASSERT_EQ(document->recovery_snapshots().back().document_state, DocumentState::Archived);
    ASSERT_EQ(document->recovery_snapshots().back().output_version_id,
              review_frozen_version_id);

    ASSERT_TRUE(document->genealogy().output_version_id != review_frozen_version_id);
    ASSERT_EQ(document->archived_output_versions().size(), static_cast<size_t>(2));
    const auto& archived_output_v2 = document->archived_output_versions()[1];
    const auto& current_output_version = document->genealogy().output_version;

    ASSERT_EQ(archived_output_v2.version_id, review_frozen_version.version_id);
    ASSERT_EQ(archived_output_v2.parent_version_id,
              archived_output_v1.version_id);
    ASSERT_EQ(archived_output_v2.lineage_id, archived_output_v1.lineage_id);
    ASSERT_TRUE(archived_output_v2.locked);
    ASSERT_EQ(current_output_version.parent_version_id,
              archived_output_v2.version_id);
    ASSERT_EQ(current_output_version.lineage_id, archived_output_v2.lineage_id);
    ASSERT_TRUE(!current_output_version.locked);
    return true;
}

TEST(img_document_restore_recovery_snapshot_restores_snapshot_output_version_as_current) {
    auto document = make_document();
    ASSERT_TRUE(document != nullptr);

    auto baseline_snapshot = document->create_recovery_snapshot(RecoveryReason::Checkpoint,
                                                                "baseline checkpoint");
    ASSERT_TRUE(baseline_snapshot.ok());

    auto canvases = document->canvases();
    canvases[0].boundaries.export_region = PixelRect{32, 48, 192, 144};
    ASSERT_TRUE(document->set_canvas_regions(canvases).ok());

    const auto pre_restore_current_version = document->genealogy().output_version;
    const auto pre_restore_current_version_id = document->genealogy().output_version_id;
    ASSERT_TRUE(pre_restore_current_version_id != baseline_snapshot.value().output_version_id);
    ASSERT_EQ(document->archived_output_versions().size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_version_id(document->archived_output_versions(),
                                    baseline_snapshot.value().output_version_id.raw()));

    ASSERT_TRUE(document->restore_recovery_snapshot(baseline_snapshot.value().id,
                                                    "restore-bot").ok());

    const auto restored_current_version = document->genealogy().output_version;
    ASSERT_EQ(document->genealogy().output_version_id.raw(),
              baseline_snapshot.value().output_version_id.raw());
    ASSERT_EQ(document->genealogy().output_version_id.raw(), restored_current_version.version_id);
    ASSERT_EQ(restored_current_version.version_id,
              baseline_snapshot.value().genealogy.output_version.version_id);
    ASSERT_EQ(restored_current_version.parent_version_id,
              baseline_snapshot.value().genealogy.output_version.parent_version_id);
    ASSERT_EQ(restored_current_version.lineage_id,
              baseline_snapshot.value().genealogy.output_version.lineage_id);
    ASSERT_EQ(restored_current_version.locked,
              baseline_snapshot.value().genealogy.output_version.locked);
    ASSERT_EQ(document->archived_output_versions().size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_version_id(document->archived_output_versions(),
                                    pre_restore_current_version.version_id));
    ASSERT_TRUE(!contains_version_id(document->archived_output_versions(),
                                     baseline_snapshot.value().output_version_id.raw()));

    auto restored_snapshot_it =
        std::find_if(document->recovery_snapshots().begin(),
                     document->recovery_snapshots().end(),
                     [&](const DocumentRecoverySnapshot& candidate) {
                         return candidate.id == baseline_snapshot.value().id;
                     });
    ASSERT_TRUE(restored_snapshot_it != document->recovery_snapshots().end());
    ASSERT_EQ(restored_snapshot_it->state, RecoveryState::Restored);

    ASSERT_EQ(document->recovery_snapshots().size(), static_cast<size_t>(2));
    const auto& pre_restore_guard_snapshot = document->recovery_snapshots().back();
    ASSERT_EQ(pre_restore_guard_snapshot.reason, RecoveryReason::ManualRestore);
    ASSERT_EQ(pre_restore_guard_snapshot.note, "pre-restore guard snapshot");
    ASSERT_EQ(pre_restore_guard_snapshot.output_version_id, pre_restore_current_version_id);
    ASSERT_EQ(pre_restore_guard_snapshot.genealogy.output_version.version_id,
              pre_restore_current_version.version_id);
    return true;
}

TEST(img_document_restore_locked_recovery_snapshot_after_reopen_and_archive_preserves_lineage) {
    ImageDocumentRepository repository(std::make_shared<InMemoryMetadataStore>(), nullptr);

    auto info = make_document_info("LockedRestoreArchive");
    info.canvases[0].boundaries.export_region = PixelRect{0, 0, 256, 256};
    auto document_result = repository.create_document(info);
    ASSERT_TRUE(document_result.ok());
    auto document = document_result.value();

    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Review,
                                      "artist",
                                      "submit for review").ok());
    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Approved,
                                      "lead",
                                      "approve").ok());
    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Locked,
                                      "lead",
                                      "lock").ok());

    document = repository.find(document->id());
    ASSERT_TRUE(document != nullptr);
    const auto locked_output_version = document->genealogy().output_version;

    auto locked_snapshot = repository.checkpoint(document->id(),
                                                 RecoveryReason::Checkpoint,
                                                 "locked checkpoint");
    ASSERT_TRUE(locked_snapshot.ok());
    ASSERT_EQ(locked_snapshot.value().document_state, DocumentState::Locked);
    ASSERT_EQ(locked_snapshot.value().output_version_id.raw(), locked_output_version.version_id);

    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Review,
                                      "lead",
                                      "reopen for edits").ok());
    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Approved,
                                      "lead",
                                      "approve reopened output").ok());
    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Archived,
                                      "ops",
                                      "archive reopened output").ok());

    document = repository.find(document->id());
    ASSERT_TRUE(document != nullptr);
    ASSERT_EQ(document->state(), DocumentState::Archived);
    const auto pre_restore_current_version = document->genealogy().output_version;
    const auto pre_restore_current_version_id = document->genealogy().output_version_id;
    ASSERT_TRUE(pre_restore_current_version_id != locked_snapshot.value().output_version_id);
    ASSERT_TRUE(pre_restore_current_version.locked);
    ASSERT_TRUE(contains_version_id(document->archived_output_versions(),
                                    locked_snapshot.value().output_version_id.raw()));

    ASSERT_TRUE(repository.restore(document->id(),
                                   locked_snapshot.value().id,
                                   "restore-bot").ok());

    document = repository.find(document->id());
    ASSERT_TRUE(document != nullptr);
    ASSERT_EQ(document->state(), DocumentState::Locked);
    const auto restored_current_version = document->genealogy().output_version;
    ASSERT_EQ(document->genealogy().output_version_id.raw(),
              locked_snapshot.value().output_version_id.raw());
    ASSERT_TRUE(document->genealogy().output_version_id != pre_restore_current_version_id);
    ASSERT_EQ(document->genealogy().output_version_id.raw(), restored_current_version.version_id);
    ASSERT_EQ(restored_current_version.version_id,
              locked_snapshot.value().genealogy.output_version.version_id);
    ASSERT_EQ(restored_current_version.parent_version_id,
              locked_snapshot.value().genealogy.output_version.parent_version_id);
    ASSERT_EQ(restored_current_version.lineage_id,
              locked_snapshot.value().genealogy.output_version.lineage_id);
    ASSERT_TRUE(restored_current_version.locked);
    ASSERT_EQ(document->archived_output_versions().size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_version_id(document->archived_output_versions(),
                                    pre_restore_current_version.version_id));
    ASSERT_TRUE(!contains_version_id(document->archived_output_versions(),
                                     locked_snapshot.value().output_version_id.raw()));

    auto restored_snapshot = repository.find_recovery_snapshot(locked_snapshot.value().id);
    ASSERT_TRUE(restored_snapshot.ok());
    ASSERT_EQ(restored_snapshot.value().state, RecoveryState::Restored);
    return true;
}

TEST(img_document_state_flow_recovery_restore_and_search) {
    auto metadata_store = std::make_shared<InMemoryMetadataStore>();
    ImageDocumentRepository repository(metadata_store, nullptr);

    auto document_result = repository.create_document(make_document_info("RecoveryDoc"));
    ASSERT_TRUE(document_result.ok());
    auto document = document_result.value();

    const auto baseline_bounds = document->canvas_bounds();
    auto baseline_snapshot = repository.checkpoint(
        document->id(),
        RecoveryReason::Checkpoint,
        "baseline checkpoint");
    ASSERT_TRUE(baseline_snapshot.ok());

    auto canvases = document->canvases();
    canvases[0].boundaries.export_region = PixelRect{32, 32, 128, 128};
    ASSERT_TRUE(document->set_canvas_regions(canvases).ok());
    ASSERT_TRUE(repository.upsert(document).ok());

    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Review,
                                      "qa",
                                      "review ready").ok());
    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Approved,
                                      "lead",
                                      "approved for archive").ok());
    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Archived,
                                      "ops",
                                      "archived for restore drill").ok());
    document = repository.find(document->id());
    ASSERT_TRUE(document != nullptr);
    const auto pre_restore_current_version_id = document->genealogy().output_version_id;
    ASSERT_TRUE(pre_restore_current_version_id != baseline_snapshot.value().output_version_id);

    DocumentJournalQuery approved_journal_query;
    approved_journal_query.actor = "lead";
    approved_journal_query.action = "state";
    approved_journal_query.to_states.push_back(DocumentState::Approved);
    const auto approved_journal = repository.search_journal(approved_journal_query);
    ASSERT_EQ(approved_journal.size(), static_cast<size_t>(1));
    ASSERT_EQ(approved_journal[0].to_state, DocumentState::Approved);

    DocumentRecoveryQuery baseline_recovery_query;
    baseline_recovery_query.reasons.push_back(RecoveryReason::Checkpoint);
    baseline_recovery_query.text = "baseline checkpoint";
    const auto baseline_recovery_hits =
        repository.search_recovery_snapshots(baseline_recovery_query);
    ASSERT_EQ(baseline_recovery_hits.size(), static_cast<size_t>(1));
    ASSERT_EQ(baseline_recovery_hits[0].id, baseline_snapshot.value().id);

    auto restore_status = repository.restore(document->id(),
                                             baseline_snapshot.value().id,
                                             "restore-bot");
    if (!restore_status.ok()) {
        std::fprintf(stderr, "  restore error: %s\n",
                     restore_status.error().to_string().c_str());
        return false;
    }

    document = repository.find(document->id());
    ASSERT_TRUE(document != nullptr);
    ASSERT_EQ(document->state(), DocumentState::Draft);
    ASSERT_EQ(document->canvas_bounds().x, baseline_bounds.x);
    ASSERT_EQ(document->canvas_bounds().y, baseline_bounds.y);
    ASSERT_EQ(document->canvas_bounds().width, baseline_bounds.width);
    ASSERT_EQ(document->canvas_bounds().height, baseline_bounds.height);
    ASSERT_EQ(document->genealogy().output_version_id.raw(),
              baseline_snapshot.value().output_version_id.raw());
    ASSERT_TRUE(contains_version_id(document->archived_output_versions(),
                                    pre_restore_current_version_id.raw()));
    ASSERT_TRUE(!contains_version_id(document->archived_output_versions(),
                                     baseline_snapshot.value().output_version_id.raw()));

    auto restored_snapshot =
        repository.find_recovery_snapshot(baseline_snapshot.value().id);
    ASSERT_TRUE(restored_snapshot.ok());
    ASSERT_EQ(restored_snapshot.value().state, RecoveryState::Restored);
    ASSERT_EQ(document->recovery_snapshots().size(), static_cast<size_t>(5));

    DocumentJournalQuery restore_journal_query;
    restore_journal_query.action = "restore";
    const auto restore_journal = repository.search_journal(restore_journal_query);
    ASSERT_EQ(restore_journal.size(), static_cast<size_t>(1));
    ASSERT_EQ(restore_journal[0].actor, "restore-bot");

    DocumentRecoveryQuery restored_query;
    restored_query.states.push_back(RecoveryState::Restored);
    restored_query.text = "baseline checkpoint";
    const auto restored_hits = repository.search_recovery_snapshots(restored_query);
    ASSERT_EQ(restored_hits.size(), static_cast<size_t>(1));
    ASSERT_EQ(restored_hits[0].id, baseline_snapshot.value().id);

    ASSERT_TRUE(metadata_string_contains(metadata_store,
                                         restore_journal[0].id.raw(),
                                         "img.journal.search_text",
                                         "recovery snapshot restored"));
    ASSERT_TRUE(metadata_string_contains(metadata_store,
                                         baseline_snapshot.value().id.raw(),
                                         "img.snapshot.search_text",
                                         "baseline checkpoint"));
    return true;
}

TEST(img_document_repository_search_visibility_and_recovery_filters) {
    ImageDocumentRepository repository(std::make_shared<InMemoryMetadataStore>(), nullptr);

    auto fresh_result = repository.create_document(make_document_info("Fresh"));
    ASSERT_TRUE(fresh_result.ok());

    auto reviewed_result = repository.create_document(make_document_info("Reviewed"));
    ASSERT_TRUE(reviewed_result.ok());
    ASSERT_TRUE(repository.transition(reviewed_result.value()->id(),
                                      DocumentState::Review,
                                      "artist",
                                      "review").ok());

    auto archived_result = repository.create_document(make_document_info("Archived"));
    ASSERT_TRUE(archived_result.ok());
    ASSERT_TRUE(repository.transition(archived_result.value()->id(),
                                      DocumentState::Archived,
                                      "ops",
                                      "archive").ok());

    auto invalidated_result = repository.create_document(make_document_info("Invalidated"));
    ASSERT_TRUE(invalidated_result.ok());
    ASSERT_TRUE(repository.transition(invalidated_result.value()->id(),
                                      DocumentState::Invalidated,
                                      "ops",
                                      "invalidate").ok());

    ImageDocumentQuery default_query;
    const auto default_results = repository.search(default_query);
    ASSERT_TRUE(contains_document_id(default_results, fresh_result.value()->id()));
    ASSERT_TRUE(contains_document_id(default_results, reviewed_result.value()->id()));
    ASSERT_TRUE(!contains_document_id(default_results, archived_result.value()->id()));
    ASSERT_TRUE(!contains_document_id(default_results, invalidated_result.value()->id()));

    ImageDocumentQuery archived_query;
    archived_query.states.push_back(DocumentState::Archived);
    const auto archived_hidden = repository.search(archived_query);
    ASSERT_EQ(archived_hidden.size(), static_cast<size_t>(0));
    archived_query.include_archived = true;
    const auto archived_visible = repository.search(archived_query);
    ASSERT_EQ(archived_visible.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(archived_visible, archived_result.value()->id()));

    ImageDocumentQuery invalidated_query;
    invalidated_query.states.push_back(DocumentState::Invalidated);
    const auto invalidated_hidden = repository.search(invalidated_query);
    ASSERT_EQ(invalidated_hidden.size(), static_cast<size_t>(0));
    invalidated_query.include_invalidated = true;
    const auto invalidated_visible = repository.search(invalidated_query);
    ASSERT_EQ(invalidated_visible.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(invalidated_visible, invalidated_result.value()->id()));

    ImageDocumentQuery recovery_only_query;
    recovery_only_query.require_recovery_snapshots = true;
    const auto recovery_only_results = repository.search(recovery_only_query);
    ASSERT_TRUE(!contains_document_id(recovery_only_results, fresh_result.value()->id()));
    ASSERT_TRUE(contains_document_id(recovery_only_results, reviewed_result.value()->id()));
    ASSERT_TRUE(!contains_document_id(recovery_only_results, archived_result.value()->id()));
    ASSERT_TRUE(!contains_document_id(recovery_only_results,
                                      invalidated_result.value()->id()));

    recovery_only_query.include_archived = true;
    recovery_only_query.include_invalidated = true;
    const auto recovery_visible_results = repository.search(recovery_only_query);
    ASSERT_TRUE(!contains_document_id(recovery_visible_results, fresh_result.value()->id()));
    ASSERT_TRUE(contains_document_id(recovery_visible_results, reviewed_result.value()->id()));
    ASSERT_TRUE(contains_document_id(recovery_visible_results, archived_result.value()->id()));
    ASSERT_TRUE(contains_document_id(recovery_visible_results,
                                     invalidated_result.value()->id()));
    return true;
}

TEST(img_document_canvas_lifecycle_metadata_descriptor_and_bound_query) {
    auto metadata_store = std::make_shared<InMemoryMetadataStore>();
    ImageDocumentRepository repository(metadata_store, nullptr);

    auto info = make_document_info("CanvasLifecycle");
    info.project_id = ProjectId::generate();
    info.source_asset_id = StableId::generate();
    info.source_frame_id = SourceFrameId::generate();
    info.source_version_id = SourceVersionId::generate();
    info.source_version.version_id = info.source_version_id.raw();
    info.source_version.lineage_id = StableId::generate();
    info.source_version.parent_version_id = SourceVersionId::generate().raw();
    info.source_version.revision = 3;
    info.source_version_label = "plate-v3";
    info.canvases[0].name = "Base";
    info.canvases[0].usage = "plate";
    info.canvases[0].source_asset_id = info.source_asset_id;
    info.canvases[0].source_frame_id = info.source_frame_id;
    info.canvases[0].source_version_id = info.source_version_id;
    info.canvases.push_back(make_canvas(128, 64, 256, 192));
    info.canvases.back().name = "Overlay";
    info.canvases.back().usage = "mask";
    info.canvases.back().source_asset_id = info.source_asset_id;
    info.canvases.back().source_frame_id = info.source_frame_id;
    info.canvases.back().source_version_id = info.source_version_id;

    const StableId project_anchor_id = info.project_id.raw();
    const StableId timeline_id = StableId::generate();
    const StableId history_id = StableId::generate();
    const StableId delivery_id = StableId::generate();
    info.lifecycle_route = make_test_route(project_anchor_id,
                                           timeline_id,
                                           history_id,
                                           delivery_id);

    auto document_result = repository.create_document(info);
    ASSERT_TRUE(document_result.ok());
    auto document = document_result.value();

    MetadataObjectQuery metadata_query;
    metadata_query.exact_matches.push_back(
        MetadataExactMatch{"img.canvas.object_type", std::string("image_canvas_region")});
    metadata_query.exact_matches.push_back(
        MetadataExactMatch{"img.canvas.lifecycle_bound", true});
    metadata_query.exact_matches.push_back(
        MetadataExactMatch{"img.canvas.lifecycle_project_bound", true});
    metadata_query.exact_matches.push_back(
        MetadataExactMatch{"img.canvas.lifecycle_timeline_bound", true});
    metadata_query.exact_matches.push_back(
        MetadataExactMatch{"img.canvas.lifecycle_history_bound", true});
    metadata_query.exact_matches.push_back(
        MetadataExactMatch{"img.canvas.lifecycle_delivery_bound", true});

    auto canvas_hits = query_metadata_objects(*metadata_store, metadata_query);
    ASSERT_TRUE(canvas_hits.ok());
    ASSERT_EQ(canvas_hits.value().size(), static_cast<size_t>(2));
    ASSERT_TRUE(contains_stable_id(canvas_hits.value(), document->canvases()[0].id.raw()));
    ASSERT_TRUE(contains_stable_id(canvas_hits.value(), document->canvases()[1].id.raw()));

    ASSERT_TRUE(metadata_bool_equals(metadata_store,
                                     document->canvases()[0].id.raw(),
                                     "img.canvas.lifecycle_bound",
                                     true));
    ASSERT_TRUE(metadata_bool_equals(metadata_store,
                                     document->canvases()[0].id.raw(),
                                     "img.canvas.lifecycle_project_bound",
                                     true));
    ASSERT_TRUE(metadata_string_contains(metadata_store,
                                         document->canvases()[0].id.raw(),
                                         "img.canvas.lifecycle.timeline.object_id",
                                         timeline_id.to_string()));
    ASSERT_TRUE(metadata_string_contains(metadata_store,
                                         document->canvases()[0].id.raw(),
                                         "img.canvas.lifecycle.history.object_id",
                                         history_id.to_string()));
    ASSERT_TRUE(metadata_string_contains(metadata_store,
                                         document->canvases()[0].id.raw(),
                                         "img.canvas.lifecycle.delivery.object_id",
                                         delivery_id.to_string()));
    ASSERT_TRUE(metadata_string_contains(metadata_store,
                                         document->canvases()[0].id.raw(),
                                         "img.canvas.source_version_lineage_id",
                                         info.source_version.lineage_id.to_string()));
    ASSERT_TRUE(metadata_string_contains(metadata_store,
                                         document->canvases()[0].id.raw(),
                                         "img.canvas.source_version_parent_version_id",
                                         info.source_version.parent_version_id.to_string()));
    ASSERT_TRUE(metadata_string_contains(metadata_store,
                                         document->canvases()[0].id.raw(),
                                         "img.canvas.source_version_label",
                                         info.source_version_label));

    ImageCanvasWorkspaceBindingOptions options;
    options.binding_key = "img.canvas.lifecycle.overlay";
    options.display_name = "Overlay Lifecycle";
    options.primary_path = ".\\tmp\\canvas-main.json";
    options.recovery_path = ".\\tmp\\canvas-recovery.json";
    options.modified = true;
    auto descriptor = ImageDocumentWorkspaceBridge::describe_canvas(
        *document,
        document->canvases()[1].id,
        options);
    ASSERT_TRUE(descriptor.ok());
    ASSERT_EQ(descriptor.value().canvas_id, document->canvases()[1].id);
    ASSERT_EQ(descriptor.value().owner_document_id, document->id());
    ASSERT_EQ(descriptor.value().display_name, "Overlay Lifecycle");
    ASSERT_EQ(descriptor.value().canvas_name, "Overlay");
    ASSERT_TRUE(descriptor.value().lifecycle_bound);
    ASSERT_TRUE(descriptor.value().project_bound);
    ASSERT_TRUE(descriptor.value().timeline_bound);
    ASSERT_TRUE(descriptor.value().history_bound);
    ASSERT_TRUE(descriptor.value().delivery_bound);
    ASSERT_EQ(descriptor.value().source_version_lineage_id,
              info.source_version.lineage_id);
    ASSERT_EQ(descriptor.value().source_version_parent_version_id,
              info.source_version.parent_version_id);
    ASSERT_EQ(descriptor.value().source_version_label, info.source_version_label);
    ASSERT_EQ(descriptor.value().lifecycle_route.timeline.object_id, timeline_id);
    ASSERT_EQ(descriptor.value().lifecycle_route.history.object_id, history_id);
    ASSERT_EQ(descriptor.value().lifecycle_route.delivery.object_id, delivery_id);

    auto descriptor_json =
        ImageDocumentWorkspaceBridge::serialize_canvas_descriptor_json(descriptor.value());
    ASSERT_TRUE(descriptor_json.ok());
    auto roundtrip =
        ImageDocumentWorkspaceBridge::deserialize_canvas_descriptor_json(
            descriptor_json.value());
    ASSERT_TRUE(roundtrip.ok());
    ASSERT_EQ(roundtrip.value().canvas_id, descriptor.value().canvas_id);
    ASSERT_EQ(roundtrip.value().owner_document_id, descriptor.value().owner_document_id);
    ASSERT_EQ(roundtrip.value().binding_key, descriptor.value().binding_key);
    ASSERT_EQ(roundtrip.value().source_version_lineage_id,
              descriptor.value().source_version_lineage_id);
    ASSERT_EQ(roundtrip.value().source_version_parent_version_id,
              descriptor.value().source_version_parent_version_id);
    ASSERT_EQ(roundtrip.value().source_version_label,
              descriptor.value().source_version_label);
    ASSERT_EQ(roundtrip.value().lifecycle_route.timeline.object_id, timeline_id);
    ASSERT_EQ(roundtrip.value().lifecycle_route.history.object_id, history_id);
    ASSERT_EQ(roundtrip.value().lifecycle_route.delivery.object_id, delivery_id);
    ASSERT_TRUE(roundtrip.value().lifecycle_bound);
    return true;
}

TEST(img_document_repository_require_lifecycle_bound_filters_directly_after_metadata_prefilter) {
    auto metadata_store = std::make_shared<InMemoryMetadataStore>();
    ImageDocumentRepository repository(metadata_store, nullptr);

    auto bound_info = make_document_info("Bound");
    bound_info.project_id = ProjectId::generate();
    bound_info.lifecycle_route = make_test_route(bound_info.project_id.raw(),
                                                 StableId::generate(),
                                                 StableId::generate(),
                                                 StableId::generate());
    auto bound = repository.create_document(bound_info);
    ASSERT_TRUE(bound.ok());

    auto unbound_info = make_document_info("Unbound");
    auto unbound = repository.create_document(unbound_info);
    ASSERT_TRUE(unbound.ok());

    ImageDocumentQuery query;
    query.pixel_format = PixelFormat::RGBA8;
    query.require_lifecycle_bound = true;

    const auto results = repository.search(query);
    ASSERT_EQ(results.size(), static_cast<size_t>(1));
    ASSERT_TRUE(contains_document_id(results, bound.value()->id()));
    ASSERT_TRUE(!contains_document_id(results, unbound.value()->id()));
    return true;
}

TEST(img_document_canvas_workspace_entry_sync_and_restore_roundtrip) {
    auto document = make_document();
    ASSERT_TRUE(document != nullptr);
    ASSERT_TRUE(!document->canvases().empty());

    core::LifecycleKernel lifecycle;

    ImageCanvasWorkspaceBindingOptions options;
    options.binding_key = "img.canvas.restore.main";
    options.display_name = "Main Canvas Restore";
    options.primary_path = ".\\tmp\\img_canvas_workspace_primary.json";
    options.recovery_path = ".\\tmp\\img_canvas_workspace_missing_recovery.json";
    options.modified = true;
    options.restore_on_launch = true;
    options.write_primary_copy = true;
    options.write_recovery_copy = false;

    const auto canvas_id = document->canvases().front().id;
    const auto expected_bounds = document->canvases().front().boundaries.canvas;
    const auto expected_name = document->canvases().front().name;

    ASSERT_TRUE(ImageDocumentWorkspaceBridge::sync_canvas_workspace(
        lifecycle,
        *document,
        canvas_id,
        options).ok());

    const auto entry = lifecycle.workspace_entry(options.binding_key);
    ASSERT_TRUE(entry.has_value());
    ASSERT_EQ(entry->entry_id, canvas_id.raw());
    ASSERT_EQ(entry->surface, std::string("hola.img.canvas"));
    ASSERT_EQ(entry->kind, std::string("image_canvas_region"));
    ASSERT_EQ(entry->display_name, options.display_name);
    ASSERT_TRUE(!entry->metadata_json.empty());

    auto restored = ImageDocumentWorkspaceBridge::restore_canvas(*entry, true);
    ASSERT_TRUE(restored.ok());
    ASSERT_TRUE(restored.value().document != nullptr);
    ASSERT_EQ(restored.value().owner_document_id, document->id());
    ASSERT_EQ(restored.value().canvas_id, canvas_id);

    const auto* restored_canvas = restored.value().canvas();
    ASSERT_TRUE(restored_canvas != nullptr);
    ASSERT_EQ(restored_canvas->name, expected_name);
    ASSERT_EQ(restored_canvas->boundaries.canvas.x, expected_bounds.x);
    ASSERT_EQ(restored_canvas->boundaries.canvas.y, expected_bounds.y);
    ASSERT_EQ(restored_canvas->boundaries.canvas.width, expected_bounds.width);
    ASSERT_EQ(restored_canvas->boundaries.canvas.height, expected_bounds.height);
    return true;
}

TEST(img_document_canvas_workspace_restore_recovers_source_asset_display_metadata_from_entry_descriptor) {
    ImageDocumentCreateInfo info;
    info.name = "CanvasWorkspaceRestoreSourceFallback";
    info.resolution = make_resolution();
    info.canvases.push_back(make_canvas(0, 0, 256, 256));
    info.canvases.push_back(make_canvas(32, 32, 192, 192));
    info.canvases[0].name = "Base";
    info.canvases[1].name = "Overlay";

    auto created = ImageDocument::create(info);
    ASSERT_TRUE(created.ok());
    auto document = created.value();
    ASSERT_TRUE(document->canvases().size() >= static_cast<size_t>(2));

    auto canvases = document->canvases();
    const auto overlay_canvas_id = canvases[1].id;
    const auto overlay_source_asset_id = StableId::generate();
    const std::string overlay_source_asset_name = "WorkspaceOverlayPlate";
    const std::string overlay_source_asset_path = "shots/workspace_overlay_plate.exr";
    canvases[1].source_asset_id = overlay_source_asset_id;
    canvases[1].source_asset_name = overlay_source_asset_name;
    canvases[1].source_asset_path = overlay_source_asset_path;
    ASSERT_TRUE(document->set_canvas_regions(canvases).ok());

    ImageCanvasWorkspaceBindingOptions options;
    options.binding_key = "img.canvas.restore.source-asset-display";
    options.display_name = "Canvas Restore Source Asset Display";
    options.primary_path = ".\\tmp\\img_canvas_workspace_restore_source_asset_display.json";

    auto entry = ImageDocumentWorkspaceBridge::make_canvas_workspace_entry(
        *document,
        overlay_canvas_id,
        options);
    ASSERT_TRUE(entry.ok());

    auto persisted_canvases = document->canvases();
    persisted_canvases[1].source_asset_name.clear();
    persisted_canvases[1].source_asset_path.clear();
    ASSERT_TRUE(document->set_canvas_regions(persisted_canvases).ok());
    ASSERT_TRUE(ImageDocumentWorkspaceBridge::save_document(*document,
                                                            options.primary_path).ok());

    auto restored = ImageDocumentWorkspaceBridge::restore_canvas(entry.value(), false);
    ASSERT_TRUE(restored.ok());
    ASSERT_TRUE(restored.value().document != nullptr);
    ASSERT_EQ(restored.value().canvas_id, overlay_canvas_id);

    const auto* restored_canvas = restored.value().canvas();
    ASSERT_TRUE(restored_canvas != nullptr);
    ASSERT_TRUE(restored_canvas->source_asset_name.empty());
    ASSERT_TRUE(restored_canvas->source_asset_path.empty());
    ASSERT_EQ(restored.value().effective_source_asset_name(), overlay_source_asset_name);
    ASSERT_EQ(restored.value().effective_source_asset_path(), overlay_source_asset_path);
    return true;
}

TEST(img_document_workspace_restore_accepts_fresh_entry_id_when_descriptor_document_id_is_stale) {
    auto document = make_document();
    ASSERT_TRUE(document != nullptr);

    ImageDocumentWorkspaceBindingOptions options;
    options.binding_key = "img.document.restore.stale-descriptor-id";
    options.display_name = "Document Restore Stale Descriptor Id";
    options.primary_path = ".\\tmp\\img_document_workspace_restore_stale_descriptor_id.json";

    ASSERT_TRUE(ImageDocumentWorkspaceBridge::save_document(*document,
                                                            options.primary_path).ok());

    auto entry = ImageDocumentWorkspaceBridge::make_workspace_entry(*document, options);
    ASSERT_TRUE(entry.ok());
    ASSERT_EQ(entry.value().entry_id, document->id().raw());

    auto descriptor =
        ImageDocumentWorkspaceBridge::deserialize_descriptor_json(entry.value().metadata_json);
    ASSERT_TRUE(descriptor.ok());
    descriptor.value().document_id = ImageDocumentId::generate();

    auto metadata_json =
        ImageDocumentWorkspaceBridge::serialize_descriptor_json(descriptor.value());
    ASSERT_TRUE(metadata_json.ok());
    entry.value().metadata_json = std::move(metadata_json.value());

    auto restored_document =
        ImageDocumentWorkspaceBridge::restore_document(entry.value(), false);
    ASSERT_TRUE(restored_document.ok());
    ASSERT_TRUE(restored_document.value() != nullptr);
    ASSERT_EQ(restored_document.value()->id(), document->id());
    ASSERT_EQ(restored_document.value()->name(), document->name());
    return true;
}

TEST(img_document_canvas_workspace_restore_prefers_fresh_entry_id_when_descriptor_canvas_id_is_stale) {
    auto document = make_document();
    ASSERT_TRUE(document != nullptr);
    ASSERT_TRUE(!document->canvases().empty());

    ImageCanvasWorkspaceBindingOptions options;
    options.binding_key = "img.canvas.restore.stale-descriptor-id";
    options.display_name = "Canvas Restore Stale Descriptor Id";
    options.primary_path = ".\\tmp\\img_canvas_workspace_restore_stale_descriptor_id.json";

    const auto canvas_id = document->canvases().front().id;
    ASSERT_TRUE(ImageDocumentWorkspaceBridge::save_document(*document,
                                                            options.primary_path).ok());

    auto entry = ImageDocumentWorkspaceBridge::make_canvas_workspace_entry(
        *document,
        canvas_id,
        options);
    ASSERT_TRUE(entry.ok());
    ASSERT_EQ(entry.value().entry_id, canvas_id.raw());

    auto descriptor =
        ImageDocumentWorkspaceBridge::deserialize_canvas_descriptor_json(
            entry.value().metadata_json);
    ASSERT_TRUE(descriptor.ok());
    descriptor.value().canvas_id = CanvasRegionId::generate();
    descriptor.value().canvas_name.clear();
    descriptor.value().document_name.clear();
    descriptor.value().usage.clear();
    descriptor.value().source_asset_id = StableId{};
    descriptor.value().source_frame_id = SourceFrameId{};
    descriptor.value().source_version_id = SourceVersionId{};
    descriptor.value().source_version_lineage_id = StableId{};
    descriptor.value().source_version_parent_version_id = StableId{};
    descriptor.value().owner_output_version_id = OutputVersionId{};
    descriptor.value().owner_output_version_lineage_id = StableId{};
    descriptor.value().owner_output_version_parent_version_id = StableId{};
    descriptor.value().canvas_bounds = {};
    descriptor.value().crop_bounds = {};
    descriptor.value().visible_bounds = {};
    descriptor.value().export_bounds = {};
    descriptor.value().enabled = false;
    descriptor.value().locked = true;

    auto metadata_json =
        ImageDocumentWorkspaceBridge::serialize_canvas_descriptor_json(
            descriptor.value());
    ASSERT_TRUE(metadata_json.ok());
    entry.value().metadata_json = std::move(metadata_json.value());

    auto restored = ImageDocumentWorkspaceBridge::restore_canvas(entry.value(), false);
    ASSERT_TRUE(restored.ok());
    ASSERT_TRUE(restored.value().document != nullptr);
    ASSERT_EQ(restored.value().canvas_id, canvas_id);
    ASSERT_TRUE(restored.value().canvas() != nullptr);
    ASSERT_EQ(restored.value().canvas()->id, canvas_id);
    return true;
}

TEST(img_document_canvas_workspace_restore_uses_descriptor_canvas_id_when_entry_id_is_blank) {
    auto document = make_document();
    ASSERT_TRUE(document != nullptr);
    ASSERT_TRUE(!document->canvases().empty());

    ImageCanvasWorkspaceBindingOptions options;
    options.binding_key = "img.canvas.restore.blank-entry-id";
    options.display_name = "Canvas Restore Blank Entry Id";
    options.primary_path = ".\\tmp\\img_canvas_workspace_restore_blank_entry_id.json";

    const auto canvas_id = document->canvases().front().id;
    ASSERT_TRUE(ImageDocumentWorkspaceBridge::save_document(*document,
                                                            options.primary_path).ok());

    auto entry = ImageDocumentWorkspaceBridge::make_canvas_workspace_entry(
        *document,
        canvas_id,
        options);
    ASSERT_TRUE(entry.ok());
    entry.value().entry_id = StableId{};

    auto restored = ImageDocumentWorkspaceBridge::restore_canvas(entry.value(), false);
    ASSERT_TRUE(restored.ok());
    ASSERT_TRUE(restored.value().document != nullptr);
    ASSERT_EQ(restored.value().canvas_id, canvas_id);
    ASSERT_TRUE(restored.value().canvas() != nullptr);
    ASSERT_EQ(restored.value().canvas()->id, canvas_id);
    return true;
}

TEST(img_document_canvas_workspace_restore_uses_descriptor_fallback_for_archived_owner_document) {
    ImageDocumentRepository repository(std::make_shared<InMemoryMetadataStore>(), nullptr);

    ImageDocumentCreateInfo info;
    info.name = "CanvasWorkspaceRestoreArchivedOwner";
    info.resolution = make_resolution();
    info.canvases.push_back(make_canvas(0, 0, 256, 256));
    info.canvases.push_back(make_canvas(32, 32, 192, 192));
    info.canvases[0].name = "Base";
    info.canvases[1].name = "Overlay";
    info.canvases[1].source_asset_id = StableId::generate();
    info.canvases[1].source_asset_name = "OverlayPlate";
    info.canvases[1].source_asset_path = "shots/overlay_plate_v010.exr";
    info.canvases[1].source_frame_id = SourceFrameId::generate();
    info.canvases[1].source_version_id = SourceVersionId::generate();
    info.canvases[1].source_version_lineage_id = StableId::generate();
    info.canvases[1].source_version_parent_version_id = StableId::generate();
    info.canvases[1].source_version_label = "overlay-v010";

    auto created = repository.create_document(info);
    ASSERT_TRUE(created.ok());
    auto document = created.value();
    ASSERT_TRUE(document != nullptr);

    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Review,
                                      "artist",
                                      "submit for review").ok());
    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Approved,
                                      "lead",
                                      "approve").ok());
    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Locked,
                                      "lead",
                                      "lock").ok());
    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Archived,
                                      "ops",
                                      "archive").ok());

    document = repository.find(document->id());
    ASSERT_TRUE(document != nullptr);
    ASSERT_EQ(document->state(), DocumentState::Archived);
    ASSERT_TRUE(document->canvases().size() >= static_cast<size_t>(2));

    const auto overlay_canvas_id = document->canvases()[1].id;

    ImageCanvasWorkspaceBindingOptions options;
    options.binding_key = "img.canvas.restore.archived-owner-descriptor";
    options.display_name = "Canvas Restore Archived Owner Descriptor";
    options.primary_path =
        ".\\tmp\\img_canvas_workspace_restore_archived_owner_descriptor.json";

    auto entry = ImageDocumentWorkspaceBridge::make_canvas_workspace_entry(
        *document,
        overlay_canvas_id,
        options);
    ASSERT_TRUE(entry.ok());
    ASSERT_TRUE(ImageDocumentWorkspaceBridge::save_document(*document,
                                                            options.primary_path).ok());

    auto descriptor = ImageDocumentWorkspaceBridge::deserialize_canvas_descriptor_json(
        entry.value().metadata_json);
    ASSERT_TRUE(descriptor.ok());
    entry.value().entry_id = CanvasRegionId::generate().raw();
    descriptor.value().canvas_id = CanvasRegionId::generate();
    descriptor.value().display_name = "Archived Owner Canvas Workspace";
    descriptor.value().canvas_name.clear();
    descriptor.value().usage.clear();

    auto metadata_json =
        ImageDocumentWorkspaceBridge::serialize_canvas_descriptor_json(
            descriptor.value());
    ASSERT_TRUE(metadata_json.ok());
    entry.value().metadata_json = std::move(metadata_json.value());

    auto restored = ImageDocumentWorkspaceBridge::restore_canvas(entry.value(), false);
    ASSERT_TRUE(restored.ok());
    ASSERT_TRUE(restored.value().document != nullptr);
    ASSERT_EQ(restored.value().document->state(), DocumentState::Archived);
    ASSERT_EQ(restored.value().owner_document_id, document->id());
    ASSERT_EQ(restored.value().canvas_id, overlay_canvas_id);

    const auto* restored_canvas = restored.value().canvas();
    ASSERT_TRUE(restored_canvas != nullptr);
    ASSERT_EQ(restored_canvas->id, overlay_canvas_id);
    ASSERT_EQ(restored_canvas->source_asset_id, document->canvases()[1].source_asset_id);
    ASSERT_EQ(restored_canvas->source_version_id, document->canvases()[1].source_version_id);
    ASSERT_EQ(restored_canvas->source_version_label,
              document->canvases()[1].source_version_label);
    return true;
}

TEST(img_document_canvas_workspace_restore_uses_descriptor_fallback_for_invalidated_owner_document) {
    ImageDocumentRepository repository(std::make_shared<InMemoryMetadataStore>(), nullptr);

    ImageDocumentCreateInfo info;
    info.name = "CanvasWorkspaceRestoreInvalidatedOwner";
    info.resolution = make_resolution();
    info.canvases.push_back(make_canvas(0, 0, 256, 256));
    info.canvases.push_back(make_canvas(32, 32, 192, 192));
    info.canvases[0].name = "Base";
    info.canvases[1].name = "Overlay";
    info.canvases[1].source_asset_id = StableId::generate();
    info.canvases[1].source_asset_name = "OverlayPlate";
    info.canvases[1].source_asset_path = "shots/overlay_plate_v011.exr";
    info.canvases[1].source_frame_id = SourceFrameId::generate();
    info.canvases[1].source_version_id = SourceVersionId::generate();
    info.canvases[1].source_version_lineage_id = StableId::generate();
    info.canvases[1].source_version_parent_version_id = StableId::generate();
    info.canvases[1].source_version_label = "overlay-v011";

    auto created = repository.create_document(info);
    ASSERT_TRUE(created.ok());
    auto document = created.value();
    ASSERT_TRUE(document != nullptr);

    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Invalidated,
                                      "ops",
                                      "invalidate").ok());

    document = repository.find(document->id());
    ASSERT_TRUE(document != nullptr);
    ASSERT_EQ(document->state(), DocumentState::Invalidated);
    ASSERT_TRUE(document->canvases().size() >= static_cast<size_t>(2));

    const auto overlay_canvas_id = document->canvases()[1].id;

    ImageCanvasWorkspaceBindingOptions options;
    options.binding_key = "img.canvas.restore.invalidated-owner-descriptor";
    options.display_name = "Canvas Restore Invalidated Owner Descriptor";
    options.primary_path =
        ".\\tmp\\img_canvas_workspace_restore_invalidated_owner_descriptor.json";

    auto entry = ImageDocumentWorkspaceBridge::make_canvas_workspace_entry(
        *document,
        overlay_canvas_id,
        options);
    ASSERT_TRUE(entry.ok());
    ASSERT_TRUE(ImageDocumentWorkspaceBridge::save_document(*document,
                                                            options.primary_path).ok());

    auto descriptor = ImageDocumentWorkspaceBridge::deserialize_canvas_descriptor_json(
        entry.value().metadata_json);
    ASSERT_TRUE(descriptor.ok());
    entry.value().entry_id = CanvasRegionId::generate().raw();
    descriptor.value().canvas_id = CanvasRegionId::generate();
    descriptor.value().display_name = "Invalidated Owner Canvas Workspace";
    descriptor.value().canvas_name.clear();
    descriptor.value().usage.clear();

    auto metadata_json =
        ImageDocumentWorkspaceBridge::serialize_canvas_descriptor_json(
            descriptor.value());
    ASSERT_TRUE(metadata_json.ok());
    entry.value().metadata_json = std::move(metadata_json.value());

    auto restored = ImageDocumentWorkspaceBridge::restore_canvas(entry.value(), false);
    ASSERT_TRUE(restored.ok());
    ASSERT_TRUE(restored.value().document != nullptr);
    ASSERT_EQ(restored.value().document->state(), DocumentState::Invalidated);
    ASSERT_EQ(restored.value().owner_document_id, document->id());
    ASSERT_EQ(restored.value().canvas_id, overlay_canvas_id);

    const auto* restored_canvas = restored.value().canvas();
    ASSERT_TRUE(restored_canvas != nullptr);
    ASSERT_EQ(restored_canvas->id, overlay_canvas_id);
    ASSERT_EQ(restored_canvas->source_asset_id, document->canvases()[1].source_asset_id);
    ASSERT_EQ(restored_canvas->source_version_id, document->canvases()[1].source_version_id);
    ASSERT_EQ(restored_canvas->source_version_label,
              document->canvases()[1].source_version_label);
    return true;
}

TEST(img_document_canvas_workspace_restore_uses_owner_source_display_metadata_when_frame_identity_matches) {
    ImageDocumentCreateInfo info;
    info.name = "CanvasWorkspaceRestoreOwnerSourceFrameFallback";
    info.resolution = make_resolution();
    info.canvases.push_back(make_canvas(0, 0, 256, 256));
    info.canvases.push_back(make_canvas(32, 32, 192, 192));
    info.canvases[0].name = "Base";
    info.canvases[1].name = "Overlay";

    auto created = ImageDocument::create(info);
    ASSERT_TRUE(created.ok());
    auto document = created.value();
    ASSERT_TRUE(document != nullptr);
    ASSERT_TRUE(document->canvases().size() >= static_cast<size_t>(2));

    document->genealogy_.source_label = "OwnerPlate";
    document->genealogy_.source_path = "shots/owner_plate_v012.exr";
    document->genealogy_.source_frame_id = SourceFrameId::generate();

    auto canvases = document->canvases();
    canvases[1].source_asset_id = StableId{};
    canvases[1].source_asset_name.clear();
    canvases[1].source_asset_path.clear();
    canvases[1].source_frame_id = document->genealogy_.source_frame_id;
    canvases[1].source_version_id = SourceVersionId{};
    canvases[1].source_version_lineage_id = StableId{};
    canvases[1].source_version_parent_version_id = StableId{};
    canvases[1].source_version_label.clear();
    ASSERT_TRUE(document->set_canvas_regions(canvases).ok());

    const auto overlay_canvas_id = canvases[1].id;

    ImageCanvasWorkspaceBindingOptions options;
    options.binding_key = "img.canvas.restore.owner-source-frame-display";
    options.display_name = "Canvas Restore Owner Source Frame Display";
    options.primary_path =
        ".\\tmp\\img_canvas_workspace_restore_owner_source_frame_display.json";

    auto entry = ImageDocumentWorkspaceBridge::make_canvas_workspace_entry(
        *document,
        overlay_canvas_id,
        options);
    ASSERT_TRUE(entry.ok());
    ASSERT_TRUE(ImageDocumentWorkspaceBridge::save_document(*document,
                                                            options.primary_path).ok());

    auto restored = ImageDocumentWorkspaceBridge::restore_canvas(entry.value(), false);
    ASSERT_TRUE(restored.ok());
    ASSERT_TRUE(restored.value().document != nullptr);
    ASSERT_EQ(restored.value().canvas_id, overlay_canvas_id);

    const auto* restored_canvas = restored.value().canvas();
    ASSERT_TRUE(restored_canvas != nullptr);
    ASSERT_TRUE(restored_canvas->source_asset_name.empty());
    ASSERT_TRUE(restored_canvas->source_asset_path.empty());
    ASSERT_EQ(restored.value().effective_source_asset_name(), "OwnerPlate");
    ASSERT_EQ(restored.value().effective_source_asset_path(),
              "shots/owner_plate_v012.exr");
    ASSERT_TRUE(restored.value().effective_source_version_label().empty());
    return true;
}

TEST(img_document_canvas_workspace_restore_uses_source_descriptor_metadata_when_display_name_is_stale) {
    ImageDocumentCreateInfo info;
    info.name = "CanvasWorkspaceRestoreSourceDescriptorFallback";
    info.resolution = make_resolution();
    info.canvases.push_back(make_canvas(0, 0, 256, 256));
    info.canvases.push_back(make_canvas(32, 32, 192, 192));
    info.canvases[0].name = "Base";
    info.canvases[1].name = "Overlay";
    info.canvases[0].source_asset_id = StableId::generate();
    info.canvases[0].source_asset_name = "BasePlate";
    info.canvases[0].source_asset_path = "shots/base_plate_v001.exr";
    info.canvases[0].source_version_id = SourceVersionId::generate();
    info.canvases[0].source_version_lineage_id = StableId::generate();
    info.canvases[0].source_version_parent_version_id = StableId::generate();
    info.canvases[0].source_version_label = "base-v001";
    info.canvases[1].source_asset_id = StableId::generate();
    info.canvases[1].source_asset_name = "OverlayPlate";
    info.canvases[1].source_asset_path = "shots/overlay_plate_v003.exr";
    info.canvases[1].source_version_id = SourceVersionId::generate();
    info.canvases[1].source_version_lineage_id = StableId::generate();
    info.canvases[1].source_version_parent_version_id = StableId::generate();
    info.canvases[1].source_version_label = "overlay-v003";

    auto created = ImageDocument::create(info);
    ASSERT_TRUE(created.ok());
    auto document = created.value();
    ASSERT_TRUE(document != nullptr);
    ASSERT_TRUE(document->canvases().size() >= static_cast<size_t>(2));

    const auto overlay_canvas_id = document->canvases()[1].id;

    ImageCanvasWorkspaceBindingOptions options;
    options.binding_key = "img.canvas.restore.source-descriptor-fallback";
    options.display_name = "Canvas Restore Source Descriptor Fallback";
    options.primary_path =
        ".\\tmp\\img_canvas_workspace_restore_source_descriptor_fallback.json";

    auto entry = ImageDocumentWorkspaceBridge::make_canvas_workspace_entry(
        *document,
        overlay_canvas_id,
        options);
    ASSERT_TRUE(entry.ok());
    ASSERT_TRUE(ImageDocumentWorkspaceBridge::save_document(*document,
                                                            options.primary_path).ok());

    auto descriptor = ImageDocumentWorkspaceBridge::deserialize_canvas_descriptor_json(
        entry.value().metadata_json);
    ASSERT_TRUE(descriptor.ok());
    entry.value().entry_id = CanvasRegionId::generate().raw();
    descriptor.value().canvas_id = CanvasRegionId::generate();
    descriptor.value().display_name = "Stale Workspace Label";
    descriptor.value().canvas_name.clear();
    descriptor.value().usage.clear();
    descriptor.value().source_asset_id = StableId{};
    descriptor.value().source_frame_id = SourceFrameId{};
    descriptor.value().source_version_id = SourceVersionId{};
    descriptor.value().source_version_lineage_id = StableId{};
    descriptor.value().source_version_parent_version_id = StableId{};
    descriptor.value().canvas_bounds = {};
    descriptor.value().crop_bounds = {};
    descriptor.value().visible_bounds = {};
    descriptor.value().export_bounds = {};

    auto metadata_json =
        ImageDocumentWorkspaceBridge::serialize_canvas_descriptor_json(
            descriptor.value());
    ASSERT_TRUE(metadata_json.ok());
    entry.value().metadata_json = std::move(metadata_json.value());

    auto restored = ImageDocumentWorkspaceBridge::restore_canvas(entry.value(), false);
    ASSERT_TRUE(restored.ok());
    ASSERT_TRUE(restored.value().document != nullptr);
    ASSERT_EQ(restored.value().canvas_id, overlay_canvas_id);

    const auto* restored_canvas = restored.value().canvas();
    ASSERT_TRUE(restored_canvas != nullptr);
    ASSERT_EQ(restored_canvas->source_asset_name, "OverlayPlate");
    ASSERT_EQ(restored_canvas->source_asset_path, "shots/overlay_plate_v003.exr");
    ASSERT_EQ(restored_canvas->source_version_label, "overlay-v003");
    return true;
}

TEST(img_document_canvas_workspace_restore_uses_source_descriptor_metadata_when_source_identity_is_stale) {
    ImageDocumentCreateInfo info;
    info.name = "CanvasWorkspaceRestoreStaleSourceIdentity";
    info.resolution = make_resolution();
    info.canvases.push_back(make_canvas(0, 0, 256, 256));
    info.canvases.push_back(make_canvas(32, 32, 192, 192));
    info.canvases[0].name = "Base";
    info.canvases[1].name = "Overlay";
    info.canvases[0].source_asset_id = StableId::generate();
    info.canvases[0].source_asset_name = "BasePlate";
    info.canvases[0].source_asset_path = "shots/base_plate_v001.exr";
    info.canvases[0].source_frame_id = SourceFrameId::generate();
    info.canvases[0].source_version_id = SourceVersionId::generate();
    info.canvases[0].source_version_lineage_id = StableId::generate();
    info.canvases[0].source_version_parent_version_id = StableId::generate();
    info.canvases[0].source_version_label = "base-v001";
    info.canvases[1].source_asset_id = StableId::generate();
    info.canvases[1].source_asset_name = "OverlayPlate";
    info.canvases[1].source_asset_path = "shots/overlay_plate_v003.exr";
    info.canvases[1].source_frame_id = SourceFrameId::generate();
    info.canvases[1].source_version_id = SourceVersionId::generate();
    info.canvases[1].source_version_lineage_id = StableId::generate();
    info.canvases[1].source_version_parent_version_id = StableId::generate();
    info.canvases[1].source_version_label = "overlay-v003";

    auto created = ImageDocument::create(info);
    ASSERT_TRUE(created.ok());
    auto document = created.value();
    ASSERT_TRUE(document != nullptr);
    ASSERT_TRUE(document->canvases().size() >= static_cast<size_t>(2));

    const auto overlay_canvas_id = document->canvases()[1].id;

    ImageCanvasWorkspaceBindingOptions options;
    options.binding_key = "img.canvas.restore.stale-source-identity";
    options.display_name = "Canvas Restore Stale Source Identity";
    options.primary_path =
        ".\\tmp\\img_canvas_workspace_restore_stale_source_identity.json";

    auto entry = ImageDocumentWorkspaceBridge::make_canvas_workspace_entry(
        *document,
        overlay_canvas_id,
        options);
    ASSERT_TRUE(entry.ok());
    ASSERT_TRUE(ImageDocumentWorkspaceBridge::save_document(*document,
                                                            options.primary_path).ok());

    auto descriptor = ImageDocumentWorkspaceBridge::deserialize_canvas_descriptor_json(
        entry.value().metadata_json);
    ASSERT_TRUE(descriptor.ok());
    entry.value().entry_id = CanvasRegionId::generate().raw();
    descriptor.value().canvas_id = CanvasRegionId::generate();
    descriptor.value().display_name = "Stale Workspace Label";
    descriptor.value().canvas_name.clear();
    descriptor.value().usage.clear();
    descriptor.value().source_asset_id = StableId::generate();
    descriptor.value().source_frame_id = SourceFrameId::generate();
    descriptor.value().source_version_id = SourceVersionId::generate();
    descriptor.value().source_version_lineage_id = StableId::generate();
    descriptor.value().source_version_parent_version_id = StableId::generate();
    descriptor.value().canvas_bounds = {};
    descriptor.value().crop_bounds = {};
    descriptor.value().visible_bounds = {};
    descriptor.value().export_bounds = {};

    auto metadata_json =
        ImageDocumentWorkspaceBridge::serialize_canvas_descriptor_json(
            descriptor.value());
    ASSERT_TRUE(metadata_json.ok());
    entry.value().metadata_json = std::move(metadata_json.value());

    auto restored = ImageDocumentWorkspaceBridge::restore_canvas(entry.value(), false);
    ASSERT_TRUE(restored.ok());
    ASSERT_TRUE(restored.value().document != nullptr);
    ASSERT_EQ(restored.value().canvas_id, overlay_canvas_id);

    const auto* restored_canvas = restored.value().canvas();
    ASSERT_TRUE(restored_canvas != nullptr);
    ASSERT_EQ(restored_canvas->source_asset_name, "OverlayPlate");
    ASSERT_EQ(restored_canvas->source_asset_path, "shots/overlay_plate_v003.exr");
    ASSERT_EQ(restored_canvas->source_version_label, "overlay-v003");
    return true;
}

TEST(img_document_canvas_workspace_restore_recovers_canvas_when_owner_context_is_stale) {
    ImageDocumentCreateInfo info;
    info.name = "CanvasWorkspaceRestoreStaleOwnerContext";
    info.project_id = ProjectId::generate();
    info.resolution = make_resolution();
    info.canvases.push_back(make_canvas(0, 0, 256, 256));
    info.canvases.push_back(make_canvas(32, 32, 192, 192));
    info.canvases[0].name = "Base";
    info.canvases[1].name = "Overlay";
    info.canvases[0].source_asset_id = StableId::generate();
    info.canvases[0].source_asset_name = "BasePlate";
    info.canvases[0].source_asset_path = "shots/base_plate_v001.exr";
    info.canvases[0].source_frame_id = SourceFrameId::generate();
    info.canvases[0].source_version_id = SourceVersionId::generate();
    info.canvases[0].source_version_lineage_id = StableId::generate();
    info.canvases[0].source_version_parent_version_id = StableId::generate();
    info.canvases[0].source_version_label = "base-v001";
    info.canvases[1].source_asset_id = StableId::generate();
    info.canvases[1].source_asset_name = "OverlayPlate";
    info.canvases[1].source_asset_path = "shots/overlay_plate_v004.exr";
    info.canvases[1].source_frame_id = SourceFrameId::generate();
    info.canvases[1].source_version_id = SourceVersionId::generate();
    info.canvases[1].source_version_lineage_id = StableId::generate();
    info.canvases[1].source_version_parent_version_id = StableId::generate();
    info.canvases[1].source_version_label = "overlay-v004";

    auto created = ImageDocument::create(info);
    ASSERT_TRUE(created.ok());
    auto document = created.value();
    ASSERT_TRUE(document != nullptr);
    ASSERT_TRUE(document->canvases().size() >= static_cast<size_t>(2));

    const auto overlay_canvas_id = document->canvases()[1].id;

    ImageCanvasWorkspaceBindingOptions options;
    options.binding_key = "img.canvas.restore.stale-owner-context";
    options.display_name = "Canvas Restore Stale Owner Context";
    options.primary_path =
        ".\\tmp\\img_canvas_workspace_restore_stale_owner_context.json";

    auto entry = ImageDocumentWorkspaceBridge::make_canvas_workspace_entry(
        *document,
        overlay_canvas_id,
        options);
    ASSERT_TRUE(entry.ok());
    ASSERT_TRUE(ImageDocumentWorkspaceBridge::save_document(*document,
                                                            options.primary_path).ok());

    auto descriptor = ImageDocumentWorkspaceBridge::deserialize_canvas_descriptor_json(
        entry.value().metadata_json);
    ASSERT_TRUE(descriptor.ok());
    entry.value().entry_id = CanvasRegionId::generate().raw();
    descriptor.value().canvas_id = CanvasRegionId::generate();
    descriptor.value().project_id = ProjectId::generate();
    descriptor.value().owner_parent_document_id = ImageDocumentId::generate();
    descriptor.value().display_name = "Stale Owner Context Canvas Workspace";

    auto metadata_json =
        ImageDocumentWorkspaceBridge::serialize_canvas_descriptor_json(
            descriptor.value());
    ASSERT_TRUE(metadata_json.ok());
    entry.value().metadata_json = std::move(metadata_json.value());

    auto restored = ImageDocumentWorkspaceBridge::restore_canvas(entry.value(), false);
    ASSERT_TRUE(restored.ok());
    ASSERT_TRUE(restored.value().document != nullptr);
    ASSERT_EQ(restored.value().canvas_id, overlay_canvas_id);

    const auto* restored_canvas = restored.value().canvas();
    ASSERT_TRUE(restored_canvas != nullptr);
    ASSERT_EQ(restored_canvas->source_asset_id, info.canvases[1].source_asset_id);
    ASSERT_EQ(restored_canvas->source_frame_id, info.canvases[1].source_frame_id);
    ASSERT_EQ(restored_canvas->source_version_id, info.canvases[1].source_version_id);
    ASSERT_EQ(restored_canvas->source_version_label, "overlay-v004");
    return true;
}

TEST(img_document_canvas_workspace_restore_uses_owner_source_descriptor_for_owner_document_match) {
    ImageDocumentCreateInfo info;
    info.name = "CanvasWorkspaceRestoreOwnerSourceDescriptor";
    info.resolution = make_resolution();
    info.canvases.push_back(make_canvas(0, 0, 256, 256));
    info.canvases.push_back(make_canvas(32, 32, 192, 192));
    info.canvases[0].name = "Base";
    info.canvases[1].name = "Overlay";

    auto created = ImageDocument::create(info);
    ASSERT_TRUE(created.ok());
    auto document = created.value();
    ASSERT_TRUE(document != nullptr);
    ASSERT_TRUE(document->canvases().size() >= static_cast<size_t>(2));

    document->genealogy_.source_asset_id = StableId::generate();
    document->genealogy_.source_frame_id = SourceFrameId::generate();
    document->genealogy_.source_version_id = SourceVersionId::generate();
    document->genealogy_.source_version.version_id =
        document->genealogy_.source_version_id.raw();
    document->genealogy_.source_version.lineage_id = StableId::generate();
    document->genealogy_.source_version.parent_version_id =
        SourceVersionId::generate().raw();
    document->genealogy_.source_label = "OwnerPlate";
    document->genealogy_.source_path = "shots/owner_plate_v001.exr";
    document->genealogy_.source_version.label = "owner-v001";
    document->genealogy_.source_version_label =
        document->genealogy_.source_version.label;

    auto canvases = document->canvases();
    canvases[1].source_asset_id = StableId::generate();
    canvases[1].source_asset_name = "OverlayPlate";
    canvases[1].source_asset_path = "shots/overlay_plate_v009.exr";
    canvases[1].source_frame_id = SourceFrameId::generate();
    canvases[1].source_version_id = SourceVersionId::generate();
    canvases[1].source_version_lineage_id = StableId::generate();
    canvases[1].source_version_parent_version_id =
        SourceVersionId::generate().raw();
    canvases[1].source_version_label = "overlay-v009";
    ASSERT_TRUE(document->set_canvas_regions(canvases).ok());

    const auto owner_document_id = document->id();
    const auto overlay_canvas_id = canvases[1].id;

    ImageCanvasWorkspaceBindingOptions options;
    options.binding_key = "img.canvas.restore.owner-source-descriptor";
    options.display_name = "Canvas Restore Owner Source Descriptor";
    options.primary_path =
        ".\\tmp\\img_canvas_workspace_restore_owner_source_descriptor.json";

    auto entry = ImageDocumentWorkspaceBridge::make_canvas_workspace_entry(
        *document,
        overlay_canvas_id,
        options);
    ASSERT_TRUE(entry.ok());
    ASSERT_TRUE(ImageDocumentWorkspaceBridge::save_document(*document,
                                                            options.primary_path).ok());

    auto descriptor = ImageDocumentWorkspaceBridge::deserialize_canvas_descriptor_json(
        entry.value().metadata_json);
    ASSERT_TRUE(descriptor.ok());
    descriptor.value().display_name = "Stale Canvas Workspace";
    descriptor.value().document_name.clear();
    descriptor.value().project_id = ProjectId{};
    descriptor.value().owner_parent_document_id = ImageDocumentId{};
    descriptor.value().owner_output_version_id = OutputVersionId{};
    descriptor.value().owner_output_version_lineage_id = StableId{};
    descriptor.value().owner_output_version_parent_version_id = StableId{};
    descriptor.value().owner_archived_output_version_count = -1;
    descriptor.value().owner_document_state = DocumentState::Approved;

    auto metadata_json =
        ImageDocumentWorkspaceBridge::serialize_canvas_descriptor_json(
            descriptor.value());
    ASSERT_TRUE(metadata_json.ok());
    entry.value().metadata_json = std::move(metadata_json.value());

    ObjectRegistryGuard registry_guard{owner_document_id.raw()};
    ObjectRegistry::instance().unregister(registry_guard.id);

    auto restored = ImageDocumentWorkspaceBridge::restore_canvas(entry.value(), false);
    ASSERT_TRUE(restored.ok());
    ASSERT_TRUE(restored.value().document != nullptr);
    ASSERT_EQ(restored.value().owner_document_id, owner_document_id);
    ASSERT_EQ(restored.value().canvas_id, overlay_canvas_id);

    const auto* restored_canvas = restored.value().canvas();
    ASSERT_TRUE(restored_canvas != nullptr);
    ASSERT_EQ(restored_canvas->source_asset_id, canvases[1].source_asset_id);
    ASSERT_EQ(restored_canvas->source_version_id, canvases[1].source_version_id);
    ASSERT_EQ(restored_canvas->source_version_label, canvases[1].source_version_label);
    return true;
}

TEST(img_document_canvas_workspace_restore_rejects_canvas_source_as_owner_document_when_owner_source_metadata_is_missing) {
    ImageDocumentCreateInfo info;
    info.name = "CanvasWorkspaceRestoreMissingOwnerSource";
    info.resolution = make_resolution();
    info.canvases.push_back(make_canvas(0, 0, 256, 256));
    info.canvases.push_back(make_canvas(32, 32, 192, 192));
    info.canvases[0].name = "Base";
    info.canvases[1].name = "Overlay";

    auto created = ImageDocument::create(info);
    ASSERT_TRUE(created.ok());
    auto document = created.value();
    ASSERT_TRUE(document != nullptr);
    ASSERT_TRUE(document->canvases().size() >= static_cast<size_t>(2));

    document->genealogy_.source_asset_id = StableId::generate();
    document->genealogy_.source_frame_id = SourceFrameId::generate();
    document->genealogy_.source_version_id = SourceVersionId::generate();
    document->genealogy_.source_version.version_id =
        document->genealogy_.source_version_id.raw();
    document->genealogy_.source_version.lineage_id = StableId::generate();
    document->genealogy_.source_version.parent_version_id = StableId::generate();
    document->genealogy_.source_label = "OwnerPlate";
    document->genealogy_.source_path = "shots/owner_plate_v001.exr";
    document->genealogy_.source_version.label = "owner-v001";
    document->genealogy_.source_version_label =
        document->genealogy_.source_version.label;

    auto canvases = document->canvases();
    canvases[1].source_asset_id = StableId::generate();
    canvases[1].source_asset_name = "OverlayPlate";
    canvases[1].source_asset_path = "shots/overlay_plate_v009.exr";
    canvases[1].source_frame_id = SourceFrameId::generate();
    canvases[1].source_version_id = SourceVersionId::generate();
    canvases[1].source_version_lineage_id = StableId::generate();
    canvases[1].source_version_parent_version_id = StableId::generate();
    canvases[1].source_version_label = "overlay-v009";
    ASSERT_TRUE(document->set_canvas_regions(canvases).ok());

    const auto overlay_canvas_id = canvases[1].id;
    const auto overlay_source_asset_id = canvases[1].source_asset_id;
    const auto overlay_source_frame_id = canvases[1].source_frame_id;
    const auto overlay_source_version_id = canvases[1].source_version_id;
    const auto overlay_source_version_lineage_id =
        canvases[1].source_version_lineage_id;
    const auto overlay_source_version_parent_version_id =
        canvases[1].source_version_parent_version_id;

    ImageCanvasWorkspaceBindingOptions options;
    options.binding_key = "img.canvas.restore.missing-owner-source";
    options.display_name = "Canvas Restore Missing Owner Source";
    options.primary_path =
        ".\\tmp\\img_canvas_workspace_restore_missing_owner_source.json";

    auto entry = ImageDocumentWorkspaceBridge::make_canvas_workspace_entry(
        *document,
        overlay_canvas_id,
        options);
    ASSERT_TRUE(entry.ok());

    auto descriptor = ImageDocumentWorkspaceBridge::deserialize_canvas_descriptor_json(
        entry.value().metadata_json);
    ASSERT_TRUE(descriptor.ok());
    descriptor.value().owner_document_id = ImageDocumentId{};
    descriptor.value().project_id = ProjectId{};
    descriptor.value().document_name.clear();
    descriptor.value().owner_parent_document_id = ImageDocumentId{};
    descriptor.value().owner_output_version_id = OutputVersionId{};
    descriptor.value().owner_output_version_lineage_id = StableId{};
    descriptor.value().owner_output_version_parent_version_id = StableId{};
    descriptor.value().owner_archived_output_version_count = -1;
    descriptor.value().owner_document_state = DocumentState::Approved;
    descriptor.value().owner_source_asset_id = StableId{};
    descriptor.value().owner_source_frame_id = SourceFrameId{};
    descriptor.value().owner_source_version_id = SourceVersionId{};
    descriptor.value().owner_source_version_lineage_id = StableId{};
    descriptor.value().owner_source_version_parent_version_id = StableId{};
    descriptor.value().owner_source_label.clear();
    descriptor.value().owner_source_path.clear();
    descriptor.value().owner_source_version_label.clear();

    auto metadata_json =
        ImageDocumentWorkspaceBridge::serialize_canvas_descriptor_json(
            descriptor.value());
    ASSERT_TRUE(metadata_json.ok());
    entry.value().metadata_json = std::move(metadata_json.value());

    ImageDocumentCreateInfo impostor_info = info;
    impostor_info.name = "CanvasWorkspaceRestoreMissingOwnerSourceImpostor";

    auto created_impostor = ImageDocument::create(impostor_info);
    ASSERT_TRUE(created_impostor.ok());
    auto impostor_document = created_impostor.value();
    ASSERT_TRUE(impostor_document != nullptr);
    ASSERT_TRUE(impostor_document->canvases().size() >= static_cast<size_t>(2));

    impostor_document->genealogy_.source_asset_id = overlay_source_asset_id;
    impostor_document->genealogy_.source_frame_id = overlay_source_frame_id;
    impostor_document->genealogy_.source_version_id = overlay_source_version_id;
    impostor_document->genealogy_.source_version.version_id =
        overlay_source_version_id.raw();
    impostor_document->genealogy_.source_version.lineage_id =
        overlay_source_version_lineage_id;
    impostor_document->genealogy_.source_version.parent_version_id =
        overlay_source_version_parent_version_id;
    impostor_document->genealogy_.source_label = "OverlayPlate";
    impostor_document->genealogy_.source_path = "shots/overlay_plate_v009.exr";
    impostor_document->genealogy_.source_version.label = "overlay-v009";
    impostor_document->genealogy_.source_version_label =
        impostor_document->genealogy_.source_version.label;

    auto impostor_canvases = impostor_document->canvases();
    impostor_canvases[1].source_asset_id = overlay_source_asset_id;
    impostor_canvases[1].source_asset_name = "OverlayPlate";
    impostor_canvases[1].source_asset_path = "shots/overlay_plate_v009.exr";
    impostor_canvases[1].source_frame_id = overlay_source_frame_id;
    impostor_canvases[1].source_version_id = overlay_source_version_id;
    impostor_canvases[1].source_version_lineage_id =
        overlay_source_version_lineage_id;
    impostor_canvases[1].source_version_parent_version_id =
        overlay_source_version_parent_version_id;
    impostor_canvases[1].source_version_label = "overlay-v009";
    ASSERT_TRUE(impostor_document->set_canvas_regions(impostor_canvases).ok());

    ASSERT_TRUE(ImageDocumentWorkspaceBridge::save_document(*impostor_document,
                                                            options.primary_path).ok());

    auto restored = ImageDocumentWorkspaceBridge::restore_canvas(entry.value(), false);
    ASSERT_TRUE(!restored.ok());
    return true;
}

TEST(img_document_canvas_workspace_descriptor_preserves_blank_non_owner_source_text_fields) {
    ImageDocumentCreateInfo info;
    info.name = "CanvasWorkspaceDescriptorNonOwnerSourceText";
    info.resolution = make_resolution();
    info.canvases.push_back(make_canvas(0, 0, 256, 256));
    info.canvases.push_back(make_canvas(32, 32, 192, 192));
    info.canvases[0].name = "Base";
    info.canvases[1].name = "Overlay";

    auto created = ImageDocument::create(info);
    ASSERT_TRUE(created.ok());
    auto document = created.value();
    ASSERT_TRUE(document != nullptr);
    ASSERT_TRUE(document->canvases().size() >= static_cast<size_t>(2));

    document->genealogy_.source_asset_id = StableId::generate();
    document->genealogy_.source_label = "OwnerPlate";
    document->genealogy_.source_path = "shots/owner_plate_v001.exr";
    document->genealogy_.source_version_id = SourceVersionId::generate();
    document->genealogy_.source_version.version_id =
        document->genealogy_.source_version_id.raw();
    document->genealogy_.source_version.lineage_id = StableId::generate();
    document->genealogy_.source_version.parent_version_id =
        SourceVersionId::generate().raw();
    document->genealogy_.source_version.label = "owner-v001";
    document->genealogy_.source_version_label =
        document->genealogy_.source_version.label;

    auto canvases = document->canvases();
    canvases[1].source_version_id = SourceVersionId::generate();
    canvases[1].source_version_lineage_id = StableId::generate();
    canvases[1].source_version_parent_version_id =
        SourceVersionId::generate().raw();
    canvases[1].source_asset_name.clear();
    canvases[1].source_asset_path.clear();
    canvases[1].source_version_label.clear();
    ASSERT_TRUE(document->set_canvas_regions(canvases).ok());

    const auto overlay_canvas_id = canvases[1].id;
    auto descriptor = ImageDocumentWorkspaceBridge::describe_canvas(
        *document,
        overlay_canvas_id,
        {},
        nullptr);
    ASSERT_TRUE(descriptor.ok());
    ASSERT_EQ(descriptor.value().owner_source_label, "OwnerPlate");
    ASSERT_EQ(descriptor.value().owner_source_path, "shots/owner_plate_v001.exr");
    ASSERT_EQ(descriptor.value().owner_source_version_label, "owner-v001");
    ASSERT_TRUE(descriptor.value().source_asset_name.empty());
    ASSERT_TRUE(descriptor.value().source_asset_path.empty());
    ASSERT_TRUE(descriptor.value().source_version_label.empty());

    auto metadata_json =
        ImageDocumentWorkspaceBridge::serialize_canvas_descriptor_json(
            descriptor.value());
    ASSERT_TRUE(metadata_json.ok());
    auto roundtrip =
        ImageDocumentWorkspaceBridge::deserialize_canvas_descriptor_json(
            metadata_json.value());
    ASSERT_TRUE(roundtrip.ok());
    ASSERT_TRUE(roundtrip.value().source_asset_name.empty());
    ASSERT_TRUE(roundtrip.value().source_asset_path.empty());
    ASSERT_TRUE(roundtrip.value().source_version_label.empty());
    ASSERT_EQ(roundtrip.value().owner_source_label, "OwnerPlate");
    ASSERT_EQ(roundtrip.value().owner_source_path, "shots/owner_plate_v001.exr");
    ASSERT_EQ(roundtrip.value().owner_source_version_label, "owner-v001");
    return true;
}

TEST(img_document_canvas_workspace_restore_keeps_blank_non_owner_source_text_fields) {
    ImageDocumentCreateInfo info;
    info.name = "CanvasWorkspaceRestoreNonOwnerSourceText";
    info.resolution = make_resolution();
    info.canvases.push_back(make_canvas(0, 0, 256, 256));
    info.canvases.push_back(make_canvas(32, 32, 192, 192));
    info.canvases[0].name = "Base";
    info.canvases[1].name = "Overlay";

    auto created = ImageDocument::create(info);
    ASSERT_TRUE(created.ok());
    auto document = created.value();
    ASSERT_TRUE(document != nullptr);
    ASSERT_TRUE(document->canvases().size() >= static_cast<size_t>(2));

    document->genealogy_.source_asset_id = StableId::generate();
    document->genealogy_.source_label = "OwnerPlate";
    document->genealogy_.source_path = "shots/owner_plate_v001.exr";
    document->genealogy_.source_version_id = SourceVersionId::generate();
    document->genealogy_.source_version.version_id =
        document->genealogy_.source_version_id.raw();
    document->genealogy_.source_version.lineage_id = StableId::generate();
    document->genealogy_.source_version.parent_version_id =
        SourceVersionId::generate().raw();
    document->genealogy_.source_version.label = "owner-v001";
    document->genealogy_.source_version_label =
        document->genealogy_.source_version.label;

    auto canvases = document->canvases();
    canvases[1].source_version_id = SourceVersionId::generate();
    canvases[1].source_version_lineage_id = StableId::generate();
    canvases[1].source_version_parent_version_id =
        SourceVersionId::generate().raw();
    canvases[1].source_asset_name.clear();
    canvases[1].source_asset_path.clear();
    canvases[1].source_version_label.clear();
    ASSERT_TRUE(document->set_canvas_regions(canvases).ok());

    const auto overlay_canvas_id = canvases[1].id;

    ImageCanvasWorkspaceBindingOptions options;
    options.binding_key = "img.canvas.restore.non-owner-source-text";
    options.display_name = "Canvas Restore Non Owner Source Text";
    options.primary_path =
        ".\\tmp\\img_canvas_workspace_restore_non_owner_source_text.json";

    auto entry = ImageDocumentWorkspaceBridge::make_canvas_workspace_entry(
        *document,
        overlay_canvas_id,
        options);
    ASSERT_TRUE(entry.ok());
    ASSERT_TRUE(ImageDocumentWorkspaceBridge::save_document(*document,
                                                            options.primary_path).ok());

    auto descriptor = ImageDocumentWorkspaceBridge::deserialize_canvas_descriptor_json(
        entry.value().metadata_json);
    ASSERT_TRUE(descriptor.ok());
    entry.value().entry_id = CanvasRegionId::generate().raw();
    descriptor.value().canvas_id = CanvasRegionId::generate();

    auto metadata_json =
        ImageDocumentWorkspaceBridge::serialize_canvas_descriptor_json(
            descriptor.value());
    ASSERT_TRUE(metadata_json.ok());
    entry.value().metadata_json = std::move(metadata_json.value());

    auto restored = ImageDocumentWorkspaceBridge::restore_canvas(entry.value(), false);
    ASSERT_TRUE(restored.ok());
    ASSERT_TRUE(restored.value().document != nullptr);
    ASSERT_EQ(restored.value().canvas_id, overlay_canvas_id);

    const auto* restored_canvas = restored.value().canvas();
    ASSERT_TRUE(restored_canvas != nullptr);
    ASSERT_TRUE(restored_canvas->source_asset_name.empty());
    ASSERT_TRUE(restored_canvas->source_asset_path.empty());
    ASSERT_TRUE(restored_canvas->source_version_label.empty());
    ASSERT_TRUE(restored.value().effective_source_asset_name().empty());
    ASSERT_TRUE(restored.value().effective_source_asset_path().empty());
    ASSERT_TRUE(restored.value().effective_source_version_label().empty());
    return true;
}

TEST(img_document_canvas_workspace_restore_does_not_use_owner_source_fallback_when_source_identity_is_unknown) {
    ImageDocumentCreateInfo info;
    info.name = "CanvasWorkspaceRestoreUnknownSourceIdentity";
    info.resolution = make_resolution();
    info.canvases.push_back(make_canvas(0, 0, 256, 256));
    info.canvases.push_back(make_canvas(32, 32, 192, 192));
    info.canvases[0].name = "Base";
    info.canvases[1].name = "Overlay";

    auto created = ImageDocument::create(info);
    ASSERT_TRUE(created.ok());
    auto document = created.value();
    ASSERT_TRUE(document != nullptr);
    ASSERT_TRUE(document->canvases().size() >= static_cast<size_t>(2));

    document->genealogy_.source_asset_id = StableId::generate();
    document->genealogy_.source_label = "OwnerPlate";
    document->genealogy_.source_path = "shots/owner_plate_v001.exr";
    document->genealogy_.source_version_id = SourceVersionId::generate();
    document->genealogy_.source_version.version_id =
        document->genealogy_.source_version_id.raw();
    document->genealogy_.source_version.lineage_id = StableId::generate();
    document->genealogy_.source_version.parent_version_id =
        SourceVersionId::generate().raw();
    document->genealogy_.source_version.label = "owner-v001";
    document->genealogy_.source_version_label =
        document->genealogy_.source_version.label;

    auto canvases = document->canvases();
    canvases[1].source_asset_name.clear();
    canvases[1].source_asset_path.clear();
    canvases[1].source_version_label.clear();
    ASSERT_TRUE(document->set_canvas_regions(canvases).ok());

    const auto overlay_canvas_id = canvases[1].id;

    ImageCanvasWorkspaceBindingOptions options;
    options.binding_key = "img.canvas.restore.unknown-source-identity";
    options.display_name = "Canvas Restore Unknown Source Identity";
    options.primary_path =
        ".\\tmp\\img_canvas_workspace_restore_unknown_source_identity.json";

    auto entry = ImageDocumentWorkspaceBridge::make_canvas_workspace_entry(
        *document,
        overlay_canvas_id,
        options);
    ASSERT_TRUE(entry.ok());
    ASSERT_TRUE(ImageDocumentWorkspaceBridge::save_document(*document,
                                                            options.primary_path).ok());

    auto restored = ImageDocumentWorkspaceBridge::restore_canvas(entry.value(), false);
    ASSERT_TRUE(restored.ok());
    ASSERT_TRUE(restored.value().document != nullptr);
    ASSERT_EQ(restored.value().canvas_id, overlay_canvas_id);

    const auto* restored_canvas = restored.value().canvas();
    ASSERT_TRUE(restored_canvas != nullptr);
    ASSERT_TRUE(restored_canvas->source_asset_id.is_nil());
    ASSERT_TRUE(restored_canvas->source_version_id.is_nil());
    ASSERT_TRUE(restored_canvas->source_asset_name.empty());
    ASSERT_TRUE(restored_canvas->source_asset_path.empty());
    ASSERT_TRUE(restored_canvas->source_version_label.empty());
    ASSERT_TRUE(restored.value().effective_source_asset_name().empty());
    ASSERT_TRUE(restored.value().effective_source_asset_path().empty());
    ASSERT_TRUE(restored.value().effective_source_version_label().empty());
    return true;
}

TEST(img_document_workspace_restore_binding_options_accept_blank_metadata_payload) {
    auto document = make_document();
    ASSERT_TRUE(document != nullptr);

    ImageDocumentWorkspaceBindingOptions options;
    options.binding_key = "img.document.restore.blank";
    options.display_name = "Document Restore Blank Metadata";
    options.primary_path = ".\\tmp\\img_document_workspace_restore_blank.json";
    options.module = "img";
    options.surface = "hola.img.document.restore";
    options.kind = "image_document_restore";
    options.modified = true;
    options.restore_on_launch = false;

    ASSERT_TRUE(ImageDocumentWorkspaceBridge::save_document(*document,
                                                            options.primary_path).ok());

    auto entry = ImageDocumentWorkspaceBridge::make_workspace_entry(*document, options);
    ASSERT_TRUE(entry.ok());
    entry.value().metadata_json = " \n\t";

    const auto restored_options =
        ImageDocumentWorkspaceBridge::restore_document_binding_options(entry.value());
    ASSERT_EQ(restored_options.binding_key, options.binding_key);
    ASSERT_EQ(restored_options.display_name, options.display_name);
    ASSERT_EQ(restored_options.primary_path, entry.value().primary_path);
    ASSERT_EQ(restored_options.module, entry.value().module);
    ASSERT_EQ(restored_options.surface, entry.value().surface);
    ASSERT_EQ(restored_options.kind, entry.value().kind);
    ASSERT_TRUE(restored_options.modified.has_value() && restored_options.modified.value());
    ASSERT_TRUE(restored_options.restore_on_launch.has_value() &&
                !restored_options.restore_on_launch.value());

    auto restored_document =
        ImageDocumentWorkspaceBridge::restore_document(entry.value(), false);
    ASSERT_TRUE(restored_document.ok());

    auto restored_descriptor = ImageDocumentWorkspaceBridge::describe_document(
        *restored_document.value(),
        restored_options);
    ASSERT_TRUE(restored_descriptor.ok());
    ASSERT_EQ(restored_descriptor.value().binding_key, options.binding_key);
    ASSERT_EQ(restored_descriptor.value().display_name, options.display_name);
    ASSERT_EQ(restored_descriptor.value().surface, options.surface);
    ASSERT_EQ(restored_descriptor.value().kind, options.kind);
    ASSERT_TRUE(restored_descriptor.value().modified);
    ASSERT_TRUE(!restored_descriptor.value().restore_on_launch);
    return true;
}

TEST(img_document_canvas_restore_binding_options_accept_blank_metadata_payload) {
    auto document = make_document();
    ASSERT_TRUE(document != nullptr);
    ASSERT_TRUE(!document->canvases().empty());

    ImageCanvasWorkspaceBindingOptions options;
    options.binding_key = "img.canvas.restore.blank";
    options.display_name = "Canvas Restore Blank Metadata";
    options.primary_path = ".\\tmp\\img_canvas_workspace_restore_blank.json";
    options.module = "img";
    options.surface = "hola.img.canvas.restore";
    options.kind = "image_canvas_restore";
    options.modified = true;
    options.restore_on_launch = false;

    ASSERT_TRUE(ImageDocumentWorkspaceBridge::save_document(*document,
                                                            options.primary_path).ok());

    auto entry = ImageDocumentWorkspaceBridge::make_canvas_workspace_entry(
        *document,
        document->canvases().front().id,
        options);
    ASSERT_TRUE(entry.ok());
    entry.value().metadata_json = " \n\t";

    const auto restored_options =
        ImageDocumentWorkspaceBridge::restore_canvas_binding_options(entry.value());
    ASSERT_EQ(restored_options.binding_key, options.binding_key);
    ASSERT_EQ(restored_options.display_name, options.display_name);
    ASSERT_EQ(restored_options.primary_path, entry.value().primary_path);
    ASSERT_EQ(restored_options.module, entry.value().module);
    ASSERT_EQ(restored_options.surface, entry.value().surface);
    ASSERT_EQ(restored_options.kind, entry.value().kind);
    ASSERT_TRUE(restored_options.modified.has_value() && restored_options.modified.value());
    ASSERT_TRUE(restored_options.restore_on_launch.has_value() &&
                !restored_options.restore_on_launch.value());

    auto restored_canvas =
        ImageDocumentWorkspaceBridge::restore_canvas(entry.value(), false);
    ASSERT_TRUE(restored_canvas.ok());

    auto restored_descriptor = ImageDocumentWorkspaceBridge::describe_canvas(
        *restored_canvas.value().document,
        restored_canvas.value().canvas_id,
        restored_options);
    ASSERT_TRUE(restored_descriptor.ok());
    ASSERT_EQ(restored_descriptor.value().binding_key, options.binding_key);
    ASSERT_EQ(restored_descriptor.value().display_name, options.display_name);
    ASSERT_EQ(restored_descriptor.value().surface, options.surface);
    ASSERT_EQ(restored_descriptor.value().kind, options.kind);
    ASSERT_TRUE(restored_descriptor.value().modified);
    ASSERT_TRUE(!restored_descriptor.value().restore_on_launch);
    return true;
}

TEST(img_document_canvas_workspace_descriptor_uses_asset_registry_for_owner_governance) {
    auto metadata_store = std::make_shared<InMemoryMetadataStore>();
    auto asset_registry = std::make_shared<AssetRegistry>();
    ImageDocumentRepository repository(metadata_store, asset_registry);

    AssetInfo asset;
    asset.id = StableId::generate();
    asset.name = "GovernedCanvasPlate";
    asset.source_path = "shots/governed_canvas_plate.exr";
    asset_registry->register_asset(asset);

    auto info = make_document_info("CanvasGovernance");
    info.source_asset_id = asset.id;
    info.source_label = asset.name;
    info.source_path = asset.source_path;
    info.canvases[0].source_asset_id = asset.id;
    info.canvases[0].source_frame_id = SourceFrameId::generate();
    info.canvases[0].source_version_id = SourceVersionId::generate();

    auto document_result = repository.create_document(info);
    ASSERT_TRUE(document_result.ok());
    auto document = document_result.value();
    const auto canvas_id = document->canvases().front().id;

    asset_registry->remove(asset.id);
    ASSERT_TRUE(repository.upsert(document).ok());

    ImageCanvasWorkspaceBindingOptions options;
    options.binding_key = "img.canvas.owner-governance";
    options.display_name = "Canvas Owner Governance";
    options.primary_path = ".\\tmp\\img_canvas_governance_primary.json";

    auto descriptor = ImageDocumentWorkspaceBridge::describe_canvas(
        *document,
        canvas_id,
        options,
        asset_registry.get());
    ASSERT_TRUE(descriptor.ok());
    ASSERT_EQ(descriptor.value().source_asset_name, asset.name);
    ASSERT_EQ(descriptor.value().source_asset_path, asset.source_path);
    ASSERT_TRUE(!descriptor.value().owner_export_ready);
    ASSERT_EQ(descriptor.value().owner_governance_health, GovernanceHealth::Blocked);
    ASSERT_TRUE(metadata_string_contains(metadata_store,
                                        canvas_id.raw(),
                                        "img.canvas.source_asset_name",
                                        asset.name));
    ASSERT_TRUE(metadata_string_contains(metadata_store,
                                        canvas_id.raw(),
                                        "img.canvas.source_asset_path",
                                        asset.source_path));
    ASSERT_TRUE(metadata_bool_equals(metadata_store,
                                     canvas_id.raw(),
                                     "img.canvas.owner_export_ready",
                                     false));
    ASSERT_TRUE(metadata_string_contains(metadata_store,
                                        canvas_id.raw(),
                                        "img.canvas.owner_output_version_id",
                                        document->genealogy().output_version_id.to_string()));
    ASSERT_TRUE(metadata_i64_equals(
        metadata_store,
        canvas_id.raw(),
        "img.canvas.owner_archived_output_version_count",
        static_cast<i64>(document->archived_output_versions().size())));
    ASSERT_TRUE(metadata_string_contains(metadata_store,
                                        canvas_id.raw(),
                                        "img.canvas.owner_governance_health",
                                        "blocked"));

    core::LifecycleKernel lifecycle;
    ASSERT_TRUE(ImageDocumentWorkspaceBridge::sync_canvas_workspace(
        lifecycle,
        *document,
        canvas_id,
        options,
        asset_registry.get()).ok());

    const auto entry = lifecycle.workspace_entry(options.binding_key);
    ASSERT_TRUE(entry.has_value());
    auto roundtrip =
        ImageDocumentWorkspaceBridge::deserialize_canvas_descriptor_json(
            entry->metadata_json);
    ASSERT_TRUE(roundtrip.ok());
    ASSERT_EQ(roundtrip.value().source_asset_name, asset.name);
    ASSERT_EQ(roundtrip.value().source_asset_path, asset.source_path);
    ASSERT_TRUE(!roundtrip.value().owner_export_ready);
    ASSERT_EQ(roundtrip.value().owner_governance_health, GovernanceHealth::Blocked);
    return true;
}

TEST(img_document_canvas_workspace_descriptor_preserves_non_owner_source_asset_display_metadata_after_save_load) {
    ImageDocumentCreateInfo info;
    info.name = "PersistedCanvasSourceDisplay";
    info.resolution = make_resolution();
    info.canvases.push_back(make_canvas(0, 0, 256, 256));
    info.canvases.push_back(make_canvas(32, 32, 192, 192));
    info.canvases[0].name = "Base";
    info.canvases[1].name = "Overlay";

    auto created = ImageDocument::create(info);
    ASSERT_TRUE(created.ok());
    auto document = created.value();
    ASSERT_TRUE(document->canvases().size() >= static_cast<size_t>(2));

    const auto owner_asset_id = StableId::generate();
    document->genealogy_.source_asset_id = owner_asset_id;
    document->genealogy_.source_label = "OwnerPlate";
    document->genealogy_.source_path = "shots/owner_plate.exr";

    auto canvases = document->canvases();
    canvases[1].source_asset_id = StableId::generate();
    canvases[1].source_asset_name = "OverlayPlate";
    canvases[1].source_asset_path = "shots/overlay_plate.exr";
    canvases[1].source_frame_id = SourceFrameId::generate();
    canvases[1].source_version_id = SourceVersionId::generate();
    const auto overlay_canvas_id = canvases[1].id;
    ASSERT_TRUE(document->set_canvas_regions(canvases).ok());

    const std::string path = ".\\tmp\\img_canvas_persisted_source_asset_display.json";
    ASSERT_TRUE(ImageDocumentWorkspaceBridge::save_document(*document, path).ok());

    auto restored = ImageDocumentWorkspaceBridge::load_document(path);
    ASSERT_TRUE(restored.ok());

    auto descriptor = ImageDocumentWorkspaceBridge::describe_canvas(
        *restored.value(),
        overlay_canvas_id,
        {},
        nullptr);
    ASSERT_TRUE(descriptor.ok());
    ASSERT_EQ(descriptor.value().source_asset_id, canvases[1].source_asset_id);
    ASSERT_EQ(descriptor.value().source_asset_name, canvases[1].source_asset_name);
    ASSERT_EQ(descriptor.value().source_asset_path, canvases[1].source_asset_path);
    ASSERT_TRUE(descriptor.value().source_asset_id != restored.value()->genealogy().source_asset_id);

    ImageDocumentRepository repository(std::make_shared<InMemoryMetadataStore>(), nullptr);
    ASSERT_TRUE(repository.upsert(restored.value()).ok());
    ASSERT_TRUE(metadata_string_contains(repository.metadata_store(),
                                         overlay_canvas_id.raw(),
                                         "img.canvas.source_asset_name",
                                         canvases[1].source_asset_name));
    ASSERT_TRUE(metadata_string_contains(repository.metadata_store(),
                                         overlay_canvas_id.raw(),
                                         "img.canvas.source_asset_path",
                                         canvases[1].source_asset_path));
    return true;
}

TEST(img_document_canvas_workspace_descriptor_preserves_non_owner_source_version_descriptor_metadata_after_save_load) {
    ImageDocumentCreateInfo info;
    info.name = "PersistedCanvasSourceVersionDescriptor";
    info.resolution = make_resolution();
    info.canvases.push_back(make_canvas(0, 0, 256, 256));
    info.canvases.push_back(make_canvas(32, 32, 192, 192));
    info.canvases[0].name = "Base";
    info.canvases[1].name = "Overlay";

    auto created = ImageDocument::create(info);
    ASSERT_TRUE(created.ok());
    auto document = created.value();
    ASSERT_TRUE(document->canvases().size() >= static_cast<size_t>(2));

    document->genealogy_.source_asset_id = StableId::generate();
    document->genealogy_.source_version_id = SourceVersionId::generate();
    document->genealogy_.source_version.version_id =
        document->genealogy_.source_version_id.raw();
    document->genealogy_.source_version.lineage_id = StableId::generate();
    document->genealogy_.source_version.parent_version_id =
        SourceVersionId::generate().raw();
    document->genealogy_.source_version.label = "OwnerPlate-v1";
    document->genealogy_.source_version_label = document->genealogy_.source_version.label;

    auto canvases = document->canvases();
    canvases[1].source_asset_id = StableId::generate();
    canvases[1].source_frame_id = SourceFrameId::generate();
    canvases[1].source_version_id = SourceVersionId::generate();
    canvases[1].source_version_lineage_id = StableId::generate();
    canvases[1].source_version_parent_version_id = SourceVersionId::generate().raw();
    canvases[1].source_version_label = "OverlayPlate-v7";
    const auto overlay_canvas_id = canvases[1].id;
    ASSERT_TRUE(document->set_canvas_regions(canvases).ok());

    const std::string path = ".\\tmp\\img_canvas_persisted_source_version_descriptor.json";
    ASSERT_TRUE(ImageDocumentWorkspaceBridge::save_document(*document, path).ok());

    auto restored = ImageDocumentWorkspaceBridge::load_document(path);
    ASSERT_TRUE(restored.ok());

    const auto* restored_canvas = restored.value()->find_canvas(overlay_canvas_id);
    ASSERT_TRUE(restored_canvas != nullptr);
    ASSERT_EQ(restored_canvas->source_version_id, canvases[1].source_version_id);
    ASSERT_EQ(restored_canvas->source_version_lineage_id,
              canvases[1].source_version_lineage_id);
    ASSERT_EQ(restored_canvas->source_version_parent_version_id,
              canvases[1].source_version_parent_version_id);
    ASSERT_EQ(restored_canvas->source_version_label, canvases[1].source_version_label);

    auto descriptor = ImageDocumentWorkspaceBridge::describe_canvas(
        *restored.value(),
        overlay_canvas_id,
        {},
        nullptr);
    ASSERT_TRUE(descriptor.ok());
    ASSERT_EQ(descriptor.value().source_version_id, canvases[1].source_version_id);
    ASSERT_EQ(descriptor.value().source_version_lineage_id,
              canvases[1].source_version_lineage_id);
    ASSERT_EQ(descriptor.value().source_version_parent_version_id,
              canvases[1].source_version_parent_version_id);
    ASSERT_EQ(descriptor.value().source_version_label, canvases[1].source_version_label);
    ASSERT_TRUE(descriptor.value().source_version_id !=
                restored.value()->genealogy().source_version_id);

    ImageDocumentRepository repository(std::make_shared<InMemoryMetadataStore>(), nullptr);
    ASSERT_TRUE(repository.upsert(restored.value()).ok());
    ASSERT_TRUE(metadata_string_contains(repository.metadata_store(),
                                         overlay_canvas_id.raw(),
                                         "img.canvas.source_version_lineage_id",
                                         canvases[1].source_version_lineage_id.to_string()));
    ASSERT_TRUE(metadata_string_contains(
        repository.metadata_store(),
        overlay_canvas_id.raw(),
        "img.canvas.source_version_parent_version_id",
        canvases[1].source_version_parent_version_id.to_string()));
    ASSERT_TRUE(metadata_string_contains(repository.metadata_store(),
                                         overlay_canvas_id.raw(),
                                         "img.canvas.source_version_label",
                                         canvases[1].source_version_label));
    return true;
}

TEST(img_document_restore_rejects_unresolved_governed_dependency) {
    auto asset_registry = std::make_shared<AssetRegistry>();
    AssetInfo asset;
    asset.id = StableId::generate();
    asset.name = "Plate";
    asset.source_path = "shots/plate.exr";
    asset_registry->register_asset(asset);

    ImageDocumentRepository repository(
        std::make_shared<InMemoryMetadataStore>(),
        asset_registry);

    auto info = make_document_info("GovernedRestore");
    info.source_asset_id = asset.id;
    info.source_label = "Plate";
    auto document_result = repository.create_document(info);
    ASSERT_TRUE(document_result.ok());
    auto document = document_result.value();

    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Review,
                                      "qa").ok());
    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Approved,
                                      "qa").ok());

    auto approved_snapshot = repository.checkpoint(document->id(),
                                                   RecoveryReason::Checkpoint,
                                                   "approved checkpoint");
    ASSERT_TRUE(approved_snapshot.ok());

    asset_registry->remove(asset.id);
    ASSERT_TRUE(repository.transition(document->id(),
                                      DocumentState::Archived,
                                      "ops").ok());

    auto restore_status = repository.restore(document->id(),
                                             approved_snapshot.value().id,
                                             "restore-bot");
    ASSERT_TRUE(!restore_status.ok());

    document = repository.find(document->id());
    ASSERT_TRUE(document != nullptr);
    ASSERT_EQ(document->state(), DocumentState::Archived);

    auto stored_snapshot = repository.find_recovery_snapshot(approved_snapshot.value().id);
    ASSERT_TRUE(stored_snapshot.ok());
    ASSERT_EQ(stored_snapshot.value().state, RecoveryState::Captured);
    return true;
}

TEST(img_document_governance_profile_and_workspace_descriptor) {
    auto metadata_store = std::make_shared<InMemoryMetadataStore>();
    ImageDocumentRepository repository(metadata_store, nullptr);

    ImageDocumentCreateInfo info;
    info.name = "GovernanceDoc";
    auto resolution = make_resolution();
    resolution.tiled_storage = true;
    resolution.tile_width = 512;
    resolution.tile_height = 512;
    info.resolution = resolution;

    auto canvas_a = make_canvas(0, 0, 20000, 6000);
    canvas_a.name = "A";
    auto canvas_b = make_canvas(20000, 0, 20000, 6000);
    canvas_b.name = "B";
    auto canvas_c = make_canvas(0, 6000, 20000, 6000);
    canvas_c.name = "C";
    canvas_c.locked = true;
    auto canvas_d = make_canvas(20000, 6000, 20000, 6000);
    canvas_d.name = "D";
    info.canvases = {canvas_a, canvas_b, canvas_c, canvas_d};

    DocumentDependency locator_dependency;
    locator_dependency.kind = DependencyKind::ExternalObject;
    locator_dependency.role = "remote-proof";
    locator_dependency.locator = "s3://proofs/governance.json";
    locator_dependency.required = false;
    locator_dependency.estimated_bytes = 1024;
    info.dependencies.push_back(locator_dependency);

    auto document_result = repository.create_document(info);
    ASSERT_TRUE(document_result.ok());
    auto document = document_result.value();

    const auto profile = document->governance_profile();
    ASSERT_EQ(profile.tier, GovernanceTier::Strict);
    ASSERT_EQ(profile.health, GovernanceHealth::AttentionNeeded);
    ASSERT_TRUE(profile.export_ready);
    ASSERT_TRUE(document->requires_heavyweight_governance());
    ASSERT_EQ(profile.active_canvas_count, 4);
    ASSERT_EQ(profile.external_locator_dependencies, 1);
    ASSERT_TRUE(profile.peak_canvas_area_pixels >= 120000000);

    ImageDocumentQuery search_query;
    search_query.governance_tiers.push_back(GovernanceTier::Strict);
    search_query.governance_health_states.push_back(GovernanceHealth::AttentionNeeded);
    search_query.require_export_ready = true;
    search_query.require_heavyweight_governance = true;
    const auto search_results = repository.search(search_query);
    ASSERT_TRUE(contains_document_id(search_results, document->id()));

    ImageDocumentWorkspaceBindingOptions options;
    options.binding_key = "img.document.governance";
    options.display_name = "Governance Workspace";
    options.primary_path = ".\\tmp\\main.json";
    options.recovery_path = ".\\tmp\\recovery.json";
    options.modified = true;
    options.restore_on_launch = true;
    auto descriptor = ImageDocumentWorkspaceBridge::describe_document(*document, options);
    ASSERT_TRUE(descriptor.ok());
    ASSERT_EQ(descriptor.value().governance_tier, GovernanceTier::Strict);
    ASSERT_EQ(descriptor.value().governance_health, GovernanceHealth::AttentionNeeded);
    ASSERT_TRUE(descriptor.value().export_ready);
    ASSERT_TRUE(descriptor.value().heavyweight_governance);
    ASSERT_EQ(descriptor.value().canvas_count, 4);
    ASSERT_EQ(descriptor.value().active_canvas_count, 4);
    ASSERT_EQ(descriptor.value().external_locator_dependencies, 1);
    ASSERT_EQ(descriptor.value().projected_export_bytes, profile.projected_export_bytes);
    ASSERT_EQ(descriptor.value().estimated_working_set_bytes, profile.projected_recovery_bytes);
    ASSERT_EQ(descriptor.value().peak_canvas_area_pixels, profile.peak_canvas_area_pixels);
    ASSERT_TRUE(!descriptor.value().primary_path.empty());
    ASSERT_TRUE(!descriptor.value().recovery_path.empty());
    return true;
}
