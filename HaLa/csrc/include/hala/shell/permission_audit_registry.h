/**
 * hala/shell/permission_audit_registry.h - Topic 21 enterprise governance registry
 *
 * Freezes the permission, approval, sharing, and audit objects that must exist
 * before HaLa can promote one release candidate into a formal enterprise
 * collaboration/share workflow.
 */
#pragma once

#include "release_train_registry.h"

#include <optional>
#include <vector>

namespace hala::shell {

enum class ApprovalActionState : uint8_t {
    Pending = 0,
    Approved = 1,
    Rejected = 2,
};

StringView approval_action_state_canonical_name(ApprovalActionState state) noexcept;
std::optional<ApprovalActionState> approval_action_state_from_string(StringView name) noexcept;

struct LocalRoleRecord {
    String role_id;
    String display_name;
    std::vector<String> permission_scopes;
    bool can_approve = false;
    bool can_publish = false;
    String summary;

    [[nodiscard]] String to_json() const;
};

struct ProjectRoleBinding {
    String binding_id;
    String project_id;
    String member_id;
    String local_role_id;
    bool active = true;
    String summary;

    [[nodiscard]] String to_json() const;
};

struct SharingPackageRecord {
    String sharing_package_id;
    String project_id;
    String release_candidate_id;
    String offline_package_id;
    std::vector<String> required_role_ids;
    std::vector<String> artifact_refs;
    String summary;

    [[nodiscard]] String to_json() const;
};

struct CollaborationSessionRecord {
    String session_id;
    String project_id;
    String owner_binding_id;
    std::vector<String> sharing_package_ids;
    std::vector<String> participant_role_ids;
    bool active = true;
    String summary;

    [[nodiscard]] String to_json() const;
};

struct ApprovalActionRecord {
    String action_id;
    String project_id;
    String sharing_package_id;
    String requested_by_binding_id;
    String approver_role_id;
    ApprovalActionState state = ApprovalActionState::Pending;
    String evidence_ref;
    String summary;

    [[nodiscard]] String to_json() const;
};

struct AuditLedgerRecord {
    String event_id;
    String project_id;
    String session_id;
    String action_id;
    String target_ref;
    String event_kind;
    String evidence_ref;
    bool recorded = true;
    String summary;

    [[nodiscard]] String to_json() const;
};

struct EnterpriseCollaborationReport {
    String project_id;
    size_t local_role_count = 0u;
    size_t project_role_count = 0u;
    size_t sharing_package_count = 0u;
    size_t collaboration_session_count = 0u;
    size_t approval_action_count = 0u;
    size_t audit_event_count = 0u;
    bool has_local_roles = false;
    bool has_project_roles = false;
    bool has_sharing_packages = false;
    bool has_collaboration_sessions = false;
    bool has_approval_actions = false;
    bool has_audit_ledger = false;
    bool has_release_candidate_trace = false;
    bool has_delivery_alignment = false;
    bool ready_for_enterprise_collaboration = false;
    std::vector<String> missing_components;
    std::vector<String> missing_evidence_refs;

    [[nodiscard]] String to_json() const;
};

class PermissionAuditRegistry {
public:
    PermissionAuditRegistry() = default;
    ~PermissionAuditRegistry() = default;

    PermissionAuditRegistry(const PermissionAuditRegistry&) = default;
    PermissionAuditRegistry& operator=(const PermissionAuditRegistry&) = default;
    PermissionAuditRegistry(PermissionAuditRegistry&&) noexcept = default;
    PermissionAuditRegistry& operator=(PermissionAuditRegistry&&) noexcept = default;

    [[nodiscard]] ShellStatus register_local_role(LocalRoleRecord record);
    [[nodiscard]] ShellStatus register_project_role(ProjectRoleBinding binding);
    [[nodiscard]] ShellStatus register_sharing_package(SharingPackageRecord record);
    [[nodiscard]] ShellStatus register_collaboration_session(CollaborationSessionRecord record);
    [[nodiscard]] ShellStatus register_approval_action(ApprovalActionRecord record);
    [[nodiscard]] ShellStatus register_audit_event(AuditLedgerRecord record);
    [[nodiscard]] ShellStatus register_permission_audit_bundle_from_json(StringView bundle_json);
    [[nodiscard]] ShellStatus register_bundle_from_json(StringView bundle_json);

    [[nodiscard]] size_t local_role_count() const noexcept { return local_roles_.size(); }
    [[nodiscard]] size_t project_role_count() const noexcept { return project_roles_.size(); }
    [[nodiscard]] size_t sharing_package_count() const noexcept { return sharing_packages_.size(); }
    [[nodiscard]] size_t collaboration_session_count() const noexcept {
        return collaboration_sessions_.size();
    }
    [[nodiscard]] size_t approval_action_count() const noexcept { return approval_actions_.size(); }
    [[nodiscard]] size_t audit_event_count() const noexcept { return audit_events_.size(); }

    void clear() noexcept;

    [[nodiscard]] std::optional<LocalRoleRecord> find_local_role(StringView role_id) const;
    [[nodiscard]] std::optional<ProjectRoleBinding> find_project_role(StringView binding_id) const;
    [[nodiscard]] std::optional<SharingPackageRecord> find_sharing_package(
        StringView sharing_package_id) const;
    [[nodiscard]] std::optional<CollaborationSessionRecord> find_collaboration_session(
        StringView session_id) const;
    [[nodiscard]] std::optional<ApprovalActionRecord> find_approval_action(
        StringView action_id) const;
    [[nodiscard]] std::optional<AuditLedgerRecord> find_audit_event(StringView event_id) const;
    [[nodiscard]] EnterpriseCollaborationReport enterprise_collaboration_report(
        StringView project_id,
        const ReleaseTrainRegistry* release_registry = nullptr,
        const OfflineDistributionRegistry* offline_registry = nullptr,
        const RouteRegistry* route_registry = nullptr) const;

private:
    std::vector<LocalRoleRecord> local_roles_;
    std::vector<ProjectRoleBinding> project_roles_;
    std::vector<SharingPackageRecord> sharing_packages_;
    std::vector<CollaborationSessionRecord> collaboration_sessions_;
    std::vector<ApprovalActionRecord> approval_actions_;
    std::vector<AuditLedgerRecord> audit_events_;
};

} // namespace hala::shell
