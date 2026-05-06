#pragma once

#include "hola/core/lifecycle_kernel.h"
#include "hola/render/device_backend_document.h"

#include <memory>
#include <shared_mutex>
#include <unordered_map>
#include <vector>

namespace hola::render {

class DeviceBackendCatalog {
public:
    DeviceBackendCatalog() = default;

    Result<std::shared_ptr<DeviceBackendDocument>> create_document(
        std::string_view name,
        Config* project_config = nullptr);
    Result<std::shared_ptr<DeviceBackendDocument>> load_document(
        std::string_view path,
        Config* project_config = nullptr);
    Result<std::shared_ptr<DeviceBackendDocument>> restore_from_workspace_entry(
        const core::SessionWorkspaceEntry& entry,
        bool prefer_recovery = true,
        Config* project_config = nullptr);

    std::shared_ptr<DeviceBackendDocument> find(DeviceBackendDocumentId id) const;
    Result<void> remove(DeviceBackendDocumentId id);
    std::vector<std::shared_ptr<DeviceBackendDocument>> all_documents() const;

private:
    Result<std::shared_ptr<DeviceBackendDocument>> adopt_document_locked(
        std::shared_ptr<DeviceBackendDocument> document);
    void reconcile_identities_locked();

    mutable std::shared_mutex mutex_;
    std::unordered_map<DeviceBackendDocumentId,
                       std::shared_ptr<DeviceBackendDocument>,
                       TypedIdHash<DeviceBackendDocumentIdTag>> documents_;
};

void register_device_backend_types();

} // namespace hola::render
