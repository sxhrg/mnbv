#include "hola/node/node.h"

#include "hola/core/logger.h"
#include "hola/node/node_registry.h"

#include <algorithm>
#include <optional>
#include <unordered_set>

namespace hola {
namespace {

constexpr const char* kConnectionDomain = "node_connection";

const char* value_type_name(ValueType type) {
    switch (type) {
    case ValueType::None: return "none";
    case ValueType::Bool: return "bool";
    case ValueType::Int: return "int";
    case ValueType::Float: return "float";
    case ValueType::Vec2: return "vec2";
    case ValueType::Vec3: return "vec3";
    case ValueType::Vec4: return "vec4";
    case ValueType::Color: return "color";
    case ValueType::String: return "string";
    case ValueType::Rational: return "rational";
    case ValueType::Texture: return "texture";
    case ValueType::Samples: return "samples";
    case ValueType::Footage: return "footage";
    case ValueType::Matrix4: return "matrix4";
    }

    return "unknown";
}

std::optional<ValueType> port_data_type_to_value_type(NodeTypeInfo::PortDef::DataType type) {
    switch (type) {
    case NodeTypeInfo::PortDef::DataType::Any:
        return std::nullopt;
    case NodeTypeInfo::PortDef::DataType::Image:
        return ValueType::Texture;
    case NodeTypeInfo::PortDef::DataType::Float:
        return ValueType::Float;
    case NodeTypeInfo::PortDef::DataType::Int:
        return ValueType::Int;
    case NodeTypeInfo::PortDef::DataType::Bool:
        return ValueType::Bool;
    case NodeTypeInfo::PortDef::DataType::Color:
        return ValueType::Color;
    case NodeTypeInfo::PortDef::DataType::String:
        return ValueType::String;
    }

    return std::nullopt;
}

std::optional<ValueType> primary_output_type(const Node& node) {
    if (const auto* type_info = NodeRegistry::instance().find_type(node.id())) {
        if (type_info->outputs.empty()) {
            return ValueType::None;
        }
        return port_data_type_to_value_type(type_info->outputs.front().data_type);
    }

    const std::string type_id = node.id();
    if (type_id.starts_with("source.") ||
        type_id.starts_with("filter.") ||
        type_id.starts_with("color.") ||
        type_id.starts_with("transform.") ||
        type_id.starts_with("blend.") ||
        type_id.starts_with("output.")) {
        return ValueType::Texture;
    }

    return std::nullopt;
}

bool is_compatible_source_type(ValueType source_type, ValueType target_type) {
    if (target_type == ValueType::None) {
        return true;
    }
    if (source_type == target_type) {
        return true;
    }

    switch (target_type) {
    case ValueType::Float:
        return source_type == ValueType::Int || source_type == ValueType::Bool;
    case ValueType::Int:
        return source_type == ValueType::Bool;
    case ValueType::Bool:
        return source_type == ValueType::Int || source_type == ValueType::Float;
    case ValueType::Vec4:
        return source_type == ValueType::Color;
    case ValueType::Color:
        return source_type == ValueType::Vec4;
    default:
        return false;
    }
}

bool depends_on_recursive(const Node* node,
                          const Node* dependency,
                          std::unordered_set<const Node*>& visited) {
    if (!node) {
        return false;
    }
    if (node == dependency) {
        return true;
    }
    if (!visited.insert(node).second) {
        return false;
    }

    for (const auto& input : node->inputs()) {
        const Node* upstream = node->input_connection(input.id);
        if (depends_on_recursive(upstream, dependency, visited)) {
            return true;
        }
    }

    return false;
}

} // namespace

std::atomic<u64> Node::s_next_id_{1};

const InputDef* Node::find_input(const std::string& id) const {
    for (const auto& input : inputs_) {
        if (input.id == id) {
            return &input;
        }
    }
    return nullptr;
}

void Node::add_input(InputDef def) {
    inputs_.push_back(std::move(def));
}

void Node::insert_input(i32 index, InputDef def) {
    if (index < 0 || index > static_cast<i32>(inputs_.size())) {
        inputs_.push_back(std::move(def));
        return;
    }

    inputs_.insert(inputs_.begin() + index, std::move(def));
}

Result<void> Node::validate_connection(const Node* output,
                                       const Node* input,
                                       const std::string& input_id) {
    if (!output || !input) {
        return Status::invalid_argument("Connection endpoints must be non-null",
                                        kConnectionDomain);
    }

    if (output == input) {
        return Status::failed_precondition("A node cannot connect to itself",
                                           kConnectionDomain);
    }

    const auto* def = input->find_input(input_id);
    if (!def) {
        return Status::not_found("Unknown input '" + input_id + "' on node '" + input->id() + "'",
                                 kConnectionDomain);
    }
    if (!def->is_connectable) {
        return Status::failed_precondition("Input '" + input_id + "' on node '" + input->id() +
                                               "' is not connectable",
                                           kConnectionDomain);
    }

    std::unordered_set<const Node*> visited;
    if (depends_on_recursive(output, input, visited)) {
        return Status::failed_precondition("Connection '" + output->id() + "' -> '" + input->id() +
                                               "." + input_id + "' would create a cycle",
                                           kConnectionDomain);
    }

    const auto source_type = primary_output_type(*output);
    if (source_type.has_value() && *source_type == ValueType::None) {
        return Status::failed_precondition("Source node '" + output->id() +
                                               "' does not expose a connectable output",
                                           kConnectionDomain);
    }

    if (source_type.has_value() && !is_compatible_source_type(*source_type, def->type)) {
        return Status::invalid_argument("Type mismatch connecting '" + output->id() + "' (" +
                                            std::string(value_type_name(*source_type)) + ") to '" +
                                            input->id() + "." + input_id + "' (" +
                                            value_type_name(def->type) + ")",
                                        kConnectionDomain);
    }

    return {};
}

bool Node::connect(Node* output, Node* input, const std::string& input_id) {
    auto validation = validate_connection(output, input, input_id);
    if (!validation.ok()) {
        const auto output_id = output ? output->id() : std::string("<null>");
        const auto input_node_id = input ? input->id() : std::string("<null>");
        HOLA_WARN("Rejected node connection %s -> %s.%s: %s",
                  output_id.c_str(),
                  input_node_id.c_str(),
                  input_id.c_str(),
                  validation.error().message().c_str());
        return false;
    }

    disconnect(input, input_id);

    input->input_connections_[input_id] = output;
    output->output_connections_.push_back({input, input_id});

    input->graph_changed.emit();
    output->graph_changed.emit();
    return true;
}

bool Node::disconnect(Node* input, const std::string& input_id) {
    if (!input) {
        return false;
    }

    auto it = input->input_connections_.find(input_id);
    if (it == input->input_connections_.end()) {
        return false;
    }

    Node* output = it->second;
    input->input_connections_.erase(it);

    auto& outputs = output->output_connections_;
    outputs.erase(
        std::remove_if(
            outputs.begin(),
            outputs.end(),
            [input, &input_id](const NodeInput& connection) {
                return connection.node == input && connection.id == input_id;
            }),
        outputs.end());

    input->graph_changed.emit();
    output->graph_changed.emit();
    return true;
}

Node* Node::input_connection(const std::string& input_id) const {
    auto it = input_connections_.find(input_id);
    return it != input_connections_.end() ? it->second : nullptr;
}

NodeValue Node::get_value(const std::string& input_id) const {
    auto it = values_.find(input_id);
    if (it != values_.end()) {
        return it->second;
    }

    const auto* def = find_input(input_id);
    return def ? def->default_value : NodeValue{};
}

void Node::set_value(const std::string& input_id, NodeValue value) {
    values_[input_id] = std::move(value);
    value_changed.emit(input_id);
}

void Node::invalidate_cache(const TimeRange& range) {
    cache_invalidated.emit(range);

    for (const auto& connection : output_connections_) {
        if (connection.node) {
            connection.node->invalidate_cache(range);
        }
    }
}

} // namespace hola
