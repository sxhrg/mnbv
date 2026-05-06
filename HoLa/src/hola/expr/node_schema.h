// hola/expr/node_schema.h - 节点定义与schema
#pragma once
#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <string_view>
#include <vector>
#include <unordered_map>
#include <shared_mutex>

namespace hola::expr {

enum class PortDirection : i32 {
    Input,
    Output
};

enum class PortType : i32 {
    Float,
    Int,
    Bool,
    String,
    Color,
    Image,
    Audio,
    Any
};

struct PortDef {
    std::string name;
    PortDirection direction = PortDirection::Input;
    PortType type = PortType::Float;
    bool required = true;
    std::string default_value;
};

struct NodeSchema {
    std::string type_name;
    std::string category;
    std::string description;
    std::vector<PortDef> ports;

    NodeSchema& add_input(std::string name, PortType type,
                          bool required = true, std::string default_value = {});
    NodeSchema& add_output(std::string name, PortType type);

    const PortDef* find_port(std::string_view name) const;
    std::vector<const PortDef*> inputs() const;
    std::vector<const PortDef*> outputs() const;
};

class NodeSchemaRegistry {
public:
    static NodeSchemaRegistry& instance();

    Status register_schema(NodeSchema schema);
    const NodeSchema* find(std::string_view type_name) const;
    std::vector<const NodeSchema*> enumerate() const;
    i32 size() const;
    void clear();

    NodeSchemaRegistry(const NodeSchemaRegistry&) = delete;
    NodeSchemaRegistry& operator=(const NodeSchemaRegistry&) = delete;

private:
    NodeSchemaRegistry() = default;

    mutable std::shared_mutex mutex_;
    std::unordered_map<std::string, NodeSchema> schemas_;
};

} // namespace hola::expr
