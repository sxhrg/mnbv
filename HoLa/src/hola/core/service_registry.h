// hola/core/service_registry.h - shared service registration and discovery contract
#pragma once

#include "hola/core/semantic_version.h"
#include "hola/core/status.h"

#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hola {

struct ServiceRegistration {
    std::string name;
    SemanticVersion version;
    std::string contract;
    std::string endpoint;
    std::vector<std::string> capabilities;
    bool available = true;
};

class ServiceRegistry {
public:
    Status register_service(ServiceRegistration registration);
    Status unregister_service(std::string_view name, const SemanticVersion& version);
    Status set_availability(std::string_view name,
                            const SemanticVersion& version,
                            bool available);
    Result<std::string> save_snapshot() const;
    Result<void> load_snapshot(std::string_view json);

    std::optional<ServiceRegistration> find_exact(std::string_view name,
                                                  const SemanticVersion& version) const;
    std::optional<ServiceRegistration> resolve(
        std::string_view name,
        std::optional<SemanticVersion> minimum_version = std::nullopt) const;
    std::vector<ServiceRegistration> find_by_contract(
        std::string_view contract,
        std::optional<SemanticVersion> minimum_version = std::nullopt) const;
    std::vector<ServiceRegistration> find_by_capability(std::string_view capability) const;
    std::vector<ServiceRegistration> enumerate() const;

    size_t size() const;
    void clear();

private:
    ServiceRegistration* find_unlocked(std::string_view name, const SemanticVersion& version);
    const ServiceRegistration* find_unlocked(std::string_view name,
                                             const SemanticVersion& version) const;

    static Status validate_registration(ServiceRegistration& registration);
    static bool contains_capability(const ServiceRegistration& registration,
                                    std::string_view capability);
    static void sort_registrations(std::vector<ServiceRegistration>& registrations);

    mutable std::mutex mutex_;
    std::vector<ServiceRegistration> registrations_;
};

} // namespace hola
