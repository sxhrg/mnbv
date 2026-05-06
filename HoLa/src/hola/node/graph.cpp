#include "hola/node/graph.h"

#include "hola/core/logger.h"

#include <algorithm>
#include <functional>

namespace hola {

void NodeGraph::add_node(NodePtr node) {
    if (!node) {
        return;
    }
    if (find_node(node->stable_id()) != nullptr) {
        HOLA_WARN("Duplicate stable node id detected; regenerating node identity");
        node->restore_stable_id(StableId::generate());
    }

    nodes_.push_back(node);
    node_added.emit(node.get());
    structure_changed.emit();
}

void NodeGraph::remove_node(Node* node) {
    if (!node) {
        return;
    }

    for (const auto& input : node->inputs()) {
        Node::disconnect(node, input.id);
    }

    auto downstream = node->output_connections();
    for (const auto& connection : downstream) {
        Node::disconnect(connection.node, connection.id);
    }

    nodes_.erase(
        std::remove_if(nodes_.begin(),
                       nodes_.end(),
                       [node](const NodePtr& candidate) { return candidate.get() == node; }),
        nodes_.end());

    if (output_ == node) {
        output_ = nullptr;
    }

    node_removed.emit(node);
    structure_changed.emit();
}

Node* NodeGraph::find_node(u64 instance_id) const {
    for (const auto& node : nodes_) {
        if (node->instance_id() == instance_id) {
            return node.get();
        }
    }
    return nullptr;
}

Node* NodeGraph::find_node(const StableId& stable_id) const {
    for (const auto& node : nodes_) {
        if (node->stable_id() == stable_id) {
            return node.get();
        }
    }
    return nullptr;
}

std::vector<Node*> NodeGraph::topological_order() const {
    std::vector<Node*> result;
    std::unordered_set<Node*> visited;

    std::function<void(Node*)> visit = [&](Node* node) {
        if (!node || visited.count(node)) {
            return;
        }

        visited.insert(node);
        for (const auto& input : node->inputs()) {
            Node* upstream = node->input_connection(input.id);
            if (upstream) {
                visit(upstream);
            }
        }
        result.push_back(node);
    };

    for (const auto& node : nodes_) {
        visit(node.get());
    }

    return result;
}

bool NodeGraph::validate() const {
    std::unordered_set<Node*> visited;
    std::unordered_set<Node*> in_stack;

    for (const auto& node : nodes_) {
        if (has_cycle_from(node.get(), visited, in_stack)) {
            return false;
        }
    }
    return true;
}

bool NodeGraph::has_cycle_from(Node* node,
                               std::unordered_set<Node*>& visited,
                               std::unordered_set<Node*>& in_stack) const {
    if (in_stack.count(node)) {
        return true;
    }
    if (visited.count(node)) {
        return false;
    }

    visited.insert(node);
    in_stack.insert(node);

    for (const auto& input : node->inputs()) {
        Node* upstream = node->input_connection(input.id);
        if (upstream && has_cycle_from(upstream, visited, in_stack)) {
            return true;
        }
    }

    in_stack.erase(node);
    return false;
}

void ProjectCopier::set_source(NodeGraph* source) {
    source_ = source;
    rebuild_copy();
}

Node* ProjectCopier::get_copy(Node* original) const {
    auto it = original_to_copy_.find(original);
    return it != original_to_copy_.end() ? it->second : nullptr;
}

Node* ProjectCopier::get_original(Node* copy) const {
    auto it = copy_to_original_.find(copy);
    return it != copy_to_original_.end() ? it->second : nullptr;
}

bool ProjectCopier::has_pending_updates() const {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    return !update_queue_.empty();
}

void ProjectCopier::process_updates() {
    std::vector<QueuedUpdate> updates;
    {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        updates.swap(update_queue_);
    }

    if (updates.empty()) {
        return;
    }

    rebuild_copy();
}

void ProjectCopier::queue_update(QueuedUpdate update) {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    update_queue_.push_back(std::move(update));
}

void ProjectCopier::rebuild_copy() {
    if (!source_) {
        return;
    }

    copy_ = std::make_unique<NodeGraph>();
    original_to_copy_.clear();
    copy_to_original_.clear();

    for (const auto& original : source_->nodes()) {
        NodePtr copied = original->copy();
        copied->restore_stable_id(original->stable_id());
        original_to_copy_[original.get()] = copied.get();
        copy_to_original_[copied.get()] = original.get();
        copy_->add_node(copied);
    }

    for (const auto& original : source_->nodes()) {
        for (const auto& input : original->inputs()) {
            Node* upstream = original->input_connection(input.id);
            if (!upstream) {
                continue;
            }

            Node* copied_input = get_copy(original.get());
            Node* copied_upstream = get_copy(upstream);
            if (copied_input && copied_upstream) {
                Node::connect(copied_upstream, copied_input, input.id);
            }
        }
    }

    if (source_->output()) {
        copy_->set_output(get_copy(source_->output()));
    }
}

} // namespace hola
