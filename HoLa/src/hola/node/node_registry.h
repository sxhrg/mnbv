#pragma once
#include "hola/node/node.h"
#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/expr/parameter.h"
#include <string>
#include <memory>
#include <functional>
#include <unordered_map>
#include <vector>

namespace hola {

// Metadata about a node type
struct NodeTypeInfo {
    std::string type_id;        // unique type identifier e.g. "blur.gaussian"
    std::string display_name;   // "Gaussian Blur"
    std::string category;       // "Filter", "Color", "Transform", "Generate", etc.
    std::string description;
    std::vector<std::string> tags; // for search

    // Input/output port definitions
    struct PortDef {
        std::string name;
        std::string display_name;
        enum class DataType { Image, Float, Int, Bool, Color, String, Any } data_type;
        bool required = true;
        std::string default_value;
    };
    std::vector<PortDef> inputs;
    std::vector<PortDef> outputs;

    // Parameter definitions
    struct ParamDef {
        std::string name;
        std::string display_name;
        expr::ParamType type;
        std::string default_value;
        f64 min_val = 0, max_val = 1;
        bool has_range = false;
    };
    std::vector<ParamDef> parameters;
};

// Factory function type
using NodeFactory = std::function<std::shared_ptr<Node>()>;

// Central registry for all node types
class NodeRegistry {
public:
    static NodeRegistry& instance();

    // Register a node type
    void register_type(NodeTypeInfo info, NodeFactory factory);

    // Create a node by type ID
    Result<std::shared_ptr<Node>> create(std::string_view type_id) const;

    // Query
    const NodeTypeInfo* find_type(std::string_view type_id) const;
    std::vector<const NodeTypeInfo*> types_in_category(std::string_view category) const;
    std::vector<const NodeTypeInfo*> search(std::string_view query) const;
    std::vector<std::string> categories() const;
    std::vector<const NodeTypeInfo*> all_types() const;

    bool has_type(std::string_view type_id) const;
    i32 type_count() const;
    void clear();

private:
    NodeRegistry() = default;
    struct Entry {
        NodeTypeInfo info;
        NodeFactory factory;
    };
    std::unordered_map<std::string, Entry> types_;
};

// Register all built-in node types
void register_builtin_nodes();

} // namespace hola
