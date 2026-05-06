#pragma once

#include "hola/core/cancel_token.h"
#include "hola/core/status.h"
#include "hola/expr/dependency.h"
#include "hola/expr/parameter.h"
#include "hola/img/image.h"
#include "hola/node/graph.h"
#include "hola/node/node_registry.h"

#include <memory>
#include <unordered_map>

namespace hola {

struct NodeResult {
    std::shared_ptr<img::Image> image;
};

class NodeEvaluator {
public:
    explicit NodeEvaluator(NodeGraph& graph);
    ~NodeEvaluator();

    Result<NodeResult> evaluate(i32 node_id, CancelTokenPtr cancel = nullptr);
    Result<std::unordered_map<i32, NodeResult>> evaluate_all(CancelTokenPtr cancel = nullptr);

    void invalidate(i32 node_id);
    void clear_cache();

    void set_time(f64 time);
    void set_resolution(i32 width, i32 height);

private:
    struct NodeObserver {
        ConnectionId graph_changed = 0;
        ConnectionId value_changed = 0;
    };

    NodeGraph& graph_;
    std::unordered_map<i32, NodeResult> cache_;
    expr::DependencyGraph dep_graph_;
    f64 current_time_ = 0.0;
    i32 output_width_ = 1920;
    i32 output_height_ = 1080;
    std::unordered_map<u64, expr::DependencyGraph::NodeId> dep_id_map_;
    std::unordered_map<Node*, NodeObserver> node_observers_;
    ConnectionId structure_changed_connection_ = 0;

    void rebuild_dep_graph();
    void observe_node(Node* node);
    void sync_node_observers();
    void reset_node_observers();

    Result<NodeResult> evaluate_node(Node* node, CancelTokenPtr cancel);
    Result<NodeResult> process_source_node(Node& node);
    Result<NodeResult> process_filter_node(Node& node, const std::vector<NodeResult>& inputs);
    Result<NodeResult> process_transform_node(Node& node, const std::vector<NodeResult>& inputs);
    Result<NodeResult> process_blend_node(Node& node, const std::vector<NodeResult>& inputs);
    Result<NodeResult> process_output_node(Node& node, const std::vector<NodeResult>& inputs);

    f32 read_float_param(Node& node, const std::string& param_id, f32 fallback) const;
    i32 read_int_param(Node& node, const std::string& param_id, i32 fallback) const;
    bool read_bool_param(Node& node, const std::string& param_id, bool fallback) const;
};

} // namespace hola
