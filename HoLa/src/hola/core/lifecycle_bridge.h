#pragma once

#include "hola/core/lifecycle_kernel.h"
#include "hola/core/status.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hola::core {

struct LifecycleWorkspaceEntryDescriptor {
    StableId entry_id;
    std::string binding_key;
    std::string module = "core";
    std::string surface = "hola.app";
    std::string kind = "document";
    std::string display_name;
    std::string primary_path;
    std::string recovery_path;
    bool modified = false;
    bool restore_on_launch = true;
    u32 last_recovered = 0;
    std::string metadata_json;
};

struct LifecycleComponentDescriptor {
    std::string key;
    std::string module = "core";
    std::string component;
    bool required = true;
    std::string service_name;
    SemanticVersion service_version{1, 0, 0};
    std::string service_contract;
    std::string service_endpoint;
    std::vector<std::string> service_capabilities;
};

class LifecycleStageScope {
public:
    LifecycleStageScope() = default;
    LifecycleStageScope(LifecycleKernel* lifecycle,
                        BootStage stage,
                        std::string_view detail = {});
    LifecycleStageScope(const LifecycleStageScope&) = delete;
    LifecycleStageScope& operator=(const LifecycleStageScope&) = delete;
    LifecycleStageScope(LifecycleStageScope&& other) noexcept;
    LifecycleStageScope& operator=(LifecycleStageScope&& other) noexcept;
    ~LifecycleStageScope();

    void begin(LifecycleKernel* lifecycle, BootStage stage, std::string_view detail = {});
    Result<void> finish(bool success, std::string_view detail = {});
    void dismiss();

    bool active() const { return lifecycle_ != nullptr && active_ && !finished_; }

private:
    void reset() noexcept;
    void release_unfinished();

    LifecycleKernel* lifecycle_ = nullptr;
    BootStage stage_ = BootStage::Idle;
    bool active_ = false;
    bool finished_ = false;
    std::string initial_detail_;
};

class LifecycleBridge {
public:
    explicit LifecycleBridge(LifecycleKernel* lifecycle = nullptr) : lifecycle_(lifecycle) {}

    void attach(LifecycleKernel* lifecycle) { lifecycle_ = lifecycle; }
    LifecycleKernel* lifecycle() const { return lifecycle_; }
    bool available() const { return lifecycle_ != nullptr; }

    Result<void> sync_workspace_entry(const LifecycleWorkspaceEntryDescriptor& descriptor) const;
    Result<void> remove_workspace_entry(std::string_view binding_key) const;
    Result<void> advertise_service(const ServiceRegistration& registration) const;
    Result<void> withdraw_service(std::string_view name,
                                  const SemanticVersion& version) const;
    Result<void> set_service_availability(std::string_view name,
                                          const SemanticVersion& version,
                                          bool available) const;
    Result<std::optional<ServiceRegistration>> resolve_service(
        std::string_view name,
        std::optional<SemanticVersion> minimum_version = std::nullopt) const;
    Result<std::vector<ServiceRegistration>> discover_services_by_contract(
        std::string_view contract,
        std::optional<SemanticVersion> minimum_version = std::nullopt) const;
    Result<std::vector<ServiceRegistration>> discover_services_by_capability(
        std::string_view capability) const;
    Result<void> set_component_state(
        const LifecycleComponentDescriptor& descriptor,
        ModuleAssemblyState state,
        std::string_view detail = {},
        std::optional<ServiceState> service_state = std::nullopt) const;
    Result<void> set_session_fact(std::string_view key, std::string_view value) const;
    Result<void> clear_session_fact(std::string_view key) const;

private:
    LifecycleKernel* require_lifecycle() const;

    LifecycleKernel* lifecycle_ = nullptr;
};

std::string default_workspace_display_name(const LifecycleWorkspaceEntryDescriptor& descriptor);
ServiceState service_state_from_module_state(ModuleAssemblyState state);

} // namespace hola::core
