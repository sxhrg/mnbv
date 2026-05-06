#include "hola/node/node_evaluator.h"
#include "hola/node/node_registry.h"
#include "hola/node/node_serializer.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

using namespace hola;

namespace {

[[noreturn]] void fail(const std::string& message) {
    std::cerr << message << std::endl;
    std::exit(1);
}

void require(bool condition, const std::string& message) {
    if (!condition) {
        fail(message);
    }
}

void require_ok(const Result<void>& result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
}

template <typename T>
T require_ok(Result<T> result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
    return std::move(result).value();
}

Node* create_node(NodeGraph& graph, std::string_view type_id) {
    auto node = require_ok(NodeRegistry::instance().create(type_id),
                           "failed to create node " + std::string(type_id));
    Node* raw = node.get();
    graph.add_node(std::move(node));
    return raw;
}

i32 node_index(const NodeGraph& graph, const Node* node) {
    for (i32 i = 0; i < static_cast<i32>(graph.nodes().size()); ++i) {
        if (graph.nodes()[i].get() == node) {
            return i;
        }
    }
    return -1;
}

u8 pixel_channel(const img::Image& image, i32 x, i32 y, i32 channel) {
    const auto& info = image.format_info();
    return image.row(y)[x * info.bytes_per_pixel + channel];
}

void require_channel_close(const img::Image& image,
                           i32 x,
                           i32 y,
                           i32 channel,
                           i32 expected,
                           i32 tolerance,
                           const std::string& message) {
    const i32 actual = static_cast<i32>(pixel_channel(image, x, y, channel));
    if (std::abs(actual - expected) > tolerance) {
        fail(message + ": expected " + std::to_string(expected) +
             ", got " + std::to_string(actual));
    }
}

void assert_node_runtime_smoke() {
    auto& registry = NodeRegistry::instance();
    registry.clear();
    register_builtin_nodes();

    require(registry.type_count() >= 16, "builtin node registration count is too small");
    require(registry.find_type("source.solid") != nullptr, "missing source.solid");
    require(registry.find_type("color.exposure") != nullptr, "missing color.exposure");
    require(registry.find_type("output.viewer") != nullptr, "missing output.viewer");

    NodeGraph graph;
    Node* solid = create_node(graph, "source.solid");
    Node* grade = create_node(graph, "color.brightness_contrast");
    Node* viewer = create_node(graph, "output.viewer");

    require(Node::connect(solid, grade, "input"), "failed to connect solid -> grade");
    require(Node::connect(grade, viewer, "input"), "failed to connect grade -> viewer");
    graph.set_output(viewer);
    require(graph.validate(), "initial graph should be acyclic");

    solid->set_value("width", NodeValue(ValueType::Int, 8));
    solid->set_value("height", NodeValue(ValueType::Int, 8));
    solid->set_value("color_r", NodeValue(ValueType::Float, 0.25f));
    solid->set_value("color_g", NodeValue(ValueType::Float, 0.0f));
    solid->set_value("color_b", NodeValue(ValueType::Float, 0.0f));
    solid->set_value("color_a", NodeValue(ValueType::Float, 1.0f));
    grade->set_value("brightness", NodeValue(ValueType::Float, 0.0f));
    grade->set_value("contrast", NodeValue(ValueType::Float, 0.0f));

    NodeEvaluator evaluator(graph);

    auto initial = require_ok(evaluator.evaluate(node_index(graph, viewer)),
                              "initial graph evaluation failed");
    require(initial.image != nullptr, "initial evaluation should produce an image");
    require(initial.image->width() == 8 && initial.image->height() == 8,
            "initial image dimensions are incorrect");
    require_channel_close(*initial.image, 0, 0, 0, 64, 1, "initial red channel mismatch");
    require_channel_close(*initial.image, 0, 0, 1, 0, 1, "initial green channel mismatch");
    require_channel_close(*initial.image, 0, 0, 2, 0, 1, "initial blue channel mismatch");
    require_channel_close(*initial.image, 0, 0, 3, 255, 0, "initial alpha channel mismatch");

    auto all_results = require_ok(evaluator.evaluate_all(), "evaluate_all failed");
    require(all_results.size() == graph.nodes().size(),
            "evaluate_all should populate one result per node");

    solid->set_value("color_g", NodeValue(ValueType::Float, 0.25f));
    auto updated = require_ok(evaluator.evaluate(node_index(graph, viewer)),
                              "evaluation after source value change failed");
    require(updated.image != nullptr, "updated evaluation should produce an image");
    require_channel_close(*updated.image, 0, 0, 0, 64, 1, "updated red channel mismatch");
    require_channel_close(*updated.image, 0, 0, 1, 64, 1, "updated green channel mismatch");

    Node* exposure = create_node(graph, "color.exposure");
    exposure->set_value("exposure", NodeValue(ValueType::Float, 1.0f));

    require(Node::disconnect(viewer, "input"), "failed to disconnect grade -> viewer");
    require(Node::connect(grade, exposure, "input"), "failed to connect grade -> exposure");
    require(Node::connect(exposure, viewer, "input"), "failed to connect exposure -> viewer");
    require(graph.validate(), "graph with exposure node should be acyclic");

    auto exposed = require_ok(evaluator.evaluate(node_index(graph, viewer)),
                              "evaluation after topology change failed");
    require(exposed.image != nullptr, "exposed evaluation should produce an image");
    require_channel_close(*exposed.image, 0, 0, 0, 128, 1, "exposed red channel mismatch");
    require_channel_close(*exposed.image, 0, 0, 1, 128, 1, "exposed green channel mismatch");

    const auto serialized = require_ok(serialize_graph(graph), "graph serialization failed");
    auto restored = require_ok(deserialize_graph(serialized), "graph deserialization failed");
    require(restored->output() != nullptr, "deserialized graph should preserve the output node");

    NodeEvaluator restored_evaluator(*restored);
    auto restored_result = require_ok(
        restored_evaluator.evaluate(node_index(*restored, restored->output())),
        "deserialized graph evaluation failed");
    require(restored_result.image != nullptr,
            "deserialized graph should still produce an image");
    require_channel_close(*restored_result.image, 0, 0, 0, 128, 1,
                          "deserialized red channel mismatch");
    require_channel_close(*restored_result.image, 0, 0, 1, 128, 1,
                          "deserialized green channel mismatch");

    const StableId removed_id = exposure->stable_id();
    std::string removed_type;
    bool removed_is_unlinked = false;
    const ConnectionId removal_connection =
        graph.node_removed.connect([&](Node* removed) {
            require(removed != nullptr, "node_removed should pass a live node");
            removed_type = removed->id();
            removed_is_unlinked = graph.find_node(removed->stable_id()) == nullptr;
        });

    graph.remove_node(exposure);
    graph.node_removed.disconnect(removal_connection);

    require(removed_type == "color.exposure", "node_removed should report the removed type");
    require(removed_is_unlinked, "removed node should no longer be discoverable in the graph");
    require(graph.find_node(removed_id) == nullptr, "removed node should not remain in the graph");

    require(Node::connect(grade, viewer, "input"), "failed to reconnect grade -> viewer");
    auto removed_result = require_ok(evaluator.evaluate(node_index(graph, viewer)),
                                     "evaluation after node removal failed");
    require(removed_result.image != nullptr, "removal evaluation should produce an image");
    require_channel_close(*removed_result.image, 0, 0, 0, 64, 1,
                          "post-removal red channel mismatch");
    require_channel_close(*removed_result.image, 0, 0, 1, 64, 1,
                          "post-removal green channel mismatch");
}

} // namespace

int main() {
    assert_node_runtime_smoke();
    std::cout << "node_runtime_smoke_ok" << std::endl;
    return 0;
}
