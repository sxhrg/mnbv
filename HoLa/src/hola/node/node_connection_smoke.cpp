#include "hola/node/graph.h"
#include "hola/node/node_registry.h"

#include <cstdlib>
#include <iostream>
#include <memory>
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

template <typename T>
T require_ok(Result<T> result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
    return std::move(result).value();
}

class FloatSourceNode final : public Node {
public:
    std::string id() const override { return "test.float_source"; }
    std::string name() const override { return "Float Source"; }
    std::string category() const override { return "Test"; }
    NodePtr copy() const override { return std::make_shared<FloatSourceNode>(); }
};

void register_test_nodes() {
    NodeTypeInfo info;
    info.type_id = "test.float_source";
    info.display_name = "Float Source";
    info.category = "Test";
    info.description = "Produces a scalar float output for connection validation smoke tests.";
    info.outputs = {{
        "value",
        "Value",
        NodeTypeInfo::PortDef::DataType::Float,
        true,
        {}
    }};

    NodeRegistry::instance().register_type(
        std::move(info),
        []() -> std::shared_ptr<Node> {
            return std::make_shared<FloatSourceNode>();
        });
}

void assert_connection_validation() {
    auto& registry = NodeRegistry::instance();
    registry.clear();
    register_builtin_nodes();
    register_test_nodes();

    NodeGraph graph;

    auto solid = require_ok(registry.create("source.solid"), "creating solid source failed");
    auto blur = require_ok(registry.create("filter.blur.gaussian"), "creating gaussian blur failed");
    auto rotate = require_ok(registry.create("transform.rotate"), "creating rotate node failed");
    auto float_source = require_ok(registry.create("test.float_source"),
                                   "creating float source failed");

    graph.add_node(solid);
    graph.add_node(blur);
    graph.add_node(rotate);
    graph.add_node(float_source);

    auto valid = Node::validate_connection(solid.get(), blur.get(), "input");
    require(valid.ok(), "solid -> blur.input should validate");
    require(Node::connect(solid.get(), blur.get(), "input"),
            "solid -> blur.input should connect");
    require(blur->input_connection("input") == solid.get(),
            "blur input should point at solid source");

    auto not_connectable = Node::validate_connection(solid.get(), blur.get(), "sigma");
    require(!not_connectable.ok(),
            "connecting into a parameter-only input should be rejected");
    require(not_connectable.error().code() == StatusCode::FailedPrecondition,
            "non-connectable input should report failed precondition");

    auto type_mismatch = Node::validate_connection(float_source.get(), blur.get(), "input");
    require(!type_mismatch.ok(), "float source should not connect to image input");
    require(type_mismatch.error().code() == StatusCode::InvalidArgument,
            "type mismatch should report invalid argument");

    require(Node::connect(blur.get(), rotate.get(), "input"),
            "blur -> rotate.input should connect");
    auto cycle = Node::validate_connection(rotate.get(), blur.get(), "input");
    require(!cycle.ok(), "rotate -> blur.input should be rejected as a cycle");
    require(cycle.error().code() == StatusCode::FailedPrecondition,
            "cycle rejection should report failed precondition");
    require(!Node::connect(rotate.get(), blur.get(), "input"),
            "cycle connection should not be applied");
    require(blur->input_connection("input") == solid.get(),
            "invalid cycle attempt must preserve existing blur input connection");
}

} // namespace

int main() {
    assert_connection_validation();
    std::cout << "node_connection_smoke_ok" << std::endl;
    return 0;
}
