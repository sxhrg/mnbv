// tests/test_shader_ir.cpp - 着色器中间表达测试
#include "test_framework.h"

#include "hola/gpu/shader_ir.h"

#include <string>

using namespace hola;
using namespace hola::gpu;

// ============================================================
// ShaderIR 构建测试
// ============================================================

TEST(shader_ir_basic_construction) {
    ShaderIR ir("test_vert", ShaderStage::Vertex);
    ASSERT_EQ(ir.name(), std::string("test_vert"));
    ASSERT_EQ(ir.stage(), ShaderStage::Vertex);
    ASSERT_TRUE(ir.inputs().empty());
    ASSERT_TRUE(ir.outputs().empty());
    ASSERT_TRUE(ir.uniforms().empty());
    return true;
}

TEST(shader_ir_set_source_code) {
    ShaderIR ir("my_shader", ShaderStage::Fragment);
    ir.set_source_code("void main() {}");
    ASSERT_EQ(ir.source_code(), std::string("void main() {}"));
    return true;
}

TEST(shader_ir_chain_add_params) {
    ShaderIR ir("chain_test", ShaderStage::Vertex);
    ir.add_input({"position", DataType::Vec3, 0, 0})
      .add_input({"texcoord", DataType::Vec2, 1, 0})
      .add_output({"frag_color", DataType::Vec4, 0, 0})
      .add_uniform({"mvp", DataType::Mat4, 0, 0});

    ASSERT_EQ(static_cast<i32>(ir.inputs().size()), 2);
    ASSERT_EQ(static_cast<i32>(ir.outputs().size()), 1);
    ASSERT_EQ(static_cast<i32>(ir.uniforms().size()), 1);
    return true;
}

TEST(shader_ir_find_param_in_inputs) {
    ShaderIR ir("find_test", ShaderStage::Vertex);
    ir.add_input({"position", DataType::Vec3, 0, 0});
    ir.add_output({"color", DataType::Vec4, 0, 0});
    ir.add_uniform({"time", DataType::Float, 0, 1});

    auto* p = ir.find_param("position");
    ASSERT_TRUE(p != nullptr);
    ASSERT_EQ(p->type, DataType::Vec3);
    return true;
}

TEST(shader_ir_find_param_in_outputs) {
    ShaderIR ir("find_test2", ShaderStage::Fragment);
    ir.add_output({"frag_out", DataType::Vec4, 0, 0});

    auto* p = ir.find_param("frag_out");
    ASSERT_TRUE(p != nullptr);
    ASSERT_EQ(p->type, DataType::Vec4);
    return true;
}

TEST(shader_ir_find_param_in_uniforms) {
    ShaderIR ir("find_test3", ShaderStage::Compute);
    ir.add_uniform({"buffer_size", DataType::Int, 0, 0});

    auto* p = ir.find_param("buffer_size");
    ASSERT_TRUE(p != nullptr);
    ASSERT_EQ(p->type, DataType::Int);
    return true;
}

TEST(shader_ir_find_param_not_found) {
    ShaderIR ir("find_test4", ShaderStage::Vertex);
    ir.add_input({"position", DataType::Vec3, 0, 0});

    auto* p = ir.find_param("nonexistent");
    ASSERT_TRUE(p == nullptr);
    return true;
}

// ============================================================
// ShaderIR validate 测试
// ============================================================

TEST(shader_ir_validate_ok) {
    ShaderIR ir("valid_shader", ShaderStage::Vertex);
    ir.add_input({"position", DataType::Vec3, 0, 0});
    ir.add_input({"normal", DataType::Vec3, 1, 0});
    ir.add_output({"color", DataType::Vec4, 0, 0});
    ir.add_uniform({"mvp", DataType::Mat4, 0, 0});

    auto s = ir.validate();
    ASSERT_TRUE(s.ok());
    return true;
}

TEST(shader_ir_validate_empty_name) {
    ShaderIR ir("", ShaderStage::Vertex);
    auto s = ir.validate();
    ASSERT_TRUE(!s.ok());
    ASSERT_EQ(s.code(), StatusCode::InvalidArgument);
    return true;
}

TEST(shader_ir_validate_empty_param_name) {
    ShaderIR ir("bad_param", ShaderStage::Vertex);
    ir.add_input({"", DataType::Vec3, 0, 0});
    auto s = ir.validate();
    ASSERT_TRUE(!s.ok());
    ASSERT_EQ(s.code(), StatusCode::InvalidArgument);
    return true;
}

TEST(shader_ir_validate_binding_conflict_inputs) {
    ShaderIR ir("conflict_test", ShaderStage::Vertex);
    ir.add_input({"a", DataType::Vec3, 0, 0});
    ir.add_input({"b", DataType::Vec2, 0, 0}); // same set=0, binding=0
    auto s = ir.validate();
    ASSERT_TRUE(!s.ok());
    ASSERT_EQ(s.code(), StatusCode::AlreadyExists);
    return true;
}

TEST(shader_ir_validate_binding_conflict_uniforms) {
    ShaderIR ir("conflict_uni", ShaderStage::Fragment);
    ir.add_uniform({"tex1", DataType::Sampler2D, 0, 1});
    ir.add_uniform({"tex2", DataType::Sampler2D, 0, 1}); // same set=1, binding=0
    auto s = ir.validate();
    ASSERT_TRUE(!s.ok());
    return true;
}

TEST(shader_ir_validate_different_sets_ok) {
    ShaderIR ir("diff_sets", ShaderStage::Fragment);
    ir.add_uniform({"a", DataType::Float, 0, 0});
    ir.add_uniform({"b", DataType::Float, 0, 1}); // same binding, different set
    auto s = ir.validate();
    ASSERT_TRUE(s.ok());
    return true;
}

TEST(shader_ir_validate_no_params_ok) {
    ShaderIR ir("empty_shader", ShaderStage::Compute);
    auto s = ir.validate();
    ASSERT_TRUE(s.ok());
    return true;
}

// ============================================================
// ShaderIRLibrary 测试
// ============================================================

TEST(shader_ir_library_register_and_find) {
    auto& lib = ShaderIRLibrary::instance();
    lib.clear();

    ShaderIR ir("lib_test_vert", ShaderStage::Vertex);
    ir.add_input({"pos", DataType::Vec3, 0, 0});
    auto s = lib.register_shader(std::move(ir));
    ASSERT_TRUE(s.ok());

    auto* found = lib.find("lib_test_vert");
    ASSERT_TRUE(found != nullptr);
    ASSERT_EQ(found->stage(), ShaderStage::Vertex);
    ASSERT_EQ(static_cast<i32>(found->inputs().size()), 1);
    return true;
}

TEST(shader_ir_library_find_not_found) {
    auto& lib = ShaderIRLibrary::instance();
    lib.clear();

    auto* found = lib.find("nonexistent");
    ASSERT_TRUE(found == nullptr);
    return true;
}

TEST(shader_ir_library_reject_duplicate) {
    auto& lib = ShaderIRLibrary::instance();
    lib.clear();

    ShaderIR ir1("dup_shader", ShaderStage::Fragment);
    ShaderIR ir2("dup_shader", ShaderStage::Compute);
    auto s1 = lib.register_shader(std::move(ir1));
    ASSERT_TRUE(s1.ok());
    auto s2 = lib.register_shader(std::move(ir2));
    ASSERT_TRUE(!s2.ok());
    ASSERT_EQ(s2.code(), StatusCode::AlreadyExists);
    return true;
}

TEST(shader_ir_library_reject_invalid) {
    auto& lib = ShaderIRLibrary::instance();
    lib.clear();

    ShaderIR ir("", ShaderStage::Vertex); // empty name
    auto s = lib.register_shader(std::move(ir));
    ASSERT_TRUE(!s.ok());
    ASSERT_EQ(lib.size(), 0);
    return true;
}

TEST(shader_ir_library_enumerate) {
    auto& lib = ShaderIRLibrary::instance();
    lib.clear();

    ShaderIR ir1("enum_a", ShaderStage::Vertex);
    ShaderIR ir2("enum_b", ShaderStage::Fragment);
    ShaderIR ir3("enum_c", ShaderStage::Compute);
    lib.register_shader(std::move(ir1));
    lib.register_shader(std::move(ir2));
    lib.register_shader(std::move(ir3));

    ASSERT_EQ(lib.size(), 3);
    auto all = lib.enumerate();
    ASSERT_EQ(static_cast<i32>(all.size()), 3);
    return true;
}

TEST(shader_ir_library_clear) {
    auto& lib = ShaderIRLibrary::instance();
    lib.clear();

    ShaderIR ir("clear_test", ShaderStage::Vertex);
    lib.register_shader(std::move(ir));
    ASSERT_EQ(lib.size(), 1);

    lib.clear();
    ASSERT_EQ(lib.size(), 0);
    ASSERT_TRUE(lib.find("clear_test") == nullptr);
    return true;
}
