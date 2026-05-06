#pragma once
#include "hola/node/graph.h"
#include "hola/node/node_registry.h"
#include "hola/core/status.h"
#include <map>
#include <string>
#include <vector>

namespace hola {

struct NodePreset {
    std::string name;
    std::string category;
    std::string description;
    std::string serialized_graph; // JSON representation of the subgraph
};

class NodePresetLibrary {
public:
    static NodePresetLibrary& instance();

    // Save a subgraph (selected nodes) as a preset
    Result<void> save_preset(const std::string& name,
                             const std::string& category,
                             const NodeGraph& graph,
                             const std::vector<u64>& selected_nodes);

    // Load a preset: create nodes in the target graph
    // Returns instance IDs of the created nodes
    Result<std::vector<u64>> load_preset(const std::string& name,
                                          NodeGraph& graph);

    // List all presets
    std::vector<const NodePreset*> list_presets() const;

    // List presets filtered by category
    std::vector<const NodePreset*> list_by_category(const std::string& category) const;

    // Query
    const NodePreset* find_preset(const std::string& name) const;
    bool has_preset(const std::string& name) const;
    i32 preset_count() const;

    // Delete
    Result<void> delete_preset(const std::string& name);

    // Register built-in node presets
    void register_builtins();

    void clear();

private:
    NodePresetLibrary() = default;

    // Helper: build a preset from a programmatic node chain definition
    Result<void> register_chain_preset(
        const std::string& name,
        const std::string& category,
        const std::string& description,
        const std::vector<std::string>& node_type_ids,
        const std::vector<std::pair<i32, i32>>& connections); // (src_index, dst_index)

    std::map<std::string, NodePreset> presets_;
};

} // namespace hola
