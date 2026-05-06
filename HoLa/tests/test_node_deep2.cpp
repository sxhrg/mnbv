// tests/test_node_deep2.cpp - Tests for node clipboard and preset system
#include "test_framework.h"
#include "hola/node/node_clipboard.h"
#include "hola/node/node_presets.h"
#include "hola/node/node_registry.h"
#include "hola/node/graph.h"
#include "hola/node/node.h"

using namespace hola;

// ============================================================
// Helper: ensure builtins are registered
// ============================================================

static void ensure_builtins() {
    auto& reg = NodeRegistry::instance();
    if (!reg.has_type("source.solid")) {
        register_builtin_nodes();
    }
}

// ============================================================
// NodeClipboard tests
// ============================================================

TEST(node_clipboard_copy_and_has_content) {
    ensure_builtins();
    auto& reg = NodeRegistry::instance();
    auto& cb = NodeClipboard::instance();
    cb.clear();

    NodeGraph graph;
    auto n1 = reg.create("source.solid").value();
    auto n2 = reg.create("filter.blur.gaussian").value();
    u64 id1 = n1->instance_id();
    u64 id2 = n2->instance_id();
    Node::connect(n1.get(), n2.get(), n2->inputs()[0].id);
    graph.add_node(std::move(n1));
    graph.add_node(std::move(n2));

    ASSERT_TRUE(!cb.has_content());

    auto result = cb.copy_nodes(graph, {id1, id2});
    ASSERT_TRUE(result.ok());
    ASSERT_TRUE(cb.has_content());
    ASSERT_TRUE(!cb.serialized_data().empty());
    return true;
}

TEST(node_clipboard_clear) {
    auto& cb = NodeClipboard::instance();
    cb.clear();
    ASSERT_TRUE(!cb.has_content());
    return true;
}

TEST(node_clipboard_copy_empty_fails) {
    ensure_builtins();
    auto& cb = NodeClipboard::instance();
    cb.clear();

    NodeGraph graph;
    auto result = cb.copy_nodes(graph, {});
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(node_clipboard_copy_nonexistent_node_fails) {
    ensure_builtins();
    auto& cb = NodeClipboard::instance();
    cb.clear();

    NodeGraph graph;
    auto result = cb.copy_nodes(graph, {99999});
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(node_clipboard_paste_creates_new_nodes) {
    ensure_builtins();
    auto& reg = NodeRegistry::instance();
    auto& cb = NodeClipboard::instance();
    cb.clear();

    // Build source graph
    NodeGraph src_graph;
    auto n1 = reg.create("source.solid").value();
    u64 orig_id = n1->instance_id();
    src_graph.add_node(std::move(n1));

    cb.copy_nodes(src_graph, {orig_id});

    // Paste into a different graph
    NodeGraph dst_graph;
    auto paste_result = cb.paste_nodes(dst_graph);
    ASSERT_TRUE(paste_result.ok());
    ASSERT_EQ(static_cast<int>(paste_result.value().size()), 1);

    // The pasted node should have a different instance_id
    u64 new_id = paste_result.value()[0];
    ASSERT_TRUE(new_id != orig_id);

    // The node should exist in the destination graph
    ASSERT_TRUE(dst_graph.find_node(new_id) != nullptr);
    ASSERT_EQ(dst_graph.find_node(new_id)->id(), std::string("source.solid"));
    return true;
}

TEST(node_clipboard_paste_preserves_connections) {
    ensure_builtins();
    auto& reg = NodeRegistry::instance();
    auto& cb = NodeClipboard::instance();
    cb.clear();

    NodeGraph src_graph;
    auto n1 = reg.create("source.solid").value();
    auto n2 = reg.create("filter.blur.gaussian").value();
    u64 id1 = n1->instance_id();
    u64 id2 = n2->instance_id();

    // Connect n1 -> n2 (first input)
    std::string input_id = n2->inputs()[0].id;
    Node::connect(n1.get(), n2.get(), input_id);

    src_graph.add_node(std::move(n1));
    src_graph.add_node(std::move(n2));

    cb.copy_nodes(src_graph, {id1, id2});

    // Paste into fresh graph
    NodeGraph dst_graph;
    auto paste_result = cb.paste_nodes(dst_graph);
    ASSERT_TRUE(paste_result.ok());
    ASSERT_EQ(static_cast<int>(paste_result.value().size()), 2);

    // Find the pasted blur node and check its connection
    Node* pasted_blur = nullptr;
    Node* pasted_solid = nullptr;
    for (auto& n : dst_graph.nodes()) {
        if (n->id() == "filter.blur.gaussian") pasted_blur = n.get();
        if (n->id() == "source.solid") pasted_solid = n.get();
    }
    ASSERT_TRUE(pasted_blur != nullptr);
    ASSERT_TRUE(pasted_solid != nullptr);

    // The blur node should be connected to the solid node
    Node* connected_src = pasted_blur->input_connection(input_id);
    ASSERT_TRUE(connected_src == pasted_solid);
    return true;
}

TEST(node_clipboard_paste_empty_fails) {
    auto& cb = NodeClipboard::instance();
    cb.clear();

    NodeGraph graph;
    auto result = cb.paste_nodes(graph);
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(node_clipboard_cut_removes_from_source) {
    ensure_builtins();
    auto& reg = NodeRegistry::instance();
    auto& cb = NodeClipboard::instance();
    cb.clear();

    NodeGraph graph;
    auto n1 = reg.create("source.solid").value();
    u64 id1 = n1->instance_id();
    graph.add_node(std::move(n1));

    ASSERT_EQ(static_cast<int>(graph.nodes().size()), 1);

    auto cut_result = cb.cut_nodes(graph, {id1});
    ASSERT_TRUE(cut_result.ok());
    ASSERT_TRUE(cb.has_content());

    // Node should be removed from source graph
    ASSERT_EQ(static_cast<int>(graph.nodes().size()), 0);

    // Should be pasteable
    auto paste_result = cb.paste_nodes(graph);
    ASSERT_TRUE(paste_result.ok());
    ASSERT_EQ(static_cast<int>(graph.nodes().size()), 1);
    return true;
}

TEST(node_clipboard_multiple_paste) {
    ensure_builtins();
    auto& reg = NodeRegistry::instance();
    auto& cb = NodeClipboard::instance();
    cb.clear();

    NodeGraph src_graph;
    auto n1 = reg.create("source.solid").value();
    u64 id1 = n1->instance_id();
    src_graph.add_node(std::move(n1));

    cb.copy_nodes(src_graph, {id1});

    // Paste twice into the same graph
    NodeGraph dst_graph;
    auto p1 = cb.paste_nodes(dst_graph);
    ASSERT_TRUE(p1.ok());
    auto p2 = cb.paste_nodes(dst_graph);
    ASSERT_TRUE(p2.ok());

    // Should have 2 distinct nodes
    ASSERT_EQ(static_cast<int>(dst_graph.nodes().size()), 2);
    ASSERT_TRUE(p1.value()[0] != p2.value()[0]);
    return true;
}

// ============================================================
// NodePresetLibrary tests
// ============================================================

TEST(node_preset_register_builtins) {
    ensure_builtins();
    auto& lib = NodePresetLibrary::instance();
    lib.clear();

    lib.register_builtins();
    ASSERT_TRUE(lib.preset_count() >= 4);

    ASSERT_TRUE(lib.has_preset("Color Correction"));
    ASSERT_TRUE(lib.has_preset("Blur and Sharpen"));
    ASSERT_TRUE(lib.has_preset("Glow"));
    ASSERT_TRUE(lib.has_preset("Vignette"));
    return true;
}

TEST(node_preset_find) {
    ensure_builtins();
    auto& lib = NodePresetLibrary::instance();
    lib.clear();
    lib.register_builtins();

    auto* preset = lib.find_preset("Color Correction");
    ASSERT_TRUE(preset != nullptr);
    ASSERT_EQ(preset->name, std::string("Color Correction"));
    ASSERT_EQ(preset->category, std::string("Color"));
    ASSERT_TRUE(!preset->serialized_graph.empty());

    ASSERT_TRUE(lib.find_preset("Nonexistent") == nullptr);
    return true;
}

TEST(node_preset_list_all) {
    ensure_builtins();
    auto& lib = NodePresetLibrary::instance();
    lib.clear();
    lib.register_builtins();

    auto all = lib.list_presets();
    ASSERT_TRUE(static_cast<int>(all.size()) >= 4);
    return true;
}

TEST(node_preset_list_by_category) {
    ensure_builtins();
    auto& lib = NodePresetLibrary::instance();
    lib.clear();
    lib.register_builtins();

    auto color = lib.list_by_category("Color");
    ASSERT_TRUE(static_cast<int>(color.size()) >= 1);

    auto filter = lib.list_by_category("Filter");
    ASSERT_TRUE(static_cast<int>(filter.size()) >= 1);

    auto effect = lib.list_by_category("Effect");
    ASSERT_TRUE(static_cast<int>(effect.size()) >= 2);

    auto empty = lib.list_by_category("NonexistentCategory");
    ASSERT_EQ(static_cast<int>(empty.size()), 0);
    return true;
}

TEST(node_preset_load_creates_nodes) {
    ensure_builtins();
    auto& lib = NodePresetLibrary::instance();
    lib.clear();
    lib.register_builtins();

    NodeGraph graph;
    auto result = lib.load_preset("Blur and Sharpen", graph);
    ASSERT_TRUE(result.ok());

    // "Blur and Sharpen" has 2 nodes: gaussian_blur + sharpen
    ASSERT_EQ(static_cast<int>(result.value().size()), 2);
    ASSERT_EQ(static_cast<int>(graph.nodes().size()), 2);

    // Verify node types
    bool has_blur = false, has_sharpen = false;
    for (auto& n : graph.nodes()) {
        if (n->id() == "filter.blur.gaussian") has_blur = true;
        if (n->id() == "filter.sharpen") has_sharpen = true;
    }
    ASSERT_TRUE(has_blur);
    ASSERT_TRUE(has_sharpen);
    return true;
}

TEST(node_preset_load_color_correction_chain) {
    ensure_builtins();
    auto& lib = NodePresetLibrary::instance();
    lib.clear();
    lib.register_builtins();

    NodeGraph graph;
    auto result = lib.load_preset("Color Correction", graph);
    ASSERT_TRUE(result.ok());

    // 3 nodes: brightness_contrast -> hsl -> levels
    ASSERT_EQ(static_cast<int>(result.value().size()), 3);
    ASSERT_EQ(static_cast<int>(graph.nodes().size()), 3);

    bool has_bc = false, has_hsl = false, has_levels = false;
    for (auto& n : graph.nodes()) {
        if (n->id() == "color.brightness_contrast") has_bc = true;
        if (n->id() == "color.hsl") has_hsl = true;
        if (n->id() == "color.levels") has_levels = true;
    }
    ASSERT_TRUE(has_bc);
    ASSERT_TRUE(has_hsl);
    ASSERT_TRUE(has_levels);
    return true;
}

TEST(node_preset_load_nonexistent_fails) {
    ensure_builtins();
    auto& lib = NodePresetLibrary::instance();
    lib.clear();

    NodeGraph graph;
    auto result = lib.load_preset("DoesNotExist", graph);
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(node_preset_delete) {
    ensure_builtins();
    auto& lib = NodePresetLibrary::instance();
    lib.clear();
    lib.register_builtins();

    i32 before = lib.preset_count();
    auto del = lib.delete_preset("Glow");
    ASSERT_TRUE(del.ok());
    ASSERT_EQ(lib.preset_count(), before - 1);
    ASSERT_TRUE(!lib.has_preset("Glow"));

    // Deleting again should fail
    auto del2 = lib.delete_preset("Glow");
    ASSERT_TRUE(!del2.ok());
    return true;
}

TEST(node_preset_save_custom) {
    ensure_builtins();
    auto& reg = NodeRegistry::instance();
    auto& lib = NodePresetLibrary::instance();
    lib.clear();

    // Build a custom graph
    NodeGraph graph;
    auto n1 = reg.create("filter.blur.gaussian").value();
    auto n2 = reg.create("filter.blur.box").value();
    u64 id1 = n1->instance_id();
    u64 id2 = n2->instance_id();
    Node::connect(n1.get(), n2.get(), n2->inputs()[0].id);
    graph.add_node(std::move(n1));
    graph.add_node(std::move(n2));

    auto save = lib.save_preset("Double Blur", "Custom", graph, {id1, id2});
    ASSERT_TRUE(save.ok());
    ASSERT_TRUE(lib.has_preset("Double Blur"));

    // Load it into a fresh graph
    NodeGraph dst;
    auto load = lib.load_preset("Double Blur", dst);
    ASSERT_TRUE(load.ok());
    ASSERT_EQ(static_cast<int>(load.value().size()), 2);
    return true;
}

TEST(node_preset_save_empty_name_fails) {
    ensure_builtins();
    auto& lib = NodePresetLibrary::instance();
    lib.clear();

    NodeGraph graph;
    auto result = lib.save_preset("", "Cat", graph, {1});
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(node_preset_save_no_nodes_fails) {
    ensure_builtins();
    auto& lib = NodePresetLibrary::instance();
    lib.clear();

    NodeGraph graph;
    auto result = lib.save_preset("Test", "Cat", graph, {});
    ASSERT_TRUE(!result.ok());
    return true;
}
