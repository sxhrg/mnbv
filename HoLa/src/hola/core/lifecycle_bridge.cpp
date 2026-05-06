#include "hola/core/lifecycle_bridge.h"

#include "hola/core/path_utils.h"

#include <utility>

namespace hola::core {

namespace {

constexpr std::string_view kDomain = "core.lifecycle_bridge";

bool service_discovery_available(ServiceState state) {
    return state == ServiceState::Running || state == ServiceState::Degraded;
}

} // namespace

LifecycleStageScope::LifecycleStageScope(LifecycleKernel* lifecycle,
                                         BootStage stage,
                                         std::string_view detail) {
    begin(lifecycle, stage, detail);
}

LifecycleStageScope::LifecycleStageScope(LifecycleStageScope&& other) noexcept
    : lifecycle_(other.lifecycle_)
    , stage_(other.stage_)
    , active_(other.active_)
    , finished_(other.finished_)
    , initial_detail_(std::move(other.initial_detail_)) {
    other.reset();
}

LifecycleStageScope& LifecycleStageScope::operator=(LifecycleStageScope&& other) noexcept {
    if (this == &other) {
        return *this;
    }

    release_unfinished();
    lifecycle_ = other.lifecycle_;
    stage_ = other.stage_;
    active_ = other.active_;
    finished_ = other.finished_;
    initial_detail_ = std::move(other.initial_detail_);
    other.reset();
    return *this;
}

LifecycleStageScope::~LifecycleStageScope() {
    release_unfinished();
}

void LifecycleStageScope::begin(LifecycleKernel* lifecycle,
                                BootStage stage,
                                std::string_view detail) {
    release_unfinished();
    lifecycle_ = lifecycle;
    stage_ = stage;
    active_ = lifecycle_ != nullptr;
    finished_ = false;
    initial_detail_ = std::string(detail);
    if (lifecycle_ != nullptr) {
        lifecycle_->begin_boot_stage(stage, detail);
    }
}

Result<void> LifecycleStageScope::finish(bool success, std::string_view detail) {
    if (!active()) {
        return Status::failed_precondition("boot stage is not active", std::string(kDomain));
    }

    lifecycle_->end_boot_stage(success, detail);
    finished_ = true;
    active_ = false;
    lifecycle_ = nullptr;
    return {};
}

void LifecycleStageScope::dismiss() {
    reset();
}

void LifecycleStageScope::reset() noexcept {
    lifecycle_ = nullptr;
    stage_ = BootStage::Idle;
    active_ = false;
    finished_ = false;
    initial_detail_.clear();
}

void LifecycleStageScope::release_unfinished() {
    if (active()) {
        lifecycle_->end_boot_stage(false,
                                   initial_detail_.empty() ? "abandoned" : initial_detail_);
    }
    reset();
}

LifecycleKernel* LifecycleBridge::require_lifecycle() const {
    return lifecycle_;
}

Result<void> LifecycleBridge::sync_workspace_entry(
    const LifecycleWorkspaceEntryDescriptor& descriptor) const {
    auto* lifecycle = require_lifecycle();
    if (lifecycle == nullptr) {
        return Status::failed_precondition("lifecycle kernel is unavailable", std::string(kDomain));
    }

    SessionWorkspaceEntry entry;
    entry.entry_id = descriptor.entry_id;
    entry.binding_key = descriptor.binding_key;
    entry.module = descriptor.module;
    entry.surface = descriptor.surface;
    entry.kind = descriptor.kind;
    entry.display_name = descriptor.display_name.empty()
        ? default_workspace_display_name(descriptor)
        : descriptor.display_name;
    entry.primary_path = descriptor.primary_path;
    entry.recovery_path = descriptor.recovery_path;
    entry.modified = descriptor.modified;
    entry.restore_on_launch = descriptor.restore_on_launch;
    entry.last_recovered = descriptor.last_recovered;
    entry.metadata_json = descriptor.metadata_json;
    return lifecycle->upsert_workspace_entry(std::move(entry));
}

Result<void> LifecycleBridge::remove_workspace_entry(std::string_view binding_key) const {
    auto* lifecycle = require_lifecycle();
    if (lifecycle == nullptr) {
        return Status::failed_precondition("lifecycle kernel is unavailable", std::string(kDomain));
    }
    if (binding_key.empty()) {
        return Status::invalid_argument("workspace binding key is empty", std::string(kDomain));
    }
    return lifecycle->remove_workspace_entry(binding_key);
}

Result<void> LifecycleBridge::advertise_service(const ServiceRegistration& registration) const {
    auto* lifecycle = require_lifecycle();
    if (lifecycle == nullptr) {
        return Status::failed_precondition("lifecycle kernel is unavailable", std::string(kDomain));
    }
    return lifecycle->advertise_service(registration);
}

Result<void> LifecycleBridge::withdraw_service(std::string_view name,
                                               const SemanticVersion& version) const {
    auto* lifecycle = require_lifecycle();
    if (lifecycle == nullptr) {
        return Status::failed_precondition("lifecycle kernel is unavailable", std::string(kDomain));
    }
    if (name.empty()) {
        return Status::invalid_argument("service name is empty", std::string(kDomain));
    }
    return lifecycle->withdraw_service(name, version);
}

Result<void> LifecycleBridge::set_service_availability(std::string_view name,
                                                       const SemanticVersion& version,
                                                       bool available) const {
    auto* lifecycle = require_lifecycle();
    if (lifecycle == nullptr) {
        return Status::failed_precondition("lifecycle kernel is unavailable", std::string(kDomain));
    }
    if (name.empty()) {
        return Status::invalid_argument("service name is empty", std::string(kDomain));
    }
    return lifecycle->set_service_availability(name, version, available);
}

Result<std::optional<ServiceRegistration>> LifecycleBridge::resolve_service(
    std::string_view name,
    std::optional<SemanticVersion> minimum_version) const {
    auto* lifecycle = require_lifecycle();
    if (lifecycle == nullptr) {
        return Status::failed_precondition("lifecycle kernel is unavailable", std::string(kDomain));
    }
    if (name.empty()) {
        return Status::invalid_argument("service name is empty", std::string(kDomain));
    }
    return lifecycle->resolve_service(name, minimum_version);
}

Result<std::vector<ServiceRegistration>> LifecycleBridge::discover_services_by_contract(
    std::string_view contract,
    std::optional<SemanticVersion> minimum_version) const {
    auto* lifecycle = require_lifecycle();
    if (lifecycle == nullptr) {
        return Status::failed_precondition("lifecycle kernel is unavailable", std::string(kDomain));
    }
    if (contract.empty()) {
        return Status::invalid_argument("service contract is empty", std::string(kDomain));
    }
    return lifecycle->discover_services_by_contract(contract, minimum_version);
}

Result<std::vector<ServiceRegistration>> LifecycleBridge::discover_services_by_capability(
    std::string_view capability) const {
    auto* lifecycle = require_lifecycle();
    if (lifecycle == nullptr) {
        return Status::failed_precondition("lifecycle kernel is unavailable", std::string(kDomain));
    }
    if (capability.empty()) {
        return Status::invalid_argument("service capability is empty", std::string(kDomain));
    }
    return lifecycle->discover_services_by_capability(capability);
}

Result<void> LifecycleBridge::set_component_state(
    const LifecycleComponentDescriptor& descriptor,
    ModuleAssemblyState state,
    std::string_view detail,
    std::optional<ServiceState> service_state) const {
    auto* lifecycle = require_lifecycle();
    if (lifecycle == nullptr) {
        return Status::failed_precondition("lifecycle kernel is unavailable", std::string(kDomain));
    }
    if (descriptor.key.empty()) {
        return Status::invalid_argument("component key is empty", std::string(kDomain));
    }

    ModuleAssemblyRecord record;
    record.key = descriptor.key;
    record.module = descriptor.module.empty() ? "core" : descriptor.module;
    record.component = descriptor.component.empty() ? descriptor.key : descriptor.component;
    record.state = state;
    record.required = descriptor.required;
    record.detail = std::string(detail);
    HOLA_TRY(lifecycle->upsert_module_record(std::move(record)));

    if (!descriptor.service_name.empty()) {
        const ServiceState resolved = service_state.value_or(service_state_from_module_state(state));
        if (lifecycle->services().has_service(descriptor.service_name)) {
            HOLA_TRY(lifecycle->note_service_state(descriptor.service_name, resolved, detail));
        }

        if (!descriptor.service_contract.empty() && !descriptor.service_endpoint.empty()) {
            ServiceRegistration registration;
            registration.name = descriptor.service_name;
            registration.version = descriptor.service_version;
            registration.contract = descriptor.service_contract;
            registration.endpoint = descriptor.service_endpoint;
            registration.capabilities = descriptor.service_capabilities;
            registration.available = service_discovery_available(resolved);

            const auto advertise_result = lifecycle->advertise_service(registration);
            if (!advertise_result.ok()) {
                if (advertise_result.error().code() != StatusCode::AlreadyExists) {
                    return advertise_result.error();
                }
                HOLA_TRY(lifecycle->set_service_availability(
                    descriptor.service_name,
                    descriptor.service_version,
                    registration.available));
            }
        }
    }
    return {};
}

Result<void> LifecycleBridge::set_session_fact(std::string_view key,
                                               std::string_view value) const {
    auto* lifecycle = require_lifecycle();
    if (lifecycle == nullptr) {
        return Status::failed_precondition("lifecycle kernel is unavailable", std::string(kDomain));
    }
    if (key.empty()) {
        return Status::invalid_argument("session fact key is empty", std::string(kDomain));
    }
    lifecycle->set_session_fact(key, value);
    return {};
}

Result<void> LifecycleBridge::clear_session_fact(std::string_view key) const {
    auto* lifecycle = require_lifecycle();
    if (lifecycle == nullptr) {
        return Status::failed_precondition("lifecycle kernel is unavailable", std::string(kDomain));
    }
    if (key.empty()) {
        return Status::invalid_argument("session fact key is empty", std::string(kDomain));
    }
    lifecycle->clear_session_fact(key);
    return {};
}

std::string default_workspace_display_name(const LifecycleWorkspaceEntryDescriptor& descriptor) {
    if (!descriptor.display_name.empty()) {
        return descriptor.display_name;
    }
    if (!descriptor.primary_path.empty()) {
        const auto stem = path::stem(descriptor.primary_path);
        if (!stem.empty()) {
            return std::string(stem);
        }
    }
    if (!descriptor.recovery_path.empty()) {
        const auto stem = path::stem(descriptor.recovery_path);
        if (!stem.empty()) {
            return std::string(stem);
        }
    }
    if (!descriptor.binding_key.empty()) {
        return descriptor.binding_key;
    }
    if (!descriptor.kind.empty()) {
        return descriptor.kind;
    }
    return "workspace";
}

ServiceState service_state_from_module_state(ModuleAssemblyState state) {
    switch (state) {
        case ModuleAssemblyState::Planned:
            return ServiceState::Planned;
        case ModuleAssemblyState::Starting:
            return ServiceState::Starting;
        case ModuleAssemblyState::Ready:
            return ServiceState::Running;
        case ModuleAssemblyState::Degraded:
            return ServiceState::Degraded;
        case ModuleAssemblyState::Failed:
            return ServiceState::Failed;
        case ModuleAssemblyState::Stopped:
            return ServiceState::Stopped;
        case ModuleAssemblyState::Disabled:
            return ServiceState::Disabled;
        default:
            return ServiceState::Planned;
    }
}

} // namespace hola::core
