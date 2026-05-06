#pragma once

#include "hola/node/node.h"

#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace hola {

class NodeGraph {
public:
    NodeGraph() = default;
    ~NodeGraph() = default;

    void add_node(NodePtr node);
    void remove_node(Node* node);
    Node* find_node(u64 instance_id) const;
    Node* find_node(const StableId& stable_id) const;

    const std::vector<NodePtr>& nodes() const { return nodes_; }

    void set_output(Node* node) { output_ = node; }
    Node* output() const { return output_; }

    std::vector<Node*> topological_order() const;
    bool validate() const;

    Signal<Node*> node_added;
    Signal<Node*> node_removed;
    Signal<> structure_changed;

private:
    bool has_cycle_from(Node* node,
                        std::unordered_set<Node*>& visited,
                        std::unordered_set<Node*>& in_stack) const;

    std::vector<NodePtr> nodes_;
    Node* output_ = nullptr;
};

class ProjectCopier {
public:
    void set_source(NodeGraph* source);

    NodeGraph* copied_graph() const { return copy_.get(); }

    Node* get_copy(Node* original) const;
    Node* get_original(Node* copy) const;

    bool has_pending_updates() const;
    void process_updates();

private:
    enum class UpdateType {
        NodeAdded,
        NodeRemoved,
        EdgeAdded,
        EdgeRemoved,
        ValueChanged,
    };

    struct QueuedUpdate {
        UpdateType type;
        StableId node_id;
        std::string input_id;
        StableId source_node_id;
        NodeValue value;
    };

    void queue_update(QueuedUpdate update);
    void rebuild_copy();

    NodeGraph* source_ = nullptr;
    std::unique_ptr<NodeGraph> copy_;
    std::unordered_map<Node*, Node*> original_to_copy_;
    std::unordered_map<Node*, Node*> copy_to_original_;
    std::vector<QueuedUpdate> update_queue_;
    mutable std::mutex queue_mutex_;
};

} // namespace hola
