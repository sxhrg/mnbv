/**
 * hala/shell/windows_delivery_promotion_registry.h - Windows delivery promotion evidence
 *
 * Freezes the Direction 01 Windows-first delivery evidence that currently
 * lives in workspace JSON artifacts: installed-package smoke, loader probes,
 * and controlled-venv regression gates.
 */
#pragma once

#include "types.h"

#include <optional>
#include <vector>

namespace hala::shell {

struct InstalledPackageSmokeRecord {
    String evidence_id;
    String source_path;
    bool source_exists = false;
    String timestamp;
    String wheel_path;
    String venv_path;
    bool passed = false;
    bool imports_from_site_packages = false;
    size_t wheel_native_entry_count = 0u;
    size_t wheel_pyc_entry_count = 0u;
    size_t installed_native_entry_count = 0u;
    size_t installed_pyc_entry_count = 0u;
    std::vector<String> blockers;

    [[nodiscard]] String to_json() const;
};

struct WindowsLoaderProbeRecord {
    String evidence_id;
    String source_path;
    bool source_exists = false;
    String timestamp;
    String best_backend;
    bool bindings_import = false;
    bool bridge_available = false;
    bool clib_available = false;
    bool installed_package_smoke_passed = false;
    bool smoke_gate_passed = false;
    bool benchmark_gate_passed = false;
    bool has_packaging_alignment = false;
    size_t missing_candidate_count = 0u;
    size_t package_artifact_count = 0u;
    std::vector<String> risks;

    [[nodiscard]] String to_json() const;
};

struct WindowsRegressionGateRecord {
    String evidence_id;
    String source_path;
    bool source_exists = false;
    String timestamp;
    String gate_type;
    String gate_status;
    String wheel_path;
    bool passed = false;
    bool installed_package_smoke_passed = false;
    bool imports_from_site_packages = false;
    bool contract_suite_passed = false;
    size_t contract_test_count = 0u;
    std::vector<String> blockers;

    [[nodiscard]] String to_json() const;
};

struct WindowsPromotionReport {
    size_t installed_smoke_count = 0u;
    size_t loader_probe_count = 0u;
    size_t regression_gate_count = 0u;
    bool has_installed_package_smoke = false;
    bool installed_smoke_passed = false;
    bool has_loader_probe = false;
    bool has_native_backend_loader = false;
    bool has_packaging_alignment = false;
    bool loader_probe_passed = false;
    String best_backend;
    size_t promoted_native_artifact_count = 0u;
    size_t missing_loader_candidate_count = 0u;
    bool has_regression_gate = false;
    bool has_site_packages_import = false;
    bool has_contract_replay = false;
    bool regression_gate_passed = false;
    size_t contract_test_count = 0u;
    bool ready_for_windows_promotion = false;
    std::vector<String> missing_components;
    std::vector<String> blockers;

    [[nodiscard]] String to_json() const;
};

class WindowsDeliveryPromotionRegistry {
public:
    WindowsDeliveryPromotionRegistry() = default;
    ~WindowsDeliveryPromotionRegistry() = default;

    WindowsDeliveryPromotionRegistry(const WindowsDeliveryPromotionRegistry&) = default;
    WindowsDeliveryPromotionRegistry& operator=(const WindowsDeliveryPromotionRegistry&) = default;
    WindowsDeliveryPromotionRegistry(WindowsDeliveryPromotionRegistry&&) noexcept = default;
    WindowsDeliveryPromotionRegistry& operator=(WindowsDeliveryPromotionRegistry&&) noexcept = default;

    [[nodiscard]] ShellStatus register_installed_package_smoke(InstalledPackageSmokeRecord record);
    [[nodiscard]] ShellStatus register_installed_package_smoke_from_json(
        StringView json_text,
        String source_path = {});

    [[nodiscard]] ShellStatus register_loader_probe(WindowsLoaderProbeRecord record);
    [[nodiscard]] ShellStatus register_loader_probe_from_json(
        StringView json_text,
        String source_path = {});

    [[nodiscard]] ShellStatus register_regression_gate(WindowsRegressionGateRecord record);
    [[nodiscard]] ShellStatus register_regression_gate_from_json(
        StringView json_text,
        String source_path = {});

    [[nodiscard]] size_t installed_smoke_count() const noexcept { return installed_smoke_.size(); }
    [[nodiscard]] size_t loader_probe_count() const noexcept { return loader_probes_.size(); }
    [[nodiscard]] size_t regression_gate_count() const noexcept { return regression_gates_.size(); }

    void clear() noexcept;

    [[nodiscard]] std::optional<InstalledPackageSmokeRecord> find_installed_package_smoke(
        StringView evidence_id) const;
    [[nodiscard]] std::optional<WindowsLoaderProbeRecord> find_loader_probe(
        StringView evidence_id) const;
    [[nodiscard]] std::optional<WindowsRegressionGateRecord> find_regression_gate(
        StringView evidence_id) const;
    [[nodiscard]] WindowsPromotionReport windows_promotion_report() const;

private:
    std::vector<InstalledPackageSmokeRecord> installed_smoke_;
    std::vector<WindowsLoaderProbeRecord> loader_probes_;
    std::vector<WindowsRegressionGateRecord> regression_gates_;
};

} // namespace hala::shell
