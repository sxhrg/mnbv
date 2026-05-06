#pragma once

#include "../include/hala_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HALA_SCHED_SCHEMA_VERSION 1u
#define HALA_SCHED_STAGE_FOUNDATION_FREEZE 1u
#define HALA_SCHED_ACCEPTANCE_GATE_COUNT 3u

#define HALA_SCHED_OBJECT_TYPE_MAX 48u
#define HALA_SCHED_NAME_MAX 64u
#define HALA_SCHED_LABEL_MAX 96u
#define HALA_SCHED_VERSION_MAX 32u
#define HALA_SCHED_PATH_MAX 512u
#define HALA_SCHED_SHA256_HEX_MAX 65u
#define HALA_SCHED_TRACE_MESSAGE_MAX 160u
#define HALA_SCHED_DEGRADATION_STEP_COUNT_MAX 3u
#define HALA_SCHED_ISSUE_COUNT_MAX 16u
#define HALA_SCHED_ASSET_COMPARE_ENTRY_COUNT_MAX 32u
#define HALA_SCHED_REQUIRED_STATIC_OBJECT_COUNT 4u
#define HALA_SCHED_REQUIRED_RUNTIME_OBJECT_COUNT 8u
#define HALA_SCHED_REQUIRED_DELIVERY_CATEGORY_COUNT 7u
#define HALA_SCHED_WORKFLOW_COUNT_MAX 4u
#define HALA_SCHED_STAGE_DELIVERABLE_COUNT_MAX 12u
#define HALA_SCHED_EXTERNAL_BRIDGE_COUNT_MAX 4u
#define HALA_SCHED_PENDING_PROMOTION_COUNT_MAX 8u
#define HALA_SCHED_BLOCKING_REASON_COUNT_MAX 8u

#define HALA_SCHED_STATUS_CAPACITY_EXCEEDED HALA_STATUS_MAKE(HALA_DOMAIN_SCHED, 1)
#define HALA_SCHED_STATUS_INVALID_GRAPH HALA_STATUS_MAKE(HALA_DOMAIN_SCHED, 2)
#define HALA_SCHED_STATUS_CYCLE_DETECTED HALA_STATUS_MAKE(HALA_DOMAIN_SCHED, 3)
#define HALA_SCHED_STATUS_DUPLICATE_ID HALA_STATUS_MAKE(HALA_DOMAIN_SCHED, 4)
#define HALA_SCHED_STATUS_INVALID_EDGE HALA_STATUS_MAKE(HALA_DOMAIN_SCHED, 5)
#define HALA_SCHED_STATUS_BUFFER_TOO_SMALL HALA_STATUS_MAKE(HALA_DOMAIN_SCHED, 6)

#define HALA_SCHED_TASK_FLAG_OPTIONAL 0x00000001u
#define HALA_SCHED_TASK_FLAG_BARRIER 0x00000002u
#define HALA_SCHED_TASK_FLAG_LONG_RUNNING 0x00000004u
#define HALA_SCHED_TASK_FLAG_DETERMINISTIC 0x00000008u
#define HALA_SCHED_TASK_FLAG_REALTIME 0x00000010u
#define HALA_SCHED_TASK_FLAG_ALLOW_DEGRADE 0x00000020u
#define HALA_SCHED_TASK_FLAG_INTERNAL_ONLY 0x00000040u

#define HALA_SCHED_EDGE_FLAG_DATA 0x00000001u
#define HALA_SCHED_EDGE_FLAG_CONTROL 0x00000002u
#define HALA_SCHED_EDGE_FLAG_DEVICE_FENCE 0x00000004u
#define HALA_SCHED_EDGE_FLAG_RETRY_GATE 0x00000008u

#define HALA_SCHED_DIAG_MIXED_EXECUTION 0x00000001u
#define HALA_SCHED_DIAG_HAS_REALTIME 0x00000002u
#define HALA_SCHED_DIAG_HAS_DEGRADE 0x00000004u
#define HALA_SCHED_DIAG_HAS_INTERNAL_ONLY 0x00000008u
#define HALA_SCHED_DIAG_HAS_GPU_BRIDGE 0x00000010u
#define HALA_SCHED_DIAG_HAS_CROSS_DEVICE 0x00000020u

typedef enum hala_sched_task_kind {
    HALA_SCHED_TASK_KIND_CPU = 0,
    HALA_SCHED_TASK_KIND_GPU = 1,
    HALA_SCHED_TASK_KIND_IO = 2,
    HALA_SCHED_TASK_KIND_BACKGROUND = 3,
} hala_sched_task_kind_t;

typedef enum hala_sched_executor_kind {
    HALA_SCHED_EXECUTOR_INLINE = 0,
    HALA_SCHED_EXECUTOR_THREAD_POOL = 1,
    HALA_SCHED_EXECUTOR_GPU_QUEUE = 2,
    HALA_SCHED_EXECUTOR_IO_QUEUE = 3,
    HALA_SCHED_EXECUTOR_BACKGROUND = 4,
} hala_sched_executor_kind_t;

typedef enum hala_sched_task_state {
    HALA_SCHED_TASK_STATE_DECLARED = 0,
    HALA_SCHED_TASK_STATE_READY = 1,
    HALA_SCHED_TASK_STATE_DISPATCHED = 2,
    HALA_SCHED_TASK_STATE_RUNNING = 3,
    HALA_SCHED_TASK_STATE_COMPLETED = 4,
    HALA_SCHED_TASK_STATE_FAILED = 5,
    HALA_SCHED_TASK_STATE_CANCELLED = 6,
    HALA_SCHED_TASK_STATE_SKIPPED = 7,
} hala_sched_task_state_t;

typedef enum hala_sched_trace_event {
    HALA_SCHED_TRACE_SUBMITTED = 0,
    HALA_SCHED_TRACE_READY = 1,
    HALA_SCHED_TRACE_DISPATCHED = 2,
    HALA_SCHED_TRACE_STEAL_ATTEMPT = 3,
    HALA_SCHED_TRACE_STEAL_SUCCESS = 4,
    HALA_SCHED_TRACE_GPU_ENQUEUED = 5,
    HALA_SCHED_TRACE_STARTED = 6,
    HALA_SCHED_TRACE_COMPLETED = 7,
    HALA_SCHED_TRACE_FAILED = 8,
    HALA_SCHED_TRACE_DEGRADED = 9,
} hala_sched_trace_event_t;

typedef enum hala_sched_numa_policy {
    HALA_SCHED_NUMA_NONE = 0,
    HALA_SCHED_NUMA_PREFER_LOCAL = 1,
    HALA_SCHED_NUMA_INTERLEAVE = 2,
    HALA_SCHED_NUMA_STRICT = 3,
} hala_sched_numa_policy_t;

typedef enum hala_sched_device_class {
    HALA_SCHED_DEVICE_CPU = 0,
    HALA_SCHED_DEVICE_GPU = 1,
    HALA_SCHED_DEVICE_STORAGE = 2,
    HALA_SCHED_DEVICE_BACKGROUND = 3,
} hala_sched_device_class_t;

typedef enum hala_sched_device_link_kind {
    HALA_SCHED_DEVICE_LINK_NUMA = 0,
    HALA_SCHED_DEVICE_LINK_PCIE = 1,
    HALA_SCHED_DEVICE_LINK_STORAGE_FABRIC = 2,
    HALA_SCHED_DEVICE_LINK_SOFTWARE_QUEUE = 3,
} hala_sched_device_link_kind_t;

typedef enum hala_sched_benchmark_axis {
    HALA_SCHED_BENCHMARK_CORRECTNESS = 0,
    HALA_SCHED_BENCHMARK_PERFORMANCE_CEILING = 1,
    HALA_SCHED_BENCHMARK_DEGRADATION_STABILITY = 2,
} hala_sched_benchmark_axis_t;

typedef struct hala_sched_task_descriptor {
    uint64_t                   task_id;
    hala_sched_task_kind_t     kind;
    hala_sched_executor_kind_t executor;
    hala_sched_task_state_t    state;
    uint32_t                   priority;
    uint32_t                   flags;
    uint32_t                   queue_hint;
    uint32_t                   affinity_group;
    int32_t                    preferred_numa_node;
    uint32_t                   retry_budget;
    double                     estimated_cost_us;
    double                     memory_bytes_hint;
    hala_sched_numa_policy_t   memory_affinity_policy;
    char                       name[HALA_SCHED_NAME_MAX];
    char                       object_type[HALA_SCHED_OBJECT_TYPE_MAX];
    char                       diagnostic_tag[HALA_SCHED_LABEL_MAX];
    char                       user_tag[HALA_SCHED_LABEL_MAX];
} hala_sched_task_descriptor_t;

typedef struct hala_sched_dependency {
    uint64_t dependency_id;
    uint32_t parent_index;
    uint32_t child_index;
    uint32_t flags;
    char     label[HALA_SCHED_LABEL_MAX];
} hala_sched_dependency_t;

typedef struct hala_sched_graph_spec {
    uint32_t                      schema_version;
    uint32_t                      freeze_stage;
    uint64_t                      graph_id;
    hala_sched_task_descriptor_t* tasks;
    size_t                        task_count;
    size_t                        task_capacity;
    hala_sched_dependency_t*      dependencies;
    size_t                        dependency_count;
    size_t                        dependency_capacity;
    char                          object_type[HALA_SCHED_OBJECT_TYPE_MAX];
    char                          graph_name[HALA_SCHED_NAME_MAX];
    char                          runtime_contract[HALA_SCHED_LABEL_MAX];
    char                          error_contract[HALA_SCHED_LABEL_MAX];
} hala_sched_graph_spec_t;

typedef struct hala_sched_topology_entry {
    uint64_t                   task_id;
    uint32_t                   task_index;
    uint32_t                   order_index;
    uint32_t                   layer_index;
    uint32_t                   dependency_count;
    uint32_t                   fanout_count;
    int32_t                    suggested_lane;
    int32_t                    steal_domain;
    int32_t                    preferred_numa_node;
    hala_sched_task_kind_t     kind;
    hala_sched_executor_kind_t executor;
    hala_sched_numa_policy_t   memory_affinity_policy;
    uint32_t                   priority;
    double                     estimated_cost_us;
    double                     critical_chain_cost_us;
    char                       task_name[HALA_SCHED_NAME_MAX];
} hala_sched_topology_entry_t;

typedef struct hala_sched_topology_chain {
    uint32_t                    schema_version;
    uint32_t                    freeze_stage;
    uint64_t                    graph_id;
    hala_sched_topology_entry_t* entries;
    size_t                      entry_count;
    size_t                      entry_capacity;
    char                        object_type[HALA_SCHED_OBJECT_TYPE_MAX];
    char                        graph_name[HALA_SCHED_NAME_MAX];
    char                        version_trace[HALA_SCHED_VERSION_MAX];
    char                        runtime_contract[HALA_SCHED_LABEL_MAX];
    char                        error_contract[HALA_SCHED_LABEL_MAX];
} hala_sched_topology_chain_t;

typedef struct hala_sched_graph_snapshot {
    uint32_t schema_version;
    uint32_t freeze_stage;
    uint64_t graph_id;
    uint32_t task_count;
    uint32_t dependency_count;
    uint32_t cpu_task_count;
    uint32_t gpu_task_count;
    uint32_t io_task_count;
    uint32_t background_task_count;
    uint32_t max_layer_width;
    uint32_t max_dependency_depth;
    uint32_t diagnostic_flags;
    double   total_estimated_cost_us;
    double   critical_path_cost_us;
    char     object_type[HALA_SCHED_OBJECT_TYPE_MAX];
    char     graph_name[HALA_SCHED_NAME_MAX];
    char     trace_object_type[HALA_SCHED_OBJECT_TYPE_MAX];
    char     version_trace[HALA_SCHED_VERSION_MAX];
    char     runtime_contract[HALA_SCHED_LABEL_MAX];
    char     error_contract[HALA_SCHED_LABEL_MAX];
} hala_sched_graph_snapshot_t;

typedef struct hala_sched_thread_pool_template {
    uint32_t                 schema_version;
    uint32_t                 min_threads;
    uint32_t                 target_threads;
    uint32_t                 max_threads;
    uint32_t                 cpu_queue_capacity;
    uint32_t                 io_queue_capacity;
    uint32_t                 background_queue_capacity;
    uint32_t                 io_submitters;
    uint32_t                 background_max_workers;
    uint32_t                 steal_batch_size;
    uint32_t                 spin_limit;
    uint32_t                 numa_node_count;
    uint32_t                 reserved_gpu_submitters;
    uint32_t                 degradation_step_count;
    uint64_t                 realtime_budget_us;
    bool                     allow_cross_node_steal;
    hala_sched_numa_policy_t numa_policy;
    char                     object_type[HALA_SCHED_OBJECT_TYPE_MAX];
    char                     template_name[HALA_SCHED_NAME_MAX];
    char                     workflow_name[HALA_SCHED_NAME_MAX];
    char                     degradation_policy[HALA_SCHED_LABEL_MAX];
    char                     gpu_fallback[HALA_SCHED_LABEL_MAX];
    char                     degradation_steps[HALA_SCHED_DEGRADATION_STEP_COUNT_MAX][HALA_SCHED_LABEL_MAX];
    char                     version_trace[HALA_SCHED_VERSION_MAX];
} hala_sched_thread_pool_template_t;

typedef struct hala_sched_device_capability {
    uint64_t                  capability_id;
    hala_sched_device_class_t device_class;
    uint32_t                  revision;
    int32_t                   numa_node;
    uint32_t                  queue_slots;
    uint32_t                  compute_units;
    uint64_t                  memory_bytes;
    uint64_t                  last_probe_unix_us;
    hala_status_t             last_status;
    hala_status_t             last_failure_code;
    char                      device_name[HALA_SCHED_NAME_MAX];
    char                      backend_name[HALA_SCHED_NAME_MAX];
    char                      driver_version[HALA_SCHED_VERSION_MAX];
    char                      capability_version[HALA_SCHED_VERSION_MAX];
    char                      version_trace[HALA_SCHED_VERSION_MAX];
    char                      probe_source[HALA_SCHED_LABEL_MAX];
    char                      diagnostic_record[HALA_SCHED_TRACE_MESSAGE_MAX];
    char                      last_failure_message[HALA_SCHED_TRACE_MESSAGE_MAX];
} hala_sched_device_capability_t;

typedef struct hala_sched_device_catalog {
    uint32_t                       schema_version;
    uint64_t                       catalog_revision;
    hala_sched_device_capability_t* devices;
    size_t                         device_count;
    size_t                         device_capacity;
    char                           object_type[HALA_SCHED_OBJECT_TYPE_MAX];
    char                           catalog_name[HALA_SCHED_NAME_MAX];
    char                           metadata_version[HALA_SCHED_VERSION_MAX];
    char                           diagnostic_session[HALA_SCHED_LABEL_MAX];
    char                           version_trace[HALA_SCHED_VERSION_MAX];
    char                           catalog_trace_id[HALA_SCHED_LABEL_MAX];
    char                           provenance[HALA_SCHED_LABEL_MAX];
    char                           runtime_contract[HALA_SCHED_LABEL_MAX];
    char                           error_contract[HALA_SCHED_LABEL_MAX];
} hala_sched_device_catalog_t;

typedef struct hala_sched_device_topology_link {
    uint64_t                      link_id;
    uint64_t                      from_capability_id;
    uint64_t                      to_capability_id;
    hala_sched_device_link_kind_t kind;
    double                        bandwidth_value;
    double                        latency_value;
    uint32_t                      numa_hops;
    bool                          duplex;
    char                          diagnostic_record[HALA_SCHED_TRACE_MESSAGE_MAX];
} hala_sched_device_topology_link_t;

typedef struct hala_sched_device_topology_snapshot {
    uint32_t                        schema_version;
    uint64_t                        snapshot_revision;
    hala_sched_device_capability_t* nodes;
    size_t                          node_count;
    size_t                          node_capacity;
    hala_sched_device_topology_link_t* links;
    size_t                          link_count;
    size_t                          link_capacity;
    char                            object_type[HALA_SCHED_OBJECT_TYPE_MAX];
    char                            snapshot_name[HALA_SCHED_NAME_MAX];
    char                            metadata_version[HALA_SCHED_VERSION_MAX];
    char                            diagnostic_session[HALA_SCHED_LABEL_MAX];
    char                            version_trace[HALA_SCHED_VERSION_MAX];
    char                            encoding[16];
    char                            node_index_unit[16];
    char                            bandwidth_unit[16];
    char                            latency_unit[16];
    char                            numeric_precision[16];
    char                            runtime_contract[HALA_SCHED_LABEL_MAX];
    char                            error_contract[HALA_SCHED_LABEL_MAX];
} hala_sched_device_topology_snapshot_t;

typedef struct hala_sched_gpu_job_ticket {
    uint32_t                schema_version;
    uint64_t                ticket_id;
    uint64_t                graph_id;
    uint64_t                task_id;
    uint64_t                correlation_id;
    uint64_t                capability_revision;
    uint64_t                submission_ordinal;
    uint64_t                input_bytes;
    uint64_t                output_bytes;
    uint64_t                scratch_bytes;
    uint32_t                dependency_count;
    uint32_t                retry_budget;
    hala_sched_task_state_t state;
    char                    object_type[HALA_SCHED_OBJECT_TYPE_MAX];
    char                    queue_name[HALA_SCHED_NAME_MAX];
    char                    kernel_name[HALA_SCHED_NAME_MAX];
    char                    diagnostic_tag[HALA_SCHED_LABEL_MAX];
    char                    version_trace[HALA_SCHED_VERSION_MAX];
    char                    runtime_contract[HALA_SCHED_LABEL_MAX];
    char                    error_contract[HALA_SCHED_LABEL_MAX];
} hala_sched_gpu_job_ticket_t;

typedef struct hala_sched_trace_record {
    uint64_t                 sequence_id;
    uint64_t                 task_id;
    uint64_t                 related_ticket_id;
    hala_sched_trace_event_t event;
    hala_status_t            status;
    int32_t                  worker_lane;
    int32_t                  device_slot;
    double                   value;
    char                     message[HALA_SCHED_TRACE_MESSAGE_MAX];
} hala_sched_trace_record_t;

typedef struct hala_sched_trace_buffer {
    uint32_t                   schema_version;
    uint64_t                   graph_id;
    uint64_t                   next_sequence_id;
    hala_sched_trace_record_t* records;
    size_t                     record_count;
    size_t                     record_capacity;
    char                       object_type[HALA_SCHED_OBJECT_TYPE_MAX];
    char                       stream_name[HALA_SCHED_NAME_MAX];
    char                       diagnostic_tag[HALA_SCHED_LABEL_MAX];
    char                       version_trace[HALA_SCHED_VERSION_MAX];
    char                       runtime_contract[HALA_SCHED_LABEL_MAX];
    char                       error_contract[HALA_SCHED_LABEL_MAX];
} hala_sched_trace_buffer_t;

typedef struct hala_sched_acceptance_gate {
    hala_sched_benchmark_axis_t axis;
    double                      minimum_pass;
    double                      stretch_goal;
    double                      observed_value;
    char                        label[HALA_SCHED_NAME_MAX];
    char                        unit[16];
} hala_sched_acceptance_gate_t;

typedef struct hala_sched_acceptance_profile {
    uint32_t                     schema_version;
    uint32_t                     gate_count;
    hala_sched_acceptance_gate_t gates[HALA_SCHED_ACCEPTANCE_GATE_COUNT];
    bool                         passes;
    char                         object_type[HALA_SCHED_OBJECT_TYPE_MAX];
    char                         stage_name[HALA_SCHED_NAME_MAX];
    char                         diagnostic_tag[HALA_SCHED_LABEL_MAX];
    char                         version_trace[HALA_SCHED_VERSION_MAX];
    char                         runtime_contract[HALA_SCHED_LABEL_MAX];
    char                         error_contract[HALA_SCHED_LABEL_MAX];
} hala_sched_acceptance_profile_t;

typedef struct hala_sched_acceptance_evidence {
    uint32_t schema_version;
    uint64_t graph_id;
    uint64_t* expected_topology_order;
    uint64_t* actual_topology_order;
    size_t   topology_order_count;
    size_t   topology_order_capacity;
    uint32_t expected_task_count;
    uint32_t actual_task_count;
    uint32_t expected_dependency_count;
    uint32_t actual_dependency_count;
    uint32_t expected_max_dependency_depth;
    uint32_t actual_max_dependency_depth;
    uint32_t expected_trace_record_count;
    uint32_t actual_trace_record_count;
    double   expected_critical_path_cost_us;
    double   actual_critical_path_cost_us;
    bool     task_count_matches;
    bool     dependency_count_matches;
    bool     depth_matches;
    bool     critical_path_matches;
    bool     snapshot_passes;
    bool     topology_passes;
    bool     trace_passes;
    char     object_type[HALA_SCHED_OBJECT_TYPE_MAX];
    char     workflow_name[HALA_SCHED_NAME_MAX];
    char     version_trace[HALA_SCHED_VERSION_MAX];
    char     runtime_contract[HALA_SCHED_LABEL_MAX];
    char     error_contract[HALA_SCHED_LABEL_MAX];
} hala_sched_acceptance_evidence_t;

typedef struct hala_sched_stage_deliverable {
    const char* deliverable_id;
    const char* category;
    const char* asset_path;
    const char* stage;
    const char* commitment;
    const char* const* audience;
    size_t             audience_count;
} hala_sched_stage_deliverable_t;

typedef struct hala_sched_capability_commitment {
    const char*         capability_id;
    const char*         commitment;
    const char*         stage;
    const char*         promotion_stage;
    const char* const*  related_objects;
    size_t              related_object_count;
    const char* const*  related_workflows;
    size_t              related_workflow_count;
    const char* const*  entry_criteria;
    size_t              entry_criteria_count;
} hala_sched_capability_commitment_t;

typedef struct hala_sched_external_bridge {
    const char* bridge_id;
    const char* upstream;
    const char* scope;
    const char* commitment;
    const char* replacement_plan;
    const char* exit_condition;
} hala_sched_external_bridge_t;

typedef struct hala_sched_coordination_contract {
    const char*         contract_id;
    const char*         counterpart;
    const char*         relationship;
    const char* const*  frozen_assets;
    size_t              frozen_asset_count;
    const char*         exit_condition;
} hala_sched_coordination_contract_t;

typedef struct hala_sched_shared_foundation_recovery_point {
    const char* scheduler_surface;
    const char* shared_foundation;
    const char* freeze_rule;
    const char* exit_condition;
} hala_sched_shared_foundation_recovery_point_t;

typedef struct hala_sched_phase_progression_step {
    const char* stage;
    const char* focus;
} hala_sched_phase_progression_step_t;

typedef struct hala_sched_workspace_route {
    const char*         route_id;
    const char*         target;
    const char*         source;
    const char* const*  object_types;
    size_t              object_type_count;
} hala_sched_workspace_route_t;

typedef struct hala_sched_foundation_packet {
    const char*                           object_type;
    const char*                           version;
    const char*                           packet_id;
    const char*                           stage;
    const char* const*                    public_capabilities;
    size_t                                public_capability_count;
    const char* const*                    internal_validation_capabilities;
    size_t                                internal_validation_capability_count;
    const hala_sched_capability_commitment_t* capability_commitments;
    size_t                                capability_commitment_count;
    const hala_sched_coordination_contract_t* coordination_contracts;
    size_t                                coordination_contract_count;
    const hala_sched_shared_foundation_recovery_point_t* shared_foundation_recovery_points;
    size_t                                shared_foundation_recovery_point_count;
    const hala_sched_stage_deliverable_t* stage_deliverables;
    size_t                                stage_deliverable_count;
    const hala_sched_external_bridge_t*   external_bridges;
    size_t                                external_bridge_count;
    const char* const*                    integration_targets;
    size_t                                integration_target_count;
    const char* const*                    role_targets;
    size_t                                role_target_count;
    const char* const*                    reference_profiles;
    size_t                                reference_profile_count;
    const char* const*                    hardware_evaluation_lanes;
    size_t                                hardware_evaluation_lane_count;
    const hala_sched_phase_progression_step_t* phase_progression;
    size_t                                phase_progression_count;
    const char* const*                    pending_promotion_capability_ids;
    size_t                                pending_promotion_capability_count;
} hala_sched_foundation_packet_t;

typedef struct hala_sched_workspace_entry {
    const char*                        object_type;
    const char*                        version;
    const char*                        entry_id;
    const char*                        display_name;
    const char*                        stage;
    const char* const*                 integration_targets;
    size_t                             integration_target_count;
    const char* const*                 view_assets;
    size_t                             view_asset_count;
    const char* const*                 compare_assets;
    size_t                             compare_asset_count;
    const char* const*                 archive_assets;
    size_t                             archive_asset_count;
    const hala_sched_workspace_route_t* routes;
    size_t                             route_count;
} hala_sched_workspace_entry_t;

typedef struct hala_sched_asset_manifest_entry {
    const char* asset_name;
    const char* version;
    const char* sha256;
} hala_sched_asset_manifest_entry_t;

typedef struct hala_sched_named_asset {
    const char* asset_name;
    const char* asset_text;
} hala_sched_named_asset_t;

typedef struct hala_sched_archived_asset {
    char asset_name[HALA_SCHED_NAME_MAX];
    char source_path[HALA_SCHED_PATH_MAX];
    char archived_path[HALA_SCHED_PATH_MAX];
} hala_sched_archived_asset_t;

typedef struct hala_sched_asset_diff_entry {
    char asset_name[HALA_SCHED_NAME_MAX];
    char left_digest[HALA_SCHED_SHA256_HEX_MAX];
    char right_digest[HALA_SCHED_SHA256_HEX_MAX];
} hala_sched_asset_diff_entry_t;

typedef struct hala_sched_asset_comparison {
    size_t                        added_count;
    char                          added[HALA_SCHED_ASSET_COMPARE_ENTRY_COUNT_MAX][HALA_SCHED_NAME_MAX];
    size_t                        removed_count;
    char                          removed[HALA_SCHED_ASSET_COMPARE_ENTRY_COUNT_MAX][HALA_SCHED_NAME_MAX];
    size_t                        changed_count;
    hala_sched_asset_diff_entry_t changed[HALA_SCHED_ASSET_COMPARE_ENTRY_COUNT_MAX];
} hala_sched_asset_comparison_t;

typedef struct hala_sched_formal_object {
    const char*         object_name;
    const char*         object_type;
    const char*         asset_name;
    const char*         asset_path;
    const char*         commitment;
    const char* const*  required_by_workflows;
    size_t              required_by_workflow_count;
    const char* const*  integration_targets;
    size_t              integration_target_count;
    const char*         version;
    const char*         digest;
} hala_sched_formal_object_t;

typedef struct hala_sched_delivery_coverage {
    size_t function_count;
    size_t performance_count;
    size_t diagnostic_count;
    size_t document_count;
    size_t template_count;
    size_t public_sample_count;
    size_t integration_count;
    size_t public_capability_count;
    size_t internal_validation_capability_count;
} hala_sched_delivery_coverage_t;

typedef struct hala_sched_foundation_integrity_report {
    bool        passes;
    size_t      issue_count;
    char        issues[HALA_SCHED_ISSUE_COUNT_MAX][HALA_SCHED_TRACE_MESSAGE_MAX];
    size_t      checked_workflow_count;
    const char* checked_workflows[HALA_SCHED_WORKFLOW_COUNT_MAX];
    size_t      checked_template_count;
    size_t      checked_device_capability_count;
    size_t      required_static_object_count;
    const char* required_static_objects[HALA_SCHED_REQUIRED_STATIC_OBJECT_COUNT];
    size_t      required_runtime_object_count;
    const char* required_runtime_objects[HALA_SCHED_REQUIRED_RUNTIME_OBJECT_COUNT];
    size_t      formal_object_count;
    size_t      runtime_archive_count;
} hala_sched_foundation_integrity_report_t;

typedef struct hala_sched_first_usable_readiness_report {
    const char* packet_id;
    const char* current_stage;
    const char* target_stage;
    const char* target_stage_focus;
    const char* status;
    bool        foundation_integrity_passes;
    bool        acceptance_all_passed;
    size_t      public_capability_count;
    size_t      internal_validation_capability_count;
    size_t      deliverable_count;
    size_t      external_bridge_count;
    size_t      integration_target_count;
    size_t      reference_profile_count;
    size_t      hardware_evaluation_lane_count;
    size_t      pending_promotion_capability_count;
    const char* pending_promotion_capability_ids[HALA_SCHED_PENDING_PROMOTION_COUNT_MAX];
    size_t      blocking_bridge_count;
    const char* blocking_bridge_ids[HALA_SCHED_EXTERNAL_BRIDGE_COUNT_MAX];
    size_t      missing_delivery_category_count;
    const char* missing_delivery_categories[HALA_SCHED_REQUIRED_DELIVERY_CATEGORY_COUNT];
    size_t      blocking_reason_count;
    const char* blocking_reasons[HALA_SCHED_BLOCKING_REASON_COUNT_MAX];
} hala_sched_first_usable_readiness_report_t;

HALA_EXPORT const char* hala_sched_task_kind_name(hala_sched_task_kind_t kind);
HALA_EXPORT const char* hala_sched_executor_kind_name(hala_sched_executor_kind_t executor);
HALA_EXPORT const char* hala_sched_task_state_name(hala_sched_task_state_t state);
HALA_EXPORT const char* hala_sched_trace_event_name(hala_sched_trace_event_t event);
HALA_EXPORT const char* hala_sched_numa_policy_name(hala_sched_numa_policy_t policy);
HALA_EXPORT const char* hala_sched_device_class_name(hala_sched_device_class_t device_class);
HALA_EXPORT const char* hala_sched_device_link_kind_name(hala_sched_device_link_kind_t kind);
HALA_EXPORT const char* hala_sched_benchmark_axis_name(hala_sched_benchmark_axis_t axis);

HALA_EXPORT void hala_sched_task_descriptor_init(
    hala_sched_task_descriptor_t* task,
    uint64_t task_id,
    const char* name,
    hala_sched_task_kind_t kind,
    hala_sched_executor_kind_t executor);

HALA_EXPORT void hala_sched_dependency_init(
    hala_sched_dependency_t* dependency,
    uint64_t dependency_id,
    uint32_t parent_index,
    uint32_t child_index,
    uint32_t flags,
    const char* label);

HALA_EXPORT hala_status_t hala_sched_graph_spec_init(
    hala_sched_graph_spec_t* graph,
    hala_sched_task_descriptor_t* tasks,
    size_t task_capacity,
    hala_sched_dependency_t* dependencies,
    size_t dependency_capacity,
    uint64_t graph_id,
    const char* graph_name);

HALA_EXPORT void hala_sched_graph_spec_reset(hala_sched_graph_spec_t* graph);

HALA_EXPORT hala_status_t hala_sched_graph_add_task(
    hala_sched_graph_spec_t* graph,
    const hala_sched_task_descriptor_t* task,
    size_t* out_index);

HALA_EXPORT hala_status_t hala_sched_graph_add_dependency(
    hala_sched_graph_spec_t* graph,
    uint32_t parent_index,
    uint32_t child_index,
    uint32_t flags,
    const char* label,
    size_t* out_index);

HALA_EXPORT int32_t hala_sched_graph_find_task(
    const hala_sched_graph_spec_t* graph,
    uint64_t task_id);

HALA_EXPORT hala_status_t hala_sched_graph_validate(
    const hala_sched_graph_spec_t* graph,
    hala_sched_graph_snapshot_t* snapshot);

HALA_EXPORT hala_status_t hala_sched_graph_snapshot_build(
    const hala_sched_graph_spec_t* graph,
    hala_sched_graph_snapshot_t* snapshot);

HALA_EXPORT hala_status_t hala_sched_graph_load_acceptance_sample(
    hala_sched_graph_spec_t* graph,
    const char* sample_name);

HALA_EXPORT hala_status_t hala_sched_graph_topology_build(
    const hala_sched_graph_spec_t* graph,
    hala_sched_topology_entry_t* entries,
    size_t entry_capacity,
    size_t* out_entry_count,
    hala_sched_graph_snapshot_t* snapshot);

HALA_EXPORT void hala_sched_topology_chain_init(
    hala_sched_topology_chain_t* chain,
    hala_sched_topology_entry_t* entries,
    size_t entry_capacity,
    uint64_t graph_id,
    const char* graph_name);

HALA_EXPORT void hala_sched_topology_chain_reset(hala_sched_topology_chain_t* chain);

HALA_EXPORT hala_status_t hala_sched_graph_topology_chain_build(
    const hala_sched_graph_spec_t* graph,
    hala_sched_topology_chain_t* chain,
    hala_sched_graph_snapshot_t* snapshot);

HALA_EXPORT void hala_sched_thread_pool_template_init(
    hala_sched_thread_pool_template_t* template_out,
    const char* template_name,
    const char* workflow_name);

HALA_EXPORT void hala_sched_thread_pool_template_desktop_batch(
    hala_sched_thread_pool_template_t* template_out);

HALA_EXPORT void hala_sched_thread_pool_template_interactive_analysis(
    hala_sched_thread_pool_template_t* template_out);

HALA_EXPORT void hala_sched_thread_pool_template_gpu_submission(
    hala_sched_thread_pool_template_t* template_out);

HALA_EXPORT hala_status_t hala_sched_thread_pool_template_from_workflow(
    hala_sched_thread_pool_template_t* template_out,
    const char* workflow_name);

HALA_EXPORT void hala_sched_device_capability_init(
    hala_sched_device_capability_t* capability,
    uint64_t capability_id,
    hala_sched_device_class_t device_class,
    const char* device_name,
    const char* backend_name);

HALA_EXPORT hala_status_t hala_sched_device_catalog_init(
    hala_sched_device_catalog_t* catalog,
    hala_sched_device_capability_t* devices,
    size_t device_capacity,
    const char* catalog_name);

HALA_EXPORT void hala_sched_device_catalog_reset(hala_sched_device_catalog_t* catalog);

HALA_EXPORT hala_status_t hala_sched_device_catalog_add(
    hala_sched_device_catalog_t* catalog,
    const hala_sched_device_capability_t* capability,
    size_t* out_index);

HALA_EXPORT int32_t hala_sched_device_catalog_find(
    const hala_sched_device_catalog_t* catalog,
    uint64_t capability_id);

HALA_EXPORT hala_status_t hala_sched_device_catalog_seed_foundation(
    hala_sched_device_catalog_t* catalog);

HALA_EXPORT void hala_sched_device_topology_snapshot_init(
    hala_sched_device_topology_snapshot_t* snapshot,
    hala_sched_device_capability_t* nodes,
    size_t node_capacity,
    hala_sched_device_topology_link_t* links,
    size_t link_capacity,
    const char* snapshot_name);

HALA_EXPORT void hala_sched_device_topology_snapshot_reset(
    hala_sched_device_topology_snapshot_t* snapshot);

HALA_EXPORT hala_status_t hala_sched_device_topology_snapshot_build(
    const hala_sched_device_catalog_t* catalog,
    hala_sched_device_topology_snapshot_t* snapshot);

HALA_EXPORT void hala_sched_gpu_job_ticket_init(
    hala_sched_gpu_job_ticket_t* ticket,
    uint64_t ticket_id,
    uint64_t graph_id,
    uint64_t task_id,
    const char* queue_name,
    const char* kernel_name);

HALA_EXPORT hala_status_t hala_sched_gpu_job_ticket_from_topology_entry(
    const hala_sched_graph_spec_t* graph,
    const hala_sched_topology_entry_t* entry,
    uint64_t ticket_id,
    uint64_t submission_ordinal,
    uint64_t capability_revision,
    hala_sched_gpu_job_ticket_t* ticket);

HALA_EXPORT hala_status_t hala_sched_trace_buffer_init(
    hala_sched_trace_buffer_t* trace,
    hala_sched_trace_record_t* records,
    size_t record_capacity,
    uint64_t graph_id,
    const char* stream_name);

HALA_EXPORT void hala_sched_trace_buffer_reset(hala_sched_trace_buffer_t* trace);

HALA_EXPORT hala_status_t hala_sched_trace_append(
    hala_sched_trace_buffer_t* trace,
    uint64_t task_id,
    uint64_t related_ticket_id,
    hala_sched_trace_event_t event,
    hala_status_t status,
    int32_t worker_lane,
    int32_t device_slot,
    double value,
    const char* message);

HALA_EXPORT hala_status_t hala_sched_trace_capture_topology(
    const hala_sched_graph_spec_t* graph,
    hala_sched_trace_buffer_t* trace);

HALA_EXPORT void hala_sched_acceptance_profile_foundation(
    hala_sched_acceptance_profile_t* profile);

HALA_EXPORT hala_status_t hala_sched_acceptance_profile_record(
    hala_sched_acceptance_profile_t* profile,
    hala_sched_benchmark_axis_t axis,
    double observed_value);

HALA_EXPORT void hala_sched_acceptance_evidence_init(
    hala_sched_acceptance_evidence_t* evidence,
    uint64_t* expected_topology_order,
    uint64_t* actual_topology_order,
    size_t topology_order_capacity,
    uint64_t graph_id,
    const char* workflow_name);

HALA_EXPORT void hala_sched_acceptance_evidence_reset(
    hala_sched_acceptance_evidence_t* evidence);

HALA_EXPORT hala_status_t hala_sched_acceptance_evidence_build(
    const char* sample_name,
    const hala_sched_graph_snapshot_t* snapshot,
    const hala_sched_topology_entry_t* entries,
    size_t entry_count,
    const hala_sched_trace_buffer_t* trace,
    hala_sched_acceptance_evidence_t* evidence);

HALA_EXPORT hala_status_t hala_sched_acceptance_profile_evaluate_sample(
    const char* sample_name,
    const hala_sched_graph_snapshot_t* snapshot,
    const hala_sched_topology_entry_t* entries,
    size_t entry_count,
    const hala_sched_trace_buffer_t* trace,
    hala_sched_acceptance_profile_t* profile,
    hala_sched_acceptance_evidence_t* evidence);

HALA_EXPORT bool hala_sched_acceptance_profile_passes(
    const hala_sched_acceptance_profile_t* profile);

HALA_EXPORT hala_status_t hala_sched_graph_spec_format(
    const hala_sched_graph_spec_t* graph,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

HALA_EXPORT hala_status_t hala_sched_graph_snapshot_format(
    const hala_sched_graph_snapshot_t* snapshot,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

HALA_EXPORT hala_status_t hala_sched_topology_chain_format(
    const hala_sched_topology_chain_t* chain,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

HALA_EXPORT hala_status_t hala_sched_thread_pool_template_format(
    const hala_sched_thread_pool_template_t* template_out,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

HALA_EXPORT hala_status_t hala_sched_device_catalog_format(
    const hala_sched_device_catalog_t* catalog,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

HALA_EXPORT hala_status_t hala_sched_device_topology_snapshot_format(
    const hala_sched_device_topology_snapshot_t* snapshot,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

HALA_EXPORT hala_status_t hala_sched_gpu_job_ticket_format(
    const hala_sched_gpu_job_ticket_t* ticket,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

HALA_EXPORT hala_status_t hala_sched_trace_buffer_format(
    const hala_sched_trace_buffer_t* trace,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

HALA_EXPORT hala_status_t hala_sched_acceptance_profile_format(
    const hala_sched_acceptance_profile_t* profile,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

HALA_EXPORT hala_status_t hala_sched_acceptance_evidence_format(
    const hala_sched_acceptance_evidence_t* evidence,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

HALA_EXPORT const hala_sched_foundation_packet_t* hala_sched_foundation_packet_get(void);
HALA_EXPORT hala_status_t hala_sched_foundation_packet_format(
    const hala_sched_foundation_packet_t* packet,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

HALA_EXPORT const hala_sched_workspace_entry_t* hala_sched_workspace_entry_get(void);
HALA_EXPORT size_t hala_sched_workspace_route_count(void);
HALA_EXPORT const hala_sched_workspace_route_t* hala_sched_workspace_route_at(size_t index);
HALA_EXPORT const hala_sched_workspace_route_t* hala_sched_workspace_route_find(
    const char* route_id);
HALA_EXPORT hala_status_t hala_sched_workspace_route_format(
    const hala_sched_workspace_route_t* route,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_sched_workspace_entry_format(
    const hala_sched_workspace_entry_t* entry,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

HALA_EXPORT size_t hala_sched_asset_manifest_count(void);
HALA_EXPORT const hala_sched_asset_manifest_entry_t* hala_sched_asset_manifest_at(size_t index);
HALA_EXPORT hala_status_t hala_sched_asset_manifest_entry_format(
    const hala_sched_asset_manifest_entry_t* entry,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT size_t hala_sched_asset_count(void);
HALA_EXPORT const char* hala_sched_asset_name_at(size_t index);
HALA_EXPORT const char* hala_sched_asset_find(const char* asset_name);
HALA_EXPORT const char* hala_sched_asset_file_name(const char* asset_name);
HALA_EXPORT const char* hala_sched_asset_source_path(const char* asset_name);
HALA_EXPORT hala_status_t hala_sched_load_asset_text(
    const char* asset_name,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_sched_asset_format(
    const char* asset_name,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_sched_compare_assets(
    const hala_sched_named_asset_t* left_assets,
    size_t left_count,
    const hala_sched_named_asset_t* right_assets,
    size_t right_count,
    hala_sched_asset_comparison_t* comparison);
HALA_EXPORT hala_status_t hala_sched_asset_comparison_format(
    const hala_sched_asset_comparison_t* comparison,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_sched_archive_assets(
    const char* root_path,
    hala_sched_archived_asset_t* archived_assets,
    size_t archived_capacity,
    size_t* archived_count);

HALA_EXPORT size_t hala_sched_formal_object_count(void);
HALA_EXPORT const hala_sched_formal_object_t* hala_sched_formal_object_at(size_t index);
HALA_EXPORT const hala_sched_formal_object_t* hala_sched_formal_object_find(
    const char* object_name);
HALA_EXPORT hala_status_t hala_sched_formal_object_format(
    const hala_sched_formal_object_t* object,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_sched_formal_object_payload_format(
    const char* object_name,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

HALA_EXPORT size_t hala_sched_runtime_archive_count(void);
HALA_EXPORT const char* hala_sched_runtime_archive_name_at(size_t index);
HALA_EXPORT const char* hala_sched_runtime_archive_find(
    const char* archive_name);
HALA_EXPORT hala_status_t hala_sched_runtime_archive_format(
    const char* archive_name,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_sched_task_graph_snapshot_archive_format(
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_sched_schedule_log_archive_format(
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_sched_scheduler_topology_chain_archive_format(
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_sched_device_capability_catalog_archive_format(
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_sched_device_topology_snapshot_archive_format(
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_sched_gpu_job_ticket_archive_format(
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_sched_scheduler_acceptance_profile_archive_format(
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_sched_scheduler_acceptance_evidence_archive_format(
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

HALA_EXPORT size_t hala_sched_public_capability_count(void);
HALA_EXPORT const char* hala_sched_public_capability_at(size_t index);

HALA_EXPORT size_t hala_sched_internal_validation_capability_count(void);
HALA_EXPORT const char* hala_sched_internal_validation_capability_at(size_t index);

HALA_EXPORT size_t hala_sched_capability_commitment_count(void);
HALA_EXPORT const hala_sched_capability_commitment_t* hala_sched_capability_commitment_at(
    size_t index);
HALA_EXPORT const hala_sched_capability_commitment_t* hala_sched_capability_commitment_find(
    const char* capability_id);
HALA_EXPORT hala_status_t hala_sched_capability_commitment_format(
    const hala_sched_capability_commitment_t* commitment,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

HALA_EXPORT size_t hala_sched_stage_deliverable_count(void);
HALA_EXPORT const hala_sched_stage_deliverable_t* hala_sched_stage_deliverable_at(size_t index);
HALA_EXPORT const hala_sched_stage_deliverable_t* hala_sched_stage_deliverable_find(
    const char* deliverable_id);
HALA_EXPORT hala_status_t hala_sched_stage_deliverable_format(
    const hala_sched_stage_deliverable_t* deliverable,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

HALA_EXPORT size_t hala_sched_external_bridge_count(void);
HALA_EXPORT const hala_sched_external_bridge_t* hala_sched_external_bridge_at(size_t index);
HALA_EXPORT const hala_sched_external_bridge_t* hala_sched_external_bridge_find(
    const char* bridge_id);
HALA_EXPORT hala_status_t hala_sched_external_bridge_format(
    const hala_sched_external_bridge_t* bridge,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

HALA_EXPORT size_t hala_sched_coordination_contract_count(void);
HALA_EXPORT const hala_sched_coordination_contract_t* hala_sched_coordination_contract_at(
    size_t index);
HALA_EXPORT const hala_sched_coordination_contract_t* hala_sched_coordination_contract_find(
    const char* contract_id);
HALA_EXPORT hala_status_t hala_sched_coordination_contract_format(
    const hala_sched_coordination_contract_t* contract,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

HALA_EXPORT size_t hala_sched_shared_foundation_recovery_point_count(void);
HALA_EXPORT const hala_sched_shared_foundation_recovery_point_t*
hala_sched_shared_foundation_recovery_point_at(size_t index);
HALA_EXPORT const hala_sched_shared_foundation_recovery_point_t*
hala_sched_shared_foundation_recovery_point_find(const char* scheduler_surface);
HALA_EXPORT hala_status_t hala_sched_shared_foundation_recovery_point_format(
    const hala_sched_shared_foundation_recovery_point_t* recovery_point,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

HALA_EXPORT size_t hala_sched_integration_target_count(void);
HALA_EXPORT const char* hala_sched_integration_target_at(size_t index);

HALA_EXPORT size_t hala_sched_role_target_count(void);
HALA_EXPORT const char* hala_sched_role_target_at(size_t index);

HALA_EXPORT size_t hala_sched_reference_profile_count(void);
HALA_EXPORT const char* hala_sched_reference_profile_at(size_t index);

HALA_EXPORT size_t hala_sched_hardware_evaluation_lane_count(void);
HALA_EXPORT const char* hala_sched_hardware_evaluation_lane_at(size_t index);

HALA_EXPORT size_t hala_sched_phase_progression_count(void);
HALA_EXPORT const hala_sched_phase_progression_step_t* hala_sched_phase_progression_at(size_t index);

HALA_EXPORT size_t hala_sched_pending_promotion_capability_count(void);
HALA_EXPORT const char* hala_sched_pending_promotion_capability_at(size_t index);
HALA_EXPORT size_t hala_sched_first_usable_blocking_bridge_count(void);
HALA_EXPORT const char* hala_sched_first_usable_blocking_bridge_at(size_t index);
HALA_EXPORT size_t hala_sched_first_usable_missing_delivery_category_count(void);
HALA_EXPORT const char* hala_sched_first_usable_missing_delivery_category_at(size_t index);
HALA_EXPORT size_t hala_sched_first_usable_blocking_reason_count(void);
HALA_EXPORT const char* hala_sched_first_usable_blocking_reason_at(size_t index);

HALA_EXPORT hala_status_t hala_sched_delivery_coverage_get(
    hala_sched_delivery_coverage_t* coverage);

HALA_EXPORT hala_status_t hala_sched_delivery_coverage_format(
    const hala_sched_delivery_coverage_t* coverage,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

HALA_EXPORT hala_status_t hala_sched_foundation_integrity_report_get(
    hala_sched_foundation_integrity_report_t* report);

HALA_EXPORT hala_status_t hala_sched_foundation_integrity_report_format(
    const hala_sched_foundation_integrity_report_t* report,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

HALA_EXPORT bool hala_sched_foundation_is_consistent(void);

HALA_EXPORT hala_status_t hala_sched_first_usable_readiness_report_get(
    hala_sched_first_usable_readiness_report_t* report);

HALA_EXPORT hala_status_t hala_sched_first_usable_readiness_report_format(
    const hala_sched_first_usable_readiness_report_t* report,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

HALA_EXPORT size_t hala_sched_workflow_runtime_count(void);
HALA_EXPORT const char* hala_sched_workflow_runtime_name_at(size_t index);
HALA_EXPORT const char* hala_sched_workflow_runtime_find(
    const char* workflow_name);
HALA_EXPORT size_t hala_sched_workflow_bundle_count(void);
HALA_EXPORT const char* hala_sched_workflow_bundle_name_at(size_t index);
HALA_EXPORT const char* hala_sched_workflow_bundle_find(
    const char* workflow_name);

HALA_EXPORT hala_status_t hala_sched_workflow_runtime_format(
    const char* workflow_name,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

HALA_EXPORT hala_status_t hala_sched_workflow_bundle_format(
    const char* workflow_name,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

#ifdef __cplusplus
}
#endif
