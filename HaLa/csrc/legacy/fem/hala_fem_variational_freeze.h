#pragma once

#include "../../include/hala_platform.h"
#include "../../include/hala_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HALA_FEM_VARIATIONAL_SCHEMA_VERSION 1u
#define HALA_FEM_VARIATIONAL_VERSION_TAG "hala.fem.variational.v1"
#define HALA_FEM_FOUNDATION_VERSION_SEMANTICS "hala.fem.variational.foundation.v1"
#define HALA_FEM_FOUNDATION_PACKET_ID "P1-FEM-VARIATIONAL-001"
#define HALA_FEM_FOUNDATION_STAGE_BUNDLE_ID "foundation_stage_bundle.weak_form_variational_framework"
#define HALA_FEM_FOUNDATION_MANIFEST_ASSET "variational_foundation_freeze.json"
#define HALA_FEM_TASK_SHEET_ASSET "variational_task_sheet.jsonl"
#define HALA_FEM_WORKSPACE_ENTRY_ASSET "variational_workspace_entry.json"
#define HALA_FEM_DIAGNOSTIC_CONTRACT_ASSET "variational_diagnostic_contract.json"
#define HALA_FEM_PERFORMANCE_BASELINE_ASSET "variational_performance_baseline.json"
#define HALA_FEM_PUBLIC_WORKFLOW_GUIDE_ASSET "variational_public_workflow_guide.json"
#define HALA_FEM_REFERENCE_WORKFLOW_GUIDE_ASSET "variational_reference_workflow_guide.json"
#define HALA_FEM_HARDWARE_PROMOTION_PLAN_ASSET "variational_hardware_promotion_plan.json"
#define HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_ASSET "variational_external_bridge_exit_plan.json"
#define HALA_FEM_FIRST_USABLE_READINESS_ASSET "variational_first_usable_readiness.json"
#define HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET "rsrc/hala-fem/assets/" HALA_FEM_FOUNDATION_MANIFEST_ASSET
#define HALA_FEM_TASK_SHEET_FILE_ASSET "rsrc/hala-fem/assets/" HALA_FEM_TASK_SHEET_ASSET
#define HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET "rsrc/hala-fem/workspace_entry/" HALA_FEM_WORKSPACE_ENTRY_ASSET
#define HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET "rsrc/hala-fem/assets/" HALA_FEM_DIAGNOSTIC_CONTRACT_ASSET
#define HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET "rsrc/hala-fem/assets/" HALA_FEM_PERFORMANCE_BASELINE_ASSET
#define HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET "rsrc/hala-fem/assets/" HALA_FEM_PUBLIC_WORKFLOW_GUIDE_ASSET
#define HALA_FEM_REFERENCE_WORKFLOW_GUIDE_FILE_ASSET "rsrc/hala-fem/assets/" HALA_FEM_REFERENCE_WORKFLOW_GUIDE_ASSET
#define HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET "rsrc/hala-fem/assets/" HALA_FEM_HARDWARE_PROMOTION_PLAN_ASSET
#define HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET "rsrc/hala-fem/assets/" HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_ASSET
#define HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET "rsrc/hala-fem/assets/" HALA_FEM_FIRST_USABLE_READINESS_ASSET
#define HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET "desktop_shell.workspace/variational_workspace_entry"

typedef enum {
    HALA_FEM_STAGE_FOUNDATION_FREEZE = 0,
    HALA_FEM_STAGE_FIRST_USABLE = 1,
    HALA_FEM_STAGE_CROSS_MODULE = 2,
    HALA_FEM_STAGE_PERFORMANCE_CLOSURE = 3
} hala_fem_stage_t;

typedef enum {
    HALA_FEM_COMMITMENT_PUBLIC_MAINLINE = 0,
    HALA_FEM_COMMITMENT_INTERNAL_VALIDATION = 1
} hala_fem_commitment_t;

typedef enum {
    HALA_FEM_PROMOTION_PUBLIC_MAINLINE = 0,
    HALA_FEM_PROMOTION_KEEP_INTERNAL_VALIDATION = 1,
    HALA_FEM_PROMOTION_RETIRE_AND_REPLACE = 2
} hala_fem_promotion_outcome_t;

typedef enum {
    HALA_FEM_GATE_FUNCTIONAL_COMPLETENESS = 0,
    HALA_FEM_GATE_NUMERICAL_STABILITY = 1,
    HALA_FEM_GATE_PERFORMANCE_CEILING = 2
} hala_fem_gate_dimension_t;

typedef enum {
    HALA_FEM_CONSTRAINT_DIRICHLET = 0,
    HALA_FEM_CONSTRAINT_NEUMANN = 1,
    HALA_FEM_CONSTRAINT_ROBIN = 2,
    HALA_FEM_CONSTRAINT_DEFAULT_NATURAL = 3
} hala_fem_constraint_kind_t;

typedef enum {
    HALA_FEM_WEAK_SIDE_LHS = 0,
    HALA_FEM_WEAK_SIDE_RHS = 1
} hala_fem_weak_side_t;

typedef enum {
    HALA_FEM_WEAK_LINEAR = 0,
    HALA_FEM_WEAK_AFFINE = 1,
    HALA_FEM_WEAK_NONLINEAR = 2
} hala_fem_weak_linearity_t;

typedef struct {
    const char* object_id;
    const char* display_name;
    const char* asset_path;
    hala_fem_commitment_t commitment;
    const char* required_workflows_csv;
    const char* integration_targets_csv;
} hala_fem_formal_object_t;

typedef struct {
    const char* pack_id;
    const char* asset_root;
    const char* contained_assets_csv;
    const char* reuse_workflows_csv;
    hala_fem_commitment_t commitment;
} hala_fem_formal_asset_pack_t;

typedef struct {
    const char* reuse_id;
    const char* foundation_owner;
    const char* foundation_asset;
    const char* reuse_kind;
    const char* purpose;
    const char* required_objects_csv;
    const char* workflow_lanes_csv;
    const char* diagnostic_tags_csv;
    hala_fem_commitment_t commitment;
} hala_fem_shared_foundation_reuse_point_t;

typedef struct {
    const char* workflow_id;
    const char* display_name;
    const char* required_objects_csv;
    const char* outputs_csv;
    hala_fem_commitment_t commitment;
} hala_fem_workflow_contract_t;

typedef struct {
    const char* gate_id;
    hala_fem_gate_dimension_t dimension;
    const char* metric_id;
    const char* comparator;
    double threshold;
    const char* unit;
    const char* evidence_assets_csv;
} hala_fem_acceptance_gate_t;

typedef struct {
    const char* template_id;
    const char* scenario;
    const char* workflow_id;
    const char* asset_path;
    hala_fem_commitment_t commitment;
    const char* reference_profile;
} hala_fem_template_asset_t;

typedef struct {
    const char* deliverable_id;
    const char* category;
    const char* asset_path;
    hala_fem_stage_t stage;
    hala_fem_commitment_t commitment;
    const char* audience_csv;
} hala_fem_stage_deliverable_t;

typedef struct {
    const char* bridge_id;
    const char* upstream;
    const char* scope;
    hala_fem_commitment_t commitment;
    const char* replacement_plan;
    const char* exit_condition;
} hala_fem_external_bridge_t;

typedef struct {
    const char* capability_id;
    hala_fem_commitment_t current_commitment;
    hala_fem_stage_t target_stage;
    hala_fem_promotion_outcome_t target_outcome;
    const char* condition;
    const char* evidence_assets_csv;
} hala_fem_capability_promotion_rule_t;

typedef struct {
    const char* capability_id;
    const char* display_name;
    hala_fem_commitment_t commitment;
    hala_fem_stage_t stage;
    bool public_entry;
    const char* workflow_lanes_csv;
    const char* required_objects_csv;
    const char* evidence_assets_csv;
    const char* integration_targets_csv;
    const char* promotion_rule_ref;
    const char* scope_summary;
} hala_fem_capability_contract_t;

typedef struct {
    const char* task_id;
    const char* title;
    const char* scenario;
    const char* primary_role;
    const char* workflow_lanes_csv;
    const char* required_outputs_csv;
    const char* asset_paths_csv;
    const char* acceptance_case_ids_csv;
    hala_fem_commitment_t commitment;
    const char* reference_profile;
    const char* asset_path;
} hala_fem_task_sheet_entry_t;

typedef struct {
    const char* case_id;
    hala_fem_stage_t stage;
    const char* scenario;
    const char* workflow_lanes_csv;
    const char* sample_id;
    const char* required_objects_csv;
    double formal_object_coverage_threshold;
    double workflow_coverage_threshold;
    double solver_residual_threshold;
    double reference_error_threshold;
    double condition_estimate_threshold;
    double peak_storage_bytes_per_dof_threshold;
    bool public_case;
    const char* reference_profile;
    const char* result_asset_path;
    const char* cache_asset_path;
} hala_fem_acceptance_case_t;

typedef struct {
    const char* report_id;
    double formal_object_coverage_ratio;
    double workflow_coverage_ratio;
    double public_task_sheet_ratio;
    double public_acceptance_case_pass_ratio;
    double solver_residual_ratio;
    double reference_error_ratio;
    double condition_estimate;
    double peak_storage_bytes_per_dof;
    bool accepted;
    const char* asset_path;
} hala_fem_acceptance_report_t;

typedef struct {
    const char* gate_id;
    hala_fem_gate_dimension_t dimension;
    const char* metric_id;
    const char* comparator;
    double threshold;
    double observed;
    bool passed;
} hala_fem_gate_evaluation_t;

typedef struct {
    const char* term_id;
    const char* operator_name;
    hala_fem_weak_side_t side;
    const char* coefficient_refs_csv;
    const char* field_refs_csv;
    const char* region_tag;
    hala_fem_weak_linearity_t linearity;
    const char* diagnostic_tags_csv;
} hala_fem_weak_form_term_t;

typedef struct {
    uint32_t schema_version;
    const char* version_tag;
    const char* object_id;
    const char* display_name;
    const char* pde_family;
    int32_t domain_dim;
    const char* unknown_fields_csv;
    const char* test_fields_csv;
    const char* coefficient_fields_csv;
    const hala_fem_weak_form_term_t* term_sequence;
    size_t term_count;
    const char* boundary_channels_csv;
    const char* workflow_ids_csv;
    const char* diagnostic_tags_csv;
    hala_fem_commitment_t commitment;
    const char* asset_path;
} hala_fem_weak_form_object_t;

typedef struct {
    uint32_t schema_version;
    const char* version_tag;
    const char* archive_id;
    const char* weak_form_id;
    const char* formulation_kind;
    const char* pde_model_ref;
    const char* mesh_asset_ref;
    const char* material_asset_ref;
    const char* discretization_ref;
    const char* solver_config_ref;
    const char* assembly_route;
    const char* hardware_lanes_csv;
    const char* reference_profiles_csv;
    const char* integration_targets_csv;
    const char* asset_path;
} hala_fem_variational_formulation_archive_t;

typedef struct {
    uint32_t schema_version;
    const char* version_tag;
    const char* record_id;
    const char* weak_form_id;
    hala_fem_constraint_kind_t constraint_kind;
    const char* boundary_scope;
    const char* target_field;
    int32_t component;
    const char* enforcement;
    const char* value_expression;
    const char* reference_values_csv;
    const char* workflow_id;
    const char* diagnostic_tags_csv;
    hala_fem_commitment_t commitment;
    const char* asset_path;
} hala_fem_constraint_record_t;

typedef struct {
    uint32_t schema_version;
    const char* version_tag;
    const char* report_id;
    const char* weak_form_id;
    const char* archive_id;
    const char* sample_id;
    const char* summary_tags_csv;
    double formal_object_coverage_ratio;
    double workflow_coverage_ratio;
    double solver_residual_ratio;
    double reference_error_ratio;
    double condition_estimate;
    double peak_storage_bytes_per_dof;
    double functional_completeness_score;
    double numerical_stability_score;
    double performance_headroom_score;
    bool accepted;
    const char* asset_path;
} hala_fem_interpretation_report_t;

typedef struct {
    const char* sample_id;
    const char* scenario;
    const char* workflow_id;
    const char* reference_profile;
    bool public_sample;
    const char* primary_result_name;
    const char* result_shape_csv;
    const hala_fem_weak_form_object_t* weak_form_object;
    const hala_fem_variational_formulation_archive_t* formulation_archive;
    const hala_fem_constraint_record_t* constraint_records;
    size_t constraint_record_count;
    const hala_fem_interpretation_report_t* interpretation_report;
    const char* result_asset_path;
    const char* cache_asset_path;
    const char* pack_id;
    const char* asset_path;
} hala_fem_regression_sample_t;

typedef struct {
    uint32_t schema_version;
    const char* version_tag;
    const char* pack_id;
    const char* sample_id;
    const char* primary_result_name;
    const char* result_shape_csv;
    const char* result_preview_csv;
    const hala_fem_weak_form_object_t* weak_form_object;
    const hala_fem_variational_formulation_archive_t* formulation_archive;
    const hala_fem_constraint_record_t* constraint_records;
    size_t constraint_record_count;
    const hala_fem_interpretation_report_t* interpretation_report;
    const char* workspace_targets_csv;
    const char* asset_path;
} hala_fem_result_object_pack_t;

typedef struct {
    uint32_t schema_version;
    const char* version_tag;
    const char* pack_id;
    const char* sample_id;
    const char* assembly_route;
    const char* hardware_lane;
    const char* solver_name;
    const char* matrix_shape_csv;
    const char* rhs_shape_csv;
    size_t total_dof;
    size_t free_dof;
    size_t nnz_estimate;
    size_t estimated_peak_storage_bytes;
    double solver_residual_ratio;
    double reference_error_ratio;
    double condition_estimate;
    const char* asset_path;
} hala_fem_assembly_solve_cache_pack_t;

typedef struct {
    const hala_fem_acceptance_case_t* acceptance_case;
    const hala_fem_regression_sample_t* regression_sample;
    const hala_fem_result_object_pack_t* result_object_pack;
    const hala_fem_assembly_solve_cache_pack_t* cache_pack;
    const char* missing_objects_csv;
    double formal_object_coverage_ratio;
    double workflow_coverage_ratio;
    double solver_residual_ratio;
    double reference_error_ratio;
    double condition_estimate;
    double peak_storage_bytes_per_dof;
    bool passed;
} hala_fem_acceptance_evaluation_t;

typedef struct {
    const char* entry_id;
    const char* packet_id;
    const char* regression_sample_ids_csv;
    const char* acceptance_report_id;
    const char* integration_targets_csv;
    size_t regression_sample_count;
    const char* asset_path;
} hala_fem_workspace_entry_t;

typedef struct {
    const char* document_id;
    const char* display_name;
    const char* category;
    hala_fem_stage_t stage;
    hala_fem_commitment_t commitment;
    const char* asset_path;
    const char* payload;
} hala_fem_foundation_document_t;

typedef struct {
    const char* entry_id;
    hala_fem_stage_t target_stage;
    const hala_fem_task_sheet_entry_t* task_sheet_entry;
    const hala_fem_acceptance_case_t* acceptance_case;
    const hala_fem_acceptance_evaluation_t* acceptance_evaluation;
    const hala_fem_regression_sample_t* regression_sample;
    const hala_fem_result_object_pack_t* result_object_pack;
    const hala_fem_assembly_solve_cache_pack_t* cache_pack;
    const hala_fem_workspace_entry_t* workspace_entry;
    const char* execution_route;
    bool bridge_free;
    bool ready_for_first_usable;
} hala_fem_public_workflow_entry_t;

typedef struct {
    const hala_fem_result_object_pack_t* result_object_pack;
    const hala_fem_weak_form_object_t* weak_form_object;
    const hala_fem_constraint_record_t* constraint_records;
    size_t constraint_record_count;
    bool constraint_channels_declared;
    bool constraint_fields_resolve;
    bool constraint_workflows_resolve;
    bool constraint_weak_form_ids_match;
    bool runtime_diagnostic_reuse;
    bool weak_boundary_diagnostic_reuse;
    bool passed;
    const char* diagnostic_tags_csv;
} hala_fem_weak_boundary_confirmation_t;

typedef struct {
    char* request_id;
    const hala_fem_public_workflow_entry_t* workflow_entry;
    const hala_fem_regression_sample_t* regression_sample;
    const hala_fem_result_object_pack_t* result_object_pack;
    const hala_fem_assembly_solve_cache_pack_t* cache_pack;
    const hala_fem_acceptance_evaluation_t* acceptance_evaluation;
    const hala_fem_workspace_entry_t* workspace_entry;
    char** written_assets;
    size_t written_asset_count;
    char* materialized_root;
    char* diagnostic_tags_csv;
    bool bridge_free;
    bool ready_for_first_usable;
} hala_fem_public_workflow_run_t;

typedef struct {
    const char* asset_path;
    char* resolved_path;
    bool exists;
    bool in_sync;
} hala_fem_foundation_asset_status_t;

typedef struct {
    const char* report_id;
    hala_fem_stage_t current_stage;
    hala_fem_stage_t target_stage;
    const char* target_stage_focus;
    const char* status;
    bool foundation_ready;
    bool acceptance_all_passed;
    double formal_object_coverage_ratio;
    double workflow_coverage_ratio;
    double public_acceptance_case_pass_ratio;
    size_t public_workflow_count;
    size_t ready_public_workflow_count;
    size_t bridge_free_public_workflow_count;
    size_t public_capability_count;
    size_t internal_validation_capability_count;
    size_t deliverable_count;
    size_t integration_target_count;
    size_t reference_profile_count;
    size_t hardware_lane_count;
    size_t pending_promotion_capability_count;
    const char* pending_promotion_capability_ids_csv;
    size_t blocking_bridge_count;
    const char* blocking_bridge_ids_csv;
    size_t blocking_reason_count;
    const char* blocking_reasons_csv;
} hala_fem_first_usable_readiness_report_t;

typedef struct hala_fem_formal_asset_descriptor hala_fem_formal_asset_descriptor_t;
typedef struct hala_fem_foundation_packet hala_fem_foundation_packet_t;

typedef struct {
    const char* bundle_id;
    hala_fem_stage_t stage;
    const hala_fem_foundation_packet_t* foundation_packet;
    const hala_fem_stage_deliverable_t* stage_deliverables;
    size_t stage_deliverable_count;
    const hala_fem_foundation_document_t* foundation_documents;
    size_t foundation_document_count;
    const hala_fem_task_sheet_entry_t* task_sheet;
    size_t task_sheet_count;
    const hala_fem_regression_sample_t* regression_samples;
    size_t regression_sample_count;
    const hala_fem_result_object_pack_t* result_object_packs;
    size_t result_object_pack_count;
    const hala_fem_assembly_solve_cache_pack_t* assembly_solve_cache_packs;
    size_t assembly_solve_cache_pack_count;
    const hala_fem_acceptance_report_t* acceptance_report;
    const hala_fem_workspace_entry_t* workspace_entry;
    const hala_fem_first_usable_readiness_report_t* first_usable_readiness_report;
    const hala_fem_formal_asset_descriptor_t* const* formal_file_assets;
    size_t formal_file_asset_count;
} hala_fem_foundation_stage_bundle_t;

typedef struct {
    const hala_fem_capability_contract_t* capability_contract;
    const hala_fem_capability_promotion_rule_t* promotion_rule;
    const char* status;
    bool ready_for_promotion;
    size_t evidence_asset_count;
    size_t missing_evidence_asset_count;
    const char* missing_evidence_assets_csv;
    size_t blocking_bridge_count;
    const char* blocking_bridge_ids_csv;
    size_t blocking_reason_count;
    const char* blocking_reasons_csv;
} hala_fem_capability_promotion_status_t;

typedef struct hala_fem_formal_asset_descriptor {
    const char* asset_id;
    const char* kind;
    const char* storage;
    const char* file_asset;
    const char* logical_asset;
    const char* members_csv;
    hala_fem_commitment_t commitment;
    const char* sample_id;
    const char* report_id;
    const char* entry_id;
    bool public_asset;
    bool has_public_flag;
} hala_fem_formal_asset_descriptor_t;

typedef struct hala_fem_foundation_packet {
    const char* packet_id;
    hala_fem_stage_t stage;
    uint32_t schema_version;
    const char* version_tag;
    const char* version_semantics;
    size_t public_capability_count;
    size_t internal_validation_capability_count;
    size_t capability_contract_count;
    size_t formal_object_count;
    size_t formal_asset_pack_count;
    size_t workflow_count;
    size_t acceptance_gate_count;
    size_t task_sheet_count;
    size_t acceptance_case_count;
    size_t template_asset_count;
    size_t stage_deliverable_count;
    size_t external_bridge_count;
    size_t capability_promotion_rule_count;
    size_t shared_foundation_reuse_point_count;
    size_t runtime_alignment_count;
    size_t integration_target_count;
    size_t reference_profile_count;
    size_t hardware_lane_count;
    size_t regression_sample_count;
    size_t result_object_pack_count;
    size_t assembly_solve_cache_pack_count;
    size_t acceptance_gate_evaluation_count;
    size_t acceptance_evaluation_count;
} hala_fem_foundation_packet_t;

typedef struct {
    const char* packet_id;
    hala_fem_stage_t stage;
    uint32_t schema_version;
    const char* version_tag;
    const char* version_semantics;
    bool foundation_ready;
    const char* public_capabilities_csv;
    const char* internal_validation_capabilities_csv;
    const char* capability_contract_ids_csv;
    const char* runtime_alignment_csv;
    const char* integration_targets_csv;
    const char* reference_profiles_csv;
    const char* hardware_lanes_csv;
    const char* shared_foundation_reuse_ids_csv;
    const char* formal_object_ids_csv;
    const char* workflow_ids_csv;
    const char* task_ids_csv;
    const char* acceptance_case_ids_csv;
    const char* regression_sample_ids_csv;
    const char* asset_paths_csv;
    size_t public_capability_count;
    size_t internal_validation_capability_count;
    size_t capability_contract_count;
    size_t runtime_alignment_count;
    size_t integration_target_count;
    size_t reference_profile_count;
    size_t hardware_lane_count;
    size_t shared_foundation_reuse_point_count;
    size_t formal_object_count;
    size_t workflow_count;
    size_t task_sheet_count;
    size_t acceptance_case_count;
    size_t regression_sample_count;
    size_t formal_asset_descriptor_count;
    size_t formal_asset_catalog_count;
    size_t asset_path_count;
    size_t acceptance_gate_evaluation_count;
    const hala_fem_gate_evaluation_t* acceptance_gate_evaluations;
} hala_fem_foundation_freeze_snapshot_t;

HALA_EXPORT const hala_fem_foundation_packet_t* hala_fem_foundation_packet_get(void);
HALA_EXPORT const hala_fem_foundation_freeze_snapshot_t* hala_fem_foundation_freeze_snapshot_get(
    void);
HALA_EXPORT size_t hala_fem_asset_path_count(void);
HALA_EXPORT const char* hala_fem_asset_path_at(size_t index);

HALA_EXPORT size_t hala_fem_public_capability_count(void);
HALA_EXPORT const char* hala_fem_public_capability_at(size_t index);
HALA_EXPORT const hala_fem_capability_contract_t* hala_fem_public_capability_contract_at(
    size_t index);

HALA_EXPORT size_t hala_fem_internal_validation_capability_count(void);
HALA_EXPORT const char* hala_fem_internal_validation_capability_at(size_t index);
HALA_EXPORT const hala_fem_capability_contract_t*
hala_fem_internal_validation_capability_contract_at(size_t index);

HALA_EXPORT size_t hala_fem_capability_contract_count(void);
HALA_EXPORT const hala_fem_capability_contract_t* hala_fem_capability_contract_at(size_t index);
HALA_EXPORT const hala_fem_capability_contract_t* hala_fem_capability_contract_find(
    const char* capability_id);

HALA_EXPORT size_t hala_fem_runtime_alignment_count(void);
HALA_EXPORT const char* hala_fem_runtime_alignment_at(size_t index);

HALA_EXPORT size_t hala_fem_shared_foundation_reuse_point_count(void);
HALA_EXPORT const hala_fem_shared_foundation_reuse_point_t* hala_fem_shared_foundation_reuse_point_at(
    size_t index);
HALA_EXPORT const hala_fem_shared_foundation_reuse_point_t* hala_fem_shared_foundation_reuse_point_find(
    const char* reuse_id);

HALA_EXPORT size_t hala_fem_integration_target_count(void);
HALA_EXPORT const char* hala_fem_integration_target_at(size_t index);

HALA_EXPORT size_t hala_fem_reference_profile_count(void);
HALA_EXPORT const char* hala_fem_reference_profile_at(size_t index);

HALA_EXPORT size_t hala_fem_hardware_lane_count(void);
HALA_EXPORT const char* hala_fem_hardware_lane_at(size_t index);

HALA_EXPORT size_t hala_fem_formal_asset_descriptor_count(void);
HALA_EXPORT const hala_fem_formal_asset_descriptor_t* hala_fem_formal_asset_descriptor_at(
    size_t index);
HALA_EXPORT const hala_fem_formal_asset_descriptor_t* hala_fem_formal_asset_descriptor_find(
    const char* asset_id_or_path);
HALA_EXPORT size_t hala_fem_formal_asset_catalog_count(void);
HALA_EXPORT const char* hala_fem_formal_asset_catalog_at(size_t index);
HALA_EXPORT size_t hala_fem_formal_file_asset_count(void);
HALA_EXPORT const hala_fem_formal_asset_descriptor_t* hala_fem_formal_file_asset_at(size_t index);
HALA_EXPORT const hala_fem_formal_asset_descriptor_t* hala_fem_formal_file_asset_find(
    const char* asset_id_or_path);
HALA_EXPORT const char* hala_fem_formal_file_asset_payload(const char* asset_id_or_path);
HALA_EXPORT const char* hala_fem_foundation_json(void);
HALA_EXPORT const char* hala_fem_task_sheet_jsonl(void);
HALA_EXPORT const char* hala_fem_workspace_entry_json(void);
HALA_EXPORT const char* hala_fem_diagnostic_contract_json(void);
HALA_EXPORT const char* hala_fem_performance_baseline_json(void);
HALA_EXPORT const char* hala_fem_public_workflow_guide_json(void);
HALA_EXPORT const char* hala_fem_reference_workflow_guide_json(void);
HALA_EXPORT const char* hala_fem_hardware_promotion_plan_json(void);
HALA_EXPORT const char* hala_fem_external_bridge_exit_plan_json(void);
HALA_EXPORT const char* hala_fem_first_usable_readiness_json(void);
HALA_EXPORT hala_status_t hala_fem_formal_file_asset_read(
    const char* asset_id_or_path,
    const char* root,
    char** out_data,
    size_t* out_len);
HALA_EXPORT void hala_fem_formal_file_asset_free(char* data);
HALA_EXPORT hala_status_t hala_fem_foundation_asset_status(
    const char* asset_id_or_path,
    const char* root,
    hala_fem_foundation_asset_status_t* out_status);
HALA_EXPORT void hala_fem_foundation_asset_status_dispose(
    hala_fem_foundation_asset_status_t* status);
HALA_EXPORT size_t hala_fem_foundation_asset_status_count(void);
HALA_EXPORT hala_status_t hala_fem_foundation_asset_status_at(
    size_t index,
    const char* root,
    hala_fem_foundation_asset_status_t* out_status);
HALA_EXPORT hala_status_t hala_fem_foundation_assets_in_sync(
    const char* root,
    bool* out_in_sync);
HALA_EXPORT hala_status_t hala_fem_formal_file_asset_write(
    const char* asset_id_or_path,
    const char* root_directory);
HALA_EXPORT hala_status_t hala_fem_write_foundation_assets(
    const char* root_directory,
    size_t* out_written_count);
HALA_EXPORT hala_status_t hala_fem_formal_file_asset_validate(
    const char* asset_id_or_path,
    const char* root);
HALA_EXPORT hala_status_t hala_fem_validate_formal_asset(
    const char* asset_id_or_path,
    const char* root);
HALA_EXPORT hala_status_t hala_fem_load_foundation_manifest(
    const char* root,
    const hala_fem_foundation_packet_t** out_packet,
    const hala_fem_foundation_freeze_snapshot_t** out_snapshot);
HALA_EXPORT hala_status_t hala_fem_load_task_sheet(
    const char* root,
    const hala_fem_task_sheet_entry_t** out_entries,
    size_t* out_count);
HALA_EXPORT const hala_fem_workspace_entry_t* hala_fem_workspace_entry_find(
    const char* identifier);
HALA_EXPORT hala_status_t hala_fem_load_workspace_entry_for_deliverable(
    const char* deliverable_id,
    const char* root,
    const hala_fem_workspace_entry_t** out_entry);
HALA_EXPORT hala_status_t hala_fem_load_workspace_entry(
    const char* root,
    const hala_fem_workspace_entry_t** out_entry);
HALA_EXPORT size_t hala_fem_foundation_document_count(void);
HALA_EXPORT const hala_fem_foundation_document_t* hala_fem_foundation_document_at(size_t index);
HALA_EXPORT const hala_fem_foundation_document_t* hala_fem_foundation_document_find(
    const char* identifier);
HALA_EXPORT hala_status_t hala_fem_load_foundation_document(
    const char* identifier,
    const char* root,
    const hala_fem_foundation_document_t** out_document);
HALA_EXPORT size_t hala_fem_foundation_stage_bundle_count(void);
HALA_EXPORT const hala_fem_foundation_stage_bundle_t* hala_fem_foundation_stage_bundle_at(
    size_t index);
HALA_EXPORT const hala_fem_foundation_stage_bundle_t* hala_fem_foundation_stage_bundle_find(
    const char* identifier);
HALA_EXPORT hala_status_t hala_fem_load_foundation_stage_bundle(
    const char* identifier,
    const char* root,
    const hala_fem_foundation_stage_bundle_t** out_bundle);

HALA_EXPORT size_t hala_fem_formal_object_count(void);
HALA_EXPORT const hala_fem_formal_object_t* hala_fem_formal_object_at(size_t index);
HALA_EXPORT const hala_fem_formal_object_t* hala_fem_formal_object_find(const char* object_id);

HALA_EXPORT size_t hala_fem_formal_asset_pack_count(void);
HALA_EXPORT const hala_fem_formal_asset_pack_t* hala_fem_formal_asset_pack_at(size_t index);
HALA_EXPORT const hala_fem_formal_asset_pack_t* hala_fem_formal_asset_pack_find(const char* pack_id);
HALA_EXPORT size_t hala_fem_formal_asset_pack_member_count(const char* pack_id);
HALA_EXPORT const char* hala_fem_formal_asset_pack_member_at(const char* pack_id, size_t index);

HALA_EXPORT size_t hala_fem_workflow_count(void);
HALA_EXPORT const hala_fem_workflow_contract_t* hala_fem_workflow_at(size_t index);
HALA_EXPORT const hala_fem_workflow_contract_t* hala_fem_workflow_find(const char* workflow_id);

HALA_EXPORT size_t hala_fem_acceptance_gate_count(void);
HALA_EXPORT const hala_fem_acceptance_gate_t* hala_fem_acceptance_gate_at(size_t index);
HALA_EXPORT const hala_fem_acceptance_gate_t* hala_fem_acceptance_gate_find(const char* gate_id);
HALA_EXPORT double hala_fem_acceptance_gate_observed_value(const char* gate_id);
HALA_EXPORT bool hala_fem_acceptance_gate_passes(const char* gate_id);
HALA_EXPORT bool hala_fem_foundation_freeze_ready(void);

HALA_EXPORT size_t hala_fem_task_sheet_count(void);
HALA_EXPORT const hala_fem_task_sheet_entry_t* hala_fem_task_sheet_at(size_t index);
HALA_EXPORT const hala_fem_task_sheet_entry_t* hala_fem_task_sheet_find(const char* task_id);

HALA_EXPORT size_t hala_fem_acceptance_case_count(void);
HALA_EXPORT const hala_fem_acceptance_case_t* hala_fem_acceptance_case_at(size_t index);
HALA_EXPORT const hala_fem_acceptance_case_t* hala_fem_acceptance_case_find(const char* case_id);
HALA_EXPORT const hala_fem_acceptance_report_t* hala_fem_acceptance_report_get(void);
HALA_EXPORT size_t hala_fem_acceptance_gate_evaluation_count(void);
HALA_EXPORT const hala_fem_gate_evaluation_t* hala_fem_acceptance_gate_evaluation_at(size_t index);
HALA_EXPORT const hala_fem_gate_evaluation_t* hala_fem_acceptance_gate_evaluation_find(
    const char* gate_id);

HALA_EXPORT size_t hala_fem_template_asset_count(void);
HALA_EXPORT const hala_fem_template_asset_t* hala_fem_template_asset_at(size_t index);
HALA_EXPORT const hala_fem_template_asset_t* hala_fem_template_asset_find(const char* template_id);

HALA_EXPORT size_t hala_fem_stage_deliverable_count(void);
HALA_EXPORT const hala_fem_stage_deliverable_t* hala_fem_stage_deliverable_at(size_t index);
HALA_EXPORT const hala_fem_stage_deliverable_t* hala_fem_stage_deliverable_find(
    const char* deliverable_id);
HALA_EXPORT const hala_fem_formal_asset_descriptor_t*
hala_fem_stage_deliverable_asset_descriptor_find(const char* deliverable_id);

HALA_EXPORT size_t hala_fem_external_bridge_count(void);
HALA_EXPORT const hala_fem_external_bridge_t* hala_fem_external_bridge_at(size_t index);
HALA_EXPORT const hala_fem_external_bridge_t* hala_fem_external_bridge_find(const char* bridge_id);

HALA_EXPORT size_t hala_fem_capability_promotion_rule_count(void);
HALA_EXPORT const hala_fem_capability_promotion_rule_t* hala_fem_capability_promotion_rule_at(size_t index);
HALA_EXPORT const hala_fem_capability_promotion_rule_t* hala_fem_capability_promotion_rule_find(
    const char* capability_id);

HALA_EXPORT size_t hala_fem_weak_form_object_count(void);
HALA_EXPORT const hala_fem_weak_form_object_t* hala_fem_weak_form_object_at(size_t index);
HALA_EXPORT const hala_fem_weak_form_object_t* hala_fem_weak_form_object_find(const char* object_id);
HALA_EXPORT hala_status_t hala_fem_load_weak_form_object(
    const char* identifier,
    const char* root,
    const hala_fem_weak_form_object_t** out_object);

HALA_EXPORT size_t hala_fem_variational_formulation_archive_count(void);
HALA_EXPORT const hala_fem_variational_formulation_archive_t* hala_fem_variational_formulation_archive_at(
    size_t index);
HALA_EXPORT const hala_fem_variational_formulation_archive_t* hala_fem_variational_formulation_archive_find(
    const char* archive_id);
HALA_EXPORT hala_status_t hala_fem_load_variational_formulation_archive(
    const char* identifier,
    const char* root,
    const hala_fem_variational_formulation_archive_t** out_archive);

HALA_EXPORT size_t hala_fem_constraint_record_count(void);
HALA_EXPORT const hala_fem_constraint_record_t* hala_fem_constraint_record_at(size_t index);
HALA_EXPORT const hala_fem_constraint_record_t* hala_fem_constraint_record_find(const char* record_id);
HALA_EXPORT hala_status_t hala_fem_load_constraint_records_for_sample(
    const char* identifier,
    const char* root,
    const hala_fem_constraint_record_t** out_records,
    size_t* out_count);
HALA_EXPORT hala_status_t hala_fem_load_constraint_record(
    const char* record_id,
    const char* root,
    const hala_fem_constraint_record_t** out_record);

HALA_EXPORT size_t hala_fem_interpretation_report_count(void);
HALA_EXPORT const hala_fem_interpretation_report_t* hala_fem_interpretation_report_at(size_t index);
HALA_EXPORT const hala_fem_interpretation_report_t* hala_fem_interpretation_report_find(
    const char* report_id);
HALA_EXPORT hala_status_t hala_fem_load_interpretation_report(
    const char* identifier,
    const char* root,
    const hala_fem_interpretation_report_t** out_report);

HALA_EXPORT size_t hala_fem_regression_sample_count(void);
HALA_EXPORT const hala_fem_regression_sample_t* hala_fem_regression_sample_at(size_t index);
HALA_EXPORT const hala_fem_regression_sample_t* hala_fem_regression_sample_find(
    const char* sample_identifier);
HALA_EXPORT hala_status_t hala_fem_load_regression_sample_pack(
    const char* identifier,
    const char* root,
    const hala_fem_regression_sample_t** out_sample);
HALA_EXPORT size_t hala_fem_result_object_pack_count(void);
HALA_EXPORT const hala_fem_result_object_pack_t* hala_fem_result_object_pack_at(size_t index);
HALA_EXPORT const hala_fem_result_object_pack_t* hala_fem_result_object_pack_find(
    const char* sample_or_pack_id);
HALA_EXPORT hala_status_t hala_fem_load_result_object_pack(
    const char* identifier,
    const char* root,
    const hala_fem_result_object_pack_t** out_pack);
HALA_EXPORT size_t hala_fem_assembly_solve_cache_pack_count(void);
HALA_EXPORT const hala_fem_assembly_solve_cache_pack_t* hala_fem_assembly_solve_cache_pack_at(
    size_t index);
HALA_EXPORT const hala_fem_assembly_solve_cache_pack_t* hala_fem_assembly_solve_cache_pack_find(
    const char* sample_or_pack_id);
HALA_EXPORT hala_status_t hala_fem_load_assembly_solve_cache_pack(
    const char* identifier,
    const char* root,
    const hala_fem_assembly_solve_cache_pack_t** out_pack);
HALA_EXPORT size_t hala_fem_acceptance_evaluation_count(void);
HALA_EXPORT const hala_fem_acceptance_evaluation_t* hala_fem_acceptance_evaluation_at(
    size_t index);
HALA_EXPORT const hala_fem_acceptance_evaluation_t* hala_fem_acceptance_evaluation_find(
    const char* case_id);

HALA_EXPORT size_t hala_fem_public_workflow_entry_count(void);
HALA_EXPORT const hala_fem_public_workflow_entry_t* hala_fem_public_workflow_entry_at(
    size_t index);
HALA_EXPORT const hala_fem_public_workflow_entry_t* hala_fem_public_workflow_entry_find(
    const char* identifier);
HALA_EXPORT hala_status_t hala_fem_load_public_workflow_entry(
    const char* identifier,
    const char* root,
    const hala_fem_public_workflow_entry_t** out_entry);
HALA_EXPORT bool hala_fem_public_workflow_ready_for_first_usable(const char* identifier);
HALA_EXPORT const hala_fem_first_usable_readiness_report_t* hala_fem_first_usable_readiness_report_get(
    void);
HALA_EXPORT const hala_fem_first_usable_readiness_report_t*
hala_fem_first_usable_readiness_report_find(const char* identifier);
HALA_EXPORT hala_status_t hala_fem_load_first_usable_readiness_report(
    const char* identifier,
    const char* root,
    const hala_fem_first_usable_readiness_report_t** out_report);
HALA_EXPORT hala_status_t hala_fem_confirm_weak_boundaries(
    const char* identifier,
    hala_fem_weak_boundary_confirmation_t* out_confirmation);
HALA_EXPORT bool hala_fem_weak_boundaries_confirmed(const char* identifier);
HALA_EXPORT size_t hala_fem_capability_promotion_status_count(void);
HALA_EXPORT const hala_fem_capability_promotion_status_t* hala_fem_capability_promotion_status_at(
    size_t index);
HALA_EXPORT const hala_fem_capability_promotion_status_t* hala_fem_capability_promotion_status_find(
    const char* capability_id);
HALA_EXPORT hala_status_t hala_fem_execute_public_workflow(
    const char* identifier,
    const char* root_directory,
    bool write_foundation_assets,
    hala_fem_public_workflow_run_t** out_run);
HALA_EXPORT void hala_fem_public_workflow_run_free(hala_fem_public_workflow_run_t* run);

HALA_EXPORT size_t hala_fem_constraint_record_count_for_sample(size_t sample_index);
HALA_EXPORT const hala_fem_constraint_record_t* hala_fem_constraint_record_for_sample_at(
    size_t sample_index,
    size_t constraint_index);

HALA_EXPORT const hala_fem_workspace_entry_t* hala_fem_workspace_entry_get(void);

#ifdef __cplusplus
}
#endif
