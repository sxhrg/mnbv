#include "hola/core/file_io.h"
#include "hola/text/publication_workspace_bridge.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>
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

void cleanup_file(const std::string& path) {
    const auto ignored = io::remove_file(path);
    (void)ignored;
}

void require_surface_identity_matches(const PublicationWorkspaceSurfaceIdentity& actual,
                                      const PublicationWorkspaceSurfaceIdentity& expected,
                                      const std::string& message) {
    require(actual.kind == expected.kind, message + ": kind mismatch");
    require(actual.surface_id == expected.surface_id, message + ": surface id mismatch");
    require(actual.page_number == expected.page_number, message + ": page number mismatch");
    require(actual.page_section_index == expected.page_section_index,
            message + ": page section mismatch");
    require(actual.artboard_order == expected.artboard_order,
            message + ": artboard order mismatch");
}

void require_close(f32 actual, f32 expected, f32 tolerance, const std::string& message) {
    if (std::fabs(actual - expected) > tolerance) {
        fail(message);
    }
}

void require_vec2_matches(const algo::Vec2& actual,
                          const algo::Vec2& expected,
                          const std::string& message) {
    require_close(actual.x, expected.x, 0.001f, message + ": x mismatch");
    require_close(actual.y, expected.y, 0.001f, message + ": y mismatch");
}

void require_layout_rect_matches(const geo::LayoutRect& actual,
                                 const geo::LayoutRect& expected,
                                 const std::string& message) {
    require_close(actual.x, expected.x, 0.001f, message + ": x mismatch");
    require_close(actual.y, expected.y, 0.001f, message + ": y mismatch");
    require_close(actual.width, expected.width, 0.001f, message + ": width mismatch");
    require_close(actual.height, expected.height, 0.001f, message + ": height mismatch");
}

void require_layout_insets_match(const geo::LayoutInsets& actual,
                                 const geo::LayoutInsets& expected,
                                 const std::string& message) {
    require_close(actual.left, expected.left, 0.001f, message + ": left mismatch");
    require_close(actual.top, expected.top, 0.001f, message + ": top mismatch");
    require_close(actual.right, expected.right, 0.001f, message + ": right mismatch");
    require_close(actual.bottom, expected.bottom, 0.001f, message + ": bottom mismatch");
}

void require_rule_grids_match(const std::vector<geo::LayoutRuleGridSpec>& actual,
                              const std::vector<geo::LayoutRuleGridSpec>& expected,
                              const std::string& message) {
    require(actual.size() == expected.size(), message + ": rule-grid count mismatch");
    for (size_t index = 0; index < actual.size(); ++index) {
        const auto& lhs = actual[index];
        const auto& rhs = expected[index];
        require(lhs.enabled == rhs.enabled, message + ": rule-grid enabled mismatch");
        require(lhs.unit == rhs.unit, message + ": rule-grid unit mismatch");
        require_close(lhs.spacing_x, rhs.spacing_x, 0.001f,
                      message + ": rule-grid spacing_x mismatch");
        require_close(lhs.spacing_y, rhs.spacing_y, 0.001f,
                      message + ": rule-grid spacing_y mismatch");
        require_close(lhs.offset_x, rhs.offset_x, 0.001f,
                      message + ": rule-grid offset_x mismatch");
        require_close(lhs.offset_y, rhs.offset_y, 0.001f,
                      message + ": rule-grid offset_y mismatch");
        require(lhs.major_every_x == rhs.major_every_x,
                message + ": rule-grid major_every_x mismatch");
        require(lhs.major_every_y == rhs.major_every_y,
                message + ": rule-grid major_every_y mismatch");
        require(lhs.include_outer_edges == rhs.include_outer_edges,
                message + ": rule-grid include_outer_edges mismatch");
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
        require_close(lhs.position, rhs.position, 0.001f,
                      message + ": guide position mismatch");
        require(lhs.enabled == rhs.enabled, message + ": guide enabled mismatch");
    }
}

void require_baseline_grid_match(const PublicationBaselineGridSpec& actual,
                                 const PublicationBaselineGridSpec& expected,
                                 const std::string& message) {
    require(actual.enabled == expected.enabled, message + ": baseline enabled mismatch");
    require(actual.unit == expected.unit, message + ": baseline unit mismatch");
    require_close(actual.spacing, expected.spacing, 0.001f,
                  message + ": baseline spacing mismatch");
    require_close(actual.offset, expected.offset, 0.001f,
                  message + ": baseline offset mismatch");
    require(actual.major_every == expected.major_every,
            message + ": baseline major_every mismatch");
}

void require_page_descriptor_matches(const PublicationPageWorkspaceDescriptor& actual,
                                     const PublicationPageWorkspaceDescriptor& expected,
                                     const std::string& message) {
    require(actual.page_id == expected.page_id, message + ": page id mismatch");
    require(actual.template_source_id == expected.template_source_id,
            message + ": template source mismatch");
    require(actual.name == expected.name, message + ": name mismatch");
    require_layout_rect_matches(actual.trim_box, expected.trim_box, message + ": trim box");
    require_layout_insets_match(actual.bleed, expected.bleed, message + ": bleed");
    require_layout_insets_match(actual.safe_area, expected.safe_area, message + ": safe area");
    require(actual.role == expected.role, message + ": role mismatch");
    require(actual.approval_state == expected.approval_state,
            message + ": approval-state mismatch");
    require(actual.delivery_state == expected.delivery_state,
            message + ": delivery-state mismatch");
    require(actual.page_number == expected.page_number, message + ": page number mismatch");
    require(actual.section_index == expected.section_index, message + ": section mismatch");
    require(actual.facing_page == expected.facing_page, message + ": facing-page mismatch");
    require(actual.visible == expected.visible, message + ": visibility mismatch");
    require(actual.locked == expected.locked, message + ": locked mismatch");
    require(actual.template_managed == expected.template_managed,
            message + ": template-managed mismatch");
    require(actual.geometry_locked == expected.geometry_locked,
            message + ": geometry-locked mismatch");
    require(actual.bleed_locked == expected.bleed_locked,
            message + ": bleed-locked mismatch");
    require(actual.safe_area_locked == expected.safe_area_locked,
            message + ": safe-area-locked mismatch");
    require(actual.name_locked == expected.name_locked, message + ": name-locked mismatch");
    require(actual.project_bound == expected.project_bound,
            message + ": project-bound mismatch");
    require(actual.timeline_bound == expected.timeline_bound,
            message + ": timeline-bound mismatch");
    require(actual.history_bound == expected.history_bound,
            message + ": history-bound mismatch");
    require(actual.delivery_bound == expected.delivery_bound,
            message + ": delivery-bound mismatch");
    require(actual.project_anchor_id == expected.project_anchor_id,
            message + ": project-anchor mismatch");
    require(actual.timeline_anchor_id == expected.timeline_anchor_id,
            message + ": timeline-anchor mismatch");
    require(actual.history_anchor_id == expected.history_anchor_id,
            message + ": history-anchor mismatch");
    require(actual.delivery_anchor_id == expected.delivery_anchor_id,
            message + ": delivery-anchor mismatch");
}

void require_artboard_descriptor_matches(const PublicationArtboardWorkspaceDescriptor& actual,
                                         const PublicationArtboardWorkspaceDescriptor& expected,
                                         const std::string& message) {
    require(actual.artboard_id == expected.artboard_id, message + ": artboard id mismatch");
    require(actual.template_source_id == expected.template_source_id,
            message + ": template source mismatch");
    require(actual.linked_page_id == expected.linked_page_id,
            message + ": linked page id mismatch");
    require(actual.name == expected.name, message + ": name mismatch");
    require_layout_rect_matches(actual.frame, expected.frame, message + ": frame");
    require_layout_insets_match(actual.bleed, expected.bleed, message + ": bleed");
    require_layout_insets_match(actual.safe_area, expected.safe_area, message + ": safe area");
    require(actual.approval_state == expected.approval_state,
            message + ": approval-state mismatch");
    require(actual.delivery_state == expected.delivery_state,
            message + ": delivery-state mismatch");
    require(actual.linked_page_number == expected.linked_page_number,
            message + ": linked page number mismatch");
    require(actual.linked_page_section_index == expected.linked_page_section_index,
            message + ": linked page section mismatch");
    require(actual.order == expected.order, message + ": order mismatch");
    require(actual.clip_content == expected.clip_content, message + ": clip-content mismatch");
    require(actual.visible == expected.visible, message + ": visibility mismatch");
    require(actual.locked == expected.locked, message + ": locked mismatch");
    require(actual.template_managed == expected.template_managed,
            message + ": template-managed mismatch");
    require(actual.geometry_locked == expected.geometry_locked,
            message + ": geometry-locked mismatch");
    require(actual.bleed_locked == expected.bleed_locked,
            message + ": bleed-locked mismatch");
    require(actual.safe_area_locked == expected.safe_area_locked,
            message + ": safe-area-locked mismatch");
    require(actual.name_locked == expected.name_locked, message + ": name-locked mismatch");
    require(actual.project_bound == expected.project_bound,
            message + ": project-bound mismatch");
    require(actual.timeline_bound == expected.timeline_bound,
            message + ": timeline-bound mismatch");
    require(actual.history_bound == expected.history_bound,
            message + ": history-bound mismatch");
    require(actual.delivery_bound == expected.delivery_bound,
            message + ": delivery-bound mismatch");
    require(actual.project_anchor_id == expected.project_anchor_id,
            message + ": project-anchor mismatch");
    require(actual.timeline_anchor_id == expected.timeline_anchor_id,
            message + ": timeline-anchor mismatch");
    require(actual.history_anchor_id == expected.history_anchor_id,
            message + ": history-anchor mismatch");
    require(actual.delivery_anchor_id == expected.delivery_anchor_id,
            message + ": delivery-anchor mismatch");
}

std::string replace_all_copy(std::string text,
                             std::string_view needle,
                             std::string_view replacement) {
    if (needle.empty()) {
        return text;
    }

    size_t offset = 0;
    while ((offset = text.find(needle, offset)) != std::string::npos) {
        text.replace(offset, needle.size(), replacement);
        offset += replacement.size();
    }
    return text;
}

template <typename Anchor>
StableId anchor_object_id_if_valid(const Anchor& anchor) {
    return anchor.is_valid() ? anchor.object_id : StableId{};
}

std::shared_ptr<PublicationDocument> make_document(std::string name = "Publication Workspace Smoke") {
    PublicationDocumentSpec spec;
    spec.name = std::move(name);
    spec.project_id = ProjectId::generate();

    auto document = std::make_shared<PublicationDocument>(spec);

    PublicationPageSpec page_spec;
    page_spec.name = "Cover";
    page_spec.trim_box = {10.0f, 20.0f, 210.0f, 297.0f};
    page_spec.bleed = geo::LayoutInsets::uniform(3.0f);
    page_spec.safe_area = geo::LayoutInsets::uniform(8.0f);
    auto page = require_ok(document->add_page(page_spec), "adding publication page failed");

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Poster";
    artboard_spec.frame = {-40.0f, 0.0f, 420.0f, 594.0f};
    artboard_spec.bleed = geo::LayoutInsets::uniform(6.0f);
    artboard_spec.safe_area = geo::LayoutInsets::uniform(12.0f);
    artboard_spec.linked_page_id = page->id().raw();
    auto artboard =
        require_ok(document->add_artboard(artboard_spec), "adding publication artboard failed");

    require(document->workspace() != nullptr,
            "publication document should provision a workspace");
    document->workspace()->set_mode(PublicationWorkspaceMode::Typography);
    document->workspace()->set_show_bleed(false);
    document->workspace()->set_show_safe_area(false);
    document->workspace()->set_show_rulers(false);
    document->workspace()->set_show_guides(false);
    document->workspace()->set_snap_to_grid(false);
    document->workspace()->set_isolate_active_surface(true);
    require_ok(document->workspace()->set_active_surface(
                   PublicationSurfaceRef::from_artboard(artboard->id())),
               "setting active publication surface failed");

    return document;
}

struct TemplateBoundPublicationFixture {
    std::shared_ptr<PublicationDocument> template_document;
    std::shared_ptr<PublicationDocument> formal_document;
};

TemplateBoundPublicationFixture make_template_bound_documents(
    std::string formal_name = "Template-Bound Publication Smoke",
    std::string template_name = "Publication Template Smoke") {
    auto template_document = make_document(std::move(template_name));
    template_document->set_role(PublicationDocumentRole::Template);

    auto formal_document = make_document(std::move(formal_name));
    formal_document->set_project_id(template_document->project_id());

    PublicationTemplateGovernance governance;
    governance.import_workspace_rule_grids_and_guides = true;
    require_ok(formal_document->bind_template(template_document, governance),
               "binding publication template smoke document failed");
    require(formal_document->workspace() != nullptr,
            "template-bound publication smoke requires a workspace");
    require(formal_document->workspace()->template_managed(),
            "template-bound publication smoke requires a template-managed workspace");
    require(!formal_document->workspace()->template_source_id().is_nil(),
            "template-bound publication smoke requires a workspace template source id");
    return {template_document, formal_document};
}

void configure_open_surface_sequence(const std::shared_ptr<PublicationDocument>& document,
                                     bool artboard_first) {
    require(document != nullptr && document->workspace() != nullptr,
            "publication document should expose a workspace before configuring open surfaces");
    const auto page = document->find_page_by_number(1, 0);
    const auto artboard = document->find_artboard_by_order(0);
    require(page != nullptr, "publication open-surface smoke requires the first page");
    require(artboard != nullptr, "publication open-surface smoke requires the first artboard");

    const auto page_surface = PublicationSurfaceRef::from_page(page->id());
    const auto artboard_surface = PublicationSurfaceRef::from_artboard(artboard->id());
    document->workspace()->set_open_surfaces(
        artboard_first ? std::vector<PublicationSurfaceRef>{artboard_surface, page_surface}
                       : std::vector<PublicationSurfaceRef>{page_surface, artboard_surface});
    require_ok(document->workspace()->set_active_surface(artboard_surface),
               "setting active artboard surface while configuring open surfaces failed");
}

void configure_workspace_measurement_semantics(
    const std::shared_ptr<PublicationDocument>& document,
    const std::vector<geo::LayoutRuleGridSpec>& rule_grids,
    const std::vector<geo::LayoutGuide>& guides,
    const PublicationBaselineGridSpec& baseline_grid) {
    require(document != nullptr && document->workspace() != nullptr,
            "publication workspace measurement smoke requires a workspace");
    require_ok(document->workspace()->set_rule_grids(rule_grids),
               "setting publication workspace rule grids failed");
    require_ok(document->workspace()->set_guides(guides),
               "setting publication workspace guides failed");
    require_ok(document->workspace()->set_baseline_grid(baseline_grid),
               "setting publication workspace baseline grid failed");
}

void configure_workspace_view_state(const std::shared_ptr<PublicationDocument>& document,
                                    f32 zoom,
                                    algo::Vec2 scroll,
                                    algo::Vec2 canvas_origin) {
    require(document != nullptr && document->workspace() != nullptr,
            "publication workspace view-state smoke requires a workspace");
    require_ok(document->workspace()->set_zoom(zoom),
               "setting publication workspace zoom failed");
    document->workspace()->set_scroll(scroll);
    document->workspace()->set_canvas_origin(canvas_origin);
}

void configure_workspace_governance_state(const std::shared_ptr<PublicationDocument>& document) {
    require(document != nullptr && document->workspace() != nullptr,
            "publication workspace governance smoke requires a workspace");

    auto route = document->lifecycle_route();
    if (!route.project.is_valid()) {
        route.project = node::make_internal_anchor(node::ObjectKind::Project,
                                                   document->project_id().raw(),
                                                   "hola.text.publication_document");
    }
    if (!route.timeline.is_valid()) {
        route.timeline = node::make_internal_anchor(node::ObjectKind::Timeline,
                                                    StableId::generate(),
                                                    "hola.text.publication_timeline");
    }
    if (!route.history.is_valid()) {
        route.history = node::make_internal_anchor(node::ObjectKind::HistoryRecord,
                                                   StableId::generate(),
                                                   "hola.text.publication_history");
    }
    if (!route.delivery.is_valid()) {
        route.delivery = node::make_internal_anchor(node::ObjectKind::DeliveryPackage,
                                                    StableId::generate(),
                                                    "hola.text.publication_delivery");
    }

    document->set_lifecycle_route(route);
    document->set_approval_state(effects::ApprovalState::Approved);
    require_ok(document->set_delivery_state(PublicationDeliveryState::Published),
               "setting publication document governance state failed");

    document->workspace()->set_lifecycle_route(route);
    document->workspace()->set_approval_state(effects::ApprovalState::InReview);
    require_ok(document->workspace()->set_delivery_state(
                   PublicationDeliveryState::ReadyForDelivery),
               "setting publication workspace governance state failed");

    const auto page = document->find_page_by_number(1, 0);
    require(page != nullptr, "publication workspace governance smoke requires the first page");
    page->set_lifecycle_route(route);
    page->set_approval_state(effects::ApprovalState::ChangesRequested);
    require_ok(page->set_delivery_state(PublicationDeliveryState::Delivered),
               "setting publication page governance state failed");

    const auto artboard = document->find_artboard_by_order(0);
    require(artboard != nullptr,
            "publication workspace governance smoke requires the first artboard");
    artboard->set_lifecycle_route(route);
    artboard->set_approval_state(effects::ApprovalState::Submitted);
    require_ok(artboard->set_delivery_state(PublicationDeliveryState::Archived),
               "setting publication artboard governance state failed");
}

void configure_surface_descriptor_variant(const std::shared_ptr<PublicationDocument>& document,
                                          const geo::LayoutRect& page_trim_box,
                                          const geo::LayoutInsets& page_bleed,
                                          const geo::LayoutInsets& page_safe_area,
                                          const geo::LayoutRect& artboard_frame,
                                          const geo::LayoutInsets& artboard_bleed,
                                          const geo::LayoutInsets& artboard_safe_area) {
    require(document != nullptr, "publication surface-descriptor smoke requires a document");

    const auto page = document->find_page_by_number(1, 0);
    require(page != nullptr, "publication surface-descriptor smoke requires the first page");
    require_ok(page->set_trim_box(page_trim_box),
               "setting publication page trim box for surface-descriptor smoke failed");
    require_ok(page->set_bleed(page_bleed),
               "setting publication page bleed for surface-descriptor smoke failed");
    require_ok(page->set_safe_area(page_safe_area),
               "setting publication page safe area for surface-descriptor smoke failed");

    const auto artboard = document->find_artboard_by_order(0);
    require(artboard != nullptr,
            "publication surface-descriptor smoke requires the first artboard");
    require_ok(artboard->set_frame(artboard_frame),
               "setting publication artboard frame for surface-descriptor smoke failed");
    require_ok(artboard->set_bleed(artboard_bleed),
               "setting publication artboard bleed for surface-descriptor smoke failed");
    require_ok(artboard->set_safe_area(artboard_safe_area),
               "setting publication artboard safe area for surface-descriptor smoke failed");
}

void touch_document_revision_without_descriptor_drift(
    const std::shared_ptr<PublicationDocument>& document) {
    require(document != nullptr, "publication revision smoke requires a document");
    const std::string original_name = document->name();
    require_ok(document->set_name(original_name + " revision-touch"),
               "touching publication document revision failed");
    require_ok(document->set_name(original_name),
               "restoring publication document name after revision touch failed");
}

void touch_page_revision_without_descriptor_drift(
    const std::shared_ptr<PublicationDocument>& document) {
    require(document != nullptr, "publication page revision smoke requires a document");
    const auto page = document->find_page_by_number(1, 0);
    require(page != nullptr, "publication page revision smoke requires the first page");
    const bool original_facing_page = page->facing_page();
    page->set_facing_page(!original_facing_page);
    page->set_facing_page(original_facing_page);
}

void touch_artboard_revision_without_descriptor_drift(
    const std::shared_ptr<PublicationDocument>& document) {
    require(document != nullptr, "publication artboard revision smoke requires a document");
    const auto artboard = document->find_artboard_by_order(0);
    require(artboard != nullptr,
            "publication artboard revision smoke requires the first artboard");
    const bool original_clip_content = artboard->clip_content();
    artboard->set_clip_content(!original_clip_content);
    artboard->set_clip_content(original_clip_content);
}

PublicationPageWorkspaceDescriptor expected_page_descriptor(const PublicationPage& page) {
    PublicationPageWorkspaceDescriptor descriptor;
    descriptor.page_id = page.id();
    descriptor.template_source_id = page.template_source_id();
    descriptor.name = page.name();
    descriptor.trim_box = page.trim_box();
    descriptor.bleed = page.bleed();
    descriptor.safe_area = page.safe_area();
    descriptor.role = page.role();
    descriptor.approval_state = page.approval_state();
    descriptor.delivery_state = page.delivery_state();
    descriptor.page_number = page.page_number();
    descriptor.section_index = page.section_index();
    descriptor.facing_page = page.facing_page();
    descriptor.visible = page.visible();
    descriptor.locked = page.locked();
    descriptor.template_managed = page.template_managed();
    descriptor.geometry_locked = page.geometry_locked();
    descriptor.bleed_locked = page.bleed_locked();
    descriptor.safe_area_locked = page.safe_area_locked();
    descriptor.name_locked = page.name_locked();
    descriptor.project_bound = page.lifecycle_route().has_project_binding();
    descriptor.timeline_bound = page.lifecycle_route().has_timeline_binding();
    descriptor.history_bound = page.lifecycle_route().has_history_binding();
    descriptor.delivery_bound = page.lifecycle_route().has_delivery_binding();
    descriptor.project_anchor_id = anchor_object_id_if_valid(page.lifecycle_route().project);
    descriptor.timeline_anchor_id = anchor_object_id_if_valid(page.lifecycle_route().timeline);
    descriptor.history_anchor_id = anchor_object_id_if_valid(page.lifecycle_route().history);
    descriptor.delivery_anchor_id = anchor_object_id_if_valid(page.lifecycle_route().delivery);
    return descriptor;
}

PublicationArtboardWorkspaceDescriptor expected_artboard_descriptor(
    const PublicationDocument& document,
    const PublicationArtboard& artboard) {
    PublicationArtboardWorkspaceDescriptor descriptor;
    descriptor.artboard_id = artboard.id();
    descriptor.template_source_id = artboard.template_source_id();
    descriptor.linked_page_id = artboard.linked_page_id();
    descriptor.name = artboard.name();
    descriptor.frame = artboard.frame();
    descriptor.bleed = artboard.bleed();
    descriptor.safe_area = artboard.safe_area();
    descriptor.approval_state = artboard.approval_state();
    descriptor.delivery_state = artboard.delivery_state();
    descriptor.order = artboard.order();
    descriptor.clip_content = artboard.clip_content();
    descriptor.visible = artboard.visible();
    descriptor.locked = artboard.locked();
    descriptor.template_managed = artboard.template_managed();
    descriptor.geometry_locked = artboard.geometry_locked();
    descriptor.bleed_locked = artboard.bleed_locked();
    descriptor.safe_area_locked = artboard.safe_area_locked();
    descriptor.name_locked = artboard.name_locked();
    descriptor.project_bound = artboard.lifecycle_route().has_project_binding();
    descriptor.timeline_bound = artboard.lifecycle_route().has_timeline_binding();
    descriptor.history_bound = artboard.lifecycle_route().has_history_binding();
    descriptor.delivery_bound = artboard.lifecycle_route().has_delivery_binding();
    descriptor.project_anchor_id = anchor_object_id_if_valid(artboard.lifecycle_route().project);
    descriptor.timeline_anchor_id = anchor_object_id_if_valid(artboard.lifecycle_route().timeline);
    descriptor.history_anchor_id = anchor_object_id_if_valid(artboard.lifecycle_route().history);
    descriptor.delivery_anchor_id = anchor_object_id_if_valid(artboard.lifecycle_route().delivery);
    if (!artboard.linked_page_id().is_nil()) {
        const auto linked_page = document.find_page(PublicationPageId(artboard.linked_page_id()));
        require(linked_page != nullptr,
                "publication artboard descriptor smoke requires a linked page");
        descriptor.linked_page_number = linked_page->page_number();
        descriptor.linked_page_section_index = linked_page->section_index();
    }
    return descriptor;
}

core::SessionWorkspaceEntry with_stale_descriptor_workspace_id(core::SessionWorkspaceEntry entry) {
    auto descriptor = require_ok(
        PublicationWorkspaceBridge::deserialize_descriptor_json(entry.metadata_json),
        "deserializing workspace descriptor before mutating workspace identity failed");
    descriptor.workspace_id = PublicationWorkspaceId::generate();
    entry.metadata_json = require_ok(
        PublicationWorkspaceBridge::serialize_descriptor_json(descriptor),
        "serializing workspace descriptor after mutating workspace identity failed");
    return entry;
}

core::SessionWorkspaceEntry with_stale_descriptor_document_id(core::SessionWorkspaceEntry entry) {
    auto descriptor = require_ok(
        PublicationWorkspaceBridge::deserialize_descriptor_json(entry.metadata_json),
        "deserializing workspace descriptor before mutating document identity failed");
    descriptor.document_id = PublicationDocumentId::generate();
    entry.metadata_json = require_ok(
        PublicationWorkspaceBridge::serialize_descriptor_json(descriptor),
        "serializing workspace descriptor after mutating document identity failed");
    return entry;
}

core::SessionWorkspaceEntry with_stale_descriptor_surface_ids(core::SessionWorkspaceEntry entry) {
    auto descriptor = require_ok(
        PublicationWorkspaceBridge::deserialize_descriptor_json(entry.metadata_json),
        "deserializing workspace descriptor before mutating surface identities failed");
    descriptor.active_surface_id = StableId::generate();
    for (auto& page : descriptor.pages) {
        page.page_id = PublicationPageId::generate();
    }
    for (auto& artboard : descriptor.artboards) {
        artboard.artboard_id = PublicationArtboardId::generate();
        if (!artboard.linked_page_id.is_nil()) {
            artboard.linked_page_id = StableId::generate();
        }
    }
    for (auto& surface : descriptor.open_surfaces) {
        surface.surface_id = StableId::generate();
    }
    entry.metadata_json = require_ok(
        PublicationWorkspaceBridge::serialize_descriptor_json(descriptor),
        "serializing workspace descriptor after mutating surface identities failed");
    return entry;
}

core::SessionWorkspaceEntry with_stale_descriptor_template_binding_ids(
    core::SessionWorkspaceEntry entry) {
    auto descriptor = require_ok(
        PublicationWorkspaceBridge::deserialize_descriptor_json(entry.metadata_json),
        "deserializing workspace descriptor before mutating template binding identities failed");
    descriptor.template_document_id = StableId::generate();
    descriptor.template_workspace_id = StableId::generate();
    entry.metadata_json = require_ok(
        PublicationWorkspaceBridge::serialize_descriptor_json(descriptor),
        "serializing workspace descriptor after mutating template binding identities failed");
    return entry;
}

core::SessionWorkspaceEntry with_legacy_descriptor_default_contract_and_stale_surface_ids(
    core::SessionWorkspaceEntry entry) {
    entry = with_stale_descriptor_surface_ids(std::move(entry));
    auto descriptor = require_ok(
        PublicationWorkspaceBridge::deserialize_descriptor_json(entry.metadata_json),
        "deserializing workspace descriptor before mutating legacy contract fields failed");
    descriptor.schema_version = SemanticVersion{1, 3, 0};
    descriptor.document_id = PublicationDocumentId::generate();
    descriptor.workspace_id = PublicationWorkspaceId::generate();
    descriptor.approval_state = effects::ApprovalState::Draft;
    descriptor.delivery_state = PublicationDeliveryState::Working;
    descriptor.workspace_mode = PublicationWorkspaceMode::Layout;
    descriptor.workspace_approval_state = effects::ApprovalState::Draft;
    descriptor.workspace_delivery_state = PublicationDeliveryState::Working;
    descriptor.show_pages = true;
    descriptor.show_artboards = true;
    descriptor.show_bleed = true;
    descriptor.show_safe_area = true;
    descriptor.show_rulers = true;
    descriptor.show_guides = true;
    descriptor.snap_to_grid = true;
    descriptor.isolate_active_surface = false;
    descriptor.workspace_project_bound = false;
    descriptor.workspace_timeline_bound = false;
    descriptor.workspace_history_bound = false;
    descriptor.workspace_delivery_bound = false;
    descriptor.workspace_project_id = {};
    descriptor.workspace_timeline_id = {};
    descriptor.workspace_history_id = {};
    descriptor.workspace_delivery_id = {};
    descriptor.workspace_measurement_captured = false;
    descriptor.workspace_view_state_captured = false;
    entry.entry_id = PublicationDocumentId::generate().raw();
    entry.metadata_json = require_ok(
        PublicationWorkspaceBridge::serialize_descriptor_json(descriptor),
        "serializing workspace descriptor after mutating legacy contract fields failed");
    return entry;
}

core::SessionWorkspaceEntry with_stale_surface_workspace_descriptor_ids(
    core::SessionWorkspaceEntry entry) {
    auto descriptor = require_ok(
        PublicationWorkspaceBridge::deserialize_surface_descriptor_json(entry.metadata_json),
        "deserializing surface workspace descriptor before mutating identities failed");
    descriptor.document.document_id = PublicationDocumentId::generate();
    descriptor.document.workspace_id = PublicationWorkspaceId::generate();
    descriptor.surface_identity.surface_id = StableId::generate();
    descriptor.document.active_surface_id = StableId::generate();
    for (auto& page : descriptor.document.pages) {
        page.page_id = PublicationPageId::generate();
    }
    for (auto& artboard : descriptor.document.artboards) {
        artboard.artboard_id = PublicationArtboardId::generate();
        if (!artboard.linked_page_id.is_nil()) {
            artboard.linked_page_id = StableId::generate();
        }
    }
    for (auto& surface : descriptor.document.open_surfaces) {
        surface.surface_id = StableId::generate();
    }
    entry.entry_id = StableId::generate();
    entry.metadata_json = require_ok(
        PublicationWorkspaceBridge::serialize_surface_descriptor_json(descriptor),
        "serializing surface workspace descriptor after mutating identities failed");
    return entry;
}

void assert_descriptor_roundtrip_preserves_workspace_summary() {
    auto document = make_document();

    geo::LayoutRuleGridSpec rule_grid;
    rule_grid.enabled = true;
    rule_grid.unit = geo::LayoutUnit::Millimeter;
    rule_grid.spacing_x = 12.0f;
    rule_grid.spacing_y = 24.0f;
    rule_grid.offset_x = 1.0f;
    rule_grid.offset_y = 2.0f;
    rule_grid.major_every_x = 3;
    rule_grid.major_every_y = 4;
    rule_grid.include_outer_edges = true;

    geo::LayoutGuide guide;
    guide.orientation = geo::LayoutGuideOrientation::Horizontal;
    guide.unit = geo::LayoutUnit::Point;
    guide.position = 18.0f;
    guide.enabled = true;

    PublicationBaselineGridSpec baseline_grid;
    baseline_grid.enabled = true;
    baseline_grid.unit = geo::LayoutUnit::Point;
    baseline_grid.spacing = 14.0f;
    baseline_grid.offset = 3.0f;
    baseline_grid.major_every = 2;

    configure_workspace_measurement_semantics(document, {rule_grid}, {guide}, baseline_grid);
    configure_workspace_view_state(document, 1.75f, {48.0f, -24.0f}, {-180.0f, 96.0f});
    configure_workspace_governance_state(document);

    PublicationDocumentWorkspaceBindingOptions options;
    options.primary_path = "publication_workspace_descriptor_primary.json";
    options.recovery_path = "publication_workspace_descriptor_recovery.json";
    options.actor = "layout-editor";
    options.modified = true;
    options.restore_on_launch = false;
    options.write_primary_copy = true;

    const auto descriptor = require_ok(
        PublicationWorkspaceBridge::describe_document(*document, options),
        "describing publication workspace failed");
    require(descriptor.document_id == document->id(),
            "workspace descriptor should preserve the publication document id");
    require(descriptor.workspace_id == document->workspace()->id(),
            "workspace descriptor should preserve the workspace id");
    require(descriptor.page_count == 1,
            "workspace descriptor should report the page count");
    require(descriptor.artboard_count == 1,
            "workspace descriptor should report the artboard count");
    require(descriptor.pages.size() == 1,
            "workspace descriptor should publish page surface descriptors");
    require(descriptor.artboards.size() == 1,
            "workspace descriptor should publish artboard surface descriptors");
    require(descriptor.open_surface_count == 2,
            "workspace descriptor should report the open surface count");
    require(descriptor.open_surfaces.size() == 2,
            "workspace descriptor should preserve open surface identities");
    require(descriptor.workspace_measurement_captured,
            "workspace descriptor should mark measurement semantics as captured");
    require(descriptor.workspace_view_state_captured,
            "workspace descriptor should mark view-state semantics as captured");
    require(descriptor.active_surface_valid,
            "workspace descriptor should report the active surface");
    require(descriptor.active_surface_kind == PublicationSurfaceKind::Artboard,
            "workspace descriptor should preserve the active surface kind");
    require(descriptor.active_surface_id == document->workspace()->active_surface().id,
            "workspace descriptor should preserve the active surface id");
    require(descriptor.workspace_mode == PublicationWorkspaceMode::Typography,
            "workspace descriptor should preserve the workspace mode");
    require(descriptor.workspace_approval_state == document->workspace()->approval_state(),
            "workspace descriptor should preserve workspace approval state");
    require(descriptor.workspace_delivery_state == document->workspace()->delivery_state(),
            "workspace descriptor should preserve workspace delivery state");
    require(!descriptor.show_bleed,
            "workspace descriptor should preserve bleed visibility");
    require(!descriptor.show_safe_area,
            "workspace descriptor should preserve safe-area visibility");
    require(!descriptor.show_rulers,
            "workspace descriptor should preserve ruler visibility");
    require(!descriptor.show_guides,
            "workspace descriptor should preserve guide visibility");
    require(!descriptor.snap_to_grid,
            "workspace descriptor should preserve snap visibility");
    require(descriptor.isolate_active_surface,
            "workspace descriptor should preserve active-surface isolation");
    require_close(descriptor.zoom,
                  document->workspace()->zoom(),
                  0.001f,
                  "workspace descriptor should preserve zoom");
    require_vec2_matches(descriptor.scroll,
                         document->workspace()->scroll(),
                         "workspace descriptor should preserve scroll");
    require_vec2_matches(descriptor.canvas_origin,
                         document->workspace()->canvas_origin(),
                         "workspace descriptor should preserve canvas origin");
    require(descriptor.modified,
            "workspace descriptor should preserve modified state");
    require(!descriptor.restore_on_launch,
            "workspace descriptor should preserve restore policy");
    require(descriptor.write_primary_copy,
            "workspace descriptor should preserve primary persistence policy");
    require(descriptor.project_bound,
            "workspace descriptor should report project binding");
    require(descriptor.workspace_project_bound,
            "workspace descriptor should report workspace project binding");
    require(descriptor.workspace_timeline_bound,
            "workspace descriptor should report workspace timeline binding");
    require(descriptor.workspace_history_bound,
            "workspace descriptor should report workspace history binding");
    require(descriptor.workspace_delivery_bound,
            "workspace descriptor should report workspace delivery binding");
    require(descriptor.workspace_project_id ==
                anchor_object_id_if_valid(document->workspace()->lifecycle_route().project),
            "workspace descriptor should preserve the exact workspace project anchor id");
    require(descriptor.workspace_timeline_id ==
                anchor_object_id_if_valid(document->workspace()->lifecycle_route().timeline),
            "workspace descriptor should preserve the exact workspace timeline anchor id");
    require(descriptor.workspace_history_id ==
                anchor_object_id_if_valid(document->workspace()->lifecycle_route().history),
            "workspace descriptor should preserve the exact workspace history anchor id");
    require(descriptor.workspace_delivery_id ==
                anchor_object_id_if_valid(document->workspace()->lifecycle_route().delivery),
            "workspace descriptor should preserve the exact workspace delivery anchor id");
    require_rule_grids_match(descriptor.rule_grids,
                             document->workspace()->rule_grids(),
                             "workspace descriptor should preserve rule grids");
    require_guides_match(descriptor.guides,
                         document->workspace()->guides(),
                         "workspace descriptor should preserve guides");
    require_baseline_grid_match(descriptor.baseline_grid,
                                document->workspace()->baseline_grid(),
                                "workspace descriptor should preserve baseline grid");
    require_page_descriptor_matches(descriptor.pages.front(),
                                    expected_page_descriptor(*document->page_at(0)),
                                    "workspace descriptor should preserve page formal geometry and governance");
    require_artboard_descriptor_matches(
        descriptor.artboards.front(),
        expected_artboard_descriptor(*document, *document->artboard_at(0)),
        "workspace descriptor should preserve artboard formal geometry and governance");

    const auto json = require_ok(
        PublicationWorkspaceBridge::serialize_descriptor_json(descriptor),
        "serializing publication workspace descriptor failed");
    const auto restored = require_ok(
        PublicationWorkspaceBridge::deserialize_descriptor_json(json),
        "deserializing publication workspace descriptor failed");
    require(restored.document_id == descriptor.document_id,
            "restored workspace descriptor should preserve the document id");
    require(restored.workspace_id == descriptor.workspace_id,
            "restored workspace descriptor should preserve the workspace id");
    require(restored.active_surface_id == descriptor.active_surface_id,
            "restored workspace descriptor should preserve the active surface id");
    require(restored.active_artboard_order == descriptor.active_artboard_order,
            "restored workspace descriptor should preserve the active artboard order");
    require(restored.open_surface_count == descriptor.open_surface_count,
            "restored workspace descriptor should preserve open surface counts");
    require(restored.open_surfaces.size() == descriptor.open_surfaces.size(),
            "restored workspace descriptor should preserve open surface identities");
    require(restored.page_count == descriptor.page_count,
            "restored workspace descriptor should preserve page counts");
    require(restored.artboard_count == descriptor.artboard_count,
            "restored workspace descriptor should preserve artboard counts");
    require(restored.pages.size() == descriptor.pages.size(),
            "restored workspace descriptor should preserve page descriptors");
    require(restored.artboards.size() == descriptor.artboards.size(),
            "restored workspace descriptor should preserve artboard descriptors");
    require(restored.workspace_measurement_captured,
            "restored workspace descriptor should preserve measurement capture state");
    require(restored.workspace_view_state_captured,
            "restored workspace descriptor should preserve view-state capture state");
    require(restored.workspace_approval_state == descriptor.workspace_approval_state,
            "restored workspace descriptor should preserve workspace approval state");
    require(restored.workspace_delivery_state == descriptor.workspace_delivery_state,
            "restored workspace descriptor should preserve workspace delivery state");
    require(restored.actor == descriptor.actor,
            "restored workspace descriptor should preserve actor");
    require_surface_identity_matches(restored.open_surfaces[0],
                                     descriptor.open_surfaces[0],
                                     "restored workspace descriptor should preserve the first open surface");
    require_surface_identity_matches(restored.open_surfaces[1],
                                     descriptor.open_surfaces[1],
                                     "restored workspace descriptor should preserve the second open surface");
    require_page_descriptor_matches(restored.pages.front(),
                                    descriptor.pages.front(),
                                    "restored workspace descriptor should preserve page formal descriptors");
    require_artboard_descriptor_matches(restored.artboards.front(),
                                        descriptor.artboards.front(),
                                        "restored workspace descriptor should preserve artboard formal descriptors");
    require_rule_grids_match(restored.rule_grids,
                             descriptor.rule_grids,
                             "restored workspace descriptor should preserve rule grids");
    require_guides_match(restored.guides,
                         descriptor.guides,
                         "restored workspace descriptor should preserve guides");
    require_baseline_grid_match(restored.baseline_grid,
                                descriptor.baseline_grid,
                                "restored workspace descriptor should preserve baseline grid");
    require_close(restored.zoom,
                  descriptor.zoom,
                  0.001f,
                  "restored workspace descriptor should preserve zoom");
    require_vec2_matches(restored.scroll,
                         descriptor.scroll,
                         "restored workspace descriptor should preserve scroll");
    require_vec2_matches(restored.canvas_origin,
                         descriptor.canvas_origin,
                         "restored workspace descriptor should preserve canvas origin");
    require(restored.workspace_project_bound == descriptor.workspace_project_bound,
            "restored workspace descriptor should preserve workspace project binding");
    require(restored.workspace_timeline_bound == descriptor.workspace_timeline_bound,
            "restored workspace descriptor should preserve workspace timeline binding");
    require(restored.workspace_history_bound == descriptor.workspace_history_bound,
            "restored workspace descriptor should preserve workspace history binding");
    require(restored.workspace_delivery_bound == descriptor.workspace_delivery_bound,
            "restored workspace descriptor should preserve workspace delivery binding");
    require(restored.workspace_project_id == descriptor.workspace_project_id,
            "restored workspace descriptor should preserve the exact workspace project anchor id");
    require(restored.workspace_timeline_id == descriptor.workspace_timeline_id,
            "restored workspace descriptor should preserve the exact workspace timeline anchor id");
    require(restored.workspace_history_id == descriptor.workspace_history_id,
            "restored workspace descriptor should preserve the exact workspace history anchor id");
    require(restored.workspace_delivery_id == descriptor.workspace_delivery_id,
            "restored workspace descriptor should preserve the exact workspace delivery anchor id");

    const auto entry = require_ok(
        PublicationWorkspaceBridge::make_workspace_entry(*document, options),
        "building publication workspace entry failed");
    require(entry.entry_id == document->id().raw(),
            "workspace entry should use the publication document id as entry id");
    require(entry.modified,
            "workspace entry should preserve the modified state");
    require(!entry.restore_on_launch,
            "workspace entry should preserve restore policy");
    require(!entry.metadata_json.empty(),
            "workspace entry should carry serialized metadata");

    const auto restored_options =
        PublicationWorkspaceBridge::restore_binding_options(entry);
    require(restored_options.primary_path == options.primary_path,
            "restored binding options should preserve the primary path");
    require(restored_options.recovery_path == options.recovery_path,
            "restored binding options should preserve the recovery path");
    require(restored_options.write_primary_copy,
            "restored binding options should preserve primary persistence");
    require(!restored_options.write_recovery_copy,
            "restored binding options should preserve recovery persistence");
}

void assert_surface_descriptor_roundtrip_preserves_surface_summary() {
    auto document = make_document("Surface Workspace Descriptor");
    configure_workspace_governance_state(document);

    const auto artboard = document->find_artboard_by_order(0);
    require(artboard != nullptr,
            "surface workspace descriptor smoke requires the first artboard");

    PublicationSurfaceWorkspaceBindingOptions options;
    options.primary_path = "publication_surface_descriptor_primary.json";
    options.recovery_path = "publication_surface_descriptor_recovery.json";
    options.actor = "surface-editor";
    options.modified = true;
    options.restore_on_launch = false;
    options.write_primary_copy = true;

    const auto surface = PublicationSurfaceRef::from_artboard(artboard->id());
    const auto descriptor = require_ok(
        PublicationWorkspaceBridge::describe_surface(*document, surface, options),
        "describing publication surface workspace failed");
    require(descriptor.document.document_id == document->id(),
            "surface workspace descriptor should preserve the owner document id");
    require(descriptor.surface_identity.kind == PublicationSurfaceKind::Artboard,
            "surface workspace descriptor should preserve the surface kind");
    require(descriptor.surface_identity.surface_id == artboard->id().raw(),
            "surface workspace descriptor should preserve the surface id");
    require(descriptor.surface_identity.artboard_order == artboard->order(),
            "surface workspace descriptor should preserve the artboard order");
    require(descriptor.workspace_surface_open,
            "surface workspace descriptor should preserve workspace open state");
    require(descriptor.workspace_surface_active,
            "surface workspace descriptor should preserve workspace active state");
    require(descriptor.revision == static_cast<i64>(artboard->version()),
            "surface workspace descriptor should preserve the surface revision");
    require(descriptor.modified,
            "surface workspace descriptor should preserve modified state");
    require(!descriptor.restore_on_launch,
            "surface workspace descriptor should preserve restore policy");
    require(descriptor.write_primary_copy,
            "surface workspace descriptor should preserve primary persistence policy");
    require_artboard_descriptor_matches(
        descriptor.document.artboards.front(),
        expected_artboard_descriptor(*document, *artboard),
        "surface workspace descriptor should preserve exact artboard formal descriptors");

    const auto json = require_ok(
        PublicationWorkspaceBridge::serialize_surface_descriptor_json(descriptor),
        "serializing publication surface workspace descriptor failed");
    const auto restored = require_ok(
        PublicationWorkspaceBridge::deserialize_surface_descriptor_json(json),
        "deserializing publication surface workspace descriptor failed");
    require(restored.document.document_id == descriptor.document.document_id,
            "restored surface workspace descriptor should preserve the owner document id");
    require_surface_identity_matches(restored.surface_identity,
                                     descriptor.surface_identity,
                                     "restored surface workspace descriptor should preserve surface identity");
    require(restored.workspace_surface_open == descriptor.workspace_surface_open,
            "restored surface workspace descriptor should preserve open state");
    require(restored.workspace_surface_active == descriptor.workspace_surface_active,
            "restored surface workspace descriptor should preserve active state");
    require_artboard_descriptor_matches(
        restored.document.artboards.front(),
        descriptor.document.artboards.front(),
        "restored surface workspace descriptor should preserve exact artboard descriptors");

    const auto entry = require_ok(
        PublicationWorkspaceBridge::make_surface_workspace_entry(*document, surface, options),
        "building publication surface workspace entry failed");
    require(entry.entry_id == artboard->id().raw(),
            "surface workspace entry should use the surface id as entry id");
    require(!entry.metadata_json.empty(),
            "surface workspace entry should carry serialized metadata");

    const auto restored_options =
        PublicationWorkspaceBridge::restore_surface_binding_options(entry);
    require(restored_options.primary_path == options.primary_path,
            "restored surface binding options should preserve the primary path");
    require(restored_options.recovery_path == options.recovery_path,
            "restored surface binding options should preserve the recovery path");
    require(restored_options.write_primary_copy,
            "restored surface binding options should preserve primary persistence");
    require(!restored_options.write_recovery_copy,
            "restored surface binding options should preserve recovery persistence");
}

void assert_sync_and_restore_document_use_workspace_entry_paths() {
    auto document = make_document("Primary Publication Snapshot");
    const std::string stem =
        "publication_workspace_bridge_smoke_" + StableId::generate().to_string();
    const std::string primary_path = stem + "_primary.json";
    const std::string recovery_path = stem + "_recovery.json";

    cleanup_file(primary_path);
    cleanup_file(recovery_path);

    require_ok(PublicationWorkspaceBridge::save_document(*document, primary_path),
               "saving primary publication snapshot failed");
    require_ok(document->set_name("Recovered Publication Snapshot"),
               "renaming publication document for recovery snapshot failed");
    require_ok(PublicationWorkspaceBridge::save_document(*document, recovery_path),
               "saving recovery publication snapshot failed");

    core::LifecycleKernel lifecycle;
    PublicationDocumentWorkspaceBindingOptions options;
    options.binding_key = "text.publication_document.smoke";
    options.primary_path = primary_path;
    options.recovery_path = recovery_path;
    options.modified = true;
    options.restore_on_launch = true;

    require_ok(PublicationWorkspaceBridge::sync_workspace(lifecycle, *document, options),
               "syncing publication workspace entry failed");

    const auto entry = lifecycle.workspace_entry(options.binding_key);
    require(entry.has_value(),
            "lifecycle kernel should store the publication workspace entry");
    require(entry->surface == "hola.text.publication_document",
            "workspace entry should publish the publication surface");
    require(entry->kind == "publication_document",
            "workspace entry should publish the publication workspace kind");

    const auto recovered_document = require_ok(
        PublicationWorkspaceBridge::restore_document(entry.value()),
        "restoring publication document from workspace entry failed");
    require(recovered_document->name() == "Recovered Publication Snapshot",
            "workspace restore should prefer the recovery path by default");

    const auto primary_document = require_ok(
        PublicationWorkspaceBridge::restore_document(entry.value(), false),
        "restoring publication document from primary workspace path failed");
    require(primary_document->name() == "Primary Publication Snapshot",
            "workspace restore should fall back to the primary path when requested");

    cleanup_file(primary_path);
    cleanup_file(recovery_path);
}

void assert_restore_document_accepts_descriptor_fallback_when_document_id_changes() {
    auto document = make_document("Descriptor Fallback Publication");
    const std::string path =
        "publication_workspace_bridge_descriptor_fallback_" +
        StableId::generate().to_string() + ".json";
    cleanup_file(path);

    PublicationDocumentWorkspaceBindingOptions options;
    options.primary_path = path;
    const auto entry = require_ok(
        PublicationWorkspaceBridge::make_workspace_entry(*document, options),
        "building publication workspace entry for descriptor fallback failed");

    auto json = require_ok(document->serialize_json(),
                           "serializing publication document for descriptor fallback failed");
    const std::string original_id = document->id().to_string();
    const std::string replacement_id = PublicationDocumentId::generate().to_string();
    json = replace_all_copy(std::move(json), original_id, replacement_id);
    require_ok(io::write_text_file(path, json),
               "writing descriptor fallback publication snapshot failed");

    const auto restored = require_ok(
        PublicationWorkspaceBridge::restore_document(entry, false),
        "restoring publication document through descriptor fallback failed");
    require(restored->id().to_string() == replacement_id,
            "descriptor fallback should accept the persisted publication snapshot even when the document id changes");
    require(restored->workspace() != nullptr &&
                restored->workspace()->id() == document->workspace()->id(),
            "descriptor fallback should preserve workspace identity checks");

    cleanup_file(path);
}

void assert_restore_document_accepts_page_surface_fallback_when_workspace_and_page_ids_change() {
    auto document = make_document("Page Surface Descriptor Fallback");

    PublicationPageSpec chapter_spec;
    chapter_spec.name = "Chapter";
    auto chapter_page = require_ok(document->add_page(chapter_spec),
                                   "adding chapter page for descriptor fallback failed");
    require_ok(chapter_page->set_page_number(12),
               "setting chapter page number for descriptor fallback failed");
    require_ok(chapter_page->set_section_index(3),
               "setting chapter page section for descriptor fallback failed");
    require_ok(document->workspace()->set_active_surface(
                   PublicationSurfaceRef::from_page(chapter_page->id())),
               "setting active page surface for descriptor fallback failed");

    const std::string path =
        "publication_workspace_bridge_page_surface_fallback_" +
        StableId::generate().to_string() + ".json";
    cleanup_file(path);

    PublicationDocumentWorkspaceBindingOptions options;
    options.primary_path = path;
    const auto entry = require_ok(
        PublicationWorkspaceBridge::make_workspace_entry(*document, options),
        "building page-surface publication workspace entry failed");

    auto json = require_ok(document->serialize_json(),
                           "serializing publication document for page-surface fallback failed");
    const std::string replacement_workspace_id = PublicationWorkspaceId::generate().to_string();
    const std::string replacement_page_id = PublicationPageId::generate().to_string();
    json = replace_all_copy(std::move(json),
                            document->workspace()->id().to_string(),
                            replacement_workspace_id);
    json = replace_all_copy(std::move(json),
                            chapter_page->id().to_string(),
                            replacement_page_id);
    require_ok(io::write_text_file(path, json),
               "writing page-surface descriptor fallback publication snapshot failed");

    const auto restored = require_ok(
        PublicationWorkspaceBridge::restore_document(entry, false),
        "restoring publication document through page-surface descriptor fallback failed");
    require(restored->workspace() != nullptr &&
                restored->workspace()->id().to_string() == replacement_workspace_id,
            "page-surface descriptor fallback should accept workspace id drift");
    const auto restored_page = restored->find_page_by_number(12, 3);
    require(restored_page != nullptr &&
                restored_page->id().to_string() == replacement_page_id,
            "page-surface descriptor fallback should preserve page lookup by semantic identity");
    require(restored->workspace()->active_surface().kind == PublicationSurfaceKind::Page &&
                restored->workspace()->active_surface().id == restored_page->id().raw(),
            "page-surface descriptor fallback should keep the semantic active page surface");

    cleanup_file(path);
}

void assert_restore_document_accepts_artboard_surface_fallback_when_workspace_and_artboard_ids_change() {
    auto document = make_document("Artboard Surface Descriptor Fallback");

    PublicationArtboardSpec appendix_spec;
    appendix_spec.name = "Appendix Poster";
    appendix_spec.frame = {320.0f, 40.0f, 360.0f, 420.0f};
    auto appendix_artboard = require_ok(document->add_artboard(appendix_spec),
                                        "adding appendix artboard for descriptor fallback failed");
    require_ok(document->workspace()->set_active_surface(
                   PublicationSurfaceRef::from_artboard(appendix_artboard->id())),
               "setting active artboard surface for descriptor fallback failed");

    const std::string path =
        "publication_workspace_bridge_artboard_surface_fallback_" +
        StableId::generate().to_string() + ".json";
    cleanup_file(path);

    PublicationDocumentWorkspaceBindingOptions options;
    options.primary_path = path;
    const auto entry = require_ok(
        PublicationWorkspaceBridge::make_workspace_entry(*document, options),
        "building artboard-surface publication workspace entry failed");

    auto json = require_ok(document->serialize_json(),
                           "serializing publication document for artboard-surface fallback failed");
    const std::string replacement_workspace_id = PublicationWorkspaceId::generate().to_string();
    const std::string replacement_artboard_id = PublicationArtboardId::generate().to_string();
    json = replace_all_copy(std::move(json),
                            document->workspace()->id().to_string(),
                            replacement_workspace_id);
    json = replace_all_copy(std::move(json),
                            appendix_artboard->id().to_string(),
                            replacement_artboard_id);
    require_ok(io::write_text_file(path, json),
               "writing artboard-surface descriptor fallback publication snapshot failed");

    const auto restored = require_ok(
        PublicationWorkspaceBridge::restore_document(entry, false),
        "restoring publication document through artboard-surface descriptor fallback failed");
    require(restored->workspace() != nullptr &&
                restored->workspace()->id().to_string() == replacement_workspace_id,
            "artboard-surface descriptor fallback should accept workspace id drift");
    const auto restored_artboard = restored->find_artboard_by_order(1);
    require(restored_artboard != nullptr &&
                restored_artboard->id().to_string() == replacement_artboard_id,
            "artboard-surface descriptor fallback should preserve artboard lookup by order identity");
    require(restored->workspace()->active_surface().kind == PublicationSurfaceKind::Artboard &&
                restored->workspace()->active_surface().id == restored_artboard->id().raw(),
            "artboard-surface descriptor fallback should keep the semantic active artboard surface");

    cleanup_file(path);
}

void assert_restore_document_accepts_template_binding_descriptor_fallback_when_template_ids_change() {
    auto fixture = make_template_bound_documents("Template Descriptor Fallback Publication",
                                                 "Template Descriptor Fallback Source");
    const std::string path =
        "publication_workspace_bridge_template_binding_descriptor_fallback_" +
        StableId::generate().to_string() + ".json";
    cleanup_file(path);

    PublicationDocumentWorkspaceBindingOptions options;
    options.primary_path = path;
    auto entry = require_ok(
        PublicationWorkspaceBridge::make_workspace_entry(*fixture.formal_document, options),
        "building publication workspace entry for template-binding descriptor fallback failed");
    require_ok(PublicationWorkspaceBridge::save_document(*fixture.formal_document, path),
               "writing template-binding descriptor fallback publication snapshot failed");
    entry = with_stale_descriptor_template_binding_ids(std::move(entry));

    const auto restored = require_ok(
        PublicationWorkspaceBridge::restore_document(entry, false),
        "restoring publication document through template-binding descriptor fallback failed");
    require(restored->id() == fixture.formal_document->id(),
            "template-binding descriptor fallback should keep the publication document id");
    require(restored->template_governance().template_document_id ==
                fixture.formal_document->template_governance().template_document_id,
            "template-binding descriptor fallback should preserve the current template document binding");
    require(restored->workspace() != nullptr,
            "template-binding descriptor fallback should restore the document workspace");
    require(restored->workspace()->template_source_id() ==
                fixture.formal_document->workspace()->template_source_id(),
            "template-binding descriptor fallback should preserve the current workspace template source");

    cleanup_file(path);
}

void assert_restore_document_rejects_descriptor_conflicts() {
    auto expected_document = make_document("Expected Publication");
    auto conflicting_document = make_document("Conflicting Publication");
    const std::string path =
        "publication_workspace_bridge_descriptor_conflict_" +
        StableId::generate().to_string() + ".json";
    cleanup_file(path);

    PublicationDocumentWorkspaceBindingOptions options;
    options.primary_path = path;
    const auto entry = require_ok(
        PublicationWorkspaceBridge::make_workspace_entry(*expected_document, options),
        "building publication workspace entry for descriptor conflict failed");

    require_ok(PublicationWorkspaceBridge::save_document(*conflicting_document, path),
               "saving conflicting publication snapshot failed");
    const auto restored = PublicationWorkspaceBridge::restore_document(entry, false);
    require(!restored.ok(),
            "restoring a conflicting publication snapshot should fail");
    require(restored.error().code() == StatusCode::FailedPrecondition,
            "conflicting publication snapshot restore should report failed precondition");

    cleanup_file(path);
}

void assert_restore_document_rejects_open_surface_descriptor_conflicts() {
    auto expected_document = make_document("Expected Open Surface Publication");
    auto conflicting_document = make_document("Conflicting Open Surface Publication");
    conflicting_document->set_project_id(expected_document->project_id());
    configure_open_surface_sequence(expected_document, true);
    configure_open_surface_sequence(conflicting_document, false);

    const std::string path =
        "publication_workspace_bridge_open_surface_conflict_" +
        StableId::generate().to_string() + ".json";
    cleanup_file(path);

    PublicationDocumentWorkspaceBindingOptions options;
    options.primary_path = path;
    const auto entry = require_ok(
        PublicationWorkspaceBridge::make_workspace_entry(*expected_document, options),
        "building publication workspace entry for open-surface descriptor conflict failed");

    require_ok(PublicationWorkspaceBridge::save_document(*conflicting_document, path),
               "saving conflicting open-surface publication snapshot failed");
    const auto restored = PublicationWorkspaceBridge::restore_document(entry, false);
    require(!restored.ok(),
            "restoring a publication snapshot with conflicting open surfaces should fail");
    require(restored.error().code() == StatusCode::FailedPrecondition,
            "conflicting open-surface restore should report failed precondition");

    cleanup_file(path);
}

void assert_restore_document_rejects_surface_descriptor_contract_conflicts() {
    auto expected_document = make_document("Expected Surface Contract Publication");
    auto conflicting_document = make_document("Conflicting Surface Contract Publication");
    conflicting_document->set_project_id(expected_document->project_id());

    configure_surface_descriptor_variant(conflicting_document,
                                         {34.0f, 28.0f, 180.0f, 246.0f},
                                         geo::LayoutInsets::uniform(7.0f),
                                         geo::LayoutInsets::uniform(15.0f),
                                         {120.0f, 42.0f, 336.0f, 468.0f},
                                         geo::LayoutInsets::uniform(4.0f),
                                         geo::LayoutInsets::uniform(10.0f));

    const std::string path =
        "publication_workspace_bridge_surface_descriptor_conflict_" +
        StableId::generate().to_string() + ".json";
    cleanup_file(path);

    PublicationDocumentWorkspaceBindingOptions options;
    options.primary_path = path;
    const auto entry = require_ok(
        PublicationWorkspaceBridge::make_workspace_entry(*expected_document, options),
        "building publication workspace entry for surface-descriptor conflict failed");

    require_ok(PublicationWorkspaceBridge::save_document(*conflicting_document, path),
               "saving conflicting surface-descriptor publication snapshot failed");
    const auto restored = PublicationWorkspaceBridge::restore_document(entry, false);
    require(!restored.ok(),
            "restoring a publication snapshot with conflicting page and artboard contracts should fail");
    require(restored.error().code() == StatusCode::FailedPrecondition,
            "conflicting surface-descriptor restore should report failed precondition");

    cleanup_file(path);
}

void assert_restore_document_rejects_governance_state_conflicts() {
    auto expected_document = make_document("Governance Conflict Publication");
    auto conflicting_document = make_document("Governance Conflict Publication");
    conflicting_document->set_project_id(expected_document->project_id());
    conflicting_document->set_approval_state(effects::ApprovalState::Approved);
    require_ok(conflicting_document->set_delivery_state(PublicationDeliveryState::Published),
               "setting conflicting publication governance delivery state failed");

    const std::string path =
        "publication_workspace_bridge_governance_conflict_" +
        StableId::generate().to_string() + ".json";
    cleanup_file(path);

    PublicationDocumentWorkspaceBindingOptions options;
    options.primary_path = path;
    const auto entry = require_ok(
        PublicationWorkspaceBridge::make_workspace_entry(*expected_document, options),
        "building publication workspace entry for governance conflict failed");

    require_ok(PublicationWorkspaceBridge::save_document(*conflicting_document, path),
               "saving conflicting governance-state publication snapshot failed");
    const auto restored = PublicationWorkspaceBridge::restore_document(entry, false);
    require(!restored.ok(),
            "restoring a publication snapshot with conflicting document governance should fail");
    require(restored.error().code() == StatusCode::FailedPrecondition,
            "conflicting document-governance restore should report failed precondition");

    cleanup_file(path);
}

void assert_restore_document_rejects_workspace_contract_conflicts() {
    auto expected_document = make_document("Workspace Contract Conflict Publication");
    auto conflicting_document = make_document("Workspace Contract Conflict Publication");
    conflicting_document->set_project_id(expected_document->project_id());
    require(conflicting_document->workspace() != nullptr,
            "workspace-contract restore smoke requires the conflicting document workspace");

    conflicting_document->workspace()->set_mode(PublicationWorkspaceMode::Layout);
    conflicting_document->workspace()->set_show_pages(false);
    conflicting_document->workspace()->set_show_artboards(false);
    conflicting_document->workspace()->set_show_bleed(true);
    conflicting_document->workspace()->set_show_safe_area(true);
    conflicting_document->workspace()->set_show_rulers(true);
    conflicting_document->workspace()->set_show_guides(true);
    conflicting_document->workspace()->set_snap_to_grid(true);
    conflicting_document->workspace()->set_isolate_active_surface(false);
    conflicting_document->workspace()->set_approval_state(effects::ApprovalState::InReview);
    require_ok(conflicting_document->workspace()->set_delivery_state(
                   PublicationDeliveryState::ReadyForDelivery),
               "setting conflicting workspace-contract delivery state failed");

    node::ObjectLifecycleRoute workspace_route;
    workspace_route.project = node::make_internal_anchor(node::ObjectKind::Project,
                                                         expected_document->project_id().raw(),
                                                         "hola.test.publication_project");
    workspace_route.timeline = node::make_internal_anchor(node::ObjectKind::Timeline,
                                                          StableId::generate(),
                                                          "hola.test.publication_timeline");
    workspace_route.history = node::make_internal_anchor(node::ObjectKind::HistoryRecord,
                                                         StableId::generate(),
                                                         "hola.test.publication_history");
    workspace_route.delivery = node::make_internal_anchor(node::ObjectKind::DeliveryPackage,
                                                          StableId::generate(),
                                                          "hola.test.publication_delivery");
    conflicting_document->workspace()->set_lifecycle_route(workspace_route);

    const std::string path =
        "publication_workspace_bridge_workspace_contract_conflict_" +
        StableId::generate().to_string() + ".json";
    cleanup_file(path);

    PublicationDocumentWorkspaceBindingOptions options;
    options.primary_path = path;
    const auto entry = require_ok(
        PublicationWorkspaceBridge::make_workspace_entry(*expected_document, options),
        "building publication workspace entry for workspace-contract conflict failed");

    require_ok(PublicationWorkspaceBridge::save_document(*conflicting_document, path),
               "saving conflicting workspace-contract publication snapshot failed");
    const auto restored = PublicationWorkspaceBridge::restore_document(entry, false);
    require(!restored.ok(),
            "restoring a publication snapshot with conflicting workspace contract should fail");
    require(restored.error().code() == StatusCode::FailedPrecondition,
            "conflicting workspace-contract restore should report failed precondition");

    cleanup_file(path);
}

void assert_restore_document_rejects_workspace_view_state_conflicts() {
    auto expected_document = make_document("Workspace View Conflict Publication");
    auto conflicting_document = make_document("Workspace View Conflict Publication");
    conflicting_document->set_project_id(expected_document->project_id());

    configure_workspace_view_state(expected_document,
                                   1.85f,
                                   {54.0f, -32.0f},
                                   {-210.0f, 88.0f});
    configure_workspace_view_state(conflicting_document,
                                   0.90f,
                                   {12.0f, 16.0f},
                                   {-24.0f, 12.0f});

    const std::string path =
        "publication_workspace_bridge_workspace_view_state_conflict_" +
        StableId::generate().to_string() + ".json";
    cleanup_file(path);

    PublicationDocumentWorkspaceBindingOptions options;
    options.primary_path = path;
    const auto entry = require_ok(
        PublicationWorkspaceBridge::make_workspace_entry(*expected_document, options),
        "building publication workspace entry for workspace-view conflict failed");

    require_ok(PublicationWorkspaceBridge::save_document(*conflicting_document, path),
               "saving conflicting workspace-view publication snapshot failed");
    const auto restored = PublicationWorkspaceBridge::restore_document(entry, false);
    require(!restored.ok(),
            "restoring a publication snapshot with conflicting workspace view state should fail");
    require(restored.error().code() == StatusCode::FailedPrecondition,
            "conflicting workspace-view restore should report failed precondition");

    cleanup_file(path);
}

void assert_sync_connected_workspace_registers_document_in_database() {
    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);
    core::LifecycleKernel lifecycle;

    auto document = make_document("Connected Publication Workspace");
    PublicationDocumentWorkspaceBindingOptions options;
    options.binding_key = "text.publication_document.connected_smoke";
    options.display_name = "Connected Publication Workspace";
    options.modified = true;

    require_ok(PublicationWorkspaceBridge::sync_connected_workspace(
                   lifecycle,
                   database,
                   document,
                   options),
               "syncing connected publication workspace failed");

    require(database.contains(document->id()),
            "connected workspace sync should connect the publication document to the database");
    require(database.find_document(document->id()) == document,
            "connected workspace sync should keep the provided publication document instance");
    require(database.find_owner_document(document->workspace()->id().raw()) == document,
            "connected workspace sync should publish workspace ownership through the database");

    const auto project_documents = require_ok(
        database.documents_for_project(document->project_id()),
        "querying project documents after connected workspace sync failed");
    require(project_documents.size() == 1 && project_documents.front() == document->id(),
            "connected workspace sync should index the document under its project");

    const auto entry = lifecycle.workspace_entry(options.binding_key);
    require(entry.has_value(),
            "connected workspace sync should store a lifecycle workspace entry");
    require(entry->entry_id == document->id().raw(),
            "connected workspace sync should keep the publication document id in the workspace entry");
}

void assert_restore_connected_document_falls_back_to_connected_database_document() {
    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);

    auto document = make_document("Connected Publication Fallback");
    PublicationDocumentWorkspaceBindingOptions options;
    options.primary_path =
        "publication_workspace_bridge_connected_missing_" +
        StableId::generate().to_string() + ".json";
    cleanup_file(options.primary_path);

    const auto entry = require_ok(
        PublicationWorkspaceBridge::make_workspace_entry(*document, options),
        "building connected publication workspace entry failed");
    require_ok(database.connect_document(document),
               "connecting publication document before restore fallback failed");

    const auto restored = require_ok(
        PublicationWorkspaceBridge::restore_connected_document(entry, database, false),
        "restoring connected publication document through database fallback failed");
    require(restored == document,
            "connected publication restore should fall back to the already connected database document");
}

void assert_restore_connected_document_uses_descriptor_fallback_when_entry_id_is_stale() {
    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);

    auto document = make_document("Connected Publication Descriptor Lookup");
    PublicationDocumentWorkspaceBindingOptions options;
    options.primary_path =
        "publication_workspace_bridge_connected_descriptor_lookup_" +
        StableId::generate().to_string() + ".json";
    cleanup_file(options.primary_path);

    auto entry = require_ok(
        PublicationWorkspaceBridge::make_workspace_entry(*document, options),
        "building connected publication workspace entry for stale-id fallback failed");
    require_ok(database.connect_document(document),
               "connecting publication document before stale-id fallback restore failed");
    entry.entry_id = PublicationDocumentId::generate().raw();

    const auto restored = require_ok(
        PublicationWorkspaceBridge::restore_connected_document(entry, database, false),
        "restoring connected publication document through descriptor-based fallback failed");
    require(restored == document,
            "descriptor-based connected restore should recover the workspace owner even when the entry id is stale");

    cleanup_file(options.primary_path);
}

void assert_restore_connected_surface_prefers_page_anchor_match_when_ids_are_stale() {
    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);

    auto first_document = make_document();
    auto second_document = make_document();
    second_document->set_project_id(first_document->project_id());
    configure_workspace_governance_state(first_document);
    configure_workspace_governance_state(second_document);

    const bool first_scans_before_second = first_document->id() < second_document->id();
    auto conflicting_document = first_scans_before_second ? first_document : second_document;
    auto expected_document = first_scans_before_second ? second_document : first_document;
    const auto expected_page = expected_document->find_page_by_number(1, 0);
    require(expected_page != nullptr,
            "connected surface restore smoke requires the first page");

    require_ok(database.connect_document(conflicting_document),
               "connecting conflicting publication before connected surface restore failed");
    require_ok(database.connect_document(expected_document),
               "connecting expected publication before connected surface restore failed");

    auto entry = require_ok(
        PublicationWorkspaceBridge::make_surface_workspace_entry(
            *expected_document,
            PublicationSurfaceRef::from_page(expected_page->id())),
        "building connected publication surface workspace entry failed");
    entry = with_stale_surface_workspace_descriptor_ids(std::move(entry));

    const auto restored = require_ok(
        PublicationWorkspaceBridge::restore_connected_surface(entry, database, false),
        "restoring connected publication surface workspace failed");
    require(restored.document == expected_document,
            "connected surface restore should recover the document whose page anchor ids match the descriptor");
    require(restored.surface.kind == PublicationSurfaceKind::Page,
            "connected surface restore should preserve the page surface kind");
    require(restored.surface.id == expected_page->id().raw(),
            "connected surface restore should recover the expected page id");
    require(restored.page() != nullptr && restored.page()->id() == expected_page->id(),
            "connected surface restore should resolve the expected page object");
    require(restored.document->workspace() != nullptr,
            "connected surface restore should keep the owner workspace available");
    require(restored.document->workspace()->active_surface().kind == PublicationSurfaceKind::Page &&
                restored.document->workspace()->active_surface().id == expected_page->id().raw(),
            "connected surface restore should focus the restored page inside the workspace");
}

void assert_restore_connected_document_rejects_surface_descriptor_project_scan_conflicts() {
    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);

    auto expected_document = make_document("Expected Connected Surface Contract");
    auto conflicting_document = make_document("Conflicting Connected Surface Contract");
    conflicting_document->set_project_id(expected_document->project_id());
    configure_surface_descriptor_variant(conflicting_document,
                                         {26.0f, 18.0f, 194.0f, 240.0f},
                                         geo::LayoutInsets::uniform(5.0f),
                                         geo::LayoutInsets::uniform(11.0f),
                                         {88.0f, 24.0f, 352.0f, 440.0f},
                                         geo::LayoutInsets::uniform(3.0f),
                                         geo::LayoutInsets::uniform(8.0f));

    PublicationDocumentWorkspaceBindingOptions options;
    options.primary_path =
        "publication_workspace_bridge_connected_surface_descriptor_conflict_" +
        StableId::generate().to_string() + ".json";
    cleanup_file(options.primary_path);

    auto entry = require_ok(
        PublicationWorkspaceBridge::make_workspace_entry(*expected_document, options),
        "building connected publication workspace entry for surface-descriptor project-scan conflict failed");
    entry.entry_id = PublicationDocumentId::generate().raw();

    require_ok(database.connect_document(conflicting_document),
               "connecting conflicting surface-descriptor publication before project-scan conflict failed");

    const auto restored =
        PublicationWorkspaceBridge::restore_connected_document(entry, database, false);
    require(!restored.ok(),
            "connected publication restore should fail when only project-scan candidates conflict with page and artboard contracts");

    cleanup_file(options.primary_path);
}

void assert_restore_connected_document_replaces_stale_database_document_on_descriptor_fallback() {
    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);

    auto document = make_document("Connected Descriptor Fallback Publication");
    const std::string path =
        "publication_workspace_bridge_connected_descriptor_fallback_" +
        StableId::generate().to_string() + ".json";
    cleanup_file(path);

    PublicationDocumentWorkspaceBindingOptions options;
    options.primary_path = path;
    const auto entry = require_ok(
        PublicationWorkspaceBridge::make_workspace_entry(*document, options),
        "building connected publication workspace entry for descriptor fallback failed");
    require_ok(database.connect_document(document),
               "connecting original publication document before descriptor fallback restore failed");

    auto json = require_ok(
        document->serialize_json(),
        "serializing publication document for connected descriptor fallback failed");
    const std::string replacement_id = PublicationDocumentId::generate().to_string();
    json = replace_all_copy(std::move(json), document->id().to_string(), replacement_id);
    require_ok(io::write_text_file(path, json),
               "writing connected descriptor fallback publication snapshot failed");

    const auto restored = require_ok(
        PublicationWorkspaceBridge::restore_connected_document(entry, database, false),
        "restoring connected publication document through descriptor fallback failed");
    require(restored->id().to_string() == replacement_id,
            "connected descriptor fallback should restore the replacement publication document id");
    require(!database.contains(document->id()),
            "connected descriptor fallback should evict the stale database document");
    require(database.contains(restored->id()),
            "connected descriptor fallback should connect the restored publication document");
    require(database.find_document(restored->id()) == restored,
            "connected descriptor fallback should keep the restored publication document instance");
    require(database.find_owner_document(document->workspace()->id().raw()) == restored,
            "connected descriptor fallback should transfer workspace ownership to the restored document");

    const auto project_documents = require_ok(
        database.documents_for_project(document->project_id()),
        "querying project documents after connected descriptor fallback restore failed");
    require(project_documents.size() == 1 && project_documents.front() == restored->id(),
            "connected descriptor fallback should keep project indexing on the restored document");

    cleanup_file(path);
}

void assert_restore_connected_document_accepts_template_binding_project_scan_when_template_ids_are_stale() {
    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);

    auto expected_fixture = make_template_bound_documents(
        "Connected Template Binding Fallback Publication",
        "Connected Template Binding Fallback Source");
    auto conflicting_document = make_document("Connected Template Binding Local Publication");
    conflicting_document->set_project_id(expected_fixture.formal_document->project_id());

    require_ok(database.connect_document(conflicting_document),
               "connecting conflicting local publication before template-binding fallback failed");
    require_ok(database.connect_document(expected_fixture.formal_document),
               "connecting expected template-bound publication before template-binding fallback failed");

    PublicationDocumentWorkspaceBindingOptions options;
    options.primary_path =
        "publication_workspace_bridge_connected_template_binding_missing_" +
        StableId::generate().to_string() + ".json";
    cleanup_file(options.primary_path);

    auto entry = require_ok(
        PublicationWorkspaceBridge::make_workspace_entry(*expected_fixture.formal_document, options),
        "building connected publication workspace entry for template-binding project-scan fallback failed");
    entry.entry_id = PublicationDocumentId::generate().raw();
    entry = with_stale_descriptor_document_id(std::move(entry));
    entry = with_stale_descriptor_workspace_id(std::move(entry));
    entry = with_stale_descriptor_template_binding_ids(std::move(entry));

    const auto restored = require_ok(
        PublicationWorkspaceBridge::restore_connected_document(entry, database, false),
        "restoring connected publication document with stale template-binding descriptor ids failed");
    require(restored == expected_fixture.formal_document,
            "connected restore should recover the template-bound publication through project-scan fallback when template ids are stale");

    cleanup_file(options.primary_path);
}

void assert_restore_connected_document_prefers_document_revision_match_when_ids_are_stale() {
    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);

    auto first_document = make_document("Document Revision Project Scan");
    auto second_document = make_document("Document Revision Project Scan");
    second_document->set_project_id(first_document->project_id());

    const bool first_scans_before_second = first_document->id() < second_document->id();
    auto conflicting_document = first_scans_before_second ? first_document : second_document;
    auto expected_document = first_scans_before_second ? second_document : first_document;

    touch_document_revision_without_descriptor_drift(expected_document);

    require_ok(database.connect_document(conflicting_document),
               "connecting conflicting publication document before revision project-scan fallback failed");
    require_ok(database.connect_document(expected_document),
               "connecting expected publication document before revision project-scan fallback failed");

    auto entry = require_ok(
        PublicationWorkspaceBridge::make_workspace_entry(*expected_document),
        "building revision project-scan workspace entry failed");
    entry.entry_id = PublicationDocumentId::generate().raw();
    entry = with_stale_descriptor_workspace_id(std::move(entry));
    entry = with_stale_descriptor_document_id(std::move(entry));

    const auto restored = require_ok(
        PublicationWorkspaceBridge::restore_connected_document(entry, database, false),
        "restoring connected publication document with revision project-scan fallback failed");
    require(restored == expected_document,
            "project-scan fallback should prefer the document whose persisted revision matches the workspace descriptor when ids are stale");
}

void assert_restore_connected_document_prefers_surface_descriptor_match_when_ids_are_stale() {
    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);

    auto first_document = make_document("Surface Descriptor Project Scan");
    auto second_document = make_document("Surface Descriptor Project Scan");
    second_document->set_project_id(first_document->project_id());

    configure_open_surface_sequence(first_document, true);
    configure_open_surface_sequence(second_document, true);

    const bool first_scans_before_second = first_document->id() < second_document->id();
    auto conflicting_document = first_scans_before_second ? first_document : second_document;
    auto expected_document = first_scans_before_second ? second_document : first_document;

    configure_surface_descriptor_variant(expected_document,
                                         {12.0f, 24.0f, 220.0f, 308.0f},
                                         {4.0f, 5.0f, 6.0f, 7.0f},
                                         {9.0f, 10.0f, 11.0f, 12.0f},
                                         {-60.0f, -12.0f, 460.0f, 620.0f},
                                         {7.0f, 8.0f, 9.0f, 10.0f},
                                         {13.0f, 14.0f, 15.0f, 16.0f});
    configure_surface_descriptor_variant(conflicting_document,
                                         {5.0f, 15.0f, 188.0f, 280.0f},
                                         {1.0f, 2.0f, 3.0f, 4.0f},
                                         {6.0f, 7.0f, 8.0f, 9.0f},
                                         {-24.0f, 8.0f, 360.0f, 520.0f},
                                         {2.0f, 3.0f, 4.0f, 5.0f},
                                         {10.0f, 11.0f, 12.0f, 13.0f});

    require_ok(database.connect_document(conflicting_document),
               "connecting conflicting publication document before surface-descriptor project-scan fallback failed");
    require_ok(database.connect_document(expected_document),
               "connecting expected publication document before surface-descriptor project-scan fallback failed");

    auto entry = require_ok(
        PublicationWorkspaceBridge::make_workspace_entry(*expected_document),
        "building surface-descriptor project-scan workspace entry failed");
    entry.entry_id = PublicationDocumentId::generate().raw();
    entry = with_stale_descriptor_workspace_id(std::move(entry));
    entry = with_stale_descriptor_document_id(std::move(entry));

    const auto restored = require_ok(
        PublicationWorkspaceBridge::restore_connected_document(entry, database, false),
        "restoring connected publication document with surface-descriptor project-scan fallback failed");
    require(restored == expected_document,
            "project-scan fallback should prefer the document whose page and artboard surface descriptors match the workspace descriptor");
}

void assert_restore_connected_surface_prefers_page_revision_match_when_document_scores_tie() {
    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);

    auto first_document = make_document("Surface Page Revision Project Scan");
    auto second_document = make_document("Surface Page Revision Project Scan");
    second_document->set_project_id(first_document->project_id());

    const bool first_scans_before_second = first_document->id() < second_document->id();
    auto conflicting_document = first_scans_before_second ? first_document : second_document;
    auto expected_document = first_scans_before_second ? second_document : first_document;

    touch_page_revision_without_descriptor_drift(expected_document);
    touch_artboard_revision_without_descriptor_drift(conflicting_document);

    const auto expected_page = expected_document->find_page_by_number(1, 0);
    require(expected_page != nullptr,
            "connected surface revision smoke requires the first page");

    require_ok(database.connect_document(conflicting_document),
               "connecting conflicting publication document before page-revision surface restore failed");
    require_ok(database.connect_document(expected_document),
               "connecting expected publication document before page-revision surface restore failed");

    auto entry = require_ok(
        PublicationWorkspaceBridge::make_surface_workspace_entry(
            *expected_document,
            PublicationSurfaceRef::from_page(expected_page->id())),
        "building page-revision publication surface workspace entry failed");
    entry = with_stale_surface_workspace_descriptor_ids(std::move(entry));

    const auto restored = require_ok(
        PublicationWorkspaceBridge::restore_connected_surface(entry, database, false),
        "restoring connected publication page surface workspace failed");
    require(restored.document == expected_document,
            "connected surface restore should prefer the document whose page revision matches the surface descriptor when document scores tie");
    require(restored.surface.kind == PublicationSurfaceKind::Page,
            "connected page surface revision restore should preserve the page surface kind");
    require(restored.surface.id == expected_page->id().raw(),
            "connected page surface revision restore should recover the expected page id");
    require(restored.page() != nullptr && restored.page()->id() == expected_page->id(),
            "connected page surface revision restore should resolve the expected page object");
}

void assert_restore_connected_surface_prefers_artboard_revision_match_when_document_scores_tie() {
    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);

    auto first_document = make_document("Surface Artboard Revision Project Scan");
    auto second_document = make_document("Surface Artboard Revision Project Scan");
    second_document->set_project_id(first_document->project_id());

    const bool first_scans_before_second = first_document->id() < second_document->id();
    auto conflicting_document = first_scans_before_second ? first_document : second_document;
    auto expected_document = first_scans_before_second ? second_document : first_document;

    touch_artboard_revision_without_descriptor_drift(expected_document);
    touch_page_revision_without_descriptor_drift(conflicting_document);

    const auto expected_artboard = expected_document->find_artboard_by_order(0);
    require(expected_artboard != nullptr,
            "connected artboard surface revision smoke requires the first artboard");

    require_ok(database.connect_document(conflicting_document),
               "connecting conflicting publication document before artboard-revision surface restore failed");
    require_ok(database.connect_document(expected_document),
               "connecting expected publication document before artboard-revision surface restore failed");

    auto entry = require_ok(
        PublicationWorkspaceBridge::make_surface_workspace_entry(
            *expected_document,
            PublicationSurfaceRef::from_artboard(expected_artboard->id())),
        "building artboard-revision publication surface workspace entry failed");
    entry = with_stale_surface_workspace_descriptor_ids(std::move(entry));

    const auto restored = require_ok(
        PublicationWorkspaceBridge::restore_connected_surface(entry, database, false),
        "restoring connected publication artboard surface workspace failed");
    require(restored.document == expected_document,
            "connected surface restore should prefer the document whose artboard revision matches the surface descriptor when document scores tie");
    require(restored.surface.kind == PublicationSurfaceKind::Artboard,
            "connected artboard surface revision restore should preserve the artboard surface kind");
    require(restored.surface.id == expected_artboard->id().raw(),
            "connected artboard surface revision restore should recover the expected artboard id");
    require(restored.artboard() != nullptr &&
                restored.artboard()->id() == expected_artboard->id(),
            "connected artboard surface revision restore should resolve the expected artboard object");
}

void assert_restore_connected_document_prefers_open_surface_semantic_match_during_project_scan() {
    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);

    auto first_document = make_document("Project Scan Open Surface A");
    auto second_document = make_document("Project Scan Open Surface B");
    second_document->set_project_id(first_document->project_id());
    configure_open_surface_sequence(first_document, true);
    configure_open_surface_sequence(second_document, false);

    const bool first_scans_before_second = first_document->id() < second_document->id();
    auto expected_document = first_scans_before_second ? second_document : first_document;
    auto conflicting_document = first_scans_before_second ? first_document : second_document;

    require_ok(database.connect_document(conflicting_document),
               "connecting conflicting open-surface publication before project-scan fallback failed");
    require_ok(database.connect_document(expected_document),
               "connecting expected open-surface publication before project-scan fallback failed");

    auto entry = require_ok(
        PublicationWorkspaceBridge::make_workspace_entry(*expected_document),
        "building open-surface project-scan workspace entry failed");
    entry.entry_id = PublicationDocumentId::generate().raw();
    entry = with_stale_descriptor_workspace_id(std::move(entry));

    const auto restored = require_ok(
        PublicationWorkspaceBridge::restore_connected_document(entry, database, false),
        "restoring connected publication document with open-surface project-scan fallback failed");
    require(restored == expected_document,
            "project-scan fallback should prefer the document whose open-surface semantics match the descriptor");
}

void assert_restore_connected_document_prefers_workspace_contract_match_when_ids_are_stale() {
    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);

    auto first_document = make_document("Project Scan Workspace Contract A");
    auto second_document = make_document("Project Scan Workspace Contract B");
    second_document->set_project_id(first_document->project_id());

    const bool first_scans_before_second = first_document->id() < second_document->id();
    auto conflicting_document = first_scans_before_second ? first_document : second_document;
    auto expected_document = first_scans_before_second ? second_document : first_document;

    require(conflicting_document->workspace() != nullptr,
            "workspace-contract fallback smoke requires the conflicting document workspace");
    conflicting_document->workspace()->set_mode(PublicationWorkspaceMode::Layout);
    conflicting_document->workspace()->set_show_bleed(true);
    conflicting_document->workspace()->set_show_safe_area(true);
    conflicting_document->workspace()->set_show_rulers(true);
    conflicting_document->workspace()->set_show_guides(true);
    conflicting_document->workspace()->set_snap_to_grid(true);
    conflicting_document->workspace()->set_isolate_active_surface(false);

    require_ok(database.connect_document(conflicting_document),
               "connecting conflicting workspace-contract publication before project-scan fallback failed");
    require_ok(database.connect_document(expected_document),
               "connecting expected workspace-contract publication before project-scan fallback failed");

    auto entry = require_ok(
        PublicationWorkspaceBridge::make_workspace_entry(*expected_document),
        "building workspace-contract project-scan workspace entry failed");
    entry.entry_id = PublicationDocumentId::generate().raw();
    entry = with_stale_descriptor_workspace_id(std::move(entry));
    entry = with_stale_descriptor_document_id(std::move(entry));

    const auto restored = require_ok(
        PublicationWorkspaceBridge::restore_connected_document(entry, database, false),
        "restoring connected publication document with workspace-contract project-scan fallback failed");
    require(restored == expected_document,
            "project-scan fallback should prefer the document whose workspace contract matches the descriptor when ids are stale");
}

void assert_restore_connected_document_prefers_exact_workspace_route_anchor_ids_when_surface_ids_are_stale() {
    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);

    auto first_document = make_document("Project Scan Workspace Route Anchor");
    auto second_document = make_document("Project Scan Workspace Route Anchor");
    second_document->set_project_id(first_document->project_id());
    configure_workspace_governance_state(first_document);
    configure_workspace_governance_state(second_document);

    const bool first_scans_before_second = first_document->id() < second_document->id();
    auto conflicting_document = first_scans_before_second ? first_document : second_document;
    auto expected_document = first_scans_before_second ? second_document : first_document;

    require(conflicting_document->workspace() != nullptr,
            "workspace-route-anchor fallback smoke requires the conflicting document workspace");
    require(expected_document->workspace() != nullptr,
            "workspace-route-anchor fallback smoke requires the expected document workspace");
    require(conflicting_document->workspace()->lifecycle_route().timeline.object_id !=
                expected_document->workspace()->lifecycle_route().timeline.object_id,
            "workspace-route-anchor fallback smoke requires distinct timeline anchors");
    require(conflicting_document->workspace()->lifecycle_route().history.object_id !=
                expected_document->workspace()->lifecycle_route().history.object_id,
            "workspace-route-anchor fallback smoke requires distinct history anchors");
    require(conflicting_document->workspace()->lifecycle_route().delivery.object_id !=
                expected_document->workspace()->lifecycle_route().delivery.object_id,
            "workspace-route-anchor fallback smoke requires distinct delivery anchors");

    require_ok(database.connect_document(conflicting_document),
               "connecting conflicting workspace-route-anchor publication failed");
    require_ok(database.connect_document(expected_document),
               "connecting expected workspace-route-anchor publication failed");

    auto entry = require_ok(
        PublicationWorkspaceBridge::make_workspace_entry(*expected_document),
        "building workspace-route-anchor project-scan workspace entry failed");
    entry.entry_id = PublicationDocumentId::generate().raw();
    entry = with_stale_descriptor_document_id(std::move(entry));
    entry = with_stale_descriptor_workspace_id(std::move(entry));
    entry = with_stale_descriptor_surface_ids(std::move(entry));

    const auto restored = require_ok(
        PublicationWorkspaceBridge::restore_connected_document(entry, database, false),
        "restoring connected publication with exact workspace-route-anchor fallback failed");
    require(restored == expected_document,
            "project-scan fallback should prefer the document whose exact workspace route anchors match the descriptor when surface ids are stale");
}

void assert_restore_connected_document_ignores_legacy_default_workspace_contract_scores() {
    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);

    auto first_document = make_document("Legacy Workspace Contract A");
    auto second_document = make_document("Legacy Workspace Contract B");
    second_document->set_project_id(first_document->project_id());

    const bool first_scans_before_second = first_document->id() < second_document->id();
    auto conflicting_document = first_scans_before_second ? first_document : second_document;
    auto expected_document = first_scans_before_second ? second_document : first_document;
    require_ok(expected_document->set_name("Legacy Workspace Contract Expected"),
               "renaming expected legacy workspace-contract publication failed");
    require_ok(conflicting_document->set_name("Legacy Workspace Contract Conflict"),
               "renaming conflicting legacy workspace-contract publication failed");

    require(conflicting_document->workspace() != nullptr,
            "legacy workspace-contract score smoke requires the conflicting document workspace");
    conflicting_document->workspace()->set_mode(PublicationWorkspaceMode::Layout);
    conflicting_document->workspace()->set_show_pages(true);
    conflicting_document->workspace()->set_show_artboards(true);
    conflicting_document->workspace()->set_show_bleed(true);
    conflicting_document->workspace()->set_show_safe_area(true);
    conflicting_document->workspace()->set_show_rulers(true);
    conflicting_document->workspace()->set_show_guides(true);
    conflicting_document->workspace()->set_snap_to_grid(true);
    conflicting_document->workspace()->set_isolate_active_surface(false);

    require_ok(database.connect_document(conflicting_document),
               "connecting conflicting legacy workspace-contract publication failed");
    require_ok(database.connect_document(expected_document),
               "connecting expected legacy workspace-contract publication failed");

    auto entry = require_ok(
        PublicationWorkspaceBridge::make_workspace_entry(*expected_document),
        "building legacy workspace-contract project-scan workspace entry failed");
    entry = with_legacy_descriptor_default_contract_and_stale_surface_ids(std::move(entry));

    const auto restored = require_ok(
        PublicationWorkspaceBridge::restore_connected_document(entry, database, false),
        "restoring connected publication with legacy workspace-contract descriptor failed");
    require(restored == expected_document,
            "legacy project-scan scoring should ignore uncaptured default workspace-contract fields and keep stronger document identity");
}

void assert_restore_connected_document_prefers_workspace_measurement_semantics_when_ids_are_stale() {
    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);

    auto first_document = make_document("Project Scan Workspace Measurement A");
    auto second_document = make_document("Project Scan Workspace Measurement B");
    second_document->set_project_id(first_document->project_id());

    geo::LayoutRuleGridSpec expected_rule_grid;
    expected_rule_grid.enabled = true;
    expected_rule_grid.unit = geo::LayoutUnit::Millimeter;
    expected_rule_grid.spacing_x = 16.0f;
    expected_rule_grid.spacing_y = 20.0f;
    expected_rule_grid.offset_x = 2.0f;
    expected_rule_grid.offset_y = 4.0f;
    expected_rule_grid.major_every_x = 2;
    expected_rule_grid.major_every_y = 5;
    expected_rule_grid.include_outer_edges = true;

    geo::LayoutGuide expected_guide;
    expected_guide.orientation = geo::LayoutGuideOrientation::Vertical;
    expected_guide.unit = geo::LayoutUnit::Point;
    expected_guide.position = 72.0f;
    expected_guide.enabled = true;

    PublicationBaselineGridSpec expected_baseline_grid;
    expected_baseline_grid.enabled = true;
    expected_baseline_grid.unit = geo::LayoutUnit::Point;
    expected_baseline_grid.spacing = 15.0f;
    expected_baseline_grid.offset = 2.0f;
    expected_baseline_grid.major_every = 3;

    geo::LayoutRuleGridSpec conflicting_rule_grid;
    conflicting_rule_grid.enabled = true;
    conflicting_rule_grid.unit = geo::LayoutUnit::Point;
    conflicting_rule_grid.spacing_x = 10.0f;
    conflicting_rule_grid.spacing_y = 12.0f;
    conflicting_rule_grid.offset_x = 1.0f;
    conflicting_rule_grid.offset_y = 1.0f;
    conflicting_rule_grid.major_every_x = 4;
    conflicting_rule_grid.major_every_y = 4;
    conflicting_rule_grid.include_outer_edges = false;

    geo::LayoutGuide conflicting_guide;
    conflicting_guide.orientation = geo::LayoutGuideOrientation::Horizontal;
    conflicting_guide.unit = geo::LayoutUnit::Millimeter;
    conflicting_guide.position = 9.0f;
    conflicting_guide.enabled = true;

    PublicationBaselineGridSpec conflicting_baseline_grid;
    conflicting_baseline_grid.enabled = true;
    conflicting_baseline_grid.unit = geo::LayoutUnit::Millimeter;
    conflicting_baseline_grid.spacing = 9.0f;
    conflicting_baseline_grid.offset = 1.0f;
    conflicting_baseline_grid.major_every = 2;

    const bool first_scans_before_second = first_document->id() < second_document->id();
    auto conflicting_document = first_scans_before_second ? first_document : second_document;
    auto expected_document = first_scans_before_second ? second_document : first_document;

    configure_workspace_measurement_semantics(expected_document,
                                              {expected_rule_grid},
                                              {expected_guide},
                                              expected_baseline_grid);
    configure_workspace_measurement_semantics(conflicting_document,
                                              {conflicting_rule_grid},
                                              {conflicting_guide},
                                              conflicting_baseline_grid);

    require_ok(database.connect_document(conflicting_document),
               "connecting conflicting workspace-measurement publication before project-scan fallback failed");
    require_ok(database.connect_document(expected_document),
               "connecting expected workspace-measurement publication before project-scan fallback failed");

    auto entry = require_ok(
        PublicationWorkspaceBridge::make_workspace_entry(*expected_document),
        "building workspace-measurement project-scan workspace entry failed");
    entry.entry_id = PublicationDocumentId::generate().raw();
    entry = with_stale_descriptor_workspace_id(std::move(entry));
    entry = with_stale_descriptor_document_id(std::move(entry));

    const auto restored = require_ok(
        PublicationWorkspaceBridge::restore_connected_document(entry, database, false),
        "restoring connected publication document with workspace-measurement project-scan fallback failed");
    require(restored == expected_document,
            "project-scan fallback should prefer the document whose workspace measurement semantics match the descriptor when ids are stale");
}

void assert_restore_connected_document_prefers_workspace_view_state_match_when_ids_are_stale() {
    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);

    auto first_document = make_document("Project Scan Workspace View State");
    auto second_document = make_document("Project Scan Workspace View State");
    second_document->set_project_id(first_document->project_id());

    const bool first_scans_before_second = first_document->id() < second_document->id();
    auto conflicting_document = first_scans_before_second ? first_document : second_document;
    auto expected_document = first_scans_before_second ? second_document : first_document;

    configure_workspace_view_state(expected_document,
                                   1.85f,
                                   {54.0f, -32.0f},
                                   {-210.0f, 88.0f});
    configure_workspace_view_state(conflicting_document,
                                   0.90f,
                                   {12.0f, 16.0f},
                                   {-24.0f, 12.0f});

    require_ok(database.connect_document(conflicting_document),
               "connecting conflicting workspace-view publication before project-scan fallback failed");
    require_ok(database.connect_document(expected_document),
               "connecting expected workspace-view publication before project-scan fallback failed");

    auto entry = require_ok(
        PublicationWorkspaceBridge::make_workspace_entry(*expected_document),
        "building workspace-view project-scan workspace entry failed");
    entry.entry_id = PublicationDocumentId::generate().raw();
    entry = with_stale_descriptor_workspace_id(std::move(entry));
    entry = with_stale_descriptor_document_id(std::move(entry));

    const auto restored = require_ok(
        PublicationWorkspaceBridge::restore_connected_document(entry, database, false),
        "restoring connected publication document with workspace-view project-scan fallback failed");
    require(restored == expected_document,
            "project-scan fallback should prefer the document whose workspace view state matches the descriptor when ids are stale");
}

void assert_restore_connected_document_prefers_governance_state_match_when_ids_are_stale() {
    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);

    auto first_document = make_document();
    auto second_document = make_document();
    second_document->set_project_id(first_document->project_id());

    const bool first_scans_before_second = first_document->id() < second_document->id();
    auto conflicting_document = first_scans_before_second ? first_document : second_document;
    auto expected_document = first_scans_before_second ? second_document : first_document;

    conflicting_document->set_approval_state(effects::ApprovalState::Draft);
    require_ok(
        conflicting_document->set_delivery_state(PublicationDeliveryState::Working),
        "setting conflicting governance-state publication delivery state failed");

    node::ObjectLifecycleRoute expected_route;
    expected_route.delivery = node::make_internal_anchor(node::ObjectKind::DeliveryPackage,
                                                         StableId::generate(),
                                                         "hola.test.publication_delivery");
    expected_document->set_lifecycle_route(expected_route);
    expected_document->set_approval_state(effects::ApprovalState::Approved);
    require_ok(
        expected_document->set_delivery_state(PublicationDeliveryState::Delivered),
        "setting expected governance-state publication delivery state failed");

    require_ok(database.connect_document(conflicting_document),
               "connecting conflicting governance-state publication before project-scan fallback failed");
    require_ok(database.connect_document(expected_document),
               "connecting expected governance-state publication before project-scan fallback failed");

    auto entry = require_ok(
        PublicationWorkspaceBridge::make_workspace_entry(*expected_document),
        "building governance-state project-scan workspace entry failed");
    entry.entry_id = PublicationDocumentId::generate().raw();
    entry = with_stale_descriptor_workspace_id(std::move(entry));
    entry = with_stale_descriptor_document_id(std::move(entry));

    const auto restored = require_ok(
        PublicationWorkspaceBridge::restore_connected_document(entry, database, false),
        "restoring connected publication document with governance-state project-scan fallback failed");
    require(restored == expected_document,
            "project-scan fallback should prefer the document whose approval and delivery state match the descriptor when ids are stale");
}

} // namespace

int main() {
    assert_descriptor_roundtrip_preserves_workspace_summary();
    assert_surface_descriptor_roundtrip_preserves_surface_summary();
    assert_sync_and_restore_document_use_workspace_entry_paths();
    assert_restore_document_accepts_descriptor_fallback_when_document_id_changes();
    assert_restore_document_accepts_page_surface_fallback_when_workspace_and_page_ids_change();
    assert_restore_document_accepts_artboard_surface_fallback_when_workspace_and_artboard_ids_change();
    assert_restore_document_accepts_template_binding_descriptor_fallback_when_template_ids_change();
    assert_restore_document_rejects_descriptor_conflicts();
    assert_restore_document_rejects_open_surface_descriptor_conflicts();
    assert_restore_document_rejects_surface_descriptor_contract_conflicts();
    assert_restore_document_rejects_governance_state_conflicts();
    assert_restore_document_rejects_workspace_contract_conflicts();
    assert_restore_document_rejects_workspace_view_state_conflicts();
    assert_sync_connected_workspace_registers_document_in_database();
    assert_restore_connected_document_falls_back_to_connected_database_document();
    assert_restore_connected_document_uses_descriptor_fallback_when_entry_id_is_stale();
    assert_restore_connected_surface_prefers_page_anchor_match_when_ids_are_stale();
    assert_restore_connected_document_rejects_surface_descriptor_project_scan_conflicts();
    assert_restore_connected_document_replaces_stale_database_document_on_descriptor_fallback();
    assert_restore_connected_document_accepts_template_binding_project_scan_when_template_ids_are_stale();
    assert_restore_connected_document_prefers_document_revision_match_when_ids_are_stale();
    assert_restore_connected_document_prefers_surface_descriptor_match_when_ids_are_stale();
    assert_restore_connected_surface_prefers_page_revision_match_when_document_scores_tie();
    assert_restore_connected_surface_prefers_artboard_revision_match_when_document_scores_tie();
    assert_restore_connected_document_prefers_open_surface_semantic_match_during_project_scan();
    assert_restore_connected_document_prefers_workspace_contract_match_when_ids_are_stale();
    assert_restore_connected_document_prefers_exact_workspace_route_anchor_ids_when_surface_ids_are_stale();
    assert_restore_connected_document_ignores_legacy_default_workspace_contract_scores();
    assert_restore_connected_document_prefers_workspace_measurement_semantics_when_ids_are_stale();
    assert_restore_connected_document_prefers_workspace_view_state_match_when_ids_are_stale();
    assert_restore_connected_document_prefers_governance_state_match_when_ids_are_stale();
    return 0;
}
