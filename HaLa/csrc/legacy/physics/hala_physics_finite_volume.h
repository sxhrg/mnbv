#pragma once

#include "../../include/hala_array.h"
#include "../../include/hala_memory.h"
#include "../../include/hala_platform.h"
#include "../../include/hala_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION 1u
#define HALA_PHYSICS_FV_OBJECT_VERSION_TAG "hala.physics.control_volume_fv.foundation.v1"
#define HALA_PHYSICS_FV_FOUNDATION_PACKET_ID "P1-PHYSICS-FV-FOUNDATION-001"
#define HALA_PHYSICS_FV_LABEL_MAX 64u
#define HALA_PHYSICS_FV_DIAG_MAX 8u
#define HALA_PHYSICS_FV_PREVIEW_MAX 6u
#define HALA_PHYSICS_FV_PATH_MAX 512u
#define HALA_PHYSICS_FV_DRIFT_FIELD_MAX 4u

typedef enum {
    HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN = 0,
    HALA_PHYSICS_FV_STAGE_FIRST_USABLE = 1,
    HALA_PHYSICS_FV_STAGE_CROSS_MODULE = 2,
    HALA_PHYSICS_FV_STAGE_PERFORMANCE_CLOSURE = 3
} hala_physics_fv_stage_t;

typedef enum {
    HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE = 0,
    HALA_PHYSICS_FV_COMMITMENT_INTERNAL_VALIDATION = 1
} hala_physics_fv_commitment_t;

typedef enum {
    HALA_PHYSICS_FV_GATE_FUNCTIONAL_COMPLETENESS = 0,
    HALA_PHYSICS_FV_GATE_NUMERICAL_STABILITY = 1,
    HALA_PHYSICS_FV_GATE_PERFORMANCE_CEILING = 2
} hala_physics_fv_gate_dimension_t;

typedef enum {
    HALA_PHYSICS_FV_BOUNDARY_DIRICHLET = 0,
    HALA_PHYSICS_FV_BOUNDARY_NEUMANN = 1,
    HALA_PHYSICS_FV_BOUNDARY_SYMMETRY = 2,
    HALA_PHYSICS_FV_BOUNDARY_OUTFLOW = 3
} hala_physics_fv_boundary_kind_t;

typedef struct {
    hala_physics_fv_boundary_kind_t kind;
    double value;
} hala_physics_fv_boundary_spec_t;

typedef struct {
    uint32_t schema_version;
    const char* version_tag;
    char control_volume_id[HALA_PHYSICS_FV_LABEL_MAX];
    char mesh_asset_id[HALA_PHYSICS_FV_LABEL_MAX];
    char material_asset_id[HALA_PHYSICS_FV_LABEL_MAX];
    size_t cell_count;
    size_t face_count;
    double* cell_centers;
    double* cell_widths;
    double* cell_volumes;
    double* face_areas;
    hala_physics_fv_boundary_spec_t left_boundary;
    hala_physics_fv_boundary_spec_t right_boundary;
    const hala_array_t* geometry_tensor;
    const hala_array_t* field_tensor;
    char diagnostics[HALA_PHYSICS_FV_DIAG_MAX][HALA_PHYSICS_FV_LABEL_MAX];
    size_t diagnostic_count;
    char asset_path[HALA_PHYSICS_FV_PATH_MAX];
} hala_physics_fv_control_volume_t;

typedef struct {
    uint32_t schema_version;
    const char* version_tag;
    char control_volume_id[HALA_PHYSICS_FV_LABEL_MAX];
    char reconstruction_scheme[HALA_PHYSICS_FV_LABEL_MAX];
    size_t face_count;
    double* face_velocity;
    double* face_diffusivity;
    double* convective_flux;
    double* diffusive_flux;
    double* total_flux;
    char diagnostics[HALA_PHYSICS_FV_DIAG_MAX][HALA_PHYSICS_FV_LABEL_MAX];
    size_t diagnostic_count;
    char asset_path[HALA_PHYSICS_FV_PATH_MAX];
} hala_physics_fv_flux_table_t;

typedef struct {
    uint32_t schema_version;
    const char* version_tag;
    char control_volume_id[HALA_PHYSICS_FV_LABEL_MAX];
    char equation_name[HALA_PHYSICS_FV_LABEL_MAX];
    size_t cell_count;
    double time_step;
    double cfl;
    double balance_error;
    double residual_l1;
    char convection_scheme[HALA_PHYSICS_FV_LABEL_MAX];
    char diffusion_scheme[HALA_PHYSICS_FV_LABEL_MAX];
    char time_integration[HALA_PHYSICS_FV_LABEL_MAX];
    char pressure_velocity_coupling[HALA_PHYSICS_FV_LABEL_MAX];
    char turbulence_model[HALA_PHYSICS_FV_LABEL_MAX];
    double* source_term;
    double* old_field;
    double* updated_field;
    char diagnostics[HALA_PHYSICS_FV_DIAG_MAX][HALA_PHYSICS_FV_LABEL_MAX];
    size_t diagnostic_count;
    char asset_path[HALA_PHYSICS_FV_PATH_MAX];
} hala_physics_fv_discretization_record_t;

typedef struct {
    uint32_t schema_version;
    const char* version_tag;
    char control_volume_id[HALA_PHYSICS_FV_LABEL_MAX];
    char workflow_lane[HALA_PHYSICS_FV_LABEL_MAX];
    double min_field;
    double max_field;
    double balance_error;
    double overshoot;
    double undershoot;
    double throughput_ratio;
    bool functional_completeness;
    bool numerical_stability;
    bool performance_ceiling;
    char diagnostics[HALA_PHYSICS_FV_DIAG_MAX][HALA_PHYSICS_FV_LABEL_MAX];
    size_t diagnostic_count;
    char asset_path[HALA_PHYSICS_FV_PATH_MAX];
} hala_physics_fv_interpretation_report_t;

typedef struct {
    const char* object_id;
    const char* display_name;
    const char* asset_path;
    hala_physics_fv_commitment_t commitment;
    const char* const* required_by_workflows;
    size_t required_by_workflow_count;
    const char* const* integration_targets;
    size_t integration_target_count;
} hala_physics_fv_formal_object_t;

typedef struct {
    const char* object_id;
    const char* semantic_role;
    const char* version_semantics;
    const char* const* workflow_bindings;
    size_t workflow_binding_count;
    const char* const* package_bindings;
    size_t package_binding_count;
    const char* const* shared_foundation_dependencies;
    size_t shared_foundation_dependency_count;
    const char* const* parameter_fields;
    size_t parameter_field_count;
    const char* const* interpretation_focus;
    size_t interpretation_focus_count;
} hala_physics_fv_object_semantic_contract_t;

typedef struct {
    const char* workflow_id;
    const char* display_name;
    const char* const* required_objects;
    size_t required_object_count;
    const char* const* outputs;
    size_t output_count;
    hala_physics_fv_commitment_t commitment;
} hala_physics_fv_workflow_contract_t;

typedef struct {
    const char* gate_id;
    hala_physics_fv_gate_dimension_t dimension;
    const char* metric_id;
    const char* comparator;
    double threshold;
    const char* unit;
    const char* const* evidence_assets;
    size_t evidence_asset_count;
} hala_physics_fv_acceptance_gate_t;

typedef struct {
    const char* template_id;
    const char* scenario;
    const char* workflow_id;
    const char* asset_path;
    hala_physics_fv_commitment_t commitment;
    const char* reference_profile;
} hala_physics_fv_template_asset_t;

typedef struct {
    const char* deliverable_id;
    const char* category;
    const char* asset_path;
    hala_physics_fv_stage_t stage;
    hala_physics_fv_commitment_t commitment;
    const char* const* audience;
    size_t audience_count;
} hala_physics_fv_stage_deliverable_t;

typedef struct {
    const char* bridge_id;
    const char* upstream;
    const char* scope;
    hala_physics_fv_commitment_t commitment;
    const char* replacement_plan;
    const char* exit_condition;
} hala_physics_fv_external_bridge_t;

typedef struct {
    const char* capability_id;
    const char* display_name;
    hala_physics_fv_commitment_t commitment;
    hala_physics_fv_stage_t availability_stage;
    const char* mainline_target;
    const char* const* owner_workflows;
    size_t owner_workflow_count;
    const char* const* evidence_assets;
    size_t evidence_asset_count;
} hala_physics_fv_capability_contract_t;

typedef struct {
    const char* relation_id;
    const char* counterpart;
    const char* relation_kind;
    const char* scope;
    hala_physics_fv_commitment_t commitment;
    const char* const* evidence_assets;
    size_t evidence_asset_count;
} hala_physics_fv_relationship_contract_t;

typedef struct {
    const char* recovery_id;
    const char* source_scope;
    const char* writeback_target;
    const char* shared_owner;
    const char* freeze_requirement;
    const char* const* trigger_workflows;
    size_t trigger_workflow_count;
    const char* const* evidence_assets;
    size_t evidence_asset_count;
} hala_physics_fv_shared_recovery_point_t;

typedef struct {
    const char* rule_id;
    hala_physics_fv_stage_t from_stage;
    hala_physics_fv_stage_t to_stage;
    const char* const* required_gate_ids;
    size_t required_gate_count;
    const char* const* required_deliverable_ids;
    size_t required_deliverable_count;
    const char* const* required_bridge_ids;
    size_t required_bridge_count;
    const char* const* promoted_capabilities;
    size_t promoted_capability_count;
    const char* note;
} hala_physics_fv_promotion_rule_t;

typedef struct {
    const char* route_id;
    const char* target;
    const char* const* required_objects;
    size_t required_object_count;
    const char* const* workflow_ids;
    size_t workflow_id_count;
    const char* const* package_kinds;
    size_t package_kind_count;
    const char* workspace_entry;
    const char* scheduler_entry;
    const char* project_entry;
    bool public_route;
} hala_physics_fv_workspace_route_contract_t;

typedef struct {
    const char* case_id;
    const char* stage;
    const char* scenario;
    const char* model;
    const double* cell_centers;
    const double* cell_widths;
    const double* initial_field;
    const double* face_velocity;
    const double* face_diffusivity;
    const double* source_term;
    size_t cell_count;
    size_t face_count;
    hala_physics_fv_boundary_spec_t left_boundary;
    hala_physics_fv_boundary_spec_t right_boundary;
    double dt;
    double expected_minimum;
    double expected_maximum;
    double expected_max_balance_error;
    double expected_max_overshoot;
    const char* const* workflow_lanes;
    size_t workflow_lane_count;
    bool public_case;
} hala_physics_fv_acceptance_case_t;

typedef struct {
    const char* device;
    const char* kernel_name;
    const char* metric_id;
    const char* unit;
    double value;
    const char* workflow_id;
} hala_physics_fv_performance_metric_t;

typedef struct {
    const char* lane;
    const char* baseline_metric_id;
    double baseline_value;
    double candidate_value;
    const char* promotion_condition;
    bool user_visible_gain_required;
    const char* user_workflow;
} hala_physics_fv_hardware_promotion_candidate_t;

typedef struct {
    const char* packet_id;
    const char* asset_path;
    hala_physics_fv_stage_t stage;
    const char* reference_profile;
    const hala_physics_fv_performance_metric_t* baseline_metrics;
    size_t baseline_metric_count;
    const char* const* runtime_alignment;
    size_t runtime_alignment_count;
} hala_physics_fv_face_update_baseline_t;

typedef struct {
    const char* packet_id;
    const char* asset_path;
    hala_physics_fv_stage_t stage;
    const char* exit_rule;
    const hala_physics_fv_hardware_promotion_candidate_t* promotion_candidates;
    size_t promotion_candidate_count;
    const char* const* runtime_alignment;
    size_t runtime_alignment_count;
} hala_physics_fv_hardware_promotion_evaluation_t;

typedef struct {
    const char* bridge_id;
    const char* policy;
} hala_physics_fv_bridge_policy_t;

typedef struct {
    const char* runtime_error_model;
    const char* allocator_and_object_pool;
    const char* array_tensor_sparse_container;
    const char* numeric_special_core;
} hala_physics_fv_shared_foundation_alignment_t;

typedef struct {
    const char* const* required_public_entrypoints;
    size_t required_public_entrypoint_count;
    const char* const* required_frozen_objects;
    size_t required_frozen_object_count;
    const char* const* required_workflows;
    size_t required_workflow_count;
    const char* const* required_stage_deliverable_categories;
    size_t required_stage_deliverable_category_count;
    const char* const* required_workspace_route_targets;
    size_t required_workspace_route_target_count;
} hala_physics_fv_functionality_completeness_thresholds_t;

typedef struct {
    double global_relative_tolerance;
    double global_absolute_tolerance;
    double scalar_transport_1d_max_balance_error;
    double scalar_transport_1d_max_overshoot;
} hala_physics_fv_numerical_stability_thresholds_t;

typedef struct {
    bool result_package_required;
    bool field_cache_package_required;
    const char* const* hardware_evaluation_lanes;
    size_t hardware_evaluation_lane_count;
} hala_physics_fv_performance_ceiling_thresholds_t;

typedef struct {
    const char* const* required_object_semantic_ids;
    size_t required_object_semantic_id_count;
    const char* const* required_shared_recovery_point_ids;
    size_t required_shared_recovery_point_id_count;
} hala_physics_fv_foundation_freeze_alignment_thresholds_t;

typedef struct {
    hala_physics_fv_functionality_completeness_thresholds_t functionality_completeness;
    hala_physics_fv_numerical_stability_thresholds_t numerical_stability;
    hala_physics_fv_performance_ceiling_thresholds_t performance_ceiling;
    hala_physics_fv_foundation_freeze_alignment_thresholds_t foundation_freeze_alignment;
} hala_physics_fv_acceptance_thresholds_t;

typedef struct {
    hala_physics_fv_stage_t current_stage;
    hala_physics_fv_stage_t promotion_target;
    double public_entrypoint_coverage_ratio;
    double frozen_object_coverage_ratio;
    double object_semantic_coverage_ratio;
    double workflow_coverage_ratio;
    double deliverable_category_coverage_ratio;
    double workspace_route_coverage_ratio;
    double bridge_exit_coverage_ratio;
    double shared_recovery_coverage_ratio;
    double worst_balance_error;
    double worst_overshoot;
    double worst_undershoot;
    double min_throughput_ratio;
    bool gate_functional_object_coverage;
    bool gate_workflow_coverage;
    bool gate_transport_balance_and_boundedness;
    bool gate_frozen_baseline_face_updates;
    bool gate_object_semantics_frozen;
    bool gate_stage_deliverable_coverage;
    bool gate_workspace_route_coverage;
    bool gate_external_bridge_exit_plans;
    bool gate_shared_recovery_points_frozen;
    bool promotion_ready;
    const char* const* blocking_items;
    size_t blocking_item_count;
} hala_physics_fv_foundation_readiness_t;

typedef struct {
    uint32_t schema_version;
    const char* version_tag;
    char pack_id[HALA_PHYSICS_FV_LABEL_MAX];
    char sample_id[HALA_PHYSICS_FV_LABEL_MAX];
    char primary_result_name[HALA_PHYSICS_FV_LABEL_MAX];
    size_t result_cell_count;
    double result_preview[HALA_PHYSICS_FV_PREVIEW_MAX];
    size_t result_preview_count;
    hala_physics_fv_control_volume_t control_volume_object;
    hala_physics_fv_interpretation_report_t interpretation_report;
    const char* const* workflow_lanes;
    size_t workflow_lane_count;
    const char* const* workspace_targets;
    size_t workspace_target_count;
    char diagnostics[HALA_PHYSICS_FV_DIAG_MAX][HALA_PHYSICS_FV_LABEL_MAX];
    size_t diagnostic_count;
} hala_physics_fv_result_object_pack_t;

typedef struct {
    uint32_t schema_version;
    const char* version_tag;
    char pack_id[HALA_PHYSICS_FV_LABEL_MAX];
    char sample_id[HALA_PHYSICS_FV_LABEL_MAX];
    char equation_name[HALA_PHYSICS_FV_LABEL_MAX];
    char hardware_lane[HALA_PHYSICS_FV_LABEL_MAX];
    size_t face_update_count;
    size_t baseline_face_updates;
    double throughput_ratio;
    hala_physics_fv_flux_table_t flux_table;
    hala_physics_fv_discretization_record_t discretization_record;
    char diagnostics[HALA_PHYSICS_FV_DIAG_MAX][HALA_PHYSICS_FV_LABEL_MAX];
    size_t diagnostic_count;
} hala_physics_fv_field_cache_pack_t;

typedef struct {
    uint32_t schema_version;
    const char* version_tag;
    char pack_id[HALA_PHYSICS_FV_LABEL_MAX];
    char sample_id[HALA_PHYSICS_FV_LABEL_MAX];
    char scenario[HALA_PHYSICS_FV_LABEL_MAX];
    char workflow_id[HALA_PHYSICS_FV_LABEL_MAX];
    char reference_profile[HALA_PHYSICS_FV_LABEL_MAX];
    bool public_case;
    hala_physics_fv_result_object_pack_t result_object_pack;
    hala_physics_fv_field_cache_pack_t field_cache_pack;
    char diagnostics[HALA_PHYSICS_FV_DIAG_MAX][HALA_PHYSICS_FV_LABEL_MAX];
    size_t diagnostic_count;
} hala_physics_fv_regression_sample_pack_t;

typedef struct {
    const char* packet_id;
    const char* version_tag;
    hala_physics_fv_stage_t stage;
    const char* const* frozen_objects;
    size_t frozen_object_count;
    const char* const* public_capabilities;
    size_t public_capability_count;
    const char* const* internal_validation_capabilities;
    size_t internal_validation_capability_count;
    const hala_physics_fv_capability_contract_t* capability_contracts;
    size_t capability_contract_count;
    const hala_physics_fv_formal_object_t* formal_objects;
    size_t formal_object_count;
    const hala_physics_fv_object_semantic_contract_t* object_semantics;
    size_t object_semantic_count;
    const hala_physics_fv_workflow_contract_t* workflows;
    size_t workflow_count;
    const hala_physics_fv_acceptance_gate_t* acceptance_gates;
    size_t acceptance_gate_count;
    const hala_physics_fv_template_asset_t* template_assets;
    size_t template_asset_count;
    const hala_physics_fv_stage_deliverable_t* stage_deliverables;
    size_t stage_deliverable_count;
    const hala_physics_fv_external_bridge_t* external_bridges;
    size_t external_bridge_count;
    const hala_physics_fv_relationship_contract_t* relationship_contracts;
    size_t relationship_contract_count;
    const hala_physics_fv_shared_recovery_point_t* shared_recovery_points;
    size_t shared_recovery_point_count;
    const hala_physics_fv_promotion_rule_t* promotion_rules;
    size_t promotion_rule_count;
    const char* const* runtime_alignment;
    size_t runtime_alignment_count;
    const char* const* integration_targets;
    size_t integration_target_count;
    const char* workspace_entry_id;
    const hala_physics_fv_workspace_route_contract_t* route_contracts;
    size_t route_contract_count;
    const char* const* reference_profiles;
    size_t reference_profile_count;
    const hala_physics_fv_shared_foundation_alignment_t* shared_foundation_alignment;
    const hala_physics_fv_acceptance_thresholds_t* acceptance_thresholds;
    const hala_physics_fv_acceptance_case_t* acceptance_cases;
    size_t acceptance_case_count;
    const char* const* asset_paths;
    size_t asset_path_count;
    const char* const* hardware_evaluation_lanes;
    size_t hardware_evaluation_lane_count;
    const hala_physics_fv_bridge_policy_t* external_bridge_policy;
    size_t external_bridge_policy_count;
    const hala_physics_fv_foundation_readiness_t* readiness;
} hala_physics_fv_foundation_packet_t;

typedef struct {
    const char* key;
    const char* value;
} hala_physics_fv_commitment_context_entry_t;

typedef struct {
    const char* code;
    const char* severity;
    const char* message;
    const hala_physics_fv_commitment_context_entry_t* context_entries;
    size_t context_entry_count;
} hala_physics_fv_commitment_diagnostic_t;

typedef struct {
    const char* capability_id;
    hala_physics_fv_commitment_t current_commitment;
    hala_physics_fv_stage_t availability_stage;
    const char* mainline_target;
    const char* const* promotion_rule_ids;
    size_t promotion_rule_count;
    const char* const* evidence_assets;
    size_t evidence_asset_count;
} hala_physics_fv_capability_promotion_path_t;

typedef struct {
    hala_physics_fv_stage_t stage;
    const hala_physics_fv_workflow_contract_t* const* public_workflows;
    size_t public_workflow_count;
    const hala_physics_fv_workflow_contract_t* const* internal_validation_workflows;
    size_t internal_validation_workflow_count;
    const hala_physics_fv_template_asset_t* const* public_template_assets;
    size_t public_template_asset_count;
    const hala_physics_fv_template_asset_t* const* internal_validation_template_assets;
    size_t internal_validation_template_asset_count;
    const hala_physics_fv_capability_contract_t* const* public_capability_contracts;
    size_t public_capability_contract_count;
    const hala_physics_fv_capability_contract_t* const* internal_validation_capability_contracts;
    size_t internal_validation_capability_contract_count;
    const hala_physics_fv_stage_deliverable_t* const* public_stage_deliverables;
    size_t public_stage_deliverable_count;
    const hala_physics_fv_stage_deliverable_t* const* internal_validation_stage_deliverables;
    size_t internal_validation_stage_deliverable_count;
    const hala_physics_fv_relationship_contract_t* const* public_relationship_contracts;
    size_t public_relationship_contract_count;
    const hala_physics_fv_relationship_contract_t* const* internal_validation_relationship_contracts;
    size_t internal_validation_relationship_contract_count;
    const hala_physics_fv_external_bridge_t* const* public_external_bridges;
    size_t public_external_bridge_count;
    const hala_physics_fv_external_bridge_t* const* internal_validation_external_bridges;
    size_t internal_validation_external_bridge_count;
    const hala_physics_fv_capability_promotion_path_t* promotion_paths;
    size_t promotion_path_count;
    const hala_physics_fv_commitment_diagnostic_t* diagnostics;
    size_t diagnostic_count;
} hala_physics_fv_foundation_commitment_ledger_t;

typedef struct {
    uint32_t schema_version;
    const char* version_tag;
    char entry_id[HALA_PHYSICS_FV_LABEL_MAX];
    const hala_physics_fv_foundation_packet_t* foundation_packet;
    const hala_physics_fv_workspace_route_contract_t* route_contracts;
    size_t route_contract_count;
    hala_physics_fv_regression_sample_pack_t* regression_samples;
    size_t regression_sample_count;
    const char* const* integration_targets;
    size_t integration_target_count;
    char diagnostics[HALA_PHYSICS_FV_DIAG_MAX][HALA_PHYSICS_FV_LABEL_MAX];
    size_t diagnostic_count;
} hala_physics_fv_workspace_entry_t;

typedef struct {
    const char* asset_id;
    const char* asset_path;
    const char* payload_json;
    size_t payload_size;
} hala_physics_fv_asset_record_t;

typedef struct {
    char asset_id[HALA_PHYSICS_FV_LABEL_MAX];
    char asset_path[HALA_PHYSICS_FV_PATH_MAX];
    char resolved_path[HALA_PHYSICS_FV_PATH_MAX];
    bool exists;
    bool in_sync;
    char drift_fields[HALA_PHYSICS_FV_DRIFT_FIELD_MAX][HALA_PHYSICS_FV_LABEL_MAX];
    size_t drift_field_count;
} hala_physics_fv_foundation_asset_status_t;

typedef struct {
    const char* topic_id;
    size_t topic_order;
    const char* display_name;
    hala_physics_fv_stage_t stage;
    const char* asset_path;
    const hala_physics_fv_workflow_contract_t* workflow;
    const char* const* template_ids;
    size_t template_id_count;
    const char* const* sample_ids;
    size_t sample_id_count;
    const char* const* acceptance_case_ids;
    size_t acceptance_case_id_count;
    const hala_physics_fv_template_asset_t* const* template_assets;
    size_t template_asset_count;
    const hala_physics_fv_acceptance_case_t* const* acceptance_cases;
    size_t acceptance_case_count;
    const hala_physics_fv_stage_deliverable_t* const* stage_deliverables;
    size_t stage_deliverable_count;
    const hala_physics_fv_capability_contract_t* const* capability_contracts;
    size_t capability_contract_count;
    const hala_physics_fv_relationship_contract_t* const* relationship_contracts;
    size_t relationship_contract_count;
    const hala_physics_fv_shared_recovery_point_t* const* shared_recovery_points;
    size_t shared_recovery_point_count;
    const hala_physics_fv_workspace_route_contract_t* const* route_contracts;
    size_t route_contract_count;
    const char* const* package_integration_targets;
    size_t package_integration_target_count;
    const char* const* whole_machine_targets;
    size_t whole_machine_target_count;
    const char* const* integration_targets;
    size_t integration_target_count;
} hala_physics_fv_topic_shell_t;

typedef struct {
    uint32_t schema_version;
    const char* version_tag;
    const hala_physics_fv_foundation_packet_t* foundation_packet;
    hala_physics_fv_workspace_entry_t workspace_entry;
    const hala_physics_fv_face_update_baseline_t* face_update_baseline;
    const hala_physics_fv_hardware_promotion_evaluation_t* hardware_promotion_evaluation;
    const hala_physics_fv_topic_shell_t* topic_shells;
    size_t topic_shell_count;
    hala_physics_fv_result_object_pack_t* result_object_packs;
    size_t result_object_pack_count;
    hala_physics_fv_field_cache_pack_t* field_cache_packs;
    size_t field_cache_pack_count;
    const hala_physics_fv_regression_sample_pack_t* regression_sample_packs;
    size_t regression_sample_pack_count;
    const char* const* public_sample_ids;
    size_t public_sample_id_count;
    const hala_physics_fv_asset_record_t* assets;
    size_t asset_count;
    const char* const* integration_targets;
    size_t integration_target_count;
    const char* const* asset_paths;
    size_t asset_path_count;
    char diagnostics[HALA_PHYSICS_FV_DIAG_MAX][HALA_PHYSICS_FV_LABEL_MAX];
    size_t diagnostic_count;
} hala_physics_fv_foundation_manifest_t;

typedef struct {
    const char* gate_id;
    hala_physics_fv_stage_t stage;
    const char* foundation_packet_id;
    bool passes;
    bool promotion_ready;
    bool asset_sync_passes;
    bool object_instance_load_passes;
    bool workspace_route_passes;
    bool acceptance_sample_passes;
    size_t sample_count;
    size_t public_sample_count;
    size_t formal_object_kind_count;
    size_t object_instance_count;
    size_t loadable_object_instance_count;
    size_t asset_count;
    size_t asset_in_sync_count;
    size_t asset_missing_count;
    size_t asset_drift_count;
    size_t route_contract_count;
    size_t whole_machine_target_count;
    size_t package_target_count;
    size_t topic_shell_count;
    const hala_physics_fv_foundation_readiness_t* readiness;
    char diagnostics[HALA_PHYSICS_FV_DIAG_MAX][HALA_PHYSICS_FV_LABEL_MAX];
    size_t diagnostic_count;
} hala_physics_fv_foundation_freeze_contract_report_t;

HALA_EXPORT hala_status_t hala_physics_fv_control_volume_init(
    hala_physics_fv_control_volume_t* out_control_volume,
    const char* control_volume_id,
    const char* mesh_asset_id,
    const char* material_asset_id,
    const double* cell_centers,
    const double* cell_widths,
    size_t cell_count,
    hala_physics_fv_boundary_spec_t left_boundary,
    hala_physics_fv_boundary_spec_t right_boundary);

HALA_EXPORT void hala_physics_fv_control_volume_reset(
    hala_physics_fv_control_volume_t* control_volume);

HALA_EXPORT hala_status_t hala_physics_fv_control_volume_sync_tensors(
    hala_physics_fv_control_volume_t* control_volume,
    const double* field,
    size_t field_count);

HALA_EXPORT hala_status_t hala_physics_fv_flux_table_build(
    hala_physics_fv_flux_table_t* out_flux_table,
    const hala_physics_fv_control_volume_t* control_volume,
    const double* field,
    const double* face_velocity,
    const double* face_diffusivity);

HALA_EXPORT void hala_physics_fv_flux_table_reset(
    hala_physics_fv_flux_table_t* flux_table);

HALA_EXPORT hala_status_t hala_physics_fv_discretization_record_build(
    hala_physics_fv_discretization_record_t* out_record,
    const hala_physics_fv_control_volume_t* control_volume,
    const hala_physics_fv_flux_table_t* flux_table,
    const double* field,
    const double* source_term,
    double time_step);

HALA_EXPORT void hala_physics_fv_discretization_record_reset(
    hala_physics_fv_discretization_record_t* record);

HALA_EXPORT hala_status_t hala_physics_fv_interpretation_report_build(
    hala_physics_fv_interpretation_report_t* out_report,
    const hala_physics_fv_control_volume_t* control_volume,
    const hala_physics_fv_flux_table_t* flux_table,
    const hala_physics_fv_discretization_record_t* record,
    const char* workflow_lane,
    double expected_minimum,
    double expected_maximum,
    double max_balance_error,
    double max_overshoot,
    double baseline_face_updates);

HALA_EXPORT hala_status_t hala_physics_fv_fluid_object_modeling_and_boundary_confirmation(
    const hala_physics_fv_acceptance_case_t* acceptance_case,
    hala_physics_fv_control_volume_t* out_control_volume,
    hala_physics_fv_discretization_record_t* out_record);

HALA_EXPORT hala_status_t hala_physics_fv_fluid_object_modeling_and_boundary_confirmation_by_id(
    const char* case_id,
    hala_physics_fv_control_volume_t* out_control_volume,
    hala_physics_fv_discretization_record_t* out_record);

HALA_EXPORT hala_status_t hala_physics_fv_mesh_asset_and_material_loading(
    const hala_physics_fv_acceptance_case_t* acceptance_case,
    hala_physics_fv_control_volume_t* out_control_volume,
    hala_physics_fv_flux_table_t* out_flux_table);

HALA_EXPORT hala_status_t hala_physics_fv_mesh_asset_and_material_loading_by_id(
    const char* case_id,
    hala_physics_fv_control_volume_t* out_control_volume,
    hala_physics_fv_flux_table_t* out_flux_table);

HALA_EXPORT hala_status_t hala_physics_fv_solver_strategy_and_turbulence_configuration(
    const hala_physics_fv_acceptance_case_t* acceptance_case,
    hala_physics_fv_discretization_record_t* out_record,
    hala_physics_fv_interpretation_report_t* out_report);

HALA_EXPORT hala_status_t hala_physics_fv_solver_strategy_and_turbulence_configuration_by_id(
    const char* case_id,
    hala_physics_fv_discretization_record_t* out_record,
    hala_physics_fv_interpretation_report_t* out_report);

HALA_EXPORT hala_status_t hala_physics_fv_result_object_pack_build(
    hala_physics_fv_result_object_pack_t* out_pack,
    const hala_physics_fv_acceptance_case_t* acceptance_case);

HALA_EXPORT hala_status_t hala_physics_fv_result_object_pack_build_for_sample(
    hala_physics_fv_result_object_pack_t* out_pack,
    const char* sample_id);

HALA_EXPORT hala_status_t hala_physics_fv_result_object_pack_find(
    hala_physics_fv_result_object_pack_t* out_pack,
    const char* sample_id);

HALA_EXPORT hala_status_t hala_physics_fv_result_object_pack_find_by_asset_path(
    hala_physics_fv_result_object_pack_t* out_pack,
    const char* asset_path);

HALA_EXPORT void hala_physics_fv_result_object_pack_reset(
    hala_physics_fv_result_object_pack_t* pack);

HALA_EXPORT hala_status_t hala_physics_fv_field_cache_pack_build(
    hala_physics_fv_field_cache_pack_t* out_pack,
    const hala_physics_fv_acceptance_case_t* acceptance_case);

HALA_EXPORT hala_status_t hala_physics_fv_field_cache_pack_build_for_sample(
    hala_physics_fv_field_cache_pack_t* out_pack,
    const char* sample_id);

HALA_EXPORT hala_status_t hala_physics_fv_field_cache_pack_find(
    hala_physics_fv_field_cache_pack_t* out_pack,
    const char* sample_id);

HALA_EXPORT hala_status_t hala_physics_fv_field_cache_pack_find_by_asset_path(
    hala_physics_fv_field_cache_pack_t* out_pack,
    const char* asset_path);

HALA_EXPORT void hala_physics_fv_field_cache_pack_reset(
    hala_physics_fv_field_cache_pack_t* pack);

HALA_EXPORT hala_status_t hala_physics_fv_regression_sample_pack_build(
    hala_physics_fv_regression_sample_pack_t* out_pack,
    const hala_physics_fv_acceptance_case_t* acceptance_case);

HALA_EXPORT hala_status_t hala_physics_fv_regression_sample_pack_build_for_sample(
    hala_physics_fv_regression_sample_pack_t* out_pack,
    const char* sample_id);

HALA_EXPORT hala_status_t hala_physics_fv_regression_sample_pack_find(
    hala_physics_fv_regression_sample_pack_t* out_pack,
    const char* sample_id);

HALA_EXPORT hala_status_t hala_physics_fv_regression_sample_pack_find_by_asset_path(
    hala_physics_fv_regression_sample_pack_t* out_pack,
    const char* asset_path);

HALA_EXPORT void hala_physics_fv_regression_sample_pack_reset(
    hala_physics_fv_regression_sample_pack_t* pack);

HALA_EXPORT hala_status_t hala_physics_fv_control_volume_object_find(
    hala_physics_fv_control_volume_t* out_control_volume,
    const char* sample_id);

HALA_EXPORT hala_status_t hala_physics_fv_control_volume_object_find_by_asset_path(
    hala_physics_fv_control_volume_t* out_control_volume,
    const char* asset_path);

HALA_EXPORT hala_status_t hala_physics_fv_flux_table_find(
    hala_physics_fv_flux_table_t* out_flux_table,
    const char* sample_id);

HALA_EXPORT hala_status_t hala_physics_fv_flux_table_find_by_asset_path(
    hala_physics_fv_flux_table_t* out_flux_table,
    const char* asset_path);

HALA_EXPORT hala_status_t hala_physics_fv_discretization_record_find(
    hala_physics_fv_discretization_record_t* out_record,
    const char* sample_id);

HALA_EXPORT hala_status_t hala_physics_fv_discretization_record_find_by_asset_path(
    hala_physics_fv_discretization_record_t* out_record,
    const char* asset_path);

HALA_EXPORT hala_status_t hala_physics_fv_interpretation_report_find(
    hala_physics_fv_interpretation_report_t* out_report,
    const char* sample_id);

HALA_EXPORT hala_status_t hala_physics_fv_interpretation_report_find_by_asset_path(
    hala_physics_fv_interpretation_report_t* out_report,
    const char* asset_path);

HALA_EXPORT hala_status_t hala_physics_fv_workspace_entry_build(
    hala_physics_fv_workspace_entry_t* out_entry,
    bool public_only);

HALA_EXPORT void hala_physics_fv_workspace_entry_reset(
    hala_physics_fv_workspace_entry_t* entry);

HALA_EXPORT size_t hala_physics_fv_asset_count(void);
HALA_EXPORT const hala_physics_fv_asset_record_t* hala_physics_fv_asset_at(size_t index);
HALA_EXPORT const hala_physics_fv_asset_record_t* hala_physics_fv_asset_find(const char* asset_id);
HALA_EXPORT hala_status_t hala_physics_fv_foundation_asset_document_read(
    const char* asset_reference,
    const char* root_directory,
    char* buffer,
    size_t buffer_size,
    size_t* out_len);
HALA_EXPORT hala_status_t hala_physics_fv_foundation_asset_status(
    const char* asset_reference,
    const char* root_directory,
    hala_physics_fv_foundation_asset_status_t* out_status);
HALA_EXPORT size_t hala_physics_fv_topic_shell_count(void);
HALA_EXPORT const hala_physics_fv_topic_shell_t* hala_physics_fv_topic_shell_at(size_t index);
HALA_EXPORT const hala_physics_fv_topic_shell_t* hala_physics_fv_topic_shell_find(const char* topic_id);
HALA_EXPORT const hala_physics_fv_topic_shell_t* hala_physics_fv_topic_shell_find_by_asset_path(
    const char* asset_path);

HALA_EXPORT hala_status_t hala_physics_fv_foundation_manifest_build(
    hala_physics_fv_foundation_manifest_t* out_manifest);

HALA_EXPORT void hala_physics_fv_foundation_manifest_reset(
    hala_physics_fv_foundation_manifest_t* manifest);

HALA_EXPORT const hala_physics_fv_foundation_freeze_contract_report_t*
hala_physics_fv_foundation_freeze_contract_report(const char* root_directory);

HALA_EXPORT const hala_physics_fv_foundation_packet_t* hala_physics_fv_foundation_packet(void);
HALA_EXPORT const hala_physics_fv_foundation_readiness_t* hala_physics_fv_foundation_readiness(void);
HALA_EXPORT const hala_physics_fv_foundation_commitment_ledger_t* hala_physics_fv_foundation_commitment_ledger(void);
HALA_EXPORT size_t hala_physics_fv_commitment_promotion_path_count(void);
HALA_EXPORT const hala_physics_fv_capability_promotion_path_t* hala_physics_fv_commitment_promotion_path_at(size_t index);
HALA_EXPORT const hala_physics_fv_capability_promotion_path_t* hala_physics_fv_commitment_promotion_path_find(const char* capability_id);
HALA_EXPORT size_t hala_physics_fv_commitment_diagnostic_count(void);
HALA_EXPORT const hala_physics_fv_commitment_diagnostic_t* hala_physics_fv_commitment_diagnostic_at(size_t index);
HALA_EXPORT const hala_physics_fv_commitment_diagnostic_t* hala_physics_fv_commitment_diagnostic_find(
    const char* code,
    const char* capability_id);
HALA_EXPORT const hala_physics_fv_shared_foundation_alignment_t* hala_physics_fv_shared_foundation_alignment(void);
HALA_EXPORT const hala_physics_fv_acceptance_thresholds_t* hala_physics_fv_acceptance_thresholds(void);
HALA_EXPORT size_t hala_physics_fv_capability_contract_count(void);
HALA_EXPORT const hala_physics_fv_capability_contract_t* hala_physics_fv_capability_contract_at(size_t index);
HALA_EXPORT const hala_physics_fv_capability_contract_t* hala_physics_fv_capability_contract_find(const char* capability_id);
HALA_EXPORT size_t hala_physics_fv_formal_object_count(void);
HALA_EXPORT const hala_physics_fv_formal_object_t* hala_physics_fv_formal_object_at(size_t index);
HALA_EXPORT const hala_physics_fv_formal_object_t* hala_physics_fv_formal_object_find(const char* object_id);
HALA_EXPORT const hala_physics_fv_formal_object_t* hala_physics_fv_formal_object_find_by_asset_path(
    const char* asset_path);
HALA_EXPORT size_t hala_physics_fv_object_semantic_contract_count(void);
HALA_EXPORT const hala_physics_fv_object_semantic_contract_t* hala_physics_fv_object_semantic_contract_at(size_t index);
HALA_EXPORT const hala_physics_fv_object_semantic_contract_t* hala_physics_fv_object_semantic_contract_find(const char* object_id);
HALA_EXPORT size_t hala_physics_fv_workflow_count(void);
HALA_EXPORT const hala_physics_fv_workflow_contract_t* hala_physics_fv_workflow_at(size_t index);
HALA_EXPORT const hala_physics_fv_workflow_contract_t* hala_physics_fv_workflow_find(const char* workflow_id);
HALA_EXPORT size_t hala_physics_fv_acceptance_gate_count(void);
HALA_EXPORT const hala_physics_fv_acceptance_gate_t* hala_physics_fv_acceptance_gate_at(size_t index);
HALA_EXPORT const hala_physics_fv_acceptance_gate_t* hala_physics_fv_acceptance_gate_find(const char* gate_id);
HALA_EXPORT size_t hala_physics_fv_template_asset_count(void);
HALA_EXPORT const hala_physics_fv_template_asset_t* hala_physics_fv_template_asset_at(size_t index);
HALA_EXPORT const hala_physics_fv_template_asset_t* hala_physics_fv_template_asset_find(const char* template_id);
HALA_EXPORT const hala_physics_fv_template_asset_t* hala_physics_fv_template_asset_find_by_asset_path(
    const char* asset_path);
HALA_EXPORT size_t hala_physics_fv_stage_deliverable_count(void);
HALA_EXPORT const hala_physics_fv_stage_deliverable_t* hala_physics_fv_stage_deliverable_at(size_t index);
HALA_EXPORT const hala_physics_fv_stage_deliverable_t* hala_physics_fv_stage_deliverable_find(const char* deliverable_id);
HALA_EXPORT const hala_physics_fv_stage_deliverable_t* hala_physics_fv_stage_deliverable_find_by_asset_path(
    const char* asset_path);
HALA_EXPORT size_t hala_physics_fv_external_bridge_count(void);
HALA_EXPORT const hala_physics_fv_external_bridge_t* hala_physics_fv_external_bridge_at(size_t index);
HALA_EXPORT const hala_physics_fv_external_bridge_t* hala_physics_fv_external_bridge_find(const char* bridge_id);
HALA_EXPORT size_t hala_physics_fv_relationship_contract_count(void);
HALA_EXPORT const hala_physics_fv_relationship_contract_t* hala_physics_fv_relationship_contract_at(size_t index);
HALA_EXPORT const hala_physics_fv_relationship_contract_t* hala_physics_fv_relationship_contract_find(const char* relation_id);
HALA_EXPORT size_t hala_physics_fv_shared_recovery_point_count(void);
HALA_EXPORT const hala_physics_fv_shared_recovery_point_t* hala_physics_fv_shared_recovery_point_at(size_t index);
HALA_EXPORT const hala_physics_fv_shared_recovery_point_t* hala_physics_fv_shared_recovery_point_find(const char* recovery_id);
HALA_EXPORT size_t hala_physics_fv_promotion_rule_count(void);
HALA_EXPORT const hala_physics_fv_promotion_rule_t* hala_physics_fv_promotion_rule_at(size_t index);
HALA_EXPORT const hala_physics_fv_promotion_rule_t* hala_physics_fv_promotion_rule_find(const char* rule_id);
HALA_EXPORT size_t hala_physics_fv_workspace_route_contract_count(void);
HALA_EXPORT const hala_physics_fv_workspace_route_contract_t* hala_physics_fv_workspace_route_contract_at(size_t index);
HALA_EXPORT const hala_physics_fv_workspace_route_contract_t* hala_physics_fv_workspace_route_contract_find(const char* route_id);
HALA_EXPORT size_t hala_physics_fv_bridge_policy_count(void);
HALA_EXPORT const hala_physics_fv_bridge_policy_t* hala_physics_fv_bridge_policy_at(size_t index);
HALA_EXPORT const hala_physics_fv_bridge_policy_t* hala_physics_fv_bridge_policy_find(const char* bridge_id);
HALA_EXPORT size_t hala_physics_fv_acceptance_case_count(void);
HALA_EXPORT const hala_physics_fv_acceptance_case_t* hala_physics_fv_acceptance_case_at(size_t index);
HALA_EXPORT const hala_physics_fv_acceptance_case_t* hala_physics_fv_acceptance_case_find(const char* case_id);
HALA_EXPORT const hala_physics_fv_face_update_baseline_t* hala_physics_fv_face_update_baseline(void);
HALA_EXPORT size_t hala_physics_fv_face_update_baseline_metric_count(void);
HALA_EXPORT const hala_physics_fv_performance_metric_t* hala_physics_fv_face_update_baseline_metric_at(
    size_t index);
HALA_EXPORT const hala_physics_fv_performance_metric_t* hala_physics_fv_face_update_baseline_metric_find(
    const char* metric_id);
HALA_EXPORT const hala_physics_fv_hardware_promotion_evaluation_t* hala_physics_fv_hardware_promotion_evaluation(void);
HALA_EXPORT size_t hala_physics_fv_hardware_promotion_candidate_count(void);
HALA_EXPORT const hala_physics_fv_hardware_promotion_candidate_t* hala_physics_fv_hardware_promotion_candidate_at(
    size_t index);
HALA_EXPORT const hala_physics_fv_hardware_promotion_candidate_t* hala_physics_fv_hardware_promotion_candidate_find(
    const char* lane);

HALA_EXPORT hala_status_t hala_physics_fv_run_acceptance_case(
    size_t index,
    hala_physics_fv_interpretation_report_t* out_report);

HALA_EXPORT hala_status_t hala_physics_fv_run_acceptance_case_by_id(
    const char* case_id,
    hala_physics_fv_interpretation_report_t* out_report);

#ifdef __cplusplus
}
#endif
