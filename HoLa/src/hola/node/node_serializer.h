#pragma once
#include "hola/node/graph.h"
#include "hola/node/node_registry.h"
#include "hola/core/status.h"
#include <string>

namespace hola {

// Serialize a node graph to JSON
Result<std::string> serialize_graph(const NodeGraph& graph);

// Deserialize a node graph from JSON
Result<std::shared_ptr<NodeGraph>> deserialize_graph(std::string_view json);

// Save graph to file
Result<void> save_graph(const NodeGraph& graph, std::string_view path);

// Load graph from file
Result<std::shared_ptr<NodeGraph>> load_graph(std::string_view path);

} // namespace hola
