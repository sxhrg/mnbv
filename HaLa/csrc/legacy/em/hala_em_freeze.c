#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "hala_em_freeze.h"

#include <limits.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define HALA_EM_EPS0 8.8541878128e-12
#define HALA_EM_MU0 (4.0e-7 * M_PI)
#define HALA_EM_COUNT_OF(arr) ((int32_t)(sizeof(arr) / sizeof((arr)[0])))

static const uint32_t hala_em_required_workflows =
    HALA_EM_WORKFLOW_FIELD_MODELING |
    HALA_EM_WORKFLOW_ASSET_LOADING |
    HALA_EM_WORKFLOW_SOLVER_CONFIG;

typedef struct {
    uint32_t bit;
    const char* name;
} hala_em_named_flag_t;

static const uint32_t hala_em_known_capability_mask =
    HALA_EM_CAP_FORMAL_OBJECTS |
    HALA_EM_CAP_RESULT_PACKAGE |
    HALA_EM_CAP_SOLVER_CACHE |
    HALA_EM_CAP_REGRESSION_PACKAGE |
    HALA_EM_CAP_TEACHING_TEMPLATE |
    HALA_EM_CAP_HARMONIC_BRIDGE |
    HALA_EM_CAP_AVX2_CANDIDATE |
    HALA_EM_CAP_AVX512_CANDIDATE |
    HALA_EM_CAP_CUDA_CANDIDATE |
    HALA_EM_CAP_INTEGRATION_ENTRY;

static const hala_em_named_flag_t hala_em_workflow_flags[] = {
    { HALA_EM_WORKFLOW_FIELD_MODELING, "field_modeling" },
    { HALA_EM_WORKFLOW_ASSET_LOADING, "asset_loading" },
    { HALA_EM_WORKFLOW_SOLVER_CONFIG, "solver_config" }
};

static const hala_em_named_flag_t hala_em_capability_flags[] = {
    { HALA_EM_CAP_FORMAL_OBJECTS, "formal_objects" },
    { HALA_EM_CAP_RESULT_PACKAGE, "result_package" },
    { HALA_EM_CAP_SOLVER_CACHE, "solver_cache" },
    { HALA_EM_CAP_REGRESSION_PACKAGE, "regression_package" },
    { HALA_EM_CAP_TEACHING_TEMPLATE, "teaching_template" },
    { HALA_EM_CAP_HARMONIC_BRIDGE, "harmonic_bridge" },
    { HALA_EM_CAP_AVX2_CANDIDATE, "avx2_candidate" },
    { HALA_EM_CAP_AVX512_CANDIDATE, "avx512_candidate" },
    { HALA_EM_CAP_CUDA_CANDIDATE, "cuda_candidate" },
    { HALA_EM_CAP_INTEGRATION_ENTRY, "integration_entry" }
};

static const char* const hala_em_public_capabilities[] = {
    "formal_objects",
    "result_package",
    "regression_package",
    "teaching_template",
    "integration_entry"
};

static const char* const hala_em_internal_validation_capabilities[] = {
    "solver_cache",
    "harmonic_bridge",
    "avx2_candidate",
    "avx512_candidate",
    "cuda_candidate"
};

static const char* const hala_em_runtime_alignment_items[] = {
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core"
};

static const char* const hala_em_reference_profiles[] = {
    "hfss_workflow_reference",
    "cst_static_field_capability_threshold",
    "comsol_result_interpretation_threshold"
};

static const char* const hala_em_frozen_object_acceptance_gate_ids =
    "functional_completeness_gate,numerical_stability_gate,performance_ceiling_gate";

static const char* const hala_em_documentation_assets[] = {
    "foundation_docs/em_static_freeze_packet",
    "templates/em_parallel_plate_teaching_sample",
    "research_samples/em_wire_bias_harmonic_bridge"
};

static const hala_em_capability_descriptor_t hala_em_capability_descriptors[] = {
    {
        "formal_objects",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE,
        HALA_EM_STAGE_FIRST_BATCH_USABLE,
        "formal_objects_pass_long_regression_and_workspace_routing",
        HALA_EM_WORKFLOW_FIELD_MODELING |
            HALA_EM_WORKFLOW_ASSET_LOADING |
            HALA_EM_WORKFLOW_SOLVER_CONFIG
    },
    {
        "result_package",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE,
        HALA_EM_STAGE_FIRST_BATCH_USABLE,
        "result_package_routes_into_workspace_scheduler_project_without_ad_hoc_export",
        HALA_EM_WORKFLOW_FIELD_MODELING |
            HALA_EM_WORKFLOW_ASSET_LOADING |
            HALA_EM_WORKFLOW_SOLVER_CONFIG
    },
    {
        "regression_package",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE,
        HALA_EM_STAGE_FIRST_BATCH_USABLE,
        "regression_package_keeps_functional_stability_and_performance_pass",
        HALA_EM_WORKFLOW_FIELD_MODELING |
            HALA_EM_WORKFLOW_ASSET_LOADING |
            HALA_EM_WORKFLOW_SOLVER_CONFIG
    },
    {
        "teaching_template",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE,
        HALA_EM_STAGE_FIRST_BATCH_USABLE,
        "teaching_template_stays_public_after_long_regression",
        HALA_EM_WORKFLOW_FIELD_MODELING |
            HALA_EM_WORKFLOW_ASSET_LOADING |
            HALA_EM_WORKFLOW_SOLVER_CONFIG
    },
    {
        "integration_entry",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE,
        HALA_EM_STAGE_FIRST_BATCH_USABLE,
        "integration_routes_remain_stable_in_desktop_scheduler_and_project_space",
        HALA_EM_WORKFLOW_FIELD_MODELING |
            HALA_EM_WORKFLOW_ASSET_LOADING |
            HALA_EM_WORKFLOW_SOLVER_CONFIG
    },
    {
        "solver_cache",
        HALA_EM_CAPABILITY_INTERNAL_ONLY,
        HALA_EM_STAGE_FIRST_BATCH_USABLE,
        "solver_cache_promotes_after_shared_runtime_and_cache_contracts_stay_stable",
        HALA_EM_WORKFLOW_ASSET_LOADING |
            HALA_EM_WORKFLOW_SOLVER_CONFIG
    },
    {
        "harmonic_bridge",
        HALA_EM_CAPABILITY_INTERNAL_ONLY,
        HALA_EM_STAGE_FIRST_BATCH_USABLE,
        "replace_reference_bridge_before_public_harmonic_entry",
        HALA_EM_WORKFLOW_FIELD_MODELING |
            HALA_EM_WORKFLOW_ASSET_LOADING |
            HALA_EM_WORKFLOW_SOLVER_CONFIG
    },
    {
        "avx2_candidate",
        HALA_EM_CAPABILITY_INTERNAL_ONLY,
        HALA_EM_STAGE_PERFORMANCE_CLOSURE,
        "promote_only_if_measured_user_experience_gain_on_static_batches",
        HALA_EM_WORKFLOW_SOLVER_CONFIG
    },
    {
        "avx512_candidate",
        HALA_EM_CAPABILITY_INTERNAL_ONLY,
        HALA_EM_STAGE_PERFORMANCE_CLOSURE,
        "promote_only_if_high_frequency_mesh_batches_gain_visible_throughput",
        HALA_EM_WORKFLOW_SOLVER_CONFIG
    },
    {
        "cuda_candidate",
        HALA_EM_CAPABILITY_INTERNAL_ONLY,
        HALA_EM_STAGE_PERFORMANCE_CLOSURE,
        "promote_only_if_field_update_and_postprocess_batches_gain_visible_throughput",
        HALA_EM_WORKFLOW_SOLVER_CONFIG
    }
};

static const hala_em_formal_object_contract_t hala_em_formal_objects[] = {
    {
        HALA_EM_OBJECT_FIELD,
        "field_object",
        "electrostatic_magnetostatic_field_object",
        "electromagnetics_optics_result_object_pack/field_object",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE,
        HALA_EM_WORKFLOW_FIELD_MODELING |
            HALA_EM_WORKFLOW_ASSET_LOADING |
            HALA_EM_WORKFLOW_SOLVER_CONFIG
    },
    {
        HALA_EM_OBJECT_BOUNDARY_TABLE,
        "boundary_excitation_table",
        "boundary_excitation_table",
        "field_update_and_solver_cache_pack/boundary_excitation_table",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE,
        HALA_EM_WORKFLOW_FIELD_MODELING |
            HALA_EM_WORKFLOW_ASSET_LOADING |
            HALA_EM_WORKFLOW_SOLVER_CONFIG
    },
    {
        HALA_EM_OBJECT_POTENTIAL_RECORD,
        "potential_record",
        "potential_record",
        "field_update_and_solver_cache_pack/potential_record",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE,
        HALA_EM_WORKFLOW_ASSET_LOADING |
            HALA_EM_WORKFLOW_SOLVER_CONFIG
    },
    {
        HALA_EM_OBJECT_INTERPRETATION_REPORT,
        "interpretation_report",
        "interpretation_report",
        "electromagnetics_optics_result_object_pack/interpretation_report",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE,
        HALA_EM_WORKFLOW_FIELD_MODELING |
            HALA_EM_WORKFLOW_ASSET_LOADING |
            HALA_EM_WORKFLOW_SOLVER_CONFIG
    }
};

static const hala_em_object_semantics_contract_t hala_em_object_semantics_contracts[] = {
    {
        "em.field_object.freeze",
        HALA_EM_OBJECT_FIELD,
        "field_object",
        "field_object stays the stable external object id while runtime instances keep em.<scenario>.field naming",
        "schema_id=18 and version=1.0.0 remain frozen until an explicit migration packet is published",
        "coordinates values magnitudes connectivity geometry_asset_id material_asset_id solver_config_id phase reference_scale and frequency_hz define the frozen parameter scope",
        "field vectors magnitudes and geometry linkage must remain interpretable inside hala-owned result objects without ad hoc exports",
        "em.result_object_pack",
        "em.regression_sample_pack",
        "",
        "",
        "hala.em.project_result_entry",
        hala_em_frozen_object_acceptance_gate_ids,
        "runtime.error_model+memory.object_pool+array.tensor_sparse_container+numeric.special_function_core",
        "doc02://foundation/em_field_object_semantics",
        "hfss_workflow_reference",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE
    },
    {
        "em.boundary_excitation_table.freeze",
        HALA_EM_OBJECT_BOUNDARY_TABLE,
        "boundary_excitation_table",
        "boundary_excitation_table stays the stable external object id while runtime instances keep em.<scenario>.boundary naming",
        "schema_id=18 and version=1.0.0 remain frozen until an explicit migration packet is published",
        "target_ids boundary_kinds amplitudes directions priorities enabled and phase define the frozen parameter scope",
        "boundary intent must remain reconstructable from the hala-owned solver cache and regression packs without private side files",
        "em.solver_cache_pack",
        "em.regression_sample_pack",
        "",
        "",
        "",
        hala_em_frozen_object_acceptance_gate_ids,
        "runtime.error_model+memory.object_pool+array.tensor_sparse_container",
        "doc02://foundation/em_boundary_excitation_table_semantics",
        "cst_static_field_capability_threshold",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE
    },
    {
        "em.potential_record.freeze",
        HALA_EM_OBJECT_POTENTIAL_RECORD,
        "potential_record",
        "potential_record stays the stable external object id while runtime instances keep em.<scenario>.potential naming",
        "schema_id=18 and version=1.0.0 remain frozen until an explicit migration packet is published",
        "sample_ids scalar_potential vector_potential residual_history reference_level stored_energy max_residual and gauge_name define the frozen parameter scope",
        "potential gauge residual and stored-energy wording must remain comparable across hala-owned cache objects and regression samples",
        "em.solver_cache_pack",
        "em.regression_sample_pack",
        "",
        "hala.em.scheduler_cache_entry",
        "",
        hala_em_frozen_object_acceptance_gate_ids,
        "runtime.error_model+memory.object_pool+array.tensor_sparse_container+numeric.special_function_core",
        "doc02://foundation/em_potential_record_semantics",
        "comsol_result_interpretation_threshold",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE
    },
    {
        "em.interpretation_report.freeze",
        HALA_EM_OBJECT_INTERPRETATION_REPORT,
        "interpretation_report",
        "interpretation_report stays the stable external object id while runtime instances keep em.<scenario>.report naming",
        "schema_id=18 and version=1.0.0 remain frozen until an explicit migration packet is published",
        "summary explanation acceptance scores diagnostic snapshot performance metrics capability contract and integration entry define the frozen parameter scope",
        "the report remains the formal explanation surface for algorithm engineers and application researchers inside the hala desktop workspace",
        "em.result_object_pack",
        "em.regression_sample_pack",
        "hala.em.desktop_workspace_entry",
        "",
        "",
        hala_em_frozen_object_acceptance_gate_ids,
        "runtime.error_model+runtime.diagnostic_tags+numeric.special_function_core",
        "doc02://foundation/em_interpretation_report_semantics",
        "comsol_result_interpretation_threshold",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE
    }
};

static const hala_em_workflow_contract_t hala_em_workflow_contracts[] = {
    {
        HALA_EM_WORKFLOW_FIELD_MODELING,
        "field_modeling_and_physical_boundary_confirmation",
        "field_modeling_and_physical_boundary_confirmation",
        "field_object,boundary_excitation_table,interpretation_report",
        "field_object,interpretation_report",
        "runtime.error_model+array.tensor_sparse_container",
        "hfss_workflow_reference",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE
    },
    {
        HALA_EM_WORKFLOW_ASSET_LOADING,
        "geometry_material_and_excitation_asset_loading",
        "geometry_material_and_excitation_asset_loading",
        "field_object,boundary_excitation_table,potential_record",
        "boundary_excitation_table,potential_record",
        "memory.object_pool+array.tensor_sparse_container",
        "cst_static_field_capability_threshold",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE
    },
    {
        HALA_EM_WORKFLOW_SOLVER_CONFIG,
        "discretization_strategy_and_solver_configuration",
        "discretization_strategy_and_solver_configuration",
        "field_object,potential_record,interpretation_report",
        "potential_record,interpretation_report",
        "numeric.special_function_core+runtime.diagnostic_tags",
        "comsol_result_interpretation_threshold",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE
    }
};

static const hala_em_acceptance_gate_contract_t hala_em_acceptance_gate_contracts[] = {
    {
        "functional_completeness_gate",
        HALA_EM_GATE_FUNCTIONAL_COMPLETENESS,
        "completeness_score",
        ">=",
        1.0,
        "ratio",
        "standard_cases/foundation_freeze_functional_regression"
    },
    {
        "numerical_stability_gate",
        HALA_EM_GATE_NUMERICAL_STABILITY,
        "relative_linf_error",
        "<=",
        1.0e-12,
        "relative_linf",
        "standard_cases/foundation_freeze_numerical_regression"
    },
    {
        "performance_ceiling_gate",
        HALA_EM_GATE_PERFORMANCE_CEILING,
        "runtime_and_workspace_ratio",
        "<=",
        1.0,
        "ratio",
        "performance_baselines/em_static_freeze"
    }
};

static const hala_em_diagnostic_tag_t hala_em_diagnostic_tags[] = {
    {
        "em.freeze.functionality_pass",
        HALA_OK,
        HALA_WARN_INFO,
        "functional completeness gate passed"
    },
    {
        "em.freeze.workflow_gap",
        HALA_EM_STATUS_WORKFLOW_GAP,
        HALA_WARN_MEDIUM,
        "required workflow coverage is incomplete"
    },
    {
        "em.freeze.integration_gap",
        HALA_EM_STATUS_INTEGRATION_GAP,
        HALA_WARN_MEDIUM,
        "desktop workspace scheduler or project entry is incomplete"
    },
    {
        "em.freeze.numerical_drift",
        HALA_EM_STATUS_NUMERICAL_DRIFT,
        HALA_WARN_HIGH,
        "relative Linf error exceeds the freeze gate"
    },
    {
        "em.freeze.performance_ceiling_exceeded",
        HALA_EM_STATUS_PERFORMANCE_FAIL,
        HALA_WARN_MEDIUM,
        "runtime or workspace ceiling exceeds the freeze budget"
    },
    {
        "em.freeze.bridge_active",
        HALA_EM_STATUS_INTERNAL_ONLY,
        HALA_WARN_LOW,
        "harmonic bridge remains behind a temporary reference bridge"
    },
    {
        "em.freeze.internal_only",
        HALA_EM_STATUS_INTERNAL_ONLY,
        HALA_WARN_LOW,
        "capability remains internal during the freeze stage"
    },
    {
        "em.freeze.reclaim.runtime_ready",
        HALA_OK,
        HALA_WARN_INFO,
        "runtime error semantics are reclaimed into the shared runtime foundation"
    },
    {
        "em.freeze.reclaim.diagnostic_ready",
        HALA_OK,
        HALA_WARN_INFO,
        "diagnostic tags are reclaimed into the shared runtime foundation"
    },
    {
        "em.freeze.reclaim.memory_ready",
        HALA_OK,
        HALA_WARN_INFO,
        "intermediate caches remain on the shared allocator and object pool contract"
    },
    {
        "em.freeze.reclaim.container_ready",
        HALA_OK,
        HALA_WARN_INFO,
        "field and boundary arrays remain on the shared tensor and sparse container contract"
    },
    {
        "em.freeze.reclaim.numeric_ready",
        HALA_OK,
        HALA_WARN_INFO,
        "numeric baselines are reclaimed into the shared numeric and special-function core"
    },
    {
        "em.freeze.deliverables_complete",
        HALA_OK,
        HALA_WARN_INFO,
        "foundation freeze deliverables cover functionality performance diagnostics documentation templates and samples"
    },
    {
        "em.freeze.reclaim_gap",
        HALA_EM_STATUS_RECLAIM_GAP,
        HALA_WARN_MEDIUM,
        "shared foundation reclaim points are incomplete"
    },
    {
        "em.freeze.deliverable_gap",
        HALA_EM_STATUS_DELIVERABLE_GAP,
        HALA_WARN_MEDIUM,
        "foundation freeze deliverables are incomplete"
    }
};

static const hala_em_external_bridge_t hala_em_external_bridges[] = {
    {
        "hfss_workflow_reference_bridge",
        "hfss",
        "workflow_organization_and_migration_checklist_only_during_foundation_freeze",
        HALA_EM_CAPABILITY_INTERNAL_ONLY,
        "replace_with_self_developed_static_field_and_harmonic_entry_before_first_usable_stage",
        "formal_objects_and_packages_cover_public_workflows_without_external_bridge_or_ad_hoc_scripts"
    },
    {
        "cst_static_field_capability_threshold_bridge",
        "cst_studio_suite",
        "capability_threshold_template_bar_and_hardware_screening_only_during_foundation_freeze",
        HALA_EM_CAPABILITY_INTERNAL_ONLY,
        "move_retained_thresholds_into_hala_owned_templates_and_performance_baselines_before_cross_module_coordination",
        "public_templates_and_hardware_lanes_are_evaluated_from_hala_owned_assets_without_cst_projects"
    },
    {
        "comsol_result_interpretation_bridge",
        "comsol_rf",
        "result_explanation_threshold_and_research_reproduction_review_only_during_foundation_freeze",
        HALA_EM_CAPABILITY_INTERNAL_ONLY,
        "freeze_hala_owned_interpretation_reports_and_regression_samples_before_public_harmonic_entry",
        "reports_and_research_reproduction_samples_are_approved_from_hala_owned_result_objects_without_comsol_studies"
    }
};

static const hala_em_relationship_contract_t hala_em_relationship_contracts[] = {
    {
        "workflow_field_modeling_and_boundary_confirmation",
        "field_modeling_and_physical_boundary_confirmation",
        "direct_workflow_service",
        "field_object_and_boundary_excitation_table_are_frozen_as_formal_inputs_for_field_modeling_and_boundary_confirmation",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE,
        "foundation_docs/em_static_freeze_packet#workflows"
    },
    {
        "workflow_geometry_material_and_excitation_loading",
        "geometry_material_and_excitation_asset_loading",
        "direct_workflow_service",
        "field_object_boundary_excitation_table_and_potential_record_route_through_geometry_material_and_excitation_asset_loading_without_ad_hoc_scripts",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE,
        "foundation_docs/em_static_freeze_packet#workflows"
    },
    {
        "workflow_discretization_and_solver_configuration",
        "discretization_strategy_and_solver_configuration",
        "direct_workflow_service",
        "potential_record_and_interpretation_report_anchor_discretization_strategy_and_solver_configuration_in_the_mainline_static_field_workflow",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE,
        "foundation_docs/em_static_freeze_packet#workflows"
    },
    {
        "shared_runtime_and_error_model",
        "unified_runtime_and_error_model",
        "shared_foundation_alignment",
        "all_em_status_codes_diagnostics_and_reported_gate_failures_reuse_the_unified_runtime_error_model_and_diagnostic_tag_vocabulary",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE,
        "runtime.error_model"
    },
    {
        "shared_memory_allocator_and_object_pool",
        "unified_memory_allocator_and_object_pool",
        "shared_foundation_alignment",
        "field_update_caches_residual_history_and_package_manifests_stay_inside_the_shared_allocator_and_object_pool_contract",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE,
        "memory.object_pool"
    },
    {
        "shared_array_tensor_and_sparse_container",
        "array_tensor_and_sparse_container",
        "shared_foundation_alignment",
        "field_samples_boundary_tables_and_connectivity_do_not_bypass_the_shared_array_tensor_and_sparse_container_exit",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE,
        "array.tensor_sparse_container"
    },
    {
        "shared_numeric_and_special_function_core",
        "numeric_and_special_function_core",
        "shared_foundation_alignment",
        "reference_solutions_residual_checks_and_harmonic_bridge_thresholds_reuse_the_shared_numeric_and_special_function_core",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE,
        "numeric.special_function_core"
    },
    {
        "reference_hfss",
        "hfss_workflow_reference",
        "workflow_reference_only",
        "hfss_only_informs_workflow_organization_migration_review_and_acceptance_wording_and_never_becomes_a_runtime_dependency",
        HALA_EM_CAPABILITY_INTERNAL_ONLY,
        "hfss_workflow_reference"
    },
    {
        "reference_cst_static_field_threshold",
        "cst_static_field_capability_threshold",
        "capability_threshold_reference_only",
        "cst_only_sets_static_field_capability_template_and_hardware_thresholds_and_never_becomes_the_default_implementation_body",
        HALA_EM_CAPABILITY_INTERNAL_ONLY,
        "cst_static_field_capability_threshold"
    },
    {
        "reference_comsol_result_interpretation",
        "comsol_result_interpretation_threshold",
        "result_interpretation_reference_only",
        "comsol_only_sets_result_interpretation_thresholds_and_research_reproduction_review_bars_and_never_becomes_the_default_runtime_path",
        HALA_EM_CAPABILITY_INTERNAL_ONLY,
        "comsol_result_interpretation_threshold"
    }
};

static const hala_em_reclaim_point_t hala_em_reclaim_points[] = {
    {
        "runtime_error_model",
        "runtime.error_model",
        "field_object,boundary_excitation_table,potential_record,interpretation_report share unified error semantics",
        "field_object,interpretation_report,standard_cases/em_parallel_plate_reference",
        "doc02://foundation/runtime_error_model",
        "em.freeze.reclaim.runtime_ready"
    },
    {
        "runtime_diagnostic_tags",
        "runtime.diagnostic_tags",
        "workflow gap integration gap numerical drift bridge scope and performance labels stay on unified diagnostics",
        "interpretation_report,foundation_docs/em_static_freeze_packet,standard_cases/em_wire_bias_reference",
        "doc02://foundation/runtime_diagnostic_tags",
        "em.freeze.reclaim.diagnostic_ready"
    },
    {
        "allocator_object_pool",
        "memory.object_pool",
        "field update caches residual history package manifests and staging buffers stay on the shared pool",
        "field_update_and_solver_cache_pack/boundary_excitation_table,field_update_and_solver_cache_pack/potential_record",
        "doc02://foundation/object_pool_contract",
        "em.freeze.reclaim.memory_ready"
    },
    {
        "tensor_sparse_container",
        "array.tensor_sparse_container",
        "coordinates values magnitudes connectivity and boundary tables stay on the shared tensor and sparse containers",
        "electromagnetics_optics_result_object_pack/field_object,field_update_and_solver_cache_pack/boundary_excitation_table",
        "doc02://foundation/tensor_sparse_contract",
        "em.freeze.reclaim.container_ready"
    },
    {
        "numeric_special_core",
        "numeric.special_function_core",
        "static-field reference solutions residual checks and harmonic bridge baselines escalate into the shared numeric core",
        "standard_cases/em_parallel_plate_reference,standard_cases/em_wire_bias_reference,research_samples/em_wire_bias_harmonic_bridge",
        "doc02://foundation/numeric_special_core",
        "em.freeze.reclaim.numeric_ready"
    }
};

static const hala_em_asset_pack_contract_t hala_em_asset_pack_contracts[] = {
    {
        "em.result_object_pack",
        HALA_EM_PACKAGE_RESULT_OBJECT,
        "electromagnetics_optics_result_object_pack",
        "field_object,interpretation_report",
        HALA_EM_WORKFLOW_FIELD_MODELING |
            HALA_EM_WORKFLOW_ASSET_LOADING |
            HALA_EM_WORKFLOW_SOLVER_CONFIG,
        "desktop_shell.workspace,project_engineering_space",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE,
        1
    },
    {
        "em.solver_cache_pack",
        HALA_EM_PACKAGE_SOLVER_CACHE,
        "field_update_and_solver_cache_pack",
        "boundary_excitation_table,potential_record",
        HALA_EM_WORKFLOW_ASSET_LOADING |
            HALA_EM_WORKFLOW_SOLVER_CONFIG,
        "task_scheduler",
        HALA_EM_CAPABILITY_INTERNAL_ONLY,
        1
    },
    {
        "em.regression_sample_pack",
        HALA_EM_PACKAGE_REGRESSION_SAMPLE,
        "standard_problem_and_regression_sample_pack",
        "field_object,boundary_excitation_table,potential_record,interpretation_report",
        HALA_EM_WORKFLOW_FIELD_MODELING |
            HALA_EM_WORKFLOW_ASSET_LOADING |
            HALA_EM_WORKFLOW_SOLVER_CONFIG,
        "desktop_shell.workspace,task_scheduler,project_engineering_space",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE,
        1
    }
};

static const hala_em_stage_deliverable_t hala_em_stage_deliverables[] = {
    {
        "formal_objects_contract_bundle",
        "functionality",
        "foundation_docs/em_static_freeze_packet#formal_objects",
        "field_modeling_and_physical_boundary_confirmation",
        "freeze field_object boundary_excitation_table potential_record interpretation_report naming version semantics parameter scope and result explanation",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE,
        0,
        "em.freeze.deliverables_complete"
    },
    {
        "performance_budget_bundle",
        "performance",
        "performance_baselines/em_static_freeze",
        "discretization_strategy_and_solver_configuration",
        "freeze prepare solve postprocess and workspace ceilings before avx2 avx512 or cuda promotion",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE,
        0,
        "em.freeze.deliverables_complete"
    },
    {
        "diagnostic_contract_bundle",
        "diagnostics",
        "foundation_docs/em_static_freeze_packet#diagnostics",
        "field_modeling_and_physical_boundary_confirmation",
        "reuse unified runtime error model and unified diagnostic tags without topic-private exception semantics",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE,
        0,
        "em.freeze.reclaim.diagnostic_ready"
    },
    {
        "foundation_documentation_bundle",
        "documentation",
        "foundation_docs/em_static_freeze_packet",
        "geometry_material_and_excitation_asset_loading",
        "freeze public commitments internal validation scope hfss reference bridge replacement plan and exit condition",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE,
        0,
        "em.freeze.deliverables_complete"
    },
    {
        "parallel_plate_teaching_template_bundle",
        "template",
        "teaching_samples/em_parallel_plate_teaching",
        "field_modeling_and_physical_boundary_confirmation",
        "publish the teaching template as a stable workspace scheduler and project-space entry",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE,
        1,
        "em.freeze.functionality_pass"
    },
    {
        "parallel_plate_public_sample_bundle",
        "public_sample",
        "standard_cases/em_parallel_plate_reference",
        "discretization_strategy_and_solver_configuration",
        "public acceptance sample must pass functionality numerical stability and performance long regression",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE,
        1,
        "em.freeze.functionality_pass"
    },
    {
        "wire_bias_internal_sample_bundle",
        "internal_sample",
        "standard_cases/em_wire_bias_reference",
        "geometry_material_and_excitation_asset_loading",
        "internal harmonic bridge sample records bridge scope replacement plan and exit condition until the self-owned entry replaces the bridge",
        HALA_EM_CAPABILITY_INTERNAL_ONLY,
        0,
        "em.freeze.bridge_active"
    }
};

static const hala_em_template_asset_t hala_em_template_assets[] = {
    {
        "em.parallel_plate.teaching_template",
        HALA_EM_SCENARIO_TEACHING_SAMPLE,
        HALA_EM_WORKFLOW_FIELD_MODELING |
            HALA_EM_WORKFLOW_ASSET_LOADING |
            HALA_EM_WORKFLOW_SOLVER_CONFIG,
        "teaching_samples/em_parallel_plate_teaching",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE,
        "hfss_workflow_reference",
        "templates/em_parallel_plate_teaching_sample"
    },
    {
        "em.wire_bias.harmonic_template",
        HALA_EM_SCENARIO_HARMONIC_BRIDGE,
        HALA_EM_WORKFLOW_FIELD_MODELING |
            HALA_EM_WORKFLOW_ASSET_LOADING |
            HALA_EM_WORKFLOW_SOLVER_CONFIG,
        "research_samples/em_wire_bias_harmonic_bridge",
        HALA_EM_CAPABILITY_INTERNAL_ONLY,
        "comsol_result_interpretation_threshold",
        "research_samples/em_wire_bias_harmonic_bridge"
    }
};

static const hala_em_acceptance_case_desc_t hala_em_acceptance_case_descs[] = {
    {
        "em.parallel_plate.reference",
        HALA_EM_SCENARIO_TEACHING_SAMPLE,
        HALA_EM_WORKFLOW_FIELD_MODELING |
            HALA_EM_WORKFLOW_ASSET_LOADING |
            HALA_EM_WORKFLOW_SOLVER_CONFIG,
        "standard_cases/em_parallel_plate_reference",
        "hfss_workflow_reference",
        "templates/em_parallel_plate_teaching_sample",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE,
        1
    },
    {
        "em.wire_bias.reference",
        HALA_EM_SCENARIO_HARMONIC_BRIDGE,
        HALA_EM_WORKFLOW_FIELD_MODELING |
            HALA_EM_WORKFLOW_ASSET_LOADING |
            HALA_EM_WORKFLOW_SOLVER_CONFIG,
        "standard_cases/em_wire_bias_reference",
        "comsol_result_interpretation_threshold",
        "research_samples/em_wire_bias_harmonic_bridge",
        HALA_EM_CAPABILITY_INTERNAL_ONLY,
        0
    }
};

static const hala_em_integration_route_t hala_em_integration_routes[] = {
    {
        "hala.em.desktop_workspace_entry",
        "desktop_shell.workspace",
        "interpretation_report",
        "electromagnetics_optics_result_object_pack/interpretation_report"
    },
    {
        "hala.em.scheduler_cache_entry",
        "task_scheduler",
        "potential_record",
        "field_update_and_solver_cache_pack/potential_record"
    },
    {
        "hala.em.project_result_entry",
        "project_engineering_space",
        "field_object",
        "electromagnetics_optics_result_object_pack/field_object"
    }
};

static const hala_em_hardware_lane_t hala_em_hardware_lanes[] = {
    {
        "avx2_static_batch_lane",
        HALA_EM_CAP_AVX2_CANDIDATE,
        HALA_EM_CAPABILITY_INTERNAL_ONLY,
        "static_and_harmonic_field_batch_path",
        "promote_only_after_user_visible_speedup_over_scalar_baseline"
    },
    {
        "avx512_mesh_update_lane",
        HALA_EM_CAP_AVX512_CANDIDATE,
        HALA_EM_CAPABILITY_INTERNAL_ONLY,
        "high_frequency_mesh_and_field_update_batch_path",
        "promote_only_after_high_frequency_mesh_batches_gain_visible_throughput"
    },
    {
        "cuda_postprocess_lane",
        HALA_EM_CAP_CUDA_CANDIDATE,
        HALA_EM_CAPABILITY_INTERNAL_ONLY,
        "field_update_and_postprocess_batch_path",
        "promote_only_after_field_update_and_postprocess_batches_gain_visible_throughput"
    }
};

static const char* const hala_em_promotion_foundation_gate_ids[] = {
    "functional_completeness_gate",
    "numerical_stability_gate",
    "performance_ceiling_gate"
};

static const char* const hala_em_promotion_foundation_deliverables[] = {
    "formal_objects_contract_bundle",
    "performance_budget_bundle",
    "diagnostic_contract_bundle",
    "foundation_documentation_bundle",
    "parallel_plate_teaching_template_bundle",
    "parallel_plate_public_sample_bundle"
};

static const char* const hala_em_promotion_foundation_reclaims[] = {
    "runtime_error_model",
    "runtime_diagnostic_tags",
    "allocator_object_pool",
    "tensor_sparse_container",
    "numeric_special_core"
};

static const char* const hala_em_promotion_foundation_bridges[] = {
    "hfss_workflow_reference_bridge",
    "cst_static_field_capability_threshold_bridge",
    "comsol_result_interpretation_bridge"
};

static const char* const hala_em_promotion_first_capabilities[] = {
    "formal_objects",
    "result_package",
    "regression_package",
    "teaching_template",
    "integration_entry"
};

static const char* const hala_em_promotion_cross_gate_ids[] = {
    "functional_completeness_gate",
    "numerical_stability_gate"
};

static const char* const hala_em_promotion_cross_deliverables[] = {
    "formal_objects_contract_bundle",
    "diagnostic_contract_bundle",
    "foundation_documentation_bundle",
    "wire_bias_internal_sample_bundle"
};

static const char* const hala_em_promotion_cross_reclaims[] = {
    "runtime_error_model",
    "allocator_object_pool",
    "tensor_sparse_container"
};

static const char* const hala_em_promotion_cross_bridges[] = {
    "hfss_workflow_reference_bridge",
    "cst_static_field_capability_threshold_bridge",
    "comsol_result_interpretation_bridge"
};

static const char* const hala_em_promotion_cross_capabilities[] = {
    "solver_cache",
    "harmonic_bridge"
};

static const char* const hala_em_promotion_performance_gate_ids[] = {
    "performance_ceiling_gate"
};

static const char* const hala_em_promotion_performance_deliverables[] = {
    "performance_budget_bundle",
    "diagnostic_contract_bundle"
};

static const char* const hala_em_promotion_performance_reclaims[] = {
    "allocator_object_pool",
    "tensor_sparse_container",
    "numeric_special_core"
};

static const char* const hala_em_promotion_performance_bridges[] = {
    "cst_static_field_capability_threshold_bridge",
    "comsol_result_interpretation_bridge"
};

static const char* const hala_em_promotion_performance_capabilities[] = {
    "avx2_candidate",
    "avx512_candidate",
    "cuda_candidate"
};

static const hala_em_promotion_rule_t hala_em_promotion_rules[] = {
    {
        "foundation_freeze_to_first_batch_usable",
        HALA_EM_STAGE_FOUNDATION_FREEZE,
        HALA_EM_STAGE_FIRST_BATCH_USABLE,
        hala_em_promotion_foundation_gate_ids,
        HALA_EM_COUNT_OF(hala_em_promotion_foundation_gate_ids),
        hala_em_promotion_foundation_deliverables,
        HALA_EM_COUNT_OF(hala_em_promotion_foundation_deliverables),
        hala_em_promotion_foundation_reclaims,
        HALA_EM_COUNT_OF(hala_em_promotion_foundation_reclaims),
        hala_em_promotion_foundation_bridges,
        HALA_EM_COUNT_OF(hala_em_promotion_foundation_bridges),
        hala_em_promotion_first_capabilities,
        HALA_EM_COUNT_OF(hala_em_promotion_first_capabilities),
        "foundation_freeze_only_promotes_when_the_four_frozen_objects_the_public_teaching_sample_and_the_shared_foundation_reclaim_points_are_all_locked_inside_hala_owned_assets"
    },
    {
        "first_batch_usable_to_cross_module_coordination",
        HALA_EM_STAGE_FIRST_BATCH_USABLE,
        HALA_EM_STAGE_CROSS_MODULE_COORDINATION,
        hala_em_promotion_cross_gate_ids,
        HALA_EM_COUNT_OF(hala_em_promotion_cross_gate_ids),
        hala_em_promotion_cross_deliverables,
        HALA_EM_COUNT_OF(hala_em_promotion_cross_deliverables),
        hala_em_promotion_cross_reclaims,
        HALA_EM_COUNT_OF(hala_em_promotion_cross_reclaims),
        hala_em_promotion_cross_bridges,
        HALA_EM_COUNT_OF(hala_em_promotion_cross_bridges),
        hala_em_promotion_cross_capabilities,
        HALA_EM_COUNT_OF(hala_em_promotion_cross_capabilities),
        "cross_module_coordination_starts_only_after_solver_cache_routing_and_the_harmonic_bridge_exit_plan_are_validated_across_workspace_scheduler_and_project_assets"
    },
    {
        "cross_module_coordination_to_performance_closure",
        HALA_EM_STAGE_CROSS_MODULE_COORDINATION,
        HALA_EM_STAGE_PERFORMANCE_CLOSURE,
        hala_em_promotion_performance_gate_ids,
        HALA_EM_COUNT_OF(hala_em_promotion_performance_gate_ids),
        hala_em_promotion_performance_deliverables,
        HALA_EM_COUNT_OF(hala_em_promotion_performance_deliverables),
        hala_em_promotion_performance_reclaims,
        HALA_EM_COUNT_OF(hala_em_promotion_performance_reclaims),
        hala_em_promotion_performance_bridges,
        HALA_EM_COUNT_OF(hala_em_promotion_performance_bridges),
        hala_em_promotion_performance_capabilities,
        HALA_EM_COUNT_OF(hala_em_promotion_performance_capabilities),
        "hardware_lanes_only_move_toward_performance_closure_after_shared_cache_and_numeric_paths_are_stable_and_the_retained_thresholds_no_longer_depend_on_external_project_assets"
    }
};

static const hala_em_foundation_readiness_t hala_em_foundation_readiness_data = {
    HALA_EM_STAGE_FOUNDATION_FREEZE,
    HALA_EM_STAGE_FIRST_BATCH_USABLE,
    1.0,
    1.0,
    1.0,
    1.0,
    1.0,
    1.0,
    1.0,
    1.0,
    1.0e-12,
    1.0,
    1,
    1,
    1,
    1,
    1,
    1,
    1,
    1,
    1,
    NULL,
    0
};

static const hala_em_bridge_plan_t hala_em_external_bridge_plan = {
    1,
    "hfss_workflow_reference_bridge",
    "hfss_reference+cst_comsol_threshold",
    "replace_with_self_developed_static_field_and_harmonic_entry_before_first_usable_stage",
    "formal_objects_and_packages_cover_public_workflows_without_external_bridge_or_ad_hoc_scripts"
};

static const hala_em_foundation_packet_t hala_em_foundation_packet_data = {
    "P1-EM-STATIC-FREEZE-018",
    HALA_EM_STAGE_FOUNDATION_FREEZE,
    "hala.em.static.freeze.v1",
    hala_em_public_capabilities,
    HALA_EM_COUNT_OF(hala_em_public_capabilities),
    hala_em_internal_validation_capabilities,
    HALA_EM_COUNT_OF(hala_em_internal_validation_capabilities),
    hala_em_runtime_alignment_items,
    HALA_EM_COUNT_OF(hala_em_runtime_alignment_items),
    hala_em_reference_profiles,
    HALA_EM_COUNT_OF(hala_em_reference_profiles),
    hala_em_documentation_assets,
    HALA_EM_COUNT_OF(hala_em_documentation_assets),
    hala_em_capability_descriptors,
    HALA_EM_COUNT_OF(hala_em_capability_descriptors),
    hala_em_formal_objects,
    HALA_EM_COUNT_OF(hala_em_formal_objects),
    hala_em_object_semantics_contracts,
    HALA_EM_COUNT_OF(hala_em_object_semantics_contracts),
    hala_em_workflow_contracts,
    HALA_EM_COUNT_OF(hala_em_workflow_contracts),
    hala_em_acceptance_gate_contracts,
    HALA_EM_COUNT_OF(hala_em_acceptance_gate_contracts),
    hala_em_diagnostic_tags,
    HALA_EM_COUNT_OF(hala_em_diagnostic_tags),
    hala_em_reclaim_points,
    HALA_EM_COUNT_OF(hala_em_reclaim_points),
    hala_em_asset_pack_contracts,
    HALA_EM_COUNT_OF(hala_em_asset_pack_contracts),
    hala_em_stage_deliverables,
    HALA_EM_COUNT_OF(hala_em_stage_deliverables),
    hala_em_template_assets,
    HALA_EM_COUNT_OF(hala_em_template_assets),
    hala_em_acceptance_case_descs,
    HALA_EM_COUNT_OF(hala_em_acceptance_case_descs),
    hala_em_integration_routes,
    HALA_EM_COUNT_OF(hala_em_integration_routes),
    hala_em_hardware_lanes,
    HALA_EM_COUNT_OF(hala_em_hardware_lanes),
    hala_em_external_bridges,
    HALA_EM_COUNT_OF(hala_em_external_bridges),
    hala_em_relationship_contracts,
    HALA_EM_COUNT_OF(hala_em_relationship_contracts),
    hala_em_promotion_rules,
    HALA_EM_COUNT_OF(hala_em_promotion_rules),
    &hala_em_foundation_readiness_data,
    &hala_em_external_bridge_plan
};

static hala_status_t hala_em_fail(hala_status_t status, const char* fmt, ...);
static hala_status_t hala_em_buffer_append(
    char* buffer,
    size_t buffer_size,
    size_t* used,
    const char* fmt,
    ...);
static uint32_t hala_em_formal_object_expected_workflow_mask(
    hala_em_object_kind_t object_kind);
static const hala_em_asset_pack_contract_t* hala_em_find_asset_pack_contract_in_packet(
    const hala_em_foundation_packet_t* packet,
    const char* pack_id);
static const hala_em_asset_pack_contract_t* hala_em_find_asset_pack_contract_by_kind_in_packet(
    const hala_em_foundation_packet_t* packet,
    hala_em_package_kind_t kind);
static const hala_em_object_semantics_contract_t* hala_em_find_object_semantics_in_packet(
    const hala_em_foundation_packet_t* packet,
    const char* object_id);
static const hala_em_integration_route_t* hala_em_find_integration_route_in_packet(
    const hala_em_foundation_packet_t* packet,
    const char* entry_id);
static hala_status_t hala_em_regression_package_embed_case_manifest(
    hala_em_standard_case_t* sample);
static int hala_em_manifest_line_has_key(
    const char* line,
    size_t line_len,
    const char* key);
static int hala_em_manifest_line_has_key_value(
    const char* line,
    size_t line_len,
    const char* key);
static hala_status_t hala_em_manifest_line_copy_value(
    const char* line,
    size_t line_len,
    const char* key,
    int allow_empty,
    char* dst,
    size_t dst_cap);
static hala_status_t hala_em_manifest_line_copy_hex_u32(
    const char* line,
    size_t line_len,
    const char* key,
    uint32_t* value);
static hala_status_t hala_em_manifest_line_copy_int32(
    const char* line,
    size_t line_len,
    const char* key,
    int32_t* value);
static hala_status_t hala_em_manifest_line_copy_int64(
    const char* line,
    size_t line_len,
    const char* key,
    int64_t* value);
static hala_status_t hala_em_manifest_line_copy_double(
    const char* line,
    size_t line_len,
    const char* key,
    double* value);
static hala_status_t hala_em_manifest_line_copy_perf_quads(
    const char* line,
    size_t line_len,
    const char* key,
    hala_em_perf_metrics_t* metrics);
static hala_status_t hala_em_manifest_line_copy_package_ref(
    const char* line,
    size_t line_len,
    const char* key,
    char* package_id,
    size_t package_id_cap,
    char* asset_pack_id,
    size_t asset_pack_id_cap);
static hala_status_t hala_em_manifest_line_copy_hardware_candidates(
    const char* line,
    size_t line_len,
    hala_em_perf_metrics_t* metrics);
static void hala_em_sample_spec_parallel_plate(
    hala_em_sample_spec_t* spec,
    int32_t nx,
    int32_t ny,
    double plate_gap_m,
    double plate_height_m,
    double voltage_v);
static void hala_em_sample_spec_wire_bias(
    hala_em_sample_spec_t* spec,
    int32_t nr,
    int32_t ntheta,
    double inner_radius_m,
    double outer_radius_m,
    double current_a);
static hala_status_t hala_em_sample_spec_parse_grid(
    const char* text,
    hala_em_sample_spec_t* spec,
    const char* context);
static hala_status_t hala_em_sample_spec_parse_extents(
    const char* text,
    hala_em_sample_spec_t* spec,
    const char* context);
static hala_status_t hala_em_sample_spec_parse_excitation(
    const char* text,
    hala_em_sample_spec_t* spec,
    const char* context);
static hala_status_t hala_em_sample_spec_validate_summary(
    const hala_em_sample_spec_t* spec,
    hala_em_scenario_t scenario,
    const char* context);
static hala_status_t hala_em_sample_spec_default_for_scenario(
    hala_em_scenario_t scenario,
    hala_em_sample_spec_t* spec,
    const char* context);
static int hala_em_sample_spec_equal(
    const hala_em_sample_spec_t* lhs,
    const hala_em_sample_spec_t* rhs);
static hala_status_t hala_em_sample_spec_validate_case(
    const hala_em_standard_case_t* sample);
static uint32_t hala_em_standard_case_manifest_required_bits(
    const char* line,
    size_t line_len);
static hala_status_t hala_em_standard_case_manifest_required_validate(uint32_t flags);
static uint32_t hala_em_regression_case_manifest_required_bits(
    const char* line,
    size_t line_len);
static hala_status_t hala_em_regression_case_manifest_required_validate(uint32_t flags);
static int hala_em_stage_from_name(const char* text, hala_em_stage_t* stage);
static int hala_em_scenario_from_name(const char* text, hala_em_scenario_t* scenario);
static int hala_em_phase_from_name(const char* text, hala_em_phase_t* phase);
static int hala_em_object_kind_from_name(const char* text, hala_em_object_kind_t* kind);
static int hala_em_capability_state_from_name(
    const char* text,
    hala_em_capability_state_t* state);
static hala_status_t hala_em_foundation_packet_summary_apply_line(
    hala_em_foundation_packet_summary_t* summary,
    uint32_t* required_flags,
    const char* line,
    size_t line_len);
static hala_status_t hala_em_foundation_packet_summary_validate(
    const hala_em_foundation_packet_summary_t* summary);
static hala_status_t hala_em_capability_freeze_matrix_summary_apply_line(
    hala_em_capability_freeze_matrix_summary_t* summary,
    uint32_t* required_flags,
    uint32_t entry_required_flags[HALA_EM_CAPABILITY_FREEZE_MATRIX_CAP],
    const char* line,
    size_t line_len);
static hala_status_t hala_em_capability_freeze_matrix_summary_validate(
    const hala_em_capability_freeze_matrix_summary_t* summary,
    uint32_t required_flags,
    const uint32_t entry_required_flags[HALA_EM_CAPABILITY_FREEZE_MATRIX_CAP]);
static hala_status_t hala_em_formal_object_ledger_summary_apply_line(
    hala_em_formal_object_ledger_summary_t* summary,
    uint32_t* required_flags,
    uint32_t object_required_flags[HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_CAP],
    const char* line,
    size_t line_len);
static hala_status_t hala_em_formal_object_ledger_summary_validate(
    const hala_em_formal_object_ledger_summary_t* summary,
    uint32_t required_flags,
    const uint32_t object_required_flags[HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_CAP]);
static hala_status_t hala_em_standard_case_catalog_summary_apply_line(
    hala_em_standard_case_catalog_summary_t* summary,
    uint32_t* required_flags,
    uint32_t case_required_flags[HALA_EM_STANDARD_CASE_CATALOG_CASE_CAP],
    const char* line,
    size_t line_len);
static hala_status_t hala_em_standard_case_catalog_summary_validate(
    const hala_em_standard_case_catalog_summary_t* summary,
    uint32_t required_flags,
    const uint32_t case_required_flags[HALA_EM_STANDARD_CASE_CATALOG_CASE_CAP]);
static hala_status_t hala_em_standard_case_catalog_case_summary_validate(
    const hala_em_standard_case_catalog_case_summary_t* summary);
static hala_status_t hala_em_standard_case_manifest_summary_apply_line(
    hala_em_standard_case_manifest_summary_t* summary,
    const char* line,
    size_t line_len);
static hala_status_t hala_em_standard_case_manifest_summary_validate(
    const hala_em_standard_case_manifest_summary_t* summary);
static hala_status_t hala_em_regression_case_manifest_summary_apply_line(
    hala_em_regression_case_manifest_summary_t* summary,
    const char* line,
    size_t line_len);
static hala_status_t hala_em_regression_case_manifest_summary_validate(
    const hala_em_regression_case_manifest_summary_t* summary);
static hala_status_t hala_em_formal_object_manifest_binding_resolve_from_object_id(
    const char* object_id,
    hala_em_formal_object_manifest_binding_t* binding);
static hala_status_t hala_em_case_manifest_binding_resolve_from_ids(
    const char* case_id,
    hala_em_scenario_t scenario,
    const char* workspace_route_id,
    const char* scheduler_route_id,
    const char* project_route_id,
    hala_em_case_manifest_binding_t* binding);
static hala_status_t hala_em_regression_package_case_manifest_extract(
    const hala_em_asset_package_t* package,
    char* buffer,
    size_t buffer_size,
    hala_em_regression_case_manifest_summary_t* summary);
static int hala_em_binary_flag_valid(int32_t value);
static int hala_em_text_present(const char* text);

static void hala_em_copy_text(char* dst, size_t cap, const char* src)
{
    size_t i = 0;

    if (!dst || cap == 0) {
        return;
    }
    if (!src) {
        dst[0] = '\0';
        return;
    }
    while (src[i] != '\0' && i + 1 < cap) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

static uint32_t hala_em_formal_object_expected_workflow_mask(
    hala_em_object_kind_t object_kind)
{
    int32_t index;

    for (index = 0; index < hala_em_formal_object_contract_count(); index++) {
        const hala_em_formal_object_contract_t* contract =
            hala_em_formal_object_contract_get(index);
        if (contract && contract->object_kind == object_kind) {
            return contract->workflow_mask;
        }
    }
    return 0u;
}

static hala_status_t hala_em_buffer_append(
    char* buffer,
    size_t buffer_size,
    size_t* used,
    const char* fmt,
    ...)
{
    int written;
    va_list args;

    if (!buffer || !used || !fmt || buffer_size == 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (*used >= buffer_size) {
        return HALA_ERR_INVALID_ARG;
    }
    va_start(args, fmt);
    written = vsnprintf(buffer + *used, buffer_size - *used, fmt, args);
    va_end(args);
    if (written < 0 || (size_t)written >= buffer_size - *used) {
        return HALA_ERR_INVALID_ARG;
    }
    *used += (size_t)written;
    return HALA_OK;
}

static void hala_em_append_token(char* dst, size_t cap, const char* token)
{
    size_t len;

    if (!dst || cap == 0 || !token || token[0] == '\0') {
        return;
    }
    len = strlen(dst);
    if (len >= cap - 1) {
        return;
    }
    if (len > 0) {
        dst[len++] = ',';
        dst[len] = '\0';
    }
    (void)snprintf(dst + len, cap - len, "%s", token);
}

static void hala_em_describe_flags(
    uint32_t mask,
    const hala_em_named_flag_t* flags,
    size_t flag_count,
    char* dst,
    size_t cap)
{
    size_t i;

    if (!dst || cap == 0) {
        return;
    }
    dst[0] = '\0';
    if (mask == 0) {
        hala_em_copy_text(dst, cap, "none");
        return;
    }
    for (i = 0; i < flag_count; i++) {
        if ((mask & flags[i].bit) != 0) {
            hala_em_append_token(dst, cap, flags[i].name);
        }
    }
    if (dst[0] == '\0') {
        hala_em_copy_text(dst, cap, "unknown");
    }
}

static double hala_em_max_d(double a, double b)
{
    return a > b ? a : b;
}

static int64_t hala_em_max_i64(int64_t a, int64_t b)
{
    return a > b ? a : b;
}

static int hala_em_connectivity_capacity_supported(int64_t sample_count, int32_t max_neighbors)
{
    size_t n_size;
    size_t nnz_size;
    size_t size_max = (size_t)-1;

    if (sample_count <= 0 || sample_count > INT32_MAX || max_neighbors <= 0) {
        return 0;
    }
    n_size = (size_t)sample_count;
    if (n_size > size_max - 1u) {
        return 0;
    }
    if (n_size > size_max / (size_t)max_neighbors) {
        return 0;
    }
    nnz_size = n_size * (size_t)max_neighbors;
    if ((n_size + 1u) > size_max / sizeof(int64_t) ||
        nnz_size > size_max / sizeof(int64_t) ||
        nnz_size > size_max / sizeof(double)) {
        return 0;
    }
    return 1;
}

static int hala_em_grid_dimensions_supported(
    int32_t nx,
    int32_t ny,
    int64_t* sample_count_out)
{
    int64_t sample_count;

    if (nx < 2 || ny < 2) {
        return 0;
    }
    sample_count = (int64_t)nx * (int64_t)ny;
    if (!hala_em_connectivity_capacity_supported(sample_count, 5)) {
        return 0;
    }
    if (sample_count_out) {
        *sample_count_out = sample_count;
    }
    return 1;
}

static int hala_em_polar_dimensions_supported(
    int32_t nr,
    int32_t ntheta,
    int64_t* sample_count_out)
{
    int64_t sample_count;

    if (nr < 2 || ntheta < 3) {
        return 0;
    }
    sample_count = (int64_t)nr * (int64_t)ntheta;
    if (!hala_em_connectivity_capacity_supported(sample_count, 5)) {
        return 0;
    }
    if (sample_count_out) {
        *sample_count_out = sample_count;
    }
    return 1;
}

static int hala_em_is_finite(double x)
{
    return isfinite(x) ? 1 : 0;
}

const char* hala_em_object_kind_name(hala_em_object_kind_t kind)
{
    switch (kind) {
        case HALA_EM_OBJECT_FIELD: return "field_object";
        case HALA_EM_OBJECT_BOUNDARY_TABLE: return "boundary_excitation_table";
        case HALA_EM_OBJECT_POTENTIAL_RECORD: return "potential_record";
        case HALA_EM_OBJECT_INTERPRETATION_REPORT: return "interpretation_report";
        default: return "unknown";
    }
}

const char* hala_em_phase_name(hala_em_phase_t phase)
{
    switch (phase) {
        case HALA_EM_PHASE_ELECTROSTATIC: return "electrostatic";
        case HALA_EM_PHASE_MAGNETOSTATIC: return "magnetostatic";
        default: return "unknown";
    }
}

const char* hala_em_boundary_kind_name(hala_em_boundary_kind_t kind)
{
    switch (kind) {
        case HALA_EM_BOUNDARY_DIRICHLET_POTENTIAL: return "dirichlet_potential";
        case HALA_EM_BOUNDARY_NEUMANN_FLUX: return "neumann_flux";
        case HALA_EM_BOUNDARY_SURFACE_CHARGE: return "surface_charge";
        case HALA_EM_BOUNDARY_TOTAL_CURRENT: return "total_current";
        case HALA_EM_BOUNDARY_CURRENT_SHEET: return "current_sheet";
        case HALA_EM_BOUNDARY_FLOATING_CONDUCTOR: return "floating_conductor";
        case HALA_EM_BOUNDARY_MAGNETIC_INSULATION: return "magnetic_insulation";
        case HALA_EM_BOUNDARY_SYMMETRY: return "symmetry";
        default: return "unknown";
    }
}

const char* hala_em_capability_state_name(hala_em_capability_state_t state)
{
    switch (state) {
        case HALA_EM_CAPABILITY_INTERNAL_ONLY: return "internal_only";
        case HALA_EM_CAPABILITY_PUBLIC_FREEZE: return "public_freeze";
        case HALA_EM_CAPABILITY_MAINLINE_READY: return "mainline_ready";
        default: return "unknown";
    }
}

const char* hala_em_stage_name(hala_em_stage_t stage)
{
    switch (stage) {
        case HALA_EM_STAGE_FOUNDATION_FREEZE: return "foundation_freeze";
        case HALA_EM_STAGE_FIRST_BATCH_USABLE: return "first_batch_usable";
        case HALA_EM_STAGE_CROSS_MODULE_COORDINATION: return "cross_module_coordination";
        case HALA_EM_STAGE_PERFORMANCE_CLOSURE: return "performance_closure";
        default: return "unknown";
    }
}

const char* hala_em_package_kind_name(hala_em_package_kind_t kind)
{
    switch (kind) {
        case HALA_EM_PACKAGE_RESULT_OBJECT: return "result_object_package";
        case HALA_EM_PACKAGE_SOLVER_CACHE: return "solver_cache_package";
        case HALA_EM_PACKAGE_REGRESSION_SAMPLE: return "regression_sample_package";
        default: return "unknown";
    }
}

const char* hala_em_scenario_name(hala_em_scenario_t scenario)
{
    switch (scenario) {
        case HALA_EM_SCENARIO_TEACHING_SAMPLE: return "teaching_sample";
        case HALA_EM_SCENARIO_HARMONIC_BRIDGE: return "harmonic_bridge";
        default: return "unknown";
    }
}

const char* hala_em_gate_dimension_name(hala_em_gate_dimension_t dimension)
{
    switch (dimension) {
        case HALA_EM_GATE_FUNCTIONAL_COMPLETENESS: return "functional_completeness";
        case HALA_EM_GATE_NUMERICAL_STABILITY: return "numerical_stability";
        case HALA_EM_GATE_PERFORMANCE_CEILING: return "performance_ceiling";
        default: return "unknown";
    }
}

static int hala_em_phase_valid(hala_em_phase_t phase)
{
    return phase == HALA_EM_PHASE_ELECTROSTATIC ||
           phase == HALA_EM_PHASE_MAGNETOSTATIC;
}

static int hala_em_capability_state_valid(hala_em_capability_state_t state)
{
    return state == HALA_EM_CAPABILITY_INTERNAL_ONLY ||
           state == HALA_EM_CAPABILITY_PUBLIC_FREEZE ||
           state == HALA_EM_CAPABILITY_MAINLINE_READY;
}

static int hala_em_stage_valid(hala_em_stage_t stage)
{
    return stage == HALA_EM_STAGE_FOUNDATION_FREEZE ||
           stage == HALA_EM_STAGE_FIRST_BATCH_USABLE ||
           stage == HALA_EM_STAGE_CROSS_MODULE_COORDINATION ||
           stage == HALA_EM_STAGE_PERFORMANCE_CLOSURE;
}

static int hala_em_gate_dimension_valid(hala_em_gate_dimension_t dimension)
{
    return dimension == HALA_EM_GATE_FUNCTIONAL_COMPLETENESS ||
           dimension == HALA_EM_GATE_NUMERICAL_STABILITY ||
           dimension == HALA_EM_GATE_PERFORMANCE_CEILING;
}

static int hala_em_text_present(const char* text)
{
    return text && text[0] != '\0';
}

static const char* hala_em_get_string_item(
    const char* const* items,
    int32_t count,
    int32_t index)
{
    if (!items || index < 0 || index >= count) {
        return NULL;
    }
    return items[index];
}

static int hala_em_string_list_contains(
    const char* const* items,
    int32_t count,
    const char* value)
{
    int32_t i;

    if (!items || !hala_em_text_present(value)) {
        return 0;
    }
    for (i = 0; i < count; i++) {
        if (items[i] && strcmp(items[i], value) == 0) {
            return 1;
        }
    }
    return 0;
}

static const hala_em_formal_object_contract_t* hala_em_find_formal_object_contract_in_packet(
    const hala_em_foundation_packet_t* packet,
    const char* object_id)
{
    int32_t i;

    if (!packet || !hala_em_text_present(object_id)) {
        return NULL;
    }
    for (i = 0; i < packet->formal_object_count; i++) {
        if (packet->formal_objects[i].object_id &&
            strcmp(packet->formal_objects[i].object_id, object_id) == 0) {
            return &packet->formal_objects[i];
        }
    }
    return NULL;
}

static const hala_em_object_semantics_contract_t* hala_em_find_object_semantics_in_packet(
    const hala_em_foundation_packet_t* packet,
    const char* object_id)
{
    int32_t i;

    if (!packet || !hala_em_text_present(object_id)) {
        return NULL;
    }
    for (i = 0; i < packet->object_semantic_count; i++) {
        if (packet->object_semantics[i].object_id &&
            strcmp(packet->object_semantics[i].object_id, object_id) == 0) {
            return &packet->object_semantics[i];
        }
    }
    return NULL;
}

static const hala_em_asset_pack_contract_t* hala_em_find_asset_pack_contract_in_packet(
    const hala_em_foundation_packet_t* packet,
    const char* pack_id)
{
    int32_t i;

    if (!packet || !hala_em_text_present(pack_id)) {
        return NULL;
    }
    for (i = 0; i < packet->asset_pack_contract_count; i++) {
        if (packet->asset_pack_contracts[i].pack_id &&
            strcmp(packet->asset_pack_contracts[i].pack_id, pack_id) == 0) {
            return &packet->asset_pack_contracts[i];
        }
    }
    return NULL;
}

static const hala_em_integration_route_t* hala_em_find_integration_route_in_packet(
    const hala_em_foundation_packet_t* packet,
    const char* entry_id)
{
    int32_t i;

    if (!packet || !hala_em_text_present(entry_id)) {
        return NULL;
    }
    for (i = 0; i < packet->integration_route_count; i++) {
        if (packet->integration_routes[i].entry_id &&
            strcmp(packet->integration_routes[i].entry_id, entry_id) == 0) {
            return &packet->integration_routes[i];
        }
    }
    return NULL;
}

static const hala_em_asset_pack_contract_t* hala_em_find_asset_pack_contract_by_kind_in_packet(
    const hala_em_foundation_packet_t* packet,
    hala_em_package_kind_t kind)
{
    int32_t i;

    if (!packet) {
        return NULL;
    }
    for (i = 0; i < packet->asset_pack_contract_count; i++) {
        if (packet->asset_pack_contracts[i].package_kind == kind) {
            return &packet->asset_pack_contracts[i];
        }
    }
    return NULL;
}

static const hala_em_acceptance_case_desc_t* hala_em_find_acceptance_case_desc_in_packet(
    const hala_em_foundation_packet_t* packet,
    const char* case_id)
{
    int32_t i;

    if (!packet || !hala_em_text_present(case_id)) {
        return NULL;
    }
    for (i = 0; i < packet->acceptance_case_count; i++) {
        if (packet->acceptance_cases[i].case_id &&
            strcmp(packet->acceptance_cases[i].case_id, case_id) == 0) {
            return &packet->acceptance_cases[i];
        }
    }
    return NULL;
}

static const hala_em_acceptance_case_desc_t* hala_em_find_acceptance_case_desc_by_scenario_in_packet(
    const hala_em_foundation_packet_t* packet,
    hala_em_scenario_t scenario)
{
    int32_t i;

    if (!packet) {
        return NULL;
    }
    for (i = 0; i < packet->acceptance_case_count; i++) {
        if (packet->acceptance_cases[i].scenario == scenario) {
            return &packet->acceptance_cases[i];
        }
    }
    return NULL;
}

static const hala_em_template_asset_t* hala_em_find_template_asset_by_scenario_in_packet(
    const hala_em_foundation_packet_t* packet,
    hala_em_scenario_t scenario)
{
    int32_t i;

    if (!packet) {
        return NULL;
    }
    for (i = 0; i < packet->template_asset_count; i++) {
        if (packet->template_assets[i].scenario == scenario) {
            return &packet->template_assets[i];
        }
    }
    return NULL;
}

static hala_status_t hala_em_catalog_template_alignment_validate(
    const hala_em_acceptance_case_desc_t* acceptance_case,
    const hala_em_template_asset_t* template_asset,
    const char* context)
{
    if (!acceptance_case || !template_asset) {
        return HALA_ERR_INVALID_ARG;
    }
    if (acceptance_case->public_sample !=
        (acceptance_case->capability_state != HALA_EM_CAPABILITY_INTERNAL_ONLY)) {
        return hala_em_fail(
            HALA_EM_STATUS_DELIVERABLE_GAP,
            "%s public sample state does not match the frozen capability state",
            context);
    }
    if (template_asset->scenario != acceptance_case->scenario ||
        template_asset->workflow_mask != acceptance_case->workflow_mask ||
        template_asset->capability_state != acceptance_case->capability_state ||
        !hala_em_text_present(template_asset->reference_profile) ||
        !hala_em_text_present(acceptance_case->reference_profile) ||
        strcmp(template_asset->reference_profile, acceptance_case->reference_profile) != 0 ||
        !hala_em_text_present(template_asset->documentation_asset) ||
        !hala_em_text_present(acceptance_case->documentation_asset) ||
        strcmp(template_asset->documentation_asset, acceptance_case->documentation_asset) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_DELIVERABLE_GAP,
            "frozen template and acceptance case catalogs are not aligned for %s",
            context);
    }
    return HALA_OK;
}

static const char* hala_em_expected_object_ids_for_package_kind(hala_em_package_kind_t kind)
{
    switch (kind) {
        case HALA_EM_PACKAGE_RESULT_OBJECT:
            return "field_object,interpretation_report";
        case HALA_EM_PACKAGE_SOLVER_CACHE:
            return "boundary_excitation_table,potential_record";
        case HALA_EM_PACKAGE_REGRESSION_SAMPLE:
            return "field_object,boundary_excitation_table,potential_record,interpretation_report";
        default:
            return NULL;
    }
}

static int hala_em_path_under_asset_pack(const char* path, const char* asset_pack_path)
{
    size_t prefix_len;

    if (!hala_em_text_present(path) || !hala_em_text_present(asset_pack_path)) {
        return 0;
    }
    prefix_len = strlen(asset_pack_path);
    if (strncmp(path, asset_pack_path, prefix_len) != 0) {
        return 0;
    }
    return path[prefix_len] == '/';
}

static void hala_em_describe_string_list(
    const char* const* items,
    int32_t count,
    char* dst,
    size_t cap)
{
    int32_t i;

    if (!dst || cap == 0) {
        return;
    }
    dst[0] = '\0';
    if (!items || count <= 0) {
        hala_em_copy_text(dst, cap, "none");
        return;
    }
    for (i = 0; i < count; i++) {
        if (hala_em_text_present(items[i])) {
            hala_em_append_token(dst, cap, items[i]);
        }
    }
    if (dst[0] == '\0') {
        hala_em_copy_text(dst, cap, "none");
    }
}

static void hala_em_describe_diagnostic_tags(
    const hala_em_diagnostic_tag_t* items,
    int32_t count,
    char* dst,
    size_t cap)
{
    int32_t i;

    if (!dst || cap == 0) {
        return;
    }
    dst[0] = '\0';
    if (!items || count <= 0) {
        hala_em_copy_text(dst, cap, "none");
        return;
    }
    for (i = 0; i < count; i++) {
        if (hala_em_text_present(items[i].tag_id)) {
            hala_em_append_token(dst, cap, items[i].tag_id);
        }
    }
    if (dst[0] == '\0') {
        hala_em_copy_text(dst, cap, "none");
    }
}

static int hala_em_diagnostic_tag_defined(
    const hala_em_foundation_packet_t* packet,
    const char* tag_id)
{
    int32_t i;

    if (!packet || !hala_em_text_present(tag_id)) {
        return 0;
    }
    for (i = 0; i < packet->diagnostic_tag_count; i++) {
        if (packet->diagnostic_tags[i].tag_id &&
            strcmp(packet->diagnostic_tags[i].tag_id, tag_id) == 0) {
            return 1;
        }
    }
    return 0;
}

static int hala_em_workflow_contract_defined(
    const hala_em_foundation_packet_t* packet,
    const char* workflow_id)
{
    int32_t i;

    if (!packet || !hala_em_text_present(workflow_id)) {
        return 0;
    }
    for (i = 0; i < packet->workflow_count; i++) {
        if (packet->workflows[i].workflow_id &&
            strcmp(packet->workflows[i].workflow_id, workflow_id) == 0) {
            return 1;
        }
    }
    return 0;
}

static int hala_em_capability_descriptor_defined(
    const hala_em_foundation_packet_t* packet,
    const char* capability_id)
{
    int32_t i;

    if (!packet || !hala_em_text_present(capability_id)) {
        return 0;
    }
    for (i = 0; i < packet->capability_descriptor_count; i++) {
        if (packet->capability_descriptors[i].capability_id &&
            strcmp(packet->capability_descriptors[i].capability_id, capability_id) == 0) {
            return 1;
        }
    }
    return 0;
}

static int hala_em_acceptance_gate_contract_defined(
    const hala_em_foundation_packet_t* packet,
    const char* gate_id)
{
    int32_t i;

    if (!packet || !hala_em_text_present(gate_id)) {
        return 0;
    }
    for (i = 0; i < packet->acceptance_gate_count; i++) {
        if (packet->acceptance_gates[i].gate_id &&
            strcmp(packet->acceptance_gates[i].gate_id, gate_id) == 0) {
            return 1;
        }
    }
    return 0;
}

static int hala_em_reclaim_point_defined(
    const hala_em_foundation_packet_t* packet,
    const char* reclaim_id)
{
    int32_t i;

    if (!packet || !hala_em_text_present(reclaim_id)) {
        return 0;
    }
    for (i = 0; i < packet->reclaim_point_count; i++) {
        if (packet->reclaim_points[i].reclaim_id &&
            strcmp(packet->reclaim_points[i].reclaim_id, reclaim_id) == 0) {
            return 1;
        }
    }
    return 0;
}

static int hala_em_stage_deliverable_defined(
    const hala_em_foundation_packet_t* packet,
    const char* deliverable_id)
{
    int32_t i;

    if (!packet || !hala_em_text_present(deliverable_id)) {
        return 0;
    }
    for (i = 0; i < packet->stage_deliverable_count; i++) {
        if (packet->stage_deliverables[i].deliverable_id &&
            strcmp(packet->stage_deliverables[i].deliverable_id, deliverable_id) == 0) {
            return 1;
        }
    }
    return 0;
}

static int hala_em_external_bridge_defined(
    const hala_em_foundation_packet_t* packet,
    const char* bridge_id)
{
    int32_t i;

    if (!packet || !hala_em_text_present(bridge_id)) {
        return 0;
    }
    for (i = 0; i < packet->external_bridge_count; i++) {
        if (packet->external_bridges[i].bridge_id &&
            strcmp(packet->external_bridges[i].bridge_id, bridge_id) == 0) {
            return 1;
        }
    }
    return 0;
}

static int hala_em_asset_pack_contract_accepts_state(
    const hala_em_asset_pack_contract_t* contract,
    hala_em_capability_state_t state)
{
    if (!contract || !hala_em_capability_state_valid(state)) {
        return 0;
    }
    switch (state) {
        case HALA_EM_CAPABILITY_INTERNAL_ONLY:
            return (contract->allows_internal_instances == 0 ||
                    contract->allows_internal_instances == 1) &&
                   contract->allows_internal_instances;

        case HALA_EM_CAPABILITY_PUBLIC_FREEZE:
            return contract->capability_state == HALA_EM_CAPABILITY_PUBLIC_FREEZE ||
                   contract->capability_state == HALA_EM_CAPABILITY_MAINLINE_READY;

        case HALA_EM_CAPABILITY_MAINLINE_READY:
            return contract->capability_state == HALA_EM_CAPABILITY_MAINLINE_READY;

        default:
            return 0;
    }
}

static hala_status_t hala_em_standard_case_validate_catalog_alignment(
    const hala_em_standard_case_t* sample)
{
    const hala_em_foundation_packet_t* packet;
    const hala_em_acceptance_case_desc_t* acceptance_case;
    const hala_em_template_asset_t* template_asset;
    uint32_t workflow_mask;
    hala_status_t status;

    if (!sample) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "standard case is null");
    }
    status = hala_em_foundation_packet_validate();
    if (status != HALA_OK) {
        return status;
    }
    packet = hala_em_foundation_packet();
    acceptance_case = hala_em_find_acceptance_case_desc_in_packet(packet, sample->case_id);
    if (!acceptance_case) {
        return hala_em_fail(
            HALA_EM_STATUS_DELIVERABLE_GAP,
            "standard case is missing its frozen acceptance case descriptor");
    }
    workflow_mask =
        sample->field_object->workflow_mask |
        sample->boundary_table->workflow_mask |
        sample->potential_record->workflow_mask |
        sample->report->workflow_mask;
    if (acceptance_case->scenario != sample->scenario) {
        return hala_em_fail(
            HALA_EM_STATUS_DELIVERABLE_GAP,
            "standard case scenario does not match the frozen acceptance case descriptor");
    }
    if (workflow_mask != acceptance_case->workflow_mask) {
        return hala_em_fail(
            HALA_EM_STATUS_WORKFLOW_GAP,
            "standard case workflow mask does not match the frozen acceptance case descriptor");
    }
    if (acceptance_case->capability_state != sample->report->capability_state) {
        return hala_em_fail(
            HALA_EM_STATUS_DELIVERABLE_GAP,
            "standard case capability state does not match the frozen acceptance case descriptor");
    }
    if (acceptance_case->public_sample !=
        (sample->report->capability_state != HALA_EM_CAPABILITY_INTERNAL_ONLY)) {
        return hala_em_fail(
            HALA_EM_STATUS_DELIVERABLE_GAP,
            "standard case public sample state does not match the frozen acceptance case descriptor");
    }

    template_asset = hala_em_find_template_asset_by_scenario_in_packet(packet, sample->scenario);
    if (!template_asset) {
        return hala_em_fail(
            HALA_EM_STATUS_DELIVERABLE_GAP,
            "standard case scenario is missing its frozen template asset");
    }
    return hala_em_catalog_template_alignment_validate(
        acceptance_case,
        template_asset,
        "the standard case");
}

static void hala_em_describe_reclaim_points(
    const hala_em_reclaim_point_t* items,
    int32_t count,
    char* dst,
    size_t cap)
{
    int32_t i;

    if (!dst || cap == 0) {
        return;
    }
    dst[0] = '\0';
    if (!items || count <= 0) {
        hala_em_copy_text(dst, cap, "none");
        return;
    }
    for (i = 0; i < count; i++) {
        if (hala_em_text_present(items[i].reclaim_id)) {
            hala_em_append_token(dst, cap, items[i].reclaim_id);
        }
    }
    if (dst[0] == '\0') {
        hala_em_copy_text(dst, cap, "none");
    }
}

static void hala_em_describe_object_semantics(
    const hala_em_object_semantics_contract_t* items,
    int32_t count,
    char* dst,
    size_t cap)
{
    int32_t i;

    if (!dst || cap == 0) {
        return;
    }
    dst[0] = '\0';
    if (!items || count <= 0) {
        hala_em_copy_text(dst, cap, "none");
        return;
    }
    for (i = 0; i < count; i++) {
        if (hala_em_text_present(items[i].semantic_id)) {
            hala_em_append_token(dst, cap, items[i].semantic_id);
        }
    }
    if (dst[0] == '\0') {
        hala_em_copy_text(dst, cap, "none");
    }
}

static void hala_em_describe_asset_pack_contracts(
    const hala_em_asset_pack_contract_t* items,
    int32_t count,
    char* dst,
    size_t cap)
{
    int32_t i;
    size_t len;

    if (!dst || cap == 0) {
        return;
    }
    dst[0] = '\0';
    if (!items || count <= 0) {
        hala_em_copy_text(dst, cap, "none");
        return;
    }
    for (i = 0; i < count; i++) {
        if (!hala_em_text_present(items[i].pack_id) ||
            !hala_em_text_present(items[i].asset_path)) {
            continue;
        }
        len = strlen(dst);
        if (len >= cap - 1) {
            break;
        }
        if (len > 0) {
            dst[len++] = ',';
            dst[len] = '\0';
        }
        (void)snprintf(
            dst + len,
            cap - len,
            "%s:%s",
            items[i].pack_id,
            items[i].asset_path);
    }
    if (dst[0] == '\0') {
        hala_em_copy_text(dst, cap, "none");
    }
}

static void hala_em_describe_external_bridges(
    const hala_em_external_bridge_t* items,
    int32_t count,
    char* dst,
    size_t cap)
{
    int32_t i;

    if (!dst || cap == 0) {
        return;
    }
    dst[0] = '\0';
    if (!items || count <= 0) {
        hala_em_copy_text(dst, cap, "none");
        return;
    }
    for (i = 0; i < count; i++) {
        if (hala_em_text_present(items[i].bridge_id)) {
            hala_em_append_token(dst, cap, items[i].bridge_id);
        }
    }
    if (dst[0] == '\0') {
        hala_em_copy_text(dst, cap, "none");
    }
}

static void hala_em_describe_relationship_contracts(
    const hala_em_relationship_contract_t* items,
    int32_t count,
    char* dst,
    size_t cap)
{
    int32_t i;

    if (!dst || cap == 0) {
        return;
    }
    dst[0] = '\0';
    if (!items || count <= 0) {
        hala_em_copy_text(dst, cap, "none");
        return;
    }
    for (i = 0; i < count; i++) {
        if (hala_em_text_present(items[i].relation_id)) {
            hala_em_append_token(dst, cap, items[i].relation_id);
        }
    }
    if (dst[0] == '\0') {
        hala_em_copy_text(dst, cap, "none");
    }
}

static void hala_em_describe_promotion_rules(
    const hala_em_promotion_rule_t* items,
    int32_t count,
    char* dst,
    size_t cap)
{
    int32_t i;

    if (!dst || cap == 0) {
        return;
    }
    dst[0] = '\0';
    if (!items || count <= 0) {
        hala_em_copy_text(dst, cap, "none");
        return;
    }
    for (i = 0; i < count; i++) {
        if (hala_em_text_present(items[i].rule_id)) {
            hala_em_append_token(dst, cap, items[i].rule_id);
        }
    }
    if (dst[0] == '\0') {
        hala_em_copy_text(dst, cap, "none");
    }
}

static void hala_em_describe_stage_deliverables(
    const hala_em_stage_deliverable_t* items,
    int32_t count,
    char* dst,
    size_t cap)
{
    int32_t i;

    if (!dst || cap == 0) {
        return;
    }
    dst[0] = '\0';
    if (!items || count <= 0) {
        hala_em_copy_text(dst, cap, "none");
        return;
    }
    for (i = 0; i < count; i++) {
        if (hala_em_text_present(items[i].deliverable_id)) {
            hala_em_append_token(dst, cap, items[i].deliverable_id);
        }
    }
    if (dst[0] == '\0') {
        hala_em_copy_text(dst, cap, "none");
    }
}

static int hala_em_prefix_matches(const char* text, const char* prefix)
{
    size_t prefix_len;

    if (!hala_em_text_present(text) || !hala_em_text_present(prefix)) {
        return 0;
    }
    prefix_len = strlen(prefix);
    return strncmp(text, prefix, prefix_len) == 0;
}

enum {
    HALA_EM_FOUNDATION_PACKET_HAS_PACKET_ID = 1u << 0,
    HALA_EM_FOUNDATION_PACKET_HAS_STAGE = 1u << 1,
    HALA_EM_FOUNDATION_PACKET_HAS_VERSION_TAG = 1u << 2,
    HALA_EM_FOUNDATION_PACKET_HAS_PUBLIC_CAPABILITIES = 1u << 3,
    HALA_EM_FOUNDATION_PACKET_HAS_INTERNAL_VALIDATION = 1u << 4,
    HALA_EM_FOUNDATION_PACKET_HAS_FORMAL_OBJECTS = 1u << 5,
    HALA_EM_FOUNDATION_PACKET_HAS_WORKFLOWS = 1u << 6,
    HALA_EM_FOUNDATION_PACKET_HAS_ACCEPTANCE_GATES = 1u << 7,
    HALA_EM_FOUNDATION_PACKET_HAS_RUNTIME_ALIGNMENT = 1u << 8,
    HALA_EM_FOUNDATION_PACKET_HAS_REFERENCE_PROFILES = 1u << 9,
    HALA_EM_FOUNDATION_PACKET_HAS_DOCUMENTATION_ASSETS = 1u << 10,
    HALA_EM_FOUNDATION_PACKET_HAS_DIAGNOSTIC_TAGS = 1u << 11,
    HALA_EM_FOUNDATION_PACKET_HAS_RECLAIM_POINTS = 1u << 12,
    HALA_EM_FOUNDATION_PACKET_HAS_OBJECT_SEMANTICS = 1u << 13,
    HALA_EM_FOUNDATION_PACKET_HAS_ASSET_PACKS = 1u << 14,
    HALA_EM_FOUNDATION_PACKET_HAS_STAGE_DELIVERABLES = 1u << 15,
    HALA_EM_FOUNDATION_PACKET_HAS_TEMPLATES = 1u << 16,
    HALA_EM_FOUNDATION_PACKET_HAS_ACCEPTANCE_CASES = 1u << 17,
    HALA_EM_FOUNDATION_PACKET_HAS_INTEGRATION_ROUTES = 1u << 18,
    HALA_EM_FOUNDATION_PACKET_HAS_HARDWARE_LANES = 1u << 19,
    HALA_EM_FOUNDATION_PACKET_HAS_EXTERNAL_BRIDGES = 1u << 20,
    HALA_EM_FOUNDATION_PACKET_HAS_RELATIONSHIPS = 1u << 21,
    HALA_EM_FOUNDATION_PACKET_HAS_PROMOTION_RULES = 1u << 22,
    HALA_EM_FOUNDATION_PACKET_HAS_READINESS_TARGET = 1u << 23,
    HALA_EM_FOUNDATION_PACKET_HAS_PROMOTION_READY = 1u << 24,
    HALA_EM_FOUNDATION_PACKET_HAS_BLOCKING_ITEMS = 1u << 25,
    HALA_EM_FOUNDATION_PACKET_HAS_BRIDGE_NAME = 1u << 26,
    HALA_EM_FOUNDATION_PACKET_HAS_BRIDGE_SCOPE = 1u << 27,
    HALA_EM_FOUNDATION_PACKET_HAS_BRIDGE_REPLACEMENT_PLAN = 1u << 28,
    HALA_EM_FOUNDATION_PACKET_HAS_BRIDGE_EXIT_CONDITION = 1u << 29,
    HALA_EM_FOUNDATION_READINESS_HAS_READINESS_ID = 1ull << 0,
    HALA_EM_FOUNDATION_READINESS_HAS_PACKET_ID = 1ull << 1,
    HALA_EM_FOUNDATION_READINESS_HAS_CURRENT_STAGE = 1ull << 2,
    HALA_EM_FOUNDATION_READINESS_HAS_PROMOTION_TARGET = 1ull << 3,
    HALA_EM_FOUNDATION_READINESS_HAS_PROMOTION_RULE = 1ull << 4,
    HALA_EM_FOUNDATION_READINESS_HAS_PUBLIC_CAPABILITY_COVERAGE_RATIO = 1ull << 5,
    HALA_EM_FOUNDATION_READINESS_HAS_FORMAL_OBJECT_COVERAGE_RATIO = 1ull << 6,
    HALA_EM_FOUNDATION_READINESS_HAS_WORKFLOW_COVERAGE_RATIO = 1ull << 7,
    HALA_EM_FOUNDATION_READINESS_HAS_DELIVERABLE_COVERAGE_RATIO = 1ull << 8,
    HALA_EM_FOUNDATION_READINESS_HAS_RECLAIM_COVERAGE_RATIO = 1ull << 9,
    HALA_EM_FOUNDATION_READINESS_HAS_ACCEPTANCE_CASE_COVERAGE_RATIO = 1ull << 10,
    HALA_EM_FOUNDATION_READINESS_HAS_INTEGRATION_ROUTE_COVERAGE_RATIO = 1ull << 11,
    HALA_EM_FOUNDATION_READINESS_HAS_BRIDGE_EXIT_PLAN_COVERAGE_RATIO = 1ull << 12,
    HALA_EM_FOUNDATION_READINESS_HAS_MAX_RELATIVE_LINF_ERROR = 1ull << 13,
    HALA_EM_FOUNDATION_READINESS_HAS_MIN_PERFORMANCE_RATIO = 1ull << 14,
    HALA_EM_FOUNDATION_READINESS_HAS_GATE_PUBLIC_CAPABILITY_COVERAGE = 1ull << 15,
    HALA_EM_FOUNDATION_READINESS_HAS_GATE_FORMAL_OBJECT_COVERAGE = 1ull << 16,
    HALA_EM_FOUNDATION_READINESS_HAS_GATE_WORKFLOW_COVERAGE = 1ull << 17,
    HALA_EM_FOUNDATION_READINESS_HAS_GATE_DELIVERABLE_COVERAGE = 1ull << 18,
    HALA_EM_FOUNDATION_READINESS_HAS_GATE_RECLAIM_COVERAGE = 1ull << 19,
    HALA_EM_FOUNDATION_READINESS_HAS_GATE_ACCEPTANCE_CASE_COVERAGE = 1ull << 20,
    HALA_EM_FOUNDATION_READINESS_HAS_GATE_INTEGRATION_ROUTE_COVERAGE = 1ull << 21,
    HALA_EM_FOUNDATION_READINESS_HAS_GATE_BRIDGE_EXIT_PLAN_COVERAGE = 1ull << 22,
    HALA_EM_FOUNDATION_READINESS_HAS_PROMOTION_READY = 1ull << 23,
    HALA_EM_FOUNDATION_READINESS_HAS_BLOCKING_ITEMS = 1ull << 24,
    HALA_EM_FOUNDATION_READINESS_HAS_BRIDGE_NAME = 1ull << 25,
    HALA_EM_FOUNDATION_READINESS_HAS_BRIDGE_SCOPE = 1ull << 26,
    HALA_EM_FOUNDATION_READINESS_HAS_BRIDGE_REPLACEMENT_PLAN = 1ull << 27,
    HALA_EM_FOUNDATION_READINESS_HAS_BRIDGE_EXIT_CONDITION = 1ull << 28,
    HALA_EM_FOUNDATION_READINESS_HAS_PROMOTION_NOTE = 1ull << 29,
    HALA_EM_CAPABILITY_MATRIX_HAS_MATRIX_ID = 1u << 0,
    HALA_EM_CAPABILITY_MATRIX_HAS_PACKET_ID = 1u << 1,
    HALA_EM_CAPABILITY_MATRIX_HAS_STAGE = 1u << 2,
    HALA_EM_CAPABILITY_MATRIX_HAS_CAPABILITY_COUNT = 1u << 3,
    HALA_EM_CAPABILITY_MATRIX_HAS_PUBLIC_COMMITMENT_COUNT = 1u << 4,
    HALA_EM_CAPABILITY_MATRIX_HAS_INTERNAL_VALIDATION_COUNT = 1u << 5,
    HALA_EM_CAPABILITY_MATRIX_HAS_PUBLIC_COMMITMENTS = 1u << 6,
    HALA_EM_CAPABILITY_MATRIX_HAS_INTERNAL_VALIDATIONS = 1u << 7,
    HALA_EM_CAPABILITY_MATRIX_ENTRY_HAS_CAPABILITY_ID = 1u << 0,
    HALA_EM_CAPABILITY_MATRIX_ENTRY_HAS_CAPABILITY_STATE = 1u << 1,
    HALA_EM_CAPABILITY_MATRIX_ENTRY_HAS_PROMOTION_STAGE = 1u << 2,
    HALA_EM_CAPABILITY_MATRIX_ENTRY_HAS_PROMOTION_RULE = 1u << 3,
    HALA_EM_CAPABILITY_MATRIX_ENTRY_HAS_WORKFLOW_MASK = 1u << 4,
    HALA_EM_CAPABILITY_MATRIX_ENTRY_HAS_WORKFLOW_NAMES = 1u << 5,
    HALA_EM_CAPABILITY_MATRIX_ENTRY_HAS_COMMITMENT_LANE = 1u << 6,
    HALA_EM_FORMAL_OBJECT_LEDGER_HAS_LEDGER_ID = 1u << 0,
    HALA_EM_FORMAL_OBJECT_LEDGER_HAS_PACKET_ID = 1u << 1,
    HALA_EM_FORMAL_OBJECT_LEDGER_HAS_STAGE = 1u << 2,
    HALA_EM_FORMAL_OBJECT_LEDGER_HAS_OBJECT_COUNT = 1u << 3,
    HALA_EM_FORMAL_OBJECT_LEDGER_HAS_RESULT_PACK_LEDGER = 1u << 4,
    HALA_EM_FORMAL_OBJECT_LEDGER_HAS_SOLVER_CACHE_PACK_LEDGER = 1u << 5,
    HALA_EM_FORMAL_OBJECT_LEDGER_HAS_REGRESSION_PACK_LEDGER = 1u << 6,
    HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_OBJECT_ID = 1u << 0,
    HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_SEMANTIC_ID = 1u << 1,
    HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_OBJECT_KIND = 1u << 2,
    HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_DISPLAY_NAME = 1u << 3,
    HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_CAPABILITY_STATE = 1u << 4,
    HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_WORKFLOW_NAMES = 1u << 5,
    HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_ASSET_PATH = 1u << 6,
    HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_NAMING_CONTRACT = 1u << 7,
    HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_VERSION_CONTRACT = 1u << 8,
    HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_PARAMETER_SCOPE = 1u << 9,
    HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_RESULT_INTERPRETATION = 1u << 10,
    HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_PRIMARY_PACK = 1u << 11,
    HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_REGRESSION_PACK = 1u << 12,
    HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_WORKSPACE_ROUTE = 1u << 13,
    HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_SCHEDULER_ROUTE = 1u << 14,
    HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_PROJECT_ROUTE = 1u << 15,
    HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_ACCEPTANCE_GATES = 1u << 16,
    HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_SHARED_FOUNDATION_CONTRACT = 1u << 17,
    HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_WRITEBACK_TARGET = 1u << 18,
    HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_REFERENCE_PROFILE = 1u << 19,
    HALA_EM_STANDARD_CASE_CATALOG_HAS_CATALOG_ID = 1u << 0,
    HALA_EM_STANDARD_CASE_CATALOG_HAS_PACKET_ID = 1u << 1,
    HALA_EM_STANDARD_CASE_CATALOG_HAS_STAGE = 1u << 2,
    HALA_EM_STANDARD_CASE_CATALOG_HAS_CASE_COUNT = 1u << 3,
    HALA_EM_STANDARD_CASE_CATALOG_HAS_TEMPLATE_COUNT = 1u << 4,
    HALA_EM_STANDARD_CASE_CATALOG_HAS_WORKSPACE_ENTRY = 1u << 5,
    HALA_EM_STANDARD_CASE_CATALOG_HAS_WORKSPACE_TARGET = 1u << 6,
    HALA_EM_STANDARD_CASE_CATALOG_HAS_WORKSPACE_PRIMARY_OBJECT = 1u << 7,
    HALA_EM_STANDARD_CASE_CATALOG_HAS_WORKSPACE_ASSET_PATH = 1u << 8,
    HALA_EM_STANDARD_CASE_CATALOG_HAS_SCHEDULER_ENTRY = 1u << 9,
    HALA_EM_STANDARD_CASE_CATALOG_HAS_SCHEDULER_TARGET = 1u << 10,
    HALA_EM_STANDARD_CASE_CATALOG_HAS_SCHEDULER_PRIMARY_OBJECT = 1u << 11,
    HALA_EM_STANDARD_CASE_CATALOG_HAS_SCHEDULER_ASSET_PATH = 1u << 12,
    HALA_EM_STANDARD_CASE_CATALOG_HAS_PROJECT_ENTRY = 1u << 13,
    HALA_EM_STANDARD_CASE_CATALOG_HAS_PROJECT_TARGET = 1u << 14,
    HALA_EM_STANDARD_CASE_CATALOG_HAS_PROJECT_PRIMARY_OBJECT = 1u << 15,
    HALA_EM_STANDARD_CASE_CATALOG_HAS_PROJECT_ASSET_PATH = 1u << 16,
    HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_CASE_ID = 1u << 0,
    HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_SCENARIO = 1u << 1,
    HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_CAPABILITY_STATE = 1u << 2,
    HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_PUBLIC_SAMPLE = 1u << 3,
    HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_WORKFLOW_MASK = 1u << 4,
    HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_WORKFLOW_NAMES = 1u << 5,
    HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_ASSET_PATH = 1u << 6,
    HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_REFERENCE_PROFILE = 1u << 7,
    HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_DOCUMENTATION_ASSET = 1u << 8,
    HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_TEMPLATE_ID = 1u << 9,
    HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_TEMPLATE_ASSET = 1u << 10,
    HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_WORKSPACE_ENTRY = 1u << 11,
    HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_SCHEDULER_ENTRY = 1u << 12,
    HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_PROJECT_ENTRY = 1u << 13,
    HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_BRIDGE_ACTIVE = 1u << 14,
    HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_BRIDGE_NAME = 1u << 15,
    HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_BRIDGE_SCOPE = 1u << 16,
    HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_BRIDGE_REPLACEMENT_PLAN = 1u << 17,
    HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_BRIDGE_EXIT_CONDITION = 1u << 18,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_SAMPLE_MANIFEST_ID = 1u << 0,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_PACKET_ID = 1u << 1,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_STAGE = 1u << 2,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_CASE_ID = 1u << 3,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_DISPLAY_NAME = 1u << 4,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_SCENARIO = 1u << 5,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_PHASE = 1u << 6,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_CAPABILITY_STATE = 1u << 7,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_PUBLIC_SAMPLE = 1u << 8,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_TEMPLATE_ID = 1u << 9,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_TEMPLATE_ASSET = 1u << 10,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_ACCEPTANCE_ASSET = 1u << 11,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_REFERENCE_PROFILE = 1u << 12,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_DOCUMENTATION_ASSET = 1u << 13,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_RUNTIME_ALIGNMENT = 1u << 14,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_WORKSPACE_ENTRY = 1u << 15,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_SCHEDULER_ENTRY = 1u << 16,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_PROJECT_ENTRY = 1u << 17,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_WORKSPACE_ROUTE = 1u << 18,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_SCHEDULER_ROUTE = 1u << 19,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_PROJECT_ROUTE = 1u << 20,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_BRIDGE_ACTIVE = 1u << 21,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_BRIDGE_NAME = 1u << 22,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_BRIDGE_SCOPE = 1u << 23,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_BRIDGE_REPLACEMENT_PLAN = 1u << 24,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_BRIDGE_EXIT_CONDITION = 1u << 25,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_SAMPLE_SPEC_ID = 1u << 26,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_SAMPLE_GRID = 1u << 27,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_SAMPLE_EXTENTS = 1u << 28,
    HALA_EM_STANDARD_CASE_MANIFEST_HAS_SAMPLE_EXCITATION = 1u << 29
};

enum {
    HALA_EM_CASE_MANIFEST_HAS_SAMPLE_MANIFEST_ID = 1u << 0,
    HALA_EM_CASE_MANIFEST_HAS_PACKET_ID = 1u << 1,
    HALA_EM_CASE_MANIFEST_HAS_STAGE = 1u << 2,
    HALA_EM_CASE_MANIFEST_HAS_CASE_ID = 1u << 3,
    HALA_EM_CASE_MANIFEST_HAS_DISPLAY_NAME = 1u << 4,
    HALA_EM_CASE_MANIFEST_HAS_SCENARIO = 1u << 5,
    HALA_EM_CASE_MANIFEST_HAS_PHASE = 1u << 6,
    HALA_EM_CASE_MANIFEST_HAS_CAPABILITY_STATE = 1u << 7,
    HALA_EM_CASE_MANIFEST_HAS_TEMPLATE_ID = 1u << 8,
    HALA_EM_CASE_MANIFEST_HAS_TEMPLATE_ASSET = 1u << 9,
    HALA_EM_CASE_MANIFEST_HAS_ACCEPTANCE_ASSET = 1u << 10,
    HALA_EM_CASE_MANIFEST_HAS_REFERENCE_PROFILE = 1u << 11,
    HALA_EM_CASE_MANIFEST_HAS_DOCUMENTATION_ASSET = 1u << 12,
    HALA_EM_CASE_MANIFEST_HAS_RUNTIME_ALIGNMENT = 1u << 13,
    HALA_EM_CASE_MANIFEST_HAS_WORKSPACE_ENTRY = 1u << 14,
    HALA_EM_CASE_MANIFEST_HAS_SCHEDULER_ENTRY = 1u << 15,
    HALA_EM_CASE_MANIFEST_HAS_PROJECT_ENTRY = 1u << 16,
    HALA_EM_CASE_MANIFEST_HAS_WORKSPACE_ROUTE = 1u << 17,
    HALA_EM_CASE_MANIFEST_HAS_SCHEDULER_ROUTE = 1u << 18,
    HALA_EM_CASE_MANIFEST_HAS_PROJECT_ROUTE = 1u << 19,
    HALA_EM_CASE_MANIFEST_HAS_BRIDGE_ACTIVE = 1u << 20,
    HALA_EM_CASE_MANIFEST_HAS_BRIDGE_NAME = 1u << 21,
    HALA_EM_CASE_MANIFEST_HAS_BRIDGE_SCOPE = 1u << 22,
    HALA_EM_CASE_MANIFEST_HAS_BRIDGE_REPLACEMENT_PLAN = 1u << 23,
    HALA_EM_CASE_MANIFEST_HAS_BRIDGE_EXIT_CONDITION = 1u << 24,
    HALA_EM_CASE_MANIFEST_HAS_SAMPLE_SPEC_ID = 1u << 25,
    HALA_EM_CASE_MANIFEST_HAS_SAMPLE_GRID = 1u << 26,
    HALA_EM_CASE_MANIFEST_HAS_SAMPLE_EXTENTS = 1u << 27,
    HALA_EM_CASE_MANIFEST_HAS_SAMPLE_EXCITATION = 1u << 28
};

#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PACKAGE_ID \
    (1ull << 0)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PACKAGE_KIND \
    (1ull << 1)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_ASSET_PACK_ID \
    (1ull << 2)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_ASSET_PACK_PATH \
    (1ull << 3)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_ASSET_PACK_OBJECTS \
    (1ull << 4)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_ASSET_PACK_TARGETS \
    (1ull << 5)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_ASSET_PACK_STATE \
    (1ull << 6)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_ASSET_PACK_ALLOWS_INTERNAL_INSTANCES \
    (1ull << 7)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_FOUNDATION_PACKET \
    (1ull << 8)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_FOUNDATION_STAGE \
    (1ull << 9)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PHASE \
    (1ull << 10)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_SCHEMA \
    (1ull << 11)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_CAPABILITY_STATE \
    (1ull << 12)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_WORKFLOW_MASK \
    (1ull << 13)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_WORKFLOW_NAMES \
    (1ull << 14)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_RUNTIME_ALIGNMENT \
    (1ull << 15)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_REFERENCE_PROFILES \
    (1ull << 16)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_RECLAIM_POINTS \
    (1ull << 17)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_OBJECT_SEMANTICS \
    (1ull << 18)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_STAGE_DELIVERABLES \
    (1ull << 19)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_EXTERNAL_BRIDGES \
    (1ull << 20)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_RELATIONSHIPS \
    (1ull << 21)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PROMOTION_RULES \
    (1ull << 22)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_FOUNDATION_PROMOTION_TARGET \
    (1ull << 23)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_FOUNDATION_PROMOTION_READY \
    (1ull << 24)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PUBLIC_MASK \
    (1ull << 25)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PUBLIC_CAPABILITIES \
    (1ull << 26)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_INTERNAL_MASK \
    (1ull << 27)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_INTERNAL_VALIDATION \
    (1ull << 28)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PROMOTION_READY_MASK \
    (1ull << 29)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PROMOTION_READY \
    (1ull << 30)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_BRIDGE_ACTIVE \
    (1ull << 31)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_BRIDGE_NAME \
    (1ull << 32)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_BRIDGE_SCOPE \
    (1ull << 33)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_BRIDGE_REPLACEMENT_PLAN \
    (1ull << 34)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_BRIDGE_EXIT_CONDITION \
    (1ull << 35)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_WORKSPACE_READY \
    (1ull << 36)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_SCHEDULER_READY \
    (1ull << 37)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PROJECT_READY \
    (1ull << 38)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_WORKSPACE_ENTRY \
    (1ull << 39)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_SCHEDULER_ENTRY \
    (1ull << 40)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PROJECT_ENTRY \
    (1ull << 41)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_FIELD_OBJECT \
    (1ull << 42)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_BOUNDARY_TABLE \
    (1ull << 43)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_POTENTIAL_RECORD \
    (1ull << 44)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_INTERPRETATION_REPORT \
    (1ull << 45)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_FIELD_MANIFEST_ID \
    (1ull << 46)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_BOUNDARY_MANIFEST_ID \
    (1ull << 47)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_POTENTIAL_MANIFEST_ID \
    (1ull << 48)
#define HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_REPORT_MANIFEST_ID \
    (1ull << 49)

static int32_t hala_em_count_list_entries(const char* text)
{
    const char* cursor;
    int32_t count = 1;

    if (!hala_em_text_present(text) || strcmp(text, "none") == 0) {
        return 0;
    }
    cursor = text;
    while (*cursor != '\0') {
        if (*cursor == ',') {
            count++;
        }
        cursor++;
    }
    return count;
}

static int hala_em_manifest_line_has_key(
    const char* line,
    size_t line_len,
    const char* key)
{
    size_t key_len;

    if (!line || !hala_em_text_present(key)) {
        return 0;
    }
    key_len = strlen(key);
    return line_len >= key_len + 1 &&
           strncmp(line, key, key_len) == 0 &&
           line[key_len] == '=';
}

static int hala_em_manifest_line_has_key_value(
    const char* line,
    size_t line_len,
    const char* key)
{
    size_t key_len;

    if (!hala_em_manifest_line_has_key(line, line_len, key)) {
        return 0;
    }
    key_len = strlen(key);
    return line_len > key_len + 1;
}

static hala_status_t hala_em_manifest_line_copy_value(
    const char* line,
    size_t line_len,
    const char* key,
    int allow_empty,
    char* dst,
    size_t dst_cap)
{
    size_t key_len;
    size_t value_len;
    const char* value;

    if (!dst || dst_cap == 0) {
        return HALA_ERR_INVALID_ARG;
    }
    dst[0] = '\0';
    if (!line || !hala_em_text_present(key)) {
        return HALA_ERR_INVALID_ARG;
    }
    if (allow_empty) {
        if (!hala_em_manifest_line_has_key(line, line_len, key)) {
            return HALA_ERR_INVALID_ARG;
        }
    } else if (!hala_em_manifest_line_has_key_value(line, line_len, key)) {
        return HALA_ERR_INVALID_ARG;
    }
    key_len = strlen(key);
    value = line + key_len + 1;
    value_len = line_len - key_len - 1;
    if (!allow_empty && value_len == 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest field %s is empty",
            key);
    }
    if (value_len + 1 > dst_cap) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest field %s exceeds the frozen summary contract",
            key);
    }
    memcpy(dst, value, value_len);
    dst[value_len] = '\0';
    return HALA_OK;
}

static hala_status_t hala_em_manifest_line_copy_hex_u32(
    const char* line,
    size_t line_len,
    const char* key,
    uint32_t* value)
{
    char buffer[HALA_EM_NAME_CAP];
    unsigned int parsed = 0u;
    char tail = '\0';
    hala_status_t status;

    if (!value) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_em_manifest_line_copy_value(
        line,
        line_len,
        key,
        0,
        buffer,
        sizeof(buffer));
    if (status != HALA_OK) {
        return status;
    }
    if (sscanf(buffer, "0x%X%c", &parsed, &tail) != 1) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "manifest field %s is not valid hexadecimal",
            key);
    }
    *value = (uint32_t)parsed;
    return HALA_OK;
}

static hala_status_t hala_em_manifest_line_copy_int32(
    const char* line,
    size_t line_len,
    const char* key,
    int32_t* value)
{
    char buffer[HALA_EM_NAME_CAP];
    int parsed = 0;
    char tail = '\0';
    hala_status_t status;

    if (!value) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_em_manifest_line_copy_value(
        line,
        line_len,
        key,
        0,
        buffer,
        sizeof(buffer));
    if (status != HALA_OK) {
        return status;
    }
    if (sscanf(buffer, "%d%c", &parsed, &tail) != 1) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "manifest field %s is not a valid integer",
            key);
    }
    *value = (int32_t)parsed;
    return HALA_OK;
}

static hala_status_t hala_em_manifest_line_copy_int64(
    const char* line,
    size_t line_len,
    const char* key,
    int64_t* value)
{
    char buffer[HALA_EM_NAME_CAP];
    long long parsed = 0;
    char tail = '\0';
    hala_status_t status;

    if (!value) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_em_manifest_line_copy_value(
        line,
        line_len,
        key,
        0,
        buffer,
        sizeof(buffer));
    if (status != HALA_OK) {
        return status;
    }
    if (sscanf(buffer, "%lld%c", &parsed, &tail) != 1) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "manifest field %s is not a valid 64-bit integer",
            key);
    }
    *value = (int64_t)parsed;
    return HALA_OK;
}

static hala_status_t hala_em_manifest_line_copy_double(
    const char* line,
    size_t line_len,
    const char* key,
    double* value)
{
    char buffer[HALA_EM_NAME_CAP];
    char* end = NULL;
    double parsed;
    hala_status_t status;

    if (!value) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_em_manifest_line_copy_value(
        line,
        line_len,
        key,
        0,
        buffer,
        sizeof(buffer));
    if (status != HALA_OK) {
        return status;
    }
    parsed = strtod(buffer, &end);
    if (end == buffer || (end && *end != '\0')) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "manifest field %s is not a valid floating-point value",
            key);
    }
    *value = parsed;
    return HALA_OK;
}

static hala_status_t hala_em_manifest_line_copy_perf_quads(
    const char* line,
    size_t line_len,
    const char* key,
    hala_em_perf_metrics_t* metrics)
{
    char buffer[HALA_EM_NOTE_CAP];
    long long prepare = 0;
    long long solve = 0;
    long long post = 0;
    long long total = 0;
    char tail = '\0';
    hala_status_t status;

    if (!metrics) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_em_manifest_line_copy_value(
        line,
        line_len,
        key,
        0,
        buffer,
        sizeof(buffer));
    if (status != HALA_OK) {
        return status;
    }
    if (sscanf(
            buffer,
            "%lld/%lld/%lld/%lld%c",
            &prepare,
            &solve,
            &post,
            &total,
            &tail) != 4) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "manifest field %s is not a valid timing quad",
            key);
    }
    metrics->prepare_us = (int64_t)prepare;
    metrics->solve_us = (int64_t)solve;
    metrics->post_us = (int64_t)post;
    metrics->total_us = (int64_t)total;
    return HALA_OK;
}

static hala_status_t hala_em_manifest_line_copy_package_ref(
    const char* line,
    size_t line_len,
    const char* key,
    char* package_id,
    size_t package_id_cap,
    char* asset_pack_id,
    size_t asset_pack_id_cap)
{
    char buffer[HALA_EM_ID_CAP * 2 + 1];
    char* separator;
    hala_status_t status;

    if (!package_id || package_id_cap == 0 || !asset_pack_id || asset_pack_id_cap == 0) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_em_manifest_line_copy_value(
        line,
        line_len,
        key,
        0,
        buffer,
        sizeof(buffer));
    if (status != HALA_OK) {
        return status;
    }
    separator = strchr(buffer, ':');
    if (!separator || separator == buffer || separator[1] == '\0') {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "manifest field %s is not a valid package reference",
            key);
    }
    *separator = '\0';
    hala_em_copy_text(package_id, package_id_cap, buffer);
    hala_em_copy_text(asset_pack_id, asset_pack_id_cap, separator + 1);
    return HALA_OK;
}

static hala_status_t hala_em_manifest_line_copy_hardware_candidates(
    const char* line,
    size_t line_len,
    hala_em_perf_metrics_t* metrics)
{
    char buffer[HALA_EM_NAME_CAP];
    int avx2 = 0;
    int avx512 = 0;
    int cuda = 0;
    char tail = '\0';
    hala_status_t status;

    if (!metrics) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_em_manifest_line_copy_value(
        line,
        line_len,
        "hardware_candidates",
        0,
        buffer,
        sizeof(buffer));
    if (status != HALA_OK) {
        return status;
    }
    if (sscanf(
            buffer,
            "avx2=%d,avx512=%d,cuda=%d%c",
            &avx2,
            &avx512,
            &cuda,
            &tail) != 3 ||
        !hala_em_binary_flag_valid(avx2) ||
        !hala_em_binary_flag_valid(avx512) ||
        !hala_em_binary_flag_valid(cuda)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "manifest hardware_candidates field is invalid");
    }
    metrics->avx2_candidate = avx2;
    metrics->avx512_candidate = avx512;
    metrics->cuda_candidate = cuda;
    return HALA_OK;
}

static void hala_em_sample_spec_parallel_plate(
    hala_em_sample_spec_t* spec,
    int32_t nx,
    int32_t ny,
    double plate_gap_m,
    double plate_height_m,
    double voltage_v)
{
    if (!spec) {
        return;
    }
    memset(spec, 0, sizeof(*spec));
    hala_em_copy_text(spec->spec_id, sizeof(spec->spec_id),
                      "em.parallel_plate.sample_spec.freeze");
    hala_em_copy_text(spec->grid_kind, sizeof(spec->grid_kind), "rectilinear_grid");
    hala_em_copy_text(spec->u_axis_name, sizeof(spec->u_axis_name), "nx");
    spec->u_axis_count = nx;
    hala_em_copy_text(spec->v_axis_name, sizeof(spec->v_axis_name), "ny");
    spec->v_axis_count = ny;
    hala_em_copy_text(spec->extent_u_name, sizeof(spec->extent_u_name), "plate_gap_m");
    spec->extent_u_value = plate_gap_m;
    hala_em_copy_text(spec->extent_v_name, sizeof(spec->extent_v_name), "plate_height_m");
    spec->extent_v_value = plate_height_m;
    hala_em_copy_text(spec->excitation_name, sizeof(spec->excitation_name), "voltage_v");
    spec->excitation_value = voltage_v;
}

static void hala_em_sample_spec_wire_bias(
    hala_em_sample_spec_t* spec,
    int32_t nr,
    int32_t ntheta,
    double inner_radius_m,
    double outer_radius_m,
    double current_a)
{
    if (!spec) {
        return;
    }
    memset(spec, 0, sizeof(*spec));
    hala_em_copy_text(spec->spec_id, sizeof(spec->spec_id),
                      "em.wire_bias.sample_spec.freeze");
    hala_em_copy_text(spec->grid_kind, sizeof(spec->grid_kind), "polar_grid");
    hala_em_copy_text(spec->u_axis_name, sizeof(spec->u_axis_name), "nr");
    spec->u_axis_count = nr;
    hala_em_copy_text(spec->v_axis_name, sizeof(spec->v_axis_name), "ntheta");
    spec->v_axis_count = ntheta;
    hala_em_copy_text(spec->extent_u_name, sizeof(spec->extent_u_name), "inner_radius_m");
    spec->extent_u_value = inner_radius_m;
    hala_em_copy_text(spec->extent_v_name, sizeof(spec->extent_v_name), "outer_radius_m");
    spec->extent_v_value = outer_radius_m;
    hala_em_copy_text(spec->excitation_name, sizeof(spec->excitation_name), "current_a");
    spec->excitation_value = current_a;
}

static hala_status_t hala_em_sample_spec_parse_grid(
    const char* text,
    hala_em_sample_spec_t* spec,
    const char* context)
{
    char grid_kind[HALA_EM_NAME_CAP];
    char u_axis_name[HALA_EM_NAME_CAP];
    char v_axis_name[HALA_EM_NAME_CAP];
    int32_t u_axis_count = 0;
    int32_t v_axis_count = 0;
    char tail = '\0';

    if (!hala_em_text_present(text) || !spec) {
        return HALA_ERR_INVALID_ARG;
    }
    if (sscanf(text,
               "%63[^:]:%63[^=]=%d,%63[^=]=%d%c",
               grid_kind,
               u_axis_name,
               &u_axis_count,
               v_axis_name,
               &v_axis_count,
               &tail) != 5) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "%s sample_grid is invalid",
            context);
    }

    hala_em_copy_text(spec->grid_kind, sizeof(spec->grid_kind), grid_kind);
    hala_em_copy_text(spec->u_axis_name, sizeof(spec->u_axis_name), u_axis_name);
    spec->u_axis_count = u_axis_count;
    hala_em_copy_text(spec->v_axis_name, sizeof(spec->v_axis_name), v_axis_name);
    spec->v_axis_count = v_axis_count;
    return HALA_OK;
}

static hala_status_t hala_em_sample_spec_parse_extents(
    const char* text,
    hala_em_sample_spec_t* spec,
    const char* context)
{
    char extent_u_name[HALA_EM_NAME_CAP];
    char extent_v_name[HALA_EM_NAME_CAP];
    double extent_u_value = 0.0;
    double extent_v_value = 0.0;
    char tail = '\0';

    if (!hala_em_text_present(text) || !spec) {
        return HALA_ERR_INVALID_ARG;
    }
    if (sscanf(text,
               "%63[^=]=%lf,%63[^=]=%lf%c",
               extent_u_name,
               &extent_u_value,
               extent_v_name,
               &extent_v_value,
               &tail) != 4) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "%s sample_extents is invalid",
            context);
    }

    hala_em_copy_text(spec->extent_u_name, sizeof(spec->extent_u_name), extent_u_name);
    spec->extent_u_value = extent_u_value;
    hala_em_copy_text(spec->extent_v_name, sizeof(spec->extent_v_name), extent_v_name);
    spec->extent_v_value = extent_v_value;
    return HALA_OK;
}

static hala_status_t hala_em_sample_spec_parse_excitation(
    const char* text,
    hala_em_sample_spec_t* spec,
    const char* context)
{
    char excitation_name[HALA_EM_NAME_CAP];
    double excitation_value = 0.0;
    char tail = '\0';

    if (!hala_em_text_present(text) || !spec) {
        return HALA_ERR_INVALID_ARG;
    }
    if (sscanf(text,
               "%63[^=]=%lf%c",
               excitation_name,
               &excitation_value,
               &tail) != 2) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "%s sample_excitation is invalid",
            context);
    }

    hala_em_copy_text(spec->excitation_name, sizeof(spec->excitation_name), excitation_name);
    spec->excitation_value = excitation_value;
    return HALA_OK;
}

static hala_status_t hala_em_sample_spec_validate_summary(
    const hala_em_sample_spec_t* spec,
    hala_em_scenario_t scenario,
    const char* context)
{
    if (!spec) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!hala_em_text_present(spec->spec_id) ||
        !hala_em_text_present(spec->grid_kind) ||
        !hala_em_text_present(spec->u_axis_name) ||
        !hala_em_text_present(spec->v_axis_name) ||
        !hala_em_text_present(spec->extent_u_name) ||
        !hala_em_text_present(spec->extent_v_name) ||
        !hala_em_text_present(spec->excitation_name) ||
        spec->u_axis_count <= 0 ||
        spec->v_axis_count <= 0 ||
        !hala_em_is_finite(spec->extent_u_value) ||
        !hala_em_is_finite(spec->extent_v_value) ||
        !hala_em_is_finite(spec->excitation_value)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "%s sample_spec is incomplete",
            context);
    }
    if (scenario == HALA_EM_SCENARIO_TEACHING_SAMPLE) {
        if (strcmp(spec->spec_id, "em.parallel_plate.sample_spec.freeze") != 0 ||
            strcmp(spec->grid_kind, "rectilinear_grid") != 0 ||
            strcmp(spec->u_axis_name, "nx") != 0 ||
            strcmp(spec->v_axis_name, "ny") != 0 ||
            strcmp(spec->extent_u_name, "plate_gap_m") != 0 ||
            strcmp(spec->extent_v_name, "plate_height_m") != 0 ||
            strcmp(spec->excitation_name, "voltage_v") != 0 ||
            spec->u_axis_count < 2 ||
            spec->v_axis_count < 2 ||
            spec->extent_u_value <= 0.0 ||
            spec->extent_v_value <= 0.0 ||
            fabs(spec->excitation_value) <= 1e-18) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "%s sample_spec drifted from the frozen teaching sample contract",
                context);
        }
        return HALA_OK;
    }
    if (scenario == HALA_EM_SCENARIO_HARMONIC_BRIDGE) {
        if (strcmp(spec->spec_id, "em.wire_bias.sample_spec.freeze") != 0 ||
            strcmp(spec->grid_kind, "polar_grid") != 0 ||
            strcmp(spec->u_axis_name, "nr") != 0 ||
            strcmp(spec->v_axis_name, "ntheta") != 0 ||
            strcmp(spec->extent_u_name, "inner_radius_m") != 0 ||
            strcmp(spec->extent_v_name, "outer_radius_m") != 0 ||
            strcmp(spec->excitation_name, "current_a") != 0 ||
            spec->u_axis_count < 2 ||
            spec->v_axis_count < 3 ||
            spec->extent_u_value <= 0.0 ||
            spec->extent_v_value <= spec->extent_u_value ||
            fabs(spec->excitation_value) <= 1e-18) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "%s sample_spec drifted from the frozen harmonic bridge contract",
                context);
        }
        return HALA_OK;
    }

    return hala_em_fail(
        HALA_EM_STATUS_PACKAGE_FAIL,
        "%s sample_spec scenario is invalid",
        context);
}

static hala_status_t hala_em_sample_spec_default_for_scenario(
    hala_em_scenario_t scenario,
    hala_em_sample_spec_t* spec,
    const char* context)
{
    if (!spec) {
        return HALA_ERR_INVALID_ARG;
    }
    if (scenario == HALA_EM_SCENARIO_TEACHING_SAMPLE) {
        hala_em_sample_spec_parallel_plate(spec, 9, 7, 0.02, 0.06, 5.0);
        return HALA_OK;
    }
    if (scenario == HALA_EM_SCENARIO_HARMONIC_BRIDGE) {
        hala_em_sample_spec_wire_bias(spec, 8, 12, 0.01, 0.05, 2.0);
        return HALA_OK;
    }
    return hala_em_fail(
        HALA_EM_STATUS_PACKAGE_FAIL,
        "%s sample_spec scenario has no frozen default",
        context);
}

static int hala_em_sample_spec_equal(
    const hala_em_sample_spec_t* lhs,
    const hala_em_sample_spec_t* rhs)
{
    double tolerance;

    if (!lhs || !rhs) {
        return 0;
    }
    tolerance = 1e-12;
    return strcmp(lhs->spec_id, rhs->spec_id) == 0 &&
           strcmp(lhs->grid_kind, rhs->grid_kind) == 0 &&
           strcmp(lhs->u_axis_name, rhs->u_axis_name) == 0 &&
           lhs->u_axis_count == rhs->u_axis_count &&
           strcmp(lhs->v_axis_name, rhs->v_axis_name) == 0 &&
           lhs->v_axis_count == rhs->v_axis_count &&
           strcmp(lhs->extent_u_name, rhs->extent_u_name) == 0 &&
           fabs(lhs->extent_u_value - rhs->extent_u_value) <= tolerance &&
           strcmp(lhs->extent_v_name, rhs->extent_v_name) == 0 &&
           fabs(lhs->extent_v_value - rhs->extent_v_value) <= tolerance &&
           strcmp(lhs->excitation_name, rhs->excitation_name) == 0 &&
           fabs(lhs->excitation_value - rhs->excitation_value) <= tolerance;
}

static hala_status_t hala_em_sample_spec_validate_case(
    const hala_em_standard_case_t* sample)
{
    const hala_em_sample_spec_t* spec;
    const double* coordinates;
    const double* amplitudes;
    int64_t expected_sample_count;
    int64_t i;
    double expected_reference_scale;
    double tolerance;

    if (!sample) {
        return HALA_ERR_INVALID_ARG;
    }
    spec = &sample->sample_spec;
    coordinates = sample->field_object && sample->field_object->coordinates
                      ? (const double*)sample->field_object->coordinates->data
                      : NULL;
    amplitudes = sample->boundary_table && sample->boundary_table->amplitudes
                     ? (const double*)sample->boundary_table->amplitudes->data
                     : NULL;
    if (!coordinates || !amplitudes) {
        return hala_em_fail(
            HALA_EM_STATUS_INVALID_OBJECT,
            "standard case sample_spec requires populated field and boundary arrays");
    }

    expected_sample_count =
        (int64_t)spec->u_axis_count * (int64_t)spec->v_axis_count;
    if (expected_sample_count <= 0 ||
        sample->field_object->sample_count != expected_sample_count ||
        sample->potential_record->sample_count != expected_sample_count) {
        return hala_em_fail(
            HALA_EM_STATUS_INVALID_OBJECT,
            "standard case sample_spec count does not match the frozen objects");
    }

    if (sample->scenario == HALA_EM_SCENARIO_TEACHING_SAMPLE) {
        double min_x = coordinates[0];
        double max_x = coordinates[0];
        double min_y = coordinates[1];
        double max_y = coordinates[1];

        for (i = 1; i < expected_sample_count; i++) {
            double x = coordinates[3 * i + 0];
            double y = coordinates[3 * i + 1];
            if (x < min_x) {
                min_x = x;
            }
            if (x > max_x) {
                max_x = x;
            }
            if (y < min_y) {
                min_y = y;
            }
            if (y > max_y) {
                max_y = y;
            }
        }

        expected_reference_scale = fabs(spec->excitation_value / spec->extent_u_value);
        tolerance = fabs(expected_reference_scale) * 1e-9 + 1e-12;
        if (sample->phase != HALA_EM_PHASE_ELECTROSTATIC ||
            fabs(min_x) > 1e-12 ||
            fabs(min_y) > 1e-12 ||
            fabs(max_x - spec->extent_u_value) > (fabs(spec->extent_u_value) * 1e-9 + 1e-12) ||
            fabs(max_y - spec->extent_v_value) > (fabs(spec->extent_v_value) * 1e-9 + 1e-12) ||
            fabs(sample->field_object->reference_scale - expected_reference_scale) > tolerance ||
            fabs(amplitudes[0] - spec->excitation_value) >
                (fabs(spec->excitation_value) * 1e-9 + 1e-12)) {
            return hala_em_fail(
                HALA_EM_STATUS_INVALID_OBJECT,
                "standard case sample_spec drifted from the frozen teaching sample objects");
        }
        return HALA_OK;
    }

    if (sample->scenario == HALA_EM_SCENARIO_HARMONIC_BRIDGE) {
        double min_radius = hypot(coordinates[0], coordinates[1]);
        double max_radius = min_radius;

        for (i = 1; i < expected_sample_count; i++) {
            double radius = hypot(coordinates[3 * i + 0], coordinates[3 * i + 1]);
            if (radius < min_radius) {
                min_radius = radius;
            }
            if (radius > max_radius) {
                max_radius = radius;
            }
        }

        expected_reference_scale =
            HALA_EM_MU0 * fabs(spec->excitation_value) /
            (2.0 * M_PI * spec->extent_u_value);
        tolerance = fabs(expected_reference_scale) * 1e-9 + 1e-12;
        if (sample->phase != HALA_EM_PHASE_MAGNETOSTATIC ||
            fabs(min_radius - spec->extent_u_value) >
                (fabs(spec->extent_u_value) * 1e-9 + 1e-12) ||
            fabs(max_radius - spec->extent_v_value) >
                (fabs(spec->extent_v_value) * 1e-9 + 1e-12) ||
            fabs(sample->field_object->reference_scale - expected_reference_scale) > tolerance ||
            fabs(amplitudes[0] - spec->excitation_value) >
                (fabs(spec->excitation_value) * 1e-9 + 1e-12)) {
            return hala_em_fail(
                HALA_EM_STATUS_INVALID_OBJECT,
                "standard case sample_spec drifted from the frozen harmonic bridge objects");
        }
        return HALA_OK;
    }

    return hala_em_fail(
        HALA_EM_STATUS_INVALID_OBJECT,
        "standard case sample_spec scenario is invalid");
}

static int hala_em_stage_from_name(const char* text, hala_em_stage_t* stage)
{
    if (!hala_em_text_present(text) || !stage) {
        return 0;
    }
    if (strcmp(text, hala_em_stage_name(HALA_EM_STAGE_FOUNDATION_FREEZE)) == 0) {
        *stage = HALA_EM_STAGE_FOUNDATION_FREEZE;
        return 1;
    }
    if (strcmp(text, hala_em_stage_name(HALA_EM_STAGE_FIRST_BATCH_USABLE)) == 0) {
        *stage = HALA_EM_STAGE_FIRST_BATCH_USABLE;
        return 1;
    }
    if (strcmp(text, hala_em_stage_name(HALA_EM_STAGE_CROSS_MODULE_COORDINATION)) == 0) {
        *stage = HALA_EM_STAGE_CROSS_MODULE_COORDINATION;
        return 1;
    }
    if (strcmp(text, hala_em_stage_name(HALA_EM_STAGE_PERFORMANCE_CLOSURE)) == 0) {
        *stage = HALA_EM_STAGE_PERFORMANCE_CLOSURE;
        return 1;
    }
    return 0;
}

static int hala_em_scenario_from_name(const char* text, hala_em_scenario_t* scenario)
{
    if (!hala_em_text_present(text) || !scenario) {
        return 0;
    }
    if (strcmp(text, hala_em_scenario_name(HALA_EM_SCENARIO_TEACHING_SAMPLE)) == 0) {
        *scenario = HALA_EM_SCENARIO_TEACHING_SAMPLE;
        return 1;
    }
    if (strcmp(text, hala_em_scenario_name(HALA_EM_SCENARIO_HARMONIC_BRIDGE)) == 0) {
        *scenario = HALA_EM_SCENARIO_HARMONIC_BRIDGE;
        return 1;
    }
    return 0;
}

static int hala_em_phase_from_name(const char* text, hala_em_phase_t* phase)
{
    if (!hala_em_text_present(text) || !phase) {
        return 0;
    }
    if (strcmp(text, hala_em_phase_name(HALA_EM_PHASE_ELECTROSTATIC)) == 0) {
        *phase = HALA_EM_PHASE_ELECTROSTATIC;
        return 1;
    }
    if (strcmp(text, hala_em_phase_name(HALA_EM_PHASE_MAGNETOSTATIC)) == 0) {
        *phase = HALA_EM_PHASE_MAGNETOSTATIC;
        return 1;
    }
    return 0;
}

static int hala_em_package_kind_from_name(
    const char* text,
    hala_em_package_kind_t* kind)
{
    if (!hala_em_text_present(text) || !kind) {
        return 0;
    }
    if (strcmp(text, hala_em_package_kind_name(HALA_EM_PACKAGE_RESULT_OBJECT)) == 0) {
        *kind = HALA_EM_PACKAGE_RESULT_OBJECT;
        return 1;
    }
    if (strcmp(text, hala_em_package_kind_name(HALA_EM_PACKAGE_SOLVER_CACHE)) == 0) {
        *kind = HALA_EM_PACKAGE_SOLVER_CACHE;
        return 1;
    }
    if (strcmp(text, hala_em_package_kind_name(HALA_EM_PACKAGE_REGRESSION_SAMPLE)) == 0) {
        *kind = HALA_EM_PACKAGE_REGRESSION_SAMPLE;
        return 1;
    }
    return 0;
}

static int hala_em_object_kind_from_name(const char* text, hala_em_object_kind_t* kind)
{
    if (!hala_em_text_present(text) || !kind) {
        return 0;
    }
    if (strcmp(text, hala_em_object_kind_name(HALA_EM_OBJECT_FIELD)) == 0) {
        *kind = HALA_EM_OBJECT_FIELD;
        return 1;
    }
    if (strcmp(text, hala_em_object_kind_name(HALA_EM_OBJECT_BOUNDARY_TABLE)) == 0) {
        *kind = HALA_EM_OBJECT_BOUNDARY_TABLE;
        return 1;
    }
    if (strcmp(text, hala_em_object_kind_name(HALA_EM_OBJECT_POTENTIAL_RECORD)) == 0) {
        *kind = HALA_EM_OBJECT_POTENTIAL_RECORD;
        return 1;
    }
    if (strcmp(text, hala_em_object_kind_name(HALA_EM_OBJECT_INTERPRETATION_REPORT)) == 0) {
        *kind = HALA_EM_OBJECT_INTERPRETATION_REPORT;
        return 1;
    }
    return 0;
}

static int hala_em_capability_state_from_name(
    const char* text,
    hala_em_capability_state_t* state)
{
    if (!hala_em_text_present(text) || !state) {
        return 0;
    }
    if (strcmp(text, hala_em_capability_state_name(HALA_EM_CAPABILITY_INTERNAL_ONLY)) == 0) {
        *state = HALA_EM_CAPABILITY_INTERNAL_ONLY;
        return 1;
    }
    if (strcmp(text, hala_em_capability_state_name(HALA_EM_CAPABILITY_PUBLIC_FREEZE)) == 0) {
        *state = HALA_EM_CAPABILITY_PUBLIC_FREEZE;
        return 1;
    }
    if (strcmp(text, hala_em_capability_state_name(HALA_EM_CAPABILITY_MAINLINE_READY)) == 0) {
        *state = HALA_EM_CAPABILITY_MAINLINE_READY;
        return 1;
    }
    return 0;
}

static hala_status_t hala_em_foundation_packet_summary_apply_line(
    hala_em_foundation_packet_summary_t* summary,
    uint32_t* required_flags,
    const char* line,
    size_t line_len)
{
    char value[HALA_EM_REPORT_CAP];
    hala_status_t status;

    if (!summary || !required_flags || !line) {
        return HALA_ERR_INVALID_ARG;
    }

    if (hala_em_manifest_line_has_key_value(line, line_len, "packet_id")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "packet_id",
            0,
            summary->packet_id,
            sizeof(summary->packet_id));
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_PACKET_ID;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "stage")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "stage",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (!hala_em_stage_from_name(value, &summary->stage)) {
            return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet stage is invalid");
        }
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_STAGE;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "version_tag")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "version_tag",
            0,
            summary->version_tag,
            sizeof(summary->version_tag));
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_VERSION_TAG;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "public_capabilities")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "public_capabilities",
            0,
            summary->public_capabilities,
            sizeof(summary->public_capabilities));
        if (status != HALA_OK) {
            return status;
        }
        summary->public_capability_count =
            hala_em_count_list_entries(summary->public_capabilities);
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_PUBLIC_CAPABILITIES;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "internal_validation")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "internal_validation",
            0,
            summary->internal_validation,
            sizeof(summary->internal_validation));
        if (status != HALA_OK) {
            return status;
        }
        summary->internal_validation_count =
            hala_em_count_list_entries(summary->internal_validation);
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_INTERNAL_VALIDATION;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "formal_objects")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "formal_objects",
            0,
            summary->formal_objects,
            sizeof(summary->formal_objects));
        if (status != HALA_OK) {
            return status;
        }
        summary->formal_object_count = hala_em_count_list_entries(summary->formal_objects);
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_FORMAL_OBJECTS;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workflows")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "workflows",
            0,
            summary->workflows,
            sizeof(summary->workflows));
        if (status != HALA_OK) {
            return status;
        }
        summary->workflow_count = hala_em_count_list_entries(summary->workflows);
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_WORKFLOWS;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_gates")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "acceptance_gates",
            0,
            summary->acceptance_gates,
            sizeof(summary->acceptance_gates));
        if (status != HALA_OK) {
            return status;
        }
        summary->acceptance_gate_count =
            hala_em_count_list_entries(summary->acceptance_gates);
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_ACCEPTANCE_GATES;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "runtime_alignment")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "runtime_alignment",
            0,
            summary->runtime_alignment,
            sizeof(summary->runtime_alignment));
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_RUNTIME_ALIGNMENT;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "reference_profiles")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "reference_profiles",
            0,
            summary->reference_profiles,
            sizeof(summary->reference_profiles));
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_REFERENCE_PROFILES;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "documentation_assets")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "documentation_assets",
            0,
            summary->documentation_assets,
            sizeof(summary->documentation_assets));
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_DOCUMENTATION_ASSETS;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "diagnostic_tags")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "diagnostic_tags",
            0,
            summary->diagnostic_tags,
            sizeof(summary->diagnostic_tags));
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_DIAGNOSTIC_TAGS;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "reclaim_points")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "reclaim_points",
            0,
            summary->reclaim_points,
            sizeof(summary->reclaim_points));
        if (status != HALA_OK) {
            return status;
        }
        summary->reclaim_point_count = hala_em_count_list_entries(summary->reclaim_points);
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_RECLAIM_POINTS;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "object_semantics")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "object_semantics",
            0,
            summary->object_semantics,
            sizeof(summary->object_semantics));
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_OBJECT_SEMANTICS;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "asset_packs")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "asset_packs",
            0,
            summary->asset_packs,
            sizeof(summary->asset_packs));
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_ASSET_PACKS;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "stage_deliverables")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "stage_deliverables",
            0,
            summary->stage_deliverables,
            sizeof(summary->stage_deliverables));
        if (status != HALA_OK) {
            return status;
        }
        summary->stage_deliverable_count =
            hala_em_count_list_entries(summary->stage_deliverables);
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_STAGE_DELIVERABLES;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "templates")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "templates",
            0,
            summary->templates,
            sizeof(summary->templates));
        if (status != HALA_OK) {
            return status;
        }
        summary->template_count = hala_em_count_list_entries(summary->templates);
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_TEMPLATES;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_cases")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "acceptance_cases",
            0,
            summary->acceptance_cases,
            sizeof(summary->acceptance_cases));
        if (status != HALA_OK) {
            return status;
        }
        summary->acceptance_case_count =
            hala_em_count_list_entries(summary->acceptance_cases);
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_ACCEPTANCE_CASES;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "integration_routes")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "integration_routes",
            0,
            summary->integration_routes,
            sizeof(summary->integration_routes));
        if (status != HALA_OK) {
            return status;
        }
        summary->integration_route_count =
            hala_em_count_list_entries(summary->integration_routes);
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_INTEGRATION_ROUTES;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "hardware_lanes")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "hardware_lanes",
            0,
            summary->hardware_lanes,
            sizeof(summary->hardware_lanes));
        if (status != HALA_OK) {
            return status;
        }
        summary->hardware_lane_count = hala_em_count_list_entries(summary->hardware_lanes);
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_HARDWARE_LANES;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "external_bridges")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "external_bridges",
            0,
            summary->external_bridges,
            sizeof(summary->external_bridges));
        if (status != HALA_OK) {
            return status;
        }
        summary->external_bridge_count =
            hala_em_count_list_entries(summary->external_bridges);
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_EXTERNAL_BRIDGES;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "relationships")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "relationships",
            0,
            summary->relationships,
            sizeof(summary->relationships));
        if (status != HALA_OK) {
            return status;
        }
        summary->relationship_count = hala_em_count_list_entries(summary->relationships);
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_RELATIONSHIPS;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "promotion_rules")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "promotion_rules",
            0,
            summary->promotion_rules,
            sizeof(summary->promotion_rules));
        if (status != HALA_OK) {
            return status;
        }
        summary->promotion_rule_count = hala_em_count_list_entries(summary->promotion_rules);
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_PROMOTION_RULES;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "foundation_readiness_target")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "foundation_readiness_target",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (!hala_em_stage_from_name(value, &summary->readiness_target)) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "foundation packet readiness target is invalid");
        }
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_READINESS_TARGET;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "foundation_promotion_ready")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "foundation_promotion_ready",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (strcmp(value, "0") == 0) {
            summary->promotion_ready = 0;
        } else if (strcmp(value, "1") == 0) {
            summary->promotion_ready = 1;
        } else {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "foundation packet promotion_ready is invalid");
        }
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_PROMOTION_READY;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "blocking_items")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "blocking_items",
            0,
            summary->blocking_items,
            sizeof(summary->blocking_items));
        if (status != HALA_OK) {
            return status;
        }
        summary->blocking_item_count = hala_em_count_list_entries(summary->blocking_items);
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_BLOCKING_ITEMS;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "bridge_name")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "bridge_name",
            0,
            summary->bridge_name,
            sizeof(summary->bridge_name));
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_BRIDGE_NAME;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "bridge_scope")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "bridge_scope",
            0,
            summary->bridge_scope,
            sizeof(summary->bridge_scope));
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_BRIDGE_SCOPE;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "bridge_replacement_plan")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "bridge_replacement_plan",
            0,
            summary->bridge_replacement_plan,
            sizeof(summary->bridge_replacement_plan));
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_BRIDGE_REPLACEMENT_PLAN;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "bridge_exit_condition")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "bridge_exit_condition",
            0,
            summary->bridge_exit_condition,
            sizeof(summary->bridge_exit_condition));
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_PACKET_HAS_BRIDGE_EXIT_CONDITION;
        return HALA_OK;
    }
    return HALA_OK;
}

static hala_status_t hala_em_foundation_packet_summary_validate(
    const hala_em_foundation_packet_summary_t* summary)
{
    const hala_em_foundation_packet_t* packet = hala_em_foundation_packet();
    char expected[HALA_EM_REPORT_CAP];
    size_t used;
    int32_t i;
    hala_status_t status;

    if (!summary || !packet || !packet->readiness || !packet->external_bridge_plan) {
        return HALA_ERR_INVALID_ARG;
    }
    if (strcmp(summary->packet_id, packet->packet_id) != 0) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet id does not match the frozen packet");
    }
    if (summary->stage != packet->stage) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet stage does not match the frozen packet");
    }
    if (strcmp(summary->version_tag, packet->version_tag) != 0) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet version tag does not match the frozen packet");
    }

    hala_em_describe_string_list(
        packet->public_capabilities,
        packet->public_capability_count,
        expected,
        sizeof(expected));
    if (strcmp(summary->public_capabilities, expected) != 0 ||
        summary->public_capability_count != packet->public_capability_count) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet public capabilities drifted");
    }

    hala_em_describe_string_list(
        packet->internal_validation_capabilities,
        packet->internal_validation_capability_count,
        expected,
        sizeof(expected));
    if (strcmp(summary->internal_validation, expected) != 0 ||
        summary->internal_validation_count != packet->internal_validation_capability_count) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet internal validation list drifted");
    }

    expected[0] = '\0';
    used = 0;
    for (i = 0; i < packet->formal_object_count; i++) {
        status = hala_em_buffer_append(
            expected,
            sizeof(expected),
            &used,
            "%s%s",
            i == 0 ? "" : ",",
            packet->formal_objects[i].object_id);
        if (status != HALA_OK) {
            return status;
        }
    }
    if (strcmp(summary->formal_objects, expected) != 0 ||
        summary->formal_object_count != packet->formal_object_count) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet formal objects drifted");
    }

    expected[0] = '\0';
    used = 0;
    for (i = 0; i < packet->workflow_count; i++) {
        status = hala_em_buffer_append(
            expected,
            sizeof(expected),
            &used,
            "%s%s",
            i == 0 ? "" : ",",
            packet->workflows[i].workflow_id);
        if (status != HALA_OK) {
            return status;
        }
    }
    if (strcmp(summary->workflows, expected) != 0 ||
        summary->workflow_count != packet->workflow_count) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet workflows drifted");
    }

    expected[0] = '\0';
    used = 0;
    for (i = 0; i < packet->acceptance_gate_count; i++) {
        status = hala_em_buffer_append(
            expected,
            sizeof(expected),
            &used,
            "%s%s:%s",
            i == 0 ? "" : ",",
            packet->acceptance_gates[i].gate_id,
            hala_em_gate_dimension_name(packet->acceptance_gates[i].dimension));
        if (status != HALA_OK) {
            return status;
        }
    }
    if (strcmp(summary->acceptance_gates, expected) != 0 ||
        summary->acceptance_gate_count != packet->acceptance_gate_count) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet acceptance gates drifted");
    }

    hala_em_describe_string_list(
        packet->runtime_alignment,
        packet->runtime_alignment_count,
        expected,
        sizeof(expected));
    if (strcmp(summary->runtime_alignment, expected) != 0) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet runtime alignment drifted");
    }

    hala_em_describe_string_list(
        packet->reference_profiles,
        packet->reference_profile_count,
        expected,
        sizeof(expected));
    if (strcmp(summary->reference_profiles, expected) != 0) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet reference profiles drifted");
    }

    hala_em_describe_string_list(
        packet->documentation_assets,
        packet->documentation_asset_count,
        expected,
        sizeof(expected));
    if (strcmp(summary->documentation_assets, expected) != 0) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet documentation assets drifted");
    }

    expected[0] = '\0';
    used = 0;
    for (i = 0; i < packet->diagnostic_tag_count; i++) {
        status = hala_em_buffer_append(
            expected,
            sizeof(expected),
            &used,
            "%s%s",
            i == 0 ? "" : ",",
            packet->diagnostic_tags[i].tag_id);
        if (status != HALA_OK) {
            return status;
        }
    }
    if (strcmp(summary->diagnostic_tags, expected) != 0) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet diagnostic tags drifted");
    }

    expected[0] = '\0';
    used = 0;
    for (i = 0; i < packet->reclaim_point_count; i++) {
        status = hala_em_buffer_append(
            expected,
            sizeof(expected),
            &used,
            "%s%s:%s",
            i == 0 ? "" : ",",
            packet->reclaim_points[i].reclaim_id,
            packet->reclaim_points[i].shared_layer);
        if (status != HALA_OK) {
            return status;
        }
    }
    if (strcmp(summary->reclaim_points, expected) != 0 ||
        summary->reclaim_point_count != packet->reclaim_point_count) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet reclaim points drifted");
    }

    hala_em_describe_object_semantics(
        packet->object_semantics,
        packet->object_semantic_count,
        expected,
        sizeof(expected));
    if (strcmp(summary->object_semantics, expected) != 0) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet object semantics drifted");
    }

    hala_em_describe_asset_pack_contracts(
        packet->asset_pack_contracts,
        packet->asset_pack_contract_count,
        expected,
        sizeof(expected));
    if (strcmp(summary->asset_packs, expected) != 0) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet asset packs drifted");
    }

    hala_em_describe_stage_deliverables(
        packet->stage_deliverables,
        packet->stage_deliverable_count,
        expected,
        sizeof(expected));
    if (strcmp(summary->stage_deliverables, expected) != 0 ||
        summary->stage_deliverable_count != packet->stage_deliverable_count) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet stage deliverables drifted");
    }

    expected[0] = '\0';
    used = 0;
    for (i = 0; i < packet->template_asset_count; i++) {
        status = hala_em_buffer_append(
            expected,
            sizeof(expected),
            &used,
            "%s%s",
            i == 0 ? "" : ",",
            packet->template_assets[i].template_id);
        if (status != HALA_OK) {
            return status;
        }
    }
    if (strcmp(summary->templates, expected) != 0 ||
        summary->template_count != packet->template_asset_count) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet templates drifted");
    }

    expected[0] = '\0';
    used = 0;
    for (i = 0; i < packet->acceptance_case_count; i++) {
        status = hala_em_buffer_append(
            expected,
            sizeof(expected),
            &used,
            "%s%s:%s",
            i == 0 ? "" : ",",
            packet->acceptance_cases[i].case_id,
            hala_em_scenario_name(packet->acceptance_cases[i].scenario));
        if (status != HALA_OK) {
            return status;
        }
    }
    if (strcmp(summary->acceptance_cases, expected) != 0 ||
        summary->acceptance_case_count != packet->acceptance_case_count) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet acceptance cases drifted");
    }

    expected[0] = '\0';
    used = 0;
    for (i = 0; i < packet->integration_route_count; i++) {
        status = hala_em_buffer_append(
            expected,
            sizeof(expected),
            &used,
            "%s%s",
            i == 0 ? "" : ",",
            packet->integration_routes[i].entry_id);
        if (status != HALA_OK) {
            return status;
        }
    }
    if (strcmp(summary->integration_routes, expected) != 0 ||
        summary->integration_route_count != packet->integration_route_count) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet integration routes drifted");
    }

    expected[0] = '\0';
    used = 0;
    for (i = 0; i < packet->hardware_lane_count; i++) {
        status = hala_em_buffer_append(
            expected,
            sizeof(expected),
            &used,
            "%s%s",
            i == 0 ? "" : ",",
            packet->hardware_lanes[i].lane_id);
        if (status != HALA_OK) {
            return status;
        }
    }
    if (strcmp(summary->hardware_lanes, expected) != 0 ||
        summary->hardware_lane_count != packet->hardware_lane_count) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet hardware lanes drifted");
    }

    hala_em_describe_external_bridges(
        packet->external_bridges,
        packet->external_bridge_count,
        expected,
        sizeof(expected));
    if (strcmp(summary->external_bridges, expected) != 0 ||
        summary->external_bridge_count != packet->external_bridge_count) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet external bridges drifted");
    }

    expected[0] = '\0';
    used = 0;
    for (i = 0; i < packet->relationship_contract_count; i++) {
        status = hala_em_buffer_append(
            expected,
            sizeof(expected),
            &used,
            "%s%s:%s",
            i == 0 ? "" : ",",
            packet->relationship_contracts[i].relation_id,
            packet->relationship_contracts[i].counterpart);
        if (status != HALA_OK) {
            return status;
        }
    }
    if (strcmp(summary->relationships, expected) != 0 ||
        summary->relationship_count != packet->relationship_contract_count) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet relationships drifted");
    }

    hala_em_describe_promotion_rules(
        packet->promotion_rules,
        packet->promotion_rule_count,
        expected,
        sizeof(expected));
    if (strcmp(summary->promotion_rules, expected) != 0 ||
        summary->promotion_rule_count != packet->promotion_rule_count) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet promotion rules drifted");
    }

    if (summary->readiness_target != packet->readiness->promotion_target) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet readiness target drifted");
    }
    if (!hala_em_binary_flag_valid(summary->promotion_ready) ||
        summary->promotion_ready != packet->readiness->promotion_ready) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet promotion_ready drifted");
    }

    hala_em_describe_string_list(
        packet->readiness->blocking_items,
        packet->readiness->blocking_item_count,
        expected,
        sizeof(expected));
    if (strcmp(summary->blocking_items, expected) != 0 ||
        summary->blocking_item_count != packet->readiness->blocking_item_count) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet blocking items drifted");
    }

    if (strcmp(summary->bridge_name, packet->external_bridge_plan->bridge_name) != 0 ||
        strcmp(summary->bridge_scope, packet->external_bridge_plan->scope) != 0 ||
        strcmp(summary->bridge_replacement_plan, packet->external_bridge_plan->replacement_plan) != 0 ||
        strcmp(summary->bridge_exit_condition, packet->external_bridge_plan->exit_condition) != 0) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation packet bridge plan drifted");
    }
    return HALA_OK;
}

static hala_status_t hala_em_formal_object_ledger_summary_apply_line(
    hala_em_formal_object_ledger_summary_t* summary,
    uint32_t* required_flags,
    uint32_t object_required_flags[HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_CAP],
    const char* line,
    size_t line_len)
{
    char key[64];
    char value[HALA_EM_REPORT_CAP];
    int32_t i;
    int32_t number;
    char tail;
    hala_status_t status;

    if (!summary || !required_flags || !object_required_flags || !line) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_em_manifest_line_has_key(line, line_len, "ledger_id")) {
        *required_flags |= HALA_EM_FORMAL_OBJECT_LEDGER_HAS_LEDGER_ID;
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "ledger_id",
            1,
            summary->ledger_id,
            sizeof(summary->ledger_id));
    }
    if (hala_em_manifest_line_has_key(line, line_len, "packet_id")) {
        *required_flags |= HALA_EM_FORMAL_OBJECT_LEDGER_HAS_PACKET_ID;
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "packet_id",
            1,
            summary->packet_id,
            sizeof(summary->packet_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "stage")) {
        *required_flags |= HALA_EM_FORMAL_OBJECT_LEDGER_HAS_STAGE;
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "stage",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (!hala_em_stage_from_name(value, &summary->stage)) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "formal object ledger stage is invalid");
        }
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "object_count")) {
        *required_flags |= HALA_EM_FORMAL_OBJECT_LEDGER_HAS_OBJECT_COUNT;
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "object_count",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (sscanf(value, "%d%c", &number, &tail) != 1 || number < 0 ||
            number > HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_CAP) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "formal object ledger object_count is invalid");
        }
        summary->object_count = number;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key(line, line_len, "result_pack_ledger")) {
        *required_flags |= HALA_EM_FORMAL_OBJECT_LEDGER_HAS_RESULT_PACK_LEDGER;
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "result_pack_ledger",
            1,
            summary->result_pack_ledger,
            sizeof(summary->result_pack_ledger));
    }
    if (hala_em_manifest_line_has_key(line, line_len, "solver_cache_pack_ledger")) {
        *required_flags |= HALA_EM_FORMAL_OBJECT_LEDGER_HAS_SOLVER_CACHE_PACK_LEDGER;
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "solver_cache_pack_ledger",
            1,
            summary->solver_cache_pack_ledger,
            sizeof(summary->solver_cache_pack_ledger));
    }
    if (hala_em_manifest_line_has_key(line, line_len, "regression_pack_ledger")) {
        *required_flags |= HALA_EM_FORMAL_OBJECT_LEDGER_HAS_REGRESSION_PACK_LEDGER;
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "regression_pack_ledger",
            1,
            summary->regression_pack_ledger,
            sizeof(summary->regression_pack_ledger));
    }

    for (i = 0; i < HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_CAP; i++) {
        hala_em_formal_object_ledger_object_summary_t* entry = &summary->objects[i];

        (void)snprintf(key, sizeof(key), "object[%d].object_id", i);
        if (hala_em_manifest_line_has_key(line, line_len, key)) {
            object_required_flags[i] |= HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_OBJECT_ID;
            return hala_em_manifest_line_copy_value(
                line, line_len, key, 1, entry->object_id, sizeof(entry->object_id));
        }
        (void)snprintf(key, sizeof(key), "object[%d].semantic_id", i);
        if (hala_em_manifest_line_has_key(line, line_len, key)) {
            object_required_flags[i] |= HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_SEMANTIC_ID;
            return hala_em_manifest_line_copy_value(
                line, line_len, key, 1, entry->semantic_id, sizeof(entry->semantic_id));
        }
        (void)snprintf(key, sizeof(key), "object[%d].object_kind", i);
        if (hala_em_manifest_line_has_key_value(line, line_len, key)) {
            object_required_flags[i] |= HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_OBJECT_KIND;
            status = hala_em_manifest_line_copy_value(line, line_len, key, 0, value, sizeof(value));
            if (status != HALA_OK) {
                return status;
            }
            if (!hala_em_object_kind_from_name(value, &entry->object_kind)) {
                return hala_em_fail(
                    HALA_EM_STATUS_PACKAGE_FAIL,
                    "formal object ledger object[%d] object_kind is invalid",
                    i);
            }
            return HALA_OK;
        }
        (void)snprintf(key, sizeof(key), "object[%d].display_name", i);
        if (hala_em_manifest_line_has_key(line, line_len, key)) {
            object_required_flags[i] |= HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_DISPLAY_NAME;
            return hala_em_manifest_line_copy_value(
                line, line_len, key, 1, entry->display_name, sizeof(entry->display_name));
        }
        (void)snprintf(key, sizeof(key), "object[%d].capability_state", i);
        if (hala_em_manifest_line_has_key_value(line, line_len, key)) {
            object_required_flags[i] |= HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_CAPABILITY_STATE;
            status = hala_em_manifest_line_copy_value(line, line_len, key, 0, value, sizeof(value));
            if (status != HALA_OK) {
                return status;
            }
            if (!hala_em_capability_state_from_name(value, &entry->capability_state)) {
                return hala_em_fail(
                    HALA_EM_STATUS_PACKAGE_FAIL,
                    "formal object ledger object[%d] capability_state is invalid",
                    i);
            }
            return HALA_OK;
        }
        (void)snprintf(key, sizeof(key), "object[%d].workflow_names", i);
        if (hala_em_manifest_line_has_key(line, line_len, key)) {
            object_required_flags[i] |= HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_WORKFLOW_NAMES;
            return hala_em_manifest_line_copy_value(
                line, line_len, key, 1, entry->workflow_names, sizeof(entry->workflow_names));
        }
        (void)snprintf(key, sizeof(key), "object[%d].asset_path", i);
        if (hala_em_manifest_line_has_key(line, line_len, key)) {
            object_required_flags[i] |= HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_ASSET_PATH;
            return hala_em_manifest_line_copy_value(
                line, line_len, key, 1, entry->asset_path, sizeof(entry->asset_path));
        }
        (void)snprintf(key, sizeof(key), "object[%d].naming_contract", i);
        if (hala_em_manifest_line_has_key(line, line_len, key)) {
            object_required_flags[i] |= HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_NAMING_CONTRACT;
            return hala_em_manifest_line_copy_value(
                line, line_len, key, 1, entry->naming_contract, sizeof(entry->naming_contract));
        }
        (void)snprintf(key, sizeof(key), "object[%d].version_contract", i);
        if (hala_em_manifest_line_has_key(line, line_len, key)) {
            object_required_flags[i] |= HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_VERSION_CONTRACT;
            return hala_em_manifest_line_copy_value(
                line, line_len, key, 1, entry->version_contract, sizeof(entry->version_contract));
        }
        (void)snprintf(key, sizeof(key), "object[%d].parameter_scope", i);
        if (hala_em_manifest_line_has_key(line, line_len, key)) {
            object_required_flags[i] |= HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_PARAMETER_SCOPE;
            return hala_em_manifest_line_copy_value(
                line, line_len, key, 1, entry->parameter_scope, sizeof(entry->parameter_scope));
        }
        (void)snprintf(key, sizeof(key), "object[%d].result_interpretation", i);
        if (hala_em_manifest_line_has_key(line, line_len, key)) {
            object_required_flags[i] |= HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_RESULT_INTERPRETATION;
            return hala_em_manifest_line_copy_value(
                line,
                line_len,
                key,
                1,
                entry->result_interpretation,
                sizeof(entry->result_interpretation));
        }
        (void)snprintf(key, sizeof(key), "object[%d].primary_pack", i);
        if (hala_em_manifest_line_has_key(line, line_len, key)) {
            object_required_flags[i] |= HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_PRIMARY_PACK;
            return hala_em_manifest_line_copy_value(
                line, line_len, key, 1, entry->primary_pack, sizeof(entry->primary_pack));
        }
        (void)snprintf(key, sizeof(key), "object[%d].regression_pack", i);
        if (hala_em_manifest_line_has_key(line, line_len, key)) {
            object_required_flags[i] |= HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_REGRESSION_PACK;
            return hala_em_manifest_line_copy_value(
                line, line_len, key, 1, entry->regression_pack, sizeof(entry->regression_pack));
        }
        (void)snprintf(key, sizeof(key), "object[%d].workspace_route", i);
        if (hala_em_manifest_line_has_key(line, line_len, key)) {
            object_required_flags[i] |= HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_WORKSPACE_ROUTE;
            return hala_em_manifest_line_copy_value(
                line, line_len, key, 1, entry->workspace_route, sizeof(entry->workspace_route));
        }
        (void)snprintf(key, sizeof(key), "object[%d].scheduler_route", i);
        if (hala_em_manifest_line_has_key(line, line_len, key)) {
            object_required_flags[i] |= HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_SCHEDULER_ROUTE;
            return hala_em_manifest_line_copy_value(
                line, line_len, key, 1, entry->scheduler_route, sizeof(entry->scheduler_route));
        }
        (void)snprintf(key, sizeof(key), "object[%d].project_route", i);
        if (hala_em_manifest_line_has_key(line, line_len, key)) {
            object_required_flags[i] |= HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_PROJECT_ROUTE;
            return hala_em_manifest_line_copy_value(
                line, line_len, key, 1, entry->project_route, sizeof(entry->project_route));
        }
        (void)snprintf(key, sizeof(key), "object[%d].acceptance_gates", i);
        if (hala_em_manifest_line_has_key(line, line_len, key)) {
            object_required_flags[i] |= HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_ACCEPTANCE_GATES;
            return hala_em_manifest_line_copy_value(
                line, line_len, key, 1, entry->acceptance_gates, sizeof(entry->acceptance_gates));
        }
        (void)snprintf(key, sizeof(key), "object[%d].shared_foundation_contract", i);
        if (hala_em_manifest_line_has_key(line, line_len, key)) {
            object_required_flags[i] |=
                HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_SHARED_FOUNDATION_CONTRACT;
            return hala_em_manifest_line_copy_value(
                line,
                line_len,
                key,
                1,
                entry->shared_foundation_contract,
                sizeof(entry->shared_foundation_contract));
        }
        (void)snprintf(key, sizeof(key), "object[%d].writeback_target", i);
        if (hala_em_manifest_line_has_key(line, line_len, key)) {
            object_required_flags[i] |= HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_WRITEBACK_TARGET;
            return hala_em_manifest_line_copy_value(
                line, line_len, key, 1, entry->writeback_target, sizeof(entry->writeback_target));
        }
        (void)snprintf(key, sizeof(key), "object[%d].reference_profile", i);
        if (hala_em_manifest_line_has_key(line, line_len, key)) {
            object_required_flags[i] |= HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_REFERENCE_PROFILE;
            return hala_em_manifest_line_copy_value(
                line, line_len, key, 1, entry->reference_profile, sizeof(entry->reference_profile));
        }
    }

    return HALA_OK;
}

static hala_status_t hala_em_formal_object_ledger_summary_validate(
    const hala_em_formal_object_ledger_summary_t* summary,
    uint32_t required_flags,
    const uint32_t object_required_flags[HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_CAP])
{
    static const struct {
        uint32_t bit;
        const char* field_name;
    } required_descs[] = {
        { HALA_EM_FORMAL_OBJECT_LEDGER_HAS_LEDGER_ID, "ledger_id" },
        { HALA_EM_FORMAL_OBJECT_LEDGER_HAS_PACKET_ID, "packet_id" },
        { HALA_EM_FORMAL_OBJECT_LEDGER_HAS_STAGE, "stage" },
        { HALA_EM_FORMAL_OBJECT_LEDGER_HAS_OBJECT_COUNT, "object_count" },
        { HALA_EM_FORMAL_OBJECT_LEDGER_HAS_RESULT_PACK_LEDGER, "result_pack_ledger" },
        { HALA_EM_FORMAL_OBJECT_LEDGER_HAS_SOLVER_CACHE_PACK_LEDGER, "solver_cache_pack_ledger" },
        { HALA_EM_FORMAL_OBJECT_LEDGER_HAS_REGRESSION_PACK_LEDGER, "regression_pack_ledger" }
    };
    static const struct {
        uint32_t bit;
        const char* field_name;
    } object_required_descs[] = {
        { HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_OBJECT_ID, "object_id" },
        { HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_SEMANTIC_ID, "semantic_id" },
        { HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_OBJECT_KIND, "object_kind" },
        { HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_DISPLAY_NAME, "display_name" },
        { HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_CAPABILITY_STATE, "capability_state" },
        { HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_WORKFLOW_NAMES, "workflow_names" },
        { HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_ASSET_PATH, "asset_path" },
        { HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_NAMING_CONTRACT, "naming_contract" },
        { HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_VERSION_CONTRACT, "version_contract" },
        { HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_PARAMETER_SCOPE, "parameter_scope" },
        { HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_RESULT_INTERPRETATION, "result_interpretation" },
        { HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_PRIMARY_PACK, "primary_pack" },
        { HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_REGRESSION_PACK, "regression_pack" },
        { HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_WORKSPACE_ROUTE, "workspace_route" },
        { HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_SCHEDULER_ROUTE, "scheduler_route" },
        { HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_PROJECT_ROUTE, "project_route" },
        { HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_ACCEPTANCE_GATES, "acceptance_gates" },
        { HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_SHARED_FOUNDATION_CONTRACT,
          "shared_foundation_contract" },
        { HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_WRITEBACK_TARGET, "writeback_target" },
        { HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_HAS_REFERENCE_PROFILE, "reference_profile" }
    };
    const hala_em_foundation_packet_t* packet;
    hala_status_t status;
    int32_t i;

    if (!summary || !object_required_flags) {
        return HALA_ERR_INVALID_ARG;
    }
    for (i = 0; i < HALA_EM_COUNT_OF(required_descs); i++) {
        if ((required_flags & required_descs[i].bit) == 0u) {
            return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                                "formal object ledger is missing %s",
                                required_descs[i].field_name);
        }
    }
    if (strcmp(summary->ledger_id, "em.formal_object_ledger") != 0) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                            "formal object ledger ledger_id is invalid");
    }

    status = hala_em_foundation_packet_validate();
    if (status != HALA_OK) {
        return status;
    }
    packet = hala_em_foundation_packet();
    if (!packet) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT,
                            "formal object ledger foundation packet is unavailable");
    }
    if (packet->formal_object_count > HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_CAP) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                            "formal object ledger object capacity is too small");
    }
    if (strcmp(summary->packet_id, packet->packet_id) != 0 ||
        summary->stage != packet->stage ||
        summary->object_count != packet->formal_object_count) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                            "formal object ledger header does not match the frozen packet");
    }
    if (strcmp(summary->result_pack_ledger,
               hala_em_expected_object_ids_for_package_kind(HALA_EM_PACKAGE_RESULT_OBJECT)) != 0 ||
        strcmp(summary->solver_cache_pack_ledger,
               hala_em_expected_object_ids_for_package_kind(HALA_EM_PACKAGE_SOLVER_CACHE)) != 0 ||
        strcmp(summary->regression_pack_ledger,
               hala_em_expected_object_ids_for_package_kind(HALA_EM_PACKAGE_REGRESSION_SAMPLE)) !=
            0) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                            "formal object ledger pack ledgers do not match the frozen packet");
    }

    for (i = 0; i < summary->object_count; i++) {
        const hala_em_formal_object_ledger_object_summary_t* entry = &summary->objects[i];
        const hala_em_formal_object_contract_t* object = &packet->formal_objects[i];
        const hala_em_object_semantics_contract_t* semantic =
            hala_em_find_object_semantics_in_packet(packet, object->object_id);
        char workflow_names[HALA_EM_NOTE_CAP];
        int32_t j;

        for (j = 0; j < HALA_EM_COUNT_OF(object_required_descs); j++) {
            if ((object_required_flags[i] & object_required_descs[j].bit) == 0u) {
                return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                                    "formal object ledger object[%d] is missing %s",
                                    i,
                                    object_required_descs[j].field_name);
            }
        }
        if (!semantic) {
            return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                                "formal object ledger object[%d] semantic is missing from the frozen packet",
                                i);
        }
        workflow_names[0] = '\0';
        status = hala_em_workflow_mask_describe(
            object->workflow_mask, workflow_names, sizeof(workflow_names));
        if (status != HALA_OK) {
            return status;
        }
        if (strcmp(entry->object_id, object->object_id) != 0) {
            return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                                "formal object ledger object[%d] ordering does not match the frozen packet",
                                i);
        }
        if (semantic->capability_state != object->capability_state ||
            strcmp(entry->semantic_id, semantic->semantic_id) != 0 ||
            entry->object_kind != object->object_kind ||
            strcmp(entry->display_name, object->display_name) != 0 ||
            entry->capability_state != object->capability_state ||
            strcmp(entry->workflow_names, workflow_names) != 0 ||
            strcmp(entry->asset_path, object->asset_path) != 0 ||
            strcmp(entry->naming_contract, semantic->naming_contract) != 0 ||
            strcmp(entry->version_contract, semantic->version_contract) != 0 ||
            strcmp(entry->parameter_scope, semantic->parameter_scope) != 0 ||
            strcmp(entry->result_interpretation, semantic->result_interpretation) != 0 ||
            strcmp(entry->primary_pack, semantic->primary_pack_id) != 0 ||
            strcmp(entry->regression_pack, semantic->regression_pack_id) != 0 ||
            strcmp(entry->workspace_route, semantic->workspace_route_id) != 0 ||
            strcmp(entry->scheduler_route, semantic->scheduler_route_id) != 0 ||
            strcmp(entry->project_route, semantic->project_route_id) != 0 ||
            strcmp(entry->acceptance_gates, semantic->acceptance_gate_ids) != 0 ||
            strcmp(entry->shared_foundation_contract, semantic->shared_foundation_contract) != 0 ||
            strcmp(entry->writeback_target, semantic->writeback_target) != 0 ||
            strcmp(entry->reference_profile, semantic->reference_profile) != 0) {
            return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                                "formal object ledger object[%d] does not match the frozen packet",
                                i);
        }
    }

    return HALA_OK;
}

static hala_status_t hala_em_standard_case_catalog_summary_apply_line(
    hala_em_standard_case_catalog_summary_t* summary,
    uint32_t* required_flags,
    uint32_t case_required_flags[HALA_EM_STANDARD_CASE_CATALOG_CASE_CAP],
    const char* line,
    size_t line_len)
{
    char key[64];
    char value[HALA_EM_NAME_CAP];
    int32_t i;
    int32_t number;
    unsigned int workflow_mask;
    char tail;
    hala_status_t status;

    if (!summary || !required_flags || !case_required_flags || !line) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "catalog_id")) {
        *required_flags |= HALA_EM_STANDARD_CASE_CATALOG_HAS_CATALOG_ID;
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "catalog_id",
            0,
            summary->catalog_id,
            sizeof(summary->catalog_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "packet_id")) {
        *required_flags |= HALA_EM_STANDARD_CASE_CATALOG_HAS_PACKET_ID;
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "packet_id",
            0,
            summary->packet_id,
            sizeof(summary->packet_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "stage")) {
        *required_flags |= HALA_EM_STANDARD_CASE_CATALOG_HAS_STAGE;
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "stage",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (!hala_em_stage_from_name(value, &summary->stage)) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "standard case catalog stage is invalid");
        }
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "case_count")) {
        *required_flags |= HALA_EM_STANDARD_CASE_CATALOG_HAS_CASE_COUNT;
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "case_count",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (sscanf(value, "%d%c", &number, &tail) != 1 || number < 0 ||
            number > HALA_EM_STANDARD_CASE_CATALOG_CASE_CAP) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "standard case catalog case_count is invalid");
        }
        summary->case_count = number;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "template_count")) {
        *required_flags |= HALA_EM_STANDARD_CASE_CATALOG_HAS_TEMPLATE_COUNT;
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "template_count",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (sscanf(value, "%d%c", &number, &tail) != 1 || number < 0 ||
            number > INT_MAX / 2) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "standard case catalog template_count is invalid");
        }
        summary->template_count = number;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workspace_entry")) {
        *required_flags |= HALA_EM_STANDARD_CASE_CATALOG_HAS_WORKSPACE_ENTRY;
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "workspace_entry",
            0,
            summary->workspace_entry,
            sizeof(summary->workspace_entry));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workspace_target")) {
        *required_flags |= HALA_EM_STANDARD_CASE_CATALOG_HAS_WORKSPACE_TARGET;
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "workspace_target",
            0,
            summary->workspace_target,
            sizeof(summary->workspace_target));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workspace_primary_object")) {
        *required_flags |= HALA_EM_STANDARD_CASE_CATALOG_HAS_WORKSPACE_PRIMARY_OBJECT;
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "workspace_primary_object",
            0,
            summary->workspace_primary_object,
            sizeof(summary->workspace_primary_object));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workspace_asset_path")) {
        *required_flags |= HALA_EM_STANDARD_CASE_CATALOG_HAS_WORKSPACE_ASSET_PATH;
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "workspace_asset_path",
            0,
            summary->workspace_asset_path,
            sizeof(summary->workspace_asset_path));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scheduler_entry")) {
        *required_flags |= HALA_EM_STANDARD_CASE_CATALOG_HAS_SCHEDULER_ENTRY;
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "scheduler_entry",
            0,
            summary->scheduler_entry,
            sizeof(summary->scheduler_entry));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scheduler_target")) {
        *required_flags |= HALA_EM_STANDARD_CASE_CATALOG_HAS_SCHEDULER_TARGET;
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "scheduler_target",
            0,
            summary->scheduler_target,
            sizeof(summary->scheduler_target));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scheduler_primary_object")) {
        *required_flags |= HALA_EM_STANDARD_CASE_CATALOG_HAS_SCHEDULER_PRIMARY_OBJECT;
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "scheduler_primary_object",
            0,
            summary->scheduler_primary_object,
            sizeof(summary->scheduler_primary_object));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scheduler_asset_path")) {
        *required_flags |= HALA_EM_STANDARD_CASE_CATALOG_HAS_SCHEDULER_ASSET_PATH;
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "scheduler_asset_path",
            0,
            summary->scheduler_asset_path,
            sizeof(summary->scheduler_asset_path));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "project_entry")) {
        *required_flags |= HALA_EM_STANDARD_CASE_CATALOG_HAS_PROJECT_ENTRY;
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "project_entry",
            0,
            summary->project_entry,
            sizeof(summary->project_entry));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "project_target")) {
        *required_flags |= HALA_EM_STANDARD_CASE_CATALOG_HAS_PROJECT_TARGET;
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "project_target",
            0,
            summary->project_target,
            sizeof(summary->project_target));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "project_primary_object")) {
        *required_flags |= HALA_EM_STANDARD_CASE_CATALOG_HAS_PROJECT_PRIMARY_OBJECT;
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "project_primary_object",
            0,
            summary->project_primary_object,
            sizeof(summary->project_primary_object));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "project_asset_path")) {
        *required_flags |= HALA_EM_STANDARD_CASE_CATALOG_HAS_PROJECT_ASSET_PATH;
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "project_asset_path",
            0,
            summary->project_asset_path,
            sizeof(summary->project_asset_path));
    }

    for (i = 0; i < HALA_EM_STANDARD_CASE_CATALOG_CASE_CAP; i++) {
        hala_em_standard_case_catalog_case_summary_t* entry = &summary->cases[i];

        (void)snprintf(key, sizeof(key), "case[%d].case_id", i);
        if (hala_em_manifest_line_has_key_value(line, line_len, key)) {
            case_required_flags[i] |= HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_CASE_ID;
            return hala_em_manifest_line_copy_value(
                line,
                line_len,
                key,
                0,
                entry->case_id,
                sizeof(entry->case_id));
        }
        (void)snprintf(key, sizeof(key), "case[%d].scenario", i);
        if (hala_em_manifest_line_has_key_value(line, line_len, key)) {
            case_required_flags[i] |= HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_SCENARIO;
            status = hala_em_manifest_line_copy_value(line, line_len, key, 0, value, sizeof(value));
            if (status != HALA_OK) {
                return status;
            }
            if (!hala_em_scenario_from_name(value, &entry->scenario)) {
                return hala_em_fail(
                    HALA_EM_STATUS_PACKAGE_FAIL,
                    "standard case catalog case[%d] scenario is invalid",
                    i);
            }
            return HALA_OK;
        }
        (void)snprintf(key, sizeof(key), "case[%d].capability_state", i);
        if (hala_em_manifest_line_has_key_value(line, line_len, key)) {
            case_required_flags[i] |= HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_CAPABILITY_STATE;
            status = hala_em_manifest_line_copy_value(line, line_len, key, 0, value, sizeof(value));
            if (status != HALA_OK) {
                return status;
            }
            if (!hala_em_capability_state_from_name(value, &entry->capability_state)) {
                return hala_em_fail(
                    HALA_EM_STATUS_PACKAGE_FAIL,
                    "standard case catalog case[%d] capability_state is invalid",
                    i);
            }
            return HALA_OK;
        }
        (void)snprintf(key, sizeof(key), "case[%d].public_sample", i);
        if (hala_em_manifest_line_has_key_value(line, line_len, key)) {
            case_required_flags[i] |= HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_PUBLIC_SAMPLE;
            status = hala_em_manifest_line_copy_value(line, line_len, key, 0, value, sizeof(value));
            if (status != HALA_OK) {
                return status;
            }
            if (strcmp(value, "0") == 0) {
                entry->public_sample = 0;
            } else if (strcmp(value, "1") == 0) {
                entry->public_sample = 1;
            } else {
                return hala_em_fail(
                    HALA_EM_STATUS_PACKAGE_FAIL,
                    "standard case catalog case[%d] public_sample is invalid",
                    i);
            }
            return HALA_OK;
        }
        (void)snprintf(key, sizeof(key), "case[%d].workflow_mask", i);
        if (hala_em_manifest_line_has_key_value(line, line_len, key)) {
            case_required_flags[i] |= HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_WORKFLOW_MASK;
            status = hala_em_manifest_line_copy_value(line, line_len, key, 0, value, sizeof(value));
            if (status != HALA_OK) {
                return status;
            }
            if (sscanf(value, "0x%X%c", &workflow_mask, &tail) != 1) {
                return hala_em_fail(
                    HALA_EM_STATUS_PACKAGE_FAIL,
                    "standard case catalog case[%d] workflow_mask is invalid",
                    i);
            }
            entry->workflow_mask = (uint32_t)workflow_mask;
            return HALA_OK;
        }
        (void)snprintf(key, sizeof(key), "case[%d].workflow_names", i);
        if (hala_em_manifest_line_has_key_value(line, line_len, key)) {
            case_required_flags[i] |= HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_WORKFLOW_NAMES;
            return hala_em_manifest_line_copy_value(
                line,
                line_len,
                key,
                0,
                entry->workflow_names,
                sizeof(entry->workflow_names));
        }
        (void)snprintf(key, sizeof(key), "case[%d].asset_path", i);
        if (hala_em_manifest_line_has_key_value(line, line_len, key)) {
            case_required_flags[i] |= HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_ASSET_PATH;
            return hala_em_manifest_line_copy_value(
                line,
                line_len,
                key,
                0,
                entry->asset_path,
                sizeof(entry->asset_path));
        }
        (void)snprintf(key, sizeof(key), "case[%d].reference_profile", i);
        if (hala_em_manifest_line_has_key_value(line, line_len, key)) {
            case_required_flags[i] |= HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_REFERENCE_PROFILE;
            return hala_em_manifest_line_copy_value(
                line,
                line_len,
                key,
                0,
                entry->reference_profile,
                sizeof(entry->reference_profile));
        }
        (void)snprintf(key, sizeof(key), "case[%d].documentation_asset", i);
        if (hala_em_manifest_line_has_key_value(line, line_len, key)) {
            case_required_flags[i] |= HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_DOCUMENTATION_ASSET;
            return hala_em_manifest_line_copy_value(
                line,
                line_len,
                key,
                0,
                entry->documentation_asset,
                sizeof(entry->documentation_asset));
        }
        (void)snprintf(key, sizeof(key), "case[%d].template_id", i);
        if (hala_em_manifest_line_has_key_value(line, line_len, key)) {
            case_required_flags[i] |= HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_TEMPLATE_ID;
            return hala_em_manifest_line_copy_value(
                line,
                line_len,
                key,
                0,
                entry->template_id,
                sizeof(entry->template_id));
        }
        (void)snprintf(key, sizeof(key), "case[%d].template_asset", i);
        if (hala_em_manifest_line_has_key_value(line, line_len, key)) {
            case_required_flags[i] |= HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_TEMPLATE_ASSET;
            return hala_em_manifest_line_copy_value(
                line,
                line_len,
                key,
                0,
                entry->template_asset,
                sizeof(entry->template_asset));
        }
        (void)snprintf(key, sizeof(key), "case[%d].workspace_entry", i);
        if (hala_em_manifest_line_has_key_value(line, line_len, key)) {
            case_required_flags[i] |= HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_WORKSPACE_ENTRY;
            return hala_em_manifest_line_copy_value(
                line,
                line_len,
                key,
                0,
                entry->workspace_entry,
                sizeof(entry->workspace_entry));
        }
        (void)snprintf(key, sizeof(key), "case[%d].scheduler_entry", i);
        if (hala_em_manifest_line_has_key_value(line, line_len, key)) {
            case_required_flags[i] |= HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_SCHEDULER_ENTRY;
            return hala_em_manifest_line_copy_value(
                line,
                line_len,
                key,
                0,
                entry->scheduler_entry,
                sizeof(entry->scheduler_entry));
        }
        (void)snprintf(key, sizeof(key), "case[%d].project_entry", i);
        if (hala_em_manifest_line_has_key_value(line, line_len, key)) {
            case_required_flags[i] |= HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_PROJECT_ENTRY;
            return hala_em_manifest_line_copy_value(
                line,
                line_len,
                key,
                0,
                entry->project_entry,
                sizeof(entry->project_entry));
        }
        (void)snprintf(key, sizeof(key), "case[%d].bridge_active", i);
        if (hala_em_manifest_line_has_key_value(line, line_len, key)) {
            case_required_flags[i] |= HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_BRIDGE_ACTIVE;
            status = hala_em_manifest_line_copy_value(line, line_len, key, 0, value, sizeof(value));
            if (status != HALA_OK) {
                return status;
            }
            if (strcmp(value, "0") == 0) {
                entry->bridge_active = 0;
            } else if (strcmp(value, "1") == 0) {
                entry->bridge_active = 1;
            } else {
                return hala_em_fail(
                    HALA_EM_STATUS_PACKAGE_FAIL,
                    "standard case catalog case[%d] bridge_active is invalid",
                    i);
            }
            return HALA_OK;
        }
        (void)snprintf(key, sizeof(key), "case[%d].bridge_name", i);
        if (hala_em_manifest_line_has_key(line, line_len, key)) {
            case_required_flags[i] |= HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_BRIDGE_NAME;
            return hala_em_manifest_line_copy_value(
                line,
                line_len,
                key,
                1,
                entry->bridge_name,
                sizeof(entry->bridge_name));
        }
        (void)snprintf(key, sizeof(key), "case[%d].bridge_scope", i);
        if (hala_em_manifest_line_has_key(line, line_len, key)) {
            case_required_flags[i] |= HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_BRIDGE_SCOPE;
            return hala_em_manifest_line_copy_value(
                line,
                line_len,
                key,
                1,
                entry->bridge_scope,
                sizeof(entry->bridge_scope));
        }
        (void)snprintf(key, sizeof(key), "case[%d].bridge_replacement_plan", i);
        if (hala_em_manifest_line_has_key(line, line_len, key)) {
            case_required_flags[i] |=
                HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_BRIDGE_REPLACEMENT_PLAN;
            return hala_em_manifest_line_copy_value(
                line,
                line_len,
                key,
                1,
                entry->bridge_replacement_plan,
                sizeof(entry->bridge_replacement_plan));
        }
        (void)snprintf(key, sizeof(key), "case[%d].bridge_exit_condition", i);
        if (hala_em_manifest_line_has_key(line, line_len, key)) {
            case_required_flags[i] |= HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_BRIDGE_EXIT_CONDITION;
            return hala_em_manifest_line_copy_value(
                line,
                line_len,
                key,
                1,
                entry->bridge_exit_condition,
                sizeof(entry->bridge_exit_condition));
        }
    }
    return HALA_OK;
}

static hala_status_t hala_em_standard_case_catalog_summary_validate(
    const hala_em_standard_case_catalog_summary_t* summary,
    uint32_t required_flags,
    const uint32_t case_required_flags[HALA_EM_STANDARD_CASE_CATALOG_CASE_CAP])
{
    static const struct {
        uint32_t bit;
        const char* field_name;
    } required_descs[] = {
        { HALA_EM_STANDARD_CASE_CATALOG_HAS_CATALOG_ID, "catalog_id" },
        { HALA_EM_STANDARD_CASE_CATALOG_HAS_PACKET_ID, "packet_id" },
        { HALA_EM_STANDARD_CASE_CATALOG_HAS_STAGE, "stage" },
        { HALA_EM_STANDARD_CASE_CATALOG_HAS_CASE_COUNT, "case_count" },
        { HALA_EM_STANDARD_CASE_CATALOG_HAS_TEMPLATE_COUNT, "template_count" },
        { HALA_EM_STANDARD_CASE_CATALOG_HAS_WORKSPACE_ENTRY, "workspace_entry" },
        { HALA_EM_STANDARD_CASE_CATALOG_HAS_WORKSPACE_TARGET, "workspace_target" },
        { HALA_EM_STANDARD_CASE_CATALOG_HAS_WORKSPACE_PRIMARY_OBJECT, "workspace_primary_object" },
        { HALA_EM_STANDARD_CASE_CATALOG_HAS_WORKSPACE_ASSET_PATH, "workspace_asset_path" },
        { HALA_EM_STANDARD_CASE_CATALOG_HAS_SCHEDULER_ENTRY, "scheduler_entry" },
        { HALA_EM_STANDARD_CASE_CATALOG_HAS_SCHEDULER_TARGET, "scheduler_target" },
        { HALA_EM_STANDARD_CASE_CATALOG_HAS_SCHEDULER_PRIMARY_OBJECT, "scheduler_primary_object" },
        { HALA_EM_STANDARD_CASE_CATALOG_HAS_SCHEDULER_ASSET_PATH, "scheduler_asset_path" },
        { HALA_EM_STANDARD_CASE_CATALOG_HAS_PROJECT_ENTRY, "project_entry" },
        { HALA_EM_STANDARD_CASE_CATALOG_HAS_PROJECT_TARGET, "project_target" },
        { HALA_EM_STANDARD_CASE_CATALOG_HAS_PROJECT_PRIMARY_OBJECT, "project_primary_object" },
        { HALA_EM_STANDARD_CASE_CATALOG_HAS_PROJECT_ASSET_PATH, "project_asset_path" }
    };
    static const struct {
        uint32_t bit;
        const char* field_name;
    } case_required_descs[] = {
        { HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_CASE_ID, "case_id" },
        { HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_SCENARIO, "scenario" },
        { HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_CAPABILITY_STATE, "capability_state" },
        { HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_PUBLIC_SAMPLE, "public_sample" },
        { HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_WORKFLOW_MASK, "workflow_mask" },
        { HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_WORKFLOW_NAMES, "workflow_names" },
        { HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_ASSET_PATH, "asset_path" },
        { HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_REFERENCE_PROFILE, "reference_profile" },
        { HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_DOCUMENTATION_ASSET, "documentation_asset" },
        { HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_TEMPLATE_ID, "template_id" },
        { HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_TEMPLATE_ASSET, "template_asset" },
        { HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_WORKSPACE_ENTRY, "workspace_entry" },
        { HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_SCHEDULER_ENTRY, "scheduler_entry" },
        { HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_PROJECT_ENTRY, "project_entry" },
        { HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_BRIDGE_ACTIVE, "bridge_active" },
        { HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_BRIDGE_NAME, "bridge_name" },
        { HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_BRIDGE_SCOPE, "bridge_scope" },
        { HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_BRIDGE_REPLACEMENT_PLAN, "bridge_replacement_plan" },
        { HALA_EM_STANDARD_CASE_CATALOG_CASE_HAS_BRIDGE_EXIT_CONDITION, "bridge_exit_condition" }
    };
    const hala_em_foundation_packet_t* packet;
    const hala_em_integration_route_t* workspace_route;
    const hala_em_integration_route_t* scheduler_route;
    const hala_em_integration_route_t* project_route;
    int32_t i;

    if (!summary || !case_required_flags) {
        return HALA_ERR_INVALID_ARG;
    }
    for (i = 0; i < HALA_EM_COUNT_OF(required_descs); i++) {
        if ((required_flags & required_descs[i].bit) == 0u) {
            return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                                "standard case catalog is missing %s",
                                required_descs[i].field_name);
        }
    }
    if (strcmp(summary->catalog_id, "em.standard_case_catalog") != 0) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                            "standard case catalog catalog_id is invalid");
    }

    packet = hala_em_foundation_packet();
    if (!packet) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT,
                            "standard case catalog foundation packet is unavailable");
    }
    if (strcmp(summary->packet_id, packet->packet_id) != 0 ||
        summary->stage != packet->stage ||
        summary->case_count != packet->acceptance_case_count ||
        summary->template_count != packet->template_asset_count) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                            "standard case catalog header does not match the frozen packet");
    }

    workspace_route = hala_em_find_integration_route_in_packet(packet, summary->workspace_entry);
    scheduler_route = hala_em_find_integration_route_in_packet(packet, summary->scheduler_entry);
    project_route = hala_em_find_integration_route_in_packet(packet, summary->project_entry);
    if (!workspace_route ||
        strcmp(summary->workspace_target, workspace_route->target_system) != 0 ||
        strcmp(summary->workspace_primary_object, workspace_route->primary_object_id) != 0 ||
        strcmp(summary->workspace_asset_path, workspace_route->asset_path) != 0) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                            "standard case catalog workspace route does not match the frozen packet");
    }
    if (!scheduler_route ||
        strcmp(summary->scheduler_target, scheduler_route->target_system) != 0 ||
        strcmp(summary->scheduler_primary_object, scheduler_route->primary_object_id) != 0 ||
        strcmp(summary->scheduler_asset_path, scheduler_route->asset_path) != 0) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                            "standard case catalog scheduler route does not match the frozen packet");
    }
    if (!project_route ||
        strcmp(summary->project_target, project_route->target_system) != 0 ||
        strcmp(summary->project_primary_object, project_route->primary_object_id) != 0 ||
        strcmp(summary->project_asset_path, project_route->asset_path) != 0) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                            "standard case catalog project route does not match the frozen packet");
    }

    for (i = 0; i < summary->case_count; i++) {
        const hala_em_standard_case_catalog_case_summary_t* entry = &summary->cases[i];
        const hala_em_acceptance_case_desc_t* acceptance_case;
        const hala_em_template_asset_t* template_asset;
        char workflow_names[HALA_EM_NOTE_CAP];
        int32_t j;

        for (j = 0; j < HALA_EM_COUNT_OF(case_required_descs); j++) {
            if ((case_required_flags[i] & case_required_descs[j].bit) == 0u) {
                return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                                    "standard case catalog case[%d] is missing %s",
                                    i,
                                    case_required_descs[j].field_name);
            }
        }
        if (strcmp(entry->case_id, packet->acceptance_cases[i].case_id) != 0) {
            return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                                "standard case catalog case[%d] ordering does not match the frozen packet",
                                i);
        }
        acceptance_case = hala_em_find_acceptance_case_desc_in_packet(packet, entry->case_id);
        template_asset = acceptance_case
            ? hala_em_find_template_asset_by_scenario_in_packet(packet, acceptance_case->scenario)
            : NULL;
        if (!acceptance_case || !template_asset) {
            return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                                "standard case catalog case[%d] is not part of the frozen packet",
                                i);
        }
        hala_em_describe_flags(acceptance_case->workflow_mask,
                               hala_em_workflow_flags,
                               HALA_EM_COUNT_OF(hala_em_workflow_flags),
                               workflow_names,
                               sizeof(workflow_names));
        if (entry->scenario != acceptance_case->scenario ||
            entry->capability_state != acceptance_case->capability_state ||
            entry->public_sample != acceptance_case->public_sample ||
            entry->workflow_mask != acceptance_case->workflow_mask ||
            strcmp(entry->workflow_names, workflow_names) != 0 ||
            strcmp(entry->asset_path, acceptance_case->asset_path) != 0 ||
            strcmp(entry->reference_profile, acceptance_case->reference_profile) != 0 ||
            strcmp(entry->documentation_asset, acceptance_case->documentation_asset) != 0 ||
            strcmp(entry->template_id, template_asset->template_id) != 0 ||
            strcmp(entry->template_asset, template_asset->asset_path) != 0 ||
            strcmp(entry->workspace_entry, summary->workspace_entry) != 0 ||
            strcmp(entry->scheduler_entry, summary->scheduler_entry) != 0 ||
            strcmp(entry->project_entry, summary->project_entry) != 0) {
            return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                                "standard case catalog case[%d] does not match the frozen packet",
                                i);
        }
        if (!hala_em_binary_flag_valid(entry->bridge_active)) {
            return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                                "standard case catalog case[%d] bridge_active is invalid",
                                i);
        }
        if (acceptance_case->capability_state == HALA_EM_CAPABILITY_INTERNAL_ONLY) {
            if (!packet->external_bridge_plan || entry->bridge_active != 1 ||
                strcmp(entry->bridge_name, packet->external_bridge_plan->bridge_name) != 0 ||
                strcmp(entry->bridge_scope, packet->external_bridge_plan->scope) != 0 ||
                strcmp(entry->bridge_replacement_plan,
                       packet->external_bridge_plan->replacement_plan) != 0 ||
                strcmp(entry->bridge_exit_condition,
                       packet->external_bridge_plan->exit_condition) != 0) {
                return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                                    "standard case catalog case[%d] bridge plan does not match the frozen packet",
                                    i);
            }
        } else if (entry->bridge_active != 0 ||
                   hala_em_text_present(entry->bridge_name) ||
                   hala_em_text_present(entry->bridge_scope) ||
                   hala_em_text_present(entry->bridge_replacement_plan) ||
                   hala_em_text_present(entry->bridge_exit_condition)) {
            return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                                "standard case catalog case[%d] bridge plan must stay empty for public samples",
                                i);
        }
    }
    for (; i < HALA_EM_STANDARD_CASE_CATALOG_CASE_CAP; i++) {
        if (case_required_flags[i] != 0u) {
            return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                                "standard case catalog includes an out-of-range case[%d]",
                                i);
        }
    }
    return HALA_OK;
}

static hala_status_t hala_em_standard_case_catalog_case_summary_validate(
    const hala_em_standard_case_catalog_case_summary_t* summary)
{
    const hala_em_foundation_packet_t* packet;
    const hala_em_acceptance_case_desc_t* acceptance_case;
    const hala_em_template_asset_t* template_asset;
    const hala_em_integration_route_t* workspace_route;
    const hala_em_integration_route_t* scheduler_route;
    const hala_em_integration_route_t* project_route;
    const hala_em_bridge_plan_t* bridge_plan = NULL;
    char workflow_names[HALA_EM_NOTE_CAP];

    if (!summary) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "standard case catalog case summary is invalid");
    }
    if (!hala_em_text_present(summary->case_id) ||
        !hala_em_text_present(summary->workflow_names) ||
        !hala_em_text_present(summary->asset_path) ||
        !hala_em_text_present(summary->reference_profile) ||
        !hala_em_text_present(summary->documentation_asset) ||
        !hala_em_text_present(summary->template_id) ||
        !hala_em_text_present(summary->template_asset) ||
        !hala_em_text_present(summary->workspace_entry) ||
        !hala_em_text_present(summary->scheduler_entry) ||
        !hala_em_text_present(summary->project_entry)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case catalog case summary is missing required frozen fields");
    }
    if (!hala_em_binary_flag_valid(summary->bridge_active)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case catalog case summary bridge_active is invalid");
    }

    packet = hala_em_foundation_packet();
    if (!packet) {
        return hala_em_fail(
            HALA_EM_STATUS_INVALID_OBJECT,
            "standard case catalog case foundation packet is unavailable");
    }
    acceptance_case = hala_em_find_acceptance_case_desc_in_packet(packet, summary->case_id);
    template_asset = hala_em_find_template_asset_by_scenario_in_packet(packet, summary->scenario);
    workspace_route = hala_em_find_integration_route_in_packet(
        packet,
        "hala.em.desktop_workspace_entry");
    scheduler_route = hala_em_find_integration_route_in_packet(
        packet,
        "hala.em.scheduler_cache_entry");
    project_route = hala_em_find_integration_route_in_packet(
        packet,
        "hala.em.project_result_entry");
    if (!acceptance_case || !template_asset ||
        !workspace_route || !scheduler_route || !project_route) {
        return hala_em_fail(
            HALA_EM_STATUS_DELIVERABLE_GAP,
            "standard case catalog case summary is missing frozen descriptor coverage");
    }

    hala_em_describe_flags(
        acceptance_case->workflow_mask,
        hala_em_workflow_flags,
        HALA_EM_COUNT_OF(hala_em_workflow_flags),
        workflow_names,
        sizeof(workflow_names));
    if (summary->scenario != acceptance_case->scenario ||
        summary->capability_state != acceptance_case->capability_state ||
        summary->public_sample != acceptance_case->public_sample ||
        summary->workflow_mask != acceptance_case->workflow_mask ||
        strcmp(summary->workflow_names, workflow_names) != 0 ||
        strcmp(summary->asset_path, acceptance_case->asset_path) != 0 ||
        strcmp(summary->reference_profile, acceptance_case->reference_profile) != 0 ||
        strcmp(summary->documentation_asset, acceptance_case->documentation_asset) != 0 ||
        strcmp(summary->template_id, template_asset->template_id) != 0 ||
        strcmp(summary->template_asset, template_asset->asset_path) != 0 ||
        strcmp(summary->workspace_entry, workspace_route->entry_id) != 0 ||
        strcmp(summary->scheduler_entry, scheduler_route->entry_id) != 0 ||
        strcmp(summary->project_entry, project_route->entry_id) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case catalog case summary does not match the frozen packet");
    }

    if (summary->capability_state == HALA_EM_CAPABILITY_INTERNAL_ONLY) {
        bridge_plan = packet->external_bridge_plan;
        if (!bridge_plan || summary->bridge_active != 1 ||
            strcmp(summary->bridge_name, bridge_plan->bridge_name) != 0 ||
            strcmp(summary->bridge_scope, bridge_plan->scope) != 0 ||
            strcmp(summary->bridge_replacement_plan, bridge_plan->replacement_plan) != 0 ||
            strcmp(summary->bridge_exit_condition, bridge_plan->exit_condition) != 0) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "standard case catalog case summary bridge plan does not match the frozen packet");
        }
    } else if (summary->bridge_active != 0 ||
               hala_em_text_present(summary->bridge_name) ||
               hala_em_text_present(summary->bridge_scope) ||
               hala_em_text_present(summary->bridge_replacement_plan) ||
               hala_em_text_present(summary->bridge_exit_condition)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case catalog case summary bridge plan must stay empty for public samples");
    }

    return HALA_OK;
}

static hala_status_t hala_em_standard_case_manifest_summary_apply_line(
    hala_em_standard_case_manifest_summary_t* summary,
    const char* line,
    size_t line_len)
{
    char value[HALA_EM_NAME_CAP];
    hala_status_t status;

    if (!summary || !line) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "sample_manifest_id")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "sample_manifest_id",
            0,
            summary->sample_manifest_id,
            sizeof(summary->sample_manifest_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "packet_id")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "packet_id",
            0,
            summary->packet_id,
            sizeof(summary->packet_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "stage")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "stage",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (!hala_em_stage_from_name(value, &summary->stage)) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "standard case manifest stage is invalid");
        }
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "case_id")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "case_id",
            0,
            summary->case_id,
            sizeof(summary->case_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "display_name")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "display_name",
            0,
            summary->display_name,
            sizeof(summary->display_name));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scenario")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "scenario",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (!hala_em_scenario_from_name(value, &summary->scenario)) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "standard case manifest scenario is invalid");
        }
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "phase")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "phase",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (!hala_em_phase_from_name(value, &summary->phase)) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "standard case manifest phase is invalid");
        }
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "capability_state")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "capability_state",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (!hala_em_capability_state_from_name(value, &summary->capability_state)) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "standard case manifest capability_state is invalid");
        }
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "public_sample")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "public_sample",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (strcmp(value, "0") == 0) {
            summary->public_sample = 0;
            return HALA_OK;
        }
        if (strcmp(value, "1") == 0) {
            summary->public_sample = 1;
            return HALA_OK;
        }
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest public_sample is invalid");
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workflow_mask")) {
        return hala_em_manifest_line_copy_hex_u32(
            line,
            line_len,
            "workflow_mask",
            &summary->workflow_mask);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workflow_names")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "workflow_names",
            0,
            summary->workflow_names,
            sizeof(summary->workflow_names));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "template_id")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "template_id",
            0,
            summary->template_id,
            sizeof(summary->template_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "template_asset")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "template_asset",
            0,
            summary->template_asset,
            sizeof(summary->template_asset));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_asset")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "acceptance_asset",
            0,
            summary->acceptance_asset,
            sizeof(summary->acceptance_asset));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "reference_profile")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "reference_profile",
            0,
            summary->reference_profile,
            sizeof(summary->reference_profile));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "documentation_asset")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "documentation_asset",
            0,
            summary->documentation_asset,
            sizeof(summary->documentation_asset));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "sample_spec_id")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "sample_spec_id",
            0,
            summary->sample_spec.spec_id,
            sizeof(summary->sample_spec.spec_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "sample_grid")) {
        char sample_grid[HALA_EM_NOTE_CAP];
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "sample_grid",
            0,
            sample_grid,
            sizeof(sample_grid));
        if (status != HALA_OK) {
            return status;
        }
        return hala_em_sample_spec_parse_grid(
            sample_grid,
            &summary->sample_spec,
            "standard case manifest");
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "sample_extents")) {
        char sample_extents[HALA_EM_NOTE_CAP];
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "sample_extents",
            0,
            sample_extents,
            sizeof(sample_extents));
        if (status != HALA_OK) {
            return status;
        }
        return hala_em_sample_spec_parse_extents(
            sample_extents,
            &summary->sample_spec,
            "standard case manifest");
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "sample_excitation")) {
        char sample_excitation[HALA_EM_NOTE_CAP];
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "sample_excitation",
            0,
            sample_excitation,
            sizeof(sample_excitation));
        if (status != HALA_OK) {
            return status;
        }
        return hala_em_sample_spec_parse_excitation(
            sample_excitation,
            &summary->sample_spec,
            "standard case manifest");
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "runtime_alignment")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "runtime_alignment",
            0,
            summary->runtime_alignment,
            sizeof(summary->runtime_alignment));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "reclaim_points")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "reclaim_points",
            0,
            summary->reclaim_points,
            sizeof(summary->reclaim_points));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "object_semantics")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "object_semantics",
            0,
            summary->object_semantics,
            sizeof(summary->object_semantics));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "diagnostic_tags")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "diagnostic_tags",
            0,
            summary->diagnostic_tags,
            sizeof(summary->diagnostic_tags));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "stage_deliverables")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "stage_deliverables",
            0,
            summary->stage_deliverables,
            sizeof(summary->stage_deliverables));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "promotion_rules")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "promotion_rules",
            0,
            summary->promotion_rules,
            sizeof(summary->promotion_rules));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "public_capabilities")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "public_capabilities",
            0,
            summary->public_capabilities,
            sizeof(summary->public_capabilities));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "internal_validation")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "internal_validation",
            0,
            summary->internal_validation,
            sizeof(summary->internal_validation));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "promotion_ready")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "promotion_ready",
            0,
            summary->promotion_ready,
            sizeof(summary->promotion_ready));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "field_object")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "field_object",
            0,
            summary->field_object,
            sizeof(summary->field_object));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "boundary_table")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "boundary_table",
            0,
            summary->boundary_table,
            sizeof(summary->boundary_table));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "potential_record")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "potential_record",
            0,
            summary->potential_record,
            sizeof(summary->potential_record));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "report_object")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "report_object",
            0,
            summary->report_object,
            sizeof(summary->report_object));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "result_package")) {
        return hala_em_manifest_line_copy_package_ref(
            line,
            line_len,
            "result_package",
            summary->result_package_id,
            sizeof(summary->result_package_id),
            summary->result_package_pack,
            sizeof(summary->result_package_pack));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "solver_cache_package")) {
        return hala_em_manifest_line_copy_package_ref(
            line,
            line_len,
            "solver_cache_package",
            summary->solver_cache_package_id,
            sizeof(summary->solver_cache_package_id),
            summary->solver_cache_package_pack,
            sizeof(summary->solver_cache_package_pack));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "regression_package")) {
        return hala_em_manifest_line_copy_package_ref(
            line,
            line_len,
            "regression_package",
            summary->regression_package_id,
            sizeof(summary->regression_package_id),
            summary->regression_package_pack,
            sizeof(summary->regression_package_pack));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "gate_completeness_min")) {
        return hala_em_manifest_line_copy_double(
            line,
            line_len,
            "gate_completeness_min",
            &summary->gate.completeness_min);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "gate_relative_linf_max")) {
        return hala_em_manifest_line_copy_double(
            line,
            line_len,
            "gate_relative_linf_max",
            &summary->gate.rel_linf_error_max);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "budget_us")) {
        return hala_em_manifest_line_copy_perf_quads(
            line,
            line_len,
            "budget_us",
            &summary->budget);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "measured_us")) {
        return hala_em_manifest_line_copy_perf_quads(
            line,
            line_len,
            "measured_us",
            &summary->measured);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "budget_workspace_bytes")) {
        return hala_em_manifest_line_copy_int64(
            line,
            line_len,
            "budget_workspace_bytes",
            &summary->budget.workspace_bytes);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "measured_workspace_bytes")) {
        return hala_em_manifest_line_copy_int64(
            line,
            line_len,
            "measured_workspace_bytes",
            &summary->measured.workspace_bytes);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "hardware_candidates")) {
        return hala_em_manifest_line_copy_hardware_candidates(
            line,
            line_len,
            &summary->measured);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_status")) {
        uint32_t acceptance_status = 0u;
        status = hala_em_manifest_line_copy_hex_u32(
            line,
            line_len,
            "acceptance_status",
            &acceptance_status);
        if (status != HALA_OK) {
            return status;
        }
        summary->acceptance_status = (hala_status_t)acceptance_status;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_completeness")) {
        return hala_em_manifest_line_copy_double(
            line,
            line_len,
            "acceptance_completeness",
            &summary->acceptance_completeness);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_relative_linf")) {
        return hala_em_manifest_line_copy_double(
            line,
            line_len,
            "acceptance_relative_linf",
            &summary->acceptance_relative_linf);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_performance")) {
        return hala_em_manifest_line_copy_double(
            line,
            line_len,
            "acceptance_performance",
            &summary->acceptance_performance);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_fully_passed")) {
        return hala_em_manifest_line_copy_int32(
            line,
            line_len,
            "acceptance_fully_passed",
            &summary->acceptance_fully_passed);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "report_warning_count")) {
        return hala_em_manifest_line_copy_int32(
            line,
            line_len,
            "report_warning_count",
            &summary->report_warning_count);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "report_summary")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "report_summary",
            0,
            summary->report_summary,
            sizeof(summary->report_summary));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workspace_entry")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "workspace_entry",
            0,
            summary->workspace_entry,
            sizeof(summary->workspace_entry));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scheduler_entry")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "scheduler_entry",
            0,
            summary->scheduler_entry,
            sizeof(summary->scheduler_entry));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "project_entry")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "project_entry",
            0,
            summary->project_entry,
            sizeof(summary->project_entry));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workspace_route")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "workspace_route",
            0,
            summary->workspace_route,
            sizeof(summary->workspace_route));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scheduler_route")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "scheduler_route",
            0,
            summary->scheduler_route,
            sizeof(summary->scheduler_route));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "project_route")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "project_route",
            0,
            summary->project_route,
            sizeof(summary->project_route));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "bridge_active")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "bridge_active",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (strcmp(value, "0") == 0) {
            summary->bridge_active = 0;
            return HALA_OK;
        }
        if (strcmp(value, "1") == 0) {
            summary->bridge_active = 1;
            return HALA_OK;
        }
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest bridge_active is invalid");
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_name")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "bridge_name",
            1,
            summary->bridge_name,
            sizeof(summary->bridge_name));
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_scope")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "bridge_scope",
            1,
            summary->bridge_scope,
            sizeof(summary->bridge_scope));
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_replacement_plan")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "bridge_replacement_plan",
            1,
            summary->bridge_replacement_plan,
            sizeof(summary->bridge_replacement_plan));
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_exit_condition")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "bridge_exit_condition",
            1,
            summary->bridge_exit_condition,
            sizeof(summary->bridge_exit_condition));
    }
    return HALA_OK;
}

static uint32_t hala_em_standard_case_manifest_required_bits(
    const char* line,
    size_t line_len)
{
    uint32_t flags = 0u;

    if (hala_em_manifest_line_has_key_value(line, line_len, "sample_manifest_id")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_SAMPLE_MANIFEST_ID;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "packet_id")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_PACKET_ID;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "stage")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_STAGE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "case_id")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_CASE_ID;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "display_name")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_DISPLAY_NAME;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scenario")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_SCENARIO;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "phase")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_PHASE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "capability_state")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_CAPABILITY_STATE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "public_sample")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_PUBLIC_SAMPLE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "template_id")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_TEMPLATE_ID;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "template_asset")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_TEMPLATE_ASSET;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_asset")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_ACCEPTANCE_ASSET;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "reference_profile")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_REFERENCE_PROFILE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "documentation_asset")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_DOCUMENTATION_ASSET;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "sample_spec_id")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_SAMPLE_SPEC_ID;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "sample_grid")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_SAMPLE_GRID;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "sample_extents")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_SAMPLE_EXTENTS;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "sample_excitation")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_SAMPLE_EXCITATION;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "runtime_alignment")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_RUNTIME_ALIGNMENT;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workspace_entry")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_WORKSPACE_ENTRY;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scheduler_entry")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_SCHEDULER_ENTRY;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "project_entry")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_PROJECT_ENTRY;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workspace_route")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_WORKSPACE_ROUTE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scheduler_route")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_SCHEDULER_ROUTE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "project_route")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_PROJECT_ROUTE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "bridge_active")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_BRIDGE_ACTIVE;
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_name")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_BRIDGE_NAME;
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_scope")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_BRIDGE_SCOPE;
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_replacement_plan")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_BRIDGE_REPLACEMENT_PLAN;
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_exit_condition")) {
        flags |= HALA_EM_STANDARD_CASE_MANIFEST_HAS_BRIDGE_EXIT_CONDITION;
    }
    return flags;
}

static hala_status_t hala_em_standard_case_manifest_required_validate(uint32_t flags)
{
    const uint32_t required_flags =
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_SAMPLE_MANIFEST_ID |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_PACKET_ID |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_STAGE |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_CASE_ID |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_DISPLAY_NAME |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_SCENARIO |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_PHASE |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_CAPABILITY_STATE |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_PUBLIC_SAMPLE |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_TEMPLATE_ID |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_TEMPLATE_ASSET |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_ACCEPTANCE_ASSET |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_REFERENCE_PROFILE |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_DOCUMENTATION_ASSET |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_SAMPLE_SPEC_ID |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_SAMPLE_GRID |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_SAMPLE_EXTENTS |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_SAMPLE_EXCITATION |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_RUNTIME_ALIGNMENT |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_WORKSPACE_ENTRY |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_SCHEDULER_ENTRY |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_PROJECT_ENTRY |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_WORKSPACE_ROUTE |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_SCHEDULER_ROUTE |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_PROJECT_ROUTE |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_BRIDGE_ACTIVE |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_BRIDGE_NAME |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_BRIDGE_SCOPE |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_BRIDGE_REPLACEMENT_PLAN |
        HALA_EM_STANDARD_CASE_MANIFEST_HAS_BRIDGE_EXIT_CONDITION;
    char missing[HALA_EM_NOTE_CAP];

    if ((flags & required_flags) == required_flags) {
        return HALA_OK;
    }

    missing[0] = '\0';
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_SAMPLE_MANIFEST_ID) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "sample_manifest_id");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_PACKET_ID) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "packet_id");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_STAGE) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "stage");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_CASE_ID) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "case_id");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_DISPLAY_NAME) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "display_name");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_SCENARIO) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "scenario");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_PHASE) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "phase");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_CAPABILITY_STATE) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "capability_state");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_PUBLIC_SAMPLE) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "public_sample");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_TEMPLATE_ID) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "template_id");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_TEMPLATE_ASSET) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "template_asset");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_ACCEPTANCE_ASSET) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "acceptance_asset");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_REFERENCE_PROFILE) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "reference_profile");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_DOCUMENTATION_ASSET) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "documentation_asset");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_SAMPLE_SPEC_ID) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "sample_spec_id");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_SAMPLE_GRID) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "sample_grid");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_SAMPLE_EXTENTS) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "sample_extents");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_SAMPLE_EXCITATION) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "sample_excitation");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_RUNTIME_ALIGNMENT) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "runtime_alignment");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_WORKSPACE_ENTRY) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "workspace_entry");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_SCHEDULER_ENTRY) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "scheduler_entry");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_PROJECT_ENTRY) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "project_entry");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_WORKSPACE_ROUTE) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "workspace_route");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_SCHEDULER_ROUTE) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "scheduler_route");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_PROJECT_ROUTE) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "project_route");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_BRIDGE_ACTIVE) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "bridge_active");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_BRIDGE_NAME) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "bridge_name");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_BRIDGE_SCOPE) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "bridge_scope");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_BRIDGE_REPLACEMENT_PLAN) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "bridge_replacement_plan");
    }
    if ((flags & HALA_EM_STANDARD_CASE_MANIFEST_HAS_BRIDGE_EXIT_CONDITION) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "bridge_exit_condition");
    }
    return hala_em_fail(
        HALA_EM_STATUS_PACKAGE_FAIL,
        "standard case manifest is missing required fields: %s",
        missing);
}

static int hala_em_perf_metrics_equal(
    const hala_em_perf_metrics_t* lhs,
    const hala_em_perf_metrics_t* rhs)
{
    return lhs && rhs &&
           lhs->prepare_us == rhs->prepare_us &&
           lhs->solve_us == rhs->solve_us &&
           lhs->post_us == rhs->post_us &&
           lhs->total_us == rhs->total_us &&
           lhs->workspace_bytes == rhs->workspace_bytes &&
           lhs->avx2_candidate == rhs->avx2_candidate &&
           lhs->avx512_candidate == rhs->avx512_candidate &&
           lhs->cuda_candidate == rhs->cuda_candidate;
}

static int hala_em_standard_case_manifest_summary_equal(
    const hala_em_standard_case_manifest_summary_t* lhs,
    const hala_em_standard_case_manifest_summary_t* rhs)
{
    return lhs && rhs &&
           strcmp(lhs->sample_manifest_id, rhs->sample_manifest_id) == 0 &&
           strcmp(lhs->packet_id, rhs->packet_id) == 0 &&
           lhs->stage == rhs->stage &&
           strcmp(lhs->case_id, rhs->case_id) == 0 &&
           strcmp(lhs->display_name, rhs->display_name) == 0 &&
           lhs->scenario == rhs->scenario &&
           lhs->phase == rhs->phase &&
           lhs->capability_state == rhs->capability_state &&
           lhs->public_sample == rhs->public_sample &&
           lhs->workflow_mask == rhs->workflow_mask &&
           strcmp(lhs->workflow_names, rhs->workflow_names) == 0 &&
           strcmp(lhs->template_id, rhs->template_id) == 0 &&
           strcmp(lhs->template_asset, rhs->template_asset) == 0 &&
           strcmp(lhs->acceptance_asset, rhs->acceptance_asset) == 0 &&
           strcmp(lhs->reference_profile, rhs->reference_profile) == 0 &&
           strcmp(lhs->documentation_asset, rhs->documentation_asset) == 0 &&
           hala_em_sample_spec_equal(&lhs->sample_spec, &rhs->sample_spec) &&
           strcmp(lhs->runtime_alignment, rhs->runtime_alignment) == 0 &&
           strcmp(lhs->reclaim_points, rhs->reclaim_points) == 0 &&
           strcmp(lhs->object_semantics, rhs->object_semantics) == 0 &&
           strcmp(lhs->diagnostic_tags, rhs->diagnostic_tags) == 0 &&
           strcmp(lhs->stage_deliverables, rhs->stage_deliverables) == 0 &&
           strcmp(lhs->promotion_rules, rhs->promotion_rules) == 0 &&
           strcmp(lhs->public_capabilities, rhs->public_capabilities) == 0 &&
           strcmp(lhs->internal_validation, rhs->internal_validation) == 0 &&
           strcmp(lhs->promotion_ready, rhs->promotion_ready) == 0 &&
           strcmp(lhs->field_object, rhs->field_object) == 0 &&
           strcmp(lhs->boundary_table, rhs->boundary_table) == 0 &&
           strcmp(lhs->potential_record, rhs->potential_record) == 0 &&
           strcmp(lhs->report_object, rhs->report_object) == 0 &&
           strcmp(lhs->result_package_id, rhs->result_package_id) == 0 &&
           strcmp(lhs->result_package_pack, rhs->result_package_pack) == 0 &&
           strcmp(lhs->solver_cache_package_id, rhs->solver_cache_package_id) == 0 &&
           strcmp(lhs->solver_cache_package_pack, rhs->solver_cache_package_pack) == 0 &&
           strcmp(lhs->regression_package_id, rhs->regression_package_id) == 0 &&
           strcmp(lhs->regression_package_pack, rhs->regression_package_pack) == 0 &&
           lhs->gate.completeness_min == rhs->gate.completeness_min &&
           lhs->gate.rel_linf_error_max == rhs->gate.rel_linf_error_max &&
           hala_em_perf_metrics_equal(&lhs->budget, &rhs->budget) &&
           hala_em_perf_metrics_equal(&lhs->measured, &rhs->measured) &&
           lhs->acceptance_status == rhs->acceptance_status &&
           lhs->acceptance_completeness == rhs->acceptance_completeness &&
           lhs->acceptance_relative_linf == rhs->acceptance_relative_linf &&
           lhs->acceptance_performance == rhs->acceptance_performance &&
           lhs->acceptance_fully_passed == rhs->acceptance_fully_passed &&
           lhs->report_warning_count == rhs->report_warning_count &&
           strcmp(lhs->report_summary, rhs->report_summary) == 0 &&
           strcmp(lhs->workspace_entry, rhs->workspace_entry) == 0 &&
           strcmp(lhs->scheduler_entry, rhs->scheduler_entry) == 0 &&
           strcmp(lhs->project_entry, rhs->project_entry) == 0 &&
           strcmp(lhs->workspace_route, rhs->workspace_route) == 0 &&
           strcmp(lhs->scheduler_route, rhs->scheduler_route) == 0 &&
           strcmp(lhs->project_route, rhs->project_route) == 0 &&
           lhs->bridge_active == rhs->bridge_active &&
           strcmp(lhs->bridge_name, rhs->bridge_name) == 0 &&
           strcmp(lhs->bridge_scope, rhs->bridge_scope) == 0 &&
           strcmp(lhs->bridge_replacement_plan, rhs->bridge_replacement_plan) == 0 &&
           strcmp(lhs->bridge_exit_condition, rhs->bridge_exit_condition) == 0;
}

static int hala_em_regression_case_manifest_summary_equal(
    const hala_em_regression_case_manifest_summary_t* lhs,
    const hala_em_regression_case_manifest_summary_t* rhs)
{
    return lhs && rhs &&
           strcmp(lhs->sample_manifest_id, rhs->sample_manifest_id) == 0 &&
           strcmp(lhs->packet_id, rhs->packet_id) == 0 &&
           lhs->stage == rhs->stage &&
           strcmp(lhs->case_id, rhs->case_id) == 0 &&
           strcmp(lhs->display_name, rhs->display_name) == 0 &&
           lhs->scenario == rhs->scenario &&
           lhs->phase == rhs->phase &&
           lhs->capability_state == rhs->capability_state &&
           lhs->workflow_mask == rhs->workflow_mask &&
           strcmp(lhs->workflow_names, rhs->workflow_names) == 0 &&
           strcmp(lhs->template_id, rhs->template_id) == 0 &&
           strcmp(lhs->template_asset, rhs->template_asset) == 0 &&
           strcmp(lhs->acceptance_asset, rhs->acceptance_asset) == 0 &&
           strcmp(lhs->reference_profile, rhs->reference_profile) == 0 &&
           strcmp(lhs->documentation_asset, rhs->documentation_asset) == 0 &&
           hala_em_sample_spec_equal(&lhs->sample_spec, &rhs->sample_spec) &&
           strcmp(lhs->runtime_alignment, rhs->runtime_alignment) == 0 &&
           strcmp(lhs->reclaim_points, rhs->reclaim_points) == 0 &&
           strcmp(lhs->object_semantics, rhs->object_semantics) == 0 &&
           strcmp(lhs->diagnostic_tags, rhs->diagnostic_tags) == 0 &&
           strcmp(lhs->stage_deliverables, rhs->stage_deliverables) == 0 &&
           strcmp(lhs->promotion_rules, rhs->promotion_rules) == 0 &&
           strcmp(lhs->public_capabilities, rhs->public_capabilities) == 0 &&
           strcmp(lhs->internal_validation, rhs->internal_validation) == 0 &&
           strcmp(lhs->promotion_ready, rhs->promotion_ready) == 0 &&
           strcmp(lhs->field_object, rhs->field_object) == 0 &&
           strcmp(lhs->boundary_table, rhs->boundary_table) == 0 &&
           strcmp(lhs->potential_record, rhs->potential_record) == 0 &&
           strcmp(lhs->report_object, rhs->report_object) == 0 &&
           strcmp(lhs->result_package_id, rhs->result_package_id) == 0 &&
           strcmp(lhs->result_package_pack, rhs->result_package_pack) == 0 &&
           strcmp(lhs->solver_cache_package_id, rhs->solver_cache_package_id) == 0 &&
           strcmp(lhs->solver_cache_package_pack, rhs->solver_cache_package_pack) == 0 &&
           strcmp(lhs->regression_package_id, rhs->regression_package_id) == 0 &&
           strcmp(lhs->regression_package_pack, rhs->regression_package_pack) == 0 &&
           lhs->gate.completeness_min == rhs->gate.completeness_min &&
           lhs->gate.rel_linf_error_max == rhs->gate.rel_linf_error_max &&
           hala_em_perf_metrics_equal(&lhs->budget, &rhs->budget) &&
           hala_em_perf_metrics_equal(&lhs->measured, &rhs->measured) &&
           lhs->acceptance_status == rhs->acceptance_status &&
           lhs->acceptance_completeness == rhs->acceptance_completeness &&
           lhs->acceptance_relative_linf == rhs->acceptance_relative_linf &&
           lhs->acceptance_performance == rhs->acceptance_performance &&
           lhs->acceptance_fully_passed == rhs->acceptance_fully_passed &&
           lhs->report_warning_count == rhs->report_warning_count &&
           strcmp(lhs->report_summary, rhs->report_summary) == 0 &&
           strcmp(lhs->workspace_entry, rhs->workspace_entry) == 0 &&
           strcmp(lhs->scheduler_entry, rhs->scheduler_entry) == 0 &&
           strcmp(lhs->project_entry, rhs->project_entry) == 0 &&
           strcmp(lhs->workspace_route, rhs->workspace_route) == 0 &&
           strcmp(lhs->scheduler_route, rhs->scheduler_route) == 0 &&
           strcmp(lhs->project_route, rhs->project_route) == 0 &&
           lhs->bridge_active == rhs->bridge_active &&
           strcmp(lhs->bridge_name, rhs->bridge_name) == 0 &&
           strcmp(lhs->bridge_scope, rhs->bridge_scope) == 0 &&
           strcmp(lhs->bridge_replacement_plan, rhs->bridge_replacement_plan) == 0 &&
           strcmp(lhs->bridge_exit_condition, rhs->bridge_exit_condition) == 0;
}

static hala_status_t hala_em_build_case_manifest_alignment_sample(
    hala_em_scenario_t scenario,
    const hala_em_sample_spec_t* sample_spec,
    hala_em_standard_case_t* sample,
    const char* context)
{
    if (!sample || !sample_spec) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "%s alignment inputs are invalid",
            context);
    }

    if (scenario == HALA_EM_SCENARIO_TEACHING_SAMPLE) {
        return hala_em_standard_case_parallel_plate(
            sample,
            sample_spec->u_axis_count,
            sample_spec->v_axis_count,
            sample_spec->extent_u_value,
            sample_spec->extent_v_value,
            sample_spec->excitation_value);
    }
    if (scenario == HALA_EM_SCENARIO_HARMONIC_BRIDGE) {
        return hala_em_standard_case_wire_bias(
            sample,
            sample_spec->u_axis_count,
            sample_spec->v_axis_count,
            sample_spec->extent_u_value,
            sample_spec->extent_v_value,
            sample_spec->excitation_value);
    }

    return hala_em_fail(
        HALA_EM_STATUS_DELIVERABLE_GAP,
        "%s scenario has no registered builder",
        context);
}

static hala_status_t hala_em_validate_case_manifest_sample_bindings(
    hala_em_scenario_t scenario,
    const hala_em_sample_spec_t* sample_spec,
    const char* display_name,
    uint32_t workflow_mask,
    const char* workflow_names,
    const char* public_capabilities,
    const char* internal_validation,
    const char* promotion_ready,
    const char* field_object,
    const char* boundary_table,
    const char* potential_record,
    const char* report_object,
    const char* result_package_id,
    const char* result_package_pack,
    const char* solver_cache_package_id,
    const char* solver_cache_package_pack,
    const char* regression_package_id,
    const char* regression_package_pack,
    const char* workspace_entry,
    const char* scheduler_entry,
    const char* project_entry,
    const char* context)
{
    hala_em_standard_case_t* sample = hala_em_standard_case_create();
    char expected_workflow_names[HALA_EM_REPORT_CAP];
    char expected_public_capabilities[HALA_EM_REPORT_CAP];
    char expected_internal_validation[HALA_EM_REPORT_CAP];
    char expected_promotion_ready[HALA_EM_REPORT_CAP];
    hala_status_t status;

    if (!sample) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "%s alignment sample allocation failed",
            context);
    }

    status = hala_em_build_case_manifest_alignment_sample(
        scenario,
        sample_spec,
        sample,
        context);
    if (status != HALA_OK) {
        hala_em_standard_case_destroy(sample);
        return status;
    }

    hala_em_describe_flags(
        sample->report->workflow_mask,
        hala_em_workflow_flags,
        sizeof(hala_em_workflow_flags) / sizeof(hala_em_workflow_flags[0]),
        expected_workflow_names,
        sizeof(expected_workflow_names));
    hala_em_describe_flags(
        sample->contract.public_mask,
        hala_em_capability_flags,
        sizeof(hala_em_capability_flags) / sizeof(hala_em_capability_flags[0]),
        expected_public_capabilities,
        sizeof(expected_public_capabilities));
    hala_em_describe_flags(
        sample->contract.internal_mask,
        hala_em_capability_flags,
        sizeof(hala_em_capability_flags) / sizeof(hala_em_capability_flags[0]),
        expected_internal_validation,
        sizeof(expected_internal_validation));
    hala_em_describe_flags(
        sample->contract.promotion_ready_mask,
        hala_em_capability_flags,
        sizeof(hala_em_capability_flags) / sizeof(hala_em_capability_flags[0]),
        expected_promotion_ready,
        sizeof(expected_promotion_ready));

    if (strcmp(display_name, sample->display_name) != 0 ||
        workflow_mask != sample->report->workflow_mask ||
        strcmp(workflow_names, expected_workflow_names) != 0 ||
        strcmp(public_capabilities, expected_public_capabilities) != 0 ||
        strcmp(internal_validation, expected_internal_validation) != 0 ||
        strcmp(promotion_ready, expected_promotion_ready) != 0 ||
        strcmp(field_object, sample->field_object->object_id) != 0 ||
        strcmp(boundary_table, sample->boundary_table->object_id) != 0 ||
        strcmp(potential_record, sample->potential_record->object_id) != 0 ||
        strcmp(report_object, sample->report->object_id) != 0 ||
        strcmp(result_package_id, sample->result_package->package_id) != 0 ||
        strcmp(result_package_pack, sample->result_package->asset_pack_id) != 0 ||
        strcmp(solver_cache_package_id, sample->solver_cache_package->package_id) != 0 ||
        strcmp(solver_cache_package_pack, sample->solver_cache_package->asset_pack_id) != 0 ||
        strcmp(regression_package_id, sample->regression_package->package_id) != 0 ||
        strcmp(regression_package_pack, sample->regression_package->asset_pack_id) != 0 ||
        strcmp(workspace_entry, sample->integration.workspace_entry) != 0 ||
        strcmp(scheduler_entry, sample->integration.scheduler_entry) != 0 ||
        strcmp(project_entry, sample->integration.project_entry) != 0) {
        hala_em_standard_case_destroy(sample);
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "%s deterministic bindings drifted from the frozen sample builder",
            context);
    }

    hala_em_standard_case_destroy(sample);
    return HALA_OK;
}

static hala_status_t hala_em_apply_case_manifest_runtime_fields(
    hala_em_standard_case_t* sample,
    const hala_em_acceptance_gate_t* gate,
    const hala_em_perf_metrics_t* budget,
    const hala_em_perf_metrics_t* measured,
    hala_status_t acceptance_status,
    double acceptance_completeness,
    double acceptance_relative_linf,
    double acceptance_performance,
    int32_t acceptance_fully_passed,
    int32_t report_warning_count,
    const char* report_summary,
    const char* context)
{
    hala_em_acceptance_result_t acceptance;
    char regression_package_id[HALA_EM_ID_CAP];
    hala_status_t status;

    if (!sample || !gate || !budget || !measured ||
        !sample->report || !sample->regression_package ||
        !sample->field_object || !sample->boundary_table ||
        !sample->potential_record) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "%s runtime alignment inputs are invalid",
            context);
    }

    sample->gate = *gate;
    sample->budget = *budget;

    memset(&acceptance, 0, sizeof(acceptance));
    acceptance.completeness_score = acceptance_completeness;
    acceptance.rel_linf_error = acceptance_relative_linf;
    acceptance.performance_score = acceptance_performance;
    acceptance.pass_functional = acceptance_fully_passed;
    acceptance.pass_stability = acceptance_fully_passed;
    acceptance.pass_performance = acceptance_fully_passed;
    acceptance.fully_passed = acceptance_fully_passed;
    acceptance.status = acceptance_status;

    sample->report->status = acceptance_status;
    sample->report->perf = *measured;
    sample->report->acceptance = acceptance;
    sample->report->warning_count = report_warning_count;
    hala_em_copy_text(
        sample->report->summary,
        sizeof(sample->report->summary),
        report_summary);

    hala_em_copy_text(
        regression_package_id,
        sizeof(regression_package_id),
        sample->regression_package->package_id);
    status = hala_em_asset_package_build(
        sample->regression_package,
        HALA_EM_PACKAGE_REGRESSION_SAMPLE,
        regression_package_id,
        &sample->contract,
        &sample->integration,
        sample->field_object,
        sample->boundary_table,
        sample->potential_record,
        sample->report);
    if (status != HALA_OK) {
        return status;
    }

    return hala_em_standard_case_validate(sample);
}

static hala_status_t hala_em_standard_case_manifest_summary_align_with_sample(
    const hala_em_standard_case_manifest_summary_t* summary,
    hala_em_standard_case_t* sample,
    const char* context)
{
    hala_em_standard_case_manifest_summary_t rebuilt;
    hala_status_t status;

    if (!summary || !sample) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "%s summary alignment inputs are invalid",
            context);
    }

    status = hala_em_apply_case_manifest_runtime_fields(
        sample,
        &summary->gate,
        &summary->budget,
        &summary->measured,
        summary->acceptance_status,
        summary->acceptance_completeness,
        summary->acceptance_relative_linf,
        summary->acceptance_performance,
        summary->acceptance_fully_passed,
        summary->report_warning_count,
        summary->report_summary,
        context);
    if (status != HALA_OK) {
        return status;
    }

    memset(&rebuilt, 0, sizeof(rebuilt));
    status = hala_em_standard_case_manifest_read(sample, &rebuilt);
    if (status != HALA_OK) {
        return status;
    }
    if (!hala_em_standard_case_manifest_summary_equal(summary, &rebuilt)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "%s drifted after rebuilding the frozen sample",
            context);
    }

    return HALA_OK;
}

static hala_status_t hala_em_regression_case_manifest_summary_align_with_sample(
    const hala_em_regression_case_manifest_summary_t* summary,
    hala_em_standard_case_t* sample,
    const char* context)
{
    hala_em_regression_case_manifest_summary_t rebuilt;
    hala_status_t status;

    if (!summary || !sample) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "%s summary alignment inputs are invalid",
            context);
    }

    status = hala_em_apply_case_manifest_runtime_fields(
        sample,
        &summary->gate,
        &summary->budget,
        &summary->measured,
        summary->acceptance_status,
        summary->acceptance_completeness,
        summary->acceptance_relative_linf,
        summary->acceptance_performance,
        summary->acceptance_fully_passed,
        summary->report_warning_count,
        summary->report_summary,
        context);
    if (status != HALA_OK) {
        return status;
    }

    memset(&rebuilt, 0, sizeof(rebuilt));
    status = hala_em_regression_package_case_manifest_read(
        sample->regression_package,
        &rebuilt);
    if (status != HALA_OK) {
        return status;
    }
    if (!hala_em_regression_case_manifest_summary_equal(summary, &rebuilt)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "%s drifted after rebuilding the frozen sample",
            context);
    }

    return HALA_OK;
}

static hala_status_t hala_em_standard_case_manifest_summary_validate(
    const hala_em_standard_case_manifest_summary_t* summary)
{
    const hala_em_foundation_packet_t* packet;
    const hala_em_acceptance_case_desc_t* acceptance_case;
    const hala_em_template_asset_t* template_asset;
    const hala_em_integration_route_t* workspace_route;
    const hala_em_integration_route_t* scheduler_route;
    const hala_em_integration_route_t* project_route;
    char runtime_alignment[HALA_EM_NOTE_CAP];
    char reclaim_points[HALA_EM_REPORT_CAP];
    char object_semantics[HALA_EM_REPORT_CAP];
    char diagnostic_tags[HALA_EM_REPORT_CAP];
    char stage_deliverables[HALA_EM_REPORT_CAP];
    char promotion_rules[HALA_EM_REPORT_CAP];
    hala_status_t status;

    if (!summary) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_em_foundation_packet_validate();
    if (status != HALA_OK) {
        return status;
    }
    packet = hala_em_foundation_packet();
    if (strcmp(summary->sample_manifest_id, "em.standard_case_manifest") != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest sample_manifest_id is invalid");
    }
    if (strcmp(summary->packet_id, packet->packet_id) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest packet_id does not match the frozen packet");
    }
    if (summary->stage != packet->stage) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest stage does not match the frozen packet");
    }
    acceptance_case = hala_em_find_acceptance_case_desc_in_packet(packet, summary->case_id);
    if (!acceptance_case) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest references an unknown frozen case_id");
    }
    if (summary->scenario != acceptance_case->scenario) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest scenario does not match the frozen acceptance case");
    }
    if (summary->capability_state != acceptance_case->capability_state) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest capability_state does not match the frozen acceptance case");
    }
    if (summary->public_sample != acceptance_case->public_sample) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest public_sample does not match the frozen acceptance case");
    }
    if (strcmp(summary->acceptance_asset, acceptance_case->asset_path) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest acceptance_asset does not match the frozen acceptance case");
    }
    if (strcmp(summary->reference_profile, acceptance_case->reference_profile) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest reference_profile does not match the frozen acceptance case");
    }
    if (strcmp(summary->documentation_asset, acceptance_case->documentation_asset) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest documentation_asset does not match the frozen acceptance case");
    }
    if ((summary->scenario == HALA_EM_SCENARIO_TEACHING_SAMPLE &&
         summary->phase != HALA_EM_PHASE_ELECTROSTATIC) ||
        (summary->scenario == HALA_EM_SCENARIO_HARMONIC_BRIDGE &&
         summary->phase != HALA_EM_PHASE_MAGNETOSTATIC)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest phase does not match the frozen scenario");
    }
    status = hala_em_sample_spec_validate_summary(
        &summary->sample_spec,
        summary->scenario,
        "standard case manifest");
    if (status != HALA_OK) {
        return status;
    }
    template_asset = hala_em_find_template_asset_by_scenario_in_packet(packet, summary->scenario);
    if (!template_asset) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest scenario is missing its frozen template asset");
    }
    if (strcmp(summary->template_id, template_asset->template_id) != 0 ||
        strcmp(summary->template_asset, template_asset->asset_path) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest template descriptor does not match the frozen template asset");
    }
    if (summary->capability_state != template_asset->capability_state) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest capability_state does not match the frozen template asset");
    }
    hala_em_describe_string_list(
        packet->runtime_alignment,
        packet->runtime_alignment_count,
        runtime_alignment,
        sizeof(runtime_alignment));
    if (strcmp(summary->runtime_alignment, runtime_alignment) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest runtime_alignment does not match the frozen packet");
    }
    hala_em_describe_reclaim_points(
        packet->reclaim_points,
        packet->reclaim_point_count,
        reclaim_points,
        sizeof(reclaim_points));
    if (strcmp(summary->reclaim_points, reclaim_points) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest reclaim_points do not match the frozen packet");
    }
    hala_em_describe_object_semantics(
        packet->object_semantics,
        packet->object_semantic_count,
        object_semantics,
        sizeof(object_semantics));
    if (strcmp(summary->object_semantics, object_semantics) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest object_semantics do not match the frozen packet");
    }
    hala_em_describe_diagnostic_tags(
        packet->diagnostic_tags,
        packet->diagnostic_tag_count,
        diagnostic_tags,
        sizeof(diagnostic_tags));
    if (strcmp(summary->diagnostic_tags, diagnostic_tags) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest diagnostic_tags do not match the frozen packet");
    }
    hala_em_describe_stage_deliverables(
        packet->stage_deliverables,
        packet->stage_deliverable_count,
        stage_deliverables,
        sizeof(stage_deliverables));
    if (strcmp(summary->stage_deliverables, stage_deliverables) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest stage_deliverables do not match the frozen packet");
    }
    hala_em_describe_promotion_rules(
        packet->promotion_rules,
        packet->promotion_rule_count,
        promotion_rules,
        sizeof(promotion_rules));
    if (strcmp(summary->promotion_rules, promotion_rules) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest promotion_rules do not match the frozen packet");
    }
    if (!hala_em_prefix_matches(summary->workspace_entry, "workspace://") ||
        !hala_em_prefix_matches(summary->scheduler_entry, "scheduler://") ||
        !hala_em_prefix_matches(summary->project_entry, "project://")) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest integration entries are invalid");
    }
    workspace_route = hala_em_find_integration_route_in_packet(packet, summary->workspace_route);
    scheduler_route = hala_em_find_integration_route_in_packet(packet, summary->scheduler_route);
    project_route = hala_em_find_integration_route_in_packet(packet, summary->project_route);
    if (!workspace_route ||
        strcmp(workspace_route->target_system, "desktop_shell.workspace") != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest workspace_route is invalid");
    }
    if (!scheduler_route ||
        strcmp(scheduler_route->target_system, "task_scheduler") != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest scheduler_route is invalid");
    }
    if (!project_route ||
        strcmp(project_route->target_system, "project_engineering_space") != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest project_route is invalid");
    }
    if (!hala_em_binary_flag_valid(summary->bridge_active)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest bridge_active is invalid");
    }
    if (summary->bridge_active) {
        if (!packet->external_bridge_plan ||
            !hala_em_text_present(summary->bridge_name) ||
            !hala_em_text_present(summary->bridge_scope) ||
            !hala_em_text_present(summary->bridge_replacement_plan) ||
            !hala_em_text_present(summary->bridge_exit_condition)) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "standard case manifest bridge descriptor is incomplete");
        }
        if (strcmp(summary->bridge_name, packet->external_bridge_plan->bridge_name) != 0 ||
            strcmp(summary->bridge_scope, packet->external_bridge_plan->scope) != 0 ||
            strcmp(summary->bridge_replacement_plan,
                   packet->external_bridge_plan->replacement_plan) != 0 ||
            strcmp(summary->bridge_exit_condition,
                   packet->external_bridge_plan->exit_condition) != 0) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "standard case manifest bridge descriptor does not match the frozen bridge plan");
        }
    } else if (hala_em_text_present(summary->bridge_name) ||
               hala_em_text_present(summary->bridge_scope) ||
               hala_em_text_present(summary->bridge_replacement_plan) ||
               hala_em_text_present(summary->bridge_exit_condition)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest bridge descriptor must stay empty when bridge_active is 0");
    }
    return hala_em_validate_case_manifest_sample_bindings(
        summary->scenario,
        &summary->sample_spec,
        summary->display_name,
        summary->workflow_mask,
        summary->workflow_names,
        summary->public_capabilities,
        summary->internal_validation,
        summary->promotion_ready,
        summary->field_object,
        summary->boundary_table,
        summary->potential_record,
        summary->report_object,
        summary->result_package_id,
        summary->result_package_pack,
        summary->solver_cache_package_id,
        summary->solver_cache_package_pack,
        summary->regression_package_id,
        summary->regression_package_pack,
        summary->workspace_entry,
        summary->scheduler_entry,
        summary->project_entry,
        "standard case manifest");
}

static hala_status_t hala_em_regression_case_manifest_summary_apply_line(
    hala_em_regression_case_manifest_summary_t* summary,
    const char* line,
    size_t line_len)
{
    char value[HALA_EM_NAME_CAP];
    hala_status_t status;

    if (!summary || !line) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "sample_manifest_id")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "sample_manifest_id",
            0,
            summary->sample_manifest_id,
            sizeof(summary->sample_manifest_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "packet_id")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "packet_id",
            0,
            summary->packet_id,
            sizeof(summary->packet_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "stage")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "stage",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (!hala_em_stage_from_name(value, &summary->stage)) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "regression package case manifest stage is invalid");
        }
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "case_id")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "case_id",
            0,
            summary->case_id,
            sizeof(summary->case_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "display_name")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "display_name",
            0,
            summary->display_name,
            sizeof(summary->display_name));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scenario")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "scenario",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (!hala_em_scenario_from_name(value, &summary->scenario)) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "regression package case manifest scenario is invalid");
        }
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "phase")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "phase",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (!hala_em_phase_from_name(value, &summary->phase)) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "regression package case manifest phase is invalid");
        }
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "capability_state")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "capability_state",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (!hala_em_capability_state_from_name(value, &summary->capability_state)) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "regression package case manifest capability_state is invalid");
        }
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workflow_mask")) {
        return hala_em_manifest_line_copy_hex_u32(
            line,
            line_len,
            "workflow_mask",
            &summary->workflow_mask);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workflow_names")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "workflow_names",
            0,
            summary->workflow_names,
            sizeof(summary->workflow_names));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "template_id")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "template_id",
            0,
            summary->template_id,
            sizeof(summary->template_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "template_asset")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "template_asset",
            0,
            summary->template_asset,
            sizeof(summary->template_asset));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_asset")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "acceptance_asset",
            0,
            summary->acceptance_asset,
            sizeof(summary->acceptance_asset));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "reference_profile")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "reference_profile",
            0,
            summary->reference_profile,
            sizeof(summary->reference_profile));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "documentation_asset")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "documentation_asset",
            0,
            summary->documentation_asset,
            sizeof(summary->documentation_asset));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "sample_spec_id")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "sample_spec_id",
            0,
            summary->sample_spec.spec_id,
            sizeof(summary->sample_spec.spec_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "sample_grid")) {
        char sample_grid[HALA_EM_NOTE_CAP];
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "sample_grid",
            0,
            sample_grid,
            sizeof(sample_grid));
        if (status != HALA_OK) {
            return status;
        }
        return hala_em_sample_spec_parse_grid(
            sample_grid,
            &summary->sample_spec,
            "regression package case manifest");
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "sample_extents")) {
        char sample_extents[HALA_EM_NOTE_CAP];
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "sample_extents",
            0,
            sample_extents,
            sizeof(sample_extents));
        if (status != HALA_OK) {
            return status;
        }
        return hala_em_sample_spec_parse_extents(
            sample_extents,
            &summary->sample_spec,
            "regression package case manifest");
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "sample_excitation")) {
        char sample_excitation[HALA_EM_NOTE_CAP];
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "sample_excitation",
            0,
            sample_excitation,
            sizeof(sample_excitation));
        if (status != HALA_OK) {
            return status;
        }
        return hala_em_sample_spec_parse_excitation(
            sample_excitation,
            &summary->sample_spec,
            "regression package case manifest");
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "runtime_alignment")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "runtime_alignment",
            0,
            summary->runtime_alignment,
            sizeof(summary->runtime_alignment));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "reclaim_points")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "reclaim_points",
            0,
            summary->reclaim_points,
            sizeof(summary->reclaim_points));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "object_semantics")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "object_semantics",
            0,
            summary->object_semantics,
            sizeof(summary->object_semantics));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "diagnostic_tags")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "diagnostic_tags",
            0,
            summary->diagnostic_tags,
            sizeof(summary->diagnostic_tags));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "stage_deliverables")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "stage_deliverables",
            0,
            summary->stage_deliverables,
            sizeof(summary->stage_deliverables));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "promotion_rules")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "promotion_rules",
            0,
            summary->promotion_rules,
            sizeof(summary->promotion_rules));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "public_capabilities")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "public_capabilities",
            0,
            summary->public_capabilities,
            sizeof(summary->public_capabilities));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "internal_validation")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "internal_validation",
            0,
            summary->internal_validation,
            sizeof(summary->internal_validation));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "promotion_ready")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "promotion_ready",
            0,
            summary->promotion_ready,
            sizeof(summary->promotion_ready));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "field_object")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "field_object",
            0,
            summary->field_object,
            sizeof(summary->field_object));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "boundary_table")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "boundary_table",
            0,
            summary->boundary_table,
            sizeof(summary->boundary_table));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "potential_record")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "potential_record",
            0,
            summary->potential_record,
            sizeof(summary->potential_record));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "report_object")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "report_object",
            0,
            summary->report_object,
            sizeof(summary->report_object));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "result_package")) {
        return hala_em_manifest_line_copy_package_ref(
            line,
            line_len,
            "result_package",
            summary->result_package_id,
            sizeof(summary->result_package_id),
            summary->result_package_pack,
            sizeof(summary->result_package_pack));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "solver_cache_package")) {
        return hala_em_manifest_line_copy_package_ref(
            line,
            line_len,
            "solver_cache_package",
            summary->solver_cache_package_id,
            sizeof(summary->solver_cache_package_id),
            summary->solver_cache_package_pack,
            sizeof(summary->solver_cache_package_pack));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "regression_package")) {
        return hala_em_manifest_line_copy_package_ref(
            line,
            line_len,
            "regression_package",
            summary->regression_package_id,
            sizeof(summary->regression_package_id),
            summary->regression_package_pack,
            sizeof(summary->regression_package_pack));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "gate_completeness_min")) {
        return hala_em_manifest_line_copy_double(
            line,
            line_len,
            "gate_completeness_min",
            &summary->gate.completeness_min);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "gate_relative_linf_max")) {
        return hala_em_manifest_line_copy_double(
            line,
            line_len,
            "gate_relative_linf_max",
            &summary->gate.rel_linf_error_max);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "budget_us")) {
        return hala_em_manifest_line_copy_perf_quads(
            line,
            line_len,
            "budget_us",
            &summary->budget);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "measured_us")) {
        return hala_em_manifest_line_copy_perf_quads(
            line,
            line_len,
            "measured_us",
            &summary->measured);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "budget_workspace_bytes")) {
        return hala_em_manifest_line_copy_int64(
            line,
            line_len,
            "budget_workspace_bytes",
            &summary->budget.workspace_bytes);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "measured_workspace_bytes")) {
        return hala_em_manifest_line_copy_int64(
            line,
            line_len,
            "measured_workspace_bytes",
            &summary->measured.workspace_bytes);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "hardware_candidates")) {
        return hala_em_manifest_line_copy_hardware_candidates(
            line,
            line_len,
            &summary->measured);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_status")) {
        uint32_t acceptance_status = 0u;
        status = hala_em_manifest_line_copy_hex_u32(
            line,
            line_len,
            "acceptance_status",
            &acceptance_status);
        if (status != HALA_OK) {
            return status;
        }
        summary->acceptance_status = (hala_status_t)acceptance_status;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_completeness")) {
        return hala_em_manifest_line_copy_double(
            line,
            line_len,
            "acceptance_completeness",
            &summary->acceptance_completeness);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_relative_linf")) {
        return hala_em_manifest_line_copy_double(
            line,
            line_len,
            "acceptance_relative_linf",
            &summary->acceptance_relative_linf);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_performance")) {
        return hala_em_manifest_line_copy_double(
            line,
            line_len,
            "acceptance_performance",
            &summary->acceptance_performance);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_fully_passed")) {
        return hala_em_manifest_line_copy_int32(
            line,
            line_len,
            "acceptance_fully_passed",
            &summary->acceptance_fully_passed);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "report_warning_count")) {
        return hala_em_manifest_line_copy_int32(
            line,
            line_len,
            "report_warning_count",
            &summary->report_warning_count);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "report_summary")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "report_summary",
            0,
            summary->report_summary,
            sizeof(summary->report_summary));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workspace_entry")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "workspace_entry",
            0,
            summary->workspace_entry,
            sizeof(summary->workspace_entry));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scheduler_entry")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "scheduler_entry",
            0,
            summary->scheduler_entry,
            sizeof(summary->scheduler_entry));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "project_entry")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "project_entry",
            0,
            summary->project_entry,
            sizeof(summary->project_entry));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workspace_route")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "workspace_route",
            0,
            summary->workspace_route,
            sizeof(summary->workspace_route));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scheduler_route")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "scheduler_route",
            0,
            summary->scheduler_route,
            sizeof(summary->scheduler_route));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "project_route")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "project_route",
            0,
            summary->project_route,
            sizeof(summary->project_route));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "bridge_active")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "bridge_active",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (strcmp(value, "0") == 0) {
            summary->bridge_active = 0;
            return HALA_OK;
        }
        if (strcmp(value, "1") == 0) {
            summary->bridge_active = 1;
            return HALA_OK;
        }
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest bridge_active is invalid");
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_name")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "bridge_name",
            1,
            summary->bridge_name,
            sizeof(summary->bridge_name));
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_scope")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "bridge_scope",
            1,
            summary->bridge_scope,
            sizeof(summary->bridge_scope));
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_replacement_plan")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "bridge_replacement_plan",
            1,
            summary->bridge_replacement_plan,
            sizeof(summary->bridge_replacement_plan));
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_exit_condition")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "bridge_exit_condition",
            1,
            summary->bridge_exit_condition,
            sizeof(summary->bridge_exit_condition));
    }
    return HALA_OK;
}

static uint32_t hala_em_regression_case_manifest_required_bits(
    const char* line,
    size_t line_len)
{
    uint32_t flags = 0u;

    if (hala_em_manifest_line_has_key_value(line, line_len, "sample_manifest_id")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_SAMPLE_MANIFEST_ID;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "packet_id")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_PACKET_ID;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "stage")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_STAGE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "case_id")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_CASE_ID;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "display_name")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_DISPLAY_NAME;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scenario")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_SCENARIO;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "phase")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_PHASE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "capability_state")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_CAPABILITY_STATE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "template_id")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_TEMPLATE_ID;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "template_asset")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_TEMPLATE_ASSET;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_asset")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_ACCEPTANCE_ASSET;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "reference_profile")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_REFERENCE_PROFILE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "documentation_asset")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_DOCUMENTATION_ASSET;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "sample_spec_id")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_SAMPLE_SPEC_ID;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "sample_grid")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_SAMPLE_GRID;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "sample_extents")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_SAMPLE_EXTENTS;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "sample_excitation")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_SAMPLE_EXCITATION;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "runtime_alignment")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_RUNTIME_ALIGNMENT;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workspace_entry")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_WORKSPACE_ENTRY;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scheduler_entry")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_SCHEDULER_ENTRY;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "project_entry")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_PROJECT_ENTRY;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workspace_route")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_WORKSPACE_ROUTE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scheduler_route")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_SCHEDULER_ROUTE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "project_route")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_PROJECT_ROUTE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "bridge_active")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_BRIDGE_ACTIVE;
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_name")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_BRIDGE_NAME;
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_scope")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_BRIDGE_SCOPE;
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_replacement_plan")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_BRIDGE_REPLACEMENT_PLAN;
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_exit_condition")) {
        flags |= HALA_EM_CASE_MANIFEST_HAS_BRIDGE_EXIT_CONDITION;
    }
    return flags;
}

static hala_status_t hala_em_regression_case_manifest_required_validate(uint32_t flags)
{
    const uint32_t required_flags =
        HALA_EM_CASE_MANIFEST_HAS_SAMPLE_MANIFEST_ID |
        HALA_EM_CASE_MANIFEST_HAS_PACKET_ID |
        HALA_EM_CASE_MANIFEST_HAS_STAGE |
        HALA_EM_CASE_MANIFEST_HAS_CASE_ID |
        HALA_EM_CASE_MANIFEST_HAS_DISPLAY_NAME |
        HALA_EM_CASE_MANIFEST_HAS_SCENARIO |
        HALA_EM_CASE_MANIFEST_HAS_PHASE |
        HALA_EM_CASE_MANIFEST_HAS_CAPABILITY_STATE |
        HALA_EM_CASE_MANIFEST_HAS_TEMPLATE_ID |
        HALA_EM_CASE_MANIFEST_HAS_TEMPLATE_ASSET |
        HALA_EM_CASE_MANIFEST_HAS_ACCEPTANCE_ASSET |
        HALA_EM_CASE_MANIFEST_HAS_REFERENCE_PROFILE |
        HALA_EM_CASE_MANIFEST_HAS_DOCUMENTATION_ASSET |
        HALA_EM_CASE_MANIFEST_HAS_SAMPLE_SPEC_ID |
        HALA_EM_CASE_MANIFEST_HAS_SAMPLE_GRID |
        HALA_EM_CASE_MANIFEST_HAS_SAMPLE_EXTENTS |
        HALA_EM_CASE_MANIFEST_HAS_SAMPLE_EXCITATION |
        HALA_EM_CASE_MANIFEST_HAS_RUNTIME_ALIGNMENT |
        HALA_EM_CASE_MANIFEST_HAS_WORKSPACE_ENTRY |
        HALA_EM_CASE_MANIFEST_HAS_SCHEDULER_ENTRY |
        HALA_EM_CASE_MANIFEST_HAS_PROJECT_ENTRY |
        HALA_EM_CASE_MANIFEST_HAS_WORKSPACE_ROUTE |
        HALA_EM_CASE_MANIFEST_HAS_SCHEDULER_ROUTE |
        HALA_EM_CASE_MANIFEST_HAS_PROJECT_ROUTE |
        HALA_EM_CASE_MANIFEST_HAS_BRIDGE_ACTIVE |
        HALA_EM_CASE_MANIFEST_HAS_BRIDGE_NAME |
        HALA_EM_CASE_MANIFEST_HAS_BRIDGE_SCOPE |
        HALA_EM_CASE_MANIFEST_HAS_BRIDGE_REPLACEMENT_PLAN |
        HALA_EM_CASE_MANIFEST_HAS_BRIDGE_EXIT_CONDITION;
    char missing[HALA_EM_NOTE_CAP];

    if ((flags & required_flags) == required_flags) {
        return HALA_OK;
    }

    missing[0] = '\0';
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_SAMPLE_MANIFEST_ID) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "sample_manifest_id");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_PACKET_ID) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "packet_id");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_STAGE) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "stage");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_CASE_ID) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "case_id");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_DISPLAY_NAME) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "display_name");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_SCENARIO) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "scenario");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_PHASE) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "phase");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_CAPABILITY_STATE) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "capability_state");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_TEMPLATE_ID) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "template_id");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_TEMPLATE_ASSET) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "template_asset");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_ACCEPTANCE_ASSET) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "acceptance_asset");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_REFERENCE_PROFILE) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "reference_profile");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_DOCUMENTATION_ASSET) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "documentation_asset");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_SAMPLE_SPEC_ID) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "sample_spec_id");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_SAMPLE_GRID) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "sample_grid");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_SAMPLE_EXTENTS) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "sample_extents");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_SAMPLE_EXCITATION) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "sample_excitation");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_RUNTIME_ALIGNMENT) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "runtime_alignment");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_WORKSPACE_ENTRY) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "workspace_entry");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_SCHEDULER_ENTRY) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "scheduler_entry");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_PROJECT_ENTRY) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "project_entry");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_WORKSPACE_ROUTE) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "workspace_route");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_SCHEDULER_ROUTE) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "scheduler_route");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_PROJECT_ROUTE) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "project_route");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_BRIDGE_ACTIVE) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "bridge_active");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_BRIDGE_NAME) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "bridge_name");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_BRIDGE_SCOPE) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "bridge_scope");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_BRIDGE_REPLACEMENT_PLAN) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "bridge_replacement_plan");
    }
    if ((flags & HALA_EM_CASE_MANIFEST_HAS_BRIDGE_EXIT_CONDITION) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "bridge_exit_condition");
    }
    return hala_em_fail(
        HALA_EM_STATUS_PACKAGE_FAIL,
        "regression package case manifest is missing required fields: %s",
        missing);
}

static hala_status_t hala_em_regression_case_manifest_summary_validate(
    const hala_em_regression_case_manifest_summary_t* summary)
{
    const hala_em_foundation_packet_t* packet;
    const hala_em_acceptance_case_desc_t* acceptance_case;
    const hala_em_template_asset_t* template_asset;
    const hala_em_integration_route_t* workspace_route;
    const hala_em_integration_route_t* scheduler_route;
    const hala_em_integration_route_t* project_route;
    char runtime_alignment[HALA_EM_NOTE_CAP];
    char reclaim_points[HALA_EM_REPORT_CAP];
    char object_semantics[HALA_EM_REPORT_CAP];
    char diagnostic_tags[HALA_EM_REPORT_CAP];
    char stage_deliverables[HALA_EM_REPORT_CAP];
    char promotion_rules[HALA_EM_REPORT_CAP];
    hala_status_t status;

    if (!summary) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_em_foundation_packet_validate();
    if (status != HALA_OK) {
        return status;
    }
    packet = hala_em_foundation_packet();
    if (strcmp(summary->sample_manifest_id, "em.standard_case_manifest") != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest sample_manifest_id is invalid");
    }
    if (strcmp(summary->packet_id, packet->packet_id) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest packet_id does not match the frozen packet");
    }
    if (summary->stage != packet->stage) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest stage does not match the frozen packet");
    }
    acceptance_case = hala_em_find_acceptance_case_desc_in_packet(packet, summary->case_id);
    if (!acceptance_case) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest references an unknown frozen case_id");
    }
    if (summary->scenario != acceptance_case->scenario) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest scenario does not match the frozen acceptance case");
    }
    if (summary->capability_state != acceptance_case->capability_state) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest capability_state does not match the frozen acceptance case");
    }
    if (strcmp(summary->acceptance_asset, acceptance_case->asset_path) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest acceptance_asset does not match the frozen acceptance case");
    }
    if (strcmp(summary->reference_profile, acceptance_case->reference_profile) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest reference_profile does not match the frozen acceptance case");
    }
    if (strcmp(summary->documentation_asset, acceptance_case->documentation_asset) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest documentation_asset does not match the frozen acceptance case");
    }
    if ((summary->scenario == HALA_EM_SCENARIO_TEACHING_SAMPLE &&
         summary->phase != HALA_EM_PHASE_ELECTROSTATIC) ||
        (summary->scenario == HALA_EM_SCENARIO_HARMONIC_BRIDGE &&
         summary->phase != HALA_EM_PHASE_MAGNETOSTATIC)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest phase does not match the frozen scenario");
    }
    status = hala_em_sample_spec_validate_summary(
        &summary->sample_spec,
        summary->scenario,
        "regression package case manifest");
    if (status != HALA_OK) {
        return status;
    }
    template_asset = hala_em_find_template_asset_by_scenario_in_packet(packet, summary->scenario);
    if (!template_asset) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest scenario is missing its frozen template asset");
    }
    if (strcmp(summary->template_id, template_asset->template_id) != 0 ||
        strcmp(summary->template_asset, template_asset->asset_path) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest template descriptor does not match the frozen template asset");
    }
    if (summary->capability_state != template_asset->capability_state) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest capability_state does not match the frozen template asset");
    }
    hala_em_describe_string_list(
        packet->runtime_alignment,
        packet->runtime_alignment_count,
        runtime_alignment,
        sizeof(runtime_alignment));
    if (strcmp(summary->runtime_alignment, runtime_alignment) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest runtime_alignment does not match the frozen packet");
    }
    hala_em_describe_reclaim_points(
        packet->reclaim_points,
        packet->reclaim_point_count,
        reclaim_points,
        sizeof(reclaim_points));
    if (strcmp(summary->reclaim_points, reclaim_points) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest reclaim_points do not match the frozen packet");
    }
    hala_em_describe_object_semantics(
        packet->object_semantics,
        packet->object_semantic_count,
        object_semantics,
        sizeof(object_semantics));
    if (strcmp(summary->object_semantics, object_semantics) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest object_semantics do not match the frozen packet");
    }
    hala_em_describe_diagnostic_tags(
        packet->diagnostic_tags,
        packet->diagnostic_tag_count,
        diagnostic_tags,
        sizeof(diagnostic_tags));
    if (strcmp(summary->diagnostic_tags, diagnostic_tags) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest diagnostic_tags do not match the frozen packet");
    }
    hala_em_describe_stage_deliverables(
        packet->stage_deliverables,
        packet->stage_deliverable_count,
        stage_deliverables,
        sizeof(stage_deliverables));
    if (strcmp(summary->stage_deliverables, stage_deliverables) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest stage_deliverables do not match the frozen packet");
    }
    hala_em_describe_promotion_rules(
        packet->promotion_rules,
        packet->promotion_rule_count,
        promotion_rules,
        sizeof(promotion_rules));
    if (strcmp(summary->promotion_rules, promotion_rules) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest promotion_rules do not match the frozen packet");
    }
    if (!hala_em_prefix_matches(summary->workspace_entry, "workspace://") ||
        !hala_em_prefix_matches(summary->scheduler_entry, "scheduler://") ||
        !hala_em_prefix_matches(summary->project_entry, "project://")) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest integration entries are invalid");
    }
    workspace_route = hala_em_find_integration_route_in_packet(packet, summary->workspace_route);
    scheduler_route = hala_em_find_integration_route_in_packet(packet, summary->scheduler_route);
    project_route = hala_em_find_integration_route_in_packet(packet, summary->project_route);
    if (!workspace_route ||
        strcmp(workspace_route->target_system, "desktop_shell.workspace") != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest workspace_route is invalid");
    }
    if (!scheduler_route ||
        strcmp(scheduler_route->target_system, "task_scheduler") != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest scheduler_route is invalid");
    }
    if (!project_route ||
        strcmp(project_route->target_system, "project_engineering_space") != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest project_route is invalid");
    }
    if (!hala_em_binary_flag_valid(summary->bridge_active)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest bridge_active is invalid");
    }
    if (summary->bridge_active) {
        if (!packet->external_bridge_plan ||
            !hala_em_text_present(summary->bridge_name) ||
            !hala_em_text_present(summary->bridge_scope) ||
            !hala_em_text_present(summary->bridge_replacement_plan) ||
            !hala_em_text_present(summary->bridge_exit_condition)) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "regression package case manifest bridge descriptor is incomplete");
        }
        if (strcmp(summary->bridge_name, packet->external_bridge_plan->bridge_name) != 0 ||
            strcmp(summary->bridge_scope, packet->external_bridge_plan->scope) != 0 ||
            strcmp(summary->bridge_replacement_plan,
                   packet->external_bridge_plan->replacement_plan) != 0 ||
            strcmp(summary->bridge_exit_condition,
                   packet->external_bridge_plan->exit_condition) != 0) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "regression package case manifest bridge descriptor does not match the frozen bridge plan");
        }
    } else if (hala_em_text_present(summary->bridge_name) ||
               hala_em_text_present(summary->bridge_scope) ||
               hala_em_text_present(summary->bridge_replacement_plan) ||
               hala_em_text_present(summary->bridge_exit_condition)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest bridge descriptor must stay empty when bridge_active is 0");
    }
    return hala_em_validate_case_manifest_sample_bindings(
        summary->scenario,
        &summary->sample_spec,
        summary->display_name,
        summary->workflow_mask,
        summary->workflow_names,
        summary->public_capabilities,
        summary->internal_validation,
        summary->promotion_ready,
        summary->field_object,
        summary->boundary_table,
        summary->potential_record,
        summary->report_object,
        summary->result_package_id,
        summary->result_package_pack,
        summary->solver_cache_package_id,
        summary->solver_cache_package_pack,
        summary->regression_package_id,
        summary->regression_package_pack,
        summary->workspace_entry,
        summary->scheduler_entry,
        summary->project_entry,
        "regression package case manifest");
}

static hala_status_t hala_em_regression_package_case_manifest_extract(
    const hala_em_asset_package_t* package,
    char* buffer,
    size_t buffer_size,
    hala_em_regression_case_manifest_summary_t* summary)
{
    const char* line;
    hala_status_t status;
    uint32_t required_flags = 0u;

    if (!buffer || buffer_size == 0 || !summary) {
        return HALA_ERR_INVALID_ARG;
    }

    buffer[0] = '\0';
    memset(summary, 0, sizeof(*summary));

    status = hala_em_regression_package_case_manifest_format(package, buffer, buffer_size);
    if (status != HALA_OK) {
        return status;
    }

    line = buffer;
    while (*line != '\0') {
        const char* line_end = strchr(line, '\n');
        size_t line_len = line_end ? (size_t)(line_end - line) : strlen(line);

        if (line_len > 0) {
            status = hala_em_regression_case_manifest_summary_apply_line(
                summary,
                line,
                line_len);
            if (status != HALA_OK) {
                memset(summary, 0, sizeof(*summary));
                return status;
            }
            required_flags |= hala_em_regression_case_manifest_required_bits(line, line_len);
        }
        if (!line_end) {
            break;
        }
        line = line_end + 1;
    }

    status = hala_em_regression_case_manifest_required_validate(required_flags);
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
        return status;
    }
    return HALA_OK;
}

static int hala_em_binary_flag_valid(int32_t value)
{
    return value == 0 || value == 1;
}

static int hala_em_score_valid(double score)
{
    return hala_em_is_finite(score) && score >= 0.0 && score <= 1.0;
}

static int hala_em_perf_metrics_valid(const hala_em_perf_metrics_t* metrics)
{
    return metrics &&
           metrics->prepare_us >= 0 &&
           metrics->solve_us >= 0 &&
           metrics->post_us >= 0 &&
           metrics->total_us >= 0 &&
           metrics->workspace_bytes >= 0;
}

static double hala_em_perf_ceiling_ratio(int64_t measured, int64_t budget)
{
    if (budget <= 0) {
        return measured <= 0 ? 1.0 : INFINITY;
    }
    return (double)measured / (double)budget;
}

static int hala_em_boundary_kind_valid(int32_t kind)
{
    switch ((hala_em_boundary_kind_t)kind) {
        case HALA_EM_BOUNDARY_DIRICHLET_POTENTIAL:
        case HALA_EM_BOUNDARY_NEUMANN_FLUX:
        case HALA_EM_BOUNDARY_SURFACE_CHARGE:
        case HALA_EM_BOUNDARY_TOTAL_CURRENT:
        case HALA_EM_BOUNDARY_CURRENT_SHEET:
        case HALA_EM_BOUNDARY_FLOATING_CONDUCTOR:
        case HALA_EM_BOUNDARY_MAGNETIC_INSULATION:
        case HALA_EM_BOUNDARY_SYMMETRY:
            return 1;
        default:
            return 0;
    }
}

static int hala_em_boundary_kind_matches_phase(hala_em_phase_t phase, int32_t kind)
{
    if (!hala_em_boundary_kind_valid(kind)) {
        return 0;
    }
    if (phase == HALA_EM_PHASE_ELECTROSTATIC) {
        return kind != HALA_EM_BOUNDARY_TOTAL_CURRENT &&
               kind != HALA_EM_BOUNDARY_CURRENT_SHEET &&
               kind != HALA_EM_BOUNDARY_MAGNETIC_INSULATION;
    }
    if (phase == HALA_EM_PHASE_MAGNETOSTATIC) {
        return kind != HALA_EM_BOUNDARY_DIRICHLET_POTENTIAL &&
               kind != HALA_EM_BOUNDARY_SURFACE_CHARGE &&
               kind != HALA_EM_BOUNDARY_FLOATING_CONDUCTOR;
    }
    return 0;
}

static int hala_em_object_kind_valid(int32_t kind)
{
    switch ((hala_em_object_kind_t)kind) {
        case HALA_EM_OBJECT_FIELD:
        case HALA_EM_OBJECT_BOUNDARY_TABLE:
        case HALA_EM_OBJECT_POTENTIAL_RECORD:
        case HALA_EM_OBJECT_INTERPRETATION_REPORT:
            return 1;
        default:
            return 0;
    }
}

static int hala_em_frequency_valid(hala_em_phase_t phase, double frequency_hz)
{
    if (!hala_em_phase_valid(phase) || !hala_em_is_finite(frequency_hz)) {
        return 0;
    }
    return fabs(frequency_hz) <= 1e-12;
}

static int hala_em_i64_nonnegative_array(const hala_array_t* arr)
{
    const int64_t* ptr;
    int64_t i;

    if (!arr || arr->dtype != HALA_I64 || !arr->data) {
        return 0;
    }
    ptr = (const int64_t*)arr->data;
    for (i = 0; i < arr->size; i++) {
        if (ptr[i] < 0) {
            return 0;
        }
    }
    return 1;
}

static int hala_em_i32_nonnegative_array(const hala_array_t* arr)
{
    const int32_t* ptr;
    int64_t i;

    if (!arr || arr->dtype != HALA_I32 || !arr->data) {
        return 0;
    }
    ptr = (const int32_t*)arr->data;
    for (i = 0; i < arr->size; i++) {
        if (ptr[i] < 0) {
            return 0;
        }
    }
    return 1;
}

static int hala_em_bool_array_valid(const hala_array_t* arr)
{
    const uint8_t* ptr;
    int64_t i;

    if (!arr || arr->dtype != HALA_BOOL || !arr->data) {
        return 0;
    }
    ptr = (const uint8_t*)arr->data;
    for (i = 0; i < arr->size; i++) {
        if (ptr[i] > 1u) {
            return 0;
        }
    }
    return 1;
}

static int hala_em_boundary_kind_array_valid(const hala_array_t* arr, hala_em_phase_t phase)
{
    const int32_t* ptr;
    int64_t i;

    if (!arr || arr->dtype != HALA_I32 || !arr->data) {
        return 0;
    }
    ptr = (const int32_t*)arr->data;
    for (i = 0; i < arr->size; i++) {
        if (!hala_em_boundary_kind_matches_phase(phase, ptr[i])) {
            return 0;
        }
    }
    return 1;
}

static int hala_em_nonnegative_f64_array(const hala_array_t* arr)
{
    const double* ptr;
    int64_t i;

    if (!arr || arr->dtype != HALA_F64 || !arr->data) {
        return 0;
    }
    ptr = (const double*)arr->data;
    for (i = 0; i < arr->size; i++) {
        if (!hala_em_is_finite(ptr[i]) || ptr[i] < 0.0) {
            return 0;
        }
    }
    return 1;
}

static int hala_em_residual_history_valid(const hala_array_t* arr, double max_residual)
{
    const double* ptr;
    int64_t i;
    double last_limit;

    if (!hala_em_nonnegative_f64_array(arr) || !hala_em_is_finite(max_residual) ||
        max_residual < 0.0) {
        return 0;
    }
    ptr = (const double*)arr->data;
    for (i = 1; i < arr->size; i++) {
        if (ptr[i] > ptr[i - 1] + 1e-18) {
            return 0;
        }
    }
    last_limit = max_residual * (1.0 + 1e-9) + 1e-18;
    return ptr[arr->size - 1] <= last_limit;
}

static int hala_em_sparse_indexing_valid(const hala_sparse_t* sparse)
{
    const int64_t* indices;
    const int64_t* indptr;
    int64_t i;

    if (!sparse || !sparse->indices || !sparse->indptr ||
        !sparse->indices->data || !sparse->indptr->data) {
        return 0;
    }
    indices = (const int64_t*)sparse->indices->data;
    indptr = (const int64_t*)sparse->indptr->data;

    if (indptr[0] != 0 || indptr[sparse->nrows] != sparse->nnz) {
        return 0;
    }
    for (i = 1; i <= sparse->nrows; i++) {
        if (indptr[i] < indptr[i - 1] || indptr[i] > sparse->nnz) {
            return 0;
        }
    }
    for (i = 0; i < sparse->nnz; i++) {
        if (indices[i] < 0 || indices[i] >= sparse->ncols) {
            return 0;
        }
    }
    return 1;
}

static int hala_em_package_object_list_valid(const hala_em_asset_package_t* package)
{
    const int32_t* kinds;

    if (!package || !package->object_kinds || package->object_kinds->dtype != HALA_I32 ||
        package->object_kinds->ndim != 1 || !package->object_kinds->data) {
        return 0;
    }
    kinds = (const int32_t*)package->object_kinds->data;
    if (!hala_em_object_kind_valid(kinds[0])) {
        return 0;
    }
    switch (package->kind) {
        case HALA_EM_PACKAGE_RESULT_OBJECT:
            return package->object_kinds->size == 2 &&
                   kinds[0] == HALA_EM_OBJECT_FIELD &&
                   kinds[1] == HALA_EM_OBJECT_INTERPRETATION_REPORT;

        case HALA_EM_PACKAGE_SOLVER_CACHE:
            return package->object_kinds->size == 2 &&
                   kinds[0] == HALA_EM_OBJECT_BOUNDARY_TABLE &&
                   kinds[1] == HALA_EM_OBJECT_POTENTIAL_RECORD;

        case HALA_EM_PACKAGE_REGRESSION_SAMPLE:
            return package->object_kinds->size == 4 &&
                   kinds[0] == HALA_EM_OBJECT_FIELD &&
                   kinds[1] == HALA_EM_OBJECT_BOUNDARY_TABLE &&
                   kinds[2] == HALA_EM_OBJECT_POTENTIAL_RECORD &&
                   kinds[3] == HALA_EM_OBJECT_INTERPRETATION_REPORT;

        default:
            return 0;
    }
}

static int hala_em_bridge_plan_equal(
    const hala_em_bridge_plan_t* lhs,
    const hala_em_bridge_plan_t* rhs)
{
    return lhs && rhs &&
           lhs->active == rhs->active &&
           strcmp(lhs->bridge_name, rhs->bridge_name) == 0 &&
           strcmp(lhs->scope, rhs->scope) == 0 &&
           strcmp(lhs->replacement_plan, rhs->replacement_plan) == 0 &&
           strcmp(lhs->exit_condition, rhs->exit_condition) == 0;
}

static int hala_em_contract_equal(
    const hala_em_capability_contract_t* lhs,
    const hala_em_capability_contract_t* rhs)
{
    return lhs && rhs &&
           strcmp(lhs->contract_id, rhs->contract_id) == 0 &&
           lhs->public_mask == rhs->public_mask &&
           lhs->internal_mask == rhs->internal_mask &&
           lhs->promotion_ready_mask == rhs->promotion_ready_mask &&
           hala_em_bridge_plan_equal(&lhs->bridge_plan, &rhs->bridge_plan);
}

static int hala_em_integration_equal(
    const hala_em_integration_entry_t* lhs,
    const hala_em_integration_entry_t* rhs)
{
    return lhs && rhs &&
           lhs->workspace_ready == rhs->workspace_ready &&
           lhs->scheduler_ready == rhs->scheduler_ready &&
           lhs->project_ready == rhs->project_ready &&
           strcmp(lhs->workspace_entry, rhs->workspace_entry) == 0 &&
           strcmp(lhs->scheduler_entry, rhs->scheduler_entry) == 0 &&
           strcmp(lhs->project_entry, rhs->project_entry) == 0;
}

static int hala_em_acceptance_is_zeroed(const hala_em_acceptance_result_t* acceptance)
{
    return acceptance &&
           acceptance->completeness_score == 0.0 &&
           acceptance->rel_linf_error == 0.0 &&
           acceptance->performance_score == 0.0 &&
           acceptance->pass_functional == 0 &&
           acceptance->pass_stability == 0 &&
           acceptance->pass_performance == 0 &&
           acceptance->fully_passed == 0;
}

static hala_status_t hala_em_acceptance_result_validate_basic(
    const hala_em_acceptance_result_t* acceptance)
{
    int32_t expected_pass;

    if (!acceptance) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "acceptance result is null");
    }
    if (!hala_em_score_valid(acceptance->completeness_score) ||
        !hala_em_is_finite(acceptance->rel_linf_error) ||
        acceptance->rel_linf_error < 0.0 ||
        !hala_em_score_valid(acceptance->performance_score)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "acceptance result scores are invalid");
    }
    if (!hala_em_binary_flag_valid(acceptance->pass_functional) ||
        !hala_em_binary_flag_valid(acceptance->pass_stability) ||
        !hala_em_binary_flag_valid(acceptance->pass_performance) ||
        !hala_em_binary_flag_valid(acceptance->fully_passed)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "acceptance result flags are invalid");
    }
    expected_pass =
        acceptance->pass_functional &&
        acceptance->pass_stability &&
        acceptance->pass_performance;
    if (acceptance->fully_passed != expected_pass) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "acceptance pass flags are inconsistent");
    }
    if (acceptance->fully_passed && acceptance->status != HALA_OK) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "acceptance passed but status is not ok");
    }
    if (hala_em_acceptance_is_zeroed(acceptance) && acceptance->status != HALA_OK) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "provisional acceptance must keep ok status");
    }
    if (!acceptance->fully_passed &&
        !hala_em_acceptance_is_zeroed(acceptance) &&
        acceptance->status == HALA_OK) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "acceptance status is incomplete");
    }
    return HALA_OK;
}

static hala_status_t hala_em_fail(hala_status_t status, const char* fmt, ...)
{
    char msg[HALA_ERROR_MSG_MAX];
    va_list args;

    msg[0] = '\0';
    va_start(args, fmt);
    vsnprintf(msg, sizeof(msg), fmt, args);
    va_end(args);

    hala_context_set_error(hala_error_create(
        HALA_DOMAIN_EM, status, msg, __FILE__, __LINE__, __func__));
    return status;
}

static void hala_em_warnf(hala_warning_level_t level, int32_t code, const char* fmt, ...)
{
    hala_context_t* ctx = hala_context_current();
    char msg[HALA_ERROR_MSG_MAX];
    va_list args;

    if (!ctx || !ctx->warnings) {
        return;
    }

    msg[0] = '\0';
    va_start(args, fmt);
    vsnprintf(msg, sizeof(msg), fmt, args);
    va_end(args);

    hala_warning_set_push(
        ctx->warnings,
        level,
        HALA_DOMAIN_EM,
        code,
        msg,
        __FILE__,
        __LINE__);
}

static int hala_em_version_is_default(const hala_em_version_t* version)
{
    return version &&
           version->major == HALA_EM_VERSION_MAJOR &&
           version->minor == HALA_EM_VERSION_MINOR &&
           version->patch == HALA_EM_VERSION_PATCH &&
           version->schema_id == HALA_EM_SCHEMA_ID;
}

static int64_t hala_em_array_bytes(const hala_array_t* arr)
{
    if (!arr) {
        return 0;
    }
    return arr->size * (int64_t)hala_dtype_size(arr->dtype);
}

static int64_t hala_em_sparse_bytes(const hala_sparse_t* sparse)
{
    if (!sparse) {
        return 0;
    }
    return hala_em_array_bytes(sparse->data) +
           hala_em_array_bytes(sparse->indices) +
           hala_em_array_bytes(sparse->indptr);
}

static int hala_em_array_matches(
    const hala_array_t* arr,
    int32_t ndim,
    const int64_t* shape,
    hala_dtype_t dtype)
{
    int32_t i;

    if (!arr) {
        return 0;
    }
    if (arr->dtype != dtype) {
        return 0;
    }
    if (arr->ndim != ndim) {
        return 0;
    }
    if ((arr->flags & HALA_FLAG_CONTIGUOUS) == 0) {
        return 0;
    }
    for (i = 0; i < ndim; i++) {
        if (shape && shape[i] >= 0 && arr->shape[i] != shape[i]) {
            return 0;
        }
    }
    return 1;
}

static int hala_em_array_all_finite_f64(const hala_array_t* arr)
{
    const double* ptr;
    int64_t i;

    if (!arr || arr->dtype != HALA_F64 || (arr->flags & HALA_FLAG_CONTIGUOUS) == 0) {
        return 0;
    }
    ptr = (const double*)arr->data;
    for (i = 0; i < arr->size; i++) {
        if (!hala_em_is_finite(ptr[i])) {
            return 0;
        }
    }
    return 1;
}

static double hala_em_rel_linf_f64(const hala_array_t* ref, const hala_array_t* cand)
{
    const double* a;
    const double* b;
    double max_rel = 0.0;
    int64_t i;

    if (!ref || !cand) {
        return HUGE_VAL;
    }
    if (!hala_em_array_matches(ref, ref->ndim, ref->shape, HALA_F64) ||
        !hala_em_array_matches(cand, cand->ndim, cand->shape, HALA_F64) ||
        ref->ndim != cand->ndim ||
        ref->size != cand->size) {
        return HUGE_VAL;
    }
    for (i = 0; i < ref->ndim; i++) {
        if (ref->shape[i] != cand->shape[i]) {
            return HUGE_VAL;
        }
    }

    a = (const double*)ref->data;
    b = (const double*)cand->data;
    for (i = 0; i < ref->size; i++) {
        double denom = fabs(a[i]);
        double rel;

        if (denom < 1e-30) {
            denom = 1e-30;
        }
        rel = fabs(a[i] - b[i]) / denom;
        if (rel > max_rel) {
            max_rel = rel;
        }
    }
    return max_rel;
}

static hala_array_t* hala_em_make_text_array(const char* text)
{
    int64_t shape;
    const char* src = text ? text : "";

    shape = (int64_t)strlen(src) + 1;
    return hala_array_from_data(src, 1, &shape, HALA_U8);
}

static void hala_em_sparse_destroy(hala_sparse_t* sparse)
{
    if (!sparse) {
        return;
    }
    if (sparse->data) {
        hala_array_decref(sparse->data);
    }
    if (sparse->indices) {
        hala_array_decref(sparse->indices);
    }
    if (sparse->indptr) {
        hala_array_decref(sparse->indptr);
    }
    hala_free(sparse);
}

static hala_sparse_t* hala_em_sparse_build_csr(
    const double* data,
    const int64_t* indices,
    const int64_t* indptr,
    int64_t nrows,
    int64_t ncols,
    int64_t nnz)
{
    hala_sparse_t* sparse;
    int64_t dshape[1];
    int64_t ishape[1];
    int64_t pshape[1];

    sparse = (hala_sparse_t*)hala_calloc(1, sizeof(*sparse));
    if (!sparse) {
        return NULL;
    }

    dshape[0] = nnz;
    ishape[0] = nnz;
    pshape[0] = nrows + 1;

    sparse->data = (nnz > 0) ? hala_array_from_data(data, 1, dshape, HALA_F64)
                             : hala_array_zeros(1, dshape, HALA_F64);
    sparse->indices = (nnz > 0) ? hala_array_from_data(indices, 1, ishape, HALA_I64)
                                : hala_array_zeros(1, ishape, HALA_I64);
    sparse->indptr = hala_array_from_data(indptr, 1, pshape, HALA_I64);
    if (!sparse->data || !sparse->indices || !sparse->indptr) {
        hala_em_sparse_destroy(sparse);
        return NULL;
    }

    sparse->nrows = nrows;
    sparse->ncols = ncols;
    sparse->nnz = nnz;
    sparse->dtype = HALA_F64;
    return sparse;
}

static int32_t hala_em_grid_neighbor_count(int32_t ix, int32_t iy, int32_t nx, int32_t ny)
{
    int32_t count = 1;

    if (ix > 0) {
        count++;
    }
    if (ix + 1 < nx) {
        count++;
    }
    if (iy > 0) {
        count++;
    }
    if (iy + 1 < ny) {
        count++;
    }
    return count;
}

static hala_sparse_t* hala_em_build_grid_connectivity(int32_t nx, int32_t ny)
{
    int64_t n = (int64_t)nx * (int64_t)ny;
    int64_t* indptr;
    int64_t* indices;
    double* data;
    int64_t nnz = 0;
    int64_t pos = 0;
    int32_t ix;
    int32_t iy;
    hala_sparse_t* out;

    if (!hala_em_connectivity_capacity_supported(n, 5)) {
        return NULL;
    }

    indptr = (int64_t*)hala_calloc((size_t)n + 1u, sizeof(*indptr));
    if (!indptr) {
        return NULL;
    }

    for (iy = 0; iy < ny; iy++) {
        for (ix = 0; ix < nx; ix++) {
            int64_t row = (int64_t)iy * nx + ix;
            nnz += hala_em_grid_neighbor_count(ix, iy, nx, ny);
            indptr[row + 1] = nnz;
        }
    }

    indices = (int64_t*)hala_alloc((size_t)nnz * sizeof(*indices));
    data = (double*)hala_alloc((size_t)nnz * sizeof(*data));
    if (!indices || !data) {
        hala_free(indptr);
        hala_free(indices);
        hala_free(data);
        return NULL;
    }

    for (iy = 0; iy < ny; iy++) {
        for (ix = 0; ix < nx; ix++) {
            int64_t row = (int64_t)iy * nx + ix;
            indices[pos] = row;
            data[pos++] = 1.0;
            if (ix > 0) {
                indices[pos] = row - 1;
                data[pos++] = 1.0;
            }
            if (ix + 1 < nx) {
                indices[pos] = row + 1;
                data[pos++] = 1.0;
            }
            if (iy > 0) {
                indices[pos] = row - nx;
                data[pos++] = 1.0;
            }
            if (iy + 1 < ny) {
                indices[pos] = row + nx;
                data[pos++] = 1.0;
            }
        }
    }

    out = hala_em_sparse_build_csr(data, indices, indptr, n, n, nnz);
    hala_free(indptr);
    hala_free(indices);
    hala_free(data);
    return out;
}

static int32_t hala_em_collect_polar_neighbors(
    int32_t ir,
    int32_t itheta,
    int32_t nr,
    int32_t ntheta,
    int64_t* out)
{
    int32_t count = 0;
    int32_t dt;
    int64_t current = (int64_t)ir * ntheta + itheta;

    out[count++] = current;
    if (ir > 0) {
        out[count++] = (int64_t)(ir - 1) * ntheta + itheta;
    }
    if (ir + 1 < nr) {
        out[count++] = (int64_t)(ir + 1) * ntheta + itheta;
    }
    if (ntheta > 1) {
        out[count++] = (int64_t)ir * ntheta + ((itheta + ntheta - 1) % ntheta);
        out[count++] = (int64_t)ir * ntheta + ((itheta + 1) % ntheta);
    }

    for (dt = 0; dt < count; dt++) {
        int32_t j;
        for (j = dt + 1; j < count; ) {
            if (out[j] == out[dt]) {
                int32_t k;
                for (k = j; k + 1 < count; k++) {
                    out[k] = out[k + 1];
                }
                count--;
            } else {
                j++;
            }
        }
    }
    return count;
}

static hala_sparse_t* hala_em_build_polar_connectivity(int32_t nr, int32_t ntheta)
{
    int64_t n = (int64_t)nr * (int64_t)ntheta;
    int64_t* indptr;
    int64_t* indices;
    double* data;
    int64_t nnz = 0;
    int64_t pos = 0;
    int32_t ir;
    int32_t itheta;
    hala_sparse_t* out;

    if (!hala_em_connectivity_capacity_supported(n, 5)) {
        return NULL;
    }

    indptr = (int64_t*)hala_calloc((size_t)n + 1u, sizeof(*indptr));
    if (!indptr) {
        return NULL;
    }

    for (ir = 0; ir < nr; ir++) {
        for (itheta = 0; itheta < ntheta; itheta++) {
            int64_t neighbors[5];
            int32_t count = hala_em_collect_polar_neighbors(ir, itheta, nr, ntheta, neighbors);
            int64_t row = (int64_t)ir * ntheta + itheta;
            nnz += count;
            indptr[row + 1] = nnz;
        }
    }

    indices = (int64_t*)hala_alloc((size_t)nnz * sizeof(*indices));
    data = (double*)hala_alloc((size_t)nnz * sizeof(*data));
    if (!indices || !data) {
        hala_free(indptr);
        hala_free(indices);
        hala_free(data);
        return NULL;
    }

    for (ir = 0; ir < nr; ir++) {
        for (itheta = 0; itheta < ntheta; itheta++) {
            int64_t neighbors[5];
            int32_t count = hala_em_collect_polar_neighbors(ir, itheta, nr, ntheta, neighbors);
            int32_t j;
            for (j = 0; j < count; j++) {
                indices[pos] = neighbors[j];
                data[pos++] = 1.0;
            }
        }
    }

    out = hala_em_sparse_build_csr(data, indices, indptr, n, n, nnz);
    hala_free(indptr);
    hala_free(indices);
    hala_free(data);
    return out;
}

static hala_status_t hala_em_validate_sparse(const hala_sparse_t* sparse, int64_t nrows, int64_t ncols)
{
    int64_t shape1[1];

    if (!sparse) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "missing sparse connectivity");
    }
    if (nrows <= 0 || ncols <= 0 || sparse->nnz < 0 || sparse->dtype != HALA_F64) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "connectivity metadata is invalid");
    }
    if (sparse->nrows != nrows || sparse->ncols != ncols) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "connectivity shape mismatch");
    }

    shape1[0] = sparse->nnz;
    if (!hala_em_array_matches(sparse->data, 1, shape1, HALA_F64) ||
        !hala_em_array_matches(sparse->indices, 1, shape1, HALA_I64)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "connectivity value buffers are invalid");
    }
    shape1[0] = nrows + 1;
    if (!hala_em_array_matches(sparse->indptr, 1, shape1, HALA_I64)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "connectivity row pointer is invalid");
    }
    if (!hala_em_array_all_finite_f64(sparse->data)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "connectivity contains non-finite values");
    }
    if (!hala_em_sparse_indexing_valid(sparse)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "connectivity index buffers are invalid");
    }
    return HALA_OK;
}

static void hala_em_reset_package_payload(hala_em_asset_package_t* package)
{
    if (!package) {
        return;
    }
    if (package->manifest_utf8) {
        hala_array_decref(package->manifest_utf8);
        package->manifest_utf8 = NULL;
    }
    if (package->object_kinds) {
        hala_array_decref(package->object_kinds);
        package->object_kinds = NULL;
    }
}

static void hala_em_clear_sample_payload(hala_em_standard_case_t* sample)
{
    if (!sample) {
        return;
    }
    memset(&sample->sample_spec, 0, sizeof(sample->sample_spec));
    if (sample->field_object) {
        hala_em_field_object_destroy(sample->field_object);
        sample->field_object = NULL;
    }
    if (sample->boundary_table) {
        hala_em_boundary_excitation_table_destroy(sample->boundary_table);
        sample->boundary_table = NULL;
    }
    if (sample->potential_record) {
        hala_em_potential_record_destroy(sample->potential_record);
        sample->potential_record = NULL;
    }
    if (sample->report) {
        hala_em_interpretation_report_destroy(sample->report);
        sample->report = NULL;
    }
    if (sample->result_package) {
        hala_em_asset_package_destroy(sample->result_package);
        sample->result_package = NULL;
    }
    if (sample->solver_cache_package) {
        hala_em_asset_package_destroy(sample->solver_cache_package);
        sample->solver_cache_package = NULL;
    }
    if (sample->regression_package) {
        hala_em_asset_package_destroy(sample->regression_package);
        sample->regression_package = NULL;
    }
}

static int64_t hala_em_case_workspace_bytes(const hala_em_standard_case_t* sample)
{
    int64_t total = 0;

    if (!sample) {
        return 0;
    }
    if (sample->field_object) {
        total += hala_em_array_bytes(sample->field_object->coordinates);
        total += hala_em_array_bytes(sample->field_object->values);
        total += hala_em_array_bytes(sample->field_object->magnitudes);
        total += hala_em_sparse_bytes(sample->field_object->connectivity);
    }
    if (sample->boundary_table) {
        total += hala_em_array_bytes(sample->boundary_table->target_ids);
        total += hala_em_array_bytes(sample->boundary_table->boundary_kinds);
        total += hala_em_array_bytes(sample->boundary_table->amplitudes);
        total += hala_em_array_bytes(sample->boundary_table->directions);
        total += hala_em_array_bytes(sample->boundary_table->priorities);
        total += hala_em_array_bytes(sample->boundary_table->enabled);
    }
    if (sample->potential_record) {
        total += hala_em_array_bytes(sample->potential_record->sample_ids);
        total += hala_em_array_bytes(sample->potential_record->scalar_potential);
        total += hala_em_array_bytes(sample->potential_record->vector_potential);
        total += hala_em_array_bytes(sample->potential_record->residual_history);
    }
    return total;
}

void hala_em_version_default(hala_em_version_t* version)
{
    if (!version) {
        return;
    }
    version->major = HALA_EM_VERSION_MAJOR;
    version->minor = HALA_EM_VERSION_MINOR;
    version->patch = HALA_EM_VERSION_PATCH;
    version->schema_id = HALA_EM_SCHEMA_ID;
}

void hala_em_perf_metrics_zero(hala_em_perf_metrics_t* metrics)
{
    if (!metrics) {
        return;
    }
    memset(metrics, 0, sizeof(*metrics));
}

void hala_em_acceptance_gate_default(hala_em_acceptance_gate_t* gate)
{
    if (!gate) {
        return;
    }
    gate->completeness_min = 1.0;
    gate->rel_linf_error_max = 1e-10;
}

void hala_em_integration_entry_default(hala_em_integration_entry_t* entry)
{
    if (!entry) {
        return;
    }
    memset(entry, 0, sizeof(*entry));
    entry->workspace_ready = 1;
    entry->scheduler_ready = 1;
    entry->project_ready = 1;
    hala_em_copy_text(entry->workspace_entry, sizeof(entry->workspace_entry),
                      "workspace://em/static");
    hala_em_copy_text(entry->scheduler_entry, sizeof(entry->scheduler_entry),
                      "scheduler://em/static");
    hala_em_copy_text(entry->project_entry, sizeof(entry->project_entry),
                      "project://em/static");
}

hala_status_t hala_em_integration_entry_validate(const hala_em_integration_entry_t* entry)
{
    if (!entry) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "integration entry is null");
    }
    if (!entry->workspace_ready || !entry->scheduler_ready || !entry->project_ready) {
        return hala_em_fail(HALA_EM_STATUS_INTEGRATION_GAP, "integration readiness is incomplete");
    }
    if (entry->workspace_entry[0] == '\0' ||
        entry->scheduler_entry[0] == '\0' ||
        entry->project_entry[0] == '\0') {
        return hala_em_fail(HALA_EM_STATUS_INTEGRATION_GAP, "integration entry path is empty");
    }
    if (!hala_em_prefix_matches(entry->workspace_entry, "workspace://") ||
        !hala_em_prefix_matches(entry->scheduler_entry, "scheduler://") ||
        !hala_em_prefix_matches(entry->project_entry, "project://")) {
        return hala_em_fail(HALA_EM_STATUS_INTEGRATION_GAP, "integration entry prefix is invalid");
    }
    return HALA_OK;
}

void hala_em_bridge_plan_none(hala_em_bridge_plan_t* bridge_plan)
{
    if (!bridge_plan) {
        return;
    }
    memset(bridge_plan, 0, sizeof(*bridge_plan));
}

hala_status_t hala_em_bridge_plan_validate(const hala_em_bridge_plan_t* bridge_plan)
{
    if (!bridge_plan) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "bridge plan is null");
    }
    if (!bridge_plan->active) {
        return HALA_OK;
    }
    if (bridge_plan->bridge_name[0] == '\0' ||
        bridge_plan->scope[0] == '\0' ||
        bridge_plan->replacement_plan[0] == '\0' ||
        bridge_plan->exit_condition[0] == '\0') {
        return hala_em_fail(HALA_EM_STATUS_BRIDGE_PLAN_INCOMPLETE, "bridge plan is incomplete");
    }
    return HALA_OK;
}

void hala_em_capability_contract_freeze_stage(hala_em_capability_contract_t* contract)
{
    if (!contract) {
        return;
    }
    memset(contract, 0, sizeof(*contract));
    hala_em_copy_text(contract->contract_id, sizeof(contract->contract_id),
                      "em_static_freeze_stage");
    contract->public_mask =
        HALA_EM_CAP_FORMAL_OBJECTS |
        HALA_EM_CAP_RESULT_PACKAGE |
        HALA_EM_CAP_REGRESSION_PACKAGE |
        HALA_EM_CAP_INTEGRATION_ENTRY;
    contract->internal_mask =
        HALA_EM_CAP_SOLVER_CACHE |
        HALA_EM_CAP_HARMONIC_BRIDGE |
        HALA_EM_CAP_AVX2_CANDIDATE |
        HALA_EM_CAP_AVX512_CANDIDATE |
        HALA_EM_CAP_CUDA_CANDIDATE;
    contract->promotion_ready_mask = 0;
    hala_em_bridge_plan_none(&contract->bridge_plan);
}

hala_status_t hala_em_capability_contract_validate(
    const hala_em_capability_contract_t* contract)
{
    const uint32_t required_public =
        HALA_EM_CAP_FORMAL_OBJECTS |
        HALA_EM_CAP_RESULT_PACKAGE |
        HALA_EM_CAP_REGRESSION_PACKAGE |
        HALA_EM_CAP_INTEGRATION_ENTRY;
    hala_status_t status;

    if (!contract) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "capability contract is null");
    }
    if (contract->contract_id[0] == '\0') {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "capability contract id is empty");
    }
    if ((contract->public_mask & required_public) != required_public) {
        return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP, "capability contract public commitments are incomplete");
    }
    if ((contract->public_mask & contract->internal_mask) != 0) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "capability contract overlaps public and internal masks");
    }
    if ((contract->public_mask & ~hala_em_known_capability_mask) != 0 ||
        (contract->internal_mask & ~hala_em_known_capability_mask) != 0 ||
        (contract->promotion_ready_mask & ~hala_em_known_capability_mask) != 0) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "capability contract mask contains unknown flags");
    }
    if ((contract->promotion_ready_mask & ~(contract->public_mask | contract->internal_mask)) != 0) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "capability contract promotion mask exceeds declared scope");
    }
    if (contract->bridge_plan.active &&
        ((contract->public_mask | contract->internal_mask | contract->promotion_ready_mask) &
         HALA_EM_CAP_HARMONIC_BRIDGE) == 0) {
        return hala_em_fail(HALA_EM_STATUS_BRIDGE_PLAN_INCOMPLETE, "bridge plan is active but harmonic bridge capability is missing");
    }
    status = hala_em_bridge_plan_validate(&contract->bridge_plan);
    if (status != HALA_OK) {
        return status;
    }
    return HALA_OK;
}

void hala_em_capability_contract_promote(
    hala_em_capability_contract_t* contract,
    const hala_em_acceptance_result_t* acceptance,
    hala_em_scenario_t scenario)
{
    if (!contract || !acceptance || !acceptance->fully_passed) {
        return;
    }

    contract->promotion_ready_mask |=
        HALA_EM_CAP_FORMAL_OBJECTS |
        HALA_EM_CAP_RESULT_PACKAGE |
        HALA_EM_CAP_REGRESSION_PACKAGE |
        HALA_EM_CAP_INTEGRATION_ENTRY;
    if (scenario == HALA_EM_SCENARIO_TEACHING_SAMPLE) {
        contract->promotion_ready_mask |= HALA_EM_CAP_TEACHING_TEMPLATE;
    }
    if (scenario == HALA_EM_SCENARIO_HARMONIC_BRIDGE) {
        contract->promotion_ready_mask |= HALA_EM_CAP_HARMONIC_BRIDGE;
    }
}

hala_status_t hala_em_workflow_mask_describe(
    uint32_t workflow_mask,
    char* buffer,
    size_t buffer_size)
{
    if (!buffer || buffer_size == 0) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "workflow description buffer is invalid");
    }
    if ((workflow_mask & ~hala_em_required_workflows) != 0u) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "workflow mask contains unknown flags");
    }
    hala_em_describe_flags(
        workflow_mask,
        hala_em_workflow_flags,
        sizeof(hala_em_workflow_flags) / sizeof(hala_em_workflow_flags[0]),
        buffer,
        buffer_size);
    return HALA_OK;
}

hala_status_t hala_em_capability_mask_describe(
    uint32_t capability_mask,
    char* buffer,
    size_t buffer_size)
{
    if (!buffer || buffer_size == 0) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "capability description buffer is invalid");
    }
    if ((capability_mask & ~hala_em_known_capability_mask) != 0u) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "capability mask contains unknown flags");
    }
    hala_em_describe_flags(
        capability_mask,
        hala_em_capability_flags,
        sizeof(hala_em_capability_flags) / sizeof(hala_em_capability_flags[0]),
        buffer,
        buffer_size);
    return HALA_OK;
}

const hala_em_foundation_packet_t* hala_em_foundation_packet(void)
{
    return &hala_em_foundation_packet_data;
}

hala_status_t hala_em_foundation_packet_validate(void)
{
    const hala_em_foundation_packet_t* packet = &hala_em_foundation_packet_data;
    uint32_t object_mask = 0u;
    uint32_t object_semantic_mask = 0u;
    uint32_t workflow_mask = 0u;
    uint32_t gate_mask = 0u;
    uint32_t scenario_mask = 0u;
    uint32_t lane_mask = 0u;
    int relationship_field_modeling = 0;
    int relationship_asset_loading = 0;
    int relationship_solver_config = 0;
    int relationship_runtime = 0;
    int relationship_memory = 0;
    int relationship_array = 0;
    int relationship_numeric = 0;
    int relationship_hfss = 0;
    int relationship_cst = 0;
    int relationship_comsol = 0;
    int bridge_hfss = 0;
    int bridge_cst = 0;
    int bridge_comsol = 0;
    int promotion_foundation = 0;
    int promotion_cross = 0;
    int promotion_performance = 0;
    int reclaim_runtime_error = 0;
    int reclaim_runtime_diagnostic = 0;
    int reclaim_object_pool = 0;
    int reclaim_tensor_sparse = 0;
    int reclaim_numeric_special = 0;
    int asset_pack_result = 0;
    int asset_pack_solver_cache = 0;
    int asset_pack_regression = 0;
    int deliverable_functionality = 0;
    int deliverable_performance = 0;
    int deliverable_diagnostics = 0;
    int deliverable_documentation = 0;
    int deliverable_template = 0;
    int deliverable_public_sample = 0;
    int deliverable_internal_sample = 0;
    int integration_workspace = 0;
    int integration_scheduler = 0;
    int integration_project = 0;
    int32_t i;
    hala_status_t status;

    if (!hala_em_text_present(packet->packet_id) ||
        !hala_em_text_present(packet->version_tag) ||
        !hala_em_stage_valid(packet->stage)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "foundation packet identity is invalid");
    }
    if (packet->stage != HALA_EM_STAGE_FOUNDATION_FREEZE) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "foundation packet stage must remain foundation_freeze");
    }
    if (packet->public_capability_count <= 0 ||
        packet->internal_validation_capability_count <= 0 ||
        packet->runtime_alignment_count <= 0 ||
        packet->reference_profile_count <= 0 ||
        packet->documentation_asset_count <= 0 ||
        packet->capability_descriptor_count <= 0 ||
        packet->formal_object_count <= 0 ||
        packet->object_semantic_count <= 0 ||
        packet->workflow_count <= 0 ||
        packet->acceptance_gate_count <= 0 ||
        packet->diagnostic_tag_count <= 0 ||
        packet->reclaim_point_count <= 0 ||
        packet->asset_pack_contract_count <= 0 ||
        packet->stage_deliverable_count <= 0 ||
        packet->template_asset_count <= 0 ||
        packet->acceptance_case_count <= 0 ||
        packet->integration_route_count <= 0 ||
        packet->hardware_lane_count <= 0 ||
        packet->external_bridge_count <= 0 ||
        packet->relationship_contract_count <= 0 ||
        packet->promotion_rule_count <= 0 ||
        !packet->readiness ||
        !packet->external_bridge_plan) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "foundation packet tables are incomplete");
    }
    if (!hala_em_string_list_contains(packet->public_capabilities, packet->public_capability_count,
                                      "formal_objects") ||
        !hala_em_string_list_contains(packet->public_capabilities, packet->public_capability_count,
                                      "result_package") ||
        !hala_em_string_list_contains(packet->public_capabilities, packet->public_capability_count,
                                      "regression_package") ||
        !hala_em_string_list_contains(packet->public_capabilities, packet->public_capability_count,
                                      "teaching_template") ||
        !hala_em_string_list_contains(packet->public_capabilities, packet->public_capability_count,
                                      "integration_entry")) {
        return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP, "foundation packet public capabilities are incomplete");
    }
    if (!hala_em_string_list_contains(
            packet->internal_validation_capabilities,
            packet->internal_validation_capability_count,
            "solver_cache") ||
        !hala_em_string_list_contains(
            packet->internal_validation_capabilities,
            packet->internal_validation_capability_count,
            "harmonic_bridge") ||
        !hala_em_string_list_contains(
            packet->internal_validation_capabilities,
            packet->internal_validation_capability_count,
            "avx2_candidate") ||
        !hala_em_string_list_contains(
            packet->internal_validation_capabilities,
            packet->internal_validation_capability_count,
            "avx512_candidate") ||
        !hala_em_string_list_contains(
            packet->internal_validation_capabilities,
            packet->internal_validation_capability_count,
            "cuda_candidate")) {
        return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP, "foundation packet internal validation capabilities are incomplete");
    }
    if (!hala_em_string_list_contains(packet->runtime_alignment, packet->runtime_alignment_count,
                                      "runtime.error_model") ||
        !hala_em_string_list_contains(packet->runtime_alignment, packet->runtime_alignment_count,
                                      "runtime.diagnostic_tags") ||
        !hala_em_string_list_contains(packet->runtime_alignment, packet->runtime_alignment_count,
                                      "memory.object_pool") ||
        !hala_em_string_list_contains(packet->runtime_alignment, packet->runtime_alignment_count,
                                      "array.tensor_sparse_container") ||
        !hala_em_string_list_contains(packet->runtime_alignment, packet->runtime_alignment_count,
                                      "numeric.special_function_core")) {
        return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP, "foundation packet runtime alignment is incomplete");
    }
    if (!hala_em_string_list_contains(packet->reference_profiles, packet->reference_profile_count,
                                      "hfss_workflow_reference") ||
        !hala_em_string_list_contains(packet->reference_profiles, packet->reference_profile_count,
                                      "cst_static_field_capability_threshold") ||
        !hala_em_string_list_contains(packet->reference_profiles, packet->reference_profile_count,
                                      "comsol_result_interpretation_threshold")) {
        return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP, "foundation packet reference profiles are incomplete");
    }

    for (i = 0; i < packet->capability_descriptor_count; i++) {
        const hala_em_capability_descriptor_t* desc = &packet->capability_descriptors[i];

        if (!hala_em_text_present(desc->capability_id) ||
            !hala_em_capability_state_valid(desc->capability_state) ||
            !hala_em_stage_valid(desc->promotion_stage) ||
            !hala_em_text_present(desc->promotion_rule) ||
            (desc->workflow_mask & ~hala_em_required_workflows) != 0 ||
            desc->workflow_mask == 0u) {
            return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "foundation capability descriptor is invalid");
        }
        if (desc->capability_state == HALA_EM_CAPABILITY_PUBLIC_FREEZE &&
            !hala_em_string_list_contains(packet->public_capabilities,
                                          packet->public_capability_count,
                                          desc->capability_id)) {
            return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP, "public capability descriptor is missing from the public list");
        }
        if (desc->capability_state == HALA_EM_CAPABILITY_INTERNAL_ONLY &&
            !hala_em_string_list_contains(packet->internal_validation_capabilities,
                                          packet->internal_validation_capability_count,
                                          desc->capability_id)) {
            return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP, "internal capability descriptor is missing from the internal validation list");
        }
    }

    for (i = 0; i < packet->formal_object_count; i++) {
        const hala_em_formal_object_contract_t* object = &packet->formal_objects[i];

        if (!hala_em_object_kind_valid((int32_t)object->object_kind) ||
            !hala_em_text_present(object->object_id) ||
            !hala_em_text_present(object->display_name) ||
            !hala_em_text_present(object->asset_path) ||
            !hala_em_capability_state_valid(object->capability_state) ||
            (object->workflow_mask & ~hala_em_required_workflows) != 0 ||
            object->workflow_mask == 0u) {
            return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "foundation formal object contract is invalid");
        }
        object_mask |= (1u << (uint32_t)object->object_kind);
    }
    if ((object_mask & (1u << HALA_EM_OBJECT_FIELD)) == 0u ||
        (object_mask & (1u << HALA_EM_OBJECT_BOUNDARY_TABLE)) == 0u ||
        (object_mask & (1u << HALA_EM_OBJECT_POTENTIAL_RECORD)) == 0u ||
        (object_mask & (1u << HALA_EM_OBJECT_INTERPRETATION_REPORT)) == 0u) {
        return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP, "foundation formal objects are incomplete");
    }
    for (i = 0; i < packet->formal_object_count; i++) {
        if (!hala_em_find_object_semantics_in_packet(packet, packet->formal_objects[i].object_id)) {
            return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "each formal object must have a frozen object semantics contract");
        }
    }
    for (i = 0; i < packet->object_semantic_count; i++) {
        const hala_em_object_semantics_contract_t* semantic = &packet->object_semantics[i];
        const hala_em_formal_object_contract_t* formal_object;
        const hala_em_asset_pack_contract_t* primary_pack;
        const hala_em_asset_pack_contract_t* regression_pack;
        const hala_em_integration_route_t* workspace_route = NULL;
        const hala_em_integration_route_t* scheduler_route = NULL;
        const hala_em_integration_route_t* project_route = NULL;

        if (!hala_em_text_present(semantic->semantic_id) ||
            !hala_em_object_kind_valid((int32_t)semantic->object_kind) ||
            !hala_em_text_present(semantic->object_id) ||
            !hala_em_text_present(semantic->naming_contract) ||
            !hala_em_text_present(semantic->version_contract) ||
            !hala_em_text_present(semantic->parameter_scope) ||
            !hala_em_text_present(semantic->result_interpretation) ||
            !hala_em_text_present(semantic->primary_pack_id) ||
            !hala_em_text_present(semantic->regression_pack_id) ||
            !hala_em_text_present(semantic->shared_foundation_contract) ||
            !hala_em_text_present(semantic->writeback_target) ||
            !hala_em_text_present(semantic->reference_profile) ||
            !hala_em_capability_state_valid(semantic->capability_state)) {
            return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "foundation object semantics contract is invalid");
        }
        formal_object = hala_em_find_formal_object_contract_in_packet(packet, semantic->object_id);
        if (!formal_object ||
            formal_object->object_kind != semantic->object_kind ||
            formal_object->capability_state != semantic->capability_state) {
            return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "object semantics contract must align with the frozen formal object");
        }
        if (!hala_em_string_list_contains(packet->reference_profiles,
                                          packet->reference_profile_count,
                                          semantic->reference_profile)) {
            return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP, "object semantics reference profile is undefined");
        }
        primary_pack = hala_em_find_asset_pack_contract_in_packet(packet, semantic->primary_pack_id);
        regression_pack = hala_em_find_asset_pack_contract_in_packet(packet, semantic->regression_pack_id);
        if (!primary_pack || !regression_pack ||
            primary_pack->package_kind == HALA_EM_PACKAGE_REGRESSION_SAMPLE ||
            regression_pack->package_kind != HALA_EM_PACKAGE_REGRESSION_SAMPLE) {
            return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "object semantics package routing is invalid");
        }
        if (!hala_em_path_under_asset_pack(formal_object->asset_path, primary_pack->asset_path)) {
            return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "object semantics primary pack must own the frozen asset path");
        }
        if (hala_em_text_present(semantic->workspace_route_id)) {
            workspace_route = hala_em_find_integration_route_in_packet(packet, semantic->workspace_route_id);
            if (!workspace_route ||
                strcmp(workspace_route->primary_object_id, semantic->object_id) != 0) {
                return hala_em_fail(HALA_EM_STATUS_INTEGRATION_GAP, "object semantics workspace route is invalid");
            }
        }
        if (hala_em_text_present(semantic->scheduler_route_id)) {
            scheduler_route = hala_em_find_integration_route_in_packet(packet, semantic->scheduler_route_id);
            if (!scheduler_route ||
                strcmp(scheduler_route->primary_object_id, semantic->object_id) != 0) {
                return hala_em_fail(HALA_EM_STATUS_INTEGRATION_GAP, "object semantics scheduler route is invalid");
            }
        }
        if (hala_em_text_present(semantic->project_route_id)) {
            project_route = hala_em_find_integration_route_in_packet(packet, semantic->project_route_id);
            if (!project_route ||
                strcmp(project_route->primary_object_id, semantic->object_id) != 0) {
                return hala_em_fail(HALA_EM_STATUS_INTEGRATION_GAP, "object semantics project route is invalid");
            }
        }
        if (!hala_em_text_present(semantic->acceptance_gate_ids) ||
            strcmp(semantic->acceptance_gate_ids,
                   hala_em_frozen_object_acceptance_gate_ids) != 0) {
            return hala_em_fail(HALA_EM_STATUS_ACCEPTANCE_FAIL,
                                "object semantics acceptance gates are incomplete");
        }

        switch (semantic->object_kind) {
            case HALA_EM_OBJECT_FIELD:
                if (strcmp(semantic->primary_pack_id, "em.result_object_pack") != 0 ||
                    strcmp(semantic->regression_pack_id, "em.regression_sample_pack") != 0 ||
                    workspace_route ||
                    scheduler_route ||
                    !project_route ||
                    strcmp(semantic->reference_profile, "hfss_workflow_reference") != 0) {
                    return hala_em_fail(HALA_EM_STATUS_INTEGRATION_GAP, "field object semantics routing is incomplete");
                }
                break;

            case HALA_EM_OBJECT_BOUNDARY_TABLE:
                if (strcmp(semantic->primary_pack_id, "em.solver_cache_pack") != 0 ||
                    strcmp(semantic->regression_pack_id, "em.regression_sample_pack") != 0 ||
                    workspace_route ||
                    scheduler_route ||
                    project_route ||
                    strcmp(semantic->reference_profile, "cst_static_field_capability_threshold") != 0) {
                    return hala_em_fail(HALA_EM_STATUS_INTEGRATION_GAP, "boundary table semantics routing is incomplete");
                }
                break;

            case HALA_EM_OBJECT_POTENTIAL_RECORD:
                if (strcmp(semantic->primary_pack_id, "em.solver_cache_pack") != 0 ||
                    strcmp(semantic->regression_pack_id, "em.regression_sample_pack") != 0 ||
                    workspace_route ||
                    !scheduler_route ||
                    project_route ||
                    strcmp(semantic->reference_profile, "comsol_result_interpretation_threshold") != 0) {
                    return hala_em_fail(HALA_EM_STATUS_INTEGRATION_GAP, "potential record semantics routing is incomplete");
                }
                break;

            case HALA_EM_OBJECT_INTERPRETATION_REPORT:
                if (strcmp(semantic->primary_pack_id, "em.result_object_pack") != 0 ||
                    strcmp(semantic->regression_pack_id, "em.regression_sample_pack") != 0 ||
                    !workspace_route ||
                    scheduler_route ||
                    project_route ||
                    strcmp(semantic->reference_profile, "comsol_result_interpretation_threshold") != 0) {
                    return hala_em_fail(HALA_EM_STATUS_INTEGRATION_GAP, "interpretation report semantics routing is incomplete");
                }
                break;

            default:
                return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "object semantics kind is invalid");
        }
        object_semantic_mask |= (1u << (uint32_t)semantic->object_kind);
    }
    if ((object_semantic_mask & object_mask) != object_mask) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "foundation object semantics are incomplete");
    }

    for (i = 0; i < packet->asset_pack_contract_count; i++) {
        const hala_em_asset_pack_contract_t* asset_pack = &packet->asset_pack_contracts[i];
        const char* expected_object_ids;

        if (!hala_em_text_present(asset_pack->pack_id) ||
            !hala_em_text_present(asset_pack->asset_path) ||
            !hala_em_text_present(asset_pack->object_ids) ||
            (asset_pack->workflow_mask & ~hala_em_required_workflows) != 0 ||
            asset_pack->workflow_mask == 0u ||
            !hala_em_text_present(asset_pack->integration_targets) ||
            !hala_em_capability_state_valid(asset_pack->capability_state) ||
            !hala_em_binary_flag_valid(asset_pack->allows_internal_instances)) {
            return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "foundation asset pack contract is invalid");
        }
        expected_object_ids = hala_em_expected_object_ids_for_package_kind(asset_pack->package_kind);
        if (!hala_em_text_present(expected_object_ids) ||
            strcmp(asset_pack->object_ids, expected_object_ids) != 0) {
            return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "asset pack object ledger does not match package kind");
        }
        if (asset_pack->package_kind == HALA_EM_PACKAGE_RESULT_OBJECT &&
            asset_pack->capability_state == HALA_EM_CAPABILITY_PUBLIC_FREEZE) {
            asset_pack_result = 1;
        } else if (asset_pack->package_kind == HALA_EM_PACKAGE_SOLVER_CACHE &&
                   asset_pack->capability_state == HALA_EM_CAPABILITY_INTERNAL_ONLY) {
            asset_pack_solver_cache = 1;
        } else if (asset_pack->package_kind == HALA_EM_PACKAGE_REGRESSION_SAMPLE &&
                   asset_pack->capability_state == HALA_EM_CAPABILITY_PUBLIC_FREEZE) {
            asset_pack_regression = 1;
        }
    }
    if (!asset_pack_result || !asset_pack_solver_cache || !asset_pack_regression) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "foundation asset pack contracts are incomplete");
    }
    if (!hala_em_path_under_asset_pack(
            hala_em_formal_object_contract_find("field_object")->asset_path,
            hala_em_find_asset_pack_contract_by_kind_in_packet(
                packet,
                HALA_EM_PACKAGE_RESULT_OBJECT)->asset_path) ||
        !hala_em_path_under_asset_pack(
            hala_em_formal_object_contract_find("interpretation_report")->asset_path,
            hala_em_find_asset_pack_contract_by_kind_in_packet(
                packet,
                HALA_EM_PACKAGE_RESULT_OBJECT)->asset_path) ||
        !hala_em_path_under_asset_pack(
            hala_em_formal_object_contract_find("boundary_excitation_table")->asset_path,
            hala_em_find_asset_pack_contract_by_kind_in_packet(
                packet,
                HALA_EM_PACKAGE_SOLVER_CACHE)->asset_path) ||
        !hala_em_path_under_asset_pack(
            hala_em_formal_object_contract_find("potential_record")->asset_path,
            hala_em_find_asset_pack_contract_by_kind_in_packet(
                packet,
                HALA_EM_PACKAGE_SOLVER_CACHE)->asset_path)) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "formal object asset paths must remain inside the declared asset packs");
    }

    for (i = 0; i < packet->workflow_count; i++) {
        const hala_em_workflow_contract_t* workflow = &packet->workflows[i];

        if (!hala_em_text_present(workflow->workflow_id) ||
            !hala_em_text_present(workflow->display_name) ||
            !hala_em_text_present(workflow->required_objects) ||
            !hala_em_text_present(workflow->outputs) ||
            !hala_em_text_present(workflow->runtime_alignment) ||
            !hala_em_text_present(workflow->reference_profile) ||
            !hala_em_capability_state_valid(workflow->capability_state) ||
            (workflow->workflow_flag & ~hala_em_required_workflows) != 0 ||
            workflow->workflow_flag == 0u) {
            return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "foundation workflow contract is invalid");
        }
        if (!hala_em_string_list_contains(packet->reference_profiles,
                                          packet->reference_profile_count,
                                          workflow->reference_profile)) {
            return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP, "workflow contract reference profile is undefined");
        }
        workflow_mask |= workflow->workflow_flag;
    }
    if ((workflow_mask & hala_em_required_workflows) != hala_em_required_workflows) {
        return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP, "foundation workflow contracts are incomplete");
    }

    for (i = 0; i < packet->acceptance_gate_count; i++) {
        const hala_em_acceptance_gate_contract_t* gate = &packet->acceptance_gates[i];

        if (!hala_em_text_present(gate->gate_id) ||
            !hala_em_gate_dimension_valid(gate->dimension) ||
            !hala_em_text_present(gate->metric_id) ||
            !hala_em_text_present(gate->comparator) ||
            !hala_em_is_finite(gate->threshold) ||
            !hala_em_text_present(gate->unit) ||
            !hala_em_text_present(gate->evidence_asset)) {
            return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "foundation acceptance gate contract is invalid");
        }
        gate_mask |= (1u << (uint32_t)gate->dimension);
    }
    if ((gate_mask & (1u << HALA_EM_GATE_FUNCTIONAL_COMPLETENESS)) == 0u ||
        (gate_mask & (1u << HALA_EM_GATE_NUMERICAL_STABILITY)) == 0u ||
        (gate_mask & (1u << HALA_EM_GATE_PERFORMANCE_CEILING)) == 0u) {
        return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP, "foundation acceptance gates are incomplete");
    }

    for (i = 0; i < packet->diagnostic_tag_count; i++) {
        const hala_em_diagnostic_tag_t* tag = &packet->diagnostic_tags[i];

        if (!hala_em_text_present(tag->tag_id) ||
            tag->warning_level < HALA_WARN_INFO ||
            tag->warning_level > HALA_WARN_CRITICAL ||
            !hala_em_text_present(tag->meaning)) {
            return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "foundation diagnostic tag is invalid");
        }
    }
    if (!hala_em_diagnostic_tag_defined(packet, "em.freeze.reclaim.runtime_ready") ||
        !hala_em_diagnostic_tag_defined(packet, "em.freeze.reclaim.diagnostic_ready") ||
        !hala_em_diagnostic_tag_defined(packet, "em.freeze.reclaim.memory_ready") ||
        !hala_em_diagnostic_tag_defined(packet, "em.freeze.reclaim.container_ready") ||
        !hala_em_diagnostic_tag_defined(packet, "em.freeze.reclaim.numeric_ready") ||
        !hala_em_diagnostic_tag_defined(packet, "em.freeze.deliverables_complete") ||
        !hala_em_diagnostic_tag_defined(packet, "em.freeze.reclaim_gap") ||
        !hala_em_diagnostic_tag_defined(packet, "em.freeze.deliverable_gap")) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "foundation diagnostic tags miss reclaim or deliverable coverage");
    }

    for (i = 0; i < packet->external_bridge_count; i++) {
        const hala_em_external_bridge_t* bridge = &packet->external_bridges[i];

        if (!hala_em_text_present(bridge->bridge_id) ||
            !hala_em_text_present(bridge->upstream) ||
            !hala_em_text_present(bridge->scope) ||
            !hala_em_capability_state_valid(bridge->capability_state) ||
            bridge->capability_state != HALA_EM_CAPABILITY_INTERNAL_ONLY ||
            !hala_em_text_present(bridge->replacement_plan) ||
            !hala_em_text_present(bridge->exit_condition)) {
            return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "foundation external bridge is invalid");
        }
        if (strcmp(bridge->bridge_id, "hfss_workflow_reference_bridge") == 0 &&
            strcmp(bridge->upstream, "hfss") == 0) {
            bridge_hfss = 1;
        } else if (strcmp(bridge->bridge_id, "cst_static_field_capability_threshold_bridge") == 0 &&
                   strcmp(bridge->upstream, "cst_studio_suite") == 0) {
            bridge_cst = 1;
        } else if (strcmp(bridge->bridge_id, "comsol_result_interpretation_bridge") == 0 &&
                   strcmp(bridge->upstream, "comsol_rf") == 0) {
            bridge_comsol = 1;
        }
    }
    if (!bridge_hfss || !bridge_cst || !bridge_comsol) {
        return hala_em_fail(HALA_EM_STATUS_BRIDGE_PLAN_INCOMPLETE, "foundation external bridge coverage is incomplete");
    }

    for (i = 0; i < packet->relationship_contract_count; i++) {
        const hala_em_relationship_contract_t* relation = &packet->relationship_contracts[i];

        if (!hala_em_text_present(relation->relation_id) ||
            !hala_em_text_present(relation->counterpart) ||
            !hala_em_text_present(relation->relation_kind) ||
            !hala_em_text_present(relation->scope) ||
            !hala_em_capability_state_valid(relation->capability_state) ||
            !hala_em_text_present(relation->evidence_asset)) {
            return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "foundation relationship contract is invalid");
        }
        if (strcmp(relation->relation_kind, "direct_workflow_service") != 0 &&
            strcmp(relation->relation_kind, "shared_foundation_alignment") != 0 &&
            strcmp(relation->relation_kind, "workflow_reference_only") != 0 &&
            strcmp(relation->relation_kind, "capability_threshold_reference_only") != 0 &&
            strcmp(relation->relation_kind, "result_interpretation_reference_only") != 0) {
            return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "foundation relationship kind is invalid");
        }
        if (strcmp(relation->relation_id, "workflow_field_modeling_and_boundary_confirmation") == 0 &&
            strcmp(relation->counterpart,
                   "field_modeling_and_physical_boundary_confirmation") == 0) {
            relationship_field_modeling = 1;
        } else if (strcmp(relation->relation_id,
                          "workflow_geometry_material_and_excitation_loading") == 0 &&
                   strcmp(relation->counterpart,
                          "geometry_material_and_excitation_asset_loading") == 0) {
            relationship_asset_loading = 1;
        } else if (strcmp(relation->relation_id,
                          "workflow_discretization_and_solver_configuration") == 0 &&
                   strcmp(relation->counterpart,
                          "discretization_strategy_and_solver_configuration") == 0) {
            relationship_solver_config = 1;
        } else if (strcmp(relation->relation_id, "shared_runtime_and_error_model") == 0 &&
                   strcmp(relation->counterpart, "unified_runtime_and_error_model") == 0) {
            relationship_runtime = 1;
        } else if (strcmp(relation->relation_id,
                          "shared_memory_allocator_and_object_pool") == 0 &&
                   strcmp(relation->counterpart,
                          "unified_memory_allocator_and_object_pool") == 0) {
            relationship_memory = 1;
        } else if (strcmp(relation->relation_id,
                          "shared_array_tensor_and_sparse_container") == 0 &&
                   strcmp(relation->counterpart,
                          "array_tensor_and_sparse_container") == 0) {
            relationship_array = 1;
        } else if (strcmp(relation->relation_id,
                          "shared_numeric_and_special_function_core") == 0 &&
                   strcmp(relation->counterpart,
                          "numeric_and_special_function_core") == 0) {
            relationship_numeric = 1;
        } else if (strcmp(relation->relation_id, "reference_hfss") == 0 &&
                   strcmp(relation->counterpart, "hfss_workflow_reference") == 0) {
            relationship_hfss = 1;
        } else if (strcmp(relation->relation_id,
                          "reference_cst_static_field_threshold") == 0 &&
                   strcmp(relation->counterpart,
                          "cst_static_field_capability_threshold") == 0) {
            relationship_cst = 1;
        } else if (strcmp(relation->relation_id,
                          "reference_comsol_result_interpretation") == 0 &&
                   strcmp(relation->counterpart,
                          "comsol_result_interpretation_threshold") == 0) {
            relationship_comsol = 1;
        }
    }
    if (!relationship_field_modeling ||
        !relationship_asset_loading ||
        !relationship_solver_config ||
        !relationship_runtime ||
        !relationship_memory ||
        !relationship_array ||
        !relationship_numeric ||
        !relationship_hfss ||
        !relationship_cst ||
        !relationship_comsol) {
        return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP, "foundation relationship contracts are incomplete");
    }

    for (i = 0; i < packet->reclaim_point_count; i++) {
        const hala_em_reclaim_point_t* reclaim = &packet->reclaim_points[i];

        if (!hala_em_text_present(reclaim->reclaim_id) ||
            !hala_em_text_present(reclaim->shared_layer) ||
            !hala_em_text_present(reclaim->reuse_scope) ||
            !hala_em_text_present(reclaim->owned_assets) ||
            !hala_em_text_present(reclaim->writeback_target) ||
            !hala_em_text_present(reclaim->diagnostic_tag)) {
            return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "foundation reclaim point is invalid");
        }
        if (!hala_em_string_list_contains(packet->runtime_alignment,
                                          packet->runtime_alignment_count,
                                          reclaim->shared_layer)) {
            return hala_em_fail(HALA_EM_STATUS_RECLAIM_GAP, "reclaim point shared layer is not part of runtime alignment");
        }
        if (!hala_em_prefix_matches(reclaim->writeback_target, "doc02://")) {
            return hala_em_fail(HALA_EM_STATUS_RECLAIM_GAP, "reclaim point writeback target must route into doc02");
        }
        if (!hala_em_diagnostic_tag_defined(packet, reclaim->diagnostic_tag)) {
            return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "reclaim point diagnostic tag is undefined");
        }
        if (strcmp(reclaim->reclaim_id, "runtime_error_model") == 0 &&
            strcmp(reclaim->shared_layer, "runtime.error_model") == 0) {
            reclaim_runtime_error = 1;
        } else if (strcmp(reclaim->reclaim_id, "runtime_diagnostic_tags") == 0 &&
                   strcmp(reclaim->shared_layer, "runtime.diagnostic_tags") == 0) {
            reclaim_runtime_diagnostic = 1;
        } else if (strcmp(reclaim->reclaim_id, "allocator_object_pool") == 0 &&
                   strcmp(reclaim->shared_layer, "memory.object_pool") == 0) {
            reclaim_object_pool = 1;
        } else if (strcmp(reclaim->reclaim_id, "tensor_sparse_container") == 0 &&
                   strcmp(reclaim->shared_layer, "array.tensor_sparse_container") == 0) {
            reclaim_tensor_sparse = 1;
        } else if (strcmp(reclaim->reclaim_id, "numeric_special_core") == 0 &&
                   strcmp(reclaim->shared_layer, "numeric.special_function_core") == 0) {
            reclaim_numeric_special = 1;
        }
    }
    if (!reclaim_runtime_error ||
        !reclaim_runtime_diagnostic ||
        !reclaim_object_pool ||
        !reclaim_tensor_sparse ||
        !reclaim_numeric_special) {
        return hala_em_fail(HALA_EM_STATUS_RECLAIM_GAP, "foundation reclaim points are incomplete");
    }

    for (i = 0; i < packet->stage_deliverable_count; i++) {
        const hala_em_stage_deliverable_t* deliverable = &packet->stage_deliverables[i];

        if (!hala_em_text_present(deliverable->deliverable_id) ||
            !hala_em_text_present(deliverable->deliverable_kind) ||
            !hala_em_text_present(deliverable->asset_path) ||
            !hala_em_text_present(deliverable->owner_workflow) ||
            !hala_em_text_present(deliverable->commitment) ||
            !hala_em_capability_state_valid(deliverable->capability_state) ||
            !hala_em_binary_flag_valid(deliverable->public_sample) ||
            !hala_em_text_present(deliverable->diagnostic_tag)) {
            return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "foundation stage deliverable is invalid");
        }
        if (!hala_em_workflow_contract_defined(packet, deliverable->owner_workflow)) {
            return hala_em_fail(HALA_EM_STATUS_DELIVERABLE_GAP, "stage deliverable owner workflow is undefined");
        }
        if (!hala_em_diagnostic_tag_defined(packet, deliverable->diagnostic_tag)) {
            return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "stage deliverable diagnostic tag is undefined");
        }

        if (strcmp(deliverable->deliverable_kind, "functionality") == 0) {
            deliverable_functionality = 1;
        } else if (strcmp(deliverable->deliverable_kind, "performance") == 0) {
            deliverable_performance = 1;
        } else if (strcmp(deliverable->deliverable_kind, "diagnostics") == 0) {
            deliverable_diagnostics = 1;
        } else if (strcmp(deliverable->deliverable_kind, "documentation") == 0) {
            deliverable_documentation = 1;
        } else if (strcmp(deliverable->deliverable_kind, "template") == 0) {
            deliverable_template = 1;
            if (!deliverable->public_sample ||
                deliverable->capability_state != HALA_EM_CAPABILITY_PUBLIC_FREEZE) {
                return hala_em_fail(HALA_EM_STATUS_DELIVERABLE_GAP, "template deliverable must stay public");
            }
        } else if (strcmp(deliverable->deliverable_kind, "public_sample") == 0) {
            deliverable_public_sample = 1;
            if (!deliverable->public_sample ||
                deliverable->capability_state != HALA_EM_CAPABILITY_PUBLIC_FREEZE) {
                return hala_em_fail(HALA_EM_STATUS_DELIVERABLE_GAP, "public sample deliverable must stay public");
            }
        } else if (strcmp(deliverable->deliverable_kind, "internal_sample") == 0) {
            deliverable_internal_sample = 1;
            if (deliverable->public_sample ||
                deliverable->capability_state != HALA_EM_CAPABILITY_INTERNAL_ONLY) {
                return hala_em_fail(HALA_EM_STATUS_DELIVERABLE_GAP, "internal sample deliverable must stay internal");
            }
        } else {
            return hala_em_fail(HALA_EM_STATUS_DELIVERABLE_GAP, "stage deliverable kind is invalid");
        }
    }
    if (!deliverable_functionality ||
        !deliverable_performance ||
        !deliverable_diagnostics ||
        !deliverable_documentation ||
        !deliverable_template ||
        !deliverable_public_sample ||
        !deliverable_internal_sample) {
        return hala_em_fail(HALA_EM_STATUS_DELIVERABLE_GAP, "foundation stage deliverables are incomplete");
    }

    for (i = 0; i < packet->template_asset_count; i++) {
        const hala_em_template_asset_t* asset = &packet->template_assets[i];

        if (!hala_em_text_present(asset->template_id) ||
            (asset->scenario != HALA_EM_SCENARIO_TEACHING_SAMPLE &&
             asset->scenario != HALA_EM_SCENARIO_HARMONIC_BRIDGE) ||
            !hala_em_text_present(asset->asset_path) ||
            !hala_em_capability_state_valid(asset->capability_state) ||
            (asset->workflow_mask & ~hala_em_required_workflows) != 0 ||
            asset->workflow_mask == 0u ||
            !hala_em_text_present(asset->reference_profile) ||
            !hala_em_text_present(asset->documentation_asset)) {
            return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "foundation template asset is invalid");
        }
        if (!hala_em_string_list_contains(packet->reference_profiles,
                                          packet->reference_profile_count,
                                          asset->reference_profile)) {
            return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP, "template asset reference profile is undefined");
        }
        if (!hala_em_string_list_contains(packet->documentation_assets,
                                          packet->documentation_asset_count,
                                          asset->documentation_asset)) {
            return hala_em_fail(HALA_EM_STATUS_DELIVERABLE_GAP, "template asset documentation entry is undefined");
        }
        scenario_mask |= (1u << (uint32_t)asset->scenario);
    }

    for (i = 0; i < packet->acceptance_case_count; i++) {
        const hala_em_acceptance_case_desc_t* sample = &packet->acceptance_cases[i];

        if (!hala_em_text_present(sample->case_id) ||
            (sample->scenario != HALA_EM_SCENARIO_TEACHING_SAMPLE &&
             sample->scenario != HALA_EM_SCENARIO_HARMONIC_BRIDGE) ||
            (sample->workflow_mask & ~hala_em_required_workflows) != 0 ||
            sample->workflow_mask == 0u ||
            !hala_em_text_present(sample->asset_path) ||
            !hala_em_text_present(sample->reference_profile) ||
            !hala_em_text_present(sample->documentation_asset) ||
            !hala_em_capability_state_valid(sample->capability_state) ||
            !hala_em_binary_flag_valid(sample->public_sample)) {
            return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "foundation acceptance case is invalid");
        }
        if (!hala_em_string_list_contains(packet->reference_profiles,
                                          packet->reference_profile_count,
                                          sample->reference_profile)) {
            return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP, "acceptance case reference profile is undefined");
        }
        if (!hala_em_string_list_contains(packet->documentation_assets,
                                          packet->documentation_asset_count,
                                          sample->documentation_asset)) {
            return hala_em_fail(HALA_EM_STATUS_DELIVERABLE_GAP, "acceptance case documentation entry is undefined");
        }
        scenario_mask |= (1u << (uint32_t)sample->scenario);
    }
    if ((scenario_mask & (1u << HALA_EM_SCENARIO_TEACHING_SAMPLE)) == 0u ||
        (scenario_mask & (1u << HALA_EM_SCENARIO_HARMONIC_BRIDGE)) == 0u) {
        return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP, "foundation scenarios are incomplete");
    }

    for (i = 0; i < packet->integration_route_count; i++) {
        const hala_em_integration_route_t* route = &packet->integration_routes[i];
        const hala_em_formal_object_contract_t* formal_object;

        if (!hala_em_text_present(route->entry_id) ||
            !hala_em_text_present(route->target_system) ||
            !hala_em_text_present(route->primary_object_id) ||
            !hala_em_text_present(route->asset_path)) {
            return hala_em_fail(HALA_EM_STATUS_INTEGRATION_GAP, "foundation integration route is invalid");
        }
        formal_object = hala_em_find_formal_object_contract_in_packet(packet, route->primary_object_id);
        if (!formal_object) {
            return hala_em_fail(HALA_EM_STATUS_INTEGRATION_GAP, "integration route primary object is undefined");
        }
        if (strcmp(formal_object->asset_path, route->asset_path) != 0) {
            return hala_em_fail(HALA_EM_STATUS_INTEGRATION_GAP, "integration route asset path must match the frozen formal object");
        }
        if (strcmp(route->entry_id, "hala.em.desktop_workspace_entry") == 0 &&
            strcmp(route->target_system, "desktop_shell.workspace") == 0 &&
            strcmp(route->primary_object_id, "interpretation_report") == 0) {
            integration_workspace = 1;
        } else if (strcmp(route->entry_id, "hala.em.scheduler_cache_entry") == 0 &&
                   strcmp(route->target_system, "task_scheduler") == 0 &&
                   strcmp(route->primary_object_id, "potential_record") == 0) {
            integration_scheduler = 1;
        } else if (strcmp(route->entry_id, "hala.em.project_result_entry") == 0 &&
                   strcmp(route->target_system, "project_engineering_space") == 0 &&
                   strcmp(route->primary_object_id, "field_object") == 0) {
            integration_project = 1;
        }
    }
    if (!integration_workspace || !integration_scheduler || !integration_project) {
        return hala_em_fail(HALA_EM_STATUS_INTEGRATION_GAP, "foundation integration routes are incomplete");
    }

    for (i = 0; i < packet->hardware_lane_count; i++) {
        const hala_em_hardware_lane_t* lane = &packet->hardware_lanes[i];

        if (!hala_em_text_present(lane->lane_id) ||
            !hala_em_capability_state_valid(lane->capability_state) ||
            lane->capability_state != HALA_EM_CAPABILITY_INTERNAL_ONLY ||
            !hala_em_text_present(lane->evaluation_scope) ||
            !hala_em_text_present(lane->promotion_rule)) {
            return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "foundation hardware lane is invalid");
        }
        if (lane->capability_bit != HALA_EM_CAP_AVX2_CANDIDATE &&
            lane->capability_bit != HALA_EM_CAP_AVX512_CANDIDATE &&
            lane->capability_bit != HALA_EM_CAP_CUDA_CANDIDATE) {
            return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "foundation hardware lane capability bit is invalid");
        }
        lane_mask |= lane->capability_bit;
    }
    if ((lane_mask & HALA_EM_CAP_AVX2_CANDIDATE) == 0u ||
        (lane_mask & HALA_EM_CAP_AVX512_CANDIDATE) == 0u ||
        (lane_mask & HALA_EM_CAP_CUDA_CANDIDATE) == 0u) {
        return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP, "foundation hardware lanes are incomplete");
    }

    for (i = 0; i < packet->promotion_rule_count; i++) {
        const hala_em_promotion_rule_t* rule = &packet->promotion_rules[i];
        int32_t j;

        if (!hala_em_text_present(rule->rule_id) ||
            !hala_em_stage_valid(rule->from_stage) ||
            !hala_em_stage_valid(rule->to_stage) ||
            rule->from_stage == rule->to_stage ||
            !rule->required_gate_ids ||
            rule->required_gate_count <= 0 ||
            !rule->required_deliverable_ids ||
            rule->required_deliverable_count <= 0 ||
            !rule->required_reclaim_ids ||
            rule->required_reclaim_count <= 0 ||
            !rule->required_bridge_ids ||
            rule->required_bridge_count <= 0 ||
            !rule->promoted_capabilities ||
            rule->promoted_capability_count <= 0 ||
            !hala_em_text_present(rule->note)) {
            return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "foundation promotion rule is invalid");
        }
        for (j = 0; j < rule->required_gate_count; j++) {
            if (!hala_em_acceptance_gate_contract_defined(packet, rule->required_gate_ids[j])) {
                return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP, "promotion rule references an unknown acceptance gate");
            }
        }
        for (j = 0; j < rule->required_deliverable_count; j++) {
            if (!hala_em_stage_deliverable_defined(packet, rule->required_deliverable_ids[j])) {
                return hala_em_fail(HALA_EM_STATUS_DELIVERABLE_GAP, "promotion rule references an unknown stage deliverable");
            }
        }
        for (j = 0; j < rule->required_reclaim_count; j++) {
            if (!hala_em_reclaim_point_defined(packet, rule->required_reclaim_ids[j])) {
                return hala_em_fail(HALA_EM_STATUS_RECLAIM_GAP, "promotion rule references an unknown reclaim point");
            }
        }
        for (j = 0; j < rule->required_bridge_count; j++) {
            if (!hala_em_external_bridge_defined(packet, rule->required_bridge_ids[j])) {
                return hala_em_fail(HALA_EM_STATUS_BRIDGE_PLAN_INCOMPLETE, "promotion rule references an unknown external bridge");
            }
        }
        for (j = 0; j < rule->promoted_capability_count; j++) {
            if (!hala_em_capability_descriptor_defined(packet, rule->promoted_capabilities[j])) {
                return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP, "promotion rule references an unknown capability");
            }
        }
        if (strcmp(rule->rule_id, "foundation_freeze_to_first_batch_usable") == 0 &&
            rule->from_stage == HALA_EM_STAGE_FOUNDATION_FREEZE &&
            rule->to_stage == HALA_EM_STAGE_FIRST_BATCH_USABLE) {
            promotion_foundation = 1;
        } else if (strcmp(rule->rule_id, "first_batch_usable_to_cross_module_coordination") == 0 &&
                   rule->from_stage == HALA_EM_STAGE_FIRST_BATCH_USABLE &&
                   rule->to_stage == HALA_EM_STAGE_CROSS_MODULE_COORDINATION) {
            promotion_cross = 1;
        } else if (strcmp(rule->rule_id, "cross_module_coordination_to_performance_closure") == 0 &&
                   rule->from_stage == HALA_EM_STAGE_CROSS_MODULE_COORDINATION &&
                   rule->to_stage == HALA_EM_STAGE_PERFORMANCE_CLOSURE) {
            promotion_performance = 1;
        }
    }
    if (!promotion_foundation || !promotion_cross || !promotion_performance) {
        return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP, "foundation promotion rules are incomplete");
    }

    if (!packet->readiness ||
        !hala_em_stage_valid(packet->readiness->current_stage) ||
        !hala_em_stage_valid(packet->readiness->promotion_target) ||
        packet->readiness->current_stage != packet->stage ||
        packet->readiness->promotion_target != HALA_EM_STAGE_FIRST_BATCH_USABLE ||
        !hala_em_is_finite(packet->readiness->public_capability_coverage_ratio) ||
        packet->readiness->public_capability_coverage_ratio < 0.0 ||
        packet->readiness->public_capability_coverage_ratio > 1.0 ||
        !hala_em_is_finite(packet->readiness->formal_object_coverage_ratio) ||
        packet->readiness->formal_object_coverage_ratio < 0.0 ||
        packet->readiness->formal_object_coverage_ratio > 1.0 ||
        !hala_em_is_finite(packet->readiness->workflow_coverage_ratio) ||
        packet->readiness->workflow_coverage_ratio < 0.0 ||
        packet->readiness->workflow_coverage_ratio > 1.0 ||
        !hala_em_is_finite(packet->readiness->deliverable_coverage_ratio) ||
        packet->readiness->deliverable_coverage_ratio < 0.0 ||
        packet->readiness->deliverable_coverage_ratio > 1.0 ||
        !hala_em_is_finite(packet->readiness->reclaim_coverage_ratio) ||
        packet->readiness->reclaim_coverage_ratio < 0.0 ||
        packet->readiness->reclaim_coverage_ratio > 1.0 ||
        !hala_em_is_finite(packet->readiness->acceptance_case_coverage_ratio) ||
        packet->readiness->acceptance_case_coverage_ratio < 0.0 ||
        packet->readiness->acceptance_case_coverage_ratio > 1.0 ||
        !hala_em_is_finite(packet->readiness->integration_route_coverage_ratio) ||
        packet->readiness->integration_route_coverage_ratio < 0.0 ||
        packet->readiness->integration_route_coverage_ratio > 1.0 ||
        !hala_em_is_finite(packet->readiness->bridge_exit_plan_coverage_ratio) ||
        packet->readiness->bridge_exit_plan_coverage_ratio < 0.0 ||
        packet->readiness->bridge_exit_plan_coverage_ratio > 1.0 ||
        !hala_em_is_finite(packet->readiness->max_relative_linf_error) ||
        packet->readiness->max_relative_linf_error < 0.0 ||
        !hala_em_is_finite(packet->readiness->min_performance_ratio) ||
        packet->readiness->min_performance_ratio <= 0.0 ||
        !hala_em_binary_flag_valid(packet->readiness->gate_public_capability_coverage) ||
        !hala_em_binary_flag_valid(packet->readiness->gate_formal_object_coverage) ||
        !hala_em_binary_flag_valid(packet->readiness->gate_workflow_coverage) ||
        !hala_em_binary_flag_valid(packet->readiness->gate_deliverable_coverage) ||
        !hala_em_binary_flag_valid(packet->readiness->gate_reclaim_coverage) ||
        !hala_em_binary_flag_valid(packet->readiness->gate_acceptance_case_coverage) ||
        !hala_em_binary_flag_valid(packet->readiness->gate_integration_route_coverage) ||
        !hala_em_binary_flag_valid(packet->readiness->gate_bridge_exit_plan_coverage) ||
        !hala_em_binary_flag_valid(packet->readiness->promotion_ready) ||
        packet->readiness->blocking_item_count < 0) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "foundation readiness snapshot is invalid");
    }
    if (packet->readiness->gate_public_capability_coverage &&
        packet->readiness->public_capability_coverage_ratio < 1.0 - 1.0e-12) {
        return hala_em_fail(HALA_EM_STATUS_ACCEPTANCE_FAIL, "foundation readiness public capability coverage is incomplete");
    }
    if (packet->readiness->gate_formal_object_coverage &&
        packet->readiness->formal_object_coverage_ratio < 1.0 - 1.0e-12) {
        return hala_em_fail(HALA_EM_STATUS_ACCEPTANCE_FAIL, "foundation readiness formal object coverage is incomplete");
    }
    if (packet->readiness->gate_workflow_coverage &&
        packet->readiness->workflow_coverage_ratio < 1.0 - 1.0e-12) {
        return hala_em_fail(HALA_EM_STATUS_ACCEPTANCE_FAIL, "foundation readiness workflow coverage is incomplete");
    }
    if (packet->readiness->gate_deliverable_coverage &&
        packet->readiness->deliverable_coverage_ratio < 1.0 - 1.0e-12) {
        return hala_em_fail(HALA_EM_STATUS_ACCEPTANCE_FAIL, "foundation readiness deliverable coverage is incomplete");
    }
    if (packet->readiness->gate_reclaim_coverage &&
        packet->readiness->reclaim_coverage_ratio < 1.0 - 1.0e-12) {
        return hala_em_fail(HALA_EM_STATUS_ACCEPTANCE_FAIL, "foundation readiness reclaim coverage is incomplete");
    }
    if (packet->readiness->gate_acceptance_case_coverage &&
        packet->readiness->acceptance_case_coverage_ratio < 1.0 - 1.0e-12) {
        return hala_em_fail(HALA_EM_STATUS_ACCEPTANCE_FAIL, "foundation readiness acceptance case coverage is incomplete");
    }
    if (packet->readiness->gate_integration_route_coverage &&
        packet->readiness->integration_route_coverage_ratio < 1.0 - 1.0e-12) {
        return hala_em_fail(HALA_EM_STATUS_ACCEPTANCE_FAIL, "foundation readiness integration coverage is incomplete");
    }
    if (packet->readiness->gate_bridge_exit_plan_coverage &&
        packet->readiness->bridge_exit_plan_coverage_ratio < 1.0 - 1.0e-12) {
        return hala_em_fail(HALA_EM_STATUS_ACCEPTANCE_FAIL, "foundation readiness bridge exit coverage is incomplete");
    }
    if (packet->readiness->promotion_ready &&
        packet->readiness->blocking_item_count != 0) {
        return hala_em_fail(HALA_EM_STATUS_ACCEPTANCE_FAIL, "foundation readiness cannot be promotion-ready while blocking items remain");
    }
    if (!packet->readiness->promotion_ready &&
        (!packet->readiness->blocking_items || packet->readiness->blocking_item_count == 0)) {
        return hala_em_fail(HALA_EM_STATUS_ACCEPTANCE_FAIL, "foundation readiness must list blockers when promotion is not ready");
    }
    if (packet->readiness->blocking_item_count > 0 && !packet->readiness->blocking_items) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "foundation readiness blocking items are missing");
    }

    status = hala_em_bridge_plan_validate(packet->external_bridge_plan);
    if (status != HALA_OK) {
        return status;
    }
    if (!hala_em_external_bridge_defined(packet, packet->external_bridge_plan->bridge_name)) {
        return hala_em_fail(HALA_EM_STATUS_BRIDGE_PLAN_INCOMPLETE, "aggregate bridge plan must point at a declared external bridge");
    }
    return HALA_OK;
}

hala_status_t hala_em_foundation_packet_format(char* buffer, size_t buffer_size)
{
    const hala_em_foundation_packet_t* packet;
    hala_status_t status;
    size_t used = 0;
    int32_t i;
    char asset_packs[HALA_EM_REPORT_CAP];
    char blocking_items[HALA_EM_NOTE_CAP];
    char diagnostic_tags[HALA_EM_REPORT_CAP];
    char documentation_assets[HALA_EM_NOTE_CAP];
    char object_semantics[HALA_EM_REPORT_CAP];
    char reference_profiles[HALA_EM_NOTE_CAP];
    char runtime_alignment[HALA_EM_NOTE_CAP];

    if (!buffer || buffer_size == 0) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "foundation packet format buffer is invalid");
    }
    buffer[0] = '\0';

    status = hala_em_foundation_packet_validate();
    if (status != HALA_OK) {
        return status;
    }
    packet = hala_em_foundation_packet();
    hala_em_describe_asset_pack_contracts(
        packet->asset_pack_contracts,
        packet->asset_pack_contract_count,
        asset_packs,
        sizeof(asset_packs));
    hala_em_describe_string_list(
        packet->runtime_alignment,
        packet->runtime_alignment_count,
        runtime_alignment,
        sizeof(runtime_alignment));
    hala_em_describe_string_list(
        packet->reference_profiles,
        packet->reference_profile_count,
        reference_profiles,
        sizeof(reference_profiles));
    hala_em_describe_string_list(
        packet->documentation_assets,
        packet->documentation_asset_count,
        documentation_assets,
        sizeof(documentation_assets));
    hala_em_describe_diagnostic_tags(
        packet->diagnostic_tags,
        packet->diagnostic_tag_count,
        diagnostic_tags,
        sizeof(diagnostic_tags));
    hala_em_describe_object_semantics(
        packet->object_semantics,
        packet->object_semantic_count,
        object_semantics,
        sizeof(object_semantics));
    hala_em_describe_string_list(
        packet->readiness->blocking_items,
        packet->readiness->blocking_item_count,
        blocking_items,
        sizeof(blocking_items));

    status = hala_em_buffer_append(
        buffer,
        buffer_size,
        &used,
        "packet_id=%s\nstage=%s\nversion_tag=%s\n",
        packet->packet_id,
        hala_em_stage_name(packet->stage),
        packet->version_tag);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_em_buffer_append(buffer, buffer_size, &used, "public_capabilities=");
    if (status != HALA_OK) {
        return status;
    }
    for (i = 0; i < packet->public_capability_count; i++) {
        status = hala_em_buffer_append(
            buffer,
            buffer_size,
            &used,
            "%s%s",
            i == 0 ? "" : ",",
            packet->public_capabilities[i]);
        if (status != HALA_OK) {
            return status;
        }
    }

    status = hala_em_buffer_append(buffer, buffer_size, &used, "\ninternal_validation=");
    if (status != HALA_OK) {
        return status;
    }
    for (i = 0; i < packet->internal_validation_capability_count; i++) {
        status = hala_em_buffer_append(
            buffer,
            buffer_size,
            &used,
            "%s%s",
            i == 0 ? "" : ",",
            packet->internal_validation_capabilities[i]);
        if (status != HALA_OK) {
            return status;
        }
    }

    status = hala_em_buffer_append(buffer, buffer_size, &used, "\nformal_objects=");
    if (status != HALA_OK) {
        return status;
    }
    for (i = 0; i < packet->formal_object_count; i++) {
        status = hala_em_buffer_append(
            buffer,
            buffer_size,
            &used,
            "%s%s",
            i == 0 ? "" : ",",
            packet->formal_objects[i].object_id);
        if (status != HALA_OK) {
            return status;
        }
    }

    status = hala_em_buffer_append(buffer, buffer_size, &used, "\nworkflows=");
    if (status != HALA_OK) {
        return status;
    }
    for (i = 0; i < packet->workflow_count; i++) {
        status = hala_em_buffer_append(
            buffer,
            buffer_size,
            &used,
            "%s%s",
            i == 0 ? "" : ",",
            packet->workflows[i].workflow_id);
        if (status != HALA_OK) {
            return status;
        }
    }

    status = hala_em_buffer_append(buffer, buffer_size, &used, "\nacceptance_gates=");
    if (status != HALA_OK) {
        return status;
    }
    for (i = 0; i < packet->acceptance_gate_count; i++) {
        status = hala_em_buffer_append(
            buffer,
            buffer_size,
            &used,
            "%s%s:%s",
            i == 0 ? "" : ",",
            packet->acceptance_gates[i].gate_id,
            hala_em_gate_dimension_name(packet->acceptance_gates[i].dimension));
        if (status != HALA_OK) {
            return status;
        }
    }

    status = hala_em_buffer_append(
        buffer,
        buffer_size,
        &used,
        "\nruntime_alignment=%s\nreference_profiles=%s\ndocumentation_assets=%s\ndiagnostic_tags=%s",
        runtime_alignment,
        reference_profiles,
        documentation_assets,
        diagnostic_tags);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_em_buffer_append(buffer, buffer_size, &used, "\nreclaim_points=");
    if (status != HALA_OK) {
        return status;
    }
    for (i = 0; i < packet->reclaim_point_count; i++) {
        status = hala_em_buffer_append(
            buffer,
            buffer_size,
            &used,
            "%s%s:%s",
            i == 0 ? "" : ",",
            packet->reclaim_points[i].reclaim_id,
            packet->reclaim_points[i].shared_layer);
        if (status != HALA_OK) {
            return status;
        }
    }

    status = hala_em_buffer_append(
        buffer,
        buffer_size,
        &used,
        "\nobject_semantics=%s",
        object_semantics);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_em_buffer_append(
        buffer,
        buffer_size,
        &used,
        "\nasset_packs=%s",
        asset_packs);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_em_buffer_append(buffer, buffer_size, &used, "\nstage_deliverables=");
    if (status != HALA_OK) {
        return status;
    }
    for (i = 0; i < packet->stage_deliverable_count; i++) {
        status = hala_em_buffer_append(
            buffer,
            buffer_size,
            &used,
            "%s%s:%s",
            i == 0 ? "" : ",",
            packet->stage_deliverables[i].deliverable_id,
            packet->stage_deliverables[i].deliverable_kind);
        if (status != HALA_OK) {
            return status;
        }
    }

    status = hala_em_buffer_append(buffer, buffer_size, &used, "\ntemplates=");
    if (status != HALA_OK) {
        return status;
    }
    for (i = 0; i < packet->template_asset_count; i++) {
        status = hala_em_buffer_append(
            buffer,
            buffer_size,
            &used,
            "%s%s",
            i == 0 ? "" : ",",
            packet->template_assets[i].template_id);
        if (status != HALA_OK) {
            return status;
        }
    }

    status = hala_em_buffer_append(buffer, buffer_size, &used, "\nacceptance_cases=");
    if (status != HALA_OK) {
        return status;
    }
    for (i = 0; i < packet->acceptance_case_count; i++) {
        status = hala_em_buffer_append(
            buffer,
            buffer_size,
            &used,
            "%s%s:%s",
            i == 0 ? "" : ",",
            packet->acceptance_cases[i].case_id,
            hala_em_scenario_name(packet->acceptance_cases[i].scenario));
        if (status != HALA_OK) {
            return status;
        }
    }

    status = hala_em_buffer_append(buffer, buffer_size, &used, "\nintegration_routes=");
    if (status != HALA_OK) {
        return status;
    }
    for (i = 0; i < packet->integration_route_count; i++) {
        status = hala_em_buffer_append(
            buffer,
            buffer_size,
            &used,
            "%s%s",
            i == 0 ? "" : ",",
            packet->integration_routes[i].entry_id);
        if (status != HALA_OK) {
            return status;
        }
    }

    status = hala_em_buffer_append(buffer, buffer_size, &used, "\nhardware_lanes=");
    if (status != HALA_OK) {
        return status;
    }
    for (i = 0; i < packet->hardware_lane_count; i++) {
        status = hala_em_buffer_append(
            buffer,
            buffer_size,
            &used,
            "%s%s",
            i == 0 ? "" : ",",
            packet->hardware_lanes[i].lane_id);
        if (status != HALA_OK) {
            return status;
        }
    }

    status = hala_em_buffer_append(
        buffer,
        buffer_size,
        &used,
        "\nexternal_bridges=");
    if (status != HALA_OK) {
        return status;
    }
    for (i = 0; i < packet->external_bridge_count; i++) {
        status = hala_em_buffer_append(
            buffer,
            buffer_size,
            &used,
            "%s%s:%s",
            i == 0 ? "" : ",",
            packet->external_bridges[i].bridge_id,
            packet->external_bridges[i].upstream);
        if (status != HALA_OK) {
            return status;
        }
    }

    status = hala_em_buffer_append(buffer, buffer_size, &used, "\nrelationships=");
    if (status != HALA_OK) {
        return status;
    }
    for (i = 0; i < packet->relationship_contract_count; i++) {
        status = hala_em_buffer_append(
            buffer,
            buffer_size,
            &used,
            "%s%s:%s",
            i == 0 ? "" : ",",
            packet->relationship_contracts[i].relation_id,
            packet->relationship_contracts[i].counterpart);
        if (status != HALA_OK) {
            return status;
        }
    }

    status = hala_em_buffer_append(buffer, buffer_size, &used, "\npromotion_rules=");
    if (status != HALA_OK) {
        return status;
    }
    for (i = 0; i < packet->promotion_rule_count; i++) {
        status = hala_em_buffer_append(
            buffer,
            buffer_size,
            &used,
            "%s%s:%s->%s",
            i == 0 ? "" : ",",
            packet->promotion_rules[i].rule_id,
            hala_em_stage_name(packet->promotion_rules[i].from_stage),
            hala_em_stage_name(packet->promotion_rules[i].to_stage));
        if (status != HALA_OK) {
            return status;
        }
    }

    status = hala_em_buffer_append(
        buffer,
        buffer_size,
        &used,
        "\nfoundation_readiness_target=%s\nfoundation_promotion_ready=%d\nblocking_items=%s\nbridge_name=%s\nbridge_scope=%s\nbridge_replacement_plan=%s\nbridge_exit_condition=%s\n",
        hala_em_stage_name(packet->readiness->promotion_target),
        packet->readiness->promotion_ready,
        blocking_items,
        packet->external_bridge_plan->bridge_name,
        packet->external_bridge_plan->scope,
        packet->external_bridge_plan->replacement_plan,
        packet->external_bridge_plan->exit_condition);
    if (status != HALA_OK) {
        return status;
    }
    return HALA_OK;
}

hala_status_t hala_em_foundation_packet_parse(
    const char* buffer,
    hala_em_foundation_packet_summary_t* summary)
{
    const char* line;
    uint32_t required_flags = 0u;
    const uint32_t required_mask =
        HALA_EM_FOUNDATION_PACKET_HAS_PACKET_ID |
        HALA_EM_FOUNDATION_PACKET_HAS_STAGE |
        HALA_EM_FOUNDATION_PACKET_HAS_VERSION_TAG |
        HALA_EM_FOUNDATION_PACKET_HAS_PUBLIC_CAPABILITIES |
        HALA_EM_FOUNDATION_PACKET_HAS_INTERNAL_VALIDATION |
        HALA_EM_FOUNDATION_PACKET_HAS_FORMAL_OBJECTS |
        HALA_EM_FOUNDATION_PACKET_HAS_WORKFLOWS |
        HALA_EM_FOUNDATION_PACKET_HAS_ACCEPTANCE_GATES |
        HALA_EM_FOUNDATION_PACKET_HAS_RUNTIME_ALIGNMENT |
        HALA_EM_FOUNDATION_PACKET_HAS_REFERENCE_PROFILES |
        HALA_EM_FOUNDATION_PACKET_HAS_DOCUMENTATION_ASSETS |
        HALA_EM_FOUNDATION_PACKET_HAS_DIAGNOSTIC_TAGS |
        HALA_EM_FOUNDATION_PACKET_HAS_RECLAIM_POINTS |
        HALA_EM_FOUNDATION_PACKET_HAS_OBJECT_SEMANTICS |
        HALA_EM_FOUNDATION_PACKET_HAS_ASSET_PACKS |
        HALA_EM_FOUNDATION_PACKET_HAS_STAGE_DELIVERABLES |
        HALA_EM_FOUNDATION_PACKET_HAS_TEMPLATES |
        HALA_EM_FOUNDATION_PACKET_HAS_ACCEPTANCE_CASES |
        HALA_EM_FOUNDATION_PACKET_HAS_INTEGRATION_ROUTES |
        HALA_EM_FOUNDATION_PACKET_HAS_HARDWARE_LANES |
        HALA_EM_FOUNDATION_PACKET_HAS_EXTERNAL_BRIDGES |
        HALA_EM_FOUNDATION_PACKET_HAS_RELATIONSHIPS |
        HALA_EM_FOUNDATION_PACKET_HAS_PROMOTION_RULES |
        HALA_EM_FOUNDATION_PACKET_HAS_READINESS_TARGET |
        HALA_EM_FOUNDATION_PACKET_HAS_PROMOTION_READY |
        HALA_EM_FOUNDATION_PACKET_HAS_BLOCKING_ITEMS |
        HALA_EM_FOUNDATION_PACKET_HAS_BRIDGE_NAME |
        HALA_EM_FOUNDATION_PACKET_HAS_BRIDGE_SCOPE |
        HALA_EM_FOUNDATION_PACKET_HAS_BRIDGE_REPLACEMENT_PLAN |
        HALA_EM_FOUNDATION_PACKET_HAS_BRIDGE_EXIT_CONDITION;
    hala_status_t status;

    if (!hala_em_text_present(buffer) || !summary) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "foundation packet summary buffer is invalid");
    }
    memset(summary, 0, sizeof(*summary));

    line = buffer;
    while (*line != '\0') {
        const char* line_end = strchr(line, '\n');
        size_t line_len = line_end ? (size_t)(line_end - line) : strlen(line);

        if (line_len > 0) {
            status = hala_em_foundation_packet_summary_apply_line(
                summary,
                &required_flags,
                line,
                line_len);
            if (status != HALA_OK) {
                memset(summary, 0, sizeof(*summary));
                return status;
            }
        }
        if (!line_end) {
            break;
        }
        line = line_end + 1;
    }

    if (required_flags != required_mask) {
        memset(summary, 0, sizeof(*summary));
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "foundation packet is missing required frozen summary fields");
    }

    status = hala_em_foundation_packet_summary_validate(summary);
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
    }
    return status;
}

hala_status_t hala_em_foundation_packet_read(hala_em_foundation_packet_summary_t* summary)
{
    char buffer[HALA_EM_MANIFEST_CAP];
    hala_status_t status;

    if (!summary) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "foundation packet summary is invalid");
    }
    status = hala_em_foundation_packet_format(buffer, sizeof(buffer));
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
        return status;
    }
    status = hala_em_foundation_packet_parse(buffer, summary);
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
    }
    return status;
}

static const hala_em_promotion_rule_t* hala_em_find_promotion_rule_transition_in_packet(
    const hala_em_foundation_packet_t* packet,
    hala_em_stage_t from_stage,
    hala_em_stage_t to_stage)
{
    int32_t i;

    if (!packet) {
        return NULL;
    }
    for (i = 0; i < packet->promotion_rule_count; i++) {
        const hala_em_promotion_rule_t* rule = &packet->promotion_rules[i];

        if (rule->from_stage == from_stage && rule->to_stage == to_stage) {
            return rule;
        }
    }
    return NULL;
}

static hala_status_t hala_em_foundation_readiness_summary_apply_line(
    hala_em_foundation_readiness_summary_t* summary,
    uint64_t* required_flags,
    const char* line,
    size_t line_len)
{
    char value[HALA_EM_REPORT_CAP];
    hala_status_t status;

    if (!summary || !required_flags || !line) {
        return HALA_ERR_INVALID_ARG;
    }

    if (hala_em_manifest_line_has_key_value(line, line_len, "readiness_id")) {
        status = hala_em_manifest_line_copy_value(
            line, line_len, "readiness_id", 0, summary->readiness_id, sizeof(summary->readiness_id));
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_READINESS_ID;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "packet_id")) {
        status = hala_em_manifest_line_copy_value(
            line, line_len, "packet_id", 0, summary->packet_id, sizeof(summary->packet_id));
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_PACKET_ID;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "current_stage")) {
        status = hala_em_manifest_line_copy_value(
            line, line_len, "current_stage", 0, value, sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (!hala_em_stage_from_name(value, &summary->current_stage)) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "foundation readiness current_stage is invalid");
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_CURRENT_STAGE;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "promotion_target")) {
        status = hala_em_manifest_line_copy_value(
            line, line_len, "promotion_target", 0, value, sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (!hala_em_stage_from_name(value, &summary->promotion_target)) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "foundation readiness promotion_target is invalid");
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_PROMOTION_TARGET;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "promotion_rule")) {
        status = hala_em_manifest_line_copy_value(
            line, line_len, "promotion_rule", 0, summary->promotion_rule, sizeof(summary->promotion_rule));
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_PROMOTION_RULE;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "public_capability_coverage_ratio")) {
        status = hala_em_manifest_line_copy_double(
            line, line_len, "public_capability_coverage_ratio", &summary->public_capability_coverage_ratio);
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_PUBLIC_CAPABILITY_COVERAGE_RATIO;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "formal_object_coverage_ratio")) {
        status = hala_em_manifest_line_copy_double(
            line, line_len, "formal_object_coverage_ratio", &summary->formal_object_coverage_ratio);
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_FORMAL_OBJECT_COVERAGE_RATIO;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workflow_coverage_ratio")) {
        status = hala_em_manifest_line_copy_double(
            line, line_len, "workflow_coverage_ratio", &summary->workflow_coverage_ratio);
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_WORKFLOW_COVERAGE_RATIO;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "deliverable_coverage_ratio")) {
        status = hala_em_manifest_line_copy_double(
            line, line_len, "deliverable_coverage_ratio", &summary->deliverable_coverage_ratio);
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_DELIVERABLE_COVERAGE_RATIO;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "reclaim_coverage_ratio")) {
        status = hala_em_manifest_line_copy_double(
            line, line_len, "reclaim_coverage_ratio", &summary->reclaim_coverage_ratio);
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_RECLAIM_COVERAGE_RATIO;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_case_coverage_ratio")) {
        status = hala_em_manifest_line_copy_double(
            line, line_len, "acceptance_case_coverage_ratio", &summary->acceptance_case_coverage_ratio);
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_ACCEPTANCE_CASE_COVERAGE_RATIO;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "integration_route_coverage_ratio")) {
        status = hala_em_manifest_line_copy_double(
            line, line_len, "integration_route_coverage_ratio", &summary->integration_route_coverage_ratio);
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_INTEGRATION_ROUTE_COVERAGE_RATIO;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "bridge_exit_plan_coverage_ratio")) {
        status = hala_em_manifest_line_copy_double(
            line, line_len, "bridge_exit_plan_coverage_ratio", &summary->bridge_exit_plan_coverage_ratio);
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_BRIDGE_EXIT_PLAN_COVERAGE_RATIO;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "max_relative_linf_error")) {
        status = hala_em_manifest_line_copy_double(
            line, line_len, "max_relative_linf_error", &summary->max_relative_linf_error);
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_MAX_RELATIVE_LINF_ERROR;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "min_performance_ratio")) {
        status = hala_em_manifest_line_copy_double(
            line, line_len, "min_performance_ratio", &summary->min_performance_ratio);
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_MIN_PERFORMANCE_RATIO;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "gate_public_capability_coverage")) {
        status = hala_em_manifest_line_copy_int32(
            line, line_len, "gate_public_capability_coverage", &summary->gate_public_capability_coverage);
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_GATE_PUBLIC_CAPABILITY_COVERAGE;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "gate_formal_object_coverage")) {
        status = hala_em_manifest_line_copy_int32(
            line, line_len, "gate_formal_object_coverage", &summary->gate_formal_object_coverage);
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_GATE_FORMAL_OBJECT_COVERAGE;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "gate_workflow_coverage")) {
        status = hala_em_manifest_line_copy_int32(
            line, line_len, "gate_workflow_coverage", &summary->gate_workflow_coverage);
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_GATE_WORKFLOW_COVERAGE;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "gate_deliverable_coverage")) {
        status = hala_em_manifest_line_copy_int32(
            line, line_len, "gate_deliverable_coverage", &summary->gate_deliverable_coverage);
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_GATE_DELIVERABLE_COVERAGE;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "gate_reclaim_coverage")) {
        status = hala_em_manifest_line_copy_int32(
            line, line_len, "gate_reclaim_coverage", &summary->gate_reclaim_coverage);
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_GATE_RECLAIM_COVERAGE;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "gate_acceptance_case_coverage")) {
        status = hala_em_manifest_line_copy_int32(
            line, line_len, "gate_acceptance_case_coverage", &summary->gate_acceptance_case_coverage);
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_GATE_ACCEPTANCE_CASE_COVERAGE;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "gate_integration_route_coverage")) {
        status = hala_em_manifest_line_copy_int32(
            line, line_len, "gate_integration_route_coverage", &summary->gate_integration_route_coverage);
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_GATE_INTEGRATION_ROUTE_COVERAGE;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "gate_bridge_exit_plan_coverage")) {
        status = hala_em_manifest_line_copy_int32(
            line, line_len, "gate_bridge_exit_plan_coverage", &summary->gate_bridge_exit_plan_coverage);
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_GATE_BRIDGE_EXIT_PLAN_COVERAGE;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "promotion_ready")) {
        status = hala_em_manifest_line_copy_int32(
            line, line_len, "promotion_ready", &summary->promotion_ready);
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_PROMOTION_READY;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "blocking_items")) {
        status = hala_em_manifest_line_copy_value(
            line, line_len, "blocking_items", 0, summary->blocking_items, sizeof(summary->blocking_items));
        if (status != HALA_OK) {
            return status;
        }
        summary->blocking_item_count = hala_em_count_list_entries(summary->blocking_items);
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_BLOCKING_ITEMS;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "bridge_name")) {
        status = hala_em_manifest_line_copy_value(
            line, line_len, "bridge_name", 0, summary->bridge_name, sizeof(summary->bridge_name));
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_BRIDGE_NAME;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "bridge_scope")) {
        status = hala_em_manifest_line_copy_value(
            line, line_len, "bridge_scope", 0, summary->bridge_scope, sizeof(summary->bridge_scope));
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_BRIDGE_SCOPE;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "bridge_replacement_plan")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "bridge_replacement_plan",
            0,
            summary->bridge_replacement_plan,
            sizeof(summary->bridge_replacement_plan));
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_BRIDGE_REPLACEMENT_PLAN;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "bridge_exit_condition")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "bridge_exit_condition",
            0,
            summary->bridge_exit_condition,
            sizeof(summary->bridge_exit_condition));
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_BRIDGE_EXIT_CONDITION;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "promotion_note")) {
        status = hala_em_manifest_line_copy_value(
            line, line_len, "promotion_note", 0, summary->promotion_note, sizeof(summary->promotion_note));
        if (status != HALA_OK) {
            return status;
        }
        *required_flags |= HALA_EM_FOUNDATION_READINESS_HAS_PROMOTION_NOTE;
        return HALA_OK;
    }
    return HALA_OK;
}

static hala_status_t hala_em_foundation_readiness_summary_validate(
    const hala_em_foundation_readiness_summary_t* summary)
{
    const hala_em_foundation_packet_t* packet = hala_em_foundation_packet();
    const hala_em_foundation_readiness_t* readiness;
    const hala_em_promotion_rule_t* rule;
    char expected[HALA_EM_REPORT_CAP];

    if (!summary) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "foundation readiness summary is invalid");
    }
    if (!packet || !packet->readiness || !packet->external_bridge_plan) {
        return hala_em_fail(
            HALA_EM_STATUS_INVALID_OBJECT,
            "foundation readiness packet is unavailable");
    }

    readiness = packet->readiness;
    rule = hala_em_find_promotion_rule_transition_in_packet(
        packet,
        readiness->current_stage,
        readiness->promotion_target);
    if (!rule) {
        return hala_em_fail(
            HALA_EM_STATUS_INVALID_OBJECT,
            "foundation readiness promotion rule is unavailable");
    }

    if (strcmp(summary->readiness_id, "em.foundation_readiness") != 0 ||
        strcmp(summary->packet_id, packet->packet_id) != 0 ||
        summary->current_stage != readiness->current_stage ||
        summary->promotion_target != readiness->promotion_target ||
        strcmp(summary->promotion_rule, rule->rule_id) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "foundation readiness identity fields drifted");
    }

    if (!hala_em_is_finite(summary->public_capability_coverage_ratio) ||
        fabs(summary->public_capability_coverage_ratio -
             readiness->public_capability_coverage_ratio) > 1.0e-12 ||
        !hala_em_is_finite(summary->formal_object_coverage_ratio) ||
        fabs(summary->formal_object_coverage_ratio -
             readiness->formal_object_coverage_ratio) > 1.0e-12 ||
        !hala_em_is_finite(summary->workflow_coverage_ratio) ||
        fabs(summary->workflow_coverage_ratio -
             readiness->workflow_coverage_ratio) > 1.0e-12 ||
        !hala_em_is_finite(summary->deliverable_coverage_ratio) ||
        fabs(summary->deliverable_coverage_ratio -
             readiness->deliverable_coverage_ratio) > 1.0e-12 ||
        !hala_em_is_finite(summary->reclaim_coverage_ratio) ||
        fabs(summary->reclaim_coverage_ratio -
             readiness->reclaim_coverage_ratio) > 1.0e-12 ||
        !hala_em_is_finite(summary->acceptance_case_coverage_ratio) ||
        fabs(summary->acceptance_case_coverage_ratio -
             readiness->acceptance_case_coverage_ratio) > 1.0e-12 ||
        !hala_em_is_finite(summary->integration_route_coverage_ratio) ||
        fabs(summary->integration_route_coverage_ratio -
             readiness->integration_route_coverage_ratio) > 1.0e-12 ||
        !hala_em_is_finite(summary->bridge_exit_plan_coverage_ratio) ||
        fabs(summary->bridge_exit_plan_coverage_ratio -
             readiness->bridge_exit_plan_coverage_ratio) > 1.0e-12 ||
        !hala_em_is_finite(summary->max_relative_linf_error) ||
        fabs(summary->max_relative_linf_error -
             readiness->max_relative_linf_error) > 1.0e-18 ||
        !hala_em_is_finite(summary->min_performance_ratio) ||
        fabs(summary->min_performance_ratio -
             readiness->min_performance_ratio) > 1.0e-12) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "foundation readiness metrics drifted");
    }

    if (!hala_em_binary_flag_valid(summary->gate_public_capability_coverage) ||
        !hala_em_binary_flag_valid(summary->gate_formal_object_coverage) ||
        !hala_em_binary_flag_valid(summary->gate_workflow_coverage) ||
        !hala_em_binary_flag_valid(summary->gate_deliverable_coverage) ||
        !hala_em_binary_flag_valid(summary->gate_reclaim_coverage) ||
        !hala_em_binary_flag_valid(summary->gate_acceptance_case_coverage) ||
        !hala_em_binary_flag_valid(summary->gate_integration_route_coverage) ||
        !hala_em_binary_flag_valid(summary->gate_bridge_exit_plan_coverage) ||
        !hala_em_binary_flag_valid(summary->promotion_ready) ||
        summary->gate_public_capability_coverage !=
            readiness->gate_public_capability_coverage ||
        summary->gate_formal_object_coverage != readiness->gate_formal_object_coverage ||
        summary->gate_workflow_coverage != readiness->gate_workflow_coverage ||
        summary->gate_deliverable_coverage != readiness->gate_deliverable_coverage ||
        summary->gate_reclaim_coverage != readiness->gate_reclaim_coverage ||
        summary->gate_acceptance_case_coverage != readiness->gate_acceptance_case_coverage ||
        summary->gate_integration_route_coverage !=
            readiness->gate_integration_route_coverage ||
        summary->gate_bridge_exit_plan_coverage !=
            readiness->gate_bridge_exit_plan_coverage ||
        summary->promotion_ready != readiness->promotion_ready) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "foundation readiness gate flags drifted");
    }

    hala_em_describe_string_list(
        readiness->blocking_items,
        readiness->blocking_item_count,
        expected,
        sizeof(expected));
    if (strcmp(summary->blocking_items, expected) != 0 ||
        summary->blocking_item_count != readiness->blocking_item_count) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "foundation readiness blocking items drifted");
    }

    if (strcmp(summary->bridge_name, packet->external_bridge_plan->bridge_name) != 0 ||
        strcmp(summary->bridge_scope, packet->external_bridge_plan->scope) != 0 ||
        strcmp(summary->bridge_replacement_plan,
               packet->external_bridge_plan->replacement_plan) != 0 ||
        strcmp(summary->bridge_exit_condition,
               packet->external_bridge_plan->exit_condition) != 0 ||
        strcmp(summary->promotion_note, rule->note) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "foundation readiness bridge metadata drifted");
    }

    return HALA_OK;
}

static const char* hala_em_capability_commitment_lane(
    const hala_em_capability_descriptor_t* desc)
{
    if (!desc) {
        return "unknown";
    }
    return desc->capability_state == HALA_EM_CAPABILITY_INTERNAL_ONLY
        ? "internal_validation"
        : "public_commitment";
}

static uint32_t hala_em_capability_bit_for_id(const char* capability_id)
{
    int32_t i;

    if (!hala_em_text_present(capability_id)) {
        return 0u;
    }
    for (i = 0; i < HALA_EM_COUNT_OF(hala_em_capability_flags); i++) {
        if (strcmp(hala_em_capability_flags[i].name, capability_id) == 0) {
            return hala_em_capability_flags[i].bit;
        }
    }
    return 0u;
}

static const hala_em_promotion_rule_t* hala_em_promotion_rule_for_capability(
    const hala_em_foundation_packet_t* packet,
    const char* capability_id)
{
    int32_t i;
    int32_t j;

    if (!packet || !hala_em_text_present(capability_id)) {
        return NULL;
    }
    for (i = 0; i < packet->promotion_rule_count; i++) {
        const hala_em_promotion_rule_t* rule = &packet->promotion_rules[i];

        for (j = 0; j < rule->promoted_capability_count; j++) {
            if (rule->promoted_capabilities[j] &&
                strcmp(rule->promoted_capabilities[j], capability_id) == 0) {
                return rule;
            }
        }
    }
    return NULL;
}

static hala_status_t hala_em_capability_freeze_matrix_summary_apply_line(
    hala_em_capability_freeze_matrix_summary_t* summary,
    uint32_t* required_flags,
    uint32_t entry_required_flags[HALA_EM_CAPABILITY_FREEZE_MATRIX_CAP],
    const char* line,
    size_t line_len)
{
    char key[64];
    char value[HALA_EM_NAME_CAP];
    int32_t i;
    int32_t number;
    char tail;
    hala_status_t status;

    if (!summary || !required_flags || !entry_required_flags || !line) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "matrix_id")) {
        *required_flags |= HALA_EM_CAPABILITY_MATRIX_HAS_MATRIX_ID;
        return hala_em_manifest_line_copy_value(
            line, line_len, "matrix_id", 0, summary->matrix_id, sizeof(summary->matrix_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "packet_id")) {
        *required_flags |= HALA_EM_CAPABILITY_MATRIX_HAS_PACKET_ID;
        return hala_em_manifest_line_copy_value(
            line, line_len, "packet_id", 0, summary->packet_id, sizeof(summary->packet_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "stage")) {
        *required_flags |= HALA_EM_CAPABILITY_MATRIX_HAS_STAGE;
        status = hala_em_manifest_line_copy_value(
            line, line_len, "stage", 0, value, sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (!hala_em_stage_from_name(value, &summary->stage)) {
            return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                                "capability freeze matrix stage is invalid");
        }
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "capability_count")) {
        *required_flags |= HALA_EM_CAPABILITY_MATRIX_HAS_CAPABILITY_COUNT;
        status = hala_em_manifest_line_copy_value(
            line, line_len, "capability_count", 0, value, sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (sscanf(value, "%d%c", &number, &tail) != 1 || number < 0 ||
            number > HALA_EM_CAPABILITY_FREEZE_MATRIX_CAP) {
            return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                                "capability freeze matrix capability_count is invalid");
        }
        summary->capability_count = number;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "public_commitment_count")) {
        *required_flags |= HALA_EM_CAPABILITY_MATRIX_HAS_PUBLIC_COMMITMENT_COUNT;
        status = hala_em_manifest_line_copy_value(
            line, line_len, "public_commitment_count", 0, value, sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (sscanf(value, "%d%c", &number, &tail) != 1 || number < 0) {
            return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                                "capability freeze matrix public_commitment_count is invalid");
        }
        summary->public_commitment_count = number;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "internal_validation_count")) {
        *required_flags |= HALA_EM_CAPABILITY_MATRIX_HAS_INTERNAL_VALIDATION_COUNT;
        status = hala_em_manifest_line_copy_value(
            line, line_len, "internal_validation_count", 0, value, sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (sscanf(value, "%d%c", &number, &tail) != 1 || number < 0) {
            return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                                "capability freeze matrix internal_validation_count is invalid");
        }
        summary->internal_validation_count = number;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "public_commitments")) {
        *required_flags |= HALA_EM_CAPABILITY_MATRIX_HAS_PUBLIC_COMMITMENTS;
        return hala_em_manifest_line_copy_value(
            line, line_len, "public_commitments", 0,
            summary->public_commitments, sizeof(summary->public_commitments));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "internal_validations")) {
        *required_flags |= HALA_EM_CAPABILITY_MATRIX_HAS_INTERNAL_VALIDATIONS;
        return hala_em_manifest_line_copy_value(
            line, line_len, "internal_validations", 0,
            summary->internal_validations, sizeof(summary->internal_validations));
    }

    for (i = 0; i < HALA_EM_CAPABILITY_FREEZE_MATRIX_CAP; i++) {
        hala_em_capability_freeze_matrix_entry_summary_t* entry =
            &summary->capabilities[i];

        (void)snprintf(key, sizeof(key), "capability[%d].capability_id", i);
        if (hala_em_manifest_line_has_key_value(line, line_len, key)) {
            entry_required_flags[i] |= HALA_EM_CAPABILITY_MATRIX_ENTRY_HAS_CAPABILITY_ID;
            return hala_em_manifest_line_copy_value(
                line, line_len, key, 0, entry->capability_id, sizeof(entry->capability_id));
        }
        (void)snprintf(key, sizeof(key), "capability[%d].capability_state", i);
        if (hala_em_manifest_line_has_key_value(line, line_len, key)) {
            entry_required_flags[i] |= HALA_EM_CAPABILITY_MATRIX_ENTRY_HAS_CAPABILITY_STATE;
            status = hala_em_manifest_line_copy_value(line, line_len, key, 0, value, sizeof(value));
            if (status != HALA_OK) {
                return status;
            }
            if (!hala_em_capability_state_from_name(value, &entry->capability_state)) {
                return hala_em_fail(
                    HALA_EM_STATUS_PACKAGE_FAIL,
                    "capability freeze matrix capability[%d] state is invalid",
                    i);
            }
            return HALA_OK;
        }
        (void)snprintf(key, sizeof(key), "capability[%d].promotion_stage", i);
        if (hala_em_manifest_line_has_key_value(line, line_len, key)) {
            entry_required_flags[i] |= HALA_EM_CAPABILITY_MATRIX_ENTRY_HAS_PROMOTION_STAGE;
            status = hala_em_manifest_line_copy_value(line, line_len, key, 0, value, sizeof(value));
            if (status != HALA_OK) {
                return status;
            }
            if (!hala_em_stage_from_name(value, &entry->promotion_stage)) {
                return hala_em_fail(
                    HALA_EM_STATUS_PACKAGE_FAIL,
                    "capability freeze matrix capability[%d] promotion_stage is invalid",
                    i);
            }
            return HALA_OK;
        }
        (void)snprintf(key, sizeof(key), "capability[%d].promotion_rule", i);
        if (hala_em_manifest_line_has_key_value(line, line_len, key)) {
            entry_required_flags[i] |= HALA_EM_CAPABILITY_MATRIX_ENTRY_HAS_PROMOTION_RULE;
            return hala_em_manifest_line_copy_value(
                line, line_len, key, 0, entry->promotion_rule, sizeof(entry->promotion_rule));
        }
        (void)snprintf(key, sizeof(key), "capability[%d].workflow_mask", i);
        if (hala_em_manifest_line_has_key_value(line, line_len, key)) {
            entry_required_flags[i] |= HALA_EM_CAPABILITY_MATRIX_ENTRY_HAS_WORKFLOW_MASK;
            return hala_em_manifest_line_copy_hex_u32(
                line, line_len, key, &entry->workflow_mask);
        }
        (void)snprintf(key, sizeof(key), "capability[%d].workflow_names", i);
        if (hala_em_manifest_line_has_key_value(line, line_len, key)) {
            entry_required_flags[i] |= HALA_EM_CAPABILITY_MATRIX_ENTRY_HAS_WORKFLOW_NAMES;
            return hala_em_manifest_line_copy_value(
                line, line_len, key, 0, entry->workflow_names, sizeof(entry->workflow_names));
        }
        (void)snprintf(key, sizeof(key), "capability[%d].commitment_lane", i);
        if (hala_em_manifest_line_has_key_value(line, line_len, key)) {
            entry_required_flags[i] |= HALA_EM_CAPABILITY_MATRIX_ENTRY_HAS_COMMITMENT_LANE;
            return hala_em_manifest_line_copy_value(
                line, line_len, key, 0, entry->commitment_lane, sizeof(entry->commitment_lane));
        }
    }
    return HALA_OK;
}

static hala_status_t hala_em_capability_freeze_matrix_summary_validate(
    const hala_em_capability_freeze_matrix_summary_t* summary,
    uint32_t required_flags,
    const uint32_t entry_required_flags[HALA_EM_CAPABILITY_FREEZE_MATRIX_CAP])
{
    static const struct {
        uint32_t bit;
        const char* field_name;
    } required_descs[] = {
        { HALA_EM_CAPABILITY_MATRIX_HAS_MATRIX_ID, "matrix_id" },
        { HALA_EM_CAPABILITY_MATRIX_HAS_PACKET_ID, "packet_id" },
        { HALA_EM_CAPABILITY_MATRIX_HAS_STAGE, "stage" },
        { HALA_EM_CAPABILITY_MATRIX_HAS_CAPABILITY_COUNT, "capability_count" },
        { HALA_EM_CAPABILITY_MATRIX_HAS_PUBLIC_COMMITMENT_COUNT, "public_commitment_count" },
        { HALA_EM_CAPABILITY_MATRIX_HAS_INTERNAL_VALIDATION_COUNT, "internal_validation_count" },
        { HALA_EM_CAPABILITY_MATRIX_HAS_PUBLIC_COMMITMENTS, "public_commitments" },
        { HALA_EM_CAPABILITY_MATRIX_HAS_INTERNAL_VALIDATIONS, "internal_validations" }
    };
    static const struct {
        uint32_t bit;
        const char* field_name;
    } entry_required_descs[] = {
        { HALA_EM_CAPABILITY_MATRIX_ENTRY_HAS_CAPABILITY_ID, "capability_id" },
        { HALA_EM_CAPABILITY_MATRIX_ENTRY_HAS_CAPABILITY_STATE, "capability_state" },
        { HALA_EM_CAPABILITY_MATRIX_ENTRY_HAS_PROMOTION_STAGE, "promotion_stage" },
        { HALA_EM_CAPABILITY_MATRIX_ENTRY_HAS_PROMOTION_RULE, "promotion_rule" },
        { HALA_EM_CAPABILITY_MATRIX_ENTRY_HAS_WORKFLOW_MASK, "workflow_mask" },
        { HALA_EM_CAPABILITY_MATRIX_ENTRY_HAS_WORKFLOW_NAMES, "workflow_names" },
        { HALA_EM_CAPABILITY_MATRIX_ENTRY_HAS_COMMITMENT_LANE, "commitment_lane" }
    };
    const hala_em_foundation_packet_t* packet = hala_em_foundation_packet();
    char public_commitments[HALA_EM_REPORT_CAP];
    char internal_validations[HALA_EM_REPORT_CAP];
    int32_t i;

    if (!summary || !entry_required_flags) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "capability freeze matrix summary is invalid");
    }
    if (!packet) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT,
                            "capability freeze matrix packet is unavailable");
    }
    for (i = 0; i < HALA_EM_COUNT_OF(required_descs); i++) {
        if ((required_flags & required_descs[i].bit) == 0u) {
            return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                                "capability freeze matrix is missing %s",
                                required_descs[i].field_name);
        }
    }

    hala_em_describe_string_list(
        packet->public_capabilities,
        packet->public_capability_count,
        public_commitments,
        sizeof(public_commitments));
    hala_em_describe_string_list(
        packet->internal_validation_capabilities,
        packet->internal_validation_capability_count,
        internal_validations,
        sizeof(internal_validations));
    if (strcmp(summary->matrix_id, "em.capability_freeze_matrix") != 0 ||
        strcmp(summary->packet_id, packet->packet_id) != 0 ||
        summary->stage != packet->stage ||
        summary->capability_count != packet->capability_descriptor_count ||
        summary->public_commitment_count != packet->public_capability_count ||
        summary->internal_validation_count != packet->internal_validation_capability_count ||
        strcmp(summary->public_commitments, public_commitments) != 0 ||
        strcmp(summary->internal_validations, internal_validations) != 0) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL,
                            "capability freeze matrix header drifted");
    }

    for (i = 0; i < summary->capability_count; i++) {
        const hala_em_capability_descriptor_t* desc =
            &packet->capability_descriptors[i];
        const hala_em_capability_freeze_matrix_entry_summary_t* entry =
            &summary->capabilities[i];
        char workflow_names[HALA_EM_NOTE_CAP];
        int32_t j;

        for (j = 0; j < HALA_EM_COUNT_OF(entry_required_descs); j++) {
            if ((entry_required_flags[i] & entry_required_descs[j].bit) == 0u) {
                return hala_em_fail(
                    HALA_EM_STATUS_PACKAGE_FAIL,
                    "capability freeze matrix capability[%d] is missing %s",
                    i,
                    entry_required_descs[j].field_name);
            }
        }
        workflow_names[0] = '\0';
        if (hala_em_workflow_mask_describe(
                desc->workflow_mask,
                workflow_names,
                sizeof(workflow_names)) != HALA_OK) {
            return HALA_EM_STATUS_WORKFLOW_GAP;
        }
        if (strcmp(entry->capability_id, desc->capability_id) != 0 ||
            entry->capability_state != desc->capability_state ||
            entry->promotion_stage != desc->promotion_stage ||
            strcmp(entry->promotion_rule, desc->promotion_rule) != 0 ||
            entry->workflow_mask != desc->workflow_mask ||
            strcmp(entry->workflow_names, workflow_names) != 0 ||
            strcmp(entry->commitment_lane,
                   hala_em_capability_commitment_lane(desc)) != 0) {
            return hala_em_fail(
                HALA_EM_STATUS_WORKFLOW_GAP,
                "capability freeze matrix capability[%d] does not match the frozen descriptor",
                i);
        }
    }
    for (; i < HALA_EM_CAPABILITY_FREEZE_MATRIX_CAP; i++) {
        if (entry_required_flags[i] != 0u) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "capability freeze matrix includes an out-of-range capability[%d]",
                i);
        }
    }

    return HALA_OK;
}

hala_status_t hala_em_foundation_readiness_format(char* buffer, size_t buffer_size)
{
    const hala_em_foundation_packet_t* packet = hala_em_foundation_packet();
    const hala_em_foundation_readiness_t* readiness;
    const hala_em_promotion_rule_t* rule;
    char blocking_items[HALA_EM_REPORT_CAP];
    size_t used = 0;

    if (!buffer || buffer_size == 0u) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "foundation readiness buffer is invalid");
    }
    if (!packet || !packet->readiness || !packet->external_bridge_plan) {
        return hala_em_fail(
            HALA_EM_STATUS_INVALID_OBJECT,
            "foundation readiness packet is unavailable");
    }

    readiness = packet->readiness;
    rule = hala_em_find_promotion_rule_transition_in_packet(
        packet,
        readiness->current_stage,
        readiness->promotion_target);
    if (!rule) {
        return hala_em_fail(
            HALA_EM_STATUS_INVALID_OBJECT,
            "foundation readiness promotion rule is unavailable");
    }

    hala_em_describe_string_list(
        readiness->blocking_items,
        readiness->blocking_item_count,
        blocking_items,
        sizeof(blocking_items));
    buffer[0] = '\0';
    return hala_em_buffer_append(
        buffer,
        buffer_size,
        &used,
        "readiness_id=em.foundation_readiness\n"
        "packet_id=%s\n"
        "current_stage=%s\n"
        "promotion_target=%s\n"
        "promotion_rule=%s\n"
        "public_capability_coverage_ratio=%.6f\n"
        "formal_object_coverage_ratio=%.6f\n"
        "workflow_coverage_ratio=%.6f\n"
        "deliverable_coverage_ratio=%.6f\n"
        "reclaim_coverage_ratio=%.6f\n"
        "acceptance_case_coverage_ratio=%.6f\n"
        "integration_route_coverage_ratio=%.6f\n"
        "bridge_exit_plan_coverage_ratio=%.6f\n"
        "max_relative_linf_error=%.6e\n"
        "min_performance_ratio=%.6f\n"
        "gate_public_capability_coverage=%d\n"
        "gate_formal_object_coverage=%d\n"
        "gate_workflow_coverage=%d\n"
        "gate_deliverable_coverage=%d\n"
        "gate_reclaim_coverage=%d\n"
        "gate_acceptance_case_coverage=%d\n"
        "gate_integration_route_coverage=%d\n"
        "gate_bridge_exit_plan_coverage=%d\n"
        "promotion_ready=%d\n"
        "blocking_items=%s\n"
        "bridge_name=%s\n"
        "bridge_scope=%s\n"
        "bridge_replacement_plan=%s\n"
        "bridge_exit_condition=%s\n"
        "promotion_note=%s\n",
        packet->packet_id,
        hala_em_stage_name(readiness->current_stage),
        hala_em_stage_name(readiness->promotion_target),
        rule->rule_id,
        readiness->public_capability_coverage_ratio,
        readiness->formal_object_coverage_ratio,
        readiness->workflow_coverage_ratio,
        readiness->deliverable_coverage_ratio,
        readiness->reclaim_coverage_ratio,
        readiness->acceptance_case_coverage_ratio,
        readiness->integration_route_coverage_ratio,
        readiness->bridge_exit_plan_coverage_ratio,
        readiness->max_relative_linf_error,
        readiness->min_performance_ratio,
        readiness->gate_public_capability_coverage,
        readiness->gate_formal_object_coverage,
        readiness->gate_workflow_coverage,
        readiness->gate_deliverable_coverage,
        readiness->gate_reclaim_coverage,
        readiness->gate_acceptance_case_coverage,
        readiness->gate_integration_route_coverage,
        readiness->gate_bridge_exit_plan_coverage,
        readiness->promotion_ready,
        blocking_items,
        packet->external_bridge_plan->bridge_name,
        packet->external_bridge_plan->scope,
        packet->external_bridge_plan->replacement_plan,
        packet->external_bridge_plan->exit_condition,
        rule->note);
}

hala_status_t hala_em_foundation_readiness_parse(
    const char* buffer,
    hala_em_foundation_readiness_summary_t* summary)
{
    const char* line;
    uint64_t required_flags = 0u;
    const uint64_t required_mask =
        HALA_EM_FOUNDATION_READINESS_HAS_READINESS_ID |
        HALA_EM_FOUNDATION_READINESS_HAS_PACKET_ID |
        HALA_EM_FOUNDATION_READINESS_HAS_CURRENT_STAGE |
        HALA_EM_FOUNDATION_READINESS_HAS_PROMOTION_TARGET |
        HALA_EM_FOUNDATION_READINESS_HAS_PROMOTION_RULE |
        HALA_EM_FOUNDATION_READINESS_HAS_PUBLIC_CAPABILITY_COVERAGE_RATIO |
        HALA_EM_FOUNDATION_READINESS_HAS_FORMAL_OBJECT_COVERAGE_RATIO |
        HALA_EM_FOUNDATION_READINESS_HAS_WORKFLOW_COVERAGE_RATIO |
        HALA_EM_FOUNDATION_READINESS_HAS_DELIVERABLE_COVERAGE_RATIO |
        HALA_EM_FOUNDATION_READINESS_HAS_RECLAIM_COVERAGE_RATIO |
        HALA_EM_FOUNDATION_READINESS_HAS_ACCEPTANCE_CASE_COVERAGE_RATIO |
        HALA_EM_FOUNDATION_READINESS_HAS_INTEGRATION_ROUTE_COVERAGE_RATIO |
        HALA_EM_FOUNDATION_READINESS_HAS_BRIDGE_EXIT_PLAN_COVERAGE_RATIO |
        HALA_EM_FOUNDATION_READINESS_HAS_MAX_RELATIVE_LINF_ERROR |
        HALA_EM_FOUNDATION_READINESS_HAS_MIN_PERFORMANCE_RATIO |
        HALA_EM_FOUNDATION_READINESS_HAS_GATE_PUBLIC_CAPABILITY_COVERAGE |
        HALA_EM_FOUNDATION_READINESS_HAS_GATE_FORMAL_OBJECT_COVERAGE |
        HALA_EM_FOUNDATION_READINESS_HAS_GATE_WORKFLOW_COVERAGE |
        HALA_EM_FOUNDATION_READINESS_HAS_GATE_DELIVERABLE_COVERAGE |
        HALA_EM_FOUNDATION_READINESS_HAS_GATE_RECLAIM_COVERAGE |
        HALA_EM_FOUNDATION_READINESS_HAS_GATE_ACCEPTANCE_CASE_COVERAGE |
        HALA_EM_FOUNDATION_READINESS_HAS_GATE_INTEGRATION_ROUTE_COVERAGE |
        HALA_EM_FOUNDATION_READINESS_HAS_GATE_BRIDGE_EXIT_PLAN_COVERAGE |
        HALA_EM_FOUNDATION_READINESS_HAS_PROMOTION_READY |
        HALA_EM_FOUNDATION_READINESS_HAS_BLOCKING_ITEMS |
        HALA_EM_FOUNDATION_READINESS_HAS_BRIDGE_NAME |
        HALA_EM_FOUNDATION_READINESS_HAS_BRIDGE_SCOPE |
        HALA_EM_FOUNDATION_READINESS_HAS_BRIDGE_REPLACEMENT_PLAN |
        HALA_EM_FOUNDATION_READINESS_HAS_BRIDGE_EXIT_CONDITION |
        HALA_EM_FOUNDATION_READINESS_HAS_PROMOTION_NOTE;
    hala_status_t status;

    if (!hala_em_text_present(buffer) || !summary) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "foundation readiness summary buffer is invalid");
    }
    memset(summary, 0, sizeof(*summary));

    line = buffer;
    while (*line != '\0') {
        const char* line_end = strchr(line, '\n');
        size_t line_len = line_end ? (size_t)(line_end - line) : strlen(line);

        if (line_len > 0) {
            status = hala_em_foundation_readiness_summary_apply_line(
                summary,
                &required_flags,
                line,
                line_len);
            if (status != HALA_OK) {
                memset(summary, 0, sizeof(*summary));
                return status;
            }
        }
        if (!line_end) {
            break;
        }
        line = line_end + 1;
    }

    if (required_flags != required_mask) {
        memset(summary, 0, sizeof(*summary));
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "foundation readiness is missing required frozen summary fields");
    }

    status = hala_em_foundation_readiness_summary_validate(summary);
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
    }
    return status;
}

hala_status_t hala_em_foundation_readiness_read(
    hala_em_foundation_readiness_summary_t* summary)
{
    char buffer[HALA_EM_MANIFEST_CAP];
    hala_status_t status;

    if (!summary) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "foundation readiness summary is invalid");
    }
    status = hala_em_foundation_readiness_format(buffer, sizeof(buffer));
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
        return status;
    }
    status = hala_em_foundation_readiness_parse(buffer, summary);
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
    }
    return status;
}

static hala_status_t hala_em_capability_freeze_matrix_append_entry(
    char* buffer,
    size_t buffer_size,
    size_t* used,
    const hala_em_capability_descriptor_t* desc,
    int32_t index)
{
    char workflow_names[HALA_EM_NOTE_CAP];
    hala_status_t status;

    if (!buffer || !used || !desc || index < 0) {
        return hala_em_fail(HALA_ERR_INVALID_ARG,
                            "capability freeze matrix append inputs are invalid");
    }
    status = hala_em_workflow_mask_describe(
        desc->workflow_mask,
        workflow_names,
        sizeof(workflow_names));
    if (status != HALA_OK) {
        return status;
    }
    return hala_em_buffer_append(
        buffer,
        buffer_size,
        used,
        "capability[%d].capability_id=%s\n"
        "capability[%d].capability_state=%s\n"
        "capability[%d].promotion_stage=%s\n"
        "capability[%d].promotion_rule=%s\n"
        "capability[%d].workflow_mask=0x%08X\n"
        "capability[%d].workflow_names=%s\n"
        "capability[%d].commitment_lane=%s\n",
        index,
        desc->capability_id,
        index,
        hala_em_capability_state_name(desc->capability_state),
        index,
        hala_em_stage_name(desc->promotion_stage),
        index,
        desc->promotion_rule,
        index,
        (unsigned int)desc->workflow_mask,
        index,
        workflow_names,
        index,
        hala_em_capability_commitment_lane(desc));
}

hala_status_t hala_em_capability_freeze_matrix_format(
    char* buffer,
    size_t buffer_size)
{
    const hala_em_foundation_packet_t* packet;
    char public_commitments[HALA_EM_REPORT_CAP];
    char internal_validations[HALA_EM_REPORT_CAP];
    size_t used = 0;
    int32_t i;
    hala_status_t status;

    if (!buffer || buffer_size == 0u) {
        return hala_em_fail(HALA_ERR_INVALID_ARG,
                            "capability freeze matrix buffer is invalid");
    }
    buffer[0] = '\0';
    status = hala_em_foundation_packet_validate();
    if (status != HALA_OK) {
        return status;
    }
    packet = hala_em_foundation_packet();
    if (!packet ||
        packet->capability_descriptor_count > HALA_EM_CAPABILITY_FREEZE_MATRIX_CAP) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT,
                            "capability freeze matrix descriptor count is unsupported");
    }

    hala_em_describe_string_list(
        packet->public_capabilities,
        packet->public_capability_count,
        public_commitments,
        sizeof(public_commitments));
    hala_em_describe_string_list(
        packet->internal_validation_capabilities,
        packet->internal_validation_capability_count,
        internal_validations,
        sizeof(internal_validations));

    status = hala_em_buffer_append(
        buffer,
        buffer_size,
        &used,
        "matrix_id=em.capability_freeze_matrix\n"
        "packet_id=%s\n"
        "stage=%s\n"
        "capability_count=%d\n"
        "public_commitment_count=%d\n"
        "internal_validation_count=%d\n"
        "public_commitments=%s\n"
        "internal_validations=%s\n",
        packet->packet_id,
        hala_em_stage_name(packet->stage),
        packet->capability_descriptor_count,
        packet->public_capability_count,
        packet->internal_validation_capability_count,
        public_commitments,
        internal_validations);
    if (status != HALA_OK) {
        return status;
    }
    for (i = 0; i < packet->capability_descriptor_count; i++) {
        status = hala_em_capability_freeze_matrix_append_entry(
            buffer,
            buffer_size,
            &used,
            &packet->capability_descriptors[i],
            i);
        if (status != HALA_OK) {
            return status;
        }
    }
    return HALA_OK;
}

hala_status_t hala_em_capability_freeze_matrix_parse(
    const char* matrix,
    hala_em_capability_freeze_matrix_summary_t* summary)
{
    const char* line;
    uint32_t required_flags = 0u;
    uint32_t entry_required_flags[HALA_EM_CAPABILITY_FREEZE_MATRIX_CAP];
    hala_status_t status;

    if (!matrix || !summary) {
        return hala_em_fail(HALA_ERR_INVALID_ARG,
                            "capability freeze matrix parse inputs are invalid");
    }
    memset(summary, 0, sizeof(*summary));
    memset(entry_required_flags, 0, sizeof(entry_required_flags));

    line = matrix;
    while (*line) {
        const char* line_end = strchr(line, '\n');
        size_t line_len = line_end ? (size_t)(line_end - line) : strlen(line);

        if (line_len > 0) {
            status = hala_em_capability_freeze_matrix_summary_apply_line(
                summary,
                &required_flags,
                entry_required_flags,
                line,
                line_len);
            if (status != HALA_OK) {
                memset(summary, 0, sizeof(*summary));
                return status;
            }
        }
        if (!line_end) {
            break;
        }
        line = line_end + 1;
    }

    status = hala_em_capability_freeze_matrix_summary_validate(
        summary,
        required_flags,
        entry_required_flags);
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
    }
    return status;
}

hala_status_t hala_em_capability_freeze_matrix_read(
    hala_em_capability_freeze_matrix_summary_t* summary)
{
    char buffer[HALA_EM_MANIFEST_CAP];
    hala_status_t status;

    if (!summary) {
        return hala_em_fail(HALA_ERR_INVALID_ARG,
                            "capability freeze matrix summary is invalid");
    }
    status = hala_em_capability_freeze_matrix_format(buffer, sizeof(buffer));
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
        return status;
    }
    status = hala_em_capability_freeze_matrix_parse(buffer, summary);
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
    }
    return status;
}

const hala_em_capability_freeze_matrix_entry_summary_t*
hala_em_capability_freeze_matrix_entry_find(
    const hala_em_capability_freeze_matrix_summary_t* summary,
    const char* capability_id)
{
    int32_t i;

    if (!summary || !hala_em_text_present(capability_id) ||
        summary->capability_count < 0 ||
        summary->capability_count > HALA_EM_CAPABILITY_FREEZE_MATRIX_CAP) {
        return NULL;
    }
    for (i = 0; i < summary->capability_count; i++) {
        if (strcmp(summary->capabilities[i].capability_id, capability_id) == 0) {
            return &summary->capabilities[i];
        }
    }
    return NULL;
}

hala_status_t hala_em_capability_commitment_read(
    const char* capability_id,
    hala_em_capability_commitment_summary_t* summary)
{
    const hala_em_foundation_packet_t* packet;
    const hala_em_capability_descriptor_t* desc;
    const hala_em_promotion_rule_t* rule;
    uint32_t capability_bit;
    hala_status_t status;

    if (!summary) {
        return hala_em_fail(HALA_ERR_INVALID_ARG,
                            "capability commitment summary is invalid");
    }
    memset(summary, 0, sizeof(*summary));
    if (!hala_em_text_present(capability_id)) {
        return hala_em_fail(HALA_ERR_INVALID_ARG,
                            "capability commitment id is invalid");
    }
    status = hala_em_foundation_packet_validate();
    if (status != HALA_OK) {
        return status;
    }
    packet = hala_em_foundation_packet();
    desc = hala_em_capability_descriptor_find(capability_id);
    capability_bit = hala_em_capability_bit_for_id(capability_id);
    if (!packet || !desc || capability_bit == 0u) {
        return hala_em_fail(
            HALA_EM_STATUS_WORKFLOW_GAP,
            "capability commitment references an unknown frozen capability");
    }
    status = hala_em_workflow_mask_describe(
        desc->workflow_mask,
        summary->workflow_names,
        sizeof(summary->workflow_names));
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
        return status;
    }

    hala_em_copy_text(summary->capability_id,
                      sizeof(summary->capability_id),
                      desc->capability_id);
    summary->capability_state = desc->capability_state;
    summary->current_stage = packet->stage;
    summary->promotion_stage = desc->promotion_stage;
    summary->capability_bit = capability_bit;
    summary->workflow_mask = desc->workflow_mask;
    hala_em_copy_text(summary->commitment_lane,
                      sizeof(summary->commitment_lane),
                      hala_em_capability_commitment_lane(desc));
    hala_em_copy_text(summary->promotion_rule,
                      sizeof(summary->promotion_rule),
                      desc->promotion_rule);
    summary->public_commitment =
        hala_em_string_list_contains(
            packet->public_capabilities,
            packet->public_capability_count,
            desc->capability_id);
    summary->internal_validation =
        hala_em_string_list_contains(
            packet->internal_validation_capabilities,
            packet->internal_validation_capability_count,
            desc->capability_id);

    rule = hala_em_promotion_rule_for_capability(packet, desc->capability_id);
    summary->foundation_gate_ready =
        packet->readiness &&
        packet->readiness->promotion_ready &&
        rule &&
        rule->from_stage == packet->stage &&
        rule->to_stage == desc->promotion_stage;
    summary->promotion_ready =
        summary->foundation_gate_ready &&
        summary->public_commitment &&
        desc->capability_state == HALA_EM_CAPABILITY_PUBLIC_FREEZE;
    return HALA_OK;
}

static hala_status_t hala_em_standard_case_catalog_append_case(
    char* buffer,
    size_t buffer_size,
    size_t* used,
    const hala_em_foundation_packet_t* packet,
    const hala_em_integration_route_t* workspace_route,
    const hala_em_integration_route_t* scheduler_route,
    const hala_em_integration_route_t* project_route,
    int32_t index)
{
    const hala_em_acceptance_case_desc_t* acceptance_case;
    const hala_em_template_asset_t* template_asset;
    const hala_em_bridge_plan_t* bridge_plan = NULL;
    hala_status_t status;
    char workflow_names[HALA_EM_NOTE_CAP];

    if (!buffer || !used || !packet || !workspace_route || !scheduler_route || !project_route) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "standard case catalog append inputs are invalid");
    }
    if (index < 0 || index >= packet->acceptance_case_count) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "standard case catalog index is invalid");
    }

    acceptance_case = &packet->acceptance_cases[index];
    template_asset = hala_em_find_template_asset_by_scenario_in_packet(packet, acceptance_case->scenario);
    if (!template_asset) {
        return hala_em_fail(
            HALA_EM_STATUS_DELIVERABLE_GAP,
            "standard case catalog is missing a frozen template for %s",
            acceptance_case->case_id);
    }
    status = hala_em_catalog_template_alignment_validate(
        acceptance_case,
        template_asset,
        acceptance_case->case_id);
    if (status != HALA_OK) {
        return status;
    }

    hala_em_describe_flags(
        acceptance_case->workflow_mask,
        hala_em_workflow_flags,
        HALA_EM_COUNT_OF(hala_em_workflow_flags),
        workflow_names,
        sizeof(workflow_names));

    if (acceptance_case->capability_state == HALA_EM_CAPABILITY_INTERNAL_ONLY) {
        bridge_plan = packet->external_bridge_plan;
        if (!bridge_plan) {
            return hala_em_fail(
                HALA_EM_STATUS_BRIDGE_PLAN_INCOMPLETE,
                "standard case catalog is missing the bridge plan for %s",
                acceptance_case->case_id);
        }
        status = hala_em_bridge_plan_validate(bridge_plan);
        if (status != HALA_OK) {
            return status;
        }
    }

    return hala_em_buffer_append(
        buffer,
        buffer_size,
        used,
        "case[%d].case_id=%s\n"
        "case[%d].scenario=%s\n"
        "case[%d].capability_state=%s\n"
        "case[%d].public_sample=%d\n"
        "case[%d].workflow_mask=0x%08X\n"
        "case[%d].workflow_names=%s\n"
        "case[%d].asset_path=%s\n"
        "case[%d].reference_profile=%s\n"
        "case[%d].documentation_asset=%s\n"
        "case[%d].template_id=%s\n"
        "case[%d].template_asset=%s\n"
        "case[%d].workspace_entry=%s\n"
        "case[%d].scheduler_entry=%s\n"
        "case[%d].project_entry=%s\n"
        "case[%d].bridge_active=%d\n"
        "case[%d].bridge_name=%s\n"
        "case[%d].bridge_scope=%s\n"
        "case[%d].bridge_replacement_plan=%s\n"
        "case[%d].bridge_exit_condition=%s\n",
        index,
        acceptance_case->case_id,
        index,
        hala_em_scenario_name(acceptance_case->scenario),
        index,
        hala_em_capability_state_name(acceptance_case->capability_state),
        index,
        acceptance_case->public_sample,
        index,
        (unsigned int)acceptance_case->workflow_mask,
        index,
        workflow_names,
        index,
        acceptance_case->asset_path,
        index,
        acceptance_case->reference_profile,
        index,
        acceptance_case->documentation_asset,
        index,
        template_asset->template_id,
        index,
        template_asset->asset_path,
        index,
        workspace_route->entry_id,
        index,
        scheduler_route->entry_id,
        index,
        project_route->entry_id,
        index,
        bridge_plan ? bridge_plan->active : 0,
        index,
        bridge_plan ? bridge_plan->bridge_name : "",
        index,
        bridge_plan ? bridge_plan->scope : "",
        index,
        bridge_plan ? bridge_plan->replacement_plan : "",
        index,
        bridge_plan ? bridge_plan->exit_condition : "");
}

hala_status_t hala_em_formal_object_ledger_format(char* buffer, size_t buffer_size)
{
    const hala_em_foundation_packet_t* packet;
    hala_status_t status;
    size_t used = 0;
    int32_t i;

    if (!buffer || buffer_size == 0) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "formal object ledger buffer is invalid");
    }
    buffer[0] = '\0';

    status = hala_em_foundation_packet_validate();
    if (status != HALA_OK) {
        return status;
    }
    packet = hala_em_foundation_packet();

    status = hala_em_buffer_append(
        buffer,
        buffer_size,
        &used,
        "ledger_id=em.formal_object_ledger\npacket_id=%s\nstage=%s\nobject_count=%d\n",
        packet->packet_id,
        hala_em_stage_name(packet->stage),
        packet->formal_object_count);
    if (status != HALA_OK) {
        return status;
    }

    for (i = 0; i < packet->formal_object_count; i++) {
        const hala_em_formal_object_contract_t* object = &packet->formal_objects[i];
        const hala_em_object_semantics_contract_t* semantic =
            hala_em_find_object_semantics_in_packet(packet, object->object_id);
        char workflow_names[HALA_EM_NOTE_CAP];

        if (!semantic) {
            return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT,
                                "formal object ledger is missing object semantics");
        }
        workflow_names[0] = '\0';
        status = hala_em_workflow_mask_describe(object->workflow_mask,
                                                workflow_names,
                                                sizeof(workflow_names));
        if (status != HALA_OK) {
            return status;
        }

        status = hala_em_buffer_append(
            buffer,
            buffer_size,
            &used,
            "object[%d].object_id=%s\n"
            "object[%d].semantic_id=%s\n"
            "object[%d].object_kind=%s\n"
            "object[%d].display_name=%s\n"
            "object[%d].capability_state=%s\n"
            "object[%d].workflow_names=%s\n"
            "object[%d].asset_path=%s\n"
            "object[%d].naming_contract=%s\n"
            "object[%d].version_contract=%s\n"
            "object[%d].parameter_scope=%s\n"
            "object[%d].result_interpretation=%s\n"
            "object[%d].primary_pack=%s\n"
            "object[%d].regression_pack=%s\n"
            "object[%d].workspace_route=%s\n"
            "object[%d].scheduler_route=%s\n"
            "object[%d].project_route=%s\n"
            "object[%d].acceptance_gates=%s\n"
            "object[%d].shared_foundation_contract=%s\n"
            "object[%d].writeback_target=%s\n"
            "object[%d].reference_profile=%s\n",
            i,
            object->object_id,
            i,
            semantic->semantic_id,
            i,
            hala_em_object_kind_name(object->object_kind),
            i,
            object->display_name,
            i,
            hala_em_capability_state_name(object->capability_state),
            i,
            workflow_names,
            i,
            object->asset_path,
            i,
            semantic->naming_contract,
            i,
            semantic->version_contract,
            i,
            semantic->parameter_scope,
            i,
            semantic->result_interpretation,
            i,
            semantic->primary_pack_id,
            i,
            semantic->regression_pack_id,
            i,
            semantic->workspace_route_id,
            i,
            semantic->scheduler_route_id,
            i,
            semantic->project_route_id,
            i,
            semantic->acceptance_gate_ids,
            i,
            semantic->shared_foundation_contract,
            i,
            semantic->writeback_target,
            i,
            semantic->reference_profile);
        if (status != HALA_OK) {
            return status;
        }
    }

    status = hala_em_buffer_append(
        buffer,
        buffer_size,
        &used,
        "result_pack_ledger=%s\nsolver_cache_pack_ledger=%s\nregression_pack_ledger=%s\n",
        hala_em_expected_object_ids_for_package_kind(HALA_EM_PACKAGE_RESULT_OBJECT),
        hala_em_expected_object_ids_for_package_kind(HALA_EM_PACKAGE_SOLVER_CACHE),
        hala_em_expected_object_ids_for_package_kind(HALA_EM_PACKAGE_REGRESSION_SAMPLE));
    if (status != HALA_OK) {
        return status;
    }

    return HALA_OK;
}

hala_status_t hala_em_formal_object_ledger_parse(
    const char* ledger,
    hala_em_formal_object_ledger_summary_t* summary)
{
    const char* line;
    uint32_t required_flags = 0u;
    uint32_t object_required_flags[HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_CAP];
    hala_status_t status;
    int32_t i;

    if (!hala_em_text_present(ledger) || !summary) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "formal object ledger inputs are invalid");
    }
    memset(summary, 0, sizeof(*summary));
    for (i = 0; i < HALA_EM_FORMAL_OBJECT_LEDGER_OBJECT_CAP; i++) {
        object_required_flags[i] = 0u;
    }

    line = ledger;
    while (*line != '\0') {
        const char* line_end = strchr(line, '\n');
        size_t line_len = line_end ? (size_t)(line_end - line) : strlen(line);

        if (line_len > 0) {
            status = hala_em_formal_object_ledger_summary_apply_line(
                summary,
                &required_flags,
                object_required_flags,
                line,
                line_len);
            if (status != HALA_OK) {
                memset(summary, 0, sizeof(*summary));
                return status;
            }
        }
        if (!line_end) {
            break;
        }
        line = line_end + 1;
    }

    status = hala_em_formal_object_ledger_summary_validate(
        summary,
        required_flags,
        object_required_flags);
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
        return status;
    }
    return HALA_OK;
}

hala_status_t hala_em_formal_object_ledger_read(
    hala_em_formal_object_ledger_summary_t* summary)
{
    char ledger[HALA_EM_MANIFEST_CAP];
    hala_status_t status;

    if (!summary) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "formal object ledger summary is invalid");
    }
    status = hala_em_formal_object_ledger_format(ledger, sizeof(ledger));
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
        return status;
    }
    status = hala_em_formal_object_ledger_parse(ledger, summary);
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
    }
    return status;
}

hala_status_t hala_em_standard_case_catalog_format(char* buffer, size_t buffer_size)
{
    const hala_em_foundation_packet_t* packet;
    const hala_em_integration_route_t* workspace_route;
    const hala_em_integration_route_t* scheduler_route;
    const hala_em_integration_route_t* project_route;
    hala_status_t status;
    size_t used = 0;
    int32_t i;

    if (!buffer || buffer_size == 0) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "standard case catalog buffer is invalid");
    }
    buffer[0] = '\0';

    status = hala_em_foundation_packet_validate();
    if (status != HALA_OK) {
        return status;
    }
    packet = hala_em_foundation_packet();
    workspace_route = hala_em_find_integration_route_in_packet(
        packet,
        "hala.em.desktop_workspace_entry");
    scheduler_route = hala_em_find_integration_route_in_packet(
        packet,
        "hala.em.scheduler_cache_entry");
    project_route = hala_em_find_integration_route_in_packet(
        packet,
        "hala.em.project_result_entry");
    if (!workspace_route || !scheduler_route || !project_route) {
        return hala_em_fail(
            HALA_EM_STATUS_INTEGRATION_GAP,
            "standard case catalog is missing the frozen integration routes");
    }

    status = hala_em_buffer_append(
        buffer,
        buffer_size,
        &used,
        "catalog_id=em.standard_case_catalog\n"
        "packet_id=%s\n"
        "stage=%s\n"
        "case_count=%d\n"
        "template_count=%d\n"
        "workspace_entry=%s\n"
        "workspace_target=%s\n"
        "workspace_primary_object=%s\n"
        "workspace_asset_path=%s\n"
        "scheduler_entry=%s\n"
        "scheduler_target=%s\n"
        "scheduler_primary_object=%s\n"
        "scheduler_asset_path=%s\n"
        "project_entry=%s\n"
        "project_target=%s\n"
        "project_primary_object=%s\n"
        "project_asset_path=%s\n",
        packet->packet_id,
        hala_em_stage_name(packet->stage),
        packet->acceptance_case_count,
        packet->template_asset_count,
        workspace_route->entry_id,
        workspace_route->target_system,
        workspace_route->primary_object_id,
        workspace_route->asset_path,
        scheduler_route->entry_id,
        scheduler_route->target_system,
        scheduler_route->primary_object_id,
        scheduler_route->asset_path,
        project_route->entry_id,
        project_route->target_system,
        project_route->primary_object_id,
        project_route->asset_path);
    if (status != HALA_OK) {
        return status;
    }

    for (i = 0; i < packet->acceptance_case_count; i++) {
        status = hala_em_standard_case_catalog_append_case(
            buffer,
            buffer_size,
            &used,
            packet,
            workspace_route,
            scheduler_route,
            project_route,
            i);
        if (status != HALA_OK) {
            return status;
        }
    }
    return HALA_OK;
}

hala_status_t hala_em_standard_case_catalog_parse(
    const char* catalog,
    hala_em_standard_case_catalog_summary_t* summary)
{
    const char* line;
    uint32_t required_flags = 0u;
    uint32_t case_required_flags[HALA_EM_STANDARD_CASE_CATALOG_CASE_CAP];
    hala_status_t status;
    int32_t i;

    if (!hala_em_text_present(catalog) || !summary) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "standard case catalog inputs are invalid");
    }
    memset(summary, 0, sizeof(*summary));
    for (i = 0; i < HALA_EM_STANDARD_CASE_CATALOG_CASE_CAP; i++) {
        case_required_flags[i] = 0u;
    }

    line = catalog;
    while (*line != '\0') {
        const char* line_end = strchr(line, '\n');
        size_t line_len = line_end ? (size_t)(line_end - line) : strlen(line);

        if (line_len > 0) {
            status = hala_em_standard_case_catalog_summary_apply_line(
                summary,
                &required_flags,
                case_required_flags,
                line,
                line_len);
            if (status != HALA_OK) {
                memset(summary, 0, sizeof(*summary));
                return status;
            }
        }
        if (!line_end) {
            break;
        }
        line = line_end + 1;
    }

    status = hala_em_standard_case_catalog_summary_validate(
        summary,
        required_flags,
        case_required_flags);
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
        return status;
    }
    return HALA_OK;
}

hala_status_t hala_em_standard_case_catalog_read(
    hala_em_standard_case_catalog_summary_t* summary)
{
    char catalog[HALA_EM_MANIFEST_CAP];
    hala_status_t status;

    if (!summary) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "standard case catalog summary is invalid");
    }
    status = hala_em_standard_case_catalog_format(catalog, sizeof(catalog));
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
        return status;
    }
    status = hala_em_standard_case_catalog_parse(catalog, summary);
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
    }
    return status;
}

const hala_em_standard_case_catalog_case_summary_t* hala_em_standard_case_catalog_case_find(
    const hala_em_standard_case_catalog_summary_t* summary,
    const char* case_id)
{
    int32_t i;

    if (!summary || !hala_em_text_present(case_id) ||
        summary->case_count < 0 ||
        summary->case_count > HALA_EM_STANDARD_CASE_CATALOG_CASE_CAP) {
        return NULL;
    }

    for (i = 0; i < summary->case_count; i++) {
        if (strcmp(summary->cases[i].case_id, case_id) == 0) {
            return &summary->cases[i];
        }
    }
    return NULL;
}

hala_status_t hala_em_standard_case_catalog_case_binding_resolve(
    const hala_em_standard_case_catalog_case_summary_t* summary,
    hala_em_case_manifest_binding_t* binding)
{
    hala_status_t status;

    if (!binding) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "standard case catalog case binding is invalid");
    }

    memset(binding, 0, sizeof(*binding));
    if (!summary) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "standard case catalog case binding summary is invalid");
    }

    status = hala_em_standard_case_catalog_case_summary_validate(summary);
    if (status != HALA_OK) {
        return status;
    }
    return hala_em_case_manifest_binding_resolve_from_ids(
        summary->case_id,
        summary->scenario,
        summary->workspace_entry,
        summary->scheduler_entry,
        summary->project_entry,
        binding);
}

hala_status_t hala_em_standard_case_catalog_case_handoff_build(
    const hala_em_standard_case_catalog_case_summary_t* summary,
    hala_em_standard_case_handoff_t* handoff)
{
    hala_em_case_manifest_binding_t binding;
    hala_status_t status;

    if (!handoff) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "standard case catalog case handoff is invalid");
    }

    memset(handoff, 0, sizeof(*handoff));
    if (!summary) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "standard case catalog case handoff summary is invalid");
    }

    memset(&binding, 0, sizeof(binding));
    status = hala_em_standard_case_catalog_case_binding_resolve(summary, &binding);
    if (status != HALA_OK) {
        return status;
    }

    handoff->integration.workspace_ready = 1;
    handoff->integration.scheduler_ready = 1;
    handoff->integration.project_ready = 1;
    hala_em_copy_text(
        handoff->integration.workspace_entry,
        sizeof(handoff->integration.workspace_entry),
        summary->workspace_entry);
    hala_em_copy_text(
        handoff->integration.scheduler_entry,
        sizeof(handoff->integration.scheduler_entry),
        summary->scheduler_entry);
    hala_em_copy_text(
        handoff->integration.project_entry,
        sizeof(handoff->integration.project_entry),
        summary->project_entry);
    handoff->acceptance_case = *binding.acceptance_case;
    status = hala_em_sample_spec_default_for_scenario(
        summary->scenario,
        &handoff->sample_spec,
        "standard case catalog handoff");
    if (status != HALA_OK) {
        memset(handoff, 0, sizeof(*handoff));
        return status;
    }
    handoff->template_asset = *binding.template_asset;
    handoff->workspace_route = *binding.workspace_route;
    handoff->scheduler_route = *binding.scheduler_route;
    handoff->project_route = *binding.project_route;
    hala_em_bridge_plan_none(&handoff->bridge_plan);
    if (summary->bridge_active) {
        handoff->bridge_plan.active = 1;
        hala_em_copy_text(
            handoff->bridge_plan.bridge_name,
            sizeof(handoff->bridge_plan.bridge_name),
            summary->bridge_name);
        hala_em_copy_text(
            handoff->bridge_plan.scope,
            sizeof(handoff->bridge_plan.scope),
            summary->bridge_scope);
        hala_em_copy_text(
            handoff->bridge_plan.replacement_plan,
            sizeof(handoff->bridge_plan.replacement_plan),
            summary->bridge_replacement_plan);
        hala_em_copy_text(
            handoff->bridge_plan.exit_condition,
            sizeof(handoff->bridge_plan.exit_condition),
            summary->bridge_exit_condition);
    }

    return HALA_OK;
}

hala_status_t hala_em_standard_case_catalog_case_handoff_parse(
    const char* catalog,
    const char* case_id,
    hala_em_standard_case_handoff_t* handoff)
{
    hala_em_standard_case_catalog_summary_t summary;
    const hala_em_standard_case_catalog_case_summary_t* case_summary;
    hala_status_t status;

    if (!handoff) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "standard case catalog case handoff is invalid");
    }

    memset(handoff, 0, sizeof(*handoff));
    if (!hala_em_text_present(case_id)) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "standard case catalog case handoff requires a case id");
    }

    memset(&summary, 0, sizeof(summary));
    status = hala_em_standard_case_catalog_parse(catalog, &summary);
    if (status != HALA_OK) {
        return status;
    }

    case_summary = hala_em_standard_case_catalog_case_find(&summary, case_id);
    if (!case_summary) {
        return hala_em_fail(
            HALA_EM_STATUS_DELIVERABLE_GAP,
            "standard case catalog case is not registered in the frozen catalog");
    }
    return hala_em_standard_case_catalog_case_handoff_build(case_summary, handoff);
}

hala_status_t hala_em_standard_case_catalog_case_handoff_read(
    const char* case_id,
    hala_em_standard_case_handoff_t* handoff)
{
    hala_em_standard_case_catalog_summary_t summary;
    const hala_em_standard_case_catalog_case_summary_t* case_summary;
    hala_status_t status;

    if (!handoff) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "standard case catalog case handoff is invalid");
    }

    memset(handoff, 0, sizeof(*handoff));
    if (!hala_em_text_present(case_id)) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "standard case catalog case handoff requires a case id");
    }

    memset(&summary, 0, sizeof(summary));
    status = hala_em_standard_case_catalog_read(&summary);
    if (status != HALA_OK) {
        return status;
    }

    case_summary = hala_em_standard_case_catalog_case_find(&summary, case_id);
    if (!case_summary) {
        return hala_em_fail(
            HALA_EM_STATUS_DELIVERABLE_GAP,
            "standard case catalog case is not registered in the frozen catalog");
    }
    return hala_em_standard_case_catalog_case_handoff_build(case_summary, handoff);
}

hala_status_t hala_em_standard_case_manifest_format(
    const hala_em_standard_case_t* sample,
    char* buffer,
    size_t buffer_size)
{
    const hala_em_foundation_packet_t* packet;
    const hala_em_acceptance_case_desc_t* acceptance_case;
    const hala_em_template_asset_t* template_asset;
    const hala_em_integration_route_t* workspace_route;
    const hala_em_integration_route_t* scheduler_route;
    const hala_em_integration_route_t* project_route;
    char workflow_names[HALA_EM_NOTE_CAP];
    char public_names[HALA_EM_NOTE_CAP];
    char internal_names[HALA_EM_NOTE_CAP];
    char promotion_names[HALA_EM_NOTE_CAP];
    char runtime_alignment[HALA_EM_NOTE_CAP];
    char reclaim_points[HALA_EM_REPORT_CAP];
    char object_semantics[HALA_EM_REPORT_CAP];
    char diagnostic_tags[HALA_EM_REPORT_CAP];
    char stage_deliverables[HALA_EM_REPORT_CAP];
    char promotion_rules[HALA_EM_REPORT_CAP];
    hala_status_t status;
    size_t used = 0;

    if (!buffer || buffer_size == 0) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "standard case manifest buffer is invalid");
    }
    buffer[0] = '\0';

    status = hala_em_standard_case_validate(sample);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_foundation_packet_validate();
    if (status != HALA_OK) {
        return status;
    }
    packet = hala_em_foundation_packet();

    acceptance_case = hala_em_find_acceptance_case_desc_in_packet(packet, sample->case_id);
    if (!acceptance_case) {
        return hala_em_fail(
            HALA_EM_STATUS_DELIVERABLE_GAP,
            "standard case manifest is missing the frozen acceptance case descriptor");
    }
    template_asset = hala_em_find_template_asset_by_scenario_in_packet(packet, sample->scenario);
    if (!template_asset) {
        return hala_em_fail(
            HALA_EM_STATUS_DELIVERABLE_GAP,
            "standard case manifest is missing the frozen template asset");
    }
    status = hala_em_catalog_template_alignment_validate(
        acceptance_case,
        template_asset,
        sample->case_id);
    if (status != HALA_OK) {
        return status;
    }

    workspace_route = hala_em_find_integration_route_in_packet(
        packet,
        "hala.em.desktop_workspace_entry");
    scheduler_route = hala_em_find_integration_route_in_packet(
        packet,
        "hala.em.scheduler_cache_entry");
    project_route = hala_em_find_integration_route_in_packet(
        packet,
        "hala.em.project_result_entry");
    if (!workspace_route || !scheduler_route || !project_route) {
        return hala_em_fail(
            HALA_EM_STATUS_INTEGRATION_GAP,
            "standard case manifest is missing the frozen integration routes");
    }

    hala_em_describe_flags(
        sample->report->workflow_mask,
        hala_em_workflow_flags,
        HALA_EM_COUNT_OF(hala_em_workflow_flags),
        workflow_names,
        sizeof(workflow_names));
    hala_em_describe_flags(
        sample->contract.public_mask,
        hala_em_capability_flags,
        HALA_EM_COUNT_OF(hala_em_capability_flags),
        public_names,
        sizeof(public_names));
    hala_em_describe_flags(
        sample->contract.internal_mask,
        hala_em_capability_flags,
        HALA_EM_COUNT_OF(hala_em_capability_flags),
        internal_names,
        sizeof(internal_names));
    hala_em_describe_flags(
        sample->contract.promotion_ready_mask,
        hala_em_capability_flags,
        HALA_EM_COUNT_OF(hala_em_capability_flags),
        promotion_names,
        sizeof(promotion_names));
    hala_em_describe_string_list(
        packet->runtime_alignment,
        packet->runtime_alignment_count,
        runtime_alignment,
        sizeof(runtime_alignment));
    hala_em_describe_reclaim_points(
        packet->reclaim_points,
        packet->reclaim_point_count,
        reclaim_points,
        sizeof(reclaim_points));
    hala_em_describe_object_semantics(
        packet->object_semantics,
        packet->object_semantic_count,
        object_semantics,
        sizeof(object_semantics));
    hala_em_describe_diagnostic_tags(
        packet->diagnostic_tags,
        packet->diagnostic_tag_count,
        diagnostic_tags,
        sizeof(diagnostic_tags));
    hala_em_describe_stage_deliverables(
        packet->stage_deliverables,
        packet->stage_deliverable_count,
        stage_deliverables,
        sizeof(stage_deliverables));
    hala_em_describe_promotion_rules(
        packet->promotion_rules,
        packet->promotion_rule_count,
        promotion_rules,
        sizeof(promotion_rules));

    status = hala_em_buffer_append(
        buffer,
        buffer_size,
        &used,
        "sample_manifest_id=em.standard_case_manifest\n"
        "packet_id=%s\n"
        "stage=%s\n"
        "case_id=%s\n"
        "display_name=%s\n"
        "scenario=%s\n"
        "phase=%s\n"
        "capability_state=%s\n"
        "public_sample=%d\n"
        "workflow_mask=0x%08X\n"
        "workflow_names=%s\n"
        "template_id=%s\n"
        "template_asset=%s\n"
        "acceptance_asset=%s\n"
        "reference_profile=%s\n"
        "documentation_asset=%s\n"
        "sample_spec_id=%s\n"
        "sample_grid=%s:%s=%d,%s=%d\n"
        "sample_extents=%s=%.6e,%s=%.6e\n"
        "sample_excitation=%s=%.6e\n"
        "runtime_alignment=%s\n"
        "reclaim_points=%s\n"
        "object_semantics=%s\n"
        "diagnostic_tags=%s\n"
        "stage_deliverables=%s\n"
        "promotion_rules=%s\n"
        "public_capabilities=%s\n"
        "internal_validation=%s\n"
        "promotion_ready=%s\n"
        "field_object=%s\n"
        "boundary_table=%s\n"
        "potential_record=%s\n"
        "report_object=%s\n"
        "result_package=%s:%s\n"
        "solver_cache_package=%s:%s\n"
        "regression_package=%s:%s\n"
        "gate_completeness_min=%.6f\n"
        "gate_relative_linf_max=%.6e\n"
        "budget_us=%lld/%lld/%lld/%lld\n"
        "measured_us=%lld/%lld/%lld/%lld\n"
        "budget_workspace_bytes=%lld\n"
        "measured_workspace_bytes=%lld\n"
        "hardware_candidates=avx2=%d,avx512=%d,cuda=%d\n"
        "acceptance_status=0x%08X\n"
        "acceptance_completeness=%.6f\n"
        "acceptance_relative_linf=%.6e\n"
        "acceptance_performance=%.6f\n"
        "acceptance_fully_passed=%d\n"
        "report_warning_count=%d\n"
        "report_summary=%s\n"
        "workspace_entry=%s\n"
        "scheduler_entry=%s\n"
        "project_entry=%s\n"
        "workspace_route=%s\n"
        "scheduler_route=%s\n"
        "project_route=%s\n"
        "bridge_active=%d\n"
        "bridge_name=%s\n"
        "bridge_scope=%s\n"
        "bridge_replacement_plan=%s\n"
        "bridge_exit_condition=%s\n",
        packet->packet_id,
        hala_em_stage_name(packet->stage),
        sample->case_id,
        sample->display_name,
        hala_em_scenario_name(sample->scenario),
        hala_em_phase_name(sample->phase),
        hala_em_capability_state_name(sample->report->capability_state),
        acceptance_case->public_sample,
        (unsigned int)sample->report->workflow_mask,
        workflow_names,
        template_asset->template_id,
        template_asset->asset_path,
        acceptance_case->asset_path,
        acceptance_case->reference_profile,
        acceptance_case->documentation_asset,
        sample->sample_spec.spec_id,
        sample->sample_spec.grid_kind,
        sample->sample_spec.u_axis_name,
        sample->sample_spec.u_axis_count,
        sample->sample_spec.v_axis_name,
        sample->sample_spec.v_axis_count,
        sample->sample_spec.extent_u_name,
        sample->sample_spec.extent_u_value,
        sample->sample_spec.extent_v_name,
        sample->sample_spec.extent_v_value,
        sample->sample_spec.excitation_name,
        sample->sample_spec.excitation_value,
        runtime_alignment,
        reclaim_points,
        object_semantics,
        diagnostic_tags,
        stage_deliverables,
        promotion_rules,
        public_names,
        internal_names,
        promotion_names,
        sample->field_object->object_id,
        sample->boundary_table->object_id,
        sample->potential_record->object_id,
        sample->report->object_id,
        sample->result_package->package_id,
        sample->result_package->asset_pack_id,
        sample->solver_cache_package->package_id,
        sample->solver_cache_package->asset_pack_id,
        sample->regression_package->package_id,
        sample->regression_package->asset_pack_id,
        sample->gate.completeness_min,
        sample->gate.rel_linf_error_max,
        (long long)sample->budget.prepare_us,
        (long long)sample->budget.solve_us,
        (long long)sample->budget.post_us,
        (long long)sample->budget.total_us,
        (long long)sample->report->perf.prepare_us,
        (long long)sample->report->perf.solve_us,
        (long long)sample->report->perf.post_us,
        (long long)sample->report->perf.total_us,
        (long long)sample->budget.workspace_bytes,
        (long long)sample->report->perf.workspace_bytes,
        sample->report->perf.avx2_candidate,
        sample->report->perf.avx512_candidate,
        sample->report->perf.cuda_candidate,
        (unsigned int)sample->report->acceptance.status,
        sample->report->acceptance.completeness_score,
        sample->report->acceptance.rel_linf_error,
        sample->report->acceptance.performance_score,
        sample->report->acceptance.fully_passed,
        sample->report->warning_count,
        sample->report->summary,
        sample->integration.workspace_entry,
        sample->integration.scheduler_entry,
        sample->integration.project_entry,
        workspace_route->entry_id,
        scheduler_route->entry_id,
        project_route->entry_id,
        sample->contract.bridge_plan.active,
        sample->contract.bridge_plan.bridge_name,
        sample->contract.bridge_plan.scope,
        sample->contract.bridge_plan.replacement_plan,
        sample->contract.bridge_plan.exit_condition);
    if (status != HALA_OK) {
        return status;
    }
    return HALA_OK;
}

hala_status_t hala_em_standard_case_manifest_parse(
    const char* manifest,
    hala_em_standard_case_manifest_summary_t* summary)
{
    const char* line;
    hala_status_t status;
    uint32_t required_flags = 0u;

    if (!hala_em_text_present(manifest) || !summary) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "standard case manifest parse inputs are invalid");
    }

    memset(summary, 0, sizeof(*summary));

    line = manifest;
    while (*line != '\0') {
        const char* line_end = strchr(line, '\n');
        size_t line_len = line_end ? (size_t)(line_end - line) : strlen(line);

        if (line_len > 0) {
            status = hala_em_standard_case_manifest_summary_apply_line(
                summary,
                line,
                line_len);
            if (status != HALA_OK) {
                memset(summary, 0, sizeof(*summary));
                return status;
            }
            required_flags |= hala_em_standard_case_manifest_required_bits(line, line_len);
        }
        if (!line_end) {
            break;
        }
        line = line_end + 1;
    }

    status = hala_em_standard_case_manifest_required_validate(required_flags);
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
        return status;
    }
    status = hala_em_standard_case_manifest_summary_validate(summary);
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
        return status;
    }
    return HALA_OK;
}

hala_status_t hala_em_standard_case_manifest_read(
    const hala_em_standard_case_t* sample,
    hala_em_standard_case_manifest_summary_t* summary)
{
    char manifest[HALA_EM_MANIFEST_CAP];
    hala_status_t status;

    if (!summary) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "standard case manifest summary is invalid");
    }
    status = hala_em_standard_case_manifest_format(
        sample,
        manifest,
        sizeof(manifest));
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
        return status;
    }
    status = hala_em_standard_case_manifest_parse(manifest, summary);
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
    }
    return status;
}

static hala_status_t hala_em_case_manifest_binding_resolve_from_ids(
    const char* case_id,
    hala_em_scenario_t scenario,
    const char* workspace_route_id,
    const char* scheduler_route_id,
    const char* project_route_id,
    hala_em_case_manifest_binding_t* binding)
{
    const hala_em_foundation_packet_t* packet;

    if (!binding) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "case manifest binding is invalid");
    }

    memset(binding, 0, sizeof(*binding));
    if (!hala_em_text_present(case_id) ||
        !hala_em_text_present(workspace_route_id) ||
        !hala_em_text_present(scheduler_route_id) ||
        !hala_em_text_present(project_route_id)) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "case manifest binding route inputs are invalid");
    }

    packet = hala_em_foundation_packet();
    binding->acceptance_case = hala_em_find_acceptance_case_desc_in_packet(packet, case_id);
    binding->template_asset = hala_em_find_template_asset_by_scenario_in_packet(packet, scenario);
    binding->workspace_route = hala_em_find_integration_route_in_packet(packet, workspace_route_id);
    binding->scheduler_route = hala_em_find_integration_route_in_packet(packet, scheduler_route_id);
    binding->project_route = hala_em_find_integration_route_in_packet(packet, project_route_id);
    if (!binding->acceptance_case || !binding->template_asset) {
        memset(binding, 0, sizeof(*binding));
        return hala_em_fail(
            HALA_EM_STATUS_DELIVERABLE_GAP,
            "case manifest binding is missing frozen descriptor coverage");
    }
    if (!binding->workspace_route || !binding->scheduler_route || !binding->project_route) {
        memset(binding, 0, sizeof(*binding));
        return hala_em_fail(
            HALA_EM_STATUS_INTEGRATION_GAP,
            "case manifest binding is missing frozen integration routes");
    }
    return HALA_OK;
}

hala_status_t hala_em_standard_case_manifest_binding_resolve(
    const hala_em_standard_case_manifest_summary_t* summary,
    hala_em_case_manifest_binding_t* binding)
{
    hala_status_t status;

    if (!binding) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "standard case manifest binding is invalid");
    }

    memset(binding, 0, sizeof(*binding));
    if (!summary) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "standard case manifest binding summary is invalid");
    }

    status = hala_em_standard_case_manifest_summary_validate(summary);
    if (status != HALA_OK) {
        return status;
    }
    return hala_em_case_manifest_binding_resolve_from_ids(
        summary->case_id,
        summary->scenario,
        summary->workspace_route,
        summary->scheduler_route,
        summary->project_route,
        binding);
}

static void hala_em_case_handoff_set_runtime_fields(
    hala_em_regression_case_handoff_t* handoff,
    const hala_em_acceptance_gate_t* gate,
    const hala_em_perf_metrics_t* budget,
    const hala_em_perf_metrics_t* measured,
    hala_status_t acceptance_status,
    double acceptance_completeness,
    double acceptance_relative_linf,
    double acceptance_performance,
    int32_t acceptance_fully_passed,
    int32_t report_warning_count,
    const char* report_summary)
{
    if (!handoff || !gate || !budget || !measured) {
        return;
    }

    handoff->runtime_present = 1;
    handoff->gate = *gate;
    handoff->budget = *budget;
    handoff->measured = *measured;
    handoff->acceptance_status = acceptance_status;
    handoff->acceptance_completeness = acceptance_completeness;
    handoff->acceptance_relative_linf = acceptance_relative_linf;
    handoff->acceptance_performance = acceptance_performance;
    handoff->acceptance_fully_passed = acceptance_fully_passed;
    handoff->report_warning_count = report_warning_count;
    hala_em_copy_text(
        handoff->report_summary,
        sizeof(handoff->report_summary),
        report_summary ? report_summary : "");
}

hala_status_t hala_em_standard_case_manifest_handoff_build(
    const hala_em_standard_case_manifest_summary_t* summary,
    hala_em_standard_case_handoff_t* handoff)
{
    hala_em_case_manifest_binding_t binding;
    hala_status_t status;

    if (!handoff) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "standard case manifest handoff is invalid");
    }

    memset(handoff, 0, sizeof(*handoff));
    if (!summary) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "standard case manifest handoff summary is invalid");
    }

    memset(&binding, 0, sizeof(binding));
    status = hala_em_standard_case_manifest_binding_resolve(summary, &binding);
    if (status != HALA_OK) {
        return status;
    }

    handoff->integration.workspace_ready = 1;
    handoff->integration.scheduler_ready = 1;
    handoff->integration.project_ready = 1;
    hala_em_copy_text(
        handoff->integration.workspace_entry,
        sizeof(handoff->integration.workspace_entry),
        summary->workspace_entry);
    hala_em_copy_text(
        handoff->integration.scheduler_entry,
        sizeof(handoff->integration.scheduler_entry),
        summary->scheduler_entry);
    hala_em_copy_text(
        handoff->integration.project_entry,
        sizeof(handoff->integration.project_entry),
        summary->project_entry);
    handoff->acceptance_case = *binding.acceptance_case;
    handoff->sample_spec = summary->sample_spec;
    handoff->template_asset = *binding.template_asset;
    handoff->workspace_route = *binding.workspace_route;
    handoff->scheduler_route = *binding.scheduler_route;
    handoff->project_route = *binding.project_route;
    hala_em_bridge_plan_none(&handoff->bridge_plan);
    if (summary->bridge_active) {
        handoff->bridge_plan.active = 1;
        hala_em_copy_text(
            handoff->bridge_plan.bridge_name,
            sizeof(handoff->bridge_plan.bridge_name),
            summary->bridge_name);
        hala_em_copy_text(
            handoff->bridge_plan.scope,
            sizeof(handoff->bridge_plan.scope),
            summary->bridge_scope);
        hala_em_copy_text(
            handoff->bridge_plan.replacement_plan,
            sizeof(handoff->bridge_plan.replacement_plan),
            summary->bridge_replacement_plan);
        hala_em_copy_text(
            handoff->bridge_plan.exit_condition,
            sizeof(handoff->bridge_plan.exit_condition),
            summary->bridge_exit_condition);
    }
    hala_em_case_handoff_set_runtime_fields(
        handoff,
        &summary->gate,
        &summary->budget,
        &summary->measured,
        summary->acceptance_status,
        summary->acceptance_completeness,
        summary->acceptance_relative_linf,
        summary->acceptance_performance,
        summary->acceptance_fully_passed,
        summary->report_warning_count,
        summary->report_summary);

    return HALA_OK;
}

hala_status_t hala_em_standard_case_manifest_handoff_parse(
    const char* manifest,
    hala_em_standard_case_handoff_t* handoff)
{
    hala_em_standard_case_manifest_summary_t summary;
    hala_status_t status;

    if (!handoff) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "standard case manifest handoff is invalid");
    }

    memset(&summary, 0, sizeof(summary));
    status = hala_em_standard_case_manifest_parse(manifest, &summary);
    if (status != HALA_OK) {
        memset(handoff, 0, sizeof(*handoff));
        return status;
    }

    return hala_em_standard_case_manifest_handoff_build(&summary, handoff);
}

hala_status_t hala_em_standard_case_manifest_handoff_read(
    const hala_em_standard_case_t* sample,
    hala_em_standard_case_handoff_t* handoff)
{
    hala_em_standard_case_manifest_summary_t summary;
    hala_status_t status;

    if (!handoff) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "standard case manifest handoff is invalid");
    }

    memset(&summary, 0, sizeof(summary));
    status = hala_em_standard_case_manifest_read(sample, &summary);
    if (status != HALA_OK) {
        memset(handoff, 0, sizeof(*handoff));
        return status;
    }

    return hala_em_standard_case_manifest_handoff_build(&summary, handoff);
}

static hala_status_t hala_em_regression_package_embed_case_manifest(
    hala_em_standard_case_t* sample)
{
    char package_manifest[HALA_EM_MANIFEST_CAP];
    char case_manifest[HALA_EM_MANIFEST_CAP];
    char augmented_manifest[HALA_EM_MANIFEST_CAP];
    const char* line = case_manifest;
    hala_array_t* manifest_utf8;
    hala_status_t status;
    size_t used = 0;

    if (!sample || !sample->regression_package) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "regression package case manifest sample is invalid");
    }
    if (sample->regression_package->kind != HALA_EM_PACKAGE_REGRESSION_SAMPLE) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "case manifest embedding only applies to regression sample packages");
    }

    status = hala_em_asset_package_manifest_format(
        sample->regression_package,
        package_manifest,
        sizeof(package_manifest));
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_standard_case_manifest_format(
        sample,
        case_manifest,
        sizeof(case_manifest));
    if (status != HALA_OK) {
        return status;
    }

    augmented_manifest[0] = '\0';
    status = hala_em_buffer_append(
        augmented_manifest,
        sizeof(augmented_manifest),
        &used,
        "%s",
        package_manifest);
    if (status != HALA_OK) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package manifest is too large to embed the case manifest");
    }
    if (used > 0 && augmented_manifest[used - 1] != '\n') {
        status = hala_em_buffer_append(
            augmented_manifest,
            sizeof(augmented_manifest),
            &used,
            "\n");
        if (status != HALA_OK) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "regression package manifest is too large to embed the case manifest");
        }
    }

    while (*line != '\0') {
        const char* line_end = strchr(line, '\n');
        size_t line_len = line_end ? (size_t)(line_end - line) : strlen(line);

        if (line_len > 0) {
            status = hala_em_buffer_append(
                augmented_manifest,
                sizeof(augmented_manifest),
                &used,
                "%s%.*s\n",
                HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX,
                (int)line_len,
                line);
            if (status != HALA_OK) {
                return hala_em_fail(
                    HALA_EM_STATUS_PACKAGE_FAIL,
                    "regression package manifest is too large to embed the case manifest");
            }
        }
        if (!line_end) {
            break;
        }
        line = line_end + 1;
    }

    manifest_utf8 = hala_em_make_text_array(augmented_manifest);
    if (!manifest_utf8) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "failed to allocate embedded regression package manifest");
    }

    hala_array_decref(sample->regression_package->manifest_utf8);
    sample->regression_package->manifest_utf8 = manifest_utf8;
    return hala_em_asset_package_validate(sample->regression_package);
}

int32_t hala_em_public_capability_count(void)
{
    return hala_em_foundation_packet_data.public_capability_count;
}

const char* hala_em_public_capability_get(int32_t index)
{
    return hala_em_get_string_item(
        hala_em_foundation_packet_data.public_capabilities,
        hala_em_foundation_packet_data.public_capability_count,
        index);
}

int32_t hala_em_internal_validation_capability_count(void)
{
    return hala_em_foundation_packet_data.internal_validation_capability_count;
}

const char* hala_em_internal_validation_capability_get(int32_t index)
{
    return hala_em_get_string_item(
        hala_em_foundation_packet_data.internal_validation_capabilities,
        hala_em_foundation_packet_data.internal_validation_capability_count,
        index);
}

int32_t hala_em_runtime_alignment_count(void)
{
    return hala_em_foundation_packet_data.runtime_alignment_count;
}

const char* hala_em_runtime_alignment_get(int32_t index)
{
    return hala_em_get_string_item(
        hala_em_foundation_packet_data.runtime_alignment,
        hala_em_foundation_packet_data.runtime_alignment_count,
        index);
}

int32_t hala_em_reference_profile_count(void)
{
    return hala_em_foundation_packet_data.reference_profile_count;
}

const char* hala_em_reference_profile_get(int32_t index)
{
    return hala_em_get_string_item(
        hala_em_foundation_packet_data.reference_profiles,
        hala_em_foundation_packet_data.reference_profile_count,
        index);
}

int32_t hala_em_documentation_asset_count(void)
{
    return hala_em_foundation_packet_data.documentation_asset_count;
}

const char* hala_em_documentation_asset_get(int32_t index)
{
    return hala_em_get_string_item(
        hala_em_foundation_packet_data.documentation_assets,
        hala_em_foundation_packet_data.documentation_asset_count,
        index);
}

int32_t hala_em_capability_descriptor_count(void)
{
    return hala_em_foundation_packet_data.capability_descriptor_count;
}

const hala_em_capability_descriptor_t* hala_em_capability_descriptor_get(int32_t index)
{
    if (index < 0 || index >= hala_em_foundation_packet_data.capability_descriptor_count) {
        return NULL;
    }
    return &hala_em_foundation_packet_data.capability_descriptors[index];
}

const hala_em_capability_descriptor_t* hala_em_capability_descriptor_find(
    const char* capability_id)
{
    int32_t index;

    if (!hala_em_text_present(capability_id)) {
        return NULL;
    }
    for (index = 0; index < hala_em_foundation_packet_data.capability_descriptor_count; index++) {
        if (strcmp(hala_em_foundation_packet_data.capability_descriptors[index].capability_id,
                   capability_id) == 0) {
            return &hala_em_foundation_packet_data.capability_descriptors[index];
        }
    }
    return NULL;
}

int32_t hala_em_formal_object_contract_count(void)
{
    return hala_em_foundation_packet_data.formal_object_count;
}

const hala_em_formal_object_contract_t* hala_em_formal_object_contract_get(int32_t index)
{
    if (index < 0 || index >= hala_em_foundation_packet_data.formal_object_count) {
        return NULL;
    }
    return &hala_em_foundation_packet_data.formal_objects[index];
}

const hala_em_formal_object_contract_t* hala_em_formal_object_contract_find(
    const char* object_id)
{
    int32_t index;

    if (!hala_em_text_present(object_id)) {
        return NULL;
    }
    for (index = 0; index < hala_em_foundation_packet_data.formal_object_count; index++) {
        if (strcmp(hala_em_foundation_packet_data.formal_objects[index].object_id, object_id) == 0) {
            return &hala_em_foundation_packet_data.formal_objects[index];
        }
    }
    return NULL;
}

int32_t hala_em_object_semantics_contract_count(void)
{
    return hala_em_foundation_packet_data.object_semantic_count;
}

const hala_em_object_semantics_contract_t* hala_em_object_semantics_contract_get(int32_t index)
{
    if (index < 0 || index >= hala_em_foundation_packet_data.object_semantic_count) {
        return NULL;
    }
    return &hala_em_foundation_packet_data.object_semantics[index];
}

const hala_em_object_semantics_contract_t* hala_em_object_semantics_contract_find(
    const char* object_id)
{
    int32_t index;

    if (!hala_em_text_present(object_id)) {
        return NULL;
    }
    for (index = 0; index < hala_em_foundation_packet_data.object_semantic_count; index++) {
        if (strcmp(hala_em_foundation_packet_data.object_semantics[index].object_id, object_id) == 0) {
            return &hala_em_foundation_packet_data.object_semantics[index];
        }
    }
    return NULL;
}

const hala_em_object_semantics_contract_t* hala_em_object_semantics_contract_find_by_semantic_id(
    const char* semantic_id)
{
    int32_t index;

    if (!hala_em_text_present(semantic_id)) {
        return NULL;
    }
    for (index = 0; index < hala_em_foundation_packet_data.object_semantic_count; index++) {
        if (strcmp(hala_em_foundation_packet_data.object_semantics[index].semantic_id,
                   semantic_id) == 0) {
            return &hala_em_foundation_packet_data.object_semantics[index];
        }
    }
    return NULL;
}

int32_t hala_em_workflow_contract_count(void)
{
    return hala_em_foundation_packet_data.workflow_count;
}

const hala_em_workflow_contract_t* hala_em_workflow_contract_get(int32_t index)
{
    if (index < 0 || index >= hala_em_foundation_packet_data.workflow_count) {
        return NULL;
    }
    return &hala_em_foundation_packet_data.workflows[index];
}

const hala_em_workflow_contract_t* hala_em_workflow_contract_find(const char* workflow_id)
{
    int32_t index;

    if (!hala_em_text_present(workflow_id)) {
        return NULL;
    }
    for (index = 0; index < hala_em_foundation_packet_data.workflow_count; index++) {
        if (strcmp(hala_em_foundation_packet_data.workflows[index].workflow_id, workflow_id) == 0) {
            return &hala_em_foundation_packet_data.workflows[index];
        }
    }
    return NULL;
}

int32_t hala_em_acceptance_gate_contract_count(void)
{
    return hala_em_foundation_packet_data.acceptance_gate_count;
}

const hala_em_acceptance_gate_contract_t* hala_em_acceptance_gate_contract_get(int32_t index)
{
    if (index < 0 || index >= hala_em_foundation_packet_data.acceptance_gate_count) {
        return NULL;
    }
    return &hala_em_foundation_packet_data.acceptance_gates[index];
}

const hala_em_acceptance_gate_contract_t* hala_em_acceptance_gate_contract_find(
    const char* gate_id)
{
    int32_t index;

    if (!hala_em_text_present(gate_id)) {
        return NULL;
    }
    for (index = 0; index < hala_em_foundation_packet_data.acceptance_gate_count; index++) {
        if (strcmp(hala_em_foundation_packet_data.acceptance_gates[index].gate_id, gate_id) == 0) {
            return &hala_em_foundation_packet_data.acceptance_gates[index];
        }
    }
    return NULL;
}

int32_t hala_em_diagnostic_tag_count(void)
{
    return hala_em_foundation_packet_data.diagnostic_tag_count;
}

const hala_em_diagnostic_tag_t* hala_em_diagnostic_tag_get(int32_t index)
{
    if (index < 0 || index >= hala_em_foundation_packet_data.diagnostic_tag_count) {
        return NULL;
    }
    return &hala_em_foundation_packet_data.diagnostic_tags[index];
}

const hala_em_diagnostic_tag_t* hala_em_diagnostic_tag_find(const char* tag_id)
{
    int32_t index;

    if (!hala_em_text_present(tag_id)) {
        return NULL;
    }
    for (index = 0; index < hala_em_foundation_packet_data.diagnostic_tag_count; index++) {
        if (strcmp(hala_em_foundation_packet_data.diagnostic_tags[index].tag_id, tag_id) == 0) {
            return &hala_em_foundation_packet_data.diagnostic_tags[index];
        }
    }
    return NULL;
}

int32_t hala_em_diagnostic_tag_count_for_status(hala_status_t status)
{
    int32_t index;
    int32_t count = 0;

    for (index = 0; index < hala_em_foundation_packet_data.diagnostic_tag_count; index++) {
        if (hala_em_foundation_packet_data.diagnostic_tags[index].status == status) {
            count++;
        }
    }
    return count;
}

const hala_em_diagnostic_tag_t* hala_em_diagnostic_tag_find_by_status(
    hala_status_t status)
{
    int32_t index;

    for (index = 0; index < hala_em_foundation_packet_data.diagnostic_tag_count; index++) {
        if (hala_em_foundation_packet_data.diagnostic_tags[index].status == status) {
            return &hala_em_foundation_packet_data.diagnostic_tags[index];
        }
    }
    return NULL;
}

hala_status_t hala_em_diagnostic_tags_for_status(
    hala_status_t status,
    char* buffer,
    size_t buffer_size)
{
    int32_t index;
    int32_t count = 0;
    size_t used = 0;
    hala_status_t append_status;

    if (!buffer || buffer_size == 0) {
        return HALA_ERR_INVALID_ARG;
    }
    buffer[0] = '\0';
    for (index = 0; index < hala_em_foundation_packet_data.diagnostic_tag_count; index++) {
        const hala_em_diagnostic_tag_t* tag =
            &hala_em_foundation_packet_data.diagnostic_tags[index];
        if (tag->status != status || !hala_em_text_present(tag->tag_id)) {
            continue;
        }
        append_status = hala_em_buffer_append(
            buffer,
            buffer_size,
            &used,
            "%s%s",
            count > 0 ? "," : "",
            tag->tag_id);
        if (append_status != HALA_OK) {
            buffer[0] = '\0';
            return append_status;
        }
        count++;
    }
    if (count == 0) {
        append_status = hala_em_buffer_append(
            buffer,
            buffer_size,
            &used,
            "none");
        if (append_status != HALA_OK) {
            buffer[0] = '\0';
            return append_status;
        }
    }
    return HALA_OK;
}

int32_t hala_em_external_bridge_count(void)
{
    return hala_em_foundation_packet_data.external_bridge_count;
}

const hala_em_external_bridge_t* hala_em_external_bridge_get(int32_t index)
{
    if (index < 0 || index >= hala_em_foundation_packet_data.external_bridge_count) {
        return NULL;
    }
    return &hala_em_foundation_packet_data.external_bridges[index];
}

const hala_em_external_bridge_t* hala_em_external_bridge_find(const char* bridge_id)
{
    int32_t index;

    if (!hala_em_text_present(bridge_id)) {
        return NULL;
    }
    for (index = 0; index < hala_em_foundation_packet_data.external_bridge_count; index++) {
        if (strcmp(hala_em_foundation_packet_data.external_bridges[index].bridge_id, bridge_id) == 0) {
            return &hala_em_foundation_packet_data.external_bridges[index];
        }
    }
    return NULL;
}

int32_t hala_em_relationship_contract_count(void)
{
    return hala_em_foundation_packet_data.relationship_contract_count;
}

const hala_em_relationship_contract_t* hala_em_relationship_contract_get(int32_t index)
{
    if (index < 0 || index >= hala_em_foundation_packet_data.relationship_contract_count) {
        return NULL;
    }
    return &hala_em_foundation_packet_data.relationship_contracts[index];
}

const hala_em_relationship_contract_t* hala_em_relationship_contract_find(
    const char* relation_id)
{
    int32_t index;

    if (!hala_em_text_present(relation_id)) {
        return NULL;
    }
    for (index = 0; index < hala_em_foundation_packet_data.relationship_contract_count; index++) {
        if (strcmp(hala_em_foundation_packet_data.relationship_contracts[index].relation_id,
                   relation_id) == 0) {
            return &hala_em_foundation_packet_data.relationship_contracts[index];
        }
    }
    return NULL;
}

int32_t hala_em_reclaim_point_count(void)
{
    return hala_em_foundation_packet_data.reclaim_point_count;
}

const hala_em_reclaim_point_t* hala_em_reclaim_point_get(int32_t index)
{
    if (index < 0 || index >= hala_em_foundation_packet_data.reclaim_point_count) {
        return NULL;
    }
    return &hala_em_foundation_packet_data.reclaim_points[index];
}

const hala_em_reclaim_point_t* hala_em_reclaim_point_find(const char* reclaim_id)
{
    int32_t index;

    if (!hala_em_text_present(reclaim_id)) {
        return NULL;
    }
    for (index = 0; index < hala_em_foundation_packet_data.reclaim_point_count; index++) {
        if (strcmp(hala_em_foundation_packet_data.reclaim_points[index].reclaim_id, reclaim_id) == 0) {
            return &hala_em_foundation_packet_data.reclaim_points[index];
        }
    }
    return NULL;
}

int32_t hala_em_asset_pack_contract_count(void)
{
    return hala_em_foundation_packet_data.asset_pack_contract_count;
}

const hala_em_asset_pack_contract_t* hala_em_asset_pack_contract_get(int32_t index)
{
    if (index < 0 || index >= hala_em_foundation_packet_data.asset_pack_contract_count) {
        return NULL;
    }
    return &hala_em_foundation_packet_data.asset_pack_contracts[index];
}

const hala_em_asset_pack_contract_t* hala_em_asset_pack_contract_find(const char* pack_id)
{
    return hala_em_find_asset_pack_contract_in_packet(&hala_em_foundation_packet_data, pack_id);
}

const hala_em_asset_pack_contract_t* hala_em_asset_pack_contract_for_package_kind(
    hala_em_package_kind_t kind)
{
    return hala_em_find_asset_pack_contract_by_kind_in_packet(
        &hala_em_foundation_packet_data,
        kind);
}

int32_t hala_em_stage_deliverable_count(void)
{
    return hala_em_foundation_packet_data.stage_deliverable_count;
}

const hala_em_stage_deliverable_t* hala_em_stage_deliverable_get(int32_t index)
{
    if (index < 0 || index >= hala_em_foundation_packet_data.stage_deliverable_count) {
        return NULL;
    }
    return &hala_em_foundation_packet_data.stage_deliverables[index];
}

const hala_em_stage_deliverable_t* hala_em_stage_deliverable_find(const char* deliverable_id)
{
    int32_t index;

    if (!hala_em_text_present(deliverable_id)) {
        return NULL;
    }
    for (index = 0; index < hala_em_foundation_packet_data.stage_deliverable_count; index++) {
        if (strcmp(hala_em_foundation_packet_data.stage_deliverables[index].deliverable_id,
                   deliverable_id) == 0) {
            return &hala_em_foundation_packet_data.stage_deliverables[index];
        }
    }
    return NULL;
}

int32_t hala_em_template_asset_count(void)
{
    return hala_em_foundation_packet_data.template_asset_count;
}

const hala_em_template_asset_t* hala_em_template_asset_get(int32_t index)
{
    if (index < 0 || index >= hala_em_foundation_packet_data.template_asset_count) {
        return NULL;
    }
    return &hala_em_foundation_packet_data.template_assets[index];
}

const hala_em_template_asset_t* hala_em_template_asset_find(const char* template_id)
{
    int32_t index;

    if (!hala_em_text_present(template_id)) {
        return NULL;
    }
    for (index = 0; index < hala_em_foundation_packet_data.template_asset_count; index++) {
        if (strcmp(hala_em_foundation_packet_data.template_assets[index].template_id, template_id) == 0) {
            return &hala_em_foundation_packet_data.template_assets[index];
        }
    }
    return NULL;
}

const hala_em_template_asset_t* hala_em_template_asset_for_scenario(
    hala_em_scenario_t scenario)
{
    if (scenario == HALA_EM_SCENARIO_TEACHING_SAMPLE ||
        scenario == HALA_EM_SCENARIO_HARMONIC_BRIDGE) {
        return hala_em_find_template_asset_by_scenario_in_packet(
            &hala_em_foundation_packet_data,
            scenario);
    }
    return NULL;
}

int32_t hala_em_acceptance_case_desc_count(void)
{
    return hala_em_foundation_packet_data.acceptance_case_count;
}

const hala_em_acceptance_case_desc_t* hala_em_acceptance_case_desc_get(int32_t index)
{
    if (index < 0 || index >= hala_em_foundation_packet_data.acceptance_case_count) {
        return NULL;
    }
    return &hala_em_foundation_packet_data.acceptance_cases[index];
}

const hala_em_acceptance_case_desc_t* hala_em_acceptance_case_desc_find(const char* case_id)
{
    int32_t index;

    if (!hala_em_text_present(case_id)) {
        return NULL;
    }
    for (index = 0; index < hala_em_foundation_packet_data.acceptance_case_count; index++) {
        if (strcmp(hala_em_foundation_packet_data.acceptance_cases[index].case_id, case_id) == 0) {
            return &hala_em_foundation_packet_data.acceptance_cases[index];
        }
    }
    return NULL;
}

const hala_em_acceptance_case_desc_t* hala_em_acceptance_case_desc_for_scenario(
    hala_em_scenario_t scenario)
{
    if (scenario == HALA_EM_SCENARIO_TEACHING_SAMPLE ||
        scenario == HALA_EM_SCENARIO_HARMONIC_BRIDGE) {
        return hala_em_find_acceptance_case_desc_by_scenario_in_packet(
            &hala_em_foundation_packet_data,
            scenario);
    }
    return NULL;
}

int32_t hala_em_integration_route_count(void)
{
    return hala_em_foundation_packet_data.integration_route_count;
}

const hala_em_integration_route_t* hala_em_integration_route_get(int32_t index)
{
    if (index < 0 || index >= hala_em_foundation_packet_data.integration_route_count) {
        return NULL;
    }
    return &hala_em_foundation_packet_data.integration_routes[index];
}

const hala_em_integration_route_t* hala_em_integration_route_find(const char* entry_id)
{
    int32_t index;

    if (!hala_em_text_present(entry_id)) {
        return NULL;
    }
    for (index = 0; index < hala_em_foundation_packet_data.integration_route_count; index++) {
        if (strcmp(hala_em_foundation_packet_data.integration_routes[index].entry_id, entry_id) == 0) {
            return &hala_em_foundation_packet_data.integration_routes[index];
        }
    }
    return NULL;
}

int32_t hala_em_hardware_lane_count(void)
{
    return hala_em_foundation_packet_data.hardware_lane_count;
}

const hala_em_hardware_lane_t* hala_em_hardware_lane_get(int32_t index)
{
    if (index < 0 || index >= hala_em_foundation_packet_data.hardware_lane_count) {
        return NULL;
    }
    return &hala_em_foundation_packet_data.hardware_lanes[index];
}

const hala_em_hardware_lane_t* hala_em_hardware_lane_find(const char* lane_id)
{
    int32_t index;

    if (!hala_em_text_present(lane_id)) {
        return NULL;
    }
    for (index = 0; index < hala_em_foundation_packet_data.hardware_lane_count; index++) {
        if (strcmp(hala_em_foundation_packet_data.hardware_lanes[index].lane_id, lane_id) == 0) {
            return &hala_em_foundation_packet_data.hardware_lanes[index];
        }
    }
    return NULL;
}

int32_t hala_em_promotion_rule_count(void)
{
    return hala_em_foundation_packet_data.promotion_rule_count;
}

const hala_em_promotion_rule_t* hala_em_promotion_rule_get(int32_t index)
{
    if (index < 0 || index >= hala_em_foundation_packet_data.promotion_rule_count) {
        return NULL;
    }
    return &hala_em_foundation_packet_data.promotion_rules[index];
}

const hala_em_promotion_rule_t* hala_em_promotion_rule_find(const char* rule_id)
{
    int32_t index;

    if (!hala_em_text_present(rule_id)) {
        return NULL;
    }
    for (index = 0; index < hala_em_foundation_packet_data.promotion_rule_count; index++) {
        if (strcmp(hala_em_foundation_packet_data.promotion_rules[index].rule_id, rule_id) == 0) {
            return &hala_em_foundation_packet_data.promotion_rules[index];
        }
    }
    return NULL;
}

const hala_em_foundation_readiness_t* hala_em_foundation_readiness(void)
{
    return hala_em_foundation_packet_data.readiness;
}

hala_em_field_object_t* hala_em_field_object_create(void)
{
    hala_em_field_object_t* object =
        (hala_em_field_object_t*)hala_calloc(1, sizeof(*object));
    if (!object) {
        return NULL;
    }
    hala_em_version_default(&object->version);
    object->capability_state = HALA_EM_CAPABILITY_PUBLIC_FREEZE;
    object->workflow_mask = hala_em_required_workflows;
    object->component_count = 3;
    return object;
}

void hala_em_field_object_destroy(hala_em_field_object_t* object)
{
    if (!object) {
        return;
    }
    if (object->coordinates) {
        hala_array_decref(object->coordinates);
    }
    if (object->values) {
        hala_array_decref(object->values);
    }
    if (object->magnitudes) {
        hala_array_decref(object->magnitudes);
    }
    if (object->connectivity) {
        hala_em_sparse_destroy(object->connectivity);
    }
    hala_free(object);
}

hala_status_t hala_em_field_object_validate(const hala_em_field_object_t* object)
{
    int64_t shape2[2];
    int64_t shape1[1];

    if (!object) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "field object is null");
    }
    if (!hala_em_version_is_default(&object->version)) {
        return hala_em_fail(HALA_EM_STATUS_VERSION_MISMATCH, "field object version mismatch");
    }
    if (!hala_em_phase_valid(object->phase)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "field object phase is invalid");
    }
    if (!hala_em_capability_state_valid(object->capability_state)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "field object capability state is invalid");
    }
    if (!hala_em_text_present(object->object_id) ||
        !hala_em_text_present(object->geometry_asset_id) ||
        !hala_em_text_present(object->material_asset_id) ||
        !hala_em_text_present(object->solver_config_id)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "field object identity is incomplete");
    }
    if (object->sample_count <= 0 || object->component_count <= 0) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "field object size is invalid");
    }
    if (object->component_count != 3) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "field object component count must remain frozen at three");
    }
    if ((object->workflow_mask & hala_em_required_workflows) != hala_em_required_workflows) {
        return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP, "field object workflow mask is incomplete");
    }
    if (object->reference_scale <= 0.0 || !hala_em_is_finite(object->reference_scale)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "field object reference scale is invalid");
    }
    if (!hala_em_frequency_valid(object->phase, object->frequency_hz)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "field object static frequency semantics are invalid");
    }

    shape2[0] = object->sample_count;
    shape2[1] = 3;
    if (!hala_em_array_matches(object->coordinates, 2, shape2, HALA_F64)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "field coordinates are invalid");
    }
    shape2[1] = object->component_count;
    if (!hala_em_array_matches(object->values, 2, shape2, HALA_F64)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "field values are invalid");
    }
    shape1[0] = object->sample_count;
    if (!hala_em_array_matches(object->magnitudes, 1, shape1, HALA_F64)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "field magnitudes are invalid");
    }
    if (!hala_em_array_all_finite_f64(object->coordinates) ||
        !hala_em_array_all_finite_f64(object->values) ||
        !hala_em_array_all_finite_f64(object->magnitudes)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "field object contains non-finite values");
    }
    if (!hala_em_nonnegative_f64_array(object->magnitudes)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "field magnitudes must be non-negative");
    }
    return hala_em_validate_sparse(
        object->connectivity,
        object->sample_count,
        object->sample_count);
}

hala_em_boundary_excitation_table_t* hala_em_boundary_excitation_table_create(void)
{
    hala_em_boundary_excitation_table_t* table =
        (hala_em_boundary_excitation_table_t*)hala_calloc(1, sizeof(*table));
    if (!table) {
        return NULL;
    }
    hala_em_version_default(&table->version);
    table->capability_state = HALA_EM_CAPABILITY_PUBLIC_FREEZE;
    table->workflow_mask =
        hala_em_formal_object_expected_workflow_mask(HALA_EM_OBJECT_BOUNDARY_TABLE);
    return table;
}

void hala_em_boundary_excitation_table_destroy(hala_em_boundary_excitation_table_t* table)
{
    if (!table) {
        return;
    }
    if (table->target_ids) {
        hala_array_decref(table->target_ids);
    }
    if (table->boundary_kinds) {
        hala_array_decref(table->boundary_kinds);
    }
    if (table->amplitudes) {
        hala_array_decref(table->amplitudes);
    }
    if (table->directions) {
        hala_array_decref(table->directions);
    }
    if (table->priorities) {
        hala_array_decref(table->priorities);
    }
    if (table->enabled) {
        hala_array_decref(table->enabled);
    }
    hala_free(table);
}

hala_status_t hala_em_boundary_excitation_table_validate(
    const hala_em_boundary_excitation_table_t* table)
{
    int64_t shape1[1];
    int64_t shape2[2];

    if (!table) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "boundary table is null");
    }
    if (!hala_em_version_is_default(&table->version)) {
        return hala_em_fail(HALA_EM_STATUS_VERSION_MISMATCH, "boundary table version mismatch");
    }
    if (!hala_em_phase_valid(table->phase)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "boundary table phase is invalid");
    }
    if (!hala_em_capability_state_valid(table->capability_state)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "boundary table capability state is invalid");
    }
    if (!hala_em_text_present(table->object_id)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "boundary table identity is incomplete");
    }
    if (table->entry_count <= 0) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "boundary table has no entries");
    }
    if (table->workflow_mask !=
            hala_em_formal_object_expected_workflow_mask(HALA_EM_OBJECT_BOUNDARY_TABLE)) {
        return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP,
                            "boundary table workflow mask must match the frozen formal object contract");
    }

    shape1[0] = table->entry_count;
    shape2[0] = table->entry_count;
    shape2[1] = 2;
    if (!hala_em_array_matches(table->target_ids, 1, shape1, HALA_I64) ||
        !hala_em_array_matches(table->boundary_kinds, 1, shape1, HALA_I32) ||
        !hala_em_array_matches(table->amplitudes, 2, shape2, HALA_F64)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "boundary table scalar arrays are invalid");
    }
    shape2[1] = 3;
    if (!hala_em_array_matches(table->directions, 2, shape2, HALA_F64) ||
        !hala_em_array_matches(table->priorities, 1, shape1, HALA_I32) ||
        !hala_em_array_matches(table->enabled, 1, shape1, HALA_BOOL)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "boundary table vector arrays are invalid");
    }
    if (!hala_em_array_all_finite_f64(table->amplitudes) ||
        !hala_em_array_all_finite_f64(table->directions)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "boundary table contains non-finite values");
    }
    if (!hala_em_i64_nonnegative_array(table->target_ids)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "boundary table target ids are invalid");
    }
    if (!hala_em_boundary_kind_array_valid(table->boundary_kinds, table->phase)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "boundary table kinds are invalid for the current phase");
    }
    if (!hala_em_i32_nonnegative_array(table->priorities)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "boundary table priorities are invalid");
    }
    if (!hala_em_bool_array_valid(table->enabled)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "boundary table enabled flags are invalid");
    }
    return HALA_OK;
}

hala_em_potential_record_t* hala_em_potential_record_create(void)
{
    hala_em_potential_record_t* record =
        (hala_em_potential_record_t*)hala_calloc(1, sizeof(*record));
    if (!record) {
        return NULL;
    }
    hala_em_version_default(&record->version);
    record->capability_state = HALA_EM_CAPABILITY_PUBLIC_FREEZE;
    record->workflow_mask =
        hala_em_formal_object_expected_workflow_mask(HALA_EM_OBJECT_POTENTIAL_RECORD);
    return record;
}

void hala_em_potential_record_destroy(hala_em_potential_record_t* record)
{
    if (!record) {
        return;
    }
    if (record->sample_ids) {
        hala_array_decref(record->sample_ids);
    }
    if (record->scalar_potential) {
        hala_array_decref(record->scalar_potential);
    }
    if (record->vector_potential) {
        hala_array_decref(record->vector_potential);
    }
    if (record->residual_history) {
        hala_array_decref(record->residual_history);
    }
    hala_free(record);
}

hala_status_t hala_em_potential_record_validate(const hala_em_potential_record_t* record)
{
    int64_t shape1[1];
    int64_t shape2[2];

    if (!record) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "potential record is null");
    }
    if (!hala_em_version_is_default(&record->version)) {
        return hala_em_fail(HALA_EM_STATUS_VERSION_MISMATCH, "potential record version mismatch");
    }
    if (!hala_em_phase_valid(record->phase)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "potential record phase is invalid");
    }
    if (!hala_em_capability_state_valid(record->capability_state)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "potential record capability state is invalid");
    }
    if (!hala_em_text_present(record->object_id) ||
        !hala_em_text_present(record->gauge_name)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "potential record identity is incomplete");
    }
    if (record->sample_count <= 0) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "potential record has no samples");
    }
    if (record->workflow_mask !=
            hala_em_formal_object_expected_workflow_mask(HALA_EM_OBJECT_POTENTIAL_RECORD)) {
        return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP,
                            "potential record workflow mask must match the frozen formal object contract");
    }
    if (!hala_em_is_finite(record->stored_energy) || record->stored_energy < 0.0) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "potential record stored energy is invalid");
    }
    if (!hala_em_is_finite(record->max_residual) || record->max_residual < 0.0) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "potential record residual is invalid");
    }
    if (!hala_em_is_finite(record->reference_level)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "potential record reference level is invalid");
    }

    shape1[0] = record->sample_count;
    shape2[0] = record->sample_count;
    shape2[1] = 3;
    if (!hala_em_array_matches(record->sample_ids, 1, shape1, HALA_I64) ||
        !hala_em_array_matches(record->scalar_potential, 1, shape1, HALA_F64) ||
        !hala_em_array_matches(record->vector_potential, 2, shape2, HALA_F64)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "potential record sample arrays are invalid");
    }
    if (!record->residual_history || record->residual_history->dtype != HALA_F64 ||
        record->residual_history->ndim != 1 || record->residual_history->size <= 0) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "potential record residual history is invalid");
    }
    if (!hala_em_array_all_finite_f64(record->scalar_potential) ||
        !hala_em_array_all_finite_f64(record->vector_potential) ||
        !hala_em_array_all_finite_f64(record->residual_history)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "potential record contains non-finite values");
    }
    if (!hala_em_i64_nonnegative_array(record->sample_ids)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "potential record sample ids are invalid");
    }
    if (!hala_em_residual_history_valid(record->residual_history, record->max_residual)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "potential record residual history is invalid");
    }
    return HALA_OK;
}

typedef struct {
    uint64_t bit;
    const char* field_name;
} hala_em_manifest_required_u64_desc_t;

static hala_status_t hala_em_manifest_shape_from_dims(
    const int64_t* dims,
    int32_t dim_count,
    char* buffer,
    size_t buffer_size,
    const char* context)
{
    int32_t i;
    size_t used = 0;
    hala_status_t status;

    if (!dims || dim_count <= 0 || !buffer || buffer_size == 0) {
        return HALA_ERR_INVALID_ARG;
    }
    buffer[0] = '\0';
    for (i = 0; i < dim_count; i++) {
        status = hala_em_buffer_append(
            buffer,
            buffer_size,
            &used,
            "%s%lld",
            i == 0 ? "" : "x",
            (long long)dims[i]);
        if (status != HALA_OK) {
            return hala_em_fail(
                HALA_ERR_INVALID_ARG,
                "%s shape buffer is invalid",
                context ? context : "manifest");
        }
    }
    return HALA_OK;
}

static hala_status_t hala_em_manifest_array_shape(
    const hala_array_t* arr,
    char* buffer,
    size_t buffer_size,
    const char* context)
{
    if (!arr) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_em_manifest_shape_from_dims(arr->shape, arr->ndim, buffer, buffer_size, context);
}

static hala_status_t hala_em_manifest_sparse_shape(
    const hala_sparse_t* sparse,
    char* buffer,
    size_t buffer_size,
    const char* context)
{
    int64_t dims[2];

    if (!sparse) {
        return HALA_ERR_INVALID_ARG;
    }
    dims[0] = sparse->nrows;
    dims[1] = sparse->ncols;
    return hala_em_manifest_shape_from_dims(dims, 2, buffer, buffer_size, context);
}

static int32_t hala_em_bool_array_true_count(const hala_array_t* arr)
{
    const uint8_t* values;
    int32_t count = 0;
    int64_t i;

    if (!arr || arr->dtype != HALA_BOOL || !arr->data) {
        return -1;
    }
    values = (const uint8_t*)arr->data;
    for (i = 0; i < arr->size; i++) {
        if (values[i] != 0u) {
            count++;
        }
    }
    return count;
}

static int32_t hala_em_manifest_double_equal(double lhs, double rhs)
{
    double scale = hala_em_max_d(fabs(lhs), fabs(rhs));
    double tolerance = scale * 1.0e-12 + 1.0e-12;
    return fabs(lhs - rhs) <= tolerance;
}

static hala_status_t hala_em_manifest_line_copy_schema_version(
    const char* line,
    size_t line_len,
    const char* key,
    hala_em_version_t* version,
    const char* context)
{
    char value[HALA_EM_NAME_CAP];
    int major = 0;
    int minor = 0;
    int patch = 0;
    int schema_id = 0;
    char tail = '\0';
    hala_status_t status;

    if (!version) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_em_manifest_line_copy_value(
        line,
        line_len,
        key,
        0,
        value,
        sizeof(value));
    if (status != HALA_OK) {
        return status;
    }
    if (sscanf(value, "%d.%d.%d/%d%c", &major, &minor, &patch, &schema_id, &tail) != 4 ||
        major < 0 || minor < 0 || patch < 0 || schema_id < 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "%s schema is invalid",
            context);
    }
    version->major = (uint16_t)major;
    version->minor = (uint16_t)minor;
    version->patch = (uint16_t)patch;
    version->schema_id = (uint16_t)schema_id;
    return HALA_OK;
}

static hala_status_t hala_em_manifest_line_copy_stage_name(
    const char* line,
    size_t line_len,
    const char* key,
    hala_em_stage_t* stage,
    const char* context)
{
    char value[HALA_EM_NAME_CAP];
    hala_status_t status;

    if (!stage) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_em_manifest_line_copy_value(
        line,
        line_len,
        key,
        0,
        value,
        sizeof(value));
    if (status != HALA_OK) {
        return status;
    }
    if (!hala_em_stage_from_name(value, stage)) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "%s stage is invalid", context);
    }
    return HALA_OK;
}

static hala_status_t hala_em_manifest_line_copy_phase_name(
    const char* line,
    size_t line_len,
    const char* key,
    hala_em_phase_t* phase,
    const char* context)
{
    char value[HALA_EM_NAME_CAP];
    hala_status_t status;

    if (!phase) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_em_manifest_line_copy_value(
        line,
        line_len,
        key,
        0,
        value,
        sizeof(value));
    if (status != HALA_OK) {
        return status;
    }
    if (!hala_em_phase_from_name(value, phase)) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "%s phase is invalid", context);
    }
    return HALA_OK;
}

static hala_status_t hala_em_manifest_line_copy_capability_state_name(
    const char* line,
    size_t line_len,
    const char* key,
    hala_em_capability_state_t* state,
    const char* context)
{
    char value[HALA_EM_NAME_CAP];
    hala_status_t status;

    if (!state) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_em_manifest_line_copy_value(
        line,
        line_len,
        key,
        0,
        value,
        sizeof(value));
    if (status != HALA_OK) {
        return status;
    }
    if (!hala_em_capability_state_from_name(value, state)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "%s capability_state is invalid",
            context);
    }
    return HALA_OK;
}

static hala_status_t hala_em_manifest_required_fields_validate(
    uint64_t flags,
    const hala_em_manifest_required_u64_desc_t* required_descs,
    size_t required_count,
    const char* context)
{
    char missing[HALA_EM_REPORT_CAP];
    size_t i;

    if (!required_descs || !context) {
        return HALA_ERR_INVALID_ARG;
    }
    missing[0] = '\0';
    for (i = 0; i < required_count; i++) {
        if ((flags & required_descs[i].bit) == 0u) {
            hala_em_append_token(missing, sizeof(missing), required_descs[i].field_name);
        }
    }
    if (missing[0] != '\0') {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "%s is missing required fields: %s",
            context,
            missing);
    }
    return HALA_OK;
}

#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_FIELD_MANIFEST_ID (1ull << 0)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_PACKET_ID (1ull << 1)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_STAGE (1ull << 2)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_SEMANTIC_ID (1ull << 3)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_FIELD_OBJECT (1ull << 4)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_ASSET_PATH (1ull << 5)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_PHASE (1ull << 6)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_SCHEMA (1ull << 7)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_CAPABILITY_STATE (1ull << 8)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_WORKFLOW_MASK (1ull << 9)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_WORKFLOW_NAMES (1ull << 10)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_SAMPLE_COUNT (1ull << 11)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_COMPONENT_COUNT (1ull << 12)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_REFERENCE_SCALE (1ull << 13)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_FREQUENCY_HZ (1ull << 14)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_GEOMETRY_ASSET_ID (1ull << 15)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_MATERIAL_ASSET_ID (1ull << 16)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_SOLVER_CONFIG_ID (1ull << 17)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_COORDINATES_SHAPE (1ull << 18)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_VALUES_SHAPE (1ull << 19)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_MAGNITUDES_SHAPE (1ull << 20)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_CONNECTIVITY_SHAPE (1ull << 21)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_CONNECTIVITY_NNZ (1ull << 22)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_TOTAL_CONTAINER_BYTES (1ull << 23)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_PRIMARY_PACK (1ull << 24)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_REGRESSION_PACK (1ull << 25)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_PROJECT_ROUTE (1ull << 26)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_PROJECT_TARGET (1ull << 27)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_PROJECT_ASSET_PATH (1ull << 28)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_ACCEPTANCE_GATES (1ull << 29)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_SHARED_FOUNDATION_CONTRACT (1ull << 30)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_WRITEBACK_TARGET (1ull << 31)
#define HALA_EM_FIELD_OBJECT_MANIFEST_HAS_REFERENCE_PROFILE (1ull << 32)

static uint64_t hala_em_field_object_manifest_required_bits(
    const char* line,
    size_t line_len)
{
    uint64_t flags = 0u;

    if (hala_em_manifest_line_has_key_value(line, line_len, "field_manifest_id")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_FIELD_MANIFEST_ID;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "packet_id")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_PACKET_ID;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "stage")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_STAGE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "semantic_id")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_SEMANTIC_ID;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "field_object")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_FIELD_OBJECT;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "asset_path")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_ASSET_PATH;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "phase")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_PHASE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "schema")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_SCHEMA;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "capability_state")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_CAPABILITY_STATE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workflow_mask")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_WORKFLOW_MASK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workflow_names")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_WORKFLOW_NAMES;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "sample_count")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_SAMPLE_COUNT;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "component_count")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_COMPONENT_COUNT;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "reference_scale")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_REFERENCE_SCALE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "frequency_hz")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_FREQUENCY_HZ;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "geometry_asset_id")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_GEOMETRY_ASSET_ID;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "material_asset_id")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_MATERIAL_ASSET_ID;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "solver_config_id")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_SOLVER_CONFIG_ID;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "coordinates_shape")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_COORDINATES_SHAPE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "values_shape")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_VALUES_SHAPE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "magnitudes_shape")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_MAGNITUDES_SHAPE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "connectivity_shape")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_CONNECTIVITY_SHAPE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "connectivity_nnz")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_CONNECTIVITY_NNZ;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "total_container_bytes")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_TOTAL_CONTAINER_BYTES;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "primary_pack")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_PRIMARY_PACK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "regression_pack")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_REGRESSION_PACK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "project_route")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_PROJECT_ROUTE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "project_target")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_PROJECT_TARGET;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "project_asset_path")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_PROJECT_ASSET_PATH;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_gates")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_ACCEPTANCE_GATES;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "shared_foundation_contract")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_SHARED_FOUNDATION_CONTRACT;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "writeback_target")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_WRITEBACK_TARGET;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "reference_profile")) {
        flags |= HALA_EM_FIELD_OBJECT_MANIFEST_HAS_REFERENCE_PROFILE;
    }
    return flags;
}

static hala_status_t hala_em_field_object_manifest_required_validate(uint64_t flags)
{
    static const hala_em_manifest_required_u64_desc_t required_descs[] = {
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_FIELD_MANIFEST_ID, "field_manifest_id" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_PACKET_ID, "packet_id" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_STAGE, "stage" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_SEMANTIC_ID, "semantic_id" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_FIELD_OBJECT, "field_object" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_ASSET_PATH, "asset_path" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_PHASE, "phase" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_SCHEMA, "schema" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_CAPABILITY_STATE, "capability_state" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_WORKFLOW_MASK, "workflow_mask" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_WORKFLOW_NAMES, "workflow_names" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_SAMPLE_COUNT, "sample_count" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_COMPONENT_COUNT, "component_count" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_REFERENCE_SCALE, "reference_scale" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_FREQUENCY_HZ, "frequency_hz" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_GEOMETRY_ASSET_ID, "geometry_asset_id" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_MATERIAL_ASSET_ID, "material_asset_id" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_SOLVER_CONFIG_ID, "solver_config_id" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_COORDINATES_SHAPE, "coordinates_shape" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_VALUES_SHAPE, "values_shape" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_MAGNITUDES_SHAPE, "magnitudes_shape" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_CONNECTIVITY_SHAPE, "connectivity_shape" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_CONNECTIVITY_NNZ, "connectivity_nnz" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_TOTAL_CONTAINER_BYTES, "total_container_bytes" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_PRIMARY_PACK, "primary_pack" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_REGRESSION_PACK, "regression_pack" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_PROJECT_ROUTE, "project_route" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_PROJECT_TARGET, "project_target" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_PROJECT_ASSET_PATH, "project_asset_path" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_ACCEPTANCE_GATES, "acceptance_gates" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_SHARED_FOUNDATION_CONTRACT, "shared_foundation_contract" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_WRITEBACK_TARGET, "writeback_target" },
        { HALA_EM_FIELD_OBJECT_MANIFEST_HAS_REFERENCE_PROFILE, "reference_profile" }
    };

    return hala_em_manifest_required_fields_validate(
        flags,
        required_descs,
        HALA_EM_COUNT_OF(required_descs),
        "field object manifest");
}

static hala_status_t hala_em_field_object_manifest_summary_apply_line(
    hala_em_field_object_manifest_summary_t* summary,
    const char* line,
    size_t line_len)
{
    if (!summary || !line) {
        return HALA_ERR_INVALID_ARG;
    }

    if (hala_em_manifest_line_has_key_value(line, line_len, "field_manifest_id")) {
        return hala_em_manifest_line_copy_value(line, line_len, "field_manifest_id", 0,
                                                summary->field_manifest_id,
                                                sizeof(summary->field_manifest_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "packet_id")) {
        return hala_em_manifest_line_copy_value(line, line_len, "packet_id", 0,
                                                summary->packet_id,
                                                sizeof(summary->packet_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "stage")) {
        return hala_em_manifest_line_copy_stage_name(
            line, line_len, "stage", &summary->stage, "field object manifest");
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "semantic_id")) {
        return hala_em_manifest_line_copy_value(line, line_len, "semantic_id", 0,
                                                summary->semantic_id,
                                                sizeof(summary->semantic_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "field_object")) {
        return hala_em_manifest_line_copy_value(line, line_len, "field_object", 0,
                                                summary->field_object,
                                                sizeof(summary->field_object));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "asset_path")) {
        return hala_em_manifest_line_copy_value(line, line_len, "asset_path", 0,
                                                summary->asset_path,
                                                sizeof(summary->asset_path));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "phase")) {
        return hala_em_manifest_line_copy_phase_name(
            line, line_len, "phase", &summary->phase, "field object manifest");
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "schema")) {
        return hala_em_manifest_line_copy_schema_version(
            line, line_len, "schema", &summary->version, "field object manifest");
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "capability_state")) {
        return hala_em_manifest_line_copy_capability_state_name(
            line,
            line_len,
            "capability_state",
            &summary->capability_state,
            "field object manifest");
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workflow_mask")) {
        return hala_em_manifest_line_copy_hex_u32(
            line, line_len, "workflow_mask", &summary->workflow_mask);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workflow_names")) {
        return hala_em_manifest_line_copy_value(line, line_len, "workflow_names", 0,
                                                summary->workflow_names,
                                                sizeof(summary->workflow_names));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "sample_count")) {
        return hala_em_manifest_line_copy_int32(
            line, line_len, "sample_count", &summary->sample_count);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "component_count")) {
        return hala_em_manifest_line_copy_int32(
            line, line_len, "component_count", &summary->component_count);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "reference_scale")) {
        return hala_em_manifest_line_copy_double(
            line, line_len, "reference_scale", &summary->reference_scale);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "frequency_hz")) {
        return hala_em_manifest_line_copy_double(
            line, line_len, "frequency_hz", &summary->frequency_hz);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "geometry_asset_id")) {
        return hala_em_manifest_line_copy_value(line, line_len, "geometry_asset_id", 0,
                                                summary->geometry_asset_id,
                                                sizeof(summary->geometry_asset_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "material_asset_id")) {
        return hala_em_manifest_line_copy_value(line, line_len, "material_asset_id", 0,
                                                summary->material_asset_id,
                                                sizeof(summary->material_asset_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "solver_config_id")) {
        return hala_em_manifest_line_copy_value(line, line_len, "solver_config_id", 0,
                                                summary->solver_config_id,
                                                sizeof(summary->solver_config_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "coordinates_shape")) {
        return hala_em_manifest_line_copy_value(line, line_len, "coordinates_shape", 0,
                                                summary->coordinates_shape,
                                                sizeof(summary->coordinates_shape));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "values_shape")) {
        return hala_em_manifest_line_copy_value(line, line_len, "values_shape", 0,
                                                summary->values_shape,
                                                sizeof(summary->values_shape));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "magnitudes_shape")) {
        return hala_em_manifest_line_copy_value(line, line_len, "magnitudes_shape", 0,
                                                summary->magnitudes_shape,
                                                sizeof(summary->magnitudes_shape));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "connectivity_shape")) {
        return hala_em_manifest_line_copy_value(line, line_len, "connectivity_shape", 0,
                                                summary->connectivity_shape,
                                                sizeof(summary->connectivity_shape));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "connectivity_nnz")) {
        return hala_em_manifest_line_copy_int32(
            line, line_len, "connectivity_nnz", &summary->connectivity_nnz);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "total_container_bytes")) {
        return hala_em_manifest_line_copy_int64(
            line, line_len, "total_container_bytes", &summary->total_container_bytes);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "primary_pack")) {
        return hala_em_manifest_line_copy_value(line, line_len, "primary_pack", 0,
                                                summary->primary_pack,
                                                sizeof(summary->primary_pack));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "regression_pack")) {
        return hala_em_manifest_line_copy_value(line, line_len, "regression_pack", 0,
                                                summary->regression_pack,
                                                sizeof(summary->regression_pack));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "project_route")) {
        return hala_em_manifest_line_copy_value(line, line_len, "project_route", 0,
                                                summary->project_route,
                                                sizeof(summary->project_route));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "project_target")) {
        return hala_em_manifest_line_copy_value(line, line_len, "project_target", 0,
                                                summary->project_target,
                                                sizeof(summary->project_target));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "project_asset_path")) {
        return hala_em_manifest_line_copy_value(line, line_len, "project_asset_path", 0,
                                                summary->project_asset_path,
                                                sizeof(summary->project_asset_path));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_gates")) {
        return hala_em_manifest_line_copy_value(line, line_len, "acceptance_gates", 0,
                                                summary->acceptance_gates,
                                                sizeof(summary->acceptance_gates));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "shared_foundation_contract")) {
        return hala_em_manifest_line_copy_value(line, line_len,
                                                "shared_foundation_contract", 0,
                                                summary->shared_foundation_contract,
                                                sizeof(summary->shared_foundation_contract));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "writeback_target")) {
        return hala_em_manifest_line_copy_value(line, line_len, "writeback_target", 0,
                                                summary->writeback_target,
                                                sizeof(summary->writeback_target));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "reference_profile")) {
        return hala_em_manifest_line_copy_value(line, line_len, "reference_profile", 0,
                                                summary->reference_profile,
                                                sizeof(summary->reference_profile));
    }
    return HALA_OK;
}

static hala_status_t hala_em_field_object_manifest_summary_validate(
    const hala_em_field_object_manifest_summary_t* summary)
{
    const hala_em_foundation_packet_t* foundation;
    const hala_em_formal_object_contract_t* formal_object;
    const hala_em_object_semantics_contract_t* semantics;
    const hala_em_integration_route_t* project_route;
    char expected[HALA_EM_REPORT_CAP];
    int64_t shape2[2];
    int64_t shape1[1];
    hala_status_t status;

    if (!summary) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_em_foundation_packet_validate();
    if (status != HALA_OK) {
        return status;
    }
    foundation = hala_em_foundation_packet();
    formal_object = hala_em_find_formal_object_contract_in_packet(foundation, "field_object");
    semantics = hala_em_find_object_semantics_in_packet(foundation, "field_object");
    if (!formal_object || !semantics || !hala_em_text_present(semantics->project_route_id)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "field object manifest frozen contracts are incomplete");
    }
    project_route = hala_em_find_integration_route_in_packet(
        foundation,
        semantics->project_route_id);
    if (!project_route) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "field object manifest project route is missing");
    }
    if (strcmp(summary->field_manifest_id, "em.field_object_manifest") != 0 ||
        strcmp(summary->packet_id, foundation->packet_id) != 0 ||
        summary->stage != foundation->stage ||
        strcmp(summary->semantic_id, semantics->semantic_id) != 0 ||
        !hala_em_text_present(summary->field_object) ||
        strcmp(summary->asset_path, formal_object->asset_path) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "field object manifest identity drifted");
    }
    if (!hala_em_version_is_default(&summary->version) ||
        !hala_em_phase_valid(summary->phase) ||
        !hala_em_capability_state_valid(summary->capability_state) ||
        summary->capability_state != formal_object->capability_state) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "field object manifest schema state is invalid");
    }
    if (summary->workflow_mask != formal_object->workflow_mask) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "field object manifest workflow mask drifted");
    }
    hala_em_describe_flags(
        summary->workflow_mask,
        hala_em_workflow_flags,
        HALA_EM_COUNT_OF(hala_em_workflow_flags),
        expected,
        sizeof(expected));
    if (strcmp(summary->workflow_names, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "field object manifest workflow names drifted");
    }
    if (summary->sample_count <= 0 || summary->component_count != 3 ||
        !hala_em_is_finite(summary->reference_scale) || summary->reference_scale <= 0.0 ||
        !hala_em_frequency_valid(summary->phase, summary->frequency_hz) ||
        !hala_em_text_present(summary->geometry_asset_id) ||
        !hala_em_text_present(summary->material_asset_id) ||
        !hala_em_text_present(summary->solver_config_id) ||
        summary->connectivity_nnz < 0 ||
        summary->total_container_bytes <= 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "field object manifest object metrics are invalid");
    }
    shape2[0] = summary->sample_count;
    shape2[1] = 3;
    status = hala_em_manifest_shape_from_dims(shape2, 2, expected, sizeof(expected), "field");
    if (status != HALA_OK || strcmp(summary->coordinates_shape, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "field object manifest coordinates shape drifted");
    }
    if (strcmp(summary->values_shape, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "field object manifest values shape drifted");
    }
    shape1[0] = summary->sample_count;
    status = hala_em_manifest_shape_from_dims(shape1, 1, expected, sizeof(expected), "field");
    if (status != HALA_OK || strcmp(summary->magnitudes_shape, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "field object manifest magnitudes shape drifted");
    }
    shape2[1] = summary->sample_count;
    status = hala_em_manifest_shape_from_dims(shape2, 2, expected, sizeof(expected), "field");
    if (status != HALA_OK || strcmp(summary->connectivity_shape, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "field object manifest connectivity shape drifted");
    }
    if (strcmp(summary->primary_pack, semantics->primary_pack_id) != 0 ||
        strcmp(summary->regression_pack, semantics->regression_pack_id) != 0 ||
        strcmp(summary->project_route, semantics->project_route_id) != 0 ||
        strcmp(summary->project_target, project_route->target_system) != 0 ||
        strcmp(summary->project_asset_path, project_route->asset_path) != 0 ||
        strcmp(summary->acceptance_gates, semantics->acceptance_gate_ids) != 0 ||
        strcmp(summary->shared_foundation_contract,
               semantics->shared_foundation_contract) != 0 ||
        strcmp(summary->writeback_target, semantics->writeback_target) != 0 ||
        strcmp(summary->reference_profile, semantics->reference_profile) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "field object manifest contract alignment drifted");
    }
    return HALA_OK;
}

hala_status_t hala_em_field_object_manifest_format(
    const hala_em_field_object_t* object,
    char* buffer,
    size_t buffer_size)
{
    const hala_em_foundation_packet_t* foundation;
    const hala_em_formal_object_contract_t* formal_object;
    const hala_em_object_semantics_contract_t* semantics;
    const hala_em_integration_route_t* project_route;
    char workflow_names[HALA_EM_REPORT_CAP];
    char coordinates_shape[HALA_EM_NAME_CAP];
    char values_shape[HALA_EM_NAME_CAP];
    char magnitudes_shape[HALA_EM_NAME_CAP];
    char connectivity_shape[HALA_EM_NAME_CAP];
    int64_t total_container_bytes;
    hala_status_t status;
    size_t used = 0;

    if (!buffer || buffer_size == 0) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "field object manifest buffer is invalid");
    }
    buffer[0] = '\0';

    status = hala_em_field_object_validate(object);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_foundation_packet_validate();
    if (status != HALA_OK) {
        return status;
    }
    foundation = hala_em_foundation_packet();
    formal_object = hala_em_find_formal_object_contract_in_packet(foundation, "field_object");
    semantics = hala_em_find_object_semantics_in_packet(foundation, "field_object");
    if (!formal_object || !semantics || !hala_em_text_present(semantics->project_route_id)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "field object manifest frozen contracts are incomplete");
    }
    project_route = hala_em_find_integration_route_in_packet(
        foundation,
        semantics->project_route_id);
    if (!project_route) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "field object manifest project route is missing");
    }

    hala_em_describe_flags(
        object->workflow_mask,
        hala_em_workflow_flags,
        HALA_EM_COUNT_OF(hala_em_workflow_flags),
        workflow_names,
        sizeof(workflow_names));
    status = hala_em_manifest_array_shape(
        object->coordinates, coordinates_shape, sizeof(coordinates_shape), "field");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_manifest_array_shape(
        object->values, values_shape, sizeof(values_shape), "field");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_manifest_array_shape(
        object->magnitudes, magnitudes_shape, sizeof(magnitudes_shape), "field");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_manifest_sparse_shape(
        object->connectivity, connectivity_shape, sizeof(connectivity_shape), "field");
    if (status != HALA_OK) {
        return status;
    }
    total_container_bytes =
        hala_em_array_bytes(object->coordinates) +
        hala_em_array_bytes(object->values) +
        hala_em_array_bytes(object->magnitudes) +
        hala_em_sparse_bytes(object->connectivity);

    return hala_em_buffer_append(
        buffer,
        buffer_size,
        &used,
        "field_manifest_id=em.field_object_manifest\n"
        "packet_id=%s\n"
        "stage=%s\n"
        "semantic_id=%s\n"
        "field_object=%s\n"
        "asset_path=%s\n"
        "phase=%s\n"
        "schema=%u.%u.%u/%u\n"
        "capability_state=%s\n"
        "workflow_mask=0x%08X\n"
        "workflow_names=%s\n"
        "sample_count=%d\n"
        "component_count=%d\n"
        "reference_scale=%.17g\n"
        "frequency_hz=%.17g\n"
        "geometry_asset_id=%s\n"
        "material_asset_id=%s\n"
        "solver_config_id=%s\n"
        "coordinates_shape=%s\n"
        "values_shape=%s\n"
        "magnitudes_shape=%s\n"
        "connectivity_shape=%s\n"
        "connectivity_nnz=%d\n"
        "total_container_bytes=%lld\n"
        "primary_pack=%s\n"
        "regression_pack=%s\n"
        "project_route=%s\n"
        "project_target=%s\n"
        "project_asset_path=%s\n"
        "acceptance_gates=%s\n"
        "shared_foundation_contract=%s\n"
        "writeback_target=%s\n"
        "reference_profile=%s\n",
        foundation->packet_id,
        hala_em_stage_name(foundation->stage),
        semantics->semantic_id,
        object->object_id,
        formal_object->asset_path,
        hala_em_phase_name(object->phase),
        object->version.major,
        object->version.minor,
        object->version.patch,
        object->version.schema_id,
        hala_em_capability_state_name(object->capability_state),
        (unsigned int)object->workflow_mask,
        workflow_names,
        object->sample_count,
        object->component_count,
        object->reference_scale,
        object->frequency_hz,
        object->geometry_asset_id,
        object->material_asset_id,
        object->solver_config_id,
        coordinates_shape,
        values_shape,
        magnitudes_shape,
        connectivity_shape,
        (int)object->connectivity->nnz,
        (long long)total_container_bytes,
        semantics->primary_pack_id,
        semantics->regression_pack_id,
        semantics->project_route_id,
        project_route->target_system,
        project_route->asset_path,
        semantics->acceptance_gate_ids,
        semantics->shared_foundation_contract,
        semantics->writeback_target,
        semantics->reference_profile);
}

hala_status_t hala_em_field_object_manifest_parse(
    const char* manifest,
    hala_em_field_object_manifest_summary_t* summary)
{
    const char* line;
    uint64_t required_flags = 0u;
    hala_status_t status;

    if (!hala_em_text_present(manifest) || !summary) {
        return HALA_ERR_INVALID_ARG;
    }

    memset(summary, 0, sizeof(*summary));
    line = manifest;
    while (*line != '\0') {
        const char* line_end = strchr(line, '\n');
        size_t line_len = line_end ? (size_t)(line_end - line) : strlen(line);

        if (line_len > 0) {
            status = hala_em_field_object_manifest_summary_apply_line(summary, line, line_len);
            if (status != HALA_OK) {
                memset(summary, 0, sizeof(*summary));
                return status;
            }
            required_flags |= hala_em_field_object_manifest_required_bits(line, line_len);
        }
        if (!line_end) {
            break;
        }
        line = line_end + 1;
    }

    status = hala_em_field_object_manifest_required_validate(required_flags);
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
        return status;
    }
    status = hala_em_field_object_manifest_summary_validate(summary);
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
        return status;
    }
    return HALA_OK;
}

hala_status_t hala_em_field_object_manifest_read(
    const hala_em_field_object_t* object,
    hala_em_field_object_manifest_summary_t* summary)
{
    hala_em_field_object_manifest_summary_t parsed;
    char manifest[HALA_EM_MANIFEST_CAP];
    char coordinates_shape[HALA_EM_NAME_CAP];
    char values_shape[HALA_EM_NAME_CAP];
    char magnitudes_shape[HALA_EM_NAME_CAP];
    char connectivity_shape[HALA_EM_NAME_CAP];
    int64_t total_container_bytes;
    hala_status_t status;

    if (!summary) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "field object manifest summary is invalid");
    }

    memset(summary, 0, sizeof(*summary));
    memset(&parsed, 0, sizeof(parsed));

    status = hala_em_field_object_manifest_format(object, manifest, sizeof(manifest));
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_field_object_manifest_parse(manifest, &parsed);
    if (status != HALA_OK) {
        return status;
    }
    if (!object) {
        return hala_em_fail(
            HALA_EM_STATUS_INVALID_OBJECT,
            "field object manifest object is null");
    }
    status = hala_em_manifest_array_shape(
        object->coordinates, coordinates_shape, sizeof(coordinates_shape), "field");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_manifest_array_shape(
        object->values, values_shape, sizeof(values_shape), "field");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_manifest_array_shape(
        object->magnitudes, magnitudes_shape, sizeof(magnitudes_shape), "field");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_manifest_sparse_shape(
        object->connectivity, connectivity_shape, sizeof(connectivity_shape), "field");
    if (status != HALA_OK) {
        return status;
    }
    total_container_bytes =
        hala_em_array_bytes(object->coordinates) +
        hala_em_array_bytes(object->values) +
        hala_em_array_bytes(object->magnitudes) +
        hala_em_sparse_bytes(object->connectivity);

    if (strcmp(parsed.field_object, object->object_id) != 0 ||
        parsed.phase != object->phase ||
        parsed.version.major != object->version.major ||
        parsed.version.minor != object->version.minor ||
        parsed.version.patch != object->version.patch ||
        parsed.version.schema_id != object->version.schema_id ||
        parsed.capability_state != object->capability_state ||
        parsed.workflow_mask != object->workflow_mask ||
        parsed.sample_count != object->sample_count ||
        parsed.component_count != object->component_count ||
        !hala_em_manifest_double_equal(parsed.reference_scale, object->reference_scale) ||
        !hala_em_manifest_double_equal(parsed.frequency_hz, object->frequency_hz) ||
        strcmp(parsed.geometry_asset_id, object->geometry_asset_id) != 0 ||
        strcmp(parsed.material_asset_id, object->material_asset_id) != 0 ||
        strcmp(parsed.solver_config_id, object->solver_config_id) != 0 ||
        strcmp(parsed.coordinates_shape, coordinates_shape) != 0 ||
        strcmp(parsed.values_shape, values_shape) != 0 ||
        strcmp(parsed.magnitudes_shape, magnitudes_shape) != 0 ||
        strcmp(parsed.connectivity_shape, connectivity_shape) != 0 ||
        parsed.connectivity_nnz != (int32_t)object->connectivity->nnz ||
        parsed.total_container_bytes != total_container_bytes) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "field object manifest drifted from the object fields");
    }

    *summary = parsed;
    return HALA_OK;
}

static hala_status_t hala_em_formal_object_manifest_binding_resolve_from_object_id(
    const char* object_id,
    hala_em_formal_object_manifest_binding_t* binding)
{
    const hala_em_foundation_packet_t* packet;

    if (!binding) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "formal object manifest binding is invalid");
    }

    memset(binding, 0, sizeof(*binding));
    if (!hala_em_text_present(object_id)) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "formal object manifest object_id is invalid");
    }

    packet = hala_em_foundation_packet();
    binding->formal_object = hala_em_find_formal_object_contract_in_packet(packet, object_id);
    binding->semantics = hala_em_find_object_semantics_in_packet(packet, object_id);
    if (!binding->formal_object || !binding->semantics) {
        memset(binding, 0, sizeof(*binding));
        return hala_em_fail(
            HALA_EM_STATUS_DELIVERABLE_GAP,
            "formal object manifest binding is missing frozen descriptor coverage");
    }

    binding->primary_pack = hala_em_find_asset_pack_contract_in_packet(
        packet,
        binding->semantics->primary_pack_id);
    binding->regression_pack = hala_em_find_asset_pack_contract_in_packet(
        packet,
        binding->semantics->regression_pack_id);
    if (!binding->primary_pack || !binding->regression_pack) {
        memset(binding, 0, sizeof(*binding));
        return hala_em_fail(
            HALA_EM_STATUS_DELIVERABLE_GAP,
            "formal object manifest binding is missing frozen asset pack coverage");
    }

    if (hala_em_text_present(binding->semantics->workspace_route_id)) {
        binding->workspace_route = hala_em_find_integration_route_in_packet(
            packet,
            binding->semantics->workspace_route_id);
        if (!binding->workspace_route) {
            memset(binding, 0, sizeof(*binding));
            return hala_em_fail(
                HALA_EM_STATUS_INTEGRATION_GAP,
                "formal object manifest binding is missing a frozen workspace route");
        }
    }
    if (hala_em_text_present(binding->semantics->scheduler_route_id)) {
        binding->scheduler_route = hala_em_find_integration_route_in_packet(
            packet,
            binding->semantics->scheduler_route_id);
        if (!binding->scheduler_route) {
            memset(binding, 0, sizeof(*binding));
            return hala_em_fail(
                HALA_EM_STATUS_INTEGRATION_GAP,
                "formal object manifest binding is missing a frozen scheduler route");
        }
    }
    if (hala_em_text_present(binding->semantics->project_route_id)) {
        binding->project_route = hala_em_find_integration_route_in_packet(
            packet,
            binding->semantics->project_route_id);
        if (!binding->project_route) {
            memset(binding, 0, sizeof(*binding));
            return hala_em_fail(
                HALA_EM_STATUS_INTEGRATION_GAP,
                "formal object manifest binding is missing a frozen project route");
        }
    }

    return HALA_OK;
}

hala_status_t hala_em_field_object_manifest_binding_resolve(
    const hala_em_field_object_manifest_summary_t* summary,
    hala_em_formal_object_manifest_binding_t* binding)
{
    hala_status_t status;

    if (!binding) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "field object manifest binding is invalid");
    }

    memset(binding, 0, sizeof(*binding));
    if (!summary) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "field object manifest binding summary is invalid");
    }

    status = hala_em_field_object_manifest_summary_validate(summary);
    if (status != HALA_OK) {
        return status;
    }
    return hala_em_formal_object_manifest_binding_resolve_from_object_id(
        "field_object",
        binding);
}

#define HALA_EM_BOUNDARY_MANIFEST_HAS_BOUNDARY_MANIFEST_ID (1ull << 0)
#define HALA_EM_BOUNDARY_MANIFEST_HAS_PACKET_ID (1ull << 1)
#define HALA_EM_BOUNDARY_MANIFEST_HAS_STAGE (1ull << 2)
#define HALA_EM_BOUNDARY_MANIFEST_HAS_SEMANTIC_ID (1ull << 3)
#define HALA_EM_BOUNDARY_MANIFEST_HAS_BOUNDARY_TABLE (1ull << 4)
#define HALA_EM_BOUNDARY_MANIFEST_HAS_ASSET_PATH (1ull << 5)
#define HALA_EM_BOUNDARY_MANIFEST_HAS_PHASE (1ull << 6)
#define HALA_EM_BOUNDARY_MANIFEST_HAS_SCHEMA (1ull << 7)
#define HALA_EM_BOUNDARY_MANIFEST_HAS_CAPABILITY_STATE (1ull << 8)
#define HALA_EM_BOUNDARY_MANIFEST_HAS_WORKFLOW_MASK (1ull << 9)
#define HALA_EM_BOUNDARY_MANIFEST_HAS_WORKFLOW_NAMES (1ull << 10)
#define HALA_EM_BOUNDARY_MANIFEST_HAS_ENTRY_COUNT (1ull << 11)
#define HALA_EM_BOUNDARY_MANIFEST_HAS_ACTIVE_ENTRY_COUNT (1ull << 12)
#define HALA_EM_BOUNDARY_MANIFEST_HAS_TARGET_IDS_SHAPE (1ull << 13)
#define HALA_EM_BOUNDARY_MANIFEST_HAS_BOUNDARY_KINDS_SHAPE (1ull << 14)
#define HALA_EM_BOUNDARY_MANIFEST_HAS_AMPLITUDES_SHAPE (1ull << 15)
#define HALA_EM_BOUNDARY_MANIFEST_HAS_DIRECTIONS_SHAPE (1ull << 16)
#define HALA_EM_BOUNDARY_MANIFEST_HAS_PRIORITIES_SHAPE (1ull << 17)
#define HALA_EM_BOUNDARY_MANIFEST_HAS_ENABLED_SHAPE (1ull << 18)
#define HALA_EM_BOUNDARY_MANIFEST_HAS_TOTAL_CONTAINER_BYTES (1ull << 19)
#define HALA_EM_BOUNDARY_MANIFEST_HAS_PRIMARY_PACK (1ull << 20)
#define HALA_EM_BOUNDARY_MANIFEST_HAS_REGRESSION_PACK (1ull << 21)
#define HALA_EM_BOUNDARY_MANIFEST_HAS_ACCEPTANCE_GATES (1ull << 22)
#define HALA_EM_BOUNDARY_MANIFEST_HAS_SHARED_FOUNDATION_CONTRACT (1ull << 23)
#define HALA_EM_BOUNDARY_MANIFEST_HAS_WRITEBACK_TARGET (1ull << 24)
#define HALA_EM_BOUNDARY_MANIFEST_HAS_REFERENCE_PROFILE (1ull << 25)

static uint64_t hala_em_boundary_excitation_table_manifest_required_bits(
    const char* line,
    size_t line_len)
{
    uint64_t flags = 0u;

    if (hala_em_manifest_line_has_key_value(line, line_len, "boundary_manifest_id")) {
        flags |= HALA_EM_BOUNDARY_MANIFEST_HAS_BOUNDARY_MANIFEST_ID;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "packet_id")) {
        flags |= HALA_EM_BOUNDARY_MANIFEST_HAS_PACKET_ID;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "stage")) {
        flags |= HALA_EM_BOUNDARY_MANIFEST_HAS_STAGE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "semantic_id")) {
        flags |= HALA_EM_BOUNDARY_MANIFEST_HAS_SEMANTIC_ID;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "boundary_table")) {
        flags |= HALA_EM_BOUNDARY_MANIFEST_HAS_BOUNDARY_TABLE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "asset_path")) {
        flags |= HALA_EM_BOUNDARY_MANIFEST_HAS_ASSET_PATH;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "phase")) {
        flags |= HALA_EM_BOUNDARY_MANIFEST_HAS_PHASE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "schema")) {
        flags |= HALA_EM_BOUNDARY_MANIFEST_HAS_SCHEMA;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "capability_state")) {
        flags |= HALA_EM_BOUNDARY_MANIFEST_HAS_CAPABILITY_STATE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workflow_mask")) {
        flags |= HALA_EM_BOUNDARY_MANIFEST_HAS_WORKFLOW_MASK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workflow_names")) {
        flags |= HALA_EM_BOUNDARY_MANIFEST_HAS_WORKFLOW_NAMES;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "entry_count")) {
        flags |= HALA_EM_BOUNDARY_MANIFEST_HAS_ENTRY_COUNT;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "active_entry_count")) {
        flags |= HALA_EM_BOUNDARY_MANIFEST_HAS_ACTIVE_ENTRY_COUNT;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "target_ids_shape")) {
        flags |= HALA_EM_BOUNDARY_MANIFEST_HAS_TARGET_IDS_SHAPE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "boundary_kinds_shape")) {
        flags |= HALA_EM_BOUNDARY_MANIFEST_HAS_BOUNDARY_KINDS_SHAPE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "amplitudes_shape")) {
        flags |= HALA_EM_BOUNDARY_MANIFEST_HAS_AMPLITUDES_SHAPE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "directions_shape")) {
        flags |= HALA_EM_BOUNDARY_MANIFEST_HAS_DIRECTIONS_SHAPE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "priorities_shape")) {
        flags |= HALA_EM_BOUNDARY_MANIFEST_HAS_PRIORITIES_SHAPE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "enabled_shape")) {
        flags |= HALA_EM_BOUNDARY_MANIFEST_HAS_ENABLED_SHAPE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "total_container_bytes")) {
        flags |= HALA_EM_BOUNDARY_MANIFEST_HAS_TOTAL_CONTAINER_BYTES;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "primary_pack")) {
        flags |= HALA_EM_BOUNDARY_MANIFEST_HAS_PRIMARY_PACK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "regression_pack")) {
        flags |= HALA_EM_BOUNDARY_MANIFEST_HAS_REGRESSION_PACK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_gates")) {
        flags |= HALA_EM_BOUNDARY_MANIFEST_HAS_ACCEPTANCE_GATES;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "shared_foundation_contract")) {
        flags |= HALA_EM_BOUNDARY_MANIFEST_HAS_SHARED_FOUNDATION_CONTRACT;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "writeback_target")) {
        flags |= HALA_EM_BOUNDARY_MANIFEST_HAS_WRITEBACK_TARGET;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "reference_profile")) {
        flags |= HALA_EM_BOUNDARY_MANIFEST_HAS_REFERENCE_PROFILE;
    }
    return flags;
}

static hala_status_t hala_em_boundary_excitation_table_manifest_required_validate(
    uint64_t flags)
{
    static const hala_em_manifest_required_u64_desc_t required_descs[] = {
        { HALA_EM_BOUNDARY_MANIFEST_HAS_BOUNDARY_MANIFEST_ID, "boundary_manifest_id" },
        { HALA_EM_BOUNDARY_MANIFEST_HAS_PACKET_ID, "packet_id" },
        { HALA_EM_BOUNDARY_MANIFEST_HAS_STAGE, "stage" },
        { HALA_EM_BOUNDARY_MANIFEST_HAS_SEMANTIC_ID, "semantic_id" },
        { HALA_EM_BOUNDARY_MANIFEST_HAS_BOUNDARY_TABLE, "boundary_table" },
        { HALA_EM_BOUNDARY_MANIFEST_HAS_ASSET_PATH, "asset_path" },
        { HALA_EM_BOUNDARY_MANIFEST_HAS_PHASE, "phase" },
        { HALA_EM_BOUNDARY_MANIFEST_HAS_SCHEMA, "schema" },
        { HALA_EM_BOUNDARY_MANIFEST_HAS_CAPABILITY_STATE, "capability_state" },
        { HALA_EM_BOUNDARY_MANIFEST_HAS_WORKFLOW_MASK, "workflow_mask" },
        { HALA_EM_BOUNDARY_MANIFEST_HAS_WORKFLOW_NAMES, "workflow_names" },
        { HALA_EM_BOUNDARY_MANIFEST_HAS_ENTRY_COUNT, "entry_count" },
        { HALA_EM_BOUNDARY_MANIFEST_HAS_ACTIVE_ENTRY_COUNT, "active_entry_count" },
        { HALA_EM_BOUNDARY_MANIFEST_HAS_TARGET_IDS_SHAPE, "target_ids_shape" },
        { HALA_EM_BOUNDARY_MANIFEST_HAS_BOUNDARY_KINDS_SHAPE, "boundary_kinds_shape" },
        { HALA_EM_BOUNDARY_MANIFEST_HAS_AMPLITUDES_SHAPE, "amplitudes_shape" },
        { HALA_EM_BOUNDARY_MANIFEST_HAS_DIRECTIONS_SHAPE, "directions_shape" },
        { HALA_EM_BOUNDARY_MANIFEST_HAS_PRIORITIES_SHAPE, "priorities_shape" },
        { HALA_EM_BOUNDARY_MANIFEST_HAS_ENABLED_SHAPE, "enabled_shape" },
        { HALA_EM_BOUNDARY_MANIFEST_HAS_TOTAL_CONTAINER_BYTES, "total_container_bytes" },
        { HALA_EM_BOUNDARY_MANIFEST_HAS_PRIMARY_PACK, "primary_pack" },
        { HALA_EM_BOUNDARY_MANIFEST_HAS_REGRESSION_PACK, "regression_pack" },
        { HALA_EM_BOUNDARY_MANIFEST_HAS_ACCEPTANCE_GATES, "acceptance_gates" },
        { HALA_EM_BOUNDARY_MANIFEST_HAS_SHARED_FOUNDATION_CONTRACT, "shared_foundation_contract" },
        { HALA_EM_BOUNDARY_MANIFEST_HAS_WRITEBACK_TARGET, "writeback_target" },
        { HALA_EM_BOUNDARY_MANIFEST_HAS_REFERENCE_PROFILE, "reference_profile" }
    };

    return hala_em_manifest_required_fields_validate(
        flags,
        required_descs,
        HALA_EM_COUNT_OF(required_descs),
        "boundary excitation table manifest");
}

static hala_status_t hala_em_boundary_excitation_table_manifest_summary_apply_line(
    hala_em_boundary_excitation_table_manifest_summary_t* summary,
    const char* line,
    size_t line_len)
{
    if (!summary || !line) {
        return HALA_ERR_INVALID_ARG;
    }

    if (hala_em_manifest_line_has_key_value(line, line_len, "boundary_manifest_id")) {
        return hala_em_manifest_line_copy_value(line, line_len, "boundary_manifest_id", 0,
                                                summary->boundary_manifest_id,
                                                sizeof(summary->boundary_manifest_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "packet_id")) {
        return hala_em_manifest_line_copy_value(line, line_len, "packet_id", 0,
                                                summary->packet_id,
                                                sizeof(summary->packet_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "stage")) {
        return hala_em_manifest_line_copy_stage_name(
            line, line_len, "stage", &summary->stage, "boundary manifest");
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "semantic_id")) {
        return hala_em_manifest_line_copy_value(line, line_len, "semantic_id", 0,
                                                summary->semantic_id,
                                                sizeof(summary->semantic_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "boundary_table")) {
        return hala_em_manifest_line_copy_value(line, line_len, "boundary_table", 0,
                                                summary->boundary_table,
                                                sizeof(summary->boundary_table));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "asset_path")) {
        return hala_em_manifest_line_copy_value(line, line_len, "asset_path", 0,
                                                summary->asset_path,
                                                sizeof(summary->asset_path));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "phase")) {
        return hala_em_manifest_line_copy_phase_name(
            line, line_len, "phase", &summary->phase, "boundary manifest");
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "schema")) {
        return hala_em_manifest_line_copy_schema_version(
            line, line_len, "schema", &summary->version, "boundary manifest");
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "capability_state")) {
        return hala_em_manifest_line_copy_capability_state_name(
            line,
            line_len,
            "capability_state",
            &summary->capability_state,
            "boundary manifest");
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workflow_mask")) {
        return hala_em_manifest_line_copy_hex_u32(
            line, line_len, "workflow_mask", &summary->workflow_mask);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workflow_names")) {
        return hala_em_manifest_line_copy_value(line, line_len, "workflow_names", 0,
                                                summary->workflow_names,
                                                sizeof(summary->workflow_names));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "entry_count")) {
        return hala_em_manifest_line_copy_int32(
            line, line_len, "entry_count", &summary->entry_count);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "active_entry_count")) {
        return hala_em_manifest_line_copy_int32(
            line, line_len, "active_entry_count", &summary->active_entry_count);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "target_ids_shape")) {
        return hala_em_manifest_line_copy_value(line, line_len, "target_ids_shape", 0,
                                                summary->target_ids_shape,
                                                sizeof(summary->target_ids_shape));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "boundary_kinds_shape")) {
        return hala_em_manifest_line_copy_value(line, line_len, "boundary_kinds_shape", 0,
                                                summary->boundary_kinds_shape,
                                                sizeof(summary->boundary_kinds_shape));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "amplitudes_shape")) {
        return hala_em_manifest_line_copy_value(line, line_len, "amplitudes_shape", 0,
                                                summary->amplitudes_shape,
                                                sizeof(summary->amplitudes_shape));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "directions_shape")) {
        return hala_em_manifest_line_copy_value(line, line_len, "directions_shape", 0,
                                                summary->directions_shape,
                                                sizeof(summary->directions_shape));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "priorities_shape")) {
        return hala_em_manifest_line_copy_value(line, line_len, "priorities_shape", 0,
                                                summary->priorities_shape,
                                                sizeof(summary->priorities_shape));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "enabled_shape")) {
        return hala_em_manifest_line_copy_value(line, line_len, "enabled_shape", 0,
                                                summary->enabled_shape,
                                                sizeof(summary->enabled_shape));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "total_container_bytes")) {
        return hala_em_manifest_line_copy_int64(
            line, line_len, "total_container_bytes", &summary->total_container_bytes);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "primary_pack")) {
        return hala_em_manifest_line_copy_value(line, line_len, "primary_pack", 0,
                                                summary->primary_pack,
                                                sizeof(summary->primary_pack));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "regression_pack")) {
        return hala_em_manifest_line_copy_value(line, line_len, "regression_pack", 0,
                                                summary->regression_pack,
                                                sizeof(summary->regression_pack));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_gates")) {
        return hala_em_manifest_line_copy_value(line, line_len, "acceptance_gates", 0,
                                                summary->acceptance_gates,
                                                sizeof(summary->acceptance_gates));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "shared_foundation_contract")) {
        return hala_em_manifest_line_copy_value(line, line_len,
                                                "shared_foundation_contract", 0,
                                                summary->shared_foundation_contract,
                                                sizeof(summary->shared_foundation_contract));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "writeback_target")) {
        return hala_em_manifest_line_copy_value(line, line_len, "writeback_target", 0,
                                                summary->writeback_target,
                                                sizeof(summary->writeback_target));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "reference_profile")) {
        return hala_em_manifest_line_copy_value(line, line_len, "reference_profile", 0,
                                                summary->reference_profile,
                                                sizeof(summary->reference_profile));
    }
    return HALA_OK;
}

static hala_status_t hala_em_boundary_excitation_table_manifest_summary_validate(
    const hala_em_boundary_excitation_table_manifest_summary_t* summary)
{
    const hala_em_foundation_packet_t* foundation;
    const hala_em_formal_object_contract_t* formal_object;
    const hala_em_object_semantics_contract_t* semantics;
    char expected[HALA_EM_REPORT_CAP];
    int64_t shape1[1];
    int64_t shape2[2];
    hala_status_t status;

    if (!summary) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_em_foundation_packet_validate();
    if (status != HALA_OK) {
        return status;
    }
    foundation = hala_em_foundation_packet();
    formal_object = hala_em_find_formal_object_contract_in_packet(
        foundation,
        "boundary_excitation_table");
    semantics = hala_em_find_object_semantics_in_packet(
        foundation,
        "boundary_excitation_table");
    if (!formal_object || !semantics) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "boundary manifest frozen contracts are incomplete");
    }
    if (strcmp(summary->boundary_manifest_id, "em.boundary_excitation_table_manifest") != 0 ||
        strcmp(summary->packet_id, foundation->packet_id) != 0 ||
        summary->stage != foundation->stage ||
        strcmp(summary->semantic_id, semantics->semantic_id) != 0 ||
        !hala_em_text_present(summary->boundary_table) ||
        strcmp(summary->asset_path, formal_object->asset_path) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "boundary manifest identity drifted");
    }
    if (!hala_em_version_is_default(&summary->version) ||
        !hala_em_phase_valid(summary->phase) ||
        !hala_em_capability_state_valid(summary->capability_state) ||
        summary->capability_state != formal_object->capability_state ||
        summary->workflow_mask != formal_object->workflow_mask) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "boundary manifest schema state is invalid");
    }
    hala_em_describe_flags(
        summary->workflow_mask,
        hala_em_workflow_flags,
        HALA_EM_COUNT_OF(hala_em_workflow_flags),
        expected,
        sizeof(expected));
    if (strcmp(summary->workflow_names, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "boundary manifest workflow names drifted");
    }
    if (summary->entry_count <= 0 ||
        summary->active_entry_count < 0 ||
        summary->active_entry_count > summary->entry_count ||
        summary->total_container_bytes <= 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "boundary manifest object metrics are invalid");
    }
    shape1[0] = summary->entry_count;
    status = hala_em_manifest_shape_from_dims(shape1, 1, expected, sizeof(expected), "boundary");
    if (status != HALA_OK ||
        strcmp(summary->target_ids_shape, expected) != 0 ||
        strcmp(summary->boundary_kinds_shape, expected) != 0 ||
        strcmp(summary->priorities_shape, expected) != 0 ||
        strcmp(summary->enabled_shape, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "boundary manifest scalar shapes drifted");
    }
    shape2[0] = summary->entry_count;
    shape2[1] = 2;
    status = hala_em_manifest_shape_from_dims(shape2, 2, expected, sizeof(expected), "boundary");
    if (status != HALA_OK || strcmp(summary->amplitudes_shape, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "boundary manifest amplitudes shape drifted");
    }
    shape2[1] = 3;
    status = hala_em_manifest_shape_from_dims(shape2, 2, expected, sizeof(expected), "boundary");
    if (status != HALA_OK || strcmp(summary->directions_shape, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "boundary manifest directions shape drifted");
    }
    if (strcmp(summary->primary_pack, semantics->primary_pack_id) != 0 ||
        strcmp(summary->regression_pack, semantics->regression_pack_id) != 0 ||
        strcmp(summary->acceptance_gates, semantics->acceptance_gate_ids) != 0 ||
        strcmp(summary->shared_foundation_contract,
               semantics->shared_foundation_contract) != 0 ||
        strcmp(summary->writeback_target, semantics->writeback_target) != 0 ||
        strcmp(summary->reference_profile, semantics->reference_profile) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "boundary manifest contract alignment drifted");
    }
    return HALA_OK;
}

hala_status_t hala_em_boundary_excitation_table_manifest_format(
    const hala_em_boundary_excitation_table_t* table,
    char* buffer,
    size_t buffer_size)
{
    const hala_em_foundation_packet_t* foundation;
    const hala_em_formal_object_contract_t* formal_object;
    const hala_em_object_semantics_contract_t* semantics;
    char workflow_names[HALA_EM_REPORT_CAP];
    char target_ids_shape[HALA_EM_NAME_CAP];
    char boundary_kinds_shape[HALA_EM_NAME_CAP];
    char amplitudes_shape[HALA_EM_NAME_CAP];
    char directions_shape[HALA_EM_NAME_CAP];
    char priorities_shape[HALA_EM_NAME_CAP];
    char enabled_shape[HALA_EM_NAME_CAP];
    int64_t total_container_bytes;
    int32_t active_entry_count;
    hala_status_t status;
    size_t used = 0;

    if (!buffer || buffer_size == 0) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "boundary manifest buffer is invalid");
    }
    buffer[0] = '\0';

    status = hala_em_boundary_excitation_table_validate(table);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_foundation_packet_validate();
    if (status != HALA_OK) {
        return status;
    }
    foundation = hala_em_foundation_packet();
    formal_object = hala_em_find_formal_object_contract_in_packet(
        foundation,
        "boundary_excitation_table");
    semantics = hala_em_find_object_semantics_in_packet(
        foundation,
        "boundary_excitation_table");
    if (!formal_object || !semantics) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "boundary manifest frozen contracts are incomplete");
    }

    hala_em_describe_flags(
        table->workflow_mask,
        hala_em_workflow_flags,
        HALA_EM_COUNT_OF(hala_em_workflow_flags),
        workflow_names,
        sizeof(workflow_names));
    status = hala_em_manifest_array_shape(
        table->target_ids, target_ids_shape, sizeof(target_ids_shape), "boundary");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_manifest_array_shape(
        table->boundary_kinds, boundary_kinds_shape, sizeof(boundary_kinds_shape), "boundary");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_manifest_array_shape(
        table->amplitudes, amplitudes_shape, sizeof(amplitudes_shape), "boundary");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_manifest_array_shape(
        table->directions, directions_shape, sizeof(directions_shape), "boundary");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_manifest_array_shape(
        table->priorities, priorities_shape, sizeof(priorities_shape), "boundary");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_manifest_array_shape(
        table->enabled, enabled_shape, sizeof(enabled_shape), "boundary");
    if (status != HALA_OK) {
        return status;
    }
    active_entry_count = hala_em_bool_array_true_count(table->enabled);
    total_container_bytes =
        hala_em_array_bytes(table->target_ids) +
        hala_em_array_bytes(table->boundary_kinds) +
        hala_em_array_bytes(table->amplitudes) +
        hala_em_array_bytes(table->directions) +
        hala_em_array_bytes(table->priorities) +
        hala_em_array_bytes(table->enabled);

    return hala_em_buffer_append(
        buffer,
        buffer_size,
        &used,
        "boundary_manifest_id=em.boundary_excitation_table_manifest\n"
        "packet_id=%s\n"
        "stage=%s\n"
        "semantic_id=%s\n"
        "boundary_table=%s\n"
        "asset_path=%s\n"
        "phase=%s\n"
        "schema=%u.%u.%u/%u\n"
        "capability_state=%s\n"
        "workflow_mask=0x%08X\n"
        "workflow_names=%s\n"
        "entry_count=%d\n"
        "active_entry_count=%d\n"
        "target_ids_shape=%s\n"
        "boundary_kinds_shape=%s\n"
        "amplitudes_shape=%s\n"
        "directions_shape=%s\n"
        "priorities_shape=%s\n"
        "enabled_shape=%s\n"
        "total_container_bytes=%lld\n"
        "primary_pack=%s\n"
        "regression_pack=%s\n"
        "acceptance_gates=%s\n"
        "shared_foundation_contract=%s\n"
        "writeback_target=%s\n"
        "reference_profile=%s\n",
        foundation->packet_id,
        hala_em_stage_name(foundation->stage),
        semantics->semantic_id,
        table->object_id,
        formal_object->asset_path,
        hala_em_phase_name(table->phase),
        table->version.major,
        table->version.minor,
        table->version.patch,
        table->version.schema_id,
        hala_em_capability_state_name(table->capability_state),
        (unsigned int)table->workflow_mask,
        workflow_names,
        table->entry_count,
        active_entry_count,
        target_ids_shape,
        boundary_kinds_shape,
        amplitudes_shape,
        directions_shape,
        priorities_shape,
        enabled_shape,
        (long long)total_container_bytes,
        semantics->primary_pack_id,
        semantics->regression_pack_id,
        semantics->acceptance_gate_ids,
        semantics->shared_foundation_contract,
        semantics->writeback_target,
        semantics->reference_profile);
}

hala_status_t hala_em_boundary_excitation_table_manifest_parse(
    const char* manifest,
    hala_em_boundary_excitation_table_manifest_summary_t* summary)
{
    const char* line;
    uint64_t required_flags = 0u;
    hala_status_t status;

    if (!hala_em_text_present(manifest) || !summary) {
        return HALA_ERR_INVALID_ARG;
    }

    memset(summary, 0, sizeof(*summary));
    line = manifest;
    while (*line != '\0') {
        const char* line_end = strchr(line, '\n');
        size_t line_len = line_end ? (size_t)(line_end - line) : strlen(line);

        if (line_len > 0) {
            status = hala_em_boundary_excitation_table_manifest_summary_apply_line(
                summary, line, line_len);
            if (status != HALA_OK) {
                memset(summary, 0, sizeof(*summary));
                return status;
            }
            required_flags |= hala_em_boundary_excitation_table_manifest_required_bits(
                line, line_len);
        }
        if (!line_end) {
            break;
        }
        line = line_end + 1;
    }

    status = hala_em_boundary_excitation_table_manifest_required_validate(required_flags);
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
        return status;
    }
    status = hala_em_boundary_excitation_table_manifest_summary_validate(summary);
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
        return status;
    }
    return HALA_OK;
}

hala_status_t hala_em_boundary_excitation_table_manifest_read(
    const hala_em_boundary_excitation_table_t* table,
    hala_em_boundary_excitation_table_manifest_summary_t* summary)
{
    hala_em_boundary_excitation_table_manifest_summary_t parsed;
    char manifest[HALA_EM_MANIFEST_CAP];
    char target_ids_shape[HALA_EM_NAME_CAP];
    char boundary_kinds_shape[HALA_EM_NAME_CAP];
    char amplitudes_shape[HALA_EM_NAME_CAP];
    char directions_shape[HALA_EM_NAME_CAP];
    char priorities_shape[HALA_EM_NAME_CAP];
    char enabled_shape[HALA_EM_NAME_CAP];
    int64_t total_container_bytes;
    int32_t active_entry_count;
    hala_status_t status;

    if (!summary) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "boundary manifest summary is invalid");
    }

    memset(summary, 0, sizeof(*summary));
    memset(&parsed, 0, sizeof(parsed));

    status = hala_em_boundary_excitation_table_manifest_format(table, manifest, sizeof(manifest));
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_boundary_excitation_table_manifest_parse(manifest, &parsed);
    if (status != HALA_OK) {
        return status;
    }
    if (!table) {
        return hala_em_fail(
            HALA_EM_STATUS_INVALID_OBJECT,
            "boundary manifest table is null");
    }
    status = hala_em_manifest_array_shape(
        table->target_ids, target_ids_shape, sizeof(target_ids_shape), "boundary");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_manifest_array_shape(
        table->boundary_kinds, boundary_kinds_shape, sizeof(boundary_kinds_shape), "boundary");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_manifest_array_shape(
        table->amplitudes, amplitudes_shape, sizeof(amplitudes_shape), "boundary");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_manifest_array_shape(
        table->directions, directions_shape, sizeof(directions_shape), "boundary");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_manifest_array_shape(
        table->priorities, priorities_shape, sizeof(priorities_shape), "boundary");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_manifest_array_shape(
        table->enabled, enabled_shape, sizeof(enabled_shape), "boundary");
    if (status != HALA_OK) {
        return status;
    }
    active_entry_count = hala_em_bool_array_true_count(table->enabled);
    total_container_bytes =
        hala_em_array_bytes(table->target_ids) +
        hala_em_array_bytes(table->boundary_kinds) +
        hala_em_array_bytes(table->amplitudes) +
        hala_em_array_bytes(table->directions) +
        hala_em_array_bytes(table->priorities) +
        hala_em_array_bytes(table->enabled);

    if (strcmp(parsed.boundary_table, table->object_id) != 0 ||
        parsed.phase != table->phase ||
        parsed.version.major != table->version.major ||
        parsed.version.minor != table->version.minor ||
        parsed.version.patch != table->version.patch ||
        parsed.version.schema_id != table->version.schema_id ||
        parsed.capability_state != table->capability_state ||
        parsed.workflow_mask != table->workflow_mask ||
        parsed.entry_count != table->entry_count ||
        parsed.active_entry_count != active_entry_count ||
        strcmp(parsed.target_ids_shape, target_ids_shape) != 0 ||
        strcmp(parsed.boundary_kinds_shape, boundary_kinds_shape) != 0 ||
        strcmp(parsed.amplitudes_shape, amplitudes_shape) != 0 ||
        strcmp(parsed.directions_shape, directions_shape) != 0 ||
        strcmp(parsed.priorities_shape, priorities_shape) != 0 ||
        strcmp(parsed.enabled_shape, enabled_shape) != 0 ||
        parsed.total_container_bytes != total_container_bytes) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "boundary manifest drifted from the table fields");
    }

    *summary = parsed;
    return HALA_OK;
}

hala_status_t hala_em_boundary_excitation_table_manifest_binding_resolve(
    const hala_em_boundary_excitation_table_manifest_summary_t* summary,
    hala_em_formal_object_manifest_binding_t* binding)
{
    hala_status_t status;

    if (!binding) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "boundary manifest binding is invalid");
    }

    memset(binding, 0, sizeof(*binding));
    if (!summary) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "boundary manifest binding summary is invalid");
    }

    status = hala_em_boundary_excitation_table_manifest_summary_validate(summary);
    if (status != HALA_OK) {
        return status;
    }
    return hala_em_formal_object_manifest_binding_resolve_from_object_id(
        "boundary_excitation_table",
        binding);
}

#define HALA_EM_POTENTIAL_MANIFEST_HAS_POTENTIAL_MANIFEST_ID (1ull << 0)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_PACKET_ID (1ull << 1)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_STAGE (1ull << 2)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_SEMANTIC_ID (1ull << 3)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_POTENTIAL_RECORD (1ull << 4)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_ASSET_PATH (1ull << 5)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_PHASE (1ull << 6)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_SCHEMA (1ull << 7)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_CAPABILITY_STATE (1ull << 8)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_WORKFLOW_MASK (1ull << 9)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_WORKFLOW_NAMES (1ull << 10)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_SAMPLE_COUNT (1ull << 11)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_RESIDUAL_COUNT (1ull << 12)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_REFERENCE_LEVEL (1ull << 13)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_STORED_ENERGY (1ull << 14)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_MAX_RESIDUAL (1ull << 15)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_GAUGE_NAME (1ull << 16)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_SAMPLE_IDS_SHAPE (1ull << 17)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_SCALAR_POTENTIAL_SHAPE (1ull << 18)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_VECTOR_POTENTIAL_SHAPE (1ull << 19)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_RESIDUAL_HISTORY_SHAPE (1ull << 20)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_TOTAL_CONTAINER_BYTES (1ull << 21)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_PRIMARY_PACK (1ull << 22)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_REGRESSION_PACK (1ull << 23)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_SCHEDULER_ROUTE (1ull << 24)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_SCHEDULER_TARGET (1ull << 25)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_SCHEDULER_ASSET_PATH (1ull << 26)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_ACCEPTANCE_GATES (1ull << 27)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_SHARED_FOUNDATION_CONTRACT (1ull << 28)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_WRITEBACK_TARGET (1ull << 29)
#define HALA_EM_POTENTIAL_MANIFEST_HAS_REFERENCE_PROFILE (1ull << 30)

static uint64_t hala_em_potential_record_manifest_required_bits(
    const char* line,
    size_t line_len)
{
    uint64_t flags = 0u;

    if (hala_em_manifest_line_has_key_value(line, line_len, "potential_manifest_id")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_POTENTIAL_MANIFEST_ID;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "packet_id")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_PACKET_ID;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "stage")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_STAGE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "semantic_id")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_SEMANTIC_ID;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "potential_record")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_POTENTIAL_RECORD;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "asset_path")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_ASSET_PATH;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "phase")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_PHASE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "schema")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_SCHEMA;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "capability_state")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_CAPABILITY_STATE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workflow_mask")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_WORKFLOW_MASK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workflow_names")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_WORKFLOW_NAMES;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "sample_count")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_SAMPLE_COUNT;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "residual_count")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_RESIDUAL_COUNT;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "reference_level")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_REFERENCE_LEVEL;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "stored_energy")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_STORED_ENERGY;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "max_residual")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_MAX_RESIDUAL;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "gauge_name")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_GAUGE_NAME;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "sample_ids_shape")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_SAMPLE_IDS_SHAPE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scalar_potential_shape")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_SCALAR_POTENTIAL_SHAPE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "vector_potential_shape")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_VECTOR_POTENTIAL_SHAPE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "residual_history_shape")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_RESIDUAL_HISTORY_SHAPE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "total_container_bytes")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_TOTAL_CONTAINER_BYTES;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "primary_pack")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_PRIMARY_PACK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "regression_pack")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_REGRESSION_PACK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scheduler_route")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_SCHEDULER_ROUTE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scheduler_target")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_SCHEDULER_TARGET;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scheduler_asset_path")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_SCHEDULER_ASSET_PATH;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_gates")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_ACCEPTANCE_GATES;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "shared_foundation_contract")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_SHARED_FOUNDATION_CONTRACT;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "writeback_target")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_WRITEBACK_TARGET;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "reference_profile")) {
        flags |= HALA_EM_POTENTIAL_MANIFEST_HAS_REFERENCE_PROFILE;
    }
    return flags;
}

static hala_status_t hala_em_potential_record_manifest_required_validate(uint64_t flags)
{
    static const hala_em_manifest_required_u64_desc_t required_descs[] = {
        { HALA_EM_POTENTIAL_MANIFEST_HAS_POTENTIAL_MANIFEST_ID, "potential_manifest_id" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_PACKET_ID, "packet_id" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_STAGE, "stage" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_SEMANTIC_ID, "semantic_id" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_POTENTIAL_RECORD, "potential_record" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_ASSET_PATH, "asset_path" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_PHASE, "phase" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_SCHEMA, "schema" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_CAPABILITY_STATE, "capability_state" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_WORKFLOW_MASK, "workflow_mask" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_WORKFLOW_NAMES, "workflow_names" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_SAMPLE_COUNT, "sample_count" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_RESIDUAL_COUNT, "residual_count" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_REFERENCE_LEVEL, "reference_level" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_STORED_ENERGY, "stored_energy" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_MAX_RESIDUAL, "max_residual" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_GAUGE_NAME, "gauge_name" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_SAMPLE_IDS_SHAPE, "sample_ids_shape" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_SCALAR_POTENTIAL_SHAPE, "scalar_potential_shape" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_VECTOR_POTENTIAL_SHAPE, "vector_potential_shape" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_RESIDUAL_HISTORY_SHAPE, "residual_history_shape" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_TOTAL_CONTAINER_BYTES, "total_container_bytes" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_PRIMARY_PACK, "primary_pack" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_REGRESSION_PACK, "regression_pack" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_SCHEDULER_ROUTE, "scheduler_route" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_SCHEDULER_TARGET, "scheduler_target" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_SCHEDULER_ASSET_PATH, "scheduler_asset_path" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_ACCEPTANCE_GATES, "acceptance_gates" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_SHARED_FOUNDATION_CONTRACT, "shared_foundation_contract" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_WRITEBACK_TARGET, "writeback_target" },
        { HALA_EM_POTENTIAL_MANIFEST_HAS_REFERENCE_PROFILE, "reference_profile" }
    };

    return hala_em_manifest_required_fields_validate(
        flags,
        required_descs,
        HALA_EM_COUNT_OF(required_descs),
        "potential record manifest");
}

static hala_status_t hala_em_potential_record_manifest_summary_apply_line(
    hala_em_potential_record_manifest_summary_t* summary,
    const char* line,
    size_t line_len)
{
    if (!summary || !line) {
        return HALA_ERR_INVALID_ARG;
    }

    if (hala_em_manifest_line_has_key_value(line, line_len, "potential_manifest_id")) {
        return hala_em_manifest_line_copy_value(line, line_len, "potential_manifest_id", 0,
                                                summary->potential_manifest_id,
                                                sizeof(summary->potential_manifest_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "packet_id")) {
        return hala_em_manifest_line_copy_value(line, line_len, "packet_id", 0,
                                                summary->packet_id,
                                                sizeof(summary->packet_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "stage")) {
        return hala_em_manifest_line_copy_stage_name(
            line, line_len, "stage", &summary->stage, "potential manifest");
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "semantic_id")) {
        return hala_em_manifest_line_copy_value(line, line_len, "semantic_id", 0,
                                                summary->semantic_id,
                                                sizeof(summary->semantic_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "potential_record")) {
        return hala_em_manifest_line_copy_value(line, line_len, "potential_record", 0,
                                                summary->potential_record,
                                                sizeof(summary->potential_record));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "asset_path")) {
        return hala_em_manifest_line_copy_value(line, line_len, "asset_path", 0,
                                                summary->asset_path,
                                                sizeof(summary->asset_path));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "phase")) {
        return hala_em_manifest_line_copy_phase_name(
            line, line_len, "phase", &summary->phase, "potential manifest");
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "schema")) {
        return hala_em_manifest_line_copy_schema_version(
            line, line_len, "schema", &summary->version, "potential manifest");
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "capability_state")) {
        return hala_em_manifest_line_copy_capability_state_name(
            line,
            line_len,
            "capability_state",
            &summary->capability_state,
            "potential manifest");
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workflow_mask")) {
        return hala_em_manifest_line_copy_hex_u32(
            line, line_len, "workflow_mask", &summary->workflow_mask);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workflow_names")) {
        return hala_em_manifest_line_copy_value(line, line_len, "workflow_names", 0,
                                                summary->workflow_names,
                                                sizeof(summary->workflow_names));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "sample_count")) {
        return hala_em_manifest_line_copy_int32(
            line, line_len, "sample_count", &summary->sample_count);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "residual_count")) {
        return hala_em_manifest_line_copy_int32(
            line, line_len, "residual_count", &summary->residual_count);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "reference_level")) {
        return hala_em_manifest_line_copy_double(
            line, line_len, "reference_level", &summary->reference_level);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "stored_energy")) {
        return hala_em_manifest_line_copy_double(
            line, line_len, "stored_energy", &summary->stored_energy);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "max_residual")) {
        return hala_em_manifest_line_copy_double(
            line, line_len, "max_residual", &summary->max_residual);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "gauge_name")) {
        return hala_em_manifest_line_copy_value(line, line_len, "gauge_name", 0,
                                                summary->gauge_name,
                                                sizeof(summary->gauge_name));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "sample_ids_shape")) {
        return hala_em_manifest_line_copy_value(line, line_len, "sample_ids_shape", 0,
                                                summary->sample_ids_shape,
                                                sizeof(summary->sample_ids_shape));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scalar_potential_shape")) {
        return hala_em_manifest_line_copy_value(line, line_len, "scalar_potential_shape", 0,
                                                summary->scalar_potential_shape,
                                                sizeof(summary->scalar_potential_shape));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "vector_potential_shape")) {
        return hala_em_manifest_line_copy_value(line, line_len, "vector_potential_shape", 0,
                                                summary->vector_potential_shape,
                                                sizeof(summary->vector_potential_shape));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "residual_history_shape")) {
        return hala_em_manifest_line_copy_value(line, line_len, "residual_history_shape", 0,
                                                summary->residual_history_shape,
                                                sizeof(summary->residual_history_shape));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "total_container_bytes")) {
        return hala_em_manifest_line_copy_int64(
            line, line_len, "total_container_bytes", &summary->total_container_bytes);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "primary_pack")) {
        return hala_em_manifest_line_copy_value(line, line_len, "primary_pack", 0,
                                                summary->primary_pack,
                                                sizeof(summary->primary_pack));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "regression_pack")) {
        return hala_em_manifest_line_copy_value(line, line_len, "regression_pack", 0,
                                                summary->regression_pack,
                                                sizeof(summary->regression_pack));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scheduler_route")) {
        return hala_em_manifest_line_copy_value(line, line_len, "scheduler_route", 0,
                                                summary->scheduler_route,
                                                sizeof(summary->scheduler_route));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scheduler_target")) {
        return hala_em_manifest_line_copy_value(line, line_len, "scheduler_target", 0,
                                                summary->scheduler_target,
                                                sizeof(summary->scheduler_target));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scheduler_asset_path")) {
        return hala_em_manifest_line_copy_value(line, line_len, "scheduler_asset_path", 0,
                                                summary->scheduler_asset_path,
                                                sizeof(summary->scheduler_asset_path));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_gates")) {
        return hala_em_manifest_line_copy_value(line, line_len, "acceptance_gates", 0,
                                                summary->acceptance_gates,
                                                sizeof(summary->acceptance_gates));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "shared_foundation_contract")) {
        return hala_em_manifest_line_copy_value(line, line_len,
                                                "shared_foundation_contract", 0,
                                                summary->shared_foundation_contract,
                                                sizeof(summary->shared_foundation_contract));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "writeback_target")) {
        return hala_em_manifest_line_copy_value(line, line_len, "writeback_target", 0,
                                                summary->writeback_target,
                                                sizeof(summary->writeback_target));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "reference_profile")) {
        return hala_em_manifest_line_copy_value(line, line_len, "reference_profile", 0,
                                                summary->reference_profile,
                                                sizeof(summary->reference_profile));
    }
    return HALA_OK;
}

static hala_status_t hala_em_potential_record_manifest_summary_validate(
    const hala_em_potential_record_manifest_summary_t* summary)
{
    const hala_em_foundation_packet_t* foundation;
    const hala_em_formal_object_contract_t* formal_object;
    const hala_em_object_semantics_contract_t* semantics;
    const hala_em_integration_route_t* scheduler_route;
    char expected[HALA_EM_REPORT_CAP];
    int64_t shape1[1];
    int64_t shape2[2];
    hala_status_t status;

    if (!summary) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_em_foundation_packet_validate();
    if (status != HALA_OK) {
        return status;
    }
    foundation = hala_em_foundation_packet();
    formal_object = hala_em_find_formal_object_contract_in_packet(
        foundation,
        "potential_record");
    semantics = hala_em_find_object_semantics_in_packet(foundation, "potential_record");
    if (!formal_object || !semantics || !hala_em_text_present(semantics->scheduler_route_id)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "potential manifest frozen contracts are incomplete");
    }
    scheduler_route = hala_em_find_integration_route_in_packet(
        foundation,
        semantics->scheduler_route_id);
    if (!scheduler_route) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "potential manifest scheduler route is missing");
    }
    if (strcmp(summary->potential_manifest_id, "em.potential_record_manifest") != 0 ||
        strcmp(summary->packet_id, foundation->packet_id) != 0 ||
        summary->stage != foundation->stage ||
        strcmp(summary->semantic_id, semantics->semantic_id) != 0 ||
        !hala_em_text_present(summary->potential_record) ||
        strcmp(summary->asset_path, formal_object->asset_path) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "potential manifest identity drifted");
    }
    if (!hala_em_version_is_default(&summary->version) ||
        !hala_em_phase_valid(summary->phase) ||
        !hala_em_capability_state_valid(summary->capability_state) ||
        summary->capability_state != formal_object->capability_state ||
        summary->workflow_mask != formal_object->workflow_mask) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "potential manifest schema state is invalid");
    }
    hala_em_describe_flags(
        summary->workflow_mask,
        hala_em_workflow_flags,
        HALA_EM_COUNT_OF(hala_em_workflow_flags),
        expected,
        sizeof(expected));
    if (strcmp(summary->workflow_names, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "potential manifest workflow names drifted");
    }
    if (summary->sample_count <= 0 ||
        summary->residual_count <= 0 ||
        !hala_em_is_finite(summary->reference_level) ||
        !hala_em_is_finite(summary->stored_energy) ||
        summary->stored_energy < 0.0 ||
        !hala_em_is_finite(summary->max_residual) ||
        summary->max_residual < 0.0 ||
        !hala_em_text_present(summary->gauge_name) ||
        summary->total_container_bytes <= 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "potential manifest object metrics are invalid");
    }
    shape1[0] = summary->sample_count;
    status = hala_em_manifest_shape_from_dims(shape1, 1, expected, sizeof(expected), "potential");
    if (status != HALA_OK ||
        strcmp(summary->sample_ids_shape, expected) != 0 ||
        strcmp(summary->scalar_potential_shape, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "potential manifest scalar shapes drifted");
    }
    shape2[0] = summary->sample_count;
    shape2[1] = 3;
    status = hala_em_manifest_shape_from_dims(shape2, 2, expected, sizeof(expected), "potential");
    if (status != HALA_OK || strcmp(summary->vector_potential_shape, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "potential manifest vector shape drifted");
    }
    shape1[0] = summary->residual_count;
    status = hala_em_manifest_shape_from_dims(shape1, 1, expected, sizeof(expected), "potential");
    if (status != HALA_OK || strcmp(summary->residual_history_shape, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "potential manifest residual shape drifted");
    }
    if (strcmp(summary->primary_pack, semantics->primary_pack_id) != 0 ||
        strcmp(summary->regression_pack, semantics->regression_pack_id) != 0 ||
        strcmp(summary->scheduler_route, semantics->scheduler_route_id) != 0 ||
        strcmp(summary->scheduler_target, scheduler_route->target_system) != 0 ||
        strcmp(summary->scheduler_asset_path, scheduler_route->asset_path) != 0 ||
        strcmp(summary->acceptance_gates, semantics->acceptance_gate_ids) != 0 ||
        strcmp(summary->shared_foundation_contract,
               semantics->shared_foundation_contract) != 0 ||
        strcmp(summary->writeback_target, semantics->writeback_target) != 0 ||
        strcmp(summary->reference_profile, semantics->reference_profile) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "potential manifest contract alignment drifted");
    }
    return HALA_OK;
}

hala_status_t hala_em_potential_record_manifest_format(
    const hala_em_potential_record_t* record,
    char* buffer,
    size_t buffer_size)
{
    const hala_em_foundation_packet_t* foundation;
    const hala_em_formal_object_contract_t* formal_object;
    const hala_em_object_semantics_contract_t* semantics;
    const hala_em_integration_route_t* scheduler_route;
    char workflow_names[HALA_EM_REPORT_CAP];
    char sample_ids_shape[HALA_EM_NAME_CAP];
    char scalar_potential_shape[HALA_EM_NAME_CAP];
    char vector_potential_shape[HALA_EM_NAME_CAP];
    char residual_history_shape[HALA_EM_NAME_CAP];
    int64_t total_container_bytes;
    hala_status_t status;
    size_t used = 0;

    if (!buffer || buffer_size == 0) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "potential manifest buffer is invalid");
    }
    buffer[0] = '\0';

    status = hala_em_potential_record_validate(record);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_foundation_packet_validate();
    if (status != HALA_OK) {
        return status;
    }
    foundation = hala_em_foundation_packet();
    formal_object = hala_em_find_formal_object_contract_in_packet(
        foundation,
        "potential_record");
    semantics = hala_em_find_object_semantics_in_packet(foundation, "potential_record");
    if (!formal_object || !semantics || !hala_em_text_present(semantics->scheduler_route_id)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "potential manifest frozen contracts are incomplete");
    }
    scheduler_route = hala_em_find_integration_route_in_packet(
        foundation,
        semantics->scheduler_route_id);
    if (!scheduler_route) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "potential manifest scheduler route is missing");
    }

    hala_em_describe_flags(
        record->workflow_mask,
        hala_em_workflow_flags,
        HALA_EM_COUNT_OF(hala_em_workflow_flags),
        workflow_names,
        sizeof(workflow_names));
    status = hala_em_manifest_array_shape(
        record->sample_ids, sample_ids_shape, sizeof(sample_ids_shape), "potential");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_manifest_array_shape(
        record->scalar_potential, scalar_potential_shape, sizeof(scalar_potential_shape),
        "potential");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_manifest_array_shape(
        record->vector_potential, vector_potential_shape, sizeof(vector_potential_shape),
        "potential");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_manifest_array_shape(
        record->residual_history, residual_history_shape, sizeof(residual_history_shape),
        "potential");
    if (status != HALA_OK) {
        return status;
    }
    total_container_bytes =
        hala_em_array_bytes(record->sample_ids) +
        hala_em_array_bytes(record->scalar_potential) +
        hala_em_array_bytes(record->vector_potential) +
        hala_em_array_bytes(record->residual_history);

    return hala_em_buffer_append(
        buffer,
        buffer_size,
        &used,
        "potential_manifest_id=em.potential_record_manifest\n"
        "packet_id=%s\n"
        "stage=%s\n"
        "semantic_id=%s\n"
        "potential_record=%s\n"
        "asset_path=%s\n"
        "phase=%s\n"
        "schema=%u.%u.%u/%u\n"
        "capability_state=%s\n"
        "workflow_mask=0x%08X\n"
        "workflow_names=%s\n"
        "sample_count=%d\n"
        "residual_count=%d\n"
        "reference_level=%.17g\n"
        "stored_energy=%.17g\n"
        "max_residual=%.17g\n"
        "gauge_name=%s\n"
        "sample_ids_shape=%s\n"
        "scalar_potential_shape=%s\n"
        "vector_potential_shape=%s\n"
        "residual_history_shape=%s\n"
        "total_container_bytes=%lld\n"
        "primary_pack=%s\n"
        "regression_pack=%s\n"
        "scheduler_route=%s\n"
        "scheduler_target=%s\n"
        "scheduler_asset_path=%s\n"
        "acceptance_gates=%s\n"
        "shared_foundation_contract=%s\n"
        "writeback_target=%s\n"
        "reference_profile=%s\n",
        foundation->packet_id,
        hala_em_stage_name(foundation->stage),
        semantics->semantic_id,
        record->object_id,
        formal_object->asset_path,
        hala_em_phase_name(record->phase),
        record->version.major,
        record->version.minor,
        record->version.patch,
        record->version.schema_id,
        hala_em_capability_state_name(record->capability_state),
        (unsigned int)record->workflow_mask,
        workflow_names,
        record->sample_count,
        (int)record->residual_history->size,
        record->reference_level,
        record->stored_energy,
        record->max_residual,
        record->gauge_name,
        sample_ids_shape,
        scalar_potential_shape,
        vector_potential_shape,
        residual_history_shape,
        (long long)total_container_bytes,
        semantics->primary_pack_id,
        semantics->regression_pack_id,
        semantics->scheduler_route_id,
        scheduler_route->target_system,
        scheduler_route->asset_path,
        semantics->acceptance_gate_ids,
        semantics->shared_foundation_contract,
        semantics->writeback_target,
        semantics->reference_profile);
}

hala_status_t hala_em_potential_record_manifest_parse(
    const char* manifest,
    hala_em_potential_record_manifest_summary_t* summary)
{
    const char* line;
    uint64_t required_flags = 0u;
    hala_status_t status;

    if (!hala_em_text_present(manifest) || !summary) {
        return HALA_ERR_INVALID_ARG;
    }

    memset(summary, 0, sizeof(*summary));
    line = manifest;
    while (*line != '\0') {
        const char* line_end = strchr(line, '\n');
        size_t line_len = line_end ? (size_t)(line_end - line) : strlen(line);

        if (line_len > 0) {
            status = hala_em_potential_record_manifest_summary_apply_line(
                summary, line, line_len);
            if (status != HALA_OK) {
                memset(summary, 0, sizeof(*summary));
                return status;
            }
            required_flags |= hala_em_potential_record_manifest_required_bits(line, line_len);
        }
        if (!line_end) {
            break;
        }
        line = line_end + 1;
    }

    status = hala_em_potential_record_manifest_required_validate(required_flags);
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
        return status;
    }
    status = hala_em_potential_record_manifest_summary_validate(summary);
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
        return status;
    }
    return HALA_OK;
}

hala_status_t hala_em_potential_record_manifest_read(
    const hala_em_potential_record_t* record,
    hala_em_potential_record_manifest_summary_t* summary)
{
    hala_em_potential_record_manifest_summary_t parsed;
    char manifest[HALA_EM_MANIFEST_CAP];
    char sample_ids_shape[HALA_EM_NAME_CAP];
    char scalar_potential_shape[HALA_EM_NAME_CAP];
    char vector_potential_shape[HALA_EM_NAME_CAP];
    char residual_history_shape[HALA_EM_NAME_CAP];
    int64_t total_container_bytes;
    hala_status_t status;

    if (!summary) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "potential manifest summary is invalid");
    }

    memset(summary, 0, sizeof(*summary));
    memset(&parsed, 0, sizeof(parsed));

    status = hala_em_potential_record_manifest_format(record, manifest, sizeof(manifest));
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_potential_record_manifest_parse(manifest, &parsed);
    if (status != HALA_OK) {
        return status;
    }
    if (!record) {
        return hala_em_fail(
            HALA_EM_STATUS_INVALID_OBJECT,
            "potential manifest record is null");
    }
    status = hala_em_manifest_array_shape(
        record->sample_ids, sample_ids_shape, sizeof(sample_ids_shape), "potential");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_manifest_array_shape(
        record->scalar_potential, scalar_potential_shape, sizeof(scalar_potential_shape),
        "potential");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_manifest_array_shape(
        record->vector_potential, vector_potential_shape, sizeof(vector_potential_shape),
        "potential");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_manifest_array_shape(
        record->residual_history, residual_history_shape, sizeof(residual_history_shape),
        "potential");
    if (status != HALA_OK) {
        return status;
    }
    total_container_bytes =
        hala_em_array_bytes(record->sample_ids) +
        hala_em_array_bytes(record->scalar_potential) +
        hala_em_array_bytes(record->vector_potential) +
        hala_em_array_bytes(record->residual_history);

    if (strcmp(parsed.potential_record, record->object_id) != 0 ||
        parsed.phase != record->phase ||
        parsed.version.major != record->version.major ||
        parsed.version.minor != record->version.minor ||
        parsed.version.patch != record->version.patch ||
        parsed.version.schema_id != record->version.schema_id ||
        parsed.capability_state != record->capability_state ||
        parsed.workflow_mask != record->workflow_mask ||
        parsed.sample_count != record->sample_count ||
        parsed.residual_count != (int32_t)record->residual_history->size ||
        !hala_em_manifest_double_equal(parsed.reference_level, record->reference_level) ||
        !hala_em_manifest_double_equal(parsed.stored_energy, record->stored_energy) ||
        !hala_em_manifest_double_equal(parsed.max_residual, record->max_residual) ||
        strcmp(parsed.gauge_name, record->gauge_name) != 0 ||
        strcmp(parsed.sample_ids_shape, sample_ids_shape) != 0 ||
        strcmp(parsed.scalar_potential_shape, scalar_potential_shape) != 0 ||
        strcmp(parsed.vector_potential_shape, vector_potential_shape) != 0 ||
        strcmp(parsed.residual_history_shape, residual_history_shape) != 0 ||
        parsed.total_container_bytes != total_container_bytes) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "potential manifest drifted from the record fields");
    }

    *summary = parsed;
    return HALA_OK;
}

hala_status_t hala_em_potential_record_manifest_binding_resolve(
    const hala_em_potential_record_manifest_summary_t* summary,
    hala_em_formal_object_manifest_binding_t* binding)
{
    hala_status_t status;

    if (!binding) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "potential manifest binding is invalid");
    }

    memset(binding, 0, sizeof(*binding));
    if (!summary) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "potential manifest binding summary is invalid");
    }

    status = hala_em_potential_record_manifest_summary_validate(summary);
    if (status != HALA_OK) {
        return status;
    }
    return hala_em_formal_object_manifest_binding_resolve_from_object_id(
        "potential_record",
        binding);
}

hala_em_interpretation_report_t* hala_em_interpretation_report_create(void)
{
    hala_em_interpretation_report_t* report =
        (hala_em_interpretation_report_t*)hala_calloc(1, sizeof(*report));
    if (!report) {
        return NULL;
    }
    hala_em_version_default(&report->version);
    report->capability_state = HALA_EM_CAPABILITY_PUBLIC_FREEZE;
    report->workflow_mask = hala_em_required_workflows;
    hala_em_copy_text(report->audience_primary, sizeof(report->audience_primary),
                      "em_algorithm_engineer");
    hala_em_copy_text(report->audience_secondary, sizeof(report->audience_secondary),
                      "em_application_researcher");
    return report;
}

void hala_em_interpretation_report_destroy(hala_em_interpretation_report_t* report)
{
    if (!report) {
        return;
    }
    hala_free(report);
}

hala_status_t hala_em_interpretation_report_validate(
    const hala_em_interpretation_report_t* report)
{
    hala_status_t status;

    if (!report) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "interpretation report is null");
    }
    if (!hala_em_version_is_default(&report->version)) {
        return hala_em_fail(HALA_EM_STATUS_VERSION_MISMATCH, "interpretation report version mismatch");
    }
    if (!hala_em_phase_valid(report->phase)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "interpretation report phase is invalid");
    }
    if (!hala_em_capability_state_valid(report->capability_state)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "interpretation report capability state is invalid");
    }
    if (!hala_em_text_present(report->object_id) ||
        !hala_em_text_present(report->audience_primary) ||
        !hala_em_text_present(report->audience_secondary)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "interpretation report identity is incomplete");
    }
    if ((report->workflow_mask & hala_em_required_workflows) != hala_em_required_workflows) {
        return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP, "interpretation report workflow mask is incomplete");
    }
    if (report->summary[0] == '\0' || report->explanation[0] == '\0') {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "interpretation report text is empty");
    }
    if (!hala_em_score_valid(report->completeness_score) ||
        !hala_em_score_valid(report->numeric_stability_score) ||
        !hala_em_score_valid(report->performance_score)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "interpretation report scores are invalid");
    }
    if (report->warning_count < 0) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "interpretation report warning count is invalid");
    }
    if (!hala_em_perf_metrics_valid(&report->perf)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "interpretation report performance metrics are invalid");
    }
    status = hala_em_acceptance_result_validate_basic(&report->acceptance);
    if (status != HALA_OK) {
        return status;
    }
    if (report->status != report->acceptance.status) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "interpretation report status does not match acceptance status");
    }
    status = hala_em_capability_contract_validate(&report->contract);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_integration_entry_validate(&report->integration);
    if (status != HALA_OK) {
        return status;
    }
    return HALA_OK;
}

hala_em_asset_package_t* hala_em_asset_package_create(void)
{
    hala_em_asset_package_t* package =
        (hala_em_asset_package_t*)hala_calloc(1, sizeof(*package));
    if (!package) {
        return NULL;
    }
    hala_em_version_default(&package->version);
    package->capability_state = HALA_EM_CAPABILITY_PUBLIC_FREEZE;
    package->workflow_mask = hala_em_required_workflows;
    return package;
}

void hala_em_asset_package_destroy(hala_em_asset_package_t* package)
{
    if (!package) {
        return;
    }
    hala_em_reset_package_payload(package);
    hala_free(package);
}

hala_status_t hala_em_asset_package_build(
    hala_em_asset_package_t* package,
    hala_em_package_kind_t kind,
    const char* package_id,
    const hala_em_capability_contract_t* contract,
    const hala_em_integration_entry_t* integration,
    const hala_em_field_object_t* field_object,
    const hala_em_boundary_excitation_table_t* boundary_table,
    const hala_em_potential_record_t* potential_record,
    const hala_em_interpretation_report_t* report)
{
    int32_t object_kinds[4];
    int32_t has_field_payload = 0;
    int32_t has_boundary_payload = 0;
    int32_t has_potential_payload = 0;
    int32_t has_report_payload = 0;
    int32_t count = 0;
    int64_t shape1[1];
    char manifest[HALA_EM_MANIFEST_CAP];
    char workflow_names[HALA_EM_NOTE_CAP];
    char public_names[HALA_EM_NOTE_CAP];
    char internal_names[HALA_EM_NOTE_CAP];
    char promotion_names[HALA_EM_NOTE_CAP];
    char runtime_alignment[HALA_EM_NOTE_CAP];
    char reference_profiles[HALA_EM_NOTE_CAP];
    char reclaim_points[HALA_EM_REPORT_CAP];
    char object_semantics[HALA_EM_REPORT_CAP];
    char asset_pack_targets[HALA_EM_NOTE_CAP];
    char stage_deliverables[HALA_EM_REPORT_CAP];
    char external_bridges[HALA_EM_REPORT_CAP];
    char relationships[HALA_EM_REPORT_CAP];
    char promotion_rules[HALA_EM_REPORT_CAP];
    const hala_em_foundation_packet_t* foundation;
    const hala_em_asset_pack_contract_t* asset_pack;
    hala_status_t status;

    if (!package || !contract || !integration) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "asset package build inputs are null");
    }
    status = hala_em_foundation_packet_validate();
    if (status != HALA_OK) {
        return status;
    }
    foundation = hala_em_foundation_packet();
    asset_pack = hala_em_find_asset_pack_contract_by_kind_in_packet(foundation, kind);
    if (!asset_pack) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "asset package kind is missing its formal asset pack contract");
    }

    hala_em_reset_package_payload(package);
    hala_em_version_default(&package->version);
    hala_em_copy_text(package->package_id, sizeof(package->package_id), package_id);
    hala_em_copy_text(package->asset_pack_id, sizeof(package->asset_pack_id), asset_pack->pack_id);
    hala_em_copy_text(package->asset_path, sizeof(package->asset_path), asset_pack->asset_path);
    package->kind = kind;
    package->contract = *contract;
    package->integration = *integration;

    switch (kind) {
        case HALA_EM_PACKAGE_RESULT_OBJECT:
            status = hala_em_field_object_validate(field_object);
            if (status != HALA_OK) {
                return status;
            }
            status = hala_em_interpretation_report_validate(report);
            if (status != HALA_OK) {
                return status;
            }
            package->phase = field_object->phase;
            package->capability_state = report->capability_state;
            package->workflow_mask = field_object->workflow_mask | report->workflow_mask;
            has_field_payload = 1;
            has_report_payload = 1;
            object_kinds[count++] = HALA_EM_OBJECT_FIELD;
            object_kinds[count++] = HALA_EM_OBJECT_INTERPRETATION_REPORT;
            break;

        case HALA_EM_PACKAGE_SOLVER_CACHE:
            status = hala_em_boundary_excitation_table_validate(boundary_table);
            if (status != HALA_OK) {
                return status;
            }
            status = hala_em_potential_record_validate(potential_record);
            if (status != HALA_OK) {
                return status;
            }
            package->phase = potential_record->phase;
            package->capability_state = HALA_EM_CAPABILITY_INTERNAL_ONLY;
            package->workflow_mask = boundary_table->workflow_mask | potential_record->workflow_mask;
            has_boundary_payload = 1;
            has_potential_payload = 1;
            object_kinds[count++] = HALA_EM_OBJECT_BOUNDARY_TABLE;
            object_kinds[count++] = HALA_EM_OBJECT_POTENTIAL_RECORD;
            break;

        case HALA_EM_PACKAGE_REGRESSION_SAMPLE:
            status = hala_em_field_object_validate(field_object);
            if (status != HALA_OK) {
                return status;
            }
            status = hala_em_boundary_excitation_table_validate(boundary_table);
            if (status != HALA_OK) {
                return status;
            }
            status = hala_em_potential_record_validate(potential_record);
            if (status != HALA_OK) {
                return status;
            }
            status = hala_em_interpretation_report_validate(report);
            if (status != HALA_OK) {
                return status;
            }
            package->phase = field_object->phase;
            package->capability_state = report->capability_state;
            package->workflow_mask =
                field_object->workflow_mask |
                boundary_table->workflow_mask |
                potential_record->workflow_mask |
                report->workflow_mask;
            has_field_payload = 1;
            has_boundary_payload = 1;
            has_potential_payload = 1;
            has_report_payload = 1;
            object_kinds[count++] = HALA_EM_OBJECT_FIELD;
            object_kinds[count++] = HALA_EM_OBJECT_BOUNDARY_TABLE;
            object_kinds[count++] = HALA_EM_OBJECT_POTENTIAL_RECORD;
            object_kinds[count++] = HALA_EM_OBJECT_INTERPRETATION_REPORT;
            break;

        default:
            return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "asset package kind is invalid");
    }

    shape1[0] = count;
    package->object_kinds = hala_array_from_data(object_kinds, 1, shape1, HALA_I32);
    if (!package->object_kinds) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "failed to allocate package object kinds");
    }

    hala_em_describe_flags(
        package->workflow_mask,
        hala_em_workflow_flags,
        sizeof(hala_em_workflow_flags) / sizeof(hala_em_workflow_flags[0]),
        workflow_names,
        sizeof(workflow_names));
    hala_em_describe_flags(
        contract->public_mask,
        hala_em_capability_flags,
        sizeof(hala_em_capability_flags) / sizeof(hala_em_capability_flags[0]),
        public_names,
        sizeof(public_names));
    hala_em_describe_flags(
        contract->internal_mask,
        hala_em_capability_flags,
        sizeof(hala_em_capability_flags) / sizeof(hala_em_capability_flags[0]),
        internal_names,
        sizeof(internal_names));
    hala_em_describe_flags(
        contract->promotion_ready_mask,
        hala_em_capability_flags,
        sizeof(hala_em_capability_flags) / sizeof(hala_em_capability_flags[0]),
        promotion_names,
        sizeof(promotion_names));
    hala_em_describe_string_list(
        foundation->runtime_alignment,
        foundation->runtime_alignment_count,
        runtime_alignment,
        sizeof(runtime_alignment));
    hala_em_describe_string_list(
        foundation->reference_profiles,
        foundation->reference_profile_count,
        reference_profiles,
        sizeof(reference_profiles));
    hala_em_copy_text(
        asset_pack_targets,
        sizeof(asset_pack_targets),
        asset_pack->integration_targets);
    hala_em_describe_reclaim_points(
        foundation->reclaim_points,
        foundation->reclaim_point_count,
        reclaim_points,
        sizeof(reclaim_points));
    hala_em_describe_object_semantics(
        foundation->object_semantics,
        foundation->object_semantic_count,
        object_semantics,
        sizeof(object_semantics));
    hala_em_describe_stage_deliverables(
        foundation->stage_deliverables,
        foundation->stage_deliverable_count,
        stage_deliverables,
        sizeof(stage_deliverables));
    hala_em_describe_external_bridges(
        foundation->external_bridges,
        foundation->external_bridge_count,
        external_bridges,
        sizeof(external_bridges));
    hala_em_describe_relationship_contracts(
        foundation->relationship_contracts,
        foundation->relationship_contract_count,
        relationships,
        sizeof(relationships));
    hala_em_describe_promotion_rules(
        foundation->promotion_rules,
        foundation->promotion_rule_count,
        promotion_rules,
        sizeof(promotion_rules));

    snprintf(
        manifest,
        sizeof(manifest),
        "package_id=%s\n"
        "package_kind=%s\n"
        "asset_pack_id=%s\n"
        "asset_pack_path=%s\n"
        "asset_pack_objects=%s\n"
        "asset_pack_targets=%s\n"
        "asset_pack_state=%s\n"
        "asset_pack_allows_internal_instances=%d\n"
        "foundation_packet=%s\n"
        "foundation_stage=%s\n"
        "phase=%s\n"
        "schema=%u.%u.%u/%u\n"
        "capability_state=%s\n"
        "workflow_mask=0x%08X\n"
        "workflow_names=%s\n"
        "runtime_alignment=%s\n"
        "reference_profiles=%s\n"
        "reclaim_points=%s\n"
        "object_semantics=%s\n"
        "stage_deliverables=%s\n"
        "external_bridges=%s\n"
        "relationships=%s\n"
        "promotion_rules=%s\n"
        "foundation_promotion_target=%s\n"
        "foundation_promotion_ready=%d\n"
        "public_mask=0x%08X\n"
        "public_capabilities=%s\n"
        "internal_mask=0x%08X\n"
        "internal_validation=%s\n"
        "promotion_ready_mask=0x%08X\n"
        "promotion_ready=%s\n"
        "bridge_active=%d\n"
        "bridge_name=%s\n"
        "bridge_scope=%s\n"
        "bridge_replacement_plan=%s\n"
        "bridge_exit_condition=%s\n"
        "workspace_ready=%d\n"
        "scheduler_ready=%d\n"
        "project_ready=%d\n"
        "workspace_entry=%s\n"
        "scheduler_entry=%s\n"
        "project_entry=%s\n"
        "field_manifest_id=%s\n"
        "boundary_manifest_id=%s\n"
        "potential_manifest_id=%s\n"
        "report_manifest_id=%s\n"
        "field_object=%s\n"
        "boundary_table=%s\n"
        "potential_record=%s\n"
        "interpretation_report=%s\n",
        package->package_id,
        hala_em_package_kind_name(kind),
        package->asset_pack_id,
        package->asset_path,
        asset_pack->object_ids,
        asset_pack_targets,
        hala_em_capability_state_name(asset_pack->capability_state),
        asset_pack->allows_internal_instances,
        foundation->packet_id,
        hala_em_stage_name(foundation->stage),
        hala_em_phase_name(package->phase),
        package->version.major,
        package->version.minor,
        package->version.patch,
        package->version.schema_id,
        hala_em_capability_state_name(package->capability_state),
        (unsigned int)package->workflow_mask,
        workflow_names,
        runtime_alignment,
        reference_profiles,
        reclaim_points,
        object_semantics,
        stage_deliverables,
        external_bridges,
        relationships,
        promotion_rules,
        hala_em_stage_name(foundation->readiness->promotion_target),
        foundation->readiness->promotion_ready,
        (unsigned int)contract->public_mask,
        public_names,
        (unsigned int)contract->internal_mask,
        internal_names,
        (unsigned int)contract->promotion_ready_mask,
        promotion_names,
        contract->bridge_plan.active,
        contract->bridge_plan.bridge_name,
        contract->bridge_plan.scope,
        contract->bridge_plan.replacement_plan,
        contract->bridge_plan.exit_condition,
        integration->workspace_ready,
        integration->scheduler_ready,
        integration->project_ready,
        integration->workspace_entry,
        integration->scheduler_entry,
        integration->project_entry,
        has_field_payload ? "em.field_object_manifest" : "",
        has_boundary_payload ? "em.boundary_excitation_table_manifest" : "",
        has_potential_payload ? "em.potential_record_manifest" : "",
        has_report_payload ? "em.interpretation_report_manifest" : "",
        has_field_payload && field_object ? field_object->object_id : "",
        has_boundary_payload && boundary_table ? boundary_table->object_id : "",
        has_potential_payload && potential_record ? potential_record->object_id : "",
        has_report_payload && report ? report->object_id : "");

    package->manifest_utf8 = hala_em_make_text_array(manifest);
    if (!package->manifest_utf8) {
        hala_em_reset_package_payload(package);
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "failed to allocate package manifest");
    }

    return hala_em_asset_package_validate(package);
}

hala_status_t hala_em_asset_package_validate(const hala_em_asset_package_t* package)
{
    hala_status_t status;
    const uint8_t* manifest_bytes;
    const hala_em_asset_pack_contract_t* asset_pack;

    if (!package) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "asset package is null");
    }
    if (!hala_em_version_is_default(&package->version)) {
        return hala_em_fail(HALA_EM_STATUS_VERSION_MISMATCH, "asset package version mismatch");
    }
    if (!hala_em_phase_valid(package->phase)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "asset package phase is invalid");
    }
    if (!hala_em_capability_state_valid(package->capability_state)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "asset package capability state is invalid");
    }
    if (!hala_em_text_present(package->package_id)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "asset package identity is incomplete");
    }
    if (package->kind != HALA_EM_PACKAGE_RESULT_OBJECT &&
        package->kind != HALA_EM_PACKAGE_SOLVER_CACHE &&
        package->kind != HALA_EM_PACKAGE_REGRESSION_SAMPLE) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "asset package kind is invalid");
    }
    if (!hala_em_text_present(package->asset_pack_id) ||
        !hala_em_text_present(package->asset_path)) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "asset package formal asset path is missing");
    }
    if (!package->manifest_utf8 || package->manifest_utf8->dtype != HALA_U8 ||
        package->manifest_utf8->ndim != 1 || package->manifest_utf8->size <= 1) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "asset package manifest is invalid");
    }
    manifest_bytes = (const uint8_t*)package->manifest_utf8->data;
    if (!manifest_bytes || manifest_bytes[package->manifest_utf8->size - 1] != 0u) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "asset package manifest must be nul terminated");
    }
    if (!package->object_kinds || package->object_kinds->dtype != HALA_I32 ||
        package->object_kinds->ndim != 1 || package->object_kinds->size <= 0) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "asset package object list is invalid");
    }
    if (!hala_em_package_object_list_valid(package)) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "asset package object list does not match package kind");
    }
    if ((package->workflow_mask & hala_em_required_workflows) != hala_em_required_workflows) {
        return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP, "asset package workflow coverage is incomplete");
    }
    asset_pack = hala_em_asset_pack_contract_for_package_kind(package->kind);
    if (!asset_pack) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "asset package is missing a declared formal asset pack contract");
    }
    if (strcmp(package->asset_pack_id, asset_pack->pack_id) != 0 ||
        strcmp(package->asset_path, asset_pack->asset_path) != 0) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "asset package route does not match its frozen asset pack contract");
    }
    if ((package->workflow_mask & asset_pack->workflow_mask) != asset_pack->workflow_mask) {
        return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP, "asset package workflow mask does not cover the formal asset pack contract");
    }
    if (!hala_em_asset_pack_contract_accepts_state(asset_pack, package->capability_state)) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "asset package capability state is not allowed by the formal asset pack contract");
    }
    status = hala_em_capability_contract_validate(&package->contract);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_integration_entry_validate(&package->integration);
    if (status != HALA_OK) {
        return status;
    }
    if (package->kind == HALA_EM_PACKAGE_SOLVER_CACHE &&
        package->capability_state == HALA_EM_CAPABILITY_PUBLIC_FREEZE) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "solver cache package must remain internal during freeze stage");
    }
    if (package->kind != HALA_EM_PACKAGE_SOLVER_CACHE &&
        package->capability_state == HALA_EM_CAPABILITY_INTERNAL_ONLY &&
        !package->contract.bridge_plan.active) {
        return hala_em_fail(HALA_EM_STATUS_INTERNAL_ONLY, "public-facing package cannot remain internal without an active bridge plan");
    }
    return HALA_OK;
}

hala_status_t hala_em_asset_package_manifest_format(
    const hala_em_asset_package_t* package,
    char* buffer,
    size_t buffer_size)
{
    const uint8_t* manifest_bytes;
    hala_status_t status;

    if (!buffer || buffer_size == 0) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "asset package format buffer is invalid");
    }
    buffer[0] = '\0';

    status = hala_em_asset_package_validate(package);
    if (status != HALA_OK) {
        return status;
    }

    manifest_bytes = (const uint8_t*)package->manifest_utf8->data;
    if (package->manifest_utf8->size > (int64_t)buffer_size) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "asset package format buffer is too small");
    }
    memcpy(buffer, manifest_bytes, (size_t)package->manifest_utf8->size);
    buffer[buffer_size - 1] = '\0';
    return HALA_OK;
}

static uint64_t hala_em_asset_package_manifest_required_bits(
    const char* line,
    size_t line_len)
{
    uint64_t flags = 0u;

    if (hala_em_manifest_line_has_key_value(line, line_len, "package_id")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PACKAGE_ID;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "package_kind")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PACKAGE_KIND;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "asset_pack_id")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_ASSET_PACK_ID;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "asset_pack_path")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_ASSET_PACK_PATH;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "asset_pack_objects")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_ASSET_PACK_OBJECTS;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "asset_pack_targets")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_ASSET_PACK_TARGETS;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "asset_pack_state")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_ASSET_PACK_STATE;
    }
    if (hala_em_manifest_line_has_key_value(
            line, line_len, "asset_pack_allows_internal_instances")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_ASSET_PACK_ALLOWS_INTERNAL_INSTANCES;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "foundation_packet")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_FOUNDATION_PACKET;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "foundation_stage")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_FOUNDATION_STAGE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "phase")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PHASE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "schema")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_SCHEMA;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "capability_state")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_CAPABILITY_STATE;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workflow_mask")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_WORKFLOW_MASK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workflow_names")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_WORKFLOW_NAMES;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "runtime_alignment")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_RUNTIME_ALIGNMENT;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "reference_profiles")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_REFERENCE_PROFILES;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "reclaim_points")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_RECLAIM_POINTS;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "object_semantics")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_OBJECT_SEMANTICS;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "stage_deliverables")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_STAGE_DELIVERABLES;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "external_bridges")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_EXTERNAL_BRIDGES;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "relationships")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_RELATIONSHIPS;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "promotion_rules")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PROMOTION_RULES;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "foundation_promotion_target")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_FOUNDATION_PROMOTION_TARGET;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "foundation_promotion_ready")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_FOUNDATION_PROMOTION_READY;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "public_mask")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PUBLIC_MASK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "public_capabilities")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PUBLIC_CAPABILITIES;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "internal_mask")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_INTERNAL_MASK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "internal_validation")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_INTERNAL_VALIDATION;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "promotion_ready_mask")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PROMOTION_READY_MASK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "promotion_ready")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PROMOTION_READY;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "bridge_active")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_BRIDGE_ACTIVE;
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_name")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_BRIDGE_NAME;
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_scope")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_BRIDGE_SCOPE;
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_replacement_plan")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_BRIDGE_REPLACEMENT_PLAN;
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_exit_condition")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_BRIDGE_EXIT_CONDITION;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workspace_ready")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_WORKSPACE_READY;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scheduler_ready")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_SCHEDULER_READY;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "project_ready")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PROJECT_READY;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workspace_entry")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_WORKSPACE_ENTRY;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scheduler_entry")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_SCHEDULER_ENTRY;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "project_entry")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PROJECT_ENTRY;
    }
    if (hala_em_manifest_line_has_key(line, line_len, "field_manifest_id")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_FIELD_MANIFEST_ID;
    }
    if (hala_em_manifest_line_has_key(line, line_len, "boundary_manifest_id")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_BOUNDARY_MANIFEST_ID;
    }
    if (hala_em_manifest_line_has_key(line, line_len, "potential_manifest_id")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_POTENTIAL_MANIFEST_ID;
    }
    if (hala_em_manifest_line_has_key(line, line_len, "report_manifest_id")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_REPORT_MANIFEST_ID;
    }
    if (hala_em_manifest_line_has_key(line, line_len, "field_object")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_FIELD_OBJECT;
    }
    if (hala_em_manifest_line_has_key(line, line_len, "boundary_table")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_BOUNDARY_TABLE;
    }
    if (hala_em_manifest_line_has_key(line, line_len, "potential_record")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_POTENTIAL_RECORD;
    }
    if (hala_em_manifest_line_has_key(line, line_len, "interpretation_report")) {
        flags |= HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_INTERPRETATION_REPORT;
    }
    return flags;
}

static hala_status_t hala_em_asset_package_manifest_required_validate(uint64_t flags)
{
    typedef struct {
        uint64_t bit;
        const char* field_name;
    } hala_em_required_u64_desc_t;
    static const hala_em_required_u64_desc_t required_descs[] = {
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PACKAGE_ID, "package_id" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PACKAGE_KIND, "package_kind" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_ASSET_PACK_ID, "asset_pack_id" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_ASSET_PACK_PATH, "asset_pack_path" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_ASSET_PACK_OBJECTS, "asset_pack_objects" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_ASSET_PACK_TARGETS, "asset_pack_targets" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_ASSET_PACK_STATE, "asset_pack_state" },
        {
            HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_ASSET_PACK_ALLOWS_INTERNAL_INSTANCES,
            "asset_pack_allows_internal_instances"
        },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_FOUNDATION_PACKET, "foundation_packet" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_FOUNDATION_STAGE, "foundation_stage" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PHASE, "phase" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_SCHEMA, "schema" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_CAPABILITY_STATE, "capability_state" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_WORKFLOW_MASK, "workflow_mask" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_WORKFLOW_NAMES, "workflow_names" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_RUNTIME_ALIGNMENT, "runtime_alignment" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_REFERENCE_PROFILES, "reference_profiles" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_RECLAIM_POINTS, "reclaim_points" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_OBJECT_SEMANTICS, "object_semantics" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_STAGE_DELIVERABLES, "stage_deliverables" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_EXTERNAL_BRIDGES, "external_bridges" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_RELATIONSHIPS, "relationships" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PROMOTION_RULES, "promotion_rules" },
        {
            HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_FOUNDATION_PROMOTION_TARGET,
            "foundation_promotion_target"
        },
        {
            HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_FOUNDATION_PROMOTION_READY,
            "foundation_promotion_ready"
        },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PUBLIC_MASK, "public_mask" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PUBLIC_CAPABILITIES, "public_capabilities" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_INTERNAL_MASK, "internal_mask" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_INTERNAL_VALIDATION, "internal_validation" },
        {
            HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PROMOTION_READY_MASK,
            "promotion_ready_mask"
        },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PROMOTION_READY, "promotion_ready" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_BRIDGE_ACTIVE, "bridge_active" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_BRIDGE_NAME, "bridge_name" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_BRIDGE_SCOPE, "bridge_scope" },
        {
            HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_BRIDGE_REPLACEMENT_PLAN,
            "bridge_replacement_plan"
        },
        {
            HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_BRIDGE_EXIT_CONDITION,
            "bridge_exit_condition"
        },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_WORKSPACE_READY, "workspace_ready" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_SCHEDULER_READY, "scheduler_ready" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PROJECT_READY, "project_ready" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_WORKSPACE_ENTRY, "workspace_entry" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_SCHEDULER_ENTRY, "scheduler_entry" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_PROJECT_ENTRY, "project_entry" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_FIELD_MANIFEST_ID, "field_manifest_id" },
        {
            HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_BOUNDARY_MANIFEST_ID,
            "boundary_manifest_id"
        },
        {
            HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_POTENTIAL_MANIFEST_ID,
            "potential_manifest_id"
        },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_REPORT_MANIFEST_ID, "report_manifest_id" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_FIELD_OBJECT, "field_object" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_BOUNDARY_TABLE, "boundary_table" },
        { HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_POTENTIAL_RECORD, "potential_record" },
        {
            HALA_EM_ASSET_PACKAGE_MANIFEST_HAS_INTERPRETATION_REPORT,
            "interpretation_report"
        }
    };
    char missing[HALA_EM_REPORT_CAP];
    size_t i;

    missing[0] = '\0';
    for (i = 0; i < HALA_EM_COUNT_OF(required_descs); i++) {
        if ((flags & required_descs[i].bit) == 0u) {
            hala_em_append_token(missing, sizeof(missing), required_descs[i].field_name);
        }
    }
    if (missing[0] != '\0') {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest is missing required fields: %s",
            missing);
    }
    return HALA_OK;
}

static hala_status_t hala_em_asset_package_manifest_summary_apply_line(
    hala_em_asset_package_manifest_summary_t* summary,
    const char* line,
    size_t line_len)
{
    char value[HALA_EM_REPORT_CAP];
    unsigned int mask = 0u;
    int major = 0;
    int minor = 0;
    int patch = 0;
    int schema_id = 0;
    char tail = '\0';
    hala_status_t status;

    if (!summary || !line) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "package_id")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "package_id",
            0,
            summary->package_id,
            sizeof(summary->package_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "package_kind")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "package_kind",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (!hala_em_package_kind_from_name(value, &summary->package_kind)) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "asset package manifest package_kind is invalid");
        }
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "asset_pack_id")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "asset_pack_id",
            0,
            summary->asset_pack_id,
            sizeof(summary->asset_pack_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "asset_pack_path")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "asset_pack_path",
            0,
            summary->asset_pack_path,
            sizeof(summary->asset_pack_path));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "asset_pack_objects")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "asset_pack_objects",
            0,
            summary->asset_pack_objects,
            sizeof(summary->asset_pack_objects));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "asset_pack_targets")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "asset_pack_targets",
            0,
            summary->asset_pack_targets,
            sizeof(summary->asset_pack_targets));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "asset_pack_state")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "asset_pack_state",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (!hala_em_capability_state_from_name(value, &summary->asset_pack_state)) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "asset package manifest asset_pack_state is invalid");
        }
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(
            line, line_len, "asset_pack_allows_internal_instances")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "asset_pack_allows_internal_instances",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (strcmp(value, "0") == 0) {
            summary->asset_pack_allows_internal_instances = 0;
            return HALA_OK;
        }
        if (strcmp(value, "1") == 0) {
            summary->asset_pack_allows_internal_instances = 1;
            return HALA_OK;
        }
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest asset_pack_allows_internal_instances is invalid");
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "foundation_packet")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "foundation_packet",
            0,
            summary->foundation_packet,
            sizeof(summary->foundation_packet));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "foundation_stage")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "foundation_stage",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (!hala_em_stage_from_name(value, &summary->foundation_stage)) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "asset package manifest foundation_stage is invalid");
        }
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "phase")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "phase",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (!hala_em_phase_from_name(value, &summary->phase)) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "asset package manifest phase is invalid");
        }
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "schema")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "schema",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (sscanf(value, "%d.%d.%d/%d%c", &major, &minor, &patch, &schema_id, &tail) != 4 ||
            major < 0 || minor < 0 || patch < 0 || schema_id < 0) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "asset package manifest schema is invalid");
        }
        summary->version.major = (uint16_t)major;
        summary->version.minor = (uint16_t)minor;
        summary->version.patch = (uint16_t)patch;
        summary->version.schema_id = (uint16_t)schema_id;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "capability_state")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "capability_state",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (!hala_em_capability_state_from_name(value, &summary->capability_state)) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "asset package manifest capability_state is invalid");
        }
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workflow_mask")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "workflow_mask",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (sscanf(value, "0x%X%c", &mask, &tail) != 1) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "asset package manifest workflow_mask is invalid");
        }
        summary->workflow_mask = (uint32_t)mask;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workflow_names")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "workflow_names",
            0,
            summary->workflow_names,
            sizeof(summary->workflow_names));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "runtime_alignment")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "runtime_alignment",
            0,
            summary->runtime_alignment,
            sizeof(summary->runtime_alignment));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "reference_profiles")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "reference_profiles",
            0,
            summary->reference_profiles,
            sizeof(summary->reference_profiles));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "reclaim_points")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "reclaim_points",
            0,
            summary->reclaim_points,
            sizeof(summary->reclaim_points));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "object_semantics")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "object_semantics",
            0,
            summary->object_semantics,
            sizeof(summary->object_semantics));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "stage_deliverables")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "stage_deliverables",
            0,
            summary->stage_deliverables,
            sizeof(summary->stage_deliverables));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "external_bridges")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "external_bridges",
            0,
            summary->external_bridges,
            sizeof(summary->external_bridges));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "relationships")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "relationships",
            0,
            summary->relationships,
            sizeof(summary->relationships));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "promotion_rules")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "promotion_rules",
            0,
            summary->promotion_rules,
            sizeof(summary->promotion_rules));
    }
    if (hala_em_manifest_line_has_key_value(
            line, line_len, "foundation_promotion_target")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "foundation_promotion_target",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (!hala_em_stage_from_name(value, &summary->foundation_promotion_target)) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "asset package manifest foundation_promotion_target is invalid");
        }
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(
            line, line_len, "foundation_promotion_ready")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "foundation_promotion_ready",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (strcmp(value, "0") == 0) {
            summary->foundation_promotion_ready = 0;
            return HALA_OK;
        }
        if (strcmp(value, "1") == 0) {
            summary->foundation_promotion_ready = 1;
            return HALA_OK;
        }
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest foundation_promotion_ready is invalid");
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "public_mask")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "public_mask",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (sscanf(value, "0x%X%c", &mask, &tail) != 1) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "asset package manifest public_mask is invalid");
        }
        summary->public_mask = (uint32_t)mask;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "public_capabilities")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "public_capabilities",
            0,
            summary->public_capabilities,
            sizeof(summary->public_capabilities));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "internal_mask")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "internal_mask",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (sscanf(value, "0x%X%c", &mask, &tail) != 1) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "asset package manifest internal_mask is invalid");
        }
        summary->internal_mask = (uint32_t)mask;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "internal_validation")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "internal_validation",
            0,
            summary->internal_validation,
            sizeof(summary->internal_validation));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "promotion_ready_mask")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "promotion_ready_mask",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (sscanf(value, "0x%X%c", &mask, &tail) != 1) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "asset package manifest promotion_ready_mask is invalid");
        }
        summary->promotion_ready_mask = (uint32_t)mask;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "promotion_ready")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "promotion_ready",
            0,
            summary->promotion_ready,
            sizeof(summary->promotion_ready));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "bridge_active")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "bridge_active",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (strcmp(value, "0") == 0) {
            summary->bridge_active = 0;
            return HALA_OK;
        }
        if (strcmp(value, "1") == 0) {
            summary->bridge_active = 1;
            return HALA_OK;
        }
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest bridge_active is invalid");
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_name")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "bridge_name",
            1,
            summary->bridge_name,
            sizeof(summary->bridge_name));
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_scope")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "bridge_scope",
            1,
            summary->bridge_scope,
            sizeof(summary->bridge_scope));
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_replacement_plan")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "bridge_replacement_plan",
            1,
            summary->bridge_replacement_plan,
            sizeof(summary->bridge_replacement_plan));
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_exit_condition")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "bridge_exit_condition",
            1,
            summary->bridge_exit_condition,
            sizeof(summary->bridge_exit_condition));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workspace_ready")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "workspace_ready",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (strcmp(value, "0") == 0) {
            summary->workspace_ready = 0;
            return HALA_OK;
        }
        if (strcmp(value, "1") == 0) {
            summary->workspace_ready = 1;
            return HALA_OK;
        }
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest workspace_ready is invalid");
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scheduler_ready")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "scheduler_ready",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (strcmp(value, "0") == 0) {
            summary->scheduler_ready = 0;
            return HALA_OK;
        }
        if (strcmp(value, "1") == 0) {
            summary->scheduler_ready = 1;
            return HALA_OK;
        }
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest scheduler_ready is invalid");
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "project_ready")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "project_ready",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (strcmp(value, "0") == 0) {
            summary->project_ready = 0;
            return HALA_OK;
        }
        if (strcmp(value, "1") == 0) {
            summary->project_ready = 1;
            return HALA_OK;
        }
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest project_ready is invalid");
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workspace_entry")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "workspace_entry",
            0,
            summary->workspace_entry,
            sizeof(summary->workspace_entry));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scheduler_entry")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "scheduler_entry",
            0,
            summary->scheduler_entry,
            sizeof(summary->scheduler_entry));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "project_entry")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "project_entry",
            0,
            summary->project_entry,
            sizeof(summary->project_entry));
    }
    if (hala_em_manifest_line_has_key(line, line_len, "field_manifest_id")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "field_manifest_id",
            1,
            summary->field_manifest_id,
            sizeof(summary->field_manifest_id));
    }
    if (hala_em_manifest_line_has_key(line, line_len, "boundary_manifest_id")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "boundary_manifest_id",
            1,
            summary->boundary_manifest_id,
            sizeof(summary->boundary_manifest_id));
    }
    if (hala_em_manifest_line_has_key(line, line_len, "potential_manifest_id")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "potential_manifest_id",
            1,
            summary->potential_manifest_id,
            sizeof(summary->potential_manifest_id));
    }
    if (hala_em_manifest_line_has_key(line, line_len, "report_manifest_id")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "report_manifest_id",
            1,
            summary->report_manifest_id,
            sizeof(summary->report_manifest_id));
    }
    if (hala_em_manifest_line_has_key(line, line_len, "field_object")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "field_object",
            1,
            summary->field_object,
            sizeof(summary->field_object));
    }
    if (hala_em_manifest_line_has_key(line, line_len, "boundary_table")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "boundary_table",
            1,
            summary->boundary_table,
            sizeof(summary->boundary_table));
    }
    if (hala_em_manifest_line_has_key(line, line_len, "potential_record")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "potential_record",
            1,
            summary->potential_record,
            sizeof(summary->potential_record));
    }
    if (hala_em_manifest_line_has_key(line, line_len, "interpretation_report")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "interpretation_report",
            1,
            summary->interpretation_report,
            sizeof(summary->interpretation_report));
    }
    return HALA_OK;
}

static hala_status_t hala_em_asset_package_manifest_summary_validate(
    const hala_em_asset_package_manifest_summary_t* summary)
{
    const hala_em_foundation_packet_t* packet;
    const hala_em_asset_pack_contract_t* asset_pack;
    hala_em_capability_contract_t contract;
    hala_em_integration_entry_t integration;
    char expected[HALA_EM_REPORT_CAP];
    hala_status_t status;

    if (!summary) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_em_foundation_packet_validate();
    if (status != HALA_OK) {
        return status;
    }
    packet = hala_em_foundation_packet();
    if (!hala_em_text_present(summary->package_id)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest package_id is empty");
    }

    asset_pack = hala_em_find_asset_pack_contract_by_kind_in_packet(
        packet,
        summary->package_kind);
    if (!asset_pack) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest package_kind is unknown");
    }
    if (strcmp(summary->asset_pack_id, asset_pack->pack_id) != 0 ||
        strcmp(summary->asset_pack_path, asset_pack->asset_path) != 0 ||
        strcmp(summary->asset_pack_objects, asset_pack->object_ids) != 0 ||
        strcmp(summary->asset_pack_targets, asset_pack->integration_targets) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest asset pack contract drifted");
    }
    if (!hala_em_capability_state_valid(summary->asset_pack_state) ||
        summary->asset_pack_state != asset_pack->capability_state) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest asset_pack_state does not match the frozen asset pack contract");
    }
    if (!hala_em_binary_flag_valid(summary->asset_pack_allows_internal_instances) ||
        summary->asset_pack_allows_internal_instances !=
            asset_pack->allows_internal_instances) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest asset_pack_allows_internal_instances does not match the frozen asset pack contract");
    }
    if (strcmp(summary->foundation_packet, packet->packet_id) != 0 ||
        summary->foundation_stage != packet->stage) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest foundation packet reference drifted");
    }
    if (!hala_em_phase_valid(summary->phase)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest phase is invalid");
    }
    if (!hala_em_version_is_default(&summary->version)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest schema does not match the frozen version");
    }
    if (!hala_em_capability_state_valid(summary->capability_state)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest capability_state is invalid");
    }
    if ((summary->workflow_mask & ~hala_em_required_workflows) != 0u ||
        (summary->workflow_mask & hala_em_required_workflows) != hala_em_required_workflows) {
        return hala_em_fail(
            HALA_EM_STATUS_WORKFLOW_GAP,
            "asset package manifest workflow coverage is incomplete");
    }
    if ((summary->workflow_mask & asset_pack->workflow_mask) != asset_pack->workflow_mask) {
        return hala_em_fail(
            HALA_EM_STATUS_WORKFLOW_GAP,
            "asset package manifest workflow mask does not cover the frozen asset pack contract");
    }
    hala_em_describe_flags(
        summary->workflow_mask,
        hala_em_workflow_flags,
        HALA_EM_COUNT_OF(hala_em_workflow_flags),
        expected,
        sizeof(expected));
    if (strcmp(summary->workflow_names, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest workflow_names drifted");
    }
    hala_em_describe_string_list(
        packet->runtime_alignment,
        packet->runtime_alignment_count,
        expected,
        sizeof(expected));
    if (strcmp(summary->runtime_alignment, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest runtime_alignment drifted");
    }
    hala_em_describe_string_list(
        packet->reference_profiles,
        packet->reference_profile_count,
        expected,
        sizeof(expected));
    if (strcmp(summary->reference_profiles, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest reference_profiles drifted");
    }
    hala_em_describe_reclaim_points(
        packet->reclaim_points,
        packet->reclaim_point_count,
        expected,
        sizeof(expected));
    if (strcmp(summary->reclaim_points, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest reclaim_points drifted");
    }
    hala_em_describe_object_semantics(
        packet->object_semantics,
        packet->object_semantic_count,
        expected,
        sizeof(expected));
    if (strcmp(summary->object_semantics, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest object_semantics drifted");
    }
    hala_em_describe_stage_deliverables(
        packet->stage_deliverables,
        packet->stage_deliverable_count,
        expected,
        sizeof(expected));
    if (strcmp(summary->stage_deliverables, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest stage_deliverables drifted");
    }
    hala_em_describe_external_bridges(
        packet->external_bridges,
        packet->external_bridge_count,
        expected,
        sizeof(expected));
    if (strcmp(summary->external_bridges, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest external_bridges drifted");
    }
    hala_em_describe_relationship_contracts(
        packet->relationship_contracts,
        packet->relationship_contract_count,
        expected,
        sizeof(expected));
    if (strcmp(summary->relationships, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest relationships drifted");
    }
    hala_em_describe_promotion_rules(
        packet->promotion_rules,
        packet->promotion_rule_count,
        expected,
        sizeof(expected));
    if (strcmp(summary->promotion_rules, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest promotion_rules drifted");
    }
    if (!hala_em_binary_flag_valid(summary->foundation_promotion_ready) ||
        summary->foundation_promotion_target != packet->readiness->promotion_target ||
        summary->foundation_promotion_ready != packet->readiness->promotion_ready) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest promotion target drifted");
    }

    memset(&contract, 0, sizeof(contract));
    hala_em_copy_text(
        contract.contract_id,
        sizeof(contract.contract_id),
        "em.asset_package_manifest.contract");
    contract.public_mask = summary->public_mask;
    contract.internal_mask = summary->internal_mask;
    contract.promotion_ready_mask = summary->promotion_ready_mask;
    contract.bridge_plan.active = summary->bridge_active;
    hala_em_copy_text(
        contract.bridge_plan.bridge_name,
        sizeof(contract.bridge_plan.bridge_name),
        summary->bridge_name);
    hala_em_copy_text(
        contract.bridge_plan.scope,
        sizeof(contract.bridge_plan.scope),
        summary->bridge_scope);
    hala_em_copy_text(
        contract.bridge_plan.replacement_plan,
        sizeof(contract.bridge_plan.replacement_plan),
        summary->bridge_replacement_plan);
    hala_em_copy_text(
        contract.bridge_plan.exit_condition,
        sizeof(contract.bridge_plan.exit_condition),
        summary->bridge_exit_condition);
    status = hala_em_capability_contract_validate(&contract);
    if (status != HALA_OK) {
        return status;
    }
    hala_em_describe_flags(
        summary->public_mask,
        hala_em_capability_flags,
        HALA_EM_COUNT_OF(hala_em_capability_flags),
        expected,
        sizeof(expected));
    if (strcmp(summary->public_capabilities, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest public_capabilities drifted");
    }
    hala_em_describe_flags(
        summary->internal_mask,
        hala_em_capability_flags,
        HALA_EM_COUNT_OF(hala_em_capability_flags),
        expected,
        sizeof(expected));
    if (strcmp(summary->internal_validation, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest internal_validation drifted");
    }
    hala_em_describe_flags(
        summary->promotion_ready_mask,
        hala_em_capability_flags,
        HALA_EM_COUNT_OF(hala_em_capability_flags),
        expected,
        sizeof(expected));
    if (strcmp(summary->promotion_ready, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest promotion_ready drifted");
    }
    if (!hala_em_asset_pack_contract_accepts_state(asset_pack, summary->capability_state)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest capability_state is not allowed by the frozen asset pack contract");
    }
    if (!hala_em_binary_flag_valid(summary->bridge_active)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest bridge_active is invalid");
    }
    if (summary->bridge_active) {
        if (!packet->external_bridge_plan ||
            strcmp(summary->bridge_name, packet->external_bridge_plan->bridge_name) != 0 ||
            strcmp(summary->bridge_scope, packet->external_bridge_plan->scope) != 0 ||
            strcmp(summary->bridge_replacement_plan,
                   packet->external_bridge_plan->replacement_plan) != 0 ||
            strcmp(summary->bridge_exit_condition,
                   packet->external_bridge_plan->exit_condition) != 0) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "asset package manifest bridge descriptor drifted");
        }
    } else if (hala_em_text_present(summary->bridge_name) ||
               hala_em_text_present(summary->bridge_scope) ||
               hala_em_text_present(summary->bridge_replacement_plan) ||
               hala_em_text_present(summary->bridge_exit_condition)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest bridge descriptor must stay empty when bridge_active is 0");
    }

    memset(&integration, 0, sizeof(integration));
    integration.workspace_ready = summary->workspace_ready;
    integration.scheduler_ready = summary->scheduler_ready;
    integration.project_ready = summary->project_ready;
    hala_em_copy_text(
        integration.workspace_entry,
        sizeof(integration.workspace_entry),
        summary->workspace_entry);
    hala_em_copy_text(
        integration.scheduler_entry,
        sizeof(integration.scheduler_entry),
        summary->scheduler_entry);
    hala_em_copy_text(
        integration.project_entry,
        sizeof(integration.project_entry),
        summary->project_entry);
    status = hala_em_integration_entry_validate(&integration);
    if (status != HALA_OK) {
        return status;
    }

    switch (summary->package_kind) {
        case HALA_EM_PACKAGE_RESULT_OBJECT:
            if (strcmp(summary->field_manifest_id, "em.field_object_manifest") != 0 ||
                hala_em_text_present(summary->boundary_manifest_id) ||
                hala_em_text_present(summary->potential_manifest_id) ||
                strcmp(summary->report_manifest_id, "em.interpretation_report_manifest") != 0 ||
                !hala_em_text_present(summary->field_object) ||
                hala_em_text_present(summary->boundary_table) ||
                hala_em_text_present(summary->potential_record) ||
                !hala_em_text_present(summary->interpretation_report)) {
                return hala_em_fail(
                    HALA_EM_STATUS_PACKAGE_FAIL,
                    "asset package manifest result package object payload is invalid");
            }
            break;

        case HALA_EM_PACKAGE_SOLVER_CACHE:
            if (hala_em_text_present(summary->field_manifest_id) ||
                strcmp(summary->boundary_manifest_id,
                       "em.boundary_excitation_table_manifest") != 0 ||
                strcmp(summary->potential_manifest_id, "em.potential_record_manifest") != 0 ||
                hala_em_text_present(summary->report_manifest_id) ||
                hala_em_text_present(summary->field_object) ||
                !hala_em_text_present(summary->boundary_table) ||
                !hala_em_text_present(summary->potential_record) ||
                hala_em_text_present(summary->interpretation_report)) {
                return hala_em_fail(
                    HALA_EM_STATUS_PACKAGE_FAIL,
                    "asset package manifest solver cache object payload is invalid");
            }
            if (summary->capability_state != HALA_EM_CAPABILITY_INTERNAL_ONLY) {
                return hala_em_fail(
                    HALA_EM_STATUS_PACKAGE_FAIL,
                    "asset package manifest solver cache capability_state must stay internal_only");
            }
            break;

        case HALA_EM_PACKAGE_REGRESSION_SAMPLE:
            if (strcmp(summary->field_manifest_id, "em.field_object_manifest") != 0 ||
                strcmp(summary->boundary_manifest_id,
                       "em.boundary_excitation_table_manifest") != 0 ||
                strcmp(summary->potential_manifest_id, "em.potential_record_manifest") != 0 ||
                strcmp(summary->report_manifest_id, "em.interpretation_report_manifest") != 0 ||
                !hala_em_text_present(summary->field_object) ||
                !hala_em_text_present(summary->boundary_table) ||
                !hala_em_text_present(summary->potential_record) ||
                !hala_em_text_present(summary->interpretation_report)) {
                return hala_em_fail(
                    HALA_EM_STATUS_PACKAGE_FAIL,
                    "asset package manifest regression package object payload is invalid");
            }
            break;

        default:
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "asset package manifest package_kind is invalid");
    }

    if (summary->package_kind != HALA_EM_PACKAGE_SOLVER_CACHE &&
        summary->capability_state == HALA_EM_CAPABILITY_INTERNAL_ONLY &&
        !summary->bridge_active) {
        return hala_em_fail(
            HALA_EM_STATUS_INTERNAL_ONLY,
            "asset package manifest public-facing package cannot remain internal without an active bridge plan");
    }
    return HALA_OK;
}

hala_status_t hala_em_asset_package_manifest_parse(
    const char* manifest,
    hala_em_asset_package_manifest_summary_t* summary)
{
    const char* line;
    uint64_t required_flags = 0u;
    hala_status_t status;

    if (!hala_em_text_present(manifest) || !summary) {
        return HALA_ERR_INVALID_ARG;
    }

    memset(summary, 0, sizeof(*summary));
    line = manifest;
    while (*line != '\0') {
        const char* line_end = strchr(line, '\n');
        size_t line_len = line_end ? (size_t)(line_end - line) : strlen(line);

        if (line_len > 0) {
            status = hala_em_asset_package_manifest_summary_apply_line(
                summary,
                line,
                line_len);
            if (status != HALA_OK) {
                memset(summary, 0, sizeof(*summary));
                return status;
            }
            required_flags |= hala_em_asset_package_manifest_required_bits(line, line_len);
        }
        if (!line_end) {
            break;
        }
        line = line_end + 1;
    }

    status = hala_em_asset_package_manifest_required_validate(required_flags);
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
        return status;
    }
    status = hala_em_asset_package_manifest_summary_validate(summary);
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
        return status;
    }
    return HALA_OK;
}

hala_status_t hala_em_asset_package_manifest_read(
    const hala_em_asset_package_t* package,
    hala_em_asset_package_manifest_summary_t* summary)
{
    hala_em_asset_package_manifest_summary_t parsed;
    char manifest[HALA_EM_MANIFEST_CAP];
    hala_status_t status;

    if (!summary) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "asset package manifest summary is invalid");
    }

    memset(summary, 0, sizeof(*summary));
    memset(&parsed, 0, sizeof(parsed));

    status = hala_em_asset_package_manifest_format(package, manifest, sizeof(manifest));
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_asset_package_manifest_parse(manifest, &parsed);
    if (status != HALA_OK) {
        return status;
    }
    if (!package) {
        return hala_em_fail(
            HALA_EM_STATUS_INVALID_OBJECT,
            "asset package manifest package is null");
    }
    if (strcmp(parsed.package_id, package->package_id) != 0 ||
        parsed.package_kind != package->kind ||
        strcmp(parsed.asset_pack_id, package->asset_pack_id) != 0 ||
        strcmp(parsed.asset_pack_path, package->asset_path) != 0 ||
        parsed.phase != package->phase ||
        parsed.version.major != package->version.major ||
        parsed.version.minor != package->version.minor ||
        parsed.version.patch != package->version.patch ||
        parsed.version.schema_id != package->version.schema_id ||
        parsed.capability_state != package->capability_state ||
        parsed.workflow_mask != package->workflow_mask ||
        parsed.public_mask != package->contract.public_mask ||
        parsed.internal_mask != package->contract.internal_mask ||
        parsed.promotion_ready_mask != package->contract.promotion_ready_mask ||
        parsed.bridge_active != package->contract.bridge_plan.active ||
        strcmp(parsed.bridge_name, package->contract.bridge_plan.bridge_name) != 0 ||
        strcmp(parsed.bridge_scope, package->contract.bridge_plan.scope) != 0 ||
        strcmp(parsed.bridge_replacement_plan,
               package->contract.bridge_plan.replacement_plan) != 0 ||
        strcmp(parsed.bridge_exit_condition,
               package->contract.bridge_plan.exit_condition) != 0 ||
        parsed.workspace_ready != package->integration.workspace_ready ||
        parsed.scheduler_ready != package->integration.scheduler_ready ||
        parsed.project_ready != package->integration.project_ready ||
        strcmp(parsed.workspace_entry, package->integration.workspace_entry) != 0 ||
        strcmp(parsed.scheduler_entry, package->integration.scheduler_entry) != 0 ||
        strcmp(parsed.project_entry, package->integration.project_entry) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "asset package manifest drifted from the package fields");
    }

    *summary = parsed;
    return HALA_OK;
}

hala_status_t hala_em_asset_package_manifest_binding_resolve(
    const hala_em_asset_package_manifest_summary_t* summary,
    hala_em_asset_package_manifest_binding_t* binding)
{
    const hala_em_foundation_packet_t* packet;
    hala_status_t status;

    if (!binding) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "asset package manifest binding is invalid");
    }

    memset(binding, 0, sizeof(*binding));
    if (!summary) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "asset package manifest binding summary is invalid");
    }

    status = hala_em_asset_package_manifest_summary_validate(summary);
    if (status != HALA_OK) {
        return status;
    }

    packet = hala_em_foundation_packet();
    binding->asset_pack = hala_em_find_asset_pack_contract_by_kind_in_packet(
        packet,
        summary->package_kind);
    if (!binding->asset_pack) {
        return hala_em_fail(
            HALA_EM_STATUS_DELIVERABLE_GAP,
            "asset package manifest binding is missing a frozen asset pack contract");
    }

    switch (summary->package_kind) {
        case HALA_EM_PACKAGE_RESULT_OBJECT:
            status = hala_em_formal_object_manifest_binding_resolve_from_object_id(
                "field_object",
                &binding->field_object);
            if (status != HALA_OK) {
                memset(binding, 0, sizeof(*binding));
                return status;
            }
            status = hala_em_formal_object_manifest_binding_resolve_from_object_id(
                "interpretation_report",
                &binding->interpretation_report);
            if (status != HALA_OK) {
                memset(binding, 0, sizeof(*binding));
                return status;
            }
            break;

        case HALA_EM_PACKAGE_SOLVER_CACHE:
            status = hala_em_formal_object_manifest_binding_resolve_from_object_id(
                "boundary_excitation_table",
                &binding->boundary_table);
            if (status != HALA_OK) {
                memset(binding, 0, sizeof(*binding));
                return status;
            }
            status = hala_em_formal_object_manifest_binding_resolve_from_object_id(
                "potential_record",
                &binding->potential_record);
            if (status != HALA_OK) {
                memset(binding, 0, sizeof(*binding));
                return status;
            }
            break;

        case HALA_EM_PACKAGE_REGRESSION_SAMPLE:
            status = hala_em_formal_object_manifest_binding_resolve_from_object_id(
                "field_object",
                &binding->field_object);
            if (status != HALA_OK) {
                memset(binding, 0, sizeof(*binding));
                return status;
            }
            status = hala_em_formal_object_manifest_binding_resolve_from_object_id(
                "boundary_excitation_table",
                &binding->boundary_table);
            if (status != HALA_OK) {
                memset(binding, 0, sizeof(*binding));
                return status;
            }
            status = hala_em_formal_object_manifest_binding_resolve_from_object_id(
                "potential_record",
                &binding->potential_record);
            if (status != HALA_OK) {
                memset(binding, 0, sizeof(*binding));
                return status;
            }
            status = hala_em_formal_object_manifest_binding_resolve_from_object_id(
                "interpretation_report",
                &binding->interpretation_report);
            if (status != HALA_OK) {
                memset(binding, 0, sizeof(*binding));
                return status;
            }
            break;

        default:
            memset(binding, 0, sizeof(*binding));
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "asset package manifest binding package_kind is invalid");
    }

    return HALA_OK;
}

hala_status_t hala_em_regression_package_case_manifest_format(
    const hala_em_asset_package_t* package,
    char* buffer,
    size_t buffer_size)
{
    const char* manifest_text;
    const char* line;
    size_t prefix_len;
    size_t used = 0;
    uint32_t required_flags = 0u;
    hala_status_t status;
    int found_case_manifest = 0;

    if (!buffer || buffer_size == 0) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "regression package case manifest buffer is invalid");
    }
    buffer[0] = '\0';

    status = hala_em_asset_package_validate(package);
    if (status != HALA_OK) {
        return status;
    }
    if (package->kind != HALA_EM_PACKAGE_REGRESSION_SAMPLE) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package case manifest is only available on regression sample packages");
    }

    manifest_text = (const char*)package->manifest_utf8->data;
    prefix_len = strlen(HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX);
    line = manifest_text;
    while (*line != '\0') {
        const char* line_end = strchr(line, '\n');
        size_t line_len = line_end ? (size_t)(line_end - line) : strlen(line);

        if (hala_em_prefix_matches(line, HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX)) {
            const char* case_line = line + prefix_len;
            size_t case_line_len = line_len - prefix_len;

            if (line_len <= prefix_len) {
                buffer[0] = '\0';
                return hala_em_fail(
                    HALA_EM_STATUS_PACKAGE_FAIL,
                    "regression package contains an empty embedded case manifest line");
            }
            status = hala_em_buffer_append(
                buffer,
                buffer_size,
                &used,
                "%.*s\n",
                (int)case_line_len,
                case_line);
            if (status != HALA_OK) {
                buffer[0] = '\0';
                return hala_em_fail(
                    HALA_ERR_INVALID_ARG,
                    "regression package case manifest buffer is too small");
            }
            required_flags |=
                hala_em_regression_case_manifest_required_bits(case_line, case_line_len);
            found_case_manifest = 1;
        }
        if (!line_end) {
            break;
        }
        line = line_end + 1;
    }

    if (!found_case_manifest) {
        buffer[0] = '\0';
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "regression package is missing the embedded case manifest");
    }
    status = hala_em_regression_case_manifest_required_validate(required_flags);
    if (status != HALA_OK) {
        buffer[0] = '\0';
        return status;
    }
    return HALA_OK;
}

hala_status_t hala_em_regression_case_manifest_parse(
    const char* manifest,
    hala_em_regression_case_manifest_summary_t* summary)
{
    const char* line;
    hala_status_t status;
    uint32_t required_flags = 0u;

    if (!hala_em_text_present(manifest) || !summary) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "regression case manifest parse inputs are invalid");
    }

    memset(summary, 0, sizeof(*summary));

    line = manifest;
    while (*line != '\0') {
        const char* line_end = strchr(line, '\n');
        size_t line_len = line_end ? (size_t)(line_end - line) : strlen(line);

        if (line_len > 0) {
            status = hala_em_regression_case_manifest_summary_apply_line(
                summary,
                line,
                line_len);
            if (status != HALA_OK) {
                memset(summary, 0, sizeof(*summary));
                return status;
            }
            required_flags |= hala_em_regression_case_manifest_required_bits(
                line,
                line_len);
        }
        if (!line_end) {
            break;
        }
        line = line_end + 1;
    }

    status = hala_em_regression_case_manifest_required_validate(required_flags);
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
        return status;
    }
    status = hala_em_regression_case_manifest_summary_validate(summary);
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
        return status;
    }
    return HALA_OK;
}

hala_status_t hala_em_regression_package_case_manifest_parse(
    const hala_em_asset_package_t* package,
    hala_em_regression_case_manifest_summary_t* summary)
{
    char manifest[HALA_EM_MANIFEST_CAP];
    hala_em_regression_case_manifest_summary_t parsed;
    hala_status_t status;

    if (!summary) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "regression package case manifest summary is invalid");
    }

    memset(summary, 0, sizeof(*summary));
    memset(&parsed, 0, sizeof(parsed));
    status = hala_em_regression_package_case_manifest_extract(
        package,
        manifest,
        sizeof(manifest),
        &parsed);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_em_regression_case_manifest_summary_validate(&parsed);
    if (status != HALA_OK) {
        return status;
    }

    *summary = parsed;
    return HALA_OK;
}

hala_status_t hala_em_regression_package_case_manifest_read(
    const hala_em_asset_package_t* package,
    hala_em_regression_case_manifest_summary_t* summary)
{
    hala_status_t status;

    if (!summary) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "regression package case manifest summary is invalid");
    }
    status = hala_em_regression_package_case_manifest_parse(package, summary);
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
    }
    return status;
}

hala_status_t hala_em_regression_case_manifest_binding_resolve(
    const hala_em_regression_case_manifest_summary_t* summary,
    hala_em_case_manifest_binding_t* binding)
{
    hala_status_t status;

    if (!binding) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "regression package case manifest binding is invalid");
    }

    memset(binding, 0, sizeof(*binding));
    if (!summary) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "regression package case manifest binding summary is invalid");
    }

    status = hala_em_regression_case_manifest_summary_validate(summary);
    if (status != HALA_OK) {
        return status;
    }
    return hala_em_case_manifest_binding_resolve_from_ids(
        summary->case_id,
        summary->scenario,
        summary->workspace_route,
        summary->scheduler_route,
        summary->project_route,
        binding);
}

hala_status_t hala_em_regression_case_manifest_handoff_build(
    const hala_em_regression_case_manifest_summary_t* summary,
    hala_em_regression_case_handoff_t* handoff)
{
    hala_em_case_manifest_binding_t binding;
    hala_status_t status;

    if (!handoff) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "regression package case handoff is invalid");
    }

    memset(handoff, 0, sizeof(*handoff));
    if (!summary) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "regression package case handoff summary is invalid");
    }

    memset(&binding, 0, sizeof(binding));
    status = hala_em_regression_case_manifest_binding_resolve(summary, &binding);
    if (status != HALA_OK) {
        return status;
    }

    handoff->integration.workspace_ready = 1;
    handoff->integration.scheduler_ready = 1;
    handoff->integration.project_ready = 1;
    hala_em_copy_text(
        handoff->integration.workspace_entry,
        sizeof(handoff->integration.workspace_entry),
        summary->workspace_entry);
    hala_em_copy_text(
        handoff->integration.scheduler_entry,
        sizeof(handoff->integration.scheduler_entry),
        summary->scheduler_entry);
    hala_em_copy_text(
        handoff->integration.project_entry,
        sizeof(handoff->integration.project_entry),
        summary->project_entry);
    handoff->acceptance_case = *binding.acceptance_case;
    handoff->sample_spec = summary->sample_spec;
    handoff->template_asset = *binding.template_asset;
    handoff->workspace_route = *binding.workspace_route;
    handoff->scheduler_route = *binding.scheduler_route;
    handoff->project_route = *binding.project_route;
    hala_em_bridge_plan_none(&handoff->bridge_plan);
    if (summary->bridge_active) {
        handoff->bridge_plan.active = 1;
        hala_em_copy_text(
            handoff->bridge_plan.bridge_name,
            sizeof(handoff->bridge_plan.bridge_name),
            summary->bridge_name);
        hala_em_copy_text(
            handoff->bridge_plan.scope,
            sizeof(handoff->bridge_plan.scope),
            summary->bridge_scope);
        hala_em_copy_text(
            handoff->bridge_plan.replacement_plan,
            sizeof(handoff->bridge_plan.replacement_plan),
            summary->bridge_replacement_plan);
        hala_em_copy_text(
            handoff->bridge_plan.exit_condition,
            sizeof(handoff->bridge_plan.exit_condition),
            summary->bridge_exit_condition);
    }
    hala_em_case_handoff_set_runtime_fields(
        handoff,
        &summary->gate,
        &summary->budget,
        &summary->measured,
        summary->acceptance_status,
        summary->acceptance_completeness,
        summary->acceptance_relative_linf,
        summary->acceptance_performance,
        summary->acceptance_fully_passed,
        summary->report_warning_count,
        summary->report_summary);

    return HALA_OK;
}

hala_status_t hala_em_regression_case_manifest_handoff_parse(
    const char* manifest,
    hala_em_regression_case_handoff_t* handoff)
{
    hala_em_regression_case_manifest_summary_t summary;
    hala_status_t status;

    if (!handoff) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "regression package case handoff is invalid");
    }

    memset(&summary, 0, sizeof(summary));
    status = hala_em_regression_case_manifest_parse(manifest, &summary);
    if (status != HALA_OK) {
        memset(handoff, 0, sizeof(*handoff));
        return status;
    }

    return hala_em_regression_case_manifest_handoff_build(&summary, handoff);
}

hala_status_t hala_em_regression_package_case_handoff_parse(
    const hala_em_asset_package_t* package,
    hala_em_regression_case_handoff_t* handoff)
{
    char manifest[HALA_EM_MANIFEST_CAP];
    hala_status_t status;

    if (!handoff) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "regression package case handoff is invalid");
    }

    status = hala_em_regression_package_case_manifest_format(
        package,
        manifest,
        sizeof(manifest));
    if (status != HALA_OK) {
        memset(handoff, 0, sizeof(*handoff));
        return status;
    }

    return hala_em_regression_case_manifest_handoff_parse(manifest, handoff);
}

hala_status_t hala_em_regression_package_case_handoff_read(
    const hala_em_asset_package_t* package,
    hala_em_regression_case_handoff_t* handoff)
{
    hala_em_regression_case_manifest_summary_t summary;
    hala_status_t status;

    if (!handoff) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "regression package case handoff is invalid");
    }

    memset(&summary, 0, sizeof(summary));
    status = hala_em_regression_package_case_manifest_read(package, &summary);
    if (status != HALA_OK) {
        memset(handoff, 0, sizeof(*handoff));
        return status;
    }

    return hala_em_regression_case_manifest_handoff_build(&summary, handoff);
}

hala_status_t hala_em_interpretation_report_build(
    hala_em_interpretation_report_t* report,
    const hala_em_field_object_t* field_object,
    const hala_em_boundary_excitation_table_t* boundary_table,
    const hala_em_potential_record_t* potential_record,
    const hala_em_capability_contract_t* contract,
    const hala_em_integration_entry_t* integration,
    const hala_em_acceptance_result_t* acceptance,
    const hala_em_perf_metrics_t* perf,
    const char* summary_tag)
{
    hala_context_t* ctx;
    double numeric_score = 0.0;
    char workflow_names[HALA_EM_NOTE_CAP];
    char public_names[HALA_EM_NOTE_CAP];
    char internal_names[HALA_EM_NOTE_CAP];
    char promotion_names[HALA_EM_NOTE_CAP];
    char runtime_alignment[HALA_EM_NOTE_CAP];
    char reference_profiles[HALA_EM_NOTE_CAP];
    char reclaim_points[HALA_EM_REPORT_CAP];
    char object_semantics[HALA_EM_REPORT_CAP];
    char stage_deliverables[HALA_EM_REPORT_CAP];
    char promotion_rules[HALA_EM_REPORT_CAP];
    const hala_em_foundation_packet_t* foundation;
    hala_status_t status;

    if (!report || !field_object || !boundary_table || !potential_record ||
        !contract || !integration || !perf) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "report build inputs are null");
    }
    status = hala_em_foundation_packet_validate();
    if (status != HALA_OK) {
        return status;
    }
    foundation = hala_em_foundation_packet();

    status = hala_em_field_object_validate(field_object);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_boundary_excitation_table_validate(boundary_table);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_potential_record_validate(potential_record);
    if (status != HALA_OK) {
        return status;
    }

    if (acceptance) {
        numeric_score = 1.0 / (1.0 + acceptance->rel_linf_error * 1.0e6);
    }

    hala_em_version_default(&report->version);
    report->phase = field_object->phase;
    report->workflow_mask =
        field_object->workflow_mask |
        boundary_table->workflow_mask |
        potential_record->workflow_mask;
    report->status = acceptance ? acceptance->status : HALA_OK;
    report->completeness_score = acceptance ? acceptance->completeness_score : 0.0;
    report->numeric_stability_score = numeric_score;
    report->performance_score = acceptance ? acceptance->performance_score : 0.0;
    report->perf = *perf;
    report->contract = *contract;
    report->integration = *integration;
    if (acceptance) {
        report->acceptance = *acceptance;
    } else {
        memset(&report->acceptance, 0, sizeof(report->acceptance));
        report->acceptance.status = HALA_OK;
    }

    ctx = hala_context_current();
    report->warning_count = (ctx && ctx->warnings) ? hala_warning_set_stored_count(ctx->warnings) : 0;
    hala_diagnostic_snapshot_capture(&report->snapshot);

    hala_em_describe_flags(
        report->workflow_mask,
        hala_em_workflow_flags,
        sizeof(hala_em_workflow_flags) / sizeof(hala_em_workflow_flags[0]),
        workflow_names,
        sizeof(workflow_names));
    hala_em_describe_flags(
        report->contract.public_mask,
        hala_em_capability_flags,
        sizeof(hala_em_capability_flags) / sizeof(hala_em_capability_flags[0]),
        public_names,
        sizeof(public_names));
    hala_em_describe_flags(
        report->contract.internal_mask,
        hala_em_capability_flags,
        sizeof(hala_em_capability_flags) / sizeof(hala_em_capability_flags[0]),
        internal_names,
        sizeof(internal_names));
    hala_em_describe_flags(
        report->contract.promotion_ready_mask,
        hala_em_capability_flags,
        sizeof(hala_em_capability_flags) / sizeof(hala_em_capability_flags[0]),
        promotion_names,
        sizeof(promotion_names));
    hala_em_describe_string_list(
        foundation->runtime_alignment,
        foundation->runtime_alignment_count,
        runtime_alignment,
        sizeof(runtime_alignment));
    hala_em_describe_string_list(
        foundation->reference_profiles,
        foundation->reference_profile_count,
        reference_profiles,
        sizeof(reference_profiles));
    hala_em_describe_reclaim_points(
        foundation->reclaim_points,
        foundation->reclaim_point_count,
        reclaim_points,
        sizeof(reclaim_points));
    hala_em_describe_object_semantics(
        foundation->object_semantics,
        foundation->object_semantic_count,
        object_semantics,
        sizeof(object_semantics));
    hala_em_describe_stage_deliverables(
        foundation->stage_deliverables,
        foundation->stage_deliverable_count,
        stage_deliverables,
        sizeof(stage_deliverables));
    hala_em_describe_promotion_rules(
        foundation->promotion_rules,
        foundation->promotion_rule_count,
        promotion_rules,
        sizeof(promotion_rules));

    snprintf(
        report->summary,
        sizeof(report->summary),
        "tag=%s packet=%s stage=%s phase=%s completeness=%.6f rel_linf=%.6e perf=%.6f capability=%s public=0x%08X promotion=0x%08X",
        summary_tag ? summary_tag : "freeze",
        foundation->packet_id,
        hala_em_stage_name(foundation->stage),
        hala_em_phase_name(report->phase),
        report->completeness_score,
        report->acceptance.rel_linf_error,
        report->performance_score,
        hala_em_capability_state_name(report->capability_state),
        (unsigned int)report->contract.public_mask,
        (unsigned int)report->contract.promotion_ready_mask);

    snprintf(
        report->explanation,
        sizeof(report->explanation),
        "foundation_packet=%s\n"
        "foundation_stage=%s\n"
        "workflow_mask=0x%08X\n"
        "workflow_names=%s\n"
        "runtime_alignment=%s\n"
        "reference_profiles=%s\n"
        "reclaim_points=%s\n"
        "object_semantics=%s\n"
        "stage_deliverables=%s\n"
        "promotion_rules=%s\n"
        "foundation_promotion_target=%s\n"
        "foundation_promotion_ready=%d\n"
        "public_capabilities=%s\n"
        "internal_validation=%s\n"
        "promotion_ready=%s\n"
        "workspace=%s\n"
        "scheduler=%s\n"
        "project=%s\n"
        "bridge_active=%d\n"
        "bridge_name=%s\n"
        "bridge_scope=%s\n"
        "bridge_replacement_plan=%s\n"
        "bridge_exit_condition=%s\n"
        "objects=%s,%s,%s\n"
        "audiences=%s,%s\n"
        "perf_us=%lld/%lld/%lld/%lld\n"
        "workspace_bytes=%lld\n"
        "warnings=%d\n",
        foundation->packet_id,
        hala_em_stage_name(foundation->stage),
        (unsigned int)report->workflow_mask,
        workflow_names,
        runtime_alignment,
        reference_profiles,
        reclaim_points,
        object_semantics,
        stage_deliverables,
        promotion_rules,
        hala_em_stage_name(foundation->readiness->promotion_target),
        foundation->readiness->promotion_ready,
        public_names,
        internal_names,
        promotion_names,
        report->integration.workspace_entry,
        report->integration.scheduler_entry,
        report->integration.project_entry,
        report->contract.bridge_plan.active,
        report->contract.bridge_plan.bridge_name,
        report->contract.bridge_plan.scope,
        report->contract.bridge_plan.replacement_plan,
        report->contract.bridge_plan.exit_condition,
        field_object->object_id,
        boundary_table->object_id,
        potential_record->object_id,
        report->audience_primary,
        report->audience_secondary,
        (long long)perf->prepare_us,
        (long long)perf->solve_us,
        (long long)perf->post_us,
        (long long)perf->total_us,
        (long long)perf->workspace_bytes,
        report->warning_count);

    return hala_em_interpretation_report_validate(report);
}

hala_status_t hala_em_interpretation_report_format(
    const hala_em_interpretation_report_t* report,
    char* buffer,
    size_t buffer_size)
{
    char workflow_names[HALA_EM_NOTE_CAP];
    char public_names[HALA_EM_NOTE_CAP];
    char internal_names[HALA_EM_NOTE_CAP];
    char promotion_names[HALA_EM_NOTE_CAP];
    hala_status_t status;
    size_t used = 0;

    if (!buffer || buffer_size == 0) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "report format buffer is invalid");
    }
    buffer[0] = '\0';

    status = hala_em_interpretation_report_validate(report);
    if (status != HALA_OK) {
        return status;
    }

    hala_em_describe_flags(
        report->workflow_mask,
        hala_em_workflow_flags,
        sizeof(hala_em_workflow_flags) / sizeof(hala_em_workflow_flags[0]),
        workflow_names,
        sizeof(workflow_names));
    hala_em_describe_flags(
        report->contract.public_mask,
        hala_em_capability_flags,
        sizeof(hala_em_capability_flags) / sizeof(hala_em_capability_flags[0]),
        public_names,
        sizeof(public_names));
    hala_em_describe_flags(
        report->contract.internal_mask,
        hala_em_capability_flags,
        sizeof(hala_em_capability_flags) / sizeof(hala_em_capability_flags[0]),
        internal_names,
        sizeof(internal_names));
    hala_em_describe_flags(
        report->contract.promotion_ready_mask,
        hala_em_capability_flags,
        sizeof(hala_em_capability_flags) / sizeof(hala_em_capability_flags[0]),
        promotion_names,
        sizeof(promotion_names));

    status = hala_em_buffer_append(
        buffer,
        buffer_size,
        &used,
        "report_id=%s\nphase=%s\ncapability_state=%s\nstatus=0x%08X\n"
        "workflow_names=%s\npublic_capabilities=%s\ninternal_validation=%s\npromotion_ready=%s\n"
        "audiences=%s,%s\nwarning_count=%d\n"
        "completeness=%.6f\nnumeric_stability=%.6f\nperformance=%.6f\n"
        "summary=%s\n"
        "explanation=\n%s",
        report->object_id,
        hala_em_phase_name(report->phase),
        hala_em_capability_state_name(report->capability_state),
        (unsigned int)report->status,
        workflow_names,
        public_names,
        internal_names,
        promotion_names,
        report->audience_primary,
        report->audience_secondary,
        report->warning_count,
        report->completeness_score,
        report->numeric_stability_score,
        report->performance_score,
        report->summary,
        report->explanation);
    if (status != HALA_OK) {
        return status;
    }
    return HALA_OK;
}

hala_status_t hala_em_interpretation_report_manifest_format(
    const hala_em_interpretation_report_t* report,
    char* buffer,
    size_t buffer_size)
{
    const hala_em_foundation_packet_t* foundation;
    const hala_em_formal_object_contract_t* formal_object;
    const hala_em_object_semantics_contract_t* semantics;
    const hala_em_integration_route_t* workspace_route;
    char workflow_names[HALA_EM_NOTE_CAP];
    char public_names[HALA_EM_NOTE_CAP];
    char internal_names[HALA_EM_NOTE_CAP];
    char promotion_names[HALA_EM_NOTE_CAP];
    char runtime_alignment[HALA_EM_NOTE_CAP];
    char reference_profiles[HALA_EM_NOTE_CAP];
    char reclaim_points[HALA_EM_REPORT_CAP];
    char object_semantics[HALA_EM_REPORT_CAP];
    char stage_deliverables[HALA_EM_REPORT_CAP];
    char promotion_rules[HALA_EM_REPORT_CAP];
    hala_status_t status;
    size_t used = 0;

    if (!buffer || buffer_size == 0) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "report manifest buffer is invalid");
    }
    buffer[0] = '\0';

    status = hala_em_interpretation_report_validate(report);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_foundation_packet_validate();
    if (status != HALA_OK) {
        return status;
    }
    foundation = hala_em_foundation_packet();
    formal_object = hala_em_find_formal_object_contract_in_packet(
        foundation,
        "interpretation_report");
    semantics = hala_em_find_object_semantics_in_packet(foundation, "interpretation_report");
    if (!formal_object || !semantics || !hala_em_text_present(semantics->workspace_route_id)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "interpretation report manifest frozen contracts are incomplete");
    }
    workspace_route = hala_em_find_integration_route_in_packet(
        foundation,
        semantics->workspace_route_id);
    if (!workspace_route) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "interpretation report manifest workspace route is missing");
    }

    hala_em_describe_flags(
        report->workflow_mask,
        hala_em_workflow_flags,
        HALA_EM_COUNT_OF(hala_em_workflow_flags),
        workflow_names,
        sizeof(workflow_names));
    hala_em_describe_flags(
        report->contract.public_mask,
        hala_em_capability_flags,
        HALA_EM_COUNT_OF(hala_em_capability_flags),
        public_names,
        sizeof(public_names));
    hala_em_describe_flags(
        report->contract.internal_mask,
        hala_em_capability_flags,
        HALA_EM_COUNT_OF(hala_em_capability_flags),
        internal_names,
        sizeof(internal_names));
    hala_em_describe_flags(
        report->contract.promotion_ready_mask,
        hala_em_capability_flags,
        HALA_EM_COUNT_OF(hala_em_capability_flags),
        promotion_names,
        sizeof(promotion_names));
    hala_em_describe_string_list(
        foundation->runtime_alignment,
        foundation->runtime_alignment_count,
        runtime_alignment,
        sizeof(runtime_alignment));
    hala_em_describe_string_list(
        foundation->reference_profiles,
        foundation->reference_profile_count,
        reference_profiles,
        sizeof(reference_profiles));
    hala_em_describe_reclaim_points(
        foundation->reclaim_points,
        foundation->reclaim_point_count,
        reclaim_points,
        sizeof(reclaim_points));
    hala_em_describe_object_semantics(
        foundation->object_semantics,
        foundation->object_semantic_count,
        object_semantics,
        sizeof(object_semantics));
    hala_em_describe_stage_deliverables(
        foundation->stage_deliverables,
        foundation->stage_deliverable_count,
        stage_deliverables,
        sizeof(stage_deliverables));
    hala_em_describe_promotion_rules(
        foundation->promotion_rules,
        foundation->promotion_rule_count,
        promotion_rules,
        sizeof(promotion_rules));

    return hala_em_buffer_append(
        buffer,
        buffer_size,
        &used,
        "report_manifest_id=em.interpretation_report_manifest\n"
        "packet_id=%s\n"
        "stage=%s\n"
        "report_object=%s\n"
        "asset_path=%s\n"
        "phase=%s\n"
        "schema=%u.%u.%u/%u\n"
        "capability_state=%s\n"
        "status=0x%08X\n"
        "workflow_mask=0x%08X\n"
        "workflow_names=%s\n"
        "public_mask=0x%08X\n"
        "public_capabilities=%s\n"
        "internal_mask=0x%08X\n"
        "internal_validation=%s\n"
        "promotion_ready_mask=0x%08X\n"
        "promotion_ready=%s\n"
        "audience_primary=%s\n"
        "audience_secondary=%s\n"
        "warning_count=%d\n"
        "completeness=%.17g\n"
        "numeric_stability=%.17g\n"
        "performance=%.17g\n"
        "acceptance_status=0x%08X\n"
        "acceptance_completeness=%.17g\n"
        "acceptance_relative_linf=%.17g\n"
        "acceptance_performance=%.17g\n"
        "acceptance_fully_passed=%d\n"
        "performance_us=%lld/%lld/%lld/%lld\n"
        "workspace_bytes=%lld\n"
        "hardware_candidates=avx2=%d,avx512=%d,cuda=%d\n"
        "report_summary=%s\n"
        "runtime_alignment=%s\n"
        "reference_profiles=%s\n"
        "reclaim_points=%s\n"
        "object_semantics=%s\n"
        "stage_deliverables=%s\n"
        "promotion_rules=%s\n"
        "workspace_ready=%d\n"
        "scheduler_ready=%d\n"
        "project_ready=%d\n"
        "workspace_entry=%s\n"
        "scheduler_entry=%s\n"
        "project_entry=%s\n"
        "workspace_route=%s\n"
        "bridge_active=%d\n"
        "bridge_name=%s\n"
        "bridge_scope=%s\n"
        "bridge_replacement_plan=%s\n"
        "bridge_exit_condition=%s\n",
        foundation->packet_id,
        hala_em_stage_name(foundation->stage),
        report->object_id,
        formal_object->asset_path,
        hala_em_phase_name(report->phase),
        report->version.major,
        report->version.minor,
        report->version.patch,
        report->version.schema_id,
        hala_em_capability_state_name(report->capability_state),
        (unsigned int)report->status,
        (unsigned int)report->workflow_mask,
        workflow_names,
        (unsigned int)report->contract.public_mask,
        public_names,
        (unsigned int)report->contract.internal_mask,
        internal_names,
        (unsigned int)report->contract.promotion_ready_mask,
        promotion_names,
        report->audience_primary,
        report->audience_secondary,
        report->warning_count,
        report->completeness_score,
        report->numeric_stability_score,
        report->performance_score,
        (unsigned int)report->acceptance.status,
        report->acceptance.completeness_score,
        report->acceptance.rel_linf_error,
        report->acceptance.performance_score,
        report->acceptance.fully_passed,
        (long long)report->perf.prepare_us,
        (long long)report->perf.solve_us,
        (long long)report->perf.post_us,
        (long long)report->perf.total_us,
        (long long)report->perf.workspace_bytes,
        report->perf.avx2_candidate,
        report->perf.avx512_candidate,
        report->perf.cuda_candidate,
        report->summary,
        runtime_alignment,
        reference_profiles,
        reclaim_points,
        object_semantics,
        stage_deliverables,
        promotion_rules,
        report->integration.workspace_ready,
        report->integration.scheduler_ready,
        report->integration.project_ready,
        report->integration.workspace_entry,
        report->integration.scheduler_entry,
        report->integration.project_entry,
        semantics->workspace_route_id,
        report->contract.bridge_plan.active,
        report->contract.bridge_plan.bridge_name,
        report->contract.bridge_plan.scope,
        report->contract.bridge_plan.replacement_plan,
        report->contract.bridge_plan.exit_condition);
}

static uint64_t hala_em_interpretation_report_manifest_required_bits(
    const char* line,
    size_t line_len)
{
    uint64_t flags = 0u;

    if (hala_em_manifest_line_has_key_value(line, line_len, "report_manifest_id")) {
        flags |= ((uint64_t)1 << 0);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "packet_id")) {
        flags |= ((uint64_t)1 << 1);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "stage")) {
        flags |= ((uint64_t)1 << 2);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "report_object")) {
        flags |= ((uint64_t)1 << 3);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "asset_path")) {
        flags |= ((uint64_t)1 << 4);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "phase")) {
        flags |= ((uint64_t)1 << 5);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "schema")) {
        flags |= ((uint64_t)1 << 6);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "capability_state")) {
        flags |= ((uint64_t)1 << 7);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "status")) {
        flags |= ((uint64_t)1 << 8);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workflow_mask")) {
        flags |= ((uint64_t)1 << 9);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "public_mask")) {
        flags |= ((uint64_t)1 << 10);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "internal_mask")) {
        flags |= ((uint64_t)1 << 11);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "promotion_ready_mask")) {
        flags |= ((uint64_t)1 << 12);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "audience_primary")) {
        flags |= ((uint64_t)1 << 13);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "audience_secondary")) {
        flags |= ((uint64_t)1 << 14);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "warning_count")) {
        flags |= ((uint64_t)1 << 15);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "completeness")) {
        flags |= ((uint64_t)1 << 16);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "numeric_stability")) {
        flags |= ((uint64_t)1 << 17);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "performance")) {
        flags |= ((uint64_t)1 << 18);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_status")) {
        flags |= ((uint64_t)1 << 19);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_completeness")) {
        flags |= ((uint64_t)1 << 20);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_relative_linf")) {
        flags |= ((uint64_t)1 << 21);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_performance")) {
        flags |= ((uint64_t)1 << 22);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_fully_passed")) {
        flags |= ((uint64_t)1 << 23);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "performance_us")) {
        flags |= ((uint64_t)1 << 24);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workspace_bytes")) {
        flags |= ((uint64_t)1 << 25);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "hardware_candidates")) {
        flags |= ((uint64_t)1 << 26);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "report_summary")) {
        flags |= ((uint64_t)1 << 27);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workspace_ready")) {
        flags |= ((uint64_t)1 << 28);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scheduler_ready")) {
        flags |= ((uint64_t)1 << 29);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "project_ready")) {
        flags |= ((uint64_t)1 << 30);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workspace_entry")) {
        flags |= ((uint64_t)1 << 31);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scheduler_entry")) {
        flags |= ((uint64_t)1 << 32);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "project_entry")) {
        flags |= ((uint64_t)1 << 33);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workspace_route")) {
        flags |= ((uint64_t)1 << 34);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "bridge_active")) {
        flags |= ((uint64_t)1 << 35);
    }
    return flags;
}

static hala_status_t hala_em_interpretation_report_manifest_required_validate(
    uint64_t required_flags)
{
    const uint64_t required =
        ((uint64_t)1 << 0) |
        ((uint64_t)1 << 1) |
        ((uint64_t)1 << 2) |
        ((uint64_t)1 << 3) |
        ((uint64_t)1 << 4) |
        ((uint64_t)1 << 5) |
        ((uint64_t)1 << 6) |
        ((uint64_t)1 << 7) |
        ((uint64_t)1 << 8) |
        ((uint64_t)1 << 9) |
        ((uint64_t)1 << 10) |
        ((uint64_t)1 << 11) |
        ((uint64_t)1 << 12) |
        ((uint64_t)1 << 13) |
        ((uint64_t)1 << 14) |
        ((uint64_t)1 << 15) |
        ((uint64_t)1 << 16) |
        ((uint64_t)1 << 17) |
        ((uint64_t)1 << 18) |
        ((uint64_t)1 << 19) |
        ((uint64_t)1 << 20) |
        ((uint64_t)1 << 21) |
        ((uint64_t)1 << 22) |
        ((uint64_t)1 << 23) |
        ((uint64_t)1 << 24) |
        ((uint64_t)1 << 25) |
        ((uint64_t)1 << 26) |
        ((uint64_t)1 << 27) |
        ((uint64_t)1 << 28) |
        ((uint64_t)1 << 29) |
        ((uint64_t)1 << 30) |
        ((uint64_t)1 << 31) |
        ((uint64_t)1 << 32) |
        ((uint64_t)1 << 33) |
        ((uint64_t)1 << 34) |
        ((uint64_t)1 << 35);
    char missing[HALA_EM_NOTE_CAP];

    if ((required_flags & required) == required) {
        return HALA_OK;
    }

    missing[0] = '\0';
    if ((required_flags & ((uint64_t)1 << 0)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "report_manifest_id");
    }
    if ((required_flags & ((uint64_t)1 << 1)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "packet_id");
    }
    if ((required_flags & ((uint64_t)1 << 2)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "stage");
    }
    if ((required_flags & ((uint64_t)1 << 3)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "report_object");
    }
    if ((required_flags & ((uint64_t)1 << 4)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "asset_path");
    }
    if ((required_flags & ((uint64_t)1 << 5)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "phase");
    }
    if ((required_flags & ((uint64_t)1 << 6)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "schema");
    }
    if ((required_flags & ((uint64_t)1 << 7)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "capability_state");
    }
    if ((required_flags & ((uint64_t)1 << 8)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "status");
    }
    if ((required_flags & ((uint64_t)1 << 9)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "workflow_mask");
    }
    if ((required_flags & ((uint64_t)1 << 10)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "public_mask");
    }
    if ((required_flags & ((uint64_t)1 << 11)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "internal_mask");
    }
    if ((required_flags & ((uint64_t)1 << 12)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "promotion_ready_mask");
    }
    if ((required_flags & ((uint64_t)1 << 13)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "audience_primary");
    }
    if ((required_flags & ((uint64_t)1 << 14)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "audience_secondary");
    }
    if ((required_flags & ((uint64_t)1 << 15)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "warning_count");
    }
    if ((required_flags & ((uint64_t)1 << 16)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "completeness");
    }
    if ((required_flags & ((uint64_t)1 << 17)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "numeric_stability");
    }
    if ((required_flags & ((uint64_t)1 << 18)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "performance");
    }
    if ((required_flags & ((uint64_t)1 << 19)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "acceptance_status");
    }
    if ((required_flags & ((uint64_t)1 << 20)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "acceptance_completeness");
    }
    if ((required_flags & ((uint64_t)1 << 21)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "acceptance_relative_linf");
    }
    if ((required_flags & ((uint64_t)1 << 22)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "acceptance_performance");
    }
    if ((required_flags & ((uint64_t)1 << 23)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "acceptance_fully_passed");
    }
    if ((required_flags & ((uint64_t)1 << 24)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "performance_us");
    }
    if ((required_flags & ((uint64_t)1 << 25)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "workspace_bytes");
    }
    if ((required_flags & ((uint64_t)1 << 26)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "hardware_candidates");
    }
    if ((required_flags & ((uint64_t)1 << 27)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "report_summary");
    }
    if ((required_flags & ((uint64_t)1 << 28)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "workspace_ready");
    }
    if ((required_flags & ((uint64_t)1 << 29)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "scheduler_ready");
    }
    if ((required_flags & ((uint64_t)1 << 30)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "project_ready");
    }
    if ((required_flags & ((uint64_t)1 << 31)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "workspace_entry");
    }
    if ((required_flags & ((uint64_t)1 << 32)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "scheduler_entry");
    }
    if ((required_flags & ((uint64_t)1 << 33)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "project_entry");
    }
    if ((required_flags & ((uint64_t)1 << 34)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "workspace_route");
    }
    if ((required_flags & ((uint64_t)1 << 35)) == 0u) {
        hala_em_append_token(missing, sizeof(missing), "bridge_active");
    }

    return hala_em_fail(
        HALA_EM_STATUS_PACKAGE_FAIL,
        "interpretation report manifest is missing required fields: %s",
        missing);
}

static hala_status_t hala_em_interpretation_report_manifest_summary_apply_line(
    hala_em_interpretation_report_manifest_summary_t* summary,
    const char* line,
    size_t line_len)
{
    char value[HALA_EM_REPORT_CAP];
    int major = 0;
    int minor = 0;
    int patch = 0;
    int schema_id = 0;
    char tail = '\0';
    hala_status_t status;
    uint32_t status_code = 0u;

    if (!summary || !line) {
        return HALA_ERR_INVALID_ARG;
    }

    if (hala_em_manifest_line_has_key_value(line, line_len, "report_manifest_id")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "report_manifest_id",
            0,
            summary->report_manifest_id,
            sizeof(summary->report_manifest_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "packet_id")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "packet_id",
            0,
            summary->packet_id,
            sizeof(summary->packet_id));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "stage")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "stage",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (!hala_em_stage_from_name(value, &summary->stage)) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "interpretation report manifest stage is invalid");
        }
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "report_object")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "report_object",
            0,
            summary->report_object,
            sizeof(summary->report_object));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "asset_path")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "asset_path",
            0,
            summary->asset_path,
            sizeof(summary->asset_path));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "phase")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "phase",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (!hala_em_phase_from_name(value, &summary->phase)) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "interpretation report manifest phase is invalid");
        }
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "schema")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "schema",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (sscanf(value, "%d.%d.%d/%d%c", &major, &minor, &patch, &schema_id, &tail) != 4 ||
            major < 0 || minor < 0 || patch < 0 || schema_id < 0) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "interpretation report manifest schema is invalid");
        }
        summary->version.major = (uint16_t)major;
        summary->version.minor = (uint16_t)minor;
        summary->version.patch = (uint16_t)patch;
        summary->version.schema_id = (uint16_t)schema_id;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "capability_state")) {
        status = hala_em_manifest_line_copy_value(
            line,
            line_len,
            "capability_state",
            0,
            value,
            sizeof(value));
        if (status != HALA_OK) {
            return status;
        }
        if (!hala_em_capability_state_from_name(value, &summary->capability_state)) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "interpretation report manifest capability_state is invalid");
        }
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "status")) {
        status = hala_em_manifest_line_copy_hex_u32(
            line,
            line_len,
            "status",
            &status_code);
        if (status != HALA_OK) {
            return status;
        }
        summary->status = (hala_status_t)status_code;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workflow_mask")) {
        return hala_em_manifest_line_copy_hex_u32(
            line,
            line_len,
            "workflow_mask",
            &summary->workflow_mask);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workflow_names")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "workflow_names",
            0,
            summary->workflow_names,
            sizeof(summary->workflow_names));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "public_mask")) {
        return hala_em_manifest_line_copy_hex_u32(
            line,
            line_len,
            "public_mask",
            &summary->public_mask);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "public_capabilities")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "public_capabilities",
            0,
            summary->public_capabilities,
            sizeof(summary->public_capabilities));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "internal_mask")) {
        return hala_em_manifest_line_copy_hex_u32(
            line,
            line_len,
            "internal_mask",
            &summary->internal_mask);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "internal_validation")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "internal_validation",
            0,
            summary->internal_validation,
            sizeof(summary->internal_validation));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "promotion_ready_mask")) {
        return hala_em_manifest_line_copy_hex_u32(
            line,
            line_len,
            "promotion_ready_mask",
            &summary->promotion_ready_mask);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "promotion_ready")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "promotion_ready",
            0,
            summary->promotion_ready,
            sizeof(summary->promotion_ready));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "audience_primary")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "audience_primary",
            0,
            summary->audience_primary,
            sizeof(summary->audience_primary));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "audience_secondary")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "audience_secondary",
            0,
            summary->audience_secondary,
            sizeof(summary->audience_secondary));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "warning_count")) {
        return hala_em_manifest_line_copy_int32(
            line,
            line_len,
            "warning_count",
            &summary->warning_count);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "completeness")) {
        return hala_em_manifest_line_copy_double(
            line,
            line_len,
            "completeness",
            &summary->completeness_score);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "numeric_stability")) {
        return hala_em_manifest_line_copy_double(
            line,
            line_len,
            "numeric_stability",
            &summary->numeric_stability_score);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "performance")) {
        return hala_em_manifest_line_copy_double(
            line,
            line_len,
            "performance",
            &summary->performance_score);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_status")) {
        status = hala_em_manifest_line_copy_hex_u32(
            line,
            line_len,
            "acceptance_status",
            &status_code);
        if (status != HALA_OK) {
            return status;
        }
        summary->acceptance_status = (hala_status_t)status_code;
        return HALA_OK;
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_completeness")) {
        return hala_em_manifest_line_copy_double(
            line,
            line_len,
            "acceptance_completeness",
            &summary->acceptance_completeness);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_relative_linf")) {
        return hala_em_manifest_line_copy_double(
            line,
            line_len,
            "acceptance_relative_linf",
            &summary->acceptance_relative_linf);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_performance")) {
        return hala_em_manifest_line_copy_double(
            line,
            line_len,
            "acceptance_performance",
            &summary->acceptance_performance);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "acceptance_fully_passed")) {
        return hala_em_manifest_line_copy_int32(
            line,
            line_len,
            "acceptance_fully_passed",
            &summary->acceptance_fully_passed);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "performance_us")) {
        return hala_em_manifest_line_copy_perf_quads(
            line,
            line_len,
            "performance_us",
            &summary->measured);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workspace_bytes")) {
        return hala_em_manifest_line_copy_int64(
            line,
            line_len,
            "workspace_bytes",
            &summary->measured.workspace_bytes);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "hardware_candidates")) {
        return hala_em_manifest_line_copy_hardware_candidates(
            line,
            line_len,
            &summary->measured);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "report_summary")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "report_summary",
            0,
            summary->report_summary,
            sizeof(summary->report_summary));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "runtime_alignment")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "runtime_alignment",
            0,
            summary->runtime_alignment,
            sizeof(summary->runtime_alignment));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "reference_profiles")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "reference_profiles",
            0,
            summary->reference_profiles,
            sizeof(summary->reference_profiles));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "reclaim_points")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "reclaim_points",
            0,
            summary->reclaim_points,
            sizeof(summary->reclaim_points));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "object_semantics")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "object_semantics",
            0,
            summary->object_semantics,
            sizeof(summary->object_semantics));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "stage_deliverables")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "stage_deliverables",
            0,
            summary->stage_deliverables,
            sizeof(summary->stage_deliverables));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "promotion_rules")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "promotion_rules",
            0,
            summary->promotion_rules,
            sizeof(summary->promotion_rules));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workspace_ready")) {
        return hala_em_manifest_line_copy_int32(
            line,
            line_len,
            "workspace_ready",
            &summary->workspace_ready);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scheduler_ready")) {
        return hala_em_manifest_line_copy_int32(
            line,
            line_len,
            "scheduler_ready",
            &summary->scheduler_ready);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "project_ready")) {
        return hala_em_manifest_line_copy_int32(
            line,
            line_len,
            "project_ready",
            &summary->project_ready);
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workspace_entry")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "workspace_entry",
            0,
            summary->workspace_entry,
            sizeof(summary->workspace_entry));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "scheduler_entry")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "scheduler_entry",
            0,
            summary->scheduler_entry,
            sizeof(summary->scheduler_entry));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "project_entry")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "project_entry",
            0,
            summary->project_entry,
            sizeof(summary->project_entry));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "workspace_route")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "workspace_route",
            0,
            summary->workspace_route,
            sizeof(summary->workspace_route));
    }
    if (hala_em_manifest_line_has_key_value(line, line_len, "bridge_active")) {
        return hala_em_manifest_line_copy_int32(
            line,
            line_len,
            "bridge_active",
            &summary->bridge_active);
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_name")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "bridge_name",
            1,
            summary->bridge_name,
            sizeof(summary->bridge_name));
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_scope")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "bridge_scope",
            1,
            summary->bridge_scope,
            sizeof(summary->bridge_scope));
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_replacement_plan")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "bridge_replacement_plan",
            1,
            summary->bridge_replacement_plan,
            sizeof(summary->bridge_replacement_plan));
    }
    if (hala_em_manifest_line_has_key(line, line_len, "bridge_exit_condition")) {
        return hala_em_manifest_line_copy_value(
            line,
            line_len,
            "bridge_exit_condition",
            1,
            summary->bridge_exit_condition,
            sizeof(summary->bridge_exit_condition));
    }
    return HALA_OK;
}

static hala_status_t hala_em_interpretation_report_manifest_summary_validate(
    const hala_em_interpretation_report_manifest_summary_t* summary)
{
    const hala_em_foundation_packet_t* foundation;
    const hala_em_formal_object_contract_t* formal_object;
    const hala_em_object_semantics_contract_t* semantics;
    const hala_em_integration_route_t* workspace_route;
    hala_em_acceptance_result_t acceptance;
    hala_em_capability_contract_t contract;
    hala_em_integration_entry_t integration;
    char expected[HALA_EM_REPORT_CAP];
    hala_status_t status;

    if (!summary) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_em_foundation_packet_validate();
    if (status != HALA_OK) {
        return status;
    }
    foundation = hala_em_foundation_packet();
    formal_object = hala_em_find_formal_object_contract_in_packet(
        foundation,
        "interpretation_report");
    semantics = hala_em_find_object_semantics_in_packet(foundation, "interpretation_report");
    if (!formal_object || !semantics || !hala_em_text_present(semantics->workspace_route_id)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "interpretation report manifest frozen contracts are incomplete");
    }
    workspace_route = hala_em_find_integration_route_in_packet(
        foundation,
        semantics->workspace_route_id);
    if (!workspace_route) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "interpretation report manifest workspace route is missing");
    }
    if (strcmp(summary->report_manifest_id, "em.interpretation_report_manifest") != 0 ||
        strcmp(summary->packet_id, foundation->packet_id) != 0 ||
        summary->stage != foundation->stage ||
        !hala_em_text_present(summary->report_object) ||
        strcmp(summary->asset_path, formal_object->asset_path) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "interpretation report manifest identity drifted");
    }
    if (!hala_em_version_is_default(&summary->version) ||
        !hala_em_phase_valid(summary->phase) ||
        !hala_em_capability_state_valid(summary->capability_state) ||
        (summary->workflow_mask & hala_em_required_workflows) != hala_em_required_workflows ||
        !hala_em_text_present(summary->audience_primary) ||
        !hala_em_text_present(summary->audience_secondary) ||
        summary->warning_count < 0 ||
        !hala_em_score_valid(summary->completeness_score) ||
        !hala_em_score_valid(summary->numeric_stability_score) ||
        !hala_em_score_valid(summary->performance_score)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "interpretation report manifest scalar state is invalid");
    }
    if (summary->status != summary->acceptance_status) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "interpretation report manifest status drifted from acceptance status");
    }
    hala_em_describe_flags(
        summary->workflow_mask,
        hala_em_workflow_flags,
        HALA_EM_COUNT_OF(hala_em_workflow_flags),
        expected,
        sizeof(expected));
    if (strcmp(summary->workflow_names, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "interpretation report manifest workflow names drifted");
    }
    hala_em_describe_flags(
        summary->public_mask,
        hala_em_capability_flags,
        HALA_EM_COUNT_OF(hala_em_capability_flags),
        expected,
        sizeof(expected));
    if (strcmp(summary->public_capabilities, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "interpretation report manifest public capabilities drifted");
    }
    hala_em_describe_flags(
        summary->internal_mask,
        hala_em_capability_flags,
        HALA_EM_COUNT_OF(hala_em_capability_flags),
        expected,
        sizeof(expected));
    if (strcmp(summary->internal_validation, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "interpretation report manifest internal validation drifted");
    }
    hala_em_describe_flags(
        summary->promotion_ready_mask,
        hala_em_capability_flags,
        HALA_EM_COUNT_OF(hala_em_capability_flags),
        expected,
        sizeof(expected));
    if (strcmp(summary->promotion_ready, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "interpretation report manifest promotion readiness drifted");
    }
    if (!hala_em_perf_metrics_valid(&summary->measured)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "interpretation report manifest performance metrics are invalid");
    }
    acceptance.completeness_score = summary->acceptance_completeness;
    acceptance.rel_linf_error = summary->acceptance_relative_linf;
    acceptance.performance_score = summary->acceptance_performance;
    acceptance.pass_functional = summary->acceptance_fully_passed;
    acceptance.pass_stability = summary->acceptance_fully_passed;
    acceptance.pass_performance = summary->acceptance_fully_passed;
    acceptance.fully_passed = summary->acceptance_fully_passed;
    acceptance.status = summary->acceptance_status;
    status = hala_em_acceptance_result_validate_basic(&acceptance);
    if (status != HALA_OK) {
        return status;
    }
    hala_em_describe_string_list(
        foundation->runtime_alignment,
        foundation->runtime_alignment_count,
        expected,
        sizeof(expected));
    if (strcmp(summary->runtime_alignment, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "interpretation report manifest runtime alignment drifted");
    }
    hala_em_describe_string_list(
        foundation->reference_profiles,
        foundation->reference_profile_count,
        expected,
        sizeof(expected));
    if (strcmp(summary->reference_profiles, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "interpretation report manifest reference profiles drifted");
    }
    hala_em_describe_reclaim_points(
        foundation->reclaim_points,
        foundation->reclaim_point_count,
        expected,
        sizeof(expected));
    if (strcmp(summary->reclaim_points, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "interpretation report manifest reclaim points drifted");
    }
    hala_em_describe_object_semantics(
        foundation->object_semantics,
        foundation->object_semantic_count,
        expected,
        sizeof(expected));
    if (strcmp(summary->object_semantics, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "interpretation report manifest object semantics drifted");
    }
    hala_em_describe_stage_deliverables(
        foundation->stage_deliverables,
        foundation->stage_deliverable_count,
        expected,
        sizeof(expected));
    if (strcmp(summary->stage_deliverables, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "interpretation report manifest stage deliverables drifted");
    }
    hala_em_describe_promotion_rules(
        foundation->promotion_rules,
        foundation->promotion_rule_count,
        expected,
        sizeof(expected));
    if (strcmp(summary->promotion_rules, expected) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "interpretation report manifest promotion rules drifted");
    }
    if (!hala_em_binary_flag_valid(summary->workspace_ready) ||
        !hala_em_binary_flag_valid(summary->scheduler_ready) ||
        !hala_em_binary_flag_valid(summary->project_ready) ||
        strcmp(summary->workspace_route, semantics->workspace_route_id) != 0 ||
        strcmp(summary->workspace_entry, "") == 0 ||
        strcmp(summary->scheduler_entry, "") == 0 ||
        strcmp(summary->project_entry, "") == 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "interpretation report manifest integration state is invalid");
    }
    hala_em_integration_entry_default(&integration);
    integration.workspace_ready = summary->workspace_ready;
    integration.scheduler_ready = summary->scheduler_ready;
    integration.project_ready = summary->project_ready;
    hala_em_copy_text(
        integration.workspace_entry,
        sizeof(integration.workspace_entry),
        summary->workspace_entry);
    hala_em_copy_text(
        integration.scheduler_entry,
        sizeof(integration.scheduler_entry),
        summary->scheduler_entry);
    hala_em_copy_text(
        integration.project_entry,
        sizeof(integration.project_entry),
        summary->project_entry);
    status = hala_em_integration_entry_validate(&integration);
    if (status != HALA_OK) {
        return status;
    }
    if (strcmp(workspace_route->target_system, "desktop_shell.workspace") != 0 ||
        strcmp(workspace_route->asset_path, summary->asset_path) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "interpretation report manifest workspace route drifted");
    }
    if (!hala_em_binary_flag_valid(summary->bridge_active)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "interpretation report manifest bridge_active is invalid");
    }
    if (summary->bridge_active) {
        if (!foundation->external_bridge_plan ||
            strcmp(summary->bridge_name, foundation->external_bridge_plan->bridge_name) != 0 ||
            strcmp(summary->bridge_scope, foundation->external_bridge_plan->scope) != 0 ||
            strcmp(summary->bridge_replacement_plan,
                   foundation->external_bridge_plan->replacement_plan) != 0 ||
            strcmp(summary->bridge_exit_condition,
                   foundation->external_bridge_plan->exit_condition) != 0) {
            return hala_em_fail(
                HALA_EM_STATUS_PACKAGE_FAIL,
                "interpretation report manifest bridge descriptor drifted");
        }
    } else if (hala_em_text_present(summary->bridge_name) ||
               hala_em_text_present(summary->bridge_scope) ||
               hala_em_text_present(summary->bridge_replacement_plan) ||
               hala_em_text_present(summary->bridge_exit_condition)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "interpretation report manifest bridge descriptor must stay empty when bridge_active is 0");
    }
    hala_em_capability_contract_freeze_stage(&contract);
    contract.public_mask = summary->public_mask;
    contract.internal_mask = summary->internal_mask;
    contract.promotion_ready_mask = summary->promotion_ready_mask;
    contract.bridge_plan.active = summary->bridge_active;
    hala_em_copy_text(contract.bridge_plan.bridge_name,
                      sizeof(contract.bridge_plan.bridge_name),
                      summary->bridge_name);
    hala_em_copy_text(contract.bridge_plan.scope,
                      sizeof(contract.bridge_plan.scope),
                      summary->bridge_scope);
    hala_em_copy_text(contract.bridge_plan.replacement_plan,
                      sizeof(contract.bridge_plan.replacement_plan),
                      summary->bridge_replacement_plan);
    hala_em_copy_text(contract.bridge_plan.exit_condition,
                      sizeof(contract.bridge_plan.exit_condition),
                      summary->bridge_exit_condition);
    status = hala_em_capability_contract_validate(&contract);
    if (status != HALA_OK) {
        return status;
    }
    return HALA_OK;
}

hala_status_t hala_em_interpretation_report_manifest_parse(
    const char* manifest,
    hala_em_interpretation_report_manifest_summary_t* summary)
{
    const char* line;
    uint64_t required_flags = 0u;
    hala_status_t status;

    if (!hala_em_text_present(manifest) || !summary) {
        return HALA_ERR_INVALID_ARG;
    }

    memset(summary, 0, sizeof(*summary));
    line = manifest;
    while (*line != '\0') {
        const char* line_end = strchr(line, '\n');
        size_t line_len = line_end ? (size_t)(line_end - line) : strlen(line);

        if (line_len > 0) {
            status = hala_em_interpretation_report_manifest_summary_apply_line(
                summary, line, line_len);
            if (status != HALA_OK) {
                memset(summary, 0, sizeof(*summary));
                return status;
            }
            required_flags |= hala_em_interpretation_report_manifest_required_bits(
                line, line_len);
        }
        if (!line_end) {
            break;
        }
        line = line_end + 1;
    }

    status = hala_em_interpretation_report_manifest_required_validate(required_flags);
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
        return status;
    }
    status = hala_em_interpretation_report_manifest_summary_validate(summary);
    if (status != HALA_OK) {
        memset(summary, 0, sizeof(*summary));
        return status;
    }
    return HALA_OK;
}

hala_status_t hala_em_interpretation_report_manifest_read(
    const hala_em_interpretation_report_t* report,
    hala_em_interpretation_report_manifest_summary_t* summary)
{
    hala_em_interpretation_report_manifest_summary_t parsed;
    char manifest[HALA_EM_MANIFEST_CAP];
    hala_status_t status;

    if (!summary) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "report manifest summary is invalid");
    }

    memset(summary, 0, sizeof(*summary));
    memset(&parsed, 0, sizeof(parsed));

    status = hala_em_interpretation_report_manifest_format(report, manifest, sizeof(manifest));
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_interpretation_report_manifest_parse(manifest, &parsed);
    if (status != HALA_OK) {
        return status;
    }
    if (!report) {
        return hala_em_fail(
            HALA_EM_STATUS_INVALID_OBJECT,
            "report manifest report is null");
    }
    if (strcmp(parsed.report_object, report->object_id) != 0 ||
        parsed.phase != report->phase ||
        parsed.version.major != report->version.major ||
        parsed.version.minor != report->version.minor ||
        parsed.version.patch != report->version.patch ||
        parsed.version.schema_id != report->version.schema_id ||
        parsed.capability_state != report->capability_state ||
        parsed.status != report->status ||
        parsed.workflow_mask != report->workflow_mask ||
        parsed.public_mask != report->contract.public_mask ||
        parsed.internal_mask != report->contract.internal_mask ||
        parsed.promotion_ready_mask != report->contract.promotion_ready_mask ||
        strcmp(parsed.audience_primary, report->audience_primary) != 0 ||
        strcmp(parsed.audience_secondary, report->audience_secondary) != 0 ||
        parsed.warning_count != report->warning_count ||
        !hala_em_manifest_double_equal(parsed.completeness_score, report->completeness_score) ||
        !hala_em_manifest_double_equal(parsed.numeric_stability_score,
                                       report->numeric_stability_score) ||
        !hala_em_manifest_double_equal(parsed.performance_score, report->performance_score) ||
        parsed.acceptance_status != report->acceptance.status ||
        !hala_em_manifest_double_equal(parsed.acceptance_completeness,
                                       report->acceptance.completeness_score) ||
        !hala_em_manifest_double_equal(parsed.acceptance_relative_linf,
                                       report->acceptance.rel_linf_error) ||
        !hala_em_manifest_double_equal(parsed.acceptance_performance,
                                       report->acceptance.performance_score) ||
        parsed.acceptance_fully_passed != report->acceptance.fully_passed ||
        parsed.measured.prepare_us != report->perf.prepare_us ||
        parsed.measured.solve_us != report->perf.solve_us ||
        parsed.measured.post_us != report->perf.post_us ||
        parsed.measured.total_us != report->perf.total_us ||
        parsed.measured.workspace_bytes != report->perf.workspace_bytes ||
        parsed.measured.avx2_candidate != report->perf.avx2_candidate ||
        parsed.measured.avx512_candidate != report->perf.avx512_candidate ||
        parsed.measured.cuda_candidate != report->perf.cuda_candidate ||
        strcmp(parsed.report_summary, report->summary) != 0 ||
        parsed.workspace_ready != report->integration.workspace_ready ||
        parsed.scheduler_ready != report->integration.scheduler_ready ||
        parsed.project_ready != report->integration.project_ready ||
        strcmp(parsed.workspace_entry, report->integration.workspace_entry) != 0 ||
        strcmp(parsed.scheduler_entry, report->integration.scheduler_entry) != 0 ||
        strcmp(parsed.project_entry, report->integration.project_entry) != 0 ||
        parsed.bridge_active != report->contract.bridge_plan.active ||
        strcmp(parsed.bridge_name, report->contract.bridge_plan.bridge_name) != 0 ||
        strcmp(parsed.bridge_scope, report->contract.bridge_plan.scope) != 0 ||
        strcmp(parsed.bridge_replacement_plan,
               report->contract.bridge_plan.replacement_plan) != 0 ||
        strcmp(parsed.bridge_exit_condition,
               report->contract.bridge_plan.exit_condition) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "interpretation report manifest drifted from the report fields");
    }

    *summary = parsed;
    return HALA_OK;
}

hala_status_t hala_em_interpretation_report_manifest_binding_resolve(
    const hala_em_interpretation_report_manifest_summary_t* summary,
    hala_em_formal_object_manifest_binding_t* binding)
{
    hala_status_t status;

    if (!binding) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "interpretation report manifest binding is invalid");
    }

    memset(binding, 0, sizeof(*binding));
    if (!summary) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "interpretation report manifest binding summary is invalid");
    }

    status = hala_em_interpretation_report_manifest_summary_validate(summary);
    if (status != HALA_OK) {
        return status;
    }
    return hala_em_formal_object_manifest_binding_resolve_from_object_id(
        "interpretation_report",
        binding);
}

hala_status_t hala_em_acceptance_evaluate(
    const hala_em_standard_case_t* reference_case,
    const hala_em_field_object_t* field_object,
    const hala_em_boundary_excitation_table_t* boundary_table,
    const hala_em_potential_record_t* potential_record,
    const hala_em_interpretation_report_t* report,
    const hala_em_perf_metrics_t* perf,
    hala_em_acceptance_result_t* acceptance)
{
    int32_t points = 0;
    double completeness;
    double rel_error;
    double prepare_ratio;
    double solve_ratio;
    double post_ratio;
    double total_ratio;
    double mem_ratio;
    double worst_ratio;
    uint32_t workflow_mask;
    hala_status_t status;

    if (!reference_case || !reference_case->field_object || !reference_case->potential_record ||
        !field_object || !boundary_table || !potential_record || !report || !perf || !acceptance) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "acceptance inputs are null");
    }

    memset(acceptance, 0, sizeof(*acceptance));
    acceptance->status = HALA_OK;

    if (!hala_em_phase_valid(reference_case->phase)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "reference case phase is invalid");
    }
    if (!hala_em_is_finite(reference_case->gate.completeness_min) ||
        reference_case->gate.completeness_min <= 0.0 ||
        reference_case->gate.completeness_min > 1.0 ||
        !hala_em_is_finite(reference_case->gate.rel_linf_error_max) ||
        reference_case->gate.rel_linf_error_max < 0.0) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "reference case gate is invalid");
    }
    if (!hala_em_perf_metrics_valid(&reference_case->budget) || !hala_em_perf_metrics_valid(perf)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "acceptance performance metrics are invalid");
    }

    status = hala_em_field_object_validate(reference_case->field_object);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_potential_record_validate(reference_case->potential_record);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_field_object_validate(field_object);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_boundary_excitation_table_validate(boundary_table);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_potential_record_validate(potential_record);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_interpretation_report_validate(report);
    if (status != HALA_OK) {
        return status;
    }
    if (reference_case->field_object->phase != reference_case->phase ||
        reference_case->potential_record->phase != reference_case->phase ||
        field_object->phase != reference_case->phase ||
        boundary_table->phase != reference_case->phase ||
        potential_record->phase != reference_case->phase ||
        report->phase != reference_case->phase) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "acceptance phase routing is inconsistent");
    }

    points += 1;
    points += 1;
    points += 1;
    points += 1;

    workflow_mask =
        field_object->workflow_mask |
        boundary_table->workflow_mask |
        potential_record->workflow_mask |
        report->workflow_mask;
    if (workflow_mask & HALA_EM_WORKFLOW_FIELD_MODELING) {
        points += 1;
    }
    if (workflow_mask & HALA_EM_WORKFLOW_ASSET_LOADING) {
        points += 1;
    }
    if (workflow_mask & HALA_EM_WORKFLOW_SOLVER_CONFIG) {
        points += 1;
    }
    if (report->integration.workspace_ready) {
        points += 1;
    }
    if (report->integration.scheduler_ready) {
        points += 1;
    }
    if (report->integration.project_ready) {
        points += 1;
    }

    completeness = points / 10.0;
    rel_error = hala_em_rel_linf_f64(reference_case->field_object->values, field_object->values);
    rel_error = hala_em_max_d(rel_error,
                              hala_em_rel_linf_f64(reference_case->field_object->magnitudes,
                                                   field_object->magnitudes));
    rel_error = hala_em_max_d(rel_error,
                              hala_em_rel_linf_f64(reference_case->potential_record->scalar_potential,
                                                   potential_record->scalar_potential));
    rel_error = hala_em_max_d(rel_error,
                              hala_em_rel_linf_f64(reference_case->potential_record->vector_potential,
                                                   potential_record->vector_potential));

    prepare_ratio = hala_em_perf_ceiling_ratio(perf->prepare_us, reference_case->budget.prepare_us);
    solve_ratio = hala_em_perf_ceiling_ratio(perf->solve_us, reference_case->budget.solve_us);
    post_ratio = hala_em_perf_ceiling_ratio(perf->post_us, reference_case->budget.post_us);
    total_ratio = hala_em_perf_ceiling_ratio(perf->total_us, reference_case->budget.total_us);
    mem_ratio = hala_em_perf_ceiling_ratio(
        perf->workspace_bytes,
        reference_case->budget.workspace_bytes);
    worst_ratio = prepare_ratio;
    worst_ratio = hala_em_max_d(worst_ratio, solve_ratio);
    worst_ratio = hala_em_max_d(worst_ratio, post_ratio);
    worst_ratio = hala_em_max_d(worst_ratio, total_ratio);
    worst_ratio = hala_em_max_d(worst_ratio, mem_ratio);

    acceptance->completeness_score = completeness;
    acceptance->rel_linf_error = rel_error;
    acceptance->performance_score = worst_ratio <= 1.0 ? 1.0 : (1.0 / worst_ratio);
    acceptance->pass_functional = completeness >= reference_case->gate.completeness_min;
    acceptance->pass_stability = rel_error <= reference_case->gate.rel_linf_error_max;
    acceptance->pass_performance = worst_ratio <= 1.0 + 1e-12;
    acceptance->fully_passed =
        acceptance->pass_functional &&
        acceptance->pass_stability &&
        acceptance->pass_performance;

    if (!acceptance->pass_functional) {
        if (!report->integration.workspace_ready ||
            !report->integration.scheduler_ready ||
            !report->integration.project_ready) {
            acceptance->status = HALA_EM_STATUS_INTEGRATION_GAP;
        } else {
            acceptance->status = HALA_EM_STATUS_WORKFLOW_GAP;
        }
    } else if (!acceptance->pass_stability || !hala_em_is_finite(rel_error)) {
        acceptance->status = HALA_EM_STATUS_NUMERICAL_DRIFT;
    } else if (!acceptance->pass_performance) {
        acceptance->status = HALA_EM_STATUS_PERFORMANCE_FAIL;
    } else {
        acceptance->status = HALA_OK;
    }

    return HALA_OK;
}

hala_em_standard_case_t* hala_em_standard_case_create(void)
{
    hala_em_standard_case_t* sample =
        (hala_em_standard_case_t*)hala_calloc(1, sizeof(*sample));
    if (!sample) {
        return NULL;
    }
    hala_em_version_default(&sample->version);
    hala_em_acceptance_gate_default(&sample->gate);
    hala_em_perf_metrics_zero(&sample->budget);
    hala_em_capability_contract_freeze_stage(&sample->contract);
    hala_em_integration_entry_default(&sample->integration);
    return sample;
}

void hala_em_standard_case_destroy(hala_em_standard_case_t* sample)
{
    if (!sample) {
        return;
    }
    hala_em_clear_sample_payload(sample);
    hala_free(sample);
}

hala_status_t hala_em_standard_case_validate(const hala_em_standard_case_t* sample)
{
    hala_status_t status;
    uint32_t expected_promotion_mask;

    if (!sample) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "standard case is null");
    }
    if (!hala_em_version_is_default(&sample->version)) {
        return hala_em_fail(HALA_EM_STATUS_VERSION_MISMATCH, "standard case version mismatch");
    }
    if (!hala_em_phase_valid(sample->phase)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "standard case phase is invalid");
    }
    if (sample->scenario != HALA_EM_SCENARIO_TEACHING_SAMPLE &&
        sample->scenario != HALA_EM_SCENARIO_HARMONIC_BRIDGE) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "standard case scenario is invalid");
    }
    if (sample->case_id[0] == '\0' || sample->display_name[0] == '\0') {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "standard case identity is incomplete");
    }
    if (!hala_em_is_finite(sample->gate.completeness_min) ||
        sample->gate.completeness_min <= 0.0 ||
        sample->gate.completeness_min > 1.0 ||
        !hala_em_is_finite(sample->gate.rel_linf_error_max) ||
        sample->gate.rel_linf_error_max < 0.0) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "standard case gate is invalid");
    }
    if (!hala_em_perf_metrics_valid(&sample->budget)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "standard case budget is invalid");
    }
    status = hala_em_sample_spec_validate_summary(
        &sample->sample_spec,
        sample->scenario,
        "standard case");
    if (status != HALA_OK) {
        return status;
    }

    status = hala_em_capability_contract_validate(&sample->contract);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_integration_entry_validate(&sample->integration);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_field_object_validate(sample->field_object);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_boundary_excitation_table_validate(sample->boundary_table);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_potential_record_validate(sample->potential_record);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_interpretation_report_validate(sample->report);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_asset_package_validate(sample->result_package);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_asset_package_validate(sample->solver_cache_package);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_asset_package_validate(sample->regression_package);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_acceptance_result_validate_basic(&sample->report->acceptance);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_standard_case_validate_catalog_alignment(sample);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_sample_spec_validate_case(sample);
    if (status != HALA_OK) {
        return status;
    }

    if (sample->field_object->phase != sample->phase ||
        sample->boundary_table->phase != sample->phase ||
        sample->potential_record->phase != sample->phase ||
        sample->report->phase != sample->phase ||
        sample->result_package->phase != sample->phase ||
        sample->solver_cache_package->phase != sample->phase ||
        sample->regression_package->phase != sample->phase) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "standard case phase routing is inconsistent");
    }
    if (sample->result_package->kind != HALA_EM_PACKAGE_RESULT_OBJECT ||
        sample->solver_cache_package->kind != HALA_EM_PACKAGE_SOLVER_CACHE ||
        sample->regression_package->kind != HALA_EM_PACKAGE_REGRESSION_SAMPLE) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "standard case package routing is inconsistent");
    }
    if (sample->field_object->sample_count != sample->potential_record->sample_count) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "standard case sample counts are inconsistent");
    }
    if (!hala_em_contract_equal(&sample->report->contract, &sample->contract) ||
        !hala_em_contract_equal(&sample->result_package->contract, &sample->contract) ||
        !hala_em_contract_equal(&sample->solver_cache_package->contract, &sample->contract) ||
        !hala_em_contract_equal(&sample->regression_package->contract, &sample->contract)) {
        return hala_em_fail(HALA_EM_STATUS_INVALID_OBJECT, "standard case contract routing is inconsistent");
    }
    if (!hala_em_integration_equal(&sample->report->integration, &sample->integration) ||
        !hala_em_integration_equal(&sample->result_package->integration, &sample->integration) ||
        !hala_em_integration_equal(&sample->solver_cache_package->integration, &sample->integration) ||
        !hala_em_integration_equal(&sample->regression_package->integration, &sample->integration)) {
        return hala_em_fail(HALA_EM_STATUS_INTEGRATION_GAP, "standard case integration routing is inconsistent");
    }
    if (!sample->report->acceptance.fully_passed || sample->report->status != HALA_OK) {
        return hala_em_fail(HALA_EM_STATUS_ACCEPTANCE_FAIL, "standard case acceptance is incomplete");
    }
    if (sample->result_package->capability_state != sample->report->capability_state ||
        sample->regression_package->capability_state != sample->report->capability_state ||
        sample->solver_cache_package->capability_state != HALA_EM_CAPABILITY_INTERNAL_ONLY) {
        return hala_em_fail(HALA_EM_STATUS_PACKAGE_FAIL, "standard case package capability routing is inconsistent");
    }

    expected_promotion_mask =
        HALA_EM_CAP_FORMAL_OBJECTS |
        HALA_EM_CAP_RESULT_PACKAGE |
        HALA_EM_CAP_REGRESSION_PACKAGE |
        HALA_EM_CAP_INTEGRATION_ENTRY;
    if (sample->scenario == HALA_EM_SCENARIO_TEACHING_SAMPLE) {
        if ((sample->contract.public_mask & HALA_EM_CAP_TEACHING_TEMPLATE) == 0) {
            return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP, "teaching sample contract is missing teaching template");
        }
        expected_promotion_mask |= HALA_EM_CAP_TEACHING_TEMPLATE;
        if (sample->contract.bridge_plan.active) {
            return hala_em_fail(HALA_EM_STATUS_INTERNAL_ONLY, "teaching sample cannot retain an active bridge plan");
        }
        if (sample->report->capability_state == HALA_EM_CAPABILITY_INTERNAL_ONLY) {
            return hala_em_fail(HALA_EM_STATUS_INTERNAL_ONLY, "teaching sample cannot remain internal-only");
        }
    }
    if (sample->scenario == HALA_EM_SCENARIO_HARMONIC_BRIDGE) {
        expected_promotion_mask |= HALA_EM_CAP_HARMONIC_BRIDGE;
        status = hala_em_bridge_plan_validate(&sample->contract.bridge_plan);
        if (status != HALA_OK) {
            return status;
        }
        if (sample->report->capability_state != HALA_EM_CAPABILITY_INTERNAL_ONLY) {
            return hala_em_fail(HALA_EM_STATUS_INTERNAL_ONLY, "harmonic bridge sample must remain internal-only during freeze stage");
        }
    }
    if ((sample->contract.promotion_ready_mask & expected_promotion_mask) != expected_promotion_mask) {
        return hala_em_fail(HALA_EM_STATUS_WORKFLOW_GAP, "standard case promotion readiness is incomplete");
    }
    return HALA_OK;
}

hala_status_t hala_em_standard_case_build_for_scenario(
    hala_em_standard_case_t* sample,
    hala_em_scenario_t scenario)
{
    const hala_em_acceptance_case_desc_t* desc;

    if (!sample) {
        return hala_em_fail(HALA_ERR_INVALID_ARG,
                            "standard case scenario entrypoint requires a sample");
    }

    desc = hala_em_acceptance_case_desc_for_scenario(scenario);
    if (!desc) {
        return hala_em_fail(HALA_ERR_INVALID_ARG,
                            "standard case scenario is not registered in the frozen acceptance catalog");
    }

    if (!hala_em_text_present(desc->case_id)) {
        return hala_em_fail(
            HALA_EM_STATUS_DELIVERABLE_GAP,
            "standard case scenario is missing its frozen catalog case id");
    }

    return hala_em_standard_case_build_from_catalog(sample, desc->case_id);
}

static hala_status_t hala_em_standard_case_validate_handoff_alignment(
    const hala_em_standard_case_t* sample,
    const hala_em_standard_case_handoff_t* handoff)
{
    hala_em_standard_case_manifest_summary_t summary;
    hala_em_bridge_plan_t manifest_bridge;
    hala_status_t status;

    if (!sample || !handoff) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "standard case catalog handoff alignment requires a sample and handoff");
    }

    memset(&summary, 0, sizeof(summary));
    status = hala_em_standard_case_manifest_read(sample, &summary);
    if (status != HALA_OK) {
        return status;
    }

    if (strcmp(summary.case_id, handoff->acceptance_case.case_id) != 0 ||
        summary.scenario != handoff->acceptance_case.scenario ||
        summary.capability_state != handoff->acceptance_case.capability_state ||
        summary.public_sample != handoff->acceptance_case.public_sample ||
        summary.workflow_mask != handoff->acceptance_case.workflow_mask ||
        strcmp(summary.template_id, handoff->template_asset.template_id) != 0 ||
        strcmp(summary.template_asset, handoff->template_asset.asset_path) != 0 ||
        strcmp(summary.acceptance_asset, handoff->acceptance_case.asset_path) != 0 ||
        strcmp(summary.reference_profile, handoff->acceptance_case.reference_profile) != 0 ||
        strcmp(summary.documentation_asset, handoff->acceptance_case.documentation_asset) != 0 ||
        !hala_em_sample_spec_equal(&summary.sample_spec, &handoff->sample_spec) ||
        strcmp(summary.workspace_entry, handoff->integration.workspace_entry) != 0 ||
        strcmp(summary.scheduler_entry, handoff->integration.scheduler_entry) != 0 ||
        strcmp(summary.project_entry, handoff->integration.project_entry) != 0 ||
        strcmp(summary.workspace_route, handoff->workspace_route.entry_id) != 0 ||
        strcmp(summary.scheduler_route, handoff->scheduler_route.entry_id) != 0 ||
        strcmp(summary.project_route, handoff->project_route.entry_id) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case manifest drifted from the frozen catalog handoff");
    }

    hala_em_bridge_plan_none(&manifest_bridge);
    if (summary.bridge_active) {
        manifest_bridge.active = 1;
        hala_em_copy_text(
            manifest_bridge.bridge_name,
            sizeof(manifest_bridge.bridge_name),
            summary.bridge_name);
        hala_em_copy_text(
            manifest_bridge.scope,
            sizeof(manifest_bridge.scope),
            summary.bridge_scope);
        hala_em_copy_text(
            manifest_bridge.replacement_plan,
            sizeof(manifest_bridge.replacement_plan),
            summary.bridge_replacement_plan);
        hala_em_copy_text(
            manifest_bridge.exit_condition,
            sizeof(manifest_bridge.exit_condition),
            summary.bridge_exit_condition);
    }
    if (!hala_em_bridge_plan_equal(&manifest_bridge, &handoff->bridge_plan)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case bridge plan drifted from the frozen catalog handoff");
    }
    if (handoff->runtime_present &&
        (!hala_em_manifest_double_equal(summary.gate.completeness_min,
                                        handoff->gate.completeness_min) ||
         !hala_em_manifest_double_equal(summary.gate.rel_linf_error_max,
                                        handoff->gate.rel_linf_error_max) ||
         !hala_em_perf_metrics_equal(&summary.budget, &handoff->budget) ||
         !hala_em_perf_metrics_equal(&summary.measured, &handoff->measured) ||
         summary.acceptance_status != handoff->acceptance_status ||
         !hala_em_manifest_double_equal(summary.acceptance_completeness,
                                        handoff->acceptance_completeness) ||
         !hala_em_manifest_double_equal(summary.acceptance_relative_linf,
                                        handoff->acceptance_relative_linf) ||
         !hala_em_manifest_double_equal(summary.acceptance_performance,
                                        handoff->acceptance_performance) ||
         summary.acceptance_fully_passed != handoff->acceptance_fully_passed ||
         summary.report_warning_count != handoff->report_warning_count ||
         strcmp(summary.report_summary, handoff->report_summary) != 0)) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case runtime snapshot drifted from the frozen handoff");
    }

    return HALA_OK;
}

static hala_status_t hala_em_standard_case_handoff_route_validate(
    const hala_em_standard_case_handoff_t* handoff)
{
    const hala_em_integration_route_t* workspace_route;
    const hala_em_integration_route_t* scheduler_route;
    const hala_em_integration_route_t* project_route;

    if (!handoff) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "standard case handoff route validation requires a handoff");
    }

    workspace_route =
        hala_em_integration_route_find(handoff->workspace_route.entry_id);
    scheduler_route =
        hala_em_integration_route_find(handoff->scheduler_route.entry_id);
    project_route =
        hala_em_integration_route_find(handoff->project_route.entry_id);
    if (!workspace_route || !scheduler_route || !project_route) {
        return hala_em_fail(
            HALA_EM_STATUS_INTEGRATION_GAP,
            "standard case handoff route ids are not frozen integration routes");
    }

    if (strcmp(workspace_route->target_system,
               handoff->workspace_route.target_system) != 0 ||
        strcmp(workspace_route->primary_object_id,
               handoff->workspace_route.primary_object_id) != 0 ||
        strcmp(workspace_route->asset_path,
               handoff->workspace_route.asset_path) != 0 ||
        strcmp(scheduler_route->target_system,
               handoff->scheduler_route.target_system) != 0 ||
        strcmp(scheduler_route->primary_object_id,
               handoff->scheduler_route.primary_object_id) != 0 ||
        strcmp(scheduler_route->asset_path,
               handoff->scheduler_route.asset_path) != 0 ||
        strcmp(project_route->target_system,
               handoff->project_route.target_system) != 0 ||
        strcmp(project_route->primary_object_id,
               handoff->project_route.primary_object_id) != 0 ||
        strcmp(project_route->asset_path,
               handoff->project_route.asset_path) != 0) {
        return hala_em_fail(
            HALA_EM_STATUS_PACKAGE_FAIL,
            "standard case handoff route payload drifted from the frozen integration routes");
    }

    return HALA_OK;
}

hala_status_t hala_em_standard_case_build_from_catalog(
    hala_em_standard_case_t* sample,
    const char* case_id)
{
    hala_em_standard_case_catalog_summary_t summary;
    const hala_em_standard_case_catalog_case_summary_t* case_summary;
    hala_em_standard_case_handoff_t handoff;
    hala_status_t status;

    if (!sample || !hala_em_text_present(case_id)) {
        return hala_em_fail(HALA_ERR_INVALID_ARG,
                            "standard case catalog entrypoint requires a sample and case id");
    }

    memset(&summary, 0, sizeof(summary));
    status = hala_em_standard_case_catalog_read(&summary);
    if (status != HALA_OK) {
        return status;
    }

    case_summary = hala_em_standard_case_catalog_case_find(&summary, case_id);
    if (!case_summary) {
        return hala_em_fail(HALA_EM_STATUS_DELIVERABLE_GAP,
                            "standard case is not registered in the frozen acceptance catalog");
    }

    memset(&handoff, 0, sizeof(handoff));
    status = hala_em_standard_case_catalog_case_handoff_build(case_summary, &handoff);
    if (status != HALA_OK) {
        return status;
    }

    return hala_em_standard_case_build_from_handoff(sample, &handoff);
}

hala_status_t hala_em_standard_case_build_from_manifest(
    hala_em_standard_case_t* sample,
    const char* manifest)
{
    hala_em_standard_case_manifest_summary_t summary;
    hala_em_standard_case_handoff_t handoff;
    hala_status_t status;

    if (!sample || !hala_em_text_present(manifest)) {
        return hala_em_fail(HALA_ERR_INVALID_ARG,
                            "standard case manifest entrypoint requires a sample and manifest");
    }

    memset(&summary, 0, sizeof(summary));
    memset(&handoff, 0, sizeof(handoff));
    status = hala_em_standard_case_manifest_parse(manifest, &summary);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_standard_case_manifest_handoff_build(&summary, &handoff);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_em_standard_case_build_from_handoff(sample, &handoff);
    if (status != HALA_OK) {
        return status;
    }

    return hala_em_standard_case_manifest_summary_align_with_sample(
        &summary,
        sample,
        "standard case manifest entrypoint");
}

hala_status_t hala_em_standard_case_build_from_regression_manifest(
    hala_em_standard_case_t* sample,
    const char* manifest)
{
    hala_em_regression_case_manifest_summary_t summary;
    hala_em_regression_case_handoff_t handoff;
    hala_status_t status;

    if (!sample || !hala_em_text_present(manifest)) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "regression package manifest entrypoint requires a sample and manifest");
    }

    memset(&summary, 0, sizeof(summary));
    memset(&handoff, 0, sizeof(handoff));
    status = hala_em_regression_case_manifest_parse(manifest, &summary);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_regression_case_manifest_handoff_build(&summary, &handoff);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_em_standard_case_build_from_handoff(sample, &handoff);
    if (status != HALA_OK) {
        return status;
    }

    return hala_em_regression_case_manifest_summary_align_with_sample(
        &summary,
        sample,
        "regression package manifest entrypoint");
}

hala_status_t hala_em_standard_case_build_from_regression_package(
    hala_em_standard_case_t* sample,
    const hala_em_asset_package_t* package)
{
    hala_em_regression_case_manifest_summary_t summary;
    hala_em_regression_case_handoff_t handoff;
    hala_status_t status;

    if (!sample || !package) {
        return hala_em_fail(
            HALA_ERR_INVALID_ARG,
            "regression package entrypoint requires a sample and package");
    }

    memset(&summary, 0, sizeof(summary));
    memset(&handoff, 0, sizeof(handoff));
    status = hala_em_regression_package_case_manifest_read(package, &summary);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_regression_case_manifest_handoff_build(&summary, &handoff);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_em_standard_case_build_from_handoff(sample, &handoff);
    if (status != HALA_OK) {
        return status;
    }

    return hala_em_regression_case_manifest_summary_align_with_sample(
        &summary,
        sample,
        "regression package entrypoint");
}

hala_status_t hala_em_standard_case_build_from_handoff(
    hala_em_standard_case_t* sample,
    const hala_em_standard_case_handoff_t* handoff)
{
    hala_status_t status;

    if (!sample || !handoff) {
        return hala_em_fail(HALA_ERR_INVALID_ARG,
                            "standard case handoff entrypoint requires a sample and handoff");
    }

    status = hala_em_integration_entry_validate(&handoff->integration);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_em_standard_case_handoff_route_validate(handoff);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_em_sample_spec_validate_summary(
        &handoff->sample_spec,
        handoff->acceptance_case.scenario,
        "standard case handoff");
    if (status != HALA_OK) {
        return status;
    }

    if (handoff->acceptance_case.scenario == HALA_EM_SCENARIO_TEACHING_SAMPLE) {
        status = hala_em_standard_case_parallel_plate(
            sample,
            handoff->sample_spec.u_axis_count,
            handoff->sample_spec.v_axis_count,
            handoff->sample_spec.extent_u_value,
            handoff->sample_spec.extent_v_value,
            handoff->sample_spec.excitation_value);
    } else if (handoff->acceptance_case.scenario == HALA_EM_SCENARIO_HARMONIC_BRIDGE) {
        status = hala_em_standard_case_wire_bias(
            sample,
            handoff->sample_spec.u_axis_count,
            handoff->sample_spec.v_axis_count,
            handoff->sample_spec.extent_u_value,
            handoff->sample_spec.extent_v_value,
            handoff->sample_spec.excitation_value);
    } else {
        return hala_em_fail(
            HALA_EM_STATUS_DELIVERABLE_GAP,
            "standard case handoff scenario has no registered builder");
    }
    if (status != HALA_OK) {
        return status;
    }

    if (handoff->runtime_present) {
        status = hala_em_apply_case_manifest_runtime_fields(
            sample,
            &handoff->gate,
            &handoff->budget,
            &handoff->measured,
            handoff->acceptance_status,
            handoff->acceptance_completeness,
            handoff->acceptance_relative_linf,
            handoff->acceptance_performance,
            handoff->acceptance_fully_passed,
            handoff->report_warning_count,
            handoff->report_summary,
            "standard case handoff");
        if (status != HALA_OK) {
            return status;
        }
    }

    return hala_em_standard_case_validate_handoff_alignment(sample, handoff);
}

static hala_status_t hala_em_prepare_parallel_plate(
    hala_em_standard_case_t* sample,
    int32_t nx,
    int32_t ny,
    double plate_gap_m,
    double plate_height_m,
    double voltage_v)
{
    int64_t sample_count = (int64_t)nx * (int64_t)ny;
    int64_t coord_shape[2] = { sample_count, 3 };
    int64_t value_shape[2] = { sample_count, 3 };
    int64_t mag_shape[1] = { sample_count };
    int64_t entry_shape[1] = { 2 };
    int64_t amp_shape[2] = { 2, 2 };
    int64_t dir_shape[2] = { 2, 3 };
    int64_t residual_shape[1] = { 3 };
    hala_em_field_object_t* field;
    hala_em_boundary_excitation_table_t* boundary;
    hala_em_potential_record_t* potential;
    double* coords;
    double* values;
    double* mags;
    int64_t* target_ids;
    int32_t* kinds;
    double* amplitudes;
    double* directions;
    int32_t* priorities;
    uint8_t* enabled;
    int64_t* sample_ids;
    double* scalar_potential;
    double* vector_potential;
    double* residuals;
    int32_t ix;
    int32_t iy;
    double dx;
    double dy;
    double efield;
    double energy_density;

    field = hala_em_field_object_create();
    boundary = hala_em_boundary_excitation_table_create();
    potential = hala_em_potential_record_create();
    if (!field || !boundary || !potential) {
        hala_em_field_object_destroy(field);
        hala_em_boundary_excitation_table_destroy(boundary);
        hala_em_potential_record_destroy(potential);
        return hala_em_fail(HALA_ERR_ALLOC, "failed to allocate parallel plate objects");
    }

    field->phase = HALA_EM_PHASE_ELECTROSTATIC;
    field->sample_count = (int32_t)sample_count;
    field->component_count = 3;
    field->reference_scale = fabs(voltage_v / plate_gap_m);
    field->frequency_hz = 0.0;
    hala_em_copy_text(field->object_id, sizeof(field->object_id),
                      "em.parallel_plate.field");
    hala_em_copy_text(field->geometry_asset_id, sizeof(field->geometry_asset_id),
                      "geometry.parallel_plate");
    hala_em_copy_text(field->material_asset_id, sizeof(field->material_asset_id),
                      "material.vacuum");
    hala_em_copy_text(field->solver_config_id, sizeof(field->solver_config_id),
                      "solver.electrostatic.freeze");
    field->coordinates = hala_array_zeros(2, coord_shape, HALA_F64);
    field->values = hala_array_zeros(2, value_shape, HALA_F64);
    field->magnitudes = hala_array_zeros(1, mag_shape, HALA_F64);
    field->connectivity = hala_em_build_grid_connectivity(nx, ny);
    if (!field->coordinates || !field->values || !field->magnitudes || !field->connectivity) {
        hala_em_field_object_destroy(field);
        hala_em_boundary_excitation_table_destroy(boundary);
        hala_em_potential_record_destroy(potential);
        return hala_em_fail(HALA_ERR_ALLOC, "failed to allocate parallel plate field arrays");
    }

    boundary->phase = HALA_EM_PHASE_ELECTROSTATIC;
    boundary->entry_count = 2;
    hala_em_copy_text(boundary->object_id, sizeof(boundary->object_id),
                      "em.parallel_plate.boundary");
    boundary->target_ids = hala_array_zeros(1, entry_shape, HALA_I64);
    boundary->boundary_kinds = hala_array_zeros(1, entry_shape, HALA_I32);
    boundary->amplitudes = hala_array_zeros(2, amp_shape, HALA_F64);
    boundary->directions = hala_array_zeros(2, dir_shape, HALA_F64);
    boundary->priorities = hala_array_zeros(1, entry_shape, HALA_I32);
    boundary->enabled = hala_array_zeros(1, entry_shape, HALA_BOOL);
    if (!boundary->target_ids || !boundary->boundary_kinds || !boundary->amplitudes ||
        !boundary->directions || !boundary->priorities || !boundary->enabled) {
        hala_em_field_object_destroy(field);
        hala_em_boundary_excitation_table_destroy(boundary);
        hala_em_potential_record_destroy(potential);
        return hala_em_fail(HALA_ERR_ALLOC, "failed to allocate parallel plate boundary arrays");
    }

    potential->phase = HALA_EM_PHASE_ELECTROSTATIC;
    potential->sample_count = (int32_t)sample_count;
    potential->reference_level = 0.0;
    potential->max_residual = 1e-14;
    hala_em_copy_text(potential->object_id, sizeof(potential->object_id),
                      "em.parallel_plate.potential");
    hala_em_copy_text(potential->gauge_name, sizeof(potential->gauge_name),
                      "electric_scalar");
    potential->sample_ids = hala_array_zeros(1, mag_shape, HALA_I64);
    potential->scalar_potential = hala_array_zeros(1, mag_shape, HALA_F64);
    potential->vector_potential = hala_array_zeros(2, value_shape, HALA_F64);
    potential->residual_history = hala_array_zeros(1, residual_shape, HALA_F64);
    if (!potential->sample_ids || !potential->scalar_potential ||
        !potential->vector_potential || !potential->residual_history) {
        hala_em_field_object_destroy(field);
        hala_em_boundary_excitation_table_destroy(boundary);
        hala_em_potential_record_destroy(potential);
        return hala_em_fail(HALA_ERR_ALLOC, "failed to allocate parallel plate potential arrays");
    }

    coords = (double*)field->coordinates->data;
    values = (double*)field->values->data;
    mags = (double*)field->magnitudes->data;
    target_ids = (int64_t*)boundary->target_ids->data;
    kinds = (int32_t*)boundary->boundary_kinds->data;
    amplitudes = (double*)boundary->amplitudes->data;
    directions = (double*)boundary->directions->data;
    priorities = (int32_t*)boundary->priorities->data;
    enabled = (uint8_t*)boundary->enabled->data;
    sample_ids = (int64_t*)potential->sample_ids->data;
    scalar_potential = (double*)potential->scalar_potential->data;
    vector_potential = (double*)potential->vector_potential->data;
    residuals = (double*)potential->residual_history->data;

    dx = plate_gap_m / (double)(nx - 1);
    dy = plate_height_m / (double)(ny - 1);
    efield = voltage_v / plate_gap_m;
    for (iy = 0; iy < ny; iy++) {
        for (ix = 0; ix < nx; ix++) {
            int64_t idx = (int64_t)iy * nx + ix;
            double x = dx * ix;
            double y = dy * iy;

            coords[3 * idx + 0] = x;
            coords[3 * idx + 1] = y;
            coords[3 * idx + 2] = 0.0;

            values[3 * idx + 0] = efield;
            values[3 * idx + 1] = 0.0;
            values[3 * idx + 2] = 0.0;
            mags[idx] = fabs(efield);

            sample_ids[idx] = idx;
            scalar_potential[idx] = voltage_v * (1.0 - x / plate_gap_m);
            vector_potential[3 * idx + 0] = 0.0;
            vector_potential[3 * idx + 1] = 0.0;
            vector_potential[3 * idx + 2] = 0.0;
        }
    }

    target_ids[0] = 0;
    target_ids[1] = 1;
    kinds[0] = HALA_EM_BOUNDARY_DIRICHLET_POTENTIAL;
    kinds[1] = HALA_EM_BOUNDARY_DIRICHLET_POTENTIAL;
    amplitudes[0] = voltage_v;
    amplitudes[1] = 0.0;
    amplitudes[2] = 0.0;
    amplitudes[3] = 0.0;
    memset(directions, 0, (size_t)(2 * 3) * sizeof(double));
    priorities[0] = 100;
    priorities[1] = 100;
    enabled[0] = 1;
    enabled[1] = 1;

    residuals[0] = 1e-6;
    residuals[1] = 1e-10;
    residuals[2] = 1e-14;

    energy_density = 0.5 * HALA_EM_EPS0 * efield * efield;
    potential->stored_energy = energy_density * plate_gap_m * plate_height_m;

    sample->field_object = field;
    sample->boundary_table = boundary;
    sample->potential_record = potential;
    return HALA_OK;
}

static hala_status_t hala_em_prepare_wire_bias(
    hala_em_standard_case_t* sample,
    int32_t nr,
    int32_t ntheta,
    double inner_radius_m,
    double outer_radius_m,
    double current_a)
{
    int64_t sample_count = (int64_t)nr * (int64_t)ntheta;
    int64_t coord_shape[2] = { sample_count, 3 };
    int64_t value_shape[2] = { sample_count, 3 };
    int64_t mag_shape[1] = { sample_count };
    int64_t entry_shape[1] = { 2 };
    int64_t amp_shape[2] = { 2, 2 };
    int64_t dir_shape[2] = { 2, 3 };
    int64_t residual_shape[1] = { 3 };
    hala_em_field_object_t* field;
    hala_em_boundary_excitation_table_t* boundary;
    hala_em_potential_record_t* potential;
    double* coords;
    double* values;
    double* mags;
    int64_t* target_ids;
    int32_t* kinds;
    double* amplitudes;
    double* directions;
    int32_t* priorities;
    uint8_t* enabled;
    int64_t* sample_ids;
    double* scalar_potential;
    double* vector_potential;
    double* residuals;
    int32_t ir;
    int32_t itheta;
    double dr;
    double dtheta;
    double total_energy = 0.0;
    double annulus_area;

    field = hala_em_field_object_create();
    boundary = hala_em_boundary_excitation_table_create();
    potential = hala_em_potential_record_create();
    if (!field || !boundary || !potential) {
        hala_em_field_object_destroy(field);
        hala_em_boundary_excitation_table_destroy(boundary);
        hala_em_potential_record_destroy(potential);
        return hala_em_fail(HALA_ERR_ALLOC, "failed to allocate wire bias objects");
    }

    field->phase = HALA_EM_PHASE_MAGNETOSTATIC;
    field->sample_count = (int32_t)sample_count;
    field->component_count = 3;
    field->reference_scale = HALA_EM_MU0 * fabs(current_a) / (2.0 * M_PI * inner_radius_m);
    field->frequency_hz = 0.0;
    hala_em_copy_text(field->object_id, sizeof(field->object_id),
                      "em.wire_bias.field");
    hala_em_copy_text(field->geometry_asset_id, sizeof(field->geometry_asset_id),
                      "geometry.long_wire_annulus");
    hala_em_copy_text(field->material_asset_id, sizeof(field->material_asset_id),
                      "material.vacuum");
    hala_em_copy_text(field->solver_config_id, sizeof(field->solver_config_id),
                      "solver.magnetostatic.freeze");
    field->coordinates = hala_array_zeros(2, coord_shape, HALA_F64);
    field->values = hala_array_zeros(2, value_shape, HALA_F64);
    field->magnitudes = hala_array_zeros(1, mag_shape, HALA_F64);
    field->connectivity = hala_em_build_polar_connectivity(nr, ntheta);
    if (!field->coordinates || !field->values || !field->magnitudes || !field->connectivity) {
        hala_em_field_object_destroy(field);
        hala_em_boundary_excitation_table_destroy(boundary);
        hala_em_potential_record_destroy(potential);
        return hala_em_fail(HALA_ERR_ALLOC, "failed to allocate wire bias field arrays");
    }

    boundary->phase = HALA_EM_PHASE_MAGNETOSTATIC;
    boundary->entry_count = 2;
    hala_em_copy_text(boundary->object_id, sizeof(boundary->object_id),
                      "em.wire_bias.boundary");
    boundary->target_ids = hala_array_zeros(1, entry_shape, HALA_I64);
    boundary->boundary_kinds = hala_array_zeros(1, entry_shape, HALA_I32);
    boundary->amplitudes = hala_array_zeros(2, amp_shape, HALA_F64);
    boundary->directions = hala_array_zeros(2, dir_shape, HALA_F64);
    boundary->priorities = hala_array_zeros(1, entry_shape, HALA_I32);
    boundary->enabled = hala_array_zeros(1, entry_shape, HALA_BOOL);
    if (!boundary->target_ids || !boundary->boundary_kinds || !boundary->amplitudes ||
        !boundary->directions || !boundary->priorities || !boundary->enabled) {
        hala_em_field_object_destroy(field);
        hala_em_boundary_excitation_table_destroy(boundary);
        hala_em_potential_record_destroy(potential);
        return hala_em_fail(HALA_ERR_ALLOC, "failed to allocate wire bias boundary arrays");
    }

    potential->phase = HALA_EM_PHASE_MAGNETOSTATIC;
    potential->sample_count = (int32_t)sample_count;
    potential->reference_level = 0.0;
    potential->max_residual = 1e-12;
    hala_em_copy_text(potential->object_id, sizeof(potential->object_id),
                      "em.wire_bias.potential");
    hala_em_copy_text(potential->gauge_name, sizeof(potential->gauge_name),
                      "coulomb_vector");
    potential->sample_ids = hala_array_zeros(1, mag_shape, HALA_I64);
    potential->scalar_potential = hala_array_zeros(1, mag_shape, HALA_F64);
    potential->vector_potential = hala_array_zeros(2, value_shape, HALA_F64);
    potential->residual_history = hala_array_zeros(1, residual_shape, HALA_F64);
    if (!potential->sample_ids || !potential->scalar_potential ||
        !potential->vector_potential || !potential->residual_history) {
        hala_em_field_object_destroy(field);
        hala_em_boundary_excitation_table_destroy(boundary);
        hala_em_potential_record_destroy(potential);
        return hala_em_fail(HALA_ERR_ALLOC, "failed to allocate wire bias potential arrays");
    }

    coords = (double*)field->coordinates->data;
    values = (double*)field->values->data;
    mags = (double*)field->magnitudes->data;
    target_ids = (int64_t*)boundary->target_ids->data;
    kinds = (int32_t*)boundary->boundary_kinds->data;
    amplitudes = (double*)boundary->amplitudes->data;
    directions = (double*)boundary->directions->data;
    priorities = (int32_t*)boundary->priorities->data;
    enabled = (uint8_t*)boundary->enabled->data;
    sample_ids = (int64_t*)potential->sample_ids->data;
    scalar_potential = (double*)potential->scalar_potential->data;
    vector_potential = (double*)potential->vector_potential->data;
    residuals = (double*)potential->residual_history->data;

    dr = (outer_radius_m - inner_radius_m) / (double)(nr - 1);
    dtheta = (2.0 * M_PI) / (double)ntheta;
    annulus_area = M_PI * (outer_radius_m * outer_radius_m - inner_radius_m * inner_radius_m);

    for (ir = 0; ir < nr; ir++) {
        for (itheta = 0; itheta < ntheta; itheta++) {
            int64_t idx = (int64_t)ir * ntheta + itheta;
            double radius = inner_radius_m + dr * ir;
            double theta = dtheta * itheta;
            double x = radius * cos(theta);
            double y = radius * sin(theta);
            double bmag = HALA_EM_MU0 * current_a / (2.0 * M_PI * radius);
            double tx = -sin(theta);
            double ty = cos(theta);
            double az = HALA_EM_MU0 * current_a / (2.0 * M_PI) * log(radius / inner_radius_m);

            coords[3 * idx + 0] = x;
            coords[3 * idx + 1] = y;
            coords[3 * idx + 2] = 0.0;

            values[3 * idx + 0] = bmag * tx;
            values[3 * idx + 1] = bmag * ty;
            values[3 * idx + 2] = 0.0;
            mags[idx] = fabs(bmag);

            sample_ids[idx] = idx;
            scalar_potential[idx] = 0.0;
            vector_potential[3 * idx + 0] = 0.0;
            vector_potential[3 * idx + 1] = 0.0;
            vector_potential[3 * idx + 2] = az;

            total_energy += (bmag * bmag) / (2.0 * HALA_EM_MU0);
        }
    }

    target_ids[0] = 10;
    target_ids[1] = 20;
    kinds[0] = HALA_EM_BOUNDARY_TOTAL_CURRENT;
    kinds[1] = HALA_EM_BOUNDARY_MAGNETIC_INSULATION;
    amplitudes[0] = current_a;
    amplitudes[1] = 0.0;
    amplitudes[2] = 0.0;
    amplitudes[3] = 0.0;
    directions[0] = 0.0;
    directions[1] = 0.0;
    directions[2] = 1.0;
    directions[3] = 0.0;
    directions[4] = 0.0;
    directions[5] = 0.0;
    priorities[0] = 100;
    priorities[1] = 50;
    enabled[0] = 1;
    enabled[1] = 1;

    residuals[0] = 1e-5;
    residuals[1] = 1e-9;
    residuals[2] = 1e-12;

    potential->stored_energy = total_energy * annulus_area / (double)sample_count;

    sample->field_object = field;
    sample->boundary_table = boundary;
    sample->potential_record = potential;
    return HALA_OK;
}

static hala_status_t hala_em_finalize_sample(
    hala_em_standard_case_t* sample,
    const char* report_id,
    const char* result_pkg_id,
    const char* cache_pkg_id,
    const char* regression_pkg_id,
    const char* summary_tag,
    hala_em_capability_state_t report_state,
    hala_em_perf_metrics_t* measured)
{
    hala_em_acceptance_result_t provisional;
    hala_em_acceptance_result_t final_acceptance;
    int64_t report_start;
    int64_t report_end;
    hala_status_t status;

    sample->report = hala_em_interpretation_report_create();
    sample->result_package = hala_em_asset_package_create();
    sample->solver_cache_package = hala_em_asset_package_create();
    sample->regression_package = hala_em_asset_package_create();
    if (!sample->report || !sample->result_package || !sample->solver_cache_package ||
        !sample->regression_package) {
        return hala_em_fail(HALA_ERR_ALLOC, "failed to allocate sample report or packages");
    }

    sample->report->capability_state = report_state;
    hala_em_copy_text(sample->report->object_id, sizeof(sample->report->object_id), report_id);

    report_start = hala_time_monotonic_us();
    memset(&provisional, 0, sizeof(provisional));
    provisional.status = HALA_OK;
    status = hala_em_interpretation_report_build(
        sample->report,
        sample->field_object,
        sample->boundary_table,
        sample->potential_record,
        &sample->contract,
        &sample->integration,
        &provisional,
        measured,
        summary_tag);
    if (status != HALA_OK) {
        return status;
    }
    report_end = hala_time_monotonic_us();
    measured->post_us += report_end - report_start;
    measured->total_us = measured->prepare_us + measured->solve_us + measured->post_us;
    measured->workspace_bytes = hala_em_case_workspace_bytes(sample);

    sample->budget = *measured;
    sample->budget.total_us = hala_em_max_i64(2000, measured->total_us * 4 + 1000);
    sample->budget.workspace_bytes = hala_em_max_i64(65536, measured->workspace_bytes * 2 + 65536);

    status = hala_em_acceptance_evaluate(
        sample,
        sample->field_object,
        sample->boundary_table,
        sample->potential_record,
        sample->report,
        measured,
        &final_acceptance);
    if (status != HALA_OK) {
        return status;
    }

    hala_em_capability_contract_promote(&sample->contract, &final_acceptance, sample->scenario);
    status = hala_em_interpretation_report_build(
        sample->report,
        sample->field_object,
        sample->boundary_table,
        sample->potential_record,
        &sample->contract,
        &sample->integration,
        &final_acceptance,
        measured,
        summary_tag);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_em_asset_package_build(
        sample->result_package,
        HALA_EM_PACKAGE_RESULT_OBJECT,
        result_pkg_id,
        &sample->contract,
        &sample->integration,
        sample->field_object,
        sample->boundary_table,
        sample->potential_record,
        sample->report);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_asset_package_build(
        sample->solver_cache_package,
        HALA_EM_PACKAGE_SOLVER_CACHE,
        cache_pkg_id,
        &sample->contract,
        &sample->integration,
        sample->field_object,
        sample->boundary_table,
        sample->potential_record,
        sample->report);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_em_asset_package_build(
        sample->regression_package,
        HALA_EM_PACKAGE_REGRESSION_SAMPLE,
        regression_pkg_id,
        &sample->contract,
        &sample->integration,
        sample->field_object,
        sample->boundary_table,
        sample->potential_record,
        sample->report);
    if (status != HALA_OK) {
        return status;
    }
    return hala_em_regression_package_embed_case_manifest(sample);
}

hala_status_t hala_em_standard_case_parallel_plate(
    hala_em_standard_case_t* sample,
    int32_t nx,
    int32_t ny,
    double plate_gap_m,
    double plate_height_m,
    double voltage_v)
{
    hala_em_perf_metrics_t measured;
    int64_t sample_count;
    int64_t t0;
    int64_t t1;
    int64_t t2;
    hala_status_t status;

    if (!sample || nx < 2 || ny < 2 || plate_gap_m <= 0.0 || plate_height_m <= 0.0 ||
        !hala_em_is_finite(voltage_v) || fabs(voltage_v) <= 1e-18) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "parallel plate sample arguments are invalid");
    }
    if (!hala_em_grid_dimensions_supported(nx, ny, &sample_count)) {
        return hala_em_fail(HALA_ERR_INVALID_ARG,
                            "parallel plate sample dimensions exceed the supported frozen capacity");
    }
    (void)sample_count;

    hala_em_clear_sample_payload(sample);
    hala_em_version_default(&sample->version);
    hala_em_acceptance_gate_default(&sample->gate);
    sample->gate.rel_linf_error_max = 1e-12;
    hala_em_perf_metrics_zero(&sample->budget);
    hala_em_capability_contract_freeze_stage(&sample->contract);
    sample->contract.public_mask |= HALA_EM_CAP_TEACHING_TEMPLATE;
    hala_em_integration_entry_default(&sample->integration);
    hala_em_copy_text(sample->integration.workspace_entry, sizeof(sample->integration.workspace_entry),
                      "workspace://em/static/parallel_plate");
    hala_em_copy_text(sample->integration.scheduler_entry, sizeof(sample->integration.scheduler_entry),
                      "scheduler://em/static/parallel_plate");
    hala_em_copy_text(sample->integration.project_entry, sizeof(sample->integration.project_entry),
                      "project://em/static/parallel_plate");
    sample->phase = HALA_EM_PHASE_ELECTROSTATIC;
    sample->scenario = HALA_EM_SCENARIO_TEACHING_SAMPLE;
    hala_em_copy_text(sample->case_id, sizeof(sample->case_id),
                      "em.parallel_plate.reference");
    hala_em_copy_text(sample->display_name, sizeof(sample->display_name),
                      "parallel_plate_teaching");
    hala_em_sample_spec_parallel_plate(
        &sample->sample_spec,
        nx,
        ny,
        plate_gap_m,
        plate_height_m,
        voltage_v);

    hala_em_perf_metrics_zero(&measured);
    measured.avx2_candidate = 1;

    t0 = hala_time_monotonic_us();
    status = hala_em_prepare_parallel_plate(sample, nx, ny, plate_gap_m, plate_height_m, voltage_v);
    if (status != HALA_OK) {
        hala_em_clear_sample_payload(sample);
        return status;
    }
    t1 = hala_time_monotonic_us();
    measured.prepare_us = t1 - t0;
    t2 = hala_time_monotonic_us();
    measured.solve_us = t2 - t1;

    status = hala_em_finalize_sample(
        sample,
        "em.parallel_plate.report",
        "em.parallel_plate.result_pkg",
        "em.parallel_plate.cache_pkg",
        "em.parallel_plate.regression_pkg",
        "teaching_sample",
        HALA_EM_CAPABILITY_PUBLIC_FREEZE,
        &measured);
    if (status != HALA_OK) {
        hala_em_clear_sample_payload(sample);
        return status;
    }
    return HALA_OK;
}

hala_status_t hala_em_standard_case_wire_bias(
    hala_em_standard_case_t* sample,
    int32_t nr,
    int32_t ntheta,
    double inner_radius_m,
    double outer_radius_m,
    double current_a)
{
    hala_em_perf_metrics_t measured;
    const hala_em_foundation_packet_t* foundation;
    const hala_em_bridge_plan_t* bridge_plan;
    int64_t sample_count;
    int64_t t0;
    int64_t t1;
    int64_t t2;
    hala_status_t status;

    if (!sample || nr < 2 || ntheta < 3 || inner_radius_m <= 0.0 ||
        outer_radius_m <= inner_radius_m || !hala_em_is_finite(current_a) ||
        fabs(current_a) <= 1e-18) {
        return hala_em_fail(HALA_ERR_INVALID_ARG, "wire bias sample arguments are invalid");
    }
    if (!hala_em_polar_dimensions_supported(nr, ntheta, &sample_count)) {
        return hala_em_fail(HALA_ERR_INVALID_ARG,
                            "wire bias sample dimensions exceed the supported frozen capacity");
    }
    (void)sample_count;
    status = hala_em_foundation_packet_validate();
    if (status != HALA_OK) {
        return status;
    }
    foundation = hala_em_foundation_packet();
    bridge_plan = foundation->external_bridge_plan;

    hala_em_clear_sample_payload(sample);
    hala_em_version_default(&sample->version);
    hala_em_acceptance_gate_default(&sample->gate);
    sample->gate.rel_linf_error_max = 1e-12;
    hala_em_perf_metrics_zero(&sample->budget);
    hala_em_capability_contract_freeze_stage(&sample->contract);
    sample->contract.public_mask &= ~HALA_EM_CAP_TEACHING_TEMPLATE;
    sample->contract.bridge_plan.active = 1;
    hala_em_copy_text(sample->contract.bridge_plan.bridge_name,
                      sizeof(sample->contract.bridge_plan.bridge_name),
                      bridge_plan->bridge_name);
    hala_em_copy_text(sample->contract.bridge_plan.scope,
                      sizeof(sample->contract.bridge_plan.scope),
                      bridge_plan->scope);
    hala_em_copy_text(sample->contract.bridge_plan.replacement_plan,
                      sizeof(sample->contract.bridge_plan.replacement_plan),
                      bridge_plan->replacement_plan);
    hala_em_copy_text(sample->contract.bridge_plan.exit_condition,
                      sizeof(sample->contract.bridge_plan.exit_condition),
                      bridge_plan->exit_condition);
    hala_em_integration_entry_default(&sample->integration);
    hala_em_copy_text(sample->integration.workspace_entry, sizeof(sample->integration.workspace_entry),
                      "workspace://em/static/wire_bias");
    hala_em_copy_text(sample->integration.scheduler_entry, sizeof(sample->integration.scheduler_entry),
                      "scheduler://em/static/wire_bias");
    hala_em_copy_text(sample->integration.project_entry, sizeof(sample->integration.project_entry),
                      "project://em/static/harmonic_bridge");
    sample->phase = HALA_EM_PHASE_MAGNETOSTATIC;
    sample->scenario = HALA_EM_SCENARIO_HARMONIC_BRIDGE;
    hala_em_copy_text(sample->case_id, sizeof(sample->case_id),
                      "em.wire_bias.reference");
    hala_em_copy_text(sample->display_name, sizeof(sample->display_name),
                      "wire_bias_harmonic_bridge");
    hala_em_sample_spec_wire_bias(
        &sample->sample_spec,
        nr,
        ntheta,
        inner_radius_m,
        outer_radius_m,
        current_a);

    hala_em_perf_metrics_zero(&measured);
    measured.avx2_candidate = 1;

    t0 = hala_time_monotonic_us();
    status = hala_em_prepare_wire_bias(sample, nr, ntheta, inner_radius_m, outer_radius_m, current_a);
    if (status != HALA_OK) {
        hala_em_clear_sample_payload(sample);
        return status;
    }
    t1 = hala_time_monotonic_us();
    measured.prepare_us = t1 - t0;
    t2 = hala_time_monotonic_us();
    measured.solve_us = t2 - t1;

    hala_em_warnf(
        HALA_WARN_INFO,
        HALA_STATUS_CODE(HALA_EM_STATUS_INTERNAL_ONLY),
        "harmonic bridge sample remains internal-only during freeze stage");

    status = hala_em_finalize_sample(
        sample,
        "em.wire_bias.report",
        "em.wire_bias.result_pkg",
        "em.wire_bias.cache_pkg",
        "em.wire_bias.regression_pkg",
        "harmonic_bridge",
        HALA_EM_CAPABILITY_INTERNAL_ONLY,
        &measured);
    if (status != HALA_OK) {
        hala_em_clear_sample_payload(sample);
        return status;
    }
    return HALA_OK;
}

static int32_t hala_em_double_equal_with_tolerance(
    double lhs,
    double rhs,
    double tolerance)
{
    return hala_em_is_finite(lhs) &&
           hala_em_is_finite(rhs) &&
           fabs(lhs - rhs) <= tolerance;
}

static int32_t hala_em_foundation_packet_summary_equal(
    const hala_em_foundation_packet_summary_t* lhs,
    const hala_em_foundation_packet_summary_t* rhs)
{
    if (!lhs || !rhs) {
        return 0;
    }

    return strcmp(lhs->packet_id, rhs->packet_id) == 0 &&
           lhs->stage == rhs->stage &&
           strcmp(lhs->version_tag, rhs->version_tag) == 0 &&
           lhs->public_capability_count == rhs->public_capability_count &&
           strcmp(lhs->public_capabilities, rhs->public_capabilities) == 0 &&
           lhs->internal_validation_count == rhs->internal_validation_count &&
           strcmp(lhs->internal_validation, rhs->internal_validation) == 0 &&
           lhs->formal_object_count == rhs->formal_object_count &&
           strcmp(lhs->formal_objects, rhs->formal_objects) == 0 &&
           lhs->workflow_count == rhs->workflow_count &&
           strcmp(lhs->workflows, rhs->workflows) == 0 &&
           lhs->acceptance_gate_count == rhs->acceptance_gate_count &&
           strcmp(lhs->acceptance_gates, rhs->acceptance_gates) == 0 &&
           strcmp(lhs->runtime_alignment, rhs->runtime_alignment) == 0 &&
           strcmp(lhs->reference_profiles, rhs->reference_profiles) == 0 &&
           strcmp(lhs->documentation_assets, rhs->documentation_assets) == 0 &&
           strcmp(lhs->diagnostic_tags, rhs->diagnostic_tags) == 0 &&
           lhs->reclaim_point_count == rhs->reclaim_point_count &&
           strcmp(lhs->reclaim_points, rhs->reclaim_points) == 0 &&
           strcmp(lhs->object_semantics, rhs->object_semantics) == 0 &&
           strcmp(lhs->asset_packs, rhs->asset_packs) == 0 &&
           lhs->stage_deliverable_count == rhs->stage_deliverable_count &&
           strcmp(lhs->stage_deliverables, rhs->stage_deliverables) == 0 &&
           lhs->template_count == rhs->template_count &&
           strcmp(lhs->templates, rhs->templates) == 0 &&
           lhs->acceptance_case_count == rhs->acceptance_case_count &&
           strcmp(lhs->acceptance_cases, rhs->acceptance_cases) == 0 &&
           lhs->integration_route_count == rhs->integration_route_count &&
           strcmp(lhs->integration_routes, rhs->integration_routes) == 0 &&
           lhs->hardware_lane_count == rhs->hardware_lane_count &&
           strcmp(lhs->hardware_lanes, rhs->hardware_lanes) == 0 &&
           lhs->external_bridge_count == rhs->external_bridge_count &&
           strcmp(lhs->external_bridges, rhs->external_bridges) == 0 &&
           lhs->relationship_count == rhs->relationship_count &&
           strcmp(lhs->relationships, rhs->relationships) == 0 &&
           lhs->promotion_rule_count == rhs->promotion_rule_count &&
           strcmp(lhs->promotion_rules, rhs->promotion_rules) == 0 &&
           lhs->readiness_target == rhs->readiness_target &&
           lhs->promotion_ready == rhs->promotion_ready &&
           lhs->blocking_item_count == rhs->blocking_item_count &&
           strcmp(lhs->blocking_items, rhs->blocking_items) == 0 &&
           strcmp(lhs->bridge_name, rhs->bridge_name) == 0 &&
           strcmp(lhs->bridge_scope, rhs->bridge_scope) == 0 &&
           strcmp(lhs->bridge_replacement_plan, rhs->bridge_replacement_plan) == 0 &&
           strcmp(lhs->bridge_exit_condition, rhs->bridge_exit_condition) == 0;
}

static int32_t hala_em_foundation_readiness_summary_equal(
    const hala_em_foundation_readiness_summary_t* lhs,
    const hala_em_foundation_readiness_summary_t* rhs)
{
    if (!lhs || !rhs) {
        return 0;
    }

    return strcmp(lhs->readiness_id, rhs->readiness_id) == 0 &&
           strcmp(lhs->packet_id, rhs->packet_id) == 0 &&
           lhs->current_stage == rhs->current_stage &&
           lhs->promotion_target == rhs->promotion_target &&
           strcmp(lhs->promotion_rule, rhs->promotion_rule) == 0 &&
           hala_em_double_equal_with_tolerance(
               lhs->public_capability_coverage_ratio,
               rhs->public_capability_coverage_ratio,
               1.0e-12) &&
           hala_em_double_equal_with_tolerance(
               lhs->formal_object_coverage_ratio,
               rhs->formal_object_coverage_ratio,
               1.0e-12) &&
           hala_em_double_equal_with_tolerance(
               lhs->workflow_coverage_ratio,
               rhs->workflow_coverage_ratio,
               1.0e-12) &&
           hala_em_double_equal_with_tolerance(
               lhs->deliverable_coverage_ratio,
               rhs->deliverable_coverage_ratio,
               1.0e-12) &&
           hala_em_double_equal_with_tolerance(
               lhs->reclaim_coverage_ratio,
               rhs->reclaim_coverage_ratio,
               1.0e-12) &&
           hala_em_double_equal_with_tolerance(
               lhs->acceptance_case_coverage_ratio,
               rhs->acceptance_case_coverage_ratio,
               1.0e-12) &&
           hala_em_double_equal_with_tolerance(
               lhs->integration_route_coverage_ratio,
               rhs->integration_route_coverage_ratio,
               1.0e-12) &&
           hala_em_double_equal_with_tolerance(
               lhs->bridge_exit_plan_coverage_ratio,
               rhs->bridge_exit_plan_coverage_ratio,
               1.0e-12) &&
           hala_em_double_equal_with_tolerance(
               lhs->max_relative_linf_error,
               rhs->max_relative_linf_error,
               1.0e-18) &&
           hala_em_double_equal_with_tolerance(
               lhs->min_performance_ratio,
               rhs->min_performance_ratio,
               1.0e-12) &&
           lhs->gate_public_capability_coverage == rhs->gate_public_capability_coverage &&
           lhs->gate_formal_object_coverage == rhs->gate_formal_object_coverage &&
           lhs->gate_workflow_coverage == rhs->gate_workflow_coverage &&
           lhs->gate_deliverable_coverage == rhs->gate_deliverable_coverage &&
           lhs->gate_reclaim_coverage == rhs->gate_reclaim_coverage &&
           lhs->gate_acceptance_case_coverage == rhs->gate_acceptance_case_coverage &&
           lhs->gate_integration_route_coverage == rhs->gate_integration_route_coverage &&
           lhs->gate_bridge_exit_plan_coverage == rhs->gate_bridge_exit_plan_coverage &&
           lhs->promotion_ready == rhs->promotion_ready &&
           lhs->blocking_item_count == rhs->blocking_item_count &&
           strcmp(lhs->blocking_items, rhs->blocking_items) == 0 &&
           strcmp(lhs->bridge_name, rhs->bridge_name) == 0 &&
           strcmp(lhs->bridge_scope, rhs->bridge_scope) == 0 &&
           strcmp(lhs->bridge_replacement_plan, rhs->bridge_replacement_plan) == 0 &&
           strcmp(lhs->bridge_exit_condition, rhs->bridge_exit_condition) == 0 &&
           strcmp(lhs->promotion_note, rhs->promotion_note) == 0;
}

static int32_t hala_em_capability_freeze_matrix_entry_summary_equal(
    const hala_em_capability_freeze_matrix_entry_summary_t* lhs,
    const hala_em_capability_freeze_matrix_entry_summary_t* rhs)
{
    return lhs && rhs &&
           strcmp(lhs->capability_id, rhs->capability_id) == 0 &&
           lhs->capability_state == rhs->capability_state &&
           lhs->promotion_stage == rhs->promotion_stage &&
           strcmp(lhs->promotion_rule, rhs->promotion_rule) == 0 &&
           lhs->workflow_mask == rhs->workflow_mask &&
           strcmp(lhs->workflow_names, rhs->workflow_names) == 0 &&
           strcmp(lhs->commitment_lane, rhs->commitment_lane) == 0;
}

static int32_t hala_em_capability_freeze_matrix_summary_equal(
    const hala_em_capability_freeze_matrix_summary_t* lhs,
    const hala_em_capability_freeze_matrix_summary_t* rhs)
{
    int32_t i;

    if (!lhs || !rhs ||
        lhs->capability_count < 0 ||
        rhs->capability_count < 0 ||
        lhs->capability_count > HALA_EM_CAPABILITY_FREEZE_MATRIX_CAP ||
        rhs->capability_count > HALA_EM_CAPABILITY_FREEZE_MATRIX_CAP) {
        return 0;
    }
    if (strcmp(lhs->matrix_id, rhs->matrix_id) != 0 ||
        strcmp(lhs->packet_id, rhs->packet_id) != 0 ||
        lhs->stage != rhs->stage ||
        lhs->capability_count != rhs->capability_count ||
        lhs->public_commitment_count != rhs->public_commitment_count ||
        lhs->internal_validation_count != rhs->internal_validation_count ||
        strcmp(lhs->public_commitments, rhs->public_commitments) != 0 ||
        strcmp(lhs->internal_validations, rhs->internal_validations) != 0) {
        return 0;
    }
    for (i = 0; i < lhs->capability_count; i++) {
        if (!hala_em_capability_freeze_matrix_entry_summary_equal(
                &lhs->capabilities[i],
                &rhs->capabilities[i])) {
            return 0;
        }
    }
    return 1;
}

static int32_t hala_em_self_test_foundation_packet_roundtrip(void)
{
    char manifest[HALA_EM_MANIFEST_CAP];
    hala_em_foundation_packet_summary_t parsed;
    hala_em_foundation_packet_summary_t read_summary;

    memset(&parsed, 0, sizeof(parsed));
    if (hala_em_foundation_packet_format(manifest, sizeof(manifest)) != HALA_OK ||
        hala_em_foundation_packet_parse(manifest, &parsed) != HALA_OK) {
        return 1;
    }

    memset(&read_summary, 0, sizeof(read_summary));
    if (hala_em_foundation_packet_read(&read_summary) != HALA_OK ||
        !hala_em_foundation_packet_summary_equal(&parsed, &read_summary)) {
        return 1;
    }

    return 0;
}

static int32_t hala_em_self_test_foundation_readiness_roundtrip(void)
{
    char manifest[HALA_EM_MANIFEST_CAP];
    hala_em_foundation_readiness_summary_t parsed;
    hala_em_foundation_readiness_summary_t read_summary;

    memset(&parsed, 0, sizeof(parsed));
    if (hala_em_foundation_readiness_format(manifest, sizeof(manifest)) != HALA_OK ||
        hala_em_foundation_readiness_parse(manifest, &parsed) != HALA_OK) {
        return 1;
    }

    memset(&read_summary, 0, sizeof(read_summary));
    if (hala_em_foundation_readiness_read(&read_summary) != HALA_OK ||
        !hala_em_foundation_readiness_summary_equal(&parsed, &read_summary)) {
        return 1;
    }

    return 0;
}

static int32_t hala_em_self_test_capability_freeze_matrix_roundtrip(void)
{
    char manifest[HALA_EM_MANIFEST_CAP];
    hala_em_capability_freeze_matrix_summary_t parsed;
    hala_em_capability_freeze_matrix_summary_t read_summary;

    memset(&parsed, 0, sizeof(parsed));
    if (hala_em_capability_freeze_matrix_format(manifest, sizeof(manifest)) != HALA_OK ||
        hala_em_capability_freeze_matrix_parse(manifest, &parsed) != HALA_OK) {
        return 1;
    }

    memset(&read_summary, 0, sizeof(read_summary));
    if (hala_em_capability_freeze_matrix_read(&read_summary) != HALA_OK ||
        !hala_em_capability_freeze_matrix_summary_equal(&parsed, &read_summary)) {
        return 1;
    }

    return 0;
}

static int32_t hala_em_self_test_object_manifest_roundtrip(
    const hala_em_standard_case_t* sample)
{
    char manifest[HALA_EM_MANIFEST_CAP];
    hala_em_field_object_manifest_summary_t field_parsed;
    hala_em_field_object_manifest_summary_t field_read;
    hala_em_boundary_excitation_table_manifest_summary_t boundary_parsed;
    hala_em_boundary_excitation_table_manifest_summary_t boundary_read;
    hala_em_potential_record_manifest_summary_t potential_parsed;
    hala_em_potential_record_manifest_summary_t potential_read;
    hala_em_interpretation_report_manifest_summary_t report_parsed;
    hala_em_interpretation_report_manifest_summary_t report_read;

    if (!sample || !sample->field_object || !sample->boundary_table ||
        !sample->potential_record || !sample->report) {
        return 1;
    }

    memset(&field_parsed, 0, sizeof(field_parsed));
    if (hala_em_field_object_manifest_format(
            sample->field_object,
            manifest,
            sizeof(manifest)) != HALA_OK ||
        hala_em_field_object_manifest_parse(manifest, &field_parsed) != HALA_OK) {
        return 1;
    }
    memset(&field_read, 0, sizeof(field_read));
    if (hala_em_field_object_manifest_read(sample->field_object, &field_read) != HALA_OK ||
        strcmp(field_parsed.field_object, field_read.field_object) != 0 ||
        field_parsed.sample_count != field_read.sample_count ||
        strcmp(field_parsed.project_route, field_read.project_route) != 0) {
        return 1;
    }

    memset(&boundary_parsed, 0, sizeof(boundary_parsed));
    if (hala_em_boundary_excitation_table_manifest_format(
            sample->boundary_table,
            manifest,
            sizeof(manifest)) != HALA_OK ||
        hala_em_boundary_excitation_table_manifest_parse(
            manifest,
            &boundary_parsed) != HALA_OK) {
        return 1;
    }
    memset(&boundary_read, 0, sizeof(boundary_read));
    if (hala_em_boundary_excitation_table_manifest_read(
            sample->boundary_table,
            &boundary_read) != HALA_OK ||
        strcmp(boundary_parsed.boundary_table, boundary_read.boundary_table) != 0 ||
        boundary_parsed.entry_count != boundary_read.entry_count ||
        boundary_parsed.active_entry_count != boundary_read.active_entry_count) {
        return 1;
    }

    memset(&potential_parsed, 0, sizeof(potential_parsed));
    if (hala_em_potential_record_manifest_format(
            sample->potential_record,
            manifest,
            sizeof(manifest)) != HALA_OK ||
        hala_em_potential_record_manifest_parse(
            manifest,
            &potential_parsed) != HALA_OK) {
        return 1;
    }
    memset(&potential_read, 0, sizeof(potential_read));
    if (hala_em_potential_record_manifest_read(
            sample->potential_record,
            &potential_read) != HALA_OK ||
        strcmp(potential_parsed.potential_record, potential_read.potential_record) != 0 ||
        potential_parsed.sample_count != potential_read.sample_count ||
        strcmp(potential_parsed.scheduler_route, potential_read.scheduler_route) != 0) {
        return 1;
    }

    memset(&report_parsed, 0, sizeof(report_parsed));
    if (hala_em_interpretation_report_manifest_format(
            sample->report,
            manifest,
            sizeof(manifest)) != HALA_OK ||
        hala_em_interpretation_report_manifest_parse(
            manifest,
            &report_parsed) != HALA_OK) {
        return 1;
    }
    memset(&report_read, 0, sizeof(report_read));
    if (hala_em_interpretation_report_manifest_read(
            sample->report,
            &report_read) != HALA_OK ||
        strcmp(report_parsed.report_object, report_read.report_object) != 0 ||
        report_parsed.bridge_active != report_read.bridge_active ||
        strcmp(report_parsed.workspace_route, report_read.workspace_route) != 0) {
        return 1;
    }

    return 0;
}

static int32_t hala_em_self_test_asset_package_manifest_roundtrip(
    const hala_em_asset_package_t* package,
    const hala_em_standard_case_t* sample)
{
    char manifest[HALA_EM_MANIFEST_CAP];
    hala_em_asset_package_manifest_summary_t parsed;
    hala_em_asset_package_manifest_summary_t read_summary;

    if (!package || !sample || !sample->field_object || !sample->boundary_table ||
        !sample->potential_record || !sample->report) {
        return 1;
    }

    memset(&parsed, 0, sizeof(parsed));
    if (hala_em_asset_package_manifest_format(package, manifest, sizeof(manifest)) != HALA_OK ||
        hala_em_asset_package_manifest_parse(manifest, &parsed) != HALA_OK ||
        strcmp(parsed.package_id, package->package_id) != 0 ||
        parsed.package_kind != package->kind ||
        strcmp(parsed.asset_pack_id, package->asset_pack_id) != 0 ||
        strcmp(parsed.asset_pack_path, package->asset_path) != 0 ||
        parsed.capability_state != package->capability_state ||
        parsed.workspace_ready != package->integration.workspace_ready ||
        parsed.scheduler_ready != package->integration.scheduler_ready ||
        parsed.project_ready != package->integration.project_ready ||
        strcmp(parsed.workspace_entry, package->integration.workspace_entry) != 0 ||
        strcmp(parsed.scheduler_entry, package->integration.scheduler_entry) != 0 ||
        strcmp(parsed.project_entry, package->integration.project_entry) != 0 ||
        strcmp(parsed.field_object, sample->field_object->object_id) != 0 ||
        strcmp(parsed.boundary_table, sample->boundary_table->object_id) != 0 ||
        strcmp(parsed.potential_record, sample->potential_record->object_id) != 0 ||
        strcmp(parsed.interpretation_report, sample->report->object_id) != 0 ||
        parsed.bridge_active != package->contract.bridge_plan.active) {
        return 1;
    }

    memset(&read_summary, 0, sizeof(read_summary));
    if (hala_em_asset_package_manifest_read(package, &read_summary) != HALA_OK ||
        strcmp(read_summary.package_id, parsed.package_id) != 0 ||
        read_summary.package_kind != parsed.package_kind ||
        strcmp(read_summary.asset_pack_id, parsed.asset_pack_id) != 0 ||
        strcmp(read_summary.asset_pack_path, parsed.asset_pack_path) != 0 ||
        read_summary.capability_state != parsed.capability_state ||
        read_summary.workspace_ready != parsed.workspace_ready ||
        read_summary.scheduler_ready != parsed.scheduler_ready ||
        read_summary.project_ready != parsed.project_ready ||
        strcmp(read_summary.workspace_entry, parsed.workspace_entry) != 0 ||
        strcmp(read_summary.scheduler_entry, parsed.scheduler_entry) != 0 ||
        strcmp(read_summary.project_entry, parsed.project_entry) != 0 ||
        strcmp(read_summary.field_object, parsed.field_object) != 0 ||
        strcmp(read_summary.boundary_table, parsed.boundary_table) != 0 ||
        strcmp(read_summary.potential_record, parsed.potential_record) != 0 ||
        strcmp(read_summary.interpretation_report, parsed.interpretation_report) != 0 ||
        read_summary.bridge_active != parsed.bridge_active) {
        return 1;
    }

    return 0;
}

static int32_t hala_em_self_test_case_manifest_handoffs(
    const hala_em_standard_case_t* sample)
{
    char standard_manifest[HALA_EM_MANIFEST_CAP];
    char regression_manifest[HALA_EM_MANIFEST_CAP];
    hala_em_standard_case_manifest_summary_t standard_summary;
    hala_em_standard_case_manifest_summary_t standard_read_summary;
    hala_em_regression_case_manifest_summary_t regression_summary;
    hala_em_regression_case_manifest_summary_t regression_read_summary;
    hala_em_standard_case_handoff_t standard_handoff;
    hala_em_standard_case_handoff_t standard_read_handoff;
    hala_em_regression_case_handoff_t regression_handoff;
    hala_em_regression_case_handoff_t regression_parse_handoff;
    hala_em_regression_case_handoff_t regression_read_handoff;

    if (!sample || !sample->result_package || !sample->solver_cache_package ||
        !sample->regression_package) {
        return 1;
    }

    if (hala_em_self_test_asset_package_manifest_roundtrip(
            sample->result_package,
            sample) != 0 ||
        hala_em_self_test_asset_package_manifest_roundtrip(
            sample->solver_cache_package,
            sample) != 0 ||
        hala_em_self_test_asset_package_manifest_roundtrip(
            sample->regression_package,
            sample) != 0) {
        return 1;
    }

    memset(&standard_summary, 0, sizeof(standard_summary));
    if (hala_em_standard_case_manifest_format(
            sample,
            standard_manifest,
            sizeof(standard_manifest)) != HALA_OK ||
        hala_em_standard_case_manifest_parse(
            standard_manifest,
            &standard_summary) != HALA_OK ||
        strcmp(standard_summary.case_id, sample->case_id) != 0 ||
        standard_summary.scenario != sample->scenario ||
        strcmp(standard_summary.workspace_entry, sample->integration.workspace_entry) != 0 ||
        strcmp(standard_summary.scheduler_entry, sample->integration.scheduler_entry) != 0 ||
        strcmp(standard_summary.project_entry, sample->integration.project_entry) != 0 ||
        standard_summary.bridge_active != sample->contract.bridge_plan.active) {
        return 1;
    }
    memset(&standard_read_summary, 0, sizeof(standard_read_summary));
    if (hala_em_standard_case_manifest_read(sample, &standard_read_summary) != HALA_OK ||
        strcmp(standard_read_summary.case_id, standard_summary.case_id) != 0 ||
        standard_read_summary.scenario != standard_summary.scenario ||
        strcmp(standard_read_summary.workspace_route, standard_summary.workspace_route) != 0 ||
        strcmp(standard_read_summary.scheduler_route, standard_summary.scheduler_route) != 0 ||
        strcmp(standard_read_summary.project_route, standard_summary.project_route) != 0 ||
        standard_read_summary.bridge_active != standard_summary.bridge_active) {
        return 1;
    }
    memset(&standard_handoff, 0, sizeof(standard_handoff));
    if (hala_em_standard_case_manifest_handoff_parse(
            standard_manifest,
            &standard_handoff) != HALA_OK ||
        hala_em_integration_entry_validate(&standard_handoff.integration) != HALA_OK ||
        standard_handoff.runtime_present != 1 ||
        strcmp(standard_handoff.integration.workspace_entry,
               sample->integration.workspace_entry) != 0 ||
        strcmp(standard_handoff.integration.scheduler_entry,
               sample->integration.scheduler_entry) != 0 ||
        strcmp(standard_handoff.integration.project_entry,
               sample->integration.project_entry) != 0 ||
        strcmp(standard_handoff.acceptance_case.case_id, sample->case_id) != 0 ||
        standard_handoff.acceptance_case.scenario != sample->scenario ||
        strcmp(standard_handoff.template_asset.template_id,
               standard_summary.template_id) != 0 ||
        strcmp(standard_handoff.template_asset.asset_path,
               standard_summary.template_asset) != 0 ||
        strcmp(standard_handoff.workspace_route.entry_id,
               standard_summary.workspace_route) != 0 ||
        strcmp(standard_handoff.scheduler_route.entry_id,
               standard_summary.scheduler_route) != 0 ||
        strcmp(standard_handoff.project_route.entry_id,
               standard_summary.project_route) != 0 ||
        !hala_em_manifest_double_equal(standard_handoff.gate.completeness_min,
                                       standard_summary.gate.completeness_min) ||
        standard_handoff.report_warning_count != standard_summary.report_warning_count ||
        strcmp(standard_handoff.report_summary,
               standard_summary.report_summary) != 0) {
        return 1;
    }
    memset(&standard_read_handoff, 0, sizeof(standard_read_handoff));
    if (hala_em_standard_case_manifest_handoff_read(
            sample,
            &standard_read_handoff) != HALA_OK ||
        hala_em_integration_entry_validate(&standard_read_handoff.integration) != HALA_OK ||
        standard_read_handoff.runtime_present != standard_handoff.runtime_present ||
        strcmp(standard_read_handoff.integration.workspace_entry,
               standard_handoff.integration.workspace_entry) != 0 ||
        strcmp(standard_read_handoff.integration.scheduler_entry,
               standard_handoff.integration.scheduler_entry) != 0 ||
        strcmp(standard_read_handoff.integration.project_entry,
               standard_handoff.integration.project_entry) != 0 ||
        strcmp(standard_read_handoff.acceptance_case.case_id,
               standard_handoff.acceptance_case.case_id) != 0 ||
        standard_read_handoff.acceptance_case.scenario !=
            standard_handoff.acceptance_case.scenario ||
        strcmp(standard_read_handoff.template_asset.template_id,
               standard_handoff.template_asset.template_id) != 0 ||
        strcmp(standard_read_handoff.template_asset.asset_path,
               standard_handoff.template_asset.asset_path) != 0 ||
        strcmp(standard_read_handoff.workspace_route.entry_id,
               standard_handoff.workspace_route.entry_id) != 0 ||
        strcmp(standard_read_handoff.scheduler_route.entry_id,
               standard_handoff.scheduler_route.entry_id) != 0 ||
        strcmp(standard_read_handoff.project_route.entry_id,
               standard_handoff.project_route.entry_id) != 0 ||
        !hala_em_manifest_double_equal(standard_read_handoff.gate.completeness_min,
                                       standard_handoff.gate.completeness_min) ||
        standard_read_handoff.report_warning_count !=
            standard_handoff.report_warning_count ||
        strcmp(standard_read_handoff.report_summary,
               standard_handoff.report_summary) != 0) {
        return 1;
    }

    memset(&regression_summary, 0, sizeof(regression_summary));
    if (hala_em_regression_package_case_manifest_format(
            sample->regression_package,
            regression_manifest,
            sizeof(regression_manifest)) != HALA_OK ||
        hala_em_regression_case_manifest_parse(
            regression_manifest,
            &regression_summary) != HALA_OK ||
        strcmp(regression_summary.case_id, sample->case_id) != 0 ||
        regression_summary.scenario != sample->scenario ||
        strcmp(regression_summary.workspace_entry,
               sample->integration.workspace_entry) != 0 ||
        strcmp(regression_summary.scheduler_entry,
               sample->integration.scheduler_entry) != 0 ||
        strcmp(regression_summary.project_entry,
               sample->integration.project_entry) != 0 ||
        regression_summary.bridge_active != sample->contract.bridge_plan.active) {
        return 1;
    }
    memset(&regression_read_summary, 0, sizeof(regression_read_summary));
    if (hala_em_regression_package_case_manifest_read(
            sample->regression_package,
            &regression_read_summary) != HALA_OK ||
        strcmp(regression_read_summary.case_id, regression_summary.case_id) != 0 ||
        regression_read_summary.scenario != regression_summary.scenario ||
        strcmp(regression_read_summary.workspace_route,
               regression_summary.workspace_route) != 0 ||
        strcmp(regression_read_summary.scheduler_route,
               regression_summary.scheduler_route) != 0 ||
        strcmp(regression_read_summary.project_route,
               regression_summary.project_route) != 0 ||
        regression_read_summary.bridge_active != regression_summary.bridge_active) {
        return 1;
    }
    memset(&regression_handoff, 0, sizeof(regression_handoff));
    if (hala_em_regression_case_manifest_handoff_parse(
            regression_manifest,
            &regression_handoff) != HALA_OK ||
        hala_em_integration_entry_validate(&regression_handoff.integration) != HALA_OK ||
        regression_handoff.runtime_present != 1 ||
        strcmp(regression_handoff.integration.workspace_entry,
               sample->integration.workspace_entry) != 0 ||
        strcmp(regression_handoff.integration.scheduler_entry,
               sample->integration.scheduler_entry) != 0 ||
        strcmp(regression_handoff.integration.project_entry,
               sample->integration.project_entry) != 0 ||
        strcmp(regression_handoff.acceptance_case.case_id, sample->case_id) != 0 ||
        regression_handoff.acceptance_case.scenario != sample->scenario ||
        strcmp(regression_handoff.template_asset.template_id,
               regression_summary.template_id) != 0 ||
        strcmp(regression_handoff.template_asset.asset_path,
               regression_summary.template_asset) != 0 ||
        strcmp(regression_handoff.workspace_route.entry_id,
               regression_summary.workspace_route) != 0 ||
        strcmp(regression_handoff.scheduler_route.entry_id,
               regression_summary.scheduler_route) != 0 ||
        strcmp(regression_handoff.project_route.entry_id,
               regression_summary.project_route) != 0 ||
        !hala_em_manifest_double_equal(regression_handoff.gate.completeness_min,
                                       regression_summary.gate.completeness_min) ||
        regression_handoff.report_warning_count != regression_summary.report_warning_count ||
        strcmp(regression_handoff.report_summary,
               regression_summary.report_summary) != 0) {
        return 1;
    }
    memset(&regression_parse_handoff, 0, sizeof(regression_parse_handoff));
    if (hala_em_regression_package_case_handoff_parse(
            sample->regression_package,
            &regression_parse_handoff) != HALA_OK ||
        hala_em_integration_entry_validate(&regression_parse_handoff.integration) != HALA_OK ||
        regression_parse_handoff.runtime_present != regression_handoff.runtime_present ||
        strcmp(regression_parse_handoff.integration.workspace_entry,
               regression_handoff.integration.workspace_entry) != 0 ||
        strcmp(regression_parse_handoff.integration.scheduler_entry,
               regression_handoff.integration.scheduler_entry) != 0 ||
        strcmp(regression_parse_handoff.integration.project_entry,
               regression_handoff.integration.project_entry) != 0 ||
        strcmp(regression_parse_handoff.acceptance_case.case_id,
               regression_handoff.acceptance_case.case_id) != 0 ||
        regression_parse_handoff.acceptance_case.scenario !=
            regression_handoff.acceptance_case.scenario ||
        strcmp(regression_parse_handoff.template_asset.template_id,
               regression_handoff.template_asset.template_id) != 0 ||
        strcmp(regression_parse_handoff.template_asset.asset_path,
               regression_handoff.template_asset.asset_path) != 0 ||
        strcmp(regression_parse_handoff.workspace_route.entry_id,
               regression_handoff.workspace_route.entry_id) != 0 ||
        strcmp(regression_parse_handoff.scheduler_route.entry_id,
               regression_handoff.scheduler_route.entry_id) != 0 ||
        strcmp(regression_parse_handoff.project_route.entry_id,
               regression_handoff.project_route.entry_id) != 0 ||
        !hala_em_manifest_double_equal(regression_parse_handoff.gate.completeness_min,
                                       regression_handoff.gate.completeness_min) ||
        regression_parse_handoff.report_warning_count !=
            regression_handoff.report_warning_count ||
        strcmp(regression_parse_handoff.report_summary,
               regression_handoff.report_summary) != 0) {
        return 1;
    }
    memset(&regression_read_handoff, 0, sizeof(regression_read_handoff));
    if (hala_em_regression_package_case_handoff_read(
            sample->regression_package,
            &regression_read_handoff) != HALA_OK ||
        hala_em_integration_entry_validate(&regression_read_handoff.integration) != HALA_OK ||
        regression_read_handoff.runtime_present != regression_handoff.runtime_present ||
        strcmp(regression_read_handoff.integration.workspace_entry,
               regression_handoff.integration.workspace_entry) != 0 ||
        strcmp(regression_read_handoff.integration.scheduler_entry,
               regression_handoff.integration.scheduler_entry) != 0 ||
        strcmp(regression_read_handoff.integration.project_entry,
               regression_handoff.integration.project_entry) != 0 ||
        strcmp(regression_read_handoff.acceptance_case.case_id,
               regression_handoff.acceptance_case.case_id) != 0 ||
        regression_read_handoff.acceptance_case.scenario !=
            regression_handoff.acceptance_case.scenario ||
        strcmp(regression_read_handoff.template_asset.template_id,
               regression_handoff.template_asset.template_id) != 0 ||
        strcmp(regression_read_handoff.template_asset.asset_path,
               regression_handoff.template_asset.asset_path) != 0 ||
        strcmp(regression_read_handoff.workspace_route.entry_id,
               regression_handoff.workspace_route.entry_id) != 0 ||
        strcmp(regression_read_handoff.scheduler_route.entry_id,
               regression_handoff.scheduler_route.entry_id) != 0 ||
        strcmp(regression_read_handoff.project_route.entry_id,
               regression_handoff.project_route.entry_id) != 0 ||
        !hala_em_manifest_double_equal(regression_read_handoff.gate.completeness_min,
                                       regression_handoff.gate.completeness_min) ||
        regression_read_handoff.report_warning_count !=
            regression_handoff.report_warning_count ||
        strcmp(regression_read_handoff.report_summary,
               regression_handoff.report_summary) != 0) {
        return 1;
    }

    return 0;
}

int32_t hala_em_freeze_run_self_test(void)
{
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_t* bridge = hala_em_standard_case_create();
    const hala_em_acceptance_case_desc_t* teaching_desc =
        hala_em_acceptance_case_desc_for_scenario(HALA_EM_SCENARIO_TEACHING_SAMPLE);
    const hala_em_acceptance_case_desc_t* bridge_desc =
        hala_em_acceptance_case_desc_for_scenario(HALA_EM_SCENARIO_HARMONIC_BRIDGE);
    int32_t fail = 0;

    if (!teaching || !bridge) {
        fail = 1;
        goto cleanup;
    }
    if (hala_em_foundation_packet_validate() != HALA_OK) {
        fail = 1;
        goto cleanup;
    }
    if (hala_em_self_test_foundation_packet_roundtrip() != 0 ||
        hala_em_self_test_foundation_readiness_roundtrip() != 0 ||
        hala_em_self_test_capability_freeze_matrix_roundtrip() != 0) {
        fail = 1;
        goto cleanup;
    }
    if (!hala_em_foundation_packet() ||
        hala_em_public_capability_count() < 5 ||
        hala_em_internal_validation_capability_count() < 5 ||
        hala_em_formal_object_contract_count() < 4 ||
        hala_em_object_semantics_contract_count() < 4 ||
        hala_em_workflow_contract_count() < 3 ||
        hala_em_acceptance_gate_contract_count() < 3 ||
        hala_em_external_bridge_count() < 3 ||
        hala_em_relationship_contract_count() < 10 ||
        hala_em_reclaim_point_count() < 5 ||
        hala_em_stage_deliverable_count() < 7 ||
        hala_em_acceptance_case_desc_count() < 2 ||
        hala_em_integration_route_count() < 3 ||
        hala_em_hardware_lane_count() < 3 ||
        hala_em_promotion_rule_count() < 3 ||
        !hala_em_foundation_readiness()) {
        fail = 1;
        goto cleanup;
    }
    if (!teaching_desc || !bridge_desc) {
        fail = 1;
        goto cleanup;
    }
    if (hala_em_standard_case_build_for_scenario(teaching,
                                                 teaching_desc->scenario) != HALA_OK) {
        fail = 1;
        goto cleanup;
    }
    if (hala_em_standard_case_validate(teaching) != HALA_OK) {
        fail = 1;
        goto cleanup;
    }
    if (hala_em_self_test_object_manifest_roundtrip(teaching) != 0) {
        fail = 1;
        goto cleanup;
    }
    if (hala_em_self_test_case_manifest_handoffs(teaching) != 0) {
        fail = 1;
        goto cleanup;
    }
    if (hala_em_standard_case_build_for_scenario(bridge,
                                                 bridge_desc->scenario) != HALA_OK) {
        fail = 1;
        goto cleanup;
    }
    if (hala_em_standard_case_validate(bridge) != HALA_OK) {
        fail = 1;
        goto cleanup;
    }
    if (hala_em_self_test_object_manifest_roundtrip(bridge) != 0) {
        fail = 1;
        goto cleanup;
    }
    if (hala_em_self_test_case_manifest_handoffs(bridge) != 0) {
        fail = 1;
        goto cleanup;
    }

cleanup:
    hala_em_standard_case_destroy(teaching);
    hala_em_standard_case_destroy(bridge);
    return fail;
}
