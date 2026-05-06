#include "hola/text/publication_manifest.h"

#include <algorithm>
#include <utility>

namespace hola::text {

namespace {

constexpr char kPublicationManifestDomain[] = "text.publication_manifest";

bool delivery_state_is_ready(PublicationDeliveryState state) {
    return state == PublicationDeliveryState::ReadyForDelivery ||
           state == PublicationDeliveryState::Delivered ||
           state == PublicationDeliveryState::Published ||
           state == PublicationDeliveryState::Archived;
}

bool valid_insets(const geo::LayoutInsets& insets) {
    return insets.valid();
}

bool has_non_empty_insets(const geo::LayoutInsets& insets) {
    return valid_insets(insets) && !insets.empty();
}

PublicationManifestIssue make_issue(PublicationManifestIssueKind kind,
                                    PublicationSurfaceRef surface,
                                    std::string message) {
    PublicationManifestIssue issue;
    issue.kind = kind;
    issue.surface = surface;
    issue.message = std::move(message);
    return issue;
}

PublicationManifestSurface make_manifest_surface(const PublicationSurfaceDescriptor& descriptor) {
    PublicationManifestSurface surface;
    surface.surface = descriptor.surface;
    surface.name = descriptor.name;
    surface.bounds = descriptor.bounds;
    surface.template_source_id = descriptor.template_source_id;
    surface.linked_page_id = descriptor.linked_page_id;
    surface.page_role = descriptor.page_role;
    surface.delivery_state = descriptor.delivery_state;
    surface.approval_state = descriptor.approval_state;
    surface.page_number = descriptor.page_number;
    surface.section_index = descriptor.section_index;
    surface.artboard_order = descriptor.artboard_order;
    surface.facing_page = descriptor.facing_page;
    surface.clip_content = descriptor.clip_content;
    surface.visible = descriptor.visible;
    surface.locked = descriptor.locked;
    surface.template_managed = descriptor.template_managed;
    surface.geometry_locked = descriptor.geometry_locked;
    surface.bleed_locked = descriptor.bleed_locked;
    surface.safe_area_locked = descriptor.safe_area_locked;
    surface.name_locked = descriptor.name_locked;
    surface.has_bleed = has_non_empty_insets(descriptor.bounds.bleed);
    surface.has_safe_area = has_non_empty_insets(descriptor.bounds.safe_area);
    surface.ready_for_delivery = delivery_state_is_ready(descriptor.delivery_state);
    return surface;
}

} // namespace

Result<PublicationDocumentManifest> build_publication_manifest(
    const PublicationDocumentDescriptor& document,
    const std::vector<PublicationSurfaceDescriptor>& surfaces,
    PublicationManifestBuildOptions options) {
    if (document.document_id.is_nil()) {
        return Status::invalid_argument("publication manifest requires a document id",
                                        kPublicationManifestDomain);
    }

    PublicationDocumentManifest manifest;
    manifest.document_id = document.document_id;
    manifest.workspace_id = document.workspace_id;
    manifest.project_id = document.project_id;
    manifest.name = document.name;
    manifest.role = document.role;
    manifest.unit = document.unit;
    manifest.template_governance = document.template_governance;
    manifest.output_mark_policy = document.output_mark_policy;
    manifest.delivery_state = document.delivery_state;
    manifest.approval_state = document.approval_state;
    manifest.active_surface = document.active_surface;
    manifest.extent = document.extent;
    manifest.page_count = document.page_count;
    manifest.artboard_count = document.artboard_count;
    manifest.open_surface_count = document.open_surface_count;
    manifest.project_bound = !document.project_id.is_nil();
    manifest.template_bound = document.template_bound;
    manifest.workspace_available = document.workspace_available;
    manifest.delivery_ready = delivery_state_is_ready(document.delivery_state);

    if (options.require_project_binding && !manifest.project_bound) {
        manifest.issues.push_back(make_issue(PublicationManifestIssueKind::MissingProjectBinding,
                                             {},
                                             "publication document is not bound to a project"));
    }

    if (options.require_formal_document && document.role != PublicationDocumentRole::Formal) {
        manifest.issues.push_back(make_issue(PublicationManifestIssueKind::TemplateDocument,
                                             {},
                                             "publication manifest requires a formal document"));
    }

    manifest.surfaces.reserve(surfaces.size());
    for (const auto& descriptor : surfaces) {
        if (descriptor.document_id != document.document_id) {
            manifest.issues.push_back(make_issue(
                PublicationManifestIssueKind::SurfaceDocumentMismatch,
                descriptor.surface,
                "publication surface belongs to a different document"));
            continue;
        }

        if (!options.include_hidden_surfaces && !descriptor.visible) {
            continue;
        }

        PublicationManifestSurface surface = make_manifest_surface(descriptor);
        if (surface.surface == document.active_surface) {
            manifest.active_surface_index = static_cast<i32>(manifest.surfaces.size());
        }
        if (surface.visible) {
            manifest.has_visible_surfaces = true;
        }
        manifest.has_bleed_output = manifest.has_bleed_output || surface.has_bleed;
        manifest.has_safe_area_output = manifest.has_safe_area_output || surface.has_safe_area;

        if (descriptor.bounds.trim_box.empty()) {
            manifest.issues.push_back(make_issue(PublicationManifestIssueKind::EmptyTrimBox,
                                                 descriptor.surface,
                                                 "publication surface trim box is empty"));
        }
        if (!valid_insets(descriptor.bounds.bleed)) {
            manifest.issues.push_back(make_issue(PublicationManifestIssueKind::InvalidBleed,
                                                 descriptor.surface,
                                                 "publication surface bleed is invalid"));
        }
        if (!valid_insets(descriptor.bounds.safe_area)) {
            manifest.issues.push_back(make_issue(PublicationManifestIssueKind::InvalidSafeArea,
                                                 descriptor.surface,
                                                 "publication surface safe area is invalid"));
        }
        if (options.require_delivery_ready_surfaces && !surface.ready_for_delivery) {
            manifest.issues.push_back(make_issue(PublicationManifestIssueKind::DeliveryNotReady,
                                                 descriptor.surface,
                                                 "publication surface is not ready for delivery"));
        }

        manifest.surfaces.push_back(std::move(surface));
    }

    const auto page_count = std::count_if(manifest.surfaces.begin(),
                                          manifest.surfaces.end(),
                                          [](const PublicationManifestSurface& surface) {
                                              return surface.surface.kind ==
                                                     PublicationSurfaceKind::Page;
                                          });
    const auto artboard_count = std::count_if(manifest.surfaces.begin(),
                                              manifest.surfaces.end(),
                                              [](const PublicationManifestSurface& surface) {
                                                  return surface.surface.kind ==
                                                         PublicationSurfaceKind::Artboard;
                                              });

    if (page_count == 0 && document.page_count > 0) {
        manifest.issues.push_back(make_issue(PublicationManifestIssueKind::MissingPageSurface,
                                             {},
                                             "publication manifest is missing page surfaces"));
    }
    if (artboard_count == 0 && document.artboard_count > 0) {
        manifest.issues.push_back(make_issue(PublicationManifestIssueKind::MissingArtboardSurface,
                                             {},
                                             "publication manifest is missing artboard surfaces"));
    }

    if ((options.require_active_surface || document.active_surface.is_valid()) &&
        manifest.active_surface_index < 0) {
        manifest.issues.push_back(make_issue(PublicationManifestIssueKind::MissingActiveSurface,
                                             document.active_surface,
                                             "publication active surface is not in the manifest"));
    }

    return manifest;
}

Result<PublicationDocumentManifest> build_publication_manifest(
    const PublicationDocument& document,
    PublicationManifestBuildOptions options) {
    return build_publication_manifest(document.descriptor(),
                                      document.document_surface_descriptors(),
                                      options);
}

Result<PublicationDocumentManifest> build_publication_manifest(
    const PublicationProjectDatabase& database,
    PublicationDocumentId document_id,
    PublicationManifestBuildOptions options) {
    if (document_id.is_nil()) {
        return Status::invalid_argument("publication database manifest requires a document id",
                                        kPublicationManifestDomain);
    }

    auto document = database.find_document(document_id);
    if (!document) {
        return Status::not_found("publication database document not found for manifest",
                                 kPublicationManifestDomain);
    }

    auto descriptor = database.document_descriptor(document_id);
    if (!descriptor.ok()) {
        return descriptor.error();
    }
    return build_publication_manifest(descriptor.value(),
                                      document->document_surface_descriptors(),
                                      options);
}

} // namespace hola::text
