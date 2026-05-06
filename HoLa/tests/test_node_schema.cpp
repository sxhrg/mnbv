// tests/test_node_schema.cpp - NodeSchema构建/端口查找、Registry CRUD
#include "test_framework.h"
#include "hola/expr/node_schema.h"

using namespace hola;
using namespace hola::expr;

TEST(NodeSchema_AddInputOutput) {
    NodeSchema schema;
    schema.type_name = "blur";
    schema.category = "filter";
    schema.description = "Gaussian blur";
    schema.add_input("image", PortType::Image)
          .add_input("radius", PortType::Float, true, "5.0")
          .add_output("result", PortType::Image);

    ASSERT_EQ(static_cast<i32>(schema.ports.size()), 3);
    ASSERT_EQ(schema.inputs().size(), 2u);
    ASSERT_EQ(schema.outputs().size(), 1u);
    return true;
}

TEST(NodeSchema_FindPort) {
    NodeSchema schema;
    schema.type_name = "mix";
    schema.add_input("a", PortType::Float)
          .add_input("b", PortType::Float)
          .add_input("factor", PortType::Float, true, "0.5")
          .add_output("result", PortType::Float);

    auto* p = schema.find_port("factor");
    ASSERT_TRUE(p != nullptr);
    ASSERT_EQ(p->name, "factor");
    ASSERT_EQ(p->type, PortType::Float);
    ASSERT_EQ(p->direction, PortDirection::Input);
    ASSERT_TRUE(p->required);
    ASSERT_EQ(p->default_value, "0.5");

    auto* out = schema.find_port("result");
    ASSERT_TRUE(out != nullptr);
    ASSERT_EQ(out->direction, PortDirection::Output);

    ASSERT_TRUE(schema.find_port("nonexistent") == nullptr);
    return true;
}

TEST(NodeSchema_ChainedBuild) {
    NodeSchema schema;
    schema.type_name = "color_correct";
    schema.category = "color";
    auto& ref = schema.add_input("image", PortType::Image)
                      .add_input("brightness", PortType::Float, true, "1.0")
                      .add_input("contrast", PortType::Float, true, "1.0")
                      .add_output("output", PortType::Image);
    // Chained calls return same schema
    ASSERT_EQ(&ref, &schema);
    ASSERT_EQ(static_cast<i32>(schema.ports.size()), 4);
    return true;
}

TEST(NodeSchema_InputOutputFiltering) {
    NodeSchema schema;
    schema.type_name = "merge";
    schema.add_input("fg", PortType::Image)
          .add_input("bg", PortType::Image)
          .add_input("mask", PortType::Image, false)
          .add_output("result", PortType::Image)
          .add_output("alpha", PortType::Image);

    auto ins = schema.inputs();
    auto outs = schema.outputs();
    ASSERT_EQ(ins.size(), 3u);
    ASSERT_EQ(outs.size(), 2u);

    // Optional port
    ASSERT_TRUE(!ins[2]->required);
    return true;
}

TEST(NodeSchemaRegistry_RegisterAndFind) {
    auto& reg = NodeSchemaRegistry::instance();
    reg.clear();

    NodeSchema s;
    s.type_name = "test_blur";
    s.category = "filter";
    s.add_input("image", PortType::Image)
     .add_output("result", PortType::Image);

    auto st = reg.register_schema(s);
    ASSERT_TRUE(st.ok());

    auto* found = reg.find("test_blur");
    ASSERT_TRUE(found != nullptr);
    ASSERT_EQ(found->type_name, "test_blur");
    ASSERT_EQ(found->category, "filter");

    ASSERT_TRUE(reg.find("nonexistent") == nullptr);
    reg.clear();
    return true;
}

TEST(NodeSchemaRegistry_DuplicateReject) {
    auto& reg = NodeSchemaRegistry::instance();
    reg.clear();

    NodeSchema s;
    s.type_name = "dup_node";
    ASSERT_TRUE(reg.register_schema(s).ok());

    auto st = reg.register_schema(s);
    ASSERT_TRUE(!st.ok());
    ASSERT_EQ(st.code(), StatusCode::AlreadyExists);

    reg.clear();
    return true;
}

TEST(NodeSchemaRegistry_EmptyNameReject) {
    auto& reg = NodeSchemaRegistry::instance();
    reg.clear();

    NodeSchema s;
    s.type_name = "";
    auto st = reg.register_schema(s);
    ASSERT_TRUE(!st.ok());
    ASSERT_EQ(st.code(), StatusCode::InvalidArgument);

    reg.clear();
    return true;
}

TEST(NodeSchemaRegistry_EnumerateAndSize) {
    auto& reg = NodeSchemaRegistry::instance();
    reg.clear();

    ASSERT_EQ(reg.size(), 0);

    NodeSchema s1; s1.type_name = "node_a";
    NodeSchema s2; s2.type_name = "node_b";
    NodeSchema s3; s3.type_name = "node_c";
    reg.register_schema(s1);
    reg.register_schema(s2);
    reg.register_schema(s3);

    ASSERT_EQ(reg.size(), 3);
    auto all = reg.enumerate();
    ASSERT_EQ(static_cast<i32>(all.size()), 3);

    reg.clear();
    ASSERT_EQ(reg.size(), 0);
    return true;
}

TEST(NodeSchema_PortTypes) {
    NodeSchema schema;
    schema.type_name = "multi_type";
    schema.add_input("f", PortType::Float)
          .add_input("i", PortType::Int)
          .add_input("b", PortType::Bool)
          .add_input("s", PortType::String)
          .add_input("c", PortType::Color)
          .add_input("img", PortType::Image)
          .add_input("aud", PortType::Audio)
          .add_input("any", PortType::Any);

    ASSERT_EQ(schema.find_port("f")->type, PortType::Float);
    ASSERT_EQ(schema.find_port("i")->type, PortType::Int);
    ASSERT_EQ(schema.find_port("b")->type, PortType::Bool);
    ASSERT_EQ(schema.find_port("s")->type, PortType::String);
    ASSERT_EQ(schema.find_port("c")->type, PortType::Color);
    ASSERT_EQ(schema.find_port("img")->type, PortType::Image);
    ASSERT_EQ(schema.find_port("aud")->type, PortType::Audio);
    ASSERT_EQ(schema.find_port("any")->type, PortType::Any);
    return true;
}
