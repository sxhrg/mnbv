#include "hola/text/publication_manifest.h"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <utility>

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

std::shared_ptr<PublicationDocument> make_manifest_document() {
    PublicationDocumentSpec document_spec;
    document_spec.name = "Manifest Smoke Publication";
    document_spec.project_id = ProjectId::generate();
    auto document = std::make_shared<PublicationDocument>(document_spec);

    PublicationPageSpec page_spec;
    page_spec.name = "Cover";
    page_spec.trim_box = {0.0f, 0.0f, 210.0f, 297.0f};
    page_spec.bleed = geo::LayoutInsets::uniform(3.0f);
    page_spec.safe_area = geo::LayoutInsets::uniform(8.0f);
    page_spec.delivery_state = PublicationDeliveryState::ReadyForDelivery;
    auto page = require_ok(document->add_page(page_spec), "adding manifest page failed");

    PublicationArtboardSpec artboard_spec;
    artboard_spec.name = "Poster";
    artboard_spec.frame = {240.0f, 0.0f, 420.0f, 594.0f};
    artboard_spec.bleed = geo::LayoutInsets::uniform(5.0f);
    artboard_spec.safe_area = geo::LayoutInsets::uniform(10.0f);
    artboard_spec.linked_page_id = page->id().raw();
    artboard_spec.delivery_state = PublicationDeliveryState::Delivered;
    auto artboard =
        require_ok(document->add_artboard(artboard_spec), "adding manifest artboard failed");

    require(document->workspace() != nullptr, "manifest document should provision a workspace");
    require_ok(document->workspace()->set_active_surface(
                   PublicationSurfaceRef::from_artboard(artboard->id())),
               "setting manifest active artboard failed");
    require_ok(document->set_delivery_state(PublicationDeliveryState::ReadyForDelivery),
               "setting manifest document delivery state failed");
    return document;
}

void assert_document_manifest_uses_formal_document_surface_model() {
    auto document = make_manifest_document();

    PublicationManifestBuildOptions options;
    options.require_active_surface = true;
    options.require_delivery_ready_surfaces = true;
    const auto manifest =
        require_ok(build_publication_manifest(*document, options),
                   "building direct publication manifest failed");

    require(manifest.ok(), "direct publication manifest should not report issues");
    require(manifest.document_id == document->id(), "manifest document id mismatch");
    require(manifest.project_id == document->project_id(), "manifest project id mismatch");
    require(manifest.workspace_id == document->workspace()->id(), "manifest workspace id mismatch");
    require(manifest.page_count == 1, "manifest page count mismatch");
    require(manifest.artboard_count == 1, "manifest artboard count mismatch");
    require(manifest.surfaces.size() == 2, "manifest should expose page and artboard surfaces");
    require(manifest.active_surface == document->workspace()->active_surface(),
            "manifest active surface mismatch");
    require(manifest.active_surface_index == 1,
            "manifest should locate the active artboard surface");
    require(manifest.has_bleed_output, "manifest should expose formal bleed output");
    require(manifest.has_safe_area_output, "manifest should expose formal safe-area output");
    require(manifest.delivery_ready, "manifest should expose document delivery readiness");
    require(manifest.surfaces[0].surface.kind == PublicationSurfaceKind::Page,
            "manifest first surface should be a page");
    require(manifest.surfaces[1].surface.kind == PublicationSurfaceKind::Artboard,
            "manifest second surface should be an artboard");
    require(manifest.surfaces[0].ready_for_delivery,
            "manifest page should expose delivery readiness");
    require(manifest.surfaces[1].ready_for_delivery,
            "manifest artboard should expose delivery readiness");
}

void assert_database_manifest_uses_connected_project_document() {
    auto document = make_manifest_document();
    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);
    require_ok(database.connect_document(document), "connecting manifest document failed");

    PublicationManifestBuildOptions options;
    options.require_active_surface = true;
    const auto manifest =
        require_ok(build_publication_manifest(database, document->id(), options),
                   "building database publication manifest failed");

    require(manifest.ok(), "database publication manifest should not report issues");
    require(manifest.document_id == document->id(), "database manifest document id mismatch");
    require(manifest.workspace_id == document->workspace()->id(),
            "database manifest workspace id mismatch");
    require(manifest.surfaces.size() == 2,
            "database manifest should expose connected document surfaces");

    PublicationPageSpec extra_page_spec;
    extra_page_spec.name = "Back Cover";
    extra_page_spec.trim_box = {0.0f, 320.0f, 210.0f, 297.0f};
    require_ok(document->add_page(extra_page_spec), "adding connected manifest page failed");

    const auto updated_manifest =
        require_ok(build_publication_manifest(database, document->id(), options),
                   "building updated database publication manifest failed");
    require(updated_manifest.surfaces.size() == 3,
            "database manifest should follow connected document changes");
    require(updated_manifest.page_count == 2,
            "database manifest should expose updated page count");
}

void assert_database_manifest_rejects_disconnected_document() {
    InMemoryMetadataStore metadata_store;
    PublicationProjectDatabase database(metadata_store);
    const auto manifest = build_publication_manifest(database, PublicationDocumentId::generate());
    require(!manifest.ok(), "database manifest should reject disconnected documents");
    require(manifest.error().code() == StatusCode::NotFound,
            "database manifest should report missing documents as not-found");
}

void assert_template_manifest_reports_governance_issue() {
    auto document = make_manifest_document();
    document->set_role(PublicationDocumentRole::Template);

    const auto manifest =
        require_ok(build_publication_manifest(*document),
                   "building template publication manifest failed");
    require(!manifest.ok(), "template publication manifest should report an issue");
    require(manifest.issues.size() == 1,
            "template publication manifest should expose one formal-document issue");
    require(manifest.issues[0].kind == PublicationManifestIssueKind::TemplateDocument,
            "template publication manifest issue kind mismatch");
}

} // namespace

int main() {
    assert_document_manifest_uses_formal_document_surface_model();
    assert_database_manifest_uses_connected_project_document();
    assert_database_manifest_rejects_disconnected_document();
    assert_template_manifest_reports_governance_issue();
    std::cout << "publication_manifest_smoke_ok" << std::endl;
    return 0;
}
