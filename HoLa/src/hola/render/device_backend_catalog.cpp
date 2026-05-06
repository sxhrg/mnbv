#include "hola/render/device_backend_catalog.h"

#include "hola/core/object_registry.h"
#include "hola/core/type_meta.h"
#include "hola/node/object_model.h"
#include "hola/render/device_backend_capability.h"
#include "hola/render/device_backend_production.h"
#include "hola/render/device_backend_session.h"
#include "hola/render/device_backend_workspace.h"

#include <mutex>

namespace hola::render {

namespace {

constexpr std::string_view kDomain = "render.device_backend.catalog";

template <typename T>
void register_named_type(std::string_view name) {
    auto status = TypeRegistry::instance().register_type(
        make_type_meta<T>(std::string(name)));
    if (!status.ok() && status.code() != StatusCode::AlreadyExists) {
        // Best-effort metadata registration.
    }
}

} // namespace

Result<std::shared_ptr<DeviceBackendDocument>> DeviceBackendCatalog::create_document(
    std::string_view name,
    Config* project_config) {
    register_device_backend_types();

    auto document = DeviceBackendDocument::create(name, project_config);
    if (!document.ok()) {
        return document.error();
    }

    std::unique_lock<std::shared_mutex> lock(mutex_);
    return adopt_document_locked(document.value());
}

Result<std::shared_ptr<DeviceBackendDocument>> DeviceBackendCatalog::load_document(
    std::string_view path,
    Config* project_config) {
    register_device_backend_types();

    auto document = DeviceBackendWorkspaceBridge::load_document(path, project_config);
    if (!document.ok()) {
        return document.error();
    }

    std::unique_lock<std::shared_mutex> lock(mutex_);
    return adopt_document_locked(document.value());
}

Result<std::shared_ptr<DeviceBackendDocument>> DeviceBackendCatalog::restore_from_workspace_entry(
    const core::SessionWorkspaceEntry& entry,
    bool prefer_recovery,
    Config* project_config) {
    register_device_backend_types();

    auto document = DeviceBackendProductionCoordinator::restore_from_workspace_entry(
        entry,
        prefer_recovery,
        project_config);
    if (!document.ok()) {
        return document.error();
    }

    std::unique_lock<std::shared_mutex> lock(mutex_);
    return adopt_document_locked(document.value());
}

std::shared_ptr<DeviceBackendDocument> DeviceBackendCatalog::find(DeviceBackendDocumentId id) const {
    auto* self = const_cast<DeviceBackendCatalog*>(this);
    std::unique_lock<std::shared_mutex> lock(mutex_);
    self->reconcile_identities_locked();
    const auto it = documents_.find(id);
    return it != documents_.end() ? it->second : nullptr;
}

Result<void> DeviceBackendCatalog::remove(DeviceBackendDocumentId id) {
    std::unique_lock<std::shared_mutex> lock(mutex_);
    reconcile_identities_locked();
    const auto it = documents_.find(id);
    if (it == documents_.end()) {
        return Status::not_found("Device backend document not found", std::string(kDomain));
    }

    ObjectRegistry::instance().unregister(it->second->id().raw());
    documents_.erase(it);
    return {};
}

std::vector<std::shared_ptr<DeviceBackendDocument>> DeviceBackendCatalog::all_documents() const {
    auto* self = const_cast<DeviceBackendCatalog*>(this);
    std::unique_lock<std::shared_mutex> lock(mutex_);
    self->reconcile_identities_locked();
    std::vector<std::shared_ptr<DeviceBackendDocument>> result;
    result.reserve(documents_.size());
    for (const auto& [id, document] : documents_) {
        (void)id;
        result.push_back(document);
    }
    return result;
}

Result<std::shared_ptr<DeviceBackendDocument>> DeviceBackendCatalog::adopt_document_locked(
    std::shared_ptr<DeviceBackendDocument> document) {
    if (!document) {
        return Status::failed_precondition(
            "Device backend document is unavailable",
            std::string(kDomain));
    }

    reconcile_identities_locked();
    for (auto it = documents_.begin(); it != documents_.end();) {
        if (!it->second || it->second == document) {
            it = documents_.erase(it);
            continue;
        }
        ++it;
    }

    documents_[document->id()] = document;
    return document;
}

void DeviceBackendCatalog::reconcile_identities_locked() {
    std::vector<std::pair<DeviceBackendDocumentId, std::shared_ptr<DeviceBackendDocument>>> migrated;
    migrated.reserve(documents_.size());

    for (auto it = documents_.begin(); it != documents_.end();) {
        if (!it->second) {
            it = documents_.erase(it);
            continue;
        }

        const auto current_id = it->second->id();
        if (current_id == it->first) {
            ++it;
            continue;
        }

        migrated.emplace_back(current_id, it->second);
        it = documents_.erase(it);
    }

    for (auto& [id, document] : migrated) {
        documents_[id] = std::move(document);
    }
}

void register_device_backend_types() {
    static std::once_flag once;
    std::call_once(once, []() {
        node::register_object_model_types();
        register_named_type<DeviceBackendMode>("hola.render.DeviceBackendMode");
        register_named_type<DeviceBackendHealth>("hola.render.DeviceBackendHealth");
        register_named_type<DeviceBackendIssueSeverity>("hola.render.DeviceBackendIssueSeverity");
        register_named_type<DeviceBackendRecoveryAction>("hola.render.DeviceBackendRecoveryAction");
        register_named_type<DeviceBackendBatchState>("hola.render.DeviceBackendBatchState");
        register_named_type<DeviceBackendCapabilities>("hola.render.DeviceBackendCapabilities");
        register_named_type<DeviceBackendIntent>("hola.render.DeviceBackendIntent");
        register_named_type<DeviceBackendProfile>("hola.render.DeviceBackendProfile");
        register_named_type<DeviceBackendDraft>("hola.render.DeviceBackendDraft");
        register_named_type<DeviceBackendSelection>("hola.render.DeviceBackendSelection");
        register_named_type<DeviceBackendProbe>("hola.render.DeviceBackendProbe");
        register_named_type<DeviceBackendIssue>("hola.render.DeviceBackendIssue");
        register_named_type<DeviceBackendDiagnostics>("hola.render.DeviceBackendDiagnostics");
        register_named_type<DeviceBackendRecoveryPlan>("hola.render.DeviceBackendRecoveryPlan");
        register_named_type<DeviceBackendBatchRequest>("hola.render.DeviceBackendBatchRequest");
        register_named_type<DeviceBackendBatchRecord>("hola.render.DeviceBackendBatchRecord");
        register_named_type<DeviceBackendWorkspaceSnapshot>(
            "hola.render.DeviceBackendWorkspaceSnapshot");
        register_named_type<DeviceBackendWorkspace>("hola.render.DeviceBackendWorkspace");
        register_named_type<DeviceBackendVersionState>("hola.render.DeviceBackendVersionState");
        register_named_type<DeviceBackendAuditAction>("hola.render.DeviceBackendAuditAction");
        register_named_type<DeviceBackendRecoveryReason>("hola.render.DeviceBackendRecoveryReason");
        register_named_type<DeviceBackendTaskKind>("hola.render.DeviceBackendTaskKind");
        register_named_type<DeviceBackendTaskState>("hola.render.DeviceBackendTaskState");
        register_named_type<DeviceBackendGovernanceHealth>(
            "hola.render.DeviceBackendGovernanceHealth");
        register_named_type<DeviceBackendBridgeRecord>("hola.render.DeviceBackendBridgeRecord");
        register_named_type<DeviceBackendLifecycleBinding>(
            "hola.render.DeviceBackendLifecycleBinding");
        register_named_type<DeviceBackendVersionRecord>("hola.render.DeviceBackendVersionRecord");
        register_named_type<DeviceBackendAuditEntry>("hola.render.DeviceBackendAuditEntry");
        register_named_type<DeviceBackendRecoverySnapshot>(
            "hola.render.DeviceBackendRecoverySnapshot");
        register_named_type<DeviceBackendBackgroundTask>(
            "hola.render.DeviceBackendBackgroundTask");
        register_named_type<DeviceBackendBridgeBindingView>(
            "hola.render.DeviceBackendBridgeBindingView");
        register_named_type<DeviceBackendGovernanceRules>(
            "hola.render.DeviceBackendGovernanceRules");
        register_named_type<DeviceBackendGovernanceReport>(
            "hola.render.DeviceBackendGovernanceReport");
        register_named_type<DeviceBackendDocumentSnapshot>(
            "hola.render.DeviceBackendDocumentSnapshot");
        register_named_type<DeviceBackendDocument>("hola.render.DeviceBackendDocument");
        register_named_type<DeviceBackendWorkspaceBindingOptions>(
            "hola.render.DeviceBackendWorkspaceBindingOptions");
        register_named_type<DeviceBackendWorkspaceDescriptor>(
            "hola.render.DeviceBackendWorkspaceDescriptor");
        register_named_type<DeviceBackendWorkspaceBridge>("hola.render.DeviceBackendWorkspaceBridge");
        register_named_type<DeviceBackendWorkspaceGovernanceState>(
            "hola.render.DeviceBackendWorkspaceGovernanceState");
        register_named_type<DeviceBackendWorkspaceEntry>("hola.render.DeviceBackendWorkspaceEntry");
        register_named_type<DeviceBackendWorkspaceEntryView>(
            "hola.render.DeviceBackendWorkspaceEntryView");
        register_named_type<DeviceBackendSessionBridge>("hola.render.DeviceBackendSessionBridge");
        register_named_type<DeviceBackendProfileState>(
            "hola.render.DeviceBackendProfileState");
        register_named_type<DeviceBackendProductionSyncOptions>(
            "hola.render.DeviceBackendProductionSyncOptions");
        register_named_type<DeviceBackendProductionSnapshot>(
            "hola.render.DeviceBackendProductionSnapshot");
        register_named_type<DeviceBackendProductionCoordinator>(
            "hola.render.DeviceBackendProductionCoordinator");
        register_named_type<DeviceBackendCapabilityConfig>(
            "hola.render.DeviceBackendCapabilityConfig");
        register_named_type<Scene3DDeviceBackendBinding>(
            "hola.render.Scene3DDeviceBackendBinding");
        register_named_type<DeviceBackendScene3DBindingRequest>(
            "hola.render.DeviceBackendScene3DBindingRequest");
        register_named_type<DeviceBackendCapabilitySnapshot>(
            "hola.render.DeviceBackendCapabilitySnapshot");
        register_named_type<DeviceBackendProductionRuntime>(
            "hola.render.DeviceBackendProductionRuntime");
        register_named_type<DeviceBackendCatalog>("hola.render.DeviceBackendCatalog");
    });
}

} // namespace hola::render
