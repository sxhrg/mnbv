#pragma once

#include <stddef.h>

#include "../../include/hala_platform.h"
#include "../../include/hala_runtime.h"
#include "../../include/hala_memory.h"
#include "../../include/hala_array.h"
#include "../../include/hala_sparse.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HALA_EM_SCHEMA_ID 18u
#define HALA_EM_VERSION_MAJOR 1u
#define HALA_EM_VERSION_MINOR 0u
#define HALA_EM_VERSION_PATCH 0u

#define HALA_EM_NAME_CAP 64
#define HALA_EM_ID_CAP 96
#define HALA_EM_NOTE_CAP 256
#define HALA_EM_REPORT_CAP 2048
#define HALA_EM_MANIFEST_CAP 16384
#define HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_CAP 8
#define HALA_EM_CAPABILITY_FREEZE_MATRIX_CAP 16
#define HALA_EM_STANDARD_CASE_CATALOG_CASE_CAP 8
#define HALA_EM_REGRESSION_CASE_MANIFEST_NAMESPACE "embedded_case_manifest"
#define HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX \
    HALA_EM_REGRESSION_CASE_MANIFEST_NAMESPACE "."

#define HALA_EM_STATUS_INVALID_OBJECT       ((hala_status_t)HALA_STATUS_MAKE(HALA_DOMAIN_EM, 0x000001))
#define HALA_EM_STATUS_VERSION_MISMATCH     ((hala_status_t)HALA_STATUS_MAKE(HALA_DOMAIN_EM, 0x000002))
#define HALA_EM_STATUS_WORKFLOW_GAP         ((hala_status_t)HALA_STATUS_MAKE(HALA_DOMAIN_EM, 0x000003))
#define HALA_EM_STATUS_INTEGRATION_GAP      ((hala_status_t)HALA_STATUS_MAKE(HALA_DOMAIN_EM, 0x000004))
#define HALA_EM_STATUS_ACCEPTANCE_FAIL      ((hala_status_t)HALA_STATUS_MAKE(HALA_DOMAIN_EM, 0x000005))
#define HALA_EM_STATUS_PACKAGE_FAIL         ((hala_status_t)HALA_STATUS_MAKE(HALA_DOMAIN_EM, 0x000006))
#define HALA_EM_STATUS_BRIDGE_PLAN_INCOMPLETE ((hala_status_t)HALA_STATUS_MAKE(HALA_DOMAIN_EM, 0x000007))
#define HALA_EM_STATUS_NUMERICAL_DRIFT      ((hala_status_t)HALA_STATUS_MAKE(HALA_DOMAIN_EM, 0x000008))
#define HALA_EM_STATUS_PERFORMANCE_FAIL     ((hala_status_t)HALA_STATUS_MAKE(HALA_DOMAIN_EM, 0x000009))
#define HALA_EM_STATUS_INTERNAL_ONLY        ((hala_status_t)HALA_STATUS_MAKE(HALA_DOMAIN_EM, 0x00000A))
#define HALA_EM_STATUS_RECLAIM_GAP          ((hala_status_t)HALA_STATUS_MAKE(HALA_DOMAIN_EM, 0x00000B))
#define HALA_EM_STATUS_DELIVERABLE_GAP      ((hala_status_t)HALA_STATUS_MAKE(HALA_DOMAIN_EM, 0x00000C))

typedef enum {
    HALA_EM_OBJECT_NONE = 0,
    HALA_EM_OBJECT_FIELD = 1,
    HALA_EM_OBJECT_BOUNDARY_TABLE = 2,
    HALA_EM_OBJECT_POTENTIAL_RECORD = 3,
    HALA_EM_OBJECT_INTERPRETATION_REPORT = 4
} hala_em_object_kind_t;

typedef enum {
    HALA_EM_PHASE_ELECTROSTATIC = 1,
    HALA_EM_PHASE_MAGNETOSTATIC = 2
} hala_em_phase_t;

typedef enum {
    HALA_EM_BOUNDARY_DIRICHLET_POTENTIAL = 1,
    HALA_EM_BOUNDARY_NEUMANN_FLUX = 2,
    HALA_EM_BOUNDARY_SURFACE_CHARGE = 3,
    HALA_EM_BOUNDARY_TOTAL_CURRENT = 4,
    HALA_EM_BOUNDARY_CURRENT_SHEET = 5,
    HALA_EM_BOUNDARY_FLOATING_CONDUCTOR = 6,
    HALA_EM_BOUNDARY_MAGNETIC_INSULATION = 7,
    HALA_EM_BOUNDARY_SYMMETRY = 8
} hala_em_boundary_kind_t;

typedef enum {
    HALA_EM_CAPABILITY_INTERNAL_ONLY = 0,
    HALA_EM_CAPABILITY_PUBLIC_FREEZE = 1,
    HALA_EM_CAPABILITY_MAINLINE_READY = 2
} hala_em_capability_state_t;

typedef enum {
    HALA_EM_PACKAGE_RESULT_OBJECT = 1,
    HALA_EM_PACKAGE_SOLVER_CACHE = 2,
    HALA_EM_PACKAGE_REGRESSION_SAMPLE = 3
} hala_em_package_kind_t;

typedef enum {
    HALA_EM_SCENARIO_TEACHING_SAMPLE = 1,
    HALA_EM_SCENARIO_HARMONIC_BRIDGE = 2
} hala_em_scenario_t;

typedef enum {
    HALA_EM_STAGE_FOUNDATION_FREEZE = 0,
    HALA_EM_STAGE_FIRST_BATCH_USABLE = 1,
    HALA_EM_STAGE_CROSS_MODULE_COORDINATION = 2,
    HALA_EM_STAGE_PERFORMANCE_CLOSURE = 3
} hala_em_stage_t;

typedef enum {
    HALA_EM_GATE_FUNCTIONAL_COMPLETENESS = 1,
    HALA_EM_GATE_NUMERICAL_STABILITY = 2,
    HALA_EM_GATE_PERFORMANCE_CEILING = 3
} hala_em_gate_dimension_t;

enum {
    HALA_EM_WORKFLOW_FIELD_MODELING = 1u << 0,
    HALA_EM_WORKFLOW_ASSET_LOADING = 1u << 1,
    HALA_EM_WORKFLOW_SOLVER_CONFIG = 1u << 2
};

enum {
    HALA_EM_CAP_FORMAL_OBJECTS = 1u << 0,
    HALA_EM_CAP_RESULT_PACKAGE = 1u << 1,
    HALA_EM_CAP_SOLVER_CACHE = 1u << 2,
    HALA_EM_CAP_REGRESSION_PACKAGE = 1u << 3,
    HALA_EM_CAP_TEACHING_TEMPLATE = 1u << 4,
    HALA_EM_CAP_HARMONIC_BRIDGE = 1u << 5,
    HALA_EM_CAP_AVX2_CANDIDATE = 1u << 6,
    HALA_EM_CAP_AVX512_CANDIDATE = 1u << 7,
    HALA_EM_CAP_CUDA_CANDIDATE = 1u << 8,
    HALA_EM_CAP_INTEGRATION_ENTRY = 1u << 9
};

typedef struct {
    uint16_t major;
    uint16_t minor;
    uint16_t patch;
    uint16_t schema_id;
} hala_em_version_t;

typedef struct {
    int64_t prepare_us;
    int64_t solve_us;
    int64_t post_us;
    int64_t total_us;
    int64_t workspace_bytes;
    int32_t avx2_candidate;
    int32_t avx512_candidate;
    int32_t cuda_candidate;
} hala_em_perf_metrics_t;

typedef struct {
    double completeness_min;
    double rel_linf_error_max;
} hala_em_acceptance_gate_t;

typedef struct {
    double completeness_score;
    double rel_linf_error;
    double performance_score;
    int32_t pass_functional;
    int32_t pass_stability;
    int32_t pass_performance;
    int32_t fully_passed;
    hala_status_t status;
} hala_em_acceptance_result_t;

typedef struct {
    int32_t workspace_ready;
    int32_t scheduler_ready;
    int32_t project_ready;
    char workspace_entry[HALA_EM_ID_CAP];
    char scheduler_entry[HALA_EM_ID_CAP];
    char project_entry[HALA_EM_ID_CAP];
} hala_em_integration_entry_t;

typedef struct {
    int32_t active;
    char bridge_name[HALA_EM_NAME_CAP];
    char scope[HALA_EM_ID_CAP];
    char replacement_plan[HALA_EM_NOTE_CAP];
    char exit_condition[HALA_EM_NOTE_CAP];
} hala_em_bridge_plan_t;

typedef struct {
    char contract_id[HALA_EM_ID_CAP];
    uint32_t public_mask;
    uint32_t internal_mask;
    uint32_t promotion_ready_mask;
    hala_em_bridge_plan_t bridge_plan;
} hala_em_capability_contract_t;

typedef struct {
    const char* capability_id;
    hala_em_capability_state_t capability_state;
    hala_em_stage_t promotion_stage;
    const char* promotion_rule;
    uint32_t workflow_mask;
} hala_em_capability_descriptor_t;

typedef struct {
    hala_em_object_kind_t object_kind;
    const char* object_id;
    const char* display_name;
    const char* asset_path;
    hala_em_capability_state_t capability_state;
    uint32_t workflow_mask;
} hala_em_formal_object_contract_t;

typedef struct {
    const char* semantic_id;
    hala_em_object_kind_t object_kind;
    const char* object_id;
    const char* naming_contract;
    const char* version_contract;
    const char* parameter_scope;
    const char* result_interpretation;
    const char* primary_pack_id;
    const char* regression_pack_id;
    const char* workspace_route_id;
    const char* scheduler_route_id;
    const char* project_route_id;
    const char* acceptance_gate_ids;
    const char* shared_foundation_contract;
    const char* writeback_target;
    const char* reference_profile;
    hala_em_capability_state_t capability_state;
} hala_em_object_semantics_contract_t;

typedef struct {
    uint32_t workflow_flag;
    const char* workflow_id;
    const char* display_name;
    const char* required_objects;
    const char* outputs;
    const char* runtime_alignment;
    const char* reference_profile;
    hala_em_capability_state_t capability_state;
} hala_em_workflow_contract_t;

typedef struct {
    const char* gate_id;
    hala_em_gate_dimension_t dimension;
    const char* metric_id;
    const char* comparator;
    double threshold;
    const char* unit;
    const char* evidence_asset;
} hala_em_acceptance_gate_contract_t;

typedef struct {
    const char* tag_id;
    hala_status_t status;
    hala_warning_level_t warning_level;
    const char* meaning;
} hala_em_diagnostic_tag_t;

typedef struct {
    const char* bridge_id;
    const char* upstream;
    const char* scope;
    hala_em_capability_state_t capability_state;
    const char* replacement_plan;
    const char* exit_condition;
} hala_em_external_bridge_t;

typedef struct {
    const char* relation_id;
    const char* counterpart;
    const char* relation_kind;
    const char* scope;
    hala_em_capability_state_t capability_state;
    const char* evidence_asset;
} hala_em_relationship_contract_t;

typedef struct {
    const char* reclaim_id;
    const char* shared_layer;
    const char* reuse_scope;
    const char* owned_assets;
    const char* writeback_target;
    const char* diagnostic_tag;
} hala_em_reclaim_point_t;

typedef struct {
    const char* pack_id;
    hala_em_package_kind_t package_kind;
    const char* asset_path;
    const char* object_ids;
    uint32_t workflow_mask;
    const char* integration_targets;
    hala_em_capability_state_t capability_state;
    int32_t allows_internal_instances;
} hala_em_asset_pack_contract_t;

typedef struct {
    const char* deliverable_id;
    const char* deliverable_kind;
    const char* asset_path;
    const char* owner_workflow;
    const char* commitment;
    hala_em_capability_state_t capability_state;
    int32_t public_sample;
    const char* diagnostic_tag;
} hala_em_stage_deliverable_t;

typedef struct {
    const char* template_id;
    hala_em_scenario_t scenario;
    uint32_t workflow_mask;
    const char* asset_path;
    hala_em_capability_state_t capability_state;
    const char* reference_profile;
    const char* documentation_asset;
} hala_em_template_asset_t;

typedef struct {
    const char* case_id;
    hala_em_scenario_t scenario;
    uint32_t workflow_mask;
    const char* asset_path;
    const char* reference_profile;
    const char* documentation_asset;
    hala_em_capability_state_t capability_state;
    int32_t public_sample;
} hala_em_acceptance_case_desc_t;

typedef struct {
    const char* entry_id;
    const char* target_system;
    const char* primary_object_id;
    const char* asset_path;
} hala_em_integration_route_t;

typedef struct {
    const char* lane_id;
    uint32_t capability_bit;
    hala_em_capability_state_t capability_state;
    const char* evaluation_scope;
    const char* promotion_rule;
} hala_em_hardware_lane_t;

typedef struct {
    const char* rule_id;
    hala_em_stage_t from_stage;
    hala_em_stage_t to_stage;
    const char* const* required_gate_ids;
    int32_t required_gate_count;
    const char* const* required_deliverable_ids;
    int32_t required_deliverable_count;
    const char* const* required_reclaim_ids;
    int32_t required_reclaim_count;
    const char* const* required_bridge_ids;
    int32_t required_bridge_count;
    const char* const* promoted_capabilities;
    int32_t promoted_capability_count;
    const char* note;
} hala_em_promotion_rule_t;

typedef struct {
    hala_em_stage_t current_stage;
    hala_em_stage_t promotion_target;
    double public_capability_coverage_ratio;
    double formal_object_coverage_ratio;
    double workflow_coverage_ratio;
    double deliverable_coverage_ratio;
    double reclaim_coverage_ratio;
    double acceptance_case_coverage_ratio;
    double integration_route_coverage_ratio;
    double bridge_exit_plan_coverage_ratio;
    double max_relative_linf_error;
    double min_performance_ratio;
    int32_t gate_public_capability_coverage;
    int32_t gate_formal_object_coverage;
    int32_t gate_workflow_coverage;
    int32_t gate_deliverable_coverage;
    int32_t gate_reclaim_coverage;
    int32_t gate_acceptance_case_coverage;
    int32_t gate_integration_route_coverage;
    int32_t gate_bridge_exit_plan_coverage;
    int32_t promotion_ready;
    const char* const* blocking_items;
    int32_t blocking_item_count;
} hala_em_foundation_readiness_t;

typedef struct {
    const char* packet_id;
    hala_em_stage_t stage;
    const char* version_tag;
    const char* const* public_capabilities;
    int32_t public_capability_count;
    const char* const* internal_validation_capabilities;
    int32_t internal_validation_capability_count;
    const char* const* runtime_alignment;
    int32_t runtime_alignment_count;
    const char* const* reference_profiles;
    int32_t reference_profile_count;
    const char* const* documentation_assets;
    int32_t documentation_asset_count;
    const hala_em_capability_descriptor_t* capability_descriptors;
    int32_t capability_descriptor_count;
    const hala_em_formal_object_contract_t* formal_objects;
    int32_t formal_object_count;
    const hala_em_object_semantics_contract_t* object_semantics;
    int32_t object_semantic_count;
    const hala_em_workflow_contract_t* workflows;
    int32_t workflow_count;
    const hala_em_acceptance_gate_contract_t* acceptance_gates;
    int32_t acceptance_gate_count;
    const hala_em_diagnostic_tag_t* diagnostic_tags;
    int32_t diagnostic_tag_count;
    const hala_em_reclaim_point_t* reclaim_points;
    int32_t reclaim_point_count;
    const hala_em_asset_pack_contract_t* asset_pack_contracts;
    int32_t asset_pack_contract_count;
    const hala_em_stage_deliverable_t* stage_deliverables;
    int32_t stage_deliverable_count;
    const hala_em_template_asset_t* template_assets;
    int32_t template_asset_count;
    const hala_em_acceptance_case_desc_t* acceptance_cases;
    int32_t acceptance_case_count;
    const hala_em_integration_route_t* integration_routes;
    int32_t integration_route_count;
    const hala_em_hardware_lane_t* hardware_lanes;
    int32_t hardware_lane_count;
    const hala_em_external_bridge_t* external_bridges;
    int32_t external_bridge_count;
    const hala_em_relationship_contract_t* relationship_contracts;
    int32_t relationship_contract_count;
    const hala_em_promotion_rule_t* promotion_rules;
    int32_t promotion_rule_count;
    const hala_em_foundation_readiness_t* readiness;
    const hala_em_bridge_plan_t* external_bridge_plan;
} hala_em_foundation_packet_t;

typedef struct {
    char packet_id[HALA_EM_ID_CAP];
    hala_em_stage_t stage;
    char version_tag[HALA_EM_NAME_CAP];
    int32_t public_capability_count;
    char public_capabilities[HALA_EM_REPORT_CAP];
    int32_t internal_validation_count;
    char internal_validation[HALA_EM_REPORT_CAP];
    int32_t formal_object_count;
    char formal_objects[HALA_EM_REPORT_CAP];
    int32_t workflow_count;
    char workflows[HALA_EM_REPORT_CAP];
    int32_t acceptance_gate_count;
    char acceptance_gates[HALA_EM_REPORT_CAP];
    char runtime_alignment[HALA_EM_REPORT_CAP];
    char reference_profiles[HALA_EM_REPORT_CAP];
    char documentation_assets[HALA_EM_REPORT_CAP];
    char diagnostic_tags[HALA_EM_REPORT_CAP];
    int32_t reclaim_point_count;
    char reclaim_points[HALA_EM_REPORT_CAP];
    char object_semantics[HALA_EM_REPORT_CAP];
    char asset_packs[HALA_EM_REPORT_CAP];
    int32_t stage_deliverable_count;
    char stage_deliverables[HALA_EM_REPORT_CAP];
    int32_t template_count;
    char templates[HALA_EM_REPORT_CAP];
    int32_t acceptance_case_count;
    char acceptance_cases[HALA_EM_REPORT_CAP];
    int32_t integration_route_count;
    char integration_routes[HALA_EM_REPORT_CAP];
    int32_t hardware_lane_count;
    char hardware_lanes[HALA_EM_REPORT_CAP];
    int32_t external_bridge_count;
    char external_bridges[HALA_EM_REPORT_CAP];
    int32_t relationship_count;
    char relationships[HALA_EM_REPORT_CAP];
    int32_t promotion_rule_count;
    char promotion_rules[HALA_EM_REPORT_CAP];
    hala_em_stage_t readiness_target;
    int32_t promotion_ready;
    int32_t blocking_item_count;
    char blocking_items[HALA_EM_REPORT_CAP];
    char bridge_name[HALA_EM_NAME_CAP];
    char bridge_scope[HALA_EM_ID_CAP];
    char bridge_replacement_plan[HALA_EM_NOTE_CAP];
    char bridge_exit_condition[HALA_EM_NOTE_CAP];
} hala_em_foundation_packet_summary_t;

typedef struct {
    char readiness_id[HALA_EM_ID_CAP];
    char packet_id[HALA_EM_ID_CAP];
    hala_em_stage_t current_stage;
    hala_em_stage_t promotion_target;
    char promotion_rule[HALA_EM_ID_CAP];
    double public_capability_coverage_ratio;
    double formal_object_coverage_ratio;
    double workflow_coverage_ratio;
    double deliverable_coverage_ratio;
    double reclaim_coverage_ratio;
    double acceptance_case_coverage_ratio;
    double integration_route_coverage_ratio;
    double bridge_exit_plan_coverage_ratio;
    double max_relative_linf_error;
    double min_performance_ratio;
    int32_t gate_public_capability_coverage;
    int32_t gate_formal_object_coverage;
    int32_t gate_workflow_coverage;
    int32_t gate_deliverable_coverage;
    int32_t gate_reclaim_coverage;
    int32_t gate_acceptance_case_coverage;
    int32_t gate_integration_route_coverage;
    int32_t gate_bridge_exit_plan_coverage;
    int32_t promotion_ready;
    int32_t blocking_item_count;
    char blocking_items[HALA_EM_REPORT_CAP];
    char bridge_name[HALA_EM_NAME_CAP];
    char bridge_scope[HALA_EM_ID_CAP];
    char bridge_replacement_plan[HALA_EM_NOTE_CAP];
    char bridge_exit_condition[HALA_EM_NOTE_CAP];
    char promotion_note[HALA_EM_NOTE_CAP];
} hala_em_foundation_readiness_summary_t;

typedef struct {
    char capability_id[HALA_EM_ID_CAP];
    hala_em_capability_state_t capability_state;
    hala_em_stage_t promotion_stage;
    char promotion_rule[HALA_EM_NOTE_CAP];
    uint32_t workflow_mask;
    char workflow_names[HALA_EM_NOTE_CAP];
    char commitment_lane[HALA_EM_NAME_CAP];
} hala_em_capability_freeze_matrix_entry_summary_t;

typedef struct {
    char matrix_id[HALA_EM_ID_CAP];
    char packet_id[HALA_EM_ID_CAP];
    hala_em_stage_t stage;
    int32_t capability_count;
    int32_t public_commitment_count;
    int32_t internal_validation_count;
    char public_commitments[HALA_EM_REPORT_CAP];
    char internal_validations[HALA_EM_REPORT_CAP];
    hala_em_capability_freeze_matrix_entry_summary_t
        capabilities[HALA_EM_CAPABILITY_FREEZE_MATRIX_CAP];
} hala_em_capability_freeze_matrix_summary_t;

typedef struct {
    char capability_id[HALA_EM_ID_CAP];
    hala_em_capability_state_t capability_state;
    hala_em_stage_t current_stage;
    hala_em_stage_t promotion_stage;
    uint32_t capability_bit;
    uint32_t workflow_mask;
    char workflow_names[HALA_EM_NOTE_CAP];
    char commitment_lane[HALA_EM_NAME_CAP];
    char promotion_rule[HALA_EM_NOTE_CAP];
    int32_t public_commitment;
    int32_t internal_validation;
    int32_t foundation_gate_ready;
    int32_t promotion_ready;
} hala_em_capability_commitment_summary_t;

typedef struct {
    hala_em_version_t version;
    hala_em_phase_t phase;
    hala_em_capability_state_t capability_state;
    uint32_t workflow_mask;
    int32_t sample_count;
    int32_t component_count;
    double reference_scale;
    double frequency_hz;
    char object_id[HALA_EM_ID_CAP];
    char geometry_asset_id[HALA_EM_ID_CAP];
    char material_asset_id[HALA_EM_ID_CAP];
    char solver_config_id[HALA_EM_ID_CAP];
    hala_array_t* coordinates;
    hala_array_t* values;
    hala_array_t* magnitudes;
    hala_sparse_t* connectivity;
} hala_em_field_object_t;

typedef struct {
    char field_manifest_id[HALA_EM_ID_CAP];
    char packet_id[HALA_EM_ID_CAP];
    hala_em_stage_t stage;
    char semantic_id[HALA_EM_ID_CAP];
    char field_object[HALA_EM_ID_CAP];
    char asset_path[HALA_EM_ID_CAP];
    hala_em_phase_t phase;
    hala_em_version_t version;
    hala_em_capability_state_t capability_state;
    uint32_t workflow_mask;
    char workflow_names[HALA_EM_REPORT_CAP];
    int32_t sample_count;
    int32_t component_count;
    double reference_scale;
    double frequency_hz;
    char geometry_asset_id[HALA_EM_ID_CAP];
    char material_asset_id[HALA_EM_ID_CAP];
    char solver_config_id[HALA_EM_ID_CAP];
    char coordinates_shape[HALA_EM_NAME_CAP];
    char values_shape[HALA_EM_NAME_CAP];
    char magnitudes_shape[HALA_EM_NAME_CAP];
    char connectivity_shape[HALA_EM_NAME_CAP];
    int32_t connectivity_nnz;
    int64_t total_container_bytes;
    char primary_pack[HALA_EM_ID_CAP];
    char regression_pack[HALA_EM_ID_CAP];
    char project_route[HALA_EM_ID_CAP];
    char project_target[HALA_EM_ID_CAP];
    char project_asset_path[HALA_EM_ID_CAP];
    char acceptance_gates[HALA_EM_REPORT_CAP];
    char shared_foundation_contract[HALA_EM_REPORT_CAP];
    char writeback_target[HALA_EM_ID_CAP];
    char reference_profile[HALA_EM_ID_CAP];
} hala_em_field_object_manifest_summary_t;

typedef struct {
    hala_em_version_t version;
    hala_em_phase_t phase;
    hala_em_capability_state_t capability_state;
    uint32_t workflow_mask;
    int32_t entry_count;
    char object_id[HALA_EM_ID_CAP];
    hala_array_t* target_ids;
    hala_array_t* boundary_kinds;
    hala_array_t* amplitudes;
    hala_array_t* directions;
    hala_array_t* priorities;
    hala_array_t* enabled;
} hala_em_boundary_excitation_table_t;

typedef struct {
    char boundary_manifest_id[HALA_EM_ID_CAP];
    char packet_id[HALA_EM_ID_CAP];
    hala_em_stage_t stage;
    char semantic_id[HALA_EM_ID_CAP];
    char boundary_table[HALA_EM_ID_CAP];
    char asset_path[HALA_EM_ID_CAP];
    hala_em_phase_t phase;
    hala_em_version_t version;
    hala_em_capability_state_t capability_state;
    uint32_t workflow_mask;
    char workflow_names[HALA_EM_REPORT_CAP];
    int32_t entry_count;
    int32_t active_entry_count;
    char target_ids_shape[HALA_EM_NAME_CAP];
    char boundary_kinds_shape[HALA_EM_NAME_CAP];
    char amplitudes_shape[HALA_EM_NAME_CAP];
    char directions_shape[HALA_EM_NAME_CAP];
    char priorities_shape[HALA_EM_NAME_CAP];
    char enabled_shape[HALA_EM_NAME_CAP];
    int64_t total_container_bytes;
    char primary_pack[HALA_EM_ID_CAP];
    char regression_pack[HALA_EM_ID_CAP];
    char acceptance_gates[HALA_EM_REPORT_CAP];
    char shared_foundation_contract[HALA_EM_REPORT_CAP];
    char writeback_target[HALA_EM_ID_CAP];
    char reference_profile[HALA_EM_ID_CAP];
} hala_em_boundary_excitation_table_manifest_summary_t;

typedef struct {
    hala_em_version_t version;
    hala_em_phase_t phase;
    hala_em_capability_state_t capability_state;
    uint32_t workflow_mask;
    int32_t sample_count;
    double reference_level;
    double stored_energy;
    double max_residual;
    char object_id[HALA_EM_ID_CAP];
    char gauge_name[HALA_EM_NAME_CAP];
    hala_array_t* sample_ids;
    hala_array_t* scalar_potential;
    hala_array_t* vector_potential;
    hala_array_t* residual_history;
} hala_em_potential_record_t;

typedef struct {
    char potential_manifest_id[HALA_EM_ID_CAP];
    char packet_id[HALA_EM_ID_CAP];
    hala_em_stage_t stage;
    char semantic_id[HALA_EM_ID_CAP];
    char potential_record[HALA_EM_ID_CAP];
    char asset_path[HALA_EM_ID_CAP];
    hala_em_phase_t phase;
    hala_em_version_t version;
    hala_em_capability_state_t capability_state;
    uint32_t workflow_mask;
    char workflow_names[HALA_EM_REPORT_CAP];
    int32_t sample_count;
    int32_t residual_count;
    double reference_level;
    double stored_energy;
    double max_residual;
    char gauge_name[HALA_EM_NAME_CAP];
    char sample_ids_shape[HALA_EM_NAME_CAP];
    char scalar_potential_shape[HALA_EM_NAME_CAP];
    char vector_potential_shape[HALA_EM_NAME_CAP];
    char residual_history_shape[HALA_EM_NAME_CAP];
    int64_t total_container_bytes;
    char primary_pack[HALA_EM_ID_CAP];
    char regression_pack[HALA_EM_ID_CAP];
    char scheduler_route[HALA_EM_ID_CAP];
    char scheduler_target[HALA_EM_ID_CAP];
    char scheduler_asset_path[HALA_EM_ID_CAP];
    char acceptance_gates[HALA_EM_REPORT_CAP];
    char shared_foundation_contract[HALA_EM_REPORT_CAP];
    char writeback_target[HALA_EM_ID_CAP];
    char reference_profile[HALA_EM_ID_CAP];
} hala_em_potential_record_manifest_summary_t;

typedef struct {
    hala_em_version_t version;
    hala_em_phase_t phase;
    hala_em_capability_state_t capability_state;
    uint32_t workflow_mask;
    hala_status_t status;
    int32_t warning_count;
    double completeness_score;
    double numeric_stability_score;
    double performance_score;
    char object_id[HALA_EM_ID_CAP];
    char audience_primary[HALA_EM_NAME_CAP];
    char audience_secondary[HALA_EM_NAME_CAP];
    char summary[HALA_EM_REPORT_CAP];
    char explanation[HALA_EM_REPORT_CAP];
    hala_diagnostic_snapshot_t snapshot;
    hala_em_perf_metrics_t perf;
    hala_em_acceptance_result_t acceptance;
    hala_em_capability_contract_t contract;
    hala_em_integration_entry_t integration;
} hala_em_interpretation_report_t;

typedef struct {
    char report_manifest_id[HALA_EM_ID_CAP];
    char packet_id[HALA_EM_ID_CAP];
    hala_em_stage_t stage;
    char report_object[HALA_EM_ID_CAP];
    char asset_path[HALA_EM_ID_CAP];
    hala_em_phase_t phase;
    hala_em_version_t version;
    hala_em_capability_state_t capability_state;
    hala_status_t status;
    uint32_t workflow_mask;
    char workflow_names[HALA_EM_REPORT_CAP];
    uint32_t public_mask;
    char public_capabilities[HALA_EM_REPORT_CAP];
    uint32_t internal_mask;
    char internal_validation[HALA_EM_REPORT_CAP];
    uint32_t promotion_ready_mask;
    char promotion_ready[HALA_EM_REPORT_CAP];
    char audience_primary[HALA_EM_NAME_CAP];
    char audience_secondary[HALA_EM_NAME_CAP];
    int32_t warning_count;
    double completeness_score;
    double numeric_stability_score;
    double performance_score;
    hala_status_t acceptance_status;
    double acceptance_completeness;
    double acceptance_relative_linf;
    double acceptance_performance;
    int32_t acceptance_fully_passed;
    hala_em_perf_metrics_t measured;
    char report_summary[HALA_EM_REPORT_CAP];
    char runtime_alignment[HALA_EM_NOTE_CAP];
    char reference_profiles[HALA_EM_NOTE_CAP];
    char reclaim_points[HALA_EM_REPORT_CAP];
    char object_semantics[HALA_EM_REPORT_CAP];
    char stage_deliverables[HALA_EM_REPORT_CAP];
    char promotion_rules[HALA_EM_REPORT_CAP];
    int32_t workspace_ready;
    int32_t scheduler_ready;
    int32_t project_ready;
    char workspace_entry[HALA_EM_ID_CAP];
    char scheduler_entry[HALA_EM_ID_CAP];
    char project_entry[HALA_EM_ID_CAP];
    char workspace_route[HALA_EM_ID_CAP];
    int32_t bridge_active;
    char bridge_name[HALA_EM_NAME_CAP];
    char bridge_scope[HALA_EM_ID_CAP];
    char bridge_replacement_plan[HALA_EM_NOTE_CAP];
    char bridge_exit_condition[HALA_EM_NOTE_CAP];
} hala_em_interpretation_report_manifest_summary_t;

typedef struct {
    hala_em_version_t version;
    hala_em_phase_t phase;
    hala_em_capability_state_t capability_state;
    uint32_t workflow_mask;
    hala_em_package_kind_t kind;
    char package_id[HALA_EM_ID_CAP];
    char asset_pack_id[HALA_EM_ID_CAP];
    char asset_path[HALA_EM_ID_CAP];
    hala_array_t* manifest_utf8;
    hala_array_t* object_kinds;
    hala_em_capability_contract_t contract;
    hala_em_integration_entry_t integration;
} hala_em_asset_package_t;

typedef struct {
    char package_id[HALA_EM_ID_CAP];
    hala_em_package_kind_t package_kind;
    char asset_pack_id[HALA_EM_ID_CAP];
    char asset_pack_path[HALA_EM_ID_CAP];
    char asset_pack_objects[HALA_EM_REPORT_CAP];
    char asset_pack_targets[HALA_EM_REPORT_CAP];
    hala_em_capability_state_t asset_pack_state;
    int32_t asset_pack_allows_internal_instances;
    char foundation_packet[HALA_EM_ID_CAP];
    hala_em_stage_t foundation_stage;
    hala_em_phase_t phase;
    hala_em_version_t version;
    hala_em_capability_state_t capability_state;
    uint32_t workflow_mask;
    char workflow_names[HALA_EM_REPORT_CAP];
    char runtime_alignment[HALA_EM_REPORT_CAP];
    char reference_profiles[HALA_EM_REPORT_CAP];
    char reclaim_points[HALA_EM_REPORT_CAP];
    char object_semantics[HALA_EM_REPORT_CAP];
    char stage_deliverables[HALA_EM_REPORT_CAP];
    char external_bridges[HALA_EM_REPORT_CAP];
    char relationships[HALA_EM_REPORT_CAP];
    char promotion_rules[HALA_EM_REPORT_CAP];
    hala_em_stage_t foundation_promotion_target;
    int32_t foundation_promotion_ready;
    uint32_t public_mask;
    char public_capabilities[HALA_EM_REPORT_CAP];
    uint32_t internal_mask;
    char internal_validation[HALA_EM_REPORT_CAP];
    uint32_t promotion_ready_mask;
    char promotion_ready[HALA_EM_REPORT_CAP];
    int32_t bridge_active;
    char bridge_name[HALA_EM_NAME_CAP];
    char bridge_scope[HALA_EM_ID_CAP];
    char bridge_replacement_plan[HALA_EM_NOTE_CAP];
    char bridge_exit_condition[HALA_EM_NOTE_CAP];
    int32_t workspace_ready;
    int32_t scheduler_ready;
    int32_t project_ready;
    char workspace_entry[HALA_EM_ID_CAP];
    char scheduler_entry[HALA_EM_ID_CAP];
    char project_entry[HALA_EM_ID_CAP];
    char field_manifest_id[HALA_EM_ID_CAP];
    char boundary_manifest_id[HALA_EM_ID_CAP];
    char potential_manifest_id[HALA_EM_ID_CAP];
    char report_manifest_id[HALA_EM_ID_CAP];
    char field_object[HALA_EM_ID_CAP];
    char boundary_table[HALA_EM_ID_CAP];
    char potential_record[HALA_EM_ID_CAP];
    char interpretation_report[HALA_EM_ID_CAP];
} hala_em_asset_package_manifest_summary_t;

typedef struct {
    const hala_em_formal_object_contract_t* formal_object;
    const hala_em_object_semantics_contract_t* semantics;
    const hala_em_asset_pack_contract_t* primary_pack;
    const hala_em_asset_pack_contract_t* regression_pack;
    const hala_em_integration_route_t* workspace_route;
    const hala_em_integration_route_t* scheduler_route;
    const hala_em_integration_route_t* project_route;
} hala_em_formal_object_manifest_binding_t;

typedef struct {
    const hala_em_asset_pack_contract_t* asset_pack;
    hala_em_formal_object_manifest_binding_t field_object;
    hala_em_formal_object_manifest_binding_t boundary_table;
    hala_em_formal_object_manifest_binding_t potential_record;
    hala_em_formal_object_manifest_binding_t interpretation_report;
} hala_em_asset_package_manifest_binding_t;

typedef struct {
    char spec_id[HALA_EM_ID_CAP];
    char grid_kind[HALA_EM_NAME_CAP];
    char u_axis_name[HALA_EM_NAME_CAP];
    int32_t u_axis_count;
    char v_axis_name[HALA_EM_NAME_CAP];
    int32_t v_axis_count;
    char extent_u_name[HALA_EM_NAME_CAP];
    double extent_u_value;
    char extent_v_name[HALA_EM_NAME_CAP];
    double extent_v_value;
    char excitation_name[HALA_EM_NAME_CAP];
    double excitation_value;
} hala_em_sample_spec_t;

typedef struct {
    hala_em_version_t version;
    hala_em_phase_t phase;
    hala_em_scenario_t scenario;
    char case_id[HALA_EM_ID_CAP];
    char display_name[HALA_EM_NAME_CAP];
    hala_em_sample_spec_t sample_spec;
    hala_em_acceptance_gate_t gate;
    hala_em_perf_metrics_t budget;
    hala_em_capability_contract_t contract;
    hala_em_integration_entry_t integration;
    hala_em_field_object_t* field_object;
    hala_em_boundary_excitation_table_t* boundary_table;
    hala_em_potential_record_t* potential_record;
    hala_em_interpretation_report_t* report;
    hala_em_asset_package_t* result_package;
    hala_em_asset_package_t* solver_cache_package;
    hala_em_asset_package_t* regression_package;
} hala_em_standard_case_t;

typedef struct {
    char object_id[HALA_EM_ID_CAP];
    char semantic_id[HALA_EM_ID_CAP];
    hala_em_object_kind_t object_kind;
    char display_name[HALA_EM_NAME_CAP];
    hala_em_capability_state_t capability_state;
    char workflow_names[HALA_EM_NOTE_CAP];
    char asset_path[HALA_EM_ID_CAP];
    char naming_contract[HALA_EM_NOTE_CAP];
    char version_contract[HALA_EM_NOTE_CAP];
    char parameter_scope[HALA_EM_NOTE_CAP];
    char result_interpretation[HALA_EM_REPORT_CAP];
    char primary_pack[HALA_EM_ID_CAP];
    char regression_pack[HALA_EM_ID_CAP];
    char workspace_route[HALA_EM_ID_CAP];
    char scheduler_route[HALA_EM_ID_CAP];
    char project_route[HALA_EM_ID_CAP];
    char acceptance_gates[HALA_EM_NOTE_CAP];
    char shared_foundation_contract[HALA_EM_REPORT_CAP];
    char writeback_target[HALA_EM_NOTE_CAP];
    char reference_profile[HALA_EM_ID_CAP];
} hala_em_formal_object_ledger_object_summary_t;

typedef struct {
    char ledger_id[HALA_EM_ID_CAP];
    char packet_id[HALA_EM_ID_CAP];
    hala_em_stage_t stage;
    int32_t object_count;
    char result_pack_ledger[HALA_EM_REPORT_CAP];
    char solver_cache_pack_ledger[HALA_EM_REPORT_CAP];
    char regression_pack_ledger[HALA_EM_REPORT_CAP];
    hala_em_formal_object_ledger_object_summary_t
        objects[HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_CAP];
} hala_em_formal_object_ledger_summary_t;

typedef struct {
    char case_id[HALA_EM_ID_CAP];
    hala_em_scenario_t scenario;
    hala_em_capability_state_t capability_state;
    int32_t public_sample;
    uint32_t workflow_mask;
    char workflow_names[HALA_EM_NOTE_CAP];
    char asset_path[HALA_EM_ID_CAP];
    char reference_profile[HALA_EM_ID_CAP];
    char documentation_asset[HALA_EM_ID_CAP];
    char template_id[HALA_EM_ID_CAP];
    char template_asset[HALA_EM_ID_CAP];
    char workspace_entry[HALA_EM_ID_CAP];
    char scheduler_entry[HALA_EM_ID_CAP];
    char project_entry[HALA_EM_ID_CAP];
    int32_t bridge_active;
    char bridge_name[HALA_EM_NAME_CAP];
    char bridge_scope[HALA_EM_ID_CAP];
    char bridge_replacement_plan[HALA_EM_NOTE_CAP];
    char bridge_exit_condition[HALA_EM_NOTE_CAP];
} hala_em_standard_case_catalog_case_summary_t;

typedef struct {
    char catalog_id[HALA_EM_ID_CAP];
    char packet_id[HALA_EM_ID_CAP];
    hala_em_stage_t stage;
    int32_t case_count;
    int32_t template_count;
    char workspace_entry[HALA_EM_ID_CAP];
    char workspace_target[HALA_EM_ID_CAP];
    char workspace_primary_object[HALA_EM_ID_CAP];
    char workspace_asset_path[HALA_EM_ID_CAP];
    char scheduler_entry[HALA_EM_ID_CAP];
    char scheduler_target[HALA_EM_ID_CAP];
    char scheduler_primary_object[HALA_EM_ID_CAP];
    char scheduler_asset_path[HALA_EM_ID_CAP];
    char project_entry[HALA_EM_ID_CAP];
    char project_target[HALA_EM_ID_CAP];
    char project_primary_object[HALA_EM_ID_CAP];
    char project_asset_path[HALA_EM_ID_CAP];
    hala_em_standard_case_catalog_case_summary_t cases[HALA_EM_STANDARD_CASE_CATALOG_CASE_CAP];
} hala_em_standard_case_catalog_summary_t;

typedef struct {
    char sample_manifest_id[HALA_EM_ID_CAP];
    char packet_id[HALA_EM_ID_CAP];
    hala_em_stage_t stage;
    char case_id[HALA_EM_ID_CAP];
    char display_name[HALA_EM_NAME_CAP];
    hala_em_scenario_t scenario;
    hala_em_phase_t phase;
    hala_em_capability_state_t capability_state;
    int32_t public_sample;
    uint32_t workflow_mask;
    char workflow_names[HALA_EM_REPORT_CAP];
    char template_id[HALA_EM_ID_CAP];
    char template_asset[HALA_EM_ID_CAP];
    char acceptance_asset[HALA_EM_ID_CAP];
    char reference_profile[HALA_EM_ID_CAP];
    char documentation_asset[HALA_EM_ID_CAP];
    hala_em_sample_spec_t sample_spec;
    char runtime_alignment[HALA_EM_NOTE_CAP];
    char reclaim_points[HALA_EM_REPORT_CAP];
    char object_semantics[HALA_EM_REPORT_CAP];
    char diagnostic_tags[HALA_EM_REPORT_CAP];
    char stage_deliverables[HALA_EM_REPORT_CAP];
    char promotion_rules[HALA_EM_REPORT_CAP];
    char public_capabilities[HALA_EM_REPORT_CAP];
    char internal_validation[HALA_EM_REPORT_CAP];
    char promotion_ready[HALA_EM_REPORT_CAP];
    char field_object[HALA_EM_ID_CAP];
    char boundary_table[HALA_EM_ID_CAP];
    char potential_record[HALA_EM_ID_CAP];
    char report_object[HALA_EM_ID_CAP];
    char result_package_id[HALA_EM_ID_CAP];
    char result_package_pack[HALA_EM_ID_CAP];
    char solver_cache_package_id[HALA_EM_ID_CAP];
    char solver_cache_package_pack[HALA_EM_ID_CAP];
    char regression_package_id[HALA_EM_ID_CAP];
    char regression_package_pack[HALA_EM_ID_CAP];
    hala_em_acceptance_gate_t gate;
    hala_em_perf_metrics_t budget;
    hala_em_perf_metrics_t measured;
    hala_status_t acceptance_status;
    double acceptance_completeness;
    double acceptance_relative_linf;
    double acceptance_performance;
    int32_t acceptance_fully_passed;
    int32_t report_warning_count;
    char report_summary[HALA_EM_REPORT_CAP];
    char workspace_entry[HALA_EM_ID_CAP];
    char scheduler_entry[HALA_EM_ID_CAP];
    char project_entry[HALA_EM_ID_CAP];
    char workspace_route[HALA_EM_ID_CAP];
    char scheduler_route[HALA_EM_ID_CAP];
    char project_route[HALA_EM_ID_CAP];
    int32_t bridge_active;
    char bridge_name[HALA_EM_NAME_CAP];
    char bridge_scope[HALA_EM_ID_CAP];
    char bridge_replacement_plan[HALA_EM_NOTE_CAP];
    char bridge_exit_condition[HALA_EM_NOTE_CAP];
} hala_em_standard_case_manifest_summary_t;

typedef struct {
    char sample_manifest_id[HALA_EM_ID_CAP];
    char packet_id[HALA_EM_ID_CAP];
    hala_em_stage_t stage;
    char case_id[HALA_EM_ID_CAP];
    char display_name[HALA_EM_NAME_CAP];
    hala_em_scenario_t scenario;
    hala_em_phase_t phase;
    hala_em_capability_state_t capability_state;
    uint32_t workflow_mask;
    char workflow_names[HALA_EM_REPORT_CAP];
    char template_id[HALA_EM_ID_CAP];
    char template_asset[HALA_EM_ID_CAP];
    char acceptance_asset[HALA_EM_ID_CAP];
    char reference_profile[HALA_EM_ID_CAP];
    char documentation_asset[HALA_EM_ID_CAP];
    hala_em_sample_spec_t sample_spec;
    char runtime_alignment[HALA_EM_NOTE_CAP];
    char reclaim_points[HALA_EM_REPORT_CAP];
    char object_semantics[HALA_EM_REPORT_CAP];
    char diagnostic_tags[HALA_EM_REPORT_CAP];
    char stage_deliverables[HALA_EM_REPORT_CAP];
    char promotion_rules[HALA_EM_REPORT_CAP];
    char public_capabilities[HALA_EM_REPORT_CAP];
    char internal_validation[HALA_EM_REPORT_CAP];
    char promotion_ready[HALA_EM_REPORT_CAP];
    char field_object[HALA_EM_ID_CAP];
    char boundary_table[HALA_EM_ID_CAP];
    char potential_record[HALA_EM_ID_CAP];
    char report_object[HALA_EM_ID_CAP];
    char result_package_id[HALA_EM_ID_CAP];
    char result_package_pack[HALA_EM_ID_CAP];
    char solver_cache_package_id[HALA_EM_ID_CAP];
    char solver_cache_package_pack[HALA_EM_ID_CAP];
    char regression_package_id[HALA_EM_ID_CAP];
    char regression_package_pack[HALA_EM_ID_CAP];
    hala_em_acceptance_gate_t gate;
    hala_em_perf_metrics_t budget;
    hala_em_perf_metrics_t measured;
    hala_status_t acceptance_status;
    double acceptance_completeness;
    double acceptance_relative_linf;
    double acceptance_performance;
    int32_t acceptance_fully_passed;
    int32_t report_warning_count;
    char report_summary[HALA_EM_REPORT_CAP];
    char workspace_entry[HALA_EM_ID_CAP];
    char scheduler_entry[HALA_EM_ID_CAP];
    char project_entry[HALA_EM_ID_CAP];
    char workspace_route[HALA_EM_ID_CAP];
    char scheduler_route[HALA_EM_ID_CAP];
    char project_route[HALA_EM_ID_CAP];
    int32_t bridge_active;
    char bridge_name[HALA_EM_NAME_CAP];
    char bridge_scope[HALA_EM_ID_CAP];
    char bridge_replacement_plan[HALA_EM_NOTE_CAP];
    char bridge_exit_condition[HALA_EM_NOTE_CAP];
} hala_em_regression_case_manifest_summary_t;

typedef struct {
    hala_em_integration_entry_t integration;
    hala_em_acceptance_case_desc_t acceptance_case;
    hala_em_sample_spec_t sample_spec;
    hala_em_template_asset_t template_asset;
    hala_em_integration_route_t workspace_route;
    hala_em_integration_route_t scheduler_route;
    hala_em_integration_route_t project_route;
    hala_em_bridge_plan_t bridge_plan;
    int32_t runtime_present;
    hala_em_acceptance_gate_t gate;
    hala_em_perf_metrics_t budget;
    hala_em_perf_metrics_t measured;
    hala_status_t acceptance_status;
    double acceptance_completeness;
    double acceptance_relative_linf;
    double acceptance_performance;
    int32_t acceptance_fully_passed;
    int32_t report_warning_count;
    char report_summary[HALA_EM_REPORT_CAP];
} hala_em_regression_case_handoff_t;

typedef hala_em_regression_case_handoff_t hala_em_standard_case_handoff_t;

typedef struct {
    const hala_em_acceptance_case_desc_t* acceptance_case;
    const hala_em_template_asset_t* template_asset;
    const hala_em_integration_route_t* workspace_route;
    const hala_em_integration_route_t* scheduler_route;
    const hala_em_integration_route_t* project_route;
} hala_em_case_manifest_binding_t;

HALA_EXPORT void hala_em_version_default(hala_em_version_t* version);
HALA_EXPORT void hala_em_perf_metrics_zero(hala_em_perf_metrics_t* metrics);
HALA_EXPORT void hala_em_acceptance_gate_default(hala_em_acceptance_gate_t* gate);
HALA_EXPORT void hala_em_integration_entry_default(hala_em_integration_entry_t* entry);
HALA_EXPORT hala_status_t hala_em_integration_entry_validate(
    const hala_em_integration_entry_t* entry);
HALA_EXPORT void hala_em_bridge_plan_none(hala_em_bridge_plan_t* bridge_plan);
HALA_EXPORT hala_status_t hala_em_bridge_plan_validate(
    const hala_em_bridge_plan_t* bridge_plan);
HALA_EXPORT void hala_em_capability_contract_freeze_stage(hala_em_capability_contract_t* contract);
HALA_EXPORT hala_status_t hala_em_capability_contract_validate(
    const hala_em_capability_contract_t* contract);
HALA_EXPORT void hala_em_capability_contract_promote(
    hala_em_capability_contract_t* contract,
    const hala_em_acceptance_result_t* acceptance,
    hala_em_scenario_t scenario);

HALA_EXPORT const char* hala_em_object_kind_name(hala_em_object_kind_t kind);
HALA_EXPORT const char* hala_em_phase_name(hala_em_phase_t phase);
HALA_EXPORT const char* hala_em_boundary_kind_name(hala_em_boundary_kind_t kind);
HALA_EXPORT const char* hala_em_capability_state_name(
    hala_em_capability_state_t state);
HALA_EXPORT const char* hala_em_package_kind_name(hala_em_package_kind_t kind);
HALA_EXPORT const char* hala_em_scenario_name(hala_em_scenario_t scenario);
HALA_EXPORT const char* hala_em_stage_name(hala_em_stage_t stage);
HALA_EXPORT const char* hala_em_gate_dimension_name(
    hala_em_gate_dimension_t dimension);
HALA_EXPORT hala_status_t hala_em_workflow_mask_describe(
    uint32_t workflow_mask,
    char* buffer,
    size_t buffer_size);
HALA_EXPORT hala_status_t hala_em_capability_mask_describe(
    uint32_t capability_mask,
    char* buffer,
    size_t buffer_size);

HALA_EXPORT const hala_em_foundation_packet_t* hala_em_foundation_packet(void);
HALA_EXPORT hala_status_t hala_em_foundation_packet_validate(void);
HALA_EXPORT hala_status_t hala_em_foundation_packet_format(
    char* buffer,
    size_t buffer_size);
HALA_EXPORT hala_status_t hala_em_foundation_packet_parse(
    const char* buffer,
    hala_em_foundation_packet_summary_t* summary);
HALA_EXPORT hala_status_t hala_em_foundation_packet_read(
    hala_em_foundation_packet_summary_t* summary);
HALA_EXPORT hala_status_t hala_em_foundation_readiness_format(
    char* buffer,
    size_t buffer_size);
HALA_EXPORT hala_status_t hala_em_foundation_readiness_parse(
    const char* buffer,
    hala_em_foundation_readiness_summary_t* summary);
HALA_EXPORT hala_status_t hala_em_foundation_readiness_read(
    hala_em_foundation_readiness_summary_t* summary);
HALA_EXPORT hala_status_t hala_em_capability_freeze_matrix_format(
    char* buffer,
    size_t buffer_size);
HALA_EXPORT hala_status_t hala_em_capability_freeze_matrix_parse(
    const char* matrix,
    hala_em_capability_freeze_matrix_summary_t* summary);
HALA_EXPORT hala_status_t hala_em_capability_freeze_matrix_read(
    hala_em_capability_freeze_matrix_summary_t* summary);
HALA_EXPORT const hala_em_capability_freeze_matrix_entry_summary_t*
hala_em_capability_freeze_matrix_entry_find(
    const hala_em_capability_freeze_matrix_summary_t* summary,
    const char* capability_id);
HALA_EXPORT hala_status_t hala_em_capability_commitment_read(
    const char* capability_id,
    hala_em_capability_commitment_summary_t* summary);
HALA_EXPORT hala_status_t hala_em_formal_object_ledger_format(
    char* buffer,
    size_t buffer_size);
HALA_EXPORT hala_status_t hala_em_formal_object_ledger_parse(
    const char* ledger,
    hala_em_formal_object_ledger_summary_t* summary);
HALA_EXPORT hala_status_t hala_em_formal_object_ledger_read(
    hala_em_formal_object_ledger_summary_t* summary);
HALA_EXPORT hala_status_t hala_em_standard_case_catalog_format(
    char* buffer,
    size_t buffer_size);
HALA_EXPORT hala_status_t hala_em_standard_case_catalog_parse(
    const char* catalog,
    hala_em_standard_case_catalog_summary_t* summary);
HALA_EXPORT hala_status_t hala_em_standard_case_catalog_read(
    hala_em_standard_case_catalog_summary_t* summary);
HALA_EXPORT const hala_em_standard_case_catalog_case_summary_t*
hala_em_standard_case_catalog_case_find(
    const hala_em_standard_case_catalog_summary_t* summary,
    const char* case_id);
HALA_EXPORT hala_status_t hala_em_standard_case_catalog_case_binding_resolve(
    const hala_em_standard_case_catalog_case_summary_t* summary,
    hala_em_case_manifest_binding_t* binding);
HALA_EXPORT hala_status_t hala_em_standard_case_catalog_case_handoff_build(
    const hala_em_standard_case_catalog_case_summary_t* summary,
    hala_em_standard_case_handoff_t* handoff);
HALA_EXPORT hala_status_t hala_em_standard_case_catalog_case_handoff_parse(
    const char* catalog,
    const char* case_id,
    hala_em_standard_case_handoff_t* handoff);
HALA_EXPORT hala_status_t hala_em_standard_case_catalog_case_handoff_read(
    const char* case_id,
    hala_em_standard_case_handoff_t* handoff);
HALA_EXPORT hala_status_t hala_em_standard_case_manifest_format(
    const hala_em_standard_case_t* sample,
    char* buffer,
    size_t buffer_size);
HALA_EXPORT hala_status_t hala_em_standard_case_manifest_parse(
    const char* manifest,
    hala_em_standard_case_manifest_summary_t* summary);
HALA_EXPORT hala_status_t hala_em_standard_case_manifest_read(
    const hala_em_standard_case_t* sample,
    hala_em_standard_case_manifest_summary_t* summary);
HALA_EXPORT hala_status_t hala_em_standard_case_manifest_binding_resolve(
    const hala_em_standard_case_manifest_summary_t* summary,
    hala_em_case_manifest_binding_t* binding);
HALA_EXPORT hala_status_t hala_em_standard_case_manifest_handoff_build(
    const hala_em_standard_case_manifest_summary_t* summary,
    hala_em_standard_case_handoff_t* handoff);
HALA_EXPORT hala_status_t hala_em_standard_case_manifest_handoff_parse(
    const char* manifest,
    hala_em_standard_case_handoff_t* handoff);
HALA_EXPORT hala_status_t hala_em_standard_case_manifest_handoff_read(
    const hala_em_standard_case_t* sample,
    hala_em_standard_case_handoff_t* handoff);

HALA_EXPORT int32_t hala_em_public_capability_count(void);
HALA_EXPORT const char* hala_em_public_capability_get(int32_t index);

HALA_EXPORT int32_t hala_em_internal_validation_capability_count(void);
HALA_EXPORT const char* hala_em_internal_validation_capability_get(int32_t index);

HALA_EXPORT int32_t hala_em_runtime_alignment_count(void);
HALA_EXPORT const char* hala_em_runtime_alignment_get(int32_t index);

HALA_EXPORT int32_t hala_em_reference_profile_count(void);
HALA_EXPORT const char* hala_em_reference_profile_get(int32_t index);

HALA_EXPORT int32_t hala_em_documentation_asset_count(void);
HALA_EXPORT const char* hala_em_documentation_asset_get(int32_t index);

HALA_EXPORT int32_t hala_em_capability_descriptor_count(void);
HALA_EXPORT const hala_em_capability_descriptor_t* hala_em_capability_descriptor_get(
    int32_t index);
HALA_EXPORT const hala_em_capability_descriptor_t* hala_em_capability_descriptor_find(
    const char* capability_id);

HALA_EXPORT int32_t hala_em_formal_object_contract_count(void);
HALA_EXPORT const hala_em_formal_object_contract_t* hala_em_formal_object_contract_get(
    int32_t index);
HALA_EXPORT const hala_em_formal_object_contract_t* hala_em_formal_object_contract_find(
    const char* object_id);

HALA_EXPORT int32_t hala_em_object_semantics_contract_count(void);
HALA_EXPORT const hala_em_object_semantics_contract_t* hala_em_object_semantics_contract_get(
    int32_t index);
HALA_EXPORT const hala_em_object_semantics_contract_t* hala_em_object_semantics_contract_find(
    const char* object_id);
HALA_EXPORT const hala_em_object_semantics_contract_t*
hala_em_object_semantics_contract_find_by_semantic_id(const char* semantic_id);

HALA_EXPORT int32_t hala_em_workflow_contract_count(void);
HALA_EXPORT const hala_em_workflow_contract_t* hala_em_workflow_contract_get(
    int32_t index);
HALA_EXPORT const hala_em_workflow_contract_t* hala_em_workflow_contract_find(
    const char* workflow_id);

HALA_EXPORT int32_t hala_em_acceptance_gate_contract_count(void);
HALA_EXPORT const hala_em_acceptance_gate_contract_t* hala_em_acceptance_gate_contract_get(
    int32_t index);
HALA_EXPORT const hala_em_acceptance_gate_contract_t* hala_em_acceptance_gate_contract_find(
    const char* gate_id);

HALA_EXPORT int32_t hala_em_diagnostic_tag_count(void);
HALA_EXPORT const hala_em_diagnostic_tag_t* hala_em_diagnostic_tag_get(int32_t index);
HALA_EXPORT const hala_em_diagnostic_tag_t* hala_em_diagnostic_tag_find(const char* tag_id);
HALA_EXPORT int32_t hala_em_diagnostic_tag_count_for_status(hala_status_t status);
HALA_EXPORT const hala_em_diagnostic_tag_t* hala_em_diagnostic_tag_find_by_status(
    hala_status_t status);
HALA_EXPORT hala_status_t hala_em_diagnostic_tags_for_status(
    hala_status_t status,
    char* buffer,
    size_t buffer_size);

HALA_EXPORT int32_t hala_em_external_bridge_count(void);
HALA_EXPORT const hala_em_external_bridge_t* hala_em_external_bridge_get(int32_t index);
HALA_EXPORT const hala_em_external_bridge_t* hala_em_external_bridge_find(
    const char* bridge_id);

HALA_EXPORT int32_t hala_em_relationship_contract_count(void);
HALA_EXPORT const hala_em_relationship_contract_t* hala_em_relationship_contract_get(
    int32_t index);
HALA_EXPORT const hala_em_relationship_contract_t* hala_em_relationship_contract_find(
    const char* relation_id);

HALA_EXPORT int32_t hala_em_reclaim_point_count(void);
HALA_EXPORT const hala_em_reclaim_point_t* hala_em_reclaim_point_get(int32_t index);
HALA_EXPORT const hala_em_reclaim_point_t* hala_em_reclaim_point_find(
    const char* reclaim_id);

HALA_EXPORT int32_t hala_em_asset_pack_contract_count(void);
HALA_EXPORT const hala_em_asset_pack_contract_t* hala_em_asset_pack_contract_get(
    int32_t index);
HALA_EXPORT const hala_em_asset_pack_contract_t* hala_em_asset_pack_contract_find(
    const char* pack_id);
HALA_EXPORT const hala_em_asset_pack_contract_t* hala_em_asset_pack_contract_for_package_kind(
    hala_em_package_kind_t kind);

HALA_EXPORT int32_t hala_em_stage_deliverable_count(void);
HALA_EXPORT const hala_em_stage_deliverable_t* hala_em_stage_deliverable_get(int32_t index);
HALA_EXPORT const hala_em_stage_deliverable_t* hala_em_stage_deliverable_find(
    const char* deliverable_id);

HALA_EXPORT int32_t hala_em_template_asset_count(void);
HALA_EXPORT const hala_em_template_asset_t* hala_em_template_asset_get(int32_t index);
HALA_EXPORT const hala_em_template_asset_t* hala_em_template_asset_find(
    const char* template_id);
HALA_EXPORT const hala_em_template_asset_t* hala_em_template_asset_for_scenario(
    hala_em_scenario_t scenario);

HALA_EXPORT int32_t hala_em_acceptance_case_desc_count(void);
HALA_EXPORT const hala_em_acceptance_case_desc_t* hala_em_acceptance_case_desc_get(
    int32_t index);
HALA_EXPORT const hala_em_acceptance_case_desc_t* hala_em_acceptance_case_desc_find(
    const char* case_id);
HALA_EXPORT const hala_em_acceptance_case_desc_t* hala_em_acceptance_case_desc_for_scenario(
    hala_em_scenario_t scenario);

HALA_EXPORT int32_t hala_em_integration_route_count(void);
HALA_EXPORT const hala_em_integration_route_t* hala_em_integration_route_get(int32_t index);
HALA_EXPORT const hala_em_integration_route_t* hala_em_integration_route_find(
    const char* entry_id);

HALA_EXPORT int32_t hala_em_hardware_lane_count(void);
HALA_EXPORT const hala_em_hardware_lane_t* hala_em_hardware_lane_get(int32_t index);
HALA_EXPORT const hala_em_hardware_lane_t* hala_em_hardware_lane_find(const char* lane_id);

HALA_EXPORT int32_t hala_em_promotion_rule_count(void);
HALA_EXPORT const hala_em_promotion_rule_t* hala_em_promotion_rule_get(int32_t index);
HALA_EXPORT const hala_em_promotion_rule_t* hala_em_promotion_rule_find(const char* rule_id);

HALA_EXPORT const hala_em_foundation_readiness_t* hala_em_foundation_readiness(void);

HALA_EXPORT hala_em_field_object_t* hala_em_field_object_create(void);
HALA_EXPORT void hala_em_field_object_destroy(hala_em_field_object_t* object);
HALA_EXPORT hala_status_t hala_em_field_object_validate(const hala_em_field_object_t* object);
HALA_EXPORT hala_status_t hala_em_field_object_manifest_format(
    const hala_em_field_object_t* object,
    char* buffer,
    size_t buffer_size);
HALA_EXPORT hala_status_t hala_em_field_object_manifest_parse(
    const char* manifest,
    hala_em_field_object_manifest_summary_t* summary);
HALA_EXPORT hala_status_t hala_em_field_object_manifest_read(
    const hala_em_field_object_t* object,
    hala_em_field_object_manifest_summary_t* summary);
HALA_EXPORT hala_status_t hala_em_field_object_manifest_binding_resolve(
    const hala_em_field_object_manifest_summary_t* summary,
    hala_em_formal_object_manifest_binding_t* binding);

HALA_EXPORT hala_em_boundary_excitation_table_t* hala_em_boundary_excitation_table_create(void);
HALA_EXPORT void hala_em_boundary_excitation_table_destroy(
    hala_em_boundary_excitation_table_t* table);
HALA_EXPORT hala_status_t hala_em_boundary_excitation_table_validate(
    const hala_em_boundary_excitation_table_t* table);
HALA_EXPORT hala_status_t hala_em_boundary_excitation_table_manifest_format(
    const hala_em_boundary_excitation_table_t* table,
    char* buffer,
    size_t buffer_size);
HALA_EXPORT hala_status_t hala_em_boundary_excitation_table_manifest_parse(
    const char* manifest,
    hala_em_boundary_excitation_table_manifest_summary_t* summary);
HALA_EXPORT hala_status_t hala_em_boundary_excitation_table_manifest_read(
    const hala_em_boundary_excitation_table_t* table,
    hala_em_boundary_excitation_table_manifest_summary_t* summary);
HALA_EXPORT hala_status_t hala_em_boundary_excitation_table_manifest_binding_resolve(
    const hala_em_boundary_excitation_table_manifest_summary_t* summary,
    hala_em_formal_object_manifest_binding_t* binding);

HALA_EXPORT hala_em_potential_record_t* hala_em_potential_record_create(void);
HALA_EXPORT void hala_em_potential_record_destroy(hala_em_potential_record_t* record);
HALA_EXPORT hala_status_t hala_em_potential_record_validate(
    const hala_em_potential_record_t* record);
HALA_EXPORT hala_status_t hala_em_potential_record_manifest_format(
    const hala_em_potential_record_t* record,
    char* buffer,
    size_t buffer_size);
HALA_EXPORT hala_status_t hala_em_potential_record_manifest_parse(
    const char* manifest,
    hala_em_potential_record_manifest_summary_t* summary);
HALA_EXPORT hala_status_t hala_em_potential_record_manifest_read(
    const hala_em_potential_record_t* record,
    hala_em_potential_record_manifest_summary_t* summary);
HALA_EXPORT hala_status_t hala_em_potential_record_manifest_binding_resolve(
    const hala_em_potential_record_manifest_summary_t* summary,
    hala_em_formal_object_manifest_binding_t* binding);

HALA_EXPORT hala_em_interpretation_report_t* hala_em_interpretation_report_create(void);
HALA_EXPORT void hala_em_interpretation_report_destroy(
    hala_em_interpretation_report_t* report);
HALA_EXPORT hala_status_t hala_em_interpretation_report_validate(
    const hala_em_interpretation_report_t* report);

HALA_EXPORT hala_em_asset_package_t* hala_em_asset_package_create(void);
HALA_EXPORT void hala_em_asset_package_destroy(hala_em_asset_package_t* package);
HALA_EXPORT hala_status_t hala_em_asset_package_build(
    hala_em_asset_package_t* package,
    hala_em_package_kind_t kind,
    const char* package_id,
    const hala_em_capability_contract_t* contract,
    const hala_em_integration_entry_t* integration,
    const hala_em_field_object_t* field_object,
    const hala_em_boundary_excitation_table_t* boundary_table,
    const hala_em_potential_record_t* potential_record,
    const hala_em_interpretation_report_t* report);
HALA_EXPORT hala_status_t hala_em_asset_package_validate(
    const hala_em_asset_package_t* package);
HALA_EXPORT hala_status_t hala_em_asset_package_manifest_format(
    const hala_em_asset_package_t* package,
    char* buffer,
    size_t buffer_size);
HALA_EXPORT hala_status_t hala_em_asset_package_manifest_parse(
    const char* manifest,
    hala_em_asset_package_manifest_summary_t* summary);
HALA_EXPORT hala_status_t hala_em_asset_package_manifest_read(
    const hala_em_asset_package_t* package,
    hala_em_asset_package_manifest_summary_t* summary);
HALA_EXPORT hala_status_t hala_em_asset_package_manifest_binding_resolve(
    const hala_em_asset_package_manifest_summary_t* summary,
    hala_em_asset_package_manifest_binding_t* binding);
HALA_EXPORT hala_status_t hala_em_regression_package_case_manifest_format(
    const hala_em_asset_package_t* package,
    char* buffer,
    size_t buffer_size);
HALA_EXPORT hala_status_t hala_em_regression_case_manifest_parse(
    const char* manifest,
    hala_em_regression_case_manifest_summary_t* summary);
HALA_EXPORT hala_status_t hala_em_regression_package_case_manifest_parse(
    const hala_em_asset_package_t* package,
    hala_em_regression_case_manifest_summary_t* summary);
HALA_EXPORT hala_status_t hala_em_regression_package_case_manifest_read(
    const hala_em_asset_package_t* package,
    hala_em_regression_case_manifest_summary_t* summary);
HALA_EXPORT hala_status_t hala_em_regression_case_manifest_binding_resolve(
    const hala_em_regression_case_manifest_summary_t* summary,
    hala_em_case_manifest_binding_t* binding);
HALA_EXPORT hala_status_t hala_em_regression_case_manifest_handoff_build(
    const hala_em_regression_case_manifest_summary_t* summary,
    hala_em_regression_case_handoff_t* handoff);
HALA_EXPORT hala_status_t hala_em_regression_case_manifest_handoff_parse(
    const char* manifest,
    hala_em_regression_case_handoff_t* handoff);
HALA_EXPORT hala_status_t hala_em_regression_package_case_handoff_parse(
    const hala_em_asset_package_t* package,
    hala_em_regression_case_handoff_t* handoff);
HALA_EXPORT hala_status_t hala_em_regression_package_case_handoff_read(
    const hala_em_asset_package_t* package,
    hala_em_regression_case_handoff_t* handoff);

HALA_EXPORT hala_status_t hala_em_interpretation_report_build(
    hala_em_interpretation_report_t* report,
    const hala_em_field_object_t* field_object,
    const hala_em_boundary_excitation_table_t* boundary_table,
    const hala_em_potential_record_t* potential_record,
    const hala_em_capability_contract_t* contract,
    const hala_em_integration_entry_t* integration,
    const hala_em_acceptance_result_t* acceptance,
    const hala_em_perf_metrics_t* perf,
    const char* summary_tag);
HALA_EXPORT hala_status_t hala_em_interpretation_report_format(
    const hala_em_interpretation_report_t* report,
    char* buffer,
    size_t buffer_size);
HALA_EXPORT hala_status_t hala_em_interpretation_report_manifest_format(
    const hala_em_interpretation_report_t* report,
    char* buffer,
    size_t buffer_size);
HALA_EXPORT hala_status_t hala_em_interpretation_report_manifest_parse(
    const char* manifest,
    hala_em_interpretation_report_manifest_summary_t* summary);
HALA_EXPORT hala_status_t hala_em_interpretation_report_manifest_read(
    const hala_em_interpretation_report_t* report,
    hala_em_interpretation_report_manifest_summary_t* summary);
HALA_EXPORT hala_status_t hala_em_interpretation_report_manifest_binding_resolve(
    const hala_em_interpretation_report_manifest_summary_t* summary,
    hala_em_formal_object_manifest_binding_t* binding);

HALA_EXPORT hala_status_t hala_em_acceptance_evaluate(
    const hala_em_standard_case_t* reference_case,
    const hala_em_field_object_t* field_object,
    const hala_em_boundary_excitation_table_t* boundary_table,
    const hala_em_potential_record_t* potential_record,
    const hala_em_interpretation_report_t* report,
    const hala_em_perf_metrics_t* perf,
    hala_em_acceptance_result_t* acceptance);

HALA_EXPORT hala_em_standard_case_t* hala_em_standard_case_create(void);
HALA_EXPORT void hala_em_standard_case_destroy(hala_em_standard_case_t* sample);
HALA_EXPORT hala_status_t hala_em_standard_case_validate(
    const hala_em_standard_case_t* sample);
HALA_EXPORT hala_status_t hala_em_standard_case_build_for_scenario(
    hala_em_standard_case_t* sample,
    hala_em_scenario_t scenario);
HALA_EXPORT hala_status_t hala_em_standard_case_build_from_catalog(
    hala_em_standard_case_t* sample,
    const char* case_id);
HALA_EXPORT hala_status_t hala_em_standard_case_build_from_manifest(
    hala_em_standard_case_t* sample,
    const char* manifest);
HALA_EXPORT hala_status_t hala_em_standard_case_build_from_regression_manifest(
    hala_em_standard_case_t* sample,
    const char* manifest);
HALA_EXPORT hala_status_t hala_em_standard_case_build_from_regression_package(
    hala_em_standard_case_t* sample,
    const hala_em_asset_package_t* package);
HALA_EXPORT hala_status_t hala_em_standard_case_build_from_handoff(
    hala_em_standard_case_t* sample,
    const hala_em_standard_case_handoff_t* handoff);
HALA_EXPORT hala_status_t hala_em_standard_case_parallel_plate(
    hala_em_standard_case_t* sample,
    int32_t nx,
    int32_t ny,
    double plate_gap_m,
    double plate_height_m,
    double voltage_v);
HALA_EXPORT hala_status_t hala_em_standard_case_wire_bias(
    hala_em_standard_case_t* sample,
    int32_t nr,
    int32_t ntheta,
    double inner_radius_m,
    double outer_radius_m,
    double current_a);
HALA_EXPORT int32_t hala_em_freeze_run_self_test(void);

#ifdef __cplusplus
}
#endif
