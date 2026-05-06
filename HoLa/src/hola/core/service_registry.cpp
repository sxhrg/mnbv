// hola/core/service_registry.cpp
#include "hola/core/service_registry.h"

#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"

#include <algorithm>
#include <unordered_set>

namespace hola {

namespace {

constexpr std::string_view kServiceRegistryDomain = "service_registry";
constexpr i64 kCurrentServiceRegistrySchemaVersion = 1;

bool is_empty_version(const SemanticVersion& version) {
    return version.major == 0 && version.minor == 0 && version.patch == 0;
}

bool registration_order(const ServiceRegistration& lhs, const ServiceRegistration& rhs) {
    if (lhs.name != rhs.name) {
        return lhs.name < rhs.name;
    }
    if (lhs.version != rhs.version) {
        return lhs.version > rhs.version;
    }
    return lhs.endpoint < rhs.endpoint;
}

std::string registration_key(const ServiceRegistration& registration) {
    return registration.name + "@" + registration.version.to_string();
}

void write_registration(JsonWriter& writer, const ServiceRegistration& registration) {
    writer.begin_object();
    writer.write("name", std::string_view(registration.name));
    writer.write("version", registration.version.to_string());
    writer.write("contract", std::string_view(registration.contract));
    writer.write("endpoint", std::string_view(registration.endpoint));
    writer.write("available", registration.available);
    writer.key("capabilities");
    writer.begin_array();
    for (const auto& capability : registration.capabilities) {
        writer.value_string(capability);
    }
    writer.end_array();
    writer.end_object();
}

Result<void> skip_json_value(JsonReader& reader, JsonReader::Token token) {
    if (token == JsonReader::Token::ObjectBegin || token == JsonReader::Token::ArrayBegin) {
        return reader.skip_value();
    }
    return {};
}

Status validate_snapshot_registration(ServiceRegistration& registration) {
    if (registration.name.empty()) {
        return Status::invalid_argument("service name must not be empty",
                                        std::string(kServiceRegistryDomain));
    }
    if (registration.contract.empty()) {
        return Status::invalid_argument("service contract must not be empty",
                                        std::string(kServiceRegistryDomain));
    }
    if (registration.endpoint.empty()) {
        return Status::invalid_argument("service endpoint must not be empty",
                                        std::string(kServiceRegistryDomain));
    }
    if (is_empty_version(registration.version)) {
        return Status::invalid_argument("service version must not be 0.0.0",
                                        std::string(kServiceRegistryDomain));
    }

    std::sort(registration.capabilities.begin(), registration.capabilities.end());
    const auto empty_capability = std::find(registration.capabilities.begin(),
                                            registration.capabilities.end(),
                                            std::string{});
    if (empty_capability != registration.capabilities.end()) {
        return Status::invalid_argument("service capability must not be empty",
                                        std::string(kServiceRegistryDomain));
    }

    const auto duplicate = std::adjacent_find(registration.capabilities.begin(),
                                              registration.capabilities.end());
    if (duplicate != registration.capabilities.end()) {
        return Status::invalid_argument("service capabilities must be unique",
                                        std::string(kServiceRegistryDomain));
    }
    return {};
}

Result<ServiceRegistration> parse_registration(JsonReader& reader) {
    ServiceRegistration registration;
    bool saw_name = false;
    bool saw_version = false;

    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            if (!saw_name || registration.name.empty()) {
                return Status::parse_error("service registration missing name",
                                           std::string(kServiceRegistryDomain));
            }
            if (!saw_version) {
                return Status::parse_error("service registration missing version",
                                           std::string(kServiceRegistryDomain));
            }
            HOLA_TRY(validate_snapshot_registration(registration));
            return registration;
        }
        if (token == JsonReader::Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kServiceRegistryDomain));
        }
        if (token != JsonReader::Token::Key) {
            return Status::parse_error("service registration expected key",
                                       std::string(kServiceRegistryDomain));
        }

        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (value_token == JsonReader::Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kServiceRegistryDomain));
        }

        if (key == "name" && value_token == JsonReader::Token::String) {
            registration.name = std::string(reader.string_value());
            saw_name = true;
        } else if (key == "version" && value_token == JsonReader::Token::String) {
            auto version = SemanticVersion::parse(reader.string_value(),
                                                  std::string(kServiceRegistryDomain));
            if (!version.ok()) {
                return version.error().with_context("service registration version");
            }
            registration.version = version.value();
            saw_version = true;
        } else if (key == "contract" && value_token == JsonReader::Token::String) {
            registration.contract = std::string(reader.string_value());
        } else if (key == "endpoint" && value_token == JsonReader::Token::String) {
            registration.endpoint = std::string(reader.string_value());
        } else if (key == "available" && value_token == JsonReader::Token::Bool) {
            registration.available = reader.bool_value();
        } else if (key == "capabilities" && value_token == JsonReader::Token::ArrayBegin) {
            registration.capabilities.clear();
            while (true) {
                const auto item_token = reader.next();
                if (item_token == JsonReader::Token::ArrayEnd) {
                    break;
                }
                if (item_token == JsonReader::Token::String) {
                    registration.capabilities.emplace_back(reader.string_value());
                } else {
                    HOLA_TRY(skip_json_value(reader, item_token));
                }
            }
        } else {
            HOLA_TRY(skip_json_value(reader, value_token));
        }
    }
}

} // namespace

Status ServiceRegistry::register_service(ServiceRegistration registration) {
    HOLA_TRY(validate_registration(registration));

    std::lock_guard<std::mutex> lock(mutex_);
    if (find_unlocked(registration.name, registration.version) != nullptr) {
        return Status::already_exists(
            "service already registered: " + registration.name + "@" +
                registration.version.to_string(),
            std::string(kServiceRegistryDomain));
    }

    registrations_.push_back(std::move(registration));
    sort_registrations(registrations_);
    return {};
}

Status ServiceRegistry::unregister_service(std::string_view name, const SemanticVersion& version) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto before = registrations_.size();
    registrations_.erase(
        std::remove_if(registrations_.begin(),
                       registrations_.end(),
                       [&](const ServiceRegistration& registration) {
                           return registration.name == name && registration.version == version;
                       }),
        registrations_.end());
    if (registrations_.size() == before) {
        return Status::not_found(
            "service not registered: " + std::string(name) + "@" + version.to_string(),
            std::string(kServiceRegistryDomain));
    }
    return {};
}

Status ServiceRegistry::set_availability(std::string_view name,
                                         const SemanticVersion& version,
                                         bool available) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto* registration = find_unlocked(name, version);
    if (registration == nullptr) {
        return Status::not_found(
            "service not registered: " + std::string(name) + "@" + version.to_string(),
            std::string(kServiceRegistryDomain));
    }

    registration->available = available;
    return {};
}

Result<std::string> ServiceRegistry::save_snapshot() const {
    JsonWriter writer;
    writer.begin_object();
    writer.write("schema_version", kCurrentServiceRegistrySchemaVersion);
    writer.key("registrations");
    writer.begin_array();

    {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<ServiceRegistration> registrations = registrations_;
        sort_registrations(registrations);
        for (const auto& registration : registrations) {
            write_registration(writer, registration);
        }
    }

    writer.end_array();
    writer.end_object();
    return writer.to_string();
}

Result<void> ServiceRegistry::load_snapshot(std::string_view json) {
    JsonReader reader(json);
    if (reader.next() != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("service registry snapshot expected object",
                                   std::string(kServiceRegistryDomain));
    }

    i64 schema_version = 0;
    bool saw_registrations = false;
    std::vector<ServiceRegistration> registrations;
    std::unordered_set<std::string> seen_keys;

    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (token == JsonReader::Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kServiceRegistryDomain));
        }
        if (token != JsonReader::Token::Key) {
            return Status::parse_error("service registry snapshot expected key",
                                       std::string(kServiceRegistryDomain));
        }

        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (value_token == JsonReader::Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kServiceRegistryDomain));
        }

        if (key == "schema_version" && value_token == JsonReader::Token::Number) {
            schema_version = reader.integer_value();
        } else if (key == "registrations" && value_token == JsonReader::Token::ArrayBegin) {
            saw_registrations = true;
            while (true) {
                const auto item_token = reader.next();
                if (item_token == JsonReader::Token::ArrayEnd) {
                    break;
                }
                if (item_token != JsonReader::Token::ObjectBegin) {
                    HOLA_TRY(skip_json_value(reader, item_token));
                    continue;
                }
                auto registration = parse_registration(reader);
                if (!registration.ok()) {
                    return registration.error();
                }
                const std::string key_text = registration_key(registration.value());
                if (!seen_keys.insert(key_text).second) {
                    return Status::parse_error(
                        "duplicate service registration in snapshot: " + key_text,
                        std::string(kServiceRegistryDomain));
                }
                registrations.push_back(std::move(registration.value()));
            }
        } else {
            HOLA_TRY(skip_json_value(reader, value_token));
        }
    }

    if (schema_version <= 0 || schema_version > kCurrentServiceRegistrySchemaVersion) {
        return Status::parse_error("service registry snapshot schema_version is outside supported range",
                                   std::string(kServiceRegistryDomain));
    }
    if (!saw_registrations) {
        return Status::parse_error("service registry snapshot missing registrations array",
                                   std::string(kServiceRegistryDomain));
    }

    sort_registrations(registrations);
    std::lock_guard<std::mutex> lock(mutex_);
    registrations_ = std::move(registrations);
    return {};
}

std::optional<ServiceRegistration> ServiceRegistry::find_exact(
    std::string_view name,
    const SemanticVersion& version) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto* registration = find_unlocked(name, version);
    if (registration == nullptr) {
        return std::nullopt;
    }
    return *registration;
}

std::optional<ServiceRegistration> ServiceRegistry::resolve(
    std::string_view name,
    std::optional<SemanticVersion> minimum_version) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const ServiceRegistration* best = nullptr;
    for (const auto& registration : registrations_) {
        if (!registration.available || registration.name != name) {
            continue;
        }
        if (minimum_version.has_value() && registration.version < *minimum_version) {
            continue;
        }
        if (best == nullptr || best->version < registration.version) {
            best = &registration;
        }
    }
    if (best == nullptr) {
        return std::nullopt;
    }
    return *best;
}

std::vector<ServiceRegistration> ServiceRegistry::find_by_contract(
    std::string_view contract,
    std::optional<SemanticVersion> minimum_version) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<ServiceRegistration> matches;
    for (const auto& registration : registrations_) {
        if (!registration.available || registration.contract != contract) {
            continue;
        }
        if (minimum_version.has_value() && registration.version < *minimum_version) {
            continue;
        }
        matches.push_back(registration);
    }
    sort_registrations(matches);
    return matches;
}

std::vector<ServiceRegistration> ServiceRegistry::find_by_capability(
    std::string_view capability) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<ServiceRegistration> matches;
    for (const auto& registration : registrations_) {
        if (!registration.available || !contains_capability(registration, capability)) {
            continue;
        }
        matches.push_back(registration);
    }
    sort_registrations(matches);
    return matches;
}

std::vector<ServiceRegistration> ServiceRegistry::enumerate() const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto registrations = registrations_;
    sort_registrations(registrations);
    return registrations;
}

size_t ServiceRegistry::size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return registrations_.size();
}

void ServiceRegistry::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    registrations_.clear();
}

ServiceRegistration* ServiceRegistry::find_unlocked(std::string_view name,
                                                    const SemanticVersion& version) {
    const auto it = std::find_if(
        registrations_.begin(),
        registrations_.end(),
        [&](const ServiceRegistration& registration) {
            return registration.name == name && registration.version == version;
        });
    return it == registrations_.end() ? nullptr : &(*it);
}

const ServiceRegistration* ServiceRegistry::find_unlocked(
    std::string_view name,
    const SemanticVersion& version) const {
    const auto it = std::find_if(
        registrations_.begin(),
        registrations_.end(),
        [&](const ServiceRegistration& registration) {
            return registration.name == name && registration.version == version;
        });
    return it == registrations_.end() ? nullptr : &(*it);
}

Status ServiceRegistry::validate_registration(ServiceRegistration& registration) {
    if (registration.name.empty()) {
        return Status::invalid_argument("service name must not be empty",
                                        std::string(kServiceRegistryDomain));
    }
    if (registration.contract.empty()) {
        return Status::invalid_argument("service contract must not be empty",
                                        std::string(kServiceRegistryDomain));
    }
    if (registration.endpoint.empty()) {
        return Status::invalid_argument("service endpoint must not be empty",
                                        std::string(kServiceRegistryDomain));
    }
    if (is_empty_version(registration.version)) {
        return Status::invalid_argument("service version must not be 0.0.0",
                                        std::string(kServiceRegistryDomain));
    }

    std::sort(registration.capabilities.begin(), registration.capabilities.end());
    const auto empty_capability = std::find(registration.capabilities.begin(),
                                            registration.capabilities.end(),
                                            std::string{});
    if (empty_capability != registration.capabilities.end()) {
        return Status::invalid_argument("service capability must not be empty",
                                        std::string(kServiceRegistryDomain));
    }

    const auto duplicate = std::adjacent_find(registration.capabilities.begin(),
                                              registration.capabilities.end());
    if (duplicate != registration.capabilities.end()) {
        return Status::invalid_argument("service capabilities must be unique",
                                        std::string(kServiceRegistryDomain));
    }

    return {};
}

bool ServiceRegistry::contains_capability(const ServiceRegistration& registration,
                                          std::string_view capability) {
    return std::binary_search(registration.capabilities.begin(),
                              registration.capabilities.end(),
                              std::string(capability));
}

void ServiceRegistry::sort_registrations(std::vector<ServiceRegistration>& registrations) {
    std::sort(registrations.begin(), registrations.end(), registration_order);
}

} // namespace hola
