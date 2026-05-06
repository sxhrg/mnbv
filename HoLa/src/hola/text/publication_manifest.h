// hola/text/publication_manifest.h - publication document delivery manifest
#pragma once

#include "hola/text/publication_model.h"

#include <vector>

namespace hola::text {

enum class PublicationManifestIssueKind : i32 {
    MissingProjectBinding = 0,
    TemplateDocument,
    SurfaceDocumentMismatch,
    MissingPageSurface,
    MissingArtboardSurface,
    MissingActiveSurface,
    EmptyTrimBox,
    InvalidBleed,
    InvalidSafeArea,
    DeliveryNotReady,
    MissingVisibleSurface,
    DocumentDeliveryNotReady,
    DocumentApprovalNotReady,
    SurfaceApprovalNotReady,
};

struct PublicationManifestIssue {
    PublicationManifestIssueKind kind = PublicationManifestIssueKind::MissingProjectBinding;
    PublicationSurfaceRef surface;
    std::string message;
};

struct PublicationManifestSurface {
    PublicationSurfaceRef surface;
    std::string name;
    geo::LayoutBounds bounds;
    StableId template_source_id;
    PublicationPageId linked_page_id;
    PublicationPageRole page_role = PublicationPageRole::Standard;
    PublicationDeliveryState delivery_state = PublicationDeliveryState::Working;
    effects::ApprovalState approval_state = effects::ApprovalState::Draft;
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
    bool has_bleed = false;
    bool has_safe_area = false;
    bool ready_for_delivery = false;
    bool approved = false;
};

struct PublicationDocumentManifest {
    PublicationDocumentId document_id;
    PublicationWorkspaceId workspace_id;
    ProjectId project_id;
    std::string name;
    PublicationDocumentRole role = PublicationDocumentRole::Formal;
    geo::LayoutUnit unit = geo::LayoutUnit::Millimeter;
    PublicationTemplateGovernance template_governance;
    PublicationOutputMarkPolicy output_mark_policy;
    PublicationDeliveryState delivery_state = PublicationDeliveryState::Working;
    effects::ApprovalState approval_state = effects::ApprovalState::Draft;
    PublicationSurfaceRef active_surface;
    geo::LayoutRect extent;
    std::vector<PublicationManifestSurface> surfaces;
    std::vector<PublicationManifestIssue> issues;
    i32 page_count = 0;
    i32 artboard_count = 0;
    i32 open_surface_count = 0;
    i32 active_surface_index = -1;
    bool project_bound = false;
    bool template_bound = false;
    bool workspace_available = false;
    bool has_visible_surfaces = false;
    bool has_bleed_output = false;
    bool has_safe_area_output = false;
    bool delivery_ready = false;
    bool approval_ready = false;

    bool ok() const { return issues.empty(); }
};

struct PublicationManifestBuildOptions {
    bool require_formal_document = true;
    bool require_project_binding = true;
    bool require_visible_surface = false;
    bool require_active_surface = false;
    bool require_delivery_ready_document = false;
    bool require_delivery_ready_surfaces = false;
    bool require_approved_document = false;
    bool require_approved_surfaces = false;
    bool include_hidden_surfaces = true;
};

Result<PublicationDocumentManifest> build_publication_manifest(
    const PublicationDocumentDescriptor& document,
    const std::vector<PublicationSurfaceDescriptor>& surfaces,
    PublicationManifestBuildOptions options = {});

Result<PublicationDocumentManifest> build_publication_manifest(
    const PublicationDocument& document,
    PublicationManifestBuildOptions options = {});

Result<PublicationDocumentManifest> build_publication_manifest(
    const PublicationProjectDatabase& database,
    PublicationDocumentId document_id,
    PublicationManifestBuildOptions options = {});

} // namespace hola::text
