#include "test_framework.h"

#include "hola/color/working_color_production.h"

using namespace hola;
using namespace hola::color;

TEST(working_color_replace_graph_layout_only_move_emits_layout_updated_audit) {
    WorkingColorPipelineDocument document("Layout Audit");
    const auto version_id = document.active_version_id();
    const auto* active_version = document.active_version();
    ASSERT_TRUE(active_version != nullptr);

    WorkingColorGraph graph = active_version->graph;
    graph.nodes[1].placement.x += 96.0f;
    graph.nodes[1].placement.y += 28.0f;
    graph.nodes[1].placement.mode = WorkingColorNodePlacementMode::Manual;
    graph.nodes[1].placement.mode_explicit = true;

    ASSERT_TRUE(document.replace_version_graph(version_id, graph, "tester").ok());

    const auto* updated_version = document.active_version();
    ASSERT_TRUE(updated_version != nullptr);
    ASSERT_EQ(
        updated_version->fingerprint,
        fingerprint_working_color_graph_state(updated_version->graph));

    const auto& audit_entry = document.audit_log().back();
    ASSERT_EQ(audit_entry.version_id, version_id);
    ASSERT_EQ(audit_entry.action, WorkingColorAuditAction::LayoutUpdated);
    ASSERT_EQ(audit_entry.fingerprint, updated_version->fingerprint);
    ASSERT_TRUE(audit_entry.summary.find("layout") != std::string::npos);
    ASSERT_TRUE(audit_entry.summary.find("1 node") != std::string::npos);

    const auto json = document.serialize_json();
    ASSERT_TRUE(json.ok());
    const auto restored = WorkingColorPipelineDocument::deserialize_json(json.value());
    ASSERT_TRUE(restored.ok());
    ASSERT_TRUE(!restored.value().audit_log().empty());
    const auto& restored_entry = restored.value().audit_log().back();
    ASSERT_EQ(restored_entry.action, WorkingColorAuditAction::LayoutUpdated);
    ASSERT_EQ(restored_entry.fingerprint, updated_version->fingerprint);
    return true;
}

TEST(working_color_replace_graph_non_layout_edit_emits_graph_updated_audit) {
    WorkingColorPipelineDocument document("Graph Audit");
    const auto version_id = document.active_version_id();
    const auto* active_version = document.active_version();
    ASSERT_TRUE(active_version != nullptr);

    WorkingColorGraph graph = active_version->graph;
    auto* transform_node = find_working_color_node(graph, graph.nodes[1].id);
    ASSERT_TRUE(transform_node != nullptr);
    auto* transform_settings =
        std::get_if<WorkingColorTransformSettings>(&transform_node->settings);
    ASSERT_TRUE(transform_settings != nullptr);
    transform_settings->dst_color_space = ColorSpace::Rec2020;

    ASSERT_TRUE(document.replace_version_graph(version_id, graph, "tester").ok());

    const auto* updated_version = document.active_version();
    ASSERT_TRUE(updated_version != nullptr);
    const auto& audit_entry = document.audit_log().back();
    ASSERT_EQ(audit_entry.version_id, version_id);
    ASSERT_EQ(audit_entry.action, WorkingColorAuditAction::GraphUpdated);
    ASSERT_EQ(audit_entry.fingerprint, updated_version->fingerprint);
    ASSERT_TRUE(audit_entry.summary.find("graph") != std::string::npos);
    return true;
}

TEST(working_color_production_audit_summary_tracks_layout_updated_action_roundtrip) {
    auto document = std::make_shared<WorkingColorPipelineDocument>("Layout Summary");
    const auto version_id = document->active_version_id();
    const auto* active_version = document->active_version();
    ASSERT_TRUE(active_version != nullptr);

    WorkingColorGraph graph = active_version->graph;
    graph.nodes[1].placement.x += 72.0f;
    graph.nodes[1].placement.y += 24.0f;
    graph.nodes[1].placement.mode = WorkingColorNodePlacementMode::Manual;
    graph.nodes[1].placement.mode_explicit = true;
    ASSERT_TRUE(document->replace_version_graph(version_id, graph, "tester").ok());

    WorkingColorProductionCoordinator coordinator(document);
    const auto summary = coordinator.audit_summary();
    ASSERT_EQ(summary.event_count, static_cast<i64>(document->audit_log().size()));
    ASSERT_EQ(summary.last_action, WorkingColorAuditAction::LayoutUpdated);
    ASSERT_EQ(summary.last_version_id, version_id);
    ASSERT_EQ(summary.layout_update_count, 1);

    WorkingColorProductionSnapshot snapshot;
    snapshot.audit_summary = summary;
    const auto json = serialize_working_color_production_snapshot_json(snapshot);
    ASSERT_TRUE(json.ok());
    const auto restored = deserialize_working_color_production_snapshot_json(json.value());
    ASSERT_TRUE(restored.ok());
    ASSERT_EQ(restored.value().audit_summary.last_action, WorkingColorAuditAction::LayoutUpdated);
    ASSERT_EQ(restored.value().audit_summary.layout_update_count, 1);
    return true;
}
