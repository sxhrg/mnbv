#include "hola/text/publication_model.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>

using namespace hola;
using namespace hola::text;

namespace {

[[noreturn]] void fail(const std::string& message) {
    std::cerr << message << std::endl;
    std::exit(1);
}

void require(bool condition, const std::string& message) {
    if (!condition) {
        fail(message);
    }
}

void require_contains_id(const std::vector<StableId>& ids,
                         StableId expected,
                         const std::string& message) {
    if (std::find(ids.begin(), ids.end(), expected) == ids.end()) {
        fail(message);
    }
}

void require_binding_contains_id(
    const std::unordered_map<StableId, std::vector<StableId>, StableIdHash>& bindings,
    StableId key,
    StableId expected,
    const std::string& message) {
    const auto it = bindings.find(key);
    if (it == bindings.end()) {
        fail(message + ": missing binding");
    }
    require_contains_id(it->second, expected, message);
}

void require_anchor_matches(const node::LifecycleAnchor& actual,
                            const node::LifecycleAnchor& expected,
                            const std::string& message) {
    require(actual.kind == expected.kind, message + ": kind mismatch");
    require(actual.object_id == expected.object_id, message + ": object id mismatch");
    require(actual.interface_name == expected.interface_name, message + ": interface mismatch");
    require(actual.external_locator == expected.external_locator, message + ": locator mismatch");
}

void require_route_matches(const node::ObjectLifecycleRoute& actual,
                           const node::ObjectLifecycleRoute& expected,
                           const std::string& message) {
    require_anchor_matches(actual.project, expected.project, message + ": project anchor");
    require_anchor_matches(actual.timeline, expected.timeline, message + ": timeline anchor");
    require_anchor_matches(actual.history, expected.history, message + ": history anchor");
    require_anchor_matches(actual.delivery, expected.delivery, message + ": delivery anchor");
}

void require_close(f32 actual, f32 expected, f32 tolerance, const std::string& message) {
    if (std::fabs(actual - expected) > tolerance) {
        fail(message + ": expected " + std::to_string(expected) +
             ", got " + std::to_string(actual));
    }
}

PublicationLineSegment make_line_segment(f32 start_x, f32 start_y, f32 end_x, f32 end_y) {
    PublicationLineSegment line;
    line.start = {start_x, start_y};
    line.end = {end_x, end_y};
    return line;
}

void require_vec2_close(const algo::Vec2& actual,
                        const algo::Vec2& expected,
                        f32 tolerance,
                        const std::string& message) {
    require_close(actual.x, expected.x, tolerance, message + ": x mismatch");
    require_close(actual.y, expected.y, tolerance, message + ": y mismatch");
}

void require_rect_close(const geo::LayoutRect& actual,
                        const geo::LayoutRect& expected,
                        f32 tolerance,
                        const std::string& message) {
    require_close(actual.x, expected.x, tolerance, message + ": x mismatch");
    require_close(actual.y, expected.y, tolerance, message + ": y mismatch");
    require_close(actual.width, expected.width, tolerance, message + ": width mismatch");
    require_close(actual.height, expected.height, tolerance, message + ": height mismatch");
}

void require_insets_close(const geo::LayoutInsets& actual,
                          const geo::LayoutInsets& expected,
                          f32 tolerance,
                          const std::string& message) {
    require_close(actual.left, expected.left, tolerance, message + ": left mismatch");
    require_close(actual.top, expected.top, tolerance, message + ": top mismatch");
    require_close(actual.right, expected.right, tolerance, message + ": right mismatch");
    require_close(actual.bottom, expected.bottom, tolerance, message + ": bottom mismatch");
}

void require_bounds_close(const geo::LayoutBounds& actual,
                          const geo::LayoutBounds& expected,
                          f32 tolerance,
                          const std::string& message) {
    require_rect_close(actual.trim_box, expected.trim_box, tolerance, message + ": trim box mismatch");
    require_insets_close(actual.bleed, expected.bleed, tolerance, message + ": bleed mismatch");
    require_insets_close(actual.safe_area,
                         expected.safe_area,
                         tolerance,
                         message + ": safe area mismatch");
}

void require_surface_refs_match(const std::vector<PublicationSurfaceRef>& actual,
                                const std::vector<PublicationSurfaceRef>& expected,
                                const std::string& message) {
    require(actual.size() == expected.size(), message + ": surface count mismatch");
    for (size_t index = 0; index < actual.size(); ++index) {
        require(actual[index].kind == expected[index].kind,
                message + ": surface kind mismatch at index " + std::to_string(index));
        require(actual[index].id == expected[index].id,
                message + ": surface id mismatch at index " + std::to_string(index));
    }
}

void require_surface_descriptor_refs_match(
    const std::vector<PublicationSurfaceDescriptor>& actual,
    const std::vector<PublicationSurfaceRef>& expected,
    const std::string& message) {
    require(actual.size() == expected.size(), message + ": surface count mismatch");
    for (size_t index = 0; index < actual.size(); ++index) {
        require(actual[index].surface.kind == expected[index].kind,
                message + ": surface kind mismatch at index " + std::to_string(index));
        require(actual[index].surface.id == expected[index].id,
                message + ": surface id mismatch at index " + std::to_string(index));
    }
}

void require_page_surface_descriptor_matches(const PublicationSurfaceDescriptor& actual,
                                             const PublicationDocument& document,
                                             const PublicationPage& expected,
                                             const std::string& message) {
    require(actual.is_page(), message + ": expected a page descriptor");
    require(!actual.is_artboard(), message + ": page descriptor should not report artboard kind");
    require(actual.surface.kind == PublicationSurfaceKind::Page,
            message + ": descriptor surface kind mismatch");
    require(actual.surface.id == expected.id().raw(), message + ": descriptor surface id mismatch");
    require(actual.document_id == document.id(), message + ": descriptor document id mismatch");
    require(actual.name == expected.name(), message + ": descriptor name mismatch");
    require_bounds_close(actual.bounds, expected.bounds(), 0.001f, message + ": descriptor bounds");
    require_rect_close(actual.trim_rect(),
                       expected.trim_box(),
                       0.001f,
                       message + ": descriptor trim rect");
    require_rect_close(actual.safe_rect(),
                       expected.bounds().safe_box(),
                       0.001f,
                       message + ": descriptor safe rect");
    require_rect_close(actual.bleed_rect(),
                       expected.bounds().bleed_box(),
                       0.001f,
                       message + ": descriptor bleed rect");
    require(actual.template_source_id == expected.template_source_id(),
            message + ": descriptor template source mismatch");
    require(actual.linked_page_id.is_nil(), message + ": page descriptor should not link a page");
    require(actual.page_role == expected.role(), message + ": descriptor page role mismatch");
    require(actual.page_number == expected.page_number(),
            message + ": descriptor page number mismatch");
    require(actual.section_index == expected.section_index(),
            message + ": descriptor section index mismatch");
    require(actual.artboard_order == -1,
            message + ": page descriptor should not expose an artboard order");
    require(actual.facing_page == expected.facing_page(),
            message + ": descriptor facing-page mismatch");
    require(!actual.clip_content,
            message + ": page descriptor should not expose artboard clip-content state");
    require(actual.visible == expected.visible(), message + ": descriptor visible mismatch");
    require(actual.locked == expected.locked(), message + ": descriptor locked mismatch");
    require(actual.template_managed == expected.template_managed(),
            message + ": descriptor template-managed mismatch");
    require(actual.geometry_locked == expected.geometry_locked(),
            message + ": descriptor geometry-locked mismatch");
    require(actual.bleed_locked == expected.bleed_locked(),
            message + ": descriptor bleed-locked mismatch");
    require(actual.safe_area_locked == expected.safe_area_locked(),
            message + ": descriptor safe-area-locked mismatch");
    require(actual.name_locked == expected.name_locked(),
            message + ": descriptor name-locked mismatch");
    require_route_matches(actual.lifecycle_route,
                          expected.lifecycle_route(),
                          message + ": descriptor route mismatch");
    require(actual.approval_state == expected.approval_state(),
            message + ": descriptor approval-state mismatch");
    require(actual.delivery_state == expected.delivery_state(),
            message + ": descriptor delivery-state mismatch");
}

void require_artboard_surface_descriptor_matches(const PublicationSurfaceDescriptor& actual,
                                                 const PublicationDocument& document,
                                                 const PublicationArtboard& expected,
                                                 const std::string& message) {
    require(actual.is_artboard(), message + ": expected an artboard descriptor");
    require(!actual.is_page(), message + ": artboard descriptor should not report page kind");
    require(actual.surface.kind == PublicationSurfaceKind::Artboard,
            message + ": descriptor surface kind mismatch");
    require(actual.surface.id == expected.id().raw(), message + ": descriptor surface id mismatch");
    require(actual.document_id == document.id(), message + ": descriptor document id mismatch");
    require(actual.name == expected.name(), message + ": descriptor name mismatch");
    require_bounds_close(actual.bounds, expected.bounds(), 0.001f, message + ": descriptor bounds");
    require_rect_close(actual.trim_rect(),
                       expected.frame(),
                       0.001f,
                       message + ": descriptor trim rect");
    require_rect_close(actual.safe_rect(),
                       expected.bounds().safe_box(),
                       0.001f,
                       message + ": descriptor safe rect");
    require_rect_close(actual.bleed_rect(),
                       expected.bounds().bleed_box(),
                       0.001f,
                       message + ": descriptor bleed rect");
    require(actual.template_source_id == expected.template_source_id(),
            message + ": descriptor template source mismatch");
    require(actual.linked_page_id == PublicationPageId(expected.linked_page_id()),
            message + ": descriptor linked-page mismatch");
    require(actual.page_number == 0,
            message + ": artboard descriptor should not expose page numbering");
    require(actual.section_index == 0,
            message + ": artboard descriptor should not expose page sections");
    require(actual.page_role == PublicationPageRole::Standard,
            message + ": artboard descriptor should keep the neutral page role");
    require(actual.artboard_order == expected.order(),
            message + ": descriptor artboard order mismatch");
    require(!actual.facing_page,
            message + ": artboard descriptor should not expose facing-page state");
    require(actual.clip_content == expected.clip_content(),
            message + ": descriptor clip-content mismatch");
    require(actual.visible == expected.visible(), message + ": descriptor visible mismatch");
    require(actual.locked == expected.locked(), message + ": descriptor locked mismatch");
    require(actual.template_managed == expected.template_managed(),
            message + ": descriptor template-managed mismatch");
    require(actual.geometry_locked == expected.geometry_locked(),
            message + ": descriptor geometry-locked mismatch");
    require(actual.bleed_locked == expected.bleed_locked(),
            message + ": descriptor bleed-locked mismatch");
    require(actual.safe_area_locked == expected.safe_area_locked(),
            message + ": descriptor safe-area-locked mismatch");
    require(actual.name_locked == expected.name_locked(),
            message + ": descriptor name-locked mismatch");
    require_route_matches(actual.lifecycle_route,
                          expected.lifecycle_route(),
                          message + ": descriptor route mismatch");
    require(actual.approval_state == expected.approval_state(),
            message + ": descriptor approval-state mismatch");
    require(actual.delivery_state == expected.delivery_state(),
            message + ": descriptor delivery-state mismatch");
}

void require_line_segments_match(const std::vector<PublicationLineSegment>& actual,
                                 const std::vector<PublicationLineSegment>& expected,
                                 const std::string& message) {
    require(actual.size() == expected.size(), message + ": line count mismatch");
    for (size_t index = 0; index < actual.size(); ++index) {
        require_vec2_close(actual[index].start,
                           expected[index].start,
                           0.001f,
                           message + ": start mismatch at index " + std::to_string(index));
        require_vec2_close(actual[index].end,
                           expected[index].end,
                           0.001f,
                           message + ": end mismatch at index " + std::to_string(index));
    }
}

void require_rule_grids_match(const std::vector<geo::LayoutRuleGridSpec>& actual,
                              const std::vector<geo::LayoutRuleGridSpec>& expected,
                              const std::string& message) {
    require(actual.size() == expected.size(), message + ": rule grid count mismatch");
    for (size_t index = 0; index < actual.size(); ++index) {
        const auto& lhs = actual[index];
        const auto& rhs = expected[index];
        require(lhs.enabled == rhs.enabled, message + ": rule grid enabled mismatch");
        require(lhs.unit == rhs.unit, message + ": rule grid unit mismatch");
        require_close(lhs.spacing_x, rhs.spacing_x, 0.001f, message + ": rule grid spacing_x mismatch");
        require_close(lhs.spacing_y, rhs.spacing_y, 0.001f, message + ": rule grid spacing_y mismatch");
        require_close(lhs.offset_x, rhs.offset_x, 0.001f, message + ": rule grid offset_x mismatch");
        require_close(lhs.offset_y, rhs.offset_y, 0.001f, message + ": rule grid offset_y mismatch");
        require(lhs.major_every_x == rhs.major_every_x,
                message + ": rule grid major_every_x mismatch");
        require(lhs.major_every_y == rhs.major_every_y,
                message + ": rule grid major_every_y mismatch");
        require(lhs.include_outer_edges == rhs.include_outer_edges,
                message + ": rule grid include_outer_edges mismatch");
    }
}

void require_guides_match(const std::vector<geo::LayoutGuide>& actual,
                          const std::vector<geo::LayoutGuide>& expected,
                          const std::string& message) {
    require(actual.size() == expected.size(), message + ": guide count mismatch");
    for (size_t index = 0; index < actual.size(); ++index) {
        const auto& lhs = actual[index];
        const auto& rhs = expected[index];
        require(lhs.orientation == rhs.orientation, message + ": guide orientation mismatch");
        require(lhs.unit == rhs.unit, message + ": guide unit mismatch");
        require_close(lhs.position, rhs.position, 0.001f, message + ": guide position mismatch");
        require(lhs.enabled == rhs.enabled, message + ": guide enabled mismatch");
    }
}

void require_rule_grid_lines_match(const std::vector<geo::LayoutRuleGridLine>& actual,
                                   const std::vector<geo::LayoutRuleGridLine>& expected,
                                   const std::string& message) {
    require(actual.size() == expected.size(), message + ": rule grid line count mismatch");
    for (size_t index = 0; index < actual.size(); ++index) {
        const auto& lhs = actual[index];
        const auto& rhs = expected[index];
        require(lhs.orientation == rhs.orientation,
                message + ": rule grid line orientation mismatch");
        require_close(lhs.position, rhs.position, 0.001f,
                      message + ": rule grid line position mismatch");
        require(lhs.grid_index == rhs.grid_index, message + ": rule grid line grid index mismatch");
        require(lhs.line_index == rhs.line_index, message + ": rule grid line index mismatch");
        require(lhs.major == rhs.major, message + ": rule grid line major mismatch");
    }
}

void require_path_match(const geo::Path& actual,
                        const geo::Path& expected,
                        f32 tolerance,
                        const std::string& message) {
    require(actual.commands().size() == expected.commands().size(),
            message + ": path command count mismatch");
    require(actual.points().size() == expected.points().size(),
            message + ": path point count mismatch");
    require(actual.commands() == expected.commands(), message + ": path commands mismatch");
    for (size_t index = 0; index < actual.points().size(); ++index) {
        require_vec2_close(actual.points()[index],
                           expected.points()[index],
                           tolerance,
                           message + ": point mismatch at index " + std::to_string(index));
    }
}

void require_guide_lines_match(const std::vector<geo::LayoutGuideLine>& actual,
                               const std::vector<geo::LayoutGuideLine>& expected,
                               const std::string& message) {
    require(actual.size() == expected.size(), message + ": guide line count mismatch");
    for (size_t index = 0; index < actual.size(); ++index) {
        const auto& lhs = actual[index];
        const auto& rhs = expected[index];
        require(lhs.orientation == rhs.orientation, message + ": guide line orientation mismatch");
        require_close(lhs.position, rhs.position, 0.001f, message + ": guide line position mismatch");
        require(lhs.guide_index == rhs.guide_index, message + ": guide line index mismatch");
    }
}

void require_baseline_grid_match(const PublicationBaselineGridSpec& actual,
                                 const PublicationBaselineGridSpec& expected,
                                 const std::string& message) {
    require(actual.enabled == expected.enabled, message + ": baseline grid enabled mismatch");
    require(actual.unit == expected.unit, message + ": baseline grid unit mismatch");
    require_close(actual.spacing, expected.spacing, 0.001f,
                  message + ": baseline grid spacing mismatch");
    require_close(actual.offset, expected.offset, 0.001f,
                  message + ": baseline grid offset mismatch");
    require(actual.major_every == expected.major_every,
            message + ": baseline grid major_every mismatch");
}

void require_crop_mark_spec_match(const PublicationCropMarkSpec& actual,
                                  const PublicationCropMarkSpec& expected,
                                  const std::string& message) {
    require(actual.unit == expected.unit, message + ": crop mark unit mismatch");
    require_close(actual.length, expected.length, 0.001f,
                  message + ": crop mark length mismatch");
    require_close(actual.offset, expected.offset, 0.001f,
                  message + ": crop mark offset mismatch");
}

void require_output_mark_policy_match(const PublicationOutputMarkPolicy& actual,
                                      const PublicationOutputMarkPolicy& expected,
                                      const std::string& message) {
    require(actual.bleed_outline_enabled == expected.bleed_outline_enabled,
            message + ": bleed outline flag mismatch");
    require(actual.crop_marks_enabled == expected.crop_marks_enabled,
            message + ": crop marks flag mismatch");
    require_crop_mark_spec_match(actual.crop_mark_spec,
                                 expected.crop_mark_spec,
                                 message + ": crop mark spec mismatch");
}

void require_baseline_grid_lines_match(const std::vector<PublicationBaselineGridLine>& actual,
                                       const std::vector<PublicationBaselineGridLine>& expected,
                                       const std::string& message) {
    require(actual.size() == expected.size(), message + ": baseline grid line count mismatch");
    for (size_t index = 0; index < actual.size(); ++index) {
        const auto& lhs = actual[index];
        const auto& rhs = expected[index];
        require_close(lhs.position, rhs.position, 0.001f,
                      message + ": baseline grid line position mismatch");
        require(lhs.line_index == rhs.line_index,
                message + ": baseline grid line index mismatch");
        require(lhs.major == rhs.major, message + ": baseline grid line major mismatch");
    }
}

void require_text_flow_regions_match(const std::vector<TextFlowRegion>& actual,
                                     const std::vector<TextFlowRegion>& expected,
                                     const std::string& message) {
    require(actual.size() == expected.size(), message + ": region count mismatch");
    for (size_t index = 0; index < actual.size(); ++index) {
        require_rect_close(actual[index].frame,
                           expected[index].frame,
                           0.001f,
                           message + ": frame mismatch at index " + std::to_string(index));
        require_insets_close(actual[index].padding,
                             expected[index].padding,
                             0.001f,
                             message + ": padding mismatch at index " + std::to_string(index));
    }
}

template <typename T>
T require_ok(Result<T> result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
    return std::move(result).value();
}

void require_ok(Result<void> result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
}

std::vector<StableId> require_approval_ticket_metadata_objects(IMetadataStore& metadata_store,
                                                               StableId ticket_id,
                                                               const std::string& message) {
    MetadataObjectQuery query;
    query.exact_matches.push_back(
        {std::string("publication.approval_ticket.") + ticket_id.to_string(), MetadataValue(true)});
    return require_ok(query_metadata_objects(metadata_store, query), message);
}

void replace_fragment_or_fail(std::string& text,
                              const std::string& source_fragment,
                              const std::string& replacement_fragment,
                              const std::string& message) {
    const auto fragment_pos = text.find(source_fragment);
    require(fragment_pos != std::string::npos, message);
    text.replace(fragment_pos, source_fragment.size(), replacement_fragment);
}

std::string require_string_metadata(IMetadataStore& metadata_store,
                                    StableId object_id,
                                    std::string_view key,
                                    const std::string& message) {
    auto value = require_ok(metadata_store.get(object_id, key), message);
    if (!std::holds_alternative<std::string>(value)) {
        fail(message + ": metadata value is not a string");
    }
    return std::get<std::string>(value);
}

i64 require_i64_metadata(IMetadataStore& metadata_store,
                         StableId object_id,
                         std::string_view key,
                         const std::string& message) {
    auto value = require_ok(metadata_store.get(object_id, key), message);
    if (!std::holds_alternative<i64>(value)) {
        fail(message + ": metadata value is not an i64");
    }
    return std::get<i64>(value);
}

bool require_bool_metadata(IMetadataStore& metadata_store,
                           StableId object_id,
                           std::string_view key,
                           const std::string& message) {
    auto value = require_ok(metadata_store.get(object_id, key), message);
    if (!std::holds_alternative<bool>(value)) {
        fail(message + ": metadata value is not a bool");
    }
    return std::get<bool>(value);
}

std::shared_ptr<PublicationPage> add_named_page(PublicationDocument& document,
                                                std::string name,
                                                const std::string& message) {
    PublicationPageSpec spec;
    spec.name = std::move(name);
    return require_ok(document.add_page(spec), message);
}

PublicationDocument make_document() {
    PublicationDocumentSpec spec;
    spec.name = "Magazine Spread";
    spec.project_id = ProjectId::generate();
    return PublicationDocument(spec);
}

std::shared_ptr<PublicationDocument> make_template_document() {
    PublicationDocumentSpec spec;
    spec.name = "Magazine Master";
    spec.role = PublicationDocumentRole::Template;
    spec.project_id = ProjectId::generate();

    auto document = std::make_shared<PublicationDocument>(spec);

    PublicationPageSpec page_spec;
    page_spec.name = "Master Page";
    page_spec.trim_box = {0.0f, 0.0f, 210.0f, 297.0f};

    require_ok(document->add_page(page_spec), "adding template page failed");
    return document;
}

std::shared_ptr<PublicationDocument> make_template_document_with_artboard() {
    PublicationDocumentSpec spec;
    spec.name = "Magazine Master Spread";
    spec.role = PublicationDocumentRole::Template;
    spec.project_id = ProjectId::generate();

    auto document = std::make_shared<PublicationDocument>(spec);

    PublicationPageSpec page_spec;
    page_spec.name = "Master Page";
    auto page = require_ok(document->add_page(page_spec),
                           "adding template page with artboard failed");

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Master Artboard";
    artboard_spec.linked_page_id = page->id().raw();

    require_ok(document->add_artboard(artboard_spec),
               "adding template artboard failed");
    return document;
}

StableId create_approval_ticket(const std::shared_ptr<effects::ApprovalGovernanceHub>& approval_hub,
                                effects::ApprovalState state) {
    require(approval_hub != nullptr, "publication approval smoke requires an approval hub");
    const auto target = node::make_internal_ref(node::ObjectKind::Project,
                                                StableId::generate(),
                                                {},
                                                "hola.test.PublicationApprovalTarget",
                                                "hola.test.publication_approval_target");
    auto ticket = require_ok(approval_hub->create_ticket(target, "publication-smoke"),
                             "creating publication approval ticket failed");
    require_ok(approval_hub->set_ticket_state(ticket->ticket_id, state),
               "setting publication approval ticket state failed");
    return ticket->ticket_id;
}

void assert_document_surface_geometry_uses_trim_safe_and_bleed() {
    auto document = make_document();

    PublicationPageSpec page_spec;
    page_spec.name = "Front";
    page_spec.trim_box = {10.0f, 20.0f, 200.0f, 300.0f};
    page_spec.bleed = {3.0f, 4.0f, 5.0f, 6.0f};
    page_spec.safe_area = {8.0f, 10.0f, 12.0f, 14.0f};

    auto page = require_ok(document.add_page(page_spec), "adding publication page failed");

    const auto trim = require_ok(
        document.surface_rect(PublicationSurfaceRef::from_page(page->id()),
                              geo::LayoutSurfaceArea::TrimBox),
        "querying trim box failed");
    const auto safe = require_ok(
        document.surface_rect(PublicationSurfaceRef::from_page(page->id()),
                              geo::LayoutSurfaceArea::SafeBox),
        "querying safe box failed");
    const auto bleed = require_ok(
        document.surface_rect(PublicationSurfaceRef::from_page(page->id()),
                              geo::LayoutSurfaceArea::BleedBox),
        "querying bleed box failed");

    require_close(trim.x, 10.0f, 0.001f, "trim box should preserve page origin");
    require_close(trim.width, 200.0f, 0.001f, "trim box should preserve page width");
    require_close(safe.x, 18.0f, 0.001f, "safe box should inset from the left");
    require_close(safe.y, 30.0f, 0.001f, "safe box should inset from the top");
    require_close(safe.width, 180.0f, 0.001f, "safe box should reduce width by both insets");
    require_close(safe.height, 276.0f, 0.001f, "safe box should reduce height by both insets");
    require_close(bleed.x, 7.0f, 0.001f, "bleed box should expand to the left");
    require_close(bleed.y, 16.0f, 0.001f, "bleed box should expand to the top");
    require_close(bleed.width, 208.0f, 0.001f, "bleed box should expand width");
    require_close(bleed.height, 310.0f, 0.001f, "bleed box should expand height");
}

void assert_artboard_bleed_contributes_to_document_extent() {
    auto document = make_document();

    PublicationPageSpec page_spec;
    page_spec.trim_box = {0.0f, 0.0f, 100.0f, 120.0f};
    page_spec.bleed = geo::LayoutInsets::uniform(2.0f);

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Poster";
    artboard_spec.frame = {160.0f, 10.0f, 50.0f, 40.0f};
    artboard_spec.bleed = {1.0f, 2.0f, 3.0f, 4.0f};
    artboard_spec.safe_area = geo::LayoutInsets::uniform(5.0f);

    require_ok(document.add_page(page_spec), "adding extent page failed");
    auto artboard =
        require_ok(document.add_artboard(artboard_spec), "adding extent artboard failed");

    const auto artboard_safe = require_ok(
        document.surface_rect(PublicationSurfaceRef::from_artboard(artboard->id()),
                              geo::LayoutSurfaceArea::SafeBox),
        "querying artboard safe box failed");

    require_close(artboard_safe.x, 165.0f, 0.001f, "artboard safe box should inset left");
    require_close(artboard_safe.width, 40.0f, 0.001f, "artboard safe box should shrink width");

    const auto extent = document.document_extent();
    require_close(extent.x, -2.0f, 0.001f, "document extent should include page bleed");
    require_close(extent.y, -2.0f, 0.001f, "document extent should include top bleed");
    require_close(extent.width, 215.0f, 0.001f, "document extent should span page and artboard bleed");
    require_close(extent.height, 124.0f, 0.001f, "document extent should preserve tallest bleed box");
}

void assert_surface_output_geometry_resolves_bleed_safe_area_outline_and_crop_marks() {
    PublicationDocumentSpec spec;
    spec.name = "Output Geometry";
    spec.project_id = ProjectId::generate();
    spec.unit = geo::LayoutUnit::Millimeter;
    PublicationDocument document(spec);

    PublicationPageSpec page_spec;
    page_spec.name = "Bleed Page";
    page_spec.trim_box = {10.0f, 20.0f, 100.0f, 60.0f};
    page_spec.bleed = {3.0f, 4.0f, 5.0f, 6.0f};
    page_spec.safe_area = {8.0f, 7.0f, 6.0f, 5.0f};
    auto page = require_ok(document.add_page(page_spec), "adding bleed geometry page failed");

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Bleed Artboard";
    artboard_spec.frame = {130.0f, 15.0f, 80.0f, 50.0f};
    artboard_spec.bleed = geo::LayoutInsets::uniform(2.0f);
    artboard_spec.safe_area = {4.0f, 3.0f, 2.0f, 1.0f};
    auto artboard =
        require_ok(document.add_artboard(artboard_spec), "adding bleed geometry artboard failed");

    PublicationCropMarkSpec crop_spec;
    crop_spec.unit = geo::LayoutUnit::Point;
    crop_spec.length = 18.0f;
    crop_spec.offset = 9.0f;

    geo::LayoutUnitContext context;
    context.dpi = 300.0f;
    context.zoom = 1.0f;

    const f32 crop_length_mm = geo::convert_layout_units(
        crop_spec.length,
        crop_spec.unit,
        geo::LayoutUnit::Millimeter,
        context);
    const f32 crop_offset_mm = geo::convert_layout_units(
        crop_spec.offset,
        crop_spec.unit,
        geo::LayoutUnit::Millimeter,
        context);

    const auto page_bleed_outline = require_ok(
        document.surface_bleed_outline_lines(PublicationSurfaceRef::from_page(page->id())),
        "resolving page bleed outline failed");
    const auto page_safe_area_outline = require_ok(
        document.surface_safe_area_outline_lines(PublicationSurfaceRef::from_page(page->id())),
        "resolving page safe area outline failed");
    const auto page_crop_marks = require_ok(
        document.surface_crop_mark_lines(PublicationSurfaceRef::from_page(page->id()),
                                         crop_spec,
                                         context),
        "resolving page crop marks failed");

    const std::vector<PublicationLineSegment> expected_page_bleed_outline{
        make_line_segment(7.0f, 16.0f, 115.0f, 16.0f),
        make_line_segment(115.0f, 16.0f, 115.0f, 86.0f),
        make_line_segment(115.0f, 86.0f, 7.0f, 86.0f),
        make_line_segment(7.0f, 86.0f, 7.0f, 16.0f),
    };
    const std::vector<PublicationLineSegment> expected_page_safe_area_outline{
        make_line_segment(18.0f, 27.0f, 104.0f, 27.0f),
        make_line_segment(104.0f, 27.0f, 104.0f, 75.0f),
        make_line_segment(104.0f, 75.0f, 18.0f, 75.0f),
        make_line_segment(18.0f, 75.0f, 18.0f, 27.0f),
    };
    const std::vector<PublicationLineSegment> expected_page_crop_marks{
        make_line_segment(10.0f, 16.0f - crop_offset_mm - crop_length_mm, 10.0f, 16.0f - crop_offset_mm),
        make_line_segment(7.0f - crop_offset_mm - crop_length_mm, 20.0f, 7.0f - crop_offset_mm, 20.0f),
        make_line_segment(110.0f, 16.0f - crop_offset_mm - crop_length_mm, 110.0f, 16.0f - crop_offset_mm),
        make_line_segment(115.0f + crop_offset_mm, 20.0f, 115.0f + crop_offset_mm + crop_length_mm, 20.0f),
        make_line_segment(10.0f, 86.0f + crop_offset_mm, 10.0f, 86.0f + crop_offset_mm + crop_length_mm),
        make_line_segment(7.0f - crop_offset_mm - crop_length_mm, 80.0f, 7.0f - crop_offset_mm, 80.0f),
        make_line_segment(110.0f, 86.0f + crop_offset_mm, 110.0f, 86.0f + crop_offset_mm + crop_length_mm),
        make_line_segment(115.0f + crop_offset_mm, 80.0f, 115.0f + crop_offset_mm + crop_length_mm, 80.0f),
    };

    require_line_segments_match(page_bleed_outline,
                                expected_page_bleed_outline,
                                "page bleed outline should resolve from the bleed box");
    require_line_segments_match(page_safe_area_outline,
                                expected_page_safe_area_outline,
                                "page safe area outline should resolve from the safe box");
    require_line_segments_match(page_crop_marks,
                                expected_page_crop_marks,
                                "page crop marks should resolve from trim and bleed geometry");

    const auto artboard_bleed_outline = require_ok(
        document.surface_bleed_outline_lines(PublicationSurfaceRef::from_artboard(artboard->id())),
        "resolving artboard bleed outline failed");
    const auto artboard_safe_area_outline = require_ok(
        document.surface_safe_area_outline_lines(PublicationSurfaceRef::from_artboard(artboard->id())),
        "resolving artboard safe area outline failed");
    const auto artboard_crop_marks = require_ok(
        document.surface_crop_mark_lines(PublicationSurfaceRef::from_artboard(artboard->id()),
                                         crop_spec,
                                         context),
        "resolving artboard crop marks failed");

    const std::vector<PublicationLineSegment> expected_artboard_bleed_outline{
        make_line_segment(128.0f, 13.0f, 212.0f, 13.0f),
        make_line_segment(212.0f, 13.0f, 212.0f, 67.0f),
        make_line_segment(212.0f, 67.0f, 128.0f, 67.0f),
        make_line_segment(128.0f, 67.0f, 128.0f, 13.0f),
    };
    const std::vector<PublicationLineSegment> expected_artboard_safe_area_outline{
        make_line_segment(134.0f, 18.0f, 208.0f, 18.0f),
        make_line_segment(208.0f, 18.0f, 208.0f, 64.0f),
        make_line_segment(208.0f, 64.0f, 134.0f, 64.0f),
        make_line_segment(134.0f, 64.0f, 134.0f, 18.0f),
    };
    const std::vector<PublicationLineSegment> expected_artboard_crop_marks{
        make_line_segment(130.0f, 13.0f - crop_offset_mm - crop_length_mm, 130.0f, 13.0f - crop_offset_mm),
        make_line_segment(128.0f - crop_offset_mm - crop_length_mm, 15.0f, 128.0f - crop_offset_mm, 15.0f),
        make_line_segment(210.0f, 13.0f - crop_offset_mm - crop_length_mm, 210.0f, 13.0f - crop_offset_mm),
        make_line_segment(212.0f + crop_offset_mm, 15.0f, 212.0f + crop_offset_mm + crop_length_mm, 15.0f),
        make_line_segment(130.0f, 67.0f + crop_offset_mm, 130.0f, 67.0f + crop_offset_mm + crop_length_mm),
        make_line_segment(128.0f - crop_offset_mm - crop_length_mm, 65.0f, 128.0f - crop_offset_mm, 65.0f),
        make_line_segment(210.0f, 67.0f + crop_offset_mm, 210.0f, 67.0f + crop_offset_mm + crop_length_mm),
        make_line_segment(212.0f + crop_offset_mm, 65.0f, 212.0f + crop_offset_mm + crop_length_mm, 65.0f),
    };

    require_line_segments_match(artboard_bleed_outline,
                                expected_artboard_bleed_outline,
                                "artboard bleed outline should resolve from the bleed box");
    require_line_segments_match(artboard_safe_area_outline,
                                expected_artboard_safe_area_outline,
                                "artboard safe area outline should resolve from the safe box");
    require_line_segments_match(artboard_crop_marks,
                                expected_artboard_crop_marks,
                                "artboard crop marks should resolve from trim and bleed geometry");
}

void assert_zero_bleed_surfaces_suppress_output_marks() {
    auto document = make_document();

    PublicationPageSpec page_spec;
    page_spec.name = "Trim Only Page";
    page_spec.trim_box = {0.0f, 0.0f, 80.0f, 50.0f};
    page_spec.bleed = {};
    auto page = require_ok(document.add_page(page_spec), "adding zero-bleed page failed");

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Trim Only Artboard";
    artboard_spec.frame = {100.0f, 10.0f, 40.0f, 30.0f};
    artboard_spec.bleed = {};
    auto artboard =
        require_ok(document.add_artboard(artboard_spec), "adding zero-bleed artboard failed");

    require(require_ok(
                document.surface_bleed_outline_lines(PublicationSurfaceRef::from_page(page->id())),
                "resolving zero-bleed page outline failed")
                .empty(),
            "zero-bleed page should suppress bleed outline lines");
    require(require_ok(
                document.surface_crop_mark_lines(PublicationSurfaceRef::from_page(page->id())),
                "resolving zero-bleed page crop marks failed")
                .empty(),
            "zero-bleed page should suppress crop marks");
    require(require_ok(document.surface_bleed_outline_lines(
                           PublicationSurfaceRef::from_artboard(artboard->id())),
                       "resolving zero-bleed artboard outline failed")
                .empty(),
            "zero-bleed artboard should suppress bleed outline lines");
    require(require_ok(
                document.surface_crop_mark_lines(PublicationSurfaceRef::from_artboard(artboard->id())),
                "resolving zero-bleed artboard crop marks failed")
                .empty(),
            "zero-bleed artboard should suppress crop marks");
}

void assert_output_geometry_round_trips_through_json() {
    PublicationDocumentSpec spec;
    spec.name = "Output Geometry Round Trip";
    spec.project_id = ProjectId::generate();
    spec.unit = geo::LayoutUnit::Millimeter;
    PublicationDocument document(spec);

    PublicationPageSpec page_spec;
    page_spec.name = "Round Trip Page";
    page_spec.trim_box = {15.0f, 25.0f, 90.0f, 55.0f};
    page_spec.bleed = {4.0f, 3.0f, 2.0f, 5.0f};
    auto page = require_ok(document.add_page(page_spec), "adding round-trip page failed");

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Round Trip Artboard";
    artboard_spec.frame = {130.0f, 40.0f, 70.0f, 45.0f};
    artboard_spec.bleed = {1.0f, 2.0f, 3.0f, 4.0f};
    auto artboard =
        require_ok(document.add_artboard(artboard_spec), "adding round-trip artboard failed");

    PublicationCropMarkSpec crop_spec;
    crop_spec.unit = geo::LayoutUnit::Point;
    crop_spec.length = 12.0f;
    crop_spec.offset = 6.0f;

    geo::LayoutUnitContext context;
    context.dpi = 144.0f;
    context.zoom = 2.0f;

    const auto expected_page_bleed = require_ok(
        document.surface_bleed_outline_lines(PublicationSurfaceRef::from_page(page->id())),
        "resolving original page bleed outline failed");
    const auto expected_page_crop = require_ok(
        document.surface_crop_mark_lines(PublicationSurfaceRef::from_page(page->id()),
                                         crop_spec,
                                         context),
        "resolving original page crop marks failed");
    const auto expected_artboard_bleed = require_ok(
        document.surface_bleed_outline_lines(PublicationSurfaceRef::from_artboard(artboard->id())),
        "resolving original artboard bleed outline failed");
    const auto expected_artboard_crop = require_ok(
        document.surface_crop_mark_lines(PublicationSurfaceRef::from_artboard(artboard->id()),
                                         crop_spec,
                                         context),
        "resolving original artboard crop marks failed");

    const auto json = require_ok(document.serialize_json(),
                                 "serializing output geometry round-trip document failed");
    auto restored = require_ok(PublicationDocument::deserialize_json(json),
                               "deserializing output geometry round-trip document failed");

    auto restored_page = restored->page_at(0);
    auto restored_artboard = restored->artboard_at(0);
    require(restored_page != nullptr, "restored output geometry document should preserve the page");
    require(restored_artboard != nullptr,
            "restored output geometry document should preserve the artboard");

    const auto restored_page_bleed = require_ok(
        restored->surface_bleed_outline_lines(PublicationSurfaceRef::from_page(restored_page->id())),
        "resolving restored page bleed outline failed");
    const auto restored_page_crop = require_ok(
        restored->surface_crop_mark_lines(PublicationSurfaceRef::from_page(restored_page->id()),
                                          crop_spec,
                                          context),
        "resolving restored page crop marks failed");
    const auto restored_artboard_bleed = require_ok(
        restored->surface_bleed_outline_lines(
            PublicationSurfaceRef::from_artboard(restored_artboard->id())),
        "resolving restored artboard bleed outline failed");
    const auto restored_artboard_crop = require_ok(
        restored->surface_crop_mark_lines(PublicationSurfaceRef::from_artboard(restored_artboard->id()),
                                          crop_spec,
                                          context),
        "resolving restored artboard crop marks failed");

    require_line_segments_match(restored_page_bleed,
                                expected_page_bleed,
                                "restored page bleed outline should match the original geometry");
    require_line_segments_match(restored_page_crop,
                                expected_page_crop,
                                "restored page crop marks should match the original geometry");
    require_line_segments_match(restored_artboard_bleed,
                                expected_artboard_bleed,
                                "restored artboard bleed outline should match the original geometry");
    require_line_segments_match(restored_artboard_crop,
                                expected_artboard_crop,
                                "restored artboard crop marks should match the original geometry");
}

void assert_invalid_insets_are_rejected() {
    auto document = make_document();

    PublicationPageSpec invalid_page;
    invalid_page.safe_area = {-1.0f, 0.0f, 0.0f, 0.0f};
    auto invalid = document.add_page(invalid_page);
    require(!invalid.ok(), "negative safe area should be rejected");

    PublicationArtboard artboard;
    require_ok(artboard.set_safe_area(geo::LayoutInsets::uniform(2.0f)),
               "setting valid safe area should succeed");
    auto invalid_bleed = artboard.set_bleed({0.0f, -2.0f, 0.0f, 0.0f});
    require(!invalid_bleed.ok(), "negative artboard bleed should be rejected");
}

void assert_workspace_tracks_surface_visibility_flags() {
    auto document = make_document();
    require(document.workspace() != nullptr, "document should provision a default workspace");
    require(document.workspace()->show_bleed(), "workspace should show bleed by default");
    require(document.workspace()->show_safe_area(), "workspace should show safe area by default");

    auto page = require_ok(document.add_page(), "adding workspace test page failed");
    const auto surface = PublicationSurfaceRef::from_page(page->id());
    require(document.workspace()->is_surface_open(surface.id),
            "adding a page should open it in the workspace");
}

void assert_workspace_surface_state_and_view_contracts() {
    auto document = make_document();

    PublicationPageSpec first_page_spec;
    first_page_spec.name = "Workspace Surface First";
    auto first_page = require_ok(document.add_page(first_page_spec),
                                 "adding first workspace state page failed");

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Workspace Surface Artboard";
    auto artboard = require_ok(document.add_artboard(artboard_spec),
                               "adding workspace state artboard failed");

    PublicationPageSpec second_page_spec;
    second_page_spec.name = "Workspace Surface Second";
    auto second_page = require_ok(document.add_page(second_page_spec),
                                  "adding second workspace state page failed");

    auto* workspace = document.workspace().get();
    require(workspace != nullptr, "workspace state smoke requires a workspace");

    const auto first_page_surface = PublicationSurfaceRef::from_page(first_page->id());
    const auto artboard_surface = PublicationSurfaceRef::from_artboard(artboard->id());
    const auto second_page_surface = PublicationSurfaceRef::from_page(second_page->id());

    workspace->set_open_surfaces({});
    require(workspace->open_surfaces().empty(),
            "set_open_surfaces should allow clearing the workspace tab list");
    require(!workspace->active_surface().is_valid(),
            "clearing the open surface list should also clear an active surface that is no longer open");

    const auto invalid_active = workspace->set_active_surface({});
    require(!invalid_active.ok(),
            "set_active_surface should reject nil surfaces");
    require(invalid_active.error().code() == StatusCode::InvalidArgument,
            "set_active_surface should report invalid_argument for nil surfaces");

    const auto invalid_open = workspace->open_surface({});
    require(!invalid_open.ok(),
            "open_surface should reject nil surfaces");
    require(invalid_open.error().code() == StatusCode::InvalidArgument,
            "open_surface should report invalid_argument for nil surfaces");

    require_ok(workspace->set_active_surface(second_page_surface),
               "setting an active workspace surface should succeed");
    require(workspace->active_surface() == second_page_surface,
            "set_active_surface should update the active surface");
    require_surface_refs_match(workspace->open_surfaces(),
                               {second_page_surface},
                               "set_active_surface should auto-open the requested surface");
    require(workspace->is_surface_open(second_page_surface.id),
            "is_surface_open should report auto-opened active surfaces");

    require_ok(workspace->open_surface(second_page_surface),
               "reopening an existing workspace surface should succeed");
    require_surface_refs_match(workspace->open_surfaces(),
                               {second_page_surface},
                               "open_surface should not duplicate an already-open surface");

    workspace->clear_active_surface();
    require(!workspace->active_surface().is_valid(),
            "clear_active_surface should clear the active surface selection");
    require_surface_refs_match(workspace->open_surfaces(),
                               {second_page_surface},
                               "clear_active_surface should keep the open surface list intact");

    require_ok(workspace->open_surface(first_page_surface),
               "opening a second workspace surface should succeed");
    require(workspace->active_surface() == first_page_surface,
            "open_surface should promote the opened surface when no active surface is set");
    require_surface_refs_match(workspace->open_surfaces(),
                               {second_page_surface, first_page_surface},
                               "open_surface should append new surfaces after existing tabs");

    workspace->set_open_surfaces({
        {},
        artboard_surface,
        first_page_surface,
        artboard_surface,
        second_page_surface,
        first_page_surface,
    });
    require_surface_refs_match(workspace->open_surfaces(),
                               {artboard_surface, first_page_surface, second_page_surface},
                               "set_open_surfaces should filter nil entries and preserve first-seen ordering");
    require(workspace->active_surface() == first_page_surface,
            "set_open_surfaces should preserve the active surface when it remains open");
    require(workspace->is_surface_open(artboard_surface.id),
            "is_surface_open should report deduped artboard tabs");
    require(!workspace->is_surface_open(StableId::generate()),
            "is_surface_open should stay false for unrelated surface ids");

    workspace->close_surface(first_page_surface.id);
    require_surface_refs_match(workspace->open_surfaces(),
                               {artboard_surface, second_page_surface},
                               "close_surface should remove the requested surface from the open list");
    require(workspace->active_surface() == artboard_surface,
            "closing the active surface should fall back to the first remaining open surface");

    workspace->close_surface(artboard_surface.id);
    require_surface_refs_match(workspace->open_surfaces(),
                               {second_page_surface},
                               "closing the fallback active surface should keep the remaining tab");
    require(workspace->active_surface() == second_page_surface,
            "closing the active surface should promote the next remaining open surface");

    workspace->close_surface(second_page_surface.id);
    require(workspace->open_surfaces().empty(),
            "closing the final surface should empty the open surface list");
    require(!workspace->active_surface().is_valid(),
            "closing the final surface should clear the active surface");

    require_ok(workspace->set_zoom(2.25f),
               "setting non-default workspace zoom should succeed");
    workspace->set_scroll({14.0f, -8.0f});
    workspace->set_canvas_origin({32.0f, 48.0f});
    workspace->reset_view();
    require_close(workspace->zoom(),
                  1.0f,
                  0.001f,
                  "reset_view should restore the default workspace zoom");
    require_vec2_close(workspace->scroll(),
                       {0.0f, 0.0f},
                       0.001f,
                       "reset_view should restore the default workspace scroll");
    require_vec2_close(workspace->canvas_origin(),
                       {0.0f, 0.0f},
                       0.001f,
                       "reset_view should restore the default canvas origin");
}

void assert_workspace_view_state_rejects_non_finite_vectors() {
    auto document = make_document();
    auto* workspace = document.workspace().get();
    require(workspace != nullptr, "workspace finite view-state smoke requires a workspace");

    workspace->set_scroll({14.0f, -8.0f});
    workspace->set_canvas_origin({32.0f, 48.0f});

    workspace->set_scroll({std::numeric_limits<f32>::infinity(), -4.0f});
    require_vec2_close(workspace->scroll(),
                       {14.0f, -8.0f},
                       0.001f,
                       "workspace should ignore non-finite scroll updates");

    workspace->set_canvas_origin({16.0f, std::numeric_limits<f32>::quiet_NaN()});
    require_vec2_close(workspace->canvas_origin(),
                       {32.0f, 48.0f},
                       0.001f,
                       "workspace should ignore non-finite canvas-origin updates");

    PublicationWorkspaceSpec invalid_scroll_spec;
    invalid_scroll_spec.scroll = {std::numeric_limits<f32>::infinity(), 0.0f};
    PublicationWorkspace invalid_scroll_workspace(invalid_scroll_spec);
    const auto invalid_scroll = invalid_scroll_workspace.validate();
    require(!invalid_scroll.ok(),
            "workspace validation should reject non-finite scroll values");
    require(invalid_scroll.error().code() == StatusCode::InvalidArgument,
            "non-finite workspace scroll should report invalid_argument");

    PublicationWorkspaceSpec invalid_canvas_origin_spec;
    invalid_canvas_origin_spec.canvas_origin = {0.0f, std::numeric_limits<f32>::quiet_NaN()};
    PublicationWorkspace invalid_canvas_origin_workspace(invalid_canvas_origin_spec);
    const auto invalid_canvas_origin = invalid_canvas_origin_workspace.validate();
    require(!invalid_canvas_origin.ok(),
            "workspace validation should reject non-finite canvas-origin values");
    require(invalid_canvas_origin.error().code() == StatusCode::InvalidArgument,
            "non-finite workspace canvas origin should report invalid_argument");

    const auto invalid_replacement =
        document.set_workspace(std::make_shared<PublicationWorkspace>(invalid_scroll_spec));
    require(!invalid_replacement.ok(),
            "setting a workspace with non-finite scroll should fail validation");
    require(invalid_replacement.error().code() == StatusCode::InvalidArgument,
            "invalid replacement workspace scroll should report invalid_argument");
    require_vec2_close(document.workspace()->scroll(),
                       {14.0f, -8.0f},
                       0.001f,
                       "rejecting an invalid replacement workspace should leave the current workspace intact");
}

void assert_workspace_visible_surfaces_resolve_pages_and_artboards() {
    auto document = make_document();

    PublicationPageSpec first_page_spec;
    first_page_spec.name = "Front Page";
    auto first_page = require_ok(document.add_page(first_page_spec), "adding first page failed");

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Poster Artboard";
    auto artboard = require_ok(document.add_artboard(artboard_spec), "adding artboard failed");

    PublicationPageSpec second_page_spec;
    second_page_spec.name = "Back Page";
    auto second_page = require_ok(document.add_page(second_page_spec), "adding second page failed");

    const auto first_page_surface = PublicationSurfaceRef::from_page(first_page->id());
    const auto artboard_surface = PublicationSurfaceRef::from_artboard(artboard->id());
    const auto second_page_surface = PublicationSurfaceRef::from_page(second_page->id());

    require_surface_refs_match(
        require_ok(document.workspace_visible_surfaces(),
                   "resolving workspace visible surfaces failed"),
        {first_page_surface, artboard_surface, second_page_surface},
        "workspace visible surfaces should preserve mixed page and artboard open order");

    document.workspace()->set_show_pages(false);
    require_surface_refs_match(
        require_ok(document.workspace_visible_surfaces(),
                   "resolving artboard-only workspace surfaces failed"),
        {artboard_surface},
        "workspace visible surfaces should filter out pages when page visibility is disabled");

    document.workspace()->set_show_pages(true);
    document.workspace()->set_show_artboards(false);
    require_surface_refs_match(
        require_ok(document.workspace_visible_surfaces(),
                   "resolving page-only workspace surfaces failed"),
        {first_page_surface, second_page_surface},
        "workspace visible surfaces should filter out artboards when artboard visibility is disabled");

    require_ok(document.workspace()->set_active_surface(second_page_surface),
               "setting active page surface failed");
    document.workspace()->set_isolate_active_surface(true);
    require_surface_refs_match(
        require_ok(document.workspace_visible_surfaces(),
                   "resolving isolated page workspace surface failed"),
        {second_page_surface},
        "workspace visible surfaces should isolate the active page surface");

    document.workspace()->set_show_pages(false);
    require(require_ok(document.workspace_visible_surfaces(),
                       "resolving hidden isolated page workspace surface failed")
                .empty(),
            "workspace visible surfaces should hide isolated pages when page visibility is disabled");

    document.workspace()->set_show_artboards(true);
    require_ok(document.workspace()->set_active_surface(artboard_surface),
               "setting active artboard surface failed");
    require_surface_refs_match(
        require_ok(document.workspace_visible_surfaces(),
                   "resolving isolated artboard workspace surface failed"),
        {artboard_surface},
        "workspace visible surfaces should isolate the active artboard surface");
}

void assert_workspace_visible_surfaces_fall_back_to_document_surfaces() {
    auto document = make_document();

    PublicationPageSpec first_page_spec;
    first_page_spec.name = "Fallback Front Page";
    auto first_page = require_ok(document.add_page(first_page_spec),
                                 "adding fallback first page failed");

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Fallback Poster Artboard";
    auto artboard = require_ok(document.add_artboard(artboard_spec),
                               "adding fallback artboard failed");

    PublicationPageSpec second_page_spec;
    second_page_spec.name = "Fallback Back Page";
    auto second_page = require_ok(document.add_page(second_page_spec),
                                  "adding fallback second page failed");

    const auto first_page_surface = PublicationSurfaceRef::from_page(first_page->id());
    const auto artboard_surface = PublicationSurfaceRef::from_artboard(artboard->id());
    const auto second_page_surface = PublicationSurfaceRef::from_page(second_page->id());

    require_surface_refs_match(
        document.document_surfaces(),
        {first_page_surface, second_page_surface, artboard_surface},
        "document surfaces should expose the formal mixed-surface inventory");

    document.workspace()->set_open_surfaces({});
    require_surface_refs_match(
        require_ok(document.workspace_visible_surfaces(),
                   "resolving fallback workspace visible surfaces failed"),
        {first_page_surface, second_page_surface, artboard_surface},
        "workspace visible surfaces should fall back to document surfaces when no tabs are open");

    document.workspace()->set_show_pages(false);
    require_surface_refs_match(
        require_ok(document.workspace_visible_surfaces(),
                   "resolving fallback artboard-only surfaces failed"),
        {artboard_surface},
        "fallback workspace visible surfaces should still respect page visibility");

    document.workspace()->set_show_pages(true);
    document.workspace()->set_show_artboards(false);
    require_surface_refs_match(
        require_ok(document.workspace_visible_surfaces(),
                   "resolving fallback page-only surfaces failed"),
        {first_page_surface, second_page_surface},
        "fallback workspace visible surfaces should still respect artboard visibility");
}

void assert_document_surface_descriptors_expose_formal_surface_catalog() {
    auto template_document = make_template_document_with_artboard();
    auto template_page = template_document->page_at(0);
    auto template_artboard = template_document->artboard_at(0);
    require(template_page != nullptr,
            "surface descriptor catalog smoke requires the template page");
    require(template_artboard != nullptr,
            "surface descriptor catalog smoke requires the template artboard");

    require_ok(template_page->set_name("Template Cover"),
               "setting template page name for surface catalog smoke failed");
    template_page->set_role(PublicationPageRole::Cover);
    require_ok(template_page->set_trim_box({12.0f, 18.0f, 210.0f, 297.0f}),
               "setting template page trim box for surface catalog smoke failed");
    require_ok(template_page->set_bleed({3.0f, 5.0f, 4.0f, 6.0f}),
               "setting template page bleed for surface catalog smoke failed");
    require_ok(template_page->set_safe_area({7.0f, 9.0f, 8.0f, 10.0f}),
               "setting template page safe area for surface catalog smoke failed");
    require_ok(template_page->set_page_number(4),
               "setting template page number for surface catalog smoke failed");
    require_ok(template_page->set_section_index(2),
               "setting template page section for surface catalog smoke failed");
    template_page->set_facing_page(true);
    template_page->set_visible(false);
    template_page->set_locked(true);
    node::ObjectLifecycleRoute template_page_route;
    template_page_route.history = node::make_internal_anchor(node::ObjectKind::HistoryRecord,
                                                             StableId::generate(),
                                                             "hola.text.surface_catalog_page");
    template_page_route.delivery = node::make_internal_anchor(node::ObjectKind::DeliveryPackage,
                                                              StableId::generate(),
                                                              "hola.text.surface_catalog_page");
    template_page->set_lifecycle_route(template_page_route);
    template_page->set_approval_state(effects::ApprovalState::Submitted);
    require_ok(template_page->set_delivery_state(PublicationDeliveryState::Delivered),
               "setting template page delivery state for surface catalog smoke failed");

    require_ok(template_artboard->set_name("Template Poster"),
               "setting template artboard name for surface catalog smoke failed");
    require_ok(template_artboard->set_frame({330.0f, 44.0f, 118.0f, 162.0f}),
               "setting template artboard frame for surface catalog smoke failed");
    require_ok(template_artboard->set_bleed({6.0f, 4.0f, 2.0f, 8.0f}),
               "setting template artboard bleed for surface catalog smoke failed");
    require_ok(template_artboard->set_safe_area({11.0f, 7.0f, 9.0f, 5.0f}),
               "setting template artboard safe area for surface catalog smoke failed");
    require_ok(template_artboard->set_order(7),
               "setting template artboard order for surface catalog smoke failed");
    template_artboard->set_clip_content(false);
    template_artboard->set_visible(false);
    template_artboard->set_locked(true);
    node::ObjectLifecycleRoute template_artboard_route;
    template_artboard_route.history = node::make_internal_anchor(node::ObjectKind::HistoryRecord,
                                                                 StableId::generate(),
                                                                 "hola.text.surface_catalog_artboard");
    template_artboard_route.delivery = node::make_internal_anchor(
        node::ObjectKind::DeliveryPackage,
        StableId::generate(),
        "hola.text.surface_catalog_artboard");
    template_artboard->set_lifecycle_route(template_artboard_route);
    template_artboard->set_approval_state(effects::ApprovalState::Approved);
    require_ok(template_artboard->set_delivery_state(PublicationDeliveryState::Archived),
               "setting template artboard delivery state for surface catalog smoke failed");

    PublicationDocumentSpec formal_spec;
    formal_spec.name = "Surface Catalog";
    formal_spec.project_id = ProjectId::generate();
    auto formal_document = std::make_shared<PublicationDocument>(formal_spec);
    require_ok(formal_document->bind_template(template_document),
               "binding template for surface catalog smoke failed");

    PublicationPageSpec local_page_spec;
    local_page_spec.name = "Local Notes";
    local_page_spec.trim_box = {480.0f, 32.0f, 120.0f, 84.0f};
    local_page_spec.bleed = geo::LayoutInsets::uniform(2.0f);
    local_page_spec.safe_area = geo::LayoutInsets::uniform(6.0f);
    auto local_page = require_ok(formal_document->add_page(local_page_spec),
                                 "adding local page for surface catalog smoke failed");

    auto imported_page = formal_document->page_at(0);
    auto imported_artboard = formal_document->artboard_at(0);
    require(imported_page != nullptr,
            "surface descriptor catalog smoke requires an imported template page");
    require(imported_artboard != nullptr,
            "surface descriptor catalog smoke requires an imported template artboard");

    const auto descriptors = formal_document->document_surface_descriptors();
    require(descriptors.size() == 3,
            "document surface descriptors should expose imported pages, local pages, and artboards");
    require_surface_descriptor_refs_match(
        descriptors,
        {PublicationSurfaceRef::from_page(imported_page->id()),
         PublicationSurfaceRef::from_page(local_page->id()),
         PublicationSurfaceRef::from_artboard(imported_artboard->id())},
        "document surface descriptors should preserve the formal page-first mixed-surface order");
    require_page_surface_descriptor_matches(descriptors[0],
                                            *formal_document,
                                            *imported_page,
                                            "imported template page descriptor");
    require(imported_page->template_managed() && !descriptors[0].template_source_id.is_nil(),
            "imported template page descriptor should preserve template-managed identity");
    require_page_surface_descriptor_matches(descriptors[1],
                                            *formal_document,
                                            *local_page,
                                            "local page descriptor");
    require(!descriptors[1].template_managed && descriptors[1].template_source_id.is_nil(),
            "local page descriptor should remain unbound to the template");
    require_artboard_surface_descriptor_matches(descriptors[2],
                                                *formal_document,
                                                *imported_artboard,
                                                "imported template artboard descriptor");
    require(imported_artboard->template_managed() &&
                descriptors[2].linked_page_id == imported_page->id(),
            "imported template artboard descriptor should point at the remapped formal page");

    const auto direct_artboard_descriptor = require_ok(
        formal_document->surface_descriptor(PublicationSurfaceRef::from_artboard(imported_artboard->id())),
        "resolving direct artboard descriptor failed");
    require_artboard_surface_descriptor_matches(direct_artboard_descriptor,
                                                *formal_document,
                                                *imported_artboard,
                                                "direct artboard descriptor");
}

void assert_workspace_visible_surface_descriptors_follow_workspace_visibility() {
    auto document = make_document();

    PublicationPageSpec first_page_spec;
    first_page_spec.name = "Descriptor Front Page";
    auto first_page = require_ok(document.add_page(first_page_spec),
                                 "adding first descriptor page failed");

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Descriptor Poster";
    auto artboard = require_ok(document.add_artboard(artboard_spec),
                               "adding descriptor artboard failed");

    PublicationPageSpec second_page_spec;
    second_page_spec.name = "Descriptor Back Page";
    auto second_page = require_ok(document.add_page(second_page_spec),
                                  "adding second descriptor page failed");

    const auto first_page_surface = PublicationSurfaceRef::from_page(first_page->id());
    const auto artboard_surface = PublicationSurfaceRef::from_artboard(artboard->id());
    const auto second_page_surface = PublicationSurfaceRef::from_page(second_page->id());

    require_surface_descriptor_refs_match(
        require_ok(document.workspace_visible_surface_descriptors(),
                   "resolving visible workspace surface descriptors failed"),
        {first_page_surface, artboard_surface, second_page_surface},
        "visible workspace surface descriptors should preserve mixed open-tab order");

    document.workspace()->set_show_pages(false);
    auto artboard_only_descriptors = require_ok(
        document.workspace_visible_surface_descriptors(),
        "resolving artboard-only workspace surface descriptors failed");
    require_surface_descriptor_refs_match(
        artboard_only_descriptors,
        {artboard_surface},
        "workspace surface descriptors should filter out hidden pages");
    require_artboard_surface_descriptor_matches(artboard_only_descriptors.front(),
                                                document,
                                                *artboard,
                                                "artboard-only descriptor");

    document.workspace()->set_show_pages(true);
    document.workspace()->set_open_surfaces({});
    require_surface_descriptor_refs_match(
        require_ok(document.workspace_visible_surface_descriptors(),
                   "resolving fallback workspace surface descriptors failed"),
        {first_page_surface, second_page_surface, artboard_surface},
        "workspace surface descriptors should fall back to the document surface catalog");

    require_ok(document.workspace()->set_active_surface(second_page_surface),
               "setting second page as the active surface descriptor target failed");
    document.workspace()->set_isolate_active_surface(true);
    const auto active_descriptor = require_ok(
        document.workspace_visible_active_surface_descriptor(),
        "resolving active workspace surface descriptor failed");
    require_page_surface_descriptor_matches(active_descriptor,
                                            document,
                                            *second_page,
                                            "active workspace descriptor");
    require_surface_descriptor_refs_match(
        require_ok(document.workspace_visible_surface_descriptors(),
                   "resolving isolated workspace surface descriptors failed"),
        {second_page_surface},
        "isolated workspace surface descriptors should only expose the active visible surface");

    document.workspace()->set_show_pages(false);
    const auto hidden_active_descriptor = document.workspace_visible_active_surface_descriptor();
    require(!hidden_active_descriptor.ok(),
            "active workspace surface descriptor should fail when the active page is hidden");
    require(hidden_active_descriptor.error().code() == StatusCode::FailedPrecondition,
            "active workspace surface descriptor should preserve the hidden-active error contract");
}

void assert_workspace_visible_active_surface_respects_workspace_visibility() {
    auto document = make_document();

    PublicationPageSpec page_spec;
    page_spec.name = "Focus Page";
    auto page = require_ok(document.add_page(page_spec), "adding active-surface page failed");

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Focus Artboard";
    auto artboard = require_ok(document.add_artboard(artboard_spec), "adding active-surface artboard failed");

    const auto page_surface = PublicationSurfaceRef::from_page(page->id());
    const auto artboard_surface = PublicationSurfaceRef::from_artboard(artboard->id());

    require_ok(document.workspace()->set_active_surface(page_surface),
               "setting visible page as the active workspace surface failed");
    const auto visible_page = require_ok(
        document.workspace_visible_active_surface(),
        "resolving the visible active page surface failed");
    require(visible_page.kind == page_surface.kind && visible_page.id == page_surface.id,
            "workspace visible active surface should resolve the active page");

    document.workspace()->set_show_pages(false);
    const auto hidden_page = document.workspace_visible_active_surface();
    require(!hidden_page.ok(),
            "workspace visible active surface should fail when the active page is hidden");
    require(hidden_page.error().code() == StatusCode::FailedPrecondition,
            "workspace visible active surface should report failed_precondition when the active page is hidden");

    require_ok(document.workspace()->set_active_surface(artboard_surface),
               "setting visible artboard as the active workspace surface failed");
    const auto visible_artboard = require_ok(
        document.workspace_visible_active_surface(),
        "resolving the visible active artboard surface failed");
    require(visible_artboard.kind == artboard_surface.kind &&
                visible_artboard.id == artboard_surface.id,
            "workspace visible active surface should resolve the active artboard");

    require_ok(document.workspace()->set_active_surface(
                   PublicationSurfaceRef::from_artboard(PublicationArtboardId::generate())),
               "setting a stale active surface reference failed");
    const auto stale_active_surface = document.workspace_visible_active_surface();
    require(!stale_active_surface.ok(),
            "workspace visible active surface should fail when the active surface no longer exists");
    require(stale_active_surface.error().code() == StatusCode::NotFound,
            "workspace visible active surface should report not_found for stale active surfaces");
}

void assert_workspace_visible_active_surface_requires_workspace() {
    auto document = make_document();
    document.workspace().reset();

    const auto active_surface = document.workspace_visible_active_surface();
    require(!active_surface.ok(),
            "workspace visible active surface should fail when the document workspace is missing");
    require(active_surface.error().code() == StatusCode::FailedPrecondition,
            "workspace visible active surface should return failed_precondition when the workspace is missing");
}

void assert_workspace_visible_active_surface_falls_back_to_first_visible_document_surface() {
    auto document = make_document();

    PublicationPageSpec page_spec;
    page_spec.name = "Fallback Active Page";
    page_spec.trim_box = {10.0f, 20.0f, 100.0f, 60.0f};
    auto page = require_ok(document.add_page(page_spec), "adding fallback active page failed");

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Fallback Active Artboard";
    artboard_spec.frame = {-40.0f, 15.0f, 80.0f, 45.0f};
    auto artboard = require_ok(document.add_artboard(artboard_spec),
                               "adding fallback active artboard failed");

    const auto page_surface = PublicationSurfaceRef::from_page(page->id());
    const auto artboard_surface = PublicationSurfaceRef::from_artboard(artboard->id());

    document.workspace()->set_open_surfaces({});
    require(!document.workspace()->active_surface().is_valid(),
            "clearing workspace tabs should leave no explicit active surface");

    const auto fallback_page_surface = require_ok(
        document.workspace_visible_active_surface(),
        "resolving fallback active page surface failed");
    require(fallback_page_surface.kind == page_surface.kind &&
                fallback_page_surface.id == page_surface.id,
            "workspace visible active surface should fall back to the first visible document surface");

    require_rect_close(
        require_ok(document.workspace_active_surface_rect(geo::LayoutSurfaceArea::TrimBox),
                   "resolving fallback active page rect failed"),
        require_ok(document.surface_rect(page_surface, geo::LayoutSurfaceArea::TrimBox),
                   "querying explicit fallback page rect failed"),
        0.001f,
        "active surface rect wrapper should follow the fallback active page surface");

    document.workspace()->set_show_pages(false);
    const auto fallback_artboard_surface = require_ok(
        document.workspace_visible_active_surface(),
        "resolving fallback active artboard surface failed");
    require(fallback_artboard_surface.kind == artboard_surface.kind &&
                fallback_artboard_surface.id == artboard_surface.id,
            "workspace visible active surface should skip hidden document surface types when falling back");

    require_rect_close(
        require_ok(document.workspace_active_surface_rect(geo::LayoutSurfaceArea::TrimBox),
                   "resolving fallback active artboard rect failed"),
        require_ok(document.surface_rect(artboard_surface, geo::LayoutSurfaceArea::TrimBox),
                   "querying explicit fallback artboard rect failed"),
        0.001f,
        "active surface rect wrapper should follow the fallback active artboard surface");

    document.workspace()->set_show_artboards(false);
    const auto no_visible_fallback = document.workspace_visible_active_surface();
    require(!no_visible_fallback.ok(),
            "workspace visible active surface should fail when fallback resolution has no visible surface");
    require(no_visible_fallback.error().code() == StatusCode::FailedPrecondition,
            "workspace fallback active surface should report failed_precondition when every surface type is hidden");
}

void assert_workspace_active_surface_geometry_wrappers_follow_active_visible_surface() {
    auto document = make_document();

    PublicationPageSpec page_spec;
    page_spec.name = "Active Geometry Page";
    page_spec.trim_box = {10.0f, 20.0f, 100.0f, 60.0f};
    page_spec.bleed = {3.0f, 4.0f, 5.0f, 6.0f};
    page_spec.safe_area = {7.0f, 8.0f, 9.0f, 10.0f};
    auto page =
        require_ok(document.add_page(page_spec), "adding active geometry page failed");

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Active Geometry Artboard";
    artboard_spec.frame = {-40.0f, 15.0f, 80.0f, 45.0f};
    artboard_spec.bleed = {1.0f, 2.0f, 3.0f, 4.0f};
    artboard_spec.safe_area = geo::LayoutInsets::uniform(5.0f);
    auto artboard =
        require_ok(document.add_artboard(artboard_spec), "adding active geometry artboard failed");

    const auto page_surface = PublicationSurfaceRef::from_page(page->id());
    require_ok(document.workspace()->set_active_surface(page_surface),
               "setting active geometry page surface failed");

    const auto explicit_page_bounds = require_ok(
        document.surface_bounds(page_surface),
        "resolving explicit page surface bounds failed");
    const auto active_page_bounds = require_ok(
        document.workspace_active_surface_bounds(),
        "resolving active page surface bounds failed");
    require_bounds_close(active_page_bounds,
                         explicit_page_bounds,
                         0.001f,
                         "active page surface bounds should match the explicit surface API");

    const auto explicit_page_trim = require_ok(
        document.surface_rect(page_surface),
        "resolving explicit page trim rect failed");
    const auto active_page_trim = require_ok(
        document.workspace_active_surface_rect(),
        "resolving active page trim rect failed");
    require_rect_close(active_page_trim,
                       explicit_page_trim,
                       0.001f,
                       "active page trim rect should match the explicit surface API");

    const auto artboard_surface = PublicationSurfaceRef::from_artboard(artboard->id());
    require_ok(document.workspace()->set_active_surface(artboard_surface),
               "setting active geometry artboard surface failed");

    const auto explicit_artboard_bounds = require_ok(
        document.surface_bounds(artboard_surface),
        "resolving explicit artboard surface bounds failed");
    const auto active_artboard_bounds = require_ok(
        document.workspace_active_surface_bounds(),
        "resolving active artboard surface bounds failed");
    require_bounds_close(active_artboard_bounds,
                         explicit_artboard_bounds,
                         0.001f,
                         "active artboard surface bounds should match the explicit surface API");

    const auto explicit_artboard_bleed = require_ok(
        document.surface_rect(artboard_surface, geo::LayoutSurfaceArea::BleedBox),
        "resolving explicit artboard bleed rect failed");
    const auto active_artboard_bleed = require_ok(
        document.workspace_active_surface_rect(geo::LayoutSurfaceArea::BleedBox),
        "resolving active artboard bleed rect failed");
    require_rect_close(active_artboard_bleed,
                       explicit_artboard_bleed,
                       0.001f,
                       "active artboard bleed rect should match the explicit surface API");

    document.workspace()->set_show_artboards(false);
    const auto hidden_active_bounds = document.workspace_active_surface_bounds();
    require(!hidden_active_bounds.ok(),
            "active surface bounds wrapper should fail when the active surface type is hidden");
    require(hidden_active_bounds.error().code() == StatusCode::FailedPrecondition,
            "active surface bounds wrapper should return failed_precondition when the active surface type is hidden");

    const auto hidden_active_rect =
        document.workspace_active_surface_rect(geo::LayoutSurfaceArea::SafeBox);
    require(!hidden_active_rect.ok(),
            "active surface rect wrapper should fail when the active surface type is hidden");
    require(hidden_active_rect.error().code() == StatusCode::FailedPrecondition,
            "active surface rect wrapper should return failed_precondition when the active surface type is hidden");

    require_ok(document.workspace()->set_active_surface(
                   PublicationSurfaceRef::from_page(PublicationPageId::generate())),
               "setting stale active geometry surface reference failed");
    const auto stale_active_bounds = document.workspace_active_surface_bounds();
    require(!stale_active_bounds.ok(),
            "active surface bounds wrapper should fail for stale active surfaces");
    require(stale_active_bounds.error().code() == StatusCode::NotFound,
            "active surface bounds wrapper should return not_found for stale active surfaces");

    const auto stale_active_rect = document.workspace_active_surface_rect();
    require(!stale_active_rect.ok(),
            "active surface rect wrapper should fail for stale active surfaces");
    require(stale_active_rect.error().code() == StatusCode::NotFound,
            "active surface rect wrapper should return not_found for stale active surfaces");
}

void assert_workspace_active_output_mark_wrappers_follow_active_visible_surface() {
    auto document = make_document();

    PublicationPageSpec page_spec;
    page_spec.name = "Active Output Page";
    page_spec.trim_box = {10.0f, 20.0f, 100.0f, 60.0f};
    page_spec.bleed = {3.0f, 4.0f, 5.0f, 6.0f};
    page_spec.safe_area = {8.0f, 7.0f, 6.0f, 5.0f};
    auto page = require_ok(document.add_page(page_spec), "adding active output page failed");

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Active Output Artboard";
    artboard_spec.frame = {-40.0f, 15.0f, 80.0f, 45.0f};
    artboard_spec.bleed = {2.0f, 3.0f, 4.0f, 5.0f};
    artboard_spec.safe_area = {4.0f, 3.0f, 2.0f, 1.0f};
    auto artboard = require_ok(document.add_artboard(artboard_spec),
                               "adding active output artboard failed");

    PublicationCropMarkSpec crop_spec;
    crop_spec.unit = geo::LayoutUnit::Point;
    crop_spec.length = 18.0f;
    crop_spec.offset = 9.0f;

    PublicationOutputMarkPolicy output_policy;
    output_policy.crop_mark_spec = crop_spec;
    require_ok(document.set_output_mark_policy(output_policy),
               "setting active output-mark policy failed");

    geo::LayoutUnitContext context;
    context.dpi = 300.0f;
    context.zoom = 1.0f;

    const auto page_surface = PublicationSurfaceRef::from_page(page->id());
    require_ok(document.workspace()->set_active_surface(page_surface),
               "setting active output page surface failed");
    require_line_segments_match(
        require_ok(document.workspace_active_bleed_outline_lines(),
                   "building active page bleed outline failed"),
        require_ok(document.surface_bleed_outline_lines(page_surface),
                   "building explicit page bleed outline failed"),
        "active page bleed outline should match the explicit surface API");
    require_line_segments_match(
        require_ok(document.workspace_active_safe_area_outline_lines(),
                   "building active page safe area outline failed"),
        require_ok(document.surface_safe_area_outline_lines(page_surface),
                   "building explicit page safe area outline failed"),
        "active page safe area outline should match the explicit surface API");
    require_line_segments_match(
        require_ok(document.workspace_active_crop_mark_lines(crop_spec, context),
                   "building active page crop marks failed"),
        require_ok(document.surface_crop_mark_lines(page_surface, crop_spec, context),
                   "building explicit page crop marks failed"),
        "active page crop marks should match the explicit surface API");
    require_line_segments_match(
        require_ok(document.workspace_active_output_mark_bleed_outline_lines(),
                   "building active page output-mark bleed outline failed"),
        require_ok(document.workspace_output_mark_bleed_outline_lines(page_surface),
                   "building workspace page output-mark bleed outline failed"),
        "active page output-mark bleed outline should match the workspace output-mark surface API");
    require_line_segments_match(
        require_ok(document.workspace_active_output_mark_crop_mark_lines(context),
                   "building active page output-mark crop marks failed"),
        require_ok(document.workspace_output_mark_crop_mark_lines(page_surface, context),
                   "building workspace page output-mark crop marks failed"),
        "active page output-mark crop marks should match the workspace output-mark surface API");

    const auto artboard_surface = PublicationSurfaceRef::from_artboard(artboard->id());
    require_ok(document.workspace()->set_active_surface(artboard_surface),
               "setting active output artboard surface failed");
    require_line_segments_match(
        require_ok(document.workspace_active_bleed_outline_lines(),
                   "building active artboard bleed outline failed"),
        require_ok(document.surface_bleed_outline_lines(artboard_surface),
                   "building explicit artboard bleed outline failed"),
        "active artboard bleed outline should match the explicit surface API");
    require_line_segments_match(
        require_ok(document.workspace_active_safe_area_outline_lines(),
                   "building active artboard safe area outline failed"),
        require_ok(document.surface_safe_area_outline_lines(artboard_surface),
                   "building explicit artboard safe area outline failed"),
        "active artboard safe area outline should match the explicit surface API");
    require_line_segments_match(
        require_ok(document.workspace_active_crop_mark_lines(crop_spec, context),
                   "building active artboard crop marks failed"),
        require_ok(document.surface_crop_mark_lines(artboard_surface, crop_spec, context),
                   "building explicit artboard crop marks failed"),
        "active artboard crop marks should match the explicit surface API");
    require_line_segments_match(
        require_ok(document.workspace_active_output_mark_bleed_outline_lines(),
                   "building active artboard output-mark bleed outline failed"),
        require_ok(document.workspace_output_mark_bleed_outline_lines(artboard_surface),
                   "building workspace artboard output-mark bleed outline failed"),
        "active artboard output-mark bleed outline should match the workspace output-mark surface API");
    require_line_segments_match(
        require_ok(document.workspace_active_output_mark_crop_mark_lines(context),
                   "building active artboard output-mark crop marks failed"),
        require_ok(document.workspace_output_mark_crop_mark_lines(artboard_surface, context),
                   "building workspace artboard output-mark crop marks failed"),
        "active artboard output-mark crop marks should match the workspace output-mark surface API");

    document.workspace()->set_show_artboards(false);
    const auto hidden_active_bleed = document.workspace_active_bleed_outline_lines();
    require(!hidden_active_bleed.ok(),
            "active bleed outline wrapper should fail when the active surface type is hidden");
    require(hidden_active_bleed.error().code() == StatusCode::FailedPrecondition,
            "active bleed outline wrapper should return failed_precondition when the active surface type is hidden");

    const auto hidden_active_safe_area = document.workspace_active_safe_area_outline_lines();
    require(!hidden_active_safe_area.ok(),
            "active safe area outline wrapper should fail when the active surface type is hidden");
    require(hidden_active_safe_area.error().code() == StatusCode::FailedPrecondition,
            "active safe area outline wrapper should return failed_precondition when the active surface type is hidden");

    const auto hidden_active_crop = document.workspace_active_crop_mark_lines(crop_spec, context);
    require(!hidden_active_crop.ok(),
            "active crop marks wrapper should fail when the active surface type is hidden");
    require(hidden_active_crop.error().code() == StatusCode::FailedPrecondition,
            "active crop marks wrapper should return failed_precondition when the active surface type is hidden");
    const auto hidden_active_output_bleed = document.workspace_active_output_mark_bleed_outline_lines();
    require(!hidden_active_output_bleed.ok(),
            "active output-mark bleed wrapper should fail when the active surface type is hidden");
    require(hidden_active_output_bleed.error().code() == StatusCode::FailedPrecondition,
            "active output-mark bleed wrapper should return failed_precondition when the active surface type is hidden");
    const auto hidden_active_output_crop = document.workspace_active_output_mark_crop_mark_lines(context);
    require(!hidden_active_output_crop.ok(),
            "active output-mark crop wrapper should fail when the active surface type is hidden");
    require(hidden_active_output_crop.error().code() == StatusCode::FailedPrecondition,
            "active output-mark crop wrapper should return failed_precondition when the active surface type is hidden");

    document.workspace()->set_show_artboards(true);
    require_ok(document.workspace()->set_active_surface(
                   PublicationSurfaceRef::from_page(PublicationPageId::generate())),
               "setting stale active output surface reference failed");
    const auto stale_active_bleed = document.workspace_active_bleed_outline_lines();
    require(!stale_active_bleed.ok(),
            "active bleed outline wrapper should fail for stale active surfaces");
    require(stale_active_bleed.error().code() == StatusCode::NotFound,
            "active bleed outline wrapper should return not_found for stale active surfaces");

    const auto stale_active_safe_area = document.workspace_active_safe_area_outline_lines();
    require(!stale_active_safe_area.ok(),
            "active safe area outline wrapper should fail for stale active surfaces");
    require(stale_active_safe_area.error().code() == StatusCode::NotFound,
            "active safe area outline wrapper should return not_found for stale active surfaces");

    const auto stale_active_crop = document.workspace_active_crop_mark_lines(crop_spec, context);
    require(!stale_active_crop.ok(),
            "active crop marks wrapper should fail for stale active surfaces");
    require(stale_active_crop.error().code() == StatusCode::NotFound,
            "active crop marks wrapper should return not_found for stale active surfaces");
    const auto stale_active_output_bleed = document.workspace_active_output_mark_bleed_outline_lines();
    require(!stale_active_output_bleed.ok(),
            "active output-mark bleed wrapper should fail for stale active surfaces");
    require(stale_active_output_bleed.error().code() == StatusCode::NotFound,
            "active output-mark bleed wrapper should return not_found for stale active surfaces");
    const auto stale_active_output_crop = document.workspace_active_output_mark_crop_mark_lines(context);
    require(!stale_active_output_crop.ok(),
            "active output-mark crop wrapper should fail for stale active surfaces");
    require(stale_active_output_crop.error().code() == StatusCode::NotFound,
            "active output-mark crop wrapper should return not_found for stale active surfaces");
}

void assert_workspace_bleed_and_safe_area_visibility_flags_gate_active_overlays() {
    auto document = make_document();

    PublicationPageSpec page_spec;
    page_spec.name = "Overlay Visibility Page";
    page_spec.trim_box = {10.0f, 20.0f, 100.0f, 60.0f};
    page_spec.bleed = {3.0f, 4.0f, 5.0f, 6.0f};
    page_spec.safe_area = {8.0f, 7.0f, 6.0f, 5.0f};
    auto page =
        require_ok(document.add_page(page_spec), "adding overlay visibility page failed");

    const auto surface = PublicationSurfaceRef::from_page(page->id());
    require_ok(document.workspace()->set_active_surface(surface),
               "setting overlay visibility active surface failed");

    const auto visible_bleed = require_ok(document.workspace_active_bleed_outline_lines(),
                                          "building visible active bleed overlay failed");
    require(!visible_bleed.empty(),
            "active bleed overlay should emit lines before bleed visibility is disabled");

    const auto visible_safe_area = require_ok(document.workspace_active_safe_area_outline_lines(),
                                              "building visible active safe-area overlay failed");
    require(!visible_safe_area.empty(),
            "active safe-area overlay should emit lines before safe-area visibility is disabled");

    document.workspace()->set_show_bleed(false);
    document.workspace()->set_show_safe_area(false);

    const auto hidden_bleed = require_ok(document.workspace_active_bleed_outline_lines(),
                                         "building hidden active bleed overlay failed");
    require(hidden_bleed.empty(),
            "disabling bleed visibility should suppress active bleed overlay lines");

    const auto hidden_safe_area = require_ok(document.workspace_active_safe_area_outline_lines(),
                                             "building hidden active safe-area overlay failed");
    require(hidden_safe_area.empty(),
            "disabling safe-area visibility should suppress active safe-area overlay lines");

    const auto json = require_ok(document.serialize_json(),
                                 "serializing overlay visibility workspace flags failed");
    auto restored = require_ok(PublicationDocument::deserialize_json(json),
                               "deserializing overlay visibility workspace flags failed");
    require(restored->workspace() != nullptr,
            "restored document should still provision a workspace for overlay visibility");
    require(!restored->workspace()->show_bleed(),
            "restored workspace should preserve disabled bleed visibility");
    require(!restored->workspace()->show_safe_area(),
            "restored workspace should preserve disabled safe-area visibility");

    auto restored_page = restored->find_page(page->id());
    require(restored_page != nullptr,
            "restored document should preserve the overlay visibility page");
    require_ok(restored->workspace()->set_active_surface(
                   PublicationSurfaceRef::from_page(restored_page->id())),
               "restoring overlay visibility active surface failed");

    const auto restored_hidden_bleed = require_ok(
        restored->workspace_active_bleed_outline_lines(),
        "building restored hidden active bleed overlay failed");
    require(restored_hidden_bleed.empty(),
            "restored workspace should keep active bleed overlays hidden");

    const auto restored_hidden_safe_area = require_ok(
        restored->workspace_active_safe_area_outline_lines(),
        "building restored hidden active safe-area overlay failed");
    require(restored_hidden_safe_area.empty(),
            "restored workspace should keep active safe-area overlays hidden");
}

void assert_workspace_output_mark_wrappers_follow_surface_api_and_visibility_flags() {
    auto document = make_document();

    PublicationPageSpec page_spec;
    page_spec.name = "Workspace Overlay Page";
    page_spec.trim_box = {10.0f, 20.0f, 100.0f, 60.0f};
    page_spec.bleed = {3.0f, 4.0f, 5.0f, 6.0f};
    page_spec.safe_area = {8.0f, 7.0f, 6.0f, 5.0f};
    auto page = require_ok(document.add_page(page_spec), "adding workspace overlay page failed");

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Workspace Overlay Artboard";
    artboard_spec.frame = {-40.0f, 15.0f, 80.0f, 45.0f};
    artboard_spec.bleed = {2.0f, 3.0f, 4.0f, 5.0f};
    artboard_spec.safe_area = {4.0f, 3.0f, 2.0f, 1.0f};
    auto artboard = require_ok(document.add_artboard(artboard_spec),
                               "adding workspace overlay artboard failed");

    PublicationCropMarkSpec crop_spec;
    crop_spec.unit = geo::LayoutUnit::Point;
    crop_spec.length = 18.0f;
    crop_spec.offset = 9.0f;

    PublicationOutputMarkPolicy output_policy;
    output_policy.crop_mark_spec = crop_spec;
    require_ok(document.set_output_mark_policy(output_policy),
               "setting workspace output-mark policy failed");

    geo::LayoutUnitContext context;
    context.dpi = 300.0f;
    context.zoom = 1.0f;

    const auto page_surface = PublicationSurfaceRef::from_page(page->id());
    require_line_segments_match(
        require_ok(document.workspace_bleed_outline_lines(page_surface),
                   "building workspace page bleed outline failed"),
        require_ok(document.surface_bleed_outline_lines(page_surface),
                   "building explicit page bleed outline failed"),
        "workspace page bleed outline should match the explicit surface API");
    require_line_segments_match(
        require_ok(document.workspace_safe_area_outline_lines(page_surface),
                   "building workspace page safe area outline failed"),
        require_ok(document.surface_safe_area_outline_lines(page_surface),
                   "building explicit page safe area outline failed"),
        "workspace page safe area outline should match the explicit surface API");
    require_line_segments_match(
        require_ok(document.workspace_crop_mark_lines(page_surface, crop_spec, context),
                   "building workspace page crop marks failed"),
        require_ok(document.surface_crop_mark_lines(page_surface, crop_spec, context),
                   "building explicit page crop marks failed"),
        "workspace page crop marks should match the explicit surface API");
    require_line_segments_match(
        require_ok(document.surface_output_mark_bleed_outline_lines(page_surface),
                   "building policy-driven page bleed outline failed"),
        require_ok(document.surface_bleed_outline_lines(page_surface),
                   "building explicit policy page bleed outline failed"),
        "surface output-mark bleed wrapper should match explicit bleed geometry when enabled");
    require_line_segments_match(
        require_ok(document.surface_output_mark_crop_mark_lines(page_surface, context),
                   "building policy-driven page crop marks failed"),
        require_ok(document.surface_crop_mark_lines(page_surface, output_policy.crop_mark_spec, context),
                   "building explicit policy page crop marks failed"),
        "surface output-mark crop wrapper should use the document policy spec");
    require_line_segments_match(
        require_ok(document.workspace_output_mark_bleed_outline_lines(page_surface),
                   "building workspace policy page bleed outline failed"),
        require_ok(document.workspace_bleed_outline_lines(page_surface),
                   "building explicit workspace policy page bleed outline failed"),
        "workspace output-mark bleed wrapper should match the workspace bleed overlay when enabled");
    require_line_segments_match(
        require_ok(document.workspace_output_mark_crop_mark_lines(page_surface, context),
                   "building workspace policy page crop marks failed"),
        require_ok(document.surface_crop_mark_lines(page_surface, output_policy.crop_mark_spec, context),
                   "building explicit workspace policy page crop marks failed"),
        "workspace output-mark crop wrapper should use the document policy spec");

    const auto artboard_surface = PublicationSurfaceRef::from_artboard(artboard->id());
    require_line_segments_match(
        require_ok(document.workspace_bleed_outline_lines(artboard_surface),
                   "building workspace artboard bleed outline failed"),
        require_ok(document.surface_bleed_outline_lines(artboard_surface),
                   "building explicit artboard bleed outline failed"),
        "workspace artboard bleed outline should match the explicit surface API");
    require_line_segments_match(
        require_ok(document.workspace_safe_area_outline_lines(artboard_surface),
                   "building workspace artboard safe area outline failed"),
        require_ok(document.surface_safe_area_outline_lines(artboard_surface),
                   "building explicit artboard safe area outline failed"),
        "workspace artboard safe area outline should match the explicit surface API");
    require_line_segments_match(
        require_ok(document.workspace_crop_mark_lines(artboard_surface, crop_spec, context),
                   "building workspace artboard crop marks failed"),
        require_ok(document.surface_crop_mark_lines(artboard_surface, crop_spec, context),
                   "building explicit artboard crop marks failed"),
        "workspace artboard crop marks should match the explicit surface API");
    require_line_segments_match(
        require_ok(document.surface_output_mark_bleed_outline_lines(artboard_surface),
                   "building policy-driven artboard bleed outline failed"),
        require_ok(document.surface_bleed_outline_lines(artboard_surface),
                   "building explicit policy artboard bleed outline failed"),
        "surface artboard output-mark bleed wrapper should match explicit bleed geometry when enabled");
    require_line_segments_match(
        require_ok(document.surface_output_mark_crop_mark_lines(artboard_surface, context),
                   "building policy-driven artboard crop marks failed"),
        require_ok(document.surface_crop_mark_lines(artboard_surface,
                                                    output_policy.crop_mark_spec,
                                                    context),
                   "building explicit policy artboard crop marks failed"),
        "surface artboard output-mark crop wrapper should use the document policy spec");
    require_line_segments_match(
        require_ok(document.workspace_output_mark_bleed_outline_lines(artboard_surface),
                   "building workspace policy artboard bleed outline failed"),
        require_ok(document.workspace_bleed_outline_lines(artboard_surface),
                   "building explicit workspace policy artboard bleed outline failed"),
        "workspace artboard output-mark bleed wrapper should match the workspace bleed overlay when enabled");
    require_line_segments_match(
        require_ok(document.workspace_output_mark_crop_mark_lines(artboard_surface, context),
                   "building workspace policy artboard crop marks failed"),
        require_ok(document.surface_crop_mark_lines(artboard_surface,
                                                    output_policy.crop_mark_spec,
                                                    context),
                   "building explicit workspace policy artboard crop marks failed"),
        "workspace artboard output-mark crop wrapper should use the document policy spec");

    document.workspace()->set_show_bleed(false);
    document.workspace()->set_show_safe_area(false);

    require(require_ok(document.workspace_bleed_outline_lines(page_surface),
                       "building hidden workspace page bleed outline failed")
                .empty(),
            "disabling bleed visibility should suppress workspace page bleed overlays");
    require(require_ok(document.workspace_bleed_outline_lines(artboard_surface),
                       "building hidden workspace artboard bleed outline failed")
                .empty(),
            "disabling bleed visibility should suppress workspace artboard bleed overlays");
    require(require_ok(document.workspace_safe_area_outline_lines(page_surface),
                       "building hidden workspace page safe area outline failed")
                .empty(),
            "disabling safe-area visibility should suppress workspace page safe-area overlays");
    require(require_ok(document.workspace_safe_area_outline_lines(artboard_surface),
                       "building hidden workspace artboard safe area outline failed")
                .empty(),
            "disabling safe-area visibility should suppress workspace artboard safe-area overlays");
    require(!require_ok(document.surface_output_mark_bleed_outline_lines(page_surface),
                        "building hidden page policy bleed outline failed")
                 .empty(),
            "surface output-mark bleed wrappers should ignore workspace bleed visibility");
    require(require_ok(document.workspace_output_mark_bleed_outline_lines(page_surface),
                       "building hidden workspace page policy bleed outline failed")
                .empty(),
            "workspace output-mark bleed wrappers should respect workspace bleed visibility");
    require_line_segments_match(
        require_ok(document.workspace_output_mark_crop_mark_lines(page_surface, context),
                   "building hidden workspace page policy crop marks failed"),
        require_ok(document.surface_output_mark_crop_mark_lines(page_surface, context),
                   "building hidden page policy crop marks failed"),
        "workspace output-mark crop wrappers should stay policy-driven even when bleed overlays are hidden");

    require_line_segments_match(
        require_ok(document.workspace_crop_mark_lines(page_surface, crop_spec, context),
                   "building hidden workspace page crop marks failed"),
        require_ok(document.surface_crop_mark_lines(page_surface, crop_spec, context),
                   "building explicit hidden page crop marks failed"),
        "workspace crop marks should preserve existing explicit-surface semantics");

    const auto json = require_ok(document.serialize_json(),
                                 "serializing workspace overlay visibility flags failed");
    auto restored = require_ok(PublicationDocument::deserialize_json(json),
                               "deserializing workspace overlay visibility flags failed");
    require(restored->workspace() != nullptr,
            "restored document should still provision a workspace for overlay wrappers");
    require(!restored->workspace()->show_bleed(),
            "restored workspace should preserve disabled bleed visibility for surface wrappers");
    require(!restored->workspace()->show_safe_area(),
            "restored workspace should preserve disabled safe-area visibility for surface wrappers");

    auto restored_page = restored->find_page(page->id());
    auto restored_artboard = restored->find_artboard(artboard->id());
    require(restored_page != nullptr, "restored document should preserve the workspace overlay page");
    require(restored_artboard != nullptr,
            "restored document should preserve the workspace overlay artboard");

    require(require_ok(
                restored->workspace_bleed_outline_lines(PublicationSurfaceRef::from_page(
                    restored_page->id())),
                "building restored hidden workspace page bleed outline failed")
                .empty(),
            "restored workspace should keep page bleed overlays hidden");
    require(require_ok(
                restored->workspace_safe_area_outline_lines(PublicationSurfaceRef::from_page(
                    restored_page->id())),
                "building restored hidden workspace page safe area outline failed")
                .empty(),
            "restored workspace should keep page safe-area overlays hidden");
    require(require_ok(
                restored->workspace_bleed_outline_lines(PublicationSurfaceRef::from_artboard(
                    restored_artboard->id())),
                "building restored hidden workspace artboard bleed outline failed")
                .empty(),
            "restored workspace should keep artboard bleed overlays hidden");
    require(require_ok(
                restored->workspace_safe_area_outline_lines(PublicationSurfaceRef::from_artboard(
                    restored_artboard->id())),
                "building restored hidden workspace artboard safe area outline failed")
                .empty(),
            "restored workspace should keep artboard safe-area overlays hidden");
    require(require_ok(
                restored->workspace_output_mark_bleed_outline_lines(PublicationSurfaceRef::from_page(
                    restored_page->id())),
                "building restored hidden workspace page policy bleed outline failed")
                .empty(),
            "restored workspace output-mark bleed wrappers should stay hidden with disabled bleed visibility");
    require_line_segments_match(
        require_ok(restored->workspace_output_mark_crop_mark_lines(
                       PublicationSurfaceRef::from_page(restored_page->id()),
                       context),
                   "building restored workspace page policy crop marks failed"),
        require_ok(restored->surface_output_mark_crop_mark_lines(
                       PublicationSurfaceRef::from_page(restored_page->id()),
                       context),
                   "building restored page policy crop marks failed"),
        "restored workspace output-mark crop wrappers should preserve policy-driven geometry");
}

void assert_workspace_visible_extent_tracks_workspace_visibility() {
    auto document = make_document();

    PublicationPageSpec first_page_spec;
    first_page_spec.name = "Front Page";
    first_page_spec.trim_box = {20.0f, 30.0f, 60.0f, 40.0f};
    first_page_spec.bleed = {2.0f, 3.0f, 4.0f, 5.0f};

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Poster Artboard";
    artboard_spec.frame = {-70.0f, 50.0f, 30.0f, 20.0f};
    artboard_spec.bleed = {1.0f, 2.0f, 3.0f, 4.0f};

    PublicationPageSpec second_page_spec;
    second_page_spec.name = "Back Page";
    second_page_spec.trim_box = {120.0f, -10.0f, 50.0f, 25.0f};
    second_page_spec.bleed = {6.0f, 1.0f, 2.0f, 3.0f};

    auto first_page = require_ok(document.add_page(first_page_spec), "adding first extent page failed");
    auto artboard = require_ok(document.add_artboard(artboard_spec), "adding extent artboard failed");
    auto second_page = require_ok(document.add_page(second_page_spec), "adding second extent page failed");

    const auto first_page_surface = PublicationSurfaceRef::from_page(first_page->id());
    const auto artboard_surface = PublicationSurfaceRef::from_artboard(artboard->id());
    const auto second_page_surface = PublicationSurfaceRef::from_page(second_page->id());

    const auto first_page_bleed = require_ok(
        document.surface_rect(first_page_surface, geo::LayoutSurfaceArea::BleedBox),
        "querying first page bleed rect failed");
    const auto artboard_bleed = require_ok(
        document.surface_rect(artboard_surface, geo::LayoutSurfaceArea::BleedBox),
        "querying artboard bleed rect failed");
    const auto second_page_bleed = require_ok(
        document.surface_rect(second_page_surface, geo::LayoutSurfaceArea::BleedBox),
        "querying second page bleed rect failed");

    const auto first_page_trim = require_ok(
        document.surface_rect(first_page_surface, geo::LayoutSurfaceArea::TrimBox),
        "querying first page trim rect failed");
    const auto artboard_trim = require_ok(
        document.surface_rect(artboard_surface, geo::LayoutSurfaceArea::TrimBox),
        "querying artboard trim rect failed");
    const auto second_page_trim = require_ok(
        document.surface_rect(second_page_surface, geo::LayoutSurfaceArea::TrimBox),
        "querying second page trim rect failed");

    const auto expected_bleed = geo::union_rect(
        geo::union_rect(first_page_bleed, artboard_bleed),
        second_page_bleed);
    const auto expected_trim = geo::union_rect(
        geo::union_rect(first_page_trim, artboard_trim),
        second_page_trim);

    require_rect_close(
        require_ok(document.workspace_visible_extent(),
                   "resolving workspace visible bleed extent failed"),
        expected_bleed,
        0.001f,
        "workspace visible extent should union mixed visible surfaces in open order");
    require_rect_close(
        require_ok(document.workspace_visible_extent(geo::LayoutSurfaceArea::BleedBox),
                   "resolving explicit workspace visible bleed extent failed"),
        expected_bleed,
        0.001f,
        "workspace visible extent should default to the bleed box");

    const auto trim_extent = require_ok(
        document.workspace_visible_extent(geo::LayoutSurfaceArea::TrimBox),
        "resolving workspace visible trim extent failed");
    require_rect_close(trim_extent,
                       expected_trim,
                       0.001f,
                       "workspace visible extent should support trim box unions");
    require(std::fabs(trim_extent.x - expected_bleed.x) > 0.001f ||
                std::fabs(trim_extent.y - expected_bleed.y) > 0.001f ||
                std::fabs(trim_extent.width - expected_bleed.width) > 0.001f ||
                std::fabs(trim_extent.height - expected_bleed.height) > 0.001f,
            "workspace visible extent should change between trim and bleed areas when bleed is present");

    document.workspace()->set_show_pages(false);
    require_rect_close(
        require_ok(document.workspace_visible_extent(),
                   "resolving artboard-only visible extent failed"),
        artboard_bleed,
        0.001f,
        "workspace visible extent should filter out pages when page visibility is disabled");

    document.workspace()->set_show_pages(true);
    document.workspace()->set_show_artboards(false);
    require_rect_close(
        require_ok(document.workspace_visible_extent(),
                   "resolving page-only visible extent failed"),
        geo::union_rect(first_page_bleed, second_page_bleed),
        0.001f,
        "workspace visible extent should filter out artboards when artboard visibility is disabled");

    document.workspace()->set_show_artboards(true);
    require_ok(document.workspace()->set_active_surface(second_page_surface),
               "setting active surface for visible extent isolation failed");
    document.workspace()->set_isolate_active_surface(true);
    require_rect_close(
        require_ok(document.workspace_visible_extent(),
                   "resolving isolated visible extent failed"),
        second_page_bleed,
        0.001f,
        "workspace visible extent should isolate the active visible surface");

    document.workspace()->set_show_pages(false);
    require_rect_close(
        require_ok(document.workspace_visible_extent(),
                   "resolving hidden isolated visible extent failed"),
        geo::LayoutRect{},
        0.001f,
        "workspace visible extent should return an empty rect when the isolated surface type is hidden");
}

void assert_workspace_visible_extent_requires_workspace() {
    auto document = make_document();
    document.workspace().reset();

    const auto extent = document.workspace_visible_extent();
    require(!extent.ok(),
            "workspace visible extent should fail when the document workspace is missing");
    require(extent.error().code() == StatusCode::FailedPrecondition,
            "workspace visible extent should return failed_precondition when the workspace is missing");
}

void assert_workspace_rule_grids_use_document_surface_units() {
    auto document = make_document();

    PublicationPageSpec page_spec;
    page_spec.trim_box = {10.0f, 20.0f, 100.0f, 60.0f};

    auto page = require_ok(document.add_page(page_spec), "adding grid page failed");

    geo::LayoutRuleGridSpec grid;
    grid.unit = geo::LayoutUnit::Millimeter;
    grid.spacing_x = 25.0f;
    grid.spacing_y = 30.0f;
    grid.include_outer_edges = true;

    require_ok(document.workspace()->set_rule_grids({grid}),
               "setting workspace rule grid failed");

    const auto lines = require_ok(
        document.workspace_rule_grid_lines(PublicationSurfaceRef::from_page(page->id())),
        "building workspace rule grid lines failed");
    require(lines.size() == 8, "workspace rule grid should emit five vertical and three horizontal lines");
    require(lines.front().orientation == geo::LayoutGuideOrientation::Vertical,
            "workspace rule grid should start with vertical lines");
    require_close(lines.front().position, 10.0f, 0.001f,
                  "workspace rule grid should use the page trim origin in document units");
    require_close(lines[2].position, 60.0f, 0.001f,
                  "workspace rule grid should preserve millimeter spacing on the x axis");
    require(lines.back().orientation == geo::LayoutGuideOrientation::Horizontal,
            "workspace rule grid should append horizontal lines after vertical lines");
    require_close(lines.back().position, 80.0f, 0.001f,
                  "workspace rule grid should reach the page bottom edge");

    const auto path = require_ok(
        document.workspace_rule_grid_path(PublicationSurfaceRef::from_page(page->id())),
        "building workspace rule grid path failed");
    require(path.command_count() == 16,
            "workspace rule grid path should emit one move and one line command per grid line");
    require(path.point_count() == 16,
            "workspace rule grid path should emit one start and one end point per grid line");
}

void assert_workspace_active_rule_grids_follow_active_visible_surface() {
    auto document = make_document();

    PublicationPageSpec page_spec;
    page_spec.name = "Active Grid Page";
    page_spec.trim_box = {10.0f, 20.0f, 100.0f, 60.0f};
    auto page = require_ok(document.add_page(page_spec), "adding active grid page failed");

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Active Grid Artboard";
    artboard_spec.frame = {-40.0f, 15.0f, 80.0f, 45.0f};
    auto artboard =
        require_ok(document.add_artboard(artboard_spec), "adding active grid artboard failed");

    geo::LayoutRuleGridSpec grid;
    grid.unit = geo::LayoutUnit::Millimeter;
    grid.spacing_x = 20.0f;
    grid.spacing_y = 15.0f;
    grid.offset_x = 5.0f;
    grid.offset_y = 7.0f;
    grid.include_outer_edges = true;

    require_ok(document.workspace()->set_rule_grids({grid}),
               "setting active workspace rule grid failed");

    const auto page_surface = PublicationSurfaceRef::from_page(page->id());
    require_ok(document.workspace()->set_active_surface(page_surface),
               "setting active grid page surface failed");
    const auto explicit_page_lines = require_ok(
        document.workspace_rule_grid_lines(page_surface),
        "building explicit page workspace rule grid lines failed");
    const auto active_page_lines = require_ok(
        document.workspace_active_rule_grid_lines(),
        "building active page workspace rule grid lines failed");
    require_rule_grid_lines_match(active_page_lines,
                                  explicit_page_lines,
                                  "active page rule grid lines should match the explicit surface API");

    const auto explicit_page_path = require_ok(
        document.workspace_rule_grid_path(page_surface),
        "building explicit page workspace rule grid path failed");
    const auto active_page_path = require_ok(
        document.workspace_active_rule_grid_path(),
        "building active page workspace rule grid path failed");
    require_path_match(active_page_path,
                       explicit_page_path,
                       0.001f,
                       "active page rule grid path should match the explicit surface API");

    const auto artboard_surface = PublicationSurfaceRef::from_artboard(artboard->id());
    require_ok(document.workspace()->set_active_surface(artboard_surface),
               "setting active grid artboard surface failed");
    const auto explicit_artboard_lines = require_ok(
        document.workspace_rule_grid_lines(artboard_surface),
        "building explicit artboard workspace rule grid lines failed");
    const auto active_artboard_lines = require_ok(
        document.workspace_active_rule_grid_lines(),
        "building active artboard workspace rule grid lines failed");
    require_rule_grid_lines_match(
        active_artboard_lines,
        explicit_artboard_lines,
        "active artboard rule grid lines should match the explicit surface API");

    const auto explicit_artboard_path = require_ok(
        document.workspace_rule_grid_path(artboard_surface),
        "building explicit artboard workspace rule grid path failed");
    const auto active_artboard_path = require_ok(
        document.workspace_active_rule_grid_path(),
        "building active artboard workspace rule grid path failed");
    require_path_match(active_artboard_path,
                       explicit_artboard_path,
                       0.001f,
                       "active artboard rule grid path should match the explicit surface API");

    document.workspace()->set_show_artboards(false);
    const auto hidden_active_lines = document.workspace_active_rule_grid_lines();
    require(!hidden_active_lines.ok(),
            "active workspace rule grid lines should fail when the active surface type is hidden");
    require(hidden_active_lines.error().code() == StatusCode::FailedPrecondition,
            "active workspace rule grid lines should return failed_precondition when the active surface type is hidden");

    const auto hidden_active_path = document.workspace_active_rule_grid_path();
    require(!hidden_active_path.ok(),
            "active workspace rule grid path should fail when the active surface type is hidden");
    require(hidden_active_path.error().code() == StatusCode::FailedPrecondition,
            "active workspace rule grid path should return failed_precondition when the active surface type is hidden");

    require_ok(document.workspace()->set_active_surface(
                   PublicationSurfaceRef::from_page(PublicationPageId::generate())),
               "setting stale active grid surface reference failed");
    const auto stale_active_lines = document.workspace_active_rule_grid_lines();
    require(!stale_active_lines.ok(),
            "active workspace rule grid lines should fail for stale active surfaces");
    require(stale_active_lines.error().code() == StatusCode::NotFound,
            "active workspace rule grid lines should return not_found for stale active surfaces");

    const auto stale_active_path = document.workspace_active_rule_grid_path();
    require(!stale_active_path.ok(),
            "active workspace rule grid path should fail for stale active surfaces");
    require(stale_active_path.error().code() == StatusCode::NotFound,
            "active workspace rule grid path should return not_found for stale active surfaces");
}

void assert_workspace_guides_build_visual_lines_and_path() {
    auto document = make_document();

    PublicationPageSpec page_spec;
    page_spec.trim_box = {10.0f, 20.0f, 100.0f, 60.0f};

    auto page = require_ok(document.add_page(page_spec), "adding guide page failed");

    geo::LayoutGuide vertical;
    vertical.orientation = geo::LayoutGuideOrientation::Vertical;
    vertical.unit = geo::LayoutUnit::Millimeter;
    vertical.position = 12.0f;

    geo::LayoutGuide horizontal;
    horizontal.orientation = geo::LayoutGuideOrientation::Horizontal;
    horizontal.unit = geo::LayoutUnit::Millimeter;
    horizontal.position = 15.0f;

    require_ok(document.workspace()->set_guides({vertical, horizontal}),
               "setting workspace guides failed");

    const auto lines = require_ok(
        document.workspace_guide_lines(PublicationSurfaceRef::from_page(page->id())),
        "building workspace guide lines failed");
    require(lines.size() == 2, "workspace guides should emit one line per enabled guide");
    require(lines.front().orientation == geo::LayoutGuideOrientation::Vertical,
            "workspace guide lines should sort vertical guides first");
    require_close(lines.front().position, 22.0f, 0.001f,
                  "workspace guide line should resolve relative to the page origin");
    require(lines.back().orientation == geo::LayoutGuideOrientation::Horizontal,
            "workspace guide lines should include horizontal guides");
    require_close(lines.back().position, 35.0f, 0.001f,
                  "workspace horizontal guide should resolve relative to the page origin");

    const auto path = require_ok(
        document.workspace_guide_path(PublicationSurfaceRef::from_page(page->id())),
        "building workspace guide path failed");
    require(path.command_count() == 4,
            "workspace guide path should emit one move and one line command per guide");
    require(path.point_count() == 4,
            "workspace guide path should emit one start and one end point per guide");
}

void assert_workspace_guide_output_respects_visibility_flag() {
    auto document = make_document();

    PublicationPageSpec page_spec;
    page_spec.name = "Guide Visibility Page";
    page_spec.trim_box = {10.0f, 20.0f, 100.0f, 60.0f};
    auto page = require_ok(document.add_page(page_spec), "adding guide visibility page failed");

    geo::LayoutGuide vertical;
    vertical.orientation = geo::LayoutGuideOrientation::Vertical;
    vertical.unit = geo::LayoutUnit::Millimeter;
    vertical.position = 12.0f;

    geo::LayoutGuide horizontal;
    horizontal.orientation = geo::LayoutGuideOrientation::Horizontal;
    horizontal.unit = geo::LayoutUnit::Millimeter;
    horizontal.position = 15.0f;

    require_ok(document.workspace()->set_guides({vertical, horizontal}),
               "setting guide visibility workspace guides failed");

    const auto surface = PublicationSurfaceRef::from_page(page->id());
    require_ok(document.workspace()->set_active_surface(surface),
               "setting guide visibility active surface failed");

    const auto visible_lines = require_ok(document.workspace_guide_lines(surface),
                                          "building visible workspace guide lines failed");
    require(visible_lines.size() == 2,
            "visible workspace guides should still emit lines before visibility is disabled");

    document.workspace()->set_show_guides(false);

    const auto hidden_lines = require_ok(document.workspace_guide_lines(surface),
                                         "building hidden workspace guide lines failed");
    require(hidden_lines.empty(),
            "disabling guide visibility should suppress explicit workspace guide lines");

    const auto hidden_path = require_ok(document.workspace_guide_path(surface),
                                        "building hidden workspace guide path failed");
    require(hidden_path.command_count() == 0,
            "disabling guide visibility should suppress explicit workspace guide path commands");
    require(hidden_path.point_count() == 0,
            "disabling guide visibility should suppress explicit workspace guide path points");

    const auto hidden_active_lines = require_ok(document.workspace_active_guide_lines(),
                                                "building hidden active workspace guide lines failed");
    require(hidden_active_lines.empty(),
            "disabling guide visibility should suppress active workspace guide lines");

    const auto hidden_active_path = require_ok(document.workspace_active_guide_path(),
                                               "building hidden active workspace guide path failed");
    require(hidden_active_path.command_count() == 0,
            "disabling guide visibility should suppress active workspace guide path commands");
    require(hidden_active_path.point_count() == 0,
            "disabling guide visibility should suppress active workspace guide path points");
}

void assert_workspace_active_guides_follow_active_visible_surface() {
    auto document = make_document();

    PublicationPageSpec page_spec;
    page_spec.name = "Active Guide Page";
    page_spec.trim_box = {10.0f, 20.0f, 100.0f, 60.0f};
    auto page = require_ok(document.add_page(page_spec), "adding active guide page failed");

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Active Guide Artboard";
    artboard_spec.frame = {-40.0f, 15.0f, 80.0f, 45.0f};
    auto artboard = require_ok(document.add_artboard(artboard_spec),
                               "adding active guide artboard failed");

    geo::LayoutGuide vertical;
    vertical.orientation = geo::LayoutGuideOrientation::Vertical;
    vertical.unit = geo::LayoutUnit::Millimeter;
    vertical.position = 12.0f;

    geo::LayoutGuide horizontal;
    horizontal.orientation = geo::LayoutGuideOrientation::Horizontal;
    horizontal.unit = geo::LayoutUnit::Millimeter;
    horizontal.position = 15.0f;

    require_ok(document.workspace()->set_guides({vertical, horizontal}),
               "setting active workspace guides failed");

    const auto page_surface = PublicationSurfaceRef::from_page(page->id());
    require_ok(document.workspace()->set_active_surface(page_surface),
               "setting active guide page surface failed");
    const auto explicit_page_lines = require_ok(
        document.workspace_guide_lines(page_surface),
        "building explicit page workspace guide lines failed");
    const auto active_page_lines = require_ok(
        document.workspace_active_guide_lines(),
        "building active page workspace guide lines failed");
    require_guide_lines_match(active_page_lines,
                              explicit_page_lines,
                              "active page guide lines should match the explicit surface API");

    const auto explicit_page_path = require_ok(
        document.workspace_guide_path(page_surface),
        "building explicit page workspace guide path failed");
    const auto active_page_path = require_ok(
        document.workspace_active_guide_path(),
        "building active page workspace guide path failed");
    require_path_match(active_page_path,
                       explicit_page_path,
                       0.001f,
                       "active page guide path should match the explicit surface API");

    const auto artboard_surface = PublicationSurfaceRef::from_artboard(artboard->id());
    require_ok(document.workspace()->set_active_surface(artboard_surface),
               "setting active guide artboard surface failed");
    const auto explicit_artboard_lines = require_ok(
        document.workspace_guide_lines(artboard_surface),
        "building explicit artboard workspace guide lines failed");
    const auto active_artboard_lines = require_ok(
        document.workspace_active_guide_lines(),
        "building active artboard workspace guide lines failed");
    require_guide_lines_match(
        active_artboard_lines,
        explicit_artboard_lines,
        "active artboard guide lines should match the explicit surface API");

    const auto explicit_artboard_path = require_ok(
        document.workspace_guide_path(artboard_surface),
        "building explicit artboard workspace guide path failed");
    const auto active_artboard_path = require_ok(
        document.workspace_active_guide_path(),
        "building active artboard workspace guide path failed");
    require_path_match(active_artboard_path,
                       explicit_artboard_path,
                       0.001f,
                       "active artboard guide path should match the explicit surface API");

    document.workspace()->set_show_artboards(false);
    const auto hidden_active_lines = document.workspace_active_guide_lines();
    require(!hidden_active_lines.ok(),
            "active workspace guide lines should fail when the active surface type is hidden");
    require(hidden_active_lines.error().code() == StatusCode::FailedPrecondition,
            "active workspace guide lines should return failed_precondition when the active surface type is hidden");

    const auto hidden_active_path = document.workspace_active_guide_path();
    require(!hidden_active_path.ok(),
            "active workspace guide path should fail when the active surface type is hidden");
    require(hidden_active_path.error().code() == StatusCode::FailedPrecondition,
            "active workspace guide path should return failed_precondition when the active surface type is hidden");

    require_ok(document.workspace()->set_active_surface(
                   PublicationSurfaceRef::from_page(PublicationPageId::generate())),
               "setting stale active guide surface reference failed");
    const auto stale_active_lines = document.workspace_active_guide_lines();
    require(!stale_active_lines.ok(),
            "active workspace guide lines should fail for stale active surfaces");
    require(stale_active_lines.error().code() == StatusCode::NotFound,
            "active workspace guide lines should return not_found for stale active surfaces");

    const auto stale_active_path = document.workspace_active_guide_path();
    require(!stale_active_path.ok(),
            "active workspace guide path should fail for stale active surfaces");
    require(stale_active_path.error().code() == StatusCode::NotFound,
            "active workspace guide path should return not_found for stale active surfaces");
}

void assert_workspace_active_baseline_grid_lines_follow_active_visible_surface() {
    auto document = make_document();

    PublicationPageSpec page_spec;
    page_spec.name = "Active Baseline Page";
    page_spec.trim_box = {10.0f, 20.0f, 100.0f, 60.0f};
    auto page = require_ok(document.add_page(page_spec), "adding active baseline page failed");

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Active Baseline Artboard";
    artboard_spec.frame = {-40.0f, 15.0f, 80.0f, 45.0f};
    auto artboard = require_ok(document.add_artboard(artboard_spec),
                               "adding active baseline artboard failed");

    PublicationBaselineGridSpec baseline_grid;
    baseline_grid.enabled = true;
    baseline_grid.unit = geo::LayoutUnit::Millimeter;
    baseline_grid.spacing = 12.0f;
    baseline_grid.offset = 4.0f;
    baseline_grid.major_every = 2;

    require_ok(document.workspace()->set_baseline_grid(baseline_grid),
               "setting active workspace baseline grid failed");

    const auto page_surface = PublicationSurfaceRef::from_page(page->id());
    require_ok(document.workspace()->set_active_surface(page_surface),
               "setting active baseline page surface failed");
    const auto explicit_page_lines = require_ok(
        document.workspace_baseline_grid_lines(page_surface),
        "building explicit page workspace baseline grid lines failed");
    const auto active_page_lines = require_ok(
        document.workspace_active_baseline_grid_lines(),
        "building active page workspace baseline grid lines failed");
    require_baseline_grid_lines_match(
        active_page_lines,
        explicit_page_lines,
        "active page baseline grid lines should match the explicit surface API");

    const auto artboard_surface = PublicationSurfaceRef::from_artboard(artboard->id());
    require_ok(document.workspace()->set_active_surface(artboard_surface),
               "setting active baseline artboard surface failed");
    const auto explicit_artboard_lines = require_ok(
        document.workspace_baseline_grid_lines(artboard_surface),
        "building explicit artboard workspace baseline grid lines failed");
    const auto active_artboard_lines = require_ok(
        document.workspace_active_baseline_grid_lines(),
        "building active artboard workspace baseline grid lines failed");
    require_baseline_grid_lines_match(
        active_artboard_lines,
        explicit_artboard_lines,
        "active artboard baseline grid lines should match the explicit surface API");

    document.workspace()->set_show_artboards(false);
    const auto hidden_active_lines = document.workspace_active_baseline_grid_lines();
    require(!hidden_active_lines.ok(),
            "active workspace baseline grid lines should fail when the active surface type is hidden");
    require(hidden_active_lines.error().code() == StatusCode::FailedPrecondition,
            "active workspace baseline grid lines should return failed_precondition when the active surface type is hidden");

    require_ok(document.workspace()->set_active_surface(
                   PublicationSurfaceRef::from_page(PublicationPageId::generate())),
               "setting stale active baseline surface reference failed");
    const auto stale_active_lines = document.workspace_active_baseline_grid_lines();
    require(!stale_active_lines.ok(),
            "active workspace baseline grid lines should fail for stale active surfaces");
    require(stale_active_lines.error().code() == StatusCode::NotFound,
            "active workspace baseline grid lines should return not_found for stale active surfaces");
}

void assert_publication_text_frame_regions_and_layout_bridge_surface_columns_and_baseline_grid() {
    auto document = make_document();

    PublicationPageSpec page_spec;
    page_spec.name = "Text Frame Page";
    page_spec.trim_box = {10.0f, 20.0f, 120.0f, 72.0f};
    page_spec.safe_area = {8.0f, 6.0f, 8.0f, 6.0f};
    auto page = require_ok(document.add_page(page_spec), "adding text-frame page failed");

    PublicationBaselineGridSpec baseline_grid;
    baseline_grid.enabled = true;
    baseline_grid.unit = geo::LayoutUnit::Millimeter;
    baseline_grid.spacing = 12.0f;
    baseline_grid.offset = 4.0f;
    baseline_grid.major_every = 2;
    require_ok(document.workspace()->set_baseline_grid(baseline_grid),
               "setting publication text-frame baseline grid failed");

    PublicationTextFrameSpec frame_spec;
    frame_spec.surface = PublicationSurfaceRef::from_page(page->id());
    frame_spec.area = geo::LayoutSurfaceArea::SafeBox;
    frame_spec.column_count = 2;
    frame_spec.column_gutter = 6.0f;
    frame_spec.frame_padding = {2.0f, 4.0f, 2.0f, 4.0f};
    frame_spec.column_padding = {1.0f, 0.0f, 1.0f, 0.0f};

    const auto expected_regions = require_ok(
        make_text_flow_column_regions(page->bounds(),
                                      frame_spec.column_count,
                                      frame_spec.column_gutter,
                                      frame_spec.area,
                                      frame_spec.frame_padding,
                                      frame_spec.column_padding),
        "building expected publication text-frame regions failed");
    const auto resolved_regions = require_ok(document.text_frame_regions(frame_spec),
                                             "resolving publication text-frame regions failed");
    require_text_flow_regions_match(
        resolved_regions,
        expected_regions,
        "publication text-frame regions should reuse the surface column helper");

    TextStyle base_style;
    base_style.font = Font::create_builtin();
    base_style.font_size = 8.0f;
    base_style.line_spacing = 1.0f;
    base_style.color = 0xFFFFFFFF;

    TextStyle accent_style = base_style;
    accent_style.color = 0xFF00FF00;

    RichText rich_text;
    rich_text.add_run("AB CD EF GH IJ KL MN OP QR ST UV WX", base_style);
    rich_text.add_run(" YZ", accent_style);

    const auto rich_layout = require_ok(
        document.layout_rich_text_frame(rich_text, frame_spec),
        "laying out publication rich text frame failed");
    require(rich_layout.surface == frame_spec.surface,
            "publication rich text frame layout should preserve the target surface");
    require(rich_layout.area == frame_spec.area,
            "publication rich text frame layout should preserve the target surface area");
    require_text_flow_regions_match(
        rich_layout.regions,
        expected_regions,
        "publication rich text frame layout should expose the resolved regions");
    require(!rich_layout.layout.overflowed(),
            "publication rich text frame layout should fit the test story");
    require(rich_layout.layout.region_count_used == 2,
            "publication rich text frame layout should continue into the second generated column");
    require(rich_layout.layout.lines.size() >= 2,
            "publication rich text frame layout should emit wrapped lines");
    require(rich_layout.layout.glyphs.front().glyph.color == base_style.color,
            "publication rich text frame layout should preserve the first run color");
    require(rich_layout.layout.glyphs.back().glyph.color == accent_style.color,
            "publication rich text frame layout should preserve the last run color");

    const auto baseline_lines = require_ok(
        document.workspace_baseline_grid_lines(frame_spec.surface, frame_spec.area),
        "resolving publication text-frame baseline lines failed");
    require(!baseline_lines.empty(),
            "publication text-frame baseline smoke requires workspace baseline lines");
    for (const auto& line : rich_layout.layout.lines) {
        require(line.baseline_index >= 0,
                "workspace-backed publication text-frame lines should expose baseline indexes");
        require(static_cast<size_t>(line.baseline_index) < baseline_lines.size(),
                "publication text-frame baseline index should map into the workspace baseline lines");
        require_close(line.baseline,
                      baseline_lines[static_cast<size_t>(line.baseline_index)].position,
                      0.001f,
                      "publication text-frame line baseline should align to the workspace baseline grid");
    }

    frame_spec.use_workspace_baseline_grid = false;
    const auto plain_layout = require_ok(
        document.layout_text_frame("AB CD EF GH IJ KL MN OP QR ST UV WX YZ",
                                   base_style,
                                   frame_spec),
        "laying out publication plain-text frame failed");
    require(!plain_layout.layout.lines.empty(),
            "publication plain-text frame layout should emit at least one line");
    require(plain_layout.layout.lines.front().baseline_index == -1,
            "publication text-frame layout should not force baseline indexes when workspace baseline use is disabled");
}

void assert_workspace_snap_uses_guides_and_active_surface() {
    auto document = make_document();

    PublicationPageSpec page_spec;
    page_spec.trim_box = {10.0f, 20.0f, 100.0f, 60.0f};

    auto page = require_ok(document.add_page(page_spec), "adding snapping page failed");
    const auto surface = PublicationSurfaceRef::from_page(page->id());

    geo::LayoutRuleGridSpec grid;
    grid.unit = geo::LayoutUnit::Millimeter;
    grid.spacing_x = 20.0f;
    grid.spacing_y = 10.0f;

    geo::LayoutGuide guide;
    guide.orientation = geo::LayoutGuideOrientation::Vertical;
    guide.unit = geo::LayoutUnit::Millimeter;
    guide.position = 12.0f;

    require_ok(document.workspace()->set_rule_grids({grid}),
               "setting workspace snap grid failed");
    require_ok(document.workspace()->set_guides({guide}),
               "setting workspace guide failed");
    require_ok(document.workspace()->set_active_surface(surface),
               "setting active workspace surface failed");

    geo::LayoutSnapOptions options;
    options.screen_tolerance = 8.0f;

    const auto snapped = require_ok(
        document.snap_active_workspace_point({22.8f, 50.9f},
                                             geo::LayoutSurfaceArea::TrimBox,
                                             options),
        "snapping against active workspace surface failed");

    require(snapped.snapped_x && snapped.snapped_y,
            "active workspace snapping should resolve both axes");
    require_close(snapped.snapped_point.x, 22.0f, 0.001f,
                  "workspace snapping should resolve guides relative to the page origin");
    require_close(snapped.snapped_point.y, 50.0f, 0.001f,
                  "workspace snapping should preserve document-unit surface centers");
    require(snapped.x_match.source == geo::LayoutSnapSource::Guide,
            "workspace snapping should report the guide as the x-axis source");
    require(snapped.y_match.source == geo::LayoutSnapSource::SurfaceCenter,
            "workspace snapping should prefer the active surface center over the grid on the y axis");

    document.workspace()->set_show_pages(false);
    const auto hidden_active_snap = document.snap_active_workspace_point(
        {22.8f, 50.9f},
        geo::LayoutSurfaceArea::TrimBox,
        options);
    require(!hidden_active_snap.ok(),
            "active workspace snapping should fail when the active surface is hidden");
    require(hidden_active_snap.error().code() == StatusCode::FailedPrecondition,
            "active workspace snapping should report failed_precondition when the active surface is hidden");
}

void assert_workspace_interaction_flags_round_trip_and_gate_snapping() {
    auto document = make_document();

    PublicationPageSpec page_spec;
    page_spec.trim_box = {10.0f, 20.0f, 100.0f, 60.0f};

    auto page = require_ok(document.add_page(page_spec), "adding workspace flags page failed");
    const auto surface = PublicationSurfaceRef::from_page(page->id());

    geo::LayoutRuleGridSpec grid;
    grid.unit = geo::LayoutUnit::Millimeter;
    grid.spacing_x = 20.0f;
    grid.spacing_y = 10.0f;

    geo::LayoutGuide guide;
    guide.orientation = geo::LayoutGuideOrientation::Vertical;
    guide.unit = geo::LayoutUnit::Millimeter;
    guide.position = 12.0f;

    require_ok(document.workspace()->set_rule_grids({grid}),
               "setting workspace flags grid failed");
    require_ok(document.workspace()->set_guides({guide}),
               "setting workspace flags guide failed");
    document.workspace()->set_show_rulers(false);
    document.workspace()->set_show_guides(false);
    document.workspace()->set_snap_to_grid(false);

    require(!document.workspace()->show_rulers(),
            "workspace should persist disabled ruler visibility in memory");
    require(!document.workspace()->show_guides(),
            "workspace should persist disabled guide visibility in memory");
    require(!document.workspace()->snap_to_grid(),
            "workspace should persist disabled snapping-to-grid in memory");

    geo::LayoutSnapOptions options;
    options.screen_tolerance = 8.0f;

    const auto snapped = require_ok(
        document.snap_workspace_point({22.8f, 50.9f},
                                      surface,
                                      geo::LayoutSurfaceArea::TrimBox,
                                      options),
        "snapping against explicit workspace surface failed");

    require(!snapped.snapped_x,
            "disabling snap_to_grid should suppress guide and rule-grid snapping on x");
    require(snapped.snapped_y,
            "disabling snap_to_grid should still allow surface-center snapping on y");
    require_close(snapped.snapped_point.x, 22.8f, 0.001f,
                  "x should remain unchanged when guide and rule-grid snapping are disabled");
    require_close(snapped.snapped_point.y, 50.0f, 0.001f,
                  "surface-center snapping should remain available when grid snapping is disabled");
    require(snapped.x_match.source == geo::LayoutSnapSource::None,
            "x snap source should report none when guide and rule-grid snapping are disabled");
    require(snapped.y_match.source == geo::LayoutSnapSource::SurfaceCenter,
            "y snap source should continue to report the surface center");

    const auto json = require_ok(document.serialize_json(),
                                 "serializing workspace interaction flags failed");
    auto restored = require_ok(PublicationDocument::deserialize_json(json),
                               "deserializing workspace interaction flags failed");
    require(restored->workspace() != nullptr,
            "restored document should still provision a workspace");
    require(!restored->workspace()->show_rulers(),
            "restored workspace should preserve disabled ruler visibility");
    require(!restored->workspace()->show_guides(),
            "restored workspace should preserve disabled guide visibility");
    require(!restored->workspace()->snap_to_grid(),
            "restored workspace should preserve disabled snap-to-grid");

    auto restored_page = restored->find_page(page->id());
    require(restored_page != nullptr,
            "restored document should preserve the snapping page");

    const auto restored_snapped = require_ok(
        restored->snap_workspace_point({22.8f, 50.9f},
                                       PublicationSurfaceRef::from_page(restored_page->id()),
                                       geo::LayoutSurfaceArea::TrimBox,
                                       options),
        "snapping against restored workspace surface failed");
    require(!restored_snapped.snapped_x,
            "restored workspace should keep guide and rule-grid snapping disabled on x");
    require(restored_snapped.snapped_y,
            "restored workspace should keep surface-center snapping enabled on y");
    require(restored_snapped.x_match.source == geo::LayoutSnapSource::None,
            "restored x snap source should remain none when snapping-to-grid stays disabled");
    require(restored_snapped.y_match.source == geo::LayoutSnapSource::SurfaceCenter,
            "restored y snap source should still resolve to the surface center");
}

void assert_document_validation_catches_missing_linked_page() {
    auto document = make_document();

    PublicationArtboardSpec artboard_spec;
    artboard_spec.linked_page_id = StableId::generate();

    require_ok(document.add_artboard(artboard_spec), "adding linked artboard failed");
    const auto validation = document.validate();
    require(!validation.ok(),
            "artboard linked to a missing page should fail document validation");
}

void assert_document_validation_rejects_invalid_page_sequence_contract() {
    {
        auto document = make_document();
        auto first_page =
            add_named_page(document, "First", "adding first page for page-sequence validation failed");
        auto second_page = add_named_page(document,
                                          "Second",
                                          "adding second page for page-sequence validation failed");
        auto third_page =
            add_named_page(document, "Third", "adding third page for page-sequence validation failed");

        require_ok(first_page->set_page_number(1),
                   "setting first page number for page-sequence validation failed");
        require_ok(second_page->set_page_number(3),
                   "setting second page number for page-sequence validation failed");
        require_ok(third_page->set_page_number(2),
                   "setting third page number for page-sequence validation failed");

        const auto validation = document.validate();
        require(!validation.ok() && validation.error().code() == StatusCode::FailedPrecondition,
                "page numbers that regress within a section should fail document validation");
    }

    {
        auto document = make_document();
        auto first_page =
            add_named_page(document, "First", "adding first page for section-order validation failed");
        auto second_page = add_named_page(document,
                                          "Second",
                                          "adding second page for section-order validation failed");
        auto third_page =
            add_named_page(document, "Third", "adding third page for section-order validation failed");

        require_ok(first_page->set_page_number(1),
                   "setting first page number for section-order validation failed");
        require_ok(second_page->set_page_number(2),
                   "setting second page number for section-order validation failed");
        require_ok(third_page->set_page_number(3),
                   "setting third page number for section-order validation failed");
        require_ok(second_page->set_section_index(1),
                   "setting second page section for section-order validation failed");
        require_ok(third_page->set_section_index(0),
                   "setting third page section for section-order validation failed");

        const auto validation = document.validate();
        require(!validation.ok() && validation.error().code() == StatusCode::FailedPrecondition,
                "page sections that move backwards in document order should fail document validation");
    }

    {
        auto document = make_document();
        auto first_page =
            add_named_page(document, "First", "adding first page for duplicate-number validation failed");
        auto second_page = add_named_page(document,
                                          "Second",
                                          "adding second page for duplicate-number validation failed");

        require_ok(first_page->set_page_number(4),
                   "setting first page number for duplicate-number validation failed");
        require_ok(second_page->set_page_number(4),
                   "setting second page number for duplicate-number validation failed");

        const auto validation = document.validate();
        require(!validation.ok() && validation.error().code() == StatusCode::AlreadyExists,
                "duplicate page numbers should fail document validation");
    }
}

void assert_publication_delivery_state_and_ticket_mutators() {
    auto document = make_document();

    PublicationPageSpec page_spec;
    page_spec.name = "Approval Page";
    auto page = require_ok(document.add_page(page_spec),
                           "adding approval smoke page failed");

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Approval Artboard";
    artboard_spec.linked_page_id = page->id().raw();
    auto artboard = require_ok(document.add_artboard(artboard_spec),
                               "adding approval smoke artboard failed");

    auto workspace = document.workspace();
    require(workspace != nullptr, "approval smoke requires a workspace");

    auto require_delivery_and_ticket_contract =
        [&](auto& object,
            std::string_view label,
            PublicationDeliveryState target_state) {
            const auto initial_version = object.version();
            require_ok(object.set_delivery_state(object.delivery_state()),
                       std::string(label) + " should accept a no-op delivery state update");
            require(object.version() == initial_version,
                    std::string(label) + " no-op delivery updates should not touch the version");

            require_ok(object.set_delivery_state(target_state),
                       std::string(label) + " should accept a valid delivery state");
            require(object.delivery_state() == target_state,
                    std::string(label) + " should store the updated delivery state");
            const auto updated_version = object.version();
            require(updated_version > initial_version,
                    std::string(label) + " delivery state updates should advance the version");

            const auto invalid_ticket = object.attach_approval_ticket({});
            require(!invalid_ticket.ok() &&
                        invalid_ticket.error().code() == StatusCode::InvalidArgument,
                    std::string(label) + " should reject nil approval ticket ids");

            const auto ticket_id = StableId::generate();
            require_ok(object.attach_approval_ticket(ticket_id),
                       std::string(label) + " should accept a unique approval ticket");
            require(object.approval_ticket_ids().size() == 1 &&
                        object.approval_ticket_ids().front() == ticket_id,
                    std::string(label) + " should retain the attached approval ticket id");
            const auto attached_version = object.version();
            require(attached_version > updated_version,
                    std::string(label) + " approval ticket attachment should advance the version");

            require_ok(object.attach_approval_ticket(ticket_id),
                       std::string(label) + " should ignore duplicate approval ticket ids");
            require(object.approval_ticket_ids().size() == 1,
                    std::string(label) + " should not duplicate approval ticket ids");
            require(object.version() == attached_version,
                    std::string(label) + " duplicate approval tickets should be a no-op");
            require_ok(object.validate(),
                       std::string(label) + " should validate after delivery/ticket updates");
        };

    require_delivery_and_ticket_contract(document,
                                         "publication document",
                                         PublicationDeliveryState::ReadyForDelivery);
    require_delivery_and_ticket_contract(*workspace,
                                         "publication workspace",
                                         PublicationDeliveryState::Delivered);
    require_delivery_and_ticket_contract(*page,
                                         "publication page",
                                         PublicationDeliveryState::Published);
    require_delivery_and_ticket_contract(*artboard,
                                         "publication artboard",
                                         PublicationDeliveryState::Archived);
}

void assert_publication_validate_rejects_invalid_delivery_states() {
    const auto invalid_state = static_cast<PublicationDeliveryState>(99);

    PublicationPageSpec page_spec;
    page_spec.name = "Invalid Delivery Page";
    page_spec.delivery_state = invalid_state;
    PublicationPage page(page_spec);
    const auto page_validation = page.validate();
    require(!page_validation.ok() && page_validation.error().code() == StatusCode::InvalidArgument,
            "publication page validation should reject invalid delivery state values");

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Invalid Delivery Artboard";
    artboard_spec.delivery_state = invalid_state;
    PublicationArtboard artboard(artboard_spec);
    const auto artboard_validation = artboard.validate();
    require(!artboard_validation.ok() &&
                artboard_validation.error().code() == StatusCode::InvalidArgument,
            "publication artboard validation should reject invalid delivery state values");

    PublicationWorkspaceSpec workspace_spec;
    workspace_spec.name = "Invalid Delivery Workspace";
    workspace_spec.delivery_state = invalid_state;
    PublicationWorkspace workspace(workspace_spec);
    const auto workspace_validation = workspace.validate();
    require(!workspace_validation.ok() &&
                workspace_validation.error().code() == StatusCode::InvalidArgument,
            "publication workspace validation should reject invalid delivery state values");

    PublicationDocumentSpec document_spec;
    document_spec.name = "Invalid Delivery Document";
    document_spec.project_id = ProjectId::generate();
    document_spec.delivery_state = invalid_state;
    PublicationDocument document(document_spec);
    const auto document_validation = document.validate();
    require(!document_validation.ok() &&
                document_validation.error().code() == StatusCode::InvalidArgument,
            "publication document validation should reject invalid delivery state values");
}

void assert_document_deserialize_rejects_duplicate_approval_ticket_ids() {
    auto document = make_document();
    const auto ticket_id = StableId::generate();
    require_ok(document.attach_approval_ticket(ticket_id),
               "attaching duplicate-ticket smoke approval id failed");

    const auto json = require_ok(document.serialize_json(),
                                 "serializing duplicate-ticket smoke document failed");
    auto tampered_json = json;
    const auto serialized_ticket_array =
        "\"approval_ticket_ids\":[\"" + ticket_id.to_string() + "\"]";
    replace_fragment_or_fail(tampered_json,
                             serialized_ticket_array,
                             "\"approval_ticket_ids\":[\"" + ticket_id.to_string() + "\",\"" +
                                 ticket_id.to_string() + "\"]",
                             "duplicate-ticket smoke should find the serialized ticket array");

    const auto restored = PublicationDocument::deserialize_json(tampered_json);
    require(!restored.ok(),
            "publication document deserialization should reject duplicate approval ticket ids");
    require(restored.error().code() == StatusCode::AlreadyExists,
            "duplicate approval ticket ids should surface as already_exists");
}

void assert_document_resolves_artboards_linked_to_page() {
    auto document = make_document();

    PublicationPageSpec first_page_spec;
    first_page_spec.name = "First";
    auto first_page = require_ok(document.add_page(first_page_spec),
                                 "adding first linked-page page failed");

    PublicationPageSpec second_page_spec;
    second_page_spec.name = "Second";
    auto second_page = require_ok(document.add_page(second_page_spec),
                                  "adding second linked-page page failed");

    PublicationArtboardSpec first_artboard_spec;
    first_artboard_spec.name = "First Page Artboard";
    first_artboard_spec.linked_page_id = first_page->id().raw();
    auto first_artboard = require_ok(document.add_artboard(first_artboard_spec),
                                     "adding first linked-page artboard failed");

    PublicationArtboardSpec second_artboard_spec;
    second_artboard_spec.name = "Shared First Page Artboard";
    second_artboard_spec.linked_page_id = first_page->id().raw();
    auto second_artboard = require_ok(document.add_artboard(second_artboard_spec),
                                      "adding second linked-page artboard failed");

    PublicationArtboardSpec third_artboard_spec;
    third_artboard_spec.name = "Second Page Artboard";
    third_artboard_spec.linked_page_id = second_page->id().raw();
    auto third_artboard = require_ok(document.add_artboard(third_artboard_spec),
                                     "adding third linked-page artboard failed");

    PublicationArtboardSpec unlinked_artboard_spec;
    unlinked_artboard_spec.name = "Free Artboard";
    auto unlinked_artboard = require_ok(document.add_artboard(unlinked_artboard_spec),
                                        "adding unlinked artboard failed");

    const auto first_page_artboards = require_ok(
        document.linked_artboards(first_page->id()),
        "resolving artboards linked to the first page failed");
    require(first_page_artboards.size() == 2,
            "first page should resolve both artboards linked to it");
    require(first_page_artboards[0] == first_artboard,
            "linked artboards should preserve document artboard order for the first page");
    require(first_page_artboards[1] == second_artboard,
            "linked artboards should include every first-page artboard");

    const auto second_page_artboards = require_ok(
        document.linked_artboards(second_page->id()),
        "resolving artboards linked to the second page failed");
    require(second_page_artboards.size() == 1 && second_page_artboards[0] == third_artboard,
            "second page should resolve only its linked artboard");
    require(unlinked_artboard->linked_page_id().is_nil(),
            "unlinked artboard should remain detached from any page");

    require_ok(document.remove_page(first_page->id()),
               "removing the first page for linked-artboard cleanup failed");
    require(first_artboard->linked_page_id().is_nil(),
            "removing a page should clear linked-page ids from its artboards");
    require(second_artboard->linked_page_id().is_nil(),
            "removing a page should clear all matching linked-page ids");

    const auto missing_page_artboards = document.linked_artboards(first_page->id());
    require(!missing_page_artboards.ok(),
            "linked-artboard queries should fail after the page is removed");
    require(missing_page_artboards.error().code() == StatusCode::NotFound,
            "removed-page linked-artboard queries should report not_found");

    const auto remaining_page_artboards = require_ok(
        document.linked_artboards(second_page->id()),
        "resolving linked artboards for the surviving page failed");
    require(remaining_page_artboards.size() == 1 &&
                remaining_page_artboards[0] == third_artboard,
            "removing another page should not disturb unrelated linked artboards");
}

void assert_document_sequence_queries_and_reordering_preserve_page_and_artboard_order() {
    auto document = make_document();

    auto cover =
        add_named_page(document, "Cover", "adding cover page for sequence-query smoke failed");
    auto opener =
        add_named_page(document, "Opener", "adding opener page for sequence-query smoke failed");
    auto spread =
        add_named_page(document, "Spread", "adding spread page for sequence-query smoke failed");

    require_ok(cover->set_section_index(0),
               "setting cover section for sequence-query smoke failed");
    require_ok(opener->set_section_index(1),
               "setting opener section for sequence-query smoke failed");
    require_ok(spread->set_section_index(1),
               "setting spread section for sequence-query smoke failed");
    require_ok(opener->set_page_number(10),
               "setting opener page number for sequence-query smoke failed");
    require_ok(spread->set_page_number(11),
               "setting spread page number for sequence-query smoke failed");
    opener->set_facing_page(true);
    spread->set_facing_page(true);

    const auto chapter_pages = document.pages_in_section(1);
    require(chapter_pages.size() == 2 && chapter_pages[0] == opener && chapter_pages[1] == spread,
            "pages_in_section should preserve document order within a section");
    require(document.find_page_by_number(10, 1) == opener,
            "find_page_by_number should resolve section-scoped page queries");
    require(document.find_page_by_number(1) == cover,
            "find_page_by_number should resolve global page queries");
    require(document.find_page_by_number(11, 0) == nullptr,
            "find_page_by_number should respect the requested section filter");

    PublicationArtboardSpec opener_artboard_spec;
    opener_artboard_spec.name = "Opener Artboard";
    opener_artboard_spec.linked_page_id = opener->id().raw();
    auto opener_artboard = require_ok(document.add_artboard(opener_artboard_spec),
                                      "adding opener artboard for sequence-query smoke failed");

    PublicationArtboardSpec spread_artboard_spec;
    spread_artboard_spec.name = "Spread Artboard";
    spread_artboard_spec.linked_page_id = spread->id().raw();
    auto spread_artboard = require_ok(document.add_artboard(spread_artboard_spec),
                                      "adding spread artboard for sequence-query smoke failed");

    require_ok(document.move_page(2, 1), "reordering pages for sequence-query smoke failed");
    require_ok(document.move_artboard(0, 1),
               "reordering artboards for sequence-query smoke failed");
    require_ok(document.validate(),
               "document should validate after page and artboard reordering");

    const auto reordered_chapter_pages = document.pages_in_section(1);
    require(reordered_chapter_pages.size() == 2 && reordered_chapter_pages[0] == spread &&
                reordered_chapter_pages[1] == opener,
            "pages_in_section should track reordered pages");
    require(cover->page_number() == 1 && spread->page_number() == 2 && opener->page_number() == 3,
            "moving pages should renumber the document sequence contiguously");
    require(document.find_page_by_number(2, 1) == spread,
            "find_page_by_number should track renumbered section pages after reordering");
    require(document.artboard_at(0) == spread_artboard && spread_artboard->order() == 0,
            "moving artboards should update the leading artboard order");
    require(document.artboard_at(1) == opener_artboard && opener_artboard->order() == 1,
            "moving artboards should update the trailing artboard order");

    require_ok(opener_artboard->set_order(5),
               "tampering artboard order for validation smoke failed");
    const auto invalid_order = document.validate();
    require(!invalid_order.ok() &&
                invalid_order.error().code() == StatusCode::FailedPrecondition,
            "artboard order drift should fail document validation");
}

void assert_document_child_objects_have_exclusive_ownership() {
    auto source_document = make_document();
    auto target_document = make_document();

    PublicationPageSpec page_spec;
    page_spec.name = "Shared Ownership Page";
    auto page = require_ok(source_document.add_page(page_spec),
                           "adding page for ownership smoke failed");

    auto duplicate_page = target_document.insert_page(0, page);
    require(!duplicate_page.ok(),
            "page already attached to one document should be rejected by another document");
    require(duplicate_page.error().code() == StatusCode::FailedPrecondition,
            "cross-document page reuse should fail with failed_precondition");

    require_ok(source_document.remove_page(page->id()),
               "removing source-owned page for ownership smoke failed");
    require(page->document_id().is_nil(),
            "removing a page should clear its owning document id");

    require_ok(target_document.insert_page(0, page),
               "detached page should attach to a new document");
    require(page->document_id() == target_document.id().raw(),
            "reattached page should point at the new owning document");

    auto duplicate_same_document_page =
        target_document.insert_page(target_document.page_count(), page);
    require(!duplicate_same_document_page.ok(),
            "document should reject inserting the same page twice");
    require(duplicate_same_document_page.error().code() == StatusCode::AlreadyExists,
            "same-document page duplication should report already_exists");

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Shared Ownership Artboard";
    auto artboard = require_ok(source_document.add_artboard(artboard_spec),
                               "adding artboard for ownership smoke failed");

    auto duplicate_artboard =
        target_document.insert_artboard(target_document.artboard_count(), artboard);
    require(!duplicate_artboard.ok(),
            "artboard already attached to one document should be rejected by another document");
    require(duplicate_artboard.error().code() == StatusCode::FailedPrecondition,
            "cross-document artboard reuse should fail with failed_precondition");

    require_ok(source_document.remove_artboard(artboard->id()),
               "removing source-owned artboard for ownership smoke failed");
    require(artboard->document_id().is_nil(),
            "removing an artboard should clear its owning document id");

    require_ok(target_document.insert_artboard(target_document.artboard_count(), artboard),
               "detached artboard should attach to a new document");
    require(artboard->document_id() == target_document.id().raw(),
            "reattached artboard should point at the new owning document");

    auto shared_workspace = std::make_shared<PublicationWorkspace>();
    require_ok(source_document.set_workspace(shared_workspace),
               "assigning a shared workspace to the source document failed");

    auto duplicate_workspace = target_document.set_workspace(shared_workspace);
    require(!duplicate_workspace.ok(),
            "workspace already attached to one document should be rejected by another document");
    require(duplicate_workspace.error().code() == StatusCode::FailedPrecondition,
            "cross-document workspace reuse should fail with failed_precondition");

    auto replacement_workspace = std::make_shared<PublicationWorkspace>();
    require_ok(source_document.set_workspace(replacement_workspace),
               "replacing the source document workspace failed");
    require(shared_workspace->document_id().is_nil(),
            "replaced workspace should clear its owning document id");

    require_ok(target_document.set_workspace(shared_workspace),
               "detached workspace should attach to a new document");
    require(shared_workspace->document_id() == target_document.id().raw(),
            "reattached workspace should point at the new owning document");
}

void assert_template_governance_separates_formal_and_template_documents() {
    auto template_document = make_template_document();
    require_ok(template_document->validate(), "template document should validate");

    auto formal_document = make_document();
    require_ok(formal_document.bind_template(template_document),
               "formal document should bind a template document");
    require_ok(formal_document.validate(),
               "formal document should validate after binding a template");

    formal_document.set_role(PublicationDocumentRole::Template);
    const auto invalid_role = formal_document.validate();
    require(!invalid_role.ok(),
            "template-bound document should fail validation after changing to template role");

    PublicationDocumentSpec nested_template_spec;
    nested_template_spec.name = "Nested Template";
    nested_template_spec.role = PublicationDocumentRole::Template;
    nested_template_spec.project_id = ProjectId::generate();

    auto nested_template = std::make_shared<PublicationDocument>(nested_template_spec);
    const auto invalid_binding = nested_template->bind_template(template_document);
    require(!invalid_binding.ok(),
            "template-role document should not be allowed to bind another template document");

    const auto self_binding = template_document->bind_template(template_document);
    require(!self_binding.ok(),
            "document should not be allowed to bind itself as a template");
}

void assert_template_governance_can_disallow_local_surfaces() {
    auto template_document = make_template_document_with_artboard();

    PublicationTemplateGovernance governance;
    governance.allow_local_pages = false;
    governance.allow_local_artboards = false;

    auto formal_document = make_document();
    require_ok(formal_document.bind_template(template_document, governance),
               "formal document should bind a template that disallows local surfaces");

    auto local_page = formal_document.add_page();
    require(!local_page.ok(),
            "template governance should reject adding local pages when they are disabled");

    auto local_artboard = formal_document.add_artboard();
    require(!local_artboard.ok(),
            "template governance should reject adding local artboards when they are disabled");

    auto managed_page = formal_document.page_at(0);
    require(managed_page != nullptr && managed_page->template_managed(),
            "bound template page should remain template managed");
    managed_page->clear_template_binding();
    require(!formal_document.validate().ok(),
            "template-bound document should fail validation when local pages are disallowed");

    require_ok(formal_document.refresh_template_binding(template_document),
               "refreshing template-governed document failed");

    auto managed_artboard = formal_document.artboard_at(0);
    require(managed_artboard != nullptr && managed_artboard->template_managed(),
            "bound template artboard should remain template managed");
    managed_artboard->clear_template_binding();
    require(!formal_document.validate().ok(),
            "template-bound document should fail validation when local artboards are disallowed");
}

void assert_template_governance_enforces_surface_locks() {
    auto template_document = make_template_document_with_artboard();
    auto template_page = template_document->page_at(0);
    auto template_artboard = template_document->artboard_at(0);
    require(template_page != nullptr, "template lock smoke requires a template page");
    require(template_artboard != nullptr, "template lock smoke requires a template artboard");

    require_ok(template_page->set_trim_box({10.0f, 20.0f, 200.0f, 300.0f}),
               "setting template page trim box for lock smoke failed");
    require_ok(template_page->set_bleed({3.0f, 4.0f, 5.0f, 6.0f}),
               "setting template page bleed for lock smoke failed");
    require_ok(template_page->set_safe_area({7.0f, 8.0f, 9.0f, 10.0f}),
               "setting template page safe area for lock smoke failed");
    require_ok(template_artboard->set_frame({40.0f, 50.0f, 160.0f, 180.0f}),
               "setting template artboard frame for lock smoke failed");
    require_ok(template_artboard->set_bleed({1.0f, 2.0f, 3.0f, 4.0f}),
               "setting template artboard bleed for lock smoke failed");
    require_ok(template_artboard->set_safe_area({5.0f, 6.0f, 7.0f, 8.0f}),
               "setting template artboard safe area for lock smoke failed");

    auto formal_document = make_document();
    require_ok(formal_document.bind_template(template_document),
               "binding template for lock smoke failed");

    auto managed_page = formal_document.page_at(0);
    auto managed_artboard = formal_document.artboard_at(0);
    require(managed_page != nullptr && managed_page->template_managed(),
            "bound lock-smoke page should be template managed");
    require(managed_artboard != nullptr && managed_artboard->template_managed(),
            "bound lock-smoke artboard should be template managed");
    require(managed_page->geometry_locked() && managed_page->bleed_locked() &&
                managed_page->safe_area_locked() && managed_page->name_locked(),
            "bound template page should expose all default governance locks");
    require(managed_artboard->geometry_locked() && managed_artboard->bleed_locked() &&
                managed_artboard->safe_area_locked() && managed_artboard->name_locked(),
            "bound template artboard should expose all default governance locks");

    auto locked_page_name = managed_page->set_name("Edited Page");
    require(!locked_page_name.ok(),
            "template-managed page name edits should be rejected");
    require(locked_page_name.error().code() == StatusCode::FailedPrecondition,
            "template-managed page name edits should report failed_precondition");

    auto locked_page_trim = managed_page->set_trim_box({0.0f, 0.0f, 120.0f, 180.0f});
    require(!locked_page_trim.ok(),
            "template-managed page trim edits should be rejected");
    require(locked_page_trim.error().code() == StatusCode::FailedPrecondition,
            "template-managed page trim edits should report failed_precondition");

    auto locked_page_bleed = managed_page->set_bleed(geo::LayoutInsets::uniform(12.0f));
    require(!locked_page_bleed.ok(),
            "template-managed page bleed edits should be rejected");
    require(locked_page_bleed.error().code() == StatusCode::FailedPrecondition,
            "template-managed page bleed edits should report failed_precondition");

    auto locked_page_safe_area = managed_page->set_safe_area(geo::LayoutInsets::uniform(14.0f));
    require(!locked_page_safe_area.ok(),
            "template-managed page safe-area edits should be rejected");
    require(locked_page_safe_area.error().code() == StatusCode::FailedPrecondition,
            "template-managed page safe-area edits should report failed_precondition");

    auto locked_artboard_name = managed_artboard->set_name("Edited Artboard");
    require(!locked_artboard_name.ok(),
            "template-managed artboard name edits should be rejected");
    require(locked_artboard_name.error().code() == StatusCode::FailedPrecondition,
            "template-managed artboard name edits should report failed_precondition");

    auto locked_artboard_frame = managed_artboard->set_frame({0.0f, 0.0f, 90.0f, 100.0f});
    require(!locked_artboard_frame.ok(),
            "template-managed artboard frame edits should be rejected");
    require(locked_artboard_frame.error().code() == StatusCode::FailedPrecondition,
            "template-managed artboard frame edits should report failed_precondition");

    auto locked_artboard_bleed = managed_artboard->set_bleed(geo::LayoutInsets::uniform(11.0f));
    require(!locked_artboard_bleed.ok(),
            "template-managed artboard bleed edits should be rejected");
    require(locked_artboard_bleed.error().code() == StatusCode::FailedPrecondition,
            "template-managed artboard bleed edits should report failed_precondition");

    auto locked_artboard_safe_area =
        managed_artboard->set_safe_area(geo::LayoutInsets::uniform(13.0f));
    require(!locked_artboard_safe_area.ok(),
            "template-managed artboard safe-area edits should be rejected");
    require(locked_artboard_safe_area.error().code() == StatusCode::FailedPrecondition,
            "template-managed artboard safe-area edits should report failed_precondition");

    require(managed_page->name() == template_page->name(),
            "locked template page name should remain unchanged");
    require_rect_close(managed_page->trim_box(),
                       template_page->trim_box(),
                       0.001f,
                       "locked template page trim box should remain unchanged");
    require_insets_close(managed_page->bleed(),
                         template_page->bleed(),
                         0.001f,
                         "locked template page bleed should remain unchanged");
    require_insets_close(managed_page->safe_area(),
                         template_page->safe_area(),
                         0.001f,
                         "locked template page safe area should remain unchanged");
    require(managed_artboard->name() == template_artboard->name(),
            "locked template artboard name should remain unchanged");
    require_rect_close(managed_artboard->frame(),
                       template_artboard->frame(),
                       0.001f,
                       "locked template artboard frame should remain unchanged");
    require_insets_close(managed_artboard->bleed(),
                         template_artboard->bleed(),
                         0.001f,
                         "locked template artboard bleed should remain unchanged");
    require_insets_close(managed_artboard->safe_area(),
                         template_artboard->safe_area(),
                         0.001f,
                         "locked template artboard safe area should remain unchanged");

    managed_page->clear_template_binding();
    managed_artboard->clear_template_binding();
    require_ok(managed_page->set_name("Edited Page"),
               "clearing template binding should unlock page name edits");
    require_ok(managed_page->set_trim_box({0.0f, 0.0f, 120.0f, 180.0f}),
               "clearing template binding should unlock page trim edits");
    require_ok(managed_page->set_bleed(geo::LayoutInsets::uniform(12.0f)),
               "clearing template binding should unlock page bleed edits");
    require_ok(managed_page->set_safe_area(geo::LayoutInsets::uniform(14.0f)),
               "clearing template binding should unlock page safe-area edits");
    require_ok(managed_artboard->set_name("Edited Artboard"),
               "clearing template binding should unlock artboard name edits");
    require_ok(managed_artboard->set_frame({0.0f, 0.0f, 90.0f, 100.0f}),
               "clearing template binding should unlock artboard frame edits");
    require_ok(managed_artboard->set_bleed(geo::LayoutInsets::uniform(11.0f)),
               "clearing template binding should unlock artboard bleed edits");
    require_ok(managed_artboard->set_safe_area(geo::LayoutInsets::uniform(13.0f)),
               "clearing template binding should unlock artboard safe-area edits");
    require_ok(formal_document.validate(),
               "clearing template bindings should keep the document valid when local surfaces remain allowed");
}

void assert_template_governance_round_trips_through_json_and_project_database() {
    auto template_document = make_template_document_with_artboard();

    PublicationTemplateGovernance governance;
    governance.allow_local_pages = false;
    governance.allow_local_artboards = false;

    auto formal_document = make_document();
    require_ok(formal_document.bind_template(template_document, governance),
               "binding round-trip template-governed document failed");

    const auto json = require_ok(formal_document.serialize_json(),
                                 "serializing template-governed document failed");
    auto restored = require_ok(PublicationDocument::deserialize_json(json),
                               "deserializing template-governed document failed");

    auto local_page_insert =
        restored->insert_page(restored->page_count(), std::make_shared<PublicationPage>());
    require(!local_page_insert.ok(),
            "restored template-governed document should reject local page insertion");

    auto local_artboard_insert = restored->insert_artboard(
        restored->artboard_count(), std::make_shared<PublicationArtboard>());
    require(!local_artboard_insert.ok(),
            "restored template-governed document should reject local artboard insertion");

    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);
    require_ok(database.connect_document(template_document),
               "connecting template-governed source template document failed");
    require_ok(database.connect_document(restored),
               "connecting restored template-governed document failed");
    require(database.find_document(restored->id()) == restored,
            "publication database should return the restored template-governed document");

    const auto project_documents =
        require_ok(database.documents_for_project(restored->project_id()),
                   "querying restored template-governed document by project failed");
    require(project_documents.size() == 1 && project_documents.front() == restored->id(),
            "publication database should index the restored template-governed document");

    auto managed_page = restored->page_at(0);
    auto managed_artboard = restored->artboard_at(0);
    auto managed_workspace = restored->workspace();
    require(managed_page != nullptr && managed_page->template_managed(),
            "restored template-governed page should remain template managed");
    require(managed_artboard != nullptr && managed_artboard->template_managed(),
            "restored template-governed artboard should remain template managed");
    require(managed_workspace != nullptr && managed_workspace->template_managed(),
            "restored template-governed workspace should remain template managed");

    const auto template_document_bindings =
        database.objects_for_template_source(template_document->id().raw());
    require(template_document_bindings.size() == 1 &&
                template_document_bindings.front() == restored->id().raw(),
            "publication database should index the formal document under its template source");
    const auto template_dependent_documents = database.template_dependents(template_document->id());
    require(template_dependent_documents.size() == 1 &&
                template_dependent_documents.front() == restored->id(),
            "publication database should expose template-bound formal documents directly");
    const auto template_source_documents =
        database.documents_for_template_source(template_document->id().raw());
    require(template_source_documents.size() == 1 &&
                template_source_documents.front() == restored->id(),
            "publication database should expose template-source document bindings directly");

    const auto template_workspace_bindings =
        database.objects_for_template_source(managed_workspace->template_source_id());
    require(template_workspace_bindings.size() == 1 &&
                template_workspace_bindings.front() == managed_workspace->id().raw(),
            "publication database should index template-managed workspaces by their template source");

    const auto template_page_bindings =
        database.objects_for_template_source(managed_page->template_source_id());
    require(template_page_bindings.size() == 1 &&
                template_page_bindings.front() == managed_page->id().raw(),
            "publication database should index template-managed pages by their template source");

    const auto template_artboard_bindings =
        database.objects_for_template_source(managed_artboard->template_source_id());
    require(template_artboard_bindings.size() == 1 &&
                template_artboard_bindings.front() == managed_artboard->id().raw(),
            "publication database should index template-managed artboards by their template source");

    const auto relationship_indexes = database.relationship_indexes();
    require_binding_contains_id(relationship_indexes.template_bindings,
                                template_document->id().raw(),
                                restored->id().raw(),
                                "template relationship index should include the formal document");
    require_binding_contains_id(relationship_indexes.template_bindings,
                                managed_workspace->template_source_id(),
                                managed_workspace->id().raw(),
                                "template relationship index should include the managed workspace");
    require_binding_contains_id(relationship_indexes.template_bindings,
                                managed_page->template_source_id(),
                                managed_page->id().raw(),
                                "template relationship index should include the managed page");
    require_binding_contains_id(relationship_indexes.template_bindings,
                                managed_artboard->template_source_id(),
                                managed_artboard->id().raw(),
                                "template relationship index should include the managed artboard");

    require(require_string_metadata(metadata_store,
                                    restored->id().raw(),
                                    "publication.template_source_id",
                                    "querying restored document template metadata failed") ==
                template_document->id().to_string(),
            "document metadata should persist the bound template document id");
    require(require_string_metadata(metadata_store,
                                    managed_workspace->id().raw(),
                                    "publication.template_source_id",
                                    "querying managed workspace template metadata failed") ==
                managed_workspace->template_source_id().to_string(),
            "workspace metadata should persist the template workspace source id");
    require(require_string_metadata(metadata_store,
                                    managed_page->id().raw(),
                                    "publication.template_source_id",
                                    "querying managed page template metadata failed") ==
                managed_page->template_source_id().to_string(),
            "page metadata should persist the template page source id");
    require(require_string_metadata(metadata_store,
                                    managed_artboard->id().raw(),
                                    "publication.template_source_id",
                                    "querying managed artboard template metadata failed") ==
                managed_artboard->template_source_id().to_string(),
            "artboard metadata should persist the template artboard source id");

    require_ok(database.disconnect_document(restored->id()),
               "disconnecting restored template-governed document failed");
    require(database.template_dependents(template_document->id()).empty(),
            "publication database should drop disconnected formal documents from template dependents");
    require_ok(database.disconnect_document(template_document->id()),
               "disconnecting template-governed source template document failed");

    managed_page->clear_template_binding();
    require(!restored->validate().ok(),
            "restored template-governed document should still enforce local page governance");
}

void assert_project_database_rejects_connected_template_source_kind_mismatches() {
    auto template_document = make_template_document_with_artboard();

    PublicationTemplateGovernance governance;
    governance.allow_local_pages = false;
    governance.allow_local_artboards = false;

    auto formal_document = make_document();
    require_ok(formal_document.bind_template(template_document, governance),
               "binding template-governed document for mismatch validation failed");

    const auto json = require_ok(formal_document.serialize_json(),
                                 "serializing template-governed mismatch validation document failed");
    auto managed_page = formal_document.page_at(0);
    auto managed_artboard = formal_document.artboard_at(0);
    auto managed_workspace = formal_document.workspace();
    require(managed_page != nullptr && managed_page->template_managed(),
            "mismatch validation smoke requires a template-managed page");
    require(managed_artboard != nullptr && managed_artboard->template_managed(),
            "mismatch validation smoke requires a template-managed artboard");
    require(managed_workspace != nullptr && managed_workspace->template_managed(),
            "mismatch validation smoke requires a template-managed workspace");

    auto expect_connect_failure_for_tampered_source =
        [&](const std::string& source_fragment,
            const std::string& replacement_fragment,
            const std::string& message) {
            auto tampered_json = json;
            const auto fragment_pos = tampered_json.find(source_fragment);
            require(fragment_pos != std::string::npos,
                    message + ": serialized template source fragment should exist");
            tampered_json.replace(fragment_pos, source_fragment.size(), replacement_fragment);

            auto tampered_document = PublicationDocument::deserialize_json(tampered_json);
            if (!tampered_document.ok()) {
                return;
            }

            InMemoryMetadataStore metadata_store;
            PublicationProjectDatabase database(metadata_store);
            require_ok(database.connect_document(template_document),
                       message + ": connecting source template document failed");
            const auto connect_tampered = database.connect_document(tampered_document.value());
            require(!connect_tampered.ok(),
                    message + ": database should reject a mismatched template source kind");
        };

    const std::string workspace_source_fragment =
        "\"template_source_id\":\"" + managed_workspace->template_source_id().to_string() + "\"";
    const std::string wrong_workspace_source_fragment =
        "\"template_source_id\":\"" + managed_page->template_source_id().to_string() + "\"";
    expect_connect_failure_for_tampered_source(
        workspace_source_fragment,
        wrong_workspace_source_fragment,
        "workspace template source validation");

    const std::string page_source_fragment =
        "\"template_source_id\":\"" + managed_page->template_source_id().to_string() + "\"";
    const std::string wrong_page_source_fragment =
        "\"template_source_id\":\"" + managed_workspace->template_source_id().to_string() + "\"";
    expect_connect_failure_for_tampered_source(page_source_fragment,
                                               wrong_page_source_fragment,
                                               "page template source validation");

    const std::string artboard_source_fragment =
        "\"template_source_id\":\"" + managed_artboard->template_source_id().to_string() + "\"";
    const std::string wrong_artboard_source_fragment =
        "\"template_source_id\":\"" + managed_page->template_source_id().to_string() + "\"";
    expect_connect_failure_for_tampered_source(artboard_source_fragment,
                                               wrong_artboard_source_fragment,
                                               "artboard template source validation");
}

void assert_template_governance_rejects_duplicate_template_source_bindings() {
    auto template_document = make_template_document_with_artboard();

    PublicationPageSpec second_page_spec;
    second_page_spec.name = "Template Duplicate Source Page";
    second_page_spec.trim_box = {0.0f, 0.0f, 160.0f, 220.0f};
    auto second_template_page =
        require_ok(template_document->add_page(second_page_spec),
                   "adding second template page for duplicate source validation failed");

    PublicationArtboardSpec second_artboard_spec;
    second_artboard_spec.name = "Template Duplicate Source Artboard";
    second_artboard_spec.linked_page_id = second_template_page->id().raw();
    require_ok(template_document->add_artboard(second_artboard_spec),
               "adding second template artboard for duplicate source validation failed");

    auto formal_document = make_document();
    require_ok(formal_document.bind_template(template_document, {}),
               "binding template-governed document for duplicate source validation failed");

    auto first_managed_page = formal_document.page_at(0);
    auto second_managed_page = formal_document.page_at(1);
    auto first_managed_artboard = formal_document.artboard_at(0);
    auto second_managed_artboard = formal_document.artboard_at(1);
    require(first_managed_page != nullptr && second_managed_page != nullptr,
            "duplicate source validation smoke requires two managed pages");
    require(first_managed_artboard != nullptr && second_managed_artboard != nullptr,
            "duplicate source validation smoke requires two managed artboards");

    const auto json = require_ok(formal_document.serialize_json(),
                                 "serializing duplicate source validation document failed");

    auto expect_validate_failure_for_duplicate_source =
        [&](const std::string& source_fragment,
            const std::string& replacement_fragment,
            const std::string& message) {
            auto tampered_json = json;
            const auto fragment_pos = tampered_json.find(source_fragment);
            require(fragment_pos != std::string::npos,
                    message + ": serialized template source fragment should exist");
            tampered_json.replace(fragment_pos, source_fragment.size(), replacement_fragment);

            auto tampered_document = PublicationDocument::deserialize_json(tampered_json);
            if (!tampered_document.ok()) {
                require(tampered_document.error().code() == StatusCode::AlreadyExists,
                        message + ": duplicate template source bindings should fail with already_exists");
                return;
            }

            const auto validation = tampered_document.value()->validate();
            require(!validation.ok(),
                    message + ": validation should reject duplicate template source bindings");
            require(validation.error().code() == StatusCode::AlreadyExists,
                    message + ": duplicate template source bindings should fail with already_exists");
        };

    expect_validate_failure_for_duplicate_source(
        "\"template_source_id\":\"" + second_managed_page->template_source_id().to_string() + "\"",
        "\"template_source_id\":\"" + first_managed_page->template_source_id().to_string() + "\"",
        "page duplicate template source validation");

    expect_validate_failure_for_duplicate_source(
        "\"template_source_id\":\"" + second_managed_artboard->template_source_id().to_string() +
            "\"",
        "\"template_source_id\":\"" + first_managed_artboard->template_source_id().to_string() +
            "\"",
        "artboard duplicate template source validation");
}

void assert_project_database_rejects_connected_template_role_drift_on_sync() {
    auto template_document = make_template_document_with_artboard();

    PublicationDocumentSpec formal_spec;
    formal_spec.name = "Formal Document";
    formal_spec.project_id = ProjectId::generate();
    auto formal_document = std::make_shared<PublicationDocument>(formal_spec);
    require_ok(formal_document->bind_template(template_document, {}),
               "binding template-governed document for template role drift failed");

    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);
    require_ok(database.connect_document(template_document),
               "connecting source template document for template role drift failed");
    require_ok(database.connect_document(formal_document),
               "connecting dependent formal document for template role drift failed");
    require_ok(database.validate(),
               "database should begin valid before template role drift");

    template_document->set_role(PublicationDocumentRole::Formal);
    const auto sync_result = database.sync_document(template_document);
    require(!sync_result.ok(),
            "database sync should reject connected template sources that drift away from template role");
    require(sync_result.error().code() == StatusCode::FailedPrecondition,
            "template role drift should fail with failed_precondition");
    require(!database.validate().ok(),
            "database validation should report connected template role drift until the source is restored");

    template_document->set_role(PublicationDocumentRole::Template);
    require_ok(database.sync_document(template_document),
               "restoring the template role should let the connected template source resync");
    require_ok(database.validate(),
               "database should validate again after restoring the connected template role");
}

void assert_template_workspace_measurement_semantics_copy_refresh_and_round_trip() {
    auto template_document = make_template_document();
    auto template_page = template_document->page_at(0);
    require(template_page != nullptr, "template workspace semantics smoke requires a template page");
    require_ok(template_page->set_trim_box({10.0f, 20.0f, 100.0f, 60.0f}),
               "setting template page trim box failed");

    geo::LayoutRuleGridSpec initial_template_grid;
    initial_template_grid.unit = geo::LayoutUnit::Millimeter;
    initial_template_grid.spacing_x = 20.0f;
    initial_template_grid.spacing_y = 15.0f;
    initial_template_grid.offset_x = 5.0f;
    initial_template_grid.include_outer_edges = true;

    geo::LayoutGuide initial_vertical_guide;
    initial_vertical_guide.orientation = geo::LayoutGuideOrientation::Vertical;
    initial_vertical_guide.unit = geo::LayoutUnit::Millimeter;
    initial_vertical_guide.position = 12.0f;

    geo::LayoutGuide initial_horizontal_guide;
    initial_horizontal_guide.orientation = geo::LayoutGuideOrientation::Horizontal;
    initial_horizontal_guide.unit = geo::LayoutUnit::Millimeter;
    initial_horizontal_guide.position = 18.0f;

    const std::vector<geo::LayoutRuleGridSpec> initial_template_rule_grids{initial_template_grid};
    const std::vector<geo::LayoutGuide> initial_template_guides{
        initial_vertical_guide,
        initial_horizontal_guide,
    };

    require_ok(template_document->workspace()->set_rule_grids(initial_template_rule_grids),
               "setting initial template workspace rule grids failed");
    require_ok(template_document->workspace()->set_guides(initial_template_guides),
               "setting initial template workspace guides failed");

    auto formal_document = make_document();

    geo::LayoutRuleGridSpec local_grid;
    local_grid.unit = geo::LayoutUnit::Millimeter;
    local_grid.spacing_x = 7.0f;
    local_grid.spacing_y = 9.0f;

    geo::LayoutGuide local_guide;
    local_guide.orientation = geo::LayoutGuideOrientation::Vertical;
    local_guide.unit = geo::LayoutUnit::Millimeter;
    local_guide.position = 4.0f;

    const std::vector<geo::LayoutRuleGridSpec> local_rule_grids{local_grid};
    const std::vector<geo::LayoutGuide> local_guides{local_guide};

    require_ok(formal_document.workspace()->set_rule_grids(local_rule_grids),
               "setting local formal workspace rule grids failed");
    require_ok(formal_document.workspace()->set_guides(local_guides),
               "setting local formal workspace guides failed");

    PublicationTemplateGovernance governance;
    governance.import_workspace_rule_grids_and_guides = true;

    require_ok(formal_document.bind_template(template_document, governance),
               "binding template workspace semantics failed");
    require_rule_grids_match(formal_document.workspace()->rule_grids(),
                             initial_template_rule_grids,
                             "binding should copy template workspace rule grids");
    require_guides_match(formal_document.workspace()->guides(),
                         initial_template_guides,
                         "binding should copy template workspace guides");
    require(formal_document.workspace()->template_managed(),
            "binding should mark the workspace as template-managed when workspace guides are imported");
    require(formal_document.workspace()->template_source_id() ==
                template_document->workspace()->id().raw(),
            "binding should record the template workspace source id");

    geo::LayoutRuleGridSpec refreshed_template_grid;
    refreshed_template_grid.unit = geo::LayoutUnit::Millimeter;
    refreshed_template_grid.spacing_x = 25.0f;
    refreshed_template_grid.spacing_y = 30.0f;
    refreshed_template_grid.offset_y = 5.0f;
    refreshed_template_grid.major_every_x = 2;
    refreshed_template_grid.include_outer_edges = true;

    geo::LayoutGuide refreshed_vertical_guide;
    refreshed_vertical_guide.orientation = geo::LayoutGuideOrientation::Vertical;
    refreshed_vertical_guide.unit = geo::LayoutUnit::Millimeter;
    refreshed_vertical_guide.position = 8.0f;

    geo::LayoutGuide refreshed_horizontal_guide;
    refreshed_horizontal_guide.orientation = geo::LayoutGuideOrientation::Horizontal;
    refreshed_horizontal_guide.unit = geo::LayoutUnit::Millimeter;
    refreshed_horizontal_guide.position = 22.0f;

    const std::vector<geo::LayoutRuleGridSpec> refreshed_template_rule_grids{
        refreshed_template_grid};
    const std::vector<geo::LayoutGuide> refreshed_template_guides{
        refreshed_vertical_guide,
        refreshed_horizontal_guide,
    };

    require_ok(template_document->workspace()->set_rule_grids(refreshed_template_rule_grids),
               "setting refreshed template workspace rule grids failed");
    require_ok(template_document->workspace()->set_guides(refreshed_template_guides),
               "setting refreshed template workspace guides failed");

    require_ok(formal_document.workspace()->set_rule_grids(local_rule_grids),
               "resetting local formal workspace rule grids before refresh failed");
    require_ok(formal_document.workspace()->set_guides(local_guides),
               "resetting local formal workspace guides before refresh failed");

    require_ok(formal_document.refresh_template_binding(template_document),
               "refreshing template workspace semantics failed");
    require_rule_grids_match(formal_document.workspace()->rule_grids(),
                             refreshed_template_rule_grids,
                             "refresh should restore template workspace rule grids");
    require_guides_match(formal_document.workspace()->guides(),
                         refreshed_template_guides,
                         "refresh should restore template workspace guides");
    require(formal_document.workspace()->template_managed(),
            "refresh should preserve the template-managed workspace binding");
    require(formal_document.workspace()->template_source_id() ==
                template_document->workspace()->id().raw(),
            "refresh should preserve the template workspace source id");

    auto bound_page = formal_document.page_at(0);
    require(bound_page != nullptr && bound_page->template_managed(),
            "template workspace semantics smoke should preserve a template-managed page");
    const auto bound_surface = PublicationSurfaceRef::from_page(bound_page->id());
    const auto expected_grid_lines = require_ok(
        formal_document.workspace_rule_grid_lines(bound_surface),
        "building refreshed formal workspace rule grid lines failed");
    const auto expected_guide_lines = require_ok(
        formal_document.workspace_guide_lines(bound_surface),
        "building refreshed formal workspace guide lines failed");

    const auto json = require_ok(formal_document.serialize_json(),
                                 "serializing template workspace semantics document failed");
    auto invalid_workspace_binding_json = json;
    const std::string template_workspace_source_fragment =
        "\"template_source_id\":\"" + template_document->workspace()->id().raw().to_string() + "\"";
    const auto invalid_binding_pos =
        invalid_workspace_binding_json.find(template_workspace_source_fragment);
    require(invalid_binding_pos != std::string::npos,
            "workspace binding smoke should locate the serialized template workspace source id");
    invalid_workspace_binding_json.replace(invalid_binding_pos,
                                           template_workspace_source_fragment.size(),
                                           "\"template_source_id\":\"\"");
    const auto invalid_workspace_binding_document =
        PublicationDocument::deserialize_json(invalid_workspace_binding_json);
    require(!invalid_workspace_binding_document.ok(),
            "deserializing malformed workspace binding document should fail");

    auto restored = require_ok(PublicationDocument::deserialize_json(json),
                               "deserializing template workspace semantics document failed");

    require(restored->template_governance().import_workspace_rule_grids_and_guides,
            "restored template governance should preserve workspace measurement import");
    require_rule_grids_match(restored->workspace()->rule_grids(),
                             refreshed_template_rule_grids,
                             "restored document should preserve copied workspace rule grids");
    require_guides_match(restored->workspace()->guides(),
                         refreshed_template_guides,
                         "restored document should preserve copied workspace guides");
    require(restored->workspace()->template_managed(),
            "restored document should preserve the template-managed workspace binding");
    require(restored->workspace()->template_source_id() ==
                template_document->workspace()->id().raw(),
            "restored document should preserve the template workspace source id");
    require_ok(restored->validate(),
               "restored document should validate with a template-managed workspace binding");

    auto restored_page = restored->page_at(0);
    require(restored_page != nullptr && restored_page->template_managed(),
            "restored document should preserve the template-managed page");
    const auto restored_surface = PublicationSurfaceRef::from_page(restored_page->id());
    const auto restored_grid_lines = require_ok(
        restored->workspace_rule_grid_lines(restored_surface),
        "building restored workspace rule grid lines failed");
    const auto restored_guide_lines = require_ok(
        restored->workspace_guide_lines(restored_surface),
        "building restored workspace guide lines failed");
    require_rule_grid_lines_match(restored_grid_lines,
                                  expected_grid_lines,
                                  "restored document should resolve the same workspace rule grid lines");
    require_guide_lines_match(restored_guide_lines,
                              expected_guide_lines,
                              "restored document should resolve the same workspace guide lines");

    auto opt_out_document = make_document();
    require_ok(opt_out_document.workspace()->set_rule_grids(local_rule_grids),
               "setting opt-out formal workspace rule grids failed");
    require_ok(opt_out_document.workspace()->set_guides(local_guides),
               "setting opt-out formal workspace guides failed");

    PublicationTemplateGovernance opt_out_governance;
    opt_out_governance.import_workspace_rule_grids_and_guides = false;
    opt_out_governance.import_workspace_baseline_grid = false;

    require_ok(opt_out_document.bind_template(template_document, opt_out_governance),
               "binding opt-out template workspace semantics failed");
    require_rule_grids_match(opt_out_document.workspace()->rule_grids(),
                             local_rule_grids,
                             "opt-out binding should preserve local workspace rule grids");
    require_guides_match(opt_out_document.workspace()->guides(),
                         local_guides,
                         "opt-out binding should preserve local workspace guides");

    const auto opt_out_json = require_ok(
        opt_out_document.serialize_json(),
        "serializing opt-out template workspace semantics document failed");
    auto restored_opt_out = require_ok(
        PublicationDocument::deserialize_json(opt_out_json),
        "deserializing opt-out template workspace semantics document failed");
    require(!restored_opt_out->template_governance().import_workspace_rule_grids_and_guides,
            "restored opt-out governance should preserve disabled workspace measurement import");
    require_rule_grids_match(restored_opt_out->workspace()->rule_grids(),
                             local_rule_grids,
                             "restored opt-out document should preserve local workspace rule grids");
    require_guides_match(restored_opt_out->workspace()->guides(),
                         local_guides,
                         "restored opt-out document should preserve local workspace guides");
    require(!restored_opt_out->workspace()->template_managed(),
            "opt-out workspace imports should keep the workspace locally managed");
    require(restored_opt_out->workspace()->template_source_id().is_nil(),
            "opt-out workspace imports should not record a template workspace source id");

    restored->clear_template_binding();
    require(!restored->workspace()->template_managed(),
            "clearing template bindings should clear the workspace binding");
    require(restored->workspace()->template_source_id().is_nil(),
            "clearing template bindings should remove the workspace template source id");
}

void assert_template_workspace_replacement_preserves_governed_state_and_database_binding() {
    auto template_document = make_template_document();

    geo::LayoutRuleGridSpec template_grid;
    template_grid.enabled = true;
    template_grid.unit = geo::LayoutUnit::Millimeter;
    template_grid.spacing_x = 14.0f;
    template_grid.spacing_y = 18.0f;
    template_grid.offset_x = 2.0f;
    template_grid.offset_y = 3.0f;
    template_grid.major_every_y = 2;

    geo::LayoutGuide template_guide;
    template_guide.orientation = geo::LayoutGuideOrientation::Horizontal;
    template_guide.unit = geo::LayoutUnit::Millimeter;
    template_guide.position = 11.0f;

    PublicationBaselineGridSpec template_baseline_grid;
    template_baseline_grid.enabled = true;
    template_baseline_grid.unit = geo::LayoutUnit::Point;
    template_baseline_grid.spacing = 13.0f;
    template_baseline_grid.offset = 4.0f;
    template_baseline_grid.major_every = 2;

    const std::vector<geo::LayoutRuleGridSpec> template_rule_grids{template_grid};
    const std::vector<geo::LayoutGuide> template_guides{template_guide};
    require_ok(template_document->workspace()->set_rule_grids(template_rule_grids),
               "setting template replacement smoke rule grids failed");
    require_ok(template_document->workspace()->set_guides(template_guides),
               "setting template replacement smoke guides failed");
    require_ok(template_document->workspace()->set_baseline_grid(template_baseline_grid),
               "setting template replacement smoke baseline grid failed");

    PublicationDocumentSpec formal_spec;
    formal_spec.name = "Replacement Bound Document";
    formal_spec.project_id = ProjectId::generate();
    auto formal_document = std::make_shared<PublicationDocument>(formal_spec);

    PublicationTemplateGovernance governance;
    governance.import_workspace_rule_grids_and_guides = true;
    governance.import_workspace_baseline_grid = true;
    require_ok(formal_document->bind_template(template_document, governance),
               "binding template before workspace replacement smoke failed");

    auto bound_page = formal_document->page_at(0);
    require(bound_page != nullptr,
            "workspace replacement smoke requires a template-managed formal page");
    const auto bound_surface = PublicationSurfaceRef::from_page(bound_page->id());

    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);
    require_ok(database.connect_document(template_document),
               "connecting template document for workspace replacement smoke failed");
    require_ok(database.connect_document(formal_document),
               "connecting formal document for workspace replacement smoke failed");

    const auto original_workspace_id = formal_document->workspace()->id().raw();

    auto replacement_workspace = std::make_shared<PublicationWorkspace>();
    require_ok(replacement_workspace->set_zoom(2.25f),
               "setting replacement workspace zoom failed");
    replacement_workspace->set_show_guides(false);
    replacement_workspace->set_canvas_origin({32.0f, 48.0f});
    require_ok(replacement_workspace->set_active_surface(bound_surface),
               "setting replacement workspace active surface failed");
    require_ok(replacement_workspace->open_surface(bound_surface),
               "opening replacement workspace bound surface failed");

    geo::LayoutRuleGridSpec local_grid;
    local_grid.enabled = true;
    local_grid.unit = geo::LayoutUnit::Point;
    local_grid.spacing_x = 99.0f;
    local_grid.spacing_y = 101.0f;
    require_ok(replacement_workspace->set_rule_grids({local_grid}),
               "setting replacement workspace local rule grids failed");

    geo::LayoutGuide local_guide;
    local_guide.orientation = geo::LayoutGuideOrientation::Vertical;
    local_guide.unit = geo::LayoutUnit::Point;
    local_guide.position = 77.0f;
    require_ok(replacement_workspace->set_guides({local_guide}),
               "setting replacement workspace local guides failed");

    PublicationBaselineGridSpec local_baseline_grid;
    local_baseline_grid.enabled = true;
    local_baseline_grid.unit = geo::LayoutUnit::Millimeter;
    local_baseline_grid.spacing = 21.0f;
    local_baseline_grid.offset = 9.0f;
    local_baseline_grid.major_every = 4;
    require_ok(replacement_workspace->set_baseline_grid(local_baseline_grid),
               "setting replacement workspace local baseline grid failed");

    require_ok(formal_document->set_workspace(replacement_workspace),
               "replacing template-managed workspace failed");

    const auto replacement_workspace_id = formal_document->workspace()->id().raw();
    require(replacement_workspace_id != original_workspace_id,
            "replacing the workspace should swap the workspace object id");
    require_rule_grids_match(formal_document->workspace()->rule_grids(),
                             template_rule_grids,
                             "replacing the workspace should preserve template-governed rule grids");
    require_guides_match(formal_document->workspace()->guides(),
                         template_guides,
                         "replacing the workspace should preserve template-governed guides");
    require_baseline_grid_match(formal_document->workspace()->baseline_grid(),
                                template_baseline_grid,
                                "replacing the workspace should preserve template-governed baseline grids");
    require(formal_document->workspace()->template_managed(),
            "replacing the workspace should preserve the template-managed workspace state");
    require(formal_document->workspace()->template_source_id() ==
                template_document->workspace()->id().raw(),
            "replacing the workspace should preserve the template workspace source id");
    require_close(formal_document->workspace()->zoom(),
                  2.25f,
                  0.001f,
                  "replacing the workspace should preserve local zoom state");
    require(!formal_document->workspace()->show_guides(),
            "replacing the workspace should preserve local workspace visibility state");
    require_vec2_close(formal_document->workspace()->canvas_origin(),
                       {32.0f, 48.0f},
                       0.001f,
                       "replacing the workspace should preserve local canvas origin");
    require(formal_document->workspace()->active_surface() == bound_surface,
            "replacing the workspace should preserve valid active surface state");
    require_surface_refs_match(formal_document->workspace()->open_surfaces(),
                               {bound_surface},
                               "replacing the workspace should preserve valid open surfaces");

    const auto formal_object_ids = database.objects_for_document(formal_document->id());
    require_contains_id(formal_object_ids,
                        replacement_workspace_id,
                        "project database should index the replacement workspace");
    require(std::find(formal_object_ids.begin(), formal_object_ids.end(), original_workspace_id) ==
                formal_object_ids.end(),
            "project database should remove the replaced workspace id");
    require(require_string_metadata(metadata_store,
                                    replacement_workspace_id,
                                    "publication.document_id",
                                    "querying replacement workspace document metadata failed") ==
                formal_document->id().to_string(),
            "replacement workspace metadata should persist the owning document id");
    require(require_string_metadata(metadata_store,
                                    replacement_workspace_id,
                                    "publication.template_source_id",
                                    "querying replacement workspace template metadata failed") ==
                template_document->workspace()->id().raw().to_string(),
            "replacement workspace metadata should persist the template workspace source id");
    require(!metadata_store.has(original_workspace_id, "publication.document_id"),
            "metadata for the replaced workspace should be cleared after sync");

    const auto workspace_template_bindings =
        database.objects_for_template_source(template_document->workspace()->id().raw());
    require_contains_id(workspace_template_bindings,
                        replacement_workspace_id,
                        "template binding index should point at the replacement workspace");
    require(std::find(workspace_template_bindings.begin(),
                      workspace_template_bindings.end(),
                      original_workspace_id) == workspace_template_bindings.end(),
            "template binding index should drop the replaced workspace id");

    require_ok(formal_document->validate(),
               "formal document should validate after replacing a template-managed workspace");
    require_ok(database.validate(),
               "publication project database should validate after replacing a template-managed workspace");
}

void assert_template_workspace_baseline_grid_copy_refresh_and_round_trip() {
    auto template_document = make_template_document();
    auto template_page = template_document->page_at(0);
    require(template_page != nullptr, "template baseline grid smoke requires a template page");
    require_ok(template_page->set_trim_box({10.0f, 20.0f, 100.0f, 60.0f}),
               "setting template page trim box for baseline grid failed");

    PublicationBaselineGridSpec initial_template_baseline_grid;
    initial_template_baseline_grid.enabled = true;
    initial_template_baseline_grid.unit = geo::LayoutUnit::Point;
    initial_template_baseline_grid.spacing = 12.0f;
    initial_template_baseline_grid.offset = 6.0f;
    initial_template_baseline_grid.major_every = 3;

    require_ok(template_document->workspace()->set_baseline_grid(initial_template_baseline_grid),
               "setting initial template baseline grid failed");

    auto formal_document = make_document();

    PublicationBaselineGridSpec local_baseline_grid;
    local_baseline_grid.enabled = true;
    local_baseline_grid.unit = geo::LayoutUnit::Millimeter;
    local_baseline_grid.spacing = 8.0f;
    local_baseline_grid.offset = 2.0f;
    local_baseline_grid.major_every = 2;

    require_ok(formal_document.workspace()->set_baseline_grid(local_baseline_grid),
               "setting local formal baseline grid failed");

    PublicationTemplateGovernance governance;
    governance.import_workspace_baseline_grid = true;

    require_ok(formal_document.bind_template(template_document, governance),
               "binding template baseline grid failed");
    require_baseline_grid_match(formal_document.workspace()->baseline_grid(),
                                initial_template_baseline_grid,
                                "binding should copy template baseline grid");
    require(formal_document.workspace()->template_managed(),
            "binding should mark the workspace as template-managed when the baseline grid is imported");
    require(formal_document.workspace()->template_source_id() ==
                template_document->workspace()->id().raw(),
            "baseline-grid binding should record the template workspace source id");

    PublicationBaselineGridSpec refreshed_template_baseline_grid;
    refreshed_template_baseline_grid.enabled = true;
    refreshed_template_baseline_grid.unit = geo::LayoutUnit::Point;
    refreshed_template_baseline_grid.spacing = 18.0f;
    refreshed_template_baseline_grid.offset = 3.0f;
    refreshed_template_baseline_grid.major_every = 2;

    require_ok(template_document->workspace()->set_baseline_grid(refreshed_template_baseline_grid),
               "setting refreshed template baseline grid failed");
    require_ok(formal_document.workspace()->set_baseline_grid(local_baseline_grid),
               "resetting local formal baseline grid before refresh failed");

    require_ok(formal_document.refresh_template_binding(template_document),
               "refreshing template baseline grid failed");
    require_baseline_grid_match(formal_document.workspace()->baseline_grid(),
                                refreshed_template_baseline_grid,
                                "refresh should restore template baseline grid");
    require(formal_document.workspace()->template_managed(),
            "baseline-grid refresh should preserve the template-managed workspace binding");
    require(formal_document.workspace()->template_source_id() ==
                template_document->workspace()->id().raw(),
            "baseline-grid refresh should preserve the template workspace source id");

    auto bound_page = formal_document.page_at(0);
    require(bound_page != nullptr && bound_page->template_managed(),
            "template baseline grid smoke should preserve a template-managed page");
    const auto bound_surface = PublicationSurfaceRef::from_page(bound_page->id());
    const auto expected_lines = require_ok(
        formal_document.workspace_baseline_grid_lines(bound_surface),
        "building refreshed formal workspace baseline grid lines failed");
    require(!expected_lines.empty(),
            "template baseline grid smoke should resolve at least one baseline line");

    geo::LayoutUnitContext document_context;
    document_context.surface_unit = geo::LayoutUnit::Millimeter;
    const f32 expected_offset_mm = geo::convert_layout_units(
        refreshed_template_baseline_grid.offset,
        refreshed_template_baseline_grid.unit,
        geo::LayoutUnit::Millimeter,
        document_context);
    require_close(expected_lines.front().position, 20.0f + expected_offset_mm, 0.001f,
                  "baseline grid should resolve from the page top edge in document units");
    require(expected_lines.front().major,
            "baseline grid should mark the first line as major when cadence is enabled");

    const auto json = require_ok(formal_document.serialize_json(),
                                 "serializing template baseline grid document failed");
    auto restored = require_ok(PublicationDocument::deserialize_json(json),
                               "deserializing template baseline grid document failed");

    require(restored->template_governance().import_workspace_baseline_grid,
            "restored template governance should preserve baseline grid import");
    require_baseline_grid_match(restored->workspace()->baseline_grid(),
                                refreshed_template_baseline_grid,
                                "restored document should preserve copied baseline grid");
    require(restored->workspace()->template_managed(),
            "restored baseline-grid document should preserve the template-managed workspace binding");
    require(restored->workspace()->template_source_id() ==
                template_document->workspace()->id().raw(),
            "restored baseline-grid document should preserve the template workspace source id");
    require_ok(restored->validate(),
               "restored baseline-grid document should validate with a template-managed workspace binding");

    auto restored_page = restored->page_at(0);
    require(restored_page != nullptr && restored_page->template_managed(),
            "restored baseline grid document should preserve the template-managed page");
    const auto restored_surface = PublicationSurfaceRef::from_page(restored_page->id());
    const auto restored_lines = require_ok(
        restored->workspace_baseline_grid_lines(restored_surface),
        "building restored workspace baseline grid lines failed");
    require_baseline_grid_lines_match(restored_lines,
                                      expected_lines,
                                      "restored document should resolve the same baseline grid lines");

    auto opt_out_document = make_document();
    require_ok(opt_out_document.workspace()->set_baseline_grid(local_baseline_grid),
               "setting opt-out formal baseline grid failed");

    PublicationTemplateGovernance opt_out_governance;
    opt_out_governance.import_workspace_rule_grids_and_guides = false;
    opt_out_governance.import_workspace_baseline_grid = false;

    require_ok(opt_out_document.bind_template(template_document, opt_out_governance),
               "binding opt-out template baseline grid failed");
    require_baseline_grid_match(opt_out_document.workspace()->baseline_grid(),
                                local_baseline_grid,
                                "opt-out binding should preserve local baseline grid");

    const auto opt_out_json = require_ok(
        opt_out_document.serialize_json(),
        "serializing opt-out template baseline grid document failed");
    auto restored_opt_out = require_ok(
        PublicationDocument::deserialize_json(opt_out_json),
        "deserializing opt-out template baseline grid document failed");
    require(!restored_opt_out->template_governance().import_workspace_baseline_grid,
            "restored opt-out governance should preserve disabled baseline grid import");
    require_baseline_grid_match(restored_opt_out->workspace()->baseline_grid(),
                                local_baseline_grid,
                                "restored opt-out document should preserve local baseline grid");
    require(!restored_opt_out->workspace()->template_managed(),
            "opt-out baseline-grid imports should keep the workspace locally managed");
    require(restored_opt_out->workspace()->template_source_id().is_nil(),
            "opt-out baseline-grid imports should not record a template workspace source id");
}

void assert_template_output_mark_policy_copy_refresh_and_round_trip() {
    auto template_document = make_template_document();
    auto template_page = template_document->page_at(0);
    require(template_page != nullptr, "template output mark smoke requires a template page");
    require_ok(template_page->set_trim_box({10.0f, 20.0f, 100.0f, 60.0f}),
               "setting template page trim box for output marks failed");
    require_ok(template_page->set_bleed({3.0f, 4.0f, 5.0f, 6.0f}),
               "setting template page bleed for output marks failed");

    PublicationOutputMarkPolicy initial_template_policy;
    initial_template_policy.bleed_outline_enabled = false;
    initial_template_policy.crop_marks_enabled = true;
    initial_template_policy.crop_mark_spec.unit = geo::LayoutUnit::Point;
    initial_template_policy.crop_mark_spec.length = 18.0f;
    initial_template_policy.crop_mark_spec.offset = 9.0f;
    require_ok(template_document->set_output_mark_policy(initial_template_policy),
               "setting initial template output mark policy failed");

    auto formal_document = make_document();

    PublicationOutputMarkPolicy local_policy;
    local_policy.bleed_outline_enabled = true;
    local_policy.crop_marks_enabled = false;
    local_policy.crop_mark_spec.unit = geo::LayoutUnit::Millimeter;
    local_policy.crop_mark_spec.length = 7.0f;
    local_policy.crop_mark_spec.offset = 2.0f;
    require_ok(formal_document.set_output_mark_policy(local_policy),
               "setting local formal output mark policy failed");

    PublicationTemplateGovernance governance;
    governance.import_output_mark_policy = true;

    require_ok(formal_document.bind_template(template_document, governance),
               "binding template output mark policy failed");
    require_output_mark_policy_match(formal_document.output_mark_policy(),
                                     initial_template_policy,
                                     "binding should copy the template output mark policy");

    geo::LayoutUnitContext context;
    context.dpi = 300.0f;
    context.zoom = 1.0f;

    const auto bound_page = formal_document.page_at(0);
    require(bound_page != nullptr && bound_page->template_managed(),
            "template output mark smoke should preserve a template-managed page");
    const auto bound_surface = PublicationSurfaceRef::from_page(bound_page->id());
    require(require_ok(formal_document.surface_output_mark_bleed_outline_lines(bound_surface),
                       "resolving bound page output-mark bleed outline failed")
                .empty(),
            "binding should route disabled bleed-outline policy into the public output-mark wrapper");
    require(!require_ok(formal_document.surface_output_mark_crop_mark_lines(bound_surface, context),
                        "resolving bound page output-mark crop marks failed")
                 .empty(),
            "binding should route enabled crop-mark policy into the public output-mark wrapper");

    PublicationOutputMarkPolicy refreshed_template_policy;
    refreshed_template_policy.bleed_outline_enabled = true;
    refreshed_template_policy.crop_marks_enabled = true;
    refreshed_template_policy.crop_mark_spec.unit = geo::LayoutUnit::Pixel;
    refreshed_template_policy.crop_mark_spec.length = 24.0f;
    refreshed_template_policy.crop_mark_spec.offset = 12.0f;
    require_ok(template_document->set_output_mark_policy(refreshed_template_policy),
               "setting refreshed template output mark policy failed");
    require_ok(formal_document.set_output_mark_policy(local_policy),
               "resetting local formal output mark policy before refresh failed");

    require_ok(formal_document.refresh_template_binding(template_document),
               "refreshing template output mark policy failed");
    require_output_mark_policy_match(formal_document.output_mark_policy(),
                                     refreshed_template_policy,
                                     "refresh should restore the template output mark policy");
    const auto expected_crop_marks = require_ok(
        formal_document.surface_output_mark_crop_mark_lines(bound_surface, context),
        "resolving refreshed formal output-mark crop marks failed");
    require(!require_ok(formal_document.surface_output_mark_bleed_outline_lines(bound_surface),
                        "resolving refreshed formal output-mark bleed outline failed")
                 .empty(),
            "refresh should re-enable bleed outlines through the public output-mark wrapper");

    const f32 crop_length_mm = geo::convert_layout_units(
        refreshed_template_policy.crop_mark_spec.length,
        refreshed_template_policy.crop_mark_spec.unit,
        geo::LayoutUnit::Millimeter,
        context);
    const f32 crop_offset_mm = geo::convert_layout_units(
        refreshed_template_policy.crop_mark_spec.offset,
        refreshed_template_policy.crop_mark_spec.unit,
        geo::LayoutUnit::Millimeter,
        context);

    const std::vector<PublicationLineSegment> expected_geometry{
        make_line_segment(10.0f, 16.0f - crop_offset_mm - crop_length_mm, 10.0f, 16.0f - crop_offset_mm),
        make_line_segment(7.0f - crop_offset_mm - crop_length_mm, 20.0f, 7.0f - crop_offset_mm, 20.0f),
        make_line_segment(110.0f, 16.0f - crop_offset_mm - crop_length_mm, 110.0f, 16.0f - crop_offset_mm),
        make_line_segment(115.0f + crop_offset_mm, 20.0f, 115.0f + crop_offset_mm + crop_length_mm, 20.0f),
        make_line_segment(10.0f, 86.0f + crop_offset_mm, 10.0f, 86.0f + crop_offset_mm + crop_length_mm),
        make_line_segment(7.0f - crop_offset_mm - crop_length_mm, 80.0f, 7.0f - crop_offset_mm, 80.0f),
        make_line_segment(110.0f, 86.0f + crop_offset_mm, 110.0f, 86.0f + crop_offset_mm + crop_length_mm),
        make_line_segment(115.0f + crop_offset_mm, 80.0f, 115.0f + crop_offset_mm + crop_length_mm, 80.0f),
    };
    require_line_segments_match(expected_crop_marks,
                                expected_geometry,
                                "template output mark policy should drive unit-converted crop mark geometry");

    const auto json = require_ok(formal_document.serialize_json(),
                                 "serializing template output mark policy document failed");
    auto restored = require_ok(PublicationDocument::deserialize_json(json),
                               "deserializing template output mark policy document failed");

    require(restored->template_governance().import_output_mark_policy,
            "restored template governance should preserve output mark policy import");
    require_output_mark_policy_match(restored->output_mark_policy(),
                                     refreshed_template_policy,
                                     "restored document should preserve the copied output mark policy");

    auto restored_page = restored->page_at(0);
    require(restored_page != nullptr && restored_page->template_managed(),
            "restored output mark document should preserve the template-managed page");
    const auto restored_crop_marks = require_ok(
        restored->surface_output_mark_crop_mark_lines(PublicationSurfaceRef::from_page(restored_page->id()),
                                                      context),
        "resolving restored output-mark crop marks failed");
    require_line_segments_match(restored_crop_marks,
                                expected_crop_marks,
                                "restored document should resolve identical crop mark geometry");
    require(!require_ok(
                restored->surface_output_mark_bleed_outline_lines(
                    PublicationSurfaceRef::from_page(restored_page->id())),
                "resolving restored output-mark bleed outline failed")
                 .empty(),
            "restored document should preserve enabled bleed outlines through the public output-mark wrapper");

    auto opt_out_document = make_document();
    require_ok(opt_out_document.set_output_mark_policy(local_policy),
               "setting opt-out local output mark policy failed");

    PublicationTemplateGovernance opt_out_governance;
    opt_out_governance.import_output_mark_policy = false;

    require_ok(opt_out_document.bind_template(template_document, opt_out_governance),
               "binding opt-out template output mark policy failed");
    require_output_mark_policy_match(opt_out_document.output_mark_policy(),
                                     local_policy,
                                     "opt-out binding should preserve the local output mark policy");
    const auto opt_out_page = opt_out_document.page_at(0);
    require(opt_out_page != nullptr && opt_out_page->template_managed(),
            "opt-out output mark smoke should preserve a template-managed page");
    const auto opt_out_surface = PublicationSurfaceRef::from_page(opt_out_page->id());
    require(!require_ok(opt_out_document.surface_output_mark_bleed_outline_lines(opt_out_surface),
                        "resolving opt-out output-mark bleed outline failed")
                 .empty(),
            "opt-out binding should keep local enabled bleed outlines on the public wrapper");
    require(require_ok(opt_out_document.surface_output_mark_crop_mark_lines(opt_out_surface, context),
                       "resolving opt-out output-mark crop marks failed")
                .empty(),
            "opt-out binding should keep local disabled crop marks on the public wrapper");

    PublicationOutputMarkPolicy ignored_template_policy;
    ignored_template_policy.bleed_outline_enabled = false;
    ignored_template_policy.crop_marks_enabled = true;
    ignored_template_policy.crop_mark_spec.unit = geo::LayoutUnit::Millimeter;
    ignored_template_policy.crop_mark_spec.length = 5.0f;
    ignored_template_policy.crop_mark_spec.offset = 1.5f;
    require_ok(template_document->set_output_mark_policy(ignored_template_policy),
               "setting ignored template output mark policy failed");

    require_ok(opt_out_document.refresh_template_binding(template_document),
               "refreshing opt-out template output mark policy failed");
    require_output_mark_policy_match(opt_out_document.output_mark_policy(),
                                     local_policy,
                                     "opt-out refresh should preserve the local output mark policy");

    const auto opt_out_json = require_ok(
        opt_out_document.serialize_json(),
        "serializing opt-out template output mark policy document failed");
    auto restored_opt_out = require_ok(
        PublicationDocument::deserialize_json(opt_out_json),
        "deserializing opt-out template output mark policy document failed");

    require(!restored_opt_out->template_governance().import_output_mark_policy,
            "restored template governance should preserve disabled output mark policy import");
    require_output_mark_policy_match(restored_opt_out->output_mark_policy(),
                                     local_policy,
                                     "restored opt-out document should preserve the local output mark policy");
    auto restored_opt_out_page = restored_opt_out->page_at(0);
    require(restored_opt_out_page != nullptr && restored_opt_out_page->template_managed(),
            "restored opt-out output mark document should preserve the template-managed page");
    const auto restored_opt_out_surface =
        PublicationSurfaceRef::from_page(restored_opt_out_page->id());
    require(!require_ok(
                restored_opt_out->surface_output_mark_bleed_outline_lines(restored_opt_out_surface),
                "resolving restored opt-out output-mark bleed outline failed")
                 .empty(),
            "restored opt-out document should keep local enabled bleed outlines on the public wrapper");
    require(require_ok(restored_opt_out->surface_output_mark_crop_mark_lines(restored_opt_out_surface,
                                                                             context),
                       "resolving restored opt-out output-mark crop marks failed")
                .empty(),
            "restored opt-out document should keep local disabled crop marks on the public wrapper");
}

void assert_project_database_tracks_document_membership_and_metadata() {
    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);

    PublicationDocumentSpec spec;
    spec.name = "Catalog";
    spec.project_id = ProjectId::generate();
    auto document = std::make_shared<PublicationDocument>(spec);

    node::ObjectLifecycleRoute route;
    route.timeline = node::make_internal_anchor(node::ObjectKind::Timeline,
                                                StableId::generate(),
                                                "hola.text.publication_document");
    route.history = node::make_internal_anchor(node::ObjectKind::HistoryRecord,
                                               StableId::generate(),
                                               "hola.text.publication_document");
    route.delivery = node::make_internal_anchor(node::ObjectKind::DeliveryPackage,
                                                StableId::generate(),
                                                "hola.text.publication_document");
    document->set_lifecycle_route(route);

    PublicationPageSpec page_spec;
    page_spec.name = "Cover";
    auto page = require_ok(document->add_page(page_spec), "adding project database page failed");

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Spread Artboard";
    artboard_spec.linked_page_id = page->id().raw();
    auto artboard =
        require_ok(document->add_artboard(artboard_spec), "adding project database artboard failed");

    const auto original_project_id = document->project_id();
    require_ok(database.connect_document(document), "connecting publication document failed");
    require(database.contains(document->id()), "publication database should contain the connected document");

    const auto project_documents =
        require_ok(database.documents_for_project(original_project_id),
                   "querying documents for the original project failed");
    require(project_documents.size() == 1 && project_documents.front() == document->id(),
            "project database should index the connected document under its project");

    const auto object_ids = database.objects_for_document(document->id());
    require(object_ids.size() == 4,
            "project database should track document, workspace, page, and artboard objects");
    require_contains_id(object_ids, document->id().raw(),
                        "project database should include the document object id");
    require_contains_id(object_ids, document->workspace()->id().raw(),
                        "project database should include the workspace object id");
    require_contains_id(object_ids, page->id().raw(),
                        "project database should include the page object id");
    require_contains_id(object_ids, artboard->id().raw(),
                        "project database should include the artboard object id");

    const auto history_objects =
        database.objects_for_history_anchor(route.history.object_id);
    require(history_objects.size() == 4,
            "history relationship index should include document, workspace, page, and artboard");
    require_contains_id(history_objects, page->id().raw(),
                        "history relationship index should include inherited page anchors");
    const auto timeline_objects =
        database.objects_for_timeline_anchor(route.timeline.object_id);
    require(timeline_objects.size() == 4,
            "timeline relationship index should include document, workspace, page, and artboard");
    require_contains_id(timeline_objects, artboard->id().raw(),
                        "timeline relationship index should include inherited artboard anchors");
    const auto timeline_documents =
        database.documents_for_timeline_anchor(route.timeline.object_id);
    require(timeline_documents.size() == 1 && timeline_documents.front() == document->id(),
            "timeline document query should deduplicate related objects down to the owner document");
    const auto history_documents =
        database.documents_for_history_anchor(route.history.object_id);
    require(history_documents.size() == 1 && history_documents.front() == document->id(),
            "history document query should deduplicate related objects down to the owner document");
    const auto delivery_documents =
        database.documents_for_delivery_anchor(route.delivery.object_id);
    require(delivery_documents.size() == 1 && delivery_documents.front() == document->id(),
            "delivery document query should deduplicate related objects down to the owner document");

    const auto indexes = database.relationship_indexes();
    const auto owner_it = indexes.object_owner.find(page->id().raw());
    require(owner_it != indexes.object_owner.end() && owner_it->second == document->id(),
            "object owner index should map the page to its document");
    require_binding_contains_id(indexes.timeline_bindings,
                                route.timeline.object_id,
                                document->workspace()->id().raw(),
                                "timeline relationship index should expose workspace ownership");

    require(require_string_metadata(metadata_store,
                                    page->id().raw(),
                                    "publication.document_id",
                                    "querying page document metadata failed") ==
                document->id().to_string(),
            "page metadata should persist the owning document id");
    require(require_string_metadata(metadata_store,
                                    artboard->id().raw(),
                                    "publication.project_id",
                                    "querying artboard project metadata failed") ==
                original_project_id.to_string(),
            "artboard metadata should persist the bound project id");
    require(require_i64_metadata(metadata_store,
                                 document->workspace()->id().raw(),
                                 "publication.delivery_state",
                                 "querying workspace delivery metadata failed") ==
                static_cast<i64>(PublicationDeliveryState::Working),
            "workspace metadata should persist the current delivery state");

    const auto updated_project_id = ProjectId::generate();
    document->set_project_id(updated_project_id);

    require(require_ok(database.documents_for_project(original_project_id),
                       "querying documents for the original project after reassignment failed")
                .empty(),
            "old project index should be cleared after changing the document project");
    const auto updated_project_documents =
        require_ok(database.documents_for_project(updated_project_id),
                   "querying documents for the updated project failed");
    require(updated_project_documents.size() == 1 &&
                updated_project_documents.front() == document->id(),
            "updated project index should contain the connected document");
    require(require_string_metadata(metadata_store,
                                    page->id().raw(),
                                    "publication.project_id",
                                    "querying page project metadata after reassignment failed") ==
                updated_project_id.to_string(),
            "page metadata should update when the document project changes");

    auto local_page =
        require_ok(document->add_page(), "adding local page after database connection failed");
    const auto expanded_objects = database.objects_for_document(document->id());
    require(expanded_objects.size() == 5,
            "project database should auto-sync when a new page is added");
    require_contains_id(expanded_objects, local_page->id().raw(),
                        "project database should include pages added after connection");

    require_ok(document->remove_artboard(artboard->id()),
               "removing artboard after database connection failed");
    const auto contracted_objects = database.objects_for_document(document->id());
    require(contracted_objects.size() == 4,
            "project database should remove deleted artboards from the document object list");
    require(std::find(contracted_objects.begin(), contracted_objects.end(), artboard->id().raw()) ==
                contracted_objects.end(),
            "project database should drop removed artboard ids from the document object list");
    require(!metadata_store.has(artboard->id().raw(), "publication.document_id"),
            "metadata for removed artboards should be cleared");

    require_ok(database.validate(), "publication project database should validate after live updates");

    require_ok(database.disconnect_document(document->id()),
               "disconnecting publication document failed");
    require(!database.contains(document->id()),
            "publication database should no longer contain a disconnected document");
    require(require_ok(database.documents_for_project(updated_project_id),
                       "querying documents for the updated project after disconnect failed")
                .empty(),
            "project index should be cleared after disconnecting the document");
    require(database.documents_for_timeline_anchor(route.timeline.object_id).empty(),
            "timeline document query should clear after disconnecting the document");
    require(database.objects_for_timeline_anchor(route.timeline.object_id).empty(),
            "timeline relationship index should clear after disconnecting the document");
    require(!metadata_store.has(page->id().raw(), "publication.document_id"),
            "page metadata should be cleared after disconnecting the document");
}

void assert_project_database_filters_project_documents_by_role_and_metadata() {
    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);

    const auto project_id = ProjectId::generate();

    PublicationDocumentSpec formal_spec;
    formal_spec.name = "Role Filter Formal Catalog";
    formal_spec.project_id = project_id;
    auto formal_document = std::make_shared<PublicationDocument>(formal_spec);
    auto formal_page =
        require_ok(formal_document->add_page(), "adding role-filter formal page failed");

    PublicationDocumentSpec template_spec;
    template_spec.name = "Role Filter Template Catalog";
    template_spec.role = PublicationDocumentRole::Template;
    template_spec.project_id = project_id;
    auto template_document = std::make_shared<PublicationDocument>(template_spec);
    auto template_page =
        require_ok(template_document->add_page(), "adding role-filter template page failed");

    require_ok(database.connect_document(formal_document),
               "connecting role-filter formal document failed");
    require_ok(database.connect_document(template_document),
               "connecting role-filter template document failed");

    const auto project_documents =
        require_ok(database.documents_for_project(project_id),
                   "querying role-filter project documents failed");
    require(project_documents.size() == 2,
            "project document query should include formal and template documents together");
    require(std::find(project_documents.begin(), project_documents.end(), formal_document->id()) !=
                project_documents.end(),
            "project document query should include the formal document");
    require(std::find(project_documents.begin(), project_documents.end(), template_document->id()) !=
                project_documents.end(),
            "project document query should include the template document");

    const auto formal_documents =
        require_ok(database.documents_for_project(project_id, PublicationDocumentRole::Formal),
                   "querying formal project documents failed");
    require(formal_documents.size() == 1 && formal_documents.front() == formal_document->id(),
            "formal project query should return only formal documents");

    const auto template_documents =
        require_ok(database.documents_for_project(project_id, PublicationDocumentRole::Template),
                   "querying template project documents failed");
    require(template_documents.size() == 1 &&
                template_documents.front() == template_document->id(),
            "template project query should return only template documents");

    require(require_string_metadata(metadata_store,
                                    formal_document->id().raw(),
                                    "publication.document_role",
                                    "querying formal document role metadata failed") == "formal",
            "formal document metadata should persist its document role");
    require(require_string_metadata(metadata_store,
                                    formal_page->id().raw(),
                                    "publication.document_role",
                                    "querying formal page owner role metadata failed") == "formal",
            "formal page metadata should persist the owning document role");
    require(require_string_metadata(metadata_store,
                                    template_document->id().raw(),
                                    "publication.document_role",
                                    "querying template document role metadata failed") == "template",
            "template document metadata should persist its document role");
    require(require_string_metadata(metadata_store,
                                    template_page->id().raw(),
                                    "publication.document_role",
                                    "querying template page owner role metadata failed") == "template",
            "template page metadata should persist the owning document role");

    const auto formal_page_snapshot =
        require_ok(database.object_snapshot(formal_page->id().raw()),
                   "querying formal page role snapshot failed");
    require(formal_page_snapshot.document_role == PublicationDocumentRole::Formal,
            "formal page snapshot should expose the owning document role");
    const auto template_page_snapshot =
        require_ok(database.object_snapshot(template_page->id().raw()),
                   "querying template page role snapshot failed");
    require(template_page_snapshot.document_role == PublicationDocumentRole::Template,
            "template page snapshot should expose the owning document role");

    formal_document->set_role(PublicationDocumentRole::Template);

    require(require_ok(database.documents_for_project(project_id, PublicationDocumentRole::Formal),
                       "querying formal project documents after role change failed")
                .empty(),
            "formal project query should update after a connected document changes role");
    const auto updated_template_documents =
        require_ok(database.documents_for_project(project_id, PublicationDocumentRole::Template),
                   "querying template project documents after role change failed");
    require(updated_template_documents.size() == 2,
            "template project query should include both template-role documents after role change");
    require(std::find(updated_template_documents.begin(),
                      updated_template_documents.end(),
                      formal_document->id()) != updated_template_documents.end(),
            "template project query should include the role-changed formal document");
    require(require_string_metadata(metadata_store,
                                    formal_page->id().raw(),
                                    "publication.document_role",
                                    "querying role-changed page owner role metadata failed") ==
                "template",
            "connected child metadata should refresh after the owner document changes role");

    const auto invalid_role_query =
        database.documents_for_project(project_id, static_cast<PublicationDocumentRole>(99));
    require(!invalid_role_query.ok() &&
                invalid_role_query.error().code() == StatusCode::InvalidArgument,
            "role-filtered project query should reject invalid document roles");
    require_ok(database.validate(),
               "publication project database should validate after document-role filtering checks");
}

void assert_project_database_enumerates_project_surface_descriptors() {
    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);

    const auto project_id = ProjectId::generate();

    PublicationDocumentSpec formal_spec;
    formal_spec.name = "Project Surface Catalog Formal";
    formal_spec.project_id = project_id;
    auto formal_document = std::make_shared<PublicationDocument>(formal_spec);

    PublicationPageSpec formal_page_spec;
    formal_page_spec.name = "Formal Catalog Page A";
    formal_page_spec.page_number = 3;
    auto formal_page_a =
        require_ok(formal_document->add_page(formal_page_spec),
                   "adding formal catalog page A failed");
    formal_page_spec.name = "Formal Catalog Page B";
    formal_page_spec.page_number = 4;
    auto formal_page_b =
        require_ok(formal_document->add_page(formal_page_spec),
                   "adding formal catalog page B failed");

    PublicationArtboardSpec formal_artboard_spec;
    formal_artboard_spec.name = "Formal Catalog Artboard A";
    formal_artboard_spec.order = 1;
    formal_artboard_spec.linked_page_id = formal_page_a->id().raw();
    auto formal_artboard_a =
        require_ok(formal_document->add_artboard(formal_artboard_spec),
                   "adding formal catalog artboard A failed");
    formal_artboard_spec.name = "Formal Catalog Artboard B";
    formal_artboard_spec.order = 2;
    formal_artboard_spec.linked_page_id = formal_page_b->id().raw();
    auto formal_artboard_b =
        require_ok(formal_document->add_artboard(formal_artboard_spec),
                   "adding formal catalog artboard B failed");

    PublicationDocumentSpec template_spec;
    template_spec.name = "Project Surface Catalog Template";
    template_spec.role = PublicationDocumentRole::Template;
    template_spec.project_id = project_id;
    auto template_document = std::make_shared<PublicationDocument>(template_spec);

    PublicationPageSpec template_page_spec;
    template_page_spec.name = "Template Catalog Page";
    template_page_spec.page_number = 1;
    auto template_page =
        require_ok(template_document->add_page(template_page_spec),
                   "adding template catalog page failed");

    PublicationArtboardSpec template_artboard_spec;
    template_artboard_spec.name = "Template Catalog Artboard";
    template_artboard_spec.order = 0;
    template_artboard_spec.linked_page_id = template_page->id().raw();
    auto template_artboard =
        require_ok(template_document->add_artboard(template_artboard_spec),
                   "adding template catalog artboard failed");

    require_ok(database.connect_document(formal_document),
               "connecting formal project surface catalog document failed");
    require_ok(database.connect_document(template_document),
               "connecting template project surface catalog document failed");

    const auto append_expected_surfaces =
        [](std::vector<PublicationSurfaceRef>& output,
           const std::vector<PublicationSurfaceDescriptor>& descriptors) {
            output.reserve(output.size() + descriptors.size());
            for (const auto& descriptor : descriptors) {
                output.push_back(descriptor.surface);
            }
        };

    std::vector<PublicationSurfaceRef> expected_project_surfaces;
    const auto ordered_project_documents =
        require_ok(database.documents_for_project(project_id),
                   "querying ordered project documents for the surface catalog failed");
    for (const auto& document_id : ordered_project_documents) {
        if (document_id == formal_document->id()) {
            append_expected_surfaces(expected_project_surfaces,
                                     formal_document->document_surface_descriptors());
        } else if (document_id == template_document->id()) {
            append_expected_surfaces(expected_project_surfaces,
                                     template_document->document_surface_descriptors());
        } else {
            fail("project surface catalog returned an unexpected document id");
        }
    }

    const auto project_descriptors =
        require_ok(database.surface_descriptors_for_project(project_id),
                   "querying project surface descriptors failed");
    require_surface_descriptor_refs_match(project_descriptors,
                                          expected_project_surfaces,
                                          "project surface catalog should preserve project and document order");

    for (size_t index = 0; index < project_descriptors.size(); ++index) {
        const auto& descriptor = project_descriptors[index];
        if (descriptor.document_id == formal_document->id()) {
            if (descriptor.is_page()) {
                auto page = formal_document->find_page(PublicationPageId(descriptor.surface.id));
                require(page != nullptr,
                        "formal project surface catalog descriptor should resolve its page");
                require_page_surface_descriptor_matches(descriptor,
                                                       *formal_document,
                                                       *page,
                                                       "formal project surface descriptor");
            } else {
                auto artboard =
                    formal_document->find_artboard(PublicationArtboardId(descriptor.surface.id));
                require(artboard != nullptr,
                        "formal project surface catalog descriptor should resolve its artboard");
                require_artboard_surface_descriptor_matches(descriptor,
                                                           *formal_document,
                                                           *artboard,
                                                           "formal project surface descriptor");
            }
        } else if (descriptor.document_id == template_document->id()) {
            if (descriptor.is_page()) {
                auto page = template_document->find_page(PublicationPageId(descriptor.surface.id));
                require(page != nullptr,
                        "template project surface catalog descriptor should resolve its page");
                require_page_surface_descriptor_matches(descriptor,
                                                       *template_document,
                                                       *page,
                                                       "template project surface descriptor");
            } else {
                auto artboard =
                    template_document->find_artboard(PublicationArtboardId(descriptor.surface.id));
                require(artboard != nullptr,
                        "template project surface catalog descriptor should resolve its artboard");
                require_artboard_surface_descriptor_matches(descriptor,
                                                           *template_document,
                                                           *artboard,
                                                           "template project surface descriptor");
            }
        } else {
            fail("project surface catalog descriptor should belong to a connected project document");
        }
    }

    const auto formal_descriptors =
        require_ok(database.surface_descriptors_for_project(project_id,
                                                            PublicationDocumentRole::Formal),
                   "querying formal-only project surface descriptors failed");
    require(formal_descriptors.size() == 4,
            "formal-only project surface catalog should include two pages and two artboards");
    require_page_surface_descriptor_matches(formal_descriptors[0],
                                           *formal_document,
                                           *formal_page_a,
                                           "formal-only project surface descriptor page A");
    require_page_surface_descriptor_matches(formal_descriptors[1],
                                           *formal_document,
                                           *formal_page_b,
                                           "formal-only project surface descriptor page B");
    require_artboard_surface_descriptor_matches(formal_descriptors[2],
                                                *formal_document,
                                                *formal_artboard_a,
                                                "formal-only project surface descriptor artboard A");
    require_artboard_surface_descriptor_matches(formal_descriptors[3],
                                                *formal_document,
                                                *formal_artboard_b,
                                                "formal-only project surface descriptor artboard B");

    const auto template_descriptors =
        require_ok(database.surface_descriptors_for_project(project_id,
                                                            PublicationDocumentRole::Template),
                   "querying template-only project surface descriptors failed");
    require(template_descriptors.size() == 2,
            "template-only project surface catalog should include one page and one artboard");
    require_page_surface_descriptor_matches(template_descriptors[0],
                                           *template_document,
                                           *template_page,
                                           "template-only project surface descriptor page");
    require_artboard_surface_descriptor_matches(template_descriptors[1],
                                                *template_document,
                                                *template_artboard,
                                                "template-only project surface descriptor artboard");

    const auto nil_project_query = database.surface_descriptors_for_project(ProjectId{});
    require(!nil_project_query.ok() &&
                nil_project_query.error().code() == StatusCode::InvalidArgument,
            "project surface catalog should reject nil project ids");

    const auto invalid_role_query =
        database.surface_descriptors_for_project(project_id,
                                                 static_cast<PublicationDocumentRole>(99));
    require(!invalid_role_query.ok() &&
                invalid_role_query.error().code() == StatusCode::InvalidArgument,
            "role-filtered project surface catalog should reject invalid document roles");

    require_ok(database.validate(),
               "publication project database should validate after surface catalog queries");
}

void assert_project_database_validate_detects_metadata_drift() {
    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);

    PublicationDocumentSpec spec;
    spec.name = "Metadata Drift Catalog";
    spec.project_id = ProjectId::generate();
    auto document = std::make_shared<PublicationDocument>(spec);

    PublicationPageSpec page_spec;
    page_spec.name = "Metadata Drift Page";
    auto page = require_ok(document->add_page(page_spec), "adding metadata-drift page failed");
    const auto page_id = page->id().raw();

    require_ok(database.connect_document(document),
               "publication database should connect metadata-drift document");
    require_ok(database.validate(),
               "publication database should begin valid before metadata drift is introduced");

    require_ok(metadata_store.set(page_id,
                                  "publication.delivery_state",
                                  MetadataValue(static_cast<i64>(PublicationDeliveryState::Published)),
                                  "smoke.publication_model"),
               "tampering connected publication metadata failed");
    const auto drift_result = database.validate();
    require(!drift_result.ok() && drift_result.error().code() == StatusCode::FailedPrecondition,
            "database validation should fail when connected publication metadata drifts");

    require_ok(database.reconcile_metadata(),
               "reconciling metadata-drift document should repair connected metadata");
    require_ok(database.validate(),
               "publication database should validate again after metadata reconciliation");

    require_ok(metadata_store.set(page_id,
                                  "publication.delivery_state",
                                  MetadataValue(static_cast<i64>(PublicationDeliveryState::Published)),
                                  "smoke.publication_model"),
               "retampering connected publication metadata failed");
    const auto redrift_result = database.validate();
    require(!redrift_result.ok() && redrift_result.error().code() == StatusCode::FailedPrecondition,
            "database validation should fail again when connected publication metadata drifts twice");
    require_ok(database.sync_document(document),
               "resyncing metadata-drift document should repair connected metadata");
    require_ok(database.validate(),
               "publication database should validate again after connected metadata resync");

    require_ok(database.disconnect_document(document->id()),
               "disconnecting metadata-drift document failed");
    require_ok(metadata_store.set(page_id,
                                  "publication.document_id",
                                  MetadataValue(document->id().to_string()),
                                  "smoke.publication_model"),
               "injecting stale publication metadata after disconnect failed");
    const auto stale_result = database.validate();
    require(!stale_result.ok() && stale_result.error().code() == StatusCode::FailedPrecondition,
            "database validation should fail when publication metadata remains on an unbound object");

    require_ok(database.reconcile_metadata(),
               "reconciling metadata should clear stale publication metadata on unbound objects");
    require(!metadata_store.has(page_id, "publication.document_id"),
            "stale publication metadata should be cleared during metadata reconciliation");
    require_ok(database.validate(),
               "publication database should validate after stale publication metadata is reconciled");
}

void assert_project_database_resolves_ticket_approval_state_for_delivery_and_metadata() {
    InMemoryMetadataStore metadata_store;
    auto approval_hub = std::make_shared<effects::ApprovalGovernanceHub>();
    PublicationProjectDatabase database(metadata_store, approval_hub);

    PublicationGovernanceRules rules;
    rules.require_approval_for_delivery = true;
    database.set_rules(rules);

    PublicationDocumentSpec spec;
    spec.name = "Approved Catalog";
    spec.project_id = ProjectId::generate();
    auto document = std::make_shared<PublicationDocument>(spec);

    node::ObjectLifecycleRoute route;
    route.delivery = node::make_internal_anchor(node::ObjectKind::DeliveryPackage,
                                                StableId::generate(),
                                                "hola.text.publication_document");
    document->set_lifecycle_route(route);

    PublicationPageSpec page_spec;
    page_spec.name = "Approved Page";
    auto page = require_ok(document->add_page(page_spec),
                           "adding approval-resolved page failed");

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Approved Artboard";
    artboard_spec.linked_page_id = page->id().raw();
    auto artboard = require_ok(document->add_artboard(artboard_spec),
                               "adding approval-resolved artboard failed");

    auto workspace = document->workspace();
    require(workspace != nullptr, "approval-resolved database smoke requires a workspace");

    document->set_approval_state(effects::ApprovalState::InReview);
    workspace->set_approval_state(effects::ApprovalState::ChangesRequested);
    page->set_approval_state(effects::ApprovalState::Submitted);
    artboard->set_approval_state(effects::ApprovalState::Draft);

    require_ok(document->set_delivery_state(PublicationDeliveryState::ReadyForDelivery),
               "setting approval-resolved document delivery state failed");
    require_ok(workspace->set_delivery_state(PublicationDeliveryState::Delivered),
               "setting approval-resolved workspace delivery state failed");
    require_ok(page->set_delivery_state(PublicationDeliveryState::Published),
               "setting approval-resolved page delivery state failed");
    require_ok(artboard->set_delivery_state(PublicationDeliveryState::Archived),
               "setting approval-resolved artboard delivery state failed");

    require_ok(document->attach_approval_ticket(
                   create_approval_ticket(approval_hub, effects::ApprovalState::Approved)),
               "attaching approval-resolved document ticket failed");
    require_ok(workspace->attach_approval_ticket(
                   create_approval_ticket(approval_hub, effects::ApprovalState::Approved)),
               "attaching approval-resolved workspace ticket failed");
    require_ok(page->attach_approval_ticket(
                   create_approval_ticket(approval_hub, effects::ApprovalState::Approved)),
               "attaching approval-resolved page ticket failed");
    require_ok(artboard->attach_approval_ticket(
                   create_approval_ticket(approval_hub, effects::ApprovalState::Approved)),
               "attaching approval-resolved artboard ticket failed");

    require_ok(database.connect_document(document),
               "publication database should accept delivery-state objects when attached tickets resolve approved");

    require(require_ok(database.approval_state_for_document(document->id()),
                       "resolving document approval state from tickets failed") ==
                effects::ApprovalState::Approved,
            "document approval query should resolve the attached ticket state");
    require(require_ok(database.approval_state_for_workspace(workspace->id()),
                       "resolving workspace approval state from tickets failed") ==
                effects::ApprovalState::Approved,
            "workspace approval query should resolve the attached ticket state");
    require(require_ok(database.approval_state_for_page(page->id()),
                       "resolving page approval state from tickets failed") ==
                effects::ApprovalState::Approved,
            "page approval query should resolve the attached ticket state");
    require(require_ok(database.approval_state_for_artboard(artboard->id()),
                       "resolving artboard approval state from tickets failed") ==
                effects::ApprovalState::Approved,
            "artboard approval query should resolve the attached ticket state");

    require(require_ok(database.delivery_state_for_document(document->id()),
                       "resolving document delivery state failed") ==
                PublicationDeliveryState::ReadyForDelivery,
            "document delivery query should return the connected document delivery state");
    require(require_ok(database.delivery_state_for_workspace(workspace->id()),
                       "resolving workspace delivery state failed") ==
                PublicationDeliveryState::Delivered,
            "workspace delivery query should return the connected workspace delivery state");
    require(require_ok(database.delivery_state_for_page(page->id()),
                       "resolving page delivery state failed") ==
                PublicationDeliveryState::Published,
            "page delivery query should return the connected page delivery state");
    require(require_ok(database.delivery_state_for_artboard(artboard->id()),
                       "resolving artboard delivery state failed") ==
                PublicationDeliveryState::Archived,
            "artboard delivery query should return the connected artboard delivery state");

    require(require_i64_metadata(metadata_store,
                                 document->id().raw(),
                                 "publication.stored_approval_state",
                                 "querying stored document approval metadata failed") ==
                static_cast<i64>(effects::ApprovalState::InReview),
            "document metadata should persist the stored approval state separately from the resolved ticket state");
    require(require_i64_metadata(metadata_store,
                                 document->id().raw(),
                                 "publication.approval_state",
                                 "querying resolved document approval metadata failed") ==
                static_cast<i64>(effects::ApprovalState::Approved),
            "document metadata should persist the ticket-resolved approval state");
    require(require_i64_metadata(metadata_store,
                                 workspace->id().raw(),
                                 "publication.stored_approval_state",
                                 "querying stored workspace approval metadata failed") ==
                static_cast<i64>(effects::ApprovalState::ChangesRequested),
            "workspace metadata should persist the stored approval state separately from the resolved ticket state");
    require(require_i64_metadata(metadata_store,
                                 workspace->id().raw(),
                                 "publication.approval_state",
                                 "querying resolved workspace approval metadata failed") ==
                static_cast<i64>(effects::ApprovalState::Approved),
            "workspace metadata should persist the ticket-resolved approval state");
    require(require_i64_metadata(metadata_store,
                                 page->id().raw(),
                                 "publication.stored_approval_state",
                                 "querying stored page approval metadata failed") ==
                static_cast<i64>(effects::ApprovalState::Submitted),
            "page metadata should persist the stored approval state separately from the resolved ticket state");
    require(require_i64_metadata(metadata_store,
                                 page->id().raw(),
                                 "publication.approval_state",
                                 "querying resolved page approval metadata failed") ==
                static_cast<i64>(effects::ApprovalState::Approved),
            "page metadata should persist the ticket-resolved approval state");
    require(require_i64_metadata(metadata_store,
                                 artboard->id().raw(),
                                 "publication.stored_approval_state",
                                 "querying stored artboard approval metadata failed") ==
                static_cast<i64>(effects::ApprovalState::Draft),
            "artboard metadata should persist the stored approval state separately from the resolved ticket state");
    require(require_i64_metadata(metadata_store,
                                 artboard->id().raw(),
                                 "publication.approval_state",
                                 "querying resolved artboard approval metadata failed") ==
                static_cast<i64>(effects::ApprovalState::Approved),
            "artboard metadata should persist the ticket-resolved approval state");
}

void assert_project_database_resolves_object_queries_and_owners() {
    InMemoryMetadataStore metadata_store;
    auto approval_hub = std::make_shared<effects::ApprovalGovernanceHub>();
    PublicationProjectDatabase database(metadata_store, approval_hub);

    PublicationDocumentSpec spec;
    spec.name = "Object Query Catalog";
    spec.project_id = ProjectId::generate();
    auto document = std::make_shared<PublicationDocument>(spec);

    node::ObjectLifecycleRoute route;
    route.delivery = node::make_internal_anchor(node::ObjectKind::DeliveryPackage,
                                                StableId::generate(),
                                                "hola.text.publication_document");
    document->set_lifecycle_route(route);

    PublicationPageSpec page_spec;
    page_spec.name = "Object Query Page";
    page_spec.role = PublicationPageRole::Cover;
    page_spec.page_number = 7;
    page_spec.section_index = 2;
    page_spec.facing_page = true;
    auto page = require_ok(document->add_page(page_spec), "adding object-query page failed");

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Object Query Artboard";
    artboard_spec.linked_page_id = page->id().raw();
    artboard_spec.order = 9;
    artboard_spec.clip_content = false;
    auto artboard =
        require_ok(document->add_artboard(artboard_spec), "adding object-query artboard failed");

    auto workspace = document->workspace();
    require(workspace != nullptr, "object-query smoke requires a workspace");
    workspace->set_mode(PublicationWorkspaceMode::Preview);
    require_ok(workspace->set_active_surface(PublicationSurfaceRef::from_artboard(artboard->id())),
               "setting object-query workspace active surface failed");

    document->set_approval_state(effects::ApprovalState::InReview);
    workspace->set_approval_state(effects::ApprovalState::ChangesRequested);
    page->set_approval_state(effects::ApprovalState::Draft);
    artboard->set_approval_state(effects::ApprovalState::Draft);

    const auto document_ticket =
        create_approval_ticket(approval_hub, effects::ApprovalState::Approved);
    const auto page_ticket =
        create_approval_ticket(approval_hub, effects::ApprovalState::Submitted);
    const auto artboard_ticket =
        create_approval_ticket(approval_hub, effects::ApprovalState::ChangesRequested);

    require_ok(document->attach_approval_ticket(document_ticket),
               "attaching object-query document approval ticket failed");
    require_ok(page->attach_approval_ticket(page_ticket),
               "attaching object-query page approval ticket failed");
    require_ok(artboard->attach_approval_ticket(artboard_ticket),
               "attaching object-query artboard approval ticket failed");

    require_ok(document->set_delivery_state(PublicationDeliveryState::ReadyForDelivery),
               "setting object-query document delivery state failed");
    require_ok(workspace->set_delivery_state(PublicationDeliveryState::Delivered),
               "setting object-query workspace delivery state failed");
    require_ok(page->set_delivery_state(PublicationDeliveryState::Published),
               "setting object-query page delivery state failed");
    require_ok(artboard->set_delivery_state(PublicationDeliveryState::Archived),
               "setting object-query artboard delivery state failed");

    require_ok(database.connect_document(document),
               "publication database should connect object-query documents");

    require(require_i64_metadata(metadata_store,
                                 workspace->id().raw(),
                                 "publication.workspace_mode",
                                 "querying workspace mode metadata failed") ==
                static_cast<i64>(workspace->mode()),
            "workspace metadata should persist the workspace mode");
    require(require_i64_metadata(metadata_store,
                                 workspace->id().raw(),
                                 "publication.active_surface_kind",
                                 "querying workspace active-surface kind metadata failed") ==
                static_cast<i64>(PublicationSurfaceKind::Artboard),
            "workspace metadata should persist the active surface kind");
    require(require_string_metadata(metadata_store,
                                    workspace->id().raw(),
                                    "publication.active_surface_id",
                                    "querying workspace active-surface id metadata failed") ==
                artboard->id().raw().to_string(),
            "workspace metadata should persist the active surface id");
    require(require_i64_metadata(metadata_store,
                                 page->id().raw(),
                                 "publication.page_role",
                                 "querying page role metadata failed") ==
                static_cast<i64>(page->role()),
            "page metadata should persist the page role");
    require(require_i64_metadata(metadata_store,
                                 page->id().raw(),
                                 "publication.page_number",
                                 "querying page number metadata failed") == page->page_number(),
            "page metadata should persist the page number");
    require(require_i64_metadata(metadata_store,
                                 page->id().raw(),
                                 "publication.section_index",
                                 "querying page section metadata failed") == page->section_index(),
            "page metadata should persist the section index");
    require(require_bool_metadata(metadata_store,
                                  page->id().raw(),
                                  "publication.facing_page",
                                  "querying facing-page metadata failed") == page->facing_page(),
            "page metadata should persist the facing-page flag");
    require(require_string_metadata(metadata_store,
                                    artboard->id().raw(),
                                    "publication.linked_page_id",
                                    "querying linked-page metadata failed") ==
                page->id().raw().to_string(),
            "artboard metadata should persist its linked page id");
    require(require_i64_metadata(metadata_store,
                                 artboard->id().raw(),
                                 "publication.artboard_order",
                                 "querying artboard order metadata failed") == artboard->order(),
            "artboard metadata should persist its order");
    require(require_bool_metadata(metadata_store,
                                  artboard->id().raw(),
                                  "publication.clip_content",
                                  "querying artboard clip-content metadata failed") ==
                artboard->clip_content(),
            "artboard metadata should persist the clip-content flag");

    require(database.find_owner_document(document->id().raw()) == document,
            "document owner query should return the connected document itself");
    require(database.find_owner_document(workspace->id().raw()) == document,
            "workspace owner query should return the connected parent document");
    require(database.find_owner_document(page->id().raw()) == document,
            "page owner query should return the connected parent document");
    require(database.find_owner_document(artboard->id().raw()) == document,
            "artboard owner query should return the connected parent document");
    require(database.find_owner_document(StableId{}) == nullptr,
            "owner query should return null for nil object ids");
    require(database.find_owner_document(StableId::generate()) == nullptr,
            "owner query should return null for unbound object ids");

    const auto document_handle = require_ok(database.resolve_object(document->id().raw()),
                                            "resolving object-query document handle failed");
    require(document_handle.kind == PublicationObjectKind::Document &&
                document_handle.id == document->id().raw(),
            "object resolution should preserve the document kind and id");
    const auto workspace_handle = require_ok(database.resolve_object(workspace->id().raw()),
                                             "resolving object-query workspace handle failed");
    require(workspace_handle.kind == PublicationObjectKind::Workspace &&
                workspace_handle.id == workspace->id().raw(),
            "object resolution should preserve the workspace kind and id");
    const auto page_handle =
        require_ok(database.resolve_object(page->id().raw()), "resolving object-query page handle failed");
    require(page_handle.kind == PublicationObjectKind::Page &&
                page_handle.id == page->id().raw(),
            "object resolution should preserve the page kind and id");
    const auto artboard_handle =
        require_ok(database.resolve_object(artboard->id().raw()),
                   "resolving object-query artboard handle failed");
    require(artboard_handle.kind == PublicationObjectKind::Artboard &&
                artboard_handle.id == artboard->id().raw(),
            "object resolution should preserve the artboard kind and id");

    const auto document_snapshot =
        require_ok(database.object_snapshot(document->id().raw()),
                   "resolving object-query document snapshot failed");
    require(document_snapshot.handle.kind == PublicationObjectKind::Document &&
                document_snapshot.handle.id == document->id().raw(),
            "document snapshot should preserve the document handle");
    require(document_snapshot.document_id == document->id(),
            "document snapshot should preserve the owning document id");
    require(document_snapshot.project_id == document->project_id(),
            "document snapshot should preserve the owning project id");
    require(document_snapshot.version_id == document->version_boundary().version_id,
            "document snapshot should preserve the document version id");
    require(document_snapshot.template_source_id ==
                document->template_governance().template_document_id,
            "document snapshot should preserve the template source id");
    require_route_matches(document_snapshot.lifecycle_route,
                          document->lifecycle_route(),
                          "document snapshot should preserve the lifecycle route");
    require(document_snapshot.stored_approval_state == document->approval_state(),
            "document snapshot should preserve the stored approval state");
    require(document_snapshot.resolved_approval_state == effects::ApprovalState::Approved,
            "document snapshot should resolve the latest approval ticket state");
    require(document_snapshot.delivery_state == document->delivery_state(),
            "document snapshot should preserve the delivery state");
    require(document_snapshot.approval_ticket_ids.size() == 1 &&
                document_snapshot.approval_ticket_ids.front() == document_ticket,
            "document snapshot should preserve attached approval ticket ids");

    const auto workspace_snapshot =
        require_ok(database.object_snapshot(workspace->id().raw()),
                   "resolving object-query workspace snapshot failed");
    require(workspace_snapshot.handle.kind == PublicationObjectKind::Workspace &&
                workspace_snapshot.handle.id == workspace->id().raw(),
            "workspace snapshot should preserve the workspace handle");
    require(workspace_snapshot.document_id == document->id(),
            "workspace snapshot should preserve the owning document id");
    require_route_matches(workspace_snapshot.lifecycle_route,
                          workspace->lifecycle_route(),
                          "workspace snapshot should preserve the lifecycle route");
    require(workspace_snapshot.stored_approval_state == workspace->approval_state(),
            "workspace snapshot should preserve the stored approval state");
    require(workspace_snapshot.resolved_approval_state == effects::ApprovalState::ChangesRequested,
            "workspace snapshot should preserve the stored approval state when no ticket is attached");
    require(workspace_snapshot.delivery_state == workspace->delivery_state(),
            "workspace snapshot should preserve the delivery state");
    require(workspace_snapshot.approval_ticket_ids.empty(),
            "workspace snapshot should preserve empty approval ticket bindings");
    require(workspace_snapshot.workspace_mode == workspace->mode(),
            "workspace snapshot should preserve the workspace mode");
    require(workspace_snapshot.active_surface == workspace->active_surface(),
            "workspace snapshot should preserve the active surface");

    const auto page_snapshot = require_ok(database.object_snapshot(page->id().raw()),
                                          "resolving object-query page snapshot failed");
    require(page_snapshot.handle.kind == PublicationObjectKind::Page &&
                page_snapshot.handle.id == page->id().raw(),
            "page snapshot should preserve the page handle");
    require(page_snapshot.document_id == document->id(),
            "page snapshot should preserve the owning document id");
    require(page_snapshot.project_id == document->project_id(),
            "page snapshot should preserve the owning project id");
    require(page_snapshot.version_id == page->version_boundary().version_id,
            "page snapshot should preserve the page version id");
    require(page_snapshot.template_source_id == page->template_source_id(),
            "page snapshot should preserve the template source id");
    require_route_matches(page_snapshot.lifecycle_route,
                          page->lifecycle_route(),
                          "page snapshot should preserve the lifecycle route");
    require(page_snapshot.stored_approval_state == page->approval_state(),
            "page snapshot should preserve the stored approval state");
    require(page_snapshot.resolved_approval_state == effects::ApprovalState::Submitted,
            "page snapshot should resolve the latest approval ticket state");
    require(page_snapshot.delivery_state == page->delivery_state(),
            "page snapshot should preserve the delivery state");
    require(page_snapshot.approval_ticket_ids.size() == 1 &&
                page_snapshot.approval_ticket_ids.front() == page_ticket,
            "page snapshot should preserve attached approval ticket ids");
    require(page_snapshot.page_role == page->role(),
            "page snapshot should preserve the page role");
    require(page_snapshot.page_number == page->page_number(),
            "page snapshot should preserve the page number");
    require(page_snapshot.section_index == page->section_index(),
            "page snapshot should preserve the section index");
    require(page_snapshot.facing_page == page->facing_page(),
            "page snapshot should preserve the facing-page flag");

    const auto artboard_snapshot =
        require_ok(database.object_snapshot(artboard->id().raw()),
                   "resolving object-query artboard snapshot failed");
    require(artboard_snapshot.handle.kind == PublicationObjectKind::Artboard &&
                artboard_snapshot.handle.id == artboard->id().raw(),
            "artboard snapshot should preserve the artboard handle");
    require(artboard_snapshot.document_id == document->id(),
            "artboard snapshot should preserve the owning document id");
    require_route_matches(artboard_snapshot.lifecycle_route,
                          artboard->lifecycle_route(),
                          "artboard snapshot should preserve the lifecycle route");
    require(artboard_snapshot.stored_approval_state == artboard->approval_state(),
            "artboard snapshot should preserve the stored approval state");
    require(artboard_snapshot.resolved_approval_state ==
                effects::ApprovalState::ChangesRequested,
            "artboard snapshot should resolve the latest approval ticket state");
    require(artboard_snapshot.delivery_state == artboard->delivery_state(),
            "artboard snapshot should preserve the delivery state");
    require(artboard_snapshot.approval_ticket_ids.size() == 1 &&
                artboard_snapshot.approval_ticket_ids.front() == artboard_ticket,
            "artboard snapshot should preserve attached approval ticket ids");
    require(artboard_snapshot.linked_page_id == page->id(),
            "artboard snapshot should preserve the linked page id");
    require(artboard_snapshot.artboard_order == artboard->order(),
            "artboard snapshot should preserve the artboard order");
    require(artboard_snapshot.clip_content == artboard->clip_content(),
            "artboard snapshot should preserve the clip-content flag");

    require(require_ok(database.approval_state_for_object(document->id().raw()),
                       "resolving document approval state by object id failed") ==
                effects::ApprovalState::Approved,
            "document object-state query should resolve the latest attached approval ticket");
    require(require_ok(database.approval_state_for_object(workspace->id().raw()),
                       "resolving workspace approval state by object id failed") ==
                effects::ApprovalState::ChangesRequested,
            "workspace object-state query should fall back to the stored approval state");
    require(require_ok(database.approval_state_for_object(page->id().raw()),
                       "resolving page approval state by object id failed") ==
                effects::ApprovalState::Submitted,
            "page object-state query should resolve the attached approval ticket");
    require(require_ok(database.approval_state_for_object(artboard->id().raw()),
                       "resolving artboard approval state by object id failed") ==
                effects::ApprovalState::ChangesRequested,
            "artboard object-state query should resolve the attached approval ticket");

    require(require_ok(database.delivery_state_for_object(document->id().raw()),
                       "resolving document delivery state by object id failed") ==
                PublicationDeliveryState::ReadyForDelivery,
            "document object-state query should return the document delivery state");
    require(require_ok(database.delivery_state_for_object(workspace->id().raw()),
                       "resolving workspace delivery state by object id failed") ==
                PublicationDeliveryState::Delivered,
            "workspace object-state query should return the workspace delivery state");
    require(require_ok(database.delivery_state_for_object(page->id().raw()),
                       "resolving page delivery state by object id failed") ==
                PublicationDeliveryState::Published,
            "page object-state query should return the page delivery state");
    require(require_ok(database.delivery_state_for_object(artboard->id().raw()),
                       "resolving artboard delivery state by object id failed") ==
                PublicationDeliveryState::Archived,
            "artboard object-state query should return the artboard delivery state");

    const auto nil_approval = database.approval_state_for_object(StableId{});
    require(!nil_approval.ok() && nil_approval.error().code() == StatusCode::InvalidArgument,
            "approval object-state query should reject nil object ids");
    const auto nil_delivery = database.delivery_state_for_object(StableId{});
    require(!nil_delivery.ok() && nil_delivery.error().code() == StatusCode::InvalidArgument,
            "delivery object-state query should reject nil object ids");
    const auto nil_snapshot = database.object_snapshot(StableId{});
    require(!nil_snapshot.ok() && nil_snapshot.error().code() == StatusCode::InvalidArgument,
            "object snapshot query should reject nil object ids");

    const auto missing_object_id = StableId::generate();
    const auto missing_approval = database.approval_state_for_object(missing_object_id);
    require(!missing_approval.ok() && missing_approval.error().code() == StatusCode::NotFound,
            "approval object-state query should reject unbound object ids");
    const auto missing_delivery = database.delivery_state_for_object(missing_object_id);
    require(!missing_delivery.ok() && missing_delivery.error().code() == StatusCode::NotFound,
            "delivery object-state query should reject unbound object ids");
    const auto missing_snapshot = database.object_snapshot(missing_object_id);
    require(!missing_snapshot.ok() && missing_snapshot.error().code() == StatusCode::NotFound,
            "object snapshot query should reject unbound object ids");
}

void assert_project_database_rebinds_approval_hub_and_resyncs_connected_metadata() {
    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);

    PublicationGovernanceRules rules;
    database.set_rules(rules);

    auto approval_hub = std::make_shared<effects::ApprovalGovernanceHub>();

    PublicationDocumentSpec spec;
    spec.name = "Hub Rebind Catalog";
    spec.project_id = ProjectId::generate();
    auto document = std::make_shared<PublicationDocument>(spec);

    node::ObjectLifecycleRoute route;
    route.delivery = node::make_internal_anchor(node::ObjectKind::DeliveryPackage,
                                                StableId::generate(),
                                                "hola.text.publication_document");
    document->set_lifecycle_route(route);

    PublicationPageSpec page_spec;
    page_spec.name = "Hub Rebind Page";
    auto page = require_ok(document->add_page(page_spec),
                           "adding approval-hub rebind page failed");

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Hub Rebind Artboard";
    artboard_spec.linked_page_id = page->id().raw();
    auto artboard = require_ok(document->add_artboard(artboard_spec),
                               "adding approval-hub rebind artboard failed");

    auto workspace = document->workspace();
    require(workspace != nullptr, "approval-hub rebind smoke requires a workspace");

    document->set_approval_state(effects::ApprovalState::InReview);
    workspace->set_approval_state(effects::ApprovalState::ChangesRequested);
    page->set_approval_state(effects::ApprovalState::Submitted);
    artboard->set_approval_state(effects::ApprovalState::Draft);

    require_ok(document->set_delivery_state(PublicationDeliveryState::ReadyForDelivery),
               "setting approval-hub rebind document delivery state failed");
    require_ok(workspace->set_delivery_state(PublicationDeliveryState::Delivered),
               "setting approval-hub rebind workspace delivery state failed");
    require_ok(page->set_delivery_state(PublicationDeliveryState::Published),
               "setting approval-hub rebind page delivery state failed");
    require_ok(artboard->set_delivery_state(PublicationDeliveryState::Archived),
               "setting approval-hub rebind artboard delivery state failed");

    require_ok(document->attach_approval_ticket(
                   create_approval_ticket(approval_hub, effects::ApprovalState::Approved)),
               "attaching approval-hub rebind document ticket failed");
    require_ok(workspace->attach_approval_ticket(
                   create_approval_ticket(approval_hub, effects::ApprovalState::Approved)),
               "attaching approval-hub rebind workspace ticket failed");
    require_ok(page->attach_approval_ticket(
                   create_approval_ticket(approval_hub, effects::ApprovalState::Approved)),
               "attaching approval-hub rebind page ticket failed");
    require_ok(artboard->attach_approval_ticket(
                   create_approval_ticket(approval_hub, effects::ApprovalState::Approved)),
               "attaching approval-hub rebind artboard ticket failed");

    require_ok(database.connect_document(document),
               "publication database should connect before an approval hub is attached");

    require(require_ok(database.approval_state_for_document(document->id()),
                       "resolving document approval state before hub attach failed") ==
                effects::ApprovalState::InReview,
            "approval queries should fall back to stored state before a hub is attached");
    require(require_i64_metadata(metadata_store,
                                 document->id().raw(),
                                 "publication.stored_approval_state",
                                 "querying pre-hub stored document approval metadata failed") ==
                static_cast<i64>(effects::ApprovalState::InReview),
            "metadata should persist the stored approval state before a hub is attached");
    require(require_i64_metadata(metadata_store,
                                 document->id().raw(),
                                 "publication.approval_state",
                                 "querying pre-hub document approval metadata failed") ==
                static_cast<i64>(effects::ApprovalState::InReview),
            "metadata should keep the stored approval state before a hub is attached");

    rules.require_approval_for_delivery = true;
    database.set_rules(rules);
    require(!database.validate().ok(),
            "delivery-gated validation should fail until the approval hub can resolve tickets");

    require_ok(database.set_approval_hub(approval_hub),
               "rebinding publication approval hub should resync connected documents");
    require_ok(database.validate(),
               "publication database should validate after rebinding the approval hub");

    require(require_ok(database.approval_state_for_document(document->id()),
                       "resolving document approval state after hub rebind failed") ==
                effects::ApprovalState::Approved,
            "document approval query should update after rebinding the approval hub");
    require(require_ok(database.approval_state_for_workspace(workspace->id()),
                       "resolving workspace approval state after hub rebind failed") ==
                effects::ApprovalState::Approved,
            "workspace approval query should update after rebinding the approval hub");
    require(require_ok(database.approval_state_for_page(page->id()),
                       "resolving page approval state after hub rebind failed") ==
                effects::ApprovalState::Approved,
            "page approval query should update after rebinding the approval hub");
    require(require_ok(database.approval_state_for_artboard(artboard->id()),
                       "resolving artboard approval state after hub rebind failed") ==
                effects::ApprovalState::Approved,
            "artboard approval query should update after rebinding the approval hub");

    require(require_i64_metadata(metadata_store,
                                 document->id().raw(),
                                 "publication.stored_approval_state",
                                 "querying rebound stored document approval metadata failed") ==
                static_cast<i64>(effects::ApprovalState::InReview),
            "stored approval metadata should remain unchanged when the approval hub is rebound");
    require(require_i64_metadata(metadata_store,
                                 document->id().raw(),
                                 "publication.approval_state",
                                 "querying rebound document approval metadata failed") ==
                static_cast<i64>(effects::ApprovalState::Approved),
            "document metadata should be resynced when the approval hub is rebound");
    require(require_i64_metadata(metadata_store,
                                 workspace->id().raw(),
                                 "publication.stored_approval_state",
                                 "querying rebound stored workspace approval metadata failed") ==
                static_cast<i64>(effects::ApprovalState::ChangesRequested),
            "workspace stored approval metadata should remain unchanged when the approval hub is rebound");
    require(require_i64_metadata(metadata_store,
                                 workspace->id().raw(),
                                 "publication.approval_state",
                                 "querying rebound workspace approval metadata failed") ==
                static_cast<i64>(effects::ApprovalState::Approved),
            "workspace metadata should be resynced when the approval hub is rebound");

    auto unrelated_hub = std::make_shared<effects::ApprovalGovernanceHub>();
    const auto invalid_rebind = database.set_approval_hub(unrelated_hub);
    require(!invalid_rebind.ok(),
            "rebinding to an unrelated approval hub should fail when tickets cannot be resolved");
    require(database.approval_hub() == approval_hub.get(),
            "failed approval-hub rebind should preserve the previous approval hub");
    require(require_ok(database.approval_state_for_document(document->id()),
                       "resolving document approval state after failed hub rebind failed") ==
                effects::ApprovalState::Approved,
            "failed approval-hub rebind should leave query semantics unchanged");
    require(require_i64_metadata(metadata_store,
                                 document->id().raw(),
                                 "publication.stored_approval_state",
                                 "querying stored approval metadata after failed hub rebind failed") ==
                static_cast<i64>(effects::ApprovalState::InReview),
            "failed approval-hub rebind should preserve the stored approval metadata");
    require(require_i64_metadata(metadata_store,
                                 document->id().raw(),
                                 "publication.approval_state",
                                 "querying approval metadata after failed hub rebind failed") ==
                static_cast<i64>(effects::ApprovalState::Approved),
            "failed approval-hub rebind should roll metadata back to the previous state");
}

void assert_project_database_indexes_approval_ticket_bindings() {
    InMemoryMetadataStore metadata_store;
    auto approval_hub = std::make_shared<effects::ApprovalGovernanceHub>();
    PublicationProjectDatabase database(metadata_store, approval_hub);

    PublicationDocumentSpec spec;
    spec.name = "Ticket Index Catalog";
    spec.project_id = ProjectId::generate();
    auto document = std::make_shared<PublicationDocument>(spec);

    PublicationPageSpec page_spec;
    page_spec.name = "Ticket Index Page";
    auto page = require_ok(document->add_page(page_spec),
                           "adding approval-ticket-index page failed");

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Ticket Index Artboard";
    artboard_spec.linked_page_id = page->id().raw();
    auto artboard = require_ok(document->add_artboard(artboard_spec),
                               "adding approval-ticket-index artboard failed");

    auto workspace = document->workspace();
    require(workspace != nullptr, "approval-ticket-index smoke requires a workspace");

    const auto shared_ticket = create_approval_ticket(approval_hub, effects::ApprovalState::Approved);
    const auto artboard_ticket =
        create_approval_ticket(approval_hub, effects::ApprovalState::Submitted);

    require_ok(document->attach_approval_ticket(shared_ticket),
               "attaching shared document approval ticket failed");
    require_ok(workspace->attach_approval_ticket(shared_ticket),
               "attaching shared workspace approval ticket failed");
    require_ok(page->attach_approval_ticket(shared_ticket),
               "attaching shared page approval ticket failed");
    require_ok(artboard->attach_approval_ticket(artboard_ticket),
               "attaching artboard approval ticket failed");

    require_ok(database.connect_document(document),
               "publication database should connect approval-ticket indexed documents");

    const auto shared_bindings = database.objects_for_approval_ticket(shared_ticket);
    require(shared_bindings.size() == 3,
            "shared approval ticket should index each attached publication object exactly once");
    require_contains_id(shared_bindings,
                        document->id().raw(),
                        "shared approval ticket should include the document binding");
    require_contains_id(shared_bindings,
                        workspace->id().raw(),
                        "shared approval ticket should include the workspace binding");
    require_contains_id(shared_bindings,
                        page->id().raw(),
                        "shared approval ticket should include the page binding");
    const auto shared_ticket_documents = database.documents_for_approval_ticket(shared_ticket);
    require(shared_ticket_documents.size() == 1 &&
                shared_ticket_documents.front() == document->id(),
            "shared approval ticket should resolve to the owning document once");
    const auto shared_ticket_metadata_objects = require_approval_ticket_metadata_objects(
        metadata_store,
        shared_ticket,
        "querying shared approval ticket metadata bindings failed");
    require(shared_ticket_metadata_objects.size() == 3,
            "shared approval ticket metadata should index each attached publication object once");
    require_contains_id(shared_ticket_metadata_objects,
                        document->id().raw(),
                        "shared approval ticket metadata should include the document binding");
    require_contains_id(shared_ticket_metadata_objects,
                        workspace->id().raw(),
                        "shared approval ticket metadata should include the workspace binding");
    require_contains_id(shared_ticket_metadata_objects,
                        page->id().raw(),
                        "shared approval ticket metadata should include the page binding");

    const auto artboard_bindings = database.objects_for_approval_ticket(artboard_ticket);
    require(artboard_bindings.size() == 1 && artboard_bindings.front() == artboard->id().raw(),
            "artboard approval ticket should index only the attached artboard");
    const auto artboard_ticket_metadata_objects = require_approval_ticket_metadata_objects(
        metadata_store,
        artboard_ticket,
        "querying artboard approval ticket metadata bindings failed");
    require(artboard_ticket_metadata_objects.size() == 1 &&
                artboard_ticket_metadata_objects.front() == artboard->id().raw(),
            "artboard approval ticket metadata should index only the attached artboard");

    auto relationship_indexes = database.relationship_indexes();
    require_binding_contains_id(relationship_indexes.approval_ticket_bindings,
                                shared_ticket,
                                document->id().raw(),
                                "approval ticket relationship index should include the document");
    require_binding_contains_id(relationship_indexes.approval_ticket_bindings,
                                shared_ticket,
                                workspace->id().raw(),
                                "approval ticket relationship index should include the workspace");
    require_binding_contains_id(relationship_indexes.approval_ticket_bindings,
                                shared_ticket,
                                page->id().raw(),
                                "approval ticket relationship index should include the page");
    require_binding_contains_id(relationship_indexes.approval_ticket_bindings,
                                artboard_ticket,
                                artboard->id().raw(),
                                "approval ticket relationship index should include the artboard");

    const auto live_page_ticket = create_approval_ticket(approval_hub, effects::ApprovalState::Approved);
    require_ok(page->attach_approval_ticket(live_page_ticket),
               "attaching a live approval ticket after connect failed");

    const auto live_page_bindings = database.objects_for_approval_ticket(live_page_ticket);
    require(live_page_bindings.size() == 1 && live_page_bindings.front() == page->id().raw(),
            "approval ticket bindings should refresh after connected page ticket updates");

    relationship_indexes = database.relationship_indexes();
    require_binding_contains_id(
        relationship_indexes.approval_ticket_bindings,
        live_page_ticket,
        page->id().raw(),
        "approval ticket relationship index should refresh after connected page ticket updates");
    const auto live_page_ticket_metadata_objects = require_approval_ticket_metadata_objects(
        metadata_store,
        live_page_ticket,
        "querying live approval ticket metadata bindings failed");
    require(live_page_ticket_metadata_objects.size() == 1 &&
                live_page_ticket_metadata_objects.front() == page->id().raw(),
            "approval ticket metadata bindings should refresh after connected page ticket updates");

    require_ok(database.validate(),
               "publication database should validate with approval ticket relationship indexes");
    require_ok(database.disconnect_document(document->id()),
               "disconnecting approval-ticket indexed document failed");

    require(require_approval_ticket_metadata_objects(metadata_store,
                                                    shared_ticket,
                                                    "querying shared approval ticket metadata after disconnect failed")
                .empty(),
            "shared approval ticket metadata should clear after disconnect");
    require(require_approval_ticket_metadata_objects(metadata_store,
                                                    artboard_ticket,
                                                    "querying artboard approval ticket metadata after disconnect failed")
                .empty(),
            "artboard approval ticket metadata should clear after disconnect");
    require(require_approval_ticket_metadata_objects(metadata_store,
                                                    live_page_ticket,
                                                    "querying live approval ticket metadata after disconnect failed")
                .empty(),
            "live approval ticket metadata should clear after disconnect");
}

void assert_project_database_refreshes_connected_template_dependents() {
    auto template_document = make_template_document_with_artboard();

    PublicationBaselineGridSpec initial_template_baseline_grid;
    initial_template_baseline_grid.enabled = true;
    initial_template_baseline_grid.unit = geo::LayoutUnit::Point;
    initial_template_baseline_grid.spacing = 12.0f;
    initial_template_baseline_grid.offset = 1.0f;
    initial_template_baseline_grid.major_every = 2;
    require_ok(template_document->workspace()->set_baseline_grid(initial_template_baseline_grid),
               "setting initial template baseline grid failed");

    PublicationDocumentSpec formal_spec;
    formal_spec.name = "Magazine Spread";
    formal_spec.project_id = ProjectId::generate();
    auto formal_document = std::make_shared<PublicationDocument>(formal_spec);
    require_ok(formal_document->bind_template(template_document, {}),
               "binding connected template dependent refresh smoke failed");

    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);
    require_ok(database.connect_document(template_document),
               "connecting source template document for dependent refresh smoke failed");
    require_ok(database.connect_document(formal_document),
               "connecting formal dependent document for dependent refresh smoke failed");

    PublicationBaselineGridSpec refreshed_template_baseline_grid;
    refreshed_template_baseline_grid.enabled = true;
    refreshed_template_baseline_grid.unit = geo::LayoutUnit::Point;
    refreshed_template_baseline_grid.spacing = 18.0f;
    refreshed_template_baseline_grid.offset = 4.0f;
    refreshed_template_baseline_grid.major_every = 3;
    require_ok(template_document->workspace()->set_baseline_grid(refreshed_template_baseline_grid),
               "refreshing template baseline grid for dependent refresh smoke failed");

    PublicationPageSpec template_page_spec;
    template_page_spec.name = "Template Insert";
    template_page_spec.trim_box = {0.0f, 0.0f, 148.0f, 210.0f};
    auto appended_template_page =
        require_ok(template_document->add_page(template_page_spec),
                   "adding appended template page for dependent refresh smoke failed");

    PublicationArtboardSpec template_artboard_spec;
    template_artboard_spec.name = "Template Insert Artboard";
    template_artboard_spec.linked_page_id = appended_template_page->id().raw();
    auto appended_template_artboard =
        require_ok(template_document->add_artboard(template_artboard_spec),
                   "adding appended template artboard for dependent refresh smoke failed");

    require_baseline_grid_match(formal_document->workspace()->baseline_grid(),
                                refreshed_template_baseline_grid,
                                "database should auto-refresh dependent workspace baseline grid");
    require(formal_document->page_count() == 2,
            "database should auto-refresh dependent template pages after template mutation");
    require(formal_document->artboard_count() == 2,
            "database should auto-refresh dependent template artboards after template mutation");

    std::shared_ptr<PublicationPage> appended_formal_page;
    for (size_t index = 0; index < formal_document->page_count(); ++index) {
        auto page = formal_document->page_at(index);
        if (page && page->template_source_id() == appended_template_page->id().raw()) {
            appended_formal_page = page;
            break;
        }
    }
    require(appended_formal_page != nullptr && appended_formal_page->template_managed(),
            "database should import the appended template page into the connected formal document");

    std::shared_ptr<PublicationArtboard> appended_formal_artboard;
    for (size_t index = 0; index < formal_document->artboard_count(); ++index) {
        auto artboard = formal_document->artboard_at(index);
        if (artboard && artboard->template_source_id() == appended_template_artboard->id().raw()) {
            appended_formal_artboard = artboard;
            break;
        }
    }
    require(appended_formal_artboard != nullptr && appended_formal_artboard->template_managed(),
            "database should import the appended template artboard into the connected formal document");
    require(appended_formal_artboard->linked_page_id() == appended_formal_page->id().raw(),
            "database should remap appended template artboard links to the refreshed formal page");

    const auto dependent_object_ids = database.objects_for_document(formal_document->id());
    require(dependent_object_ids.size() == 6,
            "database should resync dependent document membership after template expansion");
    require_contains_id(dependent_object_ids,
                        appended_formal_page->id().raw(),
                        "database should index the appended formal page after template expansion");
    require_contains_id(dependent_object_ids,
                        appended_formal_artboard->id().raw(),
                        "database should index the appended formal artboard after template expansion");

    const auto appended_page_bindings =
        database.objects_for_template_source(appended_template_page->id().raw());
    require(appended_page_bindings.size() == 1 &&
                appended_page_bindings.front() == appended_formal_page->id().raw(),
            "database should index the appended formal page under the new template page source");

    const auto appended_artboard_bindings =
        database.objects_for_template_source(appended_template_artboard->id().raw());
    require(appended_artboard_bindings.size() == 1 &&
                appended_artboard_bindings.front() == appended_formal_artboard->id().raw(),
            "database should index the appended formal artboard under the new template artboard source");

    require_ok(database.validate(),
               "publication project database should validate after auto-refreshing dependent template documents");
}

void assert_project_database_preserves_unmatched_connected_template_dependents_as_local_surfaces() {
    auto template_document = make_template_document_with_artboard();

    PublicationPageSpec template_page_spec;
    template_page_spec.name = "Template Localized Page";
    template_page_spec.trim_box = {0.0f, 0.0f, 155.0f, 215.0f};
    auto removable_template_page =
        require_ok(template_document->add_page(template_page_spec),
                   "adding removable template page for dependent preservation smoke failed");

    PublicationArtboardSpec template_artboard_spec;
    template_artboard_spec.name = "Template Localized Artboard";
    template_artboard_spec.linked_page_id = removable_template_page->id().raw();
    auto removable_template_artboard =
        require_ok(template_document->add_artboard(template_artboard_spec),
                   "adding removable template artboard for dependent preservation smoke failed");

    PublicationDocumentSpec formal_spec;
    formal_spec.name = "Localized Magazine";
    formal_spec.project_id = ProjectId::generate();
    auto formal_document = std::make_shared<PublicationDocument>(formal_spec);
    require_ok(formal_document->bind_template(template_document, {}),
               "binding connected template dependent preservation smoke failed");

    std::shared_ptr<PublicationPage> removable_formal_page;
    for (size_t index = 0; index < formal_document->page_count(); ++index) {
        auto page = formal_document->page_at(index);
        if (page && page->template_source_id() == removable_template_page->id().raw()) {
            removable_formal_page = page;
            break;
        }
    }
    require(removable_formal_page != nullptr && removable_formal_page->template_managed(),
            "binding should import the removable template page into the formal document");

    std::shared_ptr<PublicationArtboard> removable_formal_artboard;
    for (size_t index = 0; index < formal_document->artboard_count(); ++index) {
        auto artboard = formal_document->artboard_at(index);
        if (artboard && artboard->template_source_id() == removable_template_artboard->id().raw()) {
            removable_formal_artboard = artboard;
            break;
        }
    }
    require(removable_formal_artboard != nullptr && removable_formal_artboard->template_managed(),
            "binding should import the removable template artboard into the formal document");

    const auto removable_formal_page_id = removable_formal_page->id().raw();
    const auto removable_formal_artboard_id = removable_formal_artboard->id().raw();

    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);
    require_ok(database.connect_document(template_document),
               "connecting source template document for dependent preservation smoke failed");
    require_ok(database.connect_document(formal_document),
               "connecting formal dependent document for dependent preservation smoke failed");

    require_ok(template_document->remove_artboard(removable_template_artboard->id()),
               "removing template artboard for dependent preservation smoke failed");
    require_ok(template_document->remove_page(removable_template_page->id()),
               "removing template page for dependent preservation smoke failed");

    require(formal_document->page_count() == 2,
            "database should preserve removed template pages as local surfaces when governance keeps unmatched pages");
    require(formal_document->artboard_count() == 2,
            "database should preserve removed template artboards as local surfaces when governance keeps unmatched artboards");

    removable_formal_page = formal_document->find_page(PublicationPageId(removable_formal_page_id));
    require(removable_formal_page != nullptr,
            "database should keep the removed template page alive inside the connected formal document");
    require(!removable_formal_page->template_managed(),
            "preserved removed template pages should clear template-managed state");
    require(removable_formal_page->template_source_id().is_nil(),
            "preserved removed template pages should clear their template source id");

    removable_formal_artboard =
        formal_document->find_artboard(PublicationArtboardId(removable_formal_artboard_id));
    require(removable_formal_artboard != nullptr,
            "database should keep the removed template artboard alive inside the connected formal document");
    require(!removable_formal_artboard->template_managed(),
            "preserved removed template artboards should clear template-managed state");
    require(removable_formal_artboard->template_source_id().is_nil(),
            "preserved removed template artboards should clear their template source id");
    require(removable_formal_artboard->linked_page_id() == removable_formal_page_id,
            "preserved removed template artboards should continue linking to the preserved local page");

    const auto dependent_object_ids = database.objects_for_document(formal_document->id());
    require(dependent_object_ids.size() == 6,
            "database should preserve dependent document membership after template shrink when unmatched surfaces stay local");
    require_contains_id(dependent_object_ids,
                        removable_formal_page_id,
                        "database should keep the preserved local page indexed after template shrink");
    require_contains_id(dependent_object_ids,
                        removable_formal_artboard_id,
                        "database should keep the preserved local artboard indexed after template shrink");

    require(database.objects_for_template_source(removable_template_page->id().raw()).empty(),
            "database should clear template-source bindings for preserved local pages");
    require(database.objects_for_template_source(removable_template_artboard->id().raw()).empty(),
            "database should clear template-source bindings for preserved local artboards");
    require(metadata_store.has(removable_formal_page_id, "publication.document_id"),
            "metadata for preserved local pages should remain attached to the formal document");
    require(metadata_store.has(removable_formal_artboard_id, "publication.document_id"),
            "metadata for preserved local artboards should remain attached to the formal document");
    require(!metadata_store.has(removable_formal_page_id, "publication.template_source_id"),
            "metadata for preserved local pages should clear the template source id");
    require(!metadata_store.has(removable_formal_artboard_id, "publication.template_source_id"),
            "metadata for preserved local artboards should clear the template source id");

    require_ok(database.validate(),
               "publication project database should validate after preserving local surfaces through template shrink");
}

void assert_project_database_prunes_template_pages_but_preserves_local_artboards() {
    auto template_document = make_template_document_with_artboard();

    PublicationPageSpec template_page_spec;
    template_page_spec.name = "Template Mixed Removal Page";
    template_page_spec.trim_box = {0.0f, 0.0f, 158.0f, 218.0f};
    auto removable_template_page =
        require_ok(template_document->add_page(template_page_spec),
                   "adding removable template page for mixed shrink smoke failed");

    PublicationArtboardSpec template_artboard_spec;
    template_artboard_spec.name = "Template Mixed Removal Artboard";
    template_artboard_spec.linked_page_id = removable_template_page->id().raw();
    auto removable_template_artboard =
        require_ok(template_document->add_artboard(template_artboard_spec),
                   "adding removable template artboard for mixed shrink smoke failed");

    PublicationDocumentSpec formal_spec;
    formal_spec.name = "Mixed Shrink Magazine";
    formal_spec.project_id = ProjectId::generate();
    PublicationTemplateGovernance governance;
    governance.allow_local_pages = false;
    governance.allow_local_artboards = true;
    governance.keep_unmatched_local_surfaces = true;
    auto formal_document = std::make_shared<PublicationDocument>(formal_spec);
    require_ok(formal_document->bind_template(template_document, governance),
               "binding connected template mixed shrink smoke failed");

    std::shared_ptr<PublicationPage> removable_formal_page;
    for (size_t index = 0; index < formal_document->page_count(); ++index) {
        auto page = formal_document->page_at(index);
        if (page && page->template_source_id() == removable_template_page->id().raw()) {
            removable_formal_page = page;
            break;
        }
    }
    require(removable_formal_page != nullptr && removable_formal_page->template_managed(),
            "binding should import the removable template page into the mixed shrink document");

    std::shared_ptr<PublicationArtboard> removable_formal_artboard;
    for (size_t index = 0; index < formal_document->artboard_count(); ++index) {
        auto artboard = formal_document->artboard_at(index);
        if (artboard && artboard->template_source_id() == removable_template_artboard->id().raw()) {
            removable_formal_artboard = artboard;
            break;
        }
    }
    require(removable_formal_artboard != nullptr && removable_formal_artboard->template_managed(),
            "binding should import the removable template artboard into the mixed shrink document");

    const auto removable_formal_page_id = removable_formal_page->id().raw();
    const auto removable_formal_artboard_id = removable_formal_artboard->id().raw();

    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);
    require_ok(database.connect_document(template_document),
               "connecting source template document for mixed shrink smoke failed");
    require_ok(database.connect_document(formal_document),
               "connecting formal dependent document for mixed shrink smoke failed");

    require_ok(template_document->remove_artboard(removable_template_artboard->id()),
               "removing template artboard for mixed shrink smoke failed");
    require_ok(template_document->remove_page(removable_template_page->id()),
               "removing template page for mixed shrink smoke failed");

    require(formal_document->page_count() == 1,
            "database should prune removed template pages when local pages are disallowed");
    require(formal_document->artboard_count() == 2,
            "database should preserve removed template artboards when local artboards stay allowed");

    removable_formal_page = formal_document->find_page(PublicationPageId(removable_formal_page_id));
    require(removable_formal_page == nullptr,
            "database should drop the removed template page from the mixed shrink formal document");

    removable_formal_artboard =
        formal_document->find_artboard(PublicationArtboardId(removable_formal_artboard_id));
    require(removable_formal_artboard != nullptr,
            "database should keep the removed template artboard alive in the mixed shrink formal document");
    require(!removable_formal_artboard->template_managed(),
            "preserved mixed shrink artboards should clear template-managed state");
    require(removable_formal_artboard->template_source_id().is_nil(),
            "preserved mixed shrink artboards should clear their template source id");
    require(removable_formal_artboard->linked_page_id().is_nil(),
            "preserved mixed shrink artboards should clear orphaned linked page ids");

    const auto dependent_object_ids = database.objects_for_document(formal_document->id());
    require(dependent_object_ids.size() == 5,
            "database should keep mixed shrink membership aligned with one page and two artboards");
    require(std::find(dependent_object_ids.begin(),
                      dependent_object_ids.end(),
                      removable_formal_page_id) == dependent_object_ids.end(),
            "database should drop the pruned mixed shrink page id");
    require_contains_id(dependent_object_ids,
                        removable_formal_artboard_id,
                        "database should keep the preserved mixed shrink artboard indexed");

    require(database.objects_for_template_source(removable_template_page->id().raw()).empty(),
            "database should clear template-source bindings for pruned mixed shrink pages");
    require(database.objects_for_template_source(removable_template_artboard->id().raw()).empty(),
            "database should clear template-source bindings for preserved mixed shrink artboards");
    require(!metadata_store.has(removable_formal_page_id, "publication.document_id"),
            "metadata for pruned mixed shrink pages should be cleared");
    require(metadata_store.has(removable_formal_artboard_id, "publication.document_id"),
            "metadata for preserved mixed shrink artboards should remain attached");
    require(!metadata_store.has(removable_formal_artboard_id, "publication.template_source_id"),
            "metadata for preserved mixed shrink artboards should clear the template source id");

    require_ok(database.validate(),
               "publication project database should validate after mixed shrink page pruning and artboard preservation");
}

void assert_project_database_prunes_connected_template_dependents_after_template_removal() {
    auto template_document = make_template_document_with_artboard();

    PublicationPageSpec template_page_spec;
    template_page_spec.name = "Template Removal Page";
    template_page_spec.trim_box = {0.0f, 0.0f, 160.0f, 220.0f};
    auto removable_template_page =
        require_ok(template_document->add_page(template_page_spec),
                   "adding removable template page for dependent prune smoke failed");

    PublicationArtboardSpec template_artboard_spec;
    template_artboard_spec.name = "Template Removal Artboard";
    template_artboard_spec.linked_page_id = removable_template_page->id().raw();
    auto removable_template_artboard =
        require_ok(template_document->add_artboard(template_artboard_spec),
                   "adding removable template artboard for dependent prune smoke failed");

    PublicationDocumentSpec formal_spec;
    formal_spec.name = "Shrink Magazine";
    formal_spec.project_id = ProjectId::generate();
    PublicationTemplateGovernance governance;
    governance.keep_unmatched_local_surfaces = false;
    auto formal_document = std::make_shared<PublicationDocument>(formal_spec);
    require_ok(formal_document->bind_template(template_document, governance),
               "binding connected template dependent prune smoke failed");

    std::shared_ptr<PublicationPage> removable_formal_page;
    for (size_t index = 0; index < formal_document->page_count(); ++index) {
        auto page = formal_document->page_at(index);
        if (page && page->template_source_id() == removable_template_page->id().raw()) {
            removable_formal_page = page;
            break;
        }
    }
    require(removable_formal_page != nullptr && removable_formal_page->template_managed(),
            "binding should import the removable template page into the formal document");

    std::shared_ptr<PublicationArtboard> removable_formal_artboard;
    for (size_t index = 0; index < formal_document->artboard_count(); ++index) {
        auto artboard = formal_document->artboard_at(index);
        if (artboard && artboard->template_source_id() == removable_template_artboard->id().raw()) {
            removable_formal_artboard = artboard;
            break;
        }
    }
    require(removable_formal_artboard != nullptr && removable_formal_artboard->template_managed(),
            "binding should import the removable template artboard into the formal document");

    const auto removable_formal_page_id = removable_formal_page->id().raw();
    const auto removable_formal_artboard_id = removable_formal_artboard->id().raw();

    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);
    require_ok(database.connect_document(template_document),
               "connecting source template document for dependent prune smoke failed");
    require_ok(database.connect_document(formal_document),
               "connecting formal dependent document for dependent prune smoke failed");

    require_ok(template_document->remove_artboard(removable_template_artboard->id()),
               "removing template artboard for dependent prune smoke failed");
    require_ok(template_document->remove_page(removable_template_page->id()),
               "removing template page for dependent prune smoke failed");

    require(formal_document->page_count() == 1,
            "database should prune removed template pages from connected formal documents");
    require(formal_document->artboard_count() == 1,
            "database should prune removed template artboards from connected formal documents");
    require(formal_document->page_at(0) != nullptr &&
                formal_document->page_at(0)->template_source_id() != removable_template_page->id().raw(),
            "database should no longer expose the removed template page source in the formal document");
    require(formal_document->artboard_at(0) != nullptr &&
                formal_document->artboard_at(0)->template_source_id() !=
                    removable_template_artboard->id().raw(),
            "database should no longer expose the removed template artboard source in the formal document");

    const auto dependent_object_ids = database.objects_for_document(formal_document->id());
    require(dependent_object_ids.size() == 4,
            "database should resync dependent document membership after template shrink");
    require(std::find(dependent_object_ids.begin(),
                      dependent_object_ids.end(),
                      removable_formal_page_id) == dependent_object_ids.end(),
            "database should drop removed formal page ids after template shrink");
    require(std::find(dependent_object_ids.begin(),
                      dependent_object_ids.end(),
                      removable_formal_artboard_id) == dependent_object_ids.end(),
            "database should drop removed formal artboard ids after template shrink");

    require(database.objects_for_template_source(removable_template_page->id().raw()).empty(),
            "database should clear template-source bindings for removed template pages");
    require(database.objects_for_template_source(removable_template_artboard->id().raw()).empty(),
            "database should clear template-source bindings for removed template artboards");
    require(!metadata_store.has(removable_formal_page_id, "publication.document_id"),
            "metadata for pruned formal pages should be cleared after template shrink");
    require(!metadata_store.has(removable_formal_artboard_id, "publication.document_id"),
            "metadata for pruned formal artboards should be cleared after template shrink");

    require_ok(database.validate(),
               "publication project database should validate after pruning dependent template documents");
}

} // namespace

int main() {
    assert_document_surface_geometry_uses_trim_safe_and_bleed();
    assert_artboard_bleed_contributes_to_document_extent();
    assert_surface_output_geometry_resolves_bleed_safe_area_outline_and_crop_marks();
    assert_zero_bleed_surfaces_suppress_output_marks();
    assert_output_geometry_round_trips_through_json();
    assert_invalid_insets_are_rejected();
    assert_workspace_tracks_surface_visibility_flags();
    assert_workspace_surface_state_and_view_contracts();
    assert_workspace_view_state_rejects_non_finite_vectors();
    assert_workspace_visible_surfaces_resolve_pages_and_artboards();
    assert_workspace_visible_surfaces_fall_back_to_document_surfaces();
    assert_document_surface_descriptors_expose_formal_surface_catalog();
    assert_workspace_visible_surface_descriptors_follow_workspace_visibility();
    assert_workspace_visible_active_surface_respects_workspace_visibility();
    assert_workspace_visible_active_surface_requires_workspace();
    assert_workspace_visible_active_surface_falls_back_to_first_visible_document_surface();
    assert_workspace_active_surface_geometry_wrappers_follow_active_visible_surface();
    assert_workspace_active_output_mark_wrappers_follow_active_visible_surface();
    assert_workspace_bleed_and_safe_area_visibility_flags_gate_active_overlays();
    assert_workspace_output_mark_wrappers_follow_surface_api_and_visibility_flags();
    assert_workspace_visible_extent_tracks_workspace_visibility();
    assert_workspace_visible_extent_requires_workspace();
    assert_workspace_rule_grids_use_document_surface_units();
    assert_workspace_active_rule_grids_follow_active_visible_surface();
    assert_workspace_guides_build_visual_lines_and_path();
    assert_workspace_guide_output_respects_visibility_flag();
    assert_workspace_active_guides_follow_active_visible_surface();
    assert_workspace_active_baseline_grid_lines_follow_active_visible_surface();
    assert_publication_text_frame_regions_and_layout_bridge_surface_columns_and_baseline_grid();
    assert_workspace_snap_uses_guides_and_active_surface();
    assert_workspace_interaction_flags_round_trip_and_gate_snapping();
    assert_document_validation_catches_missing_linked_page();
    assert_document_validation_rejects_invalid_page_sequence_contract();
    assert_publication_delivery_state_and_ticket_mutators();
    assert_publication_validate_rejects_invalid_delivery_states();
    assert_document_deserialize_rejects_duplicate_approval_ticket_ids();
    assert_document_resolves_artboards_linked_to_page();
    assert_document_sequence_queries_and_reordering_preserve_page_and_artboard_order();
    assert_document_child_objects_have_exclusive_ownership();
    assert_template_governance_separates_formal_and_template_documents();
    assert_template_governance_can_disallow_local_surfaces();
    assert_template_governance_enforces_surface_locks();
    assert_template_workspace_measurement_semantics_copy_refresh_and_round_trip();
    assert_template_workspace_replacement_preserves_governed_state_and_database_binding();
    assert_template_workspace_baseline_grid_copy_refresh_and_round_trip();
    assert_template_output_mark_policy_copy_refresh_and_round_trip();
    assert_template_governance_round_trips_through_json_and_project_database();
    assert_project_database_rejects_connected_template_source_kind_mismatches();
    assert_template_governance_rejects_duplicate_template_source_bindings();
    assert_project_database_rejects_connected_template_role_drift_on_sync();
    assert_project_database_tracks_document_membership_and_metadata();
    assert_project_database_filters_project_documents_by_role_and_metadata();
    assert_project_database_enumerates_project_surface_descriptors();
    assert_project_database_validate_detects_metadata_drift();
    assert_project_database_resolves_ticket_approval_state_for_delivery_and_metadata();
    assert_project_database_resolves_object_queries_and_owners();
    assert_project_database_rebinds_approval_hub_and_resyncs_connected_metadata();
    assert_project_database_indexes_approval_ticket_bindings();
    assert_project_database_refreshes_connected_template_dependents();
    assert_project_database_preserves_unmatched_connected_template_dependents_as_local_surfaces();
    assert_project_database_prunes_template_pages_but_preserves_local_artboards();
    assert_project_database_prunes_connected_template_dependents_after_template_removal();
    std::cout << "publication_model_smoke_ok" << std::endl;
    return 0;
}
