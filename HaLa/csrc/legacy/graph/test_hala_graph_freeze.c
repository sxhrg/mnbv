#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "hala_graph.h"

#include "../../include/hala_memory.h"
#include "../../tests/hala_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <direct.h>
#define HALA_GRAPH_TEST_RMDIR _rmdir
#else
#include <unistd.h>
#define HALA_GRAPH_TEST_RMDIR rmdir
#endif

static int graph_test_make_temp_root(char* path, size_t capacity) {
    if (!path || capacity == 0u) {
        return 0;
    }
#if defined(__STDC_LIB_EXT1__)
    return tmpnam_s(path, capacity) == 0;
#else
    (void)capacity;
    return tmpnam(path) != NULL;
#endif
}

static int graph_test_make_temp_file_path(
    char* path,
    size_t capacity,
    const char* suffix) {
    size_t len = 0u;
    size_t suffix_len = 0u;
    if (!path || capacity == 0u) {
        return 0;
    }
    if (!graph_test_make_temp_root(path, capacity)) {
        return 0;
    }
    if (!suffix || suffix[0] == '\0') {
        return 1;
    }
    len = strlen(path);
    suffix_len = strlen(suffix);
    if (len + suffix_len >= capacity) {
        return 0;
    }
    memcpy(path + len, suffix, suffix_len + 1u);
    return 1;
}

static int graph_test_file_contains(const char* path, const char* needle) {
    FILE* in = NULL;
    long file_size = 0;
    size_t read_count = 0u;
    char* buffer = NULL;
    int found = 0;
    if (!path || !needle || needle[0] == '\0') {
        return 0;
    }
    in = fopen(path, "rb");
    if (!in) {
        return 0;
    }
    if (fseek(in, 0, SEEK_END) != 0) {
        fclose(in);
        return 0;
    }
    file_size = ftell(in);
    if (file_size < 0 || fseek(in, 0, SEEK_SET) != 0) {
        fclose(in);
        return 0;
    }
    buffer = (char*)hala_alloc((size_t)file_size + 1u);
    if (!buffer) {
        fclose(in);
        return 0;
    }
    read_count = fread(buffer, 1u, (size_t)file_size, in);
    buffer[read_count] = '\0';
    found = (strstr(buffer, needle) != NULL) ? 1 : 0;
    hala_free(buffer);
    fclose(in);
    return found;
}

static int graph_test_gate_metric(
    const hala_graph_first_usable_promotion_gate_t* gate,
    const char* name,
    double* value_out) {
    int32_t i = 0;
    if (!gate || !name) {
        return 0;
    }
    for (i = 0; i < gate->metric_count; ++i) {
        if (strcmp(gate->metrics[i].name, name) == 0) {
            if (value_out) {
                *value_out = gate->metrics[i].value;
            }
            return 1;
        }
    }
    return 0;
}

static void graph_test_cleanup_archive(
    const char* root_path,
    const hala_graph_archived_asset_t* archived_assets,
    int32_t archived_count) {
    char path[HALA_GRAPH_PATH_MAX];
    int32_t i = 0;
    if (archived_assets) {
        for (i = 0; i < archived_count; ++i) {
            if (archived_assets[i].archived_path[0] != '\0') {
                (void)remove(archived_assets[i].archived_path);
            }
        }
    }
    if (!root_path || root_path[0] == '\0') {
        return;
    }
    snprintf(path, sizeof(path), "%s/rsrc/hala-graph/assets", root_path);
    (void)HALA_GRAPH_TEST_RMDIR(path);
    snprintf(path, sizeof(path), "%s/rsrc/hala-graph", root_path);
    (void)HALA_GRAPH_TEST_RMDIR(path);
    snprintf(path, sizeof(path), "%s/rsrc", root_path);
    (void)HALA_GRAPH_TEST_RMDIR(path);
    (void)HALA_GRAPH_TEST_RMDIR(root_path);
}

static hala_status_t graph_test_build_typed_roundtrip_store(
    hala_graph_store_t* store) {
    hala_graph_metadata_t meta;
    hala_status_t st = HALA_OK;
    int64_t edge_index = -1;
    if (!store) {
        return HALA_ERR_NULL_PTR;
    }
    hala_graph_metadata_init(&meta, HALA_GRAPH_OBJECT_WAREHOUSE);
    snprintf(meta.object_id, sizeof(meta.object_id), "typed-roundtrip-graph");
    snprintf(meta.object_name, sizeof(meta.object_name), "typed_roundtrip_graph");
    snprintf(meta.scenario, sizeof(meta.scenario), "typed_roundtrip");
    st = hala_graph_store_init(store, &meta, 3, 2, 1);
    if (st != HALA_OK) {
        return st;
    }
    hala_graph_attr_table_release(&store->node_attrs);
    hala_graph_attr_table_release(&store->edge_attrs);
    st = hala_graph_attr_table_init(&store->node_attrs, store->node_count, 3);
    if (st != HALA_OK) {
        goto fail;
    }
    st = hala_graph_attr_table_init(&store->edge_attrs, store->edge_capacity, 2);
    if (st != HALA_OK) {
        goto fail;
    }
    st = hala_graph_attr_table_define_field(
        &store->node_attrs, 0, "label", HALA_GRAPH_ATTR_TEXT_UTF8, "", "utf-8", "text");
    if (st != HALA_OK) {
        goto fail;
    }
    st = hala_graph_attr_table_define_field(
        &store->node_attrs, 1, "rank", HALA_GRAPH_ATTR_INT64, "level", "int64", "i64");
    if (st != HALA_OK) {
        goto fail;
    }
    st = hala_graph_attr_table_define_field(
        &store->node_attrs, 2, "active", HALA_GRAPH_ATTR_BOOL, "", "bool", "b32");
    if (st != HALA_OK) {
        goto fail;
    }
    st = hala_graph_attr_table_define_field(
        &store->edge_attrs, 0, "kind", HALA_GRAPH_ATTR_TEXT_UTF8, "", "utf-8", "text");
    if (st != HALA_OK) {
        goto fail;
    }
    st = hala_graph_attr_table_define_field(
        &store->edge_attrs, 1, "enabled", HALA_GRAPH_ATTR_BOOL, "", "bool", "b32");
    if (st != HALA_OK) {
        goto fail;
    }
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 0, 0, "alpha");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 1, 0, "beta");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 2, 0, "gamma");
    (void)hala_graph_attr_table_set_int(&store->node_attrs, 0, 1, 10);
    (void)hala_graph_attr_table_set_int(&store->node_attrs, 1, 1, 20);
    (void)hala_graph_attr_table_set_int(&store->node_attrs, 2, 1, 30);
    (void)hala_graph_attr_table_set_bool(&store->node_attrs, 0, 2, 1);
    (void)hala_graph_attr_table_set_bool(&store->node_attrs, 1, 2, 0);
    (void)hala_graph_attr_table_set_bool(&store->node_attrs, 2, 2, 1);
    st = hala_graph_store_add_edge(store, 0, 1, 2.5, 0, 0, &edge_index);
    if (st != HALA_OK) {
        goto fail;
    }
    (void)hala_graph_attr_table_set_text(&store->edge_attrs, edge_index, 0, "forward");
    (void)hala_graph_attr_table_set_bool(&store->edge_attrs, edge_index, 1, 1);
    st = hala_graph_store_add_edge(store, 1, 2, 4.0, 0, 0, &edge_index);
    if (st != HALA_OK) {
        goto fail;
    }
    (void)hala_graph_attr_table_set_text(&store->edge_attrs, edge_index, 0, "fallback");
    (void)hala_graph_attr_table_set_bool(&store->edge_attrs, edge_index, 1, 0);
    st = hala_graph_store_finalize(store);
    if (st != HALA_OK) {
        goto fail;
    }
    return HALA_OK;

fail:
    hala_graph_store_release(store);
    return st;
}

TEST(graph_foundation_self_test_passes) {
    ASSERT_EQ(hala_graph_freeze_run_self_test(), 0);
    ASSERT_EQ(strcmp(hala_graph_freeze_packet_id(), "P1-GRAPH-FOUNDATION-001"), 0);
    ASSERT_TRUE(hala_graph_freeze_contract_count() >= 4);
    ASSERT_TRUE(hala_graph_freeze_acceptance_case_count() >= 3);
    PASS();
}

TEST(graph_foundation_acceptance_cases_pass) {
    hala_graph_acceptance_result_t acceptance;
    int32_t i = 0;
    int saw_flow_metric = 0;
    memset(&acceptance, 0, sizeof(acceptance));
    ASSERT_EQ(
        hala_graph_freeze_acceptance_result_by_case(
            "transport_replay_path_chain",
            &acceptance),
        HALA_OK);
    ASSERT_TRUE(acceptance.passed);
    ASSERT_TRUE(acceptance.metric_count >= 6);
    for (i = 0; i < acceptance.metric_count; ++i) {
        if (strcmp(acceptance.metrics[i].name, "flow_benchmark_ready") == 0 &&
            acceptance.metrics[i].value >= 1.0) {
            saw_flow_metric = 1;
            break;
        }
    }
    ASSERT_TRUE(saw_flow_metric);
    PASS();
}

TEST(graph_foundation_workspace_catalog_ready) {
    const hala_graph_formal_object_t* object = NULL;
    ASSERT_EQ(hala_graph_freeze_public_capability_count(), 8);
    ASSERT_EQ(hala_graph_freeze_internal_capability_count(), 5);
    ASSERT_EQ(hala_graph_freeze_formal_object_count(), 8);
    ASSERT_EQ(hala_graph_freeze_stage_deliverable_count(), 8);
    ASSERT_EQ(hala_graph_freeze_stage_checklist_count(), 4);
    ASSERT_EQ(hala_graph_freeze_public_sample_count(), 3);
    ASSERT_EQ(hala_graph_freeze_asset_index_count(), 8);
    ASSERT_EQ(hala_graph_freeze_frozen_asset_count(), 17);
    ASSERT_EQ(hala_graph_freeze_workspace_route_count(), 3);
    ASSERT_EQ(hala_graph_freeze_formal_asset_return_path_count(), 6);
    ASSERT_EQ(hala_graph_freeze_hardware_plan_count(), 3);
    ASSERT_EQ(hala_graph_freeze_capability_commitment_count(), 8);
    ASSERT_EQ(hala_graph_freeze_user_role_profile_count(), 2);
    ASSERT_TRUE(hala_graph_freeze_asset_index_at(5) != NULL);
    ASSERT_TRUE(hala_graph_freeze_asset_index_at(5)->public_asset);
    object = hala_graph_freeze_formal_object_by_id("graph-warehouse-transport-base-v1");
    ASSERT_TRUE(object != NULL);
    ASSERT_EQ(strcmp(object->display_name, "Transport Graph Warehouse Base"), 0);
    ASSERT_EQ(strcmp(object->asset_path, "rsrc/hala-graph/assets/transport_graph_warehouse.json"), 0);
    ASSERT_EQ(object->public_asset, 1);
    ASSERT_TRUE(hala_graph_freeze_formal_object_by_id("missing-formal-object") == NULL);
    PASS();
}

TEST(graph_foundation_formal_object_kind_enumeration_stays_typed) {
    const hala_graph_formal_object_t* object = NULL;
    int32_t i = 0;
    int saw_knowledge = 0;
    int saw_transport_base = 0;
    int saw_transport_replayed = 0;
    int saw_community = 0;

    ASSERT_EQ(hala_graph_freeze_formal_object_count_for_kind(HALA_GRAPH_OBJECT_WAREHOUSE), 4);
    ASSERT_EQ(hala_graph_freeze_formal_object_count_for_kind(HALA_GRAPH_OBJECT_REPLAY_SET), 1);
    ASSERT_EQ(hala_graph_freeze_formal_object_count_for_kind(HALA_GRAPH_OBJECT_PATH_TASK), 1);
    ASSERT_EQ(hala_graph_freeze_formal_object_count_for_kind(HALA_GRAPH_OBJECT_FLOW_BENCHMARK), 1);
    ASSERT_EQ(hala_graph_freeze_formal_object_count_for_kind(HALA_GRAPH_OBJECT_COMMUNITY_REPORT), 1);
    ASSERT_EQ(hala_graph_freeze_formal_object_count_for_kind((hala_graph_object_kind_t)0), 0);

    for (i = 0; i < hala_graph_freeze_formal_object_count_for_kind(HALA_GRAPH_OBJECT_WAREHOUSE); ++i) {
        object = hala_graph_freeze_formal_object_for_kind_at(HALA_GRAPH_OBJECT_WAREHOUSE, i);
        ASSERT_TRUE(object != NULL);
        ASSERT_EQ(object->object_kind, HALA_GRAPH_OBJECT_WAREHOUSE);
        if (strcmp(object->object_id, "graph-warehouse-knowledge-v1") == 0) {
            saw_knowledge = 1;
        } else if (strcmp(object->object_id, "graph-warehouse-transport-base-v1") == 0) {
            saw_transport_base = 1;
        } else if (strcmp(object->object_id, "graph-warehouse-transport-replayed-v1") == 0) {
            saw_transport_replayed = 1;
        } else if (strcmp(object->object_id, "graph-warehouse-community-v1") == 0) {
            saw_community = 1;
        }
    }
    ASSERT_TRUE(saw_knowledge);
    ASSERT_TRUE(saw_transport_base);
    ASSERT_TRUE(saw_transport_replayed);
    ASSERT_TRUE(saw_community);

    object = hala_graph_freeze_formal_object_for_kind_at(HALA_GRAPH_OBJECT_REPLAY_SET, 0);
    ASSERT_TRUE(object != NULL);
    ASSERT_EQ(strcmp(object->object_id, "dynamic-replay-transport-v1"), 0);

    object = hala_graph_freeze_formal_object_for_kind_at(HALA_GRAPH_OBJECT_PATH_TASK, 0);
    ASSERT_TRUE(object != NULL);
    ASSERT_EQ(strcmp(object->object_id, "path-task-transport-replayed-v1"), 0);

    object = hala_graph_freeze_formal_object_for_kind_at(HALA_GRAPH_OBJECT_FLOW_BENCHMARK, 0);
    ASSERT_TRUE(object != NULL);
    ASSERT_EQ(strcmp(object->object_id, "flow-benchmark-transport-replayed-v1"), 0);

    object = hala_graph_freeze_formal_object_for_kind_at(HALA_GRAPH_OBJECT_COMMUNITY_REPORT, 0);
    ASSERT_TRUE(object != NULL);
    ASSERT_EQ(strcmp(object->object_id, "community-report-network-v1"), 0);

    ASSERT_TRUE(
        hala_graph_freeze_formal_object_for_kind_at(HALA_GRAPH_OBJECT_WAREHOUSE, 4) == NULL);
    ASSERT_TRUE(
        hala_graph_freeze_formal_object_for_kind_at((hala_graph_object_kind_t)0, 0) == NULL);
    PASS();
}

TEST(graph_foundation_route_and_return_lookup_apis_follow_formal_chain) {
    const hala_graph_workspace_route_t* route = NULL;
    const hala_graph_workspace_route_t* routes[4];
    const hala_graph_formal_asset_return_path_t* return_path = NULL;
    const hala_graph_formal_asset_return_path_t* return_paths[4];
    int32_t route_count = 0;
    int32_t return_count = 0;
    memset(routes, 0, sizeof(routes));
    memset(return_paths, 0, sizeof(return_paths));

    route = hala_graph_freeze_workspace_route_by_id("graph_task_scheduler_route");
    ASSERT_TRUE(route != NULL);
    ASSERT_EQ(strcmp(route->target, "task_scheduler"), 0);

    ASSERT_EQ(
        hala_graph_freeze_workspace_routes_for_target(
            "task_scheduler",
            routes,
            4,
            &route_count),
        HALA_OK);
    ASSERT_EQ(route_count, 1);
    ASSERT_TRUE(routes[0] != NULL);
    ASSERT_EQ(strcmp(routes[0]->route_id, "graph_task_scheduler_route"), 0);

    ASSERT_EQ(
        hala_graph_freeze_workspace_routes_for_object(
            "path-task-transport-replayed-v1",
            routes,
            4,
            &route_count),
        HALA_OK);
    ASSERT_EQ(route_count, 3);
    ASSERT_EQ(strcmp(routes[0]->route_id, "graph_desktop_workspace_route"), 0);
    ASSERT_EQ(strcmp(routes[1]->route_id, "graph_task_scheduler_route"), 0);
    ASSERT_EQ(strcmp(routes[2]->route_id, "graph_project_space_route"), 0);

    ASSERT_EQ(
        hala_graph_freeze_workspace_routes_for_workflow(
            "path_and_flow_problem_solving",
            NULL,
            0,
            &route_count),
        HALA_OK);
    ASSERT_EQ(route_count, 3);

    return_path = hala_graph_freeze_formal_asset_return_path_by_id(
        "transport_path_task_return");
    ASSERT_TRUE(return_path != NULL);
    ASSERT_EQ(strcmp(return_path->target_object_id, "path-task-transport-replayed-v1"), 0);

    return_path = hala_graph_freeze_formal_asset_return_path_for_target_object(
        "flow-benchmark-transport-replayed-v1");
    ASSERT_TRUE(return_path != NULL);
    ASSERT_EQ(strcmp(return_path->return_id, "transport_flow_benchmark_return"), 0);

    ASSERT_EQ(
        hala_graph_freeze_formal_asset_return_paths_for_source_object(
            "graph-warehouse-transport-replayed-v1",
            return_paths,
            4,
            &return_count),
        HALA_OK);
    ASSERT_EQ(return_count, 2);
    ASSERT_EQ(strcmp(return_paths[0]->return_id, "transport_path_task_return"), 0);
    ASSERT_EQ(strcmp(return_paths[1]->return_id, "transport_flow_benchmark_return"), 0);

    ASSERT_EQ(
        (int)hala_graph_freeze_formal_asset_return_paths_for_workflow(
            "path_and_flow_problem_solving",
            return_paths,
            1,
            &return_count),
        (int)HALA_ERR_RESOURCE);
    ASSERT_EQ(return_count, 2);
    ASSERT_EQ(strcmp(return_paths[0]->return_id, "transport_path_task_return"), 0);
    PASS();
}

TEST(graph_foundation_builtin_warehouse_loader_materializes_formal_assets) {
    hala_graph_store_t expected;
    hala_graph_store_t loaded;
    hala_graph_compare_t compare;
    memset(&expected, 0, sizeof(expected));
    memset(&loaded, 0, sizeof(loaded));
    memset(&compare, 0, sizeof(compare));
    ASSERT_EQ(hala_graph_freeze_build_knowledge_graph_sample(&expected), HALA_OK);
    ASSERT_EQ(
        hala_graph_freeze_load_builtin_warehouse("graph-warehouse-knowledge-v1", &loaded),
        HALA_OK);
    ASSERT_EQ(strcmp(loaded.meta.object_id, expected.meta.object_id), 0);
    ASSERT_EQ(loaded.meta.object_kind, HALA_GRAPH_OBJECT_WAREHOUSE);
    ASSERT_EQ(hala_graph_store_compare(&expected, &loaded, &compare), HALA_OK);
    ASSERT_TRUE(compare.same_direction);
    ASSERT_TRUE(compare.same_node_count);
    ASSERT_TRUE(compare.same_edge_count);
    ASSERT_NEAR(compare.weight_l1_delta, 0.0, 1.0e-12);
    ASSERT_EQ(
        (int)hala_graph_freeze_load_builtin_warehouse("path-task-transport-replayed-v1", &loaded),
        (int)HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        (int)hala_graph_freeze_load_builtin_warehouse("missing-warehouse", &loaded),
        (int)HALA_ERR_INDEX);
    hala_graph_store_release(&loaded);
    hala_graph_store_release(&expected);
    PASS();
}

TEST(graph_foundation_builtin_workflow_loaders_materialize_formal_assets) {
    hala_graph_replay_set_t replay;
    hala_graph_path_task_t task;
    hala_graph_flow_benchmark_t benchmark;
    memset(&replay, 0, sizeof(replay));
    memset(&task, 0, sizeof(task));
    memset(&benchmark, 0, sizeof(benchmark));
    ASSERT_EQ(
        hala_graph_freeze_load_builtin_replay_set("dynamic-replay-transport-v1", &replay),
        HALA_OK);
    ASSERT_EQ(strcmp(replay.meta.object_id, "dynamic-replay-transport-v1"), 0);
    ASSERT_EQ(strcmp(replay.result_meta.object_id, "graph-warehouse-transport-replayed-v1"), 0);
    ASSERT_EQ_I64(replay.event_count, 8);
    ASSERT_EQ(replay.trace.step_count, 1);
    ASSERT_EQ(strcmp(replay.trace.steps[0].stage, "replay_frozen"), 0);
    ASSERT_EQ(
        hala_graph_freeze_load_builtin_path_task("path-task-transport-replayed-v1", &task),
        HALA_OK);
    ASSERT_EQ(strcmp(task.meta.object_id, "path-task-transport-replayed-v1"), 0);
    ASSERT_EQ(task.execution_chain_count, 4);
    ASSERT_EQ(strcmp(task.execution_chain[0], "warehouse_loaded"), 0);
    ASSERT_NEAR(task.distances[4], 6.0, 1.0e-12);
    ASSERT_EQ(task.parents[4], 0);
    ASSERT_EQ(
        hala_graph_freeze_load_builtin_flow_benchmark(
            "flow-benchmark-transport-replayed-v1",
            &benchmark),
        HALA_OK);
    ASSERT_EQ(strcmp(benchmark.meta.object_id, "flow-benchmark-transport-replayed-v1"), 0);
    ASSERT_EQ(benchmark.execution_chain_count, 5);
    ASSERT_NEAR(benchmark.max_flow_value, 8.0, 1.0e-12);
    ASSERT_NEAR(benchmark.min_cut_value, 8.0, 1.0e-12);
    ASSERT_EQ(
        (int)hala_graph_freeze_load_builtin_replay_set(
            "flow-benchmark-transport-replayed-v1",
            &replay),
        (int)HALA_ERR_INVALID_ARG);
    hala_graph_flow_benchmark_release(&benchmark);
    hala_graph_path_task_release(&task);
    hala_graph_replay_release(&replay);
    PASS();
}

TEST(graph_foundation_builtin_community_report_loader_materializes_formal_asset) {
    hala_graph_community_report_t report;
    memset(&report, 0, sizeof(report));
    ASSERT_EQ(
        hala_graph_freeze_load_builtin_community_report("community-report-network-v1", &report),
        HALA_OK);
    ASSERT_EQ(strcmp(report.meta.object_id, "community-report-network-v1"), 0);
    ASSERT_EQ(report.node_count, 8);
    ASSERT_EQ(report.community_count, 3);
    ASSERT_EQ(report.bridge_count, 3);
    ASSERT_EQ(report.diagnostic_count, 1);
    ASSERT_EQ(report.trace.step_count, 1);
    ASSERT_EQ(strcmp(report.trace.steps[0].stage, "community_report_frozen"), 0);
    ASSERT_EQ(
        (int)hala_graph_freeze_load_builtin_community_report(
            "graph-warehouse-community-v1",
            &report),
        (int)HALA_ERR_INVALID_ARG);
    hala_graph_community_report_release(&report);
    PASS();
}

TEST(graph_foundation_table_contract_lookup_apis_follow_warehouse_scope) {
    const hala_graph_table_contract_t* contract = NULL;
    const hala_graph_table_contract_t* contracts[4];
    int32_t contract_count = 0;
    memset(contracts, 0, sizeof(contracts));

    contract = hala_graph_freeze_table_contract_by_id("transport_graph_edge_table_parquet");
    ASSERT_TRUE(contract != NULL);
    ASSERT_EQ(strcmp(contract->table_role, "edge_table"), 0);
    ASSERT_EQ(contract->object_scope_count, 2);
    ASSERT_TRUE(hala_graph_freeze_table_contract_by_id("missing-table-contract") == NULL);

    contract = hala_graph_freeze_table_contract_for_warehouse(
        "graph-warehouse-transport-base-v1",
        "node_table");
    ASSERT_TRUE(contract != NULL);
    ASSERT_EQ(strcmp(contract->contract_id, "transport_graph_node_table_parquet"), 0);

    contract = hala_graph_freeze_table_contract_for_warehouse(
        "graph-warehouse-transport-base-v1",
        "edge_table");
    ASSERT_TRUE(contract != NULL);
    ASSERT_EQ(strcmp(contract->contract_id, "transport_graph_edge_table_parquet"), 0);
    ASSERT_TRUE(
        hala_graph_freeze_table_contract_for_warehouse(
            "graph-warehouse-transport-base-v1",
            "adjacency_table") == NULL);
    ASSERT_TRUE(
        hala_graph_freeze_table_contract_for_warehouse(
            "path-task-transport-replayed-v1",
            "node_table") == NULL);

    ASSERT_EQ(
        (int)hala_graph_freeze_table_contracts_for_warehouse(
            "graph-warehouse-transport-base-v1",
            NULL,
            0,
            &contract_count),
        (int)HALA_OK);
    ASSERT_EQ(contract_count, 2);

    ASSERT_EQ(
        (int)hala_graph_freeze_table_contracts_for_warehouse(
            "graph-warehouse-transport-base-v1",
            contracts,
            1,
            &contract_count),
        (int)HALA_ERR_RESOURCE);
    ASSERT_EQ(contract_count, 2);
    ASSERT_TRUE(contracts[0] != NULL);
    ASSERT_EQ(strcmp(contracts[0]->contract_id, "transport_graph_node_table_parquet"), 0);

    memset(contracts, 0, sizeof(contracts));
    ASSERT_EQ(
        (int)hala_graph_freeze_table_contracts_for_warehouse(
            "missing-warehouse",
            NULL,
            0,
            &contract_count),
        (int)HALA_OK);
    ASSERT_EQ(contract_count, 0);

    ASSERT_EQ(
        (int)hala_graph_freeze_table_contracts_for_warehouse(
            "graph-warehouse-transport-base-v1",
            NULL,
            1,
            &contract_count),
        (int)HALA_ERR_INVALID_ARG);

    ASSERT_EQ(
        (int)hala_graph_freeze_table_contracts_for_warehouse(
            "",
            contracts,
            4,
            &contract_count),
        (int)HALA_ERR_INVALID_ARG);

    ASSERT_EQ(
        (int)hala_graph_freeze_table_contracts_for_warehouse(
            "graph-warehouse-transport-base-v1",
            contracts,
            4,
            &contract_count),
        (int)HALA_OK);
    ASSERT_EQ(contract_count, 2);
    ASSERT_EQ(strcmp(contracts[0]->contract_id, "transport_graph_node_table_parquet"), 0);
    ASSERT_EQ(strcmp(contracts[1]->contract_id, "transport_graph_edge_table_parquet"), 0);

    ASSERT_TRUE(
        hala_graph_freeze_table_contracts_ready_for_warehouse(
            "graph-warehouse-transport-base-v1"));
    ASSERT_TRUE(
        hala_graph_freeze_table_contracts_ready_for_warehouse(
            "graph-warehouse-transport-replayed-v1"));
    ASSERT_TRUE(
        !hala_graph_freeze_table_contracts_ready_for_warehouse("missing-warehouse"));

    PASS();
}

TEST(graph_foundation_public_sample_lookup_resolves_formal_object_chain) {
    const hala_graph_public_sample_t* sample = NULL;
    const hala_graph_formal_object_t* object = NULL;
    const hala_graph_asset_entry_t* asset = NULL;

    sample = hala_graph_freeze_public_sample_by_id("transport_replay_chain_public_sample");
    ASSERT_TRUE(sample != NULL);
    ASSERT_EQ(strcmp(sample->display_name, "Transport Replay Path And Flow Public Sample"), 0);
    ASSERT_EQ(sample->object_count, 5);
    ASSERT_EQ(sample->package_kind_count, 4);
    ASSERT_EQ(strcmp(sample->asset_path, "rsrc/hala-graph/assets/transport_flow_benchmark.json"), 0);
    ASSERT_TRUE(hala_graph_freeze_public_sample_by_id("missing-public-sample") == NULL);

    object = hala_graph_freeze_public_sample_formal_object_at(
        "transport_replay_chain_public_sample",
        0);
    ASSERT_TRUE(object != NULL);
    ASSERT_EQ(strcmp(object->object_id, "graph-warehouse-transport-base-v1"), 0);
    ASSERT_EQ(object->object_kind, HALA_GRAPH_OBJECT_WAREHOUSE);
    ASSERT_TRUE(object->public_asset);

    object = hala_graph_freeze_public_sample_formal_object_at(
        "transport_replay_chain_public_sample",
        4);
    ASSERT_TRUE(object != NULL);
    ASSERT_EQ(strcmp(object->object_id, "flow-benchmark-transport-replayed-v1"), 0);
    ASSERT_EQ(object->object_kind, HALA_GRAPH_OBJECT_FLOW_BENCHMARK);
    ASSERT_TRUE(
        hala_graph_freeze_public_sample_formal_object_at(
            "transport_replay_chain_public_sample",
            8) == NULL);

    asset = hala_graph_freeze_public_sample_asset_entry_at(
        "transport_replay_chain_public_sample",
        4);
    ASSERT_TRUE(asset != NULL);
    ASSERT_EQ(strcmp(asset->object_id, "flow-benchmark-transport-replayed-v1"), 0);
    ASSERT_EQ(asset->object_kind, HALA_GRAPH_OBJECT_FLOW_BENCHMARK);
    ASSERT_TRUE(asset->public_asset);
    ASSERT_TRUE(
        hala_graph_freeze_public_sample_asset_entry_at(
            "missing-public-sample",
            0) == NULL);
    PASS();
}

TEST(graph_foundation_readiness_report_is_green) {
    hala_graph_freeze_readiness_report_t report;
    memset(&report, 0, sizeof(report));
    ASSERT_EQ(hala_graph_freeze_readiness_report_get(&report), HALA_OK);
    ASSERT_EQ(strcmp(report.packet_id, "P1-GRAPH-FOUNDATION-001"), 0);
    ASSERT_EQ(strcmp(report.stage_name, "base_freeze"), 0);
    ASSERT_TRUE(report.ready);
    ASSERT_TRUE(report.acceptance_all_passed);
    ASSERT_TRUE(report.workspace_ready);
    ASSERT_EQ(report.missing_delivery_category_count, 0);
    ASSERT_EQ(report.pending_first_usable_promotion_count, 2);
    ASSERT_EQ(strcmp(report.pending_first_usable_promotion_ids[0], "csr_csc_compression"), 0);
    ASSERT_EQ(strcmp(report.pending_first_usable_promotion_ids[1], "path_analysis_task_sheet"), 0);
    PASS();
}

TEST(graph_first_usable_progression_and_readiness_are_traceable) {
    hala_graph_first_usable_readiness_report_t report;
    const hala_graph_phase_progression_step_t* phase = NULL;
    memset(&report, 0, sizeof(report));
    ASSERT_EQ(hala_graph_freeze_phase_progression_count(), 4);
    phase = hala_graph_freeze_phase_progression_at(1);
    ASSERT_TRUE(phase != NULL);
    ASSERT_EQ(strcmp(phase->stage, "first_usable_capability"), 0);
    ASSERT_TRUE(strstr(phase->focus, "self-developed") != NULL);
    ASSERT_EQ(hala_graph_first_usable_readiness_report_get(&report), HALA_OK);
    ASSERT_EQ(strcmp(report.packet_id, "P1-GRAPH-FOUNDATION-001"), 0);
    ASSERT_EQ(strcmp(report.current_stage, "base_freeze"), 0);
    ASSERT_EQ(strcmp(report.target_stage, "first_usable_capability"), 0);
    ASSERT_EQ(strcmp(report.status, "ready"), 0);
    ASSERT_TRUE(report.ready);
    ASSERT_TRUE(report.foundation_ready);
    ASSERT_TRUE(report.acceptance_all_passed);
    ASSERT_EQ(report.pending_promotion_count, 2);
    ASSERT_EQ(strcmp(report.pending_promotion_capability_ids[0], "csr_csc_compression"), 0);
    ASSERT_EQ(strcmp(report.pending_promotion_capability_ids[1], "path_analysis_task_sheet"), 0);
    ASSERT_EQ(report.blocking_bridge_count, 0);
    ASSERT_EQ(report.missing_delivery_category_count, 0);
    ASSERT_EQ(report.blocking_reason_count, 0);
    PASS();
}

TEST(graph_first_usable_promotion_gate_tracks_csr_csc_interop) {
    hala_graph_first_usable_promotion_gate_t gate;
    double value = 0.0;
    memset(&gate, 0, sizeof(gate));
    ASSERT_EQ(hala_graph_freeze_first_usable_promotion_gate_count(), 2);
    ASSERT_EQ(hala_graph_freeze_first_usable_promotion_gate_at(0, &gate), HALA_OK);
    ASSERT_EQ(strcmp(gate.capability_id, "csr_csc_compression"), 0);
    ASSERT_TRUE(gate.ready);
    ASSERT_EQ(strcmp(gate.status, "ready"), 0);
    ASSERT_TRUE(graph_test_gate_metric(&gate, "interop_graphml_ready", &value));
    ASSERT_NEAR(value, 1.0, 1.0e-12);
    ASSERT_TRUE(graph_test_gate_metric(&gate, "interop_gexf_ready", &value));
    ASSERT_NEAR(value, 1.0, 1.0e-12);
    ASSERT_TRUE(graph_test_gate_metric(&gate, "projected_compression_ratio", &value));
    ASSERT_TRUE(value >= 2.5);
    ASSERT_TRUE(strstr(gate.summary, "compression ratio") != NULL);
    PASS();
}

TEST(graph_first_usable_promotion_gate_tracks_path_task_stability) {
    hala_graph_first_usable_promotion_gate_t gate;
    double value = 0.0;
    memset(&gate, 0, sizeof(gate));
    ASSERT_EQ(
        hala_graph_freeze_first_usable_promotion_gate_by_capability(
            "path_analysis_task_sheet",
            &gate),
        HALA_OK);
    ASSERT_EQ(strcmp(gate.capability_id, "path_analysis_task_sheet"), 0);
    ASSERT_TRUE(gate.ready);
    ASSERT_EQ(strcmp(gate.status, "ready"), 0);
    ASSERT_TRUE(graph_test_gate_metric(&gate, "stable_counter_ready", &value));
    ASSERT_NEAR(value, 1.0, 1.0e-12);
    ASSERT_TRUE(graph_test_gate_metric(&gate, "execution_chain_ready", &value));
    ASSERT_NEAR(value, 1.0, 1.0e-12);
    ASSERT_TRUE(graph_test_gate_metric(&gate, "target_distance_ready", &value));
    ASSERT_NEAR(value, 1.0, 1.0e-12);
    ASSERT_TRUE(strstr(gate.summary, "stable") != NULL);
    PASS();
}

TEST(graph_first_usable_promotion_gate_rejects_non_first_usable_capability) {
    hala_graph_first_usable_promotion_gate_t gate;
    memset(&gate, 0, sizeof(gate));
    ASSERT_EQ(
        (int)hala_graph_freeze_first_usable_promotion_gate_by_capability(
            "community_discovery_report",
            &gate),
        (int)HALA_ERR_INDEX);
    PASS();
}

TEST(graph_foundation_path_task_uses_frozen_benchmark_language) {
    hala_graph_store_t transport;
    hala_graph_path_task_t task;
    memset(&transport, 0, sizeof(transport));
    memset(&task, 0, sizeof(task));
    ASSERT_EQ(hala_graph_freeze_build_transport_replayed_sample(&transport), HALA_OK);
    ASSERT_EQ(hala_graph_freeze_build_path_task_sample(&transport, &task), HALA_OK);
    ASSERT_EQ(strcmp(task.benchmark_group, "graph_path_stable_chain"), 0);
    ASSERT_EQ(task.execution_chain_count, 4);
    ASSERT_EQ(strcmp(task.execution_chain[0], "warehouse_loaded"), 0);
    ASSERT_EQ(strcmp(task.execution_chain[3], "multi_source_dijkstra_completed"), 0);
    ASSERT_NEAR(task.distances[4], 6.0, 1.0e-12);
    hala_graph_path_task_release(&task);
    hala_graph_store_release(&transport);
    PASS();
}

TEST(graph_foundation_flow_benchmark_hook_reuses_path_chain) {
    hala_graph_store_t transport;
    hala_graph_flow_benchmark_t benchmark;
    memset(&transport, 0, sizeof(transport));
    memset(&benchmark, 0, sizeof(benchmark));
    ASSERT_EQ(hala_graph_freeze_build_transport_replayed_sample(&transport), HALA_OK);
    ASSERT_EQ(
        hala_graph_freeze_build_max_flow_benchmark_sample(&transport, &benchmark),
        HALA_OK);
    ASSERT_EQ(benchmark.meta.object_kind, HALA_GRAPH_OBJECT_FLOW_BENCHMARK);
    ASSERT_EQ(strcmp(benchmark.benchmark_group, "graph_path_stable_chain"), 0);
    ASSERT_EQ(benchmark.execution_chain_count, 5);
    ASSERT_EQ(strcmp(benchmark.execution_chain[2], "csr_csc_ready"), 0);
    ASSERT_EQ(strcmp(benchmark.execution_chain[4], "min_cut_completed"), 0);
    ASSERT_NEAR(benchmark.max_flow_value, 8.0, 1.0e-12);
    ASSERT_NEAR(benchmark.min_cut_value, 8.0, 1.0e-12);
    ASSERT_EQ_I64(benchmark.push_count, 11);
    ASSERT_EQ_I64(benchmark.pop_count, 8);
    ASSERT_EQ_I64(benchmark.relax_count, 8);
    ASSERT_EQ_I64(benchmark.augment_count, 2);
    ASSERT_EQ(benchmark.source_partition_count, 3);
    ASSERT_EQ(benchmark.sink_partition_count, 2);
    ASSERT_EQ(benchmark.source_partition_nodes[0], 0);
    ASSERT_EQ(benchmark.source_partition_nodes[1], 1);
    ASSERT_EQ(benchmark.source_partition_nodes[2], 2);
    ASSERT_EQ(benchmark.sink_partition_nodes[0], 3);
    ASSERT_EQ(benchmark.sink_partition_nodes[1], 4);
    hala_graph_flow_benchmark_release(&benchmark);
    hala_graph_store_release(&transport);
    PASS();
}

TEST(graph_foundation_community_report_matches_frozen_bridge_baseline) {
    hala_graph_store_t community;
    hala_graph_community_report_t report;
    int saw_bridge_23 = 0;
    int saw_bridge_56 = 0;
    int saw_bridge_67 = 0;
    int i = 0;
    memset(&community, 0, sizeof(community));
    memset(&report, 0, sizeof(report));
    ASSERT_EQ(hala_graph_freeze_build_community_network_sample(&community), HALA_OK);
    ASSERT_EQ(hala_graph_freeze_build_community_report_sample(&community, &report), HALA_OK);
    ASSERT_EQ(report.meta.object_kind, HALA_GRAPH_OBJECT_COMMUNITY_REPORT);
    ASSERT_EQ(report.algorithm, HALA_GRAPH_COMMUNITY_LABEL_PROPAGATION);
    ASSERT_EQ(report.node_count, 8);
    ASSERT_EQ(report.community_count, 3);
    ASSERT_EQ(report.scc_count, 0);
    ASSERT_EQ(report.bridge_count, 3);
    ASSERT_NEAR(report.modularity, 0.5742061258105545, 1.0e-12);
    ASSERT_EQ_I64(report.iteration_count, 2);
    ASSERT_EQ(report.diagnostic_count, 1);
    ASSERT_EQ(report.trace.step_count, 1);
    ASSERT_EQ(strcmp(report.trace.steps[0].stage, "community_report_frozen"), 0);
    ASSERT_EQ(report.membership[0], 0);
    ASSERT_EQ(report.membership[1], 0);
    ASSERT_EQ(report.membership[2], 0);
    ASSERT_EQ(report.membership[3], 1);
    ASSERT_EQ(report.membership[4], 1);
    ASSERT_EQ(report.membership[5], 1);
    ASSERT_EQ(report.membership[6], 2);
    ASSERT_EQ(report.membership[7], 2);
    for (i = 0; i < report.bridge_count; ++i) {
        int32_t src = report.bridge_src[i];
        int32_t dst = report.bridge_dst[i];
        if ((src == 2 && dst == 3) || (src == 3 && dst == 2)) {
            saw_bridge_23 = 1;
        } else if ((src == 5 && dst == 6) || (src == 6 && dst == 5)) {
            saw_bridge_56 = 1;
        } else if ((src == 6 && dst == 7) || (src == 7 && dst == 6)) {
            saw_bridge_67 = 1;
        }
    }
    ASSERT_TRUE(saw_bridge_23);
    ASSERT_TRUE(saw_bridge_56);
    ASSERT_TRUE(saw_bridge_67);
    hala_graph_community_report_release(&report);
    hala_graph_store_release(&community);
    PASS();
}

TEST(graph_foundation_community_report_rerun_clears_bridge_state) {
    hala_graph_store_t community;
    hala_graph_store_t knowledge;
    hala_graph_community_report_t report;
    memset(&community, 0, sizeof(community));
    memset(&knowledge, 0, sizeof(knowledge));
    memset(&report, 0, sizeof(report));
    ASSERT_EQ(hala_graph_freeze_build_community_network_sample(&community), HALA_OK);
    ASSERT_EQ(
        hala_graph_community_report_init(
            &report,
            NULL,
            HALA_GRAPH_COMMUNITY_LABEL_PROPAGATION),
        HALA_OK);
    ASSERT_EQ(hala_graph_community_report_run(&report, &community), HALA_OK);
    ASSERT_EQ(report.bridge_count, 3);
    ASSERT_EQ(report.diagnostic_count, 1);
    ASSERT_EQ(hala_graph_freeze_build_knowledge_graph_sample(&knowledge), HALA_OK);
    ASSERT_EQ(hala_graph_community_report_run(&report, &knowledge), HALA_OK);
    ASSERT_EQ(report.node_count, knowledge.node_count);
    ASSERT_EQ(report.community_count, knowledge.node_count);
    ASSERT_EQ(report.scc_count, knowledge.node_count);
    ASSERT_EQ(report.bridge_count, 0);
    ASSERT_TRUE(report.bridge_src == NULL);
    ASSERT_TRUE(report.bridge_dst == NULL);
    ASSERT_EQ(report.diagnostic_count, 1);
    ASSERT_NEAR(report.modularity, 0.0, 1.0e-12);
    ASSERT_EQ_I64(report.iteration_count, 1);
    hala_graph_community_report_release(&report);
    hala_graph_store_release(&knowledge);
    hala_graph_store_release(&community);
    PASS();
}

TEST(graph_foundation_workspace_entry_builds_and_validates) {
    hala_graph_freeze_workspace_entry_t entry;
    memset(&entry, 0, sizeof(entry));
    ASSERT_EQ(hala_graph_freeze_workspace_entry_build(&entry), HALA_OK);
    ASSERT_EQ(strcmp(entry.entry_id, "workspace_entry.graph.foundation"), 0);
    ASSERT_EQ(strcmp(entry.packet_id, hala_graph_freeze_packet_id()), 0);
    ASSERT_EQ(strcmp(entry.stage_name, hala_graph_freeze_stage_name()), 0);
    ASSERT_EQ(strcmp(entry.version_semantics, hala_graph_freeze_version_semantics()), 0);
    ASSERT_EQ(entry.route_contract_count, hala_graph_freeze_workspace_route_count());
    ASSERT_EQ(entry.template_asset_count, hala_graph_freeze_template_asset_count());
    ASSERT_EQ(entry.public_sample_count, hala_graph_freeze_public_sample_count());
    ASSERT_EQ(entry.stage_checklist_count, hala_graph_freeze_stage_checklist_count());
    ASSERT_EQ(
        entry.formal_asset_return_path_count,
        hala_graph_freeze_formal_asset_return_path_count());
    ASSERT_EQ(entry.table_contract_count, hala_graph_freeze_table_contract_count());
    ASSERT_EQ(entry.hardware_plan_count, hala_graph_freeze_hardware_plan_count());
    ASSERT_EQ(entry.integration_target_count, hala_graph_freeze_integration_target_count());
    ASSERT_EQ(entry.frozen_asset_count, hala_graph_freeze_frozen_asset_count());
    ASSERT_TRUE(entry.asset_inventory_ready);
    ASSERT_TRUE(entry.bundle_assets_ready);
    ASSERT_TRUE(entry.route_contract_ready);
    ASSERT_TRUE(entry.public_sample_ready);
    ASSERT_TRUE(entry.stage_checklist_ready);
    ASSERT_TRUE(entry.table_contract_coverage_ready);
    ASSERT_TRUE(entry.formal_asset_return_ready);
    ASSERT_TRUE(entry.hardware_plan_ready);
    ASSERT_TRUE(entry.acceptance_ready);
    ASSERT_TRUE(entry.workspace_ready);
    ASSERT_TRUE(entry.diagnostics != NULL);
    ASSERT_TRUE(entry.diagnostic_count >= 12);
    ASSERT_EQ(hala_graph_freeze_workspace_entry_validate(&entry), HALA_OK);
    hala_graph_freeze_workspace_entry_release(&entry);
    PASS();
}

TEST(graph_foundation_workspace_entry_validation_detects_drift) {
    hala_graph_freeze_workspace_entry_t entry;
    memset(&entry, 0, sizeof(entry));
    ASSERT_EQ(hala_graph_freeze_workspace_entry_build(&entry), HALA_OK);
    entry.route_contract_count -= 1;
    ASSERT_EQ(
        (int)hala_graph_freeze_workspace_entry_validate(&entry),
        (int)HALA_ERR_STATE);
    hala_graph_freeze_workspace_entry_release(&entry);
    PASS();
}

TEST(graph_foundation_graphml_round_trip_preserves_frozen_warehouse) {
    hala_graph_store_t original;
    hala_graph_store_t imported;
    hala_graph_compare_t compare;
    const hala_graph_attr_value_t* value = NULL;
    char graphml_path[HALA_GRAPH_PATH_MAX];
    memset(&original, 0, sizeof(original));
    memset(&imported, 0, sizeof(imported));
    memset(&compare, 0, sizeof(compare));
    memset(graphml_path, 0, sizeof(graphml_path));
    ASSERT_TRUE(graph_test_make_temp_file_path(graphml_path, sizeof(graphml_path), ".graphml"));
    ASSERT_EQ(hala_graph_freeze_build_knowledge_graph_sample(&original), HALA_OK);
    ASSERT_EQ(hala_graph_store_export_graphml(&original, graphml_path), HALA_OK);
    ASSERT_EQ(hala_graph_store_import_graphml(&imported, graphml_path), HALA_OK);
    ASSERT_EQ(imported.meta.source_format, HALA_GRAPH_FORMAT_GRAPHML);
    ASSERT_EQ(strcmp(imported.meta.object_id, original.meta.object_id), 0);
    ASSERT_EQ(imported.node_count, original.node_count);
    ASSERT_EQ_I64(imported.edge_count, original.edge_count);
    ASSERT_EQ(imported.node_attrs.field_count, original.node_attrs.field_count);
    ASSERT_EQ(imported.edge_attrs.field_count, original.edge_attrs.field_count);
    ASSERT_EQ(strcmp(imported.node_attrs.fields[0].name, "label"), 0);
    ASSERT_EQ(strcmp(imported.edge_attrs.fields[0].name, "relation"), 0);
    value = hala_graph_attr_table_get(&imported.node_attrs, 0, 0);
    ASSERT_TRUE(value != NULL);
    ASSERT_EQ(value->type, HALA_GRAPH_ATTR_TEXT_UTF8);
    ASSERT_EQ(strcmp(value->data.text, "HaLa"), 0);
    value = hala_graph_attr_table_get(&imported.node_attrs, 5, 2);
    ASSERT_TRUE(value != NULL);
    ASSERT_EQ(value->type, HALA_GRAPH_ATTR_FLOAT64);
    ASSERT_NEAR(value->data.f64, 0.84, 1.0e-12);
    value = hala_graph_attr_table_get(&imported.edge_attrs, 0, 0);
    ASSERT_TRUE(value != NULL);
    ASSERT_EQ(value->type, HALA_GRAPH_ATTR_TEXT_UTF8);
    ASSERT_EQ(strcmp(value->data.text, "owns"), 0);
    value = hala_graph_attr_table_get(&imported.edge_attrs, 0, 1);
    ASSERT_TRUE(value != NULL);
    ASSERT_EQ(value->type, HALA_GRAPH_ATTR_FLOAT64);
    ASSERT_NEAR(value->data.f64, 0.97, 1.0e-12);
    ASSERT_NEAR(imported.edges[0].weight, 1.0, 1.0e-12);
    ASSERT_EQ(hala_graph_store_compare(&original, &imported, &compare), HALA_OK);
    ASSERT_TRUE(compare.same_direction);
    ASSERT_TRUE(compare.same_node_count);
    ASSERT_TRUE(compare.same_edge_count);
    ASSERT_NEAR(compare.weight_l1_delta, 0.0, 1.0e-12);
    ASSERT_EQ(imported.trace.step_count, 1);
    ASSERT_EQ(strcmp(imported.trace.steps[0].stage, "graphml_imported"), 0);
    (void)remove(graphml_path);
    hala_graph_store_release(&imported);
    hala_graph_store_release(&original);
    PASS();
}

TEST(graph_foundation_gexf_round_trip_preserves_typed_attributes) {
    hala_graph_store_t original;
    hala_graph_store_t imported;
    hala_graph_compare_t compare;
    const hala_graph_attr_value_t* value = NULL;
    char gexf_path[HALA_GRAPH_PATH_MAX];
    memset(&original, 0, sizeof(original));
    memset(&imported, 0, sizeof(imported));
    memset(&compare, 0, sizeof(compare));
    memset(gexf_path, 0, sizeof(gexf_path));
    ASSERT_TRUE(graph_test_make_temp_file_path(gexf_path, sizeof(gexf_path), ".gexf"));
    ASSERT_EQ(graph_test_build_typed_roundtrip_store(&original), HALA_OK);
    ASSERT_EQ(hala_graph_store_export_gexf(&original, gexf_path), HALA_OK);
    ASSERT_TRUE(graph_test_file_contains(gexf_path, "label=\"alpha\""));
    ASSERT_EQ(hala_graph_store_import_gexf(&imported, gexf_path), HALA_OK);
    ASSERT_EQ(imported.meta.source_format, HALA_GRAPH_FORMAT_GEXF);
    ASSERT_EQ(strcmp(imported.meta.object_id, original.meta.object_id), 0);
    ASSERT_EQ(imported.meta.directed, 1);
    ASSERT_EQ(imported.node_count, 3);
    ASSERT_EQ_I64(imported.edge_count, 2);
    ASSERT_EQ(imported.node_attrs.field_count, 3);
    ASSERT_EQ(imported.edge_attrs.field_count, 2);
    value = hala_graph_attr_table_get(&imported.node_attrs, 2, 0);
    ASSERT_TRUE(value != NULL);
    ASSERT_EQ(value->type, HALA_GRAPH_ATTR_TEXT_UTF8);
    ASSERT_EQ(strcmp(value->data.text, "gamma"), 0);
    value = hala_graph_attr_table_get(&imported.node_attrs, 2, 1);
    ASSERT_TRUE(value != NULL);
    ASSERT_EQ(value->type, HALA_GRAPH_ATTR_INT64);
    ASSERT_EQ_I64(value->data.i64, 30);
    value = hala_graph_attr_table_get(&imported.node_attrs, 1, 2);
    ASSERT_TRUE(value != NULL);
    ASSERT_EQ(value->type, HALA_GRAPH_ATTR_BOOL);
    ASSERT_EQ(value->data.b32, 0);
    value = hala_graph_attr_table_get(&imported.edge_attrs, 1, 0);
    ASSERT_TRUE(value != NULL);
    ASSERT_EQ(value->type, HALA_GRAPH_ATTR_TEXT_UTF8);
    ASSERT_EQ(strcmp(value->data.text, "fallback"), 0);
    value = hala_graph_attr_table_get(&imported.edge_attrs, 1, 1);
    ASSERT_TRUE(value != NULL);
    ASSERT_EQ(value->type, HALA_GRAPH_ATTR_BOOL);
    ASSERT_EQ(value->data.b32, 0);
    ASSERT_NEAR(imported.edges[0].weight, 2.5, 1.0e-12);
    ASSERT_NEAR(imported.edges[1].weight, 4.0, 1.0e-12);
    ASSERT_EQ(hala_graph_store_compare(&original, &imported, &compare), HALA_OK);
    ASSERT_TRUE(compare.same_direction);
    ASSERT_TRUE(compare.same_node_count);
    ASSERT_TRUE(compare.same_edge_count);
    ASSERT_NEAR(compare.weight_l1_delta, 0.0, 1.0e-12);
    ASSERT_EQ(imported.trace.step_count, 1);
    ASSERT_EQ(strcmp(imported.trace.steps[0].stage, "gexf_imported"), 0);
    (void)remove(gexf_path);
    hala_graph_store_release(&imported);
    hala_graph_store_release(&original);
    PASS();
}

TEST(graph_foundation_csr_binary_round_trip_preserves_typed_attributes) {
    hala_graph_store_t original;
    hala_graph_store_t imported;
    hala_graph_compare_t compare;
    const hala_graph_attr_value_t* value = NULL;
    char csr_path[HALA_GRAPH_PATH_MAX];
    memset(&original, 0, sizeof(original));
    memset(&imported, 0, sizeof(imported));
    memset(&compare, 0, sizeof(compare));
    memset(csr_path, 0, sizeof(csr_path));
    ASSERT_TRUE(graph_test_make_temp_file_path(csr_path, sizeof(csr_path), ".hgc"));
    ASSERT_EQ(graph_test_build_typed_roundtrip_store(&original), HALA_OK);
    ASSERT_EQ(hala_graph_store_export_csr_binary(&original, csr_path), HALA_OK);
    ASSERT_EQ(hala_graph_store_import_csr_binary(&imported, csr_path), HALA_OK);
    ASSERT_EQ(imported.meta.source_format, HALA_GRAPH_FORMAT_CSR_BINARY);
    ASSERT_EQ(strcmp(imported.meta.object_id, original.meta.object_id), 0);
    ASSERT_EQ(imported.meta.directed, 1);
    ASSERT_EQ(imported.node_count, 3);
    ASSERT_EQ_I64(imported.edge_count, 2);
    ASSERT_EQ_I64(imported.csr.nnz, original.csr.nnz);
    ASSERT_EQ_I64(imported.csc.nnz, original.csc.nnz);
    value = hala_graph_attr_table_get(&imported.node_attrs, 2, 0);
    ASSERT_TRUE(value != NULL);
    ASSERT_EQ(value->type, HALA_GRAPH_ATTR_TEXT_UTF8);
    ASSERT_EQ(strcmp(value->data.text, "gamma"), 0);
    value = hala_graph_attr_table_get(&imported.node_attrs, 2, 1);
    ASSERT_TRUE(value != NULL);
    ASSERT_EQ(value->type, HALA_GRAPH_ATTR_INT64);
    ASSERT_EQ_I64(value->data.i64, 30);
    value = hala_graph_attr_table_get(&imported.node_attrs, 1, 2);
    ASSERT_TRUE(value != NULL);
    ASSERT_EQ(value->type, HALA_GRAPH_ATTR_BOOL);
    ASSERT_EQ(value->data.b32, 0);
    value = hala_graph_attr_table_get(&imported.edge_attrs, 1, 0);
    ASSERT_TRUE(value != NULL);
    ASSERT_EQ(value->type, HALA_GRAPH_ATTR_TEXT_UTF8);
    ASSERT_EQ(strcmp(value->data.text, "fallback"), 0);
    value = hala_graph_attr_table_get(&imported.edge_attrs, 1, 1);
    ASSERT_TRUE(value != NULL);
    ASSERT_EQ(value->type, HALA_GRAPH_ATTR_BOOL);
    ASSERT_EQ(value->data.b32, 0);
    ASSERT_EQ(imported.trace.step_count, 1);
    ASSERT_EQ(strcmp(imported.trace.steps[0].stage, "csr_binary_imported"), 0);
    ASSERT_EQ(hala_graph_store_compare(&original, &imported, &compare), HALA_OK);
    ASSERT_TRUE(compare.same_direction);
    ASSERT_TRUE(compare.same_node_count);
    ASSERT_TRUE(compare.same_edge_count);
    ASSERT_NEAR(compare.weight_l1_delta, 0.0, 1.0e-12);
    (void)remove(csr_path);
    hala_graph_store_release(&imported);
    hala_graph_store_release(&original);
    PASS();
}

TEST(graph_foundation_csc_binary_round_trip_preserves_frozen_warehouse) {
    hala_graph_store_t original;
    hala_graph_store_t imported;
    hala_graph_compare_t compare;
    const hala_graph_attr_value_t* value = NULL;
    char csc_path[HALA_GRAPH_PATH_MAX];
    memset(&original, 0, sizeof(original));
    memset(&imported, 0, sizeof(imported));
    memset(&compare, 0, sizeof(compare));
    memset(csc_path, 0, sizeof(csc_path));
    ASSERT_TRUE(graph_test_make_temp_file_path(csc_path, sizeof(csc_path), ".hgs"));
    ASSERT_EQ(hala_graph_freeze_build_knowledge_graph_sample(&original), HALA_OK);
    ASSERT_EQ(hala_graph_store_export_csc_binary(&original, csc_path), HALA_OK);
    ASSERT_EQ(hala_graph_store_import_csc_binary(&imported, csc_path), HALA_OK);
    ASSERT_EQ(imported.meta.source_format, HALA_GRAPH_FORMAT_CSC_BINARY);
    ASSERT_EQ(strcmp(imported.meta.object_id, original.meta.object_id), 0);
    ASSERT_EQ(imported.meta.directed, 1);
    ASSERT_EQ(imported.node_count, original.node_count);
    ASSERT_EQ_I64(imported.edge_count, original.edge_count);
    ASSERT_EQ(imported.node_attrs.field_count, original.node_attrs.field_count);
    ASSERT_EQ(imported.edge_attrs.field_count, original.edge_attrs.field_count);
    value = hala_graph_attr_table_get(&imported.node_attrs, 0, 0);
    ASSERT_TRUE(value != NULL);
    ASSERT_EQ(value->type, HALA_GRAPH_ATTR_TEXT_UTF8);
    ASSERT_EQ(strcmp(value->data.text, "HaLa"), 0);
    value = hala_graph_attr_table_get(&imported.node_attrs, 5, 2);
    ASSERT_TRUE(value != NULL);
    ASSERT_EQ(value->type, HALA_GRAPH_ATTR_FLOAT64);
    ASSERT_NEAR(value->data.f64, 0.84, 1.0e-12);
    value = hala_graph_attr_table_get(&imported.edge_attrs, 0, 0);
    ASSERT_TRUE(value != NULL);
    ASSERT_EQ(value->type, HALA_GRAPH_ATTR_TEXT_UTF8);
    ASSERT_EQ(strcmp(value->data.text, "owns"), 0);
    value = hala_graph_attr_table_get(&imported.edge_attrs, 0, 1);
    ASSERT_TRUE(value != NULL);
    ASSERT_EQ(value->type, HALA_GRAPH_ATTR_FLOAT64);
    ASSERT_NEAR(value->data.f64, 0.97, 1.0e-12);
    ASSERT_TRUE(imported.trace.step_count > 0);
    ASSERT_EQ(
        strcmp(imported.trace.steps[imported.trace.step_count - 1].stage, "csc_binary_imported"),
        0);
    ASSERT_EQ(hala_graph_store_compare(&original, &imported, &compare), HALA_OK);
    ASSERT_TRUE(compare.same_direction);
    ASSERT_TRUE(compare.same_node_count);
    ASSERT_TRUE(compare.same_edge_count);
    ASSERT_NEAR(compare.weight_l1_delta, 0.0, 1.0e-12);
    (void)remove(csc_path);
    hala_graph_store_release(&imported);
    hala_graph_store_release(&original);
    PASS();
}

TEST(graph_foundation_storage_snapshot_freezes_sparse_audit_fields) {
    hala_graph_store_t store;
    hala_graph_storage_snapshot_t snapshot;
    memset(&store, 0, sizeof(store));
    memset(&snapshot, 0, sizeof(snapshot));

    ASSERT_EQ(hala_graph_freeze_build_transport_replayed_sample(&store), HALA_OK);
    ASSERT_EQ(hala_graph_store_storage_snapshot(&store, &snapshot), HALA_OK);
    ASSERT_EQ(strcmp(snapshot.object_id, "graph-warehouse-transport-replayed-v1"), 0);
    ASSERT_EQ(snapshot.node_count, 5);
    ASSERT_EQ_I64(snapshot.edge_count, 7);
    ASSERT_EQ_I64(snapshot.active_edge_count, 6);
    ASSERT_EQ_I64(snapshot.csr_slot_count, 12);
    ASSERT_EQ_I64(snapshot.csc_slot_count, 12);
    ASSERT_EQ_I64(snapshot.storage_bytes, 480);
    ASSERT_EQ_I64(snapshot.dense_baseline_bytes, 200);
    ASSERT_NEAR(snapshot.compression_ratio, 0.4166666666666667, 1.0e-12);
    ASSERT_NEAR(snapshot.bytes_per_active_edge, 80.0, 1.0e-12);
    ASSERT_TRUE(snapshot.diagnostic_count > 0);
    ASSERT_TRUE(snapshot.ready);
    ASSERT_EQ(
        (int)hala_graph_store_storage_snapshot(NULL, &snapshot),
        (int)HALA_ERR_NULL_PTR);
    ASSERT_EQ(
        (int)hala_graph_store_storage_snapshot(&store, NULL),
        (int)HALA_ERR_NULL_PTR);

    hala_graph_store_release(&store);
    PASS();
}

TEST(graph_foundation_frozen_asset_loader_supports_named_bundle_access) {
    size_t text_size = 0u;
    const char* asset_name = NULL;
    const char* asset_path = NULL;
    char tiny_buffer[8];
    char* text = NULL;
    memset(tiny_buffer, 0, sizeof(tiny_buffer));
    ASSERT_EQ(
        hala_graph_freeze_frozen_asset_name_count(),
        hala_graph_freeze_frozen_asset_count());
    asset_name = hala_graph_freeze_frozen_asset_name_at(0);
    ASSERT_TRUE(asset_name != NULL);
    ASSERT_EQ(strcmp(asset_name, "foundation_packet"), 0);
    asset_path = hala_graph_freeze_frozen_asset_path_by_name("hardware_plans");
    ASSERT_TRUE(asset_path != NULL);
    ASSERT_EQ(strcmp(asset_path, "rsrc/hala-graph/assets/graph_hardware_plans.json"), 0);
    ASSERT_EQ(
        hala_graph_freeze_load_frozen_asset_text("hardware_plans", NULL, 0u, &text_size),
        HALA_OK);
    ASSERT_TRUE(text_size > 0u);
    tiny_buffer[0] = 'x';
    ASSERT_EQ(
        (int)hala_graph_freeze_load_frozen_asset_text(
            "hardware_plans",
            tiny_buffer,
            sizeof(tiny_buffer),
            &text_size),
        (int)HALA_ERR_INVALID_ARG);
    ASSERT_EQ(tiny_buffer[0], '\0');
    text = (char*)hala_alloc(text_size + 1u);
    ASSERT_TRUE(text != NULL);
    ASSERT_EQ(
        hala_graph_freeze_load_frozen_asset_text(
            "hardware_plans",
            text,
            text_size + 1u,
            &text_size),
        HALA_OK);
    ASSERT_TRUE(strstr(text, "\"bundle_id\": \"graph_hardware_plans_v1\"") != NULL);
    ASSERT_TRUE(strstr(text, "\"scheduler_lane\": \"graph.foundation.cpu.avx2\"") != NULL);
    ASSERT_EQ(
        (int)hala_graph_freeze_load_frozen_asset_text("missing", NULL, 0u, &text_size),
        (int)HALA_ERR_INVALID_ARG);
    ASSERT_EQ(text_size, 0u);
    hala_free(text);
    PASS();
}

TEST(graph_foundation_archives_full_frozen_asset_bundle) {
    hala_graph_archived_asset_t archived[17];
    int32_t archived_count = 0;
    char root_path[HALA_GRAPH_PATH_MAX];
    memset(archived, 0, sizeof(archived));
    memset(root_path, 0, sizeof(root_path));
    ASSERT_TRUE(graph_test_make_temp_root(root_path, sizeof(root_path)));
    ASSERT_EQ(
        strcmp(
            hala_graph_freeze_frozen_asset_path_at(0),
            "rsrc/hala-graph/assets/graph_foundation_freeze.json"),
        0);
    ASSERT_EQ(
        strcmp(
            hala_graph_freeze_frozen_asset_path_at(16),
            "rsrc/hala-graph/assets/community_report.json"),
        0);
    ASSERT_EQ(
        hala_graph_freeze_archive_assets(
            root_path,
            archived,
            hala_graph_freeze_frozen_asset_count(),
            &archived_count),
        HALA_OK);
    ASSERT_EQ(archived_count, hala_graph_freeze_frozen_asset_count());
    ASSERT_EQ(
        strcmp(
            archived[0].asset_path,
            "rsrc/hala-graph/assets/graph_foundation_freeze.json"),
        0);
    ASSERT_TRUE(
        graph_test_file_contains(
            archived[0].archived_path,
            "\"packet\": \"P1-GRAPH-FOUNDATION-001\""));
    ASSERT_TRUE(
        graph_test_file_contains(
            archived[16].archived_path,
            "\"object_kind\": \"community_discovery_report\""));
    graph_test_cleanup_archive(root_path, archived, archived_count);
    PASS();
}

TEST(graph_foundation_store_lifecycle_uses_shared_memory_stats) {
    hala_graph_store_t store;
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;

    memset(&store, 0, sizeof(store));
    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    ASSERT_EQ(graph_test_build_typed_roundtrip_store(&store), HALA_OK);

    during = hala_mem_get_stats();
    ASSERT_TRUE(during.alloc_count > before.alloc_count);
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.peak_bytes >= during.bytes_allocated);

    hala_graph_store_release(&store);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_graph_freeze");
    RUN_TEST(graph_foundation_self_test_passes);
    RUN_TEST(graph_foundation_acceptance_cases_pass);
    RUN_TEST(graph_foundation_workspace_catalog_ready);
    RUN_TEST(graph_foundation_formal_object_kind_enumeration_stays_typed);
    RUN_TEST(graph_foundation_builtin_warehouse_loader_materializes_formal_assets);
    RUN_TEST(graph_foundation_builtin_workflow_loaders_materialize_formal_assets);
    RUN_TEST(graph_foundation_builtin_community_report_loader_materializes_formal_asset);
    RUN_TEST(graph_foundation_public_sample_lookup_resolves_formal_object_chain);
    RUN_TEST(graph_foundation_readiness_report_is_green);
    RUN_TEST(graph_first_usable_progression_and_readiness_are_traceable);
    RUN_TEST(graph_first_usable_promotion_gate_tracks_csr_csc_interop);
    RUN_TEST(graph_first_usable_promotion_gate_tracks_path_task_stability);
    RUN_TEST(graph_first_usable_promotion_gate_rejects_non_first_usable_capability);
    RUN_TEST(graph_foundation_path_task_uses_frozen_benchmark_language);
    RUN_TEST(graph_foundation_flow_benchmark_hook_reuses_path_chain);
    RUN_TEST(graph_foundation_community_report_matches_frozen_bridge_baseline);
    RUN_TEST(graph_foundation_community_report_rerun_clears_bridge_state);
    RUN_TEST(graph_foundation_workspace_entry_builds_and_validates);
    RUN_TEST(graph_foundation_workspace_entry_validation_detects_drift);
    RUN_TEST(graph_foundation_graphml_round_trip_preserves_frozen_warehouse);
    RUN_TEST(graph_foundation_gexf_round_trip_preserves_typed_attributes);
    RUN_TEST(graph_foundation_csr_binary_round_trip_preserves_typed_attributes);
    RUN_TEST(graph_foundation_csc_binary_round_trip_preserves_frozen_warehouse);
    RUN_TEST(graph_foundation_storage_snapshot_freezes_sparse_audit_fields);
    RUN_TEST(graph_foundation_frozen_asset_loader_supports_named_bundle_access);
    RUN_TEST(graph_foundation_archives_full_frozen_asset_bundle);
    RUN_TEST(graph_foundation_store_lifecycle_uses_shared_memory_stats);
    TEST_SUITE_END();
    return g_tests_failed ? 1 : 0;
}
