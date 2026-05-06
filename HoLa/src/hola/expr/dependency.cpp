#include "hola/expr/dependency.h"
#include <algorithm>
#include <queue>

namespace hola::expr {

DependencyGraph::NodeId DependencyGraph::add_node(std::string name) {
    NodeId id = next_id_++;
    Node node;
    node.id = id;
    node.name = std::move(name);
    nodes_[id] = std::move(node);
    return id;
}

Result<void> DependencyGraph::add_edge(NodeId from, NodeId to) {
    auto it_from = nodes_.find(from);
    auto it_to = nodes_.find(to);
    if (it_from == nodes_.end() || it_to == nodes_.end()) {
        return Status::not_found("Node not found in dependency graph", "expr");
    }

    // Tentatively add the edge, then check for cycles
    it_from->second.dependencies.insert(to);
    it_to->second.dependents.insert(from);

    if (has_cycle()) {
        // Roll back
        it_from->second.dependencies.erase(to);
        it_to->second.dependents.erase(from);
        return Status::failed_precondition("Adding edge would create a cycle", "expr");
    }

    return {};
}

void DependencyGraph::remove_node(NodeId id) {
    auto it = nodes_.find(id);
    if (it == nodes_.end()) return;

    // Remove all edges referencing this node
    for (NodeId dep : it->second.dependencies) {
        auto dit = nodes_.find(dep);
        if (dit != nodes_.end()) dit->second.dependents.erase(id);
    }
    for (NodeId dep : it->second.dependents) {
        auto dit = nodes_.find(dep);
        if (dit != nodes_.end()) dit->second.dependencies.erase(id);
    }
    nodes_.erase(it);
}

void DependencyGraph::remove_edge(NodeId from, NodeId to) {
    auto it_from = nodes_.find(from);
    auto it_to = nodes_.find(to);
    if (it_from != nodes_.end()) it_from->second.dependencies.erase(to);
    if (it_to != nodes_.end()) it_to->second.dependents.erase(from);
}

Result<std::vector<DependencyGraph::NodeId>> DependencyGraph::evaluation_order() const {
    // Kahn's algorithm for topological sort
    std::unordered_map<NodeId, u32> in_degree;
    for (auto& [id, node] : nodes_) {
        in_degree[id] = static_cast<u32>(node.dependencies.size());
    }

    std::queue<NodeId> ready;
    for (auto& [id, deg] : in_degree) {
        if (deg == 0) ready.push(id);
    }

    std::vector<NodeId> order;
    order.reserve(nodes_.size());

    while (!ready.empty()) {
        NodeId current = ready.front();
        ready.pop();
        order.push_back(current);

        auto it = nodes_.find(current);
        if (it == nodes_.end()) continue;

        for (NodeId dependent : it->second.dependents) {
            auto& deg = in_degree[dependent];
            if (deg > 0) --deg;
            if (deg == 0) ready.push(dependent);
        }
    }

    if (order.size() != nodes_.size()) {
        return Status::failed_precondition("Dependency graph contains a cycle", "expr");
    }

    return order;
}

bool DependencyGraph::has_cycle() const {
    auto result = evaluation_order();
    return !result.ok();
}

std::vector<DependencyGraph::NodeId> DependencyGraph::dependencies_of(NodeId id) const {
    auto it = nodes_.find(id);
    if (it == nodes_.end()) return {};
    return {it->second.dependencies.begin(), it->second.dependencies.end()};
}

std::vector<DependencyGraph::NodeId> DependencyGraph::dependents_of(NodeId id) const {
    auto it = nodes_.find(id);
    if (it == nodes_.end()) return {};
    return {it->second.dependents.begin(), it->second.dependents.end()};
}

void DependencyGraph::mark_dirty(NodeId id) {
    auto it = nodes_.find(id);
    if (it == nodes_.end()) return;

    // BFS to propagate dirty flag to all dependents
    std::queue<NodeId> queue;
    queue.push(id);

    while (!queue.empty()) {
        NodeId current = queue.front();
        queue.pop();

        auto cit = nodes_.find(current);
        if (cit == nodes_.end() || cit->second.dirty) continue;

        cit->second.dirty = true;
        for (NodeId dep : cit->second.dependents) {
            queue.push(dep);
        }
    }
}

void DependencyGraph::mark_dirty_recursive(NodeId id) {
    auto it = nodes_.find(id);
    if (it == nodes_.end()) return;

    // BFS to propagate dirty flag to all dependents, emitting signal for each
    std::queue<NodeId> queue;
    queue.push(id);

    while (!queue.empty()) {
        NodeId current = queue.front();
        queue.pop();

        auto cit = nodes_.find(current);
        if (cit == nodes_.end() || cit->second.dirty) continue;

        cit->second.dirty = true;
        on_node_dirty.emit(current);

        for (NodeId dep : cit->second.dependents) {
            queue.push(dep);
        }
    }
}

std::vector<DependencyGraph::NodeId> DependencyGraph::dirty_evaluation_order() const {
    auto order = evaluation_order();
    if (!order.ok()) return {};

    std::vector<NodeId> result;
    for (NodeId id : order.value()) {
        auto it = nodes_.find(id);
        if (it != nodes_.end() && it->second.dirty) {
            result.push_back(id);
        }
    }
    return result;
}

std::vector<DependencyGraph::NodeId> DependencyGraph::dirty_nodes() const {
    auto order = evaluation_order();
    if (!order.ok()) return {};

    std::vector<NodeId> result;
    for (NodeId id : order.value()) {
        auto it = nodes_.find(id);
        if (it != nodes_.end() && it->second.dirty) {
            result.push_back(id);
        }
    }
    return result;
}

void DependencyGraph::clear_dirty() {
    for (auto& [id, node] : nodes_) {
        node.dirty = false;
    }
}

i32 DependencyGraph::node_count() const {
    return static_cast<i32>(nodes_.size());
}

void DependencyGraph::clear() {
    nodes_.clear();
    next_id_ = 0;
}

} // namespace hola::expr
