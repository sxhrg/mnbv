// hola/text/publication_model.h - formal publication document, page, artboard, and workspace model
#pragma once

#include "hola/algo/vec.h"
#include "hola/core/metadata_db.h"
#include "hola/core/signal.h"
#include "hola/core/stable_id.h"
#include "hola/core/status.h"
#include "hola/core/typed_id.h"
#include "hola/effects/approval_governance.h"
#include "hola/geo/layout_region.h"
#include "hola/geo/layout_semantics.h"
#include "hola/node/object_model.h"
#include "hola/text/text_flow.h"

#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace hola::text {

struct PublicationDocumentIdTag {};
struct PublicationPageIdTag {};
struct PublicationArtboardIdTag {};
struct PublicationWorkspaceIdTag {};

using PublicationDocumentId = hola::TypedId<PublicationDocumentIdTag>;
using PublicationPageId = hola::TypedId<PublicationPageIdTag>;
using PublicationArtboardId = hola::TypedId<PublicationArtboardIdTag>;
using PublicationWorkspaceId = hola::TypedId<PublicationWorkspaceIdTag>;

enum class PublicationDocumentRole : i32 {
    Formal = 0,
    Template,
};

enum class PublicationPageRole : i32 {
    Standard = 0,
    Master,
    Cover,
    BackCover,
    Insert,
};

enum class PublicationSurfaceKind : i32 {
    Page = 0,
    Artboard,
};

enum class PublicationWorkspaceMode : i32 {
    Layout = 0,
    Vector,
    Typography,
    Preview,
};

enum class PublicationObjectKind : i32 {
    None = 0,
    Document,
    Page,
    Artboard,
    Workspace,
};

enum class PublicationDeliveryState : i32 {
    Working = 0,
    ReadyForDelivery,
    Delivered,
    Published,
    Archived,
    Recalled,
};

struct PublicationObjectHandle {
    PublicationObjectKind kind = PublicationObjectKind::None;
    StableId id;

    bool is_valid() const { return kind != PublicationObjectKind::None && !id.is_nil(); }
};

struct PublicationSurfaceRef {
    PublicationSurfaceKind kind = PublicationSurfaceKind::Page;
    StableId id;

    bool is_valid() const { return !id.is_nil(); }

    static PublicationSurfaceRef from_page(PublicationPageId page_id);
    static PublicationSurfaceRef from_artboard(PublicationArtboardId artboard_id);

    auto operator<=>(const PublicationSurfaceRef& other) const = default;
};

struct PublicationObjectSnapshot {
    PublicationObjectHandle handle;
    PublicationDocumentId document_id;
    ProjectId project_id;
    PublicationDocumentRole document_role = PublicationDocumentRole::Formal;
    PublicationPageRole page_role = PublicationPageRole::Standard;
    PublicationWorkspaceMode workspace_mode = PublicationWorkspaceMode::Layout;
    PublicationSurfaceRef active_surface;
    StableId version_id;
    StableId template_source_id;
    StableId linked_page_id;
    node::ObjectLifecycleRoute lifecycle_route;
    effects::ApprovalState stored_approval_state = effects::ApprovalState::Draft;
    effects::ApprovalState resolved_approval_state = effects::ApprovalState::Draft;
    PublicationDeliveryState delivery_state = PublicationDeliveryState::Working;
    std::vector<StableId> approval_ticket_ids;
    i32 page_number = 0;
    i32 section_index = -1;
    i32 artboard_order = -1;
    bool facing_page = false;
    bool clip_content = false;
};

struct PublicationGovernanceRules {
    bool require_project_binding = true;
    bool require_surface_project_inheritance = true;
    bool require_route_for_delivery = true;
    bool require_approval_for_delivery = false;
    bool require_template_role_consistency = true;
    bool require_linked_pages_exist = true;
    bool require_project_database_identity = true;
};

// Unified read model for mixed page/artboard publication surfaces.
struct PublicationSurfaceDescriptor {
    PublicationSurfaceRef surface;
    PublicationDocumentId document_id;
    std::string name;
    geo::LayoutBounds bounds;
    StableId template_source_id;
    PublicationPageId linked_page_id;
    PublicationPageRole page_role = PublicationPageRole::Standard;
    i32 page_number = 0;
    i32 section_index = 0;
    i32 artboard_order = -1;
    bool facing_page = false;
    bool clip_content = false;
    bool visible = true;
    bool locked = false;
    bool template_managed = false;
    bool geometry_locked = false;
    bool bleed_locked = false;
    bool safe_area_locked = false;
    bool name_locked = false;
    node::ObjectLifecycleRoute lifecycle_route;
    effects::ApprovalState approval_state = effects::ApprovalState::Draft;
    PublicationDeliveryState delivery_state = PublicationDeliveryState::Working;

    bool is_page() const { return surface.kind == PublicationSurfaceKind::Page; }
    bool is_artboard() const { return surface.kind == PublicationSurfaceKind::Artboard; }
    geo::LayoutRect trim_rect() const { return bounds.trim_box; }
    geo::LayoutRect safe_rect() const { return bounds.safe_box(); }
    geo::LayoutRect bleed_rect() const { return bounds.bleed_box(); }
};

struct PublicationTemplateGovernance {
    StableId template_document_id;
    bool import_pages = true;
    bool import_artboards = true;
    bool import_workspace_rule_grids_and_guides = true;
    bool import_workspace_baseline_grid = true;
    bool import_output_mark_policy = true;
    bool lock_page_geometry = true;
    bool lock_artboard_geometry = true;
    bool lock_bleed = true;
    bool lock_safe_area = true;
    bool lock_names = true;
    bool lock_page_sequence = true;
    bool lock_artboard_sequence = false;
    bool allow_local_pages = true;
    bool allow_local_artboards = true;
    bool keep_unmatched_local_surfaces = true;

    bool is_bound() const { return !template_document_id.is_nil(); }
};

struct PublicationBaselineGridSpec {
    bool enabled = false;
    geo::LayoutUnit unit = geo::LayoutUnit::Point;
    f32 spacing = 12.0f;
    f32 offset = 0.0f;
    i32 major_every = 0;
};

struct PublicationBaselineGridLine {
    f32 position = 0.0f;
    i32 line_index = 0;
    bool major = false;
};

struct PublicationLineSegment {
    algo::Vec2 start{0.0f, 0.0f};
    algo::Vec2 end{0.0f, 0.0f};
};

struct PublicationTextFrameSpec {
    PublicationSurfaceRef surface;
    geo::LayoutSurfaceArea area = geo::LayoutSurfaceArea::SafeBox;
    i32 column_count = 1;
    f32 column_gutter = 0.0f;
    geo::LayoutInsets frame_padding;
    geo::LayoutInsets column_padding;
    bool use_workspace_baseline_grid = true;

    bool is_valid() const { return surface.is_valid(); }
};

struct PublicationTextFrameLayoutResult {
    PublicationSurfaceRef surface;
    geo::LayoutSurfaceArea area = geo::LayoutSurfaceArea::SafeBox;
    std::vector<TextFlowRegion> regions;
    TextFlowLayout layout;
};

struct PublicationCropMarkSpec {
    geo::LayoutUnit unit = geo::LayoutUnit::Millimeter;
    f32 length = 5.0f;
    f32 offset = 1.0f;
};

struct PublicationOutputMarkPolicy {
    bool bleed_outline_enabled = true;
    bool crop_marks_enabled = true;
    PublicationCropMarkSpec crop_mark_spec;
};

struct PublicationPageSpec {
    std::string name = "Page";
    geo::LayoutRect trim_box{0.0f, 0.0f, 210.0f, 297.0f};
    geo::LayoutInsets bleed = geo::LayoutInsets::uniform(3.0f);
    geo::LayoutInsets safe_area = geo::LayoutInsets::uniform(5.0f);
    PublicationPageRole role = PublicationPageRole::Standard;
    i32 page_number = 1;
    i32 section_index = 0;
    bool facing_page = false;
    bool visible = true;
    bool locked = false;
    node::ObjectLifecycleRoute lifecycle_route;
    effects::ApprovalState approval_state = effects::ApprovalState::Draft;
    PublicationDeliveryState delivery_state = PublicationDeliveryState::Working;
};

struct PublicationArtboardSpec {
    std::string name = "Artboard";
    geo::LayoutRect frame{0.0f, 0.0f, 210.0f, 297.0f};
    geo::LayoutInsets bleed;
    geo::LayoutInsets safe_area;
    StableId linked_page_id;
    i32 order = 0;
    bool clip_content = true;
    bool visible = true;
    bool locked = false;
    node::ObjectLifecycleRoute lifecycle_route;
    effects::ApprovalState approval_state = effects::ApprovalState::Draft;
    PublicationDeliveryState delivery_state = PublicationDeliveryState::Working;
};

struct PublicationWorkspaceSpec {
    std::string name = "Publishing Workspace";
    PublicationWorkspaceMode mode = PublicationWorkspaceMode::Layout;
    PublicationSurfaceRef active_surface;
    std::vector<PublicationSurfaceRef> open_surfaces;
    std::vector<geo::LayoutRuleGridSpec> rule_grids;
    std::vector<geo::LayoutGuide> guides;
    PublicationBaselineGridSpec baseline_grid;
    f32 zoom = 1.0f;
    algo::Vec2 scroll{0.0f, 0.0f};
    algo::Vec2 canvas_origin{0.0f, 0.0f};
    bool show_pages = true;
    bool show_artboards = true;
    bool show_bleed = true;
    bool show_safe_area = true;
    bool show_rulers = true;
    bool show_guides = true;
    bool snap_to_grid = true;
    bool isolate_active_surface = false;
    node::ObjectLifecycleRoute lifecycle_route;
    effects::ApprovalState approval_state = effects::ApprovalState::Draft;
    PublicationDeliveryState delivery_state = PublicationDeliveryState::Working;
};

struct PublicationDocumentSpec {
    std::string name = "Document";
    PublicationDocumentRole role = PublicationDocumentRole::Formal;
    ProjectId project_id;
    geo::LayoutUnit unit = geo::LayoutUnit::Millimeter;
    PublicationTemplateGovernance template_governance;
    PublicationOutputMarkPolicy output_mark_policy;
    PublicationGovernanceRules governance;
    node::ObjectLifecycleRoute lifecycle_route;
    effects::ApprovalState approval_state = effects::ApprovalState::Draft;
    PublicationDeliveryState delivery_state = PublicationDeliveryState::Working;
};

struct PublicationDocumentDescriptor {
    PublicationDocumentId document_id;
    ProjectId project_id;
    PublicationWorkspaceId workspace_id;
    std::string name;
    PublicationDocumentRole role = PublicationDocumentRole::Formal;
    geo::LayoutUnit unit = geo::LayoutUnit::Millimeter;
    PublicationTemplateGovernance template_governance;
    PublicationOutputMarkPolicy output_mark_policy;
    PublicationGovernanceRules governance;
    PublicationSurfaceRef active_surface;
    geo::LayoutRect extent;
    node::ObjectLifecycleRoute lifecycle_route;
    effects::ApprovalState approval_state = effects::ApprovalState::Draft;
    PublicationDeliveryState delivery_state = PublicationDeliveryState::Working;
    i32 page_count = 0;
    i32 artboard_count = 0;
    i32 surface_count = 0;
    i32 open_surface_count = 0;
    bool workspace_available = false;
    bool template_bound = false;
    bool show_pages = true;
    bool show_artboards = true;
    bool show_bleed = true;
    bool show_safe_area = true;
    bool isolate_active_surface = false;
};

class PublicationPage {
public:
    PublicationPage();
    explicit PublicationPage(const PublicationPageSpec& spec);

    PublicationPageId id() const { return id_; }
    void regenerate_id();

    const StableId& document_id() const { return document_id_; }
    void set_document_id(StableId document_id);

    const std::string& name() const { return name_; }
    PublicationPageRole role() const { return role_; }
    const geo::LayoutRect& trim_box() const { return trim_box_; }
    const geo::LayoutInsets& bleed() const { return bleed_; }
    const geo::LayoutInsets& safe_area() const { return safe_area_; }
    geo::LayoutBounds bounds() const;
    i32 page_number() const { return page_number_; }
    i32 section_index() const { return section_index_; }
    bool facing_page() const { return facing_page_; }
    bool visible() const { return visible_; }
    bool locked() const { return locked_; }
    const StableId& template_source_id() const { return template_source_id_; }
    bool template_managed() const { return template_managed_; }
    bool geometry_locked() const { return geometry_locked_; }
    bool bleed_locked() const { return bleed_locked_; }
    bool safe_area_locked() const { return safe_area_locked_; }
    bool name_locked() const { return name_locked_; }
    u64 version() const { return version_; }
    i64 created_at_us() const { return created_at_us_; }
    i64 modified_at_us() const { return modified_at_us_; }
    const node::VersionBoundary& version_boundary() const { return version_boundary_; }
    const std::vector<node::VersionBoundary>& archived_versions() const { return archived_versions_; }
    const node::ObjectLifecycleRoute& lifecycle_route() const { return route_; }
    effects::ApprovalState approval_state() const { return approval_state_; }
    PublicationDeliveryState delivery_state() const { return delivery_state_; }
    const std::vector<StableId>& approval_ticket_ids() const { return approval_ticket_ids_; }
    PublicationObjectHandle handle() const { return {PublicationObjectKind::Page, id_.raw()}; }

    Result<void> fork_version(std::string_view label = {});
    Result<void> set_name(std::string name);
    void set_role(PublicationPageRole role);
    Result<void> set_trim_box(geo::LayoutRect trim_box);
    Result<void> set_bleed(geo::LayoutInsets bleed);
    Result<void> set_safe_area(geo::LayoutInsets safe_area);
    Result<void> set_page_number(i32 page_number);
    Result<void> set_section_index(i32 section_index);
    void set_facing_page(bool facing_page);
    void set_visible(bool visible);
    void set_locked(bool locked);
    void set_lifecycle_route(node::ObjectLifecycleRoute route);
    void inherit_lifecycle_route(const node::ObjectLifecycleRoute& fallback_route);
    void set_approval_state(effects::ApprovalState approval_state);
    Result<void> set_delivery_state(PublicationDeliveryState delivery_state);
    Result<void> attach_approval_ticket(const StableId& ticket_id);
    Result<void> validate() const;

    PublicationPageSpec snapshot() const;
    std::shared_ptr<PublicationPage> clone(bool regenerate_id = true) const;

    void apply_template_snapshot(const PublicationPage& source,
                                 const PublicationTemplateGovernance& governance);
    void clear_template_binding();

    Signal<> changed;

private:
    friend class PublicationDocument;

    static i64 now_us();
    static Status validate_trim_box(const geo::LayoutRect& trim_box);
    static Status validate_insets(const geo::LayoutInsets& insets);
    void touch();

    PublicationPageId id_;
    StableId document_id_;
    std::string name_;
    geo::LayoutRect trim_box_;
    geo::LayoutInsets bleed_;
    geo::LayoutInsets safe_area_;
    PublicationPageRole role_ = PublicationPageRole::Standard;
    i32 page_number_ = 1;
    i32 section_index_ = 0;
    bool facing_page_ = false;
    bool visible_ = true;
    bool locked_ = false;
    StableId template_source_id_;
    bool template_managed_ = false;
    bool geometry_locked_ = false;
    bool bleed_locked_ = false;
    bool safe_area_locked_ = false;
    bool name_locked_ = false;
    u64 version_ = 0;
    i64 created_at_us_ = 0;
    i64 modified_at_us_ = 0;
    node::VersionBoundary version_boundary_;
    std::vector<node::VersionBoundary> archived_versions_;
    node::ObjectLifecycleRoute route_;
    effects::ApprovalState approval_state_ = effects::ApprovalState::Draft;
    PublicationDeliveryState delivery_state_ = PublicationDeliveryState::Working;
    std::vector<StableId> approval_ticket_ids_;
};

class PublicationArtboard {
public:
    PublicationArtboard();
    explicit PublicationArtboard(const PublicationArtboardSpec& spec);

    PublicationArtboardId id() const { return id_; }
    void regenerate_id();

    const StableId& document_id() const { return document_id_; }
    void set_document_id(StableId document_id);

    const std::string& name() const { return name_; }
    const geo::LayoutRect& frame() const { return frame_; }
    const geo::LayoutInsets& bleed() const { return bleed_; }
    const geo::LayoutInsets& safe_area() const { return safe_area_; }
    geo::LayoutBounds bounds() const;
    const StableId& linked_page_id() const { return linked_page_id_; }
    i32 order() const { return order_; }
    bool clip_content() const { return clip_content_; }
    bool visible() const { return visible_; }
    bool locked() const { return locked_; }
    const StableId& template_source_id() const { return template_source_id_; }
    bool template_managed() const { return template_managed_; }
    bool geometry_locked() const { return geometry_locked_; }
    bool bleed_locked() const { return bleed_locked_; }
    bool safe_area_locked() const { return safe_area_locked_; }
    bool name_locked() const { return name_locked_; }
    u64 version() const { return version_; }
    i64 created_at_us() const { return created_at_us_; }
    i64 modified_at_us() const { return modified_at_us_; }
    const node::VersionBoundary& version_boundary() const { return version_boundary_; }
    const std::vector<node::VersionBoundary>& archived_versions() const { return archived_versions_; }
    const node::ObjectLifecycleRoute& lifecycle_route() const { return route_; }
    effects::ApprovalState approval_state() const { return approval_state_; }
    PublicationDeliveryState delivery_state() const { return delivery_state_; }
    const std::vector<StableId>& approval_ticket_ids() const { return approval_ticket_ids_; }
    PublicationObjectHandle handle() const { return {PublicationObjectKind::Artboard, id_.raw()}; }

    Result<void> fork_version(std::string_view label = {});
    Result<void> set_name(std::string name);
    Result<void> set_frame(geo::LayoutRect frame);
    Result<void> set_bleed(geo::LayoutInsets bleed);
    Result<void> set_safe_area(geo::LayoutInsets safe_area);
    void set_linked_page_id(StableId linked_page_id);
    Result<void> set_order(i32 order);
    void set_clip_content(bool clip_content);
    void set_visible(bool visible);
    void set_locked(bool locked);
    void set_lifecycle_route(node::ObjectLifecycleRoute route);
    void inherit_lifecycle_route(const node::ObjectLifecycleRoute& fallback_route);
    void set_approval_state(effects::ApprovalState approval_state);
    Result<void> set_delivery_state(PublicationDeliveryState delivery_state);
    Result<void> attach_approval_ticket(const StableId& ticket_id);
    Result<void> validate() const;

    PublicationArtboardSpec snapshot() const;
    std::shared_ptr<PublicationArtboard> clone(bool regenerate_id = true) const;

    void apply_template_snapshot(const PublicationArtboard& source,
                                 const PublicationTemplateGovernance& governance);
    void clear_template_binding();

    Signal<> changed;

private:
    friend class PublicationDocument;

    static i64 now_us();
    static Status validate_frame(const geo::LayoutRect& frame);
    static Status validate_insets(const geo::LayoutInsets& insets);
    void touch();

    PublicationArtboardId id_;
    StableId document_id_;
    std::string name_;
    geo::LayoutRect frame_;
    geo::LayoutInsets bleed_;
    geo::LayoutInsets safe_area_;
    StableId linked_page_id_;
    i32 order_ = 0;
    bool clip_content_ = true;
    bool visible_ = true;
    bool locked_ = false;
    StableId template_source_id_;
    bool template_managed_ = false;
    bool geometry_locked_ = false;
    bool bleed_locked_ = false;
    bool safe_area_locked_ = false;
    bool name_locked_ = false;
    u64 version_ = 0;
    i64 created_at_us_ = 0;
    i64 modified_at_us_ = 0;
    node::VersionBoundary version_boundary_;
    std::vector<node::VersionBoundary> archived_versions_;
    node::ObjectLifecycleRoute route_;
    effects::ApprovalState approval_state_ = effects::ApprovalState::Draft;
    PublicationDeliveryState delivery_state_ = PublicationDeliveryState::Working;
    std::vector<StableId> approval_ticket_ids_;
};

class PublicationWorkspace {
public:
    PublicationWorkspace();
    explicit PublicationWorkspace(const PublicationWorkspaceSpec& spec);

    PublicationWorkspaceId id() const { return id_; }
    void regenerate_id();

    const StableId& document_id() const { return document_id_; }
    void set_document_id(StableId document_id);

    const std::string& name() const { return name_; }
    PublicationWorkspaceMode mode() const { return mode_; }
    const PublicationSurfaceRef& active_surface() const { return active_surface_; }
    const std::vector<PublicationSurfaceRef>& open_surfaces() const { return open_surfaces_; }
    const std::vector<geo::LayoutRuleGridSpec>& rule_grids() const { return rule_grids_; }
    const std::vector<geo::LayoutGuide>& guides() const { return guides_; }
    const PublicationBaselineGridSpec& baseline_grid() const { return baseline_grid_; }
    f32 zoom() const { return zoom_; }
    algo::Vec2 scroll() const { return scroll_; }
    algo::Vec2 canvas_origin() const { return canvas_origin_; }
    bool show_pages() const { return show_pages_; }
    bool show_artboards() const { return show_artboards_; }
    bool show_bleed() const { return show_bleed_; }
    bool show_safe_area() const { return show_safe_area_; }
    bool show_rulers() const { return show_rulers_; }
    bool show_guides() const { return show_guides_; }
    bool snap_to_grid() const { return snap_to_grid_; }
    bool isolate_active_surface() const { return isolate_active_surface_; }
    const StableId& template_source_id() const { return template_source_id_; }
    bool template_managed() const { return template_managed_; }
    u64 version() const { return version_; }
    i64 created_at_us() const { return created_at_us_; }
    i64 modified_at_us() const { return modified_at_us_; }
    const node::VersionBoundary& version_boundary() const { return version_boundary_; }
    const std::vector<node::VersionBoundary>& archived_versions() const { return archived_versions_; }
    const node::ObjectLifecycleRoute& lifecycle_route() const { return route_; }
    effects::ApprovalState approval_state() const { return approval_state_; }
    PublicationDeliveryState delivery_state() const { return delivery_state_; }
    const std::vector<StableId>& approval_ticket_ids() const { return approval_ticket_ids_; }
    PublicationObjectHandle handle() const { return {PublicationObjectKind::Workspace, id_.raw()}; }

    Result<void> fork_version(std::string_view label = {});
    Result<void> set_name(std::string name);
    void set_mode(PublicationWorkspaceMode mode);
    Result<void> set_active_surface(PublicationSurfaceRef surface);
    void clear_active_surface();
    Result<void> open_surface(PublicationSurfaceRef surface);
    void close_surface(StableId surface_id);
    void set_open_surfaces(std::vector<PublicationSurfaceRef> surfaces);
    Result<void> set_rule_grids(std::vector<geo::LayoutRuleGridSpec> rule_grids);
    Result<void> add_rule_grid(geo::LayoutRuleGridSpec rule_grid);
    Result<void> remove_rule_grid(i32 index);
    void clear_rule_grids();
    Result<void> set_guides(std::vector<geo::LayoutGuide> guides);
    Result<void> add_guide(geo::LayoutGuide guide);
    Result<void> remove_guide(i32 index);
    void clear_guides();
    Result<void> set_baseline_grid(PublicationBaselineGridSpec baseline_grid);
    bool is_surface_open(StableId surface_id) const;
    Result<void> set_zoom(f32 zoom);
    void set_scroll(algo::Vec2 scroll);
    void set_canvas_origin(algo::Vec2 canvas_origin);
    void set_show_pages(bool show_pages);
    void set_show_artboards(bool show_artboards);
    void set_show_bleed(bool show_bleed);
    void set_show_safe_area(bool show_safe_area);
    void set_show_rulers(bool show_rulers);
    void set_show_guides(bool show_guides);
    void set_snap_to_grid(bool snap_to_grid);
    void set_isolate_active_surface(bool isolate_active_surface);
    void reset_view();
    void set_lifecycle_route(node::ObjectLifecycleRoute route);
    void inherit_lifecycle_route(const node::ObjectLifecycleRoute& fallback_route);
    void set_approval_state(effects::ApprovalState approval_state);
    Result<void> set_delivery_state(PublicationDeliveryState delivery_state);
    Result<void> attach_approval_ticket(const StableId& ticket_id);
    void clear_template_binding();
    Result<void> validate() const;

    PublicationWorkspaceSpec snapshot() const;

    Signal<> changed;

private:
    friend class PublicationDocument;

    static i64 now_us();
    void touch();

    PublicationWorkspaceId id_;
    StableId document_id_;
    std::string name_;
    PublicationWorkspaceMode mode_ = PublicationWorkspaceMode::Layout;
    PublicationSurfaceRef active_surface_;
    std::vector<PublicationSurfaceRef> open_surfaces_;
    std::vector<geo::LayoutRuleGridSpec> rule_grids_;
    std::vector<geo::LayoutGuide> guides_;
    PublicationBaselineGridSpec baseline_grid_;
    f32 zoom_ = 1.0f;
    algo::Vec2 scroll_{0.0f, 0.0f};
    algo::Vec2 canvas_origin_{0.0f, 0.0f};
    bool show_pages_ = true;
    bool show_artboards_ = true;
    bool show_bleed_ = true;
    bool show_safe_area_ = true;
    bool show_rulers_ = true;
    bool show_guides_ = true;
    bool snap_to_grid_ = true;
    bool isolate_active_surface_ = false;
    StableId template_source_id_;
    bool template_managed_ = false;
    u64 version_ = 0;
    i64 created_at_us_ = 0;
    i64 modified_at_us_ = 0;
    node::VersionBoundary version_boundary_;
    std::vector<node::VersionBoundary> archived_versions_;
    node::ObjectLifecycleRoute route_;
    effects::ApprovalState approval_state_ = effects::ApprovalState::Draft;
    PublicationDeliveryState delivery_state_ = PublicationDeliveryState::Working;
    std::vector<StableId> approval_ticket_ids_;
};

class PublicationDocument {
public:
    PublicationDocument();
    explicit PublicationDocument(const PublicationDocumentSpec& spec);
    ~PublicationDocument();

    PublicationDocumentId id() const { return id_; }
    const std::string& name() const { return name_; }
    PublicationDocumentRole role() const { return role_; }
    const ProjectId& project_id() const { return project_id_; }
    geo::LayoutUnit unit() const { return unit_; }
    const PublicationTemplateGovernance& template_governance() const { return template_governance_; }
    bool is_template_bound() const { return template_governance_.is_bound(); }
    const PublicationOutputMarkPolicy& output_mark_policy() const { return output_mark_policy_; }
    const PublicationGovernanceRules& governance() const { return governance_; }
    const std::shared_ptr<PublicationWorkspace>& workspace() const { return workspace_; }
    std::shared_ptr<PublicationWorkspace>& workspace() { return workspace_; }
    const std::vector<std::shared_ptr<PublicationPage>>& pages() const { return pages_; }
    const std::vector<std::shared_ptr<PublicationArtboard>>& artboards() const { return artboards_; }
    i32 page_count() const;
    i32 artboard_count() const;
    u64 version() const { return version_; }
    i64 created_at_us() const { return created_at_us_; }
    i64 modified_at_us() const { return modified_at_us_; }
    const node::VersionBoundary& version_boundary() const { return version_boundary_; }
    const std::vector<node::VersionBoundary>& archived_versions() const { return archived_versions_; }
    const node::ObjectLifecycleRoute& lifecycle_route() const { return route_; }
    effects::ApprovalState approval_state() const { return approval_state_; }
    PublicationDeliveryState delivery_state() const { return delivery_state_; }
    const std::vector<StableId>& approval_ticket_ids() const { return approval_ticket_ids_; }
    PublicationObjectHandle handle() const { return {PublicationObjectKind::Document, id_.raw()}; }

    Result<void> fork_version(std::string_view label = {});
    Result<void> set_name(std::string name);
    void set_role(PublicationDocumentRole role);
    void set_project_id(ProjectId project_id);
    void set_unit(geo::LayoutUnit unit);
    Result<void> set_output_mark_policy(PublicationOutputMarkPolicy policy);
    void set_governance(PublicationGovernanceRules governance);
    void set_lifecycle_route(node::ObjectLifecycleRoute route);
    void set_approval_state(effects::ApprovalState approval_state);
    Result<void> set_delivery_state(PublicationDeliveryState delivery_state);
    Result<void> attach_approval_ticket(const StableId& ticket_id);
    Result<void> set_workspace(std::shared_ptr<PublicationWorkspace> workspace);

    Result<std::shared_ptr<PublicationPage>> add_page(const PublicationPageSpec& spec = {});
    Result<std::shared_ptr<PublicationArtboard>> add_artboard(const PublicationArtboardSpec& spec = {});
    Result<void> insert_page(i32 index, std::shared_ptr<PublicationPage> page);
    Result<void> insert_artboard(i32 index, std::shared_ptr<PublicationArtboard> artboard);
    Result<void> remove_page(PublicationPageId page_id);
    Result<void> remove_artboard(PublicationArtboardId artboard_id);
    Result<void> move_page(i32 from_index, i32 to_index);
    Result<void> move_artboard(i32 from_index, i32 to_index);
    std::shared_ptr<PublicationPage> page_at(i32 index) const;
    std::shared_ptr<PublicationArtboard> artboard_at(i32 index) const;
    std::shared_ptr<PublicationPage> find_page(PublicationPageId page_id) const;
    std::shared_ptr<PublicationPage> find_page_by_number(i32 page_number,
                                                         i32 section_index = -1) const;
    std::vector<std::shared_ptr<PublicationPage>> pages_in_section(i32 section_index) const;
    std::shared_ptr<PublicationArtboard> find_artboard(PublicationArtboardId artboard_id) const;
    std::shared_ptr<PublicationArtboard> find_artboard_by_order(i32 order) const;
    Result<std::vector<std::shared_ptr<PublicationArtboard>>> linked_artboards(
        PublicationPageId page_id) const;
    PublicationSurfaceRef find_surface_ref(StableId surface_id) const;
    Result<PublicationSurfaceDescriptor> surface_descriptor(PublicationSurfaceRef surface) const;
    std::vector<PublicationSurfaceRef> document_surfaces() const;
    std::vector<PublicationSurfaceDescriptor> document_surface_descriptors() const;
    Result<PublicationSurfaceRef> workspace_visible_active_surface() const;
    Result<PublicationSurfaceDescriptor> workspace_visible_active_surface_descriptor() const;
    Result<std::vector<PublicationSurfaceRef>> workspace_visible_surfaces() const;
    Result<std::vector<PublicationSurfaceDescriptor>> workspace_visible_surface_descriptors() const;
    Result<geo::LayoutRect> workspace_visible_extent(
        geo::LayoutSurfaceArea area = geo::LayoutSurfaceArea::BleedBox) const;
    Result<geo::LayoutBounds> surface_bounds(PublicationSurfaceRef surface) const;
    Result<geo::LayoutRect> surface_rect(
        PublicationSurfaceRef surface,
        geo::LayoutSurfaceArea area = geo::LayoutSurfaceArea::TrimBox) const;
    Result<geo::LayoutBounds> workspace_active_surface_bounds() const;
    Result<geo::LayoutRect> workspace_active_surface_rect(
        geo::LayoutSurfaceArea area = geo::LayoutSurfaceArea::TrimBox) const;
    Result<std::vector<PublicationLineSegment>> surface_bleed_outline_lines(
        PublicationSurfaceRef surface) const;
    Result<std::vector<PublicationLineSegment>> surface_safe_area_outline_lines(
        PublicationSurfaceRef surface) const;
    Result<std::vector<PublicationLineSegment>> surface_crop_mark_lines(
        PublicationSurfaceRef surface,
        PublicationCropMarkSpec spec = {},
        const geo::LayoutUnitContext& context = {}) const;
    Result<std::vector<PublicationLineSegment>> workspace_bleed_outline_lines(
        PublicationSurfaceRef surface) const;
    Result<std::vector<PublicationLineSegment>> workspace_safe_area_outline_lines(
        PublicationSurfaceRef surface) const;
    Result<std::vector<PublicationLineSegment>> workspace_crop_mark_lines(
        PublicationSurfaceRef surface,
        PublicationCropMarkSpec spec = {},
        const geo::LayoutUnitContext& context = {}) const;
    Result<std::vector<PublicationLineSegment>> workspace_active_bleed_outline_lines() const;
    Result<std::vector<PublicationLineSegment>> workspace_active_safe_area_outline_lines() const;
    Result<std::vector<PublicationLineSegment>> workspace_active_crop_mark_lines(
        PublicationCropMarkSpec spec = {},
        const geo::LayoutUnitContext& context = {}) const;
    Result<std::vector<PublicationLineSegment>> surface_output_mark_bleed_outline_lines(
        PublicationSurfaceRef surface) const;
    Result<std::vector<PublicationLineSegment>> surface_output_mark_crop_mark_lines(
        PublicationSurfaceRef surface,
        const geo::LayoutUnitContext& context = {}) const;
    Result<std::vector<PublicationLineSegment>> workspace_output_mark_bleed_outline_lines(
        PublicationSurfaceRef surface) const;
    Result<std::vector<PublicationLineSegment>> workspace_output_mark_crop_mark_lines(
        PublicationSurfaceRef surface,
        const geo::LayoutUnitContext& context = {}) const;
    Result<std::vector<PublicationLineSegment>> workspace_active_output_mark_bleed_outline_lines()
        const;
    Result<std::vector<PublicationLineSegment>> workspace_active_output_mark_crop_mark_lines(
        const geo::LayoutUnitContext& context = {}) const;
    Result<std::vector<geo::LayoutRuleGridLine>> workspace_rule_grid_lines(
        PublicationSurfaceRef surface,
        geo::LayoutSurfaceArea area = geo::LayoutSurfaceArea::TrimBox,
        const geo::LayoutUnitContext& context = {}) const;
    Result<geo::Path> workspace_rule_grid_path(
        PublicationSurfaceRef surface,
        geo::LayoutSurfaceArea area = geo::LayoutSurfaceArea::TrimBox,
        const geo::LayoutUnitContext& context = {}) const;
    Result<std::vector<geo::LayoutRuleGridLine>> workspace_active_rule_grid_lines(
        geo::LayoutSurfaceArea area = geo::LayoutSurfaceArea::TrimBox,
        const geo::LayoutUnitContext& context = {}) const;
    Result<geo::Path> workspace_active_rule_grid_path(
        geo::LayoutSurfaceArea area = geo::LayoutSurfaceArea::TrimBox,
        const geo::LayoutUnitContext& context = {}) const;
    Result<std::vector<geo::LayoutGuideLine>> workspace_guide_lines(
        PublicationSurfaceRef surface,
        geo::LayoutSurfaceArea area = geo::LayoutSurfaceArea::TrimBox,
        const geo::LayoutUnitContext& context = {}) const;
    Result<geo::Path> workspace_guide_path(
        PublicationSurfaceRef surface,
        geo::LayoutSurfaceArea area = geo::LayoutSurfaceArea::TrimBox,
        const geo::LayoutUnitContext& context = {}) const;
    Result<std::vector<geo::LayoutGuideLine>> workspace_active_guide_lines(
        geo::LayoutSurfaceArea area = geo::LayoutSurfaceArea::TrimBox,
        const geo::LayoutUnitContext& context = {}) const;
    Result<geo::Path> workspace_active_guide_path(
        geo::LayoutSurfaceArea area = geo::LayoutSurfaceArea::TrimBox,
        const geo::LayoutUnitContext& context = {}) const;
    Result<std::vector<PublicationBaselineGridLine>> workspace_baseline_grid_lines(
        PublicationSurfaceRef surface,
        geo::LayoutSurfaceArea area = geo::LayoutSurfaceArea::TrimBox,
        const geo::LayoutUnitContext& context = {}) const;
    Result<std::vector<PublicationBaselineGridLine>> workspace_active_baseline_grid_lines(
        geo::LayoutSurfaceArea area = geo::LayoutSurfaceArea::TrimBox,
        const geo::LayoutUnitContext& context = {}) const;
    Result<geo::LayoutSnapResult> snap_workspace_point(
        algo::Vec2 point,
        PublicationSurfaceRef surface,
        geo::LayoutSurfaceArea area = geo::LayoutSurfaceArea::TrimBox,
        const geo::LayoutSnapOptions& options = {},
        const geo::LayoutUnitContext& context = {}) const;
    Result<geo::LayoutSnapResult> snap_active_workspace_point(
        algo::Vec2 point,
        geo::LayoutSurfaceArea area = geo::LayoutSurfaceArea::TrimBox,
        const geo::LayoutSnapOptions& options = {},
        const geo::LayoutUnitContext& context = {}) const;
    Result<std::vector<TextFlowRegion>> text_frame_regions(
        const PublicationTextFrameSpec& spec) const;
    Result<PublicationTextFrameLayoutResult> layout_text_frame(
        std::string_view text,
        const TextStyle& style,
        const PublicationTextFrameSpec& spec,
        TextFlowOptions options = {},
        const geo::LayoutUnitContext& context = {}) const;
    Result<PublicationTextFrameLayoutResult> layout_rich_text_frame(
        const RichText& text,
        const PublicationTextFrameSpec& spec,
        TextFlowOptions options = {},
        const geo::LayoutUnitContext& context = {}) const;
    PublicationDocumentDescriptor descriptor() const;
    geo::LayoutRect document_extent() const;
    void renumber_pages(i32 first_page_number = 1);

    Result<void> bind_template(const std::shared_ptr<PublicationDocument>& template_document,
                               PublicationTemplateGovernance governance = {});
    Result<void> refresh_template_binding(const std::shared_ptr<PublicationDocument>& template_document);
    void clear_template_binding();
    Result<void> validate() const;
    Result<std::string> serialize_json() const;
    static Result<std::shared_ptr<PublicationDocument>> deserialize_json(std::string_view json);

    Signal<> changed;
    Signal<PublicationPage*> page_added;
    Signal<PublicationPage*> page_removed;
    Signal<PublicationArtboard*> artboard_added;
    Signal<PublicationArtboard*> artboard_removed;
    Signal<PublicationWorkspace*> workspace_changed;

private:
    struct PageChangeRelay {
        std::shared_ptr<PublicationPage> page;
        ConnectionId connection_id = 0;
    };

    struct ArtboardChangeRelay {
        std::shared_ptr<PublicationArtboard> artboard;
        ConnectionId connection_id = 0;
    };

    static i64 now_us();
    void touch();
    void assign_page_document(const std::shared_ptr<PublicationPage>& page);
    void assign_artboard_document(const std::shared_ptr<PublicationArtboard>& artboard);
    void ensure_workspace();
    void prune_workspace_surface_refs();
    node::ObjectLifecycleRoute normalized_route(node::ObjectLifecycleRoute route) const;
    void synchronize_surface_routes();
    void rebind_child_change_relays();
    void clear_child_change_relays();
    void handle_child_object_changed();
    static std::shared_ptr<PublicationPage> clone_template_page(
        const PublicationPage& source,
        const PublicationTemplateGovernance& governance);
    static std::shared_ptr<PublicationArtboard> clone_template_artboard(
        const PublicationArtboard& source,
        const PublicationTemplateGovernance& governance);

    PublicationDocumentId id_;
    std::string name_;
    PublicationDocumentRole role_ = PublicationDocumentRole::Formal;
    ProjectId project_id_;
    geo::LayoutUnit unit_ = geo::LayoutUnit::Millimeter;
    PublicationTemplateGovernance template_governance_;
    PublicationOutputMarkPolicy output_mark_policy_;
    PublicationGovernanceRules governance_;
    std::shared_ptr<PublicationWorkspace> workspace_;
    std::vector<std::shared_ptr<PublicationPage>> pages_;
    std::vector<std::shared_ptr<PublicationArtboard>> artboards_;
    u64 version_ = 0;
    i64 created_at_us_ = 0;
    i64 modified_at_us_ = 0;
    node::VersionBoundary version_boundary_;
    std::vector<node::VersionBoundary> archived_versions_;
    node::ObjectLifecycleRoute route_;
    effects::ApprovalState approval_state_ = effects::ApprovalState::Draft;
    PublicationDeliveryState delivery_state_ = PublicationDeliveryState::Working;
    std::vector<StableId> approval_ticket_ids_;
    std::vector<PageChangeRelay> page_change_relays_;
    std::vector<ArtboardChangeRelay> artboard_change_relays_;
    std::shared_ptr<PublicationWorkspace> workspace_relay_target_;
    ConnectionId workspace_connection_ = 0;
    bool suppress_child_change_relay_ = false;
};

class PublicationProjectDatabase {
public:
    struct RelationshipIndexes {
        std::unordered_map<StableId, PublicationDocumentId, StableIdHash> object_owner;
        std::unordered_map<StableId, std::vector<StableId>, StableIdHash> timeline_bindings;
        std::unordered_map<StableId, std::vector<StableId>, StableIdHash> history_bindings;
        std::unordered_map<StableId, std::vector<StableId>, StableIdHash> delivery_bindings;
        std::unordered_map<StableId, std::vector<StableId>, StableIdHash> template_bindings;
        std::unordered_map<StableId, std::vector<StableId>, StableIdHash> approval_ticket_bindings;
    };

    explicit PublicationProjectDatabase(
        IMetadataStore& metadata_store,
        std::shared_ptr<effects::ApprovalGovernanceHub> approval_hub = {});
    ~PublicationProjectDatabase();

    void set_rules(const PublicationGovernanceRules& rules) { rules_ = rules; }
    const PublicationGovernanceRules& rules() const { return rules_; }

    Result<void> set_approval_hub(std::shared_ptr<effects::ApprovalGovernanceHub> approval_hub);
    effects::ApprovalGovernanceHub* approval_hub() { return approval_hub_.get(); }
    const effects::ApprovalGovernanceHub* approval_hub() const { return approval_hub_.get(); }

    Status connect_document(const std::shared_ptr<PublicationDocument>& document);
    Status sync_document(const std::shared_ptr<PublicationDocument>& document);
    Status disconnect_document(PublicationDocumentId document_id);
    bool contains(PublicationDocumentId document_id) const;
    std::shared_ptr<PublicationDocument> find_document(PublicationDocumentId document_id) const;
    std::shared_ptr<PublicationDocument> find_owner_document(StableId object_id) const;
    Result<PublicationDocumentDescriptor> document_descriptor(
        PublicationDocumentId document_id) const;
    Result<PublicationObjectHandle> resolve_object(StableId object_id) const;
    Result<PublicationObjectSnapshot> object_snapshot(StableId object_id) const;
    Result<effects::ApprovalState> approval_state_for_object(StableId object_id) const;
    Result<PublicationDeliveryState> delivery_state_for_object(StableId object_id) const;
    Result<effects::ApprovalState> approval_state_for_document(
        PublicationDocumentId document_id) const;
    Result<effects::ApprovalState> approval_state_for_workspace(
        PublicationWorkspaceId workspace_id) const;
    Result<effects::ApprovalState> approval_state_for_page(PublicationPageId page_id) const;
    Result<effects::ApprovalState> approval_state_for_artboard(
        PublicationArtboardId artboard_id) const;
    Result<PublicationDeliveryState> delivery_state_for_document(
        PublicationDocumentId document_id) const;
    Result<PublicationDeliveryState> delivery_state_for_workspace(
        PublicationWorkspaceId workspace_id) const;
    Result<PublicationDeliveryState> delivery_state_for_page(PublicationPageId page_id) const;
    Result<PublicationDeliveryState> delivery_state_for_artboard(
        PublicationArtboardId artboard_id) const;
    Result<std::vector<PublicationDocumentId>> documents_for_project(
        const ProjectId& project_id) const;
    Result<std::vector<PublicationDocumentId>> documents_for_project(
        const ProjectId& project_id,
        PublicationDocumentRole role) const;
    Result<std::vector<PublicationDocumentDescriptor>> document_descriptors_for_project(
        const ProjectId& project_id) const;
    Result<std::vector<PublicationDocumentDescriptor>> document_descriptors_for_project(
        const ProjectId& project_id,
        PublicationDocumentRole role) const;
    Result<std::vector<PublicationSurfaceDescriptor>> surface_descriptors_for_project(
        const ProjectId& project_id) const;
    Result<std::vector<PublicationSurfaceDescriptor>> surface_descriptors_for_project(
        const ProjectId& project_id,
        PublicationDocumentRole role) const;
    std::vector<PublicationDocumentId> documents_for_timeline_anchor(
        const StableId& timeline_id) const;
    std::vector<PublicationDocumentId> template_dependents(
        PublicationDocumentId template_document_id) const;
    std::vector<PublicationDocumentId> documents_for_history_anchor(
        const StableId& history_id) const;
    std::vector<PublicationDocumentId> documents_for_delivery_anchor(
        const StableId& delivery_id) const;
    std::vector<PublicationDocumentId> documents_for_template_source(
        const StableId& template_source_id) const;
    std::vector<PublicationDocumentId> documents_for_approval_ticket(
        const StableId& ticket_id) const;
    std::vector<StableId> objects_for_document(PublicationDocumentId document_id) const;
    std::vector<StableId> objects_for_timeline_anchor(const StableId& timeline_id) const;
    std::vector<StableId> objects_for_history_anchor(const StableId& history_id) const;
    std::vector<StableId> objects_for_delivery_anchor(const StableId& delivery_id) const;
    std::vector<StableId> objects_for_template_source(const StableId& template_source_id) const;
    std::vector<StableId> objects_for_approval_ticket(const StableId& ticket_id) const;
    RelationshipIndexes relationship_indexes() const;
    Result<void> reconcile_metadata();
    Result<void> validate_document(const std::shared_ptr<PublicationDocument>& document) const;
    Result<void> validate() const;

private:
    void rebuild_indexes();
    void clear_document_connections();

    IMetadataStore* metadata_store_ = nullptr;
    std::shared_ptr<effects::ApprovalGovernanceHub> approval_hub_;
    PublicationGovernanceRules rules_;
    std::unordered_map<PublicationDocumentId, std::shared_ptr<PublicationDocument>> documents_;
    std::unordered_map<PublicationDocumentId, ConnectionId> document_connections_;
    std::unordered_map<PublicationDocumentId, std::vector<StableId>> known_objects_;
    std::unordered_map<ProjectId, std::vector<PublicationDocumentId>> project_documents_;
    RelationshipIndexes indexes_;
};

} // namespace hola::text
