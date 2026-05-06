#pragma once

#include "hola/core/lifecycle_kernel.h"
#include "hola/core/semantic_version.h"
#include "hola/text/publication_model.h"

#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace hola::text {

struct PublicationDocumentWorkspaceBindingOptions {
    std::string binding_key;
    std::string display_name;
    std::string primary_path;
    std::string recovery_path;
    std::string module = "text";
    std::string surface = "hola.text.publication_document";
    std::string kind = "publication_document";
    std::string actor = "system";
    std::optional<bool> modified;
    std::optional<bool> restore_on_launch;
    bool write_primary_copy = false;
    bool write_recovery_copy = false;
};

struct PublicationSurfaceWorkspaceBindingOptions {
    std::string binding_key;
    std::string display_name;
    std::string primary_path;
    std::string recovery_path;
    std::string module = "text";
    std::string surface = "hola.text.publication_surface";
    std::string kind = "publication_surface";
    std::string actor = "system";
    std::optional<bool> modified;
    std::optional<bool> restore_on_launch;
    bool write_primary_copy = false;
    bool write_recovery_copy = false;
};

struct PublicationWorkspaceSurfaceIdentity {
    PublicationSurfaceKind kind = PublicationSurfaceKind::Page;
    StableId surface_id;
    i64 page_number = 0;
    i64 page_section_index = -1;
    i64 artboard_order = -1;
};

struct PublicationPageWorkspaceDescriptor {
    PublicationPageId page_id;
    StableId template_source_id;
    std::string name;
    geo::LayoutRect trim_box;
    geo::LayoutInsets bleed;
    geo::LayoutInsets safe_area;
    PublicationPageRole role = PublicationPageRole::Standard;
    effects::ApprovalState approval_state = effects::ApprovalState::Draft;
    PublicationDeliveryState delivery_state = PublicationDeliveryState::Working;
    i64 page_number = 0;
    i64 section_index = 0;
    bool facing_page = false;
    bool visible = true;
    bool locked = false;
    bool template_managed = false;
    bool geometry_locked = false;
    bool bleed_locked = false;
    bool safe_area_locked = false;
    bool name_locked = false;
    bool project_bound = false;
    bool timeline_bound = false;
    bool history_bound = false;
    bool delivery_bound = false;
    StableId project_anchor_id;
    StableId timeline_anchor_id;
    StableId history_anchor_id;
    StableId delivery_anchor_id;
};

struct PublicationArtboardWorkspaceDescriptor {
    PublicationArtboardId artboard_id;
    StableId template_source_id;
    StableId linked_page_id;
    std::string name;
    geo::LayoutRect frame;
    geo::LayoutInsets bleed;
    geo::LayoutInsets safe_area;
    effects::ApprovalState approval_state = effects::ApprovalState::Draft;
    PublicationDeliveryState delivery_state = PublicationDeliveryState::Working;
    i64 linked_page_number = 0;
    i64 linked_page_section_index = -1;
    i64 order = 0;
    bool clip_content = true;
    bool visible = true;
    bool locked = false;
    bool template_managed = false;
    bool geometry_locked = false;
    bool bleed_locked = false;
    bool safe_area_locked = false;
    bool name_locked = false;
    bool project_bound = false;
    bool timeline_bound = false;
    bool history_bound = false;
    bool delivery_bound = false;
    StableId project_anchor_id;
    StableId timeline_anchor_id;
    StableId history_anchor_id;
    StableId delivery_anchor_id;
};

struct PublicationDocumentWorkspaceDescriptor {
    PublicationDocumentId document_id;
    PublicationWorkspaceId workspace_id;
    ProjectId project_id;
    StableId template_document_id;
    StableId template_workspace_id;
    StableId workspace_project_id;
    StableId workspace_timeline_id;
    StableId workspace_history_id;
    StableId workspace_delivery_id;
    StableId active_surface_id;
    SemanticVersion schema_version{1, 0, 0};
    std::string binding_key;
    std::string display_name;
    std::string primary_path;
    std::string recovery_path;
    std::string module = "text";
    std::string surface = "hola.text.publication_document";
    std::string kind = "publication_document";
    std::string actor = "system";
    std::string document_name;
    PublicationDocumentRole document_role = PublicationDocumentRole::Formal;
    PublicationWorkspaceMode workspace_mode = PublicationWorkspaceMode::Layout;
    geo::LayoutUnit unit = geo::LayoutUnit::Millimeter;
    PublicationTemplateGovernance template_governance;
    PublicationOutputMarkPolicy output_mark_policy;
    PublicationGovernanceRules governance;
    PublicationSurfaceKind active_surface_kind = PublicationSurfaceKind::Page;
    effects::ApprovalState approval_state = effects::ApprovalState::Draft;
    PublicationDeliveryState delivery_state = PublicationDeliveryState::Working;
    i64 active_page_number = 0;
    i64 active_page_section_index = -1;
    i64 active_artboard_order = -1;
    std::vector<PublicationPageWorkspaceDescriptor> pages;
    std::vector<PublicationArtboardWorkspaceDescriptor> artboards;
    std::vector<PublicationWorkspaceSurfaceIdentity> open_surfaces;
    std::vector<geo::LayoutRuleGridSpec> rule_grids;
    std::vector<geo::LayoutGuide> guides;
    PublicationBaselineGridSpec baseline_grid;
    effects::ApprovalState workspace_approval_state = effects::ApprovalState::Draft;
    PublicationDeliveryState workspace_delivery_state = PublicationDeliveryState::Working;
    f32 zoom = 1.0f;
    algo::Vec2 scroll{0.0f, 0.0f};
    algo::Vec2 canvas_origin{0.0f, 0.0f};
    bool workspace_measurement_captured = false;
    bool workspace_view_state_captured = false;
    i64 page_count = 0;
    i64 artboard_count = 0;
    i64 open_surface_count = 0;
    i64 revision = 0;
    i64 created_at_us = 0;
    i64 modified_at_us = 0;
    bool show_pages = true;
    bool show_artboards = true;
    bool show_bleed = true;
    bool show_safe_area = true;
    bool show_rulers = true;
    bool show_guides = true;
    bool snap_to_grid = true;
    bool isolate_active_surface = false;
    bool active_surface_valid = false;
    bool template_bound = false;
    bool workspace_project_bound = false;
    bool workspace_timeline_bound = false;
    bool workspace_history_bound = false;
    bool workspace_delivery_bound = false;
    bool modified = false;
    bool restore_on_launch = true;
    bool write_primary_copy = false;
    bool write_recovery_copy = false;
    bool project_bound = false;
    bool timeline_bound = false;
    bool history_bound = false;
    bool delivery_bound = false;
};

struct PublicationSurfaceWorkspaceDescriptor {
    PublicationDocumentWorkspaceDescriptor document;
    PublicationWorkspaceSurfaceIdentity surface_identity;
    SemanticVersion schema_version{1, 0, 0};
    std::string binding_key;
    std::string display_name;
    std::string primary_path;
    std::string recovery_path;
    std::string module = "text";
    std::string surface = "hola.text.publication_surface";
    std::string kind = "publication_surface";
    std::string actor = "system";
    i64 revision = 0;
    i64 created_at_us = 0;
    i64 modified_at_us = 0;
    bool workspace_surface_open = false;
    bool workspace_surface_active = false;
    bool modified = false;
    bool restore_on_launch = true;
    bool write_primary_copy = false;
    bool write_recovery_copy = false;
};

struct RestoredPublicationSurfaceWorkspace {
    std::shared_ptr<PublicationDocument> document;
    PublicationSurfaceRef surface;

    std::shared_ptr<PublicationPage> page() const {
        return document == nullptr || surface.kind != PublicationSurfaceKind::Page
            ? std::shared_ptr<PublicationPage>{}
            : document->find_page(PublicationPageId(surface.id));
    }

    std::shared_ptr<PublicationArtboard> artboard() const {
        return document == nullptr || surface.kind != PublicationSurfaceKind::Artboard
            ? std::shared_ptr<PublicationArtboard>{}
            : document->find_artboard(PublicationArtboardId(surface.id));
    }
};

class PublicationWorkspaceBridge {
public:
    static Result<void> save_document(const PublicationDocument& document,
                                      std::string_view path);

    static Result<std::shared_ptr<PublicationDocument>> load_document(std::string_view path);

    static Result<PublicationDocumentWorkspaceDescriptor> describe_document(
        const PublicationDocument& document,
        PublicationDocumentWorkspaceBindingOptions options = {});

    static Result<PublicationSurfaceWorkspaceDescriptor> describe_surface(
        const PublicationDocument& document,
        PublicationSurfaceRef surface,
        PublicationSurfaceWorkspaceBindingOptions options = {});

    static Result<std::string> serialize_descriptor_json(
        const PublicationDocumentWorkspaceDescriptor& descriptor);

    static Result<std::string> serialize_surface_descriptor_json(
        const PublicationSurfaceWorkspaceDescriptor& descriptor);

    static Result<PublicationDocumentWorkspaceDescriptor> deserialize_descriptor_json(
        std::string_view json);

    static Result<PublicationSurfaceWorkspaceDescriptor> deserialize_surface_descriptor_json(
        std::string_view json);

    static Result<core::SessionWorkspaceEntry> make_workspace_entry(
        const PublicationDocument& document,
        PublicationDocumentWorkspaceBindingOptions options = {});

    static Result<core::SessionWorkspaceEntry> make_surface_workspace_entry(
        const PublicationDocument& document,
        PublicationSurfaceRef surface,
        PublicationSurfaceWorkspaceBindingOptions options = {});

    static PublicationDocumentWorkspaceBindingOptions restore_binding_options(
        const core::SessionWorkspaceEntry& entry);

    static PublicationSurfaceWorkspaceBindingOptions restore_surface_binding_options(
        const core::SessionWorkspaceEntry& entry);

    static Result<void> persist_workspace(
        const PublicationDocument& document,
        PublicationDocumentWorkspaceBindingOptions options = {});

    static Result<void> persist_surface_workspace(
        const PublicationDocument& document,
        PublicationSurfaceRef surface,
        PublicationSurfaceWorkspaceBindingOptions options = {});

    static Result<void> sync_workspace(
        core::LifecycleKernel& lifecycle,
        const PublicationDocument& document,
        PublicationDocumentWorkspaceBindingOptions options = {});

    static Result<void> sync_surface_workspace(
        core::LifecycleKernel& lifecycle,
        const PublicationDocument& document,
        PublicationSurfaceRef surface,
        PublicationSurfaceWorkspaceBindingOptions options = {});

    static Result<void> sync_connected_workspace(
        core::LifecycleKernel& lifecycle,
        PublicationProjectDatabase& database,
        const std::shared_ptr<PublicationDocument>& document,
        PublicationDocumentWorkspaceBindingOptions options = {});

    static Result<void> sync_connected_surface_workspace(
        core::LifecycleKernel& lifecycle,
        PublicationProjectDatabase& database,
        const std::shared_ptr<PublicationDocument>& document,
        PublicationSurfaceRef surface,
        PublicationSurfaceWorkspaceBindingOptions options = {});

    static Result<std::shared_ptr<PublicationDocument>> restore_document(
        const core::SessionWorkspaceEntry& entry,
        bool prefer_recovery = true);

    static Result<RestoredPublicationSurfaceWorkspace> restore_surface(
        const core::SessionWorkspaceEntry& entry,
        bool prefer_recovery = true);

    static Result<std::shared_ptr<PublicationDocument>> restore_connected_document(
        const core::SessionWorkspaceEntry& entry,
        PublicationProjectDatabase& database,
        bool prefer_recovery = true);

    static Result<RestoredPublicationSurfaceWorkspace> restore_connected_surface(
        const core::SessionWorkspaceEntry& entry,
        PublicationProjectDatabase& database,
        bool prefer_recovery = true);
};

} // namespace hola::text
