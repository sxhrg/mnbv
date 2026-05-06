#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif

#include "hala_graph_freeze.h"
#include "../../include/hala_memory.h"

#include <ctype.h>
#include <errno.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#if defined(_WIN32)
#include <windows.h>
#endif

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

#define HALA_GRAPH_TOL 1e-12
#define HALA_GRAPH_COUNT_OF(x) ((int32_t)(sizeof(x) / sizeof((x)[0])))
#define HALA_GRAPH_TEMP_PATH_MAX HALA_GRAPH_PATH_MAX
#define HALA_GRAPH_BINARY_MAGIC_LEN 8u
#define HALA_GRAPH_BINARY_VERSION 1u

typedef struct {
    int32_t src;
    int32_t dst;
    double weight;
} hala_graph_hash_edge_t;

typedef struct {
    double dist;
    int32_t node;
} hala_graph_heap_item_t;

typedef struct {
    int32_t to;
    int32_t rev;
    int32_t next;
    double cap;
} hala_graph_flow_arc_t;

typedef struct {
    char object_id[HALA_GRAPH_ID_MAX];
    int32_t directed;
    int32_t node_count;
    int64_t edge_count;
    hala_graph_attr_field_t* node_fields;
    int32_t node_field_count;
    hala_graph_attr_field_t* edge_fields;
    int32_t edge_field_count;
} hala_graph_import_plan_t;

typedef struct {
    char* external_id;
    int32_t index;
} hala_graph_import_node_ref_t;

typedef struct {
    hala_graph_import_node_ref_t* items;
    int32_t count;
    int32_t capacity;
} hala_graph_import_node_map_t;

static const unsigned char hala_graph_freeze_binary_magic[HALA_GRAPH_BINARY_MAGIC_LEN] = {
    'H', 'L', 'A', 'G', 'B', 'I', 'N', '1'
};

static int hala_graph_freeze_is_path_sep(char ch);

typedef struct {
    const char* asset_name;
    const char* asset_path;
} hala_graph_frozen_asset_binding_t;

static const hala_graph_capability_contract_t hala_graph_freeze_contracts[] = {
    {
        "graph_object_warehouse",
        HALA_GRAPH_CONTRACT_FROZEN_SEMANTICS,
        "warehouse",
        "hala_runtime,hala_container",
        "formal project asset with fingerprint and compare path"
    },
    {
        "dynamic_replay_set",
        HALA_GRAPH_CONTRACT_FROZEN_SEMANTICS,
        "replay_set",
        "graph_object_warehouse",
        "event log is reusable and replays into a frozen store"
    },
    {
        "path_analysis_task_sheet",
        HALA_GRAPH_CONTRACT_FROZEN_SEMANTICS,
        "path_task",
        "graph_object_warehouse",
        "metadata, diagnostics, lineage and stable execution counters"
    },
    {
        "community_discovery_report",
        HALA_GRAPH_CONTRACT_FROZEN_SEMANTICS,
        "community_report",
        "graph_object_warehouse",
        "formal report object with modularity, bridge and scc hooks"
    },
    {
        "csr_csc_compression",
        HALA_GRAPH_CONTRACT_FROZEN_SEMANTICS,
        "csr_csc",
        "hala_container",
        "owned CSR and CSC descriptors exposed through the shared sparse language"
    },
    {
        "graphml_gexf_interop",
        HALA_GRAPH_CONTRACT_FROZEN_SEMANTICS,
        "export",
        "graph_object_warehouse",
        "formal GraphML and GEXF export path for workspace assets"
    },
    {
        "max_flow_min_cut_benchmark_hook",
        HALA_GRAPH_CONTRACT_FROZEN_SEMANTICS,
        "workflow_hook",
        "path_task,replay_set",
        "formal benchmark hook reuses the replay/path chain and publishes stable max-flow/min-cut counters, partitions, and diagnostics"
    }
};

static const hala_graph_acceptance_threshold_t hala_graph_freeze_thresholds_v1 = {
    0.999,
    1000000,
    5000000,
    2.50,
    40.0
};

static const char* hala_graph_freeze_packet_id_v1 = "P1-GRAPH-FOUNDATION-001";
static const char* hala_graph_freeze_stage_v1 = "base_freeze";
static const char* hala_graph_freeze_version_v1 = "graph.foundation.v1";
static const char* hala_graph_freeze_workspace_entry_id_v1 =
    "workspace_entry.graph.foundation";
static const char hala_graph_freeze_template_bundle_asset_path_v1[] =
    "rsrc/hala-graph/assets/graph_template_bundle.json";
static const char hala_graph_freeze_public_sample_bundle_asset_path_v1[] =
    "rsrc/hala-graph/assets/graph_public_samples.json";
static const char hala_graph_freeze_acceptance_manifest_asset_path_v1[] =
    "rsrc/hala-graph/assets/graph_acceptance_manifest.json";
static const char hala_graph_freeze_table_contract_asset_path_v1[] =
    "rsrc/hala-graph/assets/graph_table_contracts.json";
static const char hala_graph_freeze_hardware_plan_asset_path_v1[] =
    "rsrc/hala-graph/assets/graph_hardware_plans.json";

static const char* hala_graph_freeze_public_capabilities_v1[] = {
    "graph_object_warehouse",
    "warehouse_compare_and_archive",
    "dynamic_replay_set",
    "path_analysis_task_sheet",
    "max_flow_min_cut_benchmark_hook",
    "community_discovery_report",
    "csr_csc_compression",
    "graphml_gexf_interop"
};

static const char* hala_graph_freeze_internal_capabilities_v1[] = {
    "neo4j_gds_acceptance_reference",
    "graphblas_template_reference",
    "avx2_traversal_lane_eval",
    "avx512_sparse_batch_lane_eval",
    "gpu_rank_lane_eval"
};

static const hala_graph_workflow_lane_t hala_graph_freeze_workflows_v1[] = {
    {
        "graph_import_structure_cleaning",
        "public",
        2,
        { "graph_object_warehouse", "graphml_gexf_interop" }
    },
    {
        "dynamic_graph_modeling_and_replay",
        "public",
        2,
        { "dynamic_replay_set", "graph_object_warehouse" }
    },
    {
        "path_and_flow_problem_solving",
        "public",
        3,
        {
            "path_analysis_task_sheet",
            "max_flow_min_cut_benchmark_hook",
            "graph_object_warehouse"
        }
    },
    {
        "community_and_structure_diagnostics",
        "public",
        2,
        { "community_discovery_report", "graph_object_warehouse" }
    }
};

static const hala_graph_text_entry_t hala_graph_freeze_alignment_v1[] = {
    {
        "runtime_error_model",
        "hala.core.foundation.DiagnosticRecord"
    },
    {
        "allocator_and_object_pool",
        "graph warehouse and replay assets stay compatible with shared runtime allocation semantics"
    },
    {
        "array_tensor_sparse_container",
        "CSR and CSC descriptors are serialized as shared sparse container layouts"
    },
    {
        "numeric_special_core",
        "advanced numerical estimation must be upstreamed before graph-private branches appear"
    },
    {
        "task_scheduler",
        "path, replay, and community tasks publish stable workflow lanes for the unified scheduler"
    }
};

static const hala_graph_formal_object_t hala_graph_freeze_formal_objects_v1[] = {
    {
        "graph-warehouse-knowledge-v1",
        "Knowledge Graph Warehouse",
        HALA_GRAPH_OBJECT_WAREHOUSE,
        "rsrc/hala-graph/assets/knowledge_graph_warehouse.json",
        "knowledge_entity_relations",
        1,
        { "graph_import_structure_cleaning" },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" },
        1
    },
    {
        "graph-warehouse-transport-base-v1",
        "Transport Graph Warehouse Base",
        HALA_GRAPH_OBJECT_WAREHOUSE,
        "rsrc/hala-graph/assets/transport_graph_warehouse.json",
        "transport_network",
        2,
        { "dynamic_graph_modeling_and_replay", "path_and_flow_problem_solving" },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" },
        1
    },
    {
        "dynamic-replay-transport-v1",
        "Transport Dynamic Replay Set",
        HALA_GRAPH_OBJECT_REPLAY_SET,
        "rsrc/hala-graph/assets/transport_dynamic_replay.json",
        "transport_network",
        2,
        { "dynamic_graph_modeling_and_replay", "path_and_flow_problem_solving" },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" },
        1
    },
    {
        "graph-warehouse-transport-replayed-v1",
        "Transport Graph Warehouse Replayed",
        HALA_GRAPH_OBJECT_WAREHOUSE,
        "rsrc/hala-graph/assets/transport_replayed_graph_warehouse.json",
        "transport_network",
        2,
        { "dynamic_graph_modeling_and_replay", "path_and_flow_problem_solving" },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" },
        1
    },
    {
        "path-task-transport-replayed-v1",
        "Transport Path Analysis Task",
        HALA_GRAPH_OBJECT_PATH_TASK,
        "rsrc/hala-graph/assets/transport_path_task.json",
        "transport_network",
        1,
        { "path_and_flow_problem_solving" },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" },
        1
    },
    {
        "flow-benchmark-transport-replayed-v1",
        "Transport Max Flow Min Cut Benchmark",
        HALA_GRAPH_OBJECT_FLOW_BENCHMARK,
        "rsrc/hala-graph/assets/transport_flow_benchmark.json",
        "transport_network",
        1,
        { "path_and_flow_problem_solving" },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" },
        1
    },
    {
        "graph-warehouse-community-v1",
        "Community Network Warehouse",
        HALA_GRAPH_OBJECT_WAREHOUSE,
        "rsrc/hala-graph/assets/community_network_warehouse.json",
        "community_network_mining",
        1,
        { "community_and_structure_diagnostics" },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" },
        1
    },
    {
        "community-report-network-v1",
        "Community Discovery Report",
        HALA_GRAPH_OBJECT_COMMUNITY_REPORT,
        "rsrc/hala-graph/assets/community_report.json",
        "community_network_mining",
        1,
        { "community_and_structure_diagnostics" },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" },
        1
    }
};

static const hala_graph_acceptance_case_t hala_graph_freeze_acceptance_cases_v1[] = {
    {
        "knowledge_graph_warehouse_freeze_sample",
        "base_freeze",
        "knowledge_entity_relations",
        1,
        { "graph-warehouse-knowledge-v1" },
        1,
        { "graph_import_structure_cleaning" },
        5,
        {
            { "correctness_floor", 0.999 },
            { "metadata_field_completion", 1.0 },
            { "diagnostic_trace_completeness", 1.0 },
            { "version_trace_required", 1.0 },
            { "table_contract_ready", 1.0 }
        },
        "rsrc/hala-graph/assets/knowledge_graph_warehouse.json",
        1
    },
    {
        "transport_replay_path_chain",
        "base_freeze",
        "transport_network",
        5,
        {
            "graph-warehouse-transport-base-v1",
            "dynamic-replay-transport-v1",
            "graph-warehouse-transport-replayed-v1",
            "path-task-transport-replayed-v1",
            "flow-benchmark-transport-replayed-v1"
        },
        2,
        {
            "dynamic_graph_modeling_and_replay",
            "path_and_flow_problem_solving"
        },
        6,
        {
            { "correctness_floor", 0.999 },
            { "min_compression_ratio", 2.5 },
            { "diagnostic_trace_completeness", 1.0 },
            { "version_trace_required", 1.0 },
            { "flow_benchmark_ready", 1.0 },
            { "table_contract_ready", 1.0 }
        },
        "rsrc/hala-graph/assets/transport_flow_benchmark.json",
        1
    },
    {
        "community_report_bridge_baseline",
        "base_freeze",
        "community_network_mining",
        2,
        {
            "graph-warehouse-community-v1",
            "community-report-network-v1"
        },
        1,
        { "community_and_structure_diagnostics" },
        5,
        {
            { "correctness_floor", 0.999 },
            { "bridge_count_min", 3.0 },
            { "diagnostic_trace_completeness", 1.0 },
            { "version_trace_required", 1.0 },
            { "table_contract_ready", 1.0 }
        },
        "rsrc/hala-graph/assets/community_report.json",
        1
    }
};

static const hala_graph_bridge_plan_t hala_graph_freeze_bridge_plans_v1[] = {
    {
        "neo4j_gds_workflow_reference",
        "workflow organization and operator naming comparison only",
        "base_freeze",
        "retain first-party object semantics and compare execution chains against frozen internal assets",
        "mainline assets cover import, replay, path, and community workflows without external bridge dependencies",
        "transport_replay_path_chain"
    },
    {
        "graphblas_template_reference",
        "sparse object model and user hint reference only",
        "base_freeze",
        "promote shared sparse container semantics and keep CSR and CSC emission first-party",
        "CSR and CSC descriptors satisfy storage and interoperability gates using in-repo packet assets",
        "knowledge_graph_warehouse_freeze_sample"
    },
    {
        "networkx_format_compat_reference",
        "formal GraphML and GEXF compatibility envelope and sample parity only",
        "base_freeze",
        "lock format metadata in warehouse assets and keep export serialization first-party",
        "public warehouses round-trip through GraphML and GEXF without temporary scripts",
        "knowledge_graph_warehouse_freeze_sample"
    }
};

static const hala_graph_template_asset_t hala_graph_freeze_template_assets_v1[] = {
    {
        "knowledge_graph_import_template",
        "Knowledge Graph Import Template",
        "knowledge_entity_relations",
        "graph_import_structure_cleaning",
        "rsrc/hala-graph/assets/knowledge_graph_template.json",
        "graph-warehouse-knowledge-v1",
        1,
        { "graph-warehouse-knowledge-v1" },
        1
    },
    {
        "transport_replay_path_template",
        "Transport Replay Path Template",
        "transport_network",
        "path_and_flow_problem_solving",
        "rsrc/hala-graph/assets/transport_replay_template.json",
        "path-task-transport-replayed-v1",
        4,
        {
            "graph-warehouse-transport-base-v1",
            "dynamic-replay-transport-v1",
            "graph-warehouse-transport-replayed-v1",
            "path-task-transport-replayed-v1"
        },
        1
    },
    {
        "community_report_template",
        "Community Discovery Template",
        "community_network_mining",
        "community_and_structure_diagnostics",
        "rsrc/hala-graph/assets/community_report_template.json",
        "community-report-network-v1",
        2,
        {
            "graph-warehouse-community-v1",
            "community-report-network-v1"
        },
        1
    }
};

static const hala_graph_stage_deliverable_t hala_graph_freeze_stage_deliverables_v1[] = {
    {
        "graph_foundation_packet_manifest",
        "documentation",
        "rsrc/hala-graph/assets/graph_foundation_freeze.json",
        "base_freeze",
        "freezes object semantics, cross-module relationships, bridge rules, and integration targets",
        1
    },
    {
        "graph_template_bundle",
        "template",
        "rsrc/hala-graph/assets/graph_template_bundle.json",
        "base_freeze",
        "reusable workflow templates for knowledge graphs, transport replay, and community diagnostics",
        1
    },
    {
        "graph_public_sample_bundle",
        "public_sample",
        "rsrc/hala-graph/assets/graph_public_samples.json",
        "base_freeze",
        "public asset set for direct viewing, reuse, comparison, and archival",
        1
    },
    {
        "graph_acceptance_manifest",
        "performance",
        "rsrc/hala-graph/assets/graph_acceptance_manifest.json",
        "base_freeze",
        "quantitative thresholds for correctness, scale, storage efficiency, and diagnostics",
        1
    },
    {
        "graph_table_contract_bundle",
        "format",
        "rsrc/hala-graph/assets/graph_table_contracts.json",
        "base_freeze",
        "formal Parquet node and edge table contracts publish versioned field metadata for shared visualization, reporting, and database consumers",
        1
    },
    {
        "graph_hardware_plan_bundle",
        "hardware",
        "rsrc/hala-graph/assets/graph_hardware_plans.json",
        "base_freeze",
        "hardware lanes define acceleration gates and stable fallback contracts for AVX2, AVX-512, and GPU paths",
        1
    },
    {
        "graph_transport_path_chain",
        "functional",
        "rsrc/hala-graph/assets/transport_path_task.json",
        "base_freeze",
        "path task sample with full metadata, diagnostics, execution chain, and lineage",
        1
    },
    {
        "graph_community_report_sample",
        "diagnostic",
        "rsrc/hala-graph/assets/community_report.json",
        "base_freeze",
        "community discovery report sample recognized as a formal object type",
        1
    }
};

static const hala_graph_stage_checklist_t hala_graph_freeze_stage_checklist_v1[] = {
    {
        "freeze.object_semantics",
        "object_semantics",
        "Freeze warehouse, replay, path-task, and community-report semantics before capability expansion.",
        6,
        {
            "formal_objects",
            "asset_index",
            "graph_object_warehouse",
            "dynamic_replay_set",
            "path_analysis_task_sheet",
            "community_discovery_report"
        },
        "Object ids, metadata, diagnostics, version traces, and asset catalog entries stay aligned across packet, routes, and public assets.",
        "frozen",
        4,
        {
            "graph_import_structure_cleaning",
            "dynamic_graph_modeling_and_replay",
            "path_and_flow_problem_solving",
            "community_and_structure_diagnostics"
        },
        5,
        {
            "rsrc/hala-graph/assets/graph_foundation_freeze.json",
            "rsrc/hala-graph/assets/knowledge_graph_warehouse.json",
            "rsrc/hala-graph/assets/transport_dynamic_replay.json",
            "rsrc/hala-graph/assets/transport_path_task.json",
            "rsrc/hala-graph/assets/community_report.json"
        }
    },
    {
        "freeze.shared_foundation_reuse",
        "shared_foundation",
        "Freeze runtime, allocator, sparse container, scheduler, and numeric reuse points inside the packet.",
        4,
        {
            "shared_foundation_alignment",
            "capability_commitments",
            "module_relationships",
            "graph_table_contract_bundle"
        },
        "Diagnostics, CSR and CSC layouts, workflow lanes, and caches point to shared foundations instead of graph-private forks.",
        "frozen",
        3,
        {
            "graph_import_structure_cleaning",
            "dynamic_graph_modeling_and_replay",
            "path_and_flow_problem_solving"
        },
        2,
        {
            "rsrc/hala-graph/assets/graph_foundation_freeze.json",
            "rsrc/hala-graph/assets/graph_table_contracts.json"
        }
    },
    {
        "freeze.acceptance_samples_and_public_assets",
        "acceptance_samples",
        "Freeze correctness, scale, compression, diagnostics, templates, and public samples on real scenarios.",
        5,
        {
            "graph_acceptance_manifest",
            "graph_public_sample_bundle",
            "graph_template_bundle",
            "graph_table_contract_bundle",
            "graph_hardware_plan_bundle"
        },
        "Knowledge, transport path-and-flow, and community samples keep thresholds, templates, and public package metadata without temporary scripts.",
        "frozen",
        4,
        {
            "graph_import_structure_cleaning",
            "dynamic_graph_modeling_and_replay",
            "path_and_flow_problem_solving",
            "community_and_structure_diagnostics"
        },
        5,
        {
            "rsrc/hala-graph/assets/graph_acceptance_manifest.json",
            "rsrc/hala-graph/assets/graph_public_samples.json",
            "rsrc/hala-graph/assets/graph_template_bundle.json",
            "rsrc/hala-graph/assets/graph_table_contracts.json",
            "rsrc/hala-graph/assets/graph_hardware_plans.json"
        }
    },
    {
        "freeze.integration_and_return_paths",
        "integration_interfaces",
        "Freeze routes, promotion boundaries, bridge exits, and formal asset return paths before mainline promotion work.",
        4,
        {
            "route_contracts",
            "promotion_rules",
            "bridge_plans",
            "formal_asset_return_paths"
        },
        "Desktop, scheduler, and project routes resolve against frozen objects, and outputs return with lineage and diagnostics.",
        "frozen",
        4,
        {
            "graph_import_structure_cleaning",
            "dynamic_graph_modeling_and_replay",
            "path_and_flow_problem_solving",
            "community_and_structure_diagnostics"
        },
        4,
        {
            "rsrc/hala-graph/assets/graph_foundation_freeze.json",
            "rsrc/hala-graph/assets/transport_dynamic_replay.json",
            "rsrc/hala-graph/assets/transport_path_task.json",
            "rsrc/hala-graph/assets/community_report.json"
        }
    }
};

static const hala_graph_table_contract_t hala_graph_freeze_table_contracts_v1[] = {
    {
        "knowledge_graph_node_table_parquet",
        "Knowledge Graph Node Table Contract",
        "knowledge_entity_relations",
        "node_table",
        "parquet",
        1u,
        1u,
        1,
        { "graph-warehouse-knowledge-v1" },
        1,
        { "node_id" },
        3,
        { "unified_visualization", "unified_report", "unified_database" },
        3,
        {
            { "label", HALA_GRAPH_ATTR_TEXT_UTF8, "", "utf-8", "text" },
            { "entity_type", HALA_GRAPH_ATTR_TEXT_UTF8, "", "utf-8", "text" },
            { "importance", HALA_GRAPH_ATTR_FLOAT64, "score", "ieee754", "f64" }
        }
    },
    {
        "knowledge_graph_edge_table_parquet",
        "Knowledge Graph Edge Table Contract",
        "knowledge_entity_relations",
        "edge_table",
        "parquet",
        1u,
        1u,
        1,
        { "graph-warehouse-knowledge-v1" },
        2,
        { "src", "dst" },
        3,
        { "unified_visualization", "unified_report", "unified_database" },
        3,
        {
            { "relation", HALA_GRAPH_ATTR_TEXT_UTF8, "", "utf-8", "text" },
            { "confidence", HALA_GRAPH_ATTR_FLOAT64, "ratio", "ieee754", "f64" },
            { "strength", HALA_GRAPH_ATTR_FLOAT64, "score", "ieee754", "f64" }
        }
    },
    {
        "transport_graph_node_table_parquet",
        "Transport Graph Node Table Contract",
        "transport_network",
        "node_table",
        "parquet",
        1u,
        1u,
        2,
        { "graph-warehouse-transport-base-v1", "graph-warehouse-transport-replayed-v1" },
        1,
        { "node_id" },
        3,
        { "unified_visualization", "unified_report", "unified_database" },
        2,
        {
            { "label", HALA_GRAPH_ATTR_TEXT_UTF8, "", "utf-8", "text" },
            { "zone", HALA_GRAPH_ATTR_TEXT_UTF8, "", "utf-8", "text" }
        }
    },
    {
        "transport_graph_edge_table_parquet",
        "Transport Graph Edge Table Contract",
        "transport_network",
        "edge_table",
        "parquet",
        1u,
        1u,
        2,
        { "graph-warehouse-transport-base-v1", "graph-warehouse-transport-replayed-v1" },
        3,
        { "src", "dst", "time_begin" },
        3,
        { "unified_visualization", "unified_report", "unified_database" },
        3,
        {
            { "road_type", HALA_GRAPH_ATTR_TEXT_UTF8, "", "utf-8", "text" },
            { "speed_limit", HALA_GRAPH_ATTR_FLOAT64, "kmh", "ieee754", "f64" },
            { "travel_time", HALA_GRAPH_ATTR_FLOAT64, "minute", "ieee754", "f64" }
        }
    },
    {
        "community_network_node_table_parquet",
        "Community Network Node Table Contract",
        "community_network_mining",
        "node_table",
        "parquet",
        1u,
        1u,
        1,
        { "graph-warehouse-community-v1" },
        1,
        { "node_id" },
        3,
        { "unified_visualization", "unified_report", "unified_database" },
        3,
        {
            { "label", HALA_GRAPH_ATTR_TEXT_UTF8, "", "utf-8", "text" },
            { "role", HALA_GRAPH_ATTR_TEXT_UTF8, "", "utf-8", "text" },
            { "importance", HALA_GRAPH_ATTR_FLOAT64, "score", "ieee754", "f64" }
        }
    },
    {
        "community_network_edge_table_parquet",
        "Community Network Edge Table Contract",
        "community_network_mining",
        "edge_table",
        "parquet",
        1u,
        1u,
        1,
        { "graph-warehouse-community-v1" },
        2,
        { "src", "dst" },
        3,
        { "unified_visualization", "unified_report", "unified_database" },
        3,
        {
            { "tie_type", HALA_GRAPH_ATTR_TEXT_UTF8, "", "utf-8", "text" },
            { "confidence", HALA_GRAPH_ATTR_FLOAT64, "ratio", "ieee754", "f64" },
            { "strength", HALA_GRAPH_ATTR_FLOAT64, "score", "ieee754", "f64" }
        }
    }
};

static const hala_graph_public_sample_t hala_graph_freeze_public_samples_v1[] = {
    {
        "knowledge_graph_public_sample",
        "Knowledge Graph Public Sample",
        "knowledge_entity_relations",
        1,
        { "graph_import_structure_cleaning" },
        "rsrc/hala-graph/assets/knowledge_graph_warehouse.json",
        1,
        { "graph-warehouse-knowledge-v1" },
        1,
        { "graph_object_warehouse" },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" },
        1
    },
    {
        "transport_replay_chain_public_sample",
        "Transport Replay Path And Flow Public Sample",
        "transport_network",
        2,
        {
            "dynamic_graph_modeling_and_replay",
            "path_and_flow_problem_solving"
        },
        "rsrc/hala-graph/assets/transport_flow_benchmark.json",
        5,
        {
            "graph-warehouse-transport-base-v1",
            "dynamic-replay-transport-v1",
            "graph-warehouse-transport-replayed-v1",
            "path-task-transport-replayed-v1",
            "flow-benchmark-transport-replayed-v1"
        },
        4,
        {
            "graph_object_warehouse",
            "dynamic_replay_set",
            "path_analysis_task_sheet",
            "flow_benchmark_hook"
        },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" },
        1
    },
    {
        "community_report_public_sample",
        "Community Report Public Sample",
        "community_network_mining",
        1,
        { "community_and_structure_diagnostics" },
        "rsrc/hala-graph/assets/community_report.json",
        2,
        {
            "graph-warehouse-community-v1",
            "community-report-network-v1"
        },
        2,
        { "graph_object_warehouse", "community_discovery_report" },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" },
        1
    }
};

static const hala_graph_promotion_rule_t hala_graph_freeze_promotion_rules_v1[] = {
    {
        "csr_csc_compression",
        HALA_GRAPH_CONTRACT_FROZEN_SEMANTICS,
        HALA_GRAPH_CONTRACT_MAINLINE_READY,
        "first_usable_capability",
        "public warehouses satisfy GraphML and GEXF interop checks and projected compression ratio stays above 2.5 at the 1M-node and 5M-edge gate"
    },
    {
        "path_analysis_task_sheet",
        HALA_GRAPH_CONTRACT_FROZEN_SEMANTICS,
        HALA_GRAPH_CONTRACT_MAINLINE_READY,
        "first_usable_capability",
        "shortest-path task sheet keeps stable diagnostics, lineage, and benchmark counters across the replayed transport chain"
    },
    {
        "community_discovery_report",
        HALA_GRAPH_CONTRACT_FROZEN_SEMANTICS,
        HALA_GRAPH_CONTRACT_MAINLINE_READY,
        "cross_module_coordination",
        "bridge and SCC diagnostics remain aligned with import cleaning and dynamic graph workflows after cross-module integration"
    }
};

static const hala_graph_capability_commitment_t hala_graph_freeze_capability_commitments_v1[] = {
    {
        "graph_object_warehouse_commitment",
        "Graph Object Warehouse",
        2,
        { "graph_object_warehouse", "warehouse_compare_and_archive" },
        HALA_GRAPH_CONTRACT_FROZEN_SEMANTICS,
        "base_freeze",
        "first_usable_capability",
        "public_commitment",
        4,
        {
            "graph_import_structure_cleaning",
            "dynamic_graph_modeling_and_replay",
            "path_and_flow_problem_solving",
            "community_and_structure_diagnostics"
        },
        3,
        {
            "rsrc/hala-graph/assets/knowledge_graph_warehouse.json",
            "rsrc/hala-graph/assets/transport_graph_warehouse.json",
            "rsrc/hala-graph/assets/graph_public_samples.json"
        },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" },
        "Formal graph warehouses are committed as directly viewable, reusable, comparable, and archivable project assets."
    },
    {
        "dynamic_replay_set_commitment",
        "Dynamic Replay Set",
        2,
        { "dynamic_replay_set", "replayed_warehouse_materialization" },
        HALA_GRAPH_CONTRACT_FROZEN_SEMANTICS,
        "base_freeze",
        "first_usable_capability",
        "public_commitment",
        2,
        {
            "dynamic_graph_modeling_and_replay",
            "path_and_flow_problem_solving"
        },
        3,
        {
            "rsrc/hala-graph/assets/transport_dynamic_replay.json",
            "rsrc/hala-graph/assets/transport_replay_template.json",
            "rsrc/hala-graph/assets/transport_replayed_graph_warehouse.json"
        },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" },
        "Dynamic replay stays a reusable workflow asset that materializes replayed warehouses for downstream tasks."
    },
    {
        "path_analysis_task_commitment",
        "Path Analysis Task",
        3,
        {
            "path_analysis_task_sheet",
            "single_source_shortest_path",
            "multi_source_shortest_path"
        },
        HALA_GRAPH_CONTRACT_FROZEN_SEMANTICS,
        "base_freeze",
        "first_usable_capability",
        "public_commitment",
        2,
        {
            "dynamic_graph_modeling_and_replay",
            "path_and_flow_problem_solving"
        },
        3,
        {
            "rsrc/hala-graph/assets/transport_path_task.json",
            "rsrc/hala-graph/assets/transport_dynamic_replay.json",
            "rsrc/hala-graph/assets/graph_acceptance_manifest.json"
        },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" },
        "Shortest-path and multi-source shortest-path commitments are frozen with stable counters, lineage, and diagnostics."
    },
    {
        "community_report_commitment",
        "Community Report",
        3,
        {
            "community_discovery_report",
            "strongly_connected_component_analysis",
            "bridge_edge_analysis"
        },
        HALA_GRAPH_CONTRACT_FROZEN_SEMANTICS,
        "base_freeze",
        "cross_module_coordination",
        "public_commitment",
        3,
        {
            "community_and_structure_diagnostics",
            "graph_import_structure_cleaning",
            "dynamic_graph_modeling_and_replay"
        },
        3,
        {
            "rsrc/hala-graph/assets/community_report.json",
            "rsrc/hala-graph/assets/community_report_template.json",
            "rsrc/hala-graph/assets/community_network_warehouse.json"
        },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" },
        "Community reports commit bridge and SCC diagnostics as formal outputs that stay tied to product workflows."
    },
    {
        "storage_and_interop_commitment",
        "Storage And Interop",
        2,
        { "csr_csc_compression", "graphml_gexf_interop" },
        HALA_GRAPH_CONTRACT_FROZEN_SEMANTICS,
        "base_freeze",
        "first_usable_capability",
        "public_commitment",
        3,
        {
            "graph_import_structure_cleaning",
            "dynamic_graph_modeling_and_replay",
            "path_and_flow_problem_solving"
        },
        3,
        {
            "rsrc/hala-graph/assets/graph_table_contracts.json",
            "rsrc/hala-graph/assets/knowledge_graph_warehouse.json",
            "rsrc/hala-graph/assets/transport_graph_warehouse.json"
        },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" },
        "CSR and CSC compression plus GraphML and GEXF interop are frozen as first-party storage commitments."
    },
    {
        "max_flow_min_cut_benchmark_commitment",
        "Max Flow Min Cut Benchmark",
        1,
        { "max_flow_min_cut_benchmark_hook" },
        HALA_GRAPH_CONTRACT_FROZEN_SEMANTICS,
        "base_freeze",
        "first_usable_capability",
        "public_commitment",
        1,
        { "path_and_flow_problem_solving" },
        2,
        {
            "rsrc/hala-graph/assets/graph_acceptance_manifest.json",
            "rsrc/hala-graph/assets/transport_flow_benchmark.json"
        },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" },
        "Max-flow and min-cut benchmarks are committed as formal transport workflow assets that reuse the replay/path chain counters and publish stable cut diagnostics."
    },
    {
        "external_reference_commitment",
        "External Reference",
        2,
        { "neo4j_gds_acceptance_reference", "graphblas_template_reference" },
        HALA_GRAPH_CONTRACT_INTERNAL_VALIDATION,
        "base_freeze",
        "cross_module_coordination",
        "internal_validation_only",
        3,
        {
            "graph_import_structure_cleaning",
            "dynamic_graph_modeling_and_replay",
            "path_and_flow_problem_solving"
        },
        2,
        {
            "rsrc/hala-graph/assets/graph_foundation_freeze.json",
            "rsrc/hala-graph/assets/graph_template_bundle.json"
        },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" },
        "Neo4j GDS and GraphBLAS stay comparison references only and cannot replace first-party object or workflow ownership."
    },
    {
        "hardware_evaluation_commitment",
        "Hardware Evaluation",
        3,
        {
            "avx2_traversal_lane_eval",
            "avx512_sparse_batch_lane_eval",
            "gpu_rank_lane_eval"
        },
        HALA_GRAPH_CONTRACT_INTERNAL_VALIDATION,
        "base_freeze",
        "performance_convergence",
        "internal_validation_only",
        2,
        {
            "path_and_flow_problem_solving",
            "community_and_structure_diagnostics"
        },
        2,
        {
            "rsrc/hala-graph/assets/graph_hardware_plans.json",
            "rsrc/hala-graph/assets/graph_acceptance_manifest.json"
        },
        1,
        { "task_scheduler" },
        "Hardware acceleration lanes stay internal until they improve user-visible performance without changing frozen object semantics."
    }
};

static const hala_graph_user_role_profile_t hala_graph_freeze_user_role_profiles_v1[] = {
    {
        "graph_algorithm_engineer",
        "Graph Algorithm Engineer",
        "Uses warehouses, replay assets, task sheets, flow benchmarks, and diagnostics to benchmark, compare, and diagnose graph execution chains.",
        3,
        {
            "dynamic_graph_modeling_and_replay",
            "path_and_flow_problem_solving",
            "community_and_structure_diagnostics"
        },
        6,
        {
            "graph_object_warehouse",
            "dynamic_replay_set",
            "path_analysis_task_sheet",
            "community_discovery_report",
            "csr_csc_compression",
            "max_flow_min_cut_benchmark_hook"
        },
        5,
        {
            "rsrc/hala-graph/assets/transport_dynamic_replay.json",
            "rsrc/hala-graph/assets/transport_path_task.json",
            "rsrc/hala-graph/assets/transport_flow_benchmark.json",
            "rsrc/hala-graph/assets/community_report.json",
            "rsrc/hala-graph/assets/graph_acceptance_manifest.json"
        },
        "Algorithm engineers get stable objects, benchmark counters, and acceptance evidence for formal graph development."
    },
    {
        "complex_network_researcher",
        "Complex Network Researcher",
        "Uses templates and public samples to import, replay, inspect paths, and study communities without handling low-level storage internals.",
        4,
        {
            "graph_import_structure_cleaning",
            "dynamic_graph_modeling_and_replay",
            "path_and_flow_problem_solving",
            "community_and_structure_diagnostics"
        },
        5,
        {
            "graph_object_warehouse",
            "dynamic_replay_set",
            "path_analysis_task_sheet",
            "community_discovery_report",
            "graphml_gexf_interop"
        },
        4,
        {
            "rsrc/hala-graph/assets/knowledge_graph_template.json",
            "rsrc/hala-graph/assets/transport_replay_template.json",
            "rsrc/hala-graph/assets/community_report_template.json",
            "rsrc/hala-graph/assets/graph_public_samples.json"
        },
        "Complex network researchers can complete formal tasks through reusable templates and workspace-facing assets."
    }
};

static const hala_graph_workspace_route_t hala_graph_freeze_workspace_routes_v1[] = {
    {
        "graph_desktop_workspace_route",
        "Graph Desktop Workspace Route",
        "desktop_shell.workspace",
        6,
        {
            "graph_foundation_packet",
            "graph_object_warehouse",
            "dynamic_replay_set",
            "path_analysis_task_sheet",
            "flow_benchmark_hook",
            "community_discovery_report"
        },
        8,
        {
            "graph-warehouse-knowledge-v1",
            "graph-warehouse-transport-base-v1",
            "dynamic-replay-transport-v1",
            "graph-warehouse-transport-replayed-v1",
            "path-task-transport-replayed-v1",
            "flow-benchmark-transport-replayed-v1",
            "graph-warehouse-community-v1",
            "community-report-network-v1"
        },
        4,
        {
            "graph_import_structure_cleaning",
            "dynamic_graph_modeling_and_replay",
            "path_and_flow_problem_solving",
            "community_and_structure_diagnostics"
        },
        "graph.foundation.desktop",
        "graph",
        1
    },
    {
        "graph_task_scheduler_route",
        "Graph Task Scheduler Route",
        "task_scheduler",
        5,
        {
            "graph_object_warehouse",
            "dynamic_replay_set",
            "path_analysis_task_sheet",
            "flow_benchmark_hook",
            "community_discovery_report"
        },
        4,
        {
            "dynamic-replay-transport-v1",
            "path-task-transport-replayed-v1",
            "flow-benchmark-transport-replayed-v1",
            "community-report-network-v1"
        },
        3,
        {
            "dynamic_graph_modeling_and_replay",
            "path_and_flow_problem_solving",
            "community_and_structure_diagnostics"
        },
        "graph.foundation.scheduler",
        "graph",
        1
    },
    {
        "graph_project_space_route",
        "Graph Project Space Route",
        "project_space",
        5,
        {
            "graph_object_warehouse",
            "dynamic_replay_set",
            "path_analysis_task_sheet",
            "flow_benchmark_hook",
            "community_discovery_report"
        },
        8,
        {
            "graph-warehouse-knowledge-v1",
            "graph-warehouse-transport-base-v1",
            "dynamic-replay-transport-v1",
            "graph-warehouse-transport-replayed-v1",
            "path-task-transport-replayed-v1",
            "flow-benchmark-transport-replayed-v1",
            "graph-warehouse-community-v1",
            "community-report-network-v1"
        },
        4,
        {
            "graph_import_structure_cleaning",
            "dynamic_graph_modeling_and_replay",
            "path_and_flow_problem_solving",
            "community_and_structure_diagnostics"
        },
        "graph.foundation.project",
        "graph",
        1
    }
};

static const hala_graph_formal_asset_return_path_t
hala_graph_freeze_formal_asset_return_paths_v1[] = {
    {
        "knowledge_warehouse_archive_return",
        "graph-warehouse-knowledge-v1",
        "graph-warehouse-knowledge-v1",
        "rsrc/hala-graph/assets/knowledge_graph_warehouse.json",
        "graph_object_warehouse",
        "graph_import_structure_cleaning",
        1,
        1,
        3,
        {
            "desktop_shell.workspace",
            "task_scheduler",
            "project_space"
        },
        "Knowledge-graph import results return to the warehouse catalog with stable metadata, fingerprint, compare path, and table-contract coverage."
    },
    {
        "transport_replay_archive_return",
        "graph-warehouse-transport-base-v1",
        "dynamic-replay-transport-v1",
        "rsrc/hala-graph/assets/transport_dynamic_replay.json",
        "dynamic_replay_set",
        "dynamic_graph_modeling_and_replay",
        1,
        1,
        3,
        {
            "desktop_shell.workspace",
            "task_scheduler",
            "project_space"
        },
        "Dynamic updates return as a reusable replay asset with base-object linkage, result metadata, and event-level diagnostics."
    },
    {
        "transport_replayed_warehouse_return",
        "dynamic-replay-transport-v1",
        "graph-warehouse-transport-replayed-v1",
        "rsrc/hala-graph/assets/transport_replayed_graph_warehouse.json",
        "graph_object_warehouse",
        "dynamic_graph_modeling_and_replay",
        1,
        1,
        3,
        {
            "desktop_shell.workspace",
            "task_scheduler",
            "project_space"
        },
        "Replay application materializes a replayed warehouse that returns to the formal warehouse inventory for downstream path and comparison work."
    },
    {
        "transport_path_task_return",
        "graph-warehouse-transport-replayed-v1",
        "path-task-transport-replayed-v1",
        "rsrc/hala-graph/assets/transport_path_task.json",
        "path_analysis_task_sheet",
        "path_and_flow_problem_solving",
        1,
        1,
        3,
        {
            "desktop_shell.workspace",
            "task_scheduler",
            "project_space"
        },
        "Shortest-path execution returns as a formal task sheet with benchmark group, execution chain, diagnostics, and version lineage."
    },
    {
        "transport_flow_benchmark_return",
        "graph-warehouse-transport-replayed-v1",
        "flow-benchmark-transport-replayed-v1",
        "rsrc/hala-graph/assets/transport_flow_benchmark.json",
        "flow_benchmark_hook",
        "path_and_flow_problem_solving",
        1,
        1,
        3,
        {
            "desktop_shell.workspace",
            "task_scheduler",
            "project_space"
        },
        "Max-flow and min-cut execution returns as a formal benchmark hook with stable counters, cut partitions, diagnostics, and version lineage."
    },
    {
        "community_report_return",
        "graph-warehouse-community-v1",
        "community-report-network-v1",
        "rsrc/hala-graph/assets/community_report.json",
        "community_discovery_report",
        "community_and_structure_diagnostics",
        1,
        1,
        3,
        {
            "desktop_shell.workspace",
            "task_scheduler",
            "project_space"
        },
        "Community diagnostics return as a formal report object tied back to the source warehouse with modularity, bridge edges, SCC hooks, and workflow metadata."
    }
};

static const hala_graph_module_relationship_t hala_graph_freeze_module_relationships_v1[] = {
    {
        "graph_import_structure_cleaning",
        "upstream_workflow",
        "warehouses must accept cleaned GraphML, GEXF, node tables, and edge tables as formal inputs",
        "strongly connected and bridge diagnostics stay aligned with import and cleaning semantics"
    },
    {
        "dynamic_graph_modeling_and_replay",
        "peer_workflow",
        "replay sets must materialize replayed warehouses that can immediately feed path tasks",
        "dynamic replay is a reusable asset, not a one-off demo"
    },
    {
        "neo4j_gds",
        "acceptance_reference",
        "workflow organization and naming can be compared against frozen assets without importing runtime dependencies",
        "external project is a migration and acceptance reference only"
    },
    {
        "runtime_error_model",
        "shared_foundation",
        "diagnostics must stay inside hala.core.foundation.DiagnosticRecord semantics",
        "no second error model is introduced in the graph topic"
    }
};

static const hala_graph_asset_entry_t hala_graph_freeze_asset_index_v1[] = {
    {
        "graph-warehouse-knowledge-v1",
        HALA_GRAPH_OBJECT_WAREHOUSE,
        "rsrc/hala-graph/assets/knowledge_graph_warehouse.json",
        "knowledge_entity_relations",
        1
    },
    {
        "graph-warehouse-transport-base-v1",
        HALA_GRAPH_OBJECT_WAREHOUSE,
        "rsrc/hala-graph/assets/transport_graph_warehouse.json",
        "transport_network",
        1
    },
    {
        "dynamic-replay-transport-v1",
        HALA_GRAPH_OBJECT_REPLAY_SET,
        "rsrc/hala-graph/assets/transport_dynamic_replay.json",
        "transport_network",
        1
    },
    {
        "graph-warehouse-transport-replayed-v1",
        HALA_GRAPH_OBJECT_WAREHOUSE,
        "rsrc/hala-graph/assets/transport_replayed_graph_warehouse.json",
        "transport_network",
        1
    },
    {
        "path-task-transport-replayed-v1",
        HALA_GRAPH_OBJECT_PATH_TASK,
        "rsrc/hala-graph/assets/transport_path_task.json",
        "transport_network",
        1
    },
    {
        "flow-benchmark-transport-replayed-v1",
        HALA_GRAPH_OBJECT_FLOW_BENCHMARK,
        "rsrc/hala-graph/assets/transport_flow_benchmark.json",
        "transport_network",
        1
    },
    {
        "graph-warehouse-community-v1",
        HALA_GRAPH_OBJECT_WAREHOUSE,
        "rsrc/hala-graph/assets/community_network_warehouse.json",
        "community_network_mining",
        1
    },
    {
        "community-report-network-v1",
        HALA_GRAPH_OBJECT_COMMUNITY_REPORT,
        "rsrc/hala-graph/assets/community_report.json",
        "community_network_mining",
        1
    }
};

static const hala_graph_frozen_asset_binding_t hala_graph_freeze_frozen_assets_v1[] = {
    {
        "foundation_packet",
        "rsrc/hala-graph/assets/graph_foundation_freeze.json"
    },
    {
        "template_bundle",
        hala_graph_freeze_template_bundle_asset_path_v1
    },
    {
        "public_samples",
        hala_graph_freeze_public_sample_bundle_asset_path_v1
    },
    {
        "acceptance_manifest",
        hala_graph_freeze_acceptance_manifest_asset_path_v1
    },
    {
        "table_contracts",
        hala_graph_freeze_table_contract_asset_path_v1
    },
    {
        "hardware_plans",
        hala_graph_freeze_hardware_plan_asset_path_v1
    },
    {
        "knowledge_graph_template",
        "rsrc/hala-graph/assets/knowledge_graph_template.json"
    },
    {
        "transport_replay_template",
        "rsrc/hala-graph/assets/transport_replay_template.json"
    },
    {
        "community_report_template",
        "rsrc/hala-graph/assets/community_report_template.json"
    },
    {
        "knowledge_graph_warehouse",
        "rsrc/hala-graph/assets/knowledge_graph_warehouse.json"
    },
    {
        "transport_graph_warehouse",
        "rsrc/hala-graph/assets/transport_graph_warehouse.json"
    },
    {
        "transport_dynamic_replay",
        "rsrc/hala-graph/assets/transport_dynamic_replay.json"
    },
    {
        "transport_replayed_graph_warehouse",
        "rsrc/hala-graph/assets/transport_replayed_graph_warehouse.json"
    },
    {
        "transport_path_task",
        "rsrc/hala-graph/assets/transport_path_task.json"
    },
    {
        "transport_flow_benchmark",
        "rsrc/hala-graph/assets/transport_flow_benchmark.json"
    },
    {
        "community_network_warehouse",
        "rsrc/hala-graph/assets/community_network_warehouse.json"
    },
    {
        "community_report",
        "rsrc/hala-graph/assets/community_report.json"
    }
};

static const char* hala_graph_freeze_integration_targets_v1[] = {
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space"
};

static const char* hala_graph_freeze_hardware_lanes_v1[] = {
    "avx2_graph_traversal_and_aggregation",
    "avx512_sparse_batch_processing",
    "gpu_pagerank_and_centrality"
};

static const hala_graph_hardware_plan_t hala_graph_freeze_hardware_plans_v1[] = {
    {
        "avx2_graph_traversal_and_aggregation",
        "AVX2 Graph Traversal and Aggregation",
        "avx2_traversal_lane_eval",
        "performance_convergence",
        "graph.foundation.cpu.avx2",
        "promote AVX2 traversal and aggregation only after replayed transport and knowledge graph workloads show lower user-visible latency under the unified scheduler",
        "fall back to the shared scalar CSR and CSC traversal path with identical diagnostics, counters, and object outputs on CPUs without AVX2",
        "must improve traversal and aggregation latency without introducing a second exception language or changing frozen warehouse semantics"
    },
    {
        "avx512_sparse_batch_processing",
        "AVX-512 Sparse Batch Processing",
        "avx512_sparse_batch_lane_eval",
        "performance_convergence",
        "graph.foundation.cpu.avx512",
        "evaluate AVX-512 sparse batch kernels only after scalar and AVX2 paths already satisfy frozen replay, path, and report semantics",
        "degrade to AVX2 when available and otherwise to the shared scalar sparse path while keeping identical correctness thresholds and diagnostics",
        "must raise sparse batch throughput on supported hosts and preserve stable replay and path-task execution chains on lower-end machines"
    },
    {
        "gpu_pagerank_and_centrality",
        "GPU PageRank and Centrality",
        "gpu_rank_lane_eval",
        "performance_convergence",
        "graph.foundation.gpu.rank",
        "keep GPU rank and centrality on the evaluation lane until workspace tasks show clear benefit for large knowledge and communication-style sparse graphs",
        "route to CPU PageRank and centrality implementations when no compatible GPU backend is available, preserving the same diagnostics, thresholds, and report object types",
        "must improve user-facing ranking workflows on GPU-capable machines while remaining lossless and diagnosable on low-configuration systems"
    }
};

static const hala_graph_text_entry_t hala_graph_freeze_external_policy_v1[] = {
    {
        "temporary_bridges_must_declare_scope",
        "Any external graph workflow bridge must declare scope, replacement plan, and exit condition inside the frozen packet."
    },
    {
        "replacement_plan_required",
        "External bridge usage must carry an in-repo exit plan before first usable capability promotion."
    },
    {
        "core_storage_and_path_chain_stays_in_house",
        "Graph storage, CSR and CSC compression, replay application, and path task objects remain first-party implementations."
    }
};

static const hala_graph_phase_progression_step_t hala_graph_freeze_phase_progression_v1[] = {
    {
        "base_freeze",
        "Freeze graph warehouses, replay chains, task sheets, diagnostics, routes, and return paths before mainline promotion work."
    },
    {
        "first_usable_capability",
        "Promote self-developed graph storage, replay, path, and benchmark capabilities only after the frozen foundation stays green."
    },
    {
        "cross_module_coordination",
        "Keep community diagnostics, workspace routes, and external-reference exit plans aligned across graph integrations."
    },
    {
        "performance_convergence",
        "Evaluate AVX2, AVX-512, and GPU graph lanes behind stable fallbacks without changing frozen semantics."
    }
};

static const char* hala_graph_freeze_required_delivery_categories_v1[] = {
    "documentation",
    "template",
    "public_sample",
    "performance",
    "format",
    "hardware",
    "functional",
    "diagnostic"
};

static const hala_graph_diagnostic_t hala_graph_freeze_packet_diagnostics_v1[] = {
    {
        HALA_OK,
        "foundation",
        "packet_frozen",
        "packet publishes warehouses, replay, tasks, reports, checklist, return paths, and hardware plans",
        0,
        7,
        -1
    }
};

static void hala_graph_freeze_copy_text(char* dst, size_t cap, const char* src)
{
    if (!dst || cap == 0) {
        return;
    }
    if (!src) {
        dst[0] = '\0';
        return;
    }
    (void)snprintf(dst, cap, "%s", src);
}

static void hala_graph_freeze_clear_execution_chain(
    int32_t* count,
    char chain[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_ID_MAX])
{
    int32_t i = 0;
    if (count) {
        *count = 0;
    }
    if (!chain) {
        return;
    }
    for (i = 0; i < HALA_GRAPH_ENTRYPOINT_MAX; ++i) {
        chain[i][0] = '\0';
    }
}

static void hala_graph_freeze_set_execution_chain(
    int32_t* count,
    char chain[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_ID_MAX],
    const char* const* steps,
    int32_t step_count)
{
    int32_t i = 0;
    hala_graph_freeze_clear_execution_chain(count, chain);
    if (!count || !chain || !steps || step_count <= 0) {
        return;
    }
    if (step_count > HALA_GRAPH_ENTRYPOINT_MAX) {
        step_count = HALA_GRAPH_ENTRYPOINT_MAX;
    }
    *count = step_count;
    for (i = 0; i < step_count; ++i) {
        hala_graph_freeze_copy_text(chain[i], sizeof(chain[i]), steps[i]);
    }
}

static int hala_graph_freeze_execution_chain_matches(
    int32_t count,
    char chain[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_ID_MAX],
    const char* const* expected_steps,
    int32_t expected_count)
{
    int32_t i = 0;
    if (!chain || !expected_steps || count != expected_count) {
        return 0;
    }
    for (i = 0; i < expected_count; ++i) {
        if (strcmp(chain[i], expected_steps[i]) != 0) {
            return 0;
        }
    }
    return 1;
}

static void hala_graph_freeze_copy_native_path(
    char* dst,
    size_t capacity,
    const char* src);

static FILE* hala_graph_freeze_open_file(const char* path, const char* mode)
{
    static const char* const search_prefixes[] = {
        "",
        "../",
        "../../",
        "../../../",
        "../../../../",
        "../../../../../"
    };
    char resolved[HALA_GRAPH_PATH_MAX];
#if defined(_MSC_VER)
    char native_candidate[HALA_GRAPH_PATH_MAX];
#endif
    size_t i;

    if (!path || !mode) {
        return NULL;
    }
    resolved[0] = '\0';
    if (strchr(mode, 'r') != NULL) {
        size_t path_len = strlen(path);
        int is_absolute =
            hala_graph_freeze_is_path_sep(path[0]) ||
            (path_len >= 3u &&
             isalpha((unsigned char)path[0]) != 0 &&
             path[1] == ':' &&
             hala_graph_freeze_is_path_sep(path[2]));
#if defined(_WIN32)
        if (!is_absolute &&
            path[0] == '\\' &&
            path[1] == '\\') {
            is_absolute = 1;
        }
#endif
        for (i = 0u; i < HALA_GRAPH_COUNT_OF(search_prefixes); ++i) {
            const char* candidate = path;
            if (i > 0u && is_absolute) {
                break;
            }
            if (i > 0u) {
                int written = snprintf(
                    resolved,
                    sizeof(resolved),
                    "%s%s",
                    search_prefixes[i],
                    path);
                if (written <= 0 || (size_t)written >= sizeof(resolved)) {
                    continue;
                }
                candidate = resolved;
            }
#if defined(_MSC_VER)
            {
                FILE* stream = NULL;
                hala_graph_freeze_copy_native_path(
                    native_candidate,
                    sizeof(native_candidate),
                    candidate);
                if (fopen_s(&stream, native_candidate, mode) == 0) {
                    return stream;
                }
            }
#else
            {
                FILE* stream = fopen(candidate, mode);
                if (stream != NULL) {
                    return stream;
                }
            }
#endif
        }
        return NULL;
    }
#if defined(_MSC_VER)
    FILE* stream = NULL;
    hala_graph_freeze_copy_native_path(native_candidate, sizeof(native_candidate), path);
    if (fopen_s(&stream, native_candidate, mode) != 0) {
        return NULL;
    }
    return stream;
#else
    return fopen(path, mode);
#endif
}

static int hala_graph_freeze_make_temp_path(
    char* path,
    size_t capacity,
    const char* prefix)
{
    if (!path || capacity == 0u) {
        return 0;
    }
    path[0] = '\0';
#if defined(_WIN32)
    {
        char temp_dir[MAX_PATH];
        char temp_prefix[4] = { 'h', 'g', 'r', '\0' };
        DWORD dir_len = GetTempPathA((DWORD)sizeof(temp_dir), temp_dir);
        size_t i = 0u;
        if (dir_len == 0u || dir_len >= (DWORD)sizeof(temp_dir) || capacity < MAX_PATH) {
            return 0;
        }
        if (prefix) {
            for (i = 0u; i < 3u && prefix[i] != '\0'; ++i) {
                temp_prefix[i] = prefix[i];
            }
        }
        if (GetTempFileNameA(temp_dir, temp_prefix, 0u, path) == 0u) {
            path[0] = '\0';
            return 0;
        }
        return 1;
    }
#elif defined(__STDC_LIB_EXT1__)
    return tmpnam_s(path, capacity) == 0;
#else
    (void)capacity;
    return tmpnam(path) != NULL;
#endif
}

static int hala_graph_freeze_file_contains(const char* path, const char* needle)
{
    FILE* in = NULL;
    long file_size = 0;
    size_t read_count = 0;
    char* buffer = NULL;
    int found = 0;
    if (!path || !needle || needle[0] == '\0') {
        return 0;
    }
    in = hala_graph_freeze_open_file(path, "rb");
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
    buffer = (char*)malloc((size_t)file_size + 1u);
    if (!buffer) {
        fclose(in);
        return 0;
    }
    read_count = fread(buffer, 1u, (size_t)file_size, in);
    buffer[read_count] = '\0';
    found = (strstr(buffer, needle) != NULL) ? 1 : 0;
    free(buffer);
    fclose(in);
    return found;
}

static hala_status_t hala_graph_freeze_read_text_file(
    const char* path,
    char* buffer,
    size_t buffer_size,
    size_t* out_text_size)
{
    FILE* in = NULL;
    long file_size = 0;
    size_t text_size = 0u;
    size_t read_count = 0u;

    if (out_text_size) {
        *out_text_size = 0u;
    }
    if (!path) {
        return HALA_ERR_NULL_PTR;
    }
    if ((buffer == NULL && buffer_size != 0u) ||
        (buffer != NULL && buffer_size == 0u)) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!buffer && !out_text_size) {
        return HALA_ERR_NULL_PTR;
    }

    in = hala_graph_freeze_open_file(path, "rb");
    if (!in) {
        return (hala_status_t)HALA_ERR_IO;
    }
    if (fseek(in, 0, SEEK_END) != 0) {
        fclose(in);
        return (hala_status_t)HALA_ERR_IO;
    }
    file_size = ftell(in);
    if (file_size < 0) {
        fclose(in);
        return (hala_status_t)HALA_ERR_IO;
    }
    if ((unsigned long long)file_size > (unsigned long long)SIZE_MAX) {
        fclose(in);
        return (hala_status_t)HALA_ERR_OVERFLOW;
    }
    text_size = (size_t)file_size;
    if (out_text_size) {
        *out_text_size = text_size;
    }
    if (!buffer) {
        fclose(in);
        return HALA_OK;
    }
    if (buffer_size <= text_size) {
        buffer[0] = '\0';
        fclose(in);
        return HALA_ERR_INVALID_ARG;
    }
    if (fseek(in, 0, SEEK_SET) != 0) {
        buffer[0] = '\0';
        fclose(in);
        return (hala_status_t)HALA_ERR_IO;
    }
    read_count = fread(buffer, 1u, text_size, in);
    if (read_count != text_size) {
        buffer[0] = '\0';
        fclose(in);
        return (hala_status_t)HALA_ERR_IO;
    }
    buffer[text_size] = '\0';
    fclose(in);
    return HALA_OK;
}

static int hala_graph_freeze_is_path_sep(char ch)
{
    return ch == '/' || ch == '\\';
}

static void hala_graph_freeze_copy_native_path(
    char* dst,
    size_t capacity,
    const char* src)
{
    size_t i = 0u;
    if (!dst || capacity == 0u) {
        return;
    }
    if (!src) {
        dst[0] = '\0';
        return;
    }
    for (; i + 1u < capacity && src[i] != '\0'; ++i) {
#if defined(_WIN32)
        dst[i] = (src[i] == '/') ? '\\' : src[i];
#else
        dst[i] = src[i];
#endif
    }
    dst[i] = '\0';
}

static int hala_graph_freeze_create_directory(const char* path)
{
    if (!path || path[0] == '\0') {
        return 0;
    }
#if defined(_WIN32)
    char native_path[HALA_GRAPH_PATH_MAX];
    hala_graph_freeze_copy_native_path(native_path, sizeof(native_path), path);
    if (CreateDirectoryA(native_path, NULL) != 0) {
        return 1;
    }
    {
        DWORD attrs = GetFileAttributesA(native_path);
        return attrs != INVALID_FILE_ATTRIBUTES &&
               (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0u;
    }
#else
    if (mkdir(path, 0777) == 0 || errno == EEXIST) {
        return 1;
    }
    return 0;
#endif
}

static int hala_graph_freeze_path_exists(const char* path)
{
    static const char* const search_prefixes[] = {
        "",
        "../",
        "../../",
        "../../../",
        "../../../../",
        "../../../../../"
    };
    char resolved[HALA_GRAPH_PATH_MAX];
    char native_candidate[HALA_GRAPH_PATH_MAX];
    size_t i;
    int is_absolute;

    if (!path || path[0] == '\0') {
        return 0;
    }
    {
        size_t path_len = strlen(path);
    is_absolute =
        hala_graph_freeze_is_path_sep(path[0]) ||
        (path_len >= 3u &&
         isalpha((unsigned char)path[0]) != 0 &&
         path[1] == ':' &&
         hala_graph_freeze_is_path_sep(path[2]));
    }
#if defined(_WIN32)
    if (!is_absolute &&
        path[0] == '\\' &&
        path[1] == '\\') {
        is_absolute = 1;
    }
#endif
    for (i = 0u; i < HALA_GRAPH_COUNT_OF(search_prefixes); ++i) {
        const char* candidate = path;
        if (i > 0u && is_absolute) {
            break;
        }
        if (i > 0u) {
            int written = snprintf(
                resolved,
                sizeof(resolved),
                "%s%s",
                search_prefixes[i],
                path);
            if (written <= 0 || (size_t)written >= sizeof(resolved)) {
                continue;
            }
            candidate = resolved;
        }
#if defined(_WIN32)
        hala_graph_freeze_copy_native_path(
            native_candidate,
            sizeof(native_candidate),
            candidate);
        if (GetFileAttributesA(native_candidate) != INVALID_FILE_ATTRIBUTES) {
            return 1;
        }
#else
        {
            struct stat st;
            if (stat(candidate, &st) == 0) {
                return 1;
            }
        }
#endif
    }
    return 0;
}

static hala_status_t hala_graph_freeze_parent_directory(
    const char* path,
    char* parent,
    size_t capacity)
{
    size_t len = 0u;
    if (!path || !parent || capacity == 0u) {
        return HALA_ERR_NULL_PTR;
    }
    len = strlen(path);
    while (len > 0u && !hala_graph_freeze_is_path_sep(path[len - 1u])) {
        --len;
    }
    while (len > 1u && hala_graph_freeze_is_path_sep(path[len - 1u])) {
        --len;
    }
    if (len == 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    if (len >= capacity) {
        return (hala_status_t)HALA_ERR_RESOURCE;
    }
    memcpy(parent, path, len);
    parent[len] = '\0';
    return HALA_OK;
}

static hala_status_t hala_graph_freeze_ensure_directory(const char* path)
{
    char partial[HALA_GRAPH_PATH_MAX];
    size_t len = 0u;
    size_t i = 0u;
    if (!path) {
        return HALA_ERR_NULL_PTR;
    }
    len = strlen(path);
    if (len == 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    if (len >= sizeof(partial)) {
        return (hala_status_t)HALA_ERR_RESOURCE;
    }
    memcpy(partial, path, len + 1u);
    for (i = 0u; i < len; ++i) {
        if (!hala_graph_freeze_is_path_sep(partial[i])) {
            continue;
        }
        if (i == 0u) {
            continue;
        }
        if (i == 2u && partial[1] == ':') {
            continue;
        }
        partial[i] = '\0';
        if (partial[0] != '\0' && !hala_graph_freeze_create_directory(partial)) {
            return (hala_status_t)HALA_ERR_IO;
        }
        partial[i] = path[i];
    }
    if (!hala_graph_freeze_create_directory(partial)) {
        return (hala_status_t)HALA_ERR_IO;
    }
    return HALA_OK;
}

static hala_status_t hala_graph_freeze_join_archive_path(
    char* path,
    size_t capacity,
    const char* root_path,
    const char* asset_path)
{
    size_t root_len = 0u;
    int needs_sep = 1;
    int written = 0;
    if (!path || !root_path || !asset_path || capacity == 0u) {
        return HALA_ERR_NULL_PTR;
    }
    root_len = strlen(root_path);
    while (root_len > 0u && hala_graph_freeze_is_path_sep(root_path[root_len - 1u])) {
        if (root_len == 1u) {
            break;
        }
        if (root_len == 3u &&
            root_path[1] == ':' &&
            hala_graph_freeze_is_path_sep(root_path[2])) {
            break;
        }
        --root_len;
    }
    if (root_len == 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    needs_sep = !hala_graph_freeze_is_path_sep(root_path[root_len - 1u]);
    written = snprintf(
        path,
        capacity,
        needs_sep ? "%.*s/%s" : "%.*s%s",
        (int)root_len,
        root_path,
        asset_path);
    if (written < 0 || (size_t)written >= capacity) {
        path[0] = '\0';
        return (hala_status_t)HALA_ERR_RESOURCE;
    }
    return HALA_OK;
}

static hala_status_t hala_graph_freeze_copy_file(
    const char* src_path,
    const char* dst_path)
{
    FILE* in = NULL;
    FILE* out = NULL;
    unsigned char buffer[4096];
    hala_status_t st = HALA_OK;
    size_t read_count = 0u;
    if (!src_path || !dst_path) {
        return HALA_ERR_NULL_PTR;
    }
    in = hala_graph_freeze_open_file(src_path, "rb");
    if (!in) {
        return (hala_status_t)HALA_ERR_IO;
    }
    out = hala_graph_freeze_open_file(dst_path, "wb");
    if (!out) {
        fclose(in);
        return (hala_status_t)HALA_ERR_IO;
    }
    while ((read_count = fread(buffer, 1u, sizeof(buffer), in)) > 0u) {
        if (fwrite(buffer, 1u, read_count, out) != read_count) {
            st = (hala_status_t)HALA_ERR_IO;
            break;
        }
    }
    if (st == HALA_OK && ferror(in)) {
        st = (hala_status_t)HALA_ERR_IO;
    }
    fclose(out);
    fclose(in);
    if (st != HALA_OK) {
        (void)remove(dst_path);
    }
    return st;
}

static double hala_graph_freeze_metadata_completion(
    const hala_graph_metadata_t* meta)
{
    int32_t present = 0;
    int32_t total = 12;
    if (!meta) {
        return 0.0;
    }
    if (meta->schema_version > 0) ++present;
    if (meta->object_kind != 0) ++present;
    if (meta->source_format != HALA_GRAPH_FORMAT_NONE) ++present;
    if (meta->object_id[0] != '\0') ++present;
    if (meta->project_id[0] != '\0') ++present;
    if (meta->workspace_id[0] != '\0') ++present;
    if (meta->object_name[0] != '\0') ++present;
    if (meta->stage[0] != '\0') ++present;
    if (meta->scenario[0] != '\0') ++present;
    if (meta->created_at[0] != '\0') ++present;
    if (meta->updated_at[0] != '\0') ++present;
    if (meta->producer[0] != '\0') ++present;
    return (double)present / (double)total;
}

static double hala_graph_freeze_trace_completion(
    const hala_graph_version_trace_t* trace)
{
    return (trace && trace->step_count > 0) ? 1.0 : 0.0;
}

static double hala_graph_freeze_diagnostic_completion(int32_t diagnostic_count)
{
    return (diagnostic_count > 0) ? 1.0 : 0.0;
}

static int64_t hala_graph_freeze_storage_bytes(
    int32_t node_count,
    int64_t slot_count)
{
    if (node_count < 0 || slot_count < 0) {
        return 0;
    }
    return (int64_t)((size_t)(node_count + 1) * sizeof(int64_t) * 2u +
                     (size_t)slot_count * sizeof(int64_t) * 2u +
                     (size_t)slot_count * sizeof(double) * 2u);
}

static double hala_graph_freeze_bytes_per_active_edge(
    const hala_graph_store_t* store)
{
    int64_t slot_count = 0;
    int64_t compressed_bytes = 0;
    if (!store || store->active_edge_count <= 0) {
        return 0.0;
    }
    slot_count = store->csr.nnz;
    if (slot_count <= 0) {
        slot_count = store->csc.nnz;
    }
    compressed_bytes = hala_graph_freeze_storage_bytes(store->node_count, slot_count);
    return (double)compressed_bytes / (double)store->active_edge_count;
}

static void hala_graph_freeze_acceptance_result_clear(
    hala_graph_acceptance_result_t* result,
    const char* case_id)
{
    if (!result) {
        return;
    }
    memset(result, 0, sizeof(*result));
    hala_graph_freeze_copy_text(result->case_id, sizeof(result->case_id), case_id);
}

static void hala_graph_freeze_acceptance_result_add_metric(
    hala_graph_acceptance_result_t* result,
    const char* name,
    double value)
{
    hala_graph_acceptance_metric_t* metric = NULL;
    if (!result || result->metric_count >= HALA_GRAPH_ACCEPTANCE_METRIC_MAX) {
        return;
    }
    metric = &result->metrics[result->metric_count++];
    memset(metric, 0, sizeof(*metric));
    hala_graph_freeze_copy_text(metric->name, sizeof(metric->name), name);
    metric->value = value;
}

static int hala_graph_freeze_acceptance_lookup_metric(
    const hala_graph_acceptance_result_t* result,
    const char* name,
    double* value_out)
{
    int32_t i = 0;
    if (!result || !name) {
        return 0;
    }
    for (i = 0; i < result->metric_count; ++i) {
        if (strcmp(result->metrics[i].name, name) == 0) {
            if (value_out) {
                *value_out = result->metrics[i].value;
            }
            return 1;
        }
    }
    return 0;
}

static void hala_graph_freeze_first_usable_gate_clear(
    hala_graph_first_usable_promotion_gate_t* gate,
    const hala_graph_promotion_rule_t* rule)
{
    if (!gate) {
        return;
    }
    memset(gate, 0, sizeof(*gate));
    if (!rule) {
        return;
    }
    hala_graph_freeze_copy_text(gate->capability_id, sizeof(gate->capability_id), rule->capability_id);
    gate->current_state = rule->current_state;
    gate->target_state = rule->target_state;
    hala_graph_freeze_copy_text(gate->target_stage, sizeof(gate->target_stage), rule->target_stage);
    hala_graph_freeze_copy_text(gate->condition, sizeof(gate->condition), rule->condition);
    hala_graph_freeze_copy_text(gate->status, sizeof(gate->status), "blocked");
}

static void hala_graph_freeze_first_usable_gate_add_metric(
    hala_graph_first_usable_promotion_gate_t* gate,
    const char* name,
    double value)
{
    hala_graph_acceptance_metric_t* metric = NULL;
    if (!gate || !name || gate->metric_count >= HALA_GRAPH_ACCEPTANCE_METRIC_MAX) {
        return;
    }
    metric = &gate->metrics[gate->metric_count++];
    memset(metric, 0, sizeof(*metric));
    hala_graph_freeze_copy_text(metric->name, sizeof(metric->name), name);
    metric->value = value;
}

static int hala_graph_freeze_acceptance_thresholds_met(
    const hala_graph_acceptance_case_t* spec,
    const hala_graph_acceptance_result_t* result)
{
    int32_t i = 0;
    double value = 0.0;
    if (!spec || !result) {
        return 0;
    }
    for (i = 0; i < spec->threshold_count; ++i) {
        if (!hala_graph_freeze_acceptance_lookup_metric(
                result,
                spec->thresholds[i].name,
                &value) ||
            value < spec->thresholds[i].value) {
            return 0;
        }
    }
    return 1;
}

static int hala_graph_freeze_table_contract_has_object(
    const hala_graph_table_contract_t* contract,
    const char* object_id)
{
    int32_t i = 0;
    if (!contract || !object_id) {
        return 0;
    }
    for (i = 0; i < contract->object_scope_count; ++i) {
        if (strcmp(contract->object_ids[i], object_id) == 0) {
            return 1;
        }
    }
    return 0;
}

static const hala_graph_table_contract_t* hala_graph_freeze_find_table_contract_by_id(
    const char* contract_id)
{
    int32_t i = 0;
    if (!contract_id) {
        return NULL;
    }
    for (i = 0; i < HALA_GRAPH_COUNT_OF(hala_graph_freeze_table_contracts_v1); ++i) {
        if (strcmp(hala_graph_freeze_table_contracts_v1[i].contract_id, contract_id) == 0) {
            return &hala_graph_freeze_table_contracts_v1[i];
        }
    }
    return NULL;
}

static const hala_graph_table_contract_t* hala_graph_freeze_find_table_contract(
    const char* object_id,
    const char* table_role)
{
    int32_t i = 0;
    if (!object_id || !table_role) {
        return NULL;
    }
    for (i = 0; i < HALA_GRAPH_COUNT_OF(hala_graph_freeze_table_contracts_v1); ++i) {
        const hala_graph_table_contract_t* contract =
            &hala_graph_freeze_table_contracts_v1[i];
        if (strcmp(contract->table_role, table_role) == 0 &&
            hala_graph_freeze_table_contract_has_object(contract, object_id)) {
            return contract;
        }
    }
    return NULL;
}

static int hala_graph_freeze_attr_field_equals(
    const hala_graph_attr_field_t* lhs,
    const hala_graph_attr_field_t* rhs)
{
    if (!lhs || !rhs) {
        return 0;
    }
    return lhs->type == rhs->type &&
        strcmp(lhs->name, rhs->name) == 0 &&
        strcmp(lhs->unit, rhs->unit) == 0 &&
        strcmp(lhs->encoding, rhs->encoding) == 0 &&
        strcmp(lhs->precision, rhs->precision) == 0;
}

static double hala_graph_freeze_table_contract_ready(
    const char* object_id,
    const hala_graph_attr_table_t* node_attrs,
    const hala_graph_attr_table_t* edge_attrs)
{
    const hala_graph_table_contract_t* node_contract =
        hala_graph_freeze_find_table_contract(object_id, "node_table");
    const hala_graph_table_contract_t* edge_contract =
        hala_graph_freeze_find_table_contract(object_id, "edge_table");
    int32_t i = 0;
    static const char* required_consumers[] = {
        "unified_visualization",
        "unified_report",
        "unified_database"
    };
    if (!object_id || !node_attrs || !edge_attrs || !node_attrs->fields || !edge_attrs->fields) {
        return 0.0;
    }
    if (!node_contract || !edge_contract) {
        return 0.0;
    }
    if (strcmp(node_contract->storage_format, "parquet") != 0 ||
        strcmp(edge_contract->storage_format, "parquet") != 0 ||
        node_contract->schema_version == 0u || node_contract->metadata_version == 0u ||
        edge_contract->schema_version == 0u || edge_contract->metadata_version == 0u) {
        return 0.0;
    }
    if (node_contract->field_count != node_attrs->field_count ||
        edge_contract->field_count != edge_attrs->field_count) {
        return 0.0;
    }
    for (i = 0; i < HALA_GRAPH_COUNT_OF(required_consumers); ++i) {
        int32_t j = 0;
        int found_node = 0;
        int found_edge = 0;
        for (j = 0; j < node_contract->required_consumer_count; ++j) {
            if (strcmp(node_contract->required_consumers[j], required_consumers[i]) == 0) {
                found_node = 1;
                break;
            }
        }
        for (j = 0; j < edge_contract->required_consumer_count; ++j) {
            if (strcmp(edge_contract->required_consumers[j], required_consumers[i]) == 0) {
                found_edge = 1;
                break;
            }
        }
        if (!found_node || !found_edge) {
            return 0.0;
        }
    }
    for (i = 0; i < node_attrs->field_count; ++i) {
        if (!hala_graph_freeze_attr_field_equals(
                &node_attrs->fields[i],
                &node_contract->fields[i])) {
            return 0.0;
        }
    }
    for (i = 0; i < edge_attrs->field_count; ++i) {
        if (!hala_graph_freeze_attr_field_equals(
                &edge_attrs->fields[i],
                &edge_contract->fields[i])) {
            return 0.0;
        }
    }
    return 1.0;
}

static int hala_graph_freeze_name_list_contains(
    const char* value,
    int32_t count,
    const char items[][HALA_GRAPH_NAME_MAX])
{
    int32_t i = 0;
    if (!value || !items || count < 0) {
        return 0;
    }
    for (i = 0; i < count; ++i) {
        if (strcmp(items[i], value) == 0) {
            return 1;
        }
    }
    return 0;
}

static const hala_graph_formal_object_t* hala_graph_freeze_find_formal_object(
    const char* object_id)
{
    int32_t i = 0;
    if (!object_id) {
        return NULL;
    }
    for (i = 0; i < HALA_GRAPH_COUNT_OF(hala_graph_freeze_formal_objects_v1); ++i) {
        if (strcmp(hala_graph_freeze_formal_objects_v1[i].object_id, object_id) == 0) {
            return &hala_graph_freeze_formal_objects_v1[i];
        }
    }
    return NULL;
}

static int hala_graph_freeze_is_valid_object_kind(hala_graph_object_kind_t object_kind)
{
    switch (object_kind) {
        case HALA_GRAPH_OBJECT_WAREHOUSE:
        case HALA_GRAPH_OBJECT_REPLAY_SET:
        case HALA_GRAPH_OBJECT_PATH_TASK:
        case HALA_GRAPH_OBJECT_COMMUNITY_REPORT:
        case HALA_GRAPH_OBJECT_FLOW_BENCHMARK:
            return 1;
        default:
            return 0;
    }
}

static int32_t hala_graph_freeze_count_formal_objects_for_kind(
    hala_graph_object_kind_t object_kind)
{
    int32_t i = 0;
    int32_t count = 0;
    if (!hala_graph_freeze_is_valid_object_kind(object_kind)) {
        return 0;
    }
    for (i = 0; i < HALA_GRAPH_COUNT_OF(hala_graph_freeze_formal_objects_v1); ++i) {
        if (hala_graph_freeze_formal_objects_v1[i].object_kind == object_kind) {
            ++count;
        }
    }
    return count;
}

static const hala_graph_formal_object_t* hala_graph_freeze_formal_object_nth_for_kind(
    hala_graph_object_kind_t object_kind,
    int32_t index)
{
    int32_t i = 0;
    if (!hala_graph_freeze_is_valid_object_kind(object_kind) || index < 0) {
        return NULL;
    }
    for (i = 0; i < HALA_GRAPH_COUNT_OF(hala_graph_freeze_formal_objects_v1); ++i) {
        const hala_graph_formal_object_t* object = &hala_graph_freeze_formal_objects_v1[i];
        if (object->object_kind != object_kind) {
            continue;
        }
        if (index == 0) {
            return object;
        }
        --index;
    }
    return NULL;
}

static int hala_graph_freeze_is_warehouse_object_id(const char* object_id)
{
    const hala_graph_formal_object_t* object = hala_graph_freeze_find_formal_object(object_id);
    return (object && object->object_kind == HALA_GRAPH_OBJECT_WAREHOUSE) ? 1 : 0;
}

typedef int (*hala_graph_freeze_workspace_route_matcher_t)(
    const hala_graph_workspace_route_t* route,
    const char* value);

typedef int (*hala_graph_freeze_table_contract_matcher_t)(
    const hala_graph_table_contract_t* contract,
    const char* value);

typedef int (*hala_graph_freeze_formal_asset_return_path_matcher_t)(
    const hala_graph_formal_asset_return_path_t* path,
    const char* value);

static const hala_graph_workspace_route_t* hala_graph_freeze_find_workspace_route(
    const char* route_id)
{
    int32_t i = 0;
    if (!route_id) {
        return NULL;
    }
    for (i = 0; i < HALA_GRAPH_COUNT_OF(hala_graph_freeze_workspace_routes_v1); ++i) {
        if (strcmp(hala_graph_freeze_workspace_routes_v1[i].route_id, route_id) == 0) {
            return &hala_graph_freeze_workspace_routes_v1[i];
        }
    }
    return NULL;
}

static int hala_graph_freeze_table_contract_matches_object(
    const hala_graph_table_contract_t* contract,
    const char* object_id)
{
    return hala_graph_freeze_is_warehouse_object_id(object_id) &&
        hala_graph_freeze_table_contract_has_object(contract, object_id);
}

static int hala_graph_freeze_workspace_route_matches_target(
    const hala_graph_workspace_route_t* route,
    const char* target)
{
    return (route && target && strcmp(route->target, target) == 0) ? 1 : 0;
}

static int hala_graph_freeze_workspace_route_matches_object(
    const hala_graph_workspace_route_t* route,
    const char* object_id)
{
    int32_t i = 0;
    if (!route || !object_id) {
        return 0;
    }
    for (i = 0; i < route->required_object_count; ++i) {
        if (strcmp(route->required_objects[i], object_id) == 0) {
            return 1;
        }
    }
    return 0;
}

static int hala_graph_freeze_workspace_route_matches_workflow(
    const hala_graph_workspace_route_t* route,
    const char* workflow_lane)
{
    int32_t i = 0;
    if (!route || !workflow_lane) {
        return 0;
    }
    for (i = 0; i < route->workflow_lane_count; ++i) {
        if (strcmp(route->workflow_lanes[i], workflow_lane) == 0) {
            return 1;
        }
    }
    return 0;
}

static hala_status_t hala_graph_freeze_collect_table_contract_matches(
    const char* value,
    hala_graph_freeze_table_contract_matcher_t matcher,
    const hala_graph_table_contract_t** contracts,
    int32_t contract_capacity,
    int32_t* contract_count)
{
    int32_t i = 0;
    int32_t count = 0;
    if (!value || value[0] == '\0' || !matcher || contract_capacity < 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!contracts && contract_capacity != 0) {
        return HALA_ERR_INVALID_ARG;
    }
    for (i = 0; i < HALA_GRAPH_COUNT_OF(hala_graph_freeze_table_contracts_v1); ++i) {
        const hala_graph_table_contract_t* contract =
            &hala_graph_freeze_table_contracts_v1[i];
        if (!matcher(contract, value)) {
            continue;
        }
        if (contracts && count < contract_capacity) {
            contracts[count] = contract;
        }
        ++count;
    }
    if (contract_count) {
        *contract_count = count;
    }
    if (contracts && count > contract_capacity) {
        return HALA_ERR_RESOURCE;
    }
    return HALA_OK;
}

static hala_status_t hala_graph_freeze_collect_workspace_route_matches(
    const char* value,
    hala_graph_freeze_workspace_route_matcher_t matcher,
    const hala_graph_workspace_route_t** routes,
    int32_t route_capacity,
    int32_t* route_count)
{
    int32_t i = 0;
    int32_t count = 0;
    if (!value || value[0] == '\0' || !matcher || route_capacity < 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!routes && route_capacity != 0) {
        return HALA_ERR_INVALID_ARG;
    }
    for (i = 0; i < HALA_GRAPH_COUNT_OF(hala_graph_freeze_workspace_routes_v1); ++i) {
        const hala_graph_workspace_route_t* route = &hala_graph_freeze_workspace_routes_v1[i];
        if (!matcher(route, value)) {
            continue;
        }
        if (routes && count < route_capacity) {
            routes[count] = route;
        }
        ++count;
    }
    if (route_count) {
        *route_count = count;
    }
    if (routes && count > route_capacity) {
        return HALA_ERR_RESOURCE;
    }
    return HALA_OK;
}

static const hala_graph_public_sample_t* hala_graph_freeze_find_public_sample(
    const char* sample_id)
{
    int32_t i = 0;
    if (!sample_id) {
        return NULL;
    }
    for (i = 0; i < HALA_GRAPH_COUNT_OF(hala_graph_freeze_public_samples_v1); ++i) {
        if (strcmp(hala_graph_freeze_public_samples_v1[i].sample_id, sample_id) == 0) {
            return &hala_graph_freeze_public_samples_v1[i];
        }
    }
    return NULL;
}

static const hala_graph_formal_asset_return_path_t*
hala_graph_freeze_find_formal_asset_return_path(const char* return_id)
{
    int32_t i = 0;
    if (!return_id) {
        return NULL;
    }
    for (i = 0; i < HALA_GRAPH_COUNT_OF(hala_graph_freeze_formal_asset_return_paths_v1); ++i) {
        if (strcmp(hala_graph_freeze_formal_asset_return_paths_v1[i].return_id, return_id) == 0) {
            return &hala_graph_freeze_formal_asset_return_paths_v1[i];
        }
    }
    return NULL;
}

static const hala_graph_formal_asset_return_path_t*
hala_graph_freeze_find_formal_asset_return_path_for_target_object(
    const char* target_object_id)
{
    int32_t i = 0;
    if (!target_object_id) {
        return NULL;
    }
    for (i = 0; i < HALA_GRAPH_COUNT_OF(hala_graph_freeze_formal_asset_return_paths_v1); ++i) {
        if (strcmp(
                hala_graph_freeze_formal_asset_return_paths_v1[i].target_object_id,
                target_object_id) == 0) {
            return &hala_graph_freeze_formal_asset_return_paths_v1[i];
        }
    }
    return NULL;
}

static int hala_graph_freeze_formal_asset_return_path_matches_source_object(
    const hala_graph_formal_asset_return_path_t* path,
    const char* source_object_id)
{
    return (path && source_object_id &&
        strcmp(path->source_object_id, source_object_id) == 0) ? 1 : 0;
}

static int hala_graph_freeze_formal_asset_return_path_matches_workflow(
    const hala_graph_formal_asset_return_path_t* path,
    const char* workflow_lane)
{
    return (path && workflow_lane &&
        strcmp(path->workflow_lane, workflow_lane) == 0) ? 1 : 0;
}

static hala_status_t hala_graph_freeze_collect_formal_asset_return_path_matches(
    const char* value,
    hala_graph_freeze_formal_asset_return_path_matcher_t matcher,
    const hala_graph_formal_asset_return_path_t** paths,
    int32_t path_capacity,
    int32_t* path_count)
{
    int32_t i = 0;
    int32_t count = 0;
    if (!value || value[0] == '\0' || !matcher || path_capacity < 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!paths && path_capacity != 0) {
        return HALA_ERR_INVALID_ARG;
    }
    for (i = 0; i < HALA_GRAPH_COUNT_OF(hala_graph_freeze_formal_asset_return_paths_v1); ++i) {
        const hala_graph_formal_asset_return_path_t* path =
            &hala_graph_freeze_formal_asset_return_paths_v1[i];
        if (!matcher(path, value)) {
            continue;
        }
        if (paths && count < path_capacity) {
            paths[count] = path;
        }
        ++count;
    }
    if (path_count) {
        *path_count = count;
    }
    if (paths && count > path_capacity) {
        return HALA_ERR_RESOURCE;
    }
    return HALA_OK;
}

static const hala_graph_asset_entry_t* hala_graph_freeze_find_asset_entry_by_object_id(
    const char* object_id);

static const char* hala_graph_freeze_object_kind_artifact(
    hala_graph_object_kind_t object_kind)
{
    switch (object_kind) {
        case HALA_GRAPH_OBJECT_WAREHOUSE:
            return "graph_object_warehouse";
        case HALA_GRAPH_OBJECT_REPLAY_SET:
            return "dynamic_replay_set";
        case HALA_GRAPH_OBJECT_PATH_TASK:
            return "path_analysis_task_sheet";
        case HALA_GRAPH_OBJECT_COMMUNITY_REPORT:
            return "community_discovery_report";
        case HALA_GRAPH_OBJECT_FLOW_BENCHMARK:
            return "flow_benchmark_hook";
        default:
            return "";
    }
}

static int hala_graph_freeze_has_workflow_lane(const char* workflow_id)
{
    int32_t i = 0;
    if (!workflow_id) {
        return 0;
    }
    for (i = 0; i < HALA_GRAPH_COUNT_OF(hala_graph_freeze_workflows_v1); ++i) {
        if (strcmp(hala_graph_freeze_workflows_v1[i].workflow_id, workflow_id) == 0) {
            return 1;
        }
    }
    return 0;
}

static int hala_graph_freeze_has_internal_capability(const char* capability)
{
    int32_t i = 0;
    if (!capability) {
        return 0;
    }
    for (i = 0; i < HALA_GRAPH_COUNT_OF(hala_graph_freeze_internal_capabilities_v1); ++i) {
        if (strcmp(hala_graph_freeze_internal_capabilities_v1[i], capability) == 0) {
            return 1;
        }
    }
    return 0;
}

static int hala_graph_freeze_has_integration_target(const char* target)
{
    int32_t i = 0;
    if (!target) {
        return 0;
    }
    for (i = 0; i < HALA_GRAPH_COUNT_OF(hala_graph_freeze_integration_targets_v1); ++i) {
        if (strcmp(hala_graph_freeze_integration_targets_v1[i], target) == 0) {
            return 1;
        }
    }
    return 0;
}

static int hala_graph_freeze_route_sample_overlap(
    const hala_graph_workspace_route_t* route,
    const hala_graph_public_sample_t* sample)
{
    int32_t i = 0;
    if (!route || !sample) {
        return 0;
    }
    if (!hala_graph_freeze_name_list_contains(
            route->target,
            sample->integration_target_count,
            sample->integration_targets)) {
        return 0;
    }
    for (i = 0; i < route->package_kind_count; ++i) {
        if (hala_graph_freeze_name_list_contains(
                route->package_kinds[i],
                sample->package_kind_count,
                sample->package_kinds)) {
            return 1;
        }
    }
    return 0;
}

static const char* hala_graph_freeze_phase_progression_focus(const char* stage)
{
    int32_t i = 0;
    if (!stage) {
        return "";
    }
    for (i = 0; i < HALA_GRAPH_COUNT_OF(hala_graph_freeze_phase_progression_v1); ++i) {
        if (strcmp(hala_graph_freeze_phase_progression_v1[i].stage, stage) == 0) {
            return hala_graph_freeze_phase_progression_v1[i].focus;
        }
    }
    return "";
}

static int hala_graph_freeze_has_delivery_category(const char* category)
{
    int32_t i = 0;
    if (!category || category[0] == '\0') {
        return 0;
    }
    for (i = 0; i < HALA_GRAPH_COUNT_OF(hala_graph_freeze_stage_deliverables_v1); ++i) {
        if (strcmp(hala_graph_freeze_stage_deliverables_v1[i].category, category) == 0) {
            return 1;
        }
    }
    return 0;
}

static int32_t hala_graph_freeze_collect_missing_delivery_categories(
    char categories[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_NAME_MAX],
    int32_t capacity)
{
    int32_t i = 0;
    int32_t count = 0;
    for (i = 0; i < HALA_GRAPH_COUNT_OF(hala_graph_freeze_required_delivery_categories_v1); ++i) {
        const char* category = hala_graph_freeze_required_delivery_categories_v1[i];
        if (hala_graph_freeze_has_delivery_category(category)) {
            continue;
        }
        if (categories && count < capacity) {
            hala_graph_freeze_copy_text(categories[count], HALA_GRAPH_NAME_MAX, category);
        }
        ++count;
    }
    return count;
}

static int32_t hala_graph_freeze_collect_pending_promotions_for_stage(
    const char* target_stage,
    char capability_ids[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_NAME_MAX],
    int32_t capacity)
{
    int32_t i = 0;
    int32_t count = 0;
    if (!target_stage || target_stage[0] == '\0') {
        return 0;
    }
    for (i = 0; i < HALA_GRAPH_COUNT_OF(hala_graph_freeze_promotion_rules_v1); ++i) {
        const hala_graph_promotion_rule_t* rule = &hala_graph_freeze_promotion_rules_v1[i];
        if (rule->current_state != HALA_GRAPH_CONTRACT_FROZEN_SEMANTICS ||
            strcmp(rule->target_stage, target_stage) != 0) {
            continue;
        }
        if (capability_ids && count < capacity) {
            hala_graph_freeze_copy_text(
                capability_ids[count],
                HALA_GRAPH_NAME_MAX,
                rule->capability_id);
        }
        ++count;
    }
    return count;
}

static const hala_graph_promotion_rule_t* hala_graph_freeze_promotion_rule_for_capability(
    const char* capability_id)
{
    int32_t i = 0;
    if (!capability_id || capability_id[0] == '\0') {
        return NULL;
    }
    for (i = 0; i < HALA_GRAPH_COUNT_OF(hala_graph_freeze_promotion_rules_v1); ++i) {
        if (strcmp(hala_graph_freeze_promotion_rules_v1[i].capability_id, capability_id) == 0) {
            return &hala_graph_freeze_promotion_rules_v1[i];
        }
    }
    return NULL;
}

static int32_t hala_graph_freeze_first_usable_promotion_rule_count_internal(void)
{
    int32_t i = 0;
    int32_t count = 0;
    for (i = 0; i < HALA_GRAPH_COUNT_OF(hala_graph_freeze_promotion_rules_v1); ++i) {
        if (strcmp(hala_graph_freeze_promotion_rules_v1[i].target_stage,
                "first_usable_capability") == 0) {
            ++count;
        }
    }
    return count;
}

static const hala_graph_promotion_rule_t* hala_graph_freeze_first_usable_promotion_rule_at_internal(
    int32_t index)
{
    int32_t i = 0;
    int32_t count = 0;
    if (index < 0) {
        return NULL;
    }
    for (i = 0; i < HALA_GRAPH_COUNT_OF(hala_graph_freeze_promotion_rules_v1); ++i) {
        if (strcmp(hala_graph_freeze_promotion_rules_v1[i].target_stage,
                "first_usable_capability") != 0) {
            continue;
        }
        if (count == index) {
            return &hala_graph_freeze_promotion_rules_v1[i];
        }
        ++count;
    }
    return NULL;
}

static int32_t hala_graph_freeze_collect_blocking_bridge_ids(
    char bridge_ids[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_ID_MAX],
    int32_t capacity)
{
    int32_t i = 0;
    int32_t count = 0;
    for (i = 0; i < HALA_GRAPH_COUNT_OF(hala_graph_freeze_bridge_plans_v1); ++i) {
        const hala_graph_bridge_plan_t* plan = &hala_graph_freeze_bridge_plans_v1[i];
        if (plan->replacement_plan[0] != '\0' && plan->exit_condition[0] != '\0') {
            continue;
        }
        if (bridge_ids && count < capacity) {
            hala_graph_freeze_copy_text(
                bridge_ids[count],
                HALA_GRAPH_ID_MAX,
                plan->bridge_id);
        }
        ++count;
    }
    return count;
}

static void hala_graph_freeze_add_blocking_reason(
    char reasons[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_LONG_TEXT_MAX],
    int32_t* count,
    const char* reason)
{
    int32_t slot = 0;
    if (!count || !reason || reason[0] == '\0') {
        return;
    }
    slot = *count;
    if (reasons && slot < HALA_GRAPH_ENTRYPOINT_MAX) {
        hala_graph_freeze_copy_text(reasons[slot], HALA_GRAPH_LONG_TEXT_MAX, reason);
    }
    *count = slot + 1;
}

static hala_status_t hala_graph_freeze_build_workspace_store(
    const char* object_id,
    hala_graph_store_t* store)
{
    hala_graph_replay_set_t replay;
    hala_status_t st = HALA_OK;
    if (!object_id || !store) {
        return HALA_ERR_NULL_PTR;
    }
    memset(store, 0, sizeof(*store));
    memset(&replay, 0, sizeof(replay));
    if (strcmp(object_id, "graph-warehouse-knowledge-v1") == 0) {
        return hala_graph_freeze_build_knowledge_graph_sample(store);
    }
    if (strcmp(object_id, "graph-warehouse-transport-base-v1") == 0) {
        st = hala_graph_freeze_build_transport_replay_sample(store, &replay);
        hala_graph_replay_release(&replay);
        return st;
    }
    if (strcmp(object_id, "graph-warehouse-transport-replayed-v1") == 0) {
        return hala_graph_freeze_build_transport_replayed_sample(store);
    }
    if (strcmp(object_id, "graph-warehouse-community-v1") == 0) {
        return hala_graph_freeze_build_community_network_sample(store);
    }
    return HALA_ERR_INDEX;
}

static hala_status_t hala_graph_freeze_expect_formal_object_kind(
    const char* object_id,
    hala_graph_object_kind_t expected_kind)
{
    const hala_graph_formal_object_t* formal_object = NULL;
    if (!object_id) {
        return HALA_ERR_NULL_PTR;
    }
    formal_object = hala_graph_freeze_find_formal_object(object_id);
    if (!formal_object) {
        return HALA_ERR_INDEX;
    }
    if (formal_object->object_kind != expected_kind) {
        return HALA_ERR_INVALID_ARG;
    }
    return HALA_OK;
}

static int hala_graph_freeze_workspace_table_contract_coverage(void)
{
    int32_t i = 0;
    for (i = 0; i < HALA_GRAPH_COUNT_OF(hala_graph_freeze_formal_objects_v1); ++i) {
        const hala_graph_formal_object_t* object = &hala_graph_freeze_formal_objects_v1[i];
        hala_graph_store_t store;
        if (object->object_kind != HALA_GRAPH_OBJECT_WAREHOUSE) {
            continue;
        }
        memset(&store, 0, sizeof(store));
        if (hala_graph_freeze_build_workspace_store(object->object_id, &store) != HALA_OK) {
            hala_graph_store_release(&store);
            return 0;
        }
        if (hala_graph_freeze_table_contract_ready(
                object->object_id,
                &store.node_attrs,
                &store.edge_attrs) <= 0.0) {
            hala_graph_store_release(&store);
            return 0;
        }
        hala_graph_store_release(&store);
    }
    return 1;
}

static hala_status_t hala_graph_freeze_push_diagnostic(
    hala_graph_diagnostic_t** records,
    int32_t* count,
    int32_t* capacity,
    hala_status_t status,
    const char* phase,
    const char* tag,
    const char* message,
    int64_t timestamp_us,
    int32_t node,
    int32_t edge);

static hala_status_t hala_graph_freeze_workspace_push_note(
    hala_graph_freeze_workspace_entry_t* entry,
    int passed,
    const char* tag,
    const char* pass_message,
    const char* fail_message)
{
    return hala_graph_freeze_push_diagnostic(
        &entry->diagnostics,
        &entry->diagnostic_count,
        &entry->diagnostic_capacity,
        passed ? HALA_OK : HALA_ERR_STATE,
        "workspace_entry",
        tag,
        passed ? pass_message : fail_message,
        0,
        -1,
        -1);
}

static void hala_graph_freeze_zero_attr_value(
    hala_graph_attr_value_t* value,
    hala_graph_attr_type_t type)
{
    if (!value) {
        return;
    }
    memset(value, 0, sizeof(*value));
    value->type = type;
}

static int hala_graph_freeze_attr_count_fits(
    int64_t row_count,
    int32_t field_count,
    size_t* total_out)
{
    size_t rows = (size_t)row_count;
    size_t fields = (size_t)field_count;
    if (row_count < 0 || field_count < 0) {
        return 0;
    }
    if (fields != 0 && rows > (SIZE_MAX / fields)) {
        return 0;
    }
    if (total_out) {
        *total_out = rows * fields;
    }
    return 1;
}

static hala_graph_attr_value_t* hala_graph_freeze_attr_cell(
    hala_graph_attr_table_t* table,
    int64_t row,
    int32_t field_index)
{
    if (!table || !table->values) {
        return NULL;
    }
    if (row < 0 || row >= table->row_count ||
        field_index < 0 || field_index >= table->field_count) {
        return NULL;
    }
    return &table->values[(size_t)row * (size_t)table->field_count + (size_t)field_index];
}

static hala_status_t hala_graph_freeze_ensure_diagnostics(
    hala_graph_diagnostic_t** records,
    int32_t* capacity,
    int32_t needed)
{
    int32_t new_capacity = 0;
    hala_graph_diagnostic_t* grown = NULL;
    if (!records || !capacity) {
        return HALA_ERR_NULL_PTR;
    }
    if (needed <= *capacity) {
        return HALA_OK;
    }
    new_capacity = (*capacity > 0) ? (*capacity * 2) : 8;
    while (new_capacity < needed) {
        if (new_capacity > INT32_MAX / 2) {
            new_capacity = needed;
            break;
        }
        new_capacity *= 2;
    }
    grown = (hala_graph_diagnostic_t*)realloc(*records,
        (size_t)new_capacity * sizeof(hala_graph_diagnostic_t));
    if (!grown) {
        return HALA_ERR_ALLOC;
    }
    memset(grown + *capacity, 0,
        (size_t)(new_capacity - *capacity) * sizeof(hala_graph_diagnostic_t));
    *records = grown;
    *capacity = new_capacity;
    return HALA_OK;
}

static hala_status_t hala_graph_freeze_push_diagnostic(
    hala_graph_diagnostic_t** records,
    int32_t* count,
    int32_t* capacity,
    hala_status_t status,
    const char* phase,
    const char* tag,
    const char* message,
    int64_t timestamp_us,
    int32_t node,
    int32_t edge)
{
    hala_graph_diagnostic_t* record = NULL;
    hala_status_t st = HALA_OK;
    if (!records || !count || !capacity) {
        return HALA_ERR_NULL_PTR;
    }
    st = hala_graph_freeze_ensure_diagnostics(records, capacity, *count + 1);
    if (st != HALA_OK) {
        return st;
    }
    record = &(*records)[(*count)++];
    memset(record, 0, sizeof(*record));
    record->status = status;
    record->timestamp_us = timestamp_us;
    record->node = node;
    record->edge = edge;
    hala_graph_freeze_copy_text(record->phase, sizeof(record->phase), phase);
    hala_graph_freeze_copy_text(record->tag, sizeof(record->tag), tag);
    hala_graph_freeze_copy_text(record->message, sizeof(record->message), message);
    return HALA_OK;
}

static void hala_graph_freeze_release_diagnostics(
    hala_graph_diagnostic_t** records,
    int32_t* count,
    int32_t* capacity)
{
    if (records) {
        free(*records);
        *records = NULL;
    }
    if (count) {
        *count = 0;
    }
    if (capacity) {
        *capacity = 0;
    }
}

static void hala_graph_freeze_normalize_edge(
    int32_t directed,
    int32_t* src,
    int32_t* dst)
{
    int32_t tmp = 0;
    if (directed || !src || !dst) {
        return;
    }
    if (*src > *dst) {
        tmp = *src;
        *src = *dst;
        *dst = tmp;
    }
}

static void hala_graph_freeze_store_clear_compression(hala_graph_store_t* store)
{
    if (!store) {
        return;
    }
    free(store->csr_indptr);
    free(store->csr_indices);
    free(store->csr_weights);
    free(store->csc_indptr);
    free(store->csc_indices);
    free(store->csc_weights);
    store->csr_indptr = NULL;
    store->csr_indices = NULL;
    store->csr_weights = NULL;
    store->csc_indptr = NULL;
    store->csc_indices = NULL;
    store->csc_weights = NULL;
    memset(&store->csr, 0, sizeof(store->csr));
    memset(&store->csc, 0, sizeof(store->csc));
    store->compression_ratio = 0.0;
}

static int64_t hala_graph_freeze_count_active_edges(const hala_graph_store_t* store)
{
    int64_t i = 0;
    int64_t count = 0;
    if (!store) {
        return 0;
    }
    for (i = 0; i < store->edge_count; ++i) {
        if (store->edges[i].active) {
            ++count;
        }
    }
    return count;
}

static int hala_graph_freeze_has_negative_edge(const hala_graph_store_t* store)
{
    int64_t i = 0;
    if (!store) {
        return 0;
    }
    for (i = 0; i < store->edge_count; ++i) {
        if (store->edges[i].active && store->edges[i].weight < 0.0) {
            return 1;
        }
    }
    return 0;
}

static int64_t hala_graph_freeze_find_edge_index(
    const hala_graph_store_t* store,
    int32_t src,
    int32_t dst)
{
    int64_t i = 0;
    if (!store) {
        return -1;
    }
    hala_graph_freeze_normalize_edge(store->meta.directed, &src, &dst);
    for (i = store->edge_count - 1; i >= 0; --i) {
        if (!store->edges[i].active) {
            continue;
        }
        if (store->edges[i].src == src && store->edges[i].dst == dst) {
            return i;
        }
    }
    return -1;
}

void hala_graph_metadata_init(
    hala_graph_metadata_t* meta,
    hala_graph_object_kind_t object_kind)
{
    if (!meta) {
        return;
    }
    memset(meta, 0, sizeof(*meta));
    meta->schema_version = HALA_GRAPH_FREEZE_SCHEMA_VERSION;
    meta->revision = 1;
    meta->lineage_revision = 0;
    meta->object_kind = object_kind;
    meta->source_format = HALA_GRAPH_FORMAT_NONE;
    hala_graph_freeze_copy_text(meta->stage, sizeof(meta->stage), "base_freeze");
    hala_graph_freeze_copy_text(meta->producer, sizeof(meta->producer), "hala_graph_freeze");
    hala_graph_freeze_copy_text(meta->created_at, sizeof(meta->created_at), "frozen");
    hala_graph_freeze_copy_text(meta->updated_at, sizeof(meta->updated_at), "frozen");
}

static void hala_graph_freeze_set_asset_identity(
    hala_graph_metadata_t* meta,
    hala_graph_object_kind_t object_kind,
    hala_graph_format_t source_format,
    int32_t directed,
    int32_t dynamic_graph,
    int32_t multi_attribute,
    const char* object_id,
    const char* object_name,
    const char* scenario)
{
    if (!meta) {
        return;
    }
    hala_graph_metadata_init(meta, object_kind);
    meta->source_format = source_format;
    meta->directed = directed ? 1 : 0;
    meta->dynamic_graph = dynamic_graph ? 1 : 0;
    meta->multi_attribute = multi_attribute ? 1 : 0;
    hala_graph_freeze_copy_text(meta->project_id, sizeof(meta->project_id), "hala-graph");
    hala_graph_freeze_copy_text(meta->workspace_id, sizeof(meta->workspace_id), "graph-freeze");
    hala_graph_freeze_copy_text(meta->producer, sizeof(meta->producer), "hala_graph.foundation");
    hala_graph_freeze_copy_text(meta->created_at, sizeof(meta->created_at), "2026-03-22");
    hala_graph_freeze_copy_text(meta->updated_at, sizeof(meta->updated_at), "2026-03-22");
    hala_graph_freeze_copy_text(meta->object_id, sizeof(meta->object_id), object_id);
    hala_graph_freeze_copy_text(meta->object_name, sizeof(meta->object_name), object_name);
    hala_graph_freeze_copy_text(meta->scenario, sizeof(meta->scenario), scenario);
}

hala_status_t hala_graph_version_trace_append(
    hala_graph_version_trace_t* trace,
    const char* stage,
    const char* input_object_id,
    const char* output_object_id,
    const char* note)
{
    hala_graph_version_step_t* step = NULL;
    if (!trace) {
        return HALA_ERR_NULL_PTR;
    }
    if (trace->step_count >= HALA_GRAPH_TRACE_MAX) {
        return (hala_status_t)HALA_ERR_RESOURCE;
    }
    step = &trace->steps[trace->step_count];
    memset(step, 0, sizeof(*step));
    step->step_index = (uint32_t)trace->step_count;
    hala_graph_freeze_copy_text(step->stage, sizeof(step->stage), stage);
    hala_graph_freeze_copy_text(step->input_object_id, sizeof(step->input_object_id), input_object_id);
    hala_graph_freeze_copy_text(step->output_object_id, sizeof(step->output_object_id), output_object_id);
    hala_graph_freeze_copy_text(step->note, sizeof(step->note), note);
    ++trace->step_count;
    return HALA_OK;
}

hala_status_t hala_graph_attr_table_init(
    hala_graph_attr_table_t* table,
    int64_t row_count,
    int32_t field_count)
{
    size_t total = 0;
    size_t i = 0;
    if (!table) {
        return HALA_ERR_NULL_PTR;
    }
    memset(table, 0, sizeof(*table));
    if (!hala_graph_freeze_attr_count_fits(row_count, field_count, &total)) {
        return HALA_ERR_INVALID_ARG;
    }
    table->row_count = row_count;
    table->field_count = field_count;
    if (field_count > 0) {
        table->fields = (hala_graph_attr_field_t*)calloc((size_t)field_count,
            sizeof(hala_graph_attr_field_t));
        if (!table->fields) {
            hala_graph_attr_table_release(table);
            return HALA_ERR_ALLOC;
        }
    }
    if (total > 0) {
        table->values = (hala_graph_attr_value_t*)malloc(
            total * sizeof(hala_graph_attr_value_t));
        if (!table->values) {
            hala_graph_attr_table_release(table);
            return HALA_ERR_ALLOC;
        }
        for (i = 0; i < total; ++i) {
            hala_graph_freeze_zero_attr_value(&table->values[i], HALA_GRAPH_ATTR_EMPTY);
        }
    }
    return HALA_OK;
}

void hala_graph_attr_table_release(hala_graph_attr_table_t* table)
{
    if (!table) {
        return;
    }
    free(table->fields);
    free(table->values);
    memset(table, 0, sizeof(*table));
}

hala_status_t hala_graph_attr_table_define_field(
    hala_graph_attr_table_t* table,
    int32_t field_index,
    const char* name,
    hala_graph_attr_type_t type,
    const char* unit,
    const char* encoding,
    const char* precision)
{
    int64_t row = 0;
    if (!table) {
        return HALA_ERR_NULL_PTR;
    }
    if (field_index < 0 || field_index >= table->field_count) {
        return HALA_ERR_INDEX;
    }
    memset(&table->fields[field_index], 0, sizeof(table->fields[field_index]));
    table->fields[field_index].type = type;
    hala_graph_freeze_copy_text(table->fields[field_index].name,
        sizeof(table->fields[field_index].name), name);
    hala_graph_freeze_copy_text(table->fields[field_index].unit,
        sizeof(table->fields[field_index].unit), unit);
    hala_graph_freeze_copy_text(table->fields[field_index].encoding,
        sizeof(table->fields[field_index].encoding), encoding);
    hala_graph_freeze_copy_text(table->fields[field_index].precision,
        sizeof(table->fields[field_index].precision), precision);
    for (row = 0; row < table->row_count; ++row) {
        hala_graph_attr_value_t* cell = hala_graph_freeze_attr_cell(table, row, field_index);
        if (cell) {
            hala_graph_freeze_zero_attr_value(cell, type);
        }
    }
    return HALA_OK;
}

hala_status_t hala_graph_attr_table_resize_rows(
    hala_graph_attr_table_t* table,
    int64_t row_count)
{
    size_t new_total = 0;
    size_t old_total = 0;
    hala_graph_attr_value_t* grown = NULL;
    size_t i = 0;
    if (!table) {
        return HALA_ERR_NULL_PTR;
    }
    if (!hala_graph_freeze_attr_count_fits(row_count, table->field_count, &new_total) ||
        !hala_graph_freeze_attr_count_fits(table->row_count, table->field_count, &old_total)) {
        return HALA_ERR_INVALID_ARG;
    }
    if (new_total == old_total) {
        table->row_count = row_count;
        return HALA_OK;
    }
    if (new_total == 0) {
        free(table->values);
        table->values = NULL;
        table->row_count = row_count;
        return HALA_OK;
    }
    grown = (hala_graph_attr_value_t*)realloc(table->values,
        new_total * sizeof(hala_graph_attr_value_t));
    if (!grown) {
        return HALA_ERR_ALLOC;
    }
    table->values = grown;
    if (new_total > old_total) {
        for (i = old_total; i < new_total; ++i) {
            int32_t field_index = (table->field_count > 0) ?
                (int32_t)(i % (size_t)table->field_count) : 0;
            hala_graph_attr_type_t type = (table->field_count > 0) ?
                table->fields[field_index].type : HALA_GRAPH_ATTR_EMPTY;
            hala_graph_freeze_zero_attr_value(&table->values[i], type);
        }
    }
    table->row_count = row_count;
    return HALA_OK;
}

hala_status_t hala_graph_attr_table_set_float(
    hala_graph_attr_table_t* table,
    int64_t row,
    int32_t field_index,
    double value)
{
    hala_graph_attr_value_t* cell = hala_graph_freeze_attr_cell(table, row, field_index);
    if (!cell) {
        return HALA_ERR_INDEX;
    }
    if (table->fields[field_index].type != HALA_GRAPH_ATTR_FLOAT64) {
        return HALA_ERR_DTYPE;
    }
    cell->type = HALA_GRAPH_ATTR_FLOAT64;
    cell->data.f64 = value;
    return HALA_OK;
}

hala_status_t hala_graph_attr_table_set_int(
    hala_graph_attr_table_t* table,
    int64_t row,
    int32_t field_index,
    int64_t value)
{
    hala_graph_attr_value_t* cell = hala_graph_freeze_attr_cell(table, row, field_index);
    if (!cell) {
        return HALA_ERR_INDEX;
    }
    if (table->fields[field_index].type != HALA_GRAPH_ATTR_INT64) {
        return HALA_ERR_DTYPE;
    }
    cell->type = HALA_GRAPH_ATTR_INT64;
    cell->data.i64 = value;
    return HALA_OK;
}

hala_status_t hala_graph_attr_table_set_bool(
    hala_graph_attr_table_t* table,
    int64_t row,
    int32_t field_index,
    int32_t value)
{
    hala_graph_attr_value_t* cell = hala_graph_freeze_attr_cell(table, row, field_index);
    if (!cell) {
        return HALA_ERR_INDEX;
    }
    if (table->fields[field_index].type != HALA_GRAPH_ATTR_BOOL) {
        return HALA_ERR_DTYPE;
    }
    cell->type = HALA_GRAPH_ATTR_BOOL;
    cell->data.b32 = value ? 1 : 0;
    return HALA_OK;
}

hala_status_t hala_graph_attr_table_set_text(
    hala_graph_attr_table_t* table,
    int64_t row,
    int32_t field_index,
    const char* value)
{
    hala_graph_attr_value_t* cell = hala_graph_freeze_attr_cell(table, row, field_index);
    if (!cell) {
        return HALA_ERR_INDEX;
    }
    if (table->fields[field_index].type != HALA_GRAPH_ATTR_TEXT_UTF8) {
        return HALA_ERR_DTYPE;
    }
    cell->type = HALA_GRAPH_ATTR_TEXT_UTF8;
    hala_graph_freeze_copy_text(cell->data.text, sizeof(cell->data.text), value);
    return HALA_OK;
}

const hala_graph_attr_value_t* hala_graph_attr_table_get(
    const hala_graph_attr_table_t* table,
    int64_t row,
    int32_t field_index)
{
    if (!table || !table->values) {
        return NULL;
    }
    if (row < 0 || row >= table->row_count ||
        field_index < 0 || field_index >= table->field_count) {
        return NULL;
    }
    return &table->values[(size_t)row * (size_t)table->field_count + (size_t)field_index];
}

static const char* hala_graph_freeze_graphml_type(hala_graph_attr_type_t type)
{
    switch (type) {
        case HALA_GRAPH_ATTR_FLOAT64: return "double";
        case HALA_GRAPH_ATTR_INT64: return "long";
        case HALA_GRAPH_ATTR_BOOL: return "boolean";
        case HALA_GRAPH_ATTR_TEXT_UTF8: return "string";
        default: return "string";
    }
}

static const char* hala_graph_freeze_gexf_type(hala_graph_attr_type_t type)
{
    return hala_graph_freeze_graphml_type(type);
}

static void hala_graph_freeze_xml_escape(FILE* out, const char* text)
{
    const char* cursor = text ? text : "";
    if (!out) {
        return;
    }
    while (*cursor) {
        switch (*cursor) {
            case '&': fputs("&amp;", out); break;
            case '<': fputs("&lt;", out); break;
            case '>': fputs("&gt;", out); break;
            case '"': fputs("&quot;", out); break;
            case '\'': fputs("&apos;", out); break;
            default: fputc((unsigned char)*cursor, out); break;
        }
        ++cursor;
    }
}

static const char* hala_graph_freeze_ltrim(const char* text)
{
    const unsigned char* cursor = (const unsigned char*)text;
    while (cursor && *cursor && isspace(*cursor)) {
        ++cursor;
    }
    return (const char*)cursor;
}

static void hala_graph_freeze_trim_copy(const char* src, char* dst, size_t cap)
{
    const char* start = NULL;
    const char* end = NULL;
    size_t len = 0u;
    if (!dst || cap == 0u) {
        return;
    }
    dst[0] = '\0';
    if (!src) {
        return;
    }
    start = hala_graph_freeze_ltrim(src);
    end = start + strlen(start);
    while (end > start && isspace((unsigned char)end[-1])) {
        --end;
    }
    len = (size_t)(end - start);
    if (len >= cap) {
        len = cap - 1u;
    }
    if (len > 0u) {
        memcpy(dst, start, len);
    }
    dst[len] = '\0';
}

static void hala_graph_freeze_copy_path_stem(char* dst, size_t cap, const char* path)
{
    const char* base = path;
    const char* dot = NULL;
    const char* cursor = NULL;
    size_t len = 0u;
    if (!dst || cap == 0u) {
        return;
    }
    dst[0] = '\0';
    if (!path) {
        return;
    }
    for (cursor = path; *cursor; ++cursor) {
        if (*cursor == '/' || *cursor == '\\') {
            base = cursor + 1;
        }
    }
    dot = strrchr(base, '.');
    if (!dot || dot <= base) {
        hala_graph_freeze_copy_text(dst, cap, base);
        return;
    }
    len = (size_t)(dot - base);
    if (len >= cap) {
        len = cap - 1u;
    }
    if (len > 0u) {
        memcpy(dst, base, len);
    }
    dst[len] = '\0';
}

static int hala_graph_freeze_text_ieq(const char* lhs, const char* rhs)
{
    unsigned char a = 0u;
    unsigned char b = 0u;
    if (!lhs || !rhs) {
        return 0;
    }
    while (*lhs && *rhs) {
        a = (unsigned char)tolower((unsigned char)*lhs);
        b = (unsigned char)tolower((unsigned char)*rhs);
        if (a != b) {
            return 0;
        }
        ++lhs;
        ++rhs;
    }
    return (*lhs == '\0' && *rhs == '\0') ? 1 : 0;
}

static void hala_graph_freeze_xml_copy_span_unescaped(
    const char* start,
    const char* end,
    char* dst,
    size_t cap)
{
    size_t index = 0u;
    if (!dst || cap == 0u) {
        return;
    }
    dst[0] = '\0';
    if (!start || !end || end < start) {
        return;
    }
    while (start < end && index + 1u < cap) {
        if ((size_t)(end - start) >= 5u && strncmp(start, "&amp;", 5u) == 0) {
            dst[index++] = '&';
            start += 5;
        } else if ((size_t)(end - start) >= 4u && strncmp(start, "&lt;", 4u) == 0) {
            dst[index++] = '<';
            start += 4;
        } else if ((size_t)(end - start) >= 4u && strncmp(start, "&gt;", 4u) == 0) {
            dst[index++] = '>';
            start += 4;
        } else if ((size_t)(end - start) >= 6u && strncmp(start, "&quot;", 6u) == 0) {
            dst[index++] = '"';
            start += 6;
        } else if ((size_t)(end - start) >= 6u && strncmp(start, "&apos;", 6u) == 0) {
            dst[index++] = '\'';
            start += 6;
        } else {
            dst[index++] = *start++;
        }
    }
    dst[index] = '\0';
}

static int hala_graph_freeze_xml_attr_value(
    const char* text,
    const char* attr,
    char* out,
    size_t out_cap)
{
    const char* cursor = NULL;
    size_t attr_len = 0u;
    if (!text || !attr || !out || out_cap == 0u) {
        return 0;
    }
    out[0] = '\0';
    attr_len = strlen(attr);
    cursor = text;
    while ((cursor = strstr(cursor, attr)) != NULL) {
        const char* scan = cursor + attr_len;
        const char* end = NULL;
        char quote = '\0';
        if (cursor != text) {
            char prev = cursor[-1];
            if (!(isspace((unsigned char)prev) || prev == '<' || prev == '/')) {
                cursor += attr_len;
                continue;
            }
        }
        while (*scan && isspace((unsigned char)*scan)) {
            ++scan;
        }
        if (*scan != '=') {
            cursor += attr_len;
            continue;
        }
        ++scan;
        while (*scan && isspace((unsigned char)*scan)) {
            ++scan;
        }
        if (*scan != '"' && *scan != '\'') {
            return 0;
        }
        quote = *scan++;
        end = strchr(scan, quote);
        if (!end) {
            return 0;
        }
        hala_graph_freeze_xml_copy_span_unescaped(scan, end, out, out_cap);
        return 1;
    }
    return 0;
}

static int hala_graph_freeze_xml_text_value(
    const char* text,
    char* out,
    size_t out_cap)
{
    const char* start = NULL;
    const char* end = NULL;
    if (!text || !out || out_cap == 0u) {
        return 0;
    }
    out[0] = '\0';
    start = strchr(text, '>');
    if (!start) {
        return 0;
    }
    ++start;
    end = strstr(start, "</");
    if (!end || end < start) {
        return 0;
    }
    hala_graph_freeze_xml_copy_span_unescaped(start, end, out, out_cap);
    return 1;
}

static hala_graph_attr_type_t hala_graph_freeze_parse_attr_type_name(const char* text)
{
    if (!text || text[0] == '\0') {
        return HALA_GRAPH_ATTR_TEXT_UTF8;
    }
    if (hala_graph_freeze_text_ieq(text, "double") ||
        hala_graph_freeze_text_ieq(text, "float") ||
        hala_graph_freeze_text_ieq(text, "float64")) {
        return HALA_GRAPH_ATTR_FLOAT64;
    }
    if (hala_graph_freeze_text_ieq(text, "long") ||
        hala_graph_freeze_text_ieq(text, "int") ||
        hala_graph_freeze_text_ieq(text, "integer") ||
        hala_graph_freeze_text_ieq(text, "int64")) {
        return HALA_GRAPH_ATTR_INT64;
    }
    if (hala_graph_freeze_text_ieq(text, "boolean") ||
        hala_graph_freeze_text_ieq(text, "bool")) {
        return HALA_GRAPH_ATTR_BOOL;
    }
    return HALA_GRAPH_ATTR_TEXT_UTF8;
}

static int hala_graph_freeze_parse_i64_text(const char* text, int64_t* out)
{
    char buffer[HALA_GRAPH_TEXT_MAX];
    char* end = NULL;
    long long value = 0;
    if (!text || !out) {
        return 0;
    }
    hala_graph_freeze_trim_copy(text, buffer, sizeof(buffer));
    if (buffer[0] == '\0') {
        return 0;
    }
    errno = 0;
    value = strtoll(buffer, &end, 10);
    if (errno != 0 || !end || *end != '\0') {
        return 0;
    }
    *out = (int64_t)value;
    return 1;
}

static int hala_graph_freeze_parse_double_text(const char* text, double* out)
{
    char buffer[HALA_GRAPH_TEXT_MAX];
    char* end = NULL;
    double value = 0.0;
    if (!text || !out) {
        return 0;
    }
    hala_graph_freeze_trim_copy(text, buffer, sizeof(buffer));
    if (buffer[0] == '\0') {
        return 0;
    }
    errno = 0;
    value = strtod(buffer, &end);
    if (errno != 0 || !end || *end != '\0') {
        return 0;
    }
    *out = value;
    return 1;
}

static int hala_graph_freeze_parse_bool_text(const char* text, int32_t* out)
{
    char buffer[HALA_GRAPH_TEXT_MAX];
    if (!text || !out) {
        return 0;
    }
    hala_graph_freeze_trim_copy(text, buffer, sizeof(buffer));
    if (buffer[0] == '\0') {
        return 0;
    }
    if (hala_graph_freeze_text_ieq(buffer, "true") ||
        strcmp(buffer, "1") == 0) {
        *out = 1;
        return 1;
    }
    if (hala_graph_freeze_text_ieq(buffer, "false") ||
        strcmp(buffer, "0") == 0) {
        *out = 0;
        return 1;
    }
    return 0;
}

static int hala_graph_freeze_parse_field_index(
    const char* id,
    char prefix,
    int32_t* out)
{
    int64_t value = 0;
    if (!id || !out || id[0] != prefix || id[1] == '\0') {
        return 0;
    }
    if (!hala_graph_freeze_parse_i64_text(id + 1, &value)) {
        return 0;
    }
    if (value < 0 || value > INT32_MAX) {
        return 0;
    }
    *out = (int32_t)value;
    return 1;
}

static hala_status_t hala_graph_freeze_import_fields_ensure(
    hala_graph_attr_field_t** fields,
    int32_t* count,
    int32_t required_count)
{
    hala_graph_attr_field_t* grown = NULL;
    int32_t i = 0;
    if (!fields || !count) {
        return HALA_ERR_NULL_PTR;
    }
    if (required_count <= *count) {
        return HALA_OK;
    }
    grown = (hala_graph_attr_field_t*)realloc(
        *fields,
        (size_t)required_count * sizeof(hala_graph_attr_field_t));
    if (!grown) {
        return HALA_ERR_ALLOC;
    }
    for (i = *count; i < required_count; ++i) {
        memset(&grown[i], 0, sizeof(grown[i]));
        grown[i].type = HALA_GRAPH_ATTR_EMPTY;
    }
    *fields = grown;
    *count = required_count;
    return HALA_OK;
}

static hala_status_t hala_graph_freeze_import_plan_set_field(
    hala_graph_attr_field_t** fields,
    int32_t* count,
    const char* id,
    char prefix,
    const char* name,
    const char* type_name)
{
    int32_t index = 0;
    hala_status_t st = HALA_OK;
    if (!hala_graph_freeze_parse_field_index(id, prefix, &index)) {
        return (hala_status_t)HALA_ERR_FORMAT;
    }
    st = hala_graph_freeze_import_fields_ensure(fields, count, index + 1);
    if (st != HALA_OK) {
        return st;
    }
    hala_graph_freeze_copy_text((*fields)[index].name, sizeof((*fields)[index].name), name);
    (*fields)[index].type = hala_graph_freeze_parse_attr_type_name(type_name);
    return HALA_OK;
}

static void hala_graph_freeze_import_plan_release(hala_graph_import_plan_t* plan)
{
    if (!plan) {
        return;
    }
    free(plan->node_fields);
    free(plan->edge_fields);
    memset(plan, 0, sizeof(*plan));
}

static hala_status_t hala_graph_freeze_store_prepare_import(
    hala_graph_store_t* store,
    const hala_graph_import_plan_t* plan)
{
    hala_graph_metadata_t meta;
    hala_status_t st = HALA_OK;
    int32_t field = 0;
    if (!store || !plan) {
        return HALA_ERR_NULL_PTR;
    }
    hala_graph_metadata_init(&meta, HALA_GRAPH_OBJECT_WAREHOUSE);
    hala_graph_freeze_copy_text(meta.object_id, sizeof(meta.object_id), plan->object_id);
    st = hala_graph_store_init(
        store,
        &meta,
        plan->node_count,
        plan->edge_count,
        plan->directed);
    if (st != HALA_OK) {
        return st;
    }
    hala_graph_attr_table_release(&store->node_attrs);
    st = hala_graph_attr_table_init(
        &store->node_attrs,
        plan->node_count,
        plan->node_field_count);
    if (st != HALA_OK) {
        hala_graph_store_release(store);
        return st;
    }
    for (field = 0; field < plan->node_field_count; ++field) {
        char fallback_name[HALA_GRAPH_TAG_MAX];
        const hala_graph_attr_field_t* spec = &plan->node_fields[field];
        if (spec->name[0] == '\0') {
            (void)snprintf(fallback_name, sizeof(fallback_name), "node_field_%d", field);
        } else {
            fallback_name[0] = '\0';
        }
        st = hala_graph_attr_table_define_field(
            &store->node_attrs,
            field,
            (spec->name[0] != '\0') ? spec->name : fallback_name,
            (spec->type != HALA_GRAPH_ATTR_EMPTY) ? spec->type : HALA_GRAPH_ATTR_TEXT_UTF8,
            "",
            "",
            "");
        if (st != HALA_OK) {
            hala_graph_store_release(store);
            return st;
        }
    }
    hala_graph_attr_table_release(&store->edge_attrs);
    st = hala_graph_attr_table_init(
        &store->edge_attrs,
        plan->edge_count,
        plan->edge_field_count);
    if (st != HALA_OK) {
        hala_graph_store_release(store);
        return st;
    }
    for (field = 0; field < plan->edge_field_count; ++field) {
        char fallback_name[HALA_GRAPH_TAG_MAX];
        const hala_graph_attr_field_t* spec = &plan->edge_fields[field];
        if (spec->name[0] == '\0') {
            (void)snprintf(fallback_name, sizeof(fallback_name), "edge_field_%d", field);
        } else {
            fallback_name[0] = '\0';
        }
        st = hala_graph_attr_table_define_field(
            &store->edge_attrs,
            field,
            (spec->name[0] != '\0') ? spec->name : fallback_name,
            (spec->type != HALA_GRAPH_ATTR_EMPTY) ? spec->type : HALA_GRAPH_ATTR_TEXT_UTF8,
            "",
            "",
            "");
        if (st != HALA_OK) {
            hala_graph_store_release(store);
            return st;
        }
    }
    return HALA_OK;
}

static hala_status_t hala_graph_freeze_attr_table_set_parsed(
    hala_graph_attr_table_t* table,
    int64_t row,
    int32_t field_index,
    const char* text)
{
    const hala_graph_attr_field_t* field = NULL;
    char buffer[HALA_GRAPH_TEXT_MAX];
    double f64 = 0.0;
    int64_t i64 = 0;
    int32_t b32 = 0;
    if (!table || !text) {
        return HALA_ERR_NULL_PTR;
    }
    if (field_index < 0 || field_index >= table->field_count) {
        return HALA_ERR_INDEX;
    }
    field = &table->fields[field_index];
    hala_graph_freeze_trim_copy(text, buffer, sizeof(buffer));
    if (buffer[0] == '\0') {
        if (field->type == HALA_GRAPH_ATTR_TEXT_UTF8 ||
            field->type == HALA_GRAPH_ATTR_EMPTY) {
            return hala_graph_attr_table_set_text(table, row, field_index, "");
        }
        return HALA_OK;
    }
    switch (field->type) {
        case HALA_GRAPH_ATTR_FLOAT64:
            if (!hala_graph_freeze_parse_double_text(buffer, &f64)) {
                return (hala_status_t)HALA_ERR_FORMAT;
            }
            return hala_graph_attr_table_set_float(table, row, field_index, f64);
        case HALA_GRAPH_ATTR_INT64:
            if (!hala_graph_freeze_parse_i64_text(buffer, &i64)) {
                return (hala_status_t)HALA_ERR_FORMAT;
            }
            return hala_graph_attr_table_set_int(table, row, field_index, i64);
        case HALA_GRAPH_ATTR_BOOL:
            if (!hala_graph_freeze_parse_bool_text(buffer, &b32)) {
                return (hala_status_t)HALA_ERR_FORMAT;
            }
            return hala_graph_attr_table_set_bool(table, row, field_index, b32);
        case HALA_GRAPH_ATTR_TEXT_UTF8:
        case HALA_GRAPH_ATTR_EMPTY:
        default:
            return hala_graph_attr_table_set_text(table, row, field_index, buffer);
    }
}

static void hala_graph_freeze_format_value(
    const hala_graph_attr_value_t* value,
    char* buffer,
    size_t buffer_size)
{
    if (!buffer || buffer_size == 0) {
        return;
    }
    buffer[0] = '\0';
    if (!value) {
        return;
    }
    switch (value->type) {
        case HALA_GRAPH_ATTR_FLOAT64:
            (void)snprintf(buffer, buffer_size, "%.17g", value->data.f64);
            break;
        case HALA_GRAPH_ATTR_INT64:
            (void)snprintf(buffer, buffer_size, "%lld",
                (long long)value->data.i64);
            break;
        case HALA_GRAPH_ATTR_BOOL:
            (void)snprintf(buffer, buffer_size, "%s",
                value->data.b32 ? "true" : "false");
            break;
        case HALA_GRAPH_ATTR_TEXT_UTF8:
            hala_graph_freeze_copy_text(buffer, buffer_size, value->data.text);
            break;
        default:
            break;
    }
}

static void hala_graph_freeze_gexf_node_label(
    const hala_graph_store_t* store,
    int32_t node,
    char* buffer,
    size_t buffer_size)
{
    int32_t field = 0;
    if (!buffer || buffer_size == 0u) {
        return;
    }
    buffer[0] = '\0';
    if (!store || node < 0 || node >= store->node_count) {
        return;
    }
    for (field = 0; field < store->node_attrs.field_count; ++field) {
        if (hala_graph_freeze_text_ieq(store->node_attrs.fields[field].name, "label")) {
            const hala_graph_attr_value_t* value =
                hala_graph_attr_table_get(&store->node_attrs, node, field);
            hala_graph_freeze_format_value(value, buffer, buffer_size);
            if (buffer[0] != '\0') {
                return;
            }
            break;
        }
    }
    (void)snprintf(buffer, buffer_size, "%d", node);
}

static hala_status_t hala_graph_freeze_assign_attr_value(
    hala_graph_attr_table_t* table,
    int64_t row,
    int32_t field_index,
    const hala_graph_attr_value_t* value)
{
    hala_graph_attr_value_t* cell = NULL;
    if (!table || !value) {
        return HALA_ERR_NULL_PTR;
    }
    cell = hala_graph_freeze_attr_cell(table, row, field_index);
    if (!cell) {
        return HALA_ERR_INDEX;
    }
    if (table->fields[field_index].type != value->type &&
        table->fields[field_index].type != HALA_GRAPH_ATTR_EMPTY) {
        return HALA_ERR_DTYPE;
    }
    *cell = *value;
    return HALA_OK;
}

static int hala_graph_freeze_xml_name_boundary(char ch)
{
    return (ch == '\0' || ch == '>' || ch == '/' || isspace((unsigned char)ch)) ? 1 : 0;
}

static const char* hala_graph_freeze_find_xml_open_tag(
    const char* cursor,
    const char* tag)
{
    size_t tag_len = 0u;
    if (!cursor || !tag || tag[0] == '\0') {
        return NULL;
    }
    tag_len = strlen(tag);
    while ((cursor = strchr(cursor, '<')) != NULL) {
        const char* name = cursor + 1;
        if (*name == '/' || *name == '!' || *name == '?') {
            ++cursor;
            continue;
        }
        if (strncmp(name, tag, tag_len) == 0 &&
            hala_graph_freeze_xml_name_boundary(name[tag_len])) {
            return cursor;
        }
        ++cursor;
    }
    return NULL;
}

static const char* hala_graph_freeze_find_xml_tag_end(const char* tag_start)
{
    char quote = '\0';
    const char* cursor = tag_start;
    if (!tag_start) {
        return NULL;
    }
    while (*cursor) {
        if (quote != '\0') {
            if (*cursor == quote) {
                quote = '\0';
            }
        } else if (*cursor == '"' || *cursor == '\'') {
            quote = *cursor;
        } else if (*cursor == '>') {
            return cursor;
        }
        ++cursor;
    }
    return NULL;
}

static int hala_graph_freeze_xml_tag_self_closing(
    const char* tag_start,
    const char* tag_end)
{
    const char* cursor = tag_end;
    if (!tag_start || !tag_end || tag_end < tag_start) {
        return 0;
    }
    while (cursor > tag_start && isspace((unsigned char)cursor[-1])) {
        --cursor;
    }
    return (cursor > tag_start && cursor[-1] == '/') ? 1 : 0;
}

static const char* hala_graph_freeze_find_xml_close_tag(
    const char* cursor,
    const char* tag)
{
    char close_tag[64];
    size_t tag_len = 0u;
    if (!cursor || !tag || tag[0] == '\0') {
        return NULL;
    }
    tag_len = strlen(tag);
    if ((size_t)snprintf(close_tag, sizeof(close_tag), "</%s", tag) >= sizeof(close_tag)) {
        return NULL;
    }
    while ((cursor = strstr(cursor, close_tag)) != NULL) {
        const char* name = cursor + 2;
        if (strncmp(name, tag, tag_len) == 0 &&
            hala_graph_freeze_xml_name_boundary(name[tag_len])) {
            return cursor;
        }
        ++cursor;
    }
    return NULL;
}

static void hala_graph_freeze_import_node_map_release(
    hala_graph_import_node_map_t* map)
{
    int32_t i = 0;
    if (!map) {
        return;
    }
    for (i = 0; i < map->count; ++i) {
        free(map->items[i].external_id);
    }
    free(map->items);
    memset(map, 0, sizeof(*map));
}

static hala_status_t hala_graph_freeze_import_node_map_ensure(
    hala_graph_import_node_map_t* map,
    int32_t required_count)
{
    hala_graph_import_node_ref_t* grown = NULL;
    int32_t i = 0;
    if (!map) {
        return HALA_ERR_NULL_PTR;
    }
    if (required_count <= map->capacity) {
        return HALA_OK;
    }
    grown = (hala_graph_import_node_ref_t*)realloc(
        map->items,
        (size_t)required_count * sizeof(*grown));
    if (!grown) {
        return HALA_ERR_ALLOC;
    }
    for (i = map->capacity; i < required_count; ++i) {
        grown[i].external_id = NULL;
        grown[i].index = -1;
    }
    map->items = grown;
    map->capacity = required_count;
    return HALA_OK;
}

static int32_t hala_graph_freeze_import_node_map_find(
    const hala_graph_import_node_map_t* map,
    const char* external_id)
{
    int32_t i = 0;
    if (!map || !external_id) {
        return -1;
    }
    for (i = 0; i < map->count; ++i) {
        if (map->items[i].external_id &&
            strcmp(map->items[i].external_id, external_id) == 0) {
            return map->items[i].index;
        }
    }
    return -1;
}

static hala_status_t hala_graph_freeze_import_node_map_add(
    hala_graph_import_node_map_t* map,
    const char* external_id,
    int32_t* index_out)
{
    hala_status_t st = HALA_OK;
    char* copy = NULL;
    size_t len = 0u;
    int32_t index = 0;
    if (!map || !external_id) {
        return HALA_ERR_NULL_PTR;
    }
    index = hala_graph_freeze_import_node_map_find(map, external_id);
    if (index >= 0) {
        if (index_out) {
            *index_out = index;
        }
        return HALA_OK;
    }
    st = hala_graph_freeze_import_node_map_ensure(
        map,
        (map->count > 0) ? (map->count * 2) : 8);
    if (st != HALA_OK) {
        return st;
    }
    len = strlen(external_id);
    copy = (char*)malloc(len + 1u);
    if (!copy) {
        return HALA_ERR_ALLOC;
    }
    memcpy(copy, external_id, len + 1u);
    map->items[map->count].external_id = copy;
    map->items[map->count].index = map->count;
    if (index_out) {
        *index_out = map->count;
    }
    ++map->count;
    return HALA_OK;
}

static int32_t hala_graph_freeze_attr_table_field_index_by_name(
    const hala_graph_attr_table_t* table,
    const char* name)
{
    int32_t i = 0;
    if (!table || !name) {
        return -1;
    }
    for (i = 0; i < table->field_count; ++i) {
        if (hala_graph_freeze_text_ieq(table->fields[i].name, name)) {
            return i;
        }
    }
    return -1;
}

static int hala_graph_freeze_attr_value_to_double(
    const hala_graph_attr_value_t* value,
    double* out)
{
    if (!value || !out) {
        return 0;
    }
    switch (value->type) {
        case HALA_GRAPH_ATTR_FLOAT64:
            *out = value->data.f64;
            return 1;
        case HALA_GRAPH_ATTR_INT64:
            *out = (double)value->data.i64;
            return 1;
        case HALA_GRAPH_ATTR_BOOL:
            *out = value->data.b32 ? 1.0 : 0.0;
            return 1;
        case HALA_GRAPH_ATTR_TEXT_UTF8:
            return hala_graph_freeze_parse_double_text(value->data.text, out);
        default:
            return 0;
    }
}

static void hala_graph_freeze_import_sync_edge_weight(
    hala_graph_store_t* store,
    int64_t edge_index)
{
    const hala_graph_attr_value_t* value = NULL;
    double weight = 0.0;
    int32_t field_index = 0;
    if (!store || edge_index < 0 || edge_index >= store->edge_count) {
        return;
    }
    field_index = hala_graph_freeze_attr_table_field_index_by_name(
        &store->edge_attrs,
        "weight");
    if (field_index < 0) {
        return;
    }
    value = hala_graph_attr_table_get(&store->edge_attrs, edge_index, field_index);
    if (!value) {
        return;
    }
    if (hala_graph_freeze_attr_value_to_double(value, &weight)) {
        store->edges[edge_index].weight = weight;
    }
}

static hala_status_t hala_graph_freeze_read_text_buffer(
    const char* path,
    char** buffer_out)
{
    FILE* in = NULL;
    long file_size = 0;
    size_t read_count = 0u;
    char* buffer = NULL;
    if (!path || !buffer_out) {
        return HALA_ERR_NULL_PTR;
    }
    *buffer_out = NULL;
    in = hala_graph_freeze_open_file(path, "rb");
    if (!in) {
        return (hala_status_t)HALA_ERR_IO;
    }
    if (fseek(in, 0, SEEK_END) != 0) {
        fclose(in);
        return (hala_status_t)HALA_ERR_IO;
    }
    file_size = ftell(in);
    if (file_size < 0 || fseek(in, 0, SEEK_SET) != 0) {
        fclose(in);
        return (hala_status_t)HALA_ERR_IO;
    }
    buffer = (char*)malloc((size_t)file_size + 1u);
    if (!buffer) {
        fclose(in);
        return HALA_ERR_ALLOC;
    }
    read_count = fread(buffer, 1u, (size_t)file_size, in);
    if (ferror(in)) {
        free(buffer);
        fclose(in);
        return (hala_status_t)HALA_ERR_IO;
    }
    buffer[read_count] = '\0';
    fclose(in);
    *buffer_out = buffer;
    return HALA_OK;
}

static hala_status_t hala_graph_freeze_write_exact(
    FILE* out,
    const void* data,
    size_t size)
{
    if (!out || (!data && size > 0u)) {
        return HALA_ERR_NULL_PTR;
    }
    if (size == 0u) {
        return HALA_OK;
    }
    return (fwrite(data, 1u, size, out) == size) ? HALA_OK : (hala_status_t)HALA_ERR_IO;
}

static hala_status_t hala_graph_freeze_read_exact(
    FILE* in,
    void* data,
    size_t size)
{
    if (!in || (!data && size > 0u)) {
        return HALA_ERR_NULL_PTR;
    }
    if (size == 0u) {
        return HALA_OK;
    }
    return (fread(data, 1u, size, in) == size) ? HALA_OK : (hala_status_t)HALA_ERR_IO;
}

static hala_status_t hala_graph_freeze_write_u32(FILE* out, uint32_t value)
{
    return hala_graph_freeze_write_exact(out, &value, sizeof(value));
}

static hala_status_t hala_graph_freeze_write_i32(FILE* out, int32_t value)
{
    return hala_graph_freeze_write_exact(out, &value, sizeof(value));
}

static hala_status_t hala_graph_freeze_write_i64(FILE* out, int64_t value)
{
    return hala_graph_freeze_write_exact(out, &value, sizeof(value));
}

static hala_status_t hala_graph_freeze_write_f64(FILE* out, double value)
{
    return hala_graph_freeze_write_exact(out, &value, sizeof(value));
}

static hala_status_t hala_graph_freeze_read_u32(FILE* in, uint32_t* value)
{
    return hala_graph_freeze_read_exact(in, value, sizeof(*value));
}

static hala_status_t hala_graph_freeze_read_i32(FILE* in, int32_t* value)
{
    return hala_graph_freeze_read_exact(in, value, sizeof(*value));
}

static hala_status_t hala_graph_freeze_read_i64(FILE* in, int64_t* value)
{
    return hala_graph_freeze_read_exact(in, value, sizeof(*value));
}

static hala_status_t hala_graph_freeze_read_f64(FILE* in, double* value)
{
    return hala_graph_freeze_read_exact(in, value, sizeof(*value));
}

static int hala_graph_freeze_binary_attr_type_valid(hala_graph_attr_type_t type)
{
    switch (type) {
        case HALA_GRAPH_ATTR_EMPTY:
        case HALA_GRAPH_ATTR_FLOAT64:
        case HALA_GRAPH_ATTR_INT64:
        case HALA_GRAPH_ATTR_TEXT_UTF8:
        case HALA_GRAPH_ATTR_BOOL:
            return 1;
        default:
            return 0;
    }
}

static hala_status_t hala_graph_freeze_write_metadata(
    FILE* out,
    const hala_graph_metadata_t* meta)
{
    hala_status_t st = HALA_OK;
    if (!out || !meta) {
        return HALA_ERR_NULL_PTR;
    }
    st = hala_graph_freeze_write_u32(out, meta->schema_version);
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_write_u32(out, meta->revision);
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_write_u32(out, meta->lineage_revision);
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_write_u32(out, (uint32_t)meta->object_kind);
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_write_u32(out, (uint32_t)meta->source_format);
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_write_i32(out, meta->directed);
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_write_i32(out, meta->dynamic_graph);
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_write_i32(out, meta->multi_attribute);
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_write_exact(out, meta->object_id, sizeof(meta->object_id));
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_write_exact(out, meta->project_id, sizeof(meta->project_id));
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_write_exact(out, meta->workspace_id, sizeof(meta->workspace_id));
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_write_exact(out, meta->object_name, sizeof(meta->object_name));
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_write_exact(out, meta->stage, sizeof(meta->stage));
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_write_exact(out, meta->scenario, sizeof(meta->scenario));
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_write_exact(out, meta->created_at, sizeof(meta->created_at));
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_write_exact(out, meta->updated_at, sizeof(meta->updated_at));
    if (st != HALA_OK) return st;
    return hala_graph_freeze_write_exact(out, meta->producer, sizeof(meta->producer));
}

static hala_status_t hala_graph_freeze_read_metadata(
    FILE* in,
    hala_graph_metadata_t* meta)
{
    hala_status_t st = HALA_OK;
    uint32_t object_kind = 0u;
    uint32_t source_format = 0u;
    if (!in || !meta) {
        return HALA_ERR_NULL_PTR;
    }
    memset(meta, 0, sizeof(*meta));
    st = hala_graph_freeze_read_u32(in, &meta->schema_version);
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_read_u32(in, &meta->revision);
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_read_u32(in, &meta->lineage_revision);
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_read_u32(in, &object_kind);
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_read_u32(in, &source_format);
    if (st != HALA_OK) return st;
    meta->object_kind = (hala_graph_object_kind_t)object_kind;
    meta->source_format = (hala_graph_format_t)source_format;
    st = hala_graph_freeze_read_i32(in, &meta->directed);
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_read_i32(in, &meta->dynamic_graph);
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_read_i32(in, &meta->multi_attribute);
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_read_exact(in, meta->object_id, sizeof(meta->object_id));
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_read_exact(in, meta->project_id, sizeof(meta->project_id));
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_read_exact(in, meta->workspace_id, sizeof(meta->workspace_id));
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_read_exact(in, meta->object_name, sizeof(meta->object_name));
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_read_exact(in, meta->stage, sizeof(meta->stage));
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_read_exact(in, meta->scenario, sizeof(meta->scenario));
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_read_exact(in, meta->created_at, sizeof(meta->created_at));
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_read_exact(in, meta->updated_at, sizeof(meta->updated_at));
    if (st != HALA_OK) return st;
    return hala_graph_freeze_read_exact(in, meta->producer, sizeof(meta->producer));
}

static hala_status_t hala_graph_freeze_write_trace(
    FILE* out,
    const hala_graph_version_trace_t* trace)
{
    int32_t count = 0;
    int32_t i = 0;
    hala_status_t st = HALA_OK;
    if (!out) {
        return HALA_ERR_NULL_PTR;
    }
    if (trace) {
        count = trace->step_count;
    }
    if (count < 0 || count > HALA_GRAPH_TRACE_MAX) {
        return (hala_status_t)HALA_ERR_STATE;
    }
    st = hala_graph_freeze_write_i32(out, count);
    if (st != HALA_OK) {
        return st;
    }
    for (i = 0; i < count; ++i) {
        st = hala_graph_freeze_write_u32(out, trace->steps[i].step_index);
        if (st != HALA_OK) return st;
        st = hala_graph_freeze_write_exact(out, trace->steps[i].stage,
            sizeof(trace->steps[i].stage));
        if (st != HALA_OK) return st;
        st = hala_graph_freeze_write_exact(out, trace->steps[i].input_object_id,
            sizeof(trace->steps[i].input_object_id));
        if (st != HALA_OK) return st;
        st = hala_graph_freeze_write_exact(out, trace->steps[i].output_object_id,
            sizeof(trace->steps[i].output_object_id));
        if (st != HALA_OK) return st;
        st = hala_graph_freeze_write_exact(out, trace->steps[i].note,
            sizeof(trace->steps[i].note));
        if (st != HALA_OK) return st;
    }
    return HALA_OK;
}

static hala_status_t hala_graph_freeze_read_trace(
    FILE* in,
    hala_graph_version_trace_t* trace)
{
    int32_t count = 0;
    int32_t i = 0;
    hala_status_t st = HALA_OK;
    if (!in || !trace) {
        return HALA_ERR_NULL_PTR;
    }
    memset(trace, 0, sizeof(*trace));
    st = hala_graph_freeze_read_i32(in, &count);
    if (st != HALA_OK) {
        return st;
    }
    if (count < 0 || count > HALA_GRAPH_TRACE_MAX) {
        return (hala_status_t)HALA_ERR_FORMAT;
    }
    trace->step_count = count;
    for (i = 0; i < count; ++i) {
        st = hala_graph_freeze_read_u32(in, &trace->steps[i].step_index);
        if (st != HALA_OK) return st;
        st = hala_graph_freeze_read_exact(in, trace->steps[i].stage,
            sizeof(trace->steps[i].stage));
        if (st != HALA_OK) return st;
        st = hala_graph_freeze_read_exact(in, trace->steps[i].input_object_id,
            sizeof(trace->steps[i].input_object_id));
        if (st != HALA_OK) return st;
        st = hala_graph_freeze_read_exact(in, trace->steps[i].output_object_id,
            sizeof(trace->steps[i].output_object_id));
        if (st != HALA_OK) return st;
        st = hala_graph_freeze_read_exact(in, trace->steps[i].note,
            sizeof(trace->steps[i].note));
        if (st != HALA_OK) return st;
    }
    return HALA_OK;
}

static hala_status_t hala_graph_freeze_write_diagnostics(
    FILE* out,
    const hala_graph_diagnostic_t* diagnostics,
    int32_t diagnostic_count)
{
    int32_t i = 0;
    hala_status_t st = HALA_OK;
    if (!out) {
        return HALA_ERR_NULL_PTR;
    }
    if (diagnostic_count < 0) {
        return HALA_ERR_INVALID_ARG;
    }
    st = hala_graph_freeze_write_i32(out, diagnostic_count);
    if (st != HALA_OK) {
        return st;
    }
    for (i = 0; i < diagnostic_count; ++i) {
        st = hala_graph_freeze_write_i32(out, diagnostics[i].status);
        if (st != HALA_OK) return st;
        st = hala_graph_freeze_write_exact(out, diagnostics[i].phase,
            sizeof(diagnostics[i].phase));
        if (st != HALA_OK) return st;
        st = hala_graph_freeze_write_exact(out, diagnostics[i].tag,
            sizeof(diagnostics[i].tag));
        if (st != HALA_OK) return st;
        st = hala_graph_freeze_write_exact(out, diagnostics[i].message,
            sizeof(diagnostics[i].message));
        if (st != HALA_OK) return st;
        st = hala_graph_freeze_write_i64(out, diagnostics[i].timestamp_us);
        if (st != HALA_OK) return st;
        st = hala_graph_freeze_write_i32(out, diagnostics[i].node);
        if (st != HALA_OK) return st;
        st = hala_graph_freeze_write_i32(out, diagnostics[i].edge);
        if (st != HALA_OK) return st;
    }
    return HALA_OK;
}

static hala_status_t hala_graph_freeze_read_diagnostics(
    FILE* in,
    hala_graph_diagnostic_t** diagnostics_out,
    int32_t* diagnostic_count_out,
    int32_t* diagnostic_capacity_out)
{
    hala_graph_diagnostic_t* diagnostics = NULL;
    int32_t count = 0;
    int32_t i = 0;
    hala_status_t st = HALA_OK;
    if (!in || !diagnostics_out || !diagnostic_count_out || !diagnostic_capacity_out) {
        return HALA_ERR_NULL_PTR;
    }
    *diagnostics_out = NULL;
    *diagnostic_count_out = 0;
    *diagnostic_capacity_out = 0;
    st = hala_graph_freeze_read_i32(in, &count);
    if (st != HALA_OK) {
        return st;
    }
    if (count < 0) {
        return (hala_status_t)HALA_ERR_FORMAT;
    }
    if (count > 0) {
        diagnostics = (hala_graph_diagnostic_t*)calloc((size_t)count, sizeof(*diagnostics));
        if (!diagnostics) {
            return HALA_ERR_ALLOC;
        }
    }
    for (i = 0; i < count; ++i) {
        st = hala_graph_freeze_read_i32(in, &diagnostics[i].status);
        if (st != HALA_OK) break;
        st = hala_graph_freeze_read_exact(in, diagnostics[i].phase,
            sizeof(diagnostics[i].phase));
        if (st != HALA_OK) break;
        st = hala_graph_freeze_read_exact(in, diagnostics[i].tag,
            sizeof(diagnostics[i].tag));
        if (st != HALA_OK) break;
        st = hala_graph_freeze_read_exact(in, diagnostics[i].message,
            sizeof(diagnostics[i].message));
        if (st != HALA_OK) break;
        st = hala_graph_freeze_read_i64(in, &diagnostics[i].timestamp_us);
        if (st != HALA_OK) break;
        st = hala_graph_freeze_read_i32(in, &diagnostics[i].node);
        if (st != HALA_OK) break;
        st = hala_graph_freeze_read_i32(in, &diagnostics[i].edge);
        if (st != HALA_OK) break;
    }
    if (st != HALA_OK) {
        free(diagnostics);
        return st;
    }
    *diagnostics_out = diagnostics;
    *diagnostic_count_out = count;
    *diagnostic_capacity_out = count;
    return HALA_OK;
}

static hala_status_t hala_graph_freeze_write_attr_field(
    FILE* out,
    const hala_graph_attr_field_t* field)
{
    hala_status_t st = HALA_OK;
    if (!out || !field) {
        return HALA_ERR_NULL_PTR;
    }
    st = hala_graph_freeze_write_u32(out, (uint32_t)field->type);
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_write_exact(out, field->name, sizeof(field->name));
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_write_exact(out, field->unit, sizeof(field->unit));
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_write_exact(out, field->encoding, sizeof(field->encoding));
    if (st != HALA_OK) return st;
    return hala_graph_freeze_write_exact(out, field->precision, sizeof(field->precision));
}

static hala_status_t hala_graph_freeze_read_attr_field(
    FILE* in,
    hala_graph_attr_field_t* field)
{
    hala_status_t st = HALA_OK;
    uint32_t type = 0u;
    if (!in || !field) {
        return HALA_ERR_NULL_PTR;
    }
    memset(field, 0, sizeof(*field));
    st = hala_graph_freeze_read_u32(in, &type);
    if (st != HALA_OK) return st;
    field->type = (hala_graph_attr_type_t)type;
    if (!hala_graph_freeze_binary_attr_type_valid(field->type)) {
        return (hala_status_t)HALA_ERR_FORMAT;
    }
    st = hala_graph_freeze_read_exact(in, field->name, sizeof(field->name));
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_read_exact(in, field->unit, sizeof(field->unit));
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_read_exact(in, field->encoding, sizeof(field->encoding));
    if (st != HALA_OK) return st;
    return hala_graph_freeze_read_exact(in, field->precision, sizeof(field->precision));
}

static hala_status_t hala_graph_freeze_write_attr_value(
    FILE* out,
    const hala_graph_attr_value_t* value)
{
    hala_status_t st = HALA_OK;
    if (!out || !value) {
        return HALA_ERR_NULL_PTR;
    }
    st = hala_graph_freeze_write_u32(out, (uint32_t)value->type);
    if (st != HALA_OK) {
        return st;
    }
    switch (value->type) {
        case HALA_GRAPH_ATTR_EMPTY:
            return HALA_OK;
        case HALA_GRAPH_ATTR_FLOAT64:
            return hala_graph_freeze_write_f64(out, value->data.f64);
        case HALA_GRAPH_ATTR_INT64:
            return hala_graph_freeze_write_i64(out, value->data.i64);
        case HALA_GRAPH_ATTR_BOOL:
            return hala_graph_freeze_write_i32(out, value->data.b32);
        case HALA_GRAPH_ATTR_TEXT_UTF8:
            return hala_graph_freeze_write_exact(out, value->data.text,
                sizeof(value->data.text));
        default:
            return (hala_status_t)HALA_ERR_FORMAT;
    }
}

static hala_status_t hala_graph_freeze_read_attr_value(
    FILE* in,
    hala_graph_attr_value_t* value)
{
    hala_status_t st = HALA_OK;
    uint32_t type = 0u;
    if (!in || !value) {
        return HALA_ERR_NULL_PTR;
    }
    hala_graph_freeze_zero_attr_value(value, HALA_GRAPH_ATTR_EMPTY);
    st = hala_graph_freeze_read_u32(in, &type);
    if (st != HALA_OK) {
        return st;
    }
    value->type = (hala_graph_attr_type_t)type;
    if (!hala_graph_freeze_binary_attr_type_valid(value->type)) {
        return (hala_status_t)HALA_ERR_FORMAT;
    }
    switch (value->type) {
        case HALA_GRAPH_ATTR_EMPTY:
            return HALA_OK;
        case HALA_GRAPH_ATTR_FLOAT64:
            return hala_graph_freeze_read_f64(in, &value->data.f64);
        case HALA_GRAPH_ATTR_INT64:
            return hala_graph_freeze_read_i64(in, &value->data.i64);
        case HALA_GRAPH_ATTR_BOOL:
            return hala_graph_freeze_read_i32(in, &value->data.b32);
        case HALA_GRAPH_ATTR_TEXT_UTF8:
            return hala_graph_freeze_read_exact(in, value->data.text,
                sizeof(value->data.text));
        default:
            return (hala_status_t)HALA_ERR_FORMAT;
    }
}

static hala_status_t hala_graph_freeze_write_attr_table(
    FILE* out,
    const hala_graph_attr_table_t* table,
    int64_t expected_row_count)
{
    int32_t field = 0;
    int64_t row = 0;
    hala_status_t st = HALA_OK;
    if (!out || !table) {
        return HALA_ERR_NULL_PTR;
    }
    if (expected_row_count < 0 || table->row_count < expected_row_count ||
        table->field_count < 0) {
        return (hala_status_t)HALA_ERR_STATE;
    }
    st = hala_graph_freeze_write_i64(out, expected_row_count);
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_write_i32(out, table->field_count);
    if (st != HALA_OK) return st;
    for (field = 0; field < table->field_count; ++field) {
        st = hala_graph_freeze_write_attr_field(out, &table->fields[field]);
        if (st != HALA_OK) return st;
    }
    for (row = 0; row < expected_row_count; ++row) {
        for (field = 0; field < table->field_count; ++field) {
            const hala_graph_attr_value_t* value =
                hala_graph_attr_table_get(table, row, field);
            if (!value) {
                return (hala_status_t)HALA_ERR_STATE;
            }
            st = hala_graph_freeze_write_attr_value(out, value);
            if (st != HALA_OK) return st;
        }
    }
    return HALA_OK;
}

static hala_status_t hala_graph_freeze_read_attr_table(
    FILE* in,
    hala_graph_attr_table_t* table,
    int64_t expected_row_count)
{
    int64_t row_count = 0;
    int32_t field_count = 0;
    int32_t field = 0;
    int64_t row = 0;
    hala_graph_attr_field_t field_def;
    hala_graph_attr_value_t value;
    hala_status_t st = HALA_OK;
    if (!in || !table) {
        return HALA_ERR_NULL_PTR;
    }
    memset(&field_def, 0, sizeof(field_def));
    memset(&value, 0, sizeof(value));
    st = hala_graph_freeze_read_i64(in, &row_count);
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_read_i32(in, &field_count);
    if (st != HALA_OK) return st;
    if (row_count != expected_row_count || field_count < 0) {
        return (hala_status_t)HALA_ERR_FORMAT;
    }
    hala_graph_attr_table_release(table);
    st = hala_graph_attr_table_init(table, row_count, field_count);
    if (st != HALA_OK) {
        return st;
    }
    for (field = 0; field < field_count; ++field) {
        st = hala_graph_freeze_read_attr_field(in, &field_def);
        if (st != HALA_OK) return st;
        st = hala_graph_attr_table_define_field(
            table,
            field,
            field_def.name,
            field_def.type,
            field_def.unit,
            field_def.encoding,
            field_def.precision);
        if (st != HALA_OK) return st;
    }
    for (row = 0; row < row_count; ++row) {
        for (field = 0; field < field_count; ++field) {
            hala_graph_attr_value_t* cell = hala_graph_freeze_attr_cell(table, row, field);
            st = hala_graph_freeze_read_attr_value(in, &value);
            if (st != HALA_OK) return st;
            if (!cell) {
                return (hala_status_t)HALA_ERR_STATE;
            }
            if (value.type != HALA_GRAPH_ATTR_EMPTY &&
                value.type != table->fields[field].type) {
                return (hala_status_t)HALA_ERR_FORMAT;
            }
            *cell = value;
        }
    }
    return HALA_OK;
}

static hala_status_t hala_graph_freeze_write_sparse_payload(
    FILE* out,
    const hala_graph_store_t* store,
    hala_graph_format_t format)
{
    int64_t slot_count = 0;
    const int64_t* indptr = NULL;
    const int64_t* indices = NULL;
    const double* weights = NULL;
    hala_status_t st = HALA_OK;
    size_t indptr_bytes = 0u;
    size_t slot_i64_bytes = 0u;
    size_t slot_f64_bytes = 0u;
    if (!out || !store) {
        return HALA_ERR_NULL_PTR;
    }
    if (format == HALA_GRAPH_FORMAT_CSR_BINARY) {
        slot_count = store->csr.nnz;
        indptr = store->csr_indptr;
        indices = store->csr_indices;
        weights = store->csr_weights;
    } else if (format == HALA_GRAPH_FORMAT_CSC_BINARY) {
        slot_count = store->csc.nnz;
        indptr = store->csc_indptr;
        indices = store->csc_indices;
        weights = store->csc_weights;
    } else {
        return HALA_ERR_INVALID_ARG;
    }
    if (store->node_count < 0 || slot_count < 0) {
        return (hala_status_t)HALA_ERR_STATE;
    }
    if ((!indptr && store->node_count >= 0) ||
        (!indices && slot_count > 0) ||
        (!weights && slot_count > 0)) {
        return (hala_status_t)HALA_ERR_STATE;
    }
    indptr_bytes = ((size_t)store->node_count + 1u) * sizeof(int64_t);
    slot_i64_bytes = (size_t)slot_count * sizeof(int64_t);
    slot_f64_bytes = (size_t)slot_count * sizeof(double);
    st = hala_graph_freeze_write_i64(out, slot_count);
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_write_exact(out, indptr, indptr_bytes);
    if (st != HALA_OK) return st;
    st = hala_graph_freeze_write_exact(out, indices, slot_i64_bytes);
    if (st != HALA_OK) return st;
    return hala_graph_freeze_write_exact(out, weights, slot_f64_bytes);
}

static hala_status_t hala_graph_freeze_read_sparse_payload(
    FILE* in,
    int32_t node_count,
    int64_t* slot_count_out,
    int64_t** indptr_out,
    int64_t** indices_out,
    double** weights_out)
{
    int64_t slot_count = 0;
    int64_t* indptr = NULL;
    int64_t* indices = NULL;
    double* weights = NULL;
    hala_status_t st = HALA_OK;
    size_t indptr_bytes = 0u;
    size_t slot_i64_bytes = 0u;
    size_t slot_f64_bytes = 0u;
    if (!in || !slot_count_out || !indptr_out || !indices_out || !weights_out) {
        return HALA_ERR_NULL_PTR;
    }
    *slot_count_out = 0;
    *indptr_out = NULL;
    *indices_out = NULL;
    *weights_out = NULL;
    st = hala_graph_freeze_read_i64(in, &slot_count);
    if (st != HALA_OK) {
        return st;
    }
    if (node_count < 0 || slot_count < 0) {
        return (hala_status_t)HALA_ERR_FORMAT;
    }
    indptr_bytes = ((size_t)node_count + 1u) * sizeof(int64_t);
    slot_i64_bytes = (size_t)slot_count * sizeof(int64_t);
    slot_f64_bytes = (size_t)slot_count * sizeof(double);
    indptr = (int64_t*)malloc(indptr_bytes);
    if (!indptr) {
        return HALA_ERR_ALLOC;
    }
    if (slot_count > 0) {
        indices = (int64_t*)malloc(slot_i64_bytes);
        weights = (double*)malloc(slot_f64_bytes);
        if (!indices || !weights) {
            free(indptr);
            free(indices);
            free(weights);
            return HALA_ERR_ALLOC;
        }
    }
    st = hala_graph_freeze_read_exact(in, indptr, indptr_bytes);
    if (st != HALA_OK) goto cleanup;
    st = hala_graph_freeze_read_exact(in, indices, slot_i64_bytes);
    if (st != HALA_OK) goto cleanup;
    st = hala_graph_freeze_read_exact(in, weights, slot_f64_bytes);
    if (st != HALA_OK) goto cleanup;
    *slot_count_out = slot_count;
    *indptr_out = indptr;
    *indices_out = indices;
    *weights_out = weights;
    return HALA_OK;

cleanup:
    free(indptr);
    free(indices);
    free(weights);
    return st;
}

static hala_status_t hala_graph_freeze_validate_sparse_payload(
    const hala_graph_store_t* store,
    hala_graph_format_t format,
    int64_t slot_count,
    const int64_t* indptr,
    const int64_t* indices,
    const double* weights)
{
    const int64_t* expected_indptr = NULL;
    const int64_t* expected_indices = NULL;
    const double* expected_weights = NULL;
    int64_t expected_slot_count = 0;
    int64_t i = 0;
    size_t indptr_bytes = 0u;
    size_t slot_i64_bytes = 0u;
    if (!store || !indptr || (slot_count > 0 && (!indices || !weights))) {
        return HALA_ERR_NULL_PTR;
    }
    if (format == HALA_GRAPH_FORMAT_CSR_BINARY) {
        expected_slot_count = store->csr.nnz;
        expected_indptr = store->csr_indptr;
        expected_indices = store->csr_indices;
        expected_weights = store->csr_weights;
    } else if (format == HALA_GRAPH_FORMAT_CSC_BINARY) {
        expected_slot_count = store->csc.nnz;
        expected_indptr = store->csc_indptr;
        expected_indices = store->csc_indices;
        expected_weights = store->csc_weights;
    } else {
        return HALA_ERR_INVALID_ARG;
    }
    if (slot_count != expected_slot_count ||
        !expected_indptr ||
        (slot_count > 0 && (!expected_indices || !expected_weights))) {
        return (hala_status_t)HALA_ERR_FORMAT;
    }
    indptr_bytes = ((size_t)store->node_count + 1u) * sizeof(int64_t);
    slot_i64_bytes = (size_t)slot_count * sizeof(int64_t);
    if (memcmp(indptr, expected_indptr, indptr_bytes) != 0) {
        return (hala_status_t)HALA_ERR_FORMAT;
    }
    if (slot_count > 0 && memcmp(indices, expected_indices, slot_i64_bytes) != 0) {
        return (hala_status_t)HALA_ERR_FORMAT;
    }
    for (i = 0; i < slot_count; ++i) {
        if (fabs(weights[i] - expected_weights[i]) > HALA_GRAPH_TOL) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
    }
    return HALA_OK;
}

static hala_status_t hala_graph_freeze_tag_imported_store(
    hala_graph_store_t* store,
    hala_graph_format_t source_format,
    const char* producer,
    const char* trace_stage,
    const char* note)
{
    hala_status_t st = HALA_OK;
    if (!store || !producer || !trace_stage || !note) {
        return HALA_ERR_NULL_PTR;
    }
    store->meta.source_format = source_format;
    store->meta.multi_attribute =
        (store->node_attrs.field_count > 0 || store->edge_attrs.field_count > 0) ? 1 : 0;
    hala_graph_freeze_copy_text(store->meta.stage, sizeof(store->meta.stage), "imported");
    hala_graph_freeze_copy_text(store->meta.producer, sizeof(store->meta.producer), producer);
    if (store->meta.object_name[0] == '\0') {
        hala_graph_freeze_copy_text(
            store->meta.object_name,
            sizeof(store->meta.object_name),
            store->meta.object_id);
    }
    if (store->meta.scenario[0] == '\0') {
        hala_graph_freeze_copy_text(
            store->meta.scenario,
            sizeof(store->meta.scenario),
            "graph_import");
    }
    hala_graph_freeze_copy_text(
        store->meta.updated_at,
        sizeof(store->meta.updated_at),
        "imported");
    if (store->trace.step_count < HALA_GRAPH_TRACE_MAX) {
        st = hala_graph_version_trace_append(
            &store->trace,
            trace_stage,
            store->meta.object_id,
            store->meta.object_id,
            note);
        if (st != HALA_OK) {
            return st;
        }
    }
    return hala_graph_freeze_push_diagnostic(
        &store->diagnostics,
        &store->diagnostic_count,
        &store->diagnostic_capacity,
        HALA_OK,
        "import",
        trace_stage,
        note,
        0,
        -1,
        -1);
}

static hala_status_t hala_graph_freeze_import_finish_store(
    hala_graph_store_t* store,
    hala_graph_format_t source_format,
    const char* producer,
    const char* trace_stage,
    const char* note)
{
    hala_status_t st = HALA_OK;
    if (!store || !producer || !trace_stage || !note) {
        return HALA_ERR_NULL_PTR;
    }
    st = hala_graph_store_finalize(store);
    if (st != HALA_OK) {
        return st;
    }
    return hala_graph_freeze_tag_imported_store(
        store,
        source_format,
        producer,
        trace_stage,
        note);
}

static hala_status_t hala_graph_freeze_import_graphml_plan(
    const char* xml,
    const char* path,
    hala_graph_import_plan_t* plan,
    hala_graph_import_node_map_t* node_map)
{
    const char* cursor = NULL;
    const char* tag_end = NULL;
    char id[HALA_GRAPH_TEXT_MAX];
    char kind[HALA_GRAPH_TEXT_MAX];
    char name[HALA_GRAPH_TEXT_MAX];
    char type_name[HALA_GRAPH_TEXT_MAX];
    hala_status_t st = HALA_OK;
    if (!xml || !path || !plan || !node_map) {
        return HALA_ERR_NULL_PTR;
    }
    memset(plan, 0, sizeof(*plan));
    memset(node_map, 0, sizeof(*node_map));
    hala_graph_freeze_copy_path_stem(plan->object_id, sizeof(plan->object_id), path);
    if (plan->object_id[0] == '\0') {
        hala_graph_freeze_copy_text(plan->object_id, sizeof(plan->object_id), "graphml_import");
    }
    cursor = hala_graph_freeze_find_xml_open_tag(xml, "graph");
    if (cursor) {
        if (hala_graph_freeze_xml_attr_value(cursor, "id", id, sizeof(id)) && id[0] != '\0') {
            hala_graph_freeze_copy_text(plan->object_id, sizeof(plan->object_id), id);
        }
        if (hala_graph_freeze_xml_attr_value(cursor, "edgedefault", kind, sizeof(kind)) &&
            hala_graph_freeze_text_ieq(kind, "directed")) {
            plan->directed = 1;
        }
    }
    cursor = xml;
    while ((cursor = hala_graph_freeze_find_xml_open_tag(cursor, "key")) != NULL) {
        tag_end = hala_graph_freeze_find_xml_tag_end(cursor);
        if (!tag_end) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        id[0] = '\0';
        kind[0] = '\0';
        name[0] = '\0';
        type_name[0] = '\0';
        (void)hala_graph_freeze_xml_attr_value(cursor, "id", id, sizeof(id));
        (void)hala_graph_freeze_xml_attr_value(cursor, "for", kind, sizeof(kind));
        (void)hala_graph_freeze_xml_attr_value(cursor, "attr.name", name, sizeof(name));
        (void)hala_graph_freeze_xml_attr_value(cursor, "attr.type", type_name, sizeof(type_name));
        if (hala_graph_freeze_text_ieq(kind, "node")) {
            st = hala_graph_freeze_import_plan_set_field(
                &plan->node_fields,
                &plan->node_field_count,
                id,
                'n',
                name,
                type_name);
        } else if (hala_graph_freeze_text_ieq(kind, "edge") &&
                   strcmp(id, "e_weight") != 0) {
            st = hala_graph_freeze_import_plan_set_field(
                &plan->edge_fields,
                &plan->edge_field_count,
                id,
                'e',
                name,
                type_name);
        }
        if (st != HALA_OK && st != (hala_status_t)HALA_ERR_FORMAT) {
            return st;
        }
        cursor = tag_end + 1;
    }
    cursor = xml;
    while ((cursor = hala_graph_freeze_find_xml_open_tag(cursor, "node")) != NULL) {
        tag_end = hala_graph_freeze_find_xml_tag_end(cursor);
        if (!tag_end) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        if (!hala_graph_freeze_xml_attr_value(cursor, "id", id, sizeof(id))) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        st = hala_graph_freeze_import_node_map_add(node_map, id, NULL);
        if (st != HALA_OK) {
            return st;
        }
        cursor = tag_end + 1;
    }
    cursor = xml;
    while ((cursor = hala_graph_freeze_find_xml_open_tag(cursor, "edge")) != NULL) {
        tag_end = hala_graph_freeze_find_xml_tag_end(cursor);
        if (!tag_end) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        if (!hala_graph_freeze_xml_attr_value(cursor, "source", id, sizeof(id))) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        st = hala_graph_freeze_import_node_map_add(node_map, id, NULL);
        if (st != HALA_OK) {
            return st;
        }
        if (!hala_graph_freeze_xml_attr_value(cursor, "target", id, sizeof(id))) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        st = hala_graph_freeze_import_node_map_add(node_map, id, NULL);
        if (st != HALA_OK) {
            return st;
        }
        ++plan->edge_count;
        cursor = tag_end + 1;
    }
    plan->node_count = node_map->count;
    return HALA_OK;
}

static hala_status_t hala_graph_freeze_import_graphml_fill(
    hala_graph_store_t* store,
    const char* xml,
    const hala_graph_import_node_map_t* node_map)
{
    const char* cursor = NULL;
    const char* tag_end = NULL;
    const char* close_tag = NULL;
    char id[HALA_GRAPH_TEXT_MAX];
    char key[HALA_GRAPH_TEXT_MAX];
    char text[HALA_GRAPH_TEXT_MAX];
    hala_status_t st = HALA_OK;
    if (!store || !xml || !node_map) {
        return HALA_ERR_NULL_PTR;
    }
    cursor = xml;
    while ((cursor = hala_graph_freeze_find_xml_open_tag(cursor, "node")) != NULL) {
        const char* inner = NULL;
        int32_t node_index = 0;
        int self_closing = 0;
        tag_end = hala_graph_freeze_find_xml_tag_end(cursor);
        if (!tag_end) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        self_closing = hala_graph_freeze_xml_tag_self_closing(cursor, tag_end);
        close_tag = self_closing ? tag_end :
            hala_graph_freeze_find_xml_close_tag(tag_end + 1, "node");
        if (!close_tag) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        if (!hala_graph_freeze_xml_attr_value(cursor, "id", id, sizeof(id))) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        node_index = hala_graph_freeze_import_node_map_find(node_map, id);
        if (node_index < 0) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        inner = tag_end + 1;
        while (!self_closing && inner < close_tag) {
            const char* data_tag = hala_graph_freeze_find_xml_open_tag(inner, "data");
            const char* data_end = NULL;
            const char* data_close = NULL;
            int32_t field_index = 0;
            if (!data_tag || data_tag >= close_tag) {
                break;
            }
            data_end = hala_graph_freeze_find_xml_tag_end(data_tag);
            if (!data_end || data_end > close_tag) {
                return (hala_status_t)HALA_ERR_FORMAT;
            }
            data_close = hala_graph_freeze_find_xml_close_tag(data_end + 1, "data");
            if (!data_close || data_close > close_tag) {
                return (hala_status_t)HALA_ERR_FORMAT;
            }
            key[0] = '\0';
            text[0] = '\0';
            (void)hala_graph_freeze_xml_attr_value(data_tag, "key", key, sizeof(key));
            (void)hala_graph_freeze_xml_text_value(data_tag, text, sizeof(text));
            if (hala_graph_freeze_parse_field_index(key, 'n', &field_index) &&
                field_index >= 0 &&
                field_index < store->node_attrs.field_count) {
                st = hala_graph_freeze_attr_table_set_parsed(
                    &store->node_attrs,
                    node_index,
                    field_index,
                    text);
                if (st != HALA_OK) {
                    return st;
                }
            }
            inner = data_close + (sizeof("</data>") - 1u);
        }
        cursor = self_closing ? (tag_end + 1) : (close_tag + (sizeof("</node>") - 1u));
    }
    cursor = xml;
    while ((cursor = hala_graph_freeze_find_xml_open_tag(cursor, "edge")) != NULL) {
        const char* inner = NULL;
        int32_t src = 0;
        int32_t dst = 0;
        int self_closing = 0;
        int saw_weight = 0;
        int64_t edge_index = -1;
        tag_end = hala_graph_freeze_find_xml_tag_end(cursor);
        if (!tag_end) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        self_closing = hala_graph_freeze_xml_tag_self_closing(cursor, tag_end);
        close_tag = self_closing ? tag_end :
            hala_graph_freeze_find_xml_close_tag(tag_end + 1, "edge");
        if (!close_tag) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        if (!hala_graph_freeze_xml_attr_value(cursor, "source", id, sizeof(id))) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        src = hala_graph_freeze_import_node_map_find(node_map, id);
        if (src < 0) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        if (!hala_graph_freeze_xml_attr_value(cursor, "target", id, sizeof(id))) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        dst = hala_graph_freeze_import_node_map_find(node_map, id);
        if (dst < 0) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        st = hala_graph_store_add_edge(store, src, dst, 1.0, 0, 0, &edge_index);
        if (st != HALA_OK) {
            return st;
        }
        inner = tag_end + 1;
        while (!self_closing && inner < close_tag) {
            const char* data_tag = hala_graph_freeze_find_xml_open_tag(inner, "data");
            const char* data_end = NULL;
            const char* data_close = NULL;
            int32_t field_index = 0;
            if (!data_tag || data_tag >= close_tag) {
                break;
            }
            data_end = hala_graph_freeze_find_xml_tag_end(data_tag);
            if (!data_end || data_end > close_tag) {
                return (hala_status_t)HALA_ERR_FORMAT;
            }
            data_close = hala_graph_freeze_find_xml_close_tag(data_end + 1, "data");
            if (!data_close || data_close > close_tag) {
                return (hala_status_t)HALA_ERR_FORMAT;
            }
            key[0] = '\0';
            text[0] = '\0';
            (void)hala_graph_freeze_xml_attr_value(data_tag, "key", key, sizeof(key));
            (void)hala_graph_freeze_xml_text_value(data_tag, text, sizeof(text));
            if (strcmp(key, "e_weight") == 0) {
                double weight = 0.0;
                if (text[0] != '\0') {
                    if (!hala_graph_freeze_parse_double_text(text, &weight)) {
                        return (hala_status_t)HALA_ERR_FORMAT;
                    }
                    store->edges[edge_index].weight = weight;
                    saw_weight = 1;
                }
            } else if (hala_graph_freeze_parse_field_index(key, 'e', &field_index) &&
                       field_index >= 0 &&
                       field_index < store->edge_attrs.field_count) {
                st = hala_graph_freeze_attr_table_set_parsed(
                    &store->edge_attrs,
                    edge_index,
                    field_index,
                    text);
                if (st != HALA_OK) {
                    return st;
                }
                if (hala_graph_freeze_text_ieq(
                        store->edge_attrs.fields[field_index].name,
                        "weight")) {
                    hala_graph_freeze_import_sync_edge_weight(store, edge_index);
                    saw_weight = 1;
                }
            }
            inner = data_close + (sizeof("</data>") - 1u);
        }
        if (!saw_weight) {
            hala_graph_freeze_import_sync_edge_weight(store, edge_index);
        }
        cursor = self_closing ? (tag_end + 1) : (close_tag + (sizeof("</edge>") - 1u));
    }
    return HALA_OK;
}

static hala_status_t hala_graph_freeze_import_gexf_plan(
    const char* xml,
    const char* path,
    hala_graph_import_plan_t* plan,
    hala_graph_import_node_map_t* node_map)
{
    const char* cursor = NULL;
    const char* tag_end = NULL;
    const char* close_tag = NULL;
    char id[HALA_GRAPH_TEXT_MAX];
    char class_name[HALA_GRAPH_TEXT_MAX];
    char title[HALA_GRAPH_TEXT_MAX];
    char type_name[HALA_GRAPH_TEXT_MAX];
    hala_status_t st = HALA_OK;
    if (!xml || !path || !plan || !node_map) {
        return HALA_ERR_NULL_PTR;
    }
    memset(plan, 0, sizeof(*plan));
    memset(node_map, 0, sizeof(*node_map));
    hala_graph_freeze_copy_path_stem(plan->object_id, sizeof(plan->object_id), path);
    if (plan->object_id[0] == '\0') {
        hala_graph_freeze_copy_text(plan->object_id, sizeof(plan->object_id), "gexf_import");
    }
    cursor = hala_graph_freeze_find_xml_open_tag(xml, "graph");
    if (cursor) {
        if (hala_graph_freeze_xml_attr_value(cursor, "id", id, sizeof(id)) && id[0] != '\0') {
            hala_graph_freeze_copy_text(plan->object_id, sizeof(plan->object_id), id);
        }
        if (hala_graph_freeze_xml_attr_value(
                cursor,
                "defaultedgetype",
                class_name,
                sizeof(class_name)) &&
            hala_graph_freeze_text_ieq(class_name, "directed")) {
            plan->directed = 1;
        }
    }
    cursor = xml;
    while ((cursor = hala_graph_freeze_find_xml_open_tag(cursor, "attributes")) != NULL) {
        const char* inner = NULL;
        int self_closing = 0;
        tag_end = hala_graph_freeze_find_xml_tag_end(cursor);
        if (!tag_end) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        self_closing = hala_graph_freeze_xml_tag_self_closing(cursor, tag_end);
        close_tag = self_closing ? tag_end :
            hala_graph_freeze_find_xml_close_tag(tag_end + 1, "attributes");
        if (!close_tag) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        class_name[0] = '\0';
        (void)hala_graph_freeze_xml_attr_value(cursor, "class", class_name, sizeof(class_name));
        inner = tag_end + 1;
        while (!self_closing && inner < close_tag) {
            const char* attr_tag = hala_graph_freeze_find_xml_open_tag(inner, "attribute");
            if (!attr_tag || attr_tag >= close_tag) {
                break;
            }
            tag_end = hala_graph_freeze_find_xml_tag_end(attr_tag);
            if (!tag_end || tag_end > close_tag) {
                return (hala_status_t)HALA_ERR_FORMAT;
            }
            id[0] = '\0';
            title[0] = '\0';
            type_name[0] = '\0';
            (void)hala_graph_freeze_xml_attr_value(attr_tag, "id", id, sizeof(id));
            (void)hala_graph_freeze_xml_attr_value(attr_tag, "title", title, sizeof(title));
            (void)hala_graph_freeze_xml_attr_value(attr_tag, "type", type_name, sizeof(type_name));
            if (hala_graph_freeze_text_ieq(class_name, "node")) {
                st = hala_graph_freeze_import_plan_set_field(
                    &plan->node_fields,
                    &plan->node_field_count,
                    id,
                    'n',
                    title,
                    type_name);
            } else if (hala_graph_freeze_text_ieq(class_name, "edge")) {
                st = hala_graph_freeze_import_plan_set_field(
                    &plan->edge_fields,
                    &plan->edge_field_count,
                    id,
                    'e',
                    title,
                    type_name);
            }
            if (st != HALA_OK && st != (hala_status_t)HALA_ERR_FORMAT) {
                return st;
            }
            inner = tag_end + 1;
        }
        cursor = self_closing ? (tag_end + 1) :
            (close_tag + (sizeof("</attributes>") - 1u));
    }
    cursor = xml;
    while ((cursor = hala_graph_freeze_find_xml_open_tag(cursor, "node")) != NULL) {
        tag_end = hala_graph_freeze_find_xml_tag_end(cursor);
        if (!tag_end) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        if (!hala_graph_freeze_xml_attr_value(cursor, "id", id, sizeof(id))) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        st = hala_graph_freeze_import_node_map_add(node_map, id, NULL);
        if (st != HALA_OK) {
            return st;
        }
        cursor = tag_end + 1;
    }
    cursor = xml;
    while ((cursor = hala_graph_freeze_find_xml_open_tag(cursor, "edge")) != NULL) {
        tag_end = hala_graph_freeze_find_xml_tag_end(cursor);
        if (!tag_end) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        if (!hala_graph_freeze_xml_attr_value(cursor, "source", id, sizeof(id))) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        st = hala_graph_freeze_import_node_map_add(node_map, id, NULL);
        if (st != HALA_OK) {
            return st;
        }
        if (!hala_graph_freeze_xml_attr_value(cursor, "target", id, sizeof(id))) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        st = hala_graph_freeze_import_node_map_add(node_map, id, NULL);
        if (st != HALA_OK) {
            return st;
        }
        ++plan->edge_count;
        cursor = tag_end + 1;
    }
    plan->node_count = node_map->count;
    return HALA_OK;
}

static hala_status_t hala_graph_freeze_import_gexf_fill(
    hala_graph_store_t* store,
    const char* xml,
    const hala_graph_import_node_map_t* node_map)
{
    const char* cursor = NULL;
    const char* tag_end = NULL;
    const char* close_tag = NULL;
    char id[HALA_GRAPH_TEXT_MAX];
    char field_id[HALA_GRAPH_TEXT_MAX];
    char value_text[HALA_GRAPH_TEXT_MAX];
    hala_status_t st = HALA_OK;
    if (!store || !xml || !node_map) {
        return HALA_ERR_NULL_PTR;
    }
    cursor = xml;
    while ((cursor = hala_graph_freeze_find_xml_open_tag(cursor, "node")) != NULL) {
        const char* inner = NULL;
        int32_t node_index = 0;
        int self_closing = 0;
        tag_end = hala_graph_freeze_find_xml_tag_end(cursor);
        if (!tag_end) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        self_closing = hala_graph_freeze_xml_tag_self_closing(cursor, tag_end);
        close_tag = self_closing ? tag_end :
            hala_graph_freeze_find_xml_close_tag(tag_end + 1, "node");
        if (!close_tag) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        if (!hala_graph_freeze_xml_attr_value(cursor, "id", id, sizeof(id))) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        node_index = hala_graph_freeze_import_node_map_find(node_map, id);
        if (node_index < 0) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        inner = tag_end + 1;
        while (!self_closing && inner < close_tag) {
            const char* value_tag = hala_graph_freeze_find_xml_open_tag(inner, "attvalue");
            int32_t field_index = 0;
            if (!value_tag || value_tag >= close_tag) {
                break;
            }
            tag_end = hala_graph_freeze_find_xml_tag_end(value_tag);
            if (!tag_end || tag_end > close_tag) {
                return (hala_status_t)HALA_ERR_FORMAT;
            }
            field_id[0] = '\0';
            value_text[0] = '\0';
            (void)hala_graph_freeze_xml_attr_value(value_tag, "for", field_id, sizeof(field_id));
            (void)hala_graph_freeze_xml_attr_value(value_tag, "value", value_text, sizeof(value_text));
            if (hala_graph_freeze_parse_field_index(field_id, 'n', &field_index) &&
                field_index >= 0 &&
                field_index < store->node_attrs.field_count) {
                st = hala_graph_freeze_attr_table_set_parsed(
                    &store->node_attrs,
                    node_index,
                    field_index,
                    value_text);
                if (st != HALA_OK) {
                    return st;
                }
            }
            inner = tag_end + 1;
        }
        cursor = self_closing ? (tag_end + 1) : (close_tag + (sizeof("</node>") - 1u));
    }
    cursor = xml;
    while ((cursor = hala_graph_freeze_find_xml_open_tag(cursor, "edge")) != NULL) {
        const char* inner = NULL;
        double weight = 1.0;
        int32_t src = 0;
        int32_t dst = 0;
        int self_closing = 0;
        int saw_weight = 0;
        int64_t edge_index = -1;
        tag_end = hala_graph_freeze_find_xml_tag_end(cursor);
        if (!tag_end) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        self_closing = hala_graph_freeze_xml_tag_self_closing(cursor, tag_end);
        close_tag = self_closing ? tag_end :
            hala_graph_freeze_find_xml_close_tag(tag_end + 1, "edge");
        if (!close_tag) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        if (!hala_graph_freeze_xml_attr_value(cursor, "source", id, sizeof(id))) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        src = hala_graph_freeze_import_node_map_find(node_map, id);
        if (src < 0) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        if (!hala_graph_freeze_xml_attr_value(cursor, "target", id, sizeof(id))) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        dst = hala_graph_freeze_import_node_map_find(node_map, id);
        if (dst < 0) {
            return (hala_status_t)HALA_ERR_FORMAT;
        }
        if (hala_graph_freeze_xml_attr_value(cursor, "weight", value_text, sizeof(value_text)) &&
            value_text[0] != '\0') {
            if (!hala_graph_freeze_parse_double_text(value_text, &weight)) {
                return (hala_status_t)HALA_ERR_FORMAT;
            }
            saw_weight = 1;
        }
        st = hala_graph_store_add_edge(store, src, dst, weight, 0, 0, &edge_index);
        if (st != HALA_OK) {
            return st;
        }
        inner = tag_end + 1;
        while (!self_closing && inner < close_tag) {
            const char* value_tag = hala_graph_freeze_find_xml_open_tag(inner, "attvalue");
            int32_t field_index = 0;
            if (!value_tag || value_tag >= close_tag) {
                break;
            }
            tag_end = hala_graph_freeze_find_xml_tag_end(value_tag);
            if (!tag_end || tag_end > close_tag) {
                return (hala_status_t)HALA_ERR_FORMAT;
            }
            field_id[0] = '\0';
            value_text[0] = '\0';
            (void)hala_graph_freeze_xml_attr_value(value_tag, "for", field_id, sizeof(field_id));
            (void)hala_graph_freeze_xml_attr_value(value_tag, "value", value_text, sizeof(value_text));
            if (hala_graph_freeze_parse_field_index(field_id, 'e', &field_index) &&
                field_index >= 0 &&
                field_index < store->edge_attrs.field_count) {
                st = hala_graph_freeze_attr_table_set_parsed(
                    &store->edge_attrs,
                    edge_index,
                    field_index,
                    value_text);
                if (st != HALA_OK) {
                    return st;
                }
                if (hala_graph_freeze_text_ieq(
                        store->edge_attrs.fields[field_index].name,
                        "weight")) {
                    hala_graph_freeze_import_sync_edge_weight(store, edge_index);
                    saw_weight = 1;
                }
            }
            inner = tag_end + 1;
        }
        if (!saw_weight) {
            hala_graph_freeze_import_sync_edge_weight(store, edge_index);
        }
        cursor = self_closing ? (tag_end + 1) : (close_tag + (sizeof("</edge>") - 1u));
    }
    return HALA_OK;
}

static int hala_graph_freeze_hash_edge_cmp(const void* lhs, const void* rhs)
{
    const hala_graph_hash_edge_t* a = (const hala_graph_hash_edge_t*)lhs;
    const hala_graph_hash_edge_t* b = (const hala_graph_hash_edge_t*)rhs;
    if (a->src != b->src) {
        return (a->src < b->src) ? -1 : 1;
    }
    if (a->dst != b->dst) {
        return (a->dst < b->dst) ? -1 : 1;
    }
    if (a->weight < b->weight) {
        return -1;
    }
    if (a->weight > b->weight) {
        return 1;
    }
    return 0;
}

static hala_status_t hala_graph_freeze_collect_active_edges(
    const hala_graph_store_t* store,
    hala_graph_hash_edge_t** edges_out,
    int64_t* count_out)
{
    hala_graph_hash_edge_t* edges = NULL;
    int64_t i = 0;
    int64_t cursor = 0;
    int64_t count = 0;
    if (!store || !edges_out || !count_out) {
        return HALA_ERR_NULL_PTR;
    }
    *edges_out = NULL;
    *count_out = 0;
    count = hala_graph_freeze_count_active_edges(store);
    if (count == 0) {
        return HALA_OK;
    }
    edges = (hala_graph_hash_edge_t*)malloc((size_t)count * sizeof(*edges));
    if (!edges) {
        return HALA_ERR_ALLOC;
    }
    for (i = 0; i < store->edge_count; ++i) {
        if (!store->edges[i].active) {
            continue;
        }
        edges[cursor].src = store->edges[i].src;
        edges[cursor].dst = store->edges[i].dst;
        edges[cursor].weight = store->edges[i].weight;
        ++cursor;
    }
    qsort(edges, (size_t)count, sizeof(*edges), hala_graph_freeze_hash_edge_cmp);
    *edges_out = edges;
    *count_out = count;
    return HALA_OK;
}

static void hala_graph_freeze_fnv1a_bytes(
    uint64_t* hash,
    const void* data,
    size_t size)
{
    const unsigned char* bytes = (const unsigned char*)data;
    size_t i = 0;
    if (!hash || !data) {
        return;
    }
    for (i = 0; i < size; ++i) {
        *hash ^= (uint64_t)bytes[i];
        *hash *= 1099511628211ULL;
    }
}

hala_status_t hala_graph_store_init(
    hala_graph_store_t* store,
    const hala_graph_metadata_t* meta,
    int32_t node_count,
    int64_t edge_capacity,
    int32_t directed)
{
    int32_t node = 0;
    hala_status_t st = HALA_OK;
    if (!store) {
        return HALA_ERR_NULL_PTR;
    }
    if (node_count < 0 || edge_capacity < 0) {
        return HALA_ERR_INVALID_ARG;
    }
    memset(store, 0, sizeof(*store));
    if (meta) {
        store->meta = *meta;
    } else {
        hala_graph_metadata_init(&store->meta, HALA_GRAPH_OBJECT_WAREHOUSE);
    }
    store->meta.object_kind = HALA_GRAPH_OBJECT_WAREHOUSE;
    store->meta.directed = directed ? 1 : 0;
    store->node_count = node_count;
    store->edge_capacity = edge_capacity;
    if (node_count > 0) {
        store->nodes = (hala_graph_node_record_t*)calloc((size_t)node_count,
            sizeof(hala_graph_node_record_t));
        if (!store->nodes) {
            hala_graph_store_release(store);
            return HALA_ERR_ALLOC;
        }
        for (node = 0; node < node_count; ++node) {
            store->nodes[node].node_id = node;
            store->nodes[node].active = 1;
        }
    }
    if (edge_capacity > 0) {
        store->edges = (hala_graph_edge_record_t*)calloc((size_t)edge_capacity,
            sizeof(hala_graph_edge_record_t));
        if (!store->edges) {
            hala_graph_store_release(store);
            return HALA_ERR_ALLOC;
        }
    }
    st = hala_graph_attr_table_init(&store->node_attrs, node_count, 0);
    if (st != HALA_OK) {
        hala_graph_store_release(store);
        return st;
    }
    st = hala_graph_attr_table_init(&store->edge_attrs, edge_capacity, 0);
    if (st != HALA_OK) {
        hala_graph_store_release(store);
        return st;
    }
    return HALA_OK;
}

void hala_graph_store_release(hala_graph_store_t* store)
{
    if (!store) {
        return;
    }
    hala_graph_freeze_release_diagnostics(&store->diagnostics,
        &store->diagnostic_count, &store->diagnostic_capacity);
    free(store->nodes);
    free(store->edges);
    store->nodes = NULL;
    store->edges = NULL;
    hala_graph_attr_table_release(&store->node_attrs);
    hala_graph_attr_table_release(&store->edge_attrs);
    hala_graph_freeze_store_clear_compression(store);
    memset(store, 0, sizeof(*store));
}

hala_status_t hala_graph_store_reserve_edges(
    hala_graph_store_t* store,
    int64_t edge_capacity)
{
    hala_graph_edge_record_t* grown = NULL;
    hala_status_t st = HALA_OK;
    if (!store) {
        return HALA_ERR_NULL_PTR;
    }
    if (edge_capacity <= store->edge_capacity) {
        return HALA_OK;
    }
    grown = (hala_graph_edge_record_t*)realloc(store->edges,
        (size_t)edge_capacity * sizeof(hala_graph_edge_record_t));
    if (!grown) {
        return HALA_ERR_ALLOC;
    }
    memset(grown + store->edge_capacity, 0,
        (size_t)(edge_capacity - store->edge_capacity) * sizeof(hala_graph_edge_record_t));
    store->edges = grown;
    st = hala_graph_attr_table_resize_rows(&store->edge_attrs, edge_capacity);
    if (st != HALA_OK) {
        return st;
    }
    store->edge_capacity = edge_capacity;
    return HALA_OK;
}

hala_status_t hala_graph_store_add_edge(
    hala_graph_store_t* store,
    int32_t src,
    int32_t dst,
    double weight,
    int64_t time_begin,
    int64_t time_end,
    int64_t* edge_index_out)
{
    hala_status_t st = HALA_OK;
    if (!store) {
        return HALA_ERR_NULL_PTR;
    }
    if (src < 0 || src >= store->node_count || dst < 0 || dst >= store->node_count) {
        return HALA_ERR_INDEX;
    }
    if (store->edge_count >= store->edge_capacity) {
        int64_t next_capacity = (store->edge_capacity > 0) ? store->edge_capacity * 2 : 8;
        st = hala_graph_store_reserve_edges(store, next_capacity);
        if (st != HALA_OK) {
            return st;
        }
    }
    hala_graph_freeze_normalize_edge(store->meta.directed, &src, &dst);
    store->edges[store->edge_count].src = src;
    store->edges[store->edge_count].dst = dst;
    store->edges[store->edge_count].weight = weight;
    store->edges[store->edge_count].active = 1;
    store->edges[store->edge_count].time_begin = time_begin;
    store->edges[store->edge_count].time_end = time_end;
    if (edge_index_out) {
        *edge_index_out = store->edge_count;
    }
    ++store->edge_count;
    return HALA_OK;
}

hala_status_t hala_graph_store_finalize(hala_graph_store_t* store)
{
    int32_t node = 0;
    int64_t edge = 0;
    int64_t slot_count = 0;
    int64_t* row_counts = NULL;
    int64_t* col_counts = NULL;
    int64_t* row_cursor = NULL;
    int64_t* col_cursor = NULL;
    int64_t compressed_bytes = 0;
    double dense_bytes = 0.0;
    hala_status_t st = HALA_OK;
    if (!store) {
        return HALA_ERR_NULL_PTR;
    }
    hala_graph_freeze_store_clear_compression(store);
    store->active_edge_count = hala_graph_freeze_count_active_edges(store);
    slot_count = store->meta.directed ? store->active_edge_count : (store->active_edge_count * 2);
    row_counts = (int64_t*)calloc((size_t)store->node_count, sizeof(int64_t));
    col_counts = (int64_t*)calloc((size_t)store->node_count, sizeof(int64_t));
    row_cursor = (int64_t*)calloc((size_t)store->node_count, sizeof(int64_t));
    col_cursor = (int64_t*)calloc((size_t)store->node_count, sizeof(int64_t));
    store->csr_indptr = (int64_t*)calloc((size_t)store->node_count + 1, sizeof(int64_t));
    store->csc_indptr = (int64_t*)calloc((size_t)store->node_count + 1, sizeof(int64_t));
    if (!row_counts || !col_counts || !row_cursor || !col_cursor ||
        !store->csr_indptr || !store->csc_indptr) {
        st = HALA_ERR_ALLOC;
        goto cleanup;
    }
    if (slot_count > 0) {
        store->csr_indices = (int64_t*)malloc((size_t)slot_count * sizeof(int64_t));
        store->csr_weights = (double*)malloc((size_t)slot_count * sizeof(double));
        store->csc_indices = (int64_t*)malloc((size_t)slot_count * sizeof(int64_t));
        store->csc_weights = (double*)malloc((size_t)slot_count * sizeof(double));
        if (!store->csr_indices || !store->csr_weights ||
            !store->csc_indices || !store->csc_weights) {
            st = HALA_ERR_ALLOC;
            goto cleanup;
        }
    }
    for (edge = 0; edge < store->edge_count; ++edge) {
        if (!store->edges[edge].active) {
            continue;
        }
        ++row_counts[store->edges[edge].src];
        ++col_counts[store->edges[edge].dst];
        if (!store->meta.directed) {
            ++row_counts[store->edges[edge].dst];
            ++col_counts[store->edges[edge].src];
        }
    }
    for (node = 0; node < store->node_count; ++node) {
        store->csr_indptr[node + 1] = store->csr_indptr[node] + row_counts[node];
        store->csc_indptr[node + 1] = store->csc_indptr[node] + col_counts[node];
        row_cursor[node] = store->csr_indptr[node];
        col_cursor[node] = store->csc_indptr[node];
    }
    for (edge = 0; edge < store->edge_count; ++edge) {
        int64_t pos = 0;
        if (!store->edges[edge].active) {
            continue;
        }
        pos = row_cursor[store->edges[edge].src]++;
        store->csr_indices[pos] = store->edges[edge].dst;
        store->csr_weights[pos] = store->edges[edge].weight;
        pos = col_cursor[store->edges[edge].dst]++;
        store->csc_indices[pos] = store->edges[edge].src;
        store->csc_weights[pos] = store->edges[edge].weight;
        if (!store->meta.directed) {
            pos = row_cursor[store->edges[edge].dst]++;
            store->csr_indices[pos] = store->edges[edge].src;
            store->csr_weights[pos] = store->edges[edge].weight;
            pos = col_cursor[store->edges[edge].src]++;
            store->csc_indices[pos] = store->edges[edge].dst;
            store->csc_weights[pos] = store->edges[edge].weight;
        }
    }
    memset(&store->csr, 0, sizeof(store->csr));
    memset(&store->csc, 0, sizeof(store->csc));
    store->csr.nrows = store->node_count;
    store->csr.ncols = store->node_count;
    store->csr.nnz = slot_count;
    store->csr.format = HALA_SPARSE_CSR;
    store->csr.scalar_type = HALA_SCALAR_F64;
    store->csr.elem_size = (uint32_t)sizeof(double);
    store->csr.index_type = HALA_SCALAR_IDX64;
    store->csr.index_size = (uint32_t)sizeof(int64_t);
    store->csr.values = store->csr_weights;
    store->csr.idx.csr.row_ptrs = store->csr_indptr;
    store->csr.idx.csr.col_indices = store->csr_indices;
    store->csr.flags = 0;
    store->csc.nrows = store->node_count;
    store->csc.ncols = store->node_count;
    store->csc.nnz = slot_count;
    store->csc.format = HALA_SPARSE_CSC;
    store->csc.scalar_type = HALA_SCALAR_F64;
    store->csc.elem_size = (uint32_t)sizeof(double);
    store->csc.index_type = HALA_SCALAR_IDX64;
    store->csc.index_size = (uint32_t)sizeof(int64_t);
    store->csc.values = store->csc_weights;
    store->csc.idx.csc.col_ptrs = store->csc_indptr;
    store->csc.idx.csc.row_indices = store->csc_indices;
    store->csc.flags = 0;
    compressed_bytes = hala_graph_freeze_storage_bytes(store->node_count, slot_count);
    dense_bytes = (double)store->node_count * (double)store->node_count * (double)sizeof(double);
    store->compression_ratio = (compressed_bytes > 0) ? (dense_bytes / (double)compressed_bytes) : 0.0;
    (void)hala_graph_freeze_push_diagnostic(&store->diagnostics, &store->diagnostic_count,
        &store->diagnostic_capacity, HALA_OK, "finalize", "csr_csc_ready",
        "csr and csc descriptors updated", 0, -1, -1);

cleanup:
    free(row_counts);
    free(col_counts);
    free(row_cursor);
    free(col_cursor);
    if (st != HALA_OK) {
        hala_graph_freeze_store_clear_compression(store);
    }
    return st;
}

hala_status_t hala_graph_store_storage_snapshot(
    const hala_graph_store_t* store,
    hala_graph_storage_snapshot_t* out)
{
    int64_t slot_count = 0;
    if (!store || !out) {
        return HALA_ERR_NULL_PTR;
    }
    memset(out, 0, sizeof(*out));
    slot_count = store->csr.nnz;
    if (slot_count <= 0) {
        slot_count = store->csc.nnz;
    }
    hala_graph_freeze_copy_text(out->object_id, sizeof(out->object_id), store->meta.object_id);
    out->node_count = store->node_count;
    out->edge_count = store->edge_count;
    out->active_edge_count = store->active_edge_count;
    out->csr_slot_count = store->csr.nnz;
    out->csc_slot_count = store->csc.nnz;
    out->storage_bytes = hala_graph_freeze_storage_bytes(store->node_count, slot_count);
    out->dense_baseline_bytes = (int64_t)((size_t)store->node_count *
        (size_t)store->node_count * sizeof(double));
    out->compression_ratio = store->compression_ratio;
    out->bytes_per_active_edge = (store->active_edge_count > 0 && out->storage_bytes > 0) ?
        ((double)out->storage_bytes / (double)store->active_edge_count) : 0.0;
    out->diagnostic_count = store->diagnostic_count;
    out->ready = (store->csr_indptr != NULL && store->csc_indptr != NULL &&
        store->csr.nnz == store->csc.nnz &&
        store->compression_ratio > 0.0 &&
        store->diagnostic_count > 0) ? 1 : 0;
    return HALA_OK;
}

hala_status_t hala_graph_store_export_graphml(
    const hala_graph_store_t* store,
    const char* path)
{
    FILE* out = NULL;
    int32_t field = 0;
    int32_t node = 0;
    int64_t edge = 0;
    int32_t include_weight_field = 1;
    if (!store || !path) {
        return HALA_ERR_NULL_PTR;
    }
    out = hala_graph_freeze_open_file(path, "wb");
    if (!out) {
        return (hala_status_t)HALA_ERR_IO;
    }
    fputs("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n", out);
    fputs("<graphml xmlns=\"http://graphml.graphdrawing.org/xmlns\">\n", out);
    for (field = 0; field < store->node_attrs.field_count; ++field) {
        fprintf(out, "  <key id=\"n%d\" for=\"node\" attr.name=\"", field);
        hala_graph_freeze_xml_escape(out, store->node_attrs.fields[field].name);
        fprintf(out, "\" attr.type=\"%s\"/>\n",
            hala_graph_freeze_graphml_type(store->node_attrs.fields[field].type));
    }
    for (field = 0; field < store->edge_attrs.field_count; ++field) {
        if (strcmp(store->edge_attrs.fields[field].name, "weight") == 0) {
            include_weight_field = 0;
        }
        fprintf(out, "  <key id=\"e%d\" for=\"edge\" attr.name=\"", field);
        hala_graph_freeze_xml_escape(out, store->edge_attrs.fields[field].name);
        fprintf(out, "\" attr.type=\"%s\"/>\n",
            hala_graph_freeze_graphml_type(store->edge_attrs.fields[field].type));
    }
    if (include_weight_field) {
        fputs("  <key id=\"e_weight\" for=\"edge\" attr.name=\"weight\" attr.type=\"double\"/>\n", out);
    }
    fprintf(out, "  <graph id=\"");
    hala_graph_freeze_xml_escape(out, store->meta.object_id);
    fprintf(out, "\" edgedefault=\"%s\">\n",
        store->meta.directed ? "directed" : "undirected");
    for (node = 0; node < store->node_count; ++node) {
        if (!store->nodes[node].active) {
            continue;
        }
        fprintf(out, "    <node id=\"%d\">\n", node);
        for (field = 0; field < store->node_attrs.field_count; ++field) {
            const hala_graph_attr_value_t* value =
                hala_graph_attr_table_get(&store->node_attrs, node, field);
            char text[HALA_GRAPH_TEXT_MAX];
            hala_graph_freeze_format_value(value, text, sizeof(text));
            fprintf(out, "      <data key=\"n%d\">", field);
            hala_graph_freeze_xml_escape(out, text);
            fputs("</data>\n", out);
        }
        fputs("    </node>\n", out);
    }
    for (edge = 0; edge < store->edge_count; ++edge) {
        if (!store->edges[edge].active) {
            continue;
        }
        fprintf(out, "    <edge id=\"edge-%lld\" source=\"%d\" target=\"%d\">\n",
            (long long)edge, store->edges[edge].src, store->edges[edge].dst);
        if (include_weight_field) {
            fprintf(out, "      <data key=\"e_weight\">%.17g</data>\n",
                store->edges[edge].weight);
        }
        for (field = 0; field < store->edge_attrs.field_count; ++field) {
            const hala_graph_attr_value_t* value =
                hala_graph_attr_table_get(&store->edge_attrs, edge, field);
            char text[HALA_GRAPH_TEXT_MAX];
            hala_graph_freeze_format_value(value, text, sizeof(text));
            fprintf(out, "      <data key=\"e%d\">", field);
            hala_graph_freeze_xml_escape(out, text);
            fputs("</data>\n", out);
        }
        fputs("    </edge>\n", out);
    }
    fputs("  </graph>\n", out);
    fputs("</graphml>\n", out);
    fclose(out);
    return HALA_OK;
}

hala_status_t hala_graph_store_export_gexf(
    const hala_graph_store_t* store,
    const char* path)
{
    FILE* out = NULL;
    int32_t field = 0;
    int32_t node = 0;
    int64_t edge = 0;
    char node_label[HALA_GRAPH_TEXT_MAX];
    if (!store || !path) {
        return HALA_ERR_NULL_PTR;
    }
    out = hala_graph_freeze_open_file(path, "wb");
    if (!out) {
        return (hala_status_t)HALA_ERR_IO;
    }
    fputs("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n", out);
    fputs("<gexf xmlns=\"http://www.gexf.net/1.3\" version=\"1.3\">\n", out);
    fprintf(out, "  <graph id=\"");
    hala_graph_freeze_xml_escape(out, store->meta.object_id);
    fprintf(out, "\" defaultedgetype=\"%s\" mode=\"static\">\n",
        store->meta.directed ? "directed" : "undirected");
    if (store->node_attrs.field_count > 0) {
        fputs("    <attributes class=\"node\">\n", out);
        for (field = 0; field < store->node_attrs.field_count; ++field) {
            fprintf(out, "      <attribute id=\"n%d\" title=\"", field);
            hala_graph_freeze_xml_escape(out, store->node_attrs.fields[field].name);
            fprintf(out, "\" type=\"%s\"/>\n",
                hala_graph_freeze_gexf_type(store->node_attrs.fields[field].type));
        }
        fputs("    </attributes>\n", out);
    }
    if (store->edge_attrs.field_count > 0) {
        fputs("    <attributes class=\"edge\">\n", out);
        for (field = 0; field < store->edge_attrs.field_count; ++field) {
            fprintf(out, "      <attribute id=\"e%d\" title=\"", field);
            hala_graph_freeze_xml_escape(out, store->edge_attrs.fields[field].name);
            fprintf(out, "\" type=\"%s\"/>\n",
                hala_graph_freeze_gexf_type(store->edge_attrs.fields[field].type));
        }
        fputs("    </attributes>\n", out);
    }
    fputs("    <nodes>\n", out);
    for (node = 0; node < store->node_count; ++node) {
        if (!store->nodes[node].active) {
            continue;
        }
        hala_graph_freeze_gexf_node_label(store, node, node_label, sizeof(node_label));
        fprintf(out, "      <node id=\"%d\" label=\"", node);
        hala_graph_freeze_xml_escape(out, node_label);
        fputs("\">\n", out);
        if (store->node_attrs.field_count > 0) {
            fputs("        <attvalues>\n", out);
            for (field = 0; field < store->node_attrs.field_count; ++field) {
                const hala_graph_attr_value_t* value =
                    hala_graph_attr_table_get(&store->node_attrs, node, field);
                char text[HALA_GRAPH_TEXT_MAX];
                hala_graph_freeze_format_value(value, text, sizeof(text));
                fprintf(out, "          <attvalue for=\"n%d\" value=\"", field);
                hala_graph_freeze_xml_escape(out, text);
                fputs("\"/>\n", out);
            }
            fputs("        </attvalues>\n", out);
        }
        fputs("      </node>\n", out);
    }
    fputs("    </nodes>\n", out);
    fputs("    <edges>\n", out);
    for (edge = 0; edge < store->edge_count; ++edge) {
        if (!store->edges[edge].active) {
            continue;
        }
        fprintf(out,
            "      <edge id=\"edge-%lld\" source=\"%d\" target=\"%d\" weight=\"%.17g\">\n",
            (long long)edge, store->edges[edge].src, store->edges[edge].dst,
            store->edges[edge].weight);
        if (store->edge_attrs.field_count > 0) {
            fputs("        <attvalues>\n", out);
            for (field = 0; field < store->edge_attrs.field_count; ++field) {
                const hala_graph_attr_value_t* value =
                    hala_graph_attr_table_get(&store->edge_attrs, edge, field);
                char text[HALA_GRAPH_TEXT_MAX];
                hala_graph_freeze_format_value(value, text, sizeof(text));
                fprintf(out, "          <attvalue for=\"e%d\" value=\"", field);
                hala_graph_freeze_xml_escape(out, text);
                fputs("\"/>\n", out);
            }
            fputs("        </attvalues>\n", out);
        }
        fputs("      </edge>\n", out);
    }
    fputs("    </edges>\n", out);
    fputs("  </graph>\n", out);
    fputs("</gexf>\n", out);
    fclose(out);
    return HALA_OK;
}

hala_status_t hala_graph_store_import_graphml(
    hala_graph_store_t* store,
    const char* path)
{
    hala_graph_import_plan_t plan;
    hala_graph_import_node_map_t node_map;
    hala_status_t st = HALA_OK;
    char* xml = NULL;
    if (!store || !path) {
        return HALA_ERR_NULL_PTR;
    }
    memset(&plan, 0, sizeof(plan));
    memset(&node_map, 0, sizeof(node_map));
    st = hala_graph_freeze_read_text_buffer(path, &xml);
    if (st != HALA_OK) {
        goto cleanup;
    }
    st = hala_graph_freeze_import_graphml_plan(xml, path, &plan, &node_map);
    if (st != HALA_OK) {
        goto cleanup;
    }
    st = hala_graph_freeze_store_prepare_import(store, &plan);
    if (st != HALA_OK) {
        goto cleanup;
    }
    st = hala_graph_freeze_import_graphml_fill(store, xml, &node_map);
    if (st != HALA_OK) {
        hala_graph_store_release(store);
        goto cleanup;
    }
    st = hala_graph_freeze_import_finish_store(
        store,
        HALA_GRAPH_FORMAT_GRAPHML,
        "graphml_import",
        "graphml_imported",
        "graphml asset imported into a graph store");
    if (st != HALA_OK) {
        hala_graph_store_release(store);
    }

cleanup:
    free(xml);
    hala_graph_freeze_import_plan_release(&plan);
    hala_graph_freeze_import_node_map_release(&node_map);
    return st;
}

hala_status_t hala_graph_store_import_gexf(
    hala_graph_store_t* store,
    const char* path)
{
    hala_graph_import_plan_t plan;
    hala_graph_import_node_map_t node_map;
    hala_status_t st = HALA_OK;
    char* xml = NULL;
    if (!store || !path) {
        return HALA_ERR_NULL_PTR;
    }
    memset(&plan, 0, sizeof(plan));
    memset(&node_map, 0, sizeof(node_map));
    st = hala_graph_freeze_read_text_buffer(path, &xml);
    if (st != HALA_OK) {
        goto cleanup;
    }
    st = hala_graph_freeze_import_gexf_plan(xml, path, &plan, &node_map);
    if (st != HALA_OK) {
        goto cleanup;
    }
    st = hala_graph_freeze_store_prepare_import(store, &plan);
    if (st != HALA_OK) {
        goto cleanup;
    }
    st = hala_graph_freeze_import_gexf_fill(store, xml, &node_map);
    if (st != HALA_OK) {
        hala_graph_store_release(store);
        goto cleanup;
    }
    st = hala_graph_freeze_import_finish_store(
        store,
        HALA_GRAPH_FORMAT_GEXF,
        "gexf_import",
        "gexf_imported",
        "gexf asset imported into a graph store");
    if (st != HALA_OK) {
        hala_graph_store_release(store);
    }

cleanup:
    free(xml);
    hala_graph_freeze_import_plan_release(&plan);
    hala_graph_freeze_import_node_map_release(&node_map);
    return st;
}

static hala_status_t hala_graph_freeze_export_binary_store(
    const hala_graph_store_t* store,
    const char* path,
    hala_graph_format_t format)
{
    hala_graph_metadata_t meta;
    FILE* out = NULL;
    hala_status_t st = HALA_OK;
    uint32_t version = HALA_GRAPH_BINARY_VERSION;
    uint32_t format_value = (uint32_t)format;
    int32_t node = 0;
    int64_t edge = 0;
    if (!store || !path) {
        return HALA_ERR_NULL_PTR;
    }
    if (format != HALA_GRAPH_FORMAT_CSR_BINARY &&
        format != HALA_GRAPH_FORMAT_CSC_BINARY) {
        return HALA_ERR_INVALID_ARG;
    }
    if (store->node_count < 0 || store->edge_count < 0 || store->active_edge_count < 0 ||
        (store->node_count > 0 && !store->nodes) ||
        (store->edge_count > 0 && !store->edges) ||
        !store->csr_indptr || !store->csc_indptr ||
        (store->csr.nnz > 0 && (!store->csr_indices || !store->csr_weights)) ||
        (store->csc.nnz > 0 && (!store->csc_indices || !store->csc_weights))) {
        return (hala_status_t)HALA_ERR_STATE;
    }
    meta = store->meta;
    meta.source_format = format;
    meta.multi_attribute =
        (store->node_attrs.field_count > 0 || store->edge_attrs.field_count > 0) ? 1 : 0;
    out = hala_graph_freeze_open_file(path, "wb");
    if (!out) {
        return (hala_status_t)HALA_ERR_IO;
    }
    st = hala_graph_freeze_write_exact(out,
        hala_graph_freeze_binary_magic,
        sizeof(hala_graph_freeze_binary_magic));
    if (st != HALA_OK) goto cleanup;
    st = hala_graph_freeze_write_u32(out, version);
    if (st != HALA_OK) goto cleanup;
    st = hala_graph_freeze_write_u32(out, format_value);
    if (st != HALA_OK) goto cleanup;
    st = hala_graph_freeze_write_metadata(out, &meta);
    if (st != HALA_OK) goto cleanup;
    st = hala_graph_freeze_write_i32(out, store->node_count);
    if (st != HALA_OK) goto cleanup;
    st = hala_graph_freeze_write_i64(out, store->edge_count);
    if (st != HALA_OK) goto cleanup;
    st = hala_graph_freeze_write_i64(out, store->active_edge_count);
    if (st != HALA_OK) goto cleanup;
    st = hala_graph_freeze_write_f64(out, store->compression_ratio);
    if (st != HALA_OK) goto cleanup;
    st = hala_graph_freeze_write_trace(out, &store->trace);
    if (st != HALA_OK) goto cleanup;
    st = hala_graph_freeze_write_diagnostics(
        out,
        store->diagnostics,
        store->diagnostic_count);
    if (st != HALA_OK) goto cleanup;
    for (node = 0; node < store->node_count; ++node) {
        st = hala_graph_freeze_write_i32(out, store->nodes[node].node_id);
        if (st != HALA_OK) goto cleanup;
        st = hala_graph_freeze_write_i32(out, store->nodes[node].active);
        if (st != HALA_OK) goto cleanup;
    }
    for (edge = 0; edge < store->edge_count; ++edge) {
        st = hala_graph_freeze_write_i32(out, store->edges[edge].src);
        if (st != HALA_OK) goto cleanup;
        st = hala_graph_freeze_write_i32(out, store->edges[edge].dst);
        if (st != HALA_OK) goto cleanup;
        st = hala_graph_freeze_write_f64(out, store->edges[edge].weight);
        if (st != HALA_OK) goto cleanup;
        st = hala_graph_freeze_write_i32(out, store->edges[edge].active);
        if (st != HALA_OK) goto cleanup;
        st = hala_graph_freeze_write_i64(out, store->edges[edge].time_begin);
        if (st != HALA_OK) goto cleanup;
        st = hala_graph_freeze_write_i64(out, store->edges[edge].time_end);
        if (st != HALA_OK) goto cleanup;
    }
    st = hala_graph_freeze_write_attr_table(out, &store->node_attrs, store->node_count);
    if (st != HALA_OK) goto cleanup;
    st = hala_graph_freeze_write_attr_table(out, &store->edge_attrs, store->edge_count);
    if (st != HALA_OK) goto cleanup;
    st = hala_graph_freeze_write_sparse_payload(out, store, format);
    if (st != HALA_OK) goto cleanup;

cleanup:
    if (out) {
        if (fclose(out) != 0 && st == HALA_OK) {
            st = (hala_status_t)HALA_ERR_IO;
        }
    }
    if (st != HALA_OK) {
        (void)remove(path);
    }
    return st;
}

static hala_status_t hala_graph_freeze_import_binary_store(
    hala_graph_store_t* store,
    const char* path,
    hala_graph_format_t expected_format,
    const char* producer,
    const char* trace_stage,
    const char* note)
{
    FILE* in = NULL;
    unsigned char magic[HALA_GRAPH_BINARY_MAGIC_LEN];
    uint32_t version = 0u;
    uint32_t format_value = 0u;
    hala_graph_metadata_t meta;
    int32_t node_count = 0;
    int64_t edge_count = 0;
    int64_t active_edge_count = 0;
    double compression_ratio = 0.0;
    int64_t slot_count = 0;
    int64_t* indptr = NULL;
    int64_t* indices = NULL;
    double* weights = NULL;
    hala_status_t st = HALA_OK;
    int32_t node = 0;
    int64_t edge = 0;
    int initialized = 0;

    if (!store || !path || !producer || !trace_stage || !note) {
        return HALA_ERR_NULL_PTR;
    }
    memset(&meta, 0, sizeof(meta));
    memset(magic, 0, sizeof(magic));
    in = hala_graph_freeze_open_file(path, "rb");
    if (!in) {
        return (hala_status_t)HALA_ERR_IO;
    }
    st = hala_graph_freeze_read_exact(in, magic, sizeof(magic));
    if (st != HALA_OK) goto cleanup;
    if (memcmp(magic, hala_graph_freeze_binary_magic, sizeof(magic)) != 0) {
        st = (hala_status_t)HALA_ERR_FORMAT;
        goto cleanup;
    }
    st = hala_graph_freeze_read_u32(in, &version);
    if (st != HALA_OK) goto cleanup;
    st = hala_graph_freeze_read_u32(in, &format_value);
    if (st != HALA_OK) goto cleanup;
    if (version != HALA_GRAPH_BINARY_VERSION ||
        format_value != (uint32_t)expected_format) {
        st = (hala_status_t)HALA_ERR_FORMAT;
        goto cleanup;
    }
    st = hala_graph_freeze_read_metadata(in, &meta);
    if (st != HALA_OK) goto cleanup;
    st = hala_graph_freeze_read_i32(in, &node_count);
    if (st != HALA_OK) goto cleanup;
    st = hala_graph_freeze_read_i64(in, &edge_count);
    if (st != HALA_OK) goto cleanup;
    st = hala_graph_freeze_read_i64(in, &active_edge_count);
    if (st != HALA_OK) goto cleanup;
    st = hala_graph_freeze_read_f64(in, &compression_ratio);
    if (st != HALA_OK) goto cleanup;
    if (node_count < 0 || edge_count < 0 || active_edge_count < 0 ||
        active_edge_count > edge_count ||
        (meta.source_format != HALA_GRAPH_FORMAT_NONE &&
         meta.source_format != expected_format)) {
        st = (hala_status_t)HALA_ERR_FORMAT;
        goto cleanup;
    }
    meta.source_format = expected_format;
    hala_graph_store_release(store);
    st = hala_graph_store_init(store, &meta, node_count, edge_count, meta.directed);
    if (st != HALA_OK) goto cleanup;
    initialized = 1;
    store->meta = meta;
    st = hala_graph_freeze_read_trace(in, &store->trace);
    if (st != HALA_OK) goto cleanup;
    st = hala_graph_freeze_read_diagnostics(
        in,
        &store->diagnostics,
        &store->diagnostic_count,
        &store->diagnostic_capacity);
    if (st != HALA_OK) goto cleanup;
    for (node = 0; node < node_count; ++node) {
        st = hala_graph_freeze_read_i32(in, &store->nodes[node].node_id);
        if (st != HALA_OK) goto cleanup;
        st = hala_graph_freeze_read_i32(in, &store->nodes[node].active);
        if (st != HALA_OK) goto cleanup;
        if (store->nodes[node].node_id != node ||
            (store->nodes[node].active != 0 && store->nodes[node].active != 1)) {
            st = (hala_status_t)HALA_ERR_FORMAT;
            goto cleanup;
        }
    }
    for (edge = 0; edge < edge_count; ++edge) {
        st = hala_graph_freeze_read_i32(in, &store->edges[edge].src);
        if (st != HALA_OK) goto cleanup;
        st = hala_graph_freeze_read_i32(in, &store->edges[edge].dst);
        if (st != HALA_OK) goto cleanup;
        st = hala_graph_freeze_read_f64(in, &store->edges[edge].weight);
        if (st != HALA_OK) goto cleanup;
        st = hala_graph_freeze_read_i32(in, &store->edges[edge].active);
        if (st != HALA_OK) goto cleanup;
        st = hala_graph_freeze_read_i64(in, &store->edges[edge].time_begin);
        if (st != HALA_OK) goto cleanup;
        st = hala_graph_freeze_read_i64(in, &store->edges[edge].time_end);
        if (st != HALA_OK) goto cleanup;
        if (store->edges[edge].src < 0 || store->edges[edge].src >= node_count ||
            store->edges[edge].dst < 0 || store->edges[edge].dst >= node_count ||
            (store->edges[edge].active != 0 && store->edges[edge].active != 1)) {
            st = (hala_status_t)HALA_ERR_FORMAT;
            goto cleanup;
        }
    }
    store->edge_count = edge_count;
    st = hala_graph_freeze_read_attr_table(in, &store->node_attrs, node_count);
    if (st != HALA_OK) goto cleanup;
    st = hala_graph_freeze_read_attr_table(in, &store->edge_attrs, edge_count);
    if (st != HALA_OK) goto cleanup;
    st = hala_graph_freeze_read_sparse_payload(
        in,
        node_count,
        &slot_count,
        &indptr,
        &indices,
        &weights);
    if (st != HALA_OK) goto cleanup;
    st = hala_graph_store_finalize(store);
    if (st != HALA_OK) goto cleanup;
    if (store->active_edge_count != active_edge_count ||
        fabs(store->compression_ratio - compression_ratio) > HALA_GRAPH_TOL) {
        st = (hala_status_t)HALA_ERR_FORMAT;
        goto cleanup;
    }
    st = hala_graph_freeze_validate_sparse_payload(
        store,
        expected_format,
        slot_count,
        indptr,
        indices,
        weights);
    if (st != HALA_OK) goto cleanup;
    st = hala_graph_freeze_tag_imported_store(
        store,
        expected_format,
        producer,
        trace_stage,
        note);

cleanup:
    free(indptr);
    free(indices);
    free(weights);
    if (in) {
        if (fclose(in) != 0 && st == HALA_OK) {
            st = (hala_status_t)HALA_ERR_IO;
        }
    }
    if (st != HALA_OK && initialized) {
        hala_graph_store_release(store);
    }
    return st;
}

hala_status_t hala_graph_store_export_csr_binary(
    const hala_graph_store_t* store,
    const char* path)
{
    return hala_graph_freeze_export_binary_store(
        store,
        path,
        HALA_GRAPH_FORMAT_CSR_BINARY);
}

hala_status_t hala_graph_store_export_csc_binary(
    const hala_graph_store_t* store,
    const char* path)
{
    return hala_graph_freeze_export_binary_store(
        store,
        path,
        HALA_GRAPH_FORMAT_CSC_BINARY);
}

hala_status_t hala_graph_store_import_csr_binary(
    hala_graph_store_t* store,
    const char* path)
{
    return hala_graph_freeze_import_binary_store(
        store,
        path,
        HALA_GRAPH_FORMAT_CSR_BINARY,
        "hala_graph.csr_binary_import",
        "csr_binary_imported",
        "csr binary asset imported into a graph store");
}

hala_status_t hala_graph_store_import_csc_binary(
    hala_graph_store_t* store,
    const char* path)
{
    return hala_graph_freeze_import_binary_store(
        store,
        path,
        HALA_GRAPH_FORMAT_CSC_BINARY,
        "hala_graph.csc_binary_import",
        "csc_binary_imported",
        "csc binary asset imported into a graph store");
}

hala_status_t hala_graph_store_fingerprint(
    const hala_graph_store_t* store,
    char* buffer,
    size_t buffer_size)
{
    uint64_t hash = 1469598103934665603ULL;
    hala_graph_hash_edge_t* edges = NULL;
    int64_t count = 0;
    int64_t i = 0;
    hala_status_t st = HALA_OK;
    if (!store || !buffer) {
        return HALA_ERR_NULL_PTR;
    }
    if (buffer_size < 17) {
        return HALA_ERR_INVALID_ARG;
    }
    st = hala_graph_freeze_collect_active_edges(store, &edges, &count);
    if (st != HALA_OK) {
        return st;
    }
    hala_graph_freeze_fnv1a_bytes(&hash, &store->node_count, sizeof(store->node_count));
    hala_graph_freeze_fnv1a_bytes(&hash, &store->meta.directed, sizeof(store->meta.directed));
    for (i = 0; i < count; ++i) {
        hala_graph_freeze_fnv1a_bytes(&hash, &edges[i].src, sizeof(edges[i].src));
        hala_graph_freeze_fnv1a_bytes(&hash, &edges[i].dst, sizeof(edges[i].dst));
        hala_graph_freeze_fnv1a_bytes(&hash, &edges[i].weight, sizeof(edges[i].weight));
    }
    (void)snprintf(buffer, buffer_size, "%016llx", (unsigned long long)hash);
    free(edges);
    return HALA_OK;
}

hala_status_t hala_graph_store_compare(
    const hala_graph_store_t* lhs,
    const hala_graph_store_t* rhs,
    hala_graph_compare_t* out)
{
    hala_graph_hash_edge_t* lhs_edges = NULL;
    hala_graph_hash_edge_t* rhs_edges = NULL;
    int64_t lhs_count = 0;
    int64_t rhs_count = 0;
    int64_t i = 0;
    int64_t j = 0;
    hala_status_t st = HALA_OK;
    if (!lhs || !rhs || !out) {
        return HALA_ERR_NULL_PTR;
    }
    memset(out, 0, sizeof(*out));
    st = hala_graph_store_fingerprint(lhs, out->fingerprint_lhs, sizeof(out->fingerprint_lhs));
    if (st != HALA_OK) {
        return st;
    }
    st = hala_graph_store_fingerprint(rhs, out->fingerprint_rhs, sizeof(out->fingerprint_rhs));
    if (st != HALA_OK) {
        return st;
    }
    out->same_direction = (lhs->meta.directed == rhs->meta.directed);
    out->same_node_count = (lhs->node_count == rhs->node_count);
    out->compression_ratio_delta = lhs->compression_ratio - rhs->compression_ratio;
    st = hala_graph_freeze_collect_active_edges(lhs, &lhs_edges, &lhs_count);
    if (st != HALA_OK) {
        return st;
    }
    st = hala_graph_freeze_collect_active_edges(rhs, &rhs_edges, &rhs_count);
    if (st != HALA_OK) {
        free(lhs_edges);
        return st;
    }
    while (i < lhs_count && j < rhs_count) {
        int cmp = hala_graph_freeze_hash_edge_cmp(&lhs_edges[i], &rhs_edges[j]);
        if (cmp == 0) {
            out->weight_l1_delta += fabs(lhs_edges[i].weight - rhs_edges[j].weight);
            ++i;
            ++j;
        } else if (cmp < 0) {
            out->weight_l1_delta += fabs(lhs_edges[i].weight);
            ++i;
        } else {
            out->weight_l1_delta += fabs(rhs_edges[j].weight);
            ++j;
        }
    }
    while (i < lhs_count) {
        out->weight_l1_delta += fabs(lhs_edges[i].weight);
        ++i;
    }
    while (j < rhs_count) {
        out->weight_l1_delta += fabs(rhs_edges[j].weight);
        ++j;
    }
    out->same_edge_count = (lhs_count == rhs_count) &&
        (out->weight_l1_delta <= HALA_GRAPH_TOL) &&
        (strcmp(out->fingerprint_lhs, out->fingerprint_rhs) == 0);
    free(lhs_edges);
    free(rhs_edges);
    return HALA_OK;
}

static hala_status_t hala_graph_freeze_heap_push(
    hala_graph_heap_item_t** heap,
    int64_t* size,
    int64_t* capacity,
    double dist,
    int32_t node)
{
    int64_t index = 0;
    hala_graph_heap_item_t item;
    hala_graph_heap_item_t* grown = NULL;
    if (!heap || !size || !capacity) {
        return HALA_ERR_NULL_PTR;
    }
    if (*size >= *capacity) {
        int64_t new_capacity = (*capacity > 0) ? (*capacity * 2) : 32;
        if (new_capacity < *size + 1) {
            new_capacity = *size + 1;
        }
        grown = (hala_graph_heap_item_t*)realloc(*heap,
            (size_t)new_capacity * sizeof(**heap));
        if (!grown) {
            return HALA_ERR_ALLOC;
        }
        *heap = grown;
        *capacity = new_capacity;
    }
    index = (*size)++;
    item.dist = dist;
    item.node = node;
    (*heap)[index] = item;
    while (index > 0) {
        int64_t parent = (index - 1) / 2;
        hala_graph_heap_item_t tmp;
        if ((*heap)[parent].dist <= (*heap)[index].dist) {
            break;
        }
        tmp = (*heap)[parent];
        (*heap)[parent] = (*heap)[index];
        (*heap)[index] = tmp;
        index = parent;
    }
    return HALA_OK;
}

static hala_graph_heap_item_t hala_graph_freeze_heap_pop(
    hala_graph_heap_item_t* heap,
    int64_t* size)
{
    hala_graph_heap_item_t top = { DBL_MAX, -1 };
    int64_t index = 0;
    if (!heap || !size || *size <= 0) {
        return top;
    }
    top = heap[0];
    heap[0] = heap[--(*size)];
    while (1) {
        int64_t left = index * 2 + 1;
        int64_t right = left + 1;
        int64_t best = index;
        hala_graph_heap_item_t tmp;
        if (left < *size && heap[left].dist < heap[best].dist) {
            best = left;
        }
        if (right < *size && heap[right].dist < heap[best].dist) {
            best = right;
        }
        if (best == index) {
            break;
        }
        tmp = heap[index];
        heap[index] = heap[best];
        heap[best] = tmp;
        index = best;
    }
    return top;
}

static double hala_graph_freeze_compute_modularity(
    const hala_graph_store_t* store,
    const int32_t* membership,
    int32_t community_count)
{
    int32_t u = 0;
    int64_t e = 0;
    double* total = NULL;
    double* internal = NULL;
    double* degree = NULL;
    double total_degree = 0.0;
    double q = 0.0;
    if (!store || !membership || community_count <= 0 || store->meta.directed) {
        return 0.0;
    }
    total = (double*)calloc((size_t)community_count, sizeof(double));
    internal = (double*)calloc((size_t)community_count, sizeof(double));
    degree = (double*)calloc((size_t)store->node_count, sizeof(double));
    if (!total || !internal || !degree) {
        free(total);
        free(internal);
        free(degree);
        return 0.0;
    }
    if (store->csr_indptr && store->csr_weights) {
        for (u = 0; u < store->node_count; ++u) {
            int64_t idx = 0;
            for (idx = store->csr_indptr[u]; idx < store->csr_indptr[u + 1]; ++idx) {
                degree[u] += store->csr_weights[idx];
            }
            total[membership[u]] += degree[u];
            total_degree += degree[u];
        }
    }
    for (e = 0; e < store->edge_count; ++e) {
        if (!store->edges[e].active) {
            continue;
        }
        if (membership[store->edges[e].src] == membership[store->edges[e].dst]) {
            internal[membership[store->edges[e].src]] += 2.0 * store->edges[e].weight;
        }
    }
    if (total_degree > HALA_GRAPH_TOL) {
        int32_t c = 0;
        for (c = 0; c < community_count; ++c) {
            double a = total[c] / total_degree;
            q += internal[c] / total_degree - a * a;
        }
    }
    free(total);
    free(internal);
    free(degree);
    return q;
}

typedef struct {
    const hala_graph_store_t* store;
    int32_t* disc;
    int32_t* low;
    int32_t* stack;
    int32_t* on_stack;
    int32_t* membership;
    int32_t stack_top;
    int32_t timer;
    int32_t comp_count;
} hala_graph_tarjan_ctx_t;

static void hala_graph_freeze_tarjan_visit(
    hala_graph_tarjan_ctx_t* ctx,
    int32_t u)
{
    int64_t idx = 0;
    ctx->disc[u] = ctx->low[u] = ctx->timer++;
    ctx->stack[ctx->stack_top++] = u;
    ctx->on_stack[u] = 1;
    for (idx = ctx->store->csr_indptr[u]; idx < ctx->store->csr_indptr[u + 1]; ++idx) {
        int32_t v = (int32_t)ctx->store->csr_indices[idx];
        if (ctx->disc[v] == -1) {
            hala_graph_freeze_tarjan_visit(ctx, v);
            if (ctx->low[v] < ctx->low[u]) {
                ctx->low[u] = ctx->low[v];
            }
        } else if (ctx->on_stack[v] && ctx->disc[v] < ctx->low[u]) {
            ctx->low[u] = ctx->disc[v];
        }
    }
    if (ctx->low[u] == ctx->disc[u]) {
        while (ctx->stack_top > 0) {
            int32_t v = ctx->stack[--ctx->stack_top];
            ctx->on_stack[v] = 0;
            ctx->membership[v] = ctx->comp_count;
            if (v == u) {
                break;
            }
        }
        ++ctx->comp_count;
    }
}

static hala_status_t hala_graph_freeze_build_tarjan_scc(
    const hala_graph_store_t* store,
    int32_t* membership,
    int32_t* community_count)
{
    hala_graph_tarjan_ctx_t ctx;
    int32_t* disc = NULL;
    int32_t* low = NULL;
    int32_t* stack = NULL;
    int32_t* on_stack = NULL;
    int32_t node = 0;
    if (!store || !membership || !community_count) {
        return HALA_ERR_NULL_PTR;
    }
    disc = (int32_t*)malloc((size_t)store->node_count * sizeof(int32_t));
    low = (int32_t*)malloc((size_t)store->node_count * sizeof(int32_t));
    stack = (int32_t*)malloc((size_t)store->node_count * sizeof(int32_t));
    on_stack = (int32_t*)calloc((size_t)store->node_count, sizeof(int32_t));
    if (!disc || !low || !stack || !on_stack) {
        free(disc);
        free(low);
        free(stack);
        free(on_stack);
        return HALA_ERR_ALLOC;
    }
    for (node = 0; node < store->node_count; ++node) {
        disc[node] = -1;
        low[node] = -1;
        membership[node] = -1;
    }
    memset(&ctx, 0, sizeof(ctx));
    ctx.store = store;
    ctx.disc = disc;
    ctx.low = low;
    ctx.stack = stack;
    ctx.on_stack = on_stack;
    ctx.membership = membership;
    for (node = 0; node < store->node_count; ++node) {
        if (disc[node] == -1) {
            hala_graph_freeze_tarjan_visit(&ctx, node);
        }
    }
    *community_count = ctx.comp_count;
    free(disc);
    free(low);
    free(stack);
    free(on_stack);
    return HALA_OK;
}

typedef struct {
    const hala_graph_store_t* store;
    int32_t* disc;
    int32_t* low;
    int32_t* visited;
    int32_t* bridge_src;
    int32_t* bridge_dst;
    int32_t bridge_count;
    int32_t timer;
} hala_graph_bridge_ctx_t;

static void hala_graph_freeze_bridge_visit(
    hala_graph_bridge_ctx_t* ctx,
    int32_t u,
    int32_t parent)
{
    int64_t idx = 0;
    ctx->visited[u] = 1;
    ctx->disc[u] = ctx->low[u] = ++ctx->timer;
    for (idx = ctx->store->csr_indptr[u]; idx < ctx->store->csr_indptr[u + 1]; ++idx) {
        int32_t v = (int32_t)ctx->store->csr_indices[idx];
        if (v == parent) {
            continue;
        }
        if (!ctx->visited[v]) {
            hala_graph_freeze_bridge_visit(ctx, v, u);
            if (ctx->low[v] < ctx->low[u]) {
                ctx->low[u] = ctx->low[v];
            }
            if (ctx->low[v] > ctx->disc[u]) {
                ctx->bridge_src[ctx->bridge_count] = (u < v) ? u : v;
                ctx->bridge_dst[ctx->bridge_count] = (u < v) ? v : u;
                ++ctx->bridge_count;
            }
        } else if (ctx->disc[v] < ctx->low[u]) {
            ctx->low[u] = ctx->disc[v];
        }
    }
}

static hala_status_t hala_graph_freeze_build_bridges(
    const hala_graph_store_t* store,
    int32_t** bridge_src_out,
    int32_t** bridge_dst_out,
    int32_t* bridge_count_out)
{
    hala_graph_bridge_ctx_t ctx;
    int32_t* disc = NULL;
    int32_t* low = NULL;
    int32_t* visited = NULL;
    int32_t* bridge_src = NULL;
    int32_t* bridge_dst = NULL;
    int32_t node = 0;
    if (!store || !bridge_src_out || !bridge_dst_out || !bridge_count_out) {
        return HALA_ERR_NULL_PTR;
    }
    *bridge_src_out = NULL;
    *bridge_dst_out = NULL;
    *bridge_count_out = 0;
    if (store->meta.directed || store->node_count == 0) {
        return HALA_OK;
    }
    disc = (int32_t*)calloc((size_t)store->node_count, sizeof(int32_t));
    low = (int32_t*)calloc((size_t)store->node_count, sizeof(int32_t));
    visited = (int32_t*)calloc((size_t)store->node_count, sizeof(int32_t));
    bridge_src = (int32_t*)malloc((size_t)(store->active_edge_count + 1) * sizeof(int32_t));
    bridge_dst = (int32_t*)malloc((size_t)(store->active_edge_count + 1) * sizeof(int32_t));
    if (!disc || !low || !visited || !bridge_src || !bridge_dst) {
        free(disc);
        free(low);
        free(visited);
        free(bridge_src);
        free(bridge_dst);
        return HALA_ERR_ALLOC;
    }
    memset(&ctx, 0, sizeof(ctx));
    ctx.store = store;
    ctx.disc = disc;
    ctx.low = low;
    ctx.visited = visited;
    ctx.bridge_src = bridge_src;
    ctx.bridge_dst = bridge_dst;
    for (node = 0; node < store->node_count; ++node) {
        if (!visited[node]) {
            hala_graph_freeze_bridge_visit(&ctx, node, -1);
        }
    }
    *bridge_src_out = bridge_src;
    *bridge_dst_out = bridge_dst;
    *bridge_count_out = ctx.bridge_count;
    free(disc);
    free(low);
    free(visited);
    return HALA_OK;
}

static hala_status_t hala_graph_freeze_label_propagation(
    const hala_graph_store_t* store,
    int32_t* membership,
    int32_t* community_count,
    int64_t* iteration_count)
{
    int32_t node = 0;
    int32_t max_iter = 64;
    int32_t changed = 0;
    double* score = NULL;
    int32_t* touched = NULL;
    int32_t* remap = NULL;
    if (!store || !membership || !community_count || !iteration_count) {
        return HALA_ERR_NULL_PTR;
    }
    score = (double*)calloc((size_t)store->node_count, sizeof(double));
    touched = (int32_t*)malloc((size_t)store->node_count * sizeof(int32_t));
    remap = (int32_t*)malloc((size_t)store->node_count * sizeof(int32_t));
    if (!score || !touched || !remap) {
        free(score);
        free(touched);
        free(remap);
        return HALA_ERR_ALLOC;
    }
    for (node = 0; node < store->node_count; ++node) {
        membership[node] = node;
    }
    *iteration_count = 0;
    while (*iteration_count < max_iter) {
        ++(*iteration_count);
        changed = 0;
        for (node = 0; node < store->node_count; ++node) {
            int64_t idx = 0;
            int32_t touched_count = 0;
            int32_t best_label = membership[node];
            double best_score = -1.0;
            for (idx = store->csr_indptr[node]; idx < store->csr_indptr[node + 1]; ++idx) {
                int32_t v = (int32_t)store->csr_indices[idx];
                int32_t label = membership[v];
                if (score[label] == 0.0) {
                    touched[touched_count++] = label;
                }
                score[label] += store->csr_weights[idx];
            }
            if (touched_count > 0) {
                int32_t t = 0;
                for (t = 0; t < touched_count; ++t) {
                    int32_t label = touched[t];
                    double value = score[label];
                    if (value > best_score ||
                        (fabs(value - best_score) <= HALA_GRAPH_TOL && label < best_label)) {
                        best_score = value;
                        best_label = label;
                    }
                    score[label] = 0.0;
                }
                if (best_label != membership[node]) {
                    membership[node] = best_label;
                    changed = 1;
                }
            }
        }
        if (!changed) {
            break;
        }
    }
    for (node = 0; node < store->node_count; ++node) {
        remap[node] = -1;
    }
    *community_count = 0;
    for (node = 0; node < store->node_count; ++node) {
        int32_t label = membership[node];
        if (remap[label] == -1) {
            remap[label] = (*community_count)++;
        }
        membership[node] = remap[label];
    }
    free(score);
    free(touched);
    free(remap);
    return HALA_OK;
}

hala_status_t hala_graph_replay_init(
    hala_graph_replay_set_t* replay,
    const hala_graph_metadata_t* meta,
    int64_t event_capacity)
{
    if (!replay) {
        return HALA_ERR_NULL_PTR;
    }
    if (event_capacity < 0) {
        return HALA_ERR_INVALID_ARG;
    }
    memset(replay, 0, sizeof(*replay));
    if (meta) {
        replay->meta = *meta;
    } else {
        hala_graph_metadata_init(&replay->meta, HALA_GRAPH_OBJECT_REPLAY_SET);
    }
    replay->meta.object_kind = HALA_GRAPH_OBJECT_REPLAY_SET;
    replay->event_capacity = event_capacity;
    if (event_capacity > 0) {
        replay->events = (hala_graph_replay_event_t*)calloc((size_t)event_capacity,
            sizeof(hala_graph_replay_event_t));
        if (!replay->events) {
            hala_graph_replay_release(replay);
            return HALA_ERR_ALLOC;
        }
    }
    return HALA_OK;
}

void hala_graph_replay_release(hala_graph_replay_set_t* replay)
{
    if (!replay) {
        return;
    }
    hala_graph_freeze_release_diagnostics(&replay->diagnostics,
        &replay->diagnostic_count, &replay->diagnostic_capacity);
    free(replay->events);
    memset(replay, 0, sizeof(*replay));
}

hala_status_t hala_graph_replay_add_event(
    hala_graph_replay_set_t* replay,
    hala_graph_event_kind_t kind,
    int64_t timestamp_us,
    int32_t node,
    int32_t src,
    int32_t dst,
    double weight,
    int32_t field_index,
    const hala_graph_attr_value_t* value)
{
    hala_graph_replay_event_t* grown = NULL;
    if (!replay) {
        return HALA_ERR_NULL_PTR;
    }
    if (replay->event_count >= replay->event_capacity) {
        int64_t new_capacity = (replay->event_capacity > 0) ? replay->event_capacity * 2 : 8;
        grown = (hala_graph_replay_event_t*)realloc(replay->events,
            (size_t)new_capacity * sizeof(hala_graph_replay_event_t));
        if (!grown) {
            return HALA_ERR_ALLOC;
        }
        memset(grown + replay->event_capacity, 0,
            (size_t)(new_capacity - replay->event_capacity) * sizeof(hala_graph_replay_event_t));
        replay->events = grown;
        replay->event_capacity = new_capacity;
    }
    replay->events[replay->event_count].kind = kind;
    replay->events[replay->event_count].timestamp_us = timestamp_us;
    replay->events[replay->event_count].node = node;
    replay->events[replay->event_count].src = src;
    replay->events[replay->event_count].dst = dst;
    replay->events[replay->event_count].weight = weight;
    replay->events[replay->event_count].field_index = field_index;
    if (value) {
        replay->events[replay->event_count].value = *value;
    } else {
        hala_graph_freeze_zero_attr_value(&replay->events[replay->event_count].value,
            HALA_GRAPH_ATTR_EMPTY);
    }
    ++replay->event_count;
    return HALA_OK;
}

hala_status_t hala_graph_replay_set_result_metadata(
    hala_graph_replay_set_t* replay,
    const hala_graph_metadata_t* meta)
{
    if (!replay || !meta) {
        return HALA_ERR_NULL_PTR;
    }
    replay->result_meta = *meta;
    replay->result_meta.object_kind = HALA_GRAPH_OBJECT_WAREHOUSE;
    return HALA_OK;
}

static int hala_graph_freeze_replay_is_full_apply(
    const hala_graph_replay_set_t* replay,
    int64_t upto_timestamp_us)
{
    int64_t i = 0;
    int64_t max_timestamp_us = -1;
    if (!replay || replay->event_count <= 0) {
        return 1;
    }
    if (upto_timestamp_us < 0) {
        return 1;
    }
    for (i = 0; i < replay->event_count; ++i) {
        if (replay->events[i].timestamp_us > max_timestamp_us) {
            max_timestamp_us = replay->events[i].timestamp_us;
        }
    }
    return upto_timestamp_us >= max_timestamp_us;
}

hala_status_t hala_graph_replay_apply(
    const hala_graph_replay_set_t* replay,
    hala_graph_store_t* store,
    int64_t upto_timestamp_us)
{
    int64_t i = 0;
    int full_apply = 0;
    char base_object_id[HALA_GRAPH_ID_MAX];
    hala_status_t st = HALA_OK;
    if (!replay || !store) {
        return HALA_ERR_NULL_PTR;
    }
    memset(base_object_id, 0, sizeof(base_object_id));
    hala_graph_freeze_copy_text(base_object_id, sizeof(base_object_id), store->meta.object_id);
    for (i = 0; i < replay->event_count; ++i) {
        int64_t edge_index = -1;
        const hala_graph_replay_event_t* event = &replay->events[i];
        if (upto_timestamp_us >= 0 && event->timestamp_us > upto_timestamp_us) {
            continue;
        }
        switch (event->kind) {
            case HALA_GRAPH_EVENT_ADD_EDGE:
                st = hala_graph_store_add_edge(store, event->src, event->dst,
                    event->weight, event->timestamp_us, event->timestamp_us, &edge_index);
                if (st != HALA_OK) {
                    return st;
                }
                break;
            case HALA_GRAPH_EVENT_REMOVE_EDGE:
                edge_index = hala_graph_freeze_find_edge_index(store, event->src, event->dst);
                if (edge_index >= 0) {
                    store->edges[edge_index].active = 0;
                    store->edges[edge_index].time_end = event->timestamp_us;
                }
                break;
            case HALA_GRAPH_EVENT_UPDATE_EDGE_WEIGHT:
                edge_index = hala_graph_freeze_find_edge_index(store, event->src, event->dst);
                if (edge_index < 0) {
                    return HALA_ERR_INDEX;
                }
                store->edges[edge_index].weight = event->weight;
                store->edges[edge_index].time_end = event->timestamp_us;
                break;
            case HALA_GRAPH_EVENT_SET_NODE_ATTR:
                st = hala_graph_freeze_assign_attr_value(&store->node_attrs,
                    event->node, event->field_index, &event->value);
                if (st != HALA_OK) {
                    return st;
                }
                break;
            case HALA_GRAPH_EVENT_SET_EDGE_ATTR:
                edge_index = hala_graph_freeze_find_edge_index(store, event->src, event->dst);
                if (edge_index < 0) {
                    return HALA_ERR_INDEX;
                }
                st = hala_graph_freeze_assign_attr_value(&store->edge_attrs,
                    edge_index, event->field_index, &event->value);
                if (st != HALA_OK) {
                    return st;
                }
                store->edges[edge_index].time_end = event->timestamp_us;
                break;
            default:
                return HALA_ERR_INVALID_ARG;
        }
    }
    st = hala_graph_store_finalize(store);
    full_apply = hala_graph_freeze_replay_is_full_apply(replay, upto_timestamp_us);
    if (st == HALA_OK && full_apply && replay->result_meta.object_id[0] != '\0') {
        store->meta = replay->result_meta;
        (void)hala_graph_version_trace_append(&store->trace, "replay_applied",
            base_object_id, store->meta.object_id,
            "dynamic replay applied to produce the replayed warehouse");
    }
    if (st == HALA_OK) {
        (void)hala_graph_freeze_push_diagnostic(&store->diagnostics, &store->diagnostic_count,
            &store->diagnostic_capacity, HALA_OK, "replay", "applied",
            "replay applied and store finalized", upto_timestamp_us, -1, -1);
    }
    return st;
}

hala_status_t hala_graph_path_task_init(
    hala_graph_path_task_t* task,
    const hala_graph_metadata_t* meta,
    hala_graph_path_algorithm_t algorithm)
{
    if (!task) {
        return HALA_ERR_NULL_PTR;
    }
    memset(task, 0, sizeof(*task));
    if (meta) {
        task->meta = *meta;
    } else {
        hala_graph_metadata_init(&task->meta, HALA_GRAPH_OBJECT_PATH_TASK);
    }
    task->meta.object_kind = HALA_GRAPH_OBJECT_PATH_TASK;
    task->algorithm = algorithm;
    task->status = HALA_OK;
    hala_graph_freeze_copy_text(task->benchmark_group,
        sizeof(task->benchmark_group), "graph_path_runtime");
    hala_graph_freeze_clear_execution_chain(&task->execution_chain_count,
        task->execution_chain);
    return HALA_OK;
}

void hala_graph_path_task_release(hala_graph_path_task_t* task)
{
    if (!task) {
        return;
    }
    hala_graph_freeze_release_diagnostics(&task->diagnostics,
        &task->diagnostic_count, &task->diagnostic_capacity);
    free(task->sources);
    free(task->distances);
    free(task->parents);
    memset(task, 0, sizeof(*task));
}

hala_status_t hala_graph_path_task_run(
    hala_graph_path_task_t* task,
    const hala_graph_store_t* store,
    const int32_t* sources,
    int32_t source_count,
    int32_t target)
{
    int32_t node = 0;
    hala_status_t st = HALA_OK;
    if (!task || !store || !sources) {
        return HALA_ERR_NULL_PTR;
    }
    if (source_count <= 0 || target >= store->node_count || target < -1) {
        return HALA_ERR_INVALID_ARG;
    }
    free(task->sources);
    free(task->distances);
    free(task->parents);
    task->sources = (int32_t*)malloc((size_t)source_count * sizeof(int32_t));
    task->distances = (double*)malloc((size_t)store->node_count * sizeof(double));
    task->parents = (int32_t*)malloc((size_t)store->node_count * sizeof(int32_t));
    if (!task->sources || !task->distances || !task->parents) {
        return HALA_ERR_ALLOC;
    }
    memcpy(task->sources, sources, (size_t)source_count * sizeof(int32_t));
    task->source_count = source_count;
    task->target = target;
    task->push_count = 0;
    task->pop_count = 0;
    task->relax_count = 0;
    for (node = 0; node < store->node_count; ++node) {
        task->distances[node] = DBL_MAX;
        task->parents[node] = -1;
    }
    for (node = 0; node < source_count; ++node) {
        if (sources[node] < 0 || sources[node] >= store->node_count) {
            return HALA_ERR_INDEX;
        }
    }
    if (!store->csr_indptr) {
        return (hala_status_t)HALA_ERR_STATE;
    }
    if (task->algorithm == HALA_GRAPH_PATH_BFS) {
        int32_t* queue = (int32_t*)malloc((size_t)store->node_count * sizeof(int32_t));
        int32_t front = 0;
        int32_t back = 0;
        if (!queue) {
            return HALA_ERR_ALLOC;
        }
        for (node = 0; node < source_count; ++node) {
            task->distances[sources[node]] = 0.0;
            task->parents[sources[node]] = -1;
            queue[back++] = sources[node];
            ++task->push_count;
        }
        while (front < back) {
            int32_t u = queue[front++];
            int64_t idx = 0;
            ++task->pop_count;
            if (target >= 0 && u == target) {
                break;
            }
            for (idx = store->csr_indptr[u]; idx < store->csr_indptr[u + 1]; ++idx) {
                int32_t v = (int32_t)store->csr_indices[idx];
                if (task->distances[v] == DBL_MAX) {
                    task->distances[v] = task->distances[u] + 1.0;
                    task->parents[v] = u;
                    queue[back++] = v;
                    ++task->push_count;
                    ++task->relax_count;
                }
            }
        }
        free(queue);
    } else {
        hala_graph_heap_item_t* heap = NULL;
        int64_t heap_size = 0;
        int64_t heap_capacity = 0;
        if (hala_graph_freeze_has_negative_edge(store)) {
            (void)hala_graph_freeze_push_diagnostic(&task->diagnostics,
                &task->diagnostic_count, &task->diagnostic_capacity,
                (hala_status_t)HALA_ERR_NUMERICAL, "path", "negative_weight",
                "negative weight edge blocks dijkstra family task", 0, -1, -1);
            return (hala_status_t)HALA_ERR_NUMERICAL;
        }
        for (node = 0; node < source_count; ++node) {
            task->distances[sources[node]] = 0.0;
            st = hala_graph_freeze_heap_push(&heap, &heap_size, &heap_capacity,
                0.0, sources[node]);
            if (st != HALA_OK) {
                free(heap);
                return st;
            }
            ++task->push_count;
        }
        while (heap_size > 0) {
            hala_graph_heap_item_t item = hala_graph_freeze_heap_pop(heap, &heap_size);
            int64_t idx = 0;
            int32_t u = item.node;
            ++task->pop_count;
            if (u < 0 || item.dist > task->distances[u] + HALA_GRAPH_TOL) {
                continue;
            }
            if (target >= 0 && u == target) {
                break;
            }
            for (idx = store->csr_indptr[u]; idx < store->csr_indptr[u + 1]; ++idx) {
                int32_t v = (int32_t)store->csr_indices[idx];
                double nd = task->distances[u] + store->csr_weights[idx];
                if (nd + HALA_GRAPH_TOL < task->distances[v]) {
                    task->distances[v] = nd;
                    task->parents[v] = u;
                    st = hala_graph_freeze_heap_push(&heap, &heap_size, &heap_capacity, nd, v);
                    if (st != HALA_OK) {
                        free(heap);
                        return st;
                    }
                    ++task->push_count;
                    ++task->relax_count;
                }
            }
        }
        free(heap);
    }
    task->status = HALA_OK;
    (void)hala_graph_freeze_push_diagnostic(&task->diagnostics,
        &task->diagnostic_count, &task->diagnostic_capacity,
        HALA_OK, "path", "completed",
        "path task completed with stable counters", 0, target, -1);
    return HALA_OK;
}

static hala_status_t hala_graph_freeze_flow_add_arc(
    int32_t* head,
    hala_graph_flow_arc_t* arcs,
    int32_t max_arc_count,
    int32_t* arc_count,
    int32_t src,
    int32_t dst,
    double cap)
{
    int32_t forward = 0;
    int32_t reverse = 0;
    if (!head || !arcs || !arc_count) {
        return HALA_ERR_NULL_PTR;
    }
    if (*arc_count > max_arc_count - 2) {
        return (hala_status_t)HALA_ERR_RESOURCE;
    }
    forward = *arc_count;
    reverse = forward + 1;
    arcs[forward].to = dst;
    arcs[forward].rev = reverse;
    arcs[forward].next = head[src];
    arcs[forward].cap = cap;
    head[src] = forward;
    arcs[reverse].to = src;
    arcs[reverse].rev = forward;
    arcs[reverse].next = head[dst];
    arcs[reverse].cap = 0.0;
    head[dst] = reverse;
    *arc_count += 2;
    return HALA_OK;
}

static int hala_graph_freeze_flow_bfs(
    hala_graph_flow_benchmark_t* benchmark,
    const int32_t* head,
    const hala_graph_flow_arc_t* arcs,
    int32_t node_count,
    int32_t source,
    int32_t sink,
    int32_t* parent_arc,
    int32_t* queue)
{
    int32_t front = 0;
    int32_t back = 0;
    int32_t node = 0;
    if (!benchmark || !head || !arcs || !parent_arc || !queue) {
        return 0;
    }
    for (node = 0; node < node_count; ++node) {
        parent_arc[node] = -1;
    }
    parent_arc[source] = -2;
    queue[back++] = source;
    ++benchmark->push_count;
    while (front < back) {
        int32_t u = queue[front++];
        int32_t arc = 0;
        ++benchmark->pop_count;
        if (u == sink) {
            return 1;
        }
        for (arc = head[u]; arc >= 0; arc = arcs[arc].next) {
            int32_t v = arcs[arc].to;
            if (parent_arc[v] >= 0 || v == source || arcs[arc].cap <= HALA_GRAPH_TOL) {
                continue;
            }
            parent_arc[v] = arc;
            queue[back++] = v;
            ++benchmark->push_count;
            ++benchmark->relax_count;
            if (v == sink) {
                return 1;
            }
        }
    }
    return 0;
}

hala_status_t hala_graph_flow_benchmark_init(
    hala_graph_flow_benchmark_t* benchmark,
    const hala_graph_metadata_t* meta,
    hala_graph_flow_algorithm_t algorithm)
{
    if (!benchmark) {
        return HALA_ERR_NULL_PTR;
    }
    memset(benchmark, 0, sizeof(*benchmark));
    if (meta) {
        benchmark->meta = *meta;
    } else {
        hala_graph_metadata_init(&benchmark->meta, HALA_GRAPH_OBJECT_FLOW_BENCHMARK);
    }
    benchmark->meta.object_kind = HALA_GRAPH_OBJECT_FLOW_BENCHMARK;
    benchmark->algorithm = algorithm;
    benchmark->status = HALA_OK;
    hala_graph_freeze_copy_text(benchmark->benchmark_group,
        sizeof(benchmark->benchmark_group), "graph_flow_runtime");
    hala_graph_freeze_clear_execution_chain(&benchmark->execution_chain_count,
        benchmark->execution_chain);
    return HALA_OK;
}

void hala_graph_flow_benchmark_release(
    hala_graph_flow_benchmark_t* benchmark)
{
    if (!benchmark) {
        return;
    }
    hala_graph_freeze_release_diagnostics(&benchmark->diagnostics,
        &benchmark->diagnostic_count, &benchmark->diagnostic_capacity);
    free(benchmark->source_partition_nodes);
    free(benchmark->sink_partition_nodes);
    memset(benchmark, 0, sizeof(*benchmark));
}

hala_status_t hala_graph_flow_benchmark_run(
    hala_graph_flow_benchmark_t* benchmark,
    const hala_graph_store_t* store,
    int32_t source,
    int32_t sink)
{
    int32_t* head = NULL;
    int32_t* parent_arc = NULL;
    int32_t* queue = NULL;
    int32_t arc_count = 0;
    int32_t max_arc_count = 0;
    int32_t i = 0;
    int32_t node = 0;
    int32_t source_partition_count = 0;
    int32_t sink_partition_count = 0;
    int64_t active_edge_count = 0;
    double total_flow = 0.0;
    hala_graph_flow_arc_t* arcs = NULL;
    hala_status_t st = HALA_OK;
    if (!benchmark || !store) {
        return HALA_ERR_NULL_PTR;
    }
    if (source < 0 || sink < 0 || source >= store->node_count || sink >= store->node_count) {
        return HALA_ERR_INDEX;
    }
    hala_graph_freeze_release_diagnostics(&benchmark->diagnostics,
        &benchmark->diagnostic_count, &benchmark->diagnostic_capacity);
    free(benchmark->source_partition_nodes);
    free(benchmark->sink_partition_nodes);
    benchmark->source_partition_nodes = NULL;
    benchmark->sink_partition_nodes = NULL;
    benchmark->source_partition_count = 0;
    benchmark->sink_partition_count = 0;
    benchmark->source = source;
    benchmark->sink = sink;
    benchmark->max_flow_value = 0.0;
    benchmark->min_cut_value = 0.0;
    benchmark->push_count = 0;
    benchmark->pop_count = 0;
    benchmark->relax_count = 0;
    benchmark->augment_count = 0;
    benchmark->status = HALA_OK;
    if (benchmark->algorithm != HALA_GRAPH_FLOW_EDMONDS_KARP) {
        return HALA_ERR_NOT_IMPLEMENTED;
    }
    if (store->node_count <= 0) {
        return (hala_status_t)HALA_ERR_STATE;
    }
    active_edge_count = hala_graph_freeze_count_active_edges(store);
    if (active_edge_count > (INT32_MAX / (store->meta.directed ? 2 : 4))) {
        return (hala_status_t)HALA_ERR_RESOURCE;
    }
    max_arc_count = (int32_t)active_edge_count * (store->meta.directed ? 2 : 4);
    head = (int32_t*)malloc((size_t)store->node_count * sizeof(int32_t));
    parent_arc = (int32_t*)malloc((size_t)store->node_count * sizeof(int32_t));
    queue = (int32_t*)malloc((size_t)store->node_count * sizeof(int32_t));
    benchmark->source_partition_nodes =
        (int32_t*)malloc((size_t)store->node_count * sizeof(int32_t));
    benchmark->sink_partition_nodes =
        (int32_t*)malloc((size_t)store->node_count * sizeof(int32_t));
    if (!head || !parent_arc || !queue ||
        !benchmark->source_partition_nodes || !benchmark->sink_partition_nodes) {
        st = HALA_ERR_ALLOC;
        goto cleanup;
    }
    for (node = 0; node < store->node_count; ++node) {
        head[node] = -1;
    }
    if (max_arc_count > 0) {
        arcs = (hala_graph_flow_arc_t*)malloc((size_t)max_arc_count * sizeof(*arcs));
        if (!arcs) {
            st = HALA_ERR_ALLOC;
            goto cleanup;
        }
    }
    for (i = 0; i < store->edge_count; ++i) {
        const hala_graph_edge_record_t* edge = &store->edges[i];
        if (!edge->active) {
            continue;
        }
        if (!isfinite(edge->weight) || edge->weight < -HALA_GRAPH_TOL) {
            (void)hala_graph_freeze_push_diagnostic(&benchmark->diagnostics,
                &benchmark->diagnostic_count, &benchmark->diagnostic_capacity,
                (hala_status_t)HALA_ERR_NUMERICAL, "flow", "invalid_capacity",
                "active edge weight must be finite and non-negative for flow benchmark",
                edge->time_begin, edge->src, edge->dst);
            st = (hala_status_t)HALA_ERR_NUMERICAL;
            goto cleanup;
        }
        if (edge->weight <= HALA_GRAPH_TOL) {
            continue;
        }
        st = hala_graph_freeze_flow_add_arc(head, arcs, max_arc_count, &arc_count,
            edge->src, edge->dst, edge->weight);
        if (st != HALA_OK) {
            goto cleanup;
        }
        if (!store->meta.directed) {
            st = hala_graph_freeze_flow_add_arc(head, arcs, max_arc_count, &arc_count,
                edge->dst, edge->src, edge->weight);
            if (st != HALA_OK) {
                goto cleanup;
            }
        }
    }
    if (source != sink) {
        while (hala_graph_freeze_flow_bfs(benchmark, head, arcs, store->node_count,
            source, sink, parent_arc, queue)) {
            double bottleneck = DBL_MAX;
            int32_t v = sink;
            while (v != source) {
                int32_t arc = parent_arc[v];
                if (arc < 0) {
                    st = (hala_status_t)HALA_ERR_INTERNAL;
                    goto cleanup;
                }
                if (arcs[arc].cap < bottleneck) {
                    bottleneck = arcs[arc].cap;
                }
                v = arcs[arcs[arc].rev].to;
            }
            v = sink;
            while (v != source) {
                int32_t arc = parent_arc[v];
                int32_t u = 0;
                if (arc < 0) {
                    st = (hala_status_t)HALA_ERR_INTERNAL;
                    goto cleanup;
                }
                u = arcs[arcs[arc].rev].to;
                arcs[arc].cap -= bottleneck;
                arcs[arcs[arc].rev].cap += bottleneck;
                v = u;
            }
            total_flow += bottleneck;
            ++benchmark->augment_count;
        }
    }
    for (node = 0; node < store->node_count; ++node) {
        parent_arc[node] = -1;
    }
    {
        int32_t front = 0;
        int32_t back = 0;
        parent_arc[source] = -2;
        queue[back++] = source;
        while (front < back) {
            int32_t u = queue[front++];
            int32_t arc = 0;
            for (arc = head[u]; arc >= 0; arc = arcs ? arcs[arc].next : -1) {
                int32_t v = arcs[arc].to;
                if (parent_arc[v] >= 0 || v == source || arcs[arc].cap <= HALA_GRAPH_TOL) {
                    continue;
                }
                parent_arc[v] = arc;
                queue[back++] = v;
            }
        }
    }
    for (node = 0; node < store->node_count; ++node) {
        if (node == source || parent_arc[node] >= 0) {
            benchmark->source_partition_nodes[source_partition_count++] = node;
        } else {
            benchmark->sink_partition_nodes[sink_partition_count++] = node;
        }
    }
    benchmark->source_partition_count = source_partition_count;
    benchmark->sink_partition_count = sink_partition_count;
    benchmark->max_flow_value = total_flow;
    benchmark->min_cut_value = total_flow;
    benchmark->status = HALA_OK;
    (void)hala_graph_freeze_push_diagnostic(&benchmark->diagnostics,
        &benchmark->diagnostic_count, &benchmark->diagnostic_capacity,
        HALA_OK, "flow", "completed",
        "max-flow/min-cut benchmark completed with shared path-chain counters",
        0, source, sink);

cleanup:
    if (st != HALA_OK) {
        benchmark->status = st;
    }
    free(head);
    free(parent_arc);
    free(queue);
    free(arcs);
    if (st != HALA_OK) {
        free(benchmark->source_partition_nodes);
        free(benchmark->sink_partition_nodes);
        benchmark->source_partition_nodes = NULL;
        benchmark->sink_partition_nodes = NULL;
        benchmark->source_partition_count = 0;
        benchmark->sink_partition_count = 0;
        benchmark->max_flow_value = 0.0;
        benchmark->min_cut_value = 0.0;
    }
    return st;
}

hala_status_t hala_graph_community_report_init(
    hala_graph_community_report_t* report,
    const hala_graph_metadata_t* meta,
    hala_graph_community_algorithm_t algorithm)
{
    if (!report) {
        return HALA_ERR_NULL_PTR;
    }
    memset(report, 0, sizeof(*report));
    if (meta) {
        report->meta = *meta;
    } else {
        hala_graph_metadata_init(&report->meta, HALA_GRAPH_OBJECT_COMMUNITY_REPORT);
    }
    report->meta.object_kind = HALA_GRAPH_OBJECT_COMMUNITY_REPORT;
    report->algorithm = algorithm;
    report->status = HALA_OK;
    return HALA_OK;
}

void hala_graph_community_report_release(
    hala_graph_community_report_t* report)
{
    if (!report) {
        return;
    }
    hala_graph_freeze_release_diagnostics(&report->diagnostics,
        &report->diagnostic_count, &report->diagnostic_capacity);
    free(report->membership);
    free(report->bridge_src);
    free(report->bridge_dst);
    memset(report, 0, sizeof(*report));
}

hala_status_t hala_graph_community_report_run(
    hala_graph_community_report_t* report,
    const hala_graph_store_t* store)
{
    hala_status_t st = HALA_OK;
    if (!report || !store) {
        return HALA_ERR_NULL_PTR;
    }
    hala_graph_freeze_release_diagnostics(&report->diagnostics,
        &report->diagnostic_count, &report->diagnostic_capacity);
    free(report->membership);
    free(report->bridge_src);
    free(report->bridge_dst);
    report->membership = NULL;
    report->bridge_src = NULL;
    report->bridge_dst = NULL;
    report->community_count = 0;
    report->scc_count = 0;
    report->bridge_count = 0;
    report->modularity = 0.0;
    report->iteration_count = 0;
    report->status = HALA_OK;
    report->node_count = store->node_count;
    if (store->node_count > 0) {
        report->membership = (int32_t*)malloc((size_t)store->node_count * sizeof(int32_t));
        if (!report->membership) {
            st = HALA_ERR_ALLOC;
            goto cleanup;
        }
    }
    if (store->meta.directed || report->algorithm == HALA_GRAPH_COMMUNITY_SCC) {
        st = hala_graph_freeze_build_tarjan_scc(store, report->membership, &report->community_count);
        if (st != HALA_OK) {
            goto cleanup;
        }
        report->scc_count = report->community_count;
        report->modularity = 0.0;
        report->iteration_count = 1;
    } else {
        st = hala_graph_freeze_label_propagation(store, report->membership,
            &report->community_count, &report->iteration_count);
        if (st != HALA_OK) {
            goto cleanup;
        }
        report->scc_count = 0;
        report->modularity = hala_graph_freeze_compute_modularity(store,
            report->membership, report->community_count);
        st = hala_graph_freeze_build_bridges(store, &report->bridge_src,
            &report->bridge_dst, &report->bridge_count);
        if (st != HALA_OK) {
            goto cleanup;
        }
    }
    report->status = HALA_OK;
    (void)hala_graph_freeze_push_diagnostic(&report->diagnostics,
        &report->diagnostic_count, &report->diagnostic_capacity,
        HALA_OK, "community", "completed",
        "community report generated", 0, -1, -1);
cleanup:
    if (st != HALA_OK) {
        report->status = st;
        free(report->membership);
        free(report->bridge_src);
        free(report->bridge_dst);
        report->membership = NULL;
        report->bridge_src = NULL;
        report->bridge_dst = NULL;
        report->community_count = 0;
        report->scc_count = 0;
        report->bridge_count = 0;
        report->modularity = 0.0;
        report->iteration_count = 0;
    }
    return st;
}

int32_t hala_graph_freeze_contract_count(void)
{
    return (int32_t)(sizeof(hala_graph_freeze_contracts) /
        sizeof(hala_graph_freeze_contracts[0]));
}

const hala_graph_capability_contract_t* hala_graph_freeze_contract_at(
    int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_contract_count()) {
        return NULL;
    }
    return &hala_graph_freeze_contracts[index];
}

const hala_graph_acceptance_threshold_t* hala_graph_freeze_thresholds(void)
{
    return &hala_graph_freeze_thresholds_v1;
}

const char* hala_graph_freeze_packet_id(void)
{
    return hala_graph_freeze_packet_id_v1;
}

const char* hala_graph_freeze_stage_name(void)
{
    return hala_graph_freeze_stage_v1;
}

const char* hala_graph_freeze_version_semantics(void)
{
    return hala_graph_freeze_version_v1;
}

int32_t hala_graph_freeze_public_capability_count(void)
{
    return HALA_GRAPH_COUNT_OF(hala_graph_freeze_public_capabilities_v1);
}

const char* hala_graph_freeze_public_capability_at(int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_public_capability_count()) {
        return NULL;
    }
    return hala_graph_freeze_public_capabilities_v1[index];
}

int32_t hala_graph_freeze_internal_capability_count(void)
{
    return HALA_GRAPH_COUNT_OF(hala_graph_freeze_internal_capabilities_v1);
}

const char* hala_graph_freeze_internal_capability_at(int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_internal_capability_count()) {
        return NULL;
    }
    return hala_graph_freeze_internal_capabilities_v1[index];
}

int32_t hala_graph_freeze_workflow_count(void)
{
    return HALA_GRAPH_COUNT_OF(hala_graph_freeze_workflows_v1);
}

const hala_graph_workflow_lane_t* hala_graph_freeze_workflow_at(int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_workflow_count()) {
        return NULL;
    }
    return &hala_graph_freeze_workflows_v1[index];
}

int32_t hala_graph_freeze_alignment_count(void)
{
    return HALA_GRAPH_COUNT_OF(hala_graph_freeze_alignment_v1);
}

const hala_graph_text_entry_t* hala_graph_freeze_alignment_at(int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_alignment_count()) {
        return NULL;
    }
    return &hala_graph_freeze_alignment_v1[index];
}

int32_t hala_graph_freeze_formal_object_count(void)
{
    return HALA_GRAPH_COUNT_OF(hala_graph_freeze_formal_objects_v1);
}

const hala_graph_formal_object_t* hala_graph_freeze_formal_object_at(int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_formal_object_count()) {
        return NULL;
    }
    return &hala_graph_freeze_formal_objects_v1[index];
}

const hala_graph_formal_object_t* hala_graph_freeze_formal_object_by_id(
    const char* object_id)
{
    return hala_graph_freeze_find_formal_object(object_id);
}

int32_t hala_graph_freeze_formal_object_count_for_kind(
    hala_graph_object_kind_t object_kind)
{
    return hala_graph_freeze_count_formal_objects_for_kind(object_kind);
}

const hala_graph_formal_object_t* hala_graph_freeze_formal_object_for_kind_at(
    hala_graph_object_kind_t object_kind,
    int32_t index)
{
    return hala_graph_freeze_formal_object_nth_for_kind(object_kind, index);
}

int32_t hala_graph_freeze_acceptance_case_count(void)
{
    return HALA_GRAPH_COUNT_OF(hala_graph_freeze_acceptance_cases_v1);
}

const hala_graph_acceptance_case_t* hala_graph_freeze_acceptance_case_at(int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_acceptance_case_count()) {
        return NULL;
    }
    return &hala_graph_freeze_acceptance_cases_v1[index];
}

int32_t hala_graph_freeze_bridge_plan_count(void)
{
    return HALA_GRAPH_COUNT_OF(hala_graph_freeze_bridge_plans_v1);
}

const hala_graph_bridge_plan_t* hala_graph_freeze_bridge_plan_at(int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_bridge_plan_count()) {
        return NULL;
    }
    return &hala_graph_freeze_bridge_plans_v1[index];
}

int32_t hala_graph_freeze_template_asset_count(void)
{
    return HALA_GRAPH_COUNT_OF(hala_graph_freeze_template_assets_v1);
}

const hala_graph_template_asset_t* hala_graph_freeze_template_asset_at(int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_template_asset_count()) {
        return NULL;
    }
    return &hala_graph_freeze_template_assets_v1[index];
}

int32_t hala_graph_freeze_stage_deliverable_count(void)
{
    return HALA_GRAPH_COUNT_OF(hala_graph_freeze_stage_deliverables_v1);
}

const hala_graph_stage_deliverable_t* hala_graph_freeze_stage_deliverable_at(
    int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_stage_deliverable_count()) {
        return NULL;
    }
    return &hala_graph_freeze_stage_deliverables_v1[index];
}

int32_t hala_graph_freeze_stage_checklist_count(void)
{
    return HALA_GRAPH_COUNT_OF(hala_graph_freeze_stage_checklist_v1);
}

const hala_graph_stage_checklist_t* hala_graph_freeze_stage_checklist_at(int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_stage_checklist_count()) {
        return NULL;
    }
    return &hala_graph_freeze_stage_checklist_v1[index];
}

int32_t hala_graph_freeze_table_contract_count(void)
{
    return HALA_GRAPH_COUNT_OF(hala_graph_freeze_table_contracts_v1);
}

const hala_graph_table_contract_t* hala_graph_freeze_table_contract_at(int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_table_contract_count()) {
        return NULL;
    }
    return &hala_graph_freeze_table_contracts_v1[index];
}

const hala_graph_table_contract_t* hala_graph_freeze_table_contract_by_id(
    const char* contract_id)
{
    return hala_graph_freeze_find_table_contract_by_id(contract_id);
}

const hala_graph_table_contract_t* hala_graph_freeze_table_contract_for_warehouse(
    const char* object_id,
    const char* table_role)
{
    if (!hala_graph_freeze_is_warehouse_object_id(object_id)) {
        return NULL;
    }
    return hala_graph_freeze_find_table_contract(object_id, table_role);
}

hala_status_t hala_graph_freeze_table_contracts_for_warehouse(
    const char* object_id,
    const hala_graph_table_contract_t** contracts,
    int32_t contract_capacity,
    int32_t* contract_count)
{
    return hala_graph_freeze_collect_table_contract_matches(
        object_id,
        hala_graph_freeze_table_contract_matches_object,
        contracts,
        contract_capacity,
        contract_count);
}

int32_t hala_graph_freeze_table_contracts_ready_for_warehouse(
    const char* object_id)
{
    hala_graph_store_t store;
    hala_status_t st = HALA_OK;
    int32_t ready = 0;
    if (!object_id || object_id[0] == '\0' ||
        !hala_graph_freeze_is_warehouse_object_id(object_id)) {
        return 0;
    }
    memset(&store, 0, sizeof(store));
    st = hala_graph_freeze_build_workspace_store(object_id, &store);
    if (st == HALA_OK &&
        hala_graph_freeze_table_contract_ready(
            object_id,
            &store.node_attrs,
            &store.edge_attrs) + HALA_GRAPH_TOL >= 1.0) {
        ready = 1;
    }
    hala_graph_store_release(&store);
    return ready;
}

int32_t hala_graph_freeze_public_sample_count(void)
{
    return HALA_GRAPH_COUNT_OF(hala_graph_freeze_public_samples_v1);
}

const hala_graph_public_sample_t* hala_graph_freeze_public_sample_at(int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_public_sample_count()) {
        return NULL;
    }
    return &hala_graph_freeze_public_samples_v1[index];
}

const hala_graph_public_sample_t* hala_graph_freeze_public_sample_by_id(
    const char* sample_id)
{
    return hala_graph_freeze_find_public_sample(sample_id);
}

const hala_graph_formal_object_t* hala_graph_freeze_public_sample_formal_object_at(
    const char* sample_id,
    int32_t index)
{
    const hala_graph_public_sample_t* sample =
        hala_graph_freeze_find_public_sample(sample_id);
    const hala_graph_formal_object_t* object = NULL;
    const char* artifact_kind = NULL;

    if (!sample || index < 0 || index >= sample->object_count) {
        return NULL;
    }

    object = hala_graph_freeze_find_formal_object(sample->object_ids[index]);
    if (!object) {
        return NULL;
    }

    artifact_kind = hala_graph_freeze_object_kind_artifact(object->object_kind);
    if (!artifact_kind ||
        !hala_graph_freeze_name_list_contains(
            artifact_kind,
            sample->package_kind_count,
            sample->package_kinds)) {
        return NULL;
    }

    return object;
}

const hala_graph_asset_entry_t* hala_graph_freeze_public_sample_asset_entry_at(
    const char* sample_id,
    int32_t index)
{
    const hala_graph_formal_object_t* object =
        hala_graph_freeze_public_sample_formal_object_at(sample_id, index);
    const hala_graph_asset_entry_t* entry = NULL;

    if (!object) {
        return NULL;
    }

    entry = hala_graph_freeze_find_asset_entry_by_object_id(object->object_id);
    if (!entry ||
        strcmp(entry->asset_path, object->asset_path) != 0 ||
        entry->object_kind != object->object_kind ||
        !entry->public_asset) {
        return NULL;
    }

    return entry;
}

int32_t hala_graph_freeze_promotion_rule_count(void)
{
    return HALA_GRAPH_COUNT_OF(hala_graph_freeze_promotion_rules_v1);
}

const hala_graph_promotion_rule_t* hala_graph_freeze_promotion_rule_at(int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_promotion_rule_count()) {
        return NULL;
    }
    return &hala_graph_freeze_promotion_rules_v1[index];
}

int32_t hala_graph_freeze_capability_commitment_count(void)
{
    return HALA_GRAPH_COUNT_OF(hala_graph_freeze_capability_commitments_v1);
}

const hala_graph_capability_commitment_t* hala_graph_freeze_capability_commitment_at(
    int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_capability_commitment_count()) {
        return NULL;
    }
    return &hala_graph_freeze_capability_commitments_v1[index];
}

int32_t hala_graph_freeze_user_role_profile_count(void)
{
    return HALA_GRAPH_COUNT_OF(hala_graph_freeze_user_role_profiles_v1);
}

const hala_graph_user_role_profile_t* hala_graph_freeze_user_role_profile_at(int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_user_role_profile_count()) {
        return NULL;
    }
    return &hala_graph_freeze_user_role_profiles_v1[index];
}

static const hala_graph_frozen_asset_binding_t* hala_graph_freeze_find_named_asset(
    const char* asset_name)
{
    int32_t i = 0;

    if (!asset_name || asset_name[0] == '\0') {
        return NULL;
    }
    for (i = 0; i < (int32_t)HALA_GRAPH_COUNT_OF(hala_graph_freeze_frozen_assets_v1); ++i) {
        if (strcmp(hala_graph_freeze_frozen_assets_v1[i].asset_name, asset_name) == 0) {
            return &hala_graph_freeze_frozen_assets_v1[i];
        }
    }
    return NULL;
}

int32_t hala_graph_freeze_asset_index_count(void)
{
    return HALA_GRAPH_COUNT_OF(hala_graph_freeze_asset_index_v1);
}

static const hala_graph_asset_entry_t* hala_graph_freeze_find_asset_entry_by_object_id(
    const char* object_id)
{
    int32_t i = 0;
    if (!object_id) {
        return NULL;
    }
    for (i = 0; i < hala_graph_freeze_asset_index_count(); ++i) {
        const hala_graph_asset_entry_t* entry = &hala_graph_freeze_asset_index_v1[i];
        if (strcmp(entry->object_id, object_id) == 0) {
            return entry;
        }
    }
    return NULL;
}

const hala_graph_asset_entry_t* hala_graph_freeze_asset_index_at(int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_asset_index_count()) {
        return NULL;
    }
    return &hala_graph_freeze_asset_index_v1[index];
}

int32_t hala_graph_freeze_frozen_asset_count(void)
{
    return HALA_GRAPH_COUNT_OF(hala_graph_freeze_frozen_assets_v1);
}

const char* hala_graph_freeze_frozen_asset_path_at(int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_frozen_asset_count()) {
        return NULL;
    }
    return hala_graph_freeze_frozen_assets_v1[index].asset_path;
}

int32_t hala_graph_freeze_frozen_asset_name_count(void)
{
    return hala_graph_freeze_frozen_asset_count();
}

const char* hala_graph_freeze_frozen_asset_name_at(int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_frozen_asset_name_count()) {
        return NULL;
    }
    return hala_graph_freeze_frozen_assets_v1[index].asset_name;
}

const char* hala_graph_freeze_frozen_asset_path_by_name(const char* asset_name)
{
    const hala_graph_frozen_asset_binding_t* asset =
        hala_graph_freeze_find_named_asset(asset_name);
    return asset ? asset->asset_path : NULL;
}

hala_status_t hala_graph_freeze_load_frozen_asset_text(
    const char* asset_name,
    char* buffer,
    size_t buffer_size,
    size_t* out_text_size)
{
    const hala_graph_frozen_asset_binding_t* asset =
        hala_graph_freeze_find_named_asset(asset_name);
    if (!asset) {
        if (out_text_size) {
            *out_text_size = 0u;
        }
        return HALA_ERR_INVALID_ARG;
    }
    return hala_graph_freeze_read_text_file(
        asset->asset_path,
        buffer,
        buffer_size,
        out_text_size);
}

hala_status_t hala_graph_freeze_archive_assets(
    const char* root_path,
    hala_graph_archived_asset_t* archived_assets,
    int32_t archived_capacity,
    int32_t* archived_count)
{
    hala_status_t st = HALA_OK;
    int32_t total = hala_graph_freeze_frozen_asset_count();
    int32_t i = 0;
    if (!root_path) {
        return HALA_ERR_NULL_PTR;
    }
    if (root_path[0] == '\0' || archived_capacity < 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!archived_assets && archived_capacity != 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (archived_assets && archived_capacity < total) {
        if (archived_count) {
            *archived_count = total;
        }
        return (hala_status_t)HALA_ERR_RESOURCE;
    }
    if (archived_count) {
        *archived_count = total;
    }
    st = hala_graph_freeze_ensure_directory(root_path);
    if (st != HALA_OK) {
        return st;
    }
    for (i = 0; i < total; ++i) {
        const char* asset_path = hala_graph_freeze_frozen_asset_path_at(i);
        char archived_path[HALA_GRAPH_PATH_MAX];
        char parent_path[HALA_GRAPH_PATH_MAX];
        memset(archived_path, 0, sizeof(archived_path));
        memset(parent_path, 0, sizeof(parent_path));
        if (!asset_path) {
            return HALA_ERR_INDEX;
        }
        st = hala_graph_freeze_join_archive_path(
            archived_path,
            sizeof(archived_path),
            root_path,
            asset_path);
        if (st != HALA_OK) {
            return st;
        }
        st = hala_graph_freeze_parent_directory(
            archived_path,
            parent_path,
            sizeof(parent_path));
        if (st != HALA_OK) {
            return st;
        }
        st = hala_graph_freeze_ensure_directory(parent_path);
        if (st != HALA_OK) {
            return st;
        }
        st = hala_graph_freeze_copy_file(asset_path, archived_path);
        if (st != HALA_OK) {
            return st;
        }
        if (archived_assets) {
            memset(&archived_assets[i], 0, sizeof(archived_assets[i]));
            hala_graph_freeze_copy_text(
                archived_assets[i].asset_path,
                sizeof(archived_assets[i].asset_path),
                asset_path);
            hala_graph_freeze_copy_text(
                archived_assets[i].archived_path,
                sizeof(archived_assets[i].archived_path),
                archived_path);
        }
    }
    return HALA_OK;
}

int32_t hala_graph_freeze_integration_target_count(void)
{
    return HALA_GRAPH_COUNT_OF(hala_graph_freeze_integration_targets_v1);
}

const char* hala_graph_freeze_integration_target_at(int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_integration_target_count()) {
        return NULL;
    }
    return hala_graph_freeze_integration_targets_v1[index];
}

int32_t hala_graph_freeze_hardware_lane_count(void)
{
    return HALA_GRAPH_COUNT_OF(hala_graph_freeze_hardware_lanes_v1);
}

const char* hala_graph_freeze_hardware_lane_at(int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_hardware_lane_count()) {
        return NULL;
    }
    return hala_graph_freeze_hardware_lanes_v1[index];
}

int32_t hala_graph_freeze_hardware_plan_count(void)
{
    return HALA_GRAPH_COUNT_OF(hala_graph_freeze_hardware_plans_v1);
}

const hala_graph_hardware_plan_t* hala_graph_freeze_hardware_plan_at(int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_hardware_plan_count()) {
        return NULL;
    }
    return &hala_graph_freeze_hardware_plans_v1[index];
}

int32_t hala_graph_freeze_external_policy_count(void)
{
    return HALA_GRAPH_COUNT_OF(hala_graph_freeze_external_policy_v1);
}

const hala_graph_text_entry_t* hala_graph_freeze_external_policy_at(int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_external_policy_count()) {
        return NULL;
    }
    return &hala_graph_freeze_external_policy_v1[index];
}

int32_t hala_graph_freeze_phase_progression_count(void)
{
    return HALA_GRAPH_COUNT_OF(hala_graph_freeze_phase_progression_v1);
}

const hala_graph_phase_progression_step_t* hala_graph_freeze_phase_progression_at(int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_phase_progression_count()) {
        return NULL;
    }
    return &hala_graph_freeze_phase_progression_v1[index];
}

int32_t hala_graph_freeze_workspace_route_count(void)
{
    return HALA_GRAPH_COUNT_OF(hala_graph_freeze_workspace_routes_v1);
}

const hala_graph_workspace_route_t* hala_graph_freeze_workspace_route_at(int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_workspace_route_count()) {
        return NULL;
    }
    return &hala_graph_freeze_workspace_routes_v1[index];
}

const hala_graph_workspace_route_t* hala_graph_freeze_workspace_route_by_id(
    const char* route_id)
{
    return hala_graph_freeze_find_workspace_route(route_id);
}

hala_status_t hala_graph_freeze_workspace_routes_for_target(
    const char* target,
    const hala_graph_workspace_route_t** routes,
    int32_t route_capacity,
    int32_t* route_count)
{
    return hala_graph_freeze_collect_workspace_route_matches(
        target,
        hala_graph_freeze_workspace_route_matches_target,
        routes,
        route_capacity,
        route_count);
}

hala_status_t hala_graph_freeze_workspace_routes_for_object(
    const char* object_id,
    const hala_graph_workspace_route_t** routes,
    int32_t route_capacity,
    int32_t* route_count)
{
    return hala_graph_freeze_collect_workspace_route_matches(
        object_id,
        hala_graph_freeze_workspace_route_matches_object,
        routes,
        route_capacity,
        route_count);
}

hala_status_t hala_graph_freeze_workspace_routes_for_workflow(
    const char* workflow_lane,
    const hala_graph_workspace_route_t** routes,
    int32_t route_capacity,
    int32_t* route_count)
{
    return hala_graph_freeze_collect_workspace_route_matches(
        workflow_lane,
        hala_graph_freeze_workspace_route_matches_workflow,
        routes,
        route_capacity,
        route_count);
}

int32_t hala_graph_freeze_formal_asset_return_path_count(void)
{
    return HALA_GRAPH_COUNT_OF(hala_graph_freeze_formal_asset_return_paths_v1);
}

const hala_graph_formal_asset_return_path_t*
hala_graph_freeze_formal_asset_return_path_at(int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_formal_asset_return_path_count()) {
        return NULL;
    }
    return &hala_graph_freeze_formal_asset_return_paths_v1[index];
}

const hala_graph_formal_asset_return_path_t*
hala_graph_freeze_formal_asset_return_path_by_id(const char* return_id)
{
    return hala_graph_freeze_find_formal_asset_return_path(return_id);
}

const hala_graph_formal_asset_return_path_t*
hala_graph_freeze_formal_asset_return_path_for_target_object(
    const char* target_object_id)
{
    return hala_graph_freeze_find_formal_asset_return_path_for_target_object(
        target_object_id);
}

hala_status_t hala_graph_freeze_formal_asset_return_paths_for_source_object(
    const char* source_object_id,
    const hala_graph_formal_asset_return_path_t** paths,
    int32_t path_capacity,
    int32_t* path_count)
{
    return hala_graph_freeze_collect_formal_asset_return_path_matches(
        source_object_id,
        hala_graph_freeze_formal_asset_return_path_matches_source_object,
        paths,
        path_capacity,
        path_count);
}

hala_status_t hala_graph_freeze_formal_asset_return_paths_for_workflow(
    const char* workflow_lane,
    const hala_graph_formal_asset_return_path_t** paths,
    int32_t path_capacity,
    int32_t* path_count)
{
    return hala_graph_freeze_collect_formal_asset_return_path_matches(
        workflow_lane,
        hala_graph_freeze_formal_asset_return_path_matches_workflow,
        paths,
        path_capacity,
        path_count);
}

int32_t hala_graph_freeze_module_relationship_count(void)
{
    return HALA_GRAPH_COUNT_OF(hala_graph_freeze_module_relationships_v1);
}

const hala_graph_module_relationship_t* hala_graph_freeze_module_relationship_at(
    int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_module_relationship_count()) {
        return NULL;
    }
    return &hala_graph_freeze_module_relationships_v1[index];
}

int32_t hala_graph_freeze_packet_diagnostic_count(void)
{
    return HALA_GRAPH_COUNT_OF(hala_graph_freeze_packet_diagnostics_v1);
}

const hala_graph_diagnostic_t* hala_graph_freeze_packet_diagnostic_at(int32_t index)
{
    if (index < 0 || index >= hala_graph_freeze_packet_diagnostic_count()) {
        return NULL;
    }
    return &hala_graph_freeze_packet_diagnostics_v1[index];
}

hala_status_t hala_graph_freeze_acceptance_result_by_case(
    const char* case_id,
    hala_graph_acceptance_result_t* out)
{
    int32_t case_index = -1;
    int32_t i = 0;
    hala_status_t st = HALA_OK;
    const hala_graph_acceptance_case_t* spec = NULL;
    hala_graph_store_t knowledge;
    hala_graph_store_t transport;
    hala_graph_store_t transport_expected;
    hala_graph_store_t community;
    hala_graph_replay_set_t replay;
    hala_graph_path_task_t task;
    hala_graph_flow_benchmark_t flow_benchmark;
    hala_graph_community_report_t report;
    hala_graph_compare_t compare;

    if (!case_id || !out) {
        return HALA_ERR_NULL_PTR;
    }
    for (i = 0; i < hala_graph_freeze_acceptance_case_count(); ++i) {
        spec = &hala_graph_freeze_acceptance_cases_v1[i];
        if (strcmp(spec->case_id, case_id) == 0) {
            case_index = i;
            break;
        }
    }
    if (case_index < 0) {
        return HALA_ERR_INDEX;
    }

    memset(&knowledge, 0, sizeof(knowledge));
    memset(&transport, 0, sizeof(transport));
    memset(&transport_expected, 0, sizeof(transport_expected));
    memset(&community, 0, sizeof(community));
    memset(&replay, 0, sizeof(replay));
    memset(&task, 0, sizeof(task));
    memset(&flow_benchmark, 0, sizeof(flow_benchmark));
    memset(&report, 0, sizeof(report));
    memset(&compare, 0, sizeof(compare));
    spec = &hala_graph_freeze_acceptance_cases_v1[case_index];
    hala_graph_freeze_acceptance_result_clear(out, spec->case_id);

    switch (case_index) {
        case 0: {
            char fingerprint[32];
            memset(fingerprint, 0, sizeof(fingerprint));
            st = hala_graph_freeze_build_knowledge_graph_sample(&knowledge);
            if (st != HALA_OK) {
                break;
            }
            st = hala_graph_store_fingerprint(&knowledge, fingerprint, sizeof(fingerprint));
            if (st != HALA_OK) {
                break;
            }
            hala_graph_freeze_acceptance_result_add_metric(
                out,
                "correctness_floor",
                (fingerprint[0] != '\0' &&
                 knowledge.active_edge_count == 7 &&
                 knowledge.compression_ratio > 0.0) ? 1.0 : 0.0);
            hala_graph_freeze_acceptance_result_add_metric(
                out,
                "metadata_field_completion",
                hala_graph_freeze_metadata_completion(&knowledge.meta));
            hala_graph_freeze_acceptance_result_add_metric(
                out,
                "diagnostic_trace_completeness",
                hala_graph_freeze_diagnostic_completion(knowledge.diagnostic_count));
            hala_graph_freeze_acceptance_result_add_metric(
                out,
                "version_trace_required",
                hala_graph_freeze_trace_completion(&knowledge.trace));
            hala_graph_freeze_acceptance_result_add_metric(
                out,
                "table_contract_ready",
                hala_graph_freeze_table_contract_ready(
                    knowledge.meta.object_id,
                    &knowledge.node_attrs,
                    &knowledge.edge_attrs));
            break;
        }
        case 1: {
            double bytes_per_edge = 0.0;
            double projected_storage_bytes = 0.0;
            double projected_dense_bytes = 0.0;
            double projected_ratio = 0.0;
            double base_table_ready = 0.0;
            st = hala_graph_freeze_build_transport_replay_sample(&transport, &replay);
            if (st != HALA_OK) {
                break;
            }
            base_table_ready = hala_graph_freeze_table_contract_ready(
                transport.meta.object_id,
                &transport.node_attrs,
                &transport.edge_attrs);
            st = hala_graph_replay_apply(&replay, &transport, -1);
            if (st != HALA_OK) {
                break;
            }
            st = hala_graph_freeze_build_transport_replayed_sample(&transport_expected);
            if (st != HALA_OK) {
                break;
            }
            st = hala_graph_store_compare(&transport, &transport_expected, &compare);
            if (st != HALA_OK) {
                break;
            }
            st = hala_graph_freeze_build_path_task_sample(&transport, &task);
            if (st != HALA_OK) {
                break;
            }
            st = hala_graph_freeze_build_max_flow_benchmark_sample(&transport, &flow_benchmark);
            if (st != HALA_OK) {
                break;
            }
            bytes_per_edge = hala_graph_freeze_bytes_per_active_edge(&transport_expected);
            projected_storage_bytes =
                hala_graph_freeze_thresholds_v1.min_edges * bytes_per_edge;
            projected_dense_bytes =
                hala_graph_freeze_thresholds_v1.min_nodes *
                hala_graph_freeze_thresholds_v1.min_nodes *
                (double)sizeof(double);
            projected_ratio =
                (projected_storage_bytes > 0.0) ?
                (projected_dense_bytes / projected_storage_bytes) : 0.0;
            hala_graph_freeze_acceptance_result_add_metric(
                out,
                "correctness_floor",
                (compare.same_edge_count &&
                 fabs(compare.weight_l1_delta) <= HALA_GRAPH_TOL &&
                 strcmp(transport.meta.object_id,
                        "graph-warehouse-transport-replayed-v1") == 0 &&
                 task.distances != NULL &&
                 task.parents != NULL &&
                 fabs(task.distances[transport.node_count - 1] - 6.0) <= HALA_GRAPH_TOL &&
                 task.parents[transport.node_count - 1] == 0) ? 1.0 : 0.0);
            hala_graph_freeze_acceptance_result_add_metric(
                out,
                "min_compression_ratio",
                projected_ratio);
            hala_graph_freeze_acceptance_result_add_metric(
                out,
                "sample_compression_ratio",
                transport_expected.compression_ratio);
            hala_graph_freeze_acceptance_result_add_metric(
                out,
                "flow_benchmark_ready",
                (strcmp(flow_benchmark.meta.object_id,
                        "flow-benchmark-transport-replayed-v1") == 0 &&
                 flow_benchmark.algorithm == HALA_GRAPH_FLOW_EDMONDS_KARP &&
                 flow_benchmark.source == 0 &&
                 flow_benchmark.sink == 4 &&
                 fabs(flow_benchmark.max_flow_value - 8.0) <= HALA_GRAPH_TOL &&
                 fabs(flow_benchmark.min_cut_value - 8.0) <= HALA_GRAPH_TOL &&
                 flow_benchmark.source_partition_count == 3 &&
                 flow_benchmark.sink_partition_count == 2 &&
                 flow_benchmark.source_partition_nodes != NULL &&
                 flow_benchmark.sink_partition_nodes != NULL &&
                 flow_benchmark.source_partition_nodes[0] == 0 &&
                 flow_benchmark.source_partition_nodes[1] == 1 &&
                 flow_benchmark.source_partition_nodes[2] == 2 &&
                 flow_benchmark.sink_partition_nodes[0] == 3 &&
                 flow_benchmark.sink_partition_nodes[1] == 4 &&
                 flow_benchmark.augment_count == 2 &&
                 strcmp(flow_benchmark.benchmark_group, task.benchmark_group) == 0 &&
                 flow_benchmark.execution_chain_count == 5 &&
                 strcmp(flow_benchmark.execution_chain[4], "min_cut_completed") == 0) ? 1.0 : 0.0);
            hala_graph_freeze_acceptance_result_add_metric(
                out,
                "diagnostic_trace_completeness",
                (hala_graph_freeze_diagnostic_completion(transport.diagnostic_count) > 0.0 &&
                 hala_graph_freeze_diagnostic_completion(replay.diagnostic_count) > 0.0 &&
                 hala_graph_freeze_diagnostic_completion(task.diagnostic_count) > 0.0 &&
                 hala_graph_freeze_diagnostic_completion(flow_benchmark.diagnostic_count) > 0.0) ?
                    1.0 : 0.0);
            hala_graph_freeze_acceptance_result_add_metric(
                out,
                "version_trace_required",
                (hala_graph_freeze_trace_completion(&transport.trace) > 0.0 &&
                 hala_graph_freeze_trace_completion(&replay.trace) > 0.0 &&
                 hala_graph_freeze_trace_completion(&task.trace) > 0.0 &&
                 hala_graph_freeze_trace_completion(&flow_benchmark.trace) > 0.0) ? 1.0 : 0.0);
            hala_graph_freeze_acceptance_result_add_metric(
                out,
                "table_contract_ready",
                (base_table_ready > 0.0 &&
                 hala_graph_freeze_table_contract_ready(
                     transport.meta.object_id,
                     &transport.node_attrs,
                     &transport.edge_attrs) > 0.0 &&
                 hala_graph_freeze_table_contract_ready(
                     transport_expected.meta.object_id,
                     &transport_expected.node_attrs,
                     &transport_expected.edge_attrs) > 0.0) ? 1.0 : 0.0);
            break;
        }
        case 2: {
            st = hala_graph_freeze_build_community_network_sample(&community);
            if (st != HALA_OK) {
                break;
            }
            st = hala_graph_freeze_build_community_report_sample(&community, &report);
            if (st != HALA_OK) {
                break;
            }
            hala_graph_freeze_acceptance_result_add_metric(
                out,
                "correctness_floor",
                (strcmp(report.meta.object_id, "community-report-network-v1") == 0 &&
                 community.node_count == report.node_count &&
                 report.community_count == 3 &&
                 report.status == HALA_OK) ? 1.0 : 0.0);
            hala_graph_freeze_acceptance_result_add_metric(
                out,
                "bridge_count_min",
                (double)report.bridge_count);
            hala_graph_freeze_acceptance_result_add_metric(
                out,
                "diagnostic_trace_completeness",
                (hala_graph_freeze_diagnostic_completion(community.diagnostic_count) > 0.0 &&
                 hala_graph_freeze_diagnostic_completion(report.diagnostic_count) > 0.0) ? 1.0 : 0.0);
            hala_graph_freeze_acceptance_result_add_metric(
                out,
                "version_trace_required",
                (hala_graph_freeze_trace_completion(&community.trace) > 0.0 &&
                 hala_graph_freeze_trace_completion(&report.trace) > 0.0) ? 1.0 : 0.0);
            hala_graph_freeze_acceptance_result_add_metric(
                out,
                "table_contract_ready",
                hala_graph_freeze_table_contract_ready(
                    community.meta.object_id,
                    &community.node_attrs,
                    &community.edge_attrs));
            break;
        }
        default:
            st = HALA_ERR_INDEX;
            break;
    }

    if (st == HALA_OK) {
        out->passed = hala_graph_freeze_acceptance_thresholds_met(spec, out) ? 1 : 0;
    }

    hala_graph_store_release(&knowledge);
    hala_graph_store_release(&transport);
    hala_graph_store_release(&transport_expected);
    hala_graph_store_release(&community);
    hala_graph_replay_release(&replay);
    hala_graph_path_task_release(&task);
    hala_graph_flow_benchmark_release(&flow_benchmark);
    hala_graph_community_report_release(&report);
    return st;
}

hala_status_t hala_graph_freeze_acceptance_result_at(
    int32_t index,
    hala_graph_acceptance_result_t* out)
{
    const hala_graph_acceptance_case_t* spec =
        hala_graph_freeze_acceptance_case_at(index);
    if (!spec) {
        return HALA_ERR_INDEX;
    }
    return hala_graph_freeze_acceptance_result_by_case(spec->case_id, out);
}

hala_status_t hala_graph_freeze_build_knowledge_graph_sample(
    hala_graph_store_t* store)
{
    hala_graph_metadata_t meta;
    hala_status_t st = HALA_OK;
    int64_t edge_index = -1;
    hala_graph_freeze_set_asset_identity(&meta, HALA_GRAPH_OBJECT_WAREHOUSE,
        HALA_GRAPH_FORMAT_EDGE_TABLE, 1, 0, 1,
        "graph-warehouse-knowledge-v1",
        "knowledge_graph_warehouse",
        "knowledge_entity_relations");
    st = hala_graph_store_init(store, &meta, 6, 8, 1);
    if (st != HALA_OK) return st;
    hala_graph_attr_table_release(&store->node_attrs);
    hala_graph_attr_table_release(&store->edge_attrs);
    st = hala_graph_attr_table_init(&store->node_attrs, store->node_count, 3);
    if (st != HALA_OK) return st;
    st = hala_graph_attr_table_init(&store->edge_attrs, store->edge_capacity, 3);
    if (st != HALA_OK) return st;
    st = hala_graph_attr_table_define_field(&store->node_attrs, 0, "label", HALA_GRAPH_ATTR_TEXT_UTF8, "", "utf-8", "text");
    if (st != HALA_OK) return st;
    st = hala_graph_attr_table_define_field(&store->node_attrs, 1, "entity_type", HALA_GRAPH_ATTR_TEXT_UTF8, "", "utf-8", "text");
    if (st != HALA_OK) return st;
    st = hala_graph_attr_table_define_field(&store->node_attrs, 2, "importance", HALA_GRAPH_ATTR_FLOAT64, "score", "ieee754", "f64");
    if (st != HALA_OK) return st;
    st = hala_graph_attr_table_define_field(&store->edge_attrs, 0, "relation", HALA_GRAPH_ATTR_TEXT_UTF8, "", "utf-8", "text");
    if (st != HALA_OK) return st;
    st = hala_graph_attr_table_define_field(&store->edge_attrs, 1, "confidence", HALA_GRAPH_ATTR_FLOAT64, "ratio", "ieee754", "f64");
    if (st != HALA_OK) return st;
    st = hala_graph_attr_table_define_field(&store->edge_attrs, 2, "strength", HALA_GRAPH_ATTR_FLOAT64, "score", "ieee754", "f64");
    if (st != HALA_OK) return st;
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 0, 0, "HaLa");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 1, 0, "Storage");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 2, 0, "Compression");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 3, 0, "Replay");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 4, 0, "PathTask");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 5, 0, "CommunityReport");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 0, 1, "project");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 1, 1, "asset");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 2, 1, "asset");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 3, 1, "workflow");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 4, 1, "workflow");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 5, 1, "report");
    (void)hala_graph_attr_table_set_float(&store->node_attrs, 0, 2, 1.00);
    (void)hala_graph_attr_table_set_float(&store->node_attrs, 1, 2, 0.88);
    (void)hala_graph_attr_table_set_float(&store->node_attrs, 2, 2, 0.93);
    (void)hala_graph_attr_table_set_float(&store->node_attrs, 3, 2, 0.86);
    (void)hala_graph_attr_table_set_float(&store->node_attrs, 4, 2, 0.91);
    (void)hala_graph_attr_table_set_float(&store->node_attrs, 5, 2, 0.84);
    st = hala_graph_store_add_edge(store, 0, 1, 1.0, 0, 0, &edge_index);
    if (st != HALA_OK) return st;
    (void)hala_graph_attr_table_set_text(&store->edge_attrs, edge_index, 0, "owns");
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 1, 0.97);
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 2, 1.0);
    st = hala_graph_store_add_edge(store, 0, 2, 1.0, 0, 0, &edge_index);
    if (st != HALA_OK) return st;
    (void)hala_graph_attr_table_set_text(&store->edge_attrs, edge_index, 0, "owns");
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 1, 0.98);
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 2, 1.0);
    st = hala_graph_store_add_edge(store, 2, 3, 1.0, 0, 0, &edge_index);
    if (st != HALA_OK) return st;
    (void)hala_graph_attr_table_set_text(&store->edge_attrs, edge_index, 0, "feeds");
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 1, 0.92);
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 2, 1.0);
    st = hala_graph_store_add_edge(store, 3, 4, 1.0, 0, 0, &edge_index);
    if (st != HALA_OK) return st;
    (void)hala_graph_attr_table_set_text(&store->edge_attrs, edge_index, 0, "produces");
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 1, 0.95);
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 2, 1.0);
    st = hala_graph_store_add_edge(store, 2, 4, 1.0, 0, 0, &edge_index);
    if (st != HALA_OK) return st;
    (void)hala_graph_attr_table_set_text(&store->edge_attrs, edge_index, 0, "supports");
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 1, 0.89);
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 2, 1.0);
    st = hala_graph_store_add_edge(store, 1, 5, 1.0, 0, 0, &edge_index);
    if (st != HALA_OK) return st;
    (void)hala_graph_attr_table_set_text(&store->edge_attrs, edge_index, 0, "archives");
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 1, 0.90);
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 2, 1.0);
    st = hala_graph_store_add_edge(store, 4, 5, 1.0, 0, 0, &edge_index);
    if (st != HALA_OK) return st;
    (void)hala_graph_attr_table_set_text(&store->edge_attrs, edge_index, 0, "emits");
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 1, 0.94);
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 2, 1.0);
    st = hala_graph_store_finalize(store);
    if (st != HALA_OK) return st;
    (void)hala_graph_version_trace_append(&store->trace, "warehouse_frozen", "",
        store->meta.object_id, "knowledge graph sample frozen as warehouse asset");
    return HALA_OK;
}

hala_status_t hala_graph_freeze_build_transport_replay_sample(
    hala_graph_store_t* store,
    hala_graph_replay_set_t* replay)
{
    hala_graph_metadata_t store_meta;
    hala_graph_metadata_t replay_meta;
    hala_graph_metadata_t result_meta;
    hala_graph_attr_value_t value;
    hala_status_t st = HALA_OK;
    int64_t edge_index = -1;
    hala_graph_freeze_set_asset_identity(&store_meta, HALA_GRAPH_OBJECT_WAREHOUSE,
        HALA_GRAPH_FORMAT_EDGE_TABLE, 0, 1, 1,
        "graph-warehouse-transport-base-v1",
        "transport_graph_warehouse_base",
        "transport_network");
    st = hala_graph_store_init(store, &store_meta, 5, 8, 0);
    if (st != HALA_OK) return st;
    hala_graph_attr_table_release(&store->node_attrs);
    hala_graph_attr_table_release(&store->edge_attrs);
    st = hala_graph_attr_table_init(&store->node_attrs, store->node_count, 2);
    if (st != HALA_OK) return st;
    st = hala_graph_attr_table_init(&store->edge_attrs, store->edge_capacity, 3);
    if (st != HALA_OK) return st;
    st = hala_graph_attr_table_define_field(&store->node_attrs, 0, "label", HALA_GRAPH_ATTR_TEXT_UTF8, "", "utf-8", "text");
    if (st != HALA_OK) return st;
    st = hala_graph_attr_table_define_field(&store->node_attrs, 1, "zone", HALA_GRAPH_ATTR_TEXT_UTF8, "", "utf-8", "text");
    if (st != HALA_OK) return st;
    st = hala_graph_attr_table_define_field(&store->edge_attrs, 0, "road_type", HALA_GRAPH_ATTR_TEXT_UTF8, "", "utf-8", "text");
    if (st != HALA_OK) return st;
    st = hala_graph_attr_table_define_field(&store->edge_attrs, 1, "speed_limit", HALA_GRAPH_ATTR_FLOAT64, "kmh", "ieee754", "f64");
    if (st != HALA_OK) return st;
    st = hala_graph_attr_table_define_field(&store->edge_attrs, 2, "travel_time", HALA_GRAPH_ATTR_FLOAT64, "minute", "ieee754", "f64");
    if (st != HALA_OK) return st;
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 0, 0, "A");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 1, 0, "B");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 2, 0, "C");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 3, 0, "D");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 4, 0, "E");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 0, 1, "north");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 1, 1, "north");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 2, 1, "center");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 3, 1, "south");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 4, 1, "south");
    st = hala_graph_store_add_edge(store, 0, 1, 4.0, 0, 0, &edge_index);
    if (st != HALA_OK) return st;
    (void)hala_graph_attr_table_set_text(&store->edge_attrs, edge_index, 0, "arterial");
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 1, 60.0);
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 2, 4.0);
    st = hala_graph_store_add_edge(store, 1, 2, 3.0, 0, 0, &edge_index);
    if (st != HALA_OK) return st;
    (void)hala_graph_attr_table_set_text(&store->edge_attrs, edge_index, 0, "arterial");
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 1, 50.0);
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 2, 3.0);
    st = hala_graph_store_add_edge(store, 2, 3, 2.0, 0, 0, &edge_index);
    if (st != HALA_OK) return st;
    (void)hala_graph_attr_table_set_text(&store->edge_attrs, edge_index, 0, "collector");
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 1, 40.0);
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 2, 2.0);
    st = hala_graph_store_add_edge(store, 3, 4, 2.0, 0, 0, &edge_index);
    if (st != HALA_OK) return st;
    (void)hala_graph_attr_table_set_text(&store->edge_attrs, edge_index, 0, "collector");
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 1, 40.0);
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 2, 2.0);
    st = hala_graph_store_add_edge(store, 0, 4, 15.0, 0, 0, &edge_index);
    if (st != HALA_OK) return st;
    (void)hala_graph_attr_table_set_text(&store->edge_attrs, edge_index, 0, "express");
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 1, 90.0);
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 2, 15.0);
    st = hala_graph_store_add_edge(store, 1, 4, 8.0, 0, 0, &edge_index);
    if (st != HALA_OK) return st;
    (void)hala_graph_attr_table_set_text(&store->edge_attrs, edge_index, 0, "ring");
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 1, 70.0);
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 2, 8.0);
    st = hala_graph_store_finalize(store);
    if (st != HALA_OK) return st;
    (void)hala_graph_version_trace_append(&store->trace, "warehouse_frozen", "",
        store->meta.object_id, "transport network base warehouse frozen for replay workflows");

    hala_graph_freeze_set_asset_identity(&replay_meta, HALA_GRAPH_OBJECT_REPLAY_SET,
        HALA_GRAPH_FORMAT_EDGE_TABLE, 0, 1, 1,
        "dynamic-replay-transport-v1",
        "transport_dynamic_replay",
        "transport_network");
    st = hala_graph_replay_init(replay, &replay_meta, 8);
    if (st != HALA_OK) return st;
    hala_graph_freeze_set_asset_identity(&result_meta, HALA_GRAPH_OBJECT_WAREHOUSE,
        HALA_GRAPH_FORMAT_CSR_BINARY, 0, 1, 1,
        "graph-warehouse-transport-replayed-v1",
        "transport_graph_warehouse_replayed",
        "transport_network");
    result_meta.revision = 2;
    result_meta.lineage_revision = 1;
    st = hala_graph_replay_set_result_metadata(replay, &result_meta);
    if (st != HALA_OK) return st;
    st = hala_graph_replay_add_event(replay, HALA_GRAPH_EVENT_UPDATE_EDGE_WEIGHT,
        1000, -1, 0, 4, 6.0, -1, NULL);
    if (st != HALA_OK) return st;
    hala_graph_freeze_zero_attr_value(&value, HALA_GRAPH_ATTR_FLOAT64);
    value.data.f64 = 6.0;
    st = hala_graph_replay_add_event(replay, HALA_GRAPH_EVENT_SET_EDGE_ATTR,
        1100, -1, 0, 4, 0.0, 2, &value);
    if (st != HALA_OK) return st;
    value.data.f64 = 65.0;
    st = hala_graph_replay_add_event(replay, HALA_GRAPH_EVENT_SET_EDGE_ATTR,
        1200, -1, 0, 4, 0.0, 1, &value);
    if (st != HALA_OK) return st;
    st = hala_graph_replay_add_event(replay, HALA_GRAPH_EVENT_REMOVE_EDGE,
        2000, -1, 1, 4, 0.0, -1, NULL);
    if (st != HALA_OK) return st;
    st = hala_graph_replay_add_event(replay, HALA_GRAPH_EVENT_ADD_EDGE,
        3000, -1, 0, 2, 5.0, -1, NULL);
    if (st != HALA_OK) return st;
    hala_graph_freeze_zero_attr_value(&value, HALA_GRAPH_ATTR_TEXT_UTF8);
    hala_graph_freeze_copy_text(value.data.text, sizeof(value.data.text), "connector");
    st = hala_graph_replay_add_event(replay, HALA_GRAPH_EVENT_SET_EDGE_ATTR,
        3000, -1, 0, 2, 0.0, 0, &value);
    if (st != HALA_OK) return st;
    hala_graph_freeze_zero_attr_value(&value, HALA_GRAPH_ATTR_FLOAT64);
    value.data.f64 = 55.0;
    st = hala_graph_replay_add_event(replay, HALA_GRAPH_EVENT_SET_EDGE_ATTR,
        3000, -1, 0, 2, 0.0, 1, &value);
    if (st != HALA_OK) return st;
    value.data.f64 = 5.0;
    st = hala_graph_replay_add_event(replay, HALA_GRAPH_EVENT_SET_EDGE_ATTR,
        3000, -1, 0, 2, 0.0, 2, &value);
    if (st != HALA_OK) return st;
    (void)hala_graph_freeze_push_diagnostic(&replay->diagnostics, &replay->diagnostic_count,
        &replay->diagnostic_capacity, HALA_OK, "replay", "frozen",
        "transport replay set frozen as reusable workflow asset", 3000, -1, -1);
    (void)hala_graph_version_trace_append(&replay->trace, "replay_frozen", "",
        replay->meta.object_id, "transport replay sample frozen with real workflow updates");
    return HALA_OK;
}

hala_status_t hala_graph_freeze_build_transport_replayed_sample(
    hala_graph_store_t* store)
{
    hala_graph_replay_set_t replay;
    hala_status_t st = HALA_OK;
    if (!store) {
        return HALA_ERR_NULL_PTR;
    }
    memset(&replay, 0, sizeof(replay));
    st = hala_graph_freeze_build_transport_replay_sample(store, &replay);
    if (st == HALA_OK) {
        st = hala_graph_replay_apply(&replay, store, -1);
    }
    hala_graph_replay_release(&replay);
    return st;
}

hala_status_t hala_graph_freeze_build_path_task_sample(
    const hala_graph_store_t* store,
    hala_graph_path_task_t* task)
{
    hala_graph_metadata_t meta;
    static const char* const execution_chain[] = {
        "warehouse_loaded",
        "replay_applied",
        "csr_csc_ready",
        "multi_source_dijkstra_completed"
    };
    hala_status_t st = HALA_OK;
    int32_t sources[2] = { 0, 1 };
    if (!store || !task) {
        return HALA_ERR_NULL_PTR;
    }
    hala_graph_freeze_set_asset_identity(&meta, HALA_GRAPH_OBJECT_PATH_TASK,
        store->meta.source_format, store->meta.directed, store->meta.dynamic_graph, 1,
        "path-task-transport-replayed-v1",
        "transport_path_analysis_task",
        store->meta.scenario);
    meta.lineage_revision = 1;
    if (hala_graph_path_task_init(task, &meta, HALA_GRAPH_PATH_MULTI_SOURCE_DIJKSTRA) != HALA_OK) {
        return HALA_ERR_ALLOC;
    }
    hala_graph_freeze_copy_text(task->benchmark_group,
        sizeof(task->benchmark_group), "graph_path_stable_chain");
    hala_graph_freeze_set_execution_chain(&task->execution_chain_count,
        task->execution_chain, execution_chain, HALA_GRAPH_COUNT_OF(execution_chain));
    st = hala_graph_path_task_run(task, store, sources, 2, store->node_count - 1);
    if (st != HALA_OK) {
        return st;
    }
    (void)hala_graph_version_trace_append(&task->trace, "task_frozen",
        store->meta.object_id, task->meta.object_id,
        "multi-source shortest path task frozen against replayed transport warehouse");
    return HALA_OK;
}

hala_status_t hala_graph_freeze_build_max_flow_benchmark_sample(
    const hala_graph_store_t* store,
    hala_graph_flow_benchmark_t* benchmark)
{
    hala_graph_metadata_t meta;
    static const char* const execution_chain[] = {
        "warehouse_loaded",
        "replay_applied",
        "csr_csc_ready",
        "max_flow_completed",
        "min_cut_completed"
    };
    hala_status_t st = HALA_OK;
    if (!store || !benchmark) {
        return HALA_ERR_NULL_PTR;
    }
    hala_graph_freeze_set_asset_identity(&meta, HALA_GRAPH_OBJECT_FLOW_BENCHMARK,
        store->meta.source_format, store->meta.directed, store->meta.dynamic_graph, 1,
        "flow-benchmark-transport-replayed-v1",
        "transport_max_flow_min_cut_benchmark",
        store->meta.scenario);
    meta.revision = store->meta.revision;
    meta.lineage_revision = 1;
    if (hala_graph_flow_benchmark_init(benchmark, &meta,
        HALA_GRAPH_FLOW_EDMONDS_KARP) != HALA_OK) {
        return HALA_ERR_ALLOC;
    }
    hala_graph_freeze_copy_text(benchmark->benchmark_group,
        sizeof(benchmark->benchmark_group), "graph_path_stable_chain");
    hala_graph_freeze_set_execution_chain(&benchmark->execution_chain_count,
        benchmark->execution_chain, execution_chain, HALA_GRAPH_COUNT_OF(execution_chain));
    st = hala_graph_flow_benchmark_run(benchmark, store, 0, store->node_count - 1);
    if (st != HALA_OK) {
        return st;
    }
    (void)hala_graph_version_trace_append(&benchmark->trace, "benchmark_frozen",
        store->meta.object_id, benchmark->meta.object_id,
        "max-flow/min-cut benchmark frozen against replayed transport warehouse");
    return HALA_OK;
}

hala_status_t hala_graph_freeze_build_community_network_sample(
    hala_graph_store_t* store)
{
    hala_graph_metadata_t meta;
    hala_status_t st = HALA_OK;
    int64_t edge_index = -1;
    if (!store) {
        return HALA_ERR_NULL_PTR;
    }
    hala_graph_freeze_set_asset_identity(&meta, HALA_GRAPH_OBJECT_WAREHOUSE,
        HALA_GRAPH_FORMAT_EDGE_TABLE, 0, 0, 1,
        "graph-warehouse-community-v1",
        "community_network_warehouse",
        "community_network_mining");
    st = hala_graph_store_init(store, &meta, 8, 12, 0);
    if (st != HALA_OK) return st;
    hala_graph_attr_table_release(&store->node_attrs);
    hala_graph_attr_table_release(&store->edge_attrs);
    st = hala_graph_attr_table_init(&store->node_attrs, store->node_count, 3);
    if (st != HALA_OK) return st;
    st = hala_graph_attr_table_init(&store->edge_attrs, store->edge_capacity, 3);
    if (st != HALA_OK) return st;
    st = hala_graph_attr_table_define_field(&store->node_attrs, 0, "label", HALA_GRAPH_ATTR_TEXT_UTF8, "", "utf-8", "text");
    if (st != HALA_OK) return st;
    st = hala_graph_attr_table_define_field(&store->node_attrs, 1, "role", HALA_GRAPH_ATTR_TEXT_UTF8, "", "utf-8", "text");
    if (st != HALA_OK) return st;
    st = hala_graph_attr_table_define_field(&store->node_attrs, 2, "importance", HALA_GRAPH_ATTR_FLOAT64, "score", "ieee754", "f64");
    if (st != HALA_OK) return st;
    st = hala_graph_attr_table_define_field(&store->edge_attrs, 0, "tie_type", HALA_GRAPH_ATTR_TEXT_UTF8, "", "utf-8", "text");
    if (st != HALA_OK) return st;
    st = hala_graph_attr_table_define_field(&store->edge_attrs, 1, "confidence", HALA_GRAPH_ATTR_FLOAT64, "ratio", "ieee754", "f64");
    if (st != HALA_OK) return st;
    st = hala_graph_attr_table_define_field(&store->edge_attrs, 2, "strength", HALA_GRAPH_ATTR_FLOAT64, "score", "ieee754", "f64");
    if (st != HALA_OK) return st;
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 0, 0, "A0");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 1, 0, "A1");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 2, 0, "A2");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 3, 0, "B0");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 4, 0, "B1");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 5, 0, "B2");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 6, 0, "C0");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 7, 0, "C1");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 0, 1, "cluster_a");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 1, 1, "cluster_a");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 2, 1, "cluster_a");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 3, 1, "cluster_b");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 4, 1, "cluster_b");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 5, 1, "cluster_b");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 6, 1, "cluster_c");
    (void)hala_graph_attr_table_set_text(&store->node_attrs, 7, 1, "cluster_c");
    (void)hala_graph_attr_table_set_float(&store->node_attrs, 0, 2, 0.91);
    (void)hala_graph_attr_table_set_float(&store->node_attrs, 1, 2, 0.88);
    (void)hala_graph_attr_table_set_float(&store->node_attrs, 2, 2, 0.90);
    (void)hala_graph_attr_table_set_float(&store->node_attrs, 3, 2, 0.89);
    (void)hala_graph_attr_table_set_float(&store->node_attrs, 4, 2, 0.87);
    (void)hala_graph_attr_table_set_float(&store->node_attrs, 5, 2, 0.86);
    (void)hala_graph_attr_table_set_float(&store->node_attrs, 6, 2, 0.81);
    (void)hala_graph_attr_table_set_float(&store->node_attrs, 7, 2, 0.79);
    st = hala_graph_store_add_edge(store, 0, 1, 3.0, 0, 0, &edge_index);
    if (st != HALA_OK) return st;
    (void)hala_graph_attr_table_set_text(&store->edge_attrs, edge_index, 0, "intra_cluster");
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 1, 0.98);
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 2, 3.0);
    st = hala_graph_store_add_edge(store, 1, 2, 3.0, 0, 0, &edge_index);
    if (st != HALA_OK) return st;
    (void)hala_graph_attr_table_set_text(&store->edge_attrs, edge_index, 0, "intra_cluster");
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 1, 0.98);
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 2, 3.0);
    st = hala_graph_store_add_edge(store, 0, 2, 3.0, 0, 0, &edge_index);
    if (st != HALA_OK) return st;
    (void)hala_graph_attr_table_set_text(&store->edge_attrs, edge_index, 0, "intra_cluster");
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 1, 0.98);
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 2, 3.0);
    st = hala_graph_store_add_edge(store, 2, 3, 0.4, 0, 0, &edge_index);
    if (st != HALA_OK) return st;
    (void)hala_graph_attr_table_set_text(&store->edge_attrs, edge_index, 0, "bridge");
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 1, 0.72);
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 2, 0.4);
    st = hala_graph_store_add_edge(store, 3, 4, 3.0, 0, 0, &edge_index);
    if (st != HALA_OK) return st;
    (void)hala_graph_attr_table_set_text(&store->edge_attrs, edge_index, 0, "intra_cluster");
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 1, 0.97);
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 2, 3.0);
    st = hala_graph_store_add_edge(store, 4, 5, 3.0, 0, 0, &edge_index);
    if (st != HALA_OK) return st;
    (void)hala_graph_attr_table_set_text(&store->edge_attrs, edge_index, 0, "intra_cluster");
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 1, 0.97);
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 2, 3.0);
    st = hala_graph_store_add_edge(store, 3, 5, 3.0, 0, 0, &edge_index);
    if (st != HALA_OK) return st;
    (void)hala_graph_attr_table_set_text(&store->edge_attrs, edge_index, 0, "intra_cluster");
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 1, 0.97);
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 2, 3.0);
    st = hala_graph_store_add_edge(store, 5, 6, 0.5, 0, 0, &edge_index);
    if (st != HALA_OK) return st;
    (void)hala_graph_attr_table_set_text(&store->edge_attrs, edge_index, 0, "bridge");
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 1, 0.70);
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 2, 0.5);
    st = hala_graph_store_add_edge(store, 6, 7, 3.0, 0, 0, &edge_index);
    if (st != HALA_OK) return st;
    (void)hala_graph_attr_table_set_text(&store->edge_attrs, edge_index, 0, "intra_cluster");
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 1, 0.95);
    (void)hala_graph_attr_table_set_float(&store->edge_attrs, edge_index, 2, 3.0);
    st = hala_graph_store_finalize(store);
    if (st != HALA_OK) return st;
    (void)hala_graph_version_trace_append(&store->trace, "warehouse_frozen", "",
        store->meta.object_id, "community network sample frozen for report generation");
    return HALA_OK;
}

hala_status_t hala_graph_freeze_build_community_report_sample(
    const hala_graph_store_t* store,
    hala_graph_community_report_t* report)
{
    hala_graph_metadata_t meta;
    hala_status_t st = HALA_OK;
    hala_graph_community_algorithm_t algorithm;
    if (!store || !report) {
        return HALA_ERR_NULL_PTR;
    }
    hala_graph_freeze_set_asset_identity(&meta, HALA_GRAPH_OBJECT_COMMUNITY_REPORT,
        HALA_GRAPH_FORMAT_CSR_BINARY, store->meta.directed, store->meta.dynamic_graph, 1,
        "community-report-network-v1",
        "community_discovery_report",
        store->meta.scenario);
    meta.lineage_revision = 1;
    algorithm = store->meta.directed ?
        HALA_GRAPH_COMMUNITY_SCC : HALA_GRAPH_COMMUNITY_LABEL_PROPAGATION;
    if (hala_graph_community_report_init(report, &meta, algorithm) != HALA_OK) {
        return HALA_ERR_ALLOC;
    }
    st = hala_graph_community_report_run(report, store);
    if (st != HALA_OK) {
        return st;
    }
    (void)hala_graph_version_trace_append(&report->trace, "community_report_frozen",
        store->meta.object_id, report->meta.object_id,
        "community report frozen with membership, bridges, and modularity");
    return HALA_OK;
}

const char* hala_graph_freeze_workspace_entry_id(void)
{
    return hala_graph_freeze_workspace_entry_id_v1;
}

void hala_graph_freeze_workspace_entry_release(
    hala_graph_freeze_workspace_entry_t* entry)
{
    if (!entry) {
        return;
    }
    if (entry->abi_version == HALA_GRAPH_FREEZE_ABI_VERSION) {
        hala_graph_freeze_release_diagnostics(
            &entry->diagnostics,
            &entry->diagnostic_count,
            &entry->diagnostic_capacity);
    }
    memset(entry, 0, sizeof(*entry));
}

hala_status_t hala_graph_freeze_workspace_entry_build(
    hala_graph_freeze_workspace_entry_t* entry)
{
    int32_t i = 0;
    hala_status_t st = HALA_OK;

    if (!entry) {
        return HALA_ERR_NULL_PTR;
    }
    if (entry->abi_version == HALA_GRAPH_FREEZE_ABI_VERSION) {
        hala_graph_freeze_workspace_entry_release(entry);
    } else {
        memset(entry, 0, sizeof(*entry));
    }
    entry->abi_version = HALA_GRAPH_FREEZE_ABI_VERSION;

    hala_graph_freeze_copy_text(
        entry->entry_id,
        sizeof(entry->entry_id),
        hala_graph_freeze_workspace_entry_id_v1);
    hala_graph_freeze_copy_text(
        entry->packet_id,
        sizeof(entry->packet_id),
        hala_graph_freeze_packet_id_v1);
    hala_graph_freeze_copy_text(
        entry->stage_name,
        sizeof(entry->stage_name),
        hala_graph_freeze_stage_v1);
    hala_graph_freeze_copy_text(
        entry->version_semantics,
        sizeof(entry->version_semantics),
        hala_graph_freeze_version_v1);
    hala_graph_freeze_copy_text(
        entry->template_bundle_asset_path,
        sizeof(entry->template_bundle_asset_path),
        hala_graph_freeze_template_bundle_asset_path_v1);
    hala_graph_freeze_copy_text(
        entry->public_sample_bundle_asset_path,
        sizeof(entry->public_sample_bundle_asset_path),
        hala_graph_freeze_public_sample_bundle_asset_path_v1);
    hala_graph_freeze_copy_text(
        entry->acceptance_manifest_asset_path,
        sizeof(entry->acceptance_manifest_asset_path),
        hala_graph_freeze_acceptance_manifest_asset_path_v1);
    hala_graph_freeze_copy_text(
        entry->table_contract_asset_path,
        sizeof(entry->table_contract_asset_path),
        hala_graph_freeze_table_contract_asset_path_v1);
    hala_graph_freeze_copy_text(
        entry->hardware_plan_asset_path,
        sizeof(entry->hardware_plan_asset_path),
        hala_graph_freeze_hardware_plan_asset_path_v1);

    entry->route_contracts = hala_graph_freeze_workspace_routes_v1;
    entry->route_contract_count = hala_graph_freeze_workspace_route_count();
    entry->template_assets = hala_graph_freeze_template_assets_v1;
    entry->template_asset_count = hala_graph_freeze_template_asset_count();
    entry->public_samples = hala_graph_freeze_public_samples_v1;
    entry->public_sample_count = hala_graph_freeze_public_sample_count();
    entry->stage_checklist = hala_graph_freeze_stage_checklist_v1;
    entry->stage_checklist_count = hala_graph_freeze_stage_checklist_count();
    entry->formal_asset_return_paths = hala_graph_freeze_formal_asset_return_paths_v1;
    entry->formal_asset_return_path_count = hala_graph_freeze_formal_asset_return_path_count();
    entry->table_contracts = hala_graph_freeze_table_contracts_v1;
    entry->table_contract_count = hala_graph_freeze_table_contract_count();
    entry->hardware_plans = hala_graph_freeze_hardware_plans_v1;
    entry->hardware_plan_count = hala_graph_freeze_hardware_plan_count();
    entry->integration_target_count = hala_graph_freeze_integration_target_count();
    if (entry->integration_target_count > HALA_GRAPH_ENTRYPOINT_MAX) {
        st = (hala_status_t)HALA_ERR_RESOURCE;
        goto fail;
    }
    for (i = 0; i < entry->integration_target_count; ++i) {
        entry->integration_targets[i] = hala_graph_freeze_integration_target_at(i);
        if (!entry->integration_targets[i]) {
            st = (hala_status_t)HALA_ERR_STATE;
            goto fail;
        }
    }

    entry->frozen_asset_count = hala_graph_freeze_frozen_asset_count();
    for (i = 0; i < entry->frozen_asset_count; ++i) {
        const char* asset_path = hala_graph_freeze_frozen_asset_path_at(i);
        if (asset_path && hala_graph_freeze_path_exists(asset_path)) {
            entry->present_asset_count += 1;
        }
    }
    entry->asset_inventory_ready =
        entry->frozen_asset_count > 0 &&
        entry->present_asset_count == entry->frozen_asset_count;
    st = hala_graph_freeze_workspace_push_note(
        entry,
        entry->asset_inventory_ready,
        "asset_inventory",
        "all frozen graph asset paths are present on disk",
        "one or more frozen graph asset paths are missing on disk");
    if (st != HALA_OK) {
        goto fail;
    }

    entry->bundle_assets_ready =
        hala_graph_freeze_path_exists(entry->template_bundle_asset_path) &&
        hala_graph_freeze_path_exists(entry->public_sample_bundle_asset_path) &&
        hala_graph_freeze_path_exists(entry->acceptance_manifest_asset_path) &&
        hala_graph_freeze_path_exists(entry->table_contract_asset_path) &&
        hala_graph_freeze_path_exists(entry->hardware_plan_asset_path);
    st = hala_graph_freeze_workspace_push_note(
        entry,
        entry->bundle_assets_ready,
        "bundle_assets",
        "bundle-level graph freeze assets are present",
        "bundle-level graph freeze assets are missing");
    if (st != HALA_OK) {
        goto fail;
    }

    entry->route_contract_ready = 1;
    for (i = 0; i < entry->route_contract_count; ++i) {
        const hala_graph_workspace_route_t* route = &entry->route_contracts[i];
        int32_t j = 0;
        int route_ok =
            route->public_asset &&
            route->target[0] != '\0' &&
            route->scheduler_lane[0] != '\0' &&
            route->project_space_family[0] != '\0' &&
            route->package_kind_count > 0 &&
            route->required_object_count > 0 &&
            route->workflow_lane_count > 0 &&
            hala_graph_freeze_has_integration_target(route->target);
        for (j = 0; route_ok && j < route->package_kind_count; ++j) {
            if (route->package_kinds[j][0] == '\0') {
                route_ok = 0;
            }
        }
        for (j = 0; route_ok && j < route->required_object_count; ++j) {
            if (!hala_graph_freeze_find_formal_object(route->required_objects[j])) {
                route_ok = 0;
            }
        }
        for (j = 0; route_ok && j < route->workflow_lane_count; ++j) {
            if (!hala_graph_freeze_has_workflow_lane(route->workflow_lanes[j])) {
                route_ok = 0;
            }
        }
        entry->route_contract_ready = entry->route_contract_ready && route_ok;
        st = hala_graph_freeze_workspace_push_note(
            entry,
            route_ok,
            route->route_id,
            "workspace route contract is ready",
            "workspace route contract is inconsistent with frozen packet metadata");
        if (st != HALA_OK) {
            goto fail;
        }
    }
    st = hala_graph_freeze_workspace_push_note(
        entry,
        entry->route_contract_ready,
        "route_contracts",
        "graph workspace routes align with frozen integration targets and objects",
        "graph workspace routes drift from frozen integration targets or formal objects");
    if (st != HALA_OK) {
        goto fail;
    }

    entry->public_sample_ready = 1;
    for (i = 0; i < entry->public_sample_count; ++i) {
        const hala_graph_public_sample_t* sample = &entry->public_samples[i];
        int32_t j = 0;
        int sample_ok =
            sample->public_asset &&
            sample->asset_path[0] != '\0' &&
            sample->package_kind_count > 0 &&
            sample->integration_target_count > 0 &&
            sample->workflow_lane_count > 0 &&
            sample->object_count > 0 &&
            hala_graph_freeze_path_exists(sample->asset_path);
        for (j = 0; sample_ok && j < sample->workflow_lane_count; ++j) {
            if (!hala_graph_freeze_has_workflow_lane(sample->workflow_lanes[j])) {
                sample_ok = 0;
            }
        }
        for (j = 0; sample_ok && j < sample->object_count; ++j) {
            if (!hala_graph_freeze_find_formal_object(sample->object_ids[j])) {
                sample_ok = 0;
            }
        }
        for (j = 0; sample_ok && j < sample->integration_target_count; ++j) {
            if (!hala_graph_freeze_has_integration_target(sample->integration_targets[j])) {
                sample_ok = 0;
            }
        }
        for (j = 0; sample_ok && j < sample->package_kind_count; ++j) {
            if (sample->package_kinds[j][0] == '\0') {
                sample_ok = 0;
            }
        }
        for (j = 0; sample_ok && j < entry->route_contract_count; ++j) {
            if (!hala_graph_freeze_route_sample_overlap(
                    &entry->route_contracts[j],
                    sample)) {
                sample_ok = 0;
            }
        }
        entry->public_sample_ready = entry->public_sample_ready && sample_ok;
        st = hala_graph_freeze_workspace_push_note(
            entry,
            sample_ok,
            sample->sample_id,
            "public sample is routable across the frozen graph workspace",
            "public sample is missing frozen route coverage or object linkage");
        if (st != HALA_OK) {
            goto fail;
        }
    }
    st = hala_graph_freeze_workspace_push_note(
        entry,
        entry->public_sample_ready,
        "public_samples",
        "public graph samples cover the frozen workspace routes",
        "public graph samples do not cover the frozen workspace routes");
    if (st != HALA_OK) {
        goto fail;
    }

    entry->stage_checklist_ready = 1;
    for (i = 0; i < entry->stage_checklist_count; ++i) {
        const hala_graph_stage_checklist_t* item = &entry->stage_checklist[i];
        int32_t j = 0;
        int item_ok =
            strcmp(item->status, "frozen") == 0 &&
            item->deliverable_count > 0 &&
            item->owner_workflow_count > 0 &&
            item->evidence_asset_count > 0 &&
            item->objective[0] != '\0' &&
            item->completion_signal[0] != '\0';
        for (j = 0; item_ok && j < item->owner_workflow_count; ++j) {
            if (!hala_graph_freeze_has_workflow_lane(item->owner_workflows[j])) {
                item_ok = 0;
            }
        }
        for (j = 0; item_ok && j < item->evidence_asset_count; ++j) {
            if (!hala_graph_freeze_path_exists(item->evidence_assets[j])) {
                item_ok = 0;
            }
        }
        entry->stage_checklist_ready = entry->stage_checklist_ready && item_ok;
        st = hala_graph_freeze_workspace_push_note(
            entry,
            item_ok,
            item->area,
            "stage checklist item is frozen with evidence",
            "stage checklist item is missing evidence or workflow ownership");
        if (st != HALA_OK) {
            goto fail;
        }
    }
    st = hala_graph_freeze_workspace_push_note(
        entry,
        entry->stage_checklist_ready,
        "stage_checklist",
        "graph stage checklist is frozen and evidenced",
        "graph stage checklist is missing frozen evidence coverage");
    if (st != HALA_OK) {
        goto fail;
    }

    entry->table_contract_coverage_ready =
        hala_graph_freeze_workspace_table_contract_coverage();
    st = hala_graph_freeze_workspace_push_note(
        entry,
        entry->table_contract_coverage_ready,
        "table_contracts",
        "graph table contracts match every frozen warehouse schema",
        "graph table contracts do not match one or more frozen warehouse schemas");
    if (st != HALA_OK) {
        goto fail;
    }

    entry->formal_asset_return_ready = 1;
    for (i = 0; i < entry->formal_asset_return_path_count; ++i) {
        const hala_graph_formal_asset_return_path_t* path =
            &entry->formal_asset_return_paths[i];
        const hala_graph_formal_object_t* source =
            hala_graph_freeze_find_formal_object(path->source_object_id);
        const hala_graph_formal_object_t* target =
            hala_graph_freeze_find_formal_object(path->target_object_id);
        int32_t j = 0;
        int path_ok =
            path->return_id[0] != '\0' &&
            path->target_asset_path[0] != '\0' &&
            path->artifact_kind[0] != '\0' &&
            path->workflow_lane[0] != '\0' &&
            path->require_lineage &&
            path->require_diagnostics &&
            source != NULL &&
            target != NULL &&
            hala_graph_freeze_path_exists(path->target_asset_path) &&
            hala_graph_freeze_has_workflow_lane(path->workflow_lane) &&
            strcmp(
                path->artifact_kind,
                hala_graph_freeze_object_kind_artifact(target->object_kind)) == 0;
        for (j = 0; path_ok && j < path->integration_target_count; ++j) {
            if (!hala_graph_freeze_has_integration_target(path->integration_targets[j])) {
                path_ok = 0;
            }
        }
        entry->formal_asset_return_ready = entry->formal_asset_return_ready && path_ok;
        st = hala_graph_freeze_workspace_push_note(
            entry,
            path_ok,
            "return_path",
            "formal asset return path is ready",
            "formal asset return path is inconsistent with frozen object metadata");
        if (st != HALA_OK) {
            goto fail;
        }
    }
    st = hala_graph_freeze_workspace_push_note(
        entry,
        entry->formal_asset_return_ready,
        "return_paths",
        "formal graph asset return paths preserve lineage and diagnostics",
        "formal graph asset return paths are missing lineage, diagnostics, or target coverage");
    if (st != HALA_OK) {
        goto fail;
    }

    entry->hardware_plan_ready = 1;
    for (i = 0; i < entry->hardware_plan_count; ++i) {
        const hala_graph_hardware_plan_t* plan = &entry->hardware_plans[i];
        int32_t j = 0;
        int lane_ok = 0;
        int plan_ok =
            plan->lane_id[0] != '\0' &&
            plan->display_name[0] != '\0' &&
            plan->target_capability[0] != '\0' &&
            plan->scheduler_lane[0] != '\0' &&
            plan->acceleration_path[0] != '\0' &&
            plan->stable_fallback[0] != '\0' &&
            plan->promotion_gate[0] != '\0' &&
            hala_graph_freeze_has_internal_capability(plan->target_capability);
        for (j = 0; !lane_ok && j < hala_graph_freeze_hardware_lane_count(); ++j) {
            const char* lane = hala_graph_freeze_hardware_lane_at(j);
            if (lane && strcmp(lane, plan->lane_id) == 0) {
                lane_ok = 1;
            }
        }
        plan_ok = plan_ok && lane_ok;
        entry->hardware_plan_ready = entry->hardware_plan_ready && plan_ok;
        st = hala_graph_freeze_workspace_push_note(
            entry,
            plan_ok,
            plan->lane_id,
            "hardware plan keeps a stable fallback path",
            "hardware plan is missing a stable fallback, lane, or promotion gate");
        if (st != HALA_OK) {
            goto fail;
        }
    }
    st = hala_graph_freeze_workspace_push_note(
        entry,
        entry->hardware_plan_ready,
        "hardware_plans",
        "hardware plans preserve stable fallback semantics",
        "hardware plans are missing stable fallback semantics");
    if (st != HALA_OK) {
        goto fail;
    }

    entry->acceptance_ready = 1;
    for (i = 0; i < hala_graph_freeze_acceptance_case_count(); ++i) {
        hala_graph_acceptance_result_t result;
        memset(&result, 0, sizeof(result));
        if (hala_graph_freeze_acceptance_result_at(i, &result) != HALA_OK ||
            !result.passed ||
            result.metric_count <= 0) {
            entry->acceptance_ready = 0;
        }
    }
    st = hala_graph_freeze_workspace_push_note(
        entry,
        entry->acceptance_ready,
        "acceptance",
        "all frozen graph acceptance cases pass",
        "one or more frozen graph acceptance cases are failing");
    if (st != HALA_OK) {
        goto fail;
    }

    entry->workspace_ready =
        entry->asset_inventory_ready &&
        entry->bundle_assets_ready &&
        entry->route_contract_ready &&
        entry->public_sample_ready &&
        entry->stage_checklist_ready &&
        entry->table_contract_coverage_ready &&
        entry->formal_asset_return_ready &&
        entry->hardware_plan_ready &&
        entry->acceptance_ready;
    st = hala_graph_freeze_workspace_push_note(
        entry,
        entry->workspace_ready,
        "workspace_entry",
        "graph foundation workspace entry is ready for unified routing",
        "graph foundation workspace entry still has frozen-surface gaps");
    if (st != HALA_OK) {
        goto fail;
    }

    return HALA_OK;

fail:
    hala_graph_freeze_workspace_entry_release(entry);
    return st;
}

hala_status_t hala_graph_freeze_workspace_entry_validate(
    const hala_graph_freeze_workspace_entry_t* entry)
{
    int32_t i = 0;
    int ready = 0;

    if (!entry) {
        return HALA_ERR_NULL_PTR;
    }
    if (entry->abi_version != HALA_GRAPH_FREEZE_ABI_VERSION) {
        return (hala_status_t)HALA_ERR_STATE;
    }
    if (strcmp(entry->entry_id, hala_graph_freeze_workspace_entry_id_v1) != 0 ||
        strcmp(entry->packet_id, hala_graph_freeze_packet_id_v1) != 0 ||
        strcmp(entry->stage_name, hala_graph_freeze_stage_v1) != 0 ||
        strcmp(entry->version_semantics, hala_graph_freeze_version_v1) != 0 ||
        strcmp(entry->template_bundle_asset_path, hala_graph_freeze_template_bundle_asset_path_v1) != 0 ||
        strcmp(entry->public_sample_bundle_asset_path,
            hala_graph_freeze_public_sample_bundle_asset_path_v1) != 0 ||
        strcmp(entry->acceptance_manifest_asset_path,
            hala_graph_freeze_acceptance_manifest_asset_path_v1) != 0 ||
        strcmp(entry->table_contract_asset_path,
            hala_graph_freeze_table_contract_asset_path_v1) != 0 ||
        strcmp(entry->hardware_plan_asset_path,
            hala_graph_freeze_hardware_plan_asset_path_v1) != 0) {
        return (hala_status_t)HALA_ERR_STATE;
    }
    if (!entry->route_contracts ||
        entry->route_contract_count != hala_graph_freeze_workspace_route_count() ||
        !entry->template_assets ||
        entry->template_asset_count != hala_graph_freeze_template_asset_count() ||
        !entry->public_samples ||
        entry->public_sample_count != hala_graph_freeze_public_sample_count() ||
        !entry->stage_checklist ||
        entry->stage_checklist_count != hala_graph_freeze_stage_checklist_count() ||
        !entry->formal_asset_return_paths ||
        entry->formal_asset_return_path_count != hala_graph_freeze_formal_asset_return_path_count() ||
        !entry->table_contracts ||
        entry->table_contract_count != hala_graph_freeze_table_contract_count() ||
        !entry->hardware_plans ||
        entry->hardware_plan_count != hala_graph_freeze_hardware_plan_count()) {
        return (hala_status_t)HALA_ERR_STATE;
    }
    if (entry->integration_target_count != hala_graph_freeze_integration_target_count() ||
        entry->integration_target_count > HALA_GRAPH_ENTRYPOINT_MAX) {
        return (hala_status_t)HALA_ERR_STATE;
    }
    for (i = 0; i < entry->integration_target_count; ++i) {
        const char* expected = hala_graph_freeze_integration_target_at(i);
        if (!expected || !entry->integration_targets[i] ||
            strcmp(entry->integration_targets[i], expected) != 0) {
            return (hala_status_t)HALA_ERR_STATE;
        }
    }
    if (entry->frozen_asset_count != hala_graph_freeze_frozen_asset_count() ||
        entry->present_asset_count > entry->frozen_asset_count) {
        return (hala_status_t)HALA_ERR_STATE;
    }
    if (entry->asset_inventory_ready !=
        (entry->present_asset_count == entry->frozen_asset_count &&
         entry->frozen_asset_count > 0)) {
        return (hala_status_t)HALA_ERR_STATE;
    }
    ready =
        entry->asset_inventory_ready &&
        entry->bundle_assets_ready &&
        entry->route_contract_ready &&
        entry->public_sample_ready &&
        entry->stage_checklist_ready &&
        entry->table_contract_coverage_ready &&
        entry->formal_asset_return_ready &&
        entry->hardware_plan_ready &&
        entry->acceptance_ready;
    if (!ready || !entry->workspace_ready) {
        return (hala_status_t)HALA_ERR_STATE;
    }
    if (!entry->diagnostics || entry->diagnostic_count <= 0) {
        return (hala_status_t)HALA_ERR_STATE;
    }
    return HALA_OK;
}

hala_status_t hala_graph_freeze_readiness_report_get(
    hala_graph_freeze_readiness_report_t* report)
{
    hala_graph_freeze_workspace_entry_t entry;
    hala_status_t st = HALA_OK;

    if (!report) {
        return HALA_ERR_NULL_PTR;
    }

    memset(report, 0, sizeof(*report));
    memset(&entry, 0, sizeof(entry));

    st = hala_graph_freeze_workspace_entry_build(&entry);
    if (st != HALA_OK) {
        hala_graph_freeze_workspace_entry_release(&entry);
        return st;
    }

    hala_graph_freeze_copy_text(
        report->packet_id,
        sizeof(report->packet_id),
        hala_graph_freeze_packet_id());
    hala_graph_freeze_copy_text(
        report->stage_name,
        sizeof(report->stage_name),
        hala_graph_freeze_stage_name());

    report->acceptance_all_passed = entry.acceptance_ready;
    report->workspace_ready = entry.workspace_ready;
    report->asset_inventory_ready = entry.asset_inventory_ready;
    report->bundle_assets_ready = entry.bundle_assets_ready;
    report->route_contract_ready = entry.route_contract_ready;
    report->public_sample_ready = entry.public_sample_ready;
    report->stage_checklist_ready = entry.stage_checklist_ready;
    report->table_contract_coverage_ready = entry.table_contract_coverage_ready;
    report->formal_asset_return_ready = entry.formal_asset_return_ready;
    report->hardware_plan_ready = entry.hardware_plan_ready;
    report->public_capability_count = hala_graph_freeze_public_capability_count();
    report->internal_validation_capability_count = hala_graph_freeze_internal_capability_count();
    report->formal_object_count = hala_graph_freeze_formal_object_count();
    report->acceptance_case_count = hala_graph_freeze_acceptance_case_count();
    report->bridge_plan_count = hala_graph_freeze_bridge_plan_count();
    report->stage_deliverable_count = hala_graph_freeze_stage_deliverable_count();
    report->stage_checklist_count = hala_graph_freeze_stage_checklist_count();
    report->template_asset_count = hala_graph_freeze_template_asset_count();
    report->public_sample_count = hala_graph_freeze_public_sample_count();
    report->route_contract_count = hala_graph_freeze_workspace_route_count();
    report->formal_asset_return_path_count = hala_graph_freeze_formal_asset_return_path_count();
    report->hardware_plan_count = hala_graph_freeze_hardware_plan_count();
    report->missing_delivery_category_count =
        hala_graph_freeze_collect_missing_delivery_categories(
            report->missing_delivery_categories,
            HALA_GRAPH_ENTRYPOINT_MAX);
    report->pending_first_usable_promotion_count =
        hala_graph_freeze_collect_pending_promotions_for_stage(
            "first_usable_capability",
            report->pending_first_usable_promotion_ids,
            HALA_GRAPH_ENTRYPOINT_MAX);
    report->ready =
        entry.workspace_ready &&
        report->missing_delivery_category_count == 0;

    hala_graph_freeze_workspace_entry_release(&entry);
    return HALA_OK;
}

hala_status_t hala_graph_first_usable_readiness_report_get(
    hala_graph_first_usable_readiness_report_t* report)
{
    hala_graph_freeze_readiness_report_t freeze_report;
    if (!report) {
        return HALA_ERR_NULL_PTR;
    }

    memset(report, 0, sizeof(*report));
    memset(&freeze_report, 0, sizeof(freeze_report));

    if (hala_graph_freeze_readiness_report_get(&freeze_report) != HALA_OK) {
        return (hala_status_t)HALA_ERR_STATE;
    }

    hala_graph_freeze_copy_text(
        report->packet_id,
        sizeof(report->packet_id),
        freeze_report.packet_id);
    hala_graph_freeze_copy_text(
        report->current_stage,
        sizeof(report->current_stage),
        freeze_report.stage_name);
    hala_graph_freeze_copy_text(
        report->target_stage,
        sizeof(report->target_stage),
        "first_usable_capability");
    hala_graph_freeze_copy_text(
        report->target_stage_focus,
        sizeof(report->target_stage_focus),
        hala_graph_freeze_phase_progression_focus(report->target_stage));

    report->foundation_ready = freeze_report.ready;
    report->acceptance_all_passed = freeze_report.acceptance_all_passed;
    report->public_capability_count = freeze_report.public_capability_count;
    report->internal_validation_capability_count =
        freeze_report.internal_validation_capability_count;
    report->deliverable_count = freeze_report.stage_deliverable_count;
    report->integration_target_count = hala_graph_freeze_integration_target_count();
    report->hardware_lane_count = hala_graph_freeze_hardware_lane_count();
    report->pending_promotion_count =
        hala_graph_freeze_collect_pending_promotions_for_stage(
            report->target_stage,
            report->pending_promotion_capability_ids,
            HALA_GRAPH_ENTRYPOINT_MAX);
    report->blocking_bridge_count =
        hala_graph_freeze_collect_blocking_bridge_ids(
            report->blocking_bridge_ids,
            HALA_GRAPH_ENTRYPOINT_MAX);
    report->missing_delivery_category_count =
        hala_graph_freeze_collect_missing_delivery_categories(
            report->missing_delivery_categories,
            HALA_GRAPH_ENTRYPOINT_MAX);

    if (!report->foundation_ready) {
        hala_graph_freeze_add_blocking_reason(
            report->blocking_reasons,
            &report->blocking_reason_count,
            "graph foundation freeze is not yet green");
    }
    if (!report->acceptance_all_passed) {
        hala_graph_freeze_add_blocking_reason(
            report->blocking_reasons,
            &report->blocking_reason_count,
            "graph acceptance cases are still failing");
    }
    if (report->pending_promotion_count == 0) {
        hala_graph_freeze_add_blocking_reason(
            report->blocking_reasons,
            &report->blocking_reason_count,
            "first usable graph promotion queue is empty");
    }
    if (report->blocking_bridge_count > 0) {
        hala_graph_freeze_add_blocking_reason(
            report->blocking_reasons,
            &report->blocking_reason_count,
            "one or more graph bridge references are missing first usable exit plans");
    }
    if (report->missing_delivery_category_count > 0) {
        hala_graph_freeze_add_blocking_reason(
            report->blocking_reasons,
            &report->blocking_reason_count,
            "graph stage deliverables are missing required delivery categories");
    }

    report->ready = (report->blocking_reason_count == 0) ? 1 : 0;
    hala_graph_freeze_copy_text(
        report->status,
        sizeof(report->status),
        report->ready ? "ready" : "blocked");
    return HALA_OK;
}

static hala_status_t hala_graph_freeze_first_usable_gate_eval_csr_csc(
    const hala_graph_promotion_rule_t* rule,
    hala_graph_first_usable_promotion_gate_t* gate)
{
    hala_status_t st = HALA_OK;
    hala_graph_acceptance_result_t acceptance;
    hala_graph_store_t knowledge;
    hala_graph_store_t transport;
    hala_graph_store_t imported_graphml;
    hala_graph_store_t imported_gexf;
    hala_graph_compare_t compare;
    double correctness_floor = 0.0;
    double projected_ratio = 0.0;
    double sample_ratio = 0.0;
    double flow_ready = 0.0;
    double diagnostic_ready = 0.0;
    double trace_ready = 0.0;
    int graphml_ready = 0;
    int gexf_ready = 0;
    char graphml_path[HALA_GRAPH_TEMP_PATH_MAX];
    char gexf_path[HALA_GRAPH_TEMP_PATH_MAX];

    if (!rule || !gate) {
        return HALA_ERR_NULL_PTR;
    }

    memset(&acceptance, 0, sizeof(acceptance));
    memset(&knowledge, 0, sizeof(knowledge));
    memset(&transport, 0, sizeof(transport));
    memset(&imported_graphml, 0, sizeof(imported_graphml));
    memset(&imported_gexf, 0, sizeof(imported_gexf));
    memset(&compare, 0, sizeof(compare));
    memset(graphml_path, 0, sizeof(graphml_path));
    memset(gexf_path, 0, sizeof(gexf_path));
    hala_graph_freeze_first_usable_gate_clear(gate, rule);

    st = hala_graph_freeze_acceptance_result_by_case("transport_replay_path_chain", &acceptance);
    if (st != HALA_OK) {
        goto cleanup;
    }
    if (!hala_graph_freeze_acceptance_lookup_metric(&acceptance, "correctness_floor", &correctness_floor) ||
        !hala_graph_freeze_acceptance_lookup_metric(&acceptance, "min_compression_ratio", &projected_ratio) ||
        !hala_graph_freeze_acceptance_lookup_metric(&acceptance, "sample_compression_ratio", &sample_ratio) ||
        !hala_graph_freeze_acceptance_lookup_metric(&acceptance, "flow_benchmark_ready", &flow_ready) ||
        !hala_graph_freeze_acceptance_lookup_metric(
            &acceptance, "diagnostic_trace_completeness", &diagnostic_ready) ||
        !hala_graph_freeze_acceptance_lookup_metric(
            &acceptance, "version_trace_required", &trace_ready)) {
        st = (hala_status_t)HALA_ERR_STATE;
        goto cleanup;
    }

    st = hala_graph_freeze_build_transport_replayed_sample(&transport);
    if (st != HALA_OK) {
        goto cleanup;
    }
    st = hala_graph_freeze_build_knowledge_graph_sample(&knowledge);
    if (st != HALA_OK) {
        goto cleanup;
    }

    if (!hala_graph_freeze_make_temp_path(graphml_path, sizeof(graphml_path), "hgm") ||
        !hala_graph_freeze_make_temp_path(gexf_path, sizeof(gexf_path), "hgx")) {
        st = (hala_status_t)HALA_ERR_STATE;
        goto cleanup;
    }

    st = hala_graph_store_export_graphml(&transport, graphml_path);
    if (st != HALA_OK) {
        goto cleanup;
    }
    st = hala_graph_store_import_graphml(&imported_graphml, graphml_path);
    if (st != HALA_OK) {
        goto cleanup;
    }
    st = hala_graph_store_compare(&transport, &imported_graphml, &compare);
    if (st != HALA_OK) {
        goto cleanup;
    }
    graphml_ready =
        hala_graph_freeze_file_contains(graphml_path, "attr.name=\"weight\"") &&
        hala_graph_freeze_file_contains(graphml_path, "key=\"e_weight\">6</data>") &&
        imported_graphml.meta.source_format == HALA_GRAPH_FORMAT_GRAPHML &&
        compare.same_direction &&
        compare.same_node_count &&
        compare.same_edge_count;

    memset(&compare, 0, sizeof(compare));
    st = hala_graph_store_export_gexf(&knowledge, gexf_path);
    if (st != HALA_OK) {
        goto cleanup;
    }
    st = hala_graph_store_import_gexf(&imported_gexf, gexf_path);
    if (st != HALA_OK) {
        goto cleanup;
    }
    st = hala_graph_store_compare(&knowledge, &imported_gexf, &compare);
    if (st != HALA_OK) {
        goto cleanup;
    }
    gexf_ready =
        hala_graph_freeze_file_contains(gexf_path, "weight=\"1\"") &&
        hala_graph_freeze_file_contains(gexf_path, "label=\"HaLa\"") &&
        imported_gexf.meta.source_format == HALA_GRAPH_FORMAT_GEXF &&
        compare.same_direction &&
        compare.same_node_count &&
        compare.same_edge_count;

    hala_graph_freeze_first_usable_gate_add_metric(gate, "correctness_floor", correctness_floor);
    hala_graph_freeze_first_usable_gate_add_metric(
        gate, "interop_graphml_ready", graphml_ready ? 1.0 : 0.0);
    hala_graph_freeze_first_usable_gate_add_metric(
        gate, "interop_gexf_ready", gexf_ready ? 1.0 : 0.0);
    hala_graph_freeze_first_usable_gate_add_metric(
        gate, "projected_compression_ratio", projected_ratio);
    hala_graph_freeze_first_usable_gate_add_metric(
        gate, "sample_compression_ratio", sample_ratio);
    hala_graph_freeze_first_usable_gate_add_metric(gate, "flow_benchmark_ready", flow_ready);
    hala_graph_freeze_first_usable_gate_add_metric(
        gate, "diagnostic_trace_completeness", diagnostic_ready);
    hala_graph_freeze_first_usable_gate_add_metric(
        gate, "version_trace_required", trace_ready);

    gate->ready =
        correctness_floor + HALA_GRAPH_TOL >= hala_graph_freeze_thresholds_v1.correctness_floor &&
        graphml_ready &&
        gexf_ready &&
        projected_ratio + HALA_GRAPH_TOL >= hala_graph_freeze_thresholds_v1.min_compression_ratio &&
        flow_ready + HALA_GRAPH_TOL >= 1.0 &&
        diagnostic_ready + HALA_GRAPH_TOL >= 1.0 &&
        trace_ready + HALA_GRAPH_TOL >= 1.0;
    hala_graph_freeze_copy_text(
        gate->status,
        sizeof(gate->status),
        gate->ready ? "ready" : "blocked");
    hala_graph_freeze_copy_text(
        gate->summary,
        sizeof(gate->summary),
        gate->ready ?
            "GraphML and GEXF interop stay green and the projected CSR/CSC compression ratio clears the first usable gate." :
            "CSR/CSC promotion is blocked because interop parity or compression gate metrics are below the first usable target.");

cleanup:
    if (graphml_path[0] != '\0') {
        (void)remove(graphml_path);
    }
    if (gexf_path[0] != '\0') {
        (void)remove(gexf_path);
    }
    hala_graph_store_release(&knowledge);
    hala_graph_store_release(&transport);
    hala_graph_store_release(&imported_graphml);
    hala_graph_store_release(&imported_gexf);
    return st;
}

static hala_status_t hala_graph_freeze_first_usable_gate_eval_path_task(
    const hala_graph_promotion_rule_t* rule,
    hala_graph_first_usable_promotion_gate_t* gate)
{
    static const char* const expected_chain[] = {
        "warehouse_loaded",
        "replay_applied",
        "csr_csc_ready",
        "multi_source_dijkstra_completed"
    };
    hala_status_t st = HALA_OK;
    hala_graph_acceptance_result_t acceptance;
    hala_graph_store_t transport;
    hala_graph_path_task_t task;
    double correctness_floor = 0.0;
    double diagnostic_ready = 0.0;
    double trace_ready = 0.0;
    double table_contract_ready = 0.0;
    double stable_counter_ready = 0.0;
    double execution_chain_ready = 0.0;
    double target_distance_ready = 0.0;

    if (!rule || !gate) {
        return HALA_ERR_NULL_PTR;
    }

    memset(&acceptance, 0, sizeof(acceptance));
    memset(&transport, 0, sizeof(transport));
    memset(&task, 0, sizeof(task));
    hala_graph_freeze_first_usable_gate_clear(gate, rule);

    st = hala_graph_freeze_acceptance_result_by_case("transport_replay_path_chain", &acceptance);
    if (st != HALA_OK) {
        goto cleanup;
    }
    if (!hala_graph_freeze_acceptance_lookup_metric(&acceptance, "correctness_floor", &correctness_floor) ||
        !hala_graph_freeze_acceptance_lookup_metric(
            &acceptance, "diagnostic_trace_completeness", &diagnostic_ready) ||
        !hala_graph_freeze_acceptance_lookup_metric(
            &acceptance, "version_trace_required", &trace_ready) ||
        !hala_graph_freeze_acceptance_lookup_metric(
            &acceptance, "table_contract_ready", &table_contract_ready)) {
        st = (hala_status_t)HALA_ERR_STATE;
        goto cleanup;
    }

    st = hala_graph_freeze_build_transport_replayed_sample(&transport);
    if (st != HALA_OK) {
        goto cleanup;
    }
    st = hala_graph_freeze_build_path_task_sample(&transport, &task);
    if (st != HALA_OK) {
        goto cleanup;
    }

    stable_counter_ready =
        (task.algorithm == HALA_GRAPH_PATH_MULTI_SOURCE_DIJKSTRA &&
         strcmp(task.benchmark_group, "graph_path_stable_chain") == 0 &&
         task.push_count == 6 &&
         task.pop_count == 6 &&
         task.relax_count == 4) ? 1.0 : 0.0;
    execution_chain_ready =
        hala_graph_freeze_execution_chain_matches(
            task.execution_chain_count,
            task.execution_chain,
            expected_chain,
            HALA_GRAPH_COUNT_OF(expected_chain)) ? 1.0 : 0.0;
    target_distance_ready =
        (task.sources != NULL &&
         task.source_count == 2 &&
         task.sources[0] == 0 &&
         task.sources[1] == 1 &&
         task.target == 4 &&
         task.distances != NULL &&
         task.parents != NULL &&
         transport.node_count > 4 &&
         fabs(task.distances[4] - 6.0) <= HALA_GRAPH_TOL &&
         task.parents[4] == 0) ? 1.0 : 0.0;

    hala_graph_freeze_first_usable_gate_add_metric(gate, "correctness_floor", correctness_floor);
    hala_graph_freeze_first_usable_gate_add_metric(
        gate, "stable_counter_ready", stable_counter_ready);
    hala_graph_freeze_first_usable_gate_add_metric(
        gate, "execution_chain_ready", execution_chain_ready);
    hala_graph_freeze_first_usable_gate_add_metric(
        gate, "target_distance_ready", target_distance_ready);
    hala_graph_freeze_first_usable_gate_add_metric(
        gate, "diagnostic_trace_completeness", diagnostic_ready);
    hala_graph_freeze_first_usable_gate_add_metric(
        gate, "version_trace_required", trace_ready);
    hala_graph_freeze_first_usable_gate_add_metric(
        gate, "table_contract_ready", table_contract_ready);

    gate->ready =
        correctness_floor + HALA_GRAPH_TOL >= hala_graph_freeze_thresholds_v1.correctness_floor &&
        stable_counter_ready + HALA_GRAPH_TOL >= 1.0 &&
        execution_chain_ready + HALA_GRAPH_TOL >= 1.0 &&
        target_distance_ready + HALA_GRAPH_TOL >= 1.0 &&
        diagnostic_ready + HALA_GRAPH_TOL >= 1.0 &&
        trace_ready + HALA_GRAPH_TOL >= 1.0 &&
        table_contract_ready + HALA_GRAPH_TOL >= 1.0;
    hala_graph_freeze_copy_text(
        gate->status,
        sizeof(gate->status),
        gate->ready ? "ready" : "blocked");
    hala_graph_freeze_copy_text(
        gate->summary,
        sizeof(gate->summary),
        gate->ready ?
            "Path-task diagnostics, lineage, counters, and execution-chain checkpoints remain stable across the replayed transport sample." :
            "Path-task promotion is blocked because the replayed transport gate did not keep stable counters, lineage, or diagnostics.");

cleanup:
    hala_graph_path_task_release(&task);
    hala_graph_store_release(&transport);
    return st;
}

int32_t hala_graph_freeze_first_usable_promotion_gate_count(void)
{
    return hala_graph_freeze_first_usable_promotion_rule_count_internal();
}

hala_status_t hala_graph_freeze_first_usable_promotion_gate_at(
    int32_t index,
    hala_graph_first_usable_promotion_gate_t* gate)
{
    const hala_graph_promotion_rule_t* rule = NULL;
    if (!gate) {
        return HALA_ERR_NULL_PTR;
    }
    rule = hala_graph_freeze_first_usable_promotion_rule_at_internal(index);
    if (!rule) {
        return HALA_ERR_INDEX;
    }
    return hala_graph_freeze_first_usable_promotion_gate_by_capability(rule->capability_id, gate);
}

hala_status_t hala_graph_freeze_first_usable_promotion_gate_by_capability(
    const char* capability_id,
    hala_graph_first_usable_promotion_gate_t* gate)
{
    const hala_graph_promotion_rule_t* rule = NULL;
    if (!capability_id || !gate) {
        return HALA_ERR_NULL_PTR;
    }
    rule = hala_graph_freeze_promotion_rule_for_capability(capability_id);
    if (!rule || strcmp(rule->target_stage, "first_usable_capability") != 0) {
        return HALA_ERR_INDEX;
    }
    if (strcmp(rule->capability_id, "csr_csc_compression") == 0) {
        return hala_graph_freeze_first_usable_gate_eval_csr_csc(rule, gate);
    }
    if (strcmp(rule->capability_id, "path_analysis_task_sheet") == 0) {
        return hala_graph_freeze_first_usable_gate_eval_path_task(rule, gate);
    }
    return HALA_ERR_NOT_IMPLEMENTED;
}

hala_status_t hala_graph_freeze_load_builtin_warehouse(
    const char* object_id,
    hala_graph_store_t* store)
{
    hala_status_t st = HALA_OK;
    if (!store) {
        return HALA_ERR_NULL_PTR;
    }
    st = hala_graph_freeze_expect_formal_object_kind(object_id, HALA_GRAPH_OBJECT_WAREHOUSE);
    if (st != HALA_OK) {
        return st;
    }
    st = hala_graph_freeze_build_workspace_store(object_id, store);
    if (st == HALA_ERR_INDEX) {
        return HALA_ERR_NOT_IMPLEMENTED;
    }
    return st;
}

hala_status_t hala_graph_freeze_load_builtin_replay_set(
    const char* object_id,
    hala_graph_replay_set_t* replay)
{
    hala_graph_store_t store;
    hala_status_t st = HALA_OK;
    if (!replay) {
        return HALA_ERR_NULL_PTR;
    }
    st = hala_graph_freeze_expect_formal_object_kind(object_id, HALA_GRAPH_OBJECT_REPLAY_SET);
    if (st != HALA_OK) {
        return st;
    }
    memset(&store, 0, sizeof(store));
    if (strcmp(object_id, "dynamic-replay-transport-v1") == 0) {
        st = hala_graph_freeze_build_transport_replay_sample(&store, replay);
        hala_graph_store_release(&store);
        return st;
    }
    return HALA_ERR_NOT_IMPLEMENTED;
}

hala_status_t hala_graph_freeze_load_builtin_path_task(
    const char* object_id,
    hala_graph_path_task_t* task)
{
    hala_graph_store_t store;
    hala_status_t st = HALA_OK;
    if (!task) {
        return HALA_ERR_NULL_PTR;
    }
    st = hala_graph_freeze_expect_formal_object_kind(object_id, HALA_GRAPH_OBJECT_PATH_TASK);
    if (st != HALA_OK) {
        return st;
    }
    memset(&store, 0, sizeof(store));
    if (strcmp(object_id, "path-task-transport-replayed-v1") == 0) {
        st = hala_graph_freeze_build_transport_replayed_sample(&store);
        if (st == HALA_OK) {
            st = hala_graph_freeze_build_path_task_sample(&store, task);
        }
        hala_graph_store_release(&store);
        return st;
    }
    return HALA_ERR_NOT_IMPLEMENTED;
}

hala_status_t hala_graph_freeze_load_builtin_flow_benchmark(
    const char* object_id,
    hala_graph_flow_benchmark_t* benchmark)
{
    hala_graph_store_t store;
    hala_status_t st = HALA_OK;
    if (!benchmark) {
        return HALA_ERR_NULL_PTR;
    }
    st = hala_graph_freeze_expect_formal_object_kind(object_id, HALA_GRAPH_OBJECT_FLOW_BENCHMARK);
    if (st != HALA_OK) {
        return st;
    }
    memset(&store, 0, sizeof(store));
    if (strcmp(object_id, "flow-benchmark-transport-replayed-v1") == 0) {
        st = hala_graph_freeze_build_transport_replayed_sample(&store);
        if (st == HALA_OK) {
            st = hala_graph_freeze_build_max_flow_benchmark_sample(&store, benchmark);
        }
        hala_graph_store_release(&store);
        return st;
    }
    return HALA_ERR_NOT_IMPLEMENTED;
}

hala_status_t hala_graph_freeze_load_builtin_community_report(
    const char* object_id,
    hala_graph_community_report_t* report)
{
    hala_graph_store_t store;
    hala_status_t st = HALA_OK;
    if (!report) {
        return HALA_ERR_NULL_PTR;
    }
    st = hala_graph_freeze_expect_formal_object_kind(object_id, HALA_GRAPH_OBJECT_COMMUNITY_REPORT);
    if (st != HALA_OK) {
        return st;
    }
    memset(&store, 0, sizeof(store));
    if (strcmp(object_id, "community-report-network-v1") == 0) {
        st = hala_graph_freeze_build_community_network_sample(&store);
        if (st == HALA_OK) {
            st = hala_graph_freeze_build_community_report_sample(&store, report);
        }
        hala_graph_store_release(&store);
        return st;
    }
    return HALA_ERR_NOT_IMPLEMENTED;
}

int hala_graph_freeze_run_self_test(void)
{
    hala_graph_store_t knowledge;
    hala_graph_store_t transport;
    hala_graph_store_t community;
    hala_graph_store_t imported_graphml;
    hala_graph_store_t imported_gexf;
    hala_graph_store_t imported_csr;
    hala_graph_store_t imported_csc;
    hala_graph_replay_set_t replay;
    hala_graph_path_task_t task;
    hala_graph_flow_benchmark_t flow_benchmark;
    hala_graph_community_report_t report;
    hala_graph_freeze_workspace_entry_t workspace_entry;
    hala_graph_freeze_readiness_report_t freeze_readiness;
    hala_graph_first_usable_readiness_report_t first_usable;
    hala_graph_first_usable_promotion_gate_t promotion_gate;
    hala_graph_compare_t compare;
    hala_graph_acceptance_result_t acceptance;
    const hala_graph_phase_progression_step_t* phase = NULL;
    char fingerprint[32];
    char graphml_path[HALA_GRAPH_TEMP_PATH_MAX];
    char gexf_path[HALA_GRAPH_TEMP_PATH_MAX];
    char csr_path[HALA_GRAPH_TEMP_PATH_MAX];
    char csc_path[HALA_GRAPH_TEMP_PATH_MAX];
    int32_t i = 0;
    int fail = 0;
    memset(&knowledge, 0, sizeof(knowledge));
    memset(&transport, 0, sizeof(transport));
    memset(&community, 0, sizeof(community));
    memset(&imported_graphml, 0, sizeof(imported_graphml));
    memset(&imported_gexf, 0, sizeof(imported_gexf));
    memset(&imported_csr, 0, sizeof(imported_csr));
    memset(&imported_csc, 0, sizeof(imported_csc));
    memset(&replay, 0, sizeof(replay));
    memset(&task, 0, sizeof(task));
    memset(&flow_benchmark, 0, sizeof(flow_benchmark));
    memset(&report, 0, sizeof(report));
    memset(&workspace_entry, 0, sizeof(workspace_entry));
    memset(&freeze_readiness, 0, sizeof(freeze_readiness));
    memset(&first_usable, 0, sizeof(first_usable));
    memset(&promotion_gate, 0, sizeof(promotion_gate));
    memset(&compare, 0, sizeof(compare));
    memset(&acceptance, 0, sizeof(acceptance));
    memset(fingerprint, 0, sizeof(fingerprint));
    memset(graphml_path, 0, sizeof(graphml_path));
    memset(gexf_path, 0, sizeof(gexf_path));
    memset(csr_path, 0, sizeof(csr_path));
    memset(csc_path, 0, sizeof(csc_path));

    if (hala_graph_freeze_build_knowledge_graph_sample(&knowledge) != HALA_OK) ++fail;
    if (knowledge.node_count != 6 || knowledge.active_edge_count != 7) ++fail;
    if (hala_graph_store_fingerprint(&knowledge, fingerprint, sizeof(fingerprint)) != HALA_OK ||
        fingerprint[0] == '\0') ++fail;
    if (hala_graph_freeze_build_transport_replay_sample(&transport, &replay) != HALA_OK) ++fail;
    if (transport.active_edge_count != 6) ++fail;
    if (hala_graph_replay_apply(&replay, &transport, -1) != HALA_OK) ++fail;
    if (strcmp(transport.meta.object_id, "graph-warehouse-transport-replayed-v1") != 0) ++fail;
    if (transport.active_edge_count != 6) ++fail;
    if (hala_graph_freeze_build_path_task_sample(&transport, &task) != HALA_OK) ++fail;
    if (!task.distances || fabs(task.distances[4] - 6.0) > HALA_GRAPH_TOL) ++fail;
    if (!task.parents || task.parents[4] != 0) ++fail;
    if (strcmp(task.benchmark_group, "graph_path_stable_chain") != 0 ||
        task.execution_chain_count != 4 ||
        strcmp(task.execution_chain[2], "csr_csc_ready") != 0) ++fail;
    if (hala_graph_freeze_build_max_flow_benchmark_sample(&transport, &flow_benchmark) != HALA_OK) {
        ++fail;
    }
    if (fabs(flow_benchmark.max_flow_value - 8.0) > HALA_GRAPH_TOL ||
        fabs(flow_benchmark.min_cut_value - 8.0) > HALA_GRAPH_TOL ||
        flow_benchmark.augment_count != 2) ++fail;
    if (strcmp(flow_benchmark.benchmark_group, "graph_path_stable_chain") != 0 ||
        flow_benchmark.execution_chain_count != 5 ||
        flow_benchmark.source_partition_count != 3 ||
        flow_benchmark.sink_partition_count != 2 ||
        strcmp(flow_benchmark.execution_chain[4], "min_cut_completed") != 0) ++fail;
    if (hala_graph_freeze_build_community_network_sample(&community) != HALA_OK) ++fail;
    if (community.active_edge_count != 9) ++fail;
    if (hala_graph_freeze_build_community_report_sample(&community, &report) != HALA_OK) ++fail;
    if (report.community_count != 3 || report.bridge_count != 3) ++fail;
    if (hala_graph_store_compare(&knowledge, &transport, &compare) != HALA_OK) ++fail;
    if (!hala_graph_freeze_make_temp_path(graphml_path, sizeof(graphml_path), "hgm") ||
        hala_graph_store_export_graphml(&transport, graphml_path) != HALA_OK ||
        !hala_graph_freeze_file_contains(graphml_path, "attr.name=\"weight\"") ||
        !hala_graph_freeze_file_contains(graphml_path, "key=\"e_weight\">6</data>") ||
        hala_graph_store_import_graphml(&imported_graphml, graphml_path) != HALA_OK ||
        imported_graphml.meta.source_format != HALA_GRAPH_FORMAT_GRAPHML ||
        hala_graph_store_compare(&transport, &imported_graphml, &compare) != HALA_OK ||
        !compare.same_direction ||
        !compare.same_node_count ||
        !compare.same_edge_count) {
        ++fail;
    }
    if (graphml_path[0] != '\0') {
        (void)remove(graphml_path);
    }
    if (!hala_graph_freeze_make_temp_path(gexf_path, sizeof(gexf_path), "hgx") ||
        hala_graph_store_export_gexf(&knowledge, gexf_path) != HALA_OK ||
        !hala_graph_freeze_file_contains(gexf_path, "weight=\"1\"") ||
        !hala_graph_freeze_file_contains(gexf_path, "label=\"HaLa\"") ||
        hala_graph_store_import_gexf(&imported_gexf, gexf_path) != HALA_OK ||
        imported_gexf.meta.source_format != HALA_GRAPH_FORMAT_GEXF ||
        hala_graph_store_compare(&knowledge, &imported_gexf, &compare) != HALA_OK ||
        !compare.same_direction ||
        !compare.same_node_count ||
        !compare.same_edge_count) {
        ++fail;
    }
    if (gexf_path[0] != '\0') {
        (void)remove(gexf_path);
    }
    if (!hala_graph_freeze_make_temp_path(csr_path, sizeof(csr_path), "hgc") ||
        hala_graph_store_export_csr_binary(&transport, csr_path) != HALA_OK ||
        hala_graph_store_import_csr_binary(&imported_csr, csr_path) != HALA_OK ||
        imported_csr.meta.source_format != HALA_GRAPH_FORMAT_CSR_BINARY ||
        imported_csr.trace.step_count <= transport.trace.step_count ||
        strcmp(imported_csr.trace.steps[imported_csr.trace.step_count - 1].stage,
            "csr_binary_imported") != 0 ||
        hala_graph_store_compare(&transport, &imported_csr, &compare) != HALA_OK ||
        !compare.same_direction ||
        !compare.same_node_count ||
        !compare.same_edge_count) {
        ++fail;
    }
    if (csr_path[0] != '\0') {
        (void)remove(csr_path);
    }
    if (!hala_graph_freeze_make_temp_path(csc_path, sizeof(csc_path), "hgs") ||
        hala_graph_store_export_csc_binary(&knowledge, csc_path) != HALA_OK ||
        hala_graph_store_import_csc_binary(&imported_csc, csc_path) != HALA_OK ||
        imported_csc.meta.source_format != HALA_GRAPH_FORMAT_CSC_BINARY ||
        imported_csc.trace.step_count <= knowledge.trace.step_count ||
        strcmp(imported_csc.trace.steps[imported_csc.trace.step_count - 1].stage,
            "csc_binary_imported") != 0 ||
        hala_graph_store_compare(&knowledge, &imported_csc, &compare) != HALA_OK ||
        !compare.same_direction ||
        !compare.same_node_count ||
        !compare.same_edge_count) {
        ++fail;
    }
    if (csc_path[0] != '\0') {
        (void)remove(csc_path);
    }
    if (hala_graph_freeze_contract_count() < 4) ++fail;
    if (!hala_graph_freeze_contract_at(2) ||
        hala_graph_freeze_contract_at(2)->state != HALA_GRAPH_CONTRACT_FROZEN_SEMANTICS) ++fail;
    if (!hala_graph_freeze_contract_at(4) ||
        hala_graph_freeze_contract_at(4)->state != HALA_GRAPH_CONTRACT_FROZEN_SEMANTICS) ++fail;
    if (strcmp(hala_graph_freeze_packet_id(), "P1-GRAPH-FOUNDATION-001") != 0) ++fail;
    if (hala_graph_freeze_public_capability_count() != 8) ++fail;
    if (!hala_graph_freeze_public_capability_at(1) ||
        strcmp(hala_graph_freeze_public_capability_at(1), "warehouse_compare_and_archive") != 0) {
        ++fail;
    }
    if (!hala_graph_freeze_public_capability_at(4) ||
        strcmp(hala_graph_freeze_public_capability_at(4), "max_flow_min_cut_benchmark_hook") != 0) {
        ++fail;
    }
    if (hala_graph_freeze_internal_capability_count() != 5) ++fail;
    if (hala_graph_freeze_workflow_count() != 4) ++fail;
    if (hala_graph_freeze_formal_object_count() != 8) ++fail;
    if (hala_graph_freeze_acceptance_case_count() != 3) ++fail;
    if (hala_graph_freeze_bridge_plan_count() != 3) ++fail;
    if (hala_graph_freeze_template_asset_count() != 3) ++fail;
    if (hala_graph_freeze_stage_deliverable_count() != 8) ++fail;
    if (hala_graph_freeze_stage_checklist_count() != 4) ++fail;
    if (hala_graph_freeze_table_contract_count() != 6) ++fail;
    if (hala_graph_freeze_public_sample_count() != 3) ++fail;
    if (hala_graph_freeze_promotion_rule_count() != 3) ++fail;
    if (hala_graph_freeze_capability_commitment_count() != 8) ++fail;
    if (hala_graph_freeze_user_role_profile_count() != 2) ++fail;
    if (hala_graph_freeze_asset_index_count() != 8) ++fail;
    if (hala_graph_freeze_frozen_asset_count() != 17) ++fail;
    if (hala_graph_freeze_workspace_route_count() != 3) ++fail;
    if (hala_graph_freeze_formal_asset_return_path_count() != 6) ++fail;
    if (hala_graph_freeze_module_relationship_count() != 4) ++fail;
    if (hala_graph_freeze_packet_diagnostic_count() != 1) ++fail;
    if (hala_graph_freeze_hardware_plan_count() != 3) ++fail;
    if (hala_graph_freeze_phase_progression_count() != 4) ++fail;
    if (!hala_graph_freeze_frozen_asset_path_at(0) ||
        strcmp(hala_graph_freeze_frozen_asset_path_at(0),
            "rsrc/hala-graph/assets/graph_foundation_freeze.json") != 0 ||
        !hala_graph_freeze_frozen_asset_path_at(16) ||
        strcmp(hala_graph_freeze_frozen_asset_path_at(16),
            "rsrc/hala-graph/assets/community_report.json") != 0) ++fail;
    if (!hala_graph_freeze_stage_checklist_at(0) ||
        strcmp(hala_graph_freeze_stage_checklist_at(0)->area, "object_semantics") != 0 ||
        strcmp(hala_graph_freeze_stage_checklist_at(3)->status, "frozen") != 0) ++fail;
    if (!hala_graph_freeze_formal_asset_return_path_at(0) ||
        !hala_graph_freeze_formal_asset_return_path_at(0)->require_lineage ||
        !hala_graph_freeze_formal_asset_return_path_at(0)->require_diagnostics ||
        strcmp(hala_graph_freeze_formal_asset_return_path_at(1)->artifact_kind,
            "dynamic_replay_set") != 0 ||
        strcmp(hala_graph_freeze_formal_asset_return_path_at(4)->artifact_kind,
            "flow_benchmark_hook") != 0) ++fail;
    if (!hala_graph_freeze_table_contract_at(0) ||
        strcmp(hala_graph_freeze_table_contract_at(0)->storage_format, "parquet") != 0) ++fail;
    if (!hala_graph_freeze_hardware_plan_at(0) ||
        hala_graph_freeze_hardware_plan_at(0)->stable_fallback[0] == '\0') ++fail;
    phase = hala_graph_freeze_phase_progression_at(1);
    if (!phase ||
        strcmp(phase->stage, "first_usable_capability") != 0 ||
        strstr(phase->focus, "self-developed") == NULL) {
        ++fail;
    }
    if (!hala_graph_freeze_capability_commitment_at(2) ||
        hala_graph_freeze_capability_commitment_at(2)->covered_capability_count != 3 ||
        hala_graph_freeze_capability_commitment_at(5)->commitment_state !=
            HALA_GRAPH_CONTRACT_FROZEN_SEMANTICS ||
        hala_graph_freeze_capability_commitment_at(6)->commitment_state !=
            HALA_GRAPH_CONTRACT_INTERNAL_VALIDATION) ++fail;
    if (hala_graph_freeze_readiness_report_get(&freeze_readiness) != HALA_OK ||
        !freeze_readiness.ready ||
        !freeze_readiness.acceptance_all_passed ||
        freeze_readiness.missing_delivery_category_count != 0 ||
        freeze_readiness.pending_first_usable_promotion_count != 2) {
        ++fail;
    }
    if (hala_graph_first_usable_readiness_report_get(&first_usable) != HALA_OK ||
        !first_usable.ready ||
        strcmp(first_usable.status, "ready") != 0 ||
        strcmp(first_usable.current_stage, "base_freeze") != 0 ||
        strcmp(first_usable.target_stage, "first_usable_capability") != 0 ||
        first_usable.pending_promotion_count != 2 ||
        first_usable.blocking_bridge_count != 0 ||
        first_usable.blocking_reason_count != 0) {
        ++fail;
    }
    if (hala_graph_freeze_first_usable_promotion_gate_count() != 2 ||
        hala_graph_freeze_first_usable_promotion_gate_at(0, &promotion_gate) != HALA_OK ||
        strcmp(promotion_gate.capability_id, "csr_csc_compression") != 0 ||
        !promotion_gate.ready ||
        strcmp(promotion_gate.status, "ready") != 0 ||
        hala_graph_freeze_first_usable_promotion_gate_by_capability(
            "path_analysis_task_sheet",
            &promotion_gate) != HALA_OK ||
        strcmp(promotion_gate.capability_id, "path_analysis_task_sheet") != 0 ||
        !promotion_gate.ready ||
        strcmp(promotion_gate.status, "ready") != 0) {
        ++fail;
    }
    if (!hala_graph_freeze_asset_index_at(5) ||
        !hala_graph_freeze_asset_index_at(5)->public_asset ||
        hala_graph_freeze_asset_index_at(5)->object_kind != HALA_GRAPH_OBJECT_FLOW_BENCHMARK) ++fail;
    if (hala_graph_freeze_formal_object_count_for_kind(HALA_GRAPH_OBJECT_WAREHOUSE) != 4 ||
        hala_graph_freeze_formal_object_count_for_kind(HALA_GRAPH_OBJECT_REPLAY_SET) != 1 ||
        hala_graph_freeze_formal_object_count_for_kind(HALA_GRAPH_OBJECT_PATH_TASK) != 1 ||
        hala_graph_freeze_formal_object_count_for_kind(HALA_GRAPH_OBJECT_FLOW_BENCHMARK) != 1 ||
        hala_graph_freeze_formal_object_count_for_kind(HALA_GRAPH_OBJECT_COMMUNITY_REPORT) != 1) {
        ++fail;
    }
    if (!hala_graph_freeze_formal_object_for_kind_at(HALA_GRAPH_OBJECT_REPLAY_SET, 0) ||
        strcmp(hala_graph_freeze_formal_object_for_kind_at(HALA_GRAPH_OBJECT_REPLAY_SET, 0)->object_id,
            "dynamic-replay-transport-v1") != 0 ||
        !hala_graph_freeze_formal_object_for_kind_at(HALA_GRAPH_OBJECT_PATH_TASK, 0) ||
        strcmp(hala_graph_freeze_formal_object_for_kind_at(HALA_GRAPH_OBJECT_PATH_TASK, 0)->object_id,
            "path-task-transport-replayed-v1") != 0 ||
        !hala_graph_freeze_formal_object_for_kind_at(HALA_GRAPH_OBJECT_FLOW_BENCHMARK, 0) ||
        strcmp(hala_graph_freeze_formal_object_for_kind_at(
                HALA_GRAPH_OBJECT_FLOW_BENCHMARK, 0)->object_id,
            "flow-benchmark-transport-replayed-v1") != 0 ||
        !hala_graph_freeze_formal_object_for_kind_at(HALA_GRAPH_OBJECT_COMMUNITY_REPORT, 0) ||
        strcmp(hala_graph_freeze_formal_object_for_kind_at(
                HALA_GRAPH_OBJECT_COMMUNITY_REPORT, 0)->object_id,
            "community-report-network-v1") != 0 ||
        hala_graph_freeze_formal_object_for_kind_at(HALA_GRAPH_OBJECT_WAREHOUSE, 4) != NULL ||
        hala_graph_freeze_formal_object_for_kind_at((hala_graph_object_kind_t)0, 0) != NULL) {
        ++fail;
    }
    if (!hala_graph_freeze_formal_object_by_id("graph-warehouse-transport-base-v1") ||
        strcmp(hala_graph_freeze_formal_object_by_id("graph-warehouse-transport-base-v1")->scenario,
            "transport_network") != 0 ||
        hala_graph_freeze_formal_object_by_id("missing-formal-object") != NULL) {
        ++fail;
    }
    if (!hala_graph_freeze_user_role_profile_at(0) ||
        hala_graph_freeze_user_role_profile_at(0)->required_capability_count < 5 ||
        strcmp(hala_graph_freeze_user_role_profile_at(1)->role_id,
            "complex_network_researcher") != 0) ++fail;
    if (!hala_graph_freeze_file_contains(
            "rsrc/hala-graph/assets/graph_template_bundle.json",
            "\"bundle_id\": \"graph_template_bundle_v1\"") ||
        !hala_graph_freeze_file_contains(
            "rsrc/hala-graph/assets/graph_template_bundle.json",
            "\"required_objects\"") ||
        !hala_graph_freeze_file_contains(
            "rsrc/hala-graph/assets/graph_template_bundle.json",
            "\"path-task-transport-replayed-v1\"")) {
        ++fail;
    }
    if (!hala_graph_freeze_file_contains(
            "rsrc/hala-graph/assets/graph_public_samples.json",
            "\"bundle_id\": \"graph_public_samples_v1\"") ||
        !hala_graph_freeze_file_contains(
            "rsrc/hala-graph/assets/graph_public_samples.json",
            "\"package_kinds\"") ||
        !hala_graph_freeze_file_contains(
            "rsrc/hala-graph/assets/graph_public_samples.json",
            "\"community-report-network-v1\"")) {
        ++fail;
    }
    if (!hala_graph_freeze_file_contains(
            "rsrc/hala-graph/assets/graph_acceptance_manifest.json",
            "\"manifest_id\": \"graph_acceptance_manifest_v1\"") ||
        !hala_graph_freeze_file_contains(
            "rsrc/hala-graph/assets/graph_acceptance_manifest.json",
            "\"dimensions\"") ||
        !hala_graph_freeze_file_contains(
            "rsrc/hala-graph/assets/graph_acceptance_manifest.json",
            "\"transport_replay_path_chain\"")) {
        ++fail;
    }
    if (!hala_graph_freeze_file_contains(
            "rsrc/hala-graph/assets/graph_foundation_freeze.json",
            "\"template_bundle_asset_path\": \"rsrc/hala-graph/assets/graph_template_bundle.json\"") ||
        !hala_graph_freeze_file_contains(
            "rsrc/hala-graph/assets/graph_foundation_freeze.json",
            "\"public_sample_bundle_asset_path\": \"rsrc/hala-graph/assets/graph_public_samples.json\"") ||
        !hala_graph_freeze_file_contains(
            "rsrc/hala-graph/assets/graph_foundation_freeze.json",
            "\"acceptance_manifest_asset_path\": \"rsrc/hala-graph/assets/graph_acceptance_manifest.json\"") ||
        !hala_graph_freeze_file_contains(
            "rsrc/hala-graph/assets/graph_foundation_freeze.json",
            "\"stage_checklist\"") ||
        !hala_graph_freeze_file_contains(
            "rsrc/hala-graph/assets/graph_foundation_freeze.json",
            "\"freeze.integration_and_return_paths\"") ||
        !hala_graph_freeze_file_contains(
            "rsrc/hala-graph/assets/graph_foundation_freeze.json",
            "\"formal_asset_return_paths\"") ||
        !hala_graph_freeze_file_contains(
            "rsrc/hala-graph/assets/graph_foundation_freeze.json",
            "\"rsrc/hala-graph/assets/transport_flow_benchmark.json\"") ||
        !hala_graph_freeze_file_contains(
            "rsrc/hala-graph/assets/graph_foundation_freeze.json",
            "\"transport_replay_archive_return\"") ||
        !hala_graph_freeze_file_contains(
            "rsrc/hala-graph/assets/graph_foundation_freeze.json",
            "\"capability_commitments\"") ||
        !hala_graph_freeze_file_contains(
            "rsrc/hala-graph/assets/graph_foundation_freeze.json",
            "\"stage_checklist_count\": 4") ||
        !hala_graph_freeze_file_contains(
            "rsrc/hala-graph/assets/graph_foundation_freeze.json",
            "\"graph_algorithm_engineer\"")) {
        ++fail;
    }
    if (!hala_graph_freeze_file_contains(
            "rsrc/hala-graph/assets/transport_flow_benchmark.json",
            "\"benchmark_group\": \"graph_path_stable_chain\"") ||
        !hala_graph_freeze_file_contains(
            "rsrc/hala-graph/assets/transport_flow_benchmark.json",
            "\"max_flow_value\": 8.0") ||
        !hala_graph_freeze_file_contains(
            "rsrc/hala-graph/assets/transport_flow_benchmark.json",
            "\"augment_count\": 2")) {
        ++fail;
    }
    if (!hala_graph_freeze_file_contains(
            "rsrc/hala-graph/assets/community_report.json",
            "\"community_count\": 3") ||
        !hala_graph_freeze_file_contains(
            "rsrc/hala-graph/assets/community_report.json",
            "\"bridge_edges\"") ||
        !hala_graph_freeze_file_contains(
            "rsrc/hala-graph/assets/community_report.json",
            "\"iteration_count\": 2") ||
        !hala_graph_freeze_file_contains(
            "rsrc/hala-graph/assets/community_report.json",
            "\"modularity\": 0.5742061258105545")) {
        ++fail;
    }
    if (hala_graph_freeze_workspace_entry_build(&workspace_entry) != HALA_OK ||
        hala_graph_freeze_workspace_entry_validate(&workspace_entry) != HALA_OK ||
        strcmp(workspace_entry.entry_id, "workspace_entry.graph.foundation") != 0 ||
        workspace_entry.route_contract_count != hala_graph_freeze_workspace_route_count() ||
        workspace_entry.public_sample_count != hala_graph_freeze_public_sample_count() ||
        workspace_entry.formal_asset_return_path_count !=
            hala_graph_freeze_formal_asset_return_path_count() ||
        workspace_entry.hardware_plan_count != hala_graph_freeze_hardware_plan_count() ||
        !workspace_entry.bundle_assets_ready ||
        !workspace_entry.table_contract_coverage_ready ||
        !workspace_entry.workspace_ready ||
        workspace_entry.diagnostic_count <
            (hala_graph_freeze_workspace_route_count() +
             hala_graph_freeze_public_sample_count())) {
        ++fail;
    }
    for (i = 0; i < hala_graph_freeze_acceptance_case_count(); ++i) {
        memset(&acceptance, 0, sizeof(acceptance));
        if (hala_graph_freeze_acceptance_result_at(i, &acceptance) != HALA_OK ||
            !acceptance.passed) {
            ++fail;
        }
    }

    hala_graph_store_release(&knowledge);
    hala_graph_store_release(&transport);
    hala_graph_store_release(&community);
    hala_graph_store_release(&imported_graphml);
    hala_graph_store_release(&imported_gexf);
    hala_graph_store_release(&imported_csr);
    hala_graph_store_release(&imported_csc);
    hala_graph_replay_release(&replay);
    hala_graph_path_task_release(&task);
    hala_graph_flow_benchmark_release(&flow_benchmark);
    hala_graph_community_report_release(&report);
    hala_graph_freeze_workspace_entry_release(&workspace_entry);
    return fail;
}
