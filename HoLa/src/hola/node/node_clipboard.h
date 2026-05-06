#pragma once
#include "hola/node/graph.h"
#include "hola/node/node_serializer.h"
#include "hola/core/status.h"
#include <string>
#include <vector>

namespace hola {

class NodeClipboard {
public:
    static NodeClipboard& instance();

    // Copy selected nodes (and their internal connections) to clipboard
    Result<void> copy_nodes(const NodeGraph& graph, const std::vector<u64>& node_ids);

    // Paste clipboard contents into a graph, creating new nodes with new IDs
    // Returns the instance IDs of the newly created nodes
    Result<std::vector<u64>> paste_nodes(NodeGraph& graph);

    // Cut: copy then remove from graph
    Result<void> cut_nodes(NodeGraph& graph, const std::vector<u64>& node_ids);

    // Check if clipboard has content
    bool has_content() const;

    // Clear clipboard
    void clear();

    // Access the serialized data (for debugging/testing)
    const std::string& serialized_data() const { return clipboard_json_; }

private:
    NodeClipboard() = default;

    std::string clipboard_json_;
};

} // namespace hola
