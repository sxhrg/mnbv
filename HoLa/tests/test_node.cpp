// tests/test_node.cpp
#include "test_framework.h"
#include "hola/node/node.h"
#include "hola/node/graph.h"

using namespace hola;

// 测试用节点
class TestNode : public Node {
public:
    TestNode(const std::string& name) : name_(name) {
        add_input({"input_a", "Input A", ValueType::Float,
                   NodeValue(ValueType::Float, 0.0f)});
        add_input({"input_b", "Input B", ValueType::Float,
                   NodeValue(ValueType::Float, 0.0f)});
    }

    std::string id()       const override { return "test.node"; }
    std::string name()     const override { return name_; }
    std::string category() const override { return "Test"; }
    NodePtr     copy()     const override { return std::make_shared<TestNode>(name_); }

    void value(const NodeValueTable& input_values,
               const NodeGlobals& globals,
               NodeValueTable& output) const override {
        output.push("_output", NodeValue(ValueType::Float, 42.0f));
    }

private:
    std::string name_;
};

TEST(node_basic) {
    auto node = std::make_shared<TestNode>("MyNode");
    ASSERT_EQ(node->name(), "MyNode");
    ASSERT_EQ(node->id(), "test.node");
    ASSERT_EQ(node->inputs().size(), 2u);
    ASSERT_TRUE(node->find_input("input_a") != nullptr);
    ASSERT_TRUE(node->find_input("nonexistent") == nullptr);
    ASSERT_TRUE(node->instance_id() != 0);  // ID 应该被分配
    return true;
}

TEST(node_unique_ids) {
    auto a = std::make_shared<TestNode>("A");
    auto b = std::make_shared<TestNode>("B");
    ASSERT_TRUE(a->instance_id() != b->instance_id());
    ASSERT_TRUE(!a->stable_id().is_nil());
    ASSERT_TRUE(!b->stable_id().is_nil());
    ASSERT_TRUE(a->stable_id() != b->stable_id());
    return true;
}

TEST(node_graph_find_by_stable_id) {
    NodeGraph graph;
    auto a = std::make_shared<TestNode>("A");
    auto b = std::make_shared<TestNode>("B");

    graph.add_node(a);
    graph.add_node(b);

    ASSERT_TRUE(graph.find_node(a->stable_id()) == a.get());
    ASSERT_TRUE(graph.find_node(b->stable_id()) == b.get());
    ASSERT_TRUE(graph.find_node(StableId{}) == nullptr);
    return true;
}

TEST(node_connection) {
    auto a = std::make_shared<TestNode>("A");
    auto b = std::make_shared<TestNode>("B");

    bool ok = Node::connect(a.get(), b.get(), "input_a");
    ASSERT_TRUE(ok);
    ASSERT_EQ(b->input_connection("input_a"), a.get());
    ASSERT_EQ(a->output_connections().size(), 1u);

    ok = Node::disconnect(b.get(), "input_a");
    ASSERT_TRUE(ok);
    ASSERT_TRUE(b->input_connection("input_a") == nullptr);
    ASSERT_EQ(a->output_connections().size(), 0u);
    return true;
}

TEST(node_graph_basic) {
    NodeGraph graph;

    auto a = std::make_shared<TestNode>("A");
    auto b = std::make_shared<TestNode>("B");
    auto c = std::make_shared<TestNode>("C");

    graph.add_node(a);
    graph.add_node(b);
    graph.add_node(c);
    ASSERT_EQ(graph.nodes().size(), 3u);

    Node::connect(a.get(), b.get(), "input_a");
    Node::connect(b.get(), c.get(), "input_a");
    graph.set_output(c.get());

    ASSERT_TRUE(graph.validate());

    auto order = graph.topological_order();
    ASSERT_EQ(order.size(), 3u);
    return true;
}

TEST(node_graph_remove) {
    NodeGraph graph;
    auto a = std::make_shared<TestNode>("A");
    auto b = std::make_shared<TestNode>("B");

    graph.add_node(a);
    graph.add_node(b);
    Node::connect(a.get(), b.get(), "input_a");

    graph.remove_node(a.get());
    ASSERT_EQ(graph.nodes().size(), 1u);
    ASSERT_TRUE(b->input_connection("input_a") == nullptr);
    return true;
}

TEST(project_copier) {
    NodeGraph graph;
    auto a = std::make_shared<TestNode>("A");
    auto b = std::make_shared<TestNode>("B");
    graph.add_node(a);
    graph.add_node(b);
    Node::connect(a.get(), b.get(), "input_a");
    graph.set_output(b.get());

    ProjectCopier copier;
    copier.set_source(&graph);

    auto* copy_a = copier.get_copy(a.get());
    auto* copy_b = copier.get_copy(b.get());
    ASSERT_TRUE(copy_a != nullptr);
    ASSERT_TRUE(copy_b != nullptr);
    ASSERT_TRUE(copy_a != a.get());
    ASSERT_TRUE(copy_b != b.get());
    ASSERT_EQ(copy_a->stable_id(), a->stable_id());
    ASSERT_EQ(copy_b->stable_id(), b->stable_id());

    ASSERT_TRUE(copy_b->input_connection("input_a") == copy_a);
    return true;
}
