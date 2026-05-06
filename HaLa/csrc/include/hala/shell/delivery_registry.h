/**
 * hala/shell/delivery_registry.h - Whole-machine delivery registry
 *
 * Freezes the Direction 01 delivery-facing objects that should no longer live
 * only inside packaging scripts: release asset kinds, offline distribution
 * manifests, normalized delivery routes, and Windows packaging evidence.
 */
#pragma once

#include "route_registry.h"
#include "types.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace hala::shell {

enum class DeliveryArtifactKind : uint8_t {
    InstallationImage = 0,
    ComponentManifest = 1,
    DriverCheckResult = 2,
    IncrementalPatch = 3,
    RollbackImage = 4,
    OfflinePackageIndex = 5,
};

constexpr size_t HALA_DELIVERY_ARTIFACT_KIND_COUNT = 6u;

StringView delivery_artifact_kind_canonical_name(DeliveryArtifactKind kind) noexcept;
std::optional<DeliveryArtifactKind> delivery_artifact_kind_from_string(StringView name) noexcept;

enum class DeliveryEvidenceKind : uint8_t {
    InstalledPackageSmokeScript = 0,
    WindowsLoaderProbeScript = 1,
    WindowsRegressionGateScript = 2,
    PackagingEvidenceDocument = 3,
};

StringView delivery_evidence_kind_canonical_name(DeliveryEvidenceKind kind) noexcept;
inline StringView delivery_evidence_kind_to_string(DeliveryEvidenceKind kind) noexcept {
    return delivery_evidence_kind_canonical_name(kind);
}
std::optional<DeliveryEvidenceKind> delivery_evidence_kind_from_string(StringView name) noexcept;

struct DeliveryRoute {
    RouteSurface surface = RouteSurface::DeliveryOfflineDistribution;
    String canonical_surface;
    String source_surface;
    String route_value;

    [[nodiscard]] String to_json() const;
};

struct DeliveryManifest {
    String manifest_id;
    std::vector<String> required_formal_objects;
    std::vector<DeliveryRoute> delivery_routes;
    String template_bundle_id;
    std::vector<String> public_sample_ids;
    String summary;
    String source_path;
    bool source_exists = false;

    [[nodiscard]] bool has_surface(RouteSurface surface) const noexcept;
    [[nodiscard]] String to_json() const;
};

struct DeliveryEvidenceRecord {
    String evidence_id;
    DeliveryEvidenceKind kind = DeliveryEvidenceKind::InstalledPackageSmokeScript;
    String source_path;
    bool source_exists = false;
    bool required = true;

    [[nodiscard]] String to_json() const;
};

struct DeliveryCoverageReport {
    size_t manifest_count = 0u;
    size_t evidence_count = 0u;
    bool has_delivery_surface = false;
    bool has_windows_installed_smoke = false;
    bool has_windows_loader_probe = false;
    bool has_windows_regression_gate = false;
    bool has_packaging_evidence_document = false;
    bool has_release_guard = false;
    std::vector<String> manifest_ids;
    std::vector<String> evidence_ids;
    std::vector<String> missing_components;

    [[nodiscard]] String to_json() const;
};

class DeliveryRegistry {
public:
    DeliveryRegistry() = default;
    ~DeliveryRegistry() = default;

    DeliveryRegistry(const DeliveryRegistry&) = default;
    DeliveryRegistry& operator=(const DeliveryRegistry&) = default;
    DeliveryRegistry(DeliveryRegistry&&) noexcept = default;
    DeliveryRegistry& operator=(DeliveryRegistry&&) noexcept = default;

    [[nodiscard]] ShellStatus register_manifest(DeliveryManifest manifest);
    [[nodiscard]] ShellStatus register_manifest_from_json(
        StringView manifest_json,
        String source_path = {});
    [[nodiscard]] ShellStatus register_bundle_from_json(StringView bundle_json);

    [[nodiscard]] ShellStatus register_evidence(DeliveryEvidenceRecord evidence);
    [[nodiscard]] ShellStatus register_evidence(
        String evidence_id,
        DeliveryEvidenceKind kind,
        String source_path,
        bool required = true);

    [[nodiscard]] size_t manifest_count() const noexcept { return manifests_.size(); }
    [[nodiscard]] size_t evidence_count() const noexcept { return evidence_.size(); }
    void clear() noexcept;

    [[nodiscard]] std::optional<DeliveryManifest> find_manifest(StringView manifest_id) const;
    [[nodiscard]] std::vector<DeliveryManifest> manifests_for_surface(RouteSurface surface) const;
    [[nodiscard]] std::vector<DeliveryEvidenceRecord> evidence_for_kind(DeliveryEvidenceKind kind) const;
    [[nodiscard]] DeliveryCoverageReport coverage_report() const;

private:
    std::vector<DeliveryManifest> manifests_;
    std::vector<DeliveryEvidenceRecord> evidence_;
    RouteRegistry route_registry_;
};

} // namespace hala::shell
