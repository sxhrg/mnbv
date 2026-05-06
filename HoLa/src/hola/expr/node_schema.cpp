#include "hola/expr/node_schema.h"
#include <algorithm>
#include <mutex>

namespace hola::expr {

NodeSchema& NodeSchema::add_input(std::string name, PortType type,
                                   bool required, std::string default_value) {
    PortDef port;
    port.name = std::move(name);
    port.direction = PortDirection::Input;
    port.type = type;
    port.required = required;
    port.default_value = std::move(default_value);
    ports.push_back(std::move(port));
    return *this;
}

NodeSchema& NodeSchema::add_output(std::string name, PortType type) {
    PortDef port;
    port.name = std::move(name);
    port.direction = PortDirection::Output;
    port.type = type;
    port.required = false;
    ports.push_back(std::move(port));
    return *this;
}

const PortDef* NodeSchema::find_port(std::string_view name) const {
    for (auto& p : ports) {
        if (p.name == name) return &p;
    }
    return nullptr;
}

std::vector<const PortDef*> NodeSchema::inputs() const {
    std::vector<const PortDef*> result;
    for (auto& p : ports) {
        if (p.direction == PortDirection::Input) result.push_back(&p);
    }
    return result;
}

std::vector<const PortDef*> NodeSchema::outputs() const {
    std::vector<const PortDef*> result;
    for (auto& p : ports) {
        if (p.direction == PortDirection::Output) result.push_back(&p);
    }
    return result;
}

NodeSchemaRegistry& NodeSchemaRegistry::instance() {
    static NodeSchemaRegistry reg;
    return reg;
}

Status NodeSchemaRegistry::register_schema(NodeSchema schema) {
    std::unique_lock lock(mutex_);
    if (schema.type_name.empty()) {
        return Status::invalid_argument("NodeSchema type_name cannot be empty", "expr");
    }
    auto [it, inserted] = schemas_.emplace(schema.type_name, std::move(schema));
    if (!inserted) {
        return Status(StatusCode::AlreadyExists,
                      "Schema already registered: " + it->first, "expr");
    }
    return {};
}

const NodeSchema* NodeSchemaRegistry::find(std::string_view type_name) const {
    std::shared_lock lock(mutex_);
    auto it = schemas_.find(std::string(type_name));
    return it != schemas_.end() ? &it->second : nullptr;
}

std::vector<const NodeSchema*> NodeSchemaRegistry::enumerate() const {
    std::shared_lock lock(mutex_);
    std::vector<const NodeSchema*> result;
    result.reserve(schemas_.size());
    for (auto& [k, v] : schemas_) {
        result.push_back(&v);
    }
    return result;
}

i32 NodeSchemaRegistry::size() const {
    std::shared_lock lock(mutex_);
    return static_cast<i32>(schemas_.size());
}

void NodeSchemaRegistry::clear() {
    std::unique_lock lock(mutex_);
    schemas_.clear();
}

} // namespace hola::expr
