#include "hola/node/graph_document.h"

#include "hola/node/node_registry.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>

using namespace hola;
using namespace hola::node;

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

ObjectLifecycleRoute make_route(const StableId& project_id,
                                const StableId& timeline_id,
                                const StableId& history_id,
                                const StableId& delivery_id) {
    ObjectLifecycleRoute route;
    route.project = make_internal_anchor(ObjectKind::Project,
                                         project_id,
                                         "hola.core.project");
    route.timeline = make_internal_anchor(ObjectKind::Timeline,
                                          timeline_id,
                                          "hola.timeline.timeline");
    route.history = make_internal_anchor(ObjectKind::HistoryRecord,
                                         history_id,
                                         "hola.core.history");
    route.delivery = make_internal_anchor(ObjectKind::DeliveryPackage,
                                          delivery_id,
                                          "hola.core.delivery");
    return route;
}

void require_float_close(f32 actual,
                         f32 expected,
                         f32 tolerance,
                         const std::string& message) {
    if (std::fabs(actual - expected) > tolerance) {
        fail(message + ": expected " + std::to_string(expected) +
             ", got " + std::to_string(actual));
    }
}

f32 node_float_value(const Node& node, std::string_view input_id) {
    return node.get_value(std::string(input_id)).get<f32>();
}

void assert_graph_document_versioning() {
    auto& registry = NodeRegistry::instance();
    registry.clear();
    register_builtin_nodes();

    GraphDocumentRegistry documents;
    auto graph = std::make_shared<NodeGraph>();

    Node* solid = create_node(*graph, "source.solid");
    Node* viewer_a = create_node(*graph, "output.viewer");
    Node* viewer_b = create_node(*graph, "output.viewer");

    require(Node::connect(solid, viewer_a, "input"),
            "failed to connect solid -> viewer_a");
    require(Node::connect(solid, viewer_b, "input"),
            "failed to connect solid -> viewer_b");
    graph->set_output(viewer_a);

    auto document = documents.create_document(graph, "MainGraph");
    require(document->output_node_id() == viewer_a->stable_id(),
            "document should adopt the graph output node");

    require_ok(document->set_output_node(viewer_b->stable_id()),
               "set_output_node should succeed");
    require(graph->output() == viewer_b,
            "set_output_node should update the underlying graph output");

    const StableId project_id = StableId::generate();
    const StableId timeline_id = StableId::generate();
    const StableId history_id = StableId::generate();
    const StableId delivery_id = StableId::generate();
    document->set_lifecycle_route(make_route(project_id,
                                             timeline_id,
                                             history_id,
                                             delivery_id));

    solid->set_value("width", NodeValue(ValueType::Int, 4));
    solid->set_value("height", NodeValue(ValueType::Int, 4));
    solid->set_value("color_r", NodeValue(ValueType::Float, 0.25f));
    solid->set_value("color_g", NodeValue(ValueType::Float, 0.0f));
    solid->set_value("color_b", NodeValue(ValueType::Float, 0.0f));
    solid->set_value("color_a", NodeValue(ValueType::Float, 1.0f));

    require_ok(document->validate(),
               "graph document should validate before forking");

    const StableId solid_id = solid->stable_id();
    const StableId viewer_a_id = viewer_a->stable_id();
    const StableId viewer_b_id = viewer_b->stable_id();
    const StableId archived_version_id = document->version().version_id;

    const auto initial_snapshot = document->current_version_snapshot();
    require_ok(initial_snapshot.validate(document->object_id()),
               "initial graph document snapshot should validate");
    require(initial_snapshot.has_graph(),
            "initial snapshot should preserve a graph clone");
    require(initial_snapshot.graph->find_node(viewer_a_id) != nullptr,
            "initial snapshot should contain viewer_a");
    require(initial_snapshot.output_node_id == viewer_b_id,
            "initial snapshot should keep the document output node");
    require(initial_snapshot.graph->output() != nullptr &&
                initial_snapshot.graph->output()->stable_id() == viewer_b_id,
            "initial snapshot graph output should match the document output");
    require(initial_snapshot.lifecycle_route.project.object_id == project_id,
            "initial snapshot should preserve lifecycle route bindings");

    require_ok(document->fork_version("baseline"),
               "graph document fork_version should succeed");
    require(document->archived_versions().size() == 1,
            "forking should archive the previous version boundary");
    require(document->archived_version_snapshots().size() == 1,
            "forking should archive the previous graph snapshot");

    require_ok(document->version_ref(archived_version_id),
               "archived graph document version ref should resolve");

    graph->remove_node(viewer_a);
    document->set_display_name("MainGraphV2");
    solid->set_value("color_g", NodeValue(ValueType::Float, 0.5f));

    require_ok(document->validate(),
               "graph document should validate after live edits");

    const auto archived_snapshot = require_ok(
        document->version_snapshot(archived_version_id),
        "archived graph document snapshot should resolve");
    require_ok(archived_snapshot.validate(document->object_id()),
               "archived snapshot should validate");
    require(archived_snapshot.display_name == "MainGraph",
            "archived snapshot should preserve the original display name");
    require(archived_snapshot.graph != nullptr,
            "archived snapshot should preserve its graph clone");
    require(archived_snapshot.graph->find_node(viewer_a_id) != nullptr,
            "archived snapshot should retain removed nodes");
    require(archived_snapshot.graph->find_node(viewer_b_id) != nullptr,
            "archived snapshot should retain the archived output node");
    require(archived_snapshot.output_node_id == viewer_b_id,
            "archived snapshot should preserve the archived output node id");

    const auto* archived_solid = archived_snapshot.graph->find_node(solid_id);
    require(archived_solid != nullptr,
            "archived snapshot should retain the archived solid node");
    require_float_close(node_float_value(*archived_solid, "color_g"),
                        0.0f,
                        1e-6f,
                        "archived solid color_g should preserve the archived value");

    const auto current_snapshot = document->current_version_snapshot();
    require(current_snapshot.graph != nullptr,
            "current snapshot should preserve a graph clone");
    require(current_snapshot.display_name == "MainGraphV2",
            "current snapshot should reflect the updated display name");
    require(current_snapshot.graph->find_node(viewer_a_id) == nullptr,
            "current snapshot should not include removed nodes");
    const auto* current_solid = current_snapshot.graph->find_node(solid_id);
    require(current_solid != nullptr,
            "current snapshot should retain the current solid node");
    require_float_close(node_float_value(*current_solid, "color_g"),
                        0.5f,
                        1e-6f,
                        "current solid color_g should reflect the live value");

    require(documents.find(document->object_id()) == document,
            "registry should find the live graph document");
    require(documents.all_documents().size() == 1,
            "registry should report the created graph document");
    require_ok(documents.remove(document->object_id()),
               "registry removal should succeed");
    require(documents.find(document->object_id()) == nullptr,
            "removed graph document should no longer be discoverable");
}

} // namespace

int main() {
    assert_graph_document_versioning();
    std::cout << "graph_document_smoke_ok" << std::endl;
    return 0;
}
