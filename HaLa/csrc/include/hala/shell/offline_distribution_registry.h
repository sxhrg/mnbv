/**
 * hala/shell/offline_distribution_registry.h - Offline delivery registry
 *
 * Package-level registry above DeliveryRegistry. It freezes which delivery
 * artifacts belong to one offline bundle and whether the bundle is ready for
 * enterprise/offline handoff once the required whole-machine route surfaces
 * and concrete source assets are present.
 */
#pragma once

#include "hala/shell/delivery_registry.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace hala::shell {

struct DeliveryArtifactRecord {
    String artifact_id;
    DeliveryArtifactKind kind = DeliveryArtifactKind::InstallationImage;
    String logical_asset;
    String source_path;
    String version_tag;
    String checksum;
    uint64_t size_bytes = 0u;
    bool required = true;
    bool source_exists = false;

    [[nodiscard]] String to_json() const;
};

struct OfflineDistributionPackage {
    String package_id;
    String entry_id;
    String channel;
    String version_line;
    String help_bundle_id;
    std::vector<String> artifact_ids;
    std::vector<String> public_sample_ids;
    String source_path;
    bool source_exists = false;

    [[nodiscard]] String to_json() const;
};

struct DeliveryReadinessReport {
    String package_id;
    String entry_id;
    size_t artifact_count = 0u;
    size_t required_artifact_kind_count = 0u;
    size_t materialized_artifact_count = 0u;
    bool has_required_artifacts = false;
    bool has_existing_artifact_sources = false;
    bool has_release_bus = false;
    bool has_supporting_surface_set = false;
    bool has_help_bundle = false;
    bool ready_for_enterprise_delivery = false;
    std::vector<String> present_artifact_kinds;
    std::vector<String> missing_artifact_kinds;
    std::vector<String> missing_artifact_ids;
    std::vector<String> missing_source_artifact_ids;
    std::vector<String> present_surfaces;
    std::vector<String> missing_surfaces;

    [[nodiscard]] String to_json() const;
};

class OfflineDistributionRegistry {
public:
    OfflineDistributionRegistry() = default;
    ~OfflineDistributionRegistry() = default;

    OfflineDistributionRegistry(const OfflineDistributionRegistry&) = default;
    OfflineDistributionRegistry& operator=(const OfflineDistributionRegistry&) = default;
    OfflineDistributionRegistry(OfflineDistributionRegistry&&) noexcept = default;
    OfflineDistributionRegistry& operator=(OfflineDistributionRegistry&&) noexcept = default;

    [[nodiscard]] ShellStatus register_artifact(DeliveryArtifactRecord record);
    [[nodiscard]] ShellStatus register_package(OfflineDistributionPackage package);
    [[nodiscard]] ShellStatus register_bundle_from_json(
        StringView bundle_json,
        String source_path = {});

    [[nodiscard]] size_t artifact_count() const noexcept { return artifacts_.size(); }
    [[nodiscard]] size_t package_count() const noexcept { return packages_.size(); }

    void clear() noexcept;

    [[nodiscard]] std::optional<DeliveryArtifactRecord> find_artifact(StringView artifact_id) const;
    [[nodiscard]] std::optional<OfflineDistributionPackage> find_package(StringView package_id) const;
    [[nodiscard]] std::vector<DeliveryArtifactRecord> artifacts_for_package(StringView package_id) const;
    [[nodiscard]] DeliveryReadinessReport readiness_for_package(
        StringView package_id,
        const RouteRegistry* route_registry = nullptr) const;

private:
    std::vector<DeliveryArtifactRecord> artifacts_;
    std::vector<OfflineDistributionPackage> packages_;
};

} // namespace hala::shell
