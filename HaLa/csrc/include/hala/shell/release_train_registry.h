/**
 * hala/shell/release_train_registry.h - Topic 20 release-train registry
 *
 * Freezes the whole-machine orchestration objects needed before HaLa can cut a
 * release candidate: direction convergence records, integration calendar
 * entries, freeze gates, switch batches, and release-train timetables.
 */
#pragma once

#include "offline_distribution_registry.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace hala::shell {

enum class ReleaseGateKind : uint8_t {
    DirectionFreeze = 0,
    AlgorithmLibraryFreeze = 1,
    InstallationFreeze = 2,
    HelpFreeze = 3,
    RegressionFreeze = 4,
};

enum class ReleaseGateState : uint8_t {
    Pending = 0,
    Passed = 1,
    Failed = 2,
};

constexpr size_t HALA_RELEASE_GATE_COUNT = 5u;

StringView release_gate_kind_canonical_name(ReleaseGateKind kind) noexcept;
std::optional<ReleaseGateKind> release_gate_kind_from_string(StringView name) noexcept;
StringView release_gate_state_canonical_name(ReleaseGateState state) noexcept;
std::optional<ReleaseGateState> release_gate_state_from_string(StringView name) noexcept;

struct DirectionConvergenceRecord {
    String direction_id;
    String workspace_entry_id;
    String freeze_tag;
    bool integrated = true;
    String summary;

    [[nodiscard]] String to_json() const;
};

struct IntegrationCalendarEntry {
    String milestone_id;
    String scheduled_date;
    String workflow_id;
    std::vector<String> direction_ids;

    [[nodiscard]] String to_json() const;
};

struct ReleaseGateRecord {
    ReleaseGateKind gate = ReleaseGateKind::DirectionFreeze;
    ReleaseGateState state = ReleaseGateState::Pending;
    String evidence_ref;
    String summary;

    [[nodiscard]] String to_json() const;
};

struct ReleaseBatch {
    String batch_id;
    String package_id;
    String release_candidate_id;
    String version_line;
    std::vector<String> direction_ids;
    std::vector<String> milestone_ids;
    std::vector<ReleaseGateRecord> gates;

    [[nodiscard]] String to_json() const;
};

struct ReleaseTrainSchedule {
    String train_id;
    String release_candidate_id;
    String dispatch_window;
    std::vector<String> batch_ids;
    std::vector<String> milestone_ids;

    [[nodiscard]] String to_json() const;
};

struct ReleaseCandidateReport {
    String release_candidate_id;
    size_t direction_count = 0u;
    size_t milestone_count = 0u;
    size_t batch_count = 0u;
    bool has_direction_convergence_list = false;
    bool has_integration_calendar = false;
    bool has_batch_switches = false;
    bool has_release_train_timetable = false;
    bool has_direction_freeze = false;
    bool has_algorithm_library_freeze = false;
    bool has_installation_freeze = false;
    bool has_help_freeze = false;
    bool has_regression_freeze = false;
    bool has_delivery_readiness = false;
    bool has_data_directory_backflow = false;
    bool has_report_backflow = false;
    bool has_diagnostic_backflow = false;
    bool has_result_backflow_set = false;
    bool ready_for_release_candidate = false;
    std::vector<String> missing_components;
    std::vector<String> missing_result_surfaces;

    [[nodiscard]] String to_json() const;
};

class ReleaseTrainRegistry {
public:
    ReleaseTrainRegistry() = default;
    ~ReleaseTrainRegistry() = default;

    ReleaseTrainRegistry(const ReleaseTrainRegistry&) = default;
    ReleaseTrainRegistry& operator=(const ReleaseTrainRegistry&) = default;
    ReleaseTrainRegistry(ReleaseTrainRegistry&&) noexcept = default;
    ReleaseTrainRegistry& operator=(ReleaseTrainRegistry&&) noexcept = default;

    [[nodiscard]] ShellStatus register_direction(DirectionConvergenceRecord record);
    [[nodiscard]] ShellStatus register_calendar_entry(IntegrationCalendarEntry entry);
    [[nodiscard]] ShellStatus register_batch(ReleaseBatch batch);
    [[nodiscard]] ShellStatus register_schedule(ReleaseTrainSchedule schedule);
    [[nodiscard]] ShellStatus register_release_train_bundle_from_json(StringView bundle_json);
    [[nodiscard]] ShellStatus register_bundle_from_json(StringView bundle_json) {
        return register_release_train_bundle_from_json(bundle_json);
    }

    [[nodiscard]] size_t direction_count() const noexcept { return directions_.size(); }
    [[nodiscard]] size_t calendar_entry_count() const noexcept { return calendar_entries_.size(); }
    [[nodiscard]] size_t batch_count() const noexcept { return batches_.size(); }
    [[nodiscard]] size_t schedule_count() const noexcept { return schedules_.size(); }

    void clear() noexcept;

    [[nodiscard]] std::optional<DirectionConvergenceRecord> find_direction(StringView direction_id) const;
    [[nodiscard]] std::optional<IntegrationCalendarEntry> find_calendar_entry(StringView milestone_id) const;
    [[nodiscard]] std::optional<ReleaseBatch> find_batch(StringView batch_id) const;
    [[nodiscard]] std::optional<ReleaseTrainSchedule> find_schedule(StringView train_id) const;
    [[nodiscard]] ReleaseCandidateReport release_candidate_report(
        StringView release_candidate_id,
        const OfflineDistributionRegistry* offline_registry = nullptr,
        const RouteRegistry* route_registry = nullptr) const;

private:
    std::vector<DirectionConvergenceRecord> directions_;
    std::vector<IntegrationCalendarEntry> calendar_entries_;
    std::vector<ReleaseBatch> batches_;
    std::vector<ReleaseTrainSchedule> schedules_;
};

} // namespace hala::shell
