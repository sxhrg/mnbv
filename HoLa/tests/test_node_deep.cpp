// tests/test_node_deep.cpp - Deep tests for node registry, serializer, evaluator
#include "test_framework.h"
#include "hola/node/node.h"
#include "hola/node/graph.h"
#include "hola/node/node_registry.h"
#include "hola/node/node_serializer.h"
#include "hola/node/node_evaluator.h"
#include "hola/core/cancel_token.h"

using namespace hola;

// ============================================================
// NodeRegistry tests
// ============================================================

TEST(node_registry_builtin_registration) {
    auto& reg = NodeRegistry::instance();
    reg.clear();
    register_builtin_nodes();

    ASSERT_TRUE(reg.type_count() >= 16);
    ASSERT_TRUE(reg.has_type("source.solid"));
    ASSERT_TRUE(reg.has_type("source.gradient"));
    ASSERT_TRUE(reg.has_type("filter.blur.gaussian"));
    ASSERT_TRUE(reg.has_type("filter.blur.box"));
    ASSERT_TRUE(reg.has_type("filter.sharpen"));
    ASSERT_TRUE(reg.has_type("color.brightness_contrast"));
    ASSERT_TRUE(reg.has_type("color.hsl"));
    ASSERT_TRUE(reg.has_type("color.levels"));
    ASSERT_TRUE(reg.has_type("color.exposure"));
    ASSERT_TRUE(reg.has_type("transform.translate"));
    ASSERT_TRUE(reg.has_type("transform.scale"));
    ASSERT_TRUE(reg.has_type("transform.rotate"));
    ASSERT_TRUE(reg.has_type("blend.normal"));
    ASSERT_TRUE(reg.has_type("blend.multiply"));
    ASSERT_TRUE(reg.has_type("blend.screen"));
    ASSERT_TRUE(reg.has_type("output.viewer"));
    ASSERT_TRUE(!reg.has_type("nonexistent.type"));
    return true;
}

TEST(node_registry_create_by_type_id) {
    auto& reg = NodeRegistry::instance();
    reg.clear();
    register_builtin_nodes();

    auto result = reg.create("source.solid");
    ASSERT_TRUE(result.ok());
    auto node = result.value();
    ASSERT_TRUE(node != nullptr);
    ASSERT_EQ(node->id(), "source.solid");

    auto fail = reg.create("does.not.exist");
    ASSERT_TRUE(!fail.ok());
    return true;
}

TEST(node_registry_find_type_info) {
    auto& reg = NodeRegistry::instance();
    reg.clear();
    register_builtin_nodes();

    auto* info = reg.find_type("filter.blur.gaussian");
    ASSERT_TRUE(info != nullptr);
    ASSERT_EQ(info->type_id, "filter.blur.gaussian");
    ASSERT_EQ(info->display_name, "Gaussian Blur");
    ASSERT_EQ(info->category, "Filter");
    ASSERT_TRUE(!info->description.empty());
    ASSERT_TRUE(!info->tags.empty());
    ASSERT_TRUE(!info->inputs.empty());
    ASSERT_TRUE(!info->outputs.empty());
    ASSERT_TRUE(!info->parameters.empty());

    ASSERT_TRUE(reg.find_type("nonexistent") == nullptr);
    return true;
}

TEST(node_registry_scale_exposes_pivot_params) {
    auto& reg = NodeRegistry::instance();
    reg.clear();
    register_builtin_nodes();

    auto* info = reg.find_type("transform.scale");
    ASSERT_TRUE(info != nullptr);

    bool has_center_x = false;
    bool has_center_y = false;
    for (const auto& param : info->parameters) {
        if (param.name == "center_x") has_center_x = true;
        if (param.name == "center_y") has_center_y = true;
    }

    ASSERT_TRUE(has_center_x);
    ASSERT_TRUE(has_center_y);
    return true;
}

TEST(node_registry_categories) {
    auto& reg = NodeRegistry::instance();
    reg.clear();
    register_builtin_nodes();

    auto cats = reg.categories();
    ASSERT_TRUE(cats.size() >= 5); // Source, Filter, Color, Transform, Blend, Output

    // Check that expected categories exist
    bool has_source = false, has_filter = false, has_color = false;
    bool has_transform = false, has_blend = false, has_output = false;
    for (auto& c : cats) {
        if (c == "Source") has_source = true;
        if (c == "Filter") has_filter = true;
        if (c == "Color") has_color = true;
        if (c == "Transform") has_transform = true;
        if (c == "Blend") has_blend = true;
        if (c == "Output") has_output = true;
    }
    ASSERT_TRUE(has_source);
    ASSERT_TRUE(has_filter);
    ASSERT_TRUE(has_color);
    ASSERT_TRUE(has_transform);
    ASSERT_TRUE(has_blend);
    ASSERT_TRUE(has_output);
    return true;
}

TEST(node_registry_types_in_category) {
    auto& reg = NodeRegistry::instance();
    reg.clear();
    register_builtin_nodes();

    auto filters = reg.types_in_category("Filter");
    ASSERT_TRUE(filters.size() >= 3); // gaussian, box, sharpen

    auto blends = reg.types_in_category("Blend");
    ASSERT_TRUE(blends.size() >= 3); // normal, multiply, screen

    auto empty = reg.types_in_category("NonexistentCategory");
    ASSERT_EQ(empty.size(), 0u);
    return true;
}

TEST(node_registry_search) {
    auto& reg = NodeRegistry::instance();
    reg.clear();
    register_builtin_nodes();

    auto results = reg.search("blur");
    ASSERT_TRUE(results.size() >= 2); // gaussian blur, box blur

    auto results2 = reg.search("Gaussian");
    ASSERT_TRUE(results2.size() >= 1);

    auto results3 = reg.search("zzzznotfound");
    ASSERT_EQ(results3.size(), 0u);
    return true;
}

TEST(node_registry_all_types) {
    auto& reg = NodeRegistry::instance();
    reg.clear();
    register_builtin_nodes();

    auto all = reg.all_types();
    ASSERT_EQ(static_cast<i32>(all.size()), reg.type_count());
    return true;
}

TEST(node_registry_clear) {
    auto& reg = NodeRegistry::instance();
    reg.clear();
    ASSERT_EQ(reg.type_count(), 0);
    ASSERT_TRUE(!reg.has_type("source.solid"));

    register_builtin_nodes();
    ASSERT_TRUE(reg.type_count() > 0);
    return true;
}

// ============================================================
// NodeSerializer tests
// ============================================================

TEST(node_serializer_empty_graph) {
    auto& reg = NodeRegistry::instance();
    reg.clear();
    register_builtin_nodes();

    NodeGraph graph;
    auto json_result = serialize_graph(graph);
    ASSERT_TRUE(json_result.ok());
    auto& json = json_result.value();
    ASSERT_TRUE(!json.empty());

    // Deserialize back
    auto graph_result = deserialize_graph(json);
    ASSERT_TRUE(graph_result.ok());
    auto& restored = graph_result.value();
    ASSERT_EQ(restored->nodes().size(), 0u);
    ASSERT_TRUE(restored->output() == nullptr);
    return true;
}

TEST(node_serializer_graph_with_nodes) {
    auto& reg = NodeRegistry::instance();
    reg.clear();
    register_builtin_nodes();

    NodeGraph graph;
    auto solid = reg.create("source.solid").value();
    solid->set_value("color_r", NodeValue(ValueType::Float, 0.5f));
    solid->set_value("color_g", NodeValue(ValueType::Float, 0.3f));
    auto blur = reg.create("filter.blur.gaussian").value();
    blur->set_value("sigma", NodeValue(ValueType::Float, 5.0f));
    auto viewer = reg.create("output.viewer").value();

    graph.add_node(solid);
    graph.add_node(blur);
    graph.add_node(viewer);

    Node::connect(solid.get(), blur.get(), "input");
    Node::connect(blur.get(), viewer.get(), "input");
    graph.set_output(viewer.get());

    auto json_result = serialize_graph(graph);
    ASSERT_TRUE(json_result.ok());
    auto& json = json_result.value();
    ASSERT_TRUE(!json.empty());
    return true;
}

TEST(node_serializer_roundtrip) {
    auto& reg = NodeRegistry::instance();
    reg.clear();
    register_builtin_nodes();

    // Build a graph
    NodeGraph graph;
    auto solid = reg.create("source.solid").value();
    solid->set_value("color_r", NodeValue(ValueType::Float, 0.8f));
    auto blur = reg.create("filter.blur.gaussian").value();
    blur->set_value("sigma", NodeValue(ValueType::Float, 7.0f));
    auto viewer = reg.create("output.viewer").value();

    graph.add_node(solid);
    graph.add_node(blur);
    graph.add_node(viewer);

    Node::connect(solid.get(), blur.get(), "input");
    Node::connect(blur.get(), viewer.get(), "input");
    graph.set_output(viewer.get());

    // Serialize
    auto json_result = serialize_graph(graph);
    ASSERT_TRUE(json_result.ok());

    // Deserialize
    auto restored_result = deserialize_graph(json_result.value());
    ASSERT_TRUE(restored_result.ok());
    auto& restored = restored_result.value();

    // Verify structure
    ASSERT_EQ(restored->nodes().size(), 3u);
    ASSERT_TRUE(restored->output() != nullptr);
    ASSERT_TRUE(restored->validate());

    // Verify stable IDs were preserved
    auto* r_solid = restored->find_node(solid->stable_id());
    auto* r_blur = restored->find_node(blur->stable_id());
    auto* r_viewer = restored->find_node(viewer->stable_id());
    ASSERT_TRUE(r_solid != nullptr);
    ASSERT_TRUE(r_blur != nullptr);
    ASSERT_TRUE(r_viewer != nullptr);

    // Verify connections restored
    ASSERT_TRUE(r_blur->input_connection("input") == r_solid);
    ASSERT_TRUE(r_viewer->input_connection("input") == r_blur);

    // Verify output node
    ASSERT_EQ(restored->output()->stable_id(), viewer->stable_id());

    // Verify topological order
    auto order = restored->topological_order();
    ASSERT_EQ(order.size(), 3u);
    return true;
}

TEST(node_serializer_preserves_values) {
    auto& reg = NodeRegistry::instance();
    reg.clear();
    register_builtin_nodes();

    NodeGraph graph;
    auto solid = reg.create("source.solid").value();
    solid->set_value("color_r", NodeValue(ValueType::Float, 0.25f));
    solid->set_value("color_g", NodeValue(ValueType::Float, 0.5f));
    solid->set_value("color_b", NodeValue(ValueType::Float, 0.75f));
    graph.add_node(solid);

    auto json = serialize_graph(graph);
    ASSERT_TRUE(json.ok());

    auto restored = deserialize_graph(json.value());
    ASSERT_TRUE(restored.ok());

    auto* r_solid = restored.value()->find_node(solid->stable_id());
    ASSERT_TRUE(r_solid != nullptr);

    // Float values should survive round-trip (with some tolerance for JSON precision)
    auto rv = r_solid->get_value("color_r");
    ASSERT_TRUE(!rv.is_null());
    return true;
}

// ============================================================
// NodeEvaluator tests
// ============================================================

TEST(node_evaluator_solid_source) {
    auto& reg = NodeRegistry::instance();
    reg.clear();
    register_builtin_nodes();

    NodeGraph graph;
    auto solid = reg.create("source.solid").value();
    solid->set_value("color_r", NodeValue(ValueType::Float, 1.0f));
    solid->set_value("color_g", NodeValue(ValueType::Float, 0.0f));
    solid->set_value("color_b", NodeValue(ValueType::Float, 0.0f));
    solid->set_value("color_a", NodeValue(ValueType::Float, 1.0f));
    graph.add_node(solid);

    NodeEvaluator evaluator(graph);
    evaluator.set_resolution(64, 64); // Small for testing

    auto result = evaluator.evaluate(0);
    ASSERT_TRUE(result.ok());
    ASSERT_TRUE(result.value().image != nullptr);
    ASSERT_EQ(result.value().image->width(), 64);
    ASSERT_EQ(result.value().image->height(), 64);

    // Check that the image is red (RGBA8: R=255, G=0, B=0, A=255)
    const u8* pixel = result.value().image->data();
    ASSERT_EQ(pixel[0], 255); // R
    ASSERT_EQ(pixel[1], 0);   // G
    ASSERT_EQ(pixel[2], 0);   // B
    ASSERT_EQ(pixel[3], 255); // A
    return true;
}

TEST(node_evaluator_blur_chain) {
    auto& reg = NodeRegistry::instance();
    reg.clear();
    register_builtin_nodes();

    NodeGraph graph;
    auto solid = reg.create("source.solid").value();
    solid->set_value("color_r", NodeValue(ValueType::Float, 1.0f));
    solid->set_value("color_g", NodeValue(ValueType::Float, 1.0f));
    solid->set_value("color_b", NodeValue(ValueType::Float, 1.0f));
    auto blur = reg.create("filter.blur.gaussian").value();
    blur->set_value("sigma", NodeValue(ValueType::Float, 2.0f));
    auto viewer = reg.create("output.viewer").value();

    graph.add_node(solid);
    graph.add_node(blur);
    graph.add_node(viewer);

    Node::connect(solid.get(), blur.get(), "input");
    Node::connect(blur.get(), viewer.get(), "input");
    graph.set_output(viewer.get());

    NodeEvaluator evaluator(graph);
    evaluator.set_resolution(32, 32);

    // Evaluate the output node (index 2)
    auto result = evaluator.evaluate(2);
    ASSERT_TRUE(result.ok());
    ASSERT_TRUE(result.value().image != nullptr);
    ASSERT_EQ(result.value().image->width(), 32);
    ASSERT_EQ(result.value().image->height(), 32);
    return true;
}

TEST(node_evaluator_evaluate_all) {
    auto& reg = NodeRegistry::instance();
    reg.clear();
    register_builtin_nodes();

    NodeGraph graph;
    auto solid = reg.create("source.solid").value();
    auto viewer = reg.create("output.viewer").value();
    graph.add_node(solid);
    graph.add_node(viewer);
    Node::connect(solid.get(), viewer.get(), "input");
    graph.set_output(viewer.get());

    NodeEvaluator evaluator(graph);
    evaluator.set_resolution(16, 16);

    auto result = evaluator.evaluate_all();
    ASSERT_TRUE(result.ok());
    auto& all = result.value();
    ASSERT_TRUE(all.size() >= 2);
    return true;
}

TEST(node_evaluator_invalidate_cache) {
    auto& reg = NodeRegistry::instance();
    reg.clear();
    register_builtin_nodes();

    NodeGraph graph;
    auto solid = reg.create("source.solid").value();
    solid->set_value("color_r", NodeValue(ValueType::Float, 1.0f));
    graph.add_node(solid);

    NodeEvaluator evaluator(graph);
    evaluator.set_resolution(8, 8);

    // First evaluation
    auto r1 = evaluator.evaluate(0);
    ASSERT_TRUE(r1.ok());
    ASSERT_TRUE(r1.value().image != nullptr);

    // Invalidate and re-evaluate
    evaluator.invalidate(0);
    solid->set_value("color_r", NodeValue(ValueType::Float, 0.0f));

    auto r2 = evaluator.evaluate(0);
    ASSERT_TRUE(r2.ok());
    ASSERT_TRUE(r2.value().image != nullptr);
    return true;
}

TEST(node_evaluator_clear_cache) {
    auto& reg = NodeRegistry::instance();
    reg.clear();
    register_builtin_nodes();

    NodeGraph graph;
    auto solid = reg.create("source.solid").value();
    graph.add_node(solid);

    NodeEvaluator evaluator(graph);
    evaluator.set_resolution(8, 8);

    auto r1 = evaluator.evaluate(0);
    ASSERT_TRUE(r1.ok());

    evaluator.clear_cache();

    // Should re-evaluate successfully after cache clear
    auto r2 = evaluator.evaluate(0);
    ASSERT_TRUE(r2.ok());
    ASSERT_TRUE(r2.value().image != nullptr);
    return true;
}

TEST(node_evaluator_set_time) {
    auto& reg = NodeRegistry::instance();
    reg.clear();
    register_builtin_nodes();

    NodeGraph graph;
    auto solid = reg.create("source.solid").value();
    graph.add_node(solid);

    NodeEvaluator evaluator(graph);
    evaluator.set_resolution(8, 8);

    auto r1 = evaluator.evaluate(0);
    ASSERT_TRUE(r1.ok());

    // Changing time should clear cache
    evaluator.set_time(1.0);

    auto r2 = evaluator.evaluate(0);
    ASSERT_TRUE(r2.ok());
    ASSERT_TRUE(r2.value().image != nullptr);
    return true;
}

TEST(node_evaluator_cancel) {
    auto& reg = NodeRegistry::instance();
    reg.clear();
    register_builtin_nodes();

    NodeGraph graph;
    auto solid = reg.create("source.solid").value();
    graph.add_node(solid);

    NodeEvaluator evaluator(graph);
    evaluator.set_resolution(8, 8);

    // Pre-cancelled token
    auto token = std::make_shared<CancelToken>();
    token->cancel();

    auto result = evaluator.evaluate(0, token);
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(node_evaluator_gradient_source) {
    auto& reg = NodeRegistry::instance();
    reg.clear();
    register_builtin_nodes();

    NodeGraph graph;
    auto grad = reg.create("source.gradient").value();
    grad->set_value("start_r", NodeValue(ValueType::Float, 0.0f));
    grad->set_value("start_g", NodeValue(ValueType::Float, 0.0f));
    grad->set_value("start_b", NodeValue(ValueType::Float, 0.0f));
    grad->set_value("end_r", NodeValue(ValueType::Float, 1.0f));
    grad->set_value("end_g", NodeValue(ValueType::Float, 1.0f));
    grad->set_value("end_b", NodeValue(ValueType::Float, 1.0f));
    graph.add_node(grad);

    NodeEvaluator evaluator(graph);
    evaluator.set_resolution(16, 16);

    auto result = evaluator.evaluate(0);
    ASSERT_TRUE(result.ok());
    auto& img = result.value().image;
    ASSERT_TRUE(img != nullptr);
    ASSERT_EQ(img->width(), 16);
    ASSERT_EQ(img->height(), 16);

    // Top row should be dark, bottom row should be bright
    const u8* top = img->row(0);
    const u8* bot = img->row(15);
    ASSERT_TRUE(bot[0] > top[0]); // R increases top to bottom
    return true;
}

TEST(node_evaluator_gradient_angle_rotates_ramp) {
    auto& reg = NodeRegistry::instance();
    reg.clear();
    register_builtin_nodes();

    NodeGraph graph;
    auto grad = reg.create("source.gradient").value();
    grad->set_value("start_r", NodeValue(ValueType::Float, 0.0f));
    grad->set_value("start_g", NodeValue(ValueType::Float, 0.0f));
    grad->set_value("start_b", NodeValue(ValueType::Float, 0.0f));
    grad->set_value("end_r", NodeValue(ValueType::Float, 1.0f));
    grad->set_value("end_g", NodeValue(ValueType::Float, 1.0f));
    grad->set_value("end_b", NodeValue(ValueType::Float, 1.0f));
    grad->set_value("angle", NodeValue(ValueType::Float, 90.0f));
    graph.add_node(grad);

    NodeEvaluator evaluator(graph);
    evaluator.set_resolution(8, 8);

    auto result = evaluator.evaluate(0);
    ASSERT_TRUE(result.ok());
    ASSERT_TRUE(result.value().image != nullptr);

    const u8* top_left = result.value().image->row(0);
    const u8* bottom_left = result.value().image->row(7);
    const u8* top_right = result.value().image->row(0) + 7 * 4;

    ASSERT_TRUE(std::abs(static_cast<i32>(top_left[0]) - static_cast<i32>(bottom_left[0])) <= 1);
    ASSERT_TRUE(top_right[0] > top_left[0]);
    ASSERT_EQ(top_right[3], 255);
    return true;
}

TEST(node_evaluator_translate_node_moves_pixels) {
    auto& reg = NodeRegistry::instance();
    reg.clear();
    register_builtin_nodes();

    NodeGraph graph;
    auto gradient = reg.create("source.gradient").value();
    gradient->set_value("start_r", NodeValue(ValueType::Float, 0.0f));
    gradient->set_value("start_g", NodeValue(ValueType::Float, 0.0f));
    gradient->set_value("start_b", NodeValue(ValueType::Float, 0.0f));
    gradient->set_value("end_r", NodeValue(ValueType::Float, 1.0f));
    gradient->set_value("end_g", NodeValue(ValueType::Float, 1.0f));
    gradient->set_value("end_b", NodeValue(ValueType::Float, 1.0f));
    auto translate = reg.create("transform.translate").value();
    translate->set_value("x", NodeValue(ValueType::Float, 0.0f));
    translate->set_value("y", NodeValue(ValueType::Float, 2.0f));

    graph.add_node(gradient);
    graph.add_node(translate);
    Node::connect(gradient.get(), translate.get(), "input");

    NodeEvaluator evaluator(graph);
    evaluator.set_resolution(8, 8);

    auto result = evaluator.evaluate(1);
    ASSERT_TRUE(result.ok());
    ASSERT_TRUE(result.value().image != nullptr);

    const u8* top = result.value().image->row(0);
    const u8* shifted = result.value().image->row(2);
    ASSERT_EQ(top[3], 0);
    ASSERT_EQ(shifted[0], 0);
    ASSERT_EQ(shifted[3], 255);
    return true;
}

TEST(node_evaluator_scale_node_shrinks_image) {
    auto& reg = NodeRegistry::instance();
    reg.clear();
    register_builtin_nodes();

    NodeGraph graph;
    auto solid = reg.create("source.solid").value();
    solid->set_value("color_r", NodeValue(ValueType::Float, 1.0f));
    solid->set_value("color_g", NodeValue(ValueType::Float, 1.0f));
    solid->set_value("color_b", NodeValue(ValueType::Float, 1.0f));
    solid->set_value("color_a", NodeValue(ValueType::Float, 1.0f));
    auto scale = reg.create("transform.scale").value();
    scale->set_value("scale_x", NodeValue(ValueType::Float, 0.5f));

    graph.add_node(solid);
    graph.add_node(scale);
    Node::connect(solid.get(), scale.get(), "input");

    NodeEvaluator evaluator(graph);
    evaluator.set_resolution(8, 8);

    auto result = evaluator.evaluate(1);
    ASSERT_TRUE(result.ok());
    ASSERT_TRUE(result.value().image != nullptr);

    const u8* corner = result.value().image->row(0);
    const u8* center = result.value().image->row(4) + 4 * 4;
    ASSERT_EQ(corner[3], 0);
    ASSERT_EQ(center[0], 255);
    ASSERT_EQ(center[3], 255);
    return true;
}

TEST(node_evaluator_scale_node_supports_custom_pivot) {
    auto& reg = NodeRegistry::instance();
    reg.clear();
    register_builtin_nodes();

    NodeGraph graph;
    auto solid = reg.create("source.solid").value();
    solid->set_value("color_r", NodeValue(ValueType::Float, 1.0f));
    solid->set_value("color_g", NodeValue(ValueType::Float, 1.0f));
    solid->set_value("color_b", NodeValue(ValueType::Float, 1.0f));
    solid->set_value("color_a", NodeValue(ValueType::Float, 1.0f));
    auto scale = reg.create("transform.scale").value();
    scale->set_value("scale_x", NodeValue(ValueType::Float, 0.5f));
    scale->set_value("scale_y", NodeValue(ValueType::Float, 0.5f));
    scale->set_value("uniform", NodeValue(ValueType::Bool, false));
    scale->set_value("center_x", NodeValue(ValueType::Float, 0.0f));
    scale->set_value("center_y", NodeValue(ValueType::Float, 0.0f));

    graph.add_node(solid);
    graph.add_node(scale);
    Node::connect(solid.get(), scale.get(), "input");

    NodeEvaluator evaluator(graph);
    evaluator.set_resolution(8, 8);

    auto result = evaluator.evaluate(1);
    ASSERT_TRUE(result.ok());
    ASSERT_TRUE(result.value().image != nullptr);

    const u8* top_left = result.value().image->row(0);
    const u8* bottom_right = result.value().image->row(7) + 7 * 4;
    ASSERT_EQ(top_left[0], 255);
    ASSERT_EQ(top_left[3], 255);
    ASSERT_EQ(bottom_right[3], 0);
    return true;
}

TEST(node_evaluator_rotate_node_reorients_image) {
    auto& reg = NodeRegistry::instance();
    reg.clear();
    register_builtin_nodes();

    NodeGraph graph;
    auto gradient = reg.create("source.gradient").value();
    gradient->set_value("start_r", NodeValue(ValueType::Float, 0.0f));
    gradient->set_value("start_g", NodeValue(ValueType::Float, 0.0f));
    gradient->set_value("start_b", NodeValue(ValueType::Float, 0.0f));
    gradient->set_value("end_r", NodeValue(ValueType::Float, 1.0f));
    gradient->set_value("end_g", NodeValue(ValueType::Float, 1.0f));
    gradient->set_value("end_b", NodeValue(ValueType::Float, 1.0f));
    auto rotate = reg.create("transform.rotate").value();
    rotate->set_value("angle", NodeValue(ValueType::Float, 180.0f));

    graph.add_node(gradient);
    graph.add_node(rotate);
    Node::connect(gradient.get(), rotate.get(), "input");

    NodeEvaluator evaluator(graph);
    evaluator.set_resolution(8, 8);

    auto result = evaluator.evaluate(1);
    ASSERT_TRUE(result.ok());
    ASSERT_TRUE(result.value().image != nullptr);

    const u8* top = result.value().image->row(0);
    const u8* bottom = result.value().image->row(7);
    ASSERT_TRUE(top[0] > bottom[0]);
    ASSERT_EQ(top[3], 255);
    ASSERT_EQ(bottom[3], 255);
    return true;
}
