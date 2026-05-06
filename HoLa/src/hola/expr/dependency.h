#pragma once
#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/stable_id.h"
#include "hola/core/signal.h"
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <functional>
#include <string>

namespace hola::expr {

// Tracks dependencies between parameters/nodes for correct evaluation order
class DependencyGraph {
public:
    using NodeId = u32;

    NodeId add_node(std::string name);
    Result<void> add_edge(NodeId from, NodeId to); // 'from' depends on 'to'
    void remove_node(NodeId id);
    void remove_edge(NodeId from, NodeId to);

    // Get evaluation order (topological sort)
    Result<std::vector<NodeId>> evaluation_order() const;

    // Check for cycles
    bool has_cycle() const;

    // Get direct dependencies of a node
    std::vector<NodeId> dependencies_of(NodeId id) const;

    // Get nodes that depend on a given node
    std::vector<NodeId> dependents_of(NodeId id) const;

    // Mark a node as dirty (needs re-evaluation)
    void mark_dirty(NodeId id);

    // Mark a node and all its transitive dependents as dirty, emitting on_node_dirty for each
    void mark_dirty_recursive(NodeId id);

    // Get all dirty nodes in evaluation order (topologically sorted)
    std::vector<NodeId> dirty_evaluation_order() const;

    // Get all dirty nodes in evaluation order (legacy alias)
    std::vector<NodeId> dirty_nodes() const;

    // Clear all dirty flags
    void clear_dirty();

    i32 node_count() const;
    void clear();

    // Signal emitted for each node marked dirty by mark_dirty_recursive
    Signal<NodeId> on_node_dirty;

private:
    struct Node {
        NodeId id;
        std::string name;
        std::unordered_set<NodeId> dependencies;
        std::unordered_set<NodeId> dependents;
        bool dirty = false;
    };

    std::unordered_map<NodeId, Node> nodes_;
    NodeId next_id_ = 0;
};

} // namespace hola::expr
