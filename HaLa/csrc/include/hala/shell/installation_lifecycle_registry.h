/**
 * hala/shell/installation_lifecycle_registry.h - Topic 13 install/update lifecycle registry
 *
 * Freezes the formal Windows-first installation workflow objects needed before
 * HaLa can ship a package: engineering import, install, upgrade, rollback,
 * repair, offline migration, compatibility probes, and acceptance assets.
 */
#pragma once

#include "release_train_registry.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace hala::shell {

enum class InstallationActionKind : uint8_t {
    EngineeringImport = 0,
    Install = 1,
    Upgrade = 2,
    Rollback = 3,
    Repair = 4,
    OfflineMigration = 5,
};

enum class InstallationActionState : uint8_t {
    Planned = 0,
    Ready = 1,
    Completed = 2,
    Failed = 3,
};

constexpr size_t HALA_INSTALLATION_ACTION_COUNT = 6u;

StringView installation_action_kind_canonical_name(InstallationActionKind kind) noexcept;
std::optional<InstallationActionKind> installation_action_kind_from_string(StringView name) noexcept;
StringView installation_action_state_canonical_name(InstallationActionState state) noexcept;
std::optional<InstallationActionState> installation_action_state_from_string(StringView name) noexcept;

struct InstallationStepRecord {
    InstallationActionKind action = InstallationActionKind::EngineeringImport;
    InstallationActionState state = InstallationActionState::Planned;
    String script_path;
    String evidence_ref;
    String summary;
    bool required = true;
    bool script_exists = false;
    bool evidence_exists = false;

    [[nodiscard]] String to_json() const;
};

struct WindowsCompatibilityProbe {
    String probe_id;
    String driver_probe_path;
    String packaging_evidence_path;
    bool requires_elevation = false;
    bool supports_low_spec_fallback = true;
    bool supports_high_dpi = true;
    bool supports_multi_display = true;
    bool supports_offline_environment = true;
    bool driver_probe_exists = false;
    bool packaging_evidence_exists = false;

    [[nodiscard]] String to_json() const;
};

struct InstallationLifecycleWorkflow {
    String workflow_id;
    String package_id;
    String release_candidate_id;
    String entry_id;
    String version_line;
    String summary;
    std::vector<InstallationStepRecord> steps;
    WindowsCompatibilityProbe windows_probe;
    std::vector<String> template_asset_paths;
    std::vector<String> sample_asset_paths;

    [[nodiscard]] String to_json() const;
};

struct InstallationRolloutReport {
    String workflow_id;
    String package_id;
    String release_candidate_id;
    size_t step_count = 0u;
    bool has_engineering_import = false;
    bool has_install_path = false;
    bool has_upgrade_path = false;
    bool has_rollback_path = false;
    bool has_repair_path = false;
    bool has_offline_migration_path = false;
    bool has_windows_driver_probe = false;
    bool has_packaging_evidence = false;
    bool has_template_assets = false;
    bool has_sample_assets = false;
    bool has_delivery_readiness = false;
    bool has_release_candidate = false;
    bool has_audit_trail = false;
    bool has_windows_first_release_support = false;
    bool has_offline_environment_support = false;
    bool ready_for_windows_first_release = false;
    bool ready_for_enterprise_rollout = false;
    std::vector<String> missing_components;
    std::vector<String> missing_asset_paths;
    std::vector<String> missing_step_actions;

    [[nodiscard]] String to_json() const;
};

class InstallationLifecycleRegistry {
public:
    InstallationLifecycleRegistry() = default;
    ~InstallationLifecycleRegistry() = default;

    InstallationLifecycleRegistry(const InstallationLifecycleRegistry&) = default;
    InstallationLifecycleRegistry& operator=(const InstallationLifecycleRegistry&) = default;
    InstallationLifecycleRegistry(InstallationLifecycleRegistry&&) noexcept = default;
    InstallationLifecycleRegistry& operator=(InstallationLifecycleRegistry&&) noexcept = default;

    [[nodiscard]] ShellStatus register_workflow(InstallationLifecycleWorkflow workflow);
    [[nodiscard]] ShellStatus register_bundle_from_json(StringView bundle_json);

    [[nodiscard]] size_t workflow_count() const noexcept { return workflows_.size(); }

    void clear() noexcept;

    [[nodiscard]] std::optional<InstallationLifecycleWorkflow> find_workflow(
        StringView workflow_id) const;
    [[nodiscard]] InstallationRolloutReport rollout_report(
        StringView workflow_id,
        const OfflineDistributionRegistry* offline_registry = nullptr,
        const ReleaseTrainRegistry* release_train_registry = nullptr,
        const RouteRegistry* route_registry = nullptr) const;

private:
    std::vector<InstallationLifecycleWorkflow> workflows_;
};

} // namespace hala::shell
