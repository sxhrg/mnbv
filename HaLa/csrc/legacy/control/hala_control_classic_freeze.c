#include "hala_control_classic_freeze.h"
#include "../../include/hala_memory.h"

#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#ifdef HALA_WINDOWS
#include <direct.h>
#include <sys/stat.h>
#else
#include <sys/stat.h>
#include <sys/types.h>
#endif

#define HALA_CONTROL_CLASSIC_VERSION_MAJOR 1
#define HALA_CONTROL_CLASSIC_VERSION_MINOR 0
#define HALA_CONTROL_CLASSIC_VERSION_PATCH 0
#define HALA_CONTROL_CLASSIC_DEFAULT_PROFILE_NAME "classic_control_default_acceptance"
#define HALA_CONTROL_CLASSIC_DEFAULT_MIN_FUNCTIONAL_COMPLETENESS 1.0
#define HALA_CONTROL_CLASSIC_DEFAULT_MIN_NUMERIC_STABILITY 0.99
#define HALA_CONTROL_CLASSIC_DEFAULT_MAX_BUILD_TIME_MS 250.0
#define HALA_CONTROL_CLASSIC_DEFAULT_MIN_FREQUENCY_POINTS 512
#define HALA_CONTROL_CLASSIC_DEFAULT_TARGET_PHASE_MARGIN_DEG 35.0
#define HALA_CONTROL_CLASSIC_DEFAULT_TARGET_GAIN_MARGIN_DB 6.0
#define HALA_CONTROL_CLASSIC_FOUNDATION_STAGE_NAME "foundation_freeze"
#define HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_ID "classic_control_diagnostic_tags"
#define HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_VERSION "1.0.0"
#define HALA_CONTROL_CLASSIC_PERFORMANCE_PROFILE_ID "classic_control_cpu_baseline"
#define HALA_CONTROL_CLASSIC_PERFORMANCE_MEASUREMENT_POLICY \
    "stable-package-build baseline on shared CPU path; AVX2, AVX-512, and CUDA remain " \
    "internal validation lanes only"
#define HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_FILE_ASSET \
    "rsrc/hala-control/assets/classic_control_foundation_freeze.json"
#define HALA_CONTROL_CLASSIC_DEFAULT_ACCEPTANCE_FILE_ASSET \
    "rsrc/hala-control/assets/classic_control_default_acceptance.json"
#define HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_FILE_ASSET \
    "rsrc/hala-control/assets/classic_control_diagnostic_contract.json"
#define HALA_CONTROL_CLASSIC_PERFORMANCE_PROFILE_FILE_ASSET \
    "rsrc/hala-control/assets/classic_control_performance_profile.json"
#define HALA_CONTROL_CLASSIC_TEACHING_TEMPLATE_FILE_ASSET \
    "rsrc/hala-control/assets/classic_control_teaching_template.json"
#define HALA_CONTROL_CLASSIC_FREQUENCY_RESEARCH_TEMPLATE_FILE_ASSET \
    "rsrc/hala-control/assets/classic_control_frequency_research_template.json"
#define HALA_CONTROL_CLASSIC_TEACHING_CASE_PACKAGE_FILE_ASSET \
    "rsrc/hala-control/assets/classic_control_teaching_case_package.json"
#define HALA_CONTROL_CLASSIC_FREQUENCY_RESEARCH_CASE_PACKAGE_FILE_ASSET \
    "rsrc/hala-control/assets/classic_control_frequency_research_case_package.json"
#define HALA_CONTROL_CLASSIC_RESULT_OBJECT_CASE_PACKAGE_FILE_ASSET \
    "rsrc/hala-control/assets/classic_control_result_object_case_package.json"
#define HALA_CONTROL_CLASSIC_TUNING_CACHE_CASE_PACKAGE_FILE_ASSET \
    "rsrc/hala-control/assets/classic_control_tuning_cache_case_package.json"
#define HALA_CONTROL_CLASSIC_NOTE_FREQUENCY_GRID_BELOW_MINIMUM_POINTS "frequency_grid_below_minimum_points"
#define HALA_CONTROL_CLASSIC_NOTE_PHASE_MARGIN_BELOW_TARGET "phase_margin_below_target"
#define HALA_CONTROL_CLASSIC_NOTE_GAIN_MARGIN_BELOW_TARGET "gain_margin_below_target"
#define HALA_CONTROL_CLASSIC_NOTE_FORMAL_OBJECT_LINKAGE_INCOMPLETE "formal_object_linkage_incomplete"
#define HALA_CONTROL_CLASSIC_NOTE_NUMERIC_STABILITY_GATE_FAILED "numeric_stability_gate_failed"
#define HALA_CONTROL_CLASSIC_NOTE_BUILD_TIME_EXCEEDS_BUDGET "build_time_exceeds_budget"
#define HALA_CONTROL_CLASSIC_TAG_ACCEPTANCE_PENDING "acceptance_pending"
#define HALA_CONTROL_CLASSIC_TAG_ACCEPTANCE_SUMMARIZED "acceptance_summarized"
#define HALA_CONTROL_CLASSIC_ARRAY_COUNT(items) ((int32_t)(sizeof(items) / sizeof((items)[0])))

static const char* const s_classic_control_public_capabilities[] = {
    "control_object",
    "stability_margin_archive",
    "frequency_response_record",
    "explanation_report",
    "control_identification_result_object_package",
    "tuning_closed_loop_cache_package",
    "bench_regression_sample_package",
    "classic_control_teaching_template",
    "classic_control_frequency_research_template",
    "workspace_scheduler_project_entry",
    "classic_control_foundation_workspace_entry",
    "classic_control_acceptance_evaluation",
    "classic_control_diagnostic_contract",
    "classic_control_validate_diagnostic_contract",
    "classic_control_shared_foundation_reuse_points",
    "classic_control_shared_foundation_reuse_point_find",
    "classic_control_reference_profiles",
    "classic_control_foundation_backflow_targets",
    "classic_control_foundation_freeze_ready",
};

static const char* const s_classic_control_internal_validation_capabilities[] = {
    "matlab_workflow_reference",
    "simulink_threshold_reference",
    "scilab_xcos_threshold_reference",
    "legacy_mat_csv_bridge_ingest",
    "avx2_frequency_discrete_batch_lane",
    "avx512_state_update_mpc_batch_lane",
    "cuda_identification_scan_lane",
};

static const char* const s_classic_control_frozen_asset_paths[] = {
    HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_FILE_ASSET,
    HALA_CONTROL_CLASSIC_DEFAULT_ACCEPTANCE_FILE_ASSET,
    HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_FILE_ASSET,
    HALA_CONTROL_CLASSIC_PERFORMANCE_PROFILE_FILE_ASSET,
    HALA_CONTROL_CLASSIC_TEACHING_TEMPLATE_FILE_ASSET,
    HALA_CONTROL_CLASSIC_FREQUENCY_RESEARCH_TEMPLATE_FILE_ASSET,
    HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ASSET_PATH,
    HALA_CONTROL_CLASSIC_TEACHING_CASE_PACKAGE_FILE_ASSET,
    HALA_CONTROL_CLASSIC_FREQUENCY_RESEARCH_CASE_PACKAGE_FILE_ASSET,
    HALA_CONTROL_CLASSIC_RESULT_OBJECT_CASE_PACKAGE_FILE_ASSET,
    HALA_CONTROL_CLASSIC_TUNING_CACHE_CASE_PACKAGE_FILE_ASSET,
};

static const char* const s_classic_control_foundation_asset_names[] = {
    "foundation_packet",
    "default_acceptance",
    "diagnostic_contract",
    "performance_profile",
    "teaching_template",
    "frequency_research_template",
    "workspace_entry",
    "teaching_case_package",
    "frequency_research_case_package",
    "result_object_case_package",
    "tuning_cache_case_package",
};

typedef struct {
    const char* owner;
    const char* const* tags;
    int32_t tag_count;
} s_classic_control_formal_tag_set_t;

typedef struct {
    const char* route_id;
    const char* target;
} s_classic_control_diagnostic_route_def_t;

typedef struct {
    const char* asset_id;
    const char* file_asset;
} s_classic_control_frozen_asset_descriptor_def_t;

typedef struct {
    const char* route_id;
    const char* display_name;
    const char* target;
    const char* const* package_kinds;
    int32_t package_kind_count;
    const char* const* required_objects;
    int32_t required_object_count;
    const char* commitment;
    const char* project_family;
    const char* scheduler_lane;
    int32_t public_route;
} s_classic_control_workspace_route_contract_def_t;

typedef struct {
    const char* reuse_id;
    const char* foundation_owner;
    const char* foundation_asset;
    const char* reuse_kind;
    const char* purpose;
    const char* const* required_objects;
    int32_t required_object_count;
    const char* const* workflow_lanes;
    int32_t workflow_lane_count;
    const char* const* diagnostic_tags;
    int32_t diagnostic_tag_count;
    const char* writeback_target;
    const char* commitment;
} s_classic_control_reuse_point_def_t;

typedef struct {
    const char* template_id;
    const char* scenario;
    const char* workflow_id;
    const char* asset_path;
    const char* commitment;
    const char* reference_profile;
    const char* builder;
} s_classic_control_template_asset_def_t;

typedef struct {
    const char* sample_id;
    const char* title;
    const char* description;
    const char* workflow_role;
    const char* package_kind;
    const char* asset_path;
    const char* template_id;
    const char* scenario;
    const char* const* required_objects;
    int32_t required_object_count;
    const char* const* integration_targets;
    int32_t integration_target_count;
} s_classic_control_public_sample_package_def_t;

typedef struct {
    const char* case_id;
    const char* package_id;
    double build_time_ms;
    double functional_completeness;
    double numeric_stability;
    int32_t frequency_points;
} s_classic_control_performance_baseline_case_def_t;

typedef struct {
    const char* workflow_id;
    const char* display_name;
    const char* const* required_objects;
    int32_t required_object_count;
    const char* const* outputs;
    int32_t output_count;
    const char* commitment;
} s_classic_control_workflow_contract_def_t;

typedef struct {
    const char* gate_id;
    const char* dimension;
    const char* metric_id;
    const char* comparator;
    double threshold;
    const char* unit;
    const char* const* evidence_assets;
    int32_t evidence_asset_count;
    int32_t public_gate;
} s_classic_control_acceptance_gate_spec_def_t;

typedef struct {
    const char* case_id;
    const char* stage;
    const char* package_kind;
    const char* scenario;
    const char* title;
    const char* description;
    const char* workflow_role;
    const char* template_id;
    const char* builder;
    const char* asset_path;
    const char* const* workflow_lanes;
    int32_t workflow_lane_count;
    const char* const* gate_ids;
    int32_t gate_id_count;
    int32_t public_case;
} s_classic_control_acceptance_case_def_t;

typedef struct {
    const char* deliverable_id;
    const char* category;
    const char* asset_path;
    const char* stage;
    const char* commitment;
    const char* const* audience;
    int32_t audience_count;
} s_classic_control_stage_deliverable_def_t;

typedef struct {
    const char* object_id;
    const char* display_name;
    const char* asset_path;
    const char* commitment;
    const char* const* required_by_workflows;
    int32_t required_workflow_count;
    const char* const* integration_targets;
    int32_t integration_target_count;
} s_classic_control_formal_object_def_t;

typedef struct {
    const char* pack_id;
    const char* display_name;
    const char* asset_path;
    const char* commitment;
    const char* const* required_by_workflows;
    int32_t required_workflow_count;
    const char* const* integration_targets;
    int32_t integration_target_count;
} s_classic_control_formal_asset_pack_def_t;

typedef struct {
    const char* capability_id;
    const char* display_name;
    const char* const* covered_capabilities;
    int32_t covered_capability_count;
    const char* commitment;
    const char* current_stage;
    const char* mainline_decision_stage;
    const char* disposition;
    const char* const* served_workflows;
    int32_t served_workflow_count;
    const char* const* evidence_assets;
    int32_t evidence_asset_count;
    const char* const* integration_targets;
    int32_t integration_target_count;
    const char* summary;
} s_classic_control_capability_commitment_def_t;

typedef struct {
    const char* relationship_id;
    const char* counterpart_id;
    const char* relationship_type;
    const char* summary;
    const char* const* evidence_assets;
    int32_t evidence_asset_count;
} s_classic_control_relationship_contract_def_t;

typedef struct {
    const char* delivery_id;
    const char* category;
    const char* commitment;
    const char* const* asset_paths;
    int32_t asset_path_count;
    const char* const* acceptance_gates;
    int32_t acceptance_gate_count;
    int32_t ready;
    const char* summary;
} s_classic_control_delivery_checklist_item_def_t;

typedef struct {
    const char* role_id;
    const char* display_name;
    const char* working_mode;
    const char* const* served_workflows;
    int32_t served_workflow_count;
    const char* const* required_capabilities;
    int32_t required_capability_count;
    const char* const* evidence_assets;
    int32_t evidence_asset_count;
    const char* summary;
} s_classic_control_user_role_profile_def_t;

typedef struct {
    const char* temporary_bridge_scope;
    const char* replacement_plan;
    const char* exit_condition;
} s_classic_control_external_bridge_policy_def_t;

typedef struct {
    const char* bridge_id;
    const char* upstream;
    const char* scope;
    const char* commitment;
    const char* replacement_plan;
    const char* exit_condition;
} s_classic_control_external_bridge_def_t;

typedef struct {
    const char* capability_id;
    const char* current_commitment;
    const char* target_commitment;
    const char* target_stage;
    const char* condition;
} s_classic_control_promotion_rule_def_t;

static const char* const s_classic_control_workflow_lanes[] = {
    "control_object_model_boundary_confirm",
    "object_loading_identification_data_prepare",
    "controller_selection_tuning_config",
};

static const char* const s_classic_control_frozen_objects[] = {
    "control_object",
    "stability_margin_archive",
    "frequency_response_record",
    "explanation_report",
};

static const char* const s_classic_control_package_kinds[] = {
    "control_identification_result_object_package",
    "tuning_closed_loop_cache_package",
    "bench_regression_sample_package",
};

static const s_classic_control_frozen_asset_descriptor_def_t
    s_classic_control_frozen_asset_descriptors[] = {
        {
            "foundation_packet",
            HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_FILE_ASSET,
        },
        {
            "default_acceptance",
            HALA_CONTROL_CLASSIC_DEFAULT_ACCEPTANCE_FILE_ASSET,
        },
        {
            "diagnostic_contract",
            HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_FILE_ASSET,
        },
        {
            "performance_profile",
            HALA_CONTROL_CLASSIC_PERFORMANCE_PROFILE_FILE_ASSET,
        },
        {
            "teaching_template",
            HALA_CONTROL_CLASSIC_TEACHING_TEMPLATE_FILE_ASSET,
        },
        {
            "frequency_research_template",
            HALA_CONTROL_CLASSIC_FREQUENCY_RESEARCH_TEMPLATE_FILE_ASSET,
        },
        {
            "workspace_entry",
            HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ASSET_PATH,
        },
        {
            "teaching_case_package",
            HALA_CONTROL_CLASSIC_TEACHING_CASE_PACKAGE_FILE_ASSET,
        },
        {
            "frequency_research_case_package",
            HALA_CONTROL_CLASSIC_FREQUENCY_RESEARCH_CASE_PACKAGE_FILE_ASSET,
        },
        {
            "result_object_case_package",
            HALA_CONTROL_CLASSIC_RESULT_OBJECT_CASE_PACKAGE_FILE_ASSET,
        },
        {
            "tuning_cache_case_package",
            HALA_CONTROL_CLASSIC_TUNING_CACHE_CASE_PACKAGE_FILE_ASSET,
        },
    };

static const char* const s_classic_control_delivery_categories[] = {
    "function",
    "performance",
    "diagnostics",
    "documentation",
    "templates",
    "public_samples",
    "integration",
};

static const char* const s_classic_control_user_role_ids[] = {
    "control_system_algorithm_engineer",
    "control_system_application_researcher",
};

static const char* const s_classic_control_audience_all_roles[] = {
    "control_system_algorithm_engineer",
    "control_system_application_researcher",
};

static const char* const s_classic_control_commitment_levels[] = {
    "internal_validation",
    "public_freeze",
    "mainline_ready",
};

static const char* const s_classic_control_stage_names[] = {
    "foundation_freeze",
    "first_usable_capability",
    "cross_module_coordination",
    "performance_closure",
};

static const char* const s_classic_control_capability_dispositions[] = {
    "public_commitment",
    "internal_validation_only",
    "freeze_gate",
};

static const char* const s_classic_control_relationship_types[] = {
    "workflow_service",
    "workflow_reference",
    "shared_foundation_dependency",
    "whole_machine_integration",
};

static const char* const s_classic_control_capability_commitment_integration_targets[] = {
    "desktop_workspace",
    "task_scheduler",
    "project_space",
};

static const char* const s_classic_control_hardware_acceleration_served_workflows[] = {
    "object_loading_identification_data_prepare",
    "controller_selection_tuning_config",
};

static const char* const s_classic_control_frozen_object_carriers_covered_capabilities[] = {
    "control_object",
    "stability_margin_archive",
    "frequency_response_record",
    "explanation_report",
};

static const char* const s_classic_control_frozen_object_carriers_evidence_assets[] = {
    "control_identification_result_object_package/control_object",
    "control_identification_result_object_package/stability_margin_archive",
    "control_identification_result_object_package/frequency_response_record",
    "control_identification_result_object_package/explanation_report",
};

static const char* const s_classic_control_formal_asset_packages_covered_capabilities[] = {
    "control_identification_result_object_package",
    "tuning_closed_loop_cache_package",
    "bench_regression_sample_package",
};

static const char* const s_classic_control_formal_asset_packages_evidence_assets[] = {
    "control_identification_result_object_package",
    "tuning_closed_loop_cache_package",
    "bench_regression_sample_package",
};

static const char* const
    s_classic_control_templates_and_whole_machine_entry_covered_capabilities[] = {
        "classic_control_teaching_template",
        "classic_control_frequency_research_template",
        "workspace_scheduler_project_entry",
        "classic_control_foundation_workspace_entry",
    };

static const char* const
    s_classic_control_templates_and_whole_machine_entry_evidence_assets[] = {
        "rsrc/hala-control/assets/classic_control_teaching_template.json",
        "rsrc/hala-control/assets/classic_control_frequency_research_template.json",
        "rsrc/hala-control/workspace-entry/classic_control_workspace_entry.json",
    };

static const char* const
    s_classic_control_acceptance_and_diagnostic_contracts_covered_capabilities[] = {
        "classic_control_acceptance_evaluation",
        "classic_control_diagnostic_contract",
        "classic_control_validate_diagnostic_contract",
    };

static const char* const
    s_classic_control_acceptance_and_diagnostic_contracts_evidence_assets[] = {
        "rsrc/hala-control/assets/classic_control_default_acceptance.json",
        "rsrc/hala-control/assets/classic_control_diagnostic_contract.json",
        "rsrc/hala-control/assets/classic_control_performance_profile.json",
    };

static const char* const
    s_classic_control_shared_foundation_writeback_contracts_covered_capabilities[] = {
        "classic_control_shared_foundation_reuse_points",
        "classic_control_shared_foundation_reuse_point_find",
        "classic_control_reference_profiles",
        "classic_control_foundation_backflow_targets",
    };

static const char* const
    s_classic_control_shared_foundation_writeback_contracts_evidence_assets[] = {
        "document_02/unified_runtime_and_error_model/classic_control_error_model",
        "document_02/unified_runtime_and_error_model/classic_control_diagnostic_labels",
        "document_02/unified_memory_allocator_and_object_pool/classic_control_object_cache_reuse",
        "document_02/array_tensor_and_sparse_container/classic_control_frequency_grid_and_state_matrix_transport",
        "document_02/numeric_and_special_function_core/classic_control_frequency_margin_numeric_kernels",
    };

static const char* const s_classic_control_foundation_freeze_gate_covered_capabilities[] = {
    "classic_control_foundation_freeze_ready",
};

static const char* const s_classic_control_foundation_freeze_gate_evidence_assets[] = {
    "rsrc/hala-control/assets/classic_control_foundation_freeze.json",
    "rsrc/hala-control/assets/classic_control_teaching_case_package.json",
    "rsrc/hala-control/assets/classic_control_frequency_research_case_package.json",
    "rsrc/hala-control/assets/classic_control_result_object_case_package.json",
    "rsrc/hala-control/assets/classic_control_tuning_cache_case_package.json",
};

static const char* const
    s_classic_control_workflow_reference_and_bridge_lanes_covered_capabilities[] = {
        "matlab_workflow_reference",
        "simulink_threshold_reference",
        "scilab_xcos_threshold_reference",
        "legacy_mat_csv_bridge_ingest",
    };

static const char* const
    s_classic_control_workflow_reference_and_bridge_lanes_evidence_assets[] = {
        "rsrc/hala-control/assets/classic_control_foundation_freeze.json",
        "rsrc/hala-control/assets/classic_control_teaching_case_package.json",
        "rsrc/hala-control/assets/classic_control_frequency_research_case_package.json",
    };

static const char* const
    s_classic_control_hardware_acceleration_validation_lanes_covered_capabilities[] = {
        "avx2_frequency_discrete_batch_lane",
        "avx512_state_update_mpc_batch_lane",
        "cuda_identification_scan_lane",
    };

static const char* const
    s_classic_control_hardware_acceleration_validation_lanes_evidence_assets[] = {
        "rsrc/hala-control/assets/classic_control_performance_profile.json",
    };

static const s_classic_control_capability_commitment_def_t
    s_classic_control_capability_commitments[] = {
        {
            "frozen_object_carriers",
            "Frozen Object Carriers",
            s_classic_control_frozen_object_carriers_covered_capabilities,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_frozen_object_carriers_covered_capabilities),
            "public_freeze",
            "foundation_freeze",
            "first_usable_capability",
            "public_commitment",
            s_classic_control_workflow_lanes,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_lanes),
            s_classic_control_frozen_object_carriers_evidence_assets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_frozen_object_carriers_evidence_assets),
            s_classic_control_capability_commitment_integration_targets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_capability_commitment_integration_targets),
            "Freeze the four formal objects as the only long-lived carriers for classic-control modeling, identification preparation, and tuning workflows.",
        },
        {
            "formal_asset_packages",
            "Formal Asset Packages",
            s_classic_control_formal_asset_packages_covered_capabilities,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_formal_asset_packages_covered_capabilities),
            "public_freeze",
            "foundation_freeze",
            "first_usable_capability",
            "public_commitment",
            s_classic_control_workflow_lanes,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_lanes),
            s_classic_control_formal_asset_packages_evidence_assets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_formal_asset_packages_evidence_assets),
            s_classic_control_capability_commitment_integration_targets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_capability_commitment_integration_targets),
            "Promote result-object, tuning-cache, and regression-sample packages as the formal asset paths instead of temporary scripts.",
        },
        {
            "templates_and_whole_machine_entry",
            "Templates and Whole-Machine Entry",
            s_classic_control_templates_and_whole_machine_entry_covered_capabilities,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_templates_and_whole_machine_entry_covered_capabilities),
            "public_freeze",
            "foundation_freeze",
            "first_usable_capability",
            "public_commitment",
            s_classic_control_workflow_lanes,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_lanes),
            s_classic_control_templates_and_whole_machine_entry_evidence_assets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_templates_and_whole_machine_entry_evidence_assets),
            s_classic_control_capability_commitment_integration_targets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_capability_commitment_integration_targets),
            "Freeze teaching/research templates and the unified workspace, scheduler, and project entry routes as the external workflow shell.",
        },
        {
            "acceptance_and_diagnostic_contracts",
            "Acceptance and Diagnostic Contracts",
            s_classic_control_acceptance_and_diagnostic_contracts_covered_capabilities,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_acceptance_and_diagnostic_contracts_covered_capabilities),
            "public_freeze",
            "foundation_freeze",
            "first_usable_capability",
            "public_commitment",
            s_classic_control_workflow_lanes,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_lanes),
            s_classic_control_acceptance_and_diagnostic_contracts_evidence_assets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_acceptance_and_diagnostic_contracts_evidence_assets),
            s_classic_control_capability_commitment_integration_targets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_capability_commitment_integration_targets),
            "Freeze functional, numeric, and performance acceptance plus shared diagnostic tags as the only formal judgment contract.",
        },
        {
            "shared_foundation_writeback_contracts",
            "Shared-Foundation Writeback Contracts",
            s_classic_control_shared_foundation_writeback_contracts_covered_capabilities,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_shared_foundation_writeback_contracts_covered_capabilities),
            "public_freeze",
            "foundation_freeze",
            "cross_module_coordination",
            "public_commitment",
            s_classic_control_workflow_lanes,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_lanes),
            s_classic_control_shared_foundation_writeback_contracts_evidence_assets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_shared_foundation_writeback_contracts_evidence_assets),
            s_classic_control_capability_commitment_integration_targets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_capability_commitment_integration_targets),
            "Freeze reusable shared-foundation contracts and document-02 writeback targets before cross-module expansion.",
        },
        {
            "foundation_freeze_gate",
            "Foundation Freeze Gate",
            s_classic_control_foundation_freeze_gate_covered_capabilities,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_foundation_freeze_gate_covered_capabilities),
            "public_freeze",
            "foundation_freeze",
            "foundation_freeze",
            "freeze_gate",
            s_classic_control_workflow_lanes,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_lanes),
            s_classic_control_foundation_freeze_gate_evidence_assets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_foundation_freeze_gate_evidence_assets),
            s_classic_control_capability_commitment_integration_targets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_capability_commitment_integration_targets),
            "Freeze readiness is only granted after objects, routes, acceptance samples, and shared-foundation writeback targets are all simultaneously valid.",
        },
        {
            "workflow_reference_and_bridge_lanes",
            "Workflow Reference and Bridge Lanes",
            s_classic_control_workflow_reference_and_bridge_lanes_covered_capabilities,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_workflow_reference_and_bridge_lanes_covered_capabilities),
            "internal_validation",
            "foundation_freeze",
            "first_usable_capability",
            "internal_validation_only",
            s_classic_control_workflow_lanes,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_lanes),
            s_classic_control_workflow_reference_and_bridge_lanes_evidence_assets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_workflow_reference_and_bridge_lanes_evidence_assets),
            NULL,
            0,
            "External workflow references and legacy one-way ingestion remain validation-only and must exit before first usable capability is declared.",
        },
        {
            "hardware_acceleration_validation_lanes",
            "Hardware Acceleration Validation Lanes",
            s_classic_control_hardware_acceleration_validation_lanes_covered_capabilities,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_hardware_acceleration_validation_lanes_covered_capabilities),
            "internal_validation",
            "foundation_freeze",
            "performance_closure",
            "internal_validation_only",
            s_classic_control_hardware_acceleration_served_workflows,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_hardware_acceleration_served_workflows),
            s_classic_control_hardware_acceleration_validation_lanes_evidence_assets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_hardware_acceleration_validation_lanes_evidence_assets),
            NULL,
            0,
            "AVX2, AVX-512, and CUDA paths remain internal until user-visible latency gains are proven during performance closure.",
        },
    };

static const char* const
    s_classic_control_classic_control_to_model_boundary_workflow_evidence_assets[] = {
        "control_identification_result_object_package",
        "rsrc/hala-control/assets/classic_control_teaching_case_package.json",
    };

static const char* const
    s_classic_control_classic_control_to_identification_prep_workflow_evidence_assets[] = {
        "control_identification_result_object_package",
        "bench_regression_sample_package",
        "rsrc/hala-control/assets/classic_control_frequency_research_case_package.json",
    };

static const char* const
    s_classic_control_classic_control_to_tuning_config_workflow_evidence_assets[] = {
        "tuning_closed_loop_cache_package",
        "control_identification_result_object_package/stability_margin_archive",
    };

static const char* const
    s_classic_control_classic_control_to_matlab_reference_evidence_assets[] = {
        "rsrc/hala-control/assets/classic_control_foundation_freeze.json",
        "rsrc/hala-control/assets/classic_control_teaching_template.json",
    };

static const char* const
    s_classic_control_classic_control_to_unified_runtime_evidence_assets[] = {
        "document_02/unified_runtime_and_error_model/classic_control_error_model",
        "document_02/unified_runtime_and_error_model/classic_control_diagnostic_labels",
        "rsrc/hala-control/assets/classic_control_diagnostic_contract.json",
    };

static const char* const
    s_classic_control_classic_control_to_unified_allocator_evidence_assets[] = {
        "document_02/unified_memory_allocator_and_object_pool/classic_control_object_cache_reuse",
    };

static const char* const
    s_classic_control_classic_control_to_shared_containers_evidence_assets[] = {
        "document_02/array_tensor_and_sparse_container/classic_control_frequency_grid_and_state_matrix_transport",
    };

static const char* const
    s_classic_control_classic_control_to_numeric_core_evidence_assets[] = {
        "document_02/numeric_and_special_function_core/classic_control_frequency_margin_numeric_kernels",
        "rsrc/hala-control/assets/classic_control_performance_profile.json",
    };

static const char* const
    s_classic_control_classic_control_to_whole_machine_entry_evidence_assets[] = {
        "rsrc/hala-control/workspace-entry/classic_control_workspace_entry.json",
        "rsrc/hala-control/assets/classic_control_diagnostic_contract.json",
    };

static const s_classic_control_relationship_contract_def_t
    s_classic_control_relationship_contracts[] = {
        {
            "classic_control_to_model_boundary_workflow",
            "control_object_model_boundary_confirm",
            "workflow_service",
            "Modeling and boundary confirmation must emit the frozen control object, frequency response record, stability margin archive, and explanation report together.",
            s_classic_control_classic_control_to_model_boundary_workflow_evidence_assets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_classic_control_to_model_boundary_workflow_evidence_assets),
        },
        {
            "classic_control_to_identification_prep_workflow",
            "object_loading_identification_data_prepare",
            "workflow_service",
            "Identification preparation consumes the frozen control object and frequency assets and must keep them package-stable for regression and teaching reuse.",
            s_classic_control_classic_control_to_identification_prep_workflow_evidence_assets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_classic_control_to_identification_prep_workflow_evidence_assets),
        },
        {
            "classic_control_to_tuning_config_workflow",
            "controller_selection_tuning_config",
            "workflow_service",
            "Controller selection and tuning configuration must reuse frozen objects and margin records rather than private parameter staging.",
            s_classic_control_classic_control_to_tuning_config_workflow_evidence_assets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_classic_control_to_tuning_config_workflow_evidence_assets),
        },
        {
            "classic_control_to_matlab_reference",
            "MATLAB Control System Toolbox",
            "workflow_reference",
            "MATLAB remains a workflow and migration reference only; public object packages, templates, and acceptance semantics stay hala-owned.",
            s_classic_control_classic_control_to_matlab_reference_evidence_assets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_classic_control_to_matlab_reference_evidence_assets),
        },
        {
            "classic_control_to_unified_runtime",
            "unified_runtime_and_error_model",
            "shared_foundation_dependency",
            "Classic control must reuse the unified runtime error model and diagnostic labels instead of introducing a private exception vocabulary.",
            s_classic_control_classic_control_to_unified_runtime_evidence_assets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_classic_control_to_unified_runtime_evidence_assets),
        },
        {
            "classic_control_to_unified_allocator",
            "unified_memory_allocator_and_object_pool",
            "shared_foundation_dependency",
            "Object and cache lifetime must flow through the shared allocator and object pool, not a classic-control-private cache model.",
            s_classic_control_classic_control_to_unified_allocator_evidence_assets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_classic_control_to_unified_allocator_evidence_assets),
        },
        {
            "classic_control_to_shared_containers",
            "array_tensor_and_sparse_container",
            "shared_foundation_dependency",
            "Frequency grids, transfer coefficients, and state matrices must travel through shared array and sparse-container contracts.",
            s_classic_control_classic_control_to_shared_containers_evidence_assets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_classic_control_to_shared_containers_evidence_assets),
        },
        {
            "classic_control_to_numeric_core",
            "numeric_and_special_function_core",
            "shared_foundation_dependency",
            "Bode sampling, margin extraction, and acceptance evaluation must remain aligned to the shared numeric core and special-function path.",
            s_classic_control_classic_control_to_numeric_core_evidence_assets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_classic_control_to_numeric_core_evidence_assets),
        },
        {
            "classic_control_to_whole_machine_entry",
            "whole_machine_shell_scheduler_project_space",
            "whole_machine_integration",
            "Frozen classic-control packages are only valid when they enter the unified desktop workspace, task scheduler, and project-space routes together.",
            s_classic_control_classic_control_to_whole_machine_entry_evidence_assets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_classic_control_to_whole_machine_entry_evidence_assets),
        },
    };

static const char* const s_classic_control_foundation_function_delivery_asset_paths[] = {
    "control_identification_result_object_package",
    "tuning_closed_loop_cache_package",
    "bench_regression_sample_package",
};

static const char* const s_classic_control_foundation_function_delivery_acceptance_gates[] = {
    "classic_control_functional_completeness_gate",
    "classic_control_package_path_gate",
};

static const char* const s_classic_control_foundation_performance_delivery_asset_paths[] = {
    "rsrc/hala-control/assets/classic_control_performance_profile.json",
};

static const char* const s_classic_control_foundation_performance_delivery_acceptance_gates[] = {
    "classic_control_performance_ceiling_gate",
};

static const char* const s_classic_control_foundation_diagnostic_delivery_asset_paths[] = {
    "rsrc/hala-control/assets/classic_control_diagnostic_contract.json",
    "rsrc/hala-control/assets/classic_control_default_acceptance.json",
};

static const char* const s_classic_control_foundation_diagnostic_delivery_acceptance_gates[] = {
    "classic_control_functional_completeness_gate",
    "classic_control_package_path_gate",
    "classic_control_numeric_stability_gate",
    "classic_control_performance_ceiling_gate",
};

static const char* const s_classic_control_foundation_documentation_delivery_asset_paths[] = {
    "rsrc/hala-control/assets/classic_control_foundation_freeze.json",
};

static const char* const s_classic_control_foundation_template_delivery_asset_paths[] = {
    "rsrc/hala-control/assets/classic_control_teaching_template.json",
    "rsrc/hala-control/assets/classic_control_frequency_research_template.json",
};

static const char* const s_classic_control_foundation_template_delivery_acceptance_gates[] = {
    "classic_control_numeric_stability_gate",
};

static const char* const s_classic_control_foundation_public_samples_delivery_asset_paths[] = {
    "rsrc/hala-control/assets/classic_control_teaching_case_package.json",
    "rsrc/hala-control/assets/classic_control_frequency_research_case_package.json",
};

static const char* const
    s_classic_control_foundation_public_samples_delivery_acceptance_gates[] = {
        "classic_control_functional_completeness_gate",
        "classic_control_numeric_stability_gate",
        "classic_control_performance_ceiling_gate",
    };

static const char* const s_classic_control_foundation_integration_delivery_asset_paths[] = {
    "rsrc/hala-control/workspace-entry/classic_control_workspace_entry.json",
};

static const char* const s_classic_control_foundation_integration_delivery_acceptance_gates[] = {
    "classic_control_functional_completeness_gate",
};

static const s_classic_control_delivery_checklist_item_def_t
    s_classic_control_delivery_checklist_items[] = {
        {
            "foundation_function_delivery",
            "function",
            "public_freeze",
            s_classic_control_foundation_function_delivery_asset_paths,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_foundation_function_delivery_asset_paths),
            s_classic_control_foundation_function_delivery_acceptance_gates,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_foundation_function_delivery_acceptance_gates),
            1,
            "Formal objects and package routes are frozen for the three primary classic-control workflows.",
        },
        {
            "foundation_performance_delivery",
            "performance",
            "public_freeze",
            s_classic_control_foundation_performance_delivery_asset_paths,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_foundation_performance_delivery_asset_paths),
            s_classic_control_foundation_performance_delivery_acceptance_gates,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_foundation_performance_delivery_acceptance_gates),
            1,
            "CPU baseline performance is frozen and hardware promotion remains deferred to performance closure.",
        },
        {
            "foundation_diagnostic_delivery",
            "diagnostics",
            "public_freeze",
            s_classic_control_foundation_diagnostic_delivery_asset_paths,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_foundation_diagnostic_delivery_asset_paths),
            s_classic_control_foundation_diagnostic_delivery_acceptance_gates,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_foundation_diagnostic_delivery_acceptance_gates),
            1,
            "Shared diagnostic tags and acceptance-note semantics are frozen as the only valid formal judgment vocabulary.",
        },
        {
            "foundation_documentation_delivery",
            "documentation",
            "public_freeze",
            s_classic_control_foundation_documentation_delivery_asset_paths,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_foundation_documentation_delivery_asset_paths),
            NULL,
            0,
            1,
            "Foundation documentation freezes object semantics, bridge policy, role support, and promotion timing in a single packet.",
        },
        {
            "foundation_template_delivery",
            "templates",
            "public_freeze",
            s_classic_control_foundation_template_delivery_asset_paths,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_foundation_template_delivery_asset_paths),
            s_classic_control_foundation_template_delivery_acceptance_gates,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_foundation_template_delivery_acceptance_gates),
            1,
            "Teaching and research-reproduction templates are frozen as the official starting points for public scenarios.",
        },
        {
            "foundation_public_samples_delivery",
            "public_samples",
            "public_freeze",
            s_classic_control_foundation_public_samples_delivery_asset_paths,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_foundation_public_samples_delivery_asset_paths),
            s_classic_control_foundation_public_samples_delivery_acceptance_gates,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_foundation_public_samples_delivery_acceptance_gates),
            1,
            "Frozen public samples demonstrate the teaching and research workflows as long-term regression assets.",
        },
        {
            "foundation_integration_delivery",
            "integration",
            "public_freeze",
            s_classic_control_foundation_integration_delivery_asset_paths,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_foundation_integration_delivery_asset_paths),
            s_classic_control_foundation_integration_delivery_acceptance_gates,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_foundation_integration_delivery_acceptance_gates),
            1,
            "Whole-machine workspace, scheduler, and project-space routes are frozen for every public package.",
        },
    };

static const char* const
    s_classic_control_control_system_algorithm_engineer_required_capabilities[] = {
        "control_object",
        "stability_margin_archive",
        "frequency_response_record",
        "explanation_report",
        "classic_control_acceptance_evaluation",
        "classic_control_shared_foundation_reuse_points",
        "classic_control_foundation_backflow_targets",
    };

static const char* const
    s_classic_control_control_system_algorithm_engineer_evidence_assets[] = {
        "rsrc/hala-control/assets/classic_control_foundation_freeze.json",
        "rsrc/hala-control/assets/classic_control_diagnostic_contract.json",
        "rsrc/hala-control/assets/classic_control_performance_profile.json",
    };

static const char* const
    s_classic_control_control_system_application_researcher_required_capabilities[] = {
        "control_object",
        "frequency_response_record",
        "explanation_report",
        "classic_control_teaching_template",
        "classic_control_frequency_research_template",
        "classic_control_foundation_workspace_entry",
    };

static const char* const
    s_classic_control_control_system_application_researcher_evidence_assets[] = {
        "rsrc/hala-control/assets/classic_control_teaching_template.json",
        "rsrc/hala-control/assets/classic_control_frequency_research_template.json",
        "rsrc/hala-control/assets/classic_control_teaching_case_package.json",
        "rsrc/hala-control/workspace-entry/classic_control_workspace_entry.json",
    };

static const s_classic_control_user_role_profile_def_t
    s_classic_control_user_role_profiles[] = {
        {
            "control_system_algorithm_engineer",
            "Control System Algorithm Engineer",
            "full_stack_formal_workflow",
            s_classic_control_workflow_lanes,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_lanes),
            s_classic_control_control_system_algorithm_engineer_required_capabilities,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_control_system_algorithm_engineer_required_capabilities),
            s_classic_control_control_system_algorithm_engineer_evidence_assets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_control_system_algorithm_engineer_evidence_assets),
            "Supports full formal workflow authoring, acceptance review, and shared-foundation writeback without leaving the frozen object path.",
        },
        {
            "control_system_application_researcher",
            "Control System Application Researcher",
            "workflow_oriented_consumer",
            s_classic_control_workflow_lanes,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_lanes),
            s_classic_control_control_system_application_researcher_required_capabilities,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_control_system_application_researcher_required_capabilities),
            s_classic_control_control_system_application_researcher_evidence_assets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_control_system_application_researcher_evidence_assets),
            "Supports teaching and research reproduction tasks through frozen templates and workspace entry without requiring allocator, runtime, or numeric-core internals.",
        },
    };

static const s_classic_control_external_bridge_policy_def_t
    s_classic_control_external_bridge_policy = {
        "external libraries and legacy formats remain limited to workflow comparison, threshold calibration, and one-way historical baseline ingestion during foundation_freeze",
        "promote hala-owned result-object, tuning-cache, regression-sample, template, and workspace-entry assets before first_usable_capability; keep hardware acceleration lanes internal until performance_closure",
        "all public workflows, public samples, and whole-machine routes complete on hala-owned packages without MATLAB replay, legacy bridge scripts, or mandatory accelerated hardware",
    };

static const s_classic_control_external_bridge_def_t s_classic_control_external_bridges[] = {
    {
        "matlab_workflow_reference_bridge",
        "MATLAB Control System Toolbox",
        "workflow comparison, migration wording, and acceptance-sample alignment only",
        "internal_validation",
        "retain MATLAB as workflow and migration reference only while promoting hala-owned result-object, tuning-cache, and regression-sample packages before first_usable_capability",
        "all public workflows pass with hala-owned object packages, diagnostic tags, and scheduler entrypoints without MATLAB replay",
    },
    {
        "simulink_threshold_reference_bridge",
        "Simulink Control Design",
        "capability thresholds, template wording, and result-interpretation calibration only",
        "internal_validation",
        "freeze threshold wording inside hala control templates and reports during cross_module_coordination so interpretation no longer depends on external project replay",
        "frequency records, margin archives, and explanation reports express thresholds entirely through hala-owned assets",
    },
    {
        "legacy_mat_csv_format_bridge",
        "legacy_mat_csv_control_exports",
        "one-way ingestion of historical teaching and regression baselines during foundation_freeze",
        "internal_validation",
        "promote imported baselines into control_identification_result_object_package and bench_regression_sample_package before first_usable_capability",
        "formal object packs load all required teaching and research assets without ad-hoc bridge scripts",
    },
};

static const s_classic_control_promotion_rule_def_t s_classic_control_promotion_rules[] = {
    {
        "control_identification_result_object_package",
        "public_freeze",
        "mainline_ready",
        "first_usable_capability",
        "the four frozen objects remain schema-stable and pass all acceptance gates inside desktop workspace, task scheduler, and project space",
    },
    {
        "tuning_closed_loop_cache_package",
        "public_freeze",
        "mainline_ready",
        "first_usable_capability",
        "closed-loop cache paths reuse frozen control objects and no longer rely on private parameter staging or temporary bridge metadata",
    },
    {
        "avx2_frequency_discrete_batch_lane",
        "internal_validation",
        "mainline_ready",
        "performance_closure",
        "batched frequency and discrete-control paths demonstrate user-visible latency reduction without changing frozen object semantics",
    },
    {
        "avx512_state_update_mpc_batch_lane",
        "internal_validation",
        "mainline_ready",
        "performance_closure",
        "state-update and mpc batches prove sustained throughput improvement on supported hardware while preserving acceptance stability",
    },
    {
        "cuda_identification_scan_lane",
        "internal_validation",
        "mainline_ready",
        "performance_closure",
        "gpu identification and parameter scans reduce user wait time and keep hala-owned package roundtrips as the primary workflow",
    },
};

static const char* const s_classic_control_workflow_outputs_result_only[] = {
    "control_identification_result_object_package",
};

static const char* const s_classic_control_workflow_outputs_result_and_regression[] = {
    "control_identification_result_object_package",
    "bench_regression_sample_package",
};

static const char* const s_classic_control_workflow_outputs_tuning_only[] = {
    "tuning_closed_loop_cache_package",
};

static const char* const s_classic_control_workflow_required_identification_prep[] = {
    "control_object",
    "frequency_response_record",
    "explanation_report",
};

static const char* const s_classic_control_diagnostic_shared_tags[] = {
    "runtime_error_model_aligned",
    "diagnostic_labels_aligned",
    "allocator_object_pool_aligned",
    "array_container_reuse_target",
    "numeric_core_reuse_target",
};

static const char* const s_classic_control_control_object_tags[] = {
    "continuous_model",
    "discrete_model",
    "open_loop_stable",
    "open_loop_unstable",
};

static const char* const s_classic_control_frequency_record_tags[] = {
    "finite_frequency_grid",
    "non_finite_frequency_grid",
    "strictly_increasing_frequency_grid",
    "non_monotonic_frequency_grid",
    "finite_frequency_response",
    "non_finite_frequency_response",
};

static const char* const s_classic_control_margin_archive_tags[] = {
    "phase_crossing_detected",
    "gain_crossing_detected",
    "robust_margin_available",
    "phase_crossing_missing",
    "gain_crossing_missing",
    "robust_margin_missing",
};

static const char* const s_classic_control_report_tags[] = {
    "dual_role_ready",
    "workflow_linked",
    HALA_CONTROL_CLASSIC_TAG_ACCEPTANCE_PENDING,
    HALA_CONTROL_CLASSIC_TAG_ACCEPTANCE_SUMMARIZED,
};

static const s_classic_control_formal_tag_set_t s_classic_control_formal_tag_sets[] = {
    {
        "control_object",
        s_classic_control_control_object_tags,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_control_object_tags),
    },
    {
        "frequency_response_record",
        s_classic_control_frequency_record_tags,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_frequency_record_tags),
    },
    {
        "stability_margin_archive",
        s_classic_control_margin_archive_tags,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_margin_archive_tags),
    },
    {
        "explanation_report",
        s_classic_control_report_tags,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_report_tags),
    },
};

static const char* const s_classic_control_diagnostic_acceptance_notes[] = {
    HALA_CONTROL_CLASSIC_NOTE_FREQUENCY_GRID_BELOW_MINIMUM_POINTS,
    HALA_CONTROL_CLASSIC_NOTE_FORMAL_OBJECT_LINKAGE_INCOMPLETE,
    HALA_CONTROL_CLASSIC_NOTE_NUMERIC_STABILITY_GATE_FAILED,
    HALA_CONTROL_CLASSIC_NOTE_BUILD_TIME_EXCEEDS_BUDGET,
    HALA_CONTROL_CLASSIC_NOTE_PHASE_MARGIN_BELOW_TARGET,
    HALA_CONTROL_CLASSIC_NOTE_GAIN_MARGIN_BELOW_TARGET,
};

static const char* const s_classic_control_workspace_entry_tags[] = {
    "workspace_entry_ready",
    "scheduler_entry_ready",
    "project_entry_ready",
};

static const char* const s_classic_control_workspace_route_tags[] = {
    "desktop_workspace_route_ready",
    "task_scheduler_route_ready",
    "project_space_route_ready",
    "frozen_package_route_bound",
};

static const char* const s_classic_control_whole_machine_entry_targets[] = {
    "desktop_workspace",
    "task_scheduler",
    "project_space",
};

static const char* const s_classic_control_formal_object_workflows_margin_archive[] = {
    "control_object_model_boundary_confirm",
    "controller_selection_tuning_config",
};

static const char* const s_classic_control_formal_asset_pack_workflows_result[] = {
    "control_object_model_boundary_confirm",
    "object_loading_identification_data_prepare",
};

static const char* const s_classic_control_formal_asset_pack_workflows_tuning[] = {
    "controller_selection_tuning_config",
};

static const s_classic_control_formal_object_def_t s_classic_control_formal_objects[] = {
    {
        "control_object",
        "Control Object",
        "control_identification_result_object_package/control_object",
        "public_freeze",
        s_classic_control_workflow_lanes,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_lanes),
        s_classic_control_whole_machine_entry_targets,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_whole_machine_entry_targets),
    },
    {
        "stability_margin_archive",
        "Stability Margin Archive",
        "control_identification_result_object_package/stability_margin_archive",
        "public_freeze",
        s_classic_control_formal_object_workflows_margin_archive,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(
            s_classic_control_formal_object_workflows_margin_archive),
        s_classic_control_whole_machine_entry_targets,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_whole_machine_entry_targets),
    },
    {
        "frequency_response_record",
        "Frequency Response Record",
        "control_identification_result_object_package/frequency_response_record",
        "public_freeze",
        s_classic_control_workflow_lanes,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_lanes),
        s_classic_control_whole_machine_entry_targets,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_whole_machine_entry_targets),
    },
    {
        "explanation_report",
        "Explanation Report",
        "control_identification_result_object_package/explanation_report",
        "public_freeze",
        s_classic_control_workflow_lanes,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_lanes),
        s_classic_control_whole_machine_entry_targets,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_whole_machine_entry_targets),
    },
};

static const s_classic_control_formal_asset_pack_def_t
    s_classic_control_formal_asset_packs[] = {
        {
            "control_identification_result_object_package",
            "Control and Identification Result Object Package",
            "control_identification_result_object_package",
            "public_freeze",
            s_classic_control_formal_asset_pack_workflows_result,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_formal_asset_pack_workflows_result),
            s_classic_control_whole_machine_entry_targets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_whole_machine_entry_targets),
        },
        {
            "tuning_closed_loop_cache_package",
            "Tuning and Closed Loop Cache Package",
            "tuning_closed_loop_cache_package",
            "public_freeze",
            s_classic_control_formal_asset_pack_workflows_tuning,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_formal_asset_pack_workflows_tuning),
            s_classic_control_whole_machine_entry_targets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_whole_machine_entry_targets),
        },
        {
            "bench_regression_sample_package",
            "Bench and Regression Sample Package",
            "bench_regression_sample_package",
            "public_freeze",
            s_classic_control_workflow_lanes,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_lanes),
            s_classic_control_whole_machine_entry_targets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_whole_machine_entry_targets),
        },
    };

static const s_classic_control_diagnostic_route_def_t s_classic_control_diagnostic_routes[] = {
    { "control.classic.desktop_workspace_entry", "desktop_workspace" },
    { "control.classic.task_scheduler_entry", "task_scheduler" },
    { "control.classic.project_space_entry", "project_space" },
};

static const s_classic_control_workspace_route_contract_def_t
    s_classic_control_workspace_route_contracts[] = {
        {
            "control.classic.desktop_workspace_entry",
            "Desktop Workspace Entry",
            "desktop_workspace",
            s_classic_control_package_kinds,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_package_kinds),
            s_classic_control_frozen_objects,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_frozen_objects),
            "public_freeze",
            "hala_control",
            "hala.control.classic.foundation",
            1,
        },
        {
            "control.classic.task_scheduler_entry",
            "Task Scheduler Entry",
            "task_scheduler",
            s_classic_control_package_kinds,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_package_kinds),
            s_classic_control_frozen_objects,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_frozen_objects),
            "public_freeze",
            "hala_control",
            "hala.control.classic.foundation",
            1,
        },
        {
            "control.classic.project_space_entry",
            "Project Space Entry",
            "project_space",
            s_classic_control_package_kinds,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_package_kinds),
            s_classic_control_frozen_objects,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_frozen_objects),
            "public_freeze",
            "hala_control",
            "hala.control.classic.foundation",
            1,
        },
    };

static const char* const s_classic_control_reference_profiles[] = {
    "matlab_control_system_toolbox_workflow_reference",
    "simulink_control_design_threshold_reference",
    "scilab_xcos_result_interpretation_reference",
};

static const char* const s_classic_control_foundation_backflow_targets[] = {
    "document_02/unified_runtime_and_error_model/classic_control_error_model",
    "document_02/unified_runtime_and_error_model/classic_control_diagnostic_labels",
    "document_02/unified_memory_allocator_and_object_pool/classic_control_object_cache_reuse",
    "document_02/array_tensor_and_sparse_container/classic_control_frequency_grid_and_state_matrix_transport",
    "document_02/numeric_and_special_function_core/classic_control_frequency_margin_numeric_kernels",
};

static const s_classic_control_workflow_contract_def_t
    s_classic_control_workflow_contracts[] = {
        {
            "control_object_model_boundary_confirm",
            "Control Object Modeling and Boundary Confirmation",
            s_classic_control_frozen_objects,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_frozen_objects),
            s_classic_control_workflow_outputs_result_only,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_outputs_result_only),
            "public_freeze",
        },
        {
            "object_loading_identification_data_prepare",
            "Object Loading and Identification Data Preparation",
            s_classic_control_workflow_required_identification_prep,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_workflow_required_identification_prep),
            s_classic_control_workflow_outputs_result_and_regression,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_workflow_outputs_result_and_regression),
            "public_freeze",
        },
        {
            "controller_selection_tuning_config",
            "Controller Selection and Tuning Configuration",
            s_classic_control_frozen_objects,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_frozen_objects),
            s_classic_control_workflow_outputs_tuning_only,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_outputs_tuning_only),
            "public_freeze",
        },
    };

static const char* const s_classic_control_gate_evidence_functional[] = {
    "control_identification_result_object_package/control_object",
    "control_identification_result_object_package/explanation_report",
    "tuning_closed_loop_cache_package",
};

static const char* const s_classic_control_gate_evidence_package_path[] = {
    "control_identification_result_object_package",
    "tuning_closed_loop_cache_package",
    "bench_regression_sample_package",
};

static const char* const s_classic_control_gate_evidence_numeric[] = {
    "control_identification_result_object_package/frequency_response_record",
    "control_identification_result_object_package/stability_margin_archive",
};

static const char* const s_classic_control_gate_evidence_performance[] = {
    "control_identification_result_object_package",
    "bench_regression_sample_package",
};

static const s_classic_control_acceptance_gate_spec_def_t
    s_classic_control_acceptance_gate_specs[] = {
        {
            "classic_control_functional_completeness_gate",
            "functional_completeness",
            "formal_object_linkage_ratio",
            ">=",
            1.0,
            "ratio",
            s_classic_control_gate_evidence_functional,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_gate_evidence_functional),
            1,
        },
        {
            "classic_control_package_path_gate",
            "functional_completeness",
            "package_kind_coverage_ratio",
            ">=",
            1.0,
            "ratio",
            s_classic_control_gate_evidence_package_path,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_gate_evidence_package_path),
            0,
        },
        {
            "classic_control_numeric_stability_gate",
            "numeric_stability",
            "finite_frequency_response_ratio",
            ">=",
            0.99,
            "ratio",
            s_classic_control_gate_evidence_numeric,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_gate_evidence_numeric),
            1,
        },
        {
            "classic_control_performance_ceiling_gate",
            "performance_ceiling",
            "package_build_time_ms",
            "<=",
            250.0,
            "ms",
            s_classic_control_gate_evidence_performance,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_gate_evidence_performance),
            1,
        },
    };

static const char* const s_classic_control_acceptance_gate_ids_all[] = {
    "classic_control_functional_completeness_gate",
    "classic_control_package_path_gate",
    "classic_control_numeric_stability_gate",
    "classic_control_performance_ceiling_gate",
};

static const s_classic_control_template_asset_def_t s_classic_control_template_assets[] = {
    {
        "classic_control_teaching_template",
        "classic_control_teaching_example",
        "control_object_model_boundary_confirm",
        "rsrc/hala-control/assets/classic_control_teaching_template.json",
        "public_freeze",
        "matlab_control_system_toolbox_workflow_reference",
        "make_teaching_example_package",
    },
    {
        "classic_control_frequency_research_template",
        "frequency_toolchain_research_reproduction",
        "object_loading_identification_data_prepare",
        "rsrc/hala-control/assets/classic_control_frequency_research_template.json",
        "public_freeze",
        "simulink_control_design_threshold_reference",
        "make_frequency_research_package",
    },
};

static const s_classic_control_public_sample_package_def_t
    s_classic_control_public_sample_packages[] = {
        {
            "classic_control_teaching_case_v1",
            "Classroom Servo Teaching Example",
            "Second-order servo teaching sample covering boundary confirmation, "
            "frequency-response interpretation, and stability-margin readout.",
            "teaching",
            "bench_regression_sample_package",
            "rsrc/hala-control/assets/classic_control_teaching_case_package.json",
            "classic_control_teaching_template",
            "classic_control_teaching_example",
            s_classic_control_frozen_objects,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_frozen_objects),
            s_classic_control_whole_machine_entry_targets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_whole_machine_entry_targets),
        },
        {
            "classic_control_frequency_research_case_v1",
            "Frequency Toolchain Research Reproduction",
            "Nonminimum-phase research reproduction sample used to validate "
            "frequency-span selection, margin interpretation, and report reproducibility.",
            "research_reproduction",
            "bench_regression_sample_package",
            "rsrc/hala-control/assets/classic_control_frequency_research_case_package.json",
            "classic_control_frequency_research_template",
            "frequency_toolchain_research_reproduction",
            s_classic_control_frozen_objects,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_frozen_objects),
            s_classic_control_whole_machine_entry_targets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_whole_machine_entry_targets),
        },
        {
            "classic_control_result_object_case_v1",
            "Formal Result Object Package Freeze Case",
            "Foundation-freeze result-object package used to lock modeling and "
            "identification handoff semantics on the formal package path.",
            "model_boundary_freeze",
            "control_identification_result_object_package",
            "rsrc/hala-control/assets/classic_control_result_object_case_package.json",
            "classic_control_teaching_template",
            "formal_result_object_path_freeze",
            s_classic_control_frozen_objects,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_frozen_objects),
            s_classic_control_whole_machine_entry_targets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_whole_machine_entry_targets),
        },
        {
            "classic_control_tuning_cache_case_v1",
            "Controller Tuning Cache Example",
            "Closed-loop tuning cache sample covering controller selection, "
            "parameter freeze, and closed-loop snapshot reuse on the formal package path.",
            "tuning_configuration",
            "tuning_closed_loop_cache_package",
            "rsrc/hala-control/assets/classic_control_tuning_cache_case_package.json",
            "classic_control_teaching_template",
            "controller_selection_tuning_configuration",
            s_classic_control_frozen_objects,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_frozen_objects),
            s_classic_control_whole_machine_entry_targets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_whole_machine_entry_targets),
        },
    };

static const s_classic_control_performance_baseline_case_def_t
    s_classic_control_performance_baseline_cases[] = {
        {
            "classic_control_teaching_case_v1",
            "55b3731abcef3c3a",
            7.21489999887126,
            1.0,
            1.0,
            2000,
        },
        {
            "classic_control_frequency_research_case_v1",
            "d724d71f0f4d5686",
            2.091999998810934,
            1.0,
            1.0,
            2000,
        },
        {
            "classic_control_result_object_case_v1",
            "e5da5ac95ab95965",
            1.6952999999375606,
            1.0,
            1.0,
            512,
        },
        {
            "classic_control_tuning_cache_case_v1",
            "8de75556231782c7",
            1.6827999997985899,
            1.0,
            1.0,
            512,
        },
    };

static const char* const s_classic_control_case_workflow_lanes_teaching[] = {
    "control_object_model_boundary_confirm",
    "object_loading_identification_data_prepare",
};

static const char* const s_classic_control_case_workflow_lanes_frequency[] = {
    "object_loading_identification_data_prepare",
    "controller_selection_tuning_config",
};

static const char* const s_classic_control_case_workflow_lanes_tuning_only[] = {
    "controller_selection_tuning_config",
};

static const s_classic_control_acceptance_case_def_t
    s_classic_control_acceptance_cases[] = {
        {
            "classic_control_teaching_case_v1",
            "foundation_freeze",
            "bench_regression_sample_package",
            "classic_control_teaching_example",
            "Classroom Servo Teaching Example",
            "Second-order servo teaching sample covering boundary confirmation, "
            "frequency-response interpretation, and stability-margin readout.",
            "teaching",
            "classic_control_teaching_template",
            "make_teaching_example_package",
            "rsrc/hala-control/assets/classic_control_teaching_case_package.json",
            s_classic_control_case_workflow_lanes_teaching,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_case_workflow_lanes_teaching),
            s_classic_control_acceptance_gate_ids_all,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_acceptance_gate_ids_all),
            1,
        },
        {
            "classic_control_frequency_research_case_v1",
            "foundation_freeze",
            "bench_regression_sample_package",
            "frequency_toolchain_research_reproduction",
            "Frequency Toolchain Research Reproduction",
            "Nonminimum-phase research reproduction sample used to validate "
            "frequency-span selection, margin interpretation, and report reproducibility.",
            "research_reproduction",
            "classic_control_frequency_research_template",
            "make_frequency_research_package",
            "rsrc/hala-control/assets/classic_control_frequency_research_case_package.json",
            s_classic_control_case_workflow_lanes_frequency,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_case_workflow_lanes_frequency),
            s_classic_control_acceptance_gate_ids_all,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_acceptance_gate_ids_all),
            1,
        },
        {
            "classic_control_result_object_case_v1",
            "foundation_freeze",
            "control_identification_result_object_package",
            "formal_result_object_path_freeze",
            "Formal Result Object Package Freeze Case",
            "Foundation-freeze result-object package used to lock modeling and "
            "identification handoff semantics on the formal package path.",
            "model_boundary_freeze",
            "classic_control_teaching_template",
            "make_result_object_foundation_package",
            "rsrc/hala-control/assets/classic_control_result_object_case_package.json",
            s_classic_control_case_workflow_lanes_teaching,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_case_workflow_lanes_teaching),
            s_classic_control_acceptance_gate_ids_all,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_acceptance_gate_ids_all),
            1,
        },
        {
            "classic_control_tuning_cache_case_v1",
            "foundation_freeze",
            "tuning_closed_loop_cache_package",
            "formal_tuning_cache_path_freeze",
            "Formal Tuning Cache Package Freeze Case",
            "Foundation-freeze tuning-cache package used to lock controller "
            "configuration and closed-loop snapshot semantics on the formal package path.",
            "tuning_freeze",
            "classic_control_teaching_template",
            "make_tuning_cache_foundation_package",
            "rsrc/hala-control/assets/classic_control_tuning_cache_case_package.json",
            s_classic_control_case_workflow_lanes_tuning_only,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_case_workflow_lanes_tuning_only),
            s_classic_control_acceptance_gate_ids_all,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_acceptance_gate_ids_all),
            1,
        },
    };

static const char* const s_classic_control_stage_audience_algorithm_only[] = {
    "control_system_algorithm_engineer",
};

static const s_classic_control_stage_deliverable_def_t
    s_classic_control_stage_deliverables[] = {
        {
            "foundation_formal_objects",
            "function",
            "control_identification_result_object_package",
            "foundation_freeze",
            "public_freeze",
            s_classic_control_audience_all_roles,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_audience_all_roles),
        },
        {
            "foundation_performance_profile",
            "performance",
            "rsrc/hala-control/assets/classic_control_performance_profile.json",
            "foundation_freeze",
            "public_freeze",
            s_classic_control_stage_audience_algorithm_only,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_stage_audience_algorithm_only),
        },
        {
            "foundation_diagnostic_contract",
            "diagnostics",
            "rsrc/hala-control/assets/classic_control_diagnostic_contract.json",
            "foundation_freeze",
            "public_freeze",
            s_classic_control_audience_all_roles,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_audience_all_roles),
        },
        {
            "foundation_reference_documentation",
            "documentation",
            "rsrc/hala-control/assets/classic_control_foundation_freeze.json",
            "foundation_freeze",
            "public_freeze",
            s_classic_control_audience_all_roles,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_audience_all_roles),
        },
        {
            "foundation_template_assets",
            "templates",
            "rsrc/hala-control/assets/classic_control_teaching_template.json",
            "foundation_freeze",
            "public_freeze",
            s_classic_control_audience_all_roles,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_audience_all_roles),
        },
        {
            "foundation_public_samples",
            "public_samples",
            "rsrc/hala-control/assets/classic_control_teaching_case_package.json",
            "foundation_freeze",
            "public_freeze",
            s_classic_control_audience_all_roles,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_audience_all_roles),
        },
        {
            "foundation_workspace_entry",
            "integration",
            "rsrc/hala-control/workspace-entry/classic_control_workspace_entry.json",
            "foundation_freeze",
            "public_freeze",
            s_classic_control_audience_all_roles,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_audience_all_roles),
        },
    };

static const char* const s_classic_control_reuse_required_all_objects[] = {
    "control_object",
    "stability_margin_archive",
    "frequency_response_record",
    "explanation_report",
};

static const char* const s_classic_control_reuse_required_object_triplet[] = {
    "control_object",
    "stability_margin_archive",
    "frequency_response_record",
};

static const char* const s_classic_control_reuse_required_numeric_triplet[] = {
    "stability_margin_archive",
    "frequency_response_record",
    "explanation_report",
};

static const char* const s_classic_control_reuse_runtime_error_tags[] = {
    "runtime_error_model_aligned",
};

static const char* const s_classic_control_reuse_runtime_diagnostic_tags[] = {
    "diagnostic_labels_aligned",
};

static const char* const s_classic_control_reuse_allocator_tags[] = {
    "allocator_object_pool_aligned",
};

static const char* const s_classic_control_reuse_container_tags[] = {
    "array_container_reuse_target",
};

static const char* const s_classic_control_reuse_numeric_tags[] = {
    "numeric_core_reuse_target",
};

static const s_classic_control_reuse_point_def_t s_classic_control_reuse_points[] = {
    {
        "shared_runtime_error_model",
        "unified_runtime_and_error_model",
        "runtime.error_model",
        "error_model",
        "reuse the unified error model for control-object freezing, package validation, and "
        "workspace-entry publication instead of a private exception vocabulary",
        s_classic_control_reuse_required_all_objects,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_reuse_required_all_objects),
        s_classic_control_workflow_lanes,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_lanes),
        s_classic_control_reuse_runtime_error_tags,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_reuse_runtime_error_tags),
        "document_02/unified_runtime_and_error_model/classic_control_error_model",
        "public_freeze",
    },
    {
        "shared_runtime_diagnostic_labels",
        "unified_runtime_and_error_model",
        "runtime.diagnostic_labels",
        "diagnostic_labels",
        "reuse the unified diagnostic taxonomy for frozen objects, acceptance gates, and "
        "explanation wording instead of a private label namespace",
        s_classic_control_reuse_required_all_objects,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_reuse_required_all_objects),
        s_classic_control_workflow_lanes,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_lanes),
        s_classic_control_reuse_runtime_diagnostic_tags,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_reuse_runtime_diagnostic_tags),
        "document_02/unified_runtime_and_error_model/classic_control_diagnostic_labels",
        "public_freeze",
    },
    {
        "shared_memory_object_pool",
        "unified_memory_allocator_and_object_pool",
        "memory.object_pool",
        "allocation",
        "reuse the shared allocator and object-pool policy for frozen objects, frequency caches, "
        "and tuning package assembly instead of a private control cache model",
        s_classic_control_reuse_required_object_triplet,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_reuse_required_object_triplet),
        s_classic_control_workflow_lanes,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_lanes),
        s_classic_control_reuse_allocator_tags,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_reuse_allocator_tags),
        "document_02/unified_memory_allocator_and_object_pool/classic_control_object_cache_reuse",
        "public_freeze",
    },
    {
        "shared_array_tensor_sparse_container",
        "array_tensor_and_sparse_container",
        "array.tensor_sparse_container",
        "container_transport",
        "reuse the shared array, tensor, and sparse-container contract for frequency grids, "
        "transfer-function coefficients, and state matrices transported through frozen packages",
        s_classic_control_reuse_required_object_triplet,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_reuse_required_object_triplet),
        s_classic_control_workflow_lanes,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_lanes),
        s_classic_control_reuse_container_tags,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_reuse_container_tags),
        "document_02/array_tensor_and_sparse_container/classic_control_frequency_grid_and_state_matrix_transport",
        "public_freeze",
    },
    {
        "shared_numeric_special_core",
        "numeric_and_special_function_core",
        "numeric.special_function_core",
        "numeric_kernel",
        "reuse the shared numeric core for bode sampling, stability-margin extraction, and "
        "acceptance-threshold evaluation instead of a second control-specific numeric kernel",
        s_classic_control_reuse_required_numeric_triplet,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_reuse_required_numeric_triplet),
        s_classic_control_workflow_lanes,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_lanes),
        s_classic_control_reuse_numeric_tags,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_reuse_numeric_tags),
        "document_02/numeric_and_special_function_core/classic_control_frequency_margin_numeric_kernels",
        "public_freeze",
    },
};

static int32_t s_route_has_required_object(
    const hala_control_classic_entry_route_t* route,
    const char* object_name);

static void s_copy_text(char* dst, size_t cap, const char* src)
{
    if (!dst || cap == 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    snprintf(dst, cap, "%s", src);
}

static uint64_t s_fnv1a_append(uint64_t hash, const char* text)
{
    const unsigned char* ptr = (const unsigned char*)text;
    if (!ptr) return hash;
    while (*ptr) {
        hash ^= (uint64_t)(*ptr++);
        hash *= 1099511628211ull;
    }
    return hash;
}

static uint64_t s_fnv1a_append_i32(uint64_t hash, int32_t value)
{
    char text[32];
    snprintf(text, sizeof(text), "%d", value);
    return s_fnv1a_append(hash, text);
}

static uint64_t s_fnv1a_append_i64(uint64_t hash, int64_t value)
{
    char text[32];
    snprintf(text, sizeof(text), "%lld", (long long)value);
    return s_fnv1a_append(hash, text);
}

static uint64_t s_fnv1a_append_u16(uint64_t hash, uint16_t value)
{
    char text[16];
    snprintf(text, sizeof(text), "%u", (unsigned)value);
    return s_fnv1a_append(hash, text);
}

static uint64_t s_fnv1a_append_f64(uint64_t hash, double value)
{
    char text[64];
    snprintf(text, sizeof(text), "%.17g", value);
    return s_fnv1a_append(hash, text);
}

static uint64_t s_hash_array(uint64_t hash, const hala_array_t* arr)
{
    int64_t index;
    if (!arr) return s_fnv1a_append(hash, "null");
    hash = s_fnv1a_append_i32(hash, (int32_t)arr->ndim);
    hash = s_fnv1a_append_i64(hash, arr->size);
    for (index = 0; index < arr->ndim; ++index) {
        hash = s_fnv1a_append_i64(hash, arr->shape[index]);
    }
    for (index = 0; index < arr->size; ++index) {
        hash = s_fnv1a_append_f64(hash, hala_array_get_f64(arr, index));
    }
    return hash;
}

static uint64_t s_identity_hash_base(const hala_control_classic_identity_t* identity)
{
    uint64_t hash = 1469598103934665603ull;
    hash = s_fnv1a_append(hash, identity->schema);
    hash = s_fnv1a_append(hash, identity->kind);
    hash = s_fnv1a_append(hash, identity->object_name);
    hash = s_fnv1a_append(hash, identity->producer);
    hash = s_fnv1a_append_i32(hash, (int32_t)identity->workflow);
    hash = s_fnv1a_append_u16(hash, identity->version.major);
    hash = s_fnv1a_append_u16(hash, identity->version.minor);
    hash = s_fnv1a_append_u16(hash, identity->version.patch);
    return hash;
}

static void s_identity_set_hash(hala_control_classic_identity_t* out, uint64_t hash)
{
    snprintf(out->object_id, sizeof(out->object_id), "%016llx",
             (unsigned long long)hash);
}

static void s_identity_id(hala_control_classic_identity_t* out)
{
    s_identity_set_hash(out, s_identity_hash_base(out));
}

static void s_control_object_identity_id(hala_control_classic_object_t* out)
{
    uint64_t hash = s_identity_hash_base(&out->identity);
    hash = s_fnv1a_append_i32(hash, (int32_t)out->representation);
    hash = s_fnv1a_append_i32(hash, out->state_count);
    hash = s_fnv1a_append_i32(hash, out->input_count);
    hash = s_fnv1a_append_i32(hash, out->output_count);
    hash = s_fnv1a_append_i32(hash, out->sample_time_known);
    hash = s_fnv1a_append_f64(hash, out->sample_time_s);
    hash = s_fnv1a_append_f64(hash, out->dc_gain);
    hash = s_fnv1a_append_i32(hash, out->open_loop_stable);
    hash = s_fnv1a_append(hash, out->boundary_note);
    hash = s_hash_array(hash, out->numerator);
    hash = s_hash_array(hash, out->denominator);
    hash = s_hash_array(hash, out->a);
    hash = s_hash_array(hash, out->b);
    hash = s_hash_array(hash, out->c);
    hash = s_hash_array(hash, out->d);
    s_identity_set_hash(&out->identity, hash);
}

static void s_frequency_record_identity_id(hala_control_classic_frequency_record_t* out)
{
    uint64_t hash = s_identity_hash_base(&out->identity);
    hash = s_fnv1a_append(hash, out->control_object_id);
    hash = s_fnv1a_append_i32(hash, out->point_count);
    hash = s_fnv1a_append_f64(hash, out->peak_gain_db);
    hash = s_fnv1a_append_f64(hash, out->peak_gain_rad_s);
    hash = s_hash_array(hash, out->omega_rad_s);
    hash = s_hash_array(hash, out->magnitude_db);
    hash = s_hash_array(hash, out->phase_deg);
    hash = s_hash_array(hash, out->magnitude_abs);
    s_identity_set_hash(&out->identity, hash);
}

static void s_margin_archive_identity_id(hala_control_classic_margin_archive_t* out)
{
    uint64_t hash = s_identity_hash_base(&out->identity);
    hash = s_fnv1a_append(hash, out->control_object_id);
    hash = s_fnv1a_append_f64(hash, out->gain_margin_linear);
    hash = s_fnv1a_append_f64(hash, out->gain_margin_db);
    hash = s_fnv1a_append_f64(hash, out->phase_margin_deg);
    hash = s_fnv1a_append_f64(hash, out->gain_crossover_rad_s);
    hash = s_fnv1a_append_f64(hash, out->phase_crossover_rad_s);
    hash = s_fnv1a_append_i32(hash, out->gain_crossings);
    hash = s_fnv1a_append_i32(hash, out->phase_crossings);
    s_identity_set_hash(&out->identity, hash);
}

static void s_report_identity_id(hala_control_classic_report_t* out)
{
    int32_t index;
    uint64_t hash = s_identity_hash_base(&out->identity);
    hash = s_fnv1a_append(hash, out->control_object_id);
    hash = s_fnv1a_append(hash, out->technical_summary);
    hash = s_fnv1a_append(hash, out->operator_summary);
    for (index = 0; index < 3; ++index) {
        hash = s_fnv1a_append(hash, out->workflow_summary[index]);
    }
    hash = s_fnv1a_append_i32(hash, out->interpretation_note_count);
    for (index = 0; index < out->interpretation_note_count; ++index) {
        hash = s_fnv1a_append(hash, out->interpretation_notes[index]);
    }
    s_identity_set_hash(&out->identity, hash);
}

static void s_package_identity_id(hala_control_classic_package_t* out)
{
    int32_t index;
    uint64_t hash = s_identity_hash_base(&out->identity);
    hash = s_fnv1a_append_i32(hash, (int32_t)out->kind);
    hash = s_fnv1a_append(hash, out->control_object ? out->control_object->identity.object_id : NULL);
    hash = s_fnv1a_append(hash, out->frequency_record ? out->frequency_record->identity.object_id : NULL);
    hash = s_fnv1a_append(hash, out->margin_archive ? out->margin_archive->identity.object_id : NULL);
    hash = s_fnv1a_append(hash, out->report ? out->report->identity.object_id : NULL);
    hash = s_fnv1a_append(hash, out->acceptance_gate.profile_name);
    for (index = 0; index < out->entry_target_count; ++index) {
        hash = s_fnv1a_append(hash, out->entry_targets[index]);
    }
    for (index = 0; index < out->reference_alignment_count; ++index) {
        hash = s_fnv1a_append(hash, out->reference_alignment[index]);
    }
    hash = s_fnv1a_append(hash, out->external_bridge_scope);
    hash = s_fnv1a_append(hash, out->replacement_plan);
    hash = s_fnv1a_append(hash, out->exit_condition);
    hash = s_fnv1a_append(hash, out->controller_kind);
    hash = s_fnv1a_append(hash, out->controller_configuration_state);
    hash = s_fnv1a_append(hash, out->controller_profile);
    hash = s_fnv1a_append(hash, out->closed_loop_snapshot_id);
    hash = s_fnv1a_append(hash, out->package_role);
    hash = s_fnv1a_append(hash, out->package_state);
    hash = s_fnv1a_append(hash, out->package_scope);
    for (index = 0; index < out->package_focus_count; ++index) {
        hash = s_fnv1a_append(hash, out->package_focus[index]);
    }
    s_identity_set_hash(&out->identity, hash);
}

static const char* s_entry_target_text(hala_control_classic_entry_target_t target)
{
    switch (target) {
    case HALA_CONTROL_CLASSIC_ENTRY_TARGET_DESKTOP_WORKSPACE:
        return "desktop_workspace";
    case HALA_CONTROL_CLASSIC_ENTRY_TARGET_TASK_SCHEDULER:
        return "task_scheduler";
    case HALA_CONTROL_CLASSIC_ENTRY_TARGET_PROJECT_SPACE:
        return "project_space";
    default:
        return "";
    }
}

static const char* s_entry_route_tag(hala_control_classic_entry_target_t target)
{
    switch (target) {
    case HALA_CONTROL_CLASSIC_ENTRY_TARGET_DESKTOP_WORKSPACE:
        return "desktop_workspace_route_ready";
    case HALA_CONTROL_CLASSIC_ENTRY_TARGET_TASK_SCHEDULER:
        return "task_scheduler_route_ready";
    case HALA_CONTROL_CLASSIC_ENTRY_TARGET_PROJECT_SPACE:
        return "project_space_route_ready";
    default:
        return "";
    }
}

static const char* s_entry_route_default_id(hala_control_classic_entry_target_t target)
{
    switch (target) {
    case HALA_CONTROL_CLASSIC_ENTRY_TARGET_DESKTOP_WORKSPACE:
        return "control.classic.desktop_workspace_entry";
    case HALA_CONTROL_CLASSIC_ENTRY_TARGET_TASK_SCHEDULER:
        return "control.classic.task_scheduler_entry";
    case HALA_CONTROL_CLASSIC_ENTRY_TARGET_PROJECT_SPACE:
        return "control.classic.project_space_entry";
    default:
        return "";
    }
}

static void s_workspace_entry_identity_id(hala_control_classic_workspace_entry_t* out)
{
    int32_t index;
    int32_t item_index;
    uint64_t hash = s_identity_hash_base(&out->identity);
    hash = s_fnv1a_append(hash, out->workspace_entry_id);
    hash = s_fnv1a_append(hash, out->project_family);
    hash = s_fnv1a_append(hash, out->scheduler_lane);
    hash = s_fnv1a_append(hash, out->package ? out->package->identity.object_id : NULL);
    hash = s_fnv1a_append_i32(hash, out->route_count);
    for (index = 0; index < out->route_count; ++index) {
        const hala_control_classic_entry_route_t* route = &out->routes[index];
        hash = s_fnv1a_append_i32(hash, (int32_t)route->target);
        hash = s_fnv1a_append(hash, route->route_id);
        hash = s_fnv1a_append(hash, route->entry_target);
        hash = s_fnv1a_append(hash, route->package_id);
        hash = s_fnv1a_append(hash, route->package_kind);
        hash = s_fnv1a_append(hash, route->project_family);
        hash = s_fnv1a_append(hash, route->scheduler_lane);
        for (item_index = 0; item_index < route->required_object_count; ++item_index) {
            hash = s_fnv1a_append(hash, route->required_objects[item_index]);
        }
    }
    s_identity_set_hash(&out->identity, hash);
}

static hala_status_t s_fail(hala_status_t status,
                            hala_error_domain_t domain,
                            const char* message,
                            const char* file,
                            int line,
                            const char* func)
{
    hala_context_set_error(hala_error_create(domain, status, message, file, line, func));
    return status;
}

static void s_add_tag(char tags[][HALA_CONTROL_CLASSIC_TEXT_MAX],
                      int32_t* count,
                      const char* text)
{
    if (!tags || !count || !text) return;
    if (*count >= HALA_CONTROL_CLASSIC_TAG_MAX) return;
    s_copy_text(tags[*count], HALA_CONTROL_CLASSIC_TEXT_MAX, text);
    (*count)++;
}

static void s_add_note(char notes[][HALA_CONTROL_CLASSIC_NOTE_MAX],
                       int32_t* count,
                       const char* text)
{
    if (!notes || !count || !text) return;
    if (*count >= HALA_CONTROL_CLASSIC_TAG_MAX) return;
    s_copy_text(notes[*count], HALA_CONTROL_CLASSIC_NOTE_MAX, text);
    (*count)++;
}

static hala_status_t s_append_buffer(char* buffer,
                                     size_t buffer_size,
                                     size_t* used,
                                     const char* format,
                                     ...)
{
    int written;
    va_list args;
    if (!buffer || !used || !format) return HALA_ERR_NULL_PTR;
    if (*used >= buffer_size) return HALA_ERR_INVALID_ARG;
    va_start(args, format);
    written = vsnprintf(buffer + *used, buffer_size - *used, format, args);
    va_end(args);
    if (written < 0 || (size_t)written >= buffer_size - *used) {
        return HALA_ERR_INVALID_ARG;
    }
    *used += (size_t)written;
    return HALA_OK;
}

static int32_t s_text_list_contains(const char items[][HALA_CONTROL_CLASSIC_TEXT_MAX],
                                    int32_t count,
                                    const char* text)
{
    int32_t index;
    if (!items || !text) return 0;
    for (index = 0; index < count; ++index) {
        if (strcmp(items[index], text) == 0) return 1;
    }
    return 0;
}

static int32_t s_string_array_contains(const char* const* items,
                                       int32_t count,
                                       const char* text)
{
    int32_t index;
    if (!items || !text) return 0;
    for (index = 0; index < count; ++index) {
        if (items[index] && strcmp(items[index], text) == 0) return 1;
    }
    return 0;
}

static const char* s_path_basename(const char* path)
{
    const char* basename = path;
    const char* cursor;
    if (!path) {
        return NULL;
    }
    for (cursor = path; *cursor != '\0'; ++cursor) {
        if (*cursor == '/' || *cursor == '\\') {
            basename = cursor + 1;
        }
    }
    return basename;
}

static int32_t s_is_path_separator(char value)
{
    return value == '/' || value == '\\';
}

static const char* s_relative_frozen_asset_path(const char* file_asset)
{
    static const char prefix[] = "rsrc/hala-control/";
    const size_t prefix_len = sizeof(prefix) - 1u;
    if (!file_asset) {
        return NULL;
    }
    if (strncmp(file_asset, prefix, prefix_len) == 0) {
        return file_asset + prefix_len;
    }
    return file_asset;
}

static hala_status_t s_duplicate_string(const char* source, char** out_text)
{
    const size_t length = (source != NULL) ? strlen(source) : 0u;
    char* result;
    if (out_text == NULL || source == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_text = NULL;
    result = (char*)hala_alloc(length + 1u);
    if (result == NULL) {
        return HALA_ERR_ALLOC;
    }
    if (length > 0u) {
        memcpy(result, source, length);
    }
    result[length] = '\0';
    *out_text = result;
    return HALA_OK;
}

static int32_t s_path_is_absolute(const char* path)
{
    if (!path || !path[0]) {
        return 0;
    }
    if (s_is_path_separator(path[0])) {
        return 1;
    }
#ifdef HALA_WINDOWS
    if (((path[0] >= 'A' && path[0] <= 'Z') ||
         (path[0] >= 'a' && path[0] <= 'z')) &&
        path[1] == ':') {
        return 1;
    }
#endif
    return 0;
}

static hala_status_t s_path_join(const char* lhs, const char* rhs, char** out_path)
{
    const size_t lhs_len = (lhs != NULL) ? strlen(lhs) : 0u;
    const size_t rhs_len = (rhs != NULL) ? strlen(rhs) : 0u;
    const int32_t needs_sep =
        lhs_len > 0u && rhs_len > 0u && !s_is_path_separator(lhs[lhs_len - 1u]);
    char* buffer;
    size_t offset;

    if (out_path == NULL || rhs == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_path = NULL;
    if (s_path_is_absolute(rhs) || lhs_len == 0u) {
        return s_duplicate_string(rhs, out_path);
    }
    if (rhs_len == 0u) {
        return s_duplicate_string(lhs, out_path);
    }

    buffer = (char*)hala_alloc(lhs_len + (size_t)needs_sep + rhs_len + 1u);
    if (buffer == NULL) {
        return HALA_ERR_ALLOC;
    }
    memcpy(buffer, lhs, lhs_len);
    offset = lhs_len;
    if (needs_sep) {
        buffer[offset++] = '/';
    }
    memcpy(buffer + offset, rhs, rhs_len);
    buffer[offset + rhs_len] = '\0';
    *out_path = buffer;
    return HALA_OK;
}

static hala_status_t s_path_dirname(const char* path, char** out_dir)
{
    const char* cursor;
    const char* separator = NULL;
    size_t length;
    char* buffer;

    if (path == NULL || out_dir == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_dir = NULL;

    for (cursor = path; *cursor != '\0'; ++cursor) {
        if (s_is_path_separator(*cursor)) {
            separator = cursor;
        }
    }
    if (separator == NULL) {
        return s_duplicate_string(".", out_dir);
    }

    length = (size_t)(separator - path);
    if (length == 0u) {
        return s_duplicate_string(".", out_dir);
    }

    buffer = (char*)hala_alloc(length + 1u);
    if (buffer == NULL) {
        return HALA_ERR_ALLOC;
    }
    memcpy(buffer, path, length);
    buffer[length] = '\0';
    *out_dir = buffer;
    return HALA_OK;
}

static int32_t s_file_exists(const char* path)
{
#ifdef HALA_WINDOWS
    struct _stat info;
    if (!path || _stat(path, &info) != 0) {
        return 0;
    }
    return (info.st_mode & _S_IFREG) != 0;
#else
    struct stat info;
    if (!path || stat(path, &info) != 0) {
        return 0;
    }
    return S_ISREG(info.st_mode) ? 1 : 0;
#endif
}

static int32_t s_directory_exists(const char* path)
{
#ifdef HALA_WINDOWS
    struct _stat info;
    if (!path || _stat(path, &info) != 0) {
        return 0;
    }
    return (info.st_mode & _S_IFDIR) != 0;
#else
    struct stat info;
    if (!path || stat(path, &info) != 0) {
        return 0;
    }
    return S_ISDIR(info.st_mode) ? 1 : 0;
#endif
}

static int s_mkdir(const char* path)
{
#ifdef HALA_WINDOWS
    return _mkdir(path);
#else
    return mkdir(path, 0777);
#endif
}

static hala_status_t s_ensure_directory(const char* path)
{
    char* buffer;
    size_t length;
    size_t index;

    if (path == NULL || path[0] == '\0') {
        return HALA_ERR_INVALID_ARG;
    }
    if (s_directory_exists(path)) {
        return HALA_OK;
    }
    if (s_duplicate_string(path, &buffer) != HALA_OK) {
        return HALA_ERR_ALLOC;
    }

    length = strlen(buffer);
    while (length > 0u && s_is_path_separator(buffer[length - 1u])) {
        buffer[--length] = '\0';
    }

    for (index = 0u; index < length; ++index) {
        int mkdir_result;
        char saved;

        if (!s_is_path_separator(buffer[index]) || index == 0u) {
            continue;
        }
#ifdef HALA_WINDOWS
        if (index == 2u && buffer[1] == ':') {
            continue;
        }
#endif
        saved = buffer[index];
        buffer[index] = '\0';
        if (buffer[0] != '\0' && !s_directory_exists(buffer)) {
            mkdir_result = s_mkdir(buffer);
            if (mkdir_result != 0 && errno != EEXIST) {
                hala_free(buffer);
                return (hala_status_t)HALA_ERR_IO;
            }
        }
        buffer[index] = saved;
    }

    if (!s_directory_exists(buffer)) {
        const int mkdir_result = s_mkdir(buffer);
        if (mkdir_result != 0 && errno != EEXIST) {
            hala_free(buffer);
            return (hala_status_t)HALA_ERR_IO;
        }
    }

    hala_free(buffer);
    return HALA_OK;
}

static hala_status_t s_ensure_parent_directory(const char* path)
{
    const char* cursor;
    const char* separator = NULL;
    char* parent;
    size_t length;
    hala_status_t status;

    if (path == NULL || path[0] == '\0') {
        return HALA_ERR_INVALID_ARG;
    }
    for (cursor = path; *cursor != '\0'; ++cursor) {
        if (s_is_path_separator(*cursor)) {
            separator = cursor;
        }
    }
    if (separator == NULL) {
        return HALA_OK;
    }

    length = (size_t)(separator - path);
    if (length == 0u) {
        return HALA_OK;
    }

    parent = (char*)hala_alloc(length + 1u);
    if (parent == NULL) {
        return HALA_ERR_ALLOC;
    }
    memcpy(parent, path, length);
    parent[length] = '\0';
    status = s_ensure_directory(parent);
    hala_free(parent);
    return status;
}

static hala_status_t s_read_text_file(const char* path, char** out_data, size_t* out_len)
{
    FILE* file;
    long file_size;
    char* buffer;
    size_t read_size;

    if (path == NULL || out_data == NULL || out_len == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_data = NULL;
    *out_len = 0u;

#ifdef HALA_WINDOWS
    if (fopen_s(&file, path, "rb") != 0) {
        file = NULL;
    }
#else
    file = fopen(path, "rb");
#endif
    if (file == NULL) {
        return (hala_status_t)HALA_ERR_IO;
    }
    if (fseek(file, 0L, SEEK_END) != 0) {
        fclose(file);
        return (hala_status_t)HALA_ERR_IO;
    }
    file_size = ftell(file);
    if (file_size < 0L) {
        fclose(file);
        return (hala_status_t)HALA_ERR_IO;
    }
    if (fseek(file, 0L, SEEK_SET) != 0) {
        fclose(file);
        return (hala_status_t)HALA_ERR_IO;
    }

    buffer = (char*)hala_alloc((size_t)file_size + 1u);
    if (buffer == NULL) {
        fclose(file);
        return HALA_ERR_ALLOC;
    }
    read_size = fread(buffer, 1u, (size_t)file_size, file);
    fclose(file);
    if (read_size != (size_t)file_size) {
        hala_free(buffer);
        return (hala_status_t)HALA_ERR_IO;
    }

    buffer[read_size] = '\0';
    *out_data = buffer;
    *out_len = read_size;
    return HALA_OK;
}

static hala_status_t s_write_text_file(const char* path, const char* data, size_t len)
{
    FILE* file;
    size_t written;
    hala_status_t status;

    if (path == NULL || (data == NULL && len > 0u)) {
        return HALA_ERR_INVALID_ARG;
    }
    status = s_ensure_parent_directory(path);
    if (status != HALA_OK) {
        return status;
    }

#ifdef HALA_WINDOWS
    if (fopen_s(&file, path, "wb") != 0) {
        file = NULL;
    }
#else
    file = fopen(path, "wb");
#endif
    if (file == NULL) {
        return (hala_status_t)HALA_ERR_IO;
    }
    written = fwrite(data, 1u, len, file);
    fclose(file);
    return (written == len) ? HALA_OK : (hala_status_t)HALA_ERR_IO;
}

static int32_t s_path_tail_equals(const char* path, const char* tail)
{
    const char* basename = s_path_basename(path);
    return basename != NULL && tail != NULL && strcmp(basename, tail) == 0;
}

static int32_t s_frozen_asset_path_ready(const char* asset_path)
{
    return asset_path && asset_path[0] &&
           s_string_array_contains(
               s_classic_control_frozen_asset_paths,
               HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_frozen_asset_paths),
               asset_path);
}

static int32_t s_stage_deliverable_asset_ready(const char* asset_path)
{
    return s_frozen_asset_path_ready(asset_path) ||
           (asset_path &&
            s_string_array_contains(
                s_classic_control_package_kinds,
                HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_package_kinds),
                asset_path));
}

static const s_classic_control_frozen_asset_descriptor_def_t*
    s_frozen_asset_descriptor_def_by_name(const char* name)
{
    int32_t index;
    if (!name || !name[0]) return NULL;
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_frozen_asset_descriptors);
         ++index) {
        const s_classic_control_frozen_asset_descriptor_def_t* descriptor =
            &s_classic_control_frozen_asset_descriptors[index];
        const char* basename = s_path_basename(descriptor->file_asset);
        if (strcmp(descriptor->asset_id, name) == 0 ||
            strcmp(descriptor->file_asset, name) == 0 ||
            (basename && strcmp(basename, name) == 0)) {
            return descriptor;
        }
    }
    return NULL;
}

static hala_status_t s_resolve_existing_frozen_asset_path(
    const s_classic_control_frozen_asset_descriptor_def_t* descriptor,
    char** out_path)
{
    const char* relative_path;
    char* source_dir = NULL;
    char* repo_root = NULL;
    char* candidate = NULL;
    hala_status_t status;

    if (descriptor == NULL || out_path == NULL || descriptor->file_asset == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_path = NULL;
    relative_path = s_relative_frozen_asset_path(descriptor->file_asset);

    if (s_file_exists(descriptor->file_asset)) {
        return s_duplicate_string(descriptor->file_asset, out_path);
    }
    if (relative_path != NULL && s_file_exists(relative_path)) {
        return s_duplicate_string(relative_path, out_path);
    }
    status = s_path_dirname(__FILE__, &source_dir);
    if (status != HALA_OK) {
        return status;
    }
    status = s_path_join(source_dir, "../../..", &repo_root);
    if (status == HALA_OK) {
        status = s_path_join(repo_root, descriptor->file_asset, &candidate);
    }
    hala_free(source_dir);
    hala_free(repo_root);
    if (status != HALA_OK) {
        hala_free(candidate);
        return status;
    }
    if (s_file_exists(candidate)) {
        *out_path = candidate;
        return HALA_OK;
    }
    hala_free(candidate);
    return (hala_status_t)HALA_ERR_IO;
}

static hala_status_t s_resolve_output_frozen_asset_path(
    const s_classic_control_frozen_asset_descriptor_def_t* descriptor,
    const char* root_directory,
    char** out_path)
{
    const char* relative_path;
    int32_t use_asset_root = 0;
    char* assets_dir = NULL;
    char* workspace_dir = NULL;
    hala_status_t status;

    if (descriptor == NULL || out_path == NULL || descriptor->file_asset == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_path = NULL;
    relative_path = s_relative_frozen_asset_path(descriptor->file_asset);

    if (root_directory != NULL && root_directory[0] != '\0') {
        if (s_path_tail_equals(root_directory, "hala-control")) {
            use_asset_root = 1;
        } else {
            status = s_path_join(root_directory, "assets", &assets_dir);
            if (status != HALA_OK) {
                return status;
            }
            status = s_path_join(root_directory, "workspace-entry", &workspace_dir);
            if (status != HALA_OK) {
                hala_free(assets_dir);
                return status;
            }
            use_asset_root =
                s_directory_exists(assets_dir) || s_directory_exists(workspace_dir);
        }
    }

    hala_free(assets_dir);
    hala_free(workspace_dir);

    if (use_asset_root) {
        return s_path_join(root_directory, relative_path, out_path);
    }
    if (root_directory != NULL && root_directory[0] != '\0') {
        return s_path_join(root_directory, descriptor->file_asset, out_path);
    }
    return s_duplicate_string(descriptor->file_asset, out_path);
}

static hala_status_t s_resolve_output_asset_root(const char* root_directory,
                                                 char** out_root)
{
    char* assets_dir = NULL;
    char* workspace_dir = NULL;
    char* source_dir = NULL;
    char* repo_root = NULL;
    hala_status_t status;

    if (out_root == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    *out_root = NULL;

    if (root_directory != NULL && root_directory[0] != '\0') {
        if (s_path_tail_equals(root_directory, "hala-control")) {
            return s_duplicate_string(root_directory, out_root);
        }
        status = s_path_join(root_directory, "assets", &assets_dir);
        if (status != HALA_OK) {
            return status;
        }
        status = s_path_join(root_directory, "workspace-entry", &workspace_dir);
        if (status != HALA_OK) {
            hala_free(assets_dir);
            return status;
        }
        if (s_directory_exists(assets_dir) || s_directory_exists(workspace_dir)) {
            hala_free(assets_dir);
            hala_free(workspace_dir);
            return s_duplicate_string(root_directory, out_root);
        }
        hala_free(assets_dir);
        hala_free(workspace_dir);
        return s_path_join(root_directory, "rsrc/hala-control", out_root);
    }

    status = s_path_dirname(__FILE__, &source_dir);
    if (status != HALA_OK) {
        return status;
    }
    status = s_path_join(source_dir, "../../..", &repo_root);
    hala_free(source_dir);
    if (status != HALA_OK) {
        return status;
    }
    status = s_path_join(repo_root, "rsrc/hala-control", out_root);
    hala_free(repo_root);
    return status;
}

static hala_status_t s_resolve_output_writeback_root(const char* root_directory,
                                                     char** out_root)
{
    char* source_dir = NULL;
    char* repo_root = NULL;
    hala_status_t status;

    if (out_root == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    *out_root = NULL;

    if (root_directory != NULL && root_directory[0] != '\0') {
        if (s_path_tail_equals(root_directory, "document_02")) {
            return s_path_dirname(root_directory, out_root);
        }
        return s_duplicate_string(root_directory, out_root);
    }

    status = s_path_dirname(__FILE__, &source_dir);
    if (status != HALA_OK) {
        return status;
    }
    status = s_path_join(source_dir, "../../..", &repo_root);
    hala_free(source_dir);
    if (status != HALA_OK) {
        return status;
    }
    *out_root = repo_root;
    return HALA_OK;
}

static const char* s_shared_foundation_alignment_note(const char* foundation_owner);

static hala_status_t s_foundation_writeback_document_format(
    const s_classic_control_reuse_point_def_t* def,
    char* buffer,
    size_t buffer_size)
{
    const char* alignment_note;
    size_t used = 0u;
    int32_t index;
    hala_status_t status;

    if (def == NULL || buffer == NULL || buffer_size == 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    buffer[0] = '\0';
    alignment_note = s_shared_foundation_alignment_note(def->foundation_owner);

    status = s_append_buffer(buffer,
                             buffer_size,
                             &used,
                             "WritebackTarget: %s\n"
                             "ReuseId: %s\n"
                             "FoundationOwner: %s\n"
                             "FoundationAsset: %s\n"
                             "ReuseKind: %s\n"
                             "Commitment: %s\n"
                             "Purpose: %s\n"
                             "RequiredObjects: %d\n"
                             "WorkflowLanes: %d\n"
                             "DiagnosticTags: %d\n"
                             "ReferenceProfiles: %d\n",
                             def->writeback_target,
                             def->reuse_id,
                             def->foundation_owner,
                             def->foundation_asset,
                             def->reuse_kind,
                             def->commitment,
                             def->purpose,
                             def->required_object_count,
                             def->workflow_lane_count,
                             def->diagnostic_tag_count,
                             hala_control_classic_reference_profile_count());
    if (status != HALA_OK) {
        return status;
    }
    if (alignment_note != NULL && alignment_note[0] != '\0') {
        status = s_append_buffer(
            buffer, buffer_size, &used, "AlignmentNote: %s\n", alignment_note);
        if (status != HALA_OK) {
            return status;
        }
    }
    for (index = 0; index < def->required_object_count; ++index) {
        status = s_append_buffer(buffer,
                                 buffer_size,
                                 &used,
                                 "RequiredObject[%d]: %s\n",
                                 index,
                                 def->required_objects[index]);
        if (status != HALA_OK) {
            return status;
        }
    }
    for (index = 0; index < def->workflow_lane_count; ++index) {
        status = s_append_buffer(buffer,
                                 buffer_size,
                                 &used,
                                 "WorkflowLane[%d]: %s\n",
                                 index,
                                 def->workflow_lanes[index]);
        if (status != HALA_OK) {
            return status;
        }
    }
    for (index = 0; index < def->diagnostic_tag_count; ++index) {
        status = s_append_buffer(buffer,
                                 buffer_size,
                                 &used,
                                 "DiagnosticTag[%d]: %s\n",
                                 index,
                                 def->diagnostic_tags[index]);
        if (status != HALA_OK) {
            return status;
        }
    }
    for (index = 0; index < hala_control_classic_reference_profile_count(); ++index) {
        status = s_append_buffer(buffer,
                                 buffer_size,
                                 &used,
                                 "ReferenceProfile[%d]: %s\n",
                                 index,
                                 hala_control_classic_reference_profile(index));
        if (status != HALA_OK) {
            return status;
        }
    }
    return HALA_OK;
}

static void s_asset_sync_report_add_path(char paths[][HALA_CONTROL_CLASSIC_NOTE_MAX],
                                         int32_t* count,
                                         int32_t capacity,
                                         const char* path)
{
    if (paths == NULL || count == NULL || path == NULL || capacity <= 0) {
        return;
    }
    if (*count < 0 || *count >= capacity) {
        return;
    }
    s_copy_text(paths[*count], HALA_CONTROL_CLASSIC_NOTE_MAX, path);
    (*count)++;
}

static void s_asset_sync_report_add_diagnostic(
    hala_control_classic_asset_sync_report_t* report,
    const char* code,
    const char* severity,
    const char* message)
{
    hala_control_classic_asset_sync_diagnostic_t* diagnostic;

    if (report == NULL || code == NULL || severity == NULL || message == NULL) {
        return;
    }
    if (report->diagnostic_count < 0 ||
        report->diagnostic_count >= HALA_CONTROL_CLASSIC_REFERENCE_MAX) {
        return;
    }

    diagnostic = &report->diagnostics[report->diagnostic_count++];
    s_copy_text(diagnostic->code, sizeof(diagnostic->code), code);
    s_copy_text(diagnostic->severity, sizeof(diagnostic->severity), severity);
    s_copy_text(diagnostic->message, sizeof(diagnostic->message), message);
}

static const s_classic_control_formal_tag_set_t* s_formal_tag_set(
    const char* owner)
{
    int32_t index;
    if (!owner) return NULL;
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_formal_tag_sets);
         ++index) {
        if (strcmp(s_classic_control_formal_tag_sets[index].owner, owner) == 0) {
            return &s_classic_control_formal_tag_sets[index];
        }
    }
    return NULL;
}

static const s_classic_control_diagnostic_route_def_t* s_diagnostic_route_def_by_target(
    const char* target)
{
    int32_t index;
    if (!target) return NULL;
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_diagnostic_routes);
         ++index) {
        if (strcmp(s_classic_control_diagnostic_routes[index].target, target) == 0) {
            return &s_classic_control_diagnostic_routes[index];
        }
    }
    return NULL;
}

static const s_classic_control_workspace_route_contract_def_t*
    s_workspace_route_contract_def_by_id(const char* route_id)
{
    int32_t index;
    if (!route_id) return NULL;
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                           s_classic_control_workspace_route_contracts);
         ++index) {
        if (strcmp(s_classic_control_workspace_route_contracts[index].route_id, route_id) == 0) {
            return &s_classic_control_workspace_route_contracts[index];
        }
    }
    return NULL;
}

static const s_classic_control_workspace_route_contract_def_t*
    s_workspace_route_contract_def_by_target(const char* target)
{
    int32_t index;
    if (!target) return NULL;
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                           s_classic_control_workspace_route_contracts);
         ++index) {
        if (strcmp(s_classic_control_workspace_route_contracts[index].target, target) == 0) {
            return &s_classic_control_workspace_route_contracts[index];
        }
    }
    return NULL;
}

static const s_classic_control_capability_commitment_def_t*
    s_capability_commitment_def_by_id(const char* capability_id)
{
    int32_t index;
    if (!capability_id) return NULL;
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_capability_commitments);
         ++index) {
        if (strcmp(s_classic_control_capability_commitments[index].capability_id,
                   capability_id) == 0) {
            return &s_classic_control_capability_commitments[index];
        }
    }
    return NULL;
}

static const s_classic_control_relationship_contract_def_t*
    s_relationship_contract_def_by_id(const char* relationship_id)
{
    int32_t index;
    if (!relationship_id) return NULL;
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_relationship_contracts);
         ++index) {
        if (strcmp(s_classic_control_relationship_contracts[index].relationship_id,
                   relationship_id) == 0) {
            return &s_classic_control_relationship_contracts[index];
        }
    }
    return NULL;
}

static const s_classic_control_delivery_checklist_item_def_t*
    s_delivery_checklist_item_def_by_id(const char* delivery_id)
{
    int32_t index;
    if (!delivery_id) return NULL;
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_delivery_checklist_items);
         ++index) {
        if (strcmp(s_classic_control_delivery_checklist_items[index].delivery_id,
                   delivery_id) == 0) {
            return &s_classic_control_delivery_checklist_items[index];
        }
    }
    return NULL;
}

static const s_classic_control_user_role_profile_def_t* s_user_role_profile_def_by_id(
    const char* role_id)
{
    int32_t index;
    if (!role_id) return NULL;
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_user_role_profiles);
         ++index) {
        if (strcmp(s_classic_control_user_role_profiles[index].role_id, role_id) == 0) {
            return &s_classic_control_user_role_profiles[index];
        }
    }
    return NULL;
}

static const s_classic_control_external_bridge_def_t* s_external_bridge_def_by_id(
    const char* bridge_id)
{
    int32_t index;
    if (!bridge_id) return NULL;
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_external_bridges);
         ++index) {
        if (strcmp(s_classic_control_external_bridges[index].bridge_id, bridge_id) == 0) {
            return &s_classic_control_external_bridges[index];
        }
    }
    return NULL;
}

static const s_classic_control_promotion_rule_def_t* s_promotion_rule_def_by_id(
    const char* capability_id)
{
    int32_t index;
    if (!capability_id) return NULL;
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_promotion_rules);
         ++index) {
        if (strcmp(s_classic_control_promotion_rules[index].capability_id, capability_id) == 0) {
            return &s_classic_control_promotion_rules[index];
        }
    }
    return NULL;
}

static const s_classic_control_formal_object_def_t* s_formal_object_def_by_id(
    const char* object_id)
{
    int32_t index;
    if (!object_id) return NULL;
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_formal_objects);
         ++index) {
        if (strcmp(s_classic_control_formal_objects[index].object_id, object_id) == 0) {
            return &s_classic_control_formal_objects[index];
        }
    }
    return NULL;
}

static const s_classic_control_formal_asset_pack_def_t* s_formal_asset_pack_def_by_id(
    const char* pack_id)
{
    int32_t index;
    if (!pack_id) return NULL;
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_formal_asset_packs);
         ++index) {
        if (strcmp(s_classic_control_formal_asset_packs[index].pack_id, pack_id) == 0) {
            return &s_classic_control_formal_asset_packs[index];
        }
    }
    return NULL;
}

static const s_classic_control_reuse_point_def_t* s_reuse_point_def_by_id(
    const char* reuse_id)
{
    int32_t index;
    if (!reuse_id) return NULL;
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_reuse_points);
         ++index) {
        if (strcmp(s_classic_control_reuse_points[index].reuse_id, reuse_id) == 0) {
            return &s_classic_control_reuse_points[index];
        }
    }
    return NULL;
}

static const s_classic_control_reuse_point_def_t* s_reuse_point_def_by_writeback_target(
    const char* target_reference)
{
    const char* basename;
    int32_t index;

    if (!target_reference || !target_reference[0]) return NULL;
    basename = s_path_basename(target_reference);
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_reuse_points);
         ++index) {
        const s_classic_control_reuse_point_def_t* def = &s_classic_control_reuse_points[index];
        const char* target_basename;

        if (!def->writeback_target || !def->writeback_target[0]) {
            continue;
        }
        if (strcmp(def->writeback_target, target_reference) == 0) {
            return def;
        }
        target_basename = s_path_basename(def->writeback_target);
        if (basename != NULL && target_basename != NULL &&
            strcmp(target_basename, basename) == 0) {
            return def;
        }
    }
    return NULL;
}

static const char* s_shared_foundation_alignment_note(const char* foundation_owner)
{
    if (foundation_owner == NULL) return NULL;
    if (strcmp(foundation_owner, "unified_runtime_and_error_model") == 0) {
        return "hala_runtime diagnostic context and unified error model";
    }
    if (strcmp(foundation_owner, "unified_memory_allocator_and_object_pool") == 0) {
        return "shared allocator and object pool remain the only long-lived cache path";
    }
    if (strcmp(foundation_owner, "array_tensor_and_sparse_container") == 0) {
        return "frequency grids, state matrices, and regression caches must reuse shared array or sparse containers";
    }
    if (strcmp(foundation_owner, "numeric_and_special_function_core") == 0) {
        return "control numerics and future special-function helpers must flow through the shared numeric core";
    }
    return NULL;
}

static const s_classic_control_template_asset_def_t* s_template_asset_def_by_id(
    const char* template_id)
{
    int32_t index;
    if (!template_id) return NULL;
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_template_assets);
         ++index) {
        if (strcmp(s_classic_control_template_assets[index].template_id, template_id) == 0) {
            return &s_classic_control_template_assets[index];
        }
    }
    return NULL;
}

static const s_classic_control_public_sample_package_def_t*
    s_public_sample_package_def_by_id(const char* sample_id)
{
    int32_t index;
    if (!sample_id) return NULL;
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_public_sample_packages);
         ++index) {
        if (strcmp(s_classic_control_public_sample_packages[index].sample_id, sample_id) == 0) {
            return &s_classic_control_public_sample_packages[index];
        }
    }
    return NULL;
}

static const s_classic_control_performance_baseline_case_def_t*
    s_performance_baseline_case_def_by_id(const char* case_id)
{
    int32_t index;
    if (!case_id) return NULL;
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_performance_baseline_cases);
         ++index) {
        if (strcmp(s_classic_control_performance_baseline_cases[index].case_id, case_id) == 0) {
            return &s_classic_control_performance_baseline_cases[index];
        }
    }
    return NULL;
}

static const s_classic_control_workflow_contract_def_t* s_workflow_contract_def_by_id(
    const char* workflow_id)
{
    int32_t index;
    if (!workflow_id) return NULL;
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_contracts);
         ++index) {
        if (strcmp(s_classic_control_workflow_contracts[index].workflow_id, workflow_id) == 0) {
            return &s_classic_control_workflow_contracts[index];
        }
    }
    return NULL;
}

static const s_classic_control_acceptance_gate_spec_def_t*
    s_acceptance_gate_spec_def_by_id(const char* gate_id)
{
    int32_t index;
    if (!gate_id) return NULL;
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_acceptance_gate_specs);
         ++index) {
        if (strcmp(s_classic_control_acceptance_gate_specs[index].gate_id, gate_id) == 0) {
            return &s_classic_control_acceptance_gate_specs[index];
        }
    }
    return NULL;
}

static const s_classic_control_acceptance_case_def_t* s_acceptance_case_def_by_id(
    const char* case_id)
{
    int32_t index;
    if (!case_id) return NULL;
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_acceptance_cases);
         ++index) {
        if (strcmp(s_classic_control_acceptance_cases[index].case_id, case_id) == 0) {
            return &s_classic_control_acceptance_cases[index];
        }
    }
    return NULL;
}

static const s_classic_control_stage_deliverable_def_t*
    s_stage_deliverable_def_by_id(const char* deliverable_id)
{
    int32_t index;
    if (!deliverable_id) return NULL;
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_stage_deliverables);
         ++index) {
        if (strcmp(s_classic_control_stage_deliverables[index].deliverable_id,
                   deliverable_id) == 0) {
            return &s_classic_control_stage_deliverables[index];
        }
    }
    return NULL;
}

static void s_copy_const_text_list(char dst[][HALA_CONTROL_CLASSIC_TEXT_MAX],
                                   int32_t* dst_count,
                                   int32_t dst_cap,
                                   const char* const* src,
                                   int32_t src_count)
{
    int32_t index;
    if (!dst || !dst_count || !src || dst_cap <= 0) return;
    *dst_count = 0;
    for (index = 0; index < src_count && index < dst_cap; ++index) {
        s_copy_text(dst[index], HALA_CONTROL_CLASSIC_TEXT_MAX, src[index]);
        (*dst_count)++;
    }
}

static void s_copy_const_note_list(char dst[][HALA_CONTROL_CLASSIC_NOTE_MAX],
                                   int32_t* dst_count,
                                   int32_t dst_cap,
                                   const char* const* src,
                                   int32_t src_count)
{
    int32_t index;
    if (!dst || !dst_count || !src || dst_cap <= 0) return;
    *dst_count = 0;
    for (index = 0; index < src_count && index < dst_cap; ++index) {
        s_copy_text(dst[index], HALA_CONTROL_CLASSIC_NOTE_MAX, src[index]);
        (*dst_count)++;
    }
}

static void s_copy_frozen_asset_descriptor(
    hala_control_classic_frozen_asset_descriptor_t* out,
    const s_classic_control_frozen_asset_descriptor_def_t* def)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!def) return;
    s_copy_text(out->asset_id, sizeof(out->asset_id), def->asset_id);
    s_copy_text(out->file_asset, sizeof(out->file_asset), def->file_asset);
}

static void s_copy_workspace_route_contract(
    hala_control_classic_workspace_route_contract_t* out,
    const s_classic_control_workspace_route_contract_def_t* def)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!def) return;
    s_copy_text(out->route_id, sizeof(out->route_id), def->route_id);
    s_copy_text(out->display_name, sizeof(out->display_name), def->display_name);
    s_copy_text(out->target, sizeof(out->target), def->target);
    s_copy_const_text_list(out->package_kinds,
                           &out->package_kind_count,
                           HALA_CONTROL_CLASSIC_ENTRY_MAX,
                           def->package_kinds,
                           def->package_kind_count);
    s_copy_const_text_list(out->required_objects,
                           &out->required_object_count,
                           HALA_CONTROL_CLASSIC_ENTRY_MAX,
                           def->required_objects,
                           def->required_object_count);
    s_copy_text(out->commitment, sizeof(out->commitment), def->commitment);
    s_copy_text(out->project_family, sizeof(out->project_family), def->project_family);
    s_copy_text(out->scheduler_lane, sizeof(out->scheduler_lane), def->scheduler_lane);
    out->public_route = def->public_route;
}

static void s_copy_formal_object(hala_control_classic_formal_object_t* out,
                                 const s_classic_control_formal_object_def_t* def)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!def) return;
    s_copy_text(out->object_id, sizeof(out->object_id), def->object_id);
    s_copy_text(out->display_name, sizeof(out->display_name), def->display_name);
    s_copy_text(out->asset_path, sizeof(out->asset_path), def->asset_path);
    s_copy_text(out->commitment, sizeof(out->commitment), def->commitment);
    s_copy_const_text_list(out->required_by_workflows,
                           &out->required_workflow_count,
                           HALA_CONTROL_CLASSIC_TAG_MAX,
                           def->required_by_workflows,
                           def->required_workflow_count);
    s_copy_const_text_list(out->integration_targets,
                           &out->integration_target_count,
                           HALA_CONTROL_CLASSIC_ENTRY_MAX,
                           def->integration_targets,
                           def->integration_target_count);
}

static void s_copy_formal_asset_pack(hala_control_classic_formal_asset_pack_t* out,
                                     const s_classic_control_formal_asset_pack_def_t* def)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!def) return;
    s_copy_text(out->pack_id, sizeof(out->pack_id), def->pack_id);
    s_copy_text(out->display_name, sizeof(out->display_name), def->display_name);
    s_copy_text(out->asset_path, sizeof(out->asset_path), def->asset_path);
    s_copy_text(out->commitment, sizeof(out->commitment), def->commitment);
    s_copy_const_text_list(out->required_by_workflows,
                           &out->required_workflow_count,
                           HALA_CONTROL_CLASSIC_TAG_MAX,
                           def->required_by_workflows,
                           def->required_workflow_count);
    s_copy_const_text_list(out->integration_targets,
                           &out->integration_target_count,
                           HALA_CONTROL_CLASSIC_ENTRY_MAX,
                           def->integration_targets,
                           def->integration_target_count);
}

static void s_copy_reuse_point(hala_control_classic_shared_foundation_reuse_point_t* out,
                               const s_classic_control_reuse_point_def_t* def)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!def) return;
    s_copy_text(out->reuse_id, sizeof(out->reuse_id), def->reuse_id);
    s_copy_text(out->foundation_owner, sizeof(out->foundation_owner), def->foundation_owner);
    s_copy_text(out->foundation_asset, sizeof(out->foundation_asset), def->foundation_asset);
    s_copy_text(out->reuse_kind, sizeof(out->reuse_kind), def->reuse_kind);
    s_copy_text(out->purpose, sizeof(out->purpose), def->purpose);
    s_copy_const_text_list(out->required_objects,
                           &out->required_object_count,
                           HALA_CONTROL_CLASSIC_ENTRY_MAX,
                           def->required_objects,
                           def->required_object_count);
    s_copy_const_text_list(out->workflow_lanes,
                           &out->workflow_lane_count,
                           HALA_CONTROL_CLASSIC_TAG_MAX,
                           def->workflow_lanes,
                           def->workflow_lane_count);
    s_copy_const_text_list(out->diagnostic_tags,
                           &out->diagnostic_tag_count,
                           HALA_CONTROL_CLASSIC_TAG_MAX,
                           def->diagnostic_tags,
                           def->diagnostic_tag_count);
    s_copy_text(out->writeback_target, sizeof(out->writeback_target), def->writeback_target);
    s_copy_text(out->commitment, sizeof(out->commitment), def->commitment);
}

static void s_copy_template_asset(hala_control_classic_template_asset_t* out,
                                  const s_classic_control_template_asset_def_t* def)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!def) return;
    s_copy_text(out->template_id, sizeof(out->template_id), def->template_id);
    s_copy_text(out->scenario, sizeof(out->scenario), def->scenario);
    s_copy_text(out->workflow_id, sizeof(out->workflow_id), def->workflow_id);
    s_copy_text(out->asset_path, sizeof(out->asset_path), def->asset_path);
    s_copy_text(out->commitment, sizeof(out->commitment), def->commitment);
    s_copy_text(out->reference_profile, sizeof(out->reference_profile), def->reference_profile);
    s_copy_text(out->builder, sizeof(out->builder), def->builder);
}

static void s_copy_public_sample_package(
    hala_control_classic_public_sample_package_t* out,
    const s_classic_control_public_sample_package_def_t* def)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!def) return;
    s_copy_text(out->sample_id, sizeof(out->sample_id), def->sample_id);
    s_copy_text(out->title, sizeof(out->title), def->title);
    s_copy_text(out->description, sizeof(out->description), def->description);
    s_copy_text(out->workflow_role, sizeof(out->workflow_role), def->workflow_role);
    s_copy_text(out->package_kind, sizeof(out->package_kind), def->package_kind);
    s_copy_text(out->asset_path, sizeof(out->asset_path), def->asset_path);
    s_copy_text(out->template_id, sizeof(out->template_id), def->template_id);
    s_copy_text(out->scenario, sizeof(out->scenario), def->scenario);
    s_copy_const_text_list(out->required_objects,
                           &out->required_object_count,
                           HALA_CONTROL_CLASSIC_ENTRY_MAX,
                           def->required_objects,
                           def->required_object_count);
    s_copy_const_text_list(out->integration_targets,
                           &out->integration_target_count,
                           HALA_CONTROL_CLASSIC_ENTRY_MAX,
                           def->integration_targets,
                           def->integration_target_count);
}

static void s_copy_performance_baseline_case(
    hala_control_classic_performance_baseline_case_t* out,
    const s_classic_control_performance_baseline_case_def_t* def)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!def) return;
    s_copy_text(out->case_id, sizeof(out->case_id), def->case_id);
    s_copy_text(out->package_id, sizeof(out->package_id), def->package_id);
    out->build_time_ms = def->build_time_ms;
    out->functional_completeness = def->functional_completeness;
    out->numeric_stability = def->numeric_stability;
    out->frequency_points = def->frequency_points;
}

static void s_copy_workflow_contract(
    hala_control_classic_workflow_contract_t* out,
    const s_classic_control_workflow_contract_def_t* def)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!def) return;
    s_copy_text(out->workflow_id, sizeof(out->workflow_id), def->workflow_id);
    s_copy_text(out->display_name, sizeof(out->display_name), def->display_name);
    s_copy_const_text_list(out->required_objects,
                           &out->required_object_count,
                           HALA_CONTROL_CLASSIC_ENTRY_MAX,
                           def->required_objects,
                           def->required_object_count);
    s_copy_const_text_list(out->outputs,
                           &out->output_count,
                           HALA_CONTROL_CLASSIC_ENTRY_MAX,
                           def->outputs,
                           def->output_count);
    s_copy_text(out->commitment, sizeof(out->commitment), def->commitment);
}

static void s_copy_acceptance_gate_spec(
    hala_control_classic_acceptance_gate_spec_t* out,
    const s_classic_control_acceptance_gate_spec_def_t* def)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!def) return;
    s_copy_text(out->gate_id, sizeof(out->gate_id), def->gate_id);
    s_copy_text(out->dimension, sizeof(out->dimension), def->dimension);
    s_copy_text(out->metric_id, sizeof(out->metric_id), def->metric_id);
    s_copy_text(out->comparator, sizeof(out->comparator), def->comparator);
    out->threshold = def->threshold;
    s_copy_text(out->unit, sizeof(out->unit), def->unit);
    s_copy_const_text_list(out->evidence_assets,
                           &out->evidence_asset_count,
                           HALA_CONTROL_CLASSIC_REFERENCE_MAX,
                           def->evidence_assets,
                           def->evidence_asset_count);
    out->public_gate = def->public_gate;
}

static void s_copy_acceptance_case(
    hala_control_classic_acceptance_case_t* out,
    const s_classic_control_acceptance_case_def_t* def)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!def) return;
    s_copy_text(out->case_id, sizeof(out->case_id), def->case_id);
    s_copy_text(out->stage, sizeof(out->stage), def->stage);
    s_copy_text(out->package_kind, sizeof(out->package_kind), def->package_kind);
    s_copy_text(out->scenario, sizeof(out->scenario), def->scenario);
    s_copy_text(out->title, sizeof(out->title), def->title);
    s_copy_text(out->description, sizeof(out->description), def->description);
    s_copy_text(out->workflow_role, sizeof(out->workflow_role), def->workflow_role);
    s_copy_text(out->template_id, sizeof(out->template_id), def->template_id);
    s_copy_text(out->builder, sizeof(out->builder), def->builder);
    s_copy_text(out->asset_path, sizeof(out->asset_path), def->asset_path);
    s_copy_const_text_list(out->workflow_lanes,
                           &out->workflow_lane_count,
                           HALA_CONTROL_CLASSIC_TAG_MAX,
                           def->workflow_lanes,
                           def->workflow_lane_count);
    s_copy_const_text_list(out->gate_ids,
                           &out->gate_id_count,
                           HALA_CONTROL_CLASSIC_ENTRY_MAX,
                           def->gate_ids,
                           def->gate_id_count);
    out->public_case = def->public_case;
}

static int32_t s_const_text_lists_equal(const char* const* lhs,
                                        int32_t lhs_count,
                                        const char* const* rhs,
                                        int32_t rhs_count)
{
    int32_t index;
    if (lhs_count != rhs_count) {
        return 0;
    }
    for (index = 0; index < lhs_count; ++index) {
        if (!lhs[index] || !rhs[index] || strcmp(lhs[index], rhs[index]) != 0) {
            return 0;
        }
    }
    return 1;
}

static int32_t s_public_sample_package_matches_case(
    const s_classic_control_acceptance_case_def_t* case_def,
    const s_classic_control_public_sample_package_def_t* sample_def)
{
    if (!case_def || !sample_def) {
        return 0;
    }
    return strcmp(sample_def->sample_id, case_def->case_id) == 0 &&
           strcmp(sample_def->title, case_def->title) == 0 &&
           strcmp(sample_def->description, case_def->description) == 0 &&
           strcmp(sample_def->workflow_role, case_def->workflow_role) == 0 &&
           strcmp(sample_def->package_kind, case_def->package_kind) == 0 &&
           strcmp(sample_def->asset_path, case_def->asset_path) == 0 &&
           strcmp(sample_def->template_id, case_def->template_id) == 0 &&
           strcmp(sample_def->scenario, case_def->scenario) == 0 &&
           s_const_text_lists_equal(sample_def->required_objects,
                                    sample_def->required_object_count,
                                    s_classic_control_frozen_objects,
                                    HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                                        s_classic_control_frozen_objects)) &&
           s_const_text_lists_equal(
               sample_def->integration_targets,
               sample_def->integration_target_count,
               s_classic_control_whole_machine_entry_targets,
               HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                   s_classic_control_whole_machine_entry_targets));
}

static double s_acceptance_case_workflow_coverage_ratio(
    const s_classic_control_acceptance_case_def_t* def)
{
    int32_t covered = 0;
    int32_t index;
    if (!def || def->workflow_lane_count <= 0) {
        return 0.0;
    }
    for (index = 0; index < def->workflow_lane_count; ++index) {
        if (s_workflow_contract_def_by_id(def->workflow_lanes[index]) != NULL) {
            ++covered;
        }
    }
    return (double)covered / (double)def->workflow_lane_count;
}

static double s_acceptance_case_package_kind_match_ratio(
    const s_classic_control_acceptance_case_def_t* def)
{
    const s_classic_control_public_sample_package_def_t* sample_def;
    if (!def) {
        return 0.0;
    }
    if (!s_string_array_contains(s_classic_control_package_kinds,
                                 HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                                     s_classic_control_package_kinds),
                                 def->package_kind)) {
        return 0.0;
    }
    if (!def->public_case) {
        return 1.0;
    }
    sample_def = s_public_sample_package_def_by_id(def->case_id);
    return (sample_def && strcmp(sample_def->package_kind, def->package_kind) == 0) ? 1.0 : 0.0;
}

static int32_t s_acceptance_case_template_asset_ready(
    const s_classic_control_acceptance_case_def_t* def)
{
    const s_classic_control_template_asset_def_t* template_def;
    if (!def) {
        return 0;
    }
    template_def = s_template_asset_def_by_id(def->template_id);
    return template_def != NULL && s_frozen_asset_path_ready(template_def->asset_path);
}

static int32_t s_acceptance_case_frozen_asset_ready(
    const s_classic_control_acceptance_case_def_t* def)
{
    return def != NULL && s_frozen_asset_path_ready(def->asset_path);
}

static int32_t s_acceptance_case_public_sample_alignment(
    const s_classic_control_acceptance_case_def_t* def)
{
    const s_classic_control_public_sample_package_def_t* sample_def;
    if (!def) {
        return 0;
    }
    if (!def->public_case) {
        return 1;
    }
    sample_def = s_public_sample_package_def_by_id(def->case_id);
    return s_public_sample_package_matches_case(def, sample_def);
}

static double s_acceptance_case_report_metric_value(
    const hala_control_classic_acceptance_case_report_t* report,
    const char* metric_id)
{
    if (!report || !metric_id || !metric_id[0]) {
        return NAN;
    }
    if (strcmp(metric_id, "formal_object_linkage_ratio") == 0) {
        return report->baseline_case.functional_completeness;
    }
    if (strcmp(metric_id, "package_kind_coverage_ratio") == 0) {
        return report->package_kind_match_ratio;
    }
    if (strcmp(metric_id, "finite_frequency_response_ratio") == 0) {
        return report->baseline_case.numeric_stability;
    }
    if (strcmp(metric_id, "package_build_time_ms") == 0) {
        return report->baseline_case.build_time_ms;
    }
    return NAN;
}

static int32_t s_acceptance_metric_satisfies_gate(
    const s_classic_control_acceptance_gate_spec_def_t* gate_def,
    double actual)
{
    if (!gate_def || !isfinite(actual)) {
        return 0;
    }
    if (strcmp(gate_def->comparator, ">=") == 0) {
        return actual + 1e-12 >= gate_def->threshold;
    }
    if (strcmp(gate_def->comparator, "<=") == 0) {
        return actual <= gate_def->threshold + 1e-12;
    }
    return 0;
}

static hala_status_t s_build_acceptance_case_report(
    hala_control_classic_acceptance_case_report_t* out,
    const s_classic_control_acceptance_case_def_t* def)
{
    const s_classic_control_performance_baseline_case_def_t* baseline_def;
    int32_t gate_index;

    if (!out || !def) {
        return HALA_ERR_NULL_PTR;
    }

    memset(out, 0, sizeof(*out));
    baseline_def = s_performance_baseline_case_def_by_id(def->case_id);
    if (!baseline_def) {
        return HALA_ERR_STATE;
    }

    s_copy_acceptance_case(&out->case_record, def);
    s_copy_performance_baseline_case(&out->baseline_case, baseline_def);
    out->template_asset_ready = s_acceptance_case_template_asset_ready(def);
    out->frozen_asset_ready = s_acceptance_case_frozen_asset_ready(def);
    out->public_sample_alignment = s_acceptance_case_public_sample_alignment(def);
    out->workflow_coverage_ratio = s_acceptance_case_workflow_coverage_ratio(def);
    out->package_kind_match_ratio = s_acceptance_case_package_kind_match_ratio(def);
    out->passed = out->template_asset_ready &&
                  out->frozen_asset_ready &&
                  out->public_sample_alignment &&
                  out->workflow_coverage_ratio >= 1.0 &&
                  out->package_kind_match_ratio >= 1.0;

    for (gate_index = 0; gate_index < def->gate_id_count; ++gate_index) {
        const s_classic_control_acceptance_gate_spec_def_t* gate_def =
            s_acceptance_gate_spec_def_by_id(def->gate_ids[gate_index]);
        double actual;
        if (!gate_def) {
            return HALA_ERR_STATE;
        }
        actual = s_acceptance_case_report_metric_value(out, gate_def->metric_id);
        if (!s_acceptance_metric_satisfies_gate(gate_def, actual)) {
            if (out->failing_gate_count <
                HALA_CONTROL_CLASSIC_FOUNDATION_ACCEPTANCE_GATE_MAX) {
                s_copy_text(
                    out->failing_gate_ids[out->failing_gate_count],
                    sizeof(out->failing_gate_ids[out->failing_gate_count]),
                    gate_def->gate_id);
                ++out->failing_gate_count;
            }
            out->passed = 0;
        }
    }

    return HALA_OK;
}

static double s_acceptance_evaluation_metric_value(
    const hala_control_classic_acceptance_evaluation_t* evaluation,
    const char* metric_id)
{
    if (!evaluation || !metric_id || !metric_id[0]) {
        return NAN;
    }
    if (strcmp(metric_id, "formal_object_linkage_ratio") == 0) {
        return evaluation->minimum_functional_completeness;
    }
    if (strcmp(metric_id, "package_kind_coverage_ratio") == 0) {
        return evaluation->package_kind_coverage_ratio;
    }
    if (strcmp(metric_id, "finite_frequency_response_ratio") == 0) {
        return evaluation->minimum_numeric_stability;
    }
    if (strcmp(metric_id, "package_build_time_ms") == 0) {
        return evaluation->maximum_build_time_ms;
    }
    return NAN;
}

static void s_copy_stage_deliverable(
    hala_control_classic_stage_deliverable_t* out,
    const s_classic_control_stage_deliverable_def_t* def)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!def) return;
    s_copy_text(out->deliverable_id, sizeof(out->deliverable_id), def->deliverable_id);
    s_copy_text(out->category, sizeof(out->category), def->category);
    s_copy_text(out->asset_path, sizeof(out->asset_path), def->asset_path);
    s_copy_text(out->stage, sizeof(out->stage), def->stage);
    s_copy_text(out->commitment, sizeof(out->commitment), def->commitment);
    s_copy_const_text_list(out->audience,
                           &out->audience_count,
                           HALA_CONTROL_CLASSIC_TAG_MAX,
                           def->audience,
                           def->audience_count);
}

static void s_copy_capability_commitment(
    hala_control_classic_capability_commitment_t* out,
    const s_classic_control_capability_commitment_def_t* def)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!def) return;
    s_copy_text(out->capability_id, sizeof(out->capability_id), def->capability_id);
    s_copy_text(out->display_name, sizeof(out->display_name), def->display_name);
    s_copy_const_text_list(out->covered_capabilities,
                           &out->covered_capability_count,
                           HALA_CONTROL_CLASSIC_ENTRY_MAX,
                           def->covered_capabilities,
                           def->covered_capability_count);
    s_copy_text(out->commitment, sizeof(out->commitment), def->commitment);
    s_copy_text(out->current_stage, sizeof(out->current_stage), def->current_stage);
    s_copy_text(out->mainline_decision_stage,
                sizeof(out->mainline_decision_stage),
                def->mainline_decision_stage);
    s_copy_text(out->disposition, sizeof(out->disposition), def->disposition);
    s_copy_const_text_list(out->served_workflows,
                           &out->served_workflow_count,
                           HALA_CONTROL_CLASSIC_TAG_MAX,
                           def->served_workflows,
                           def->served_workflow_count);
    s_copy_const_note_list(out->evidence_assets,
                           &out->evidence_asset_count,
                           HALA_CONTROL_CLASSIC_REFERENCE_MAX,
                           def->evidence_assets,
                           def->evidence_asset_count);
    s_copy_const_text_list(out->integration_targets,
                           &out->integration_target_count,
                           HALA_CONTROL_CLASSIC_ENTRY_MAX,
                           def->integration_targets,
                           def->integration_target_count);
    s_copy_text(out->summary, sizeof(out->summary), def->summary);
}

static void s_copy_relationship_contract(
    hala_control_classic_relationship_contract_t* out,
    const s_classic_control_relationship_contract_def_t* def)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!def) return;
    s_copy_text(out->relationship_id, sizeof(out->relationship_id), def->relationship_id);
    s_copy_text(out->counterpart_id, sizeof(out->counterpart_id), def->counterpart_id);
    s_copy_text(out->relationship_type, sizeof(out->relationship_type),
                def->relationship_type);
    s_copy_text(out->summary, sizeof(out->summary), def->summary);
    s_copy_const_note_list(out->evidence_assets,
                           &out->evidence_asset_count,
                           HALA_CONTROL_CLASSIC_REFERENCE_MAX,
                           def->evidence_assets,
                           def->evidence_asset_count);
}

static void s_copy_delivery_checklist_item(
    hala_control_classic_delivery_checklist_item_t* out,
    const s_classic_control_delivery_checklist_item_def_t* def)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!def) return;
    s_copy_text(out->delivery_id, sizeof(out->delivery_id), def->delivery_id);
    s_copy_text(out->category, sizeof(out->category), def->category);
    s_copy_text(out->commitment, sizeof(out->commitment), def->commitment);
    s_copy_const_note_list(out->asset_paths,
                           &out->asset_path_count,
                           HALA_CONTROL_CLASSIC_REFERENCE_MAX,
                           def->asset_paths,
                           def->asset_path_count);
    s_copy_const_text_list(out->acceptance_gates,
                           &out->acceptance_gate_count,
                           HALA_CONTROL_CLASSIC_ENTRY_MAX,
                           def->acceptance_gates,
                           def->acceptance_gate_count);
    out->ready = def->ready;
    s_copy_text(out->summary, sizeof(out->summary), def->summary);
}

static void s_copy_user_role_profile(
    hala_control_classic_user_role_profile_t* out,
    const s_classic_control_user_role_profile_def_t* def)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!def) return;
    s_copy_text(out->role_id, sizeof(out->role_id), def->role_id);
    s_copy_text(out->display_name, sizeof(out->display_name), def->display_name);
    s_copy_text(out->working_mode, sizeof(out->working_mode), def->working_mode);
    s_copy_const_text_list(out->served_workflows,
                           &out->served_workflow_count,
                           HALA_CONTROL_CLASSIC_TAG_MAX,
                           def->served_workflows,
                           def->served_workflow_count);
    s_copy_const_text_list(out->required_capabilities,
                           &out->required_capability_count,
                           HALA_CONTROL_CLASSIC_ENTRY_MAX,
                           def->required_capabilities,
                           def->required_capability_count);
    s_copy_const_note_list(out->evidence_assets,
                           &out->evidence_asset_count,
                           HALA_CONTROL_CLASSIC_REFERENCE_MAX,
                           def->evidence_assets,
                           def->evidence_asset_count);
    s_copy_text(out->summary, sizeof(out->summary), def->summary);
}

static void s_copy_external_bridge_policy(
    hala_control_classic_external_bridge_policy_t* out,
    const s_classic_control_external_bridge_policy_def_t* def)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!def) return;
    s_copy_text(out->temporary_bridge_scope,
                sizeof(out->temporary_bridge_scope),
                def->temporary_bridge_scope);
    s_copy_text(out->replacement_plan, sizeof(out->replacement_plan),
                def->replacement_plan);
    s_copy_text(out->exit_condition, sizeof(out->exit_condition), def->exit_condition);
}

static void s_copy_external_bridge(
    hala_control_classic_external_bridge_t* out,
    const s_classic_control_external_bridge_def_t* def)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!def) return;
    s_copy_text(out->bridge_id, sizeof(out->bridge_id), def->bridge_id);
    s_copy_text(out->upstream, sizeof(out->upstream), def->upstream);
    s_copy_text(out->scope, sizeof(out->scope), def->scope);
    s_copy_text(out->commitment, sizeof(out->commitment), def->commitment);
    s_copy_text(out->replacement_plan, sizeof(out->replacement_plan),
                def->replacement_plan);
    s_copy_text(out->exit_condition, sizeof(out->exit_condition), def->exit_condition);
}

static void s_copy_promotion_rule(
    hala_control_classic_promotion_rule_t* out,
    const s_classic_control_promotion_rule_def_t* def)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!def) return;
    s_copy_text(out->capability_id, sizeof(out->capability_id), def->capability_id);
    s_copy_text(out->current_commitment, sizeof(out->current_commitment),
                def->current_commitment);
    s_copy_text(out->target_commitment, sizeof(out->target_commitment),
                def->target_commitment);
    s_copy_text(out->target_stage, sizeof(out->target_stage), def->target_stage);
    s_copy_text(out->condition, sizeof(out->condition), def->condition);
}

static int32_t s_target_stage_matches(const char* value, const char* filter)
{
    return !filter || !filter[0] || (value && strcmp(value, filter) == 0);
}

static void s_copy_promotion_status_base(
    hala_control_classic_capability_promotion_status_t* out,
    const s_classic_control_promotion_rule_def_t* def)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!def) return;
    s_copy_text(out->capability_id, sizeof(out->capability_id), def->capability_id);
    s_copy_text(out->current_commitment, sizeof(out->current_commitment),
                def->current_commitment);
    s_copy_text(out->target_commitment, sizeof(out->target_commitment),
                def->target_commitment);
    s_copy_text(out->target_stage, sizeof(out->target_stage), def->target_stage);
    s_copy_text(out->condition, sizeof(out->condition), def->condition);
}

static int32_t s_validate_formal_owner_tags(const char* owner,
                                            const char tags[][HALA_CONTROL_CLASSIC_TEXT_MAX],
                                            int32_t count,
                                            const char** detail_text)
{
    int32_t index;
    const s_classic_control_formal_tag_set_t* owner_tags = s_formal_tag_set(owner);
    if (!owner_tags) {
        if (detail_text) *detail_text = owner;
        return 0;
    }
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_diagnostic_shared_tags);
         ++index) {
        const char* required_tag = s_classic_control_diagnostic_shared_tags[index];
        if (!s_text_list_contains(tags, count, required_tag)) {
            if (detail_text) *detail_text = required_tag;
            return 0;
        }
    }
    for (index = 0; index < count; ++index) {
        const char* tag = tags[index];
        if (!s_string_array_contains(s_classic_control_diagnostic_shared_tags,
                                     HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_diagnostic_shared_tags),
                                     tag) &&
            !s_string_array_contains(owner_tags->tags, owner_tags->tag_count, tag)) {
            if (detail_text) *detail_text = tag;
            return 0;
        }
    }
    return 1;
}

static int32_t s_acceptance_notes_within_contract(
    const hala_control_classic_acceptance_gate_t* acceptance_gate,
    const char** detail_text)
{
    int32_t index;
    if (!acceptance_gate) {
        if (detail_text) *detail_text = "acceptance_gate";
        return 0;
    }
    for (index = 0; index < acceptance_gate->note_count; ++index) {
        if (!s_string_array_contains(
                s_classic_control_diagnostic_acceptance_notes,
                HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_diagnostic_acceptance_notes),
                acceptance_gate->notes[index])) {
            if (detail_text) *detail_text = acceptance_gate->notes[index];
            return 0;
        }
    }
    return 1;
}

static const hala_control_classic_entry_route_t* s_workspace_route_by_target(
    const hala_control_classic_workspace_entry_t* entry,
    const char* target)
{
    int32_t index;
    if (!entry || !target) return NULL;
    for (index = 0; index < entry->route_count; ++index) {
        if (strcmp(entry->routes[index].entry_target, target) == 0) {
            return &entry->routes[index];
        }
    }
    return NULL;
}

static int32_t s_workspace_route_matches_contract(
    const hala_control_classic_entry_route_t* route)
{
    int32_t object_index;
    const s_classic_control_workspace_route_contract_def_t* route_def;
    if (!route) return 0;
    route_def = s_workspace_route_contract_def_by_target(route->entry_target);
    if (!route_def) return 0;
    if (strcmp(route->route_id, route_def->route_id) != 0 ||
        strcmp(route->entry_target, route_def->target) != 0 ||
        strcmp(route->project_family, route_def->project_family) != 0 ||
        strcmp(route->scheduler_lane, route_def->scheduler_lane) != 0 ||
        route->required_object_count != route_def->required_object_count ||
        !s_string_array_contains(route_def->package_kinds,
                                 route_def->package_kind_count,
                                 route->package_kind)) {
        return 0;
    }
    for (object_index = 0; object_index < route_def->required_object_count; ++object_index) {
        if (!s_route_has_required_object(route, route_def->required_objects[object_index])) {
            return 0;
        }
    }
    return s_text_list_contains(route->diagnostic_tags,
                                route->diagnostic_tag_count,
                                s_entry_route_tag(route->target)) &&
           s_text_list_contains(route->diagnostic_tags,
                                route->diagnostic_tag_count,
                                "frozen_package_route_bound");
}

static int32_t s_reuse_point_definition_ready(
    const s_classic_control_reuse_point_def_t* def)
{
    int32_t index;
    if (!def ||
        !def->reuse_id || !def->reuse_id[0] ||
        !def->foundation_owner || !def->foundation_owner[0] ||
        !def->foundation_asset || !def->foundation_asset[0] ||
        !def->reuse_kind || !def->reuse_kind[0] ||
        !def->purpose || !def->purpose[0] ||
        !def->writeback_target || !def->writeback_target[0] ||
        !def->commitment || strcmp(def->commitment, "public_freeze") != 0 ||
        def->required_object_count <= 0 ||
        def->workflow_lane_count <= 0 ||
        def->diagnostic_tag_count <= 0) {
        return 0;
    }
    if (!s_string_array_contains(
            s_classic_control_foundation_backflow_targets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_foundation_backflow_targets),
            def->writeback_target)) {
        return 0;
    }
    for (index = 0; index < def->required_object_count; ++index) {
        if (!s_string_array_contains(
                s_classic_control_frozen_objects,
                HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_frozen_objects),
                def->required_objects[index])) {
            return 0;
        }
    }
    for (index = 0; index < def->workflow_lane_count; ++index) {
        if (!s_string_array_contains(
                s_classic_control_workflow_lanes,
                HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_lanes),
                def->workflow_lanes[index])) {
            return 0;
        }
    }
    for (index = 0; index < def->diagnostic_tag_count; ++index) {
        if (!s_string_array_contains(
                s_classic_control_diagnostic_shared_tags,
                HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_diagnostic_shared_tags),
                def->diagnostic_tags[index])) {
            return 0;
        }
    }
    return 1;
}

static int32_t s_formal_object_definition_ready(
    const s_classic_control_formal_object_def_t* def)
{
    int32_t index;
    if (!def ||
        !def->object_id || !def->object_id[0] ||
        !def->display_name || !def->display_name[0] ||
        !def->asset_path || !def->asset_path[0] ||
        !def->commitment || strcmp(def->commitment, "public_freeze") != 0 ||
        def->required_workflow_count <= 0 ||
        def->integration_target_count <= 0 ||
        !s_string_array_contains(
            s_classic_control_frozen_objects,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_frozen_objects),
            def->object_id)) {
        return 0;
    }
    for (index = 0; index < def->required_workflow_count; ++index) {
        if (!s_string_array_contains(
                s_classic_control_workflow_lanes,
                HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_lanes),
                def->required_by_workflows[index])) {
            return 0;
        }
    }
    for (index = 0; index < def->integration_target_count; ++index) {
        if (!s_string_array_contains(
                s_classic_control_whole_machine_entry_targets,
                HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                    s_classic_control_whole_machine_entry_targets),
                def->integration_targets[index])) {
            return 0;
        }
    }
    return 1;
}

static int32_t s_formal_asset_pack_definition_ready(
    const s_classic_control_formal_asset_pack_def_t* def)
{
    int32_t index;
    if (!def ||
        !def->pack_id || !def->pack_id[0] ||
        !def->display_name || !def->display_name[0] ||
        !def->asset_path || !def->asset_path[0] ||
        !def->commitment || strcmp(def->commitment, "public_freeze") != 0 ||
        def->required_workflow_count <= 0 ||
        def->integration_target_count <= 0 ||
        !s_string_array_contains(
            s_classic_control_package_kinds,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_package_kinds),
            def->pack_id)) {
        return 0;
    }
    for (index = 0; index < def->required_workflow_count; ++index) {
        if (!s_string_array_contains(
                s_classic_control_workflow_lanes,
                HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_lanes),
                def->required_by_workflows[index])) {
            return 0;
        }
    }
    for (index = 0; index < def->integration_target_count; ++index) {
        if (!s_string_array_contains(
                s_classic_control_whole_machine_entry_targets,
                HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                    s_classic_control_whole_machine_entry_targets),
                def->integration_targets[index])) {
            return 0;
        }
    }
    return 1;
}

static int32_t s_template_asset_definition_ready(
    const s_classic_control_template_asset_def_t* def)
{
    return def &&
           def->template_id && def->template_id[0] &&
           def->scenario && def->scenario[0] &&
           def->workflow_id && def->workflow_id[0] &&
           s_frozen_asset_path_ready(def->asset_path) &&
           def->commitment && strcmp(def->commitment, "public_freeze") == 0 &&
           def->reference_profile &&
           s_string_array_contains(s_classic_control_reference_profiles,
                                   HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                                       s_classic_control_reference_profiles),
                                   def->reference_profile) &&
           def->builder && def->builder[0] &&
           s_string_array_contains(s_classic_control_workflow_lanes,
                                   HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                                       s_classic_control_workflow_lanes),
                                   def->workflow_id);
}

static int32_t s_public_sample_package_definition_ready(
    const s_classic_control_public_sample_package_def_t* def)
{
    int32_t index;
    const s_classic_control_template_asset_def_t* template_def;
    if (!def ||
        !def->sample_id || !def->sample_id[0] ||
        !def->title || !def->title[0] ||
        !def->description || !def->description[0] ||
        !def->workflow_role || !def->workflow_role[0] ||
        !def->package_kind ||
        strcmp(def->package_kind, "bench_regression_sample_package") != 0 ||
        !s_frozen_asset_path_ready(def->asset_path) ||
        !def->template_id || !def->template_id[0] ||
        !def->scenario || !def->scenario[0] ||
        def->required_object_count != HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                                          s_classic_control_frozen_objects) ||
        def->integration_target_count != HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                                             s_classic_control_whole_machine_entry_targets)) {
        return 0;
    }
    template_def = s_template_asset_def_by_id(def->template_id);
    if (!template_def || strcmp(template_def->scenario, def->scenario) != 0) {
        return 0;
    }
    for (index = 0; index < def->required_object_count; ++index) {
        if (strcmp(def->required_objects[index], s_classic_control_frozen_objects[index]) != 0) {
            return 0;
        }
    }
    for (index = 0; index < def->integration_target_count; ++index) {
        if (strcmp(def->integration_targets[index],
                   s_classic_control_whole_machine_entry_targets[index]) != 0) {
            return 0;
        }
    }
    return 1;
}

static int32_t s_performance_baseline_case_definition_ready(
    const s_classic_control_performance_baseline_case_def_t* def)
{
    return def &&
           def->case_id && def->case_id[0] &&
           def->package_id && def->package_id[0] &&
           isfinite(def->build_time_ms) &&
           def->build_time_ms >= 0.0 &&
           def->build_time_ms <= HALA_CONTROL_CLASSIC_DEFAULT_MAX_BUILD_TIME_MS &&
           isfinite(def->functional_completeness) &&
           def->functional_completeness >= 0.0 &&
           def->functional_completeness <= 1.0 &&
           isfinite(def->numeric_stability) &&
           def->numeric_stability >= 0.0 &&
           def->numeric_stability <= 1.0 &&
           def->frequency_points >= HALA_CONTROL_CLASSIC_DEFAULT_MIN_FREQUENCY_POINTS;
}

static int32_t s_workspace_route_contract_definition_ready(
    const s_classic_control_workspace_route_contract_def_t* def)
{
    int32_t index;
    if (!def ||
        !def->route_id || !def->route_id[0] ||
        !def->display_name || !def->display_name[0] ||
        !def->target || !def->target[0] ||
        !def->commitment || strcmp(def->commitment, "public_freeze") != 0 ||
        !def->project_family || strcmp(def->project_family, "hala_control") != 0 ||
        !def->scheduler_lane ||
        strcmp(def->scheduler_lane, "hala.control.classic.foundation") != 0 ||
        def->package_kind_count != HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                                       s_classic_control_package_kinds) ||
        def->required_object_count != HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                                          s_classic_control_frozen_objects) ||
        !def->public_route ||
        !s_string_array_contains(
            s_classic_control_whole_machine_entry_targets,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                s_classic_control_whole_machine_entry_targets),
            def->target)) {
        return 0;
    }
    for (index = 0; index < def->package_kind_count; ++index) {
        if (strcmp(def->package_kinds[index], s_classic_control_package_kinds[index]) != 0) {
            return 0;
        }
    }
    for (index = 0; index < def->required_object_count; ++index) {
        if (strcmp(def->required_objects[index], s_classic_control_frozen_objects[index]) != 0) {
            return 0;
        }
    }
    {
        const s_classic_control_diagnostic_route_def_t* route_def =
            s_diagnostic_route_def_by_target(def->target);
        return route_def != NULL && strcmp(route_def->route_id, def->route_id) == 0;
    }
}

static int32_t s_workflow_contract_definition_ready(
    const s_classic_control_workflow_contract_def_t* def)
{
    int32_t index;
    if (!def ||
        !def->workflow_id || !def->workflow_id[0] ||
        !def->display_name || !def->display_name[0] ||
        !def->commitment || strcmp(def->commitment, "public_freeze") != 0 ||
        def->required_object_count <= 0 ||
        def->output_count <= 0 ||
        !s_string_array_contains(
            s_classic_control_workflow_lanes,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_lanes),
            def->workflow_id)) {
        return 0;
    }
    for (index = 0; index < def->required_object_count; ++index) {
        if (!s_string_array_contains(
                s_classic_control_frozen_objects,
                HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_frozen_objects),
                def->required_objects[index])) {
            return 0;
        }
    }
    for (index = 0; index < def->output_count; ++index) {
        if (!s_string_array_contains(
                s_classic_control_package_kinds,
                HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_package_kinds),
                def->outputs[index])) {
            return 0;
        }
    }
    return 1;
}

static int32_t s_acceptance_gate_spec_definition_ready(
    const s_classic_control_acceptance_gate_spec_def_t* def)
{
    int32_t index;
    int32_t public_gate_expected;
    if (!def ||
        !def->gate_id || !def->gate_id[0] ||
        !def->dimension || !def->dimension[0] ||
        !def->metric_id || !def->metric_id[0] ||
        !def->comparator || !def->comparator[0] ||
        !def->unit || !def->unit[0] ||
        !isfinite(def->threshold) ||
        def->evidence_asset_count <= 0 ||
        (def->public_gate != 0 && def->public_gate != 1)) {
        return 0;
    }
    if ((strcmp(def->dimension, "functional_completeness") != 0 &&
         strcmp(def->dimension, "numeric_stability") != 0 &&
         strcmp(def->dimension, "performance_ceiling") != 0) ||
        (strcmp(def->metric_id, "formal_object_linkage_ratio") != 0 &&
         strcmp(def->metric_id, "package_kind_coverage_ratio") != 0 &&
         strcmp(def->metric_id, "finite_frequency_response_ratio") != 0 &&
         strcmp(def->metric_id, "package_build_time_ms") != 0) ||
        (strcmp(def->comparator, ">=") != 0 &&
         strcmp(def->comparator, "<=") != 0)) {
        return 0;
    }
    public_gate_expected =
        strcmp(def->gate_id, "classic_control_package_path_gate") != 0;
    if (def->public_gate != public_gate_expected) {
        return 0;
    }
    for (index = 0; index < def->evidence_asset_count; ++index) {
        if (!def->evidence_assets[index] || !def->evidence_assets[index][0]) {
            return 0;
        }
    }
    return 1;
}

static int32_t s_acceptance_case_definition_ready(
    const s_classic_control_acceptance_case_def_t* def)
{
    int32_t index;
    const s_classic_control_template_asset_def_t* template_def;
    const s_classic_control_public_sample_package_def_t* sample_def;
    const s_classic_control_performance_baseline_case_def_t* baseline_def;
    if (!def ||
        !def->case_id || !def->case_id[0] ||
        !def->stage || strcmp(def->stage, "foundation_freeze") != 0 ||
        !def->package_kind || !def->package_kind[0] ||
        !def->scenario || !def->scenario[0] ||
        !def->title || !def->title[0] ||
        !def->description || !def->description[0] ||
        !def->workflow_role || !def->workflow_role[0] ||
        !def->template_id || !def->template_id[0] ||
        !def->builder || !def->builder[0] ||
        !s_frozen_asset_path_ready(def->asset_path) ||
        def->workflow_lane_count <= 0 ||
        def->gate_id_count <= 0 ||
        (def->public_case != 0 && def->public_case != 1) ||
        !s_string_array_contains(
            s_classic_control_package_kinds,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_package_kinds),
            def->package_kind)) {
        return 0;
    }
    template_def = s_template_asset_def_by_id(def->template_id);
    baseline_def = s_performance_baseline_case_def_by_id(def->case_id);
    if (!template_def || !baseline_def) {
        return 0;
    }
    for (index = 0; index < def->workflow_lane_count; ++index) {
        if (!s_string_array_contains(
                s_classic_control_workflow_lanes,
                HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_lanes),
                def->workflow_lanes[index])) {
            return 0;
        }
    }
    for (index = 0; index < def->gate_id_count; ++index) {
        if (!s_acceptance_gate_spec_def_by_id(def->gate_ids[index])) {
            return 0;
        }
    }
    sample_def = s_public_sample_package_def_by_id(def->case_id);
    if (def->public_case) {
        if (!sample_def ||
            strcmp(sample_def->title, def->title) != 0 ||
            strcmp(sample_def->description, def->description) != 0 ||
            strcmp(sample_def->workflow_role, def->workflow_role) != 0 ||
            strcmp(sample_def->package_kind, def->package_kind) != 0 ||
            strcmp(sample_def->asset_path, def->asset_path) != 0 ||
            strcmp(sample_def->template_id, def->template_id) != 0 ||
            strcmp(sample_def->scenario, def->scenario) != 0) {
            return 0;
        }
    }
    return 1;
}

static int32_t s_stage_deliverable_definition_ready(
    const s_classic_control_stage_deliverable_def_t* def)
{
    int32_t index;
    if (!def ||
        !def->deliverable_id || !def->deliverable_id[0] ||
        !def->category || !def->category[0] ||
        !s_stage_deliverable_asset_ready(def->asset_path) ||
        !def->stage || strcmp(def->stage, "foundation_freeze") != 0 ||
        !def->commitment || strcmp(def->commitment, "public_freeze") != 0 ||
        def->audience_count <= 0 ||
        !s_string_array_contains(
            s_classic_control_delivery_categories,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_delivery_categories),
            def->category)) {
        return 0;
    }
    for (index = 0; index < def->audience_count; ++index) {
        if (!s_string_array_contains(
                s_classic_control_user_role_ids,
                HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_user_role_ids),
                def->audience[index])) {
            return 0;
        }
    }
    return 1;
}

static int32_t s_commitment_level_valid(const char* value)
{
    return value &&
           s_string_array_contains(s_classic_control_commitment_levels,
                                   HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                                       s_classic_control_commitment_levels),
                                   value);
}

static int32_t s_stage_name_valid(const char* value)
{
    return value &&
           s_string_array_contains(s_classic_control_stage_names,
                                   HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                                       s_classic_control_stage_names),
                                   value);
}

static int32_t s_capability_disposition_valid(const char* value)
{
    return value &&
           s_string_array_contains(s_classic_control_capability_dispositions,
                                   HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                                       s_classic_control_capability_dispositions),
                                   value);
}

static int32_t s_relationship_type_valid(const char* value)
{
    return value &&
           s_string_array_contains(s_classic_control_relationship_types,
                                   HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                                       s_classic_control_relationship_types),
                                   value);
}

static int32_t s_capability_name_known(const char* capability_name)
{
    return capability_name &&
           (s_string_array_contains(
                s_classic_control_public_capabilities,
                HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_public_capabilities),
                capability_name) ||
            s_string_array_contains(
                s_classic_control_internal_validation_capabilities,
                HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                    s_classic_control_internal_validation_capabilities),
                capability_name));
}

static int32_t s_formal_object_asset_path_known(const char* asset_path)
{
    int32_t index;
    if (!asset_path || !asset_path[0]) {
        return 0;
    }
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_formal_objects);
         ++index) {
        if (strcmp(s_classic_control_formal_objects[index].asset_path, asset_path) == 0) {
            return 1;
        }
    }
    return 0;
}

static int32_t s_foundation_evidence_asset_ready(const char* asset_path)
{
    return asset_path && asset_path[0] &&
           (s_stage_deliverable_asset_ready(asset_path) ||
            s_formal_object_asset_path_known(asset_path) ||
            s_string_array_contains(
                s_classic_control_foundation_backflow_targets,
                HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                    s_classic_control_foundation_backflow_targets),
                asset_path));
}

static int32_t s_shared_foundation_owner_known(const char* foundation_owner)
{
    int32_t index;
    if (!foundation_owner || !foundation_owner[0]) {
        return 0;
    }
    for (index = 0; index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_reuse_points);
         ++index) {
        if (strcmp(s_classic_control_reuse_points[index].foundation_owner,
                   foundation_owner) == 0) {
            return 1;
        }
    }
    return 0;
}

static int32_t s_capability_commitment_definition_ready(
    const s_classic_control_capability_commitment_def_t* def)
{
    int32_t index;
    if (!def ||
        !def->capability_id || !def->capability_id[0] ||
        !def->display_name || !def->display_name[0] ||
        !def->summary || !def->summary[0] ||
        def->covered_capability_count <= 0 ||
        def->served_workflow_count <= 0 ||
        def->evidence_asset_count <= 0 ||
        !s_commitment_level_valid(def->commitment) ||
        !s_stage_name_valid(def->current_stage) ||
        !s_stage_name_valid(def->mainline_decision_stage) ||
        !s_capability_disposition_valid(def->disposition)) {
        return 0;
    }
    if ((strcmp(def->disposition, "internal_validation_only") == 0 &&
         (strcmp(def->commitment, "internal_validation") != 0 ||
          def->integration_target_count != 0)) ||
        (strcmp(def->disposition, "internal_validation_only") != 0 &&
         strcmp(def->commitment, "public_freeze") != 0)) {
        return 0;
    }
    for (index = 0; index < def->covered_capability_count; ++index) {
        if (!s_capability_name_known(def->covered_capabilities[index])) {
            return 0;
        }
    }
    for (index = 0; index < def->served_workflow_count; ++index) {
        if (!s_string_array_contains(
                s_classic_control_workflow_lanes,
                HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_lanes),
                def->served_workflows[index])) {
            return 0;
        }
    }
    for (index = 0; index < def->evidence_asset_count; ++index) {
        if (!s_foundation_evidence_asset_ready(def->evidence_assets[index])) {
            return 0;
        }
    }
    for (index = 0; index < def->integration_target_count; ++index) {
        if (!s_string_array_contains(
                s_classic_control_capability_commitment_integration_targets,
                HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                    s_classic_control_capability_commitment_integration_targets),
                def->integration_targets[index])) {
            return 0;
        }
    }
    return 1;
}

static int32_t s_relationship_contract_definition_ready(
    const s_classic_control_relationship_contract_def_t* def)
{
    int32_t index;
    if (!def ||
        !def->relationship_id || !def->relationship_id[0] ||
        !def->counterpart_id || !def->counterpart_id[0] ||
        !def->summary || !def->summary[0] ||
        def->evidence_asset_count <= 0 ||
        !s_relationship_type_valid(def->relationship_type)) {
        return 0;
    }
    if ((strcmp(def->relationship_type, "workflow_service") == 0 &&
         !s_string_array_contains(
             s_classic_control_workflow_lanes,
             HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_lanes),
             def->counterpart_id)) ||
        (strcmp(def->relationship_type, "shared_foundation_dependency") == 0 &&
         !s_shared_foundation_owner_known(def->counterpart_id)) ||
        (strcmp(def->relationship_type, "whole_machine_integration") == 0 &&
         strcmp(def->counterpart_id, "whole_machine_shell_scheduler_project_space") != 0)) {
        return 0;
    }
    for (index = 0; index < def->evidence_asset_count; ++index) {
        if (!s_foundation_evidence_asset_ready(def->evidence_assets[index])) {
            return 0;
        }
    }
    return 1;
}

static int32_t s_delivery_checklist_item_definition_ready(
    const s_classic_control_delivery_checklist_item_def_t* def)
{
    int32_t index;
    if (!def ||
        !def->delivery_id || !def->delivery_id[0] ||
        !def->summary || !def->summary[0] ||
        def->asset_path_count <= 0 ||
        (def->ready != 0 && def->ready != 1) ||
        !s_string_array_contains(
            s_classic_control_delivery_categories,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_delivery_categories),
            def->category) ||
        strcmp(def->commitment, "public_freeze") != 0) {
        return 0;
    }
    for (index = 0; index < def->asset_path_count; ++index) {
        if (!s_stage_deliverable_asset_ready(def->asset_paths[index])) {
            return 0;
        }
    }
    for (index = 0; index < def->acceptance_gate_count; ++index) {
        if (!s_acceptance_gate_spec_def_by_id(def->acceptance_gates[index])) {
            return 0;
        }
    }
    return 1;
}

static int32_t s_user_role_profile_definition_ready(
    const s_classic_control_user_role_profile_def_t* def)
{
    int32_t index;
    if (!def ||
        !def->role_id || !def->role_id[0] ||
        !def->display_name || !def->display_name[0] ||
        !def->working_mode || !def->working_mode[0] ||
        !def->summary || !def->summary[0] ||
        def->served_workflow_count <= 0 ||
        def->required_capability_count <= 0 ||
        def->evidence_asset_count <= 0 ||
        !s_string_array_contains(
            s_classic_control_user_role_ids,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_user_role_ids),
            def->role_id)) {
        return 0;
    }
    for (index = 0; index < def->served_workflow_count; ++index) {
        if (!s_string_array_contains(
                s_classic_control_workflow_lanes,
                HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_lanes),
                def->served_workflows[index])) {
            return 0;
        }
    }
    for (index = 0; index < def->required_capability_count; ++index) {
        if (!s_capability_name_known(def->required_capabilities[index])) {
            return 0;
        }
    }
    for (index = 0; index < def->evidence_asset_count; ++index) {
        if (!s_foundation_evidence_asset_ready(def->evidence_assets[index])) {
            return 0;
        }
    }
    return 1;
}

static int32_t s_external_bridge_policy_ready(void)
{
    return s_classic_control_external_bridge_policy.temporary_bridge_scope &&
           s_classic_control_external_bridge_policy.temporary_bridge_scope[0] &&
           s_classic_control_external_bridge_policy.replacement_plan &&
           s_classic_control_external_bridge_policy.replacement_plan[0] &&
           s_classic_control_external_bridge_policy.exit_condition &&
           s_classic_control_external_bridge_policy.exit_condition[0];
}

static int32_t s_external_bridge_definition_ready(
    const s_classic_control_external_bridge_def_t* def)
{
    return def &&
           def->bridge_id && def->bridge_id[0] &&
           def->upstream && def->upstream[0] &&
           def->scope && def->scope[0] &&
           def->replacement_plan && def->replacement_plan[0] &&
           def->exit_condition && def->exit_condition[0] &&
           s_commitment_level_valid(def->commitment) &&
           strcmp(def->commitment, "internal_validation") == 0;
}

static int32_t s_promotion_rule_definition_ready(
    const s_classic_control_promotion_rule_def_t* def)
{
    return def &&
           def->capability_id && def->capability_id[0] &&
           def->condition && def->condition[0] &&
           s_capability_name_known(def->capability_id) &&
           s_commitment_level_valid(def->current_commitment) &&
           s_commitment_level_valid(def->target_commitment) &&
           s_stage_name_valid(def->target_stage) &&
           strcmp(def->current_commitment, def->target_commitment) != 0 &&
           strcmp(def->target_commitment, "mainline_ready") == 0;
}

static int32_t s_first_usable_delivery_category_present(const char* category)
{
    int32_t index;
    if (!category || !category[0]) {
        return 0;
    }
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_delivery_checklist_items);
         ++index) {
        const s_classic_control_delivery_checklist_item_def_t* def =
            &s_classic_control_delivery_checklist_items[index];
        if (def->ready && strcmp(def->category, category) == 0) {
            return 1;
        }
    }
    return 0;
}

static int32_t s_first_usable_promotion_rule_candidate(
    const s_classic_control_promotion_rule_def_t* def)
{
    return def && def->capability_id && def->capability_id[0] &&
           def->target_commitment &&
           strcmp(def->target_commitment, "mainline_ready") == 0 &&
           def->target_stage &&
           strcmp(def->target_stage, "first_usable_capability") == 0;
}

static int32_t s_first_usable_external_bridge_blocking(
    const s_classic_control_external_bridge_def_t* def)
{
    return def && def->bridge_id && def->bridge_id[0] && def->replacement_plan &&
           strstr(def->replacement_plan, "first_usable_capability") != NULL;
}

static int32_t s_foundation_static_metadata_ready(void)
{
    int32_t index;
    if (strcmp(HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_ID,
               "P15-CLASSIC-CONTROL-FOUNDATION-001") != 0 ||
        strcmp(HALA_CONTROL_CLASSIC_FOUNDATION_VERSION_SEMANTICS,
               "classic_control.foundation.v1") != 0 ||
        !s_frozen_asset_path_ready(HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_FILE_ASSET) ||
        !s_frozen_asset_path_ready(HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ASSET_PATH) ||
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_formal_objects) !=
            HALA_CONTROL_CLASSIC_FOUNDATION_FORMAL_OBJECT_MAX ||
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_formal_asset_packs) !=
            HALA_CONTROL_CLASSIC_FOUNDATION_FORMAL_ASSET_PACK_MAX ||
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_public_capabilities) >
            HALA_CONTROL_CLASSIC_FOUNDATION_PUBLIC_CAPABILITY_MAX ||
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(
            s_classic_control_internal_validation_capabilities) >
            HALA_CONTROL_CLASSIC_FOUNDATION_INTERNAL_CAPABILITY_MAX ||
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_reference_profiles) >
            HALA_CONTROL_CLASSIC_FOUNDATION_REFERENCE_PROFILE_MAX ||
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_foundation_backflow_targets) >
            HALA_CONTROL_CLASSIC_FOUNDATION_BACKFLOW_TARGET_MAX ||
        !s_external_bridge_policy_ready() ||
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_external_bridges) <= 0 ||
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_promotion_rules) <= 0) {
        return 0;
    }
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_formal_objects);
         ++index) {
        if (!s_formal_object_definition_ready(&s_classic_control_formal_objects[index])) {
            return 0;
        }
    }
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_formal_asset_packs);
         ++index) {
        if (!s_formal_asset_pack_definition_ready(
                &s_classic_control_formal_asset_packs[index])) {
            return 0;
        }
    }
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                          s_classic_control_workspace_route_contracts);
         ++index) {
        if (!s_workspace_route_contract_definition_ready(
                &s_classic_control_workspace_route_contracts[index])) {
            return 0;
        }
    }
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_contracts);
         ++index) {
        if (!s_workflow_contract_definition_ready(
                &s_classic_control_workflow_contracts[index])) {
            return 0;
        }
    }
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_acceptance_gate_specs);
         ++index) {
        if (!s_acceptance_gate_spec_definition_ready(
                &s_classic_control_acceptance_gate_specs[index])) {
            return 0;
        }
    }
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_acceptance_cases);
         ++index) {
        if (!s_acceptance_case_definition_ready(&s_classic_control_acceptance_cases[index])) {
            return 0;
        }
    }
    for (index = 0; index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_reuse_points);
         ++index) {
        if (!s_reuse_point_definition_ready(&s_classic_control_reuse_points[index])) {
            return 0;
        }
    }
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_template_assets);
         ++index) {
        if (!s_template_asset_definition_ready(&s_classic_control_template_assets[index])) {
            return 0;
        }
    }
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                          s_classic_control_public_sample_packages);
         ++index) {
        if (!s_public_sample_package_definition_ready(
                &s_classic_control_public_sample_packages[index])) {
            return 0;
        }
    }
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                          s_classic_control_performance_baseline_cases);
         ++index) {
        if (!s_performance_baseline_case_definition_ready(
                &s_classic_control_performance_baseline_cases[index])) {
            return 0;
        }
    }
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_stage_deliverables);
         ++index) {
        if (!s_stage_deliverable_definition_ready(
                &s_classic_control_stage_deliverables[index])) {
            return 0;
        }
    }
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_capability_commitments);
         ++index) {
        if (!s_capability_commitment_definition_ready(
                &s_classic_control_capability_commitments[index])) {
            return 0;
        }
    }
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_relationship_contracts);
         ++index) {
        if (!s_relationship_contract_definition_ready(
                &s_classic_control_relationship_contracts[index])) {
            return 0;
        }
    }
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_delivery_checklist_items);
         ++index) {
        if (!s_delivery_checklist_item_definition_ready(
                &s_classic_control_delivery_checklist_items[index])) {
            return 0;
        }
    }
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_user_role_profiles);
         ++index) {
        if (!s_user_role_profile_definition_ready(
                &s_classic_control_user_role_profiles[index])) {
            return 0;
        }
    }
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_external_bridges);
         ++index) {
        if (!s_external_bridge_definition_ready(&s_classic_control_external_bridges[index])) {
            return 0;
        }
    }
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_promotion_rules);
         ++index) {
        if (!s_promotion_rule_definition_ready(&s_classic_control_promotion_rules[index])) {
            return 0;
        }
    }
    return 1;
}

static int32_t s_foundation_freeze_workspace_routes_ready(
    const hala_control_classic_workspace_entry_t* entry)
{
    int32_t index;

    if (!entry ||
        entry->route_count != hala_control_classic_workspace_route_contract_count()) {
        return 0;
    }

    for (index = 0; index < hala_control_classic_workspace_route_contract_count();
         ++index) {
        const hala_control_classic_entry_route_t* route =
            s_workspace_route_by_target(
                entry,
                s_classic_control_workspace_route_contracts[index].target);
        if (!route || !s_workspace_route_matches_contract(route)) {
            return 0;
        }
    }
    return 1;
}

static void s_foundation_freeze_gate_report_add_check(
    hala_control_classic_foundation_freeze_gate_report_t* report,
    const char* check_id,
    int32_t passed)
{
    hala_control_classic_foundation_freeze_gate_check_t* check;
    int32_t index;

    if (!report || !check_id || !check_id[0] ||
        report->check_count < 0 ||
        report->check_count >= HALA_CONTROL_CLASSIC_ENTRY_MAX) {
        return;
    }

    check = &report->checks[report->check_count++];
    s_copy_text(check->check_id, sizeof(check->check_id), check_id);
    check->passed = passed ? 1 : 0;
    if (!passed && report->failed_check_count >= 0 &&
        report->failed_check_count < HALA_CONTROL_CLASSIC_ENTRY_MAX) {
        for (index = 0; index < report->failed_check_count; ++index) {
            if (strcmp(report->failed_check_ids[index], check_id) == 0) {
                return;
            }
        }
        s_copy_text(report->failed_check_ids[report->failed_check_count],
                    sizeof(report->failed_check_ids[report->failed_check_count]),
                    check_id);
        report->failed_check_count++;
    }
}

static int32_t s_acceptance_gate_spec_count_filtered(int32_t public_only)
{
    int32_t index;
    int32_t count = 0;
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_acceptance_gate_specs);
         ++index) {
        if (!public_only || s_classic_control_acceptance_gate_specs[index].public_gate) {
            ++count;
        }
    }
    return count;
}

static const s_classic_control_acceptance_gate_spec_def_t*
    s_acceptance_gate_spec_def_by_filtered_index(int32_t index, int32_t public_only)
{
    int32_t filtered = 0;
    int32_t raw_index;
    if (index < 0) return NULL;
    for (raw_index = 0;
         raw_index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_acceptance_gate_specs);
         ++raw_index) {
        if (public_only && !s_classic_control_acceptance_gate_specs[raw_index].public_gate) {
            continue;
        }
        if (filtered == index) {
            return &s_classic_control_acceptance_gate_specs[raw_index];
        }
        ++filtered;
    }
    return NULL;
}

static int32_t s_acceptance_case_count_filtered(int32_t public_only)
{
    int32_t index;
    int32_t count = 0;
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_acceptance_cases);
         ++index) {
        if (!public_only || s_classic_control_acceptance_cases[index].public_case) {
            ++count;
        }
    }
    return count;
}

static const s_classic_control_acceptance_case_def_t*
    s_acceptance_case_def_by_filtered_index(int32_t index, int32_t public_only)
{
    int32_t filtered = 0;
    int32_t raw_index;
    if (index < 0) return NULL;
    for (raw_index = 0;
         raw_index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_acceptance_cases);
         ++raw_index) {
        if (public_only && !s_classic_control_acceptance_cases[raw_index].public_case) {
            continue;
        }
        if (filtered == index) {
            return &s_classic_control_acceptance_cases[raw_index];
        }
        ++filtered;
    }
    return NULL;
}

static int32_t s_find_text_index(const char items[][HALA_CONTROL_CLASSIC_TEXT_MAX],
                                 int32_t count,
                                 const char* text)
{
    int32_t index;
    if (!items || !text) return -1;
    for (index = 0; index < count; ++index) {
        if (strcmp(items[index], text) == 0) return index;
    }
    return -1;
}

static void s_remove_tag(char tags[][HALA_CONTROL_CLASSIC_TEXT_MAX],
                         int32_t* count,
                         const char* text)
{
    int32_t index;
    int32_t tail;
    if (!tags || !count || !text) return;
    index = s_find_text_index(tags, *count, text);
    if (index < 0) return;
    for (tail = index; tail + 1 < *count; ++tail) {
        s_copy_text(tags[tail], HALA_CONTROL_CLASSIC_TEXT_MAX, tags[tail + 1]);
    }
    if (*count > 0) {
        (*count)--;
        tags[*count][0] = '\0';
    }
}

static void s_add_tag_unique(char tags[][HALA_CONTROL_CLASSIC_TEXT_MAX],
                             int32_t* count,
                             const char* text)
{
    if (s_text_list_contains(tags, count ? *count : 0, text)) return;
    s_add_tag(tags, count, text);
}

static void s_add_text_unique_limited(char items[][HALA_CONTROL_CLASSIC_TEXT_MAX],
                                      int32_t* count,
                                      int32_t capacity,
                                      const char* text)
{
    if (!items || !count || capacity <= 0 || !text || !text[0]) return;
    if (*count < 0 || *count >= capacity) return;
    if (s_text_list_contains(items, *count, text)) return;
    s_copy_text(items[*count], HALA_CONTROL_CLASSIC_TEXT_MAX, text);
    (*count)++;
}

static void s_add_interpretation_note_unique(hala_control_classic_report_t* report,
                                             const char* text)
{
    int32_t index;
    if (!report || !text || !text[0]) return;
    for (index = 0; index < report->interpretation_note_count; ++index) {
        if (strcmp(report->interpretation_notes[index], text) == 0) return;
    }
    if (report->interpretation_note_count >= HALA_CONTROL_CLASSIC_TAG_MAX) return;
    s_copy_text(report->interpretation_notes[report->interpretation_note_count],
                HALA_CONTROL_CLASSIC_NOTE_MAX,
                text);
    report->interpretation_note_count++;
}

static const char* s_acceptance_note_text(const char* note_id)
{
    if (!note_id) return "";
    if (strcmp(note_id, HALA_CONTROL_CLASSIC_NOTE_FREQUENCY_GRID_BELOW_MINIMUM_POINTS) == 0) {
        return "Frequency grid density is below the frozen minimum point count.";
    }
    if (strcmp(note_id, HALA_CONTROL_CLASSIC_NOTE_PHASE_MARGIN_BELOW_TARGET) == 0) {
        return "Phase margin is below the frozen target.";
    }
    if (strcmp(note_id, HALA_CONTROL_CLASSIC_NOTE_GAIN_MARGIN_BELOW_TARGET) == 0) {
        return "Gain margin is below the frozen target.";
    }
    if (strcmp(note_id, HALA_CONTROL_CLASSIC_NOTE_FORMAL_OBJECT_LINKAGE_INCOMPLETE) == 0) {
        return "Formal object linkage is incomplete.";
    }
    if (strcmp(note_id, HALA_CONTROL_CLASSIC_NOTE_NUMERIC_STABILITY_GATE_FAILED) == 0) {
        return "Numeric stability gate did not pass.";
    }
    if (strcmp(note_id, HALA_CONTROL_CLASSIC_NOTE_BUILD_TIME_EXCEEDS_BUDGET) == 0) {
        return "Package build time exceeds the frozen performance budget.";
    }
    return note_id;
}

static void s_add_shared_foundation_tags(char tags[][HALA_CONTROL_CLASSIC_TEXT_MAX],
                                         int32_t* count)
{
    int32_t index;
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_diagnostic_shared_tags);
         ++index) {
        s_add_tag(tags, count, s_classic_control_diagnostic_shared_tags[index]);
    }
}

static int32_t s_has_shared_foundation_tags(const char tags[][HALA_CONTROL_CLASSIC_TEXT_MAX],
                                            int32_t count)
{
    int32_t index;
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_diagnostic_shared_tags);
         ++index) {
        if (!s_text_list_contains(tags, count, s_classic_control_diagnostic_shared_tags[index])) {
            return 0;
        }
    }
    return 1;
}

static int32_t s_report_workflow_summary_ready(const hala_control_classic_report_t* report)
{
    return report &&
           report->workflow_summary[0][0] != '\0' &&
           report->workflow_summary[1][0] != '\0' &&
           report->workflow_summary[2][0] != '\0';
}

static int32_t s_package_has_reference_alignment(const hala_control_classic_package_t* package,
                                                 const char* reference)
{
    int32_t index;
    if (!package || !reference) return 0;
    for (index = 0; index < package->reference_alignment_count; ++index) {
        if (strcmp(package->reference_alignment[index], reference) == 0) return 1;
    }
    return 0;
}

static const char* s_package_kind_text(hala_control_classic_package_kind_t kind)
{
    switch (kind) {
    case HALA_CONTROL_CLASSIC_PACKAGE_RESULT_OBJECT:
        return "control_identification_result_object_package";
    case HALA_CONTROL_CLASSIC_PACKAGE_TUNING_CACHE:
        return "tuning_closed_loop_cache_package";
    case HALA_CONTROL_CLASSIC_PACKAGE_REGRESSION_SAMPLE:
        return "bench_regression_sample_package";
    default:
        return "";
    }
}

static int32_t s_package_has_entry_target(const hala_control_classic_package_t* package,
                                          const char* target)
{
    int32_t index;
    if (!package || !target) return 0;
    for (index = 0; index < package->entry_target_count; ++index) {
        if (strcmp(package->entry_targets[index], target) == 0) return 1;
    }
    return 0;
}

static void s_add_package_focus(hala_control_classic_package_t* out,
                                const char* text)
{
    if (!out || !text || !text[0]) return;
    if (out->package_focus_count >= HALA_CONTROL_CLASSIC_ENTRY_MAX) return;
    s_copy_text(out->package_focus[out->package_focus_count],
                HALA_CONTROL_CLASSIC_TEXT_MAX,
                text);
    out->package_focus_count++;
}

static int32_t s_package_has_focus(const hala_control_classic_package_t* package,
                                   const char* focus)
{
    return package &&
           s_text_list_contains(package->package_focus,
                                package->package_focus_count,
                                focus);
}

static int32_t s_tuning_package_payload_ready(
    const hala_control_classic_package_t* package)
{
    return package &&
           package->controller_kind[0] != '\0' &&
           package->controller_configuration_state[0] != '\0' &&
           package->controller_profile[0] != '\0' &&
           package->closed_loop_snapshot_id[0] != '\0';
}

static void s_fill_package_contract(hala_control_classic_package_t* out)
{
    if (!out) return;
    out->package_focus_count = 0;
    switch (out->kind) {
    case HALA_CONTROL_CLASSIC_PACKAGE_RESULT_OBJECT:
        s_copy_text(out->package_role, sizeof(out->package_role), "result_object_bundle");
        s_copy_text(out->package_state, sizeof(out->package_state), "formal_object_bundle_ready");
        s_copy_text(out->package_scope, sizeof(out->package_scope), "modeling_identification_handoff");
        s_add_package_focus(out, "model_boundary_ready");
        s_add_package_focus(out, "identification_handoff_ready");
        s_add_package_focus(out, "explanation_report_ready");
        break;
    case HALA_CONTROL_CLASSIC_PACKAGE_TUNING_CACHE:
        s_copy_text(out->package_role, sizeof(out->package_role), "tuning_closed_loop_cache");
        s_copy_text(out->package_state, sizeof(out->package_state), "controller_configuration_bound");
        s_copy_text(out->package_scope, sizeof(out->package_scope), "controller_selection_tuning_config");
        s_add_package_focus(out, "controller_selection_tuning_config");
        s_add_package_focus(out, "closed_loop_snapshot_ready");
        s_add_package_focus(out, "stability_margin_archive_bound");
        break;
    case HALA_CONTROL_CLASSIC_PACKAGE_REGRESSION_SAMPLE:
        s_copy_text(out->package_role, sizeof(out->package_role), "regression_sample_asset");
        s_copy_text(out->package_state, sizeof(out->package_state), "frozen_replay_ready");
        s_copy_text(out->package_scope, sizeof(out->package_scope), "teaching_research_regression");
        s_add_package_focus(out, "frozen_sample_replay");
        s_add_package_focus(out, "teaching_research_case_ready");
        s_add_package_focus(out, "workspace_scheduler_replay_ready");
        break;
    default:
        break;
    }
}

static int32_t s_package_contract_ready(const hala_control_classic_package_t* package)
{
    if (!package ||
        package->package_role[0] == '\0' ||
        package->package_state[0] == '\0' ||
        package->package_scope[0] == '\0' ||
        package->package_focus_count <= 0) {
        return 0;
    }

    switch (package->kind) {
    case HALA_CONTROL_CLASSIC_PACKAGE_RESULT_OBJECT:
        return strcmp(package->package_role, "result_object_bundle") == 0 &&
               strcmp(package->package_state, "formal_object_bundle_ready") == 0 &&
               strcmp(package->package_scope, "modeling_identification_handoff") == 0 &&
               s_package_has_focus(package, "model_boundary_ready") &&
               s_package_has_focus(package, "identification_handoff_ready") &&
               s_package_has_focus(package, "explanation_report_ready");
    case HALA_CONTROL_CLASSIC_PACKAGE_TUNING_CACHE:
        return strcmp(package->package_role, "tuning_closed_loop_cache") == 0 &&
               strcmp(package->package_state, "controller_configuration_bound") == 0 &&
               strcmp(package->package_scope, "controller_selection_tuning_config") == 0 &&
               s_tuning_package_payload_ready(package) &&
               s_package_has_focus(package, "controller_selection_tuning_config") &&
               s_package_has_focus(package, "closed_loop_snapshot_ready") &&
               s_package_has_focus(package, "stability_margin_archive_bound");
    case HALA_CONTROL_CLASSIC_PACKAGE_REGRESSION_SAMPLE:
        return strcmp(package->package_role, "regression_sample_asset") == 0 &&
               strcmp(package->package_state, "frozen_replay_ready") == 0 &&
               strcmp(package->package_scope, "teaching_research_regression") == 0 &&
               s_package_has_focus(package, "frozen_sample_replay") &&
               s_package_has_focus(package, "teaching_research_case_ready") &&
               s_package_has_focus(package, "workspace_scheduler_replay_ready");
    default:
        return 0;
    }
}

static int32_t s_report_has_diagnostic_tag(const hala_control_classic_report_t* report,
                                           const char* tag)
{
    return report &&
           s_text_list_contains(report->diagnostic_tags, report->diagnostic_tag_count, tag);
}

static int32_t s_workspace_entry_ready_tag_present(
    const hala_control_classic_workspace_entry_t* entry,
    const char* tag)
{
    return entry &&
           s_text_list_contains(entry->diagnostic_tags,
                                entry->diagnostic_tag_count,
                                tag);
}

static int32_t s_route_has_required_object(
    const hala_control_classic_entry_route_t* route,
    const char* object_name)
{
    return route &&
           s_text_list_contains(route->required_objects,
                                route->required_object_count,
                                object_name);
}

static void s_fill_route_required_objects(hala_control_classic_entry_route_t* out)
{
    if (!out) return;
    out->required_object_count = 0;
    s_copy_text(out->required_objects[out->required_object_count++],
                HALA_CONTROL_CLASSIC_TEXT_MAX, "control_object");
    s_copy_text(out->required_objects[out->required_object_count++],
                HALA_CONTROL_CLASSIC_TEXT_MAX, "stability_margin_archive");
    s_copy_text(out->required_objects[out->required_object_count++],
                HALA_CONTROL_CLASSIC_TEXT_MAX, "frequency_response_record");
    s_copy_text(out->required_objects[out->required_object_count++],
                HALA_CONTROL_CLASSIC_TEXT_MAX, "explanation_report");
}

static const char* s_workspace_ready_tag(hala_control_classic_entry_target_t target)
{
    switch (target) {
    case HALA_CONTROL_CLASSIC_ENTRY_TARGET_DESKTOP_WORKSPACE:
        return "workspace_entry_ready";
    case HALA_CONTROL_CLASSIC_ENTRY_TARGET_TASK_SCHEDULER:
        return "scheduler_entry_ready";
    case HALA_CONTROL_CLASSIC_ENTRY_TARGET_PROJECT_SPACE:
        return "project_entry_ready";
    default:
        return "";
    }
}

static void s_attach_array(hala_array_t** slot, const hala_array_t* value)
{
    if (!slot || !value) return;
    *slot = (hala_array_t*)value;
    hala_array_incref(*slot);
}

static void s_release_array(hala_array_t** slot)
{
    if (!slot || !*slot) return;
    hala_array_decref(*slot);
    *slot = NULL;
}

static double s_last_value(const hala_array_t* arr)
{
    if (!arr || arr->size <= 0) return 0.0;
    return hala_array_get_f64(arr, arr->size - 1);
}

static double s_first_value(const hala_array_t* arr)
{
    if (!arr || arr->size <= 0) return 0.0;
    return hala_array_get_f64(arr, 0);
}

static double s_array_finite_ratio(const hala_array_t* arr)
{
    int64_t index;
    int64_t finite_count = 0;
    if (!arr || arr->size <= 0) return 0.0;
    for (index = 0; index < arr->size; ++index) {
        double value = hala_array_get_f64(arr, index);
        if (isfinite(value)) finite_count++;
    }
    return (double)finite_count / (double)arr->size;
}

static int32_t s_array_strictly_increasing(const hala_array_t* arr)
{
    int64_t index;
    if (!arr || arr->size <= 1) return 1;
    for (index = 1; index < arr->size; ++index) {
        double left = hala_array_get_f64(arr, index - 1);
        double right = hala_array_get_f64(arr, index);
        if (!(right > left)) return 0;
    }
    return 1;
}

static double s_completeness(const hala_control_classic_object_t* control_object,
                             const hala_control_classic_frequency_record_t* frequency_record,
                             const hala_control_classic_margin_archive_t* margin_archive,
                             const hala_control_classic_report_t* report)
{
    int32_t passed = 0;
    const int32_t total = 8;
    if (control_object && control_object->identity.object_id[0]) passed++;
    if (frequency_record && frequency_record->identity.object_id[0]) passed++;
    if (margin_archive && margin_archive->identity.object_id[0]) passed++;
    if (report && report->identity.object_id[0]) passed++;
    if (control_object && frequency_record &&
        strcmp(control_object->identity.object_id, frequency_record->control_object_id) == 0) passed++;
    if (control_object && margin_archive &&
        strcmp(control_object->identity.object_id, margin_archive->control_object_id) == 0) passed++;
    if (control_object && report &&
        strcmp(control_object->identity.object_id, report->control_object_id) == 0) passed++;
    if (report && report->technical_summary[0]) passed++;
    return (double)passed / (double)total;
}

static double s_numeric_stability(const hala_control_classic_frequency_record_t* frequency_record,
                                  const hala_control_classic_margin_archive_t* margin_archive,
                                  int32_t minimum_frequency_points)
{
    double score;
    if (!frequency_record) return 0.0;
    score = (s_array_finite_ratio(frequency_record->omega_rad_s) +
             s_array_finite_ratio(frequency_record->magnitude_db) +
             s_array_finite_ratio(frequency_record->phase_deg)) / 3.0;
    if (frequency_record->point_count < minimum_frequency_points && minimum_frequency_points > 0) {
        score *= (double)frequency_record->point_count / (double)minimum_frequency_points;
    }
    if (!s_array_strictly_increasing(frequency_record->omega_rad_s)) {
        score *= 0.5;
    }
    if (margin_archive &&
        margin_archive->gain_crossings == 0 &&
        margin_archive->phase_crossings == 0) {
        score *= 0.9;
    }
    if (score < 0.0) score = 0.0;
    if (score > 1.0) score = 1.0;
    return score;
}

HALA_EXPORT hala_status_t hala_control_classic_identity_init(
    hala_control_classic_identity_t* out,
    const char* schema,
    const char* kind,
    const char* object_name,
    const char* producer,
    hala_control_classic_workflow_t workflow)
{
    if (!out || !schema || !kind || !object_name || !producer) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic identity init received null pointer",
                      __FILE__, __LINE__, __func__);
    }
    memset(out, 0, sizeof(*out));
    s_copy_text(out->schema, sizeof(out->schema), schema);
    s_copy_text(out->kind, sizeof(out->kind), kind);
    s_copy_text(out->object_name, sizeof(out->object_name), object_name);
    s_copy_text(out->producer, sizeof(out->producer), producer);
    out->created_at_us = hala_time_now_us();
    out->workflow = workflow;
    out->version.major = HALA_CONTROL_CLASSIC_VERSION_MAJOR;
    out->version.minor = HALA_CONTROL_CLASSIC_VERSION_MINOR;
    out->version.patch = HALA_CONTROL_CLASSIC_VERSION_PATCH;
    s_identity_id(out);
    return HALA_OK;
}

HALA_EXPORT void hala_control_classic_object_reset(hala_control_classic_object_t* out)
{
    if (!out) return;
    s_release_array(&out->numerator);
    s_release_array(&out->denominator);
    s_release_array(&out->a);
    s_release_array(&out->b);
    s_release_array(&out->c);
    s_release_array(&out->d);
    if (out->warnings) {
        hala_warning_set_destroy(out->warnings);
        out->warnings = NULL;
    }
    memset(out, 0, sizeof(*out));
}

HALA_EXPORT void hala_control_classic_frequency_record_reset(
    hala_control_classic_frequency_record_t* out)
{
    if (!out) return;
    s_release_array(&out->omega_rad_s);
    s_release_array(&out->magnitude_db);
    s_release_array(&out->phase_deg);
    s_release_array(&out->magnitude_abs);
    memset(out, 0, sizeof(*out));
}

HALA_EXPORT void hala_control_classic_margin_archive_reset(
    hala_control_classic_margin_archive_t* out)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
}

HALA_EXPORT void hala_control_classic_report_reset(
    hala_control_classic_report_t* out)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
}

HALA_EXPORT void hala_control_classic_acceptance_gate_reset(
    hala_control_classic_acceptance_gate_t* out)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
}

HALA_EXPORT void hala_control_classic_package_reset(
    hala_control_classic_package_t* out)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
}

HALA_EXPORT void hala_control_classic_entry_route_reset(
    hala_control_classic_entry_route_t* out)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
}

HALA_EXPORT void hala_control_classic_workspace_entry_reset(
    hala_control_classic_workspace_entry_t* out)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
}

HALA_EXPORT hala_status_t hala_control_classic_acceptance_gate_default(
    hala_control_classic_acceptance_gate_t* out,
    const hala_control_classic_object_t* control_object,
    const hala_control_classic_frequency_record_t* frequency_record,
    const hala_control_classic_margin_archive_t* margin_archive,
    const hala_control_classic_report_t* report,
    double build_time_ms)
{
    return hala_control_classic_acceptance_gate_eval(
        out,
        HALA_CONTROL_CLASSIC_DEFAULT_PROFILE_NAME,
        control_object,
        frequency_record,
        margin_archive,
        report,
        build_time_ms,
        HALA_CONTROL_CLASSIC_DEFAULT_MAX_BUILD_TIME_MS,
        HALA_CONTROL_CLASSIC_DEFAULT_MIN_FUNCTIONAL_COMPLETENESS,
        HALA_CONTROL_CLASSIC_DEFAULT_MIN_NUMERIC_STABILITY,
        HALA_CONTROL_CLASSIC_DEFAULT_MIN_FREQUENCY_POINTS,
        HALA_CONTROL_CLASSIC_DEFAULT_TARGET_PHASE_MARGIN_DEG,
        HALA_CONTROL_CLASSIC_DEFAULT_TARGET_GAIN_MARGIN_DB);
}

HALA_EXPORT hala_status_t hala_control_classic_object_init_tf(
    hala_control_classic_object_t* out,
    const char* object_name,
    const char* producer,
    hala_control_classic_workflow_t workflow,
    const hala_array_t* numerator,
    const hala_array_t* denominator,
    double sample_time_s,
    int32_t sample_time_known,
    int32_t input_count,
    int32_t output_count,
    int32_t open_loop_stable,
    const char* boundary_note)
{
    hala_status_t status;
    double den_last;
    if (!out || !object_name || !producer || !numerator || !denominator) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic tf object init received null pointer",
                      __FILE__, __LINE__, __func__);
    }
    if (numerator->size <= 0 || denominator->size <= 0) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_NUMERIC,
                      "classic tf object requires non-empty coefficients",
                      __FILE__, __LINE__, __func__);
    }
    hala_control_classic_object_reset(out);
    status = hala_control_classic_identity_init(
        &out->identity,
        "hala.control.classic",
        "control_object",
        object_name,
        producer,
        workflow);
    if (status != HALA_OK) return status;
    out->representation = HALA_CONTROL_CLASSIC_REPR_TRANSFER_FUNCTION;
    out->state_count = (int32_t)((denominator->size > 0) ? (denominator->size - 1) : 0);
    out->input_count = input_count > 0 ? input_count : 1;
    out->output_count = output_count > 0 ? output_count : 1;
    out->sample_time_s = sample_time_s;
    out->sample_time_known = sample_time_known ? 1 : 0;
    out->open_loop_stable = open_loop_stable ? 1 : 0;
    den_last = s_last_value(denominator);
    out->dc_gain = (fabs(den_last) > 0.0) ? s_last_value(numerator) / den_last : 0.0;
    s_copy_text(out->boundary_note, sizeof(out->boundary_note), boundary_note);
    s_attach_array(&out->numerator, numerator);
    s_attach_array(&out->denominator, denominator);
    out->warnings = hala_warning_set_create();
    s_add_tag(out->workflow_services, &out->workflow_service_count, "control_object_model_boundary_confirm");
    s_add_tag(out->workflow_services, &out->workflow_service_count, "object_loading_identification_data_prepare");
    s_add_tag(out->workflow_services, &out->workflow_service_count, "controller_selection_tuning_config");
    s_add_shared_foundation_tags(out->diagnostic_tags, &out->diagnostic_tag_count);
    s_add_tag(out->diagnostic_tags, &out->diagnostic_tag_count,
              sample_time_known ? "discrete_model" : "continuous_model");
    s_add_tag(out->diagnostic_tags, &out->diagnostic_tag_count,
              open_loop_stable ? "open_loop_stable" : "open_loop_unstable");
    s_control_object_identity_id(out);
    hala_diagnostic_snapshot_capture(&out->diagnostic_snapshot);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_object_init_ss(
    hala_control_classic_object_t* out,
    const char* object_name,
    const char* producer,
    hala_control_classic_workflow_t workflow,
    const hala_array_t* a,
    const hala_array_t* b,
    const hala_array_t* c,
    const hala_array_t* d,
    double sample_time_s,
    int32_t sample_time_known,
    int32_t open_loop_stable,
    const char* boundary_note)
{
    hala_status_t status;
    if (!out || !object_name || !producer || !a || !b || !c || !d) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic ss object init received null pointer",
                      __FILE__, __LINE__, __func__);
    }
    hala_control_classic_object_reset(out);
    status = hala_control_classic_identity_init(
        &out->identity,
        "hala.control.classic",
        "control_object",
        object_name,
        producer,
        workflow);
    if (status != HALA_OK) return status;
    out->representation = HALA_CONTROL_CLASSIC_REPR_STATE_SPACE;
    out->state_count = (a->ndim >= 2) ? (int32_t)a->shape[0] : 0;
    out->input_count = (b->ndim >= 2) ? (int32_t)b->shape[1] : 0;
    out->output_count = (c->ndim >= 2) ? (int32_t)c->shape[0] : 0;
    out->sample_time_s = sample_time_s;
    out->sample_time_known = sample_time_known ? 1 : 0;
    out->open_loop_stable = open_loop_stable ? 1 : 0;
    out->dc_gain = s_first_value(d);
    s_copy_text(out->boundary_note, sizeof(out->boundary_note), boundary_note);
    s_attach_array(&out->a, a);
    s_attach_array(&out->b, b);
    s_attach_array(&out->c, c);
    s_attach_array(&out->d, d);
    out->warnings = hala_warning_set_create();
    s_add_tag(out->workflow_services, &out->workflow_service_count, "control_object_model_boundary_confirm");
    s_add_tag(out->workflow_services, &out->workflow_service_count, "object_loading_identification_data_prepare");
    s_add_tag(out->workflow_services, &out->workflow_service_count, "controller_selection_tuning_config");
    s_add_shared_foundation_tags(out->diagnostic_tags, &out->diagnostic_tag_count);
    s_add_tag(out->diagnostic_tags, &out->diagnostic_tag_count,
              sample_time_known ? "discrete_model" : "continuous_model");
    s_add_tag(out->diagnostic_tags, &out->diagnostic_tag_count,
              open_loop_stable ? "open_loop_stable" : "open_loop_unstable");
    s_control_object_identity_id(out);
    hala_diagnostic_snapshot_capture(&out->diagnostic_snapshot);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_frequency_record_init(
    hala_control_classic_frequency_record_t* out,
    const hala_control_classic_object_t* control_object,
    const hala_array_t* omega_rad_s,
    const hala_array_t* magnitude_db,
    const hala_array_t* phase_deg,
    const hala_array_t* magnitude_abs,
    double evaluation_time_ms)
{
    hala_status_t status;
    int64_t index;
    int64_t peak_index = 0;
    double peak_value = -1e300;
    if (!out || !control_object || !omega_rad_s || !magnitude_db || !phase_deg || !magnitude_abs) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic frequency record init received null pointer",
                      __FILE__, __LINE__, __func__);
    }
    if (omega_rad_s->size != magnitude_db->size ||
        omega_rad_s->size != phase_deg->size ||
        omega_rad_s->size != magnitude_abs->size) {
        return s_fail(HALA_ERR_SHAPE, HALA_DOMAIN_NUMERIC,
                      "classic frequency record arrays must have identical size",
                      __FILE__, __LINE__, __func__);
    }
    hala_control_classic_frequency_record_reset(out);
    status = hala_control_classic_identity_init(
        &out->identity,
        "hala.control.classic",
        "frequency_response_record",
        control_object->identity.object_name,
        control_object->identity.producer,
        control_object->identity.workflow);
    if (status != HALA_OK) return status;
    s_copy_text(out->control_object_id, sizeof(out->control_object_id),
                control_object->identity.object_id);
    out->point_count = (int32_t)omega_rad_s->size;
    out->evaluation_time_ms = evaluation_time_ms;
    s_attach_array(&out->omega_rad_s, omega_rad_s);
    s_attach_array(&out->magnitude_db, magnitude_db);
    s_attach_array(&out->phase_deg, phase_deg);
    s_attach_array(&out->magnitude_abs, magnitude_abs);
    for (index = 0; index < magnitude_abs->size; ++index) {
        double value = hala_array_get_f64(magnitude_abs, index);
        if (value > peak_value) {
            peak_value = value;
            peak_index = index;
        }
    }
    out->peak_gain_db = hala_array_get_f64(magnitude_db, peak_index);
    out->peak_gain_rad_s = hala_array_get_f64(omega_rad_s, peak_index);
    s_add_shared_foundation_tags(out->diagnostic_tags, &out->diagnostic_tag_count);
    s_add_tag(out->diagnostic_tags, &out->diagnostic_tag_count,
              s_array_finite_ratio(omega_rad_s) >= 1.0 ? "finite_frequency_grid" : "non_finite_frequency_grid");
    s_add_tag(out->diagnostic_tags, &out->diagnostic_tag_count,
              s_array_strictly_increasing(omega_rad_s) ? "strictly_increasing_frequency_grid" : "non_monotonic_frequency_grid");
    s_add_tag(out->diagnostic_tags, &out->diagnostic_tag_count,
              (s_array_finite_ratio(magnitude_db) >= 1.0 && s_array_finite_ratio(phase_deg) >= 1.0) ?
              "finite_frequency_response" : "non_finite_frequency_response");
    s_frequency_record_identity_id(out);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_margin_archive_init(
    hala_control_classic_margin_archive_t* out,
    const hala_control_classic_object_t* control_object,
    double gain_margin_linear,
    double gain_margin_db,
    double phase_margin_deg,
    double gain_crossover_rad_s,
    double phase_crossover_rad_s,
    int32_t gain_crossings,
    int32_t phase_crossings)
{
    hala_status_t status;
    if (!out || !control_object) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic margin archive init received null pointer",
                      __FILE__, __LINE__, __func__);
    }
    hala_control_classic_margin_archive_reset(out);
    status = hala_control_classic_identity_init(
        &out->identity,
        "hala.control.classic",
        "stability_margin_archive",
        control_object->identity.object_name,
        control_object->identity.producer,
        control_object->identity.workflow);
    if (status != HALA_OK) return status;
    s_copy_text(out->control_object_id, sizeof(out->control_object_id),
                control_object->identity.object_id);
    out->gain_margin_linear = gain_margin_linear;
    out->gain_margin_db = gain_margin_db;
    out->phase_margin_deg = phase_margin_deg;
    out->gain_crossover_rad_s = gain_crossover_rad_s;
    out->phase_crossover_rad_s = phase_crossover_rad_s;
    out->gain_crossings = gain_crossings;
    out->phase_crossings = phase_crossings;
    s_add_shared_foundation_tags(out->diagnostic_tags, &out->diagnostic_tag_count);
    s_add_tag(out->diagnostic_tags, &out->diagnostic_tag_count,
              phase_crossings > 0 ? "phase_crossing_detected" : "phase_crossing_missing");
    s_add_tag(out->diagnostic_tags, &out->diagnostic_tag_count,
              gain_crossings > 0 ? "gain_crossing_detected" : "gain_crossing_missing");
    s_add_tag(out->diagnostic_tags, &out->diagnostic_tag_count,
              (isfinite(gain_margin_db) || isfinite(phase_margin_deg)) ?
              "robust_margin_available" : "robust_margin_missing");
    s_margin_archive_identity_id(out);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_report_init(
    hala_control_classic_report_t* out,
    const hala_control_classic_object_t* control_object,
    const char* technical_summary,
    const char* operator_summary,
    const char* workflow_model_boundary,
    const char* workflow_identification_prep,
    const char* workflow_tuning_config,
    const char* const* interpretation_notes,
    int32_t interpretation_note_count)
{
    hala_status_t status;
    int32_t index;
    if (!out || !control_object || !technical_summary || !operator_summary) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic report init received null pointer",
                      __FILE__, __LINE__, __func__);
    }
    hala_control_classic_report_reset(out);
    status = hala_control_classic_identity_init(
        &out->identity,
        "hala.control.classic",
        "explanation_report",
        control_object->identity.object_name,
        control_object->identity.producer,
        control_object->identity.workflow);
    if (status != HALA_OK) return status;
    s_copy_text(out->control_object_id, sizeof(out->control_object_id),
                control_object->identity.object_id);
    s_copy_text(out->technical_summary, sizeof(out->technical_summary), technical_summary);
    s_copy_text(out->operator_summary, sizeof(out->operator_summary), operator_summary);
    s_copy_text(out->workflow_summary[0], sizeof(out->workflow_summary[0]), workflow_model_boundary);
    s_copy_text(out->workflow_summary[1], sizeof(out->workflow_summary[1]), workflow_identification_prep);
    s_copy_text(out->workflow_summary[2], sizeof(out->workflow_summary[2]), workflow_tuning_config);
    for (index = 0; index < interpretation_note_count && index < HALA_CONTROL_CLASSIC_TAG_MAX; ++index) {
        s_copy_text(out->interpretation_notes[index],
                    sizeof(out->interpretation_notes[index]),
                    interpretation_notes ? interpretation_notes[index] : NULL);
    }
    out->interpretation_note_count =
        interpretation_note_count < 0 ? 0 :
        (interpretation_note_count < HALA_CONTROL_CLASSIC_TAG_MAX ?
         interpretation_note_count : HALA_CONTROL_CLASSIC_TAG_MAX);
    s_add_shared_foundation_tags(out->diagnostic_tags, &out->diagnostic_tag_count);
    s_add_tag(out->diagnostic_tags, &out->diagnostic_tag_count, "dual_role_ready");
    s_add_tag(out->diagnostic_tags, &out->diagnostic_tag_count, "workflow_linked");
    s_add_tag(out->diagnostic_tags, &out->diagnostic_tag_count,
              HALA_CONTROL_CLASSIC_TAG_ACCEPTANCE_PENDING);
    s_report_identity_id(out);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_report_apply_acceptance_gate(
    hala_control_classic_report_t* report,
    const hala_control_classic_acceptance_gate_t* acceptance_gate)
{
    int32_t index;
    if (!report || !acceptance_gate) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic report acceptance binding received null pointer",
                      __FILE__, __LINE__, __func__);
    }
    s_remove_tag(report->diagnostic_tags,
                 &report->diagnostic_tag_count,
                 HALA_CONTROL_CLASSIC_TAG_ACCEPTANCE_PENDING);
    s_add_tag_unique(report->diagnostic_tags,
                     &report->diagnostic_tag_count,
                     HALA_CONTROL_CLASSIC_TAG_ACCEPTANCE_SUMMARIZED);
    s_add_interpretation_note_unique(
        report,
        acceptance_gate->overall_passed ? "Acceptance gate passed."
                                        : "Acceptance gate not passed.");
    for (index = 0; index < acceptance_gate->note_count; ++index) {
        s_add_interpretation_note_unique(
            report,
            s_acceptance_note_text(acceptance_gate->notes[index]));
    }
    s_report_identity_id(report);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_acceptance_gate_eval(
    hala_control_classic_acceptance_gate_t* out,
    const char* profile_name,
    const hala_control_classic_object_t* control_object,
    const hala_control_classic_frequency_record_t* frequency_record,
    const hala_control_classic_margin_archive_t* margin_archive,
    const hala_control_classic_report_t* report,
    double build_time_ms,
    double performance_budget_ms,
    double minimum_functional_completeness,
    double minimum_numeric_stability,
    int32_t minimum_frequency_points,
    double target_phase_margin_deg,
    double target_gain_margin_db)
{
    double completeness;
    double stability;
    if (!out || !profile_name) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic acceptance gate init received null pointer",
                      __FILE__, __LINE__, __func__);
    }
    hala_control_classic_acceptance_gate_reset(out);
    s_copy_text(out->profile_name, sizeof(out->profile_name), profile_name);
    completeness = s_completeness(control_object, frequency_record, margin_archive, report);
    stability = s_numeric_stability(frequency_record, margin_archive, minimum_frequency_points);
    out->functional_completeness = completeness;
    out->numeric_stability = stability;
    out->build_time_ms = build_time_ms;
    out->performance_budget_ms = performance_budget_ms;
    out->functionality_passed = completeness >= minimum_functional_completeness;
    out->numeric_passed = stability >= minimum_numeric_stability;
    out->performance_passed = build_time_ms <= performance_budget_ms;
    out->overall_passed = out->functionality_passed &&
                          out->numeric_passed &&
                          out->performance_passed;
    if (frequency_record && frequency_record->point_count < minimum_frequency_points) {
        s_add_note(out->notes, &out->note_count,
                   HALA_CONTROL_CLASSIC_NOTE_FREQUENCY_GRID_BELOW_MINIMUM_POINTS);
    }
    if (margin_archive && isfinite(margin_archive->phase_margin_deg) &&
        margin_archive->phase_margin_deg < target_phase_margin_deg) {
        s_add_note(out->notes, &out->note_count,
                   HALA_CONTROL_CLASSIC_NOTE_PHASE_MARGIN_BELOW_TARGET);
    }
    if (margin_archive && isfinite(margin_archive->gain_margin_db) &&
        margin_archive->gain_margin_db < target_gain_margin_db) {
        s_add_note(out->notes, &out->note_count,
                   HALA_CONTROL_CLASSIC_NOTE_GAIN_MARGIN_BELOW_TARGET);
    }
    if (!out->functionality_passed) {
        s_add_note(out->notes, &out->note_count,
                   HALA_CONTROL_CLASSIC_NOTE_FORMAL_OBJECT_LINKAGE_INCOMPLETE);
    }
    if (!out->numeric_passed) {
        s_add_note(out->notes, &out->note_count,
                   HALA_CONTROL_CLASSIC_NOTE_NUMERIC_STABILITY_GATE_FAILED);
    }
    if (!out->performance_passed) {
        s_add_note(out->notes, &out->note_count,
                   HALA_CONTROL_CLASSIC_NOTE_BUILD_TIME_EXCEEDS_BUDGET);
    }
    return HALA_OK;
}

static hala_status_t s_package_init_common(
    hala_control_classic_package_t* out,
    hala_control_classic_package_kind_t kind,
    const char* kind_text,
    const char* package_name,
    const char* producer,
    const hala_control_classic_object_t* control_object,
    const hala_control_classic_frequency_record_t* frequency_record,
    const hala_control_classic_margin_archive_t* margin_archive,
    const hala_control_classic_report_t* report,
    const hala_control_classic_acceptance_gate_t* acceptance_gate,
    const char* external_bridge_scope,
    const char* replacement_plan,
    const char* exit_condition)
{
    hala_status_t status;
    hala_control_classic_report_t* mutable_report;
    if (!out || !package_name || !producer || !control_object ||
        !frequency_record || !margin_archive || !report || !acceptance_gate) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic package init requires all object pointers",
                      __FILE__, __LINE__, __func__);
    }
    mutable_report = (hala_control_classic_report_t*)report;
    status = hala_control_classic_report_apply_acceptance_gate(mutable_report, acceptance_gate);
    if (status != HALA_OK) return status;
    hala_control_classic_package_reset(out);
    status = hala_control_classic_identity_init(
        &out->identity,
        "hala.control.classic.package",
        kind_text,
        package_name,
        producer,
        control_object->identity.workflow);
    if (status != HALA_OK) return status;
    out->kind = kind;
    out->control_object = control_object;
    out->frequency_record = frequency_record;
    out->margin_archive = margin_archive;
    out->report = mutable_report;
    out->acceptance_gate = *acceptance_gate;
    s_copy_text(out->entry_targets[out->entry_target_count++],
                HALA_CONTROL_CLASSIC_TEXT_MAX, "desktop_workspace");
    s_copy_text(out->entry_targets[out->entry_target_count++],
                HALA_CONTROL_CLASSIC_TEXT_MAX, "task_scheduler");
    s_copy_text(out->entry_targets[out->entry_target_count++],
                HALA_CONTROL_CLASSIC_TEXT_MAX, "project_space");
    s_copy_text(out->reference_alignment[out->reference_alignment_count++],
                HALA_CONTROL_CLASSIC_TEXT_MAX, "MATLAB Control System Toolbox");
    s_copy_text(out->reference_alignment[out->reference_alignment_count++],
                HALA_CONTROL_CLASSIC_TEXT_MAX, "Simulink Control Design");
    s_copy_text(out->reference_alignment[out->reference_alignment_count++],
                HALA_CONTROL_CLASSIC_TEXT_MAX, "Scilab/Xcos");
    s_copy_text(out->external_bridge_scope, sizeof(out->external_bridge_scope), external_bridge_scope);
    s_copy_text(out->replacement_plan, sizeof(out->replacement_plan), replacement_plan);
    s_copy_text(out->exit_condition, sizeof(out->exit_condition), exit_condition);
    s_fill_package_contract(out);
    s_package_identity_id(out);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_result_package_init(
    hala_control_classic_package_t* out,
    const char* package_name,
    const char* producer,
    const hala_control_classic_object_t* control_object,
    const hala_control_classic_frequency_record_t* frequency_record,
    const hala_control_classic_margin_archive_t* margin_archive,
    const hala_control_classic_report_t* report,
    const hala_control_classic_acceptance_gate_t* acceptance_gate,
    const char* external_bridge_scope,
    const char* replacement_plan,
    const char* exit_condition)
{
    return s_package_init_common(
        out,
        HALA_CONTROL_CLASSIC_PACKAGE_RESULT_OBJECT,
        "control_identification_result_object_package",
        package_name,
        producer,
        control_object,
        frequency_record,
        margin_archive,
        report,
        acceptance_gate,
        external_bridge_scope,
        replacement_plan,
        exit_condition);
}

HALA_EXPORT hala_status_t hala_control_classic_tuning_package_init(
    hala_control_classic_package_t* out,
    const char* package_name,
    const char* producer,
    const hala_control_classic_object_t* control_object,
    const hala_control_classic_frequency_record_t* frequency_record,
    const hala_control_classic_margin_archive_t* margin_archive,
    const hala_control_classic_report_t* report,
    const hala_control_classic_acceptance_gate_t* acceptance_gate,
    const char* controller_kind,
    const char* controller_configuration_state,
    const char* controller_profile,
    const char* closed_loop_snapshot_id,
    const char* external_bridge_scope,
    const char* replacement_plan,
    const char* exit_condition)
{
    hala_status_t status;
    if (!controller_kind || !controller_kind[0] ||
        !controller_configuration_state || !controller_configuration_state[0] ||
        !controller_profile || !controller_profile[0] ||
        !closed_loop_snapshot_id || !closed_loop_snapshot_id[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic tuning package init requires controller configuration and closed-loop snapshot semantics",
                      __FILE__, __LINE__, __func__);
    }
    status = s_package_init_common(
        out,
        HALA_CONTROL_CLASSIC_PACKAGE_TUNING_CACHE,
        "tuning_closed_loop_cache_package",
        package_name,
        producer,
        control_object,
        frequency_record,
        margin_archive,
        report,
        acceptance_gate,
        external_bridge_scope,
        replacement_plan,
        exit_condition);
    if (status != HALA_OK) {
        return status;
    }
    s_copy_text(out->controller_kind, sizeof(out->controller_kind), controller_kind);
    s_copy_text(out->controller_configuration_state,
                sizeof(out->controller_configuration_state),
                controller_configuration_state);
    s_copy_text(out->controller_profile,
                sizeof(out->controller_profile),
                controller_profile);
    s_copy_text(out->closed_loop_snapshot_id,
                sizeof(out->closed_loop_snapshot_id),
                closed_loop_snapshot_id);
    s_package_identity_id(out);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_regression_package_init(
    hala_control_classic_package_t* out,
    const char* package_name,
    const char* producer,
    const hala_control_classic_object_t* control_object,
    const hala_control_classic_frequency_record_t* frequency_record,
    const hala_control_classic_margin_archive_t* margin_archive,
    const hala_control_classic_report_t* report,
    const hala_control_classic_acceptance_gate_t* acceptance_gate,
    const char* external_bridge_scope,
    const char* replacement_plan,
    const char* exit_condition)
{
    return s_package_init_common(
        out,
        HALA_CONTROL_CLASSIC_PACKAGE_REGRESSION_SAMPLE,
        "bench_regression_sample_package",
        package_name,
        producer,
        control_object,
        frequency_record,
        margin_archive,
        report,
        acceptance_gate,
        external_bridge_scope,
        replacement_plan,
        exit_condition);
}

HALA_EXPORT hala_status_t hala_control_classic_package_validate(
    const hala_control_classic_package_t* package)
{
    const char* expected_kind_text;
    if (!package || !package->control_object || !package->frequency_record ||
        !package->margin_archive || !package->report) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic package validate requires all package object pointers",
                      __FILE__, __LINE__, __func__);
    }
    if (!package->identity.object_id[0]) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic package is missing identity information",
                      __FILE__, __LINE__, __func__);
    }
    if (strcmp(package->identity.schema, "hala.control.classic.package") != 0) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic package carries an unexpected schema",
                      __FILE__, __LINE__, __func__);
    }
    expected_kind_text = s_package_kind_text(package->kind);
    if (!expected_kind_text[0] ||
        strcmp(package->identity.kind, expected_kind_text) != 0) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic package carries an unexpected kind label",
                      __FILE__, __LINE__, __func__);
    }
    if (package->entry_target_count < 3) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic package is missing whole-machine entry targets",
                      __FILE__, __LINE__, __func__);
    }
    if (package->reference_alignment_count < 3) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic package is missing reference alignment records",
                      __FILE__, __LINE__, __func__);
    }
    if (!s_package_has_entry_target(package, "desktop_workspace") ||
        !s_package_has_entry_target(package, "task_scheduler") ||
        !s_package_has_entry_target(package, "project_space")) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic package entry targets do not cover the frozen whole-machine routes",
                      __FILE__, __LINE__, __func__);
    }
    if (strcmp(package->control_object->identity.kind, "control_object") != 0 ||
        strcmp(package->frequency_record->identity.kind, "frequency_response_record") != 0 ||
        strcmp(package->margin_archive->identity.kind, "stability_margin_archive") != 0 ||
        strcmp(package->report->identity.kind, "explanation_report") != 0) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic package carries an unexpected frozen object kind",
                      __FILE__, __LINE__, __func__);
    }
    if (package->control_object->identity.workflow != package->frequency_record->identity.workflow ||
        package->control_object->identity.workflow != package->margin_archive->identity.workflow ||
        package->control_object->identity.workflow != package->report->identity.workflow) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic package carries mismatched primary workflow bindings",
                      __FILE__, __LINE__, __func__);
    }
    if (strcmp(package->control_object->identity.object_id,
               package->frequency_record->control_object_id) != 0 ||
        strcmp(package->control_object->identity.object_id,
               package->margin_archive->control_object_id) != 0 ||
        strcmp(package->control_object->identity.object_id,
               package->report->control_object_id) != 0) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_NUMERIC,
                      "classic package carries mismatched frozen object identifiers",
                      __FILE__, __LINE__, __func__);
    }
    if (!s_has_shared_foundation_tags(package->control_object->diagnostic_tags,
                                      package->control_object->diagnostic_tag_count) ||
        !s_has_shared_foundation_tags(package->frequency_record->diagnostic_tags,
                                      package->frequency_record->diagnostic_tag_count) ||
        !s_has_shared_foundation_tags(package->margin_archive->diagnostic_tags,
                                      package->margin_archive->diagnostic_tag_count) ||
        !s_has_shared_foundation_tags(package->report->diagnostic_tags,
                                      package->report->diagnostic_tag_count)) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic package is missing shared-foundation diagnostic tags",
                      __FILE__, __LINE__, __func__);
    }
    if (package->report->technical_summary[0] == '\0' ||
        package->report->operator_summary[0] == '\0' ||
        !s_report_workflow_summary_ready(package->report) ||
        !s_report_has_diagnostic_tag(package->report, "dual_role_ready") ||
        !s_report_has_diagnostic_tag(package->report, "workflow_linked") ||
        !s_report_has_diagnostic_tag(package->report, HALA_CONTROL_CLASSIC_TAG_ACCEPTANCE_SUMMARIZED)) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic package report is missing frozen interpretation content or diagnostics",
                      __FILE__, __LINE__, __func__);
    }
    if (!s_package_has_reference_alignment(package, "MATLAB Control System Toolbox") ||
        !s_package_has_reference_alignment(package, "Simulink Control Design") ||
        !s_package_has_reference_alignment(package, "Scilab/Xcos")) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic package reference alignment is incomplete",
                      __FILE__, __LINE__, __func__);
    }
    if (!package->acceptance_gate.overall_passed) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_NUMERIC,
                      "classic package acceptance gate is not passed",
                      __FILE__, __LINE__, __func__);
    }
    if (package->kind == HALA_CONTROL_CLASSIC_PACKAGE_TUNING_CACHE &&
        !s_tuning_package_payload_ready(package)) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic tuning-cache package is missing controller configuration or closed-loop snapshot semantics",
                      __FILE__, __LINE__, __func__);
    }
    if (!s_package_contract_ready(package)) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic package is missing frozen package-path contract semantics",
                      __FILE__, __LINE__, __func__);
    }
    if (package->external_bridge_scope[0] != '\0' &&
        (package->replacement_plan[0] == '\0' || package->exit_condition[0] == '\0')) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic package external bridge requires replacement plan and exit condition",
                      __FILE__, __LINE__, __func__);
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_entry_route_init(
    hala_control_classic_entry_route_t* out,
    const hala_control_classic_package_t* package,
    hala_control_classic_entry_target_t target,
    const char* route_id,
    const char* project_family,
    const char* scheduler_lane)
{
    hala_status_t status;
    const char* resolved_route_id;
    const char* entry_target;
    const char* package_kind;
    if (!out || !package) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic entry route init received null pointer",
                      __FILE__, __LINE__, __func__);
    }
    status = hala_control_classic_package_validate(package);
    if (status != HALA_OK) {
        hala_control_classic_entry_route_reset(out);
        return status;
    }
    resolved_route_id = (route_id && route_id[0]) ? route_id : s_entry_route_default_id(target);
    entry_target = s_entry_target_text(target);
    package_kind = s_package_kind_text(package->kind);
    if (!resolved_route_id[0] || !entry_target[0] || !package_kind[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic entry route init received an unsupported target",
                      __FILE__, __LINE__, __func__);
    }
    hala_control_classic_entry_route_reset(out);
    out->target = target;
    s_copy_text(out->route_id, sizeof(out->route_id), resolved_route_id);
    s_copy_text(out->entry_target, sizeof(out->entry_target), entry_target);
    s_copy_text(out->package_id, sizeof(out->package_id), package->identity.object_id);
    s_copy_text(out->package_kind, sizeof(out->package_kind), package_kind);
    s_copy_text(out->project_family, sizeof(out->project_family),
                (project_family && project_family[0]) ? project_family : "hala_control");
    s_copy_text(out->scheduler_lane, sizeof(out->scheduler_lane),
                (scheduler_lane && scheduler_lane[0]) ? scheduler_lane : "hala.control.classic.foundation");
    s_fill_route_required_objects(out);
    s_add_tag(out->diagnostic_tags, &out->diagnostic_tag_count, s_entry_route_tag(target));
    s_add_tag(out->diagnostic_tags, &out->diagnostic_tag_count, "frozen_package_route_bound");
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_workspace_entry_init(
    hala_control_classic_workspace_entry_t* out,
    const char* entry_name,
    const char* producer,
    const hala_control_classic_package_t* package,
    const char* project_family,
    const char* scheduler_lane)
{
    hala_status_t status;
    int32_t route_index;
    const hala_control_classic_entry_target_t targets[HALA_CONTROL_CLASSIC_ROUTE_MAX] = {
        HALA_CONTROL_CLASSIC_ENTRY_TARGET_DESKTOP_WORKSPACE,
        HALA_CONTROL_CLASSIC_ENTRY_TARGET_TASK_SCHEDULER,
        HALA_CONTROL_CLASSIC_ENTRY_TARGET_PROJECT_SPACE
    };
    if (!out || !entry_name || !producer || !package) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic workspace entry init received null pointer",
                      __FILE__, __LINE__, __func__);
    }
    status = hala_control_classic_package_validate(package);
    if (status != HALA_OK) {
        hala_control_classic_workspace_entry_reset(out);
        return status;
    }
    hala_control_classic_workspace_entry_reset(out);
    status = hala_control_classic_identity_init(
        &out->identity,
        "hala.control.classic.workspace",
        "workspace_entry",
        entry_name,
        producer,
        package->identity.workflow);
    if (status != HALA_OK) return status;
    out->package = package;
    s_copy_text(out->workspace_entry_id, sizeof(out->workspace_entry_id), entry_name);
    s_copy_text(out->project_family, sizeof(out->project_family),
                (project_family && project_family[0]) ? project_family : "hala_control");
    s_copy_text(out->scheduler_lane, sizeof(out->scheduler_lane),
                (scheduler_lane && scheduler_lane[0]) ? scheduler_lane : "hala.control.classic.foundation");
    out->route_count = 0;
    for (route_index = 0; route_index < HALA_CONTROL_CLASSIC_ROUTE_MAX; ++route_index) {
        status = hala_control_classic_entry_route_init(
            &out->routes[out->route_count],
            package,
            targets[route_index],
            NULL,
            out->project_family,
            out->scheduler_lane);
        if (status != HALA_OK) {
            hala_control_classic_workspace_entry_reset(out);
            return status;
        }
        out->route_count++;
        s_add_tag(out->diagnostic_tags, &out->diagnostic_tag_count,
                  s_workspace_ready_tag(targets[route_index]));
    }
    s_workspace_entry_identity_id(out);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_workspace_entry_validate(
    const hala_control_classic_workspace_entry_t* entry)
{
    hala_status_t status;
    int32_t index;
    const char* expected_package_kind;
    if (!entry || !entry->package) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic workspace entry validate requires an entry and package",
                      __FILE__, __LINE__, __func__);
    }
    status = hala_control_classic_package_validate(entry->package);
    if (status != HALA_OK) return status;
    if (!entry->identity.object_id[0]) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic workspace entry is missing identity information",
                      __FILE__, __LINE__, __func__);
    }
    if (strcmp(entry->identity.schema, "hala.control.classic.workspace") != 0 ||
        strcmp(entry->identity.kind, "workspace_entry") != 0) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic workspace entry carries an unexpected schema or kind",
                      __FILE__, __LINE__, __func__);
    }
    if (entry->workspace_entry_id[0] == '\0' ||
        entry->project_family[0] == '\0' ||
        entry->scheduler_lane[0] == '\0') {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic workspace entry is missing whole-machine binding text",
                      __FILE__, __LINE__, __func__);
    }
    if (entry->route_count < HALA_CONTROL_CLASSIC_ROUTE_MAX ||
        entry->route_count > HALA_CONTROL_CLASSIC_ROUTE_MAX) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic workspace entry is missing frozen route contracts",
                      __FILE__, __LINE__, __func__);
    }
    if (!s_workspace_entry_ready_tag_present(entry, "workspace_entry_ready") ||
        !s_workspace_entry_ready_tag_present(entry, "scheduler_entry_ready") ||
        !s_workspace_entry_ready_tag_present(entry, "project_entry_ready")) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic workspace entry is missing frozen readiness tags",
                      __FILE__, __LINE__, __func__);
    }
    expected_package_kind = s_package_kind_text(entry->package->kind);
    for (index = 0; index < entry->route_count; ++index) {
        const hala_control_classic_entry_route_t* route = &entry->routes[index];
        const char* entry_target = s_entry_target_text(route->target);
        if (!entry_target[0] ||
            route->route_id[0] == '\0' ||
            strcmp(route->entry_target, entry_target) != 0 ||
            strcmp(route->package_id, entry->package->identity.object_id) != 0 ||
            strcmp(route->package_kind, expected_package_kind) != 0 ||
            !s_package_has_entry_target(entry->package, route->entry_target)) {
            return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                          "classic workspace entry route carries mismatched package or target information",
                          __FILE__, __LINE__, __func__);
        }
        if (route->project_family[0] == '\0' ||
            route->scheduler_lane[0] == '\0') {
            return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                          "classic workspace entry route is missing project or scheduler binding",
                          __FILE__, __LINE__, __func__);
        }
        if (route->required_object_count < 4 ||
            route->required_object_count > HALA_CONTROL_CLASSIC_ENTRY_MAX ||
            !s_route_has_required_object(route, "control_object") ||
            !s_route_has_required_object(route, "stability_margin_archive") ||
            !s_route_has_required_object(route, "frequency_response_record") ||
            !s_route_has_required_object(route, "explanation_report")) {
            return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                          "classic workspace entry route does not bind all frozen objects",
                          __FILE__, __LINE__, __func__);
        }
        if (!s_text_list_contains(route->diagnostic_tags,
                                  route->diagnostic_tag_count,
                                  s_entry_route_tag(route->target)) ||
            !s_text_list_contains(route->diagnostic_tags,
                                  route->diagnostic_tag_count,
                                  "frozen_package_route_bound")) {
            return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                          "classic workspace entry route is missing frozen route diagnostics",
                          __FILE__, __LINE__, __func__);
        }
    }
    return HALA_OK;
}

HALA_EXPORT const char* hala_control_classic_diagnostic_contract_id(void)
{
    return HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_ID;
}

HALA_EXPORT const char* hala_control_classic_diagnostic_contract_version(void)
{
    return HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_VERSION;
}

HALA_EXPORT int32_t hala_control_classic_diagnostic_shared_tag_count(void)
{
    return HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_diagnostic_shared_tags);
}

HALA_EXPORT const char* hala_control_classic_diagnostic_shared_tag(int32_t index)
{
    if (index < 0 || index >= hala_control_classic_diagnostic_shared_tag_count()) {
        return NULL;
    }
    return s_classic_control_diagnostic_shared_tags[index];
}

HALA_EXPORT int32_t hala_control_classic_diagnostic_formal_object_tag_count(
    const char* owner)
{
    const s_classic_control_formal_tag_set_t* tag_set = s_formal_tag_set(owner);
    return tag_set ? tag_set->tag_count : 0;
}

HALA_EXPORT const char* hala_control_classic_diagnostic_formal_object_tag(
    const char* owner,
    int32_t index)
{
    const s_classic_control_formal_tag_set_t* tag_set = s_formal_tag_set(owner);
    if (!tag_set || index < 0 || index >= tag_set->tag_count) {
        return NULL;
    }
    return tag_set->tags[index];
}

HALA_EXPORT int32_t hala_control_classic_diagnostic_acceptance_note_count(void)
{
    return HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_diagnostic_acceptance_notes);
}

HALA_EXPORT const char* hala_control_classic_diagnostic_acceptance_note(int32_t index)
{
    if (index < 0 || index >= hala_control_classic_diagnostic_acceptance_note_count()) {
        return NULL;
    }
    return s_classic_control_diagnostic_acceptance_notes[index];
}

HALA_EXPORT int32_t hala_control_classic_workspace_entry_tag_count(void)
{
    return HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workspace_entry_tags);
}

HALA_EXPORT const char* hala_control_classic_workspace_entry_tag(int32_t index)
{
    if (index < 0 || index >= hala_control_classic_workspace_entry_tag_count()) {
        return NULL;
    }
    return s_classic_control_workspace_entry_tags[index];
}

HALA_EXPORT int32_t hala_control_classic_workspace_route_tag_count(void)
{
    return HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workspace_route_tags);
}

HALA_EXPORT const char* hala_control_classic_workspace_route_tag(int32_t index)
{
    if (index < 0 || index >= hala_control_classic_workspace_route_tag_count()) {
        return NULL;
    }
    return s_classic_control_workspace_route_tags[index];
}

HALA_EXPORT int32_t hala_control_classic_whole_machine_entry_target_count(void)
{
    return HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_whole_machine_entry_targets);
}

HALA_EXPORT const char* hala_control_classic_whole_machine_entry_target(int32_t index)
{
    if (index < 0 || index >= hala_control_classic_whole_machine_entry_target_count()) {
        return NULL;
    }
    return s_classic_control_whole_machine_entry_targets[index];
}

HALA_EXPORT int32_t hala_control_classic_diagnostic_route_count(void)
{
    return HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_diagnostic_routes);
}

HALA_EXPORT hala_status_t hala_control_classic_diagnostic_route_get(
    int32_t index,
    hala_control_classic_diagnostic_route_t* out)
{
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic diagnostic route get received null output",
                      __FILE__, __LINE__, __func__);
    }
    memset(out, 0, sizeof(*out));
    if (index < 0 || index >= hala_control_classic_diagnostic_route_count()) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic diagnostic route get received an out-of-range index",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_text(out->route_id, sizeof(out->route_id),
                s_classic_control_diagnostic_routes[index].route_id);
    s_copy_text(out->target, sizeof(out->target),
                s_classic_control_diagnostic_routes[index].target);
    return HALA_OK;
}

HALA_EXPORT int32_t hala_control_classic_workspace_route_contract_count(void)
{
    return HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workspace_route_contracts);
}

HALA_EXPORT hala_status_t hala_control_classic_workspace_route_contract_get(
    int32_t index,
    hala_control_classic_workspace_route_contract_t* out)
{
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic workspace route contract get received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_workspace_route_contract(out, NULL);
    if (index < 0 || index >= hala_control_classic_workspace_route_contract_count()) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic workspace route contract get received an out-of-range index",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_workspace_route_contract(out, &s_classic_control_workspace_route_contracts[index]);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_workspace_route_contract_find(
    const char* route_id,
    hala_control_classic_workspace_route_contract_t* out)
{
    const s_classic_control_workspace_route_contract_def_t* def;
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic workspace route contract find received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_workspace_route_contract(out, NULL);
    if (!route_id || !route_id[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic workspace route contract find requires a route identifier",
                      __FILE__, __LINE__, __func__);
    }
    def = s_workspace_route_contract_def_by_id(route_id);
    if (!def) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic workspace route contract find could not locate the requested route identifier",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_workspace_route_contract(out, def);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_validate_diagnostic_contract(
    const hala_control_classic_package_t* package)
{
    int32_t target_index;
    if (!package || !package->control_object || !package->frequency_record ||
        !package->margin_archive || !package->report) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic diagnostic contract validate requires a complete package",
                      __FILE__, __LINE__, __func__);
    }
    if (package->control_object->identity.object_id[0] == '\0' ||
        package->frequency_record->identity.object_id[0] == '\0' ||
        package->margin_archive->identity.object_id[0] == '\0' ||
        package->report->identity.object_id[0] == '\0') {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic diagnostic contract validate requires frozen object identities",
                      __FILE__, __LINE__, __func__);
    }
    if (!s_validate_formal_owner_tags("control_object",
                                      package->control_object->diagnostic_tags,
                                      package->control_object->diagnostic_tag_count,
                                      NULL)) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic diagnostic contract control-object tags are incomplete or unexpected",
                      __FILE__, __LINE__, __func__);
    }
    if (!s_validate_formal_owner_tags("frequency_response_record",
                                      package->frequency_record->diagnostic_tags,
                                      package->frequency_record->diagnostic_tag_count,
                                      NULL)) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic diagnostic contract frequency-record tags are incomplete or unexpected",
                      __FILE__, __LINE__, __func__);
    }
    if (!s_validate_formal_owner_tags("stability_margin_archive",
                                      package->margin_archive->diagnostic_tags,
                                      package->margin_archive->diagnostic_tag_count,
                                      NULL)) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic diagnostic contract margin-archive tags are incomplete or unexpected",
                      __FILE__, __LINE__, __func__);
    }
    if (!s_validate_formal_owner_tags("explanation_report",
                                      package->report->diagnostic_tags,
                                      package->report->diagnostic_tag_count,
                                      NULL)) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic diagnostic contract explanation-report tags are incomplete or unexpected",
                      __FILE__, __LINE__, __func__);
    }
    if (!s_acceptance_notes_within_contract(&package->acceptance_gate, NULL)) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic diagnostic contract acceptance notes are outside the frozen contract",
                      __FILE__, __LINE__, __func__);
    }
    for (target_index = 0;
         target_index < hala_control_classic_whole_machine_entry_target_count();
         ++target_index) {
        if (!s_package_has_entry_target(package,
                                        s_classic_control_whole_machine_entry_targets[target_index])) {
            return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                          "classic diagnostic contract package entry targets are incomplete",
                          __FILE__, __LINE__, __func__);
        }
    }
    return HALA_OK;
}

HALA_EXPORT int32_t hala_control_classic_workflow_contract_count(void)
{
    return HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_workflow_contracts);
}

HALA_EXPORT hala_status_t hala_control_classic_workflow_contract_get(
    int32_t index,
    hala_control_classic_workflow_contract_t* out)
{
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic workflow contract get received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_workflow_contract(out, NULL);
    if (index < 0 || index >= hala_control_classic_workflow_contract_count()) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic workflow contract get received an out-of-range index",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_workflow_contract(out, &s_classic_control_workflow_contracts[index]);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_workflow_contract_find(
    const char* workflow_id,
    hala_control_classic_workflow_contract_t* out)
{
    const s_classic_control_workflow_contract_def_t* def;
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic workflow contract find received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_workflow_contract(out, NULL);
    if (!workflow_id || !workflow_id[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic workflow contract find requires a workflow identifier",
                      __FILE__, __LINE__, __func__);
    }
    def = s_workflow_contract_def_by_id(workflow_id);
    if (!def) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic workflow contract find could not locate the requested workflow identifier",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_workflow_contract(out, def);
    return HALA_OK;
}

HALA_EXPORT int32_t hala_control_classic_acceptance_gate_spec_count(
    int32_t public_only)
{
    return s_acceptance_gate_spec_count_filtered(public_only != 0);
}

HALA_EXPORT hala_status_t hala_control_classic_acceptance_gate_spec_get(
    int32_t index,
    int32_t public_only,
    hala_control_classic_acceptance_gate_spec_t* out)
{
    const s_classic_control_acceptance_gate_spec_def_t* def;
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic acceptance gate spec get received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_acceptance_gate_spec(out, NULL);
    def = s_acceptance_gate_spec_def_by_filtered_index(index, public_only != 0);
    if (!def) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic acceptance gate spec get received an out-of-range index",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_acceptance_gate_spec(out, def);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_acceptance_gate_spec_find(
    const char* gate_id,
    hala_control_classic_acceptance_gate_spec_t* out)
{
    const s_classic_control_acceptance_gate_spec_def_t* def;
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic acceptance gate spec find received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_acceptance_gate_spec(out, NULL);
    if (!gate_id || !gate_id[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic acceptance gate spec find requires a gate identifier",
                      __FILE__, __LINE__, __func__);
    }
    def = s_acceptance_gate_spec_def_by_id(gate_id);
    if (!def) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic acceptance gate spec find could not locate the requested gate identifier",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_acceptance_gate_spec(out, def);
    return HALA_OK;
}

HALA_EXPORT int32_t hala_control_classic_acceptance_case_count(
    int32_t public_only)
{
    return s_acceptance_case_count_filtered(public_only != 0);
}

HALA_EXPORT hala_status_t hala_control_classic_acceptance_case_get(
    int32_t index,
    int32_t public_only,
    hala_control_classic_acceptance_case_t* out)
{
    const s_classic_control_acceptance_case_def_t* def;
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic acceptance case get received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_acceptance_case(out, NULL);
    def = s_acceptance_case_def_by_filtered_index(index, public_only != 0);
    if (!def) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic acceptance case get received an out-of-range index",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_acceptance_case(out, def);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_acceptance_case_find(
    const char* case_id,
    hala_control_classic_acceptance_case_t* out)
{
    const s_classic_control_acceptance_case_def_t* def;
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic acceptance case find received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_acceptance_case(out, NULL);
    if (!case_id || !case_id[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic acceptance case find requires a case identifier",
                      __FILE__, __LINE__, __func__);
    }
    def = s_acceptance_case_def_by_id(case_id);
    if (!def) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic acceptance case find could not locate the requested case identifier",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_acceptance_case(out, def);
    return HALA_OK;
}

HALA_EXPORT void hala_control_classic_acceptance_case_report_reset(
    hala_control_classic_acceptance_case_report_t* out)
{
    if (out) {
        memset(out, 0, sizeof(*out));
    }
}

HALA_EXPORT void hala_control_classic_acceptance_evaluation_reset(
    hala_control_classic_acceptance_evaluation_t* out)
{
    if (out) {
        memset(out, 0, sizeof(*out));
    }
}

HALA_EXPORT int32_t hala_control_classic_acceptance_case_report_count(
    int32_t public_only)
{
    return s_acceptance_case_count_filtered(public_only != 0);
}

HALA_EXPORT hala_status_t hala_control_classic_acceptance_case_report_get(
    int32_t index,
    int32_t public_only,
    hala_control_classic_acceptance_case_report_t* out)
{
    const s_classic_control_acceptance_case_def_t* def;
    hala_status_t status;
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic acceptance case report get received null output",
                      __FILE__, __LINE__, __func__);
    }
    hala_control_classic_acceptance_case_report_reset(out);
    def = s_acceptance_case_def_by_filtered_index(index, public_only != 0);
    if (!def) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic acceptance case report get received an out-of-range index",
                      __FILE__, __LINE__, __func__);
    }
    status = s_build_acceptance_case_report(out, def);
    if (status != HALA_OK) {
        hala_control_classic_acceptance_case_report_reset(out);
        return s_fail(status, HALA_DOMAIN_CORE,
                      "classic acceptance case report get could not build the frozen case report",
                      __FILE__, __LINE__, __func__);
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_acceptance_case_report_find(
    const char* case_id,
    hala_control_classic_acceptance_case_report_t* out)
{
    const s_classic_control_acceptance_case_def_t* def;
    hala_status_t status;
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic acceptance case report find received null output",
                      __FILE__, __LINE__, __func__);
    }
    hala_control_classic_acceptance_case_report_reset(out);
    if (!case_id || !case_id[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic acceptance case report find requires a case identifier",
                      __FILE__, __LINE__, __func__);
    }
    def = s_acceptance_case_def_by_id(case_id);
    if (!def) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic acceptance case report find could not locate the requested case identifier",
                      __FILE__, __LINE__, __func__);
    }
    status = s_build_acceptance_case_report(out, def);
    if (status != HALA_OK) {
        hala_control_classic_acceptance_case_report_reset(out);
        return s_fail(status, HALA_DOMAIN_CORE,
                      "classic acceptance case report find could not build the frozen case report",
                      __FILE__, __LINE__, __func__);
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_acceptance_evaluation_build(
    int32_t public_only,
    hala_control_classic_acceptance_evaluation_t* out)
{
    int32_t case_index;
    int32_t workflow_covered[HALA_CONTROL_CLASSIC_TAG_MAX];
    int32_t package_kind_covered[HALA_CONTROL_CLASSIC_ENTRY_MAX];
    int32_t workflow_covered_count = 0;
    int32_t package_kind_covered_count = 0;
    int32_t public_case_count = 0;
    int32_t public_case_pass_count = 0;
    double frozen_asset_ready_sum = 0.0;

    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic acceptance evaluation build received null output",
                      __FILE__, __LINE__, __func__);
    }

    hala_control_classic_acceptance_evaluation_reset(out);
    memset(workflow_covered, 0, sizeof(workflow_covered));
    memset(package_kind_covered, 0, sizeof(package_kind_covered));
    out->public_only = public_only != 0;
    out->minimum_functional_completeness = HUGE_VAL;
    out->minimum_numeric_stability = HUGE_VAL;

    for (case_index = 0;
         case_index < hala_control_classic_acceptance_case_report_count(public_only);
         ++case_index) {
        hala_control_classic_acceptance_case_report_t* report =
            &out->case_reports[out->case_report_count];
        hala_status_t status =
            hala_control_classic_acceptance_case_report_get(case_index, public_only, report);
        int32_t workflow_index;
        int32_t package_kind_index;

        if (status != HALA_OK) {
            hala_control_classic_acceptance_evaluation_reset(out);
            return s_fail(status, HALA_DOMAIN_CORE,
                          "classic acceptance evaluation build could not assemble a case report",
                          __FILE__, __LINE__, __func__);
        }

        ++out->case_report_count;
        if (report->baseline_case.functional_completeness <
            out->minimum_functional_completeness) {
            out->minimum_functional_completeness =
                report->baseline_case.functional_completeness;
        }
        if (report->baseline_case.numeric_stability < out->minimum_numeric_stability) {
            out->minimum_numeric_stability = report->baseline_case.numeric_stability;
        }
        if (report->baseline_case.build_time_ms > out->maximum_build_time_ms) {
            out->maximum_build_time_ms = report->baseline_case.build_time_ms;
        }
        frozen_asset_ready_sum += report->frozen_asset_ready ? 1.0 : 0.0;

        if (report->case_record.public_case) {
            ++public_case_count;
            if (report->passed) {
                ++public_case_pass_count;
            }
        }

        if (report->workflow_coverage_ratio >= 1.0) {
            for (workflow_index = 0;
                 workflow_index < report->case_record.workflow_lane_count;
                 ++workflow_index) {
                int32_t known_index;
                for (known_index = 0;
                     known_index < hala_control_classic_workflow_contract_count();
                     ++known_index) {
                    if (strcmp(
                            report->case_record.workflow_lanes[workflow_index],
                            s_classic_control_workflow_contracts[known_index].workflow_id) == 0) {
                        workflow_covered[known_index] = 1;
                        break;
                    }
                }
            }
        }

        if (report->package_kind_match_ratio >= 1.0) {
            for (package_kind_index = 0;
                 package_kind_index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                                           s_classic_control_package_kinds);
                 ++package_kind_index) {
                if (strcmp(report->case_record.package_kind,
                           s_classic_control_package_kinds[package_kind_index]) == 0) {
                    package_kind_covered[package_kind_index] = 1;
                    break;
                }
            }
        }
    }

    if (out->case_report_count <= 0) {
        hala_control_classic_acceptance_evaluation_reset(out);
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic acceptance evaluation build requires at least one frozen case report",
                      __FILE__, __LINE__, __func__);
    }

    for (case_index = 0; case_index < hala_control_classic_workflow_contract_count(); ++case_index) {
        if (workflow_covered[case_index]) {
            ++workflow_covered_count;
        }
    }
    for (case_index = 0;
         case_index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_package_kinds);
         ++case_index) {
        if (package_kind_covered[case_index]) {
            ++package_kind_covered_count;
        }
    }

    out->workflow_coverage_ratio =
        (double)workflow_covered_count /
        (double)hala_control_classic_workflow_contract_count();
    out->package_kind_coverage_ratio =
        (double)package_kind_covered_count /
        (double)HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_package_kinds);
    out->frozen_asset_ready_ratio = frozen_asset_ready_sum / (double)out->case_report_count;
    out->public_case_pass_ratio =
        public_case_count > 0 ? (double)public_case_pass_count / (double)public_case_count : 0.0;
    out->passed = 1;

    for (case_index = 0;
         case_index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_acceptance_gate_specs);
         ++case_index) {
        const s_classic_control_acceptance_gate_spec_def_t* gate_def =
            &s_classic_control_acceptance_gate_specs[case_index];
        double actual = s_acceptance_evaluation_metric_value(out, gate_def->metric_id);
        if (!s_acceptance_metric_satisfies_gate(gate_def, actual)) {
            if (out->failing_gate_count <
                HALA_CONTROL_CLASSIC_FOUNDATION_ACCEPTANCE_GATE_MAX) {
                s_copy_text(
                    out->failing_gate_ids[out->failing_gate_count],
                    sizeof(out->failing_gate_ids[out->failing_gate_count]),
                    gate_def->gate_id);
                ++out->failing_gate_count;
            }
            out->passed = 0;
        }
    }

    for (case_index = 0; case_index < out->case_report_count; ++case_index) {
        if (!out->case_reports[case_index].passed) {
            out->passed = 0;
            break;
        }
    }
    if (out->workflow_coverage_ratio < 1.0 ||
        out->package_kind_coverage_ratio < 1.0 ||
        out->frozen_asset_ready_ratio < 1.0) {
        out->passed = 0;
    }

    return HALA_OK;
}

HALA_EXPORT int32_t hala_control_classic_shared_foundation_reuse_point_count(void)
{
    return HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_reuse_points);
}

HALA_EXPORT hala_status_t hala_control_classic_shared_foundation_reuse_point_get(
    int32_t index,
    hala_control_classic_shared_foundation_reuse_point_t* out)
{
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic reuse point get received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_reuse_point(out, NULL);
    if (index < 0 || index >= hala_control_classic_shared_foundation_reuse_point_count()) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic reuse point get received an out-of-range index",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_reuse_point(out, &s_classic_control_reuse_points[index]);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_shared_foundation_reuse_point_find(
    const char* reuse_id,
    hala_control_classic_shared_foundation_reuse_point_t* out)
{
    const s_classic_control_reuse_point_def_t* def;
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic reuse point find received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_reuse_point(out, NULL);
    if (!reuse_id || !reuse_id[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic reuse point find requires a reuse identifier",
                      __FILE__, __LINE__, __func__);
    }
    def = s_reuse_point_def_by_id(reuse_id);
    if (!def) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic reuse point find could not locate the requested reuse identifier",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_reuse_point(out, def);
    return HALA_OK;
}

HALA_EXPORT int32_t hala_control_classic_template_asset_count(void)
{
    return HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_template_assets);
}

HALA_EXPORT hala_status_t hala_control_classic_template_asset_get(
    int32_t index,
    hala_control_classic_template_asset_t* out)
{
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic template asset get received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_template_asset(out, NULL);
    if (index < 0 || index >= hala_control_classic_template_asset_count()) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic template asset get received an out-of-range index",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_template_asset(out, &s_classic_control_template_assets[index]);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_template_asset_find(
    const char* template_id,
    hala_control_classic_template_asset_t* out)
{
    const s_classic_control_template_asset_def_t* def;
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic template asset find received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_template_asset(out, NULL);
    if (!template_id || !template_id[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic template asset find requires a template identifier",
                      __FILE__, __LINE__, __func__);
    }
    def = s_template_asset_def_by_id(template_id);
    if (!def) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic template asset find could not locate the requested template identifier",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_template_asset(out, def);
    return HALA_OK;
}

HALA_EXPORT int32_t hala_control_classic_public_sample_package_count(void)
{
    return HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_public_sample_packages);
}

HALA_EXPORT hala_status_t hala_control_classic_public_sample_package_get(
    int32_t index,
    hala_control_classic_public_sample_package_t* out)
{
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic public sample package get received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_public_sample_package(out, NULL);
    if (index < 0 || index >= hala_control_classic_public_sample_package_count()) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic public sample package get received an out-of-range index",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_public_sample_package(out, &s_classic_control_public_sample_packages[index]);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_public_sample_package_find(
    const char* sample_id,
    hala_control_classic_public_sample_package_t* out)
{
    const s_classic_control_public_sample_package_def_t* def;
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic public sample package find received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_public_sample_package(out, NULL);
    if (!sample_id || !sample_id[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic public sample package find requires a sample identifier",
                      __FILE__, __LINE__, __func__);
    }
    def = s_public_sample_package_def_by_id(sample_id);
    if (!def) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic public sample package find could not locate the requested sample identifier",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_public_sample_package(out, def);
    return HALA_OK;
}

HALA_EXPORT int32_t hala_control_classic_formal_object_count(void)
{
    return HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_formal_objects);
}

HALA_EXPORT hala_status_t hala_control_classic_formal_object_get(
    int32_t index,
    hala_control_classic_formal_object_t* out)
{
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic formal object get received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_formal_object(out, NULL);
    if (index < 0 || index >= hala_control_classic_formal_object_count()) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic formal object get received an out-of-range index",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_formal_object(out, &s_classic_control_formal_objects[index]);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_formal_object_find(
    const char* object_id,
    hala_control_classic_formal_object_t* out)
{
    const s_classic_control_formal_object_def_t* def;
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic formal object find received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_formal_object(out, NULL);
    if (!object_id || !object_id[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic formal object find requires an object identifier",
                      __FILE__, __LINE__, __func__);
    }
    def = s_formal_object_def_by_id(object_id);
    if (!def) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic formal object find could not locate the requested object identifier",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_formal_object(out, def);
    return HALA_OK;
}

HALA_EXPORT int32_t hala_control_classic_formal_asset_pack_count(void)
{
    return HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_formal_asset_packs);
}

HALA_EXPORT hala_status_t hala_control_classic_formal_asset_pack_get(
    int32_t index,
    hala_control_classic_formal_asset_pack_t* out)
{
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic formal asset pack get received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_formal_asset_pack(out, NULL);
    if (index < 0 || index >= hala_control_classic_formal_asset_pack_count()) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic formal asset pack get received an out-of-range index",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_formal_asset_pack(out, &s_classic_control_formal_asset_packs[index]);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_formal_asset_pack_find(
    const char* pack_id,
    hala_control_classic_formal_asset_pack_t* out)
{
    const s_classic_control_formal_asset_pack_def_t* def;
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic formal asset pack find received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_formal_asset_pack(out, NULL);
    if (!pack_id || !pack_id[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic formal asset pack find requires a pack identifier",
                      __FILE__, __LINE__, __func__);
    }
    def = s_formal_asset_pack_def_by_id(pack_id);
    if (!def) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic formal asset pack find could not locate the requested pack identifier",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_formal_asset_pack(out, def);
    return HALA_OK;
}

HALA_EXPORT const char* hala_control_classic_performance_profile_id(void)
{
    return HALA_CONTROL_CLASSIC_PERFORMANCE_PROFILE_ID;
}

HALA_EXPORT const char* hala_control_classic_performance_measurement_policy(void)
{
    return HALA_CONTROL_CLASSIC_PERFORMANCE_MEASUREMENT_POLICY;
}

HALA_EXPORT int32_t hala_control_classic_performance_baseline_case_count(void)
{
    return HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_performance_baseline_cases);
}

HALA_EXPORT hala_status_t hala_control_classic_performance_baseline_case_get(
    int32_t index,
    hala_control_classic_performance_baseline_case_t* out)
{
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic performance baseline case get received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_performance_baseline_case(out, NULL);
    if (index < 0 || index >= hala_control_classic_performance_baseline_case_count()) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic performance baseline case get received an out-of-range index",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_performance_baseline_case(out, &s_classic_control_performance_baseline_cases[index]);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_performance_baseline_case_find(
    const char* case_id,
    hala_control_classic_performance_baseline_case_t* out)
{
    const s_classic_control_performance_baseline_case_def_t* def;
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic performance baseline case find received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_performance_baseline_case(out, NULL);
    if (!case_id || !case_id[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic performance baseline case find requires a case identifier",
                      __FILE__, __LINE__, __func__);
    }
    def = s_performance_baseline_case_def_by_id(case_id);
    if (!def) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic performance baseline case find could not locate the requested case identifier",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_performance_baseline_case(out, def);
    return HALA_OK;
}

HALA_EXPORT int32_t hala_control_classic_stage_deliverable_count(void)
{
    return HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_stage_deliverables);
}

HALA_EXPORT hala_status_t hala_control_classic_stage_deliverable_get(
    int32_t index,
    hala_control_classic_stage_deliverable_t* out)
{
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic stage deliverable get received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_stage_deliverable(out, NULL);
    if (index < 0 || index >= hala_control_classic_stage_deliverable_count()) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic stage deliverable get received an out-of-range index",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_stage_deliverable(out, &s_classic_control_stage_deliverables[index]);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_stage_deliverable_find(
    const char* deliverable_id,
    hala_control_classic_stage_deliverable_t* out)
{
    const s_classic_control_stage_deliverable_def_t* def;
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic stage deliverable find received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_stage_deliverable(out, NULL);
    if (!deliverable_id || !deliverable_id[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic stage deliverable find requires a deliverable identifier",
                      __FILE__, __LINE__, __func__);
    }
    def = s_stage_deliverable_def_by_id(deliverable_id);
    if (!def) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic stage deliverable find could not locate the requested deliverable identifier",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_stage_deliverable(out, def);
    return HALA_OK;
}

HALA_EXPORT int32_t hala_control_classic_capability_commitment_count(void)
{
    return HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_capability_commitments);
}

HALA_EXPORT hala_status_t hala_control_classic_capability_commitment_get(
    int32_t index,
    hala_control_classic_capability_commitment_t* out)
{
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic capability commitment get received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_capability_commitment(out, NULL);
    if (index < 0 || index >= hala_control_classic_capability_commitment_count()) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic capability commitment get received an out-of-range index",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_capability_commitment(out, &s_classic_control_capability_commitments[index]);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_capability_commitment_find(
    const char* capability_id,
    hala_control_classic_capability_commitment_t* out)
{
    const s_classic_control_capability_commitment_def_t* def;
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic capability commitment find received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_capability_commitment(out, NULL);
    if (!capability_id || !capability_id[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic capability commitment find requires a commitment identifier",
                      __FILE__, __LINE__, __func__);
    }
    def = s_capability_commitment_def_by_id(capability_id);
    if (!def) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic capability commitment find could not locate the requested commitment identifier",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_capability_commitment(out, def);
    return HALA_OK;
}

HALA_EXPORT int32_t hala_control_classic_relationship_contract_count(void)
{
    return HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_relationship_contracts);
}

HALA_EXPORT hala_status_t hala_control_classic_relationship_contract_get(
    int32_t index,
    hala_control_classic_relationship_contract_t* out)
{
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic relationship contract get received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_relationship_contract(out, NULL);
    if (index < 0 || index >= hala_control_classic_relationship_contract_count()) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic relationship contract get received an out-of-range index",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_relationship_contract(out, &s_classic_control_relationship_contracts[index]);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_relationship_contract_find(
    const char* relationship_id,
    hala_control_classic_relationship_contract_t* out)
{
    const s_classic_control_relationship_contract_def_t* def;
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic relationship contract find received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_relationship_contract(out, NULL);
    if (!relationship_id || !relationship_id[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic relationship contract find requires a relationship identifier",
                      __FILE__, __LINE__, __func__);
    }
    def = s_relationship_contract_def_by_id(relationship_id);
    if (!def) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic relationship contract find could not locate the requested relationship identifier",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_relationship_contract(out, def);
    return HALA_OK;
}

HALA_EXPORT int32_t hala_control_classic_delivery_checklist_item_count(void)
{
    return HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_delivery_checklist_items);
}

HALA_EXPORT hala_status_t hala_control_classic_delivery_checklist_item_get(
    int32_t index,
    hala_control_classic_delivery_checklist_item_t* out)
{
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic delivery checklist item get received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_delivery_checklist_item(out, NULL);
    if (index < 0 || index >= hala_control_classic_delivery_checklist_item_count()) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic delivery checklist item get received an out-of-range index",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_delivery_checklist_item(out, &s_classic_control_delivery_checklist_items[index]);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_delivery_checklist_item_find(
    const char* delivery_id,
    hala_control_classic_delivery_checklist_item_t* out)
{
    const s_classic_control_delivery_checklist_item_def_t* def;
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic delivery checklist item find received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_delivery_checklist_item(out, NULL);
    if (!delivery_id || !delivery_id[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic delivery checklist item find requires a delivery identifier",
                      __FILE__, __LINE__, __func__);
    }
    def = s_delivery_checklist_item_def_by_id(delivery_id);
    if (!def) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic delivery checklist item find could not locate the requested delivery identifier",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_delivery_checklist_item(out, def);
    return HALA_OK;
}

HALA_EXPORT int32_t hala_control_classic_user_role_profile_count(void)
{
    return HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_user_role_profiles);
}

HALA_EXPORT hala_status_t hala_control_classic_user_role_profile_get(
    int32_t index,
    hala_control_classic_user_role_profile_t* out)
{
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic user role profile get received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_user_role_profile(out, NULL);
    if (index < 0 || index >= hala_control_classic_user_role_profile_count()) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic user role profile get received an out-of-range index",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_user_role_profile(out, &s_classic_control_user_role_profiles[index]);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_user_role_profile_find(
    const char* role_id,
    hala_control_classic_user_role_profile_t* out)
{
    const s_classic_control_user_role_profile_def_t* def;
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic user role profile find received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_user_role_profile(out, NULL);
    if (!role_id || !role_id[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic user role profile find requires a role identifier",
                      __FILE__, __LINE__, __func__);
    }
    def = s_user_role_profile_def_by_id(role_id);
    if (!def) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic user role profile find could not locate the requested role identifier",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_user_role_profile(out, def);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_external_bridge_policy_get(
    hala_control_classic_external_bridge_policy_t* out)
{
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic external bridge policy get received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_external_bridge_policy(out, NULL);
    if (!s_external_bridge_policy_ready()) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic external bridge policy is incomplete",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_external_bridge_policy(out, &s_classic_control_external_bridge_policy);
    return HALA_OK;
}

HALA_EXPORT int32_t hala_control_classic_external_bridge_count(void)
{
    return HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_external_bridges);
}

HALA_EXPORT hala_status_t hala_control_classic_external_bridge_get(
    int32_t index,
    hala_control_classic_external_bridge_t* out)
{
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic external bridge get received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_external_bridge(out, NULL);
    if (index < 0 || index >= hala_control_classic_external_bridge_count()) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic external bridge get received an out-of-range index",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_external_bridge(out, &s_classic_control_external_bridges[index]);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_external_bridge_find(
    const char* bridge_id,
    hala_control_classic_external_bridge_t* out)
{
    const s_classic_control_external_bridge_def_t* def;
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic external bridge find received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_external_bridge(out, NULL);
    if (!bridge_id || !bridge_id[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic external bridge find requires a bridge identifier",
                      __FILE__, __LINE__, __func__);
    }
    def = s_external_bridge_def_by_id(bridge_id);
    if (!def) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic external bridge find could not locate the requested bridge identifier",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_external_bridge(out, def);
    return HALA_OK;
}

HALA_EXPORT int32_t hala_control_classic_promotion_rule_count(void)
{
    return HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_promotion_rules);
}

HALA_EXPORT hala_status_t hala_control_classic_promotion_rule_get(
    int32_t index,
    hala_control_classic_promotion_rule_t* out)
{
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic promotion rule get received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_promotion_rule(out, NULL);
    if (index < 0 || index >= hala_control_classic_promotion_rule_count()) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic promotion rule get received an out-of-range index",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_promotion_rule(out, &s_classic_control_promotion_rules[index]);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_promotion_rule_find(
    const char* capability_id,
    hala_control_classic_promotion_rule_t* out)
{
    const s_classic_control_promotion_rule_def_t* def;
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic promotion rule find received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_promotion_rule(out, NULL);
    if (!capability_id || !capability_id[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic promotion rule find requires a capability identifier",
                      __FILE__, __LINE__, __func__);
    }
    def = s_promotion_rule_def_by_id(capability_id);
    if (!def) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic promotion rule find could not locate the requested capability identifier",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_promotion_rule(out, def);
    return HALA_OK;
}

HALA_EXPORT void hala_control_classic_capability_promotion_status_reset(
    hala_control_classic_capability_promotion_status_t* out)
{
    if (out) {
        memset(out, 0, sizeof(*out));
    }
}

HALA_EXPORT int32_t hala_control_classic_capability_promotion_status_count(
    const char* target_stage)
{
    int32_t index;
    int32_t count = 0;
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_promotion_rules);
         ++index) {
        const s_classic_control_promotion_rule_def_t* def =
            &s_classic_control_promotion_rules[index];
        if (s_target_stage_matches(def->target_stage, target_stage)) {
            ++count;
        }
    }
    return count;
}

static hala_status_t s_capability_promotion_status_build(
    const s_classic_control_promotion_rule_def_t* def,
    hala_control_classic_capability_promotion_status_t* out)
{
    hala_control_classic_first_usable_readiness_report_t readiness;
    hala_status_t status;
    int32_t index;

    if (!def || !out) {
        return HALA_ERR_INVALID_ARG;
    }

    s_copy_promotion_status_base(out, def);
    if (strcmp(def->target_stage, "first_usable_capability") == 0) {
        status = hala_control_classic_first_usable_readiness_report_get(&readiness);
        if (status != HALA_OK) {
            return status;
        }
        if (!readiness.foundation_ready) {
            s_add_tag_unique(out->blocking_reasons,
                             &out->blocking_reason_count,
                             "foundation_freeze_gate");
        }
        if (!readiness.acceptance_all_passed) {
            s_add_tag_unique(out->blocking_reasons,
                             &out->blocking_reason_count,
                             "acceptance_evaluation");
        }
        if (readiness.blocking_bridge_count > 0) {
            s_add_tag_unique(out->blocking_reasons,
                             &out->blocking_reason_count,
                             "blocking_bridges");
            for (index = 0; index < readiness.blocking_bridge_count; ++index) {
                s_add_text_unique_limited(out->blocking_bridge_ids,
                                          &out->blocking_bridge_count,
                                          HALA_CONTROL_CLASSIC_ENTRY_MAX,
                                          readiness.blocking_bridge_ids[index]);
            }
        }
        s_copy_text(out->status,
                    sizeof(out->status),
                    out->blocking_reason_count == 0 ? "ready_to_promote" :
                                                      "blocked");
    } else {
        s_add_tag_unique(out->blocking_reasons,
                         &out->blocking_reason_count,
                         "target_stage_deferred");
        if (snprintf(out->status,
                     sizeof(out->status),
                     "deferred_to_%s",
                     def->target_stage) < 0) {
            return HALA_ERR_INVALID_ARG;
        }
        out->status[sizeof(out->status) - 1u] = '\0';
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_capability_promotion_status_get(
    int32_t index,
    const char* target_stage,
    hala_control_classic_capability_promotion_status_t* out)
{
    int32_t source_index;
    int32_t matched_index = 0;

    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic capability promotion status get received null output",
                      __FILE__, __LINE__, __func__);
    }
    hala_control_classic_capability_promotion_status_reset(out);
    if (index < 0) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic capability promotion status get received an out-of-range index",
                      __FILE__, __LINE__, __func__);
    }

    for (source_index = 0;
         source_index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_promotion_rules);
         ++source_index) {
        const s_classic_control_promotion_rule_def_t* def =
            &s_classic_control_promotion_rules[source_index];
        if (!s_target_stage_matches(def->target_stage, target_stage)) {
            continue;
        }
        if (matched_index == index) {
            hala_status_t status = s_capability_promotion_status_build(def, out);
            if (status != HALA_OK) {
                return s_fail(status, HALA_DOMAIN_CORE,
                              "classic capability promotion status get could not build status",
                              __FILE__, __LINE__, __func__);
            }
            return HALA_OK;
        }
        ++matched_index;
    }

    return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                  "classic capability promotion status get received an out-of-range index",
                  __FILE__, __LINE__, __func__);
}

HALA_EXPORT hala_status_t hala_control_classic_capability_promotion_status_find(
    const char* capability_id,
    hala_control_classic_capability_promotion_status_t* out)
{
    const s_classic_control_promotion_rule_def_t* def;
    hala_status_t status;

    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic capability promotion status find received null output",
                      __FILE__, __LINE__, __func__);
    }
    hala_control_classic_capability_promotion_status_reset(out);
    if (!capability_id || !capability_id[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic capability promotion status find requires a capability identifier",
                      __FILE__, __LINE__, __func__);
    }
    def = s_promotion_rule_def_by_id(capability_id);
    if (!def) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic capability promotion status find could not locate the requested capability identifier",
                      __FILE__, __LINE__, __func__);
    }
    status = s_capability_promotion_status_build(def, out);
    if (status != HALA_OK) {
        return s_fail(status, HALA_DOMAIN_CORE,
                      "classic capability promotion status find could not build status",
                      __FILE__, __LINE__, __func__);
    }
    return HALA_OK;
}

HALA_EXPORT int32_t hala_control_classic_reference_profile_count(void)
{
    return HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_reference_profiles);
}

HALA_EXPORT const char* hala_control_classic_reference_profile(int32_t index)
{
    if (index < 0 || index >= hala_control_classic_reference_profile_count()) {
        return NULL;
    }
    return s_classic_control_reference_profiles[index];
}

HALA_EXPORT int32_t hala_control_classic_frozen_object_count(void)
{
    return HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_frozen_objects);
}

HALA_EXPORT const char* hala_control_classic_frozen_object(int32_t index)
{
    if (index < 0 || index >= hala_control_classic_frozen_object_count()) {
        return NULL;
    }
    return s_classic_control_frozen_objects[index];
}

HALA_EXPORT int32_t hala_control_classic_foundation_backflow_target_count(void)
{
    return HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_foundation_backflow_targets);
}

HALA_EXPORT const char* hala_control_classic_foundation_backflow_target(int32_t index)
{
    if (index < 0 || index >= hala_control_classic_foundation_backflow_target_count()) {
        return NULL;
    }
    return s_classic_control_foundation_backflow_targets[index];
}

HALA_EXPORT hala_status_t hala_control_classic_foundation_writeback_document_read(
    const char* target_reference,
    char* buffer,
    size_t buffer_size,
    size_t* out_len)
{
    const s_classic_control_reuse_point_def_t* def;
    hala_status_t status;

    if (buffer == NULL || buffer_size == 0u) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic foundation writeback document read requires a non-empty buffer",
                      __FILE__, __LINE__, __func__);
    }
    buffer[0] = '\0';
    if (out_len != NULL) {
        *out_len = 0u;
    }
    def = s_reuse_point_def_by_writeback_target(target_reference);
    if (def == NULL) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic foundation writeback document read could not locate the requested target",
                      __FILE__, __LINE__, __func__);
    }
    status = s_foundation_writeback_document_format(def, buffer, buffer_size);
    if (status != HALA_OK) {
        return s_fail(status, HALA_DOMAIN_CORE,
                      "classic foundation writeback document read could not format the requested target",
                      __FILE__, __LINE__, __func__);
    }
    if (out_len != NULL) {
        *out_len = strlen(buffer);
    }
    return HALA_OK;
}

HALA_EXPORT int32_t hala_control_classic_frozen_asset_count(void)
{
    return HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_frozen_asset_paths);
}

HALA_EXPORT const char* hala_control_classic_frozen_asset_path_at(int32_t index)
{
    if (index < 0 || index >= hala_control_classic_frozen_asset_count()) {
        return NULL;
    }
    return s_classic_control_frozen_asset_paths[index];
}

HALA_EXPORT const char* hala_control_classic_foundation_asset_name(int32_t index)
{
    if (index < 0 ||
        index >= HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_foundation_asset_names)) {
        return NULL;
    }
    return s_classic_control_foundation_asset_names[index];
}

HALA_EXPORT hala_status_t hala_control_classic_frozen_asset_descriptor_get(
    int32_t index,
    hala_control_classic_frozen_asset_descriptor_t* out)
{
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic frozen asset descriptor get received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_frozen_asset_descriptor(out, NULL);
    if (index < 0 ||
        index >= HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_frozen_asset_descriptors)) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic frozen asset descriptor get received an out-of-range index",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_frozen_asset_descriptor(out, &s_classic_control_frozen_asset_descriptors[index]);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_frozen_asset_descriptor_find(
    const char* name,
    hala_control_classic_frozen_asset_descriptor_t* out)
{
    const s_classic_control_frozen_asset_descriptor_def_t* def;
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic frozen asset descriptor find received null output",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_frozen_asset_descriptor(out, NULL);
    if (!name || !name[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic frozen asset descriptor find requires an asset identifier",
                      __FILE__, __LINE__, __func__);
    }
    def = s_frozen_asset_descriptor_def_by_name(name);
    if (!def) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic frozen asset descriptor find could not locate the requested asset descriptor",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_frozen_asset_descriptor(out, def);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_foundation_asset_document_read(
    const char* asset_reference,
    const char* root_directory,
    char* buffer,
    size_t buffer_size,
    size_t* out_len)
{
    const s_classic_control_frozen_asset_descriptor_def_t* descriptor;
    char* output_path = NULL;
    char* data = NULL;
    size_t data_len = 0u;
    hala_status_t status;

    if (out_len != NULL) {
        *out_len = 0u;
    }
    if (!buffer || buffer_size == 0u) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic foundation asset document read received null buffer",
                      __FILE__, __LINE__, __func__);
    }
    buffer[0] = '\0';
    if (!asset_reference || !asset_reference[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic foundation asset document read requires an asset identifier",
                      __FILE__, __LINE__, __func__);
    }

    descriptor = s_frozen_asset_descriptor_def_by_name(asset_reference);
    if (!descriptor) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic foundation asset document read could not locate the requested asset descriptor",
                      __FILE__, __LINE__, __func__);
    }

    status = s_resolve_output_frozen_asset_path(descriptor, root_directory, &output_path);
    if (status == HALA_OK) {
        status = s_read_text_file(output_path, &data, &data_len);
    }
    if (status == HALA_OK && data_len + 1u > buffer_size) {
        status = HALA_ERR_INVALID_ARG;
    }
    if (status == HALA_OK) {
        memcpy(buffer, data, data_len);
        buffer[data_len] = '\0';
        if (out_len != NULL) {
            *out_len = data_len;
        }
    }

    hala_free(output_path);
    hala_free(data);

    if (status != HALA_OK) {
        return s_fail(status, HALA_DOMAIN_CORE,
                      "classic foundation asset document read failed",
                      __FILE__, __LINE__, __func__);
    }
    return HALA_OK;
}

static int32_t s_json_next_significant_char(const char* text,
                                            size_t text_len,
                                            size_t* index,
                                            int32_t* in_string,
                                            int32_t* escape,
                                            unsigned char* out_char)
{
    while (text != NULL && index != NULL && in_string != NULL && escape != NULL &&
           out_char != NULL && *index < text_len) {
        const unsigned char ch = (unsigned char)text[*index];
        (*index)++;
        if (!*in_string && isspace(ch)) {
            continue;
        }
        if (*in_string) {
            if (*escape) {
                *escape = 0;
            } else if (ch == '\\') {
                *escape = 1;
            } else if (ch == '"') {
                *in_string = 0;
            }
        } else if (ch == '"') {
            *in_string = 1;
        }
        *out_char = ch;
        return 1;
    }
    return 0;
}

static int32_t s_json_text_equal_ignoring_formatting(const char* lhs,
                                                     size_t lhs_len,
                                                     const char* rhs,
                                                     size_t rhs_len)
{
    size_t lhs_index = 0u;
    size_t rhs_index = 0u;
    int32_t lhs_in_string = 0;
    int32_t rhs_in_string = 0;
    int32_t lhs_escape = 0;
    int32_t rhs_escape = 0;
    unsigned char lhs_char = 0u;
    unsigned char rhs_char = 0u;

    if (lhs == NULL || rhs == NULL) {
        return 0;
    }

    for (;;) {
        const int32_t lhs_has_char = s_json_next_significant_char(
            lhs,
            lhs_len,
            &lhs_index,
            &lhs_in_string,
            &lhs_escape,
            &lhs_char);
        const int32_t rhs_has_char = s_json_next_significant_char(
            rhs,
            rhs_len,
            &rhs_index,
            &rhs_in_string,
            &rhs_escape,
            &rhs_char);
        if (lhs_has_char != rhs_has_char) {
            return 0;
        }
        if (!lhs_has_char) {
            return 1;
        }
        if (lhs_char != rhs_char) {
            return 0;
        }
    }
}

HALA_EXPORT hala_status_t hala_control_classic_foundation_asset_status(
    const char* asset_reference,
    const char* root_directory,
    hala_control_classic_asset_status_t* out)
{
    const s_classic_control_frozen_asset_descriptor_def_t* descriptor;
    char* input_path = NULL;
    char* output_path = NULL;
    char* expected_data = NULL;
    char* actual_data = NULL;
    size_t expected_len = 0u;
    size_t actual_len = 0u;
    hala_status_t status = HALA_OK;

    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic foundation asset status received null output",
                      __FILE__, __LINE__, __func__);
    }
    memset(out, 0, sizeof(*out));
    if (!asset_reference || !asset_reference[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic foundation asset status requires an asset identifier",
                      __FILE__, __LINE__, __func__);
    }

    descriptor = s_frozen_asset_descriptor_def_by_name(asset_reference);
    if (!descriptor) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic foundation asset status could not locate the requested asset descriptor",
                      __FILE__, __LINE__, __func__);
    }

    s_copy_text(out->asset_id, sizeof(out->asset_id), descriptor->asset_id);
    s_copy_text(out->asset_path, sizeof(out->asset_path), descriptor->file_asset);

    status = s_resolve_output_frozen_asset_path(descriptor, root_directory, &output_path);
    if (status != HALA_OK) {
        goto cleanup;
    }

    s_copy_text(out->resolved_path, sizeof(out->resolved_path), output_path);
    out->exists = s_file_exists(output_path);
    if (!out->exists) {
        s_copy_text(out->drift_fields[0], sizeof(out->drift_fields[0]), "missing");
        out->drift_field_count = 1;
        goto cleanup;
    }

    status = s_resolve_existing_frozen_asset_path(descriptor, &input_path);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = s_read_text_file(input_path, &expected_data, &expected_len);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = s_read_text_file(output_path, &actual_data, &actual_len);
    if (status != HALA_OK) {
        goto cleanup;
    }

    if (s_json_text_equal_ignoring_formatting(
            expected_data,
            expected_len,
            actual_data,
            actual_len)) {
        out->in_sync = 1;
    } else {
        s_copy_text(out->drift_fields[0], sizeof(out->drift_fields[0]), "document");
        out->drift_field_count = 1;
    }

cleanup:
    hala_free(input_path);
    hala_free(output_path);
    hala_free(expected_data);
    hala_free(actual_data);

    if (status != HALA_OK) {
        return s_fail(status, HALA_DOMAIN_CORE,
                      "classic foundation asset status check failed",
                      __FILE__, __LINE__, __func__);
    }
    return HALA_OK;
}

HALA_EXPORT void hala_control_classic_foundation_asset_sync_report_init(
    hala_control_classic_asset_sync_report_t* out)
{
    if (out != NULL) {
        memset(out, 0, sizeof(*out));
    }
}

HALA_EXPORT hala_status_t hala_control_classic_verify_foundation_assets(
    const char* root_directory,
    hala_control_classic_asset_sync_report_t* out)
{
    char* asset_root = NULL;
    int32_t index;
    int32_t frozen_asset_count;
    hala_status_t status;

    if (out == NULL) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic foundation asset verification received null output",
                      __FILE__, __LINE__, __func__);
    }

    hala_control_classic_foundation_asset_sync_report_init(out);
    status = s_resolve_output_asset_root(root_directory, &asset_root);
    if (status != HALA_OK) {
        return s_fail(status, HALA_DOMAIN_CORE,
                      "classic foundation asset verification could not resolve asset root",
                      __FILE__, __LINE__, __func__);
    }
    s_copy_text(out->root_path, sizeof(out->root_path), asset_root);
    hala_free(asset_root);

    frozen_asset_count = hala_control_classic_frozen_asset_count();
    if (frozen_asset_count <= 0 ||
        frozen_asset_count > HALA_CONTROL_CLASSIC_FOUNDATION_ASSET_MAX) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic foundation asset verification exceeded the report capacity",
                      __FILE__, __LINE__, __func__);
    }

    for (index = 0; index < frozen_asset_count; ++index) {
        hala_control_classic_frozen_asset_descriptor_t descriptor;
        hala_control_classic_asset_status_t* asset_status = NULL;

        memset(&descriptor, 0, sizeof(descriptor));
        status = hala_control_classic_frozen_asset_descriptor_get(index, &descriptor);
        if (status != HALA_OK) {
            return s_fail(status, HALA_DOMAIN_CORE,
                          "classic foundation asset verification could not load a descriptor",
                          __FILE__, __LINE__, __func__);
        }

        asset_status = &out->asset_statuses[out->asset_status_count++];
        status = hala_control_classic_foundation_asset_status(
            descriptor.asset_id,
            root_directory,
            asset_status);
        if (status != HALA_OK) {
            return s_fail(status, HALA_DOMAIN_CORE,
                          "classic foundation asset verification could not inspect an asset",
                          __FILE__, __LINE__, __func__);
        }

        if (!asset_status->exists) {
            s_asset_sync_report_add_path(out->missing_assets,
                                         &out->missing_asset_count,
                                         HALA_CONTROL_CLASSIC_FOUNDATION_ASSET_MAX,
                                         asset_status->asset_path);
            s_asset_sync_report_add_path(out->drifted_assets,
                                         &out->drifted_asset_count,
                                         HALA_CONTROL_CLASSIC_FOUNDATION_ASSET_MAX,
                                         asset_status->asset_path);
            continue;
        }

        if (!asset_status->in_sync) {
            s_asset_sync_report_add_path(out->drifted_assets,
                                         &out->drifted_asset_count,
                                         HALA_CONTROL_CLASSIC_FOUNDATION_ASSET_MAX,
                                         asset_status->asset_path);
        }
    }

    out->checked_asset_count = out->asset_status_count;
    out->in_sync = (out->missing_asset_count == 0 && out->drifted_asset_count == 0) ? 1 : 0;

    if (out->missing_asset_count > 0) {
        s_asset_sync_report_add_diagnostic(
            out,
            "HALA_CONTROL_RESOURCE_ASSETS_MISSING",
            "warning",
            "one or more classic-control foundation assets are missing from the selected root");
    }
    if (out->drifted_asset_count > 0) {
        s_asset_sync_report_add_diagnostic(
            out,
            "HALA_CONTROL_RESOURCE_ASSET_DRIFT",
            "warning",
            "one or more classic-control foundation assets have drifted from the frozen document contract");
    }
    if (out->diagnostic_count == 0) {
        s_asset_sync_report_add_diagnostic(
            out,
            "HALA_CONTROL_RESOURCE_ASSETS_IN_SYNC",
            "info",
            "all classic-control foundation assets match the frozen document contract");
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_foundation_asset_sync_report_validate(
    const hala_control_classic_asset_sync_report_t* report)
{
    int32_t index;
    int32_t frozen_asset_count;

    if (report == NULL) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic foundation asset sync report validate received null input",
                      __FILE__, __LINE__, __func__);
    }

    frozen_asset_count = hala_control_classic_frozen_asset_count();
    if (frozen_asset_count <= 0 ||
        frozen_asset_count > HALA_CONTROL_CLASSIC_FOUNDATION_ASSET_MAX ||
        report->checked_asset_count != frozen_asset_count ||
        report->asset_status_count != frozen_asset_count ||
        report->checked_asset_count != report->asset_status_count ||
        report->missing_asset_count < 0 ||
        report->missing_asset_count > HALA_CONTROL_CLASSIC_FOUNDATION_ASSET_MAX ||
        report->drifted_asset_count < 0 ||
        report->drifted_asset_count > HALA_CONTROL_CLASSIC_FOUNDATION_ASSET_MAX ||
        report->diagnostic_count <= 0 ||
        report->diagnostic_count > HALA_CONTROL_CLASSIC_REFERENCE_MAX ||
        report->in_sync !=
            ((report->missing_asset_count == 0 && report->drifted_asset_count == 0) ? 1 : 0)) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic foundation asset sync report is internally inconsistent",
                      __FILE__, __LINE__, __func__);
    }

    for (index = 0; index < report->asset_status_count; ++index) {
        const hala_control_classic_asset_status_t* status = &report->asset_statuses[index];

        if (status->asset_id[0] == '\0' ||
            status->asset_path[0] == '\0' ||
            status->resolved_path[0] == '\0' ||
            status->drift_field_count < 0 ||
            status->drift_field_count > HALA_CONTROL_CLASSIC_TAG_MAX) {
            return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                          "classic foundation asset sync report contains an invalid asset status",
                          __FILE__, __LINE__, __func__);
        }
        if (status->in_sync) {
            if (!status->exists || status->drift_field_count != 0) {
                return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                              "classic foundation asset sync report marked an invalid asset as in sync",
                              __FILE__, __LINE__, __func__);
            }
        } else if (status->drift_field_count <= 0) {
            return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                          "classic foundation asset sync report lost drift metadata",
                          __FILE__, __LINE__, __func__);
        }
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_foundation_asset_sync_report_format(
    const hala_control_classic_asset_sync_report_t* report,
    char* buffer,
    size_t buffer_size)
{
    int32_t index;
    size_t used = 0u;
    hala_status_t status;

    if (report == NULL || buffer == NULL || buffer_size == 0u) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic foundation asset sync report format received null pointer",
                      __FILE__, __LINE__, __func__);
    }

    status = hala_control_classic_foundation_asset_sync_report_validate(report);
    if (status != HALA_OK) {
        return status;
    }

    buffer[0] = '\0';
    status = s_append_buffer(buffer,
                             buffer_size,
                             &used,
                             "RootPath: %s\nCheckedAssets: %d\nInSync: %s\nMissingAssets: %d\nDriftedAssets: %d\nDiagnostics: %d\n",
                             report->root_path,
                             report->checked_asset_count,
                             report->in_sync ? "yes" : "no",
                             report->missing_asset_count,
                             report->drifted_asset_count,
                             report->diagnostic_count);
    if (status != HALA_OK) {
        return status;
    }

    for (index = 0; index < report->missing_asset_count; ++index) {
        status = s_append_buffer(buffer,
                                 buffer_size,
                                 &used,
                                 "Missing[%d]: %s\n",
                                 index,
                                 report->missing_assets[index]);
        if (status != HALA_OK) {
            return status;
        }
    }

    for (index = 0; index < report->drifted_asset_count; ++index) {
        status = s_append_buffer(buffer,
                                 buffer_size,
                                 &used,
                                 "Drifted[%d]: %s\n",
                                 index,
                                 report->drifted_assets[index]);
        if (status != HALA_OK) {
            return status;
        }
    }

    for (index = 0; index < report->asset_status_count; ++index) {
        const hala_control_classic_asset_status_t* asset_status =
            &report->asset_statuses[index];
        const char* drift =
            asset_status->drift_field_count > 0 ? asset_status->drift_fields[0] : "-";

        status = s_append_buffer(buffer,
                                 buffer_size,
                                 &used,
                                 "AssetStatus[%d]: %s exists=%s in_sync=%s drift=%s\n",
                                 index,
                                 asset_status->asset_path,
                                 asset_status->exists ? "yes" : "no",
                                 asset_status->in_sync ? "yes" : "no",
                                 drift);
        if (status != HALA_OK) {
            return status;
        }
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_write_foundation_asset_sync_report_document(
    const hala_control_classic_asset_sync_report_t* report,
    const char* output_path)
{
    char buffer[32768];
    hala_status_t status;

    memset(buffer, 0, sizeof(buffer));
    status = hala_control_classic_foundation_asset_sync_report_format(
        report,
        buffer,
        sizeof(buffer));
    if (status != HALA_OK) {
        return s_fail(status, HALA_DOMAIN_CORE,
                      "classic foundation asset sync report document write could not format the report",
                      __FILE__, __LINE__, __func__);
    }
    status = s_write_text_file(output_path, buffer, strlen(buffer));
    if (status != HALA_OK) {
        return s_fail(status, HALA_DOMAIN_CORE,
                      "classic foundation asset sync report document write could not write the document",
                      __FILE__, __LINE__, __func__);
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_write_foundation_asset_document(
    const char* asset_reference,
    const char* root_directory,
    char* out_written_path,
    size_t out_written_path_size)
{
    const s_classic_control_frozen_asset_descriptor_def_t* descriptor;
    char* input_path = NULL;
    char* output_path = NULL;
    char* data = NULL;
    size_t data_len = 0u;
    hala_status_t status;

    if (out_written_path != NULL) {
        if (out_written_path_size == 0u) {
            return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                          "classic foundation asset write received an empty output-path buffer",
                          __FILE__, __LINE__, __func__);
        }
        out_written_path[0] = '\0';
    }
    if (!asset_reference || !asset_reference[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic foundation asset write requires an asset identifier",
                      __FILE__, __LINE__, __func__);
    }

    descriptor = s_frozen_asset_descriptor_def_by_name(asset_reference);
    if (!descriptor) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic foundation asset write could not locate the requested asset descriptor",
                      __FILE__, __LINE__, __func__);
    }

    status = s_resolve_existing_frozen_asset_path(descriptor, &input_path);
    if (status == HALA_OK) {
        status = s_read_text_file(input_path, &data, &data_len);
    }
    if (status == HALA_OK) {
        status = s_resolve_output_frozen_asset_path(descriptor, root_directory, &output_path);
    }
    if (status == HALA_OK) {
        status = s_write_text_file(output_path, data, data_len);
    }
    if (status == HALA_OK && out_written_path != NULL) {
        s_copy_text(out_written_path, out_written_path_size, output_path);
    }

    hala_free(input_path);
    hala_free(output_path);
    hala_free(data);

    if (status != HALA_OK) {
        return s_fail(status, HALA_DOMAIN_CORE,
                      "classic control foundation single-asset materialization failed",
                      __FILE__, __LINE__, __func__);
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_write_foundation_assets(
    const char* root_directory,
    int32_t* out_written_count)
{
    int32_t index;
    int32_t written_count = 0;

    if (out_written_count != NULL) {
        *out_written_count = 0;
    }

    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_frozen_asset_descriptors);
         ++index) {
        hala_status_t status = hala_control_classic_write_foundation_asset_document(
            s_classic_control_frozen_asset_descriptors[index].asset_id,
            root_directory,
            NULL,
            0u);

        if (status != HALA_OK) {
            return s_fail(
                status,
                HALA_DOMAIN_CORE,
                "classic control foundation asset materialization failed",
                __FILE__,
                __LINE__,
                __func__);
        }

        ++written_count;
    }

    if (out_written_count != NULL) {
        *out_written_count = written_count;
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_write_foundation_writeback_document(
    const char* target_reference,
    const char* root_directory,
    char* out_written_path,
    size_t out_written_path_size)
{
    const s_classic_control_reuse_point_def_t* def;
    char buffer[16384];
    char* output_root = NULL;
    char* output_path = NULL;
    hala_status_t status;

    if (out_written_path != NULL) {
        if (out_written_path_size == 0u) {
            return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                          "classic foundation writeback document write received an empty output-path buffer",
                          __FILE__, __LINE__, __func__);
        }
        out_written_path[0] = '\0';
    }

    def = s_reuse_point_def_by_writeback_target(target_reference);
    if (def == NULL) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic foundation writeback document write could not locate the requested target",
                      __FILE__, __LINE__, __func__);
    }

    status = s_foundation_writeback_document_format(def, buffer, sizeof(buffer));
    if (status == HALA_OK) {
        status = s_resolve_output_writeback_root(root_directory, &output_root);
    }
    if (status == HALA_OK) {
        status = s_path_join(output_root, def->writeback_target, &output_path);
    }
    if (status == HALA_OK) {
        status = s_write_text_file(output_path, buffer, strlen(buffer));
    }
    if (status == HALA_OK && out_written_path != NULL) {
        s_copy_text(out_written_path, out_written_path_size, output_path);
    }

    hala_free(output_root);
    hala_free(output_path);

    if (status != HALA_OK) {
        return s_fail(status, HALA_DOMAIN_CORE,
                      "classic foundation writeback document materialization failed",
                      __FILE__, __LINE__, __func__);
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_write_foundation_writeback_documents(
    const char* root_directory,
    int32_t* out_written_count)
{
    int32_t index;
    int32_t written_count = 0;

    if (out_written_count != NULL) {
        *out_written_count = 0;
    }

    for (index = 0; index < hala_control_classic_foundation_backflow_target_count(); ++index) {
        hala_status_t status = hala_control_classic_write_foundation_writeback_document(
            hala_control_classic_foundation_backflow_target(index),
            root_directory,
            NULL,
            0u);

        if (status != HALA_OK) {
            return s_fail(status, HALA_DOMAIN_CORE,
                          "classic foundation writeback document batch materialization failed",
                          __FILE__, __LINE__, __func__);
        }
        ++written_count;
    }

    if (out_written_count != NULL) {
        *out_written_count = written_count;
    }
    return HALA_OK;
}

HALA_EXPORT void hala_control_classic_foundation_freeze_gate_report_reset(
    hala_control_classic_foundation_freeze_gate_report_t* out)
{
    if (out != NULL) {
        memset(out, 0, sizeof(*out));
    }
}

HALA_EXPORT hala_status_t hala_control_classic_foundation_freeze_gate_report_build(
    const hala_control_classic_workspace_entry_t* entry,
    hala_control_classic_foundation_freeze_gate_report_t* out)
{
    hala_control_classic_acceptance_evaluation_t acceptance;
    hala_control_classic_asset_sync_report_t asset_sync_report;
    hala_status_t status;
    int32_t acceptance_ready;
    int32_t foundation_static_metadata_ready;
    int32_t workspace_entry_ready;
    int32_t workspace_routes_ready;
    int32_t diagnostic_contract_ready;
    int32_t asset_sync_ready;

    if (!entry || !out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic foundation freeze gate report build received null pointer",
                      __FILE__, __LINE__, __func__);
    }
    if (!entry->package) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic foundation freeze gate report build requires a workspace entry package",
                      __FILE__, __LINE__, __func__);
    }

    hala_control_classic_foundation_freeze_gate_report_reset(out);
    memset(&acceptance, 0, sizeof(acceptance));
    memset(&asset_sync_report, 0, sizeof(asset_sync_report));

    status = hala_control_classic_acceptance_evaluation_build(0, &acceptance);
    if (status != HALA_OK) {
        return s_fail(status, HALA_DOMAIN_CORE,
                      "classic foundation freeze gate report build could not build acceptance evaluation",
                      __FILE__, __LINE__, __func__);
    }
    status = hala_control_classic_verify_foundation_assets(NULL, &asset_sync_report);
    if (status != HALA_OK) {
        return s_fail(status, HALA_DOMAIN_CORE,
                      "classic foundation freeze gate report build could not verify frozen assets",
                      __FILE__, __LINE__, __func__);
    }

    acceptance_ready = acceptance.passed ? 1 : 0;
    foundation_static_metadata_ready = s_foundation_static_metadata_ready();
    workspace_entry_ready = hala_control_classic_workspace_entry_validate(entry) == HALA_OK;
    workspace_routes_ready = s_foundation_freeze_workspace_routes_ready(entry);
    diagnostic_contract_ready =
        hala_control_classic_validate_diagnostic_contract(entry->package) == HALA_OK;
    asset_sync_ready =
        asset_sync_report.in_sync &&
        asset_sync_report.checked_asset_count == hala_control_classic_frozen_asset_count();

    s_copy_text(out->packet_id, sizeof(out->packet_id), HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_ID);
    s_copy_text(out->stage_name, sizeof(out->stage_name), "foundation_freeze");
    out->workflow_coverage_ratio = acceptance.workflow_coverage_ratio;
    out->package_kind_coverage_ratio = acceptance.package_kind_coverage_ratio;
    out->frozen_asset_ready_ratio = asset_sync_ready ? 1.0 : 0.0;
    out->diagnostic_contract_ratio = diagnostic_contract_ready ? 1.0 : 0.0;
    out->public_case_pass_ratio = acceptance.public_case_pass_ratio;
    out->route_contract_ready_ratio = workspace_routes_ready ? 1.0 : 0.0;
    out->checked_asset_count = asset_sync_report.checked_asset_count;
    out->route_contract_count = hala_control_classic_workspace_route_contract_count();

    s_foundation_freeze_gate_report_add_check(
        out, "acceptance_evaluation", acceptance_ready);
    s_foundation_freeze_gate_report_add_check(
        out, "foundation_static_metadata", foundation_static_metadata_ready);
    s_foundation_freeze_gate_report_add_check(
        out, "workspace_entry", workspace_entry_ready);
    s_foundation_freeze_gate_report_add_check(
        out, "workspace_routes", workspace_routes_ready);
    s_foundation_freeze_gate_report_add_check(
        out, "diagnostic_contract", diagnostic_contract_ready);
    s_foundation_freeze_gate_report_add_check(
        out, "frozen_assets", asset_sync_ready);

    out->ready = (out->failed_check_count == 0) ? 1 : 0;
    s_copy_text(out->status,
                sizeof(out->status),
                out->ready ? "ready" : "blocked");
    out->diagnostic_count = asset_sync_report.diagnostic_count + out->check_count + 1;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_foundation_freeze_validate(
    const hala_control_classic_workspace_entry_t* entry)
{
    hala_status_t status;
    int32_t index;
    if (!entry || !entry->package) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic foundation freeze validate requires a workspace entry and package",
                      __FILE__, __LINE__, __func__);
    }
    status = hala_control_classic_workspace_entry_validate(entry);
    if (status != HALA_OK) return status;
    status = hala_control_classic_validate_diagnostic_contract(entry->package);
    if (status != HALA_OK) return status;
    if (strcmp(entry->workspace_entry_id, HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID) != 0) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic foundation freeze workspace entry id does not match the frozen contract",
                      __FILE__, __LINE__, __func__);
    }
    if (hala_control_classic_reference_profile_count() <= 0 ||
        hala_control_classic_foundation_backflow_target_count() <= 0 ||
        hala_control_classic_frozen_asset_count() <= 0 ||
        hala_control_classic_workspace_route_contract_count() <= 0 ||
        hala_control_classic_workflow_contract_count() <= 0 ||
        hala_control_classic_acceptance_gate_spec_count(0) <= 0 ||
        hala_control_classic_acceptance_gate_spec_count(1) <= 0 ||
        hala_control_classic_acceptance_case_count(0) <= 0 ||
        hala_control_classic_acceptance_case_count(1) <= 0 ||
        hala_control_classic_shared_foundation_reuse_point_count() <= 0 ||
        hala_control_classic_template_asset_count() <= 0 ||
        hala_control_classic_public_sample_package_count() <= 0 ||
        hala_control_classic_performance_baseline_case_count() <= 0 ||
        hala_control_classic_stage_deliverable_count() <= 0 ||
        hala_control_classic_capability_commitment_count() <= 0 ||
        hala_control_classic_relationship_contract_count() <= 0 ||
        hala_control_classic_delivery_checklist_item_count() <= 0 ||
        hala_control_classic_user_role_profile_count() <= 0 ||
        hala_control_classic_external_bridge_count() <= 0 ||
        hala_control_classic_promotion_rule_count() <= 0 ||
        hala_control_classic_performance_profile_id()[0] == '\0' ||
        hala_control_classic_performance_measurement_policy()[0] == '\0' ||
        !s_external_bridge_policy_ready() ||
        !s_frozen_asset_path_ready(hala_control_classic_workspace_entry_asset_path())) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic foundation freeze static metadata is incomplete",
                      __FILE__, __LINE__, __func__);
    }
    for (index = 0; index < hala_control_classic_frozen_asset_count(); ++index) {
        int32_t other_index;
        const char* asset_name = hala_control_classic_foundation_asset_name(index);
        const char* asset_path = hala_control_classic_frozen_asset_path_at(index);
        if (!asset_name || !asset_name[0] || !asset_path || !asset_path[0]) {
            return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                          "classic foundation freeze asset bundle contains empty entries",
                          __FILE__, __LINE__, __func__);
        }
        if (!s_frozen_asset_descriptor_def_by_name(asset_name) ||
            !s_frozen_asset_descriptor_def_by_name(asset_path)) {
            return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                          "classic foundation freeze asset descriptors are incomplete",
                          __FILE__, __LINE__, __func__);
        }
        for (other_index = index + 1;
             other_index < hala_control_classic_frozen_asset_count();
             ++other_index) {
            const char* other_asset_path =
                hala_control_classic_frozen_asset_path_at(other_index);
            if (other_asset_path && strcmp(asset_path, other_asset_path) == 0) {
                return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                              "classic foundation freeze asset bundle contains duplicate paths",
                              __FILE__, __LINE__, __func__);
            }
        }
    }
    for (index = 0; index < hala_control_classic_workspace_entry_tag_count(); ++index) {
        if (!s_workspace_entry_ready_tag_present(
                entry,
                s_classic_control_workspace_entry_tags[index])) {
            return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                          "classic foundation freeze workspace readiness tags are incomplete",
                          __FILE__, __LINE__, __func__);
        }
    }
    if (entry->route_count != hala_control_classic_workspace_route_contract_count()) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic foundation freeze route count does not match the frozen contract",
                      __FILE__, __LINE__, __func__);
    }
    for (index = 0; index < hala_control_classic_workspace_route_contract_count(); ++index) {
        const hala_control_classic_entry_route_t* route =
            s_workspace_route_by_target(
                entry,
                s_classic_control_workspace_route_contracts[index].target);
        if (!route || !s_workspace_route_matches_contract(route)) {
            return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                          "classic foundation freeze route contracts do not match the frozen workspace entry contract",
                          __FILE__, __LINE__, __func__);
        }
    }
    for (index = 0; index < hala_control_classic_workspace_route_contract_count(); ++index) {
        if (!s_workspace_route_contract_definition_ready(
                &s_classic_control_workspace_route_contracts[index])) {
            return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                          "classic foundation freeze workspace route contracts are inconsistent",
                          __FILE__, __LINE__, __func__);
        }
    }
    for (index = 0; index < hala_control_classic_shared_foundation_reuse_point_count(); ++index) {
        if (!s_reuse_point_definition_ready(&s_classic_control_reuse_points[index])) {
            return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                          "classic foundation freeze shared-foundation reuse metadata is inconsistent",
                          __FILE__, __LINE__, __func__);
        }
    }
    for (index = 0; index < hala_control_classic_workflow_contract_count(); ++index) {
        if (!s_workflow_contract_definition_ready(
                &s_classic_control_workflow_contracts[index])) {
            return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                          "classic foundation freeze workflow contracts are inconsistent",
                          __FILE__, __LINE__, __func__);
        }
    }
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_acceptance_gate_specs);
         ++index) {
        if (!s_acceptance_gate_spec_definition_ready(
                &s_classic_control_acceptance_gate_specs[index])) {
            return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                          "classic foundation freeze acceptance gate metadata is inconsistent",
                          __FILE__, __LINE__, __func__);
        }
    }
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_acceptance_cases);
         ++index) {
        if (!s_acceptance_case_definition_ready(
                &s_classic_control_acceptance_cases[index])) {
            return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                          "classic foundation freeze acceptance case metadata is inconsistent",
                          __FILE__, __LINE__, __func__);
        }
    }
    for (index = 0; index < hala_control_classic_template_asset_count(); ++index) {
        if (!s_template_asset_definition_ready(&s_classic_control_template_assets[index])) {
            return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                          "classic foundation freeze template metadata is inconsistent",
                          __FILE__, __LINE__, __func__);
        }
    }
    for (index = 0; index < hala_control_classic_public_sample_package_count(); ++index) {
        if (!s_public_sample_package_definition_ready(
                &s_classic_control_public_sample_packages[index])) {
            return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                          "classic foundation freeze public sample metadata is inconsistent",
                          __FILE__, __LINE__, __func__);
        }
    }
    for (index = 0; index < hala_control_classic_performance_baseline_case_count(); ++index) {
        if (!s_performance_baseline_case_definition_ready(
                &s_classic_control_performance_baseline_cases[index])) {
            return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                          "classic foundation freeze performance baselines are inconsistent",
                          __FILE__, __LINE__, __func__);
        }
    }
    for (index = 0; index < hala_control_classic_stage_deliverable_count(); ++index) {
        if (!s_stage_deliverable_definition_ready(
                &s_classic_control_stage_deliverables[index])) {
            return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                          "classic foundation freeze stage deliverables are inconsistent",
                          __FILE__, __LINE__, __func__);
        }
    }
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_capability_commitments);
         ++index) {
        if (!s_capability_commitment_definition_ready(
                &s_classic_control_capability_commitments[index])) {
            return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                          "classic foundation freeze capability commitments are inconsistent",
                          __FILE__, __LINE__, __func__);
        }
    }
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_relationship_contracts);
         ++index) {
        if (!s_relationship_contract_definition_ready(
                &s_classic_control_relationship_contracts[index])) {
            return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                          "classic foundation freeze relationship contracts are inconsistent",
                          __FILE__, __LINE__, __func__);
        }
    }
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_delivery_checklist_items);
         ++index) {
        if (!s_delivery_checklist_item_definition_ready(
                &s_classic_control_delivery_checklist_items[index])) {
            return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                          "classic foundation freeze delivery checklist is inconsistent",
                          __FILE__, __LINE__, __func__);
        }
    }
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_user_role_profiles);
         ++index) {
        if (!s_user_role_profile_definition_ready(
                &s_classic_control_user_role_profiles[index])) {
            return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                          "classic foundation freeze user role profiles are inconsistent",
                          __FILE__, __LINE__, __func__);
        }
    }
    return HALA_OK;
}

HALA_EXPORT int32_t hala_control_classic_foundation_freeze_ready(
    const hala_control_classic_workspace_entry_t* entry)
{
    hala_control_classic_foundation_freeze_gate_report_t report;

    memset(&report, 0, sizeof(report));
    if (hala_control_classic_foundation_freeze_gate_report_build(entry, &report) != HALA_OK) {
        return 0;
    }
    return report.ready ? 1 : 0;
}

HALA_EXPORT int32_t hala_control_classic_public_capability_count(void)
{
    return HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_public_capabilities);
}

HALA_EXPORT const char* hala_control_classic_public_capability(int32_t index)
{
    if (index < 0 || index >= hala_control_classic_public_capability_count()) {
        return NULL;
    }
    return s_classic_control_public_capabilities[index];
}

HALA_EXPORT int32_t hala_control_classic_internal_validation_capability_count(void)
{
    return HALA_CONTROL_CLASSIC_ARRAY_COUNT(
        s_classic_control_internal_validation_capabilities);
}

HALA_EXPORT const char* hala_control_classic_internal_validation_capability(int32_t index)
{
    if (index < 0 ||
        index >= hala_control_classic_internal_validation_capability_count()) {
        return NULL;
    }
    return s_classic_control_internal_validation_capabilities[index];
}

HALA_EXPORT const char* hala_control_classic_foundation_packet_id(void)
{
    return HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_ID;
}

HALA_EXPORT const char* hala_control_classic_foundation_version_semantics(void)
{
    return HALA_CONTROL_CLASSIC_FOUNDATION_VERSION_SEMANTICS;
}

HALA_EXPORT const char* hala_control_classic_workspace_entry_id(void)
{
    return HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID;
}

HALA_EXPORT const char* hala_control_classic_workspace_entry_asset_path(void)
{
    return HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ASSET_PATH;
}

HALA_EXPORT hala_status_t hala_control_classic_report_format(
    const hala_control_classic_report_t* report,
    char* buffer,
    size_t buffer_size)
{
    int32_t index;
    size_t used = 0;
    int written;
    if (!report || !buffer || buffer_size == 0) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic report format received null pointer",
                      __FILE__, __LINE__, __func__);
    }
    buffer[0] = '\0';
    written = snprintf(buffer + used, buffer_size - used,
                       "Technical: %s\nOperator: %s\nWorkflow[0]: %s\nWorkflow[1]: %s\nWorkflow[2]: %s\n",
                       report->technical_summary,
                       report->operator_summary,
                       report->workflow_summary[0],
                       report->workflow_summary[1],
                       report->workflow_summary[2]);
    if (written < 0 || (size_t)written >= buffer_size - used) {
        return HALA_ERR_INVALID_ARG;
    }
    used += (size_t)written;
    for (index = 0; index < report->interpretation_note_count; ++index) {
        written = snprintf(buffer + used, buffer_size - used,
                           "Note[%d]: %s\n", index, report->interpretation_notes[index]);
        if (written < 0 || (size_t)written >= buffer_size - used) {
            return HALA_ERR_INVALID_ARG;
        }
        used += (size_t)written;
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_workspace_entry_format(
    const hala_control_classic_workspace_entry_t* entry,
    char* buffer,
    size_t buffer_size)
{
    hala_status_t status;
    int32_t route_index;
    int32_t object_index;
    size_t used = 0;
    if (!entry || !buffer || buffer_size == 0) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic workspace entry format received null pointer",
                      __FILE__, __LINE__, __func__);
    }
    status = hala_control_classic_workspace_entry_validate(entry);
    if (status != HALA_OK) return status;
    buffer[0] = '\0';
    status = s_append_buffer(
        buffer, buffer_size, &used,
        "WorkspaceEntry: %s\nPackageId: %s\nPackageKind: %s\nProjectFamily: %s\nSchedulerLane: %s\nRoutes: %d\n",
        entry->workspace_entry_id,
        entry->package->identity.object_id,
        s_package_kind_text(entry->package->kind),
        entry->project_family,
        entry->scheduler_lane,
        entry->route_count);
    if (status != HALA_OK) return status;
    for (route_index = 0; route_index < entry->route_count; ++route_index) {
        const hala_control_classic_entry_route_t* route = &entry->routes[route_index];
        status = s_append_buffer(
            buffer, buffer_size, &used,
            "Route[%d]: %s -> %s package=%s family=%s scheduler=%s\n",
            route_index,
            route->route_id,
            route->entry_target,
            route->package_kind,
            route->project_family,
            route->scheduler_lane);
        if (status != HALA_OK) return status;
        status = s_append_buffer(buffer, buffer_size, &used, "Objects[%d]: ", route_index);
        if (status != HALA_OK) return status;
        for (object_index = 0; object_index < route->required_object_count; ++object_index) {
            status = s_append_buffer(
                buffer, buffer_size, &used,
                "%s%s",
                object_index == 0 ? "" : ", ",
                route->required_objects[object_index]);
            if (status != HALA_OK) return status;
        }
        status = s_append_buffer(buffer, buffer_size, &used, "\n");
        if (status != HALA_OK) return status;
    }
    return HALA_OK;
}

static int32_t s_text_table_equals_const(
    const char items[][HALA_CONTROL_CLASSIC_TEXT_MAX],
    int32_t count,
    const char* const* expected,
    int32_t expected_count)
{
    int32_t index;
    if (!items || !expected || count != expected_count) {
        return 0;
    }
    for (index = 0; index < count; ++index) {
        if (!expected[index] || strcmp(items[index], expected[index]) != 0) {
            return 0;
        }
    }
    return 1;
}

static int32_t s_note_table_equals_const(
    const char items[][HALA_CONTROL_CLASSIC_NOTE_MAX],
    int32_t count,
    const char* const* expected,
    int32_t expected_count)
{
    int32_t index;
    if (!items || !expected || count != expected_count) {
        return 0;
    }
    for (index = 0; index < count; ++index) {
        if (!expected[index] || strcmp(items[index], expected[index]) != 0) {
            return 0;
        }
    }
    return 1;
}

static int32_t s_text_tables_equal(
    const char lhs[][HALA_CONTROL_CLASSIC_TEXT_MAX],
    int32_t lhs_count,
    const char rhs[][HALA_CONTROL_CLASSIC_TEXT_MAX],
    int32_t rhs_count)
{
    int32_t index;
    if (!lhs || !rhs || lhs_count != rhs_count) {
        return 0;
    }
    for (index = 0; index < lhs_count; ++index) {
        if (strcmp(lhs[index], rhs[index]) != 0) {
            return 0;
        }
    }
    return 1;
}

static int32_t s_workspace_route_contract_equals(
    const hala_control_classic_workspace_route_contract_t* lhs,
    const hala_control_classic_workspace_route_contract_t* rhs)
{
    if (!lhs || !rhs) {
        return 0;
    }
    return strcmp(lhs->route_id, rhs->route_id) == 0 &&
           strcmp(lhs->display_name, rhs->display_name) == 0 &&
           strcmp(lhs->target, rhs->target) == 0 &&
           strcmp(lhs->commitment, rhs->commitment) == 0 &&
           strcmp(lhs->project_family, rhs->project_family) == 0 &&
           strcmp(lhs->scheduler_lane, rhs->scheduler_lane) == 0 &&
           lhs->public_route == rhs->public_route &&
           s_text_tables_equal(lhs->package_kinds,
                               lhs->package_kind_count,
                               rhs->package_kinds,
                               rhs->package_kind_count) &&
           s_text_tables_equal(lhs->required_objects,
                               lhs->required_object_count,
                               rhs->required_objects,
                               rhs->required_object_count);
}

static int32_t s_formal_object_equals(
    const hala_control_classic_formal_object_t* lhs,
    const hala_control_classic_formal_object_t* rhs)
{
    if (!lhs || !rhs) {
        return 0;
    }
    return strcmp(lhs->object_id, rhs->object_id) == 0 &&
           strcmp(lhs->display_name, rhs->display_name) == 0 &&
           strcmp(lhs->asset_path, rhs->asset_path) == 0 &&
           strcmp(lhs->commitment, rhs->commitment) == 0 &&
           s_text_tables_equal(lhs->required_by_workflows,
                               lhs->required_workflow_count,
                               rhs->required_by_workflows,
                               rhs->required_workflow_count) &&
           s_text_tables_equal(lhs->integration_targets,
                               lhs->integration_target_count,
                               rhs->integration_targets,
                               rhs->integration_target_count);
}

static int32_t s_formal_asset_pack_equals(
    const hala_control_classic_formal_asset_pack_t* lhs,
    const hala_control_classic_formal_asset_pack_t* rhs)
{
    if (!lhs || !rhs) {
        return 0;
    }
    return strcmp(lhs->pack_id, rhs->pack_id) == 0 &&
           strcmp(lhs->display_name, rhs->display_name) == 0 &&
           strcmp(lhs->asset_path, rhs->asset_path) == 0 &&
           strcmp(lhs->commitment, rhs->commitment) == 0 &&
           s_text_tables_equal(lhs->required_by_workflows,
                               lhs->required_workflow_count,
                               rhs->required_by_workflows,
                               rhs->required_workflow_count) &&
           s_text_tables_equal(lhs->integration_targets,
                               lhs->integration_target_count,
                               rhs->integration_targets,
                               rhs->integration_target_count);
}

HALA_EXPORT void hala_control_classic_foundation_manifest_reset(
    hala_control_classic_foundation_manifest_t* out)
{
    if (!out) {
        return;
    }
    memset(out, 0, sizeof(*out));
}

HALA_EXPORT hala_status_t hala_control_classic_foundation_manifest_build(
    hala_control_classic_foundation_manifest_t* out)
{
    int32_t index;
    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic foundation manifest build received null output",
                      __FILE__, __LINE__, __func__);
    }
    hala_control_classic_foundation_manifest_reset(out);
    if (!s_foundation_static_metadata_ready()) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic foundation manifest build requires frozen static metadata",
                      __FILE__, __LINE__, __func__);
    }

    s_copy_text(out->packet_id, sizeof(out->packet_id),
                HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_ID);
    s_copy_text(out->stage_name, sizeof(out->stage_name),
                HALA_CONTROL_CLASSIC_FOUNDATION_STAGE_NAME);
    s_copy_text(out->version_semantics, sizeof(out->version_semantics),
                HALA_CONTROL_CLASSIC_FOUNDATION_VERSION_SEMANTICS);
    s_copy_text(out->workspace_entry_id, sizeof(out->workspace_entry_id),
                HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID);
    s_copy_text(out->workspace_entry_asset, sizeof(out->workspace_entry_asset),
                HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ASSET_PATH);

    s_copy_const_text_list(out->frozen_objects,
                           &out->frozen_object_count,
                           HALA_CONTROL_CLASSIC_ENTRY_MAX,
                           s_classic_control_frozen_objects,
                           HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                               s_classic_control_frozen_objects));
    s_copy_const_text_list(
        out->public_capabilities,
        &out->public_capability_count,
        HALA_CONTROL_CLASSIC_FOUNDATION_PUBLIC_CAPABILITY_MAX,
        s_classic_control_public_capabilities,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_public_capabilities));
    s_copy_const_text_list(
        out->internal_validation_capabilities,
        &out->internal_validation_capability_count,
        HALA_CONTROL_CLASSIC_FOUNDATION_INTERNAL_CAPABILITY_MAX,
        s_classic_control_internal_validation_capabilities,
        HALA_CONTROL_CLASSIC_ARRAY_COUNT(
            s_classic_control_internal_validation_capabilities));

    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_formal_objects);
         ++index) {
        s_copy_formal_object(&out->formal_objects[index],
                             &s_classic_control_formal_objects[index]);
        out->formal_object_count++;
    }
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_formal_asset_packs);
         ++index) {
        s_copy_formal_asset_pack(&out->formal_asset_packs[index],
                                 &s_classic_control_formal_asset_packs[index]);
        out->formal_asset_pack_count++;
    }
    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                         s_classic_control_workspace_route_contracts);
         ++index) {
        s_copy_workspace_route_contract(&out->routes[index],
                                       &s_classic_control_workspace_route_contracts[index]);
        out->route_count++;
    }

    s_copy_const_text_list(out->reference_profiles,
                           &out->reference_profile_count,
                           HALA_CONTROL_CLASSIC_FOUNDATION_REFERENCE_PROFILE_MAX,
                           s_classic_control_reference_profiles,
                           HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                               s_classic_control_reference_profiles));
    s_copy_const_note_list(out->foundation_backflow_targets,
                           &out->foundation_backflow_target_count,
                           HALA_CONTROL_CLASSIC_FOUNDATION_BACKFLOW_TARGET_MAX,
                           s_classic_control_foundation_backflow_targets,
                           HALA_CONTROL_CLASSIC_ARRAY_COUNT(
                               s_classic_control_foundation_backflow_targets));

    out->workflow_contract_count = hala_control_classic_workflow_contract_count();
    out->acceptance_gate_count = hala_control_classic_acceptance_gate_spec_count(0);
    out->public_acceptance_gate_count = hala_control_classic_acceptance_gate_spec_count(1);
    out->acceptance_case_count = hala_control_classic_acceptance_case_count(0);
    out->public_acceptance_case_count = hala_control_classic_acceptance_case_count(1);
    out->shared_foundation_reuse_point_count =
        hala_control_classic_shared_foundation_reuse_point_count();
    out->template_asset_count = hala_control_classic_template_asset_count();
    out->public_sample_package_count = hala_control_classic_public_sample_package_count();
    out->performance_baseline_case_count =
        hala_control_classic_performance_baseline_case_count();
    out->stage_deliverable_count = hala_control_classic_stage_deliverable_count();
    out->capability_commitment_count =
        hala_control_classic_capability_commitment_count();
    out->relationship_contract_count =
        hala_control_classic_relationship_contract_count();
    out->delivery_checklist_item_count =
        hala_control_classic_delivery_checklist_item_count();
    out->user_role_profile_count =
        hala_control_classic_user_role_profile_count();
    out->frozen_asset_count = hala_control_classic_frozen_asset_count();
    out->foundation_ready = 1;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_foundation_manifest_validate(
    const hala_control_classic_foundation_manifest_t* manifest)
{
    int32_t index;
    hala_control_classic_workspace_route_contract_t route;
    hala_control_classic_formal_object_t formal_object;
    hala_control_classic_formal_asset_pack_t formal_asset_pack;

    if (!manifest) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic foundation manifest validate received null input",
                      __FILE__, __LINE__, __func__);
    }
    if (!s_foundation_static_metadata_ready()) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic foundation manifest validate requires frozen static metadata",
                      __FILE__, __LINE__, __func__);
    }
    if (strcmp(manifest->packet_id, HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_ID) != 0 ||
        strcmp(manifest->stage_name, HALA_CONTROL_CLASSIC_FOUNDATION_STAGE_NAME) != 0 ||
        strcmp(manifest->version_semantics,
               HALA_CONTROL_CLASSIC_FOUNDATION_VERSION_SEMANTICS) != 0 ||
        strcmp(manifest->workspace_entry_id, HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID) != 0 ||
        strcmp(manifest->workspace_entry_asset,
               HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ASSET_PATH) != 0) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic foundation manifest identifiers do not match the frozen contract",
                      __FILE__, __LINE__, __func__);
    }
    if (!s_text_table_equals_const(
            manifest->frozen_objects,
            manifest->frozen_object_count,
            s_classic_control_frozen_objects,
            HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_frozen_objects))) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic foundation manifest frozen objects do not match the frozen catalog",
                      __FILE__, __LINE__, __func__);
    }
    if (!s_text_table_equals_const(
            manifest->public_capabilities,
            manifest->public_capability_count,
            s_classic_control_public_capabilities,
            hala_control_classic_public_capability_count())) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic foundation manifest public capabilities do not match the frozen catalog",
                      __FILE__, __LINE__, __func__);
    }
    if (!s_text_table_equals_const(
            manifest->internal_validation_capabilities,
            manifest->internal_validation_capability_count,
            s_classic_control_internal_validation_capabilities,
            hala_control_classic_internal_validation_capability_count())) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic foundation manifest internal validation capabilities do not match the frozen catalog",
                      __FILE__, __LINE__, __func__);
    }
    if (manifest->formal_object_count != hala_control_classic_formal_object_count()) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic foundation manifest formal object count does not match the frozen catalog",
                      __FILE__, __LINE__, __func__);
    }
    for (index = 0; index < manifest->formal_object_count; ++index) {
        if (hala_control_classic_formal_object_get(index, &formal_object) != HALA_OK ||
            !s_formal_object_equals(&manifest->formal_objects[index], &formal_object)) {
            return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                          "classic foundation manifest formal objects do not match the frozen catalog",
                          __FILE__, __LINE__, __func__);
        }
    }
    if (manifest->formal_asset_pack_count != hala_control_classic_formal_asset_pack_count()) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic foundation manifest formal asset pack count does not match the frozen catalog",
                      __FILE__, __LINE__, __func__);
    }
    for (index = 0; index < manifest->formal_asset_pack_count; ++index) {
        if (hala_control_classic_formal_asset_pack_get(index, &formal_asset_pack) != HALA_OK ||
            !s_formal_asset_pack_equals(&manifest->formal_asset_packs[index],
                                        &formal_asset_pack)) {
            return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                          "classic foundation manifest formal asset packs do not match the frozen catalog",
                          __FILE__, __LINE__, __func__);
        }
    }
    if (manifest->route_count != hala_control_classic_workspace_route_contract_count()) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic foundation manifest route count does not match the frozen catalog",
                      __FILE__, __LINE__, __func__);
    }
    for (index = 0; index < manifest->route_count; ++index) {
        if (hala_control_classic_workspace_route_contract_get(index, &route) != HALA_OK ||
            !s_workspace_route_contract_equals(&manifest->routes[index], &route)) {
            return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                          "classic foundation manifest routes do not match the frozen catalog",
                          __FILE__, __LINE__, __func__);
        }
    }
    if (!s_text_table_equals_const(
            manifest->reference_profiles,
            manifest->reference_profile_count,
            s_classic_control_reference_profiles,
            hala_control_classic_reference_profile_count())) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic foundation manifest reference profiles do not match the frozen catalog",
                      __FILE__, __LINE__, __func__);
    }
    if (!s_note_table_equals_const(
            manifest->foundation_backflow_targets,
            manifest->foundation_backflow_target_count,
            s_classic_control_foundation_backflow_targets,
            hala_control_classic_foundation_backflow_target_count())) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic foundation manifest backflow targets do not match the frozen catalog",
                      __FILE__, __LINE__, __func__);
    }
    if (manifest->workflow_contract_count != hala_control_classic_workflow_contract_count() ||
        manifest->acceptance_gate_count != hala_control_classic_acceptance_gate_spec_count(0) ||
        manifest->public_acceptance_gate_count !=
            hala_control_classic_acceptance_gate_spec_count(1) ||
        manifest->acceptance_case_count != hala_control_classic_acceptance_case_count(0) ||
        manifest->public_acceptance_case_count !=
            hala_control_classic_acceptance_case_count(1) ||
        manifest->shared_foundation_reuse_point_count !=
            hala_control_classic_shared_foundation_reuse_point_count() ||
        manifest->template_asset_count != hala_control_classic_template_asset_count() ||
        manifest->public_sample_package_count !=
            hala_control_classic_public_sample_package_count() ||
        manifest->performance_baseline_case_count !=
            hala_control_classic_performance_baseline_case_count() ||
        manifest->stage_deliverable_count != hala_control_classic_stage_deliverable_count() ||
        manifest->capability_commitment_count !=
            hala_control_classic_capability_commitment_count() ||
        manifest->relationship_contract_count !=
            hala_control_classic_relationship_contract_count() ||
        manifest->delivery_checklist_item_count !=
            hala_control_classic_delivery_checklist_item_count() ||
        manifest->user_role_profile_count !=
            hala_control_classic_user_role_profile_count() ||
        manifest->frozen_asset_count != hala_control_classic_frozen_asset_count()) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic foundation manifest aggregate counts do not match the frozen catalog",
                      __FILE__, __LINE__, __func__);
    }
    if (manifest->foundation_ready != 1) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic foundation manifest readiness flag does not match the frozen catalog",
                      __FILE__, __LINE__, __func__);
    }
    return HALA_OK;
}

HALA_EXPORT void hala_control_classic_first_usable_readiness_report_reset(
    hala_control_classic_first_usable_readiness_report_t* out)
{
    if (out) {
        memset(out, 0, sizeof(*out));
    }
}

HALA_EXPORT hala_status_t hala_control_classic_first_usable_readiness_report_get(
    hala_control_classic_first_usable_readiness_report_t* out)
{
    hala_control_classic_acceptance_evaluation_t acceptance;
    hala_control_classic_foundation_manifest_t manifest;
    hala_status_t status;
    int32_t index;

    if (!out) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic first usable readiness report get received null output",
                      __FILE__, __LINE__, __func__);
    }

    hala_control_classic_first_usable_readiness_report_reset(out);
    memset(&acceptance, 0, sizeof(acceptance));
    memset(&manifest, 0, sizeof(manifest));

    if (!s_foundation_static_metadata_ready()) {
        return s_fail(HALA_ERR_STATE, HALA_DOMAIN_CORE,
                      "classic first usable readiness report requires frozen static metadata",
                      __FILE__, __LINE__, __func__);
    }

    status = hala_control_classic_acceptance_evaluation_build(0, &acceptance);
    if (status != HALA_OK) {
        return s_fail(status, HALA_DOMAIN_CORE,
                      "classic first usable readiness report could not build acceptance evaluation",
                      __FILE__, __LINE__, __func__);
    }

    status = hala_control_classic_foundation_manifest_build(&manifest);
    if (status != HALA_OK) {
        return s_fail(status, HALA_DOMAIN_CORE,
                      "classic first usable readiness report could not build foundation manifest",
                      __FILE__, __LINE__, __func__);
    }
    status = hala_control_classic_foundation_manifest_validate(&manifest);
    if (status != HALA_OK) {
        return s_fail(status, HALA_DOMAIN_CORE,
                      "classic first usable readiness report could not validate foundation manifest",
                      __FILE__, __LINE__, __func__);
    }

    s_copy_text(out->packet_id, sizeof(out->packet_id), manifest.packet_id);
    s_copy_text(out->current_stage, sizeof(out->current_stage), manifest.stage_name);
    s_copy_text(out->target_stage,
                sizeof(out->target_stage),
                "first_usable_capability");
    s_copy_text(
        out->target_stage_focus,
        sizeof(out->target_stage_focus),
        "promote result-object and tuning-cache packages while retiring workflow-reference and legacy bridge lanes before first usable capability");
    out->foundation_ready = manifest.foundation_ready;
    out->acceptance_all_passed = acceptance.passed;
    out->workflow_coverage_ratio = acceptance.workflow_coverage_ratio;
    out->package_kind_coverage_ratio = acceptance.package_kind_coverage_ratio;
    out->frozen_asset_ready_ratio = acceptance.frozen_asset_ready_ratio;
    out->public_case_pass_ratio = acceptance.public_case_pass_ratio;
    out->public_capability_count = manifest.public_capability_count;
    out->internal_validation_capability_count =
        manifest.internal_validation_capability_count;
    out->deliverable_count = manifest.stage_deliverable_count;
    out->external_bridge_count = hala_control_classic_external_bridge_count();
    out->integration_target_count = manifest.route_count;
    out->reference_profile_count = manifest.reference_profile_count;

    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_promotion_rules);
         ++index) {
        if (s_first_usable_promotion_rule_candidate(
                &s_classic_control_promotion_rules[index])) {
            s_add_text_unique_limited(
                out->pending_promotion_capability_ids,
                &out->pending_promotion_capability_count,
                HALA_CONTROL_CLASSIC_ENTRY_MAX,
                s_classic_control_promotion_rules[index].capability_id);
        }
    }

    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_external_bridges);
         ++index) {
        if (s_first_usable_external_bridge_blocking(
                &s_classic_control_external_bridges[index])) {
            s_add_text_unique_limited(out->blocking_bridge_ids,
                                      &out->blocking_bridge_count,
                                      HALA_CONTROL_CLASSIC_ENTRY_MAX,
                                      s_classic_control_external_bridges[index].bridge_id);
        }
    }

    for (index = 0;
         index < HALA_CONTROL_CLASSIC_ARRAY_COUNT(s_classic_control_delivery_categories);
         ++index) {
        const char* category = s_classic_control_delivery_categories[index];
        if (!s_first_usable_delivery_category_present(category)) {
            s_add_text_unique_limited(out->missing_delivery_categories,
                                      &out->missing_delivery_category_count,
                                      HALA_CONTROL_CLASSIC_ENTRY_MAX,
                                      category);
        }
    }

    if (!out->foundation_ready) {
        s_add_tag_unique(out->blocking_reasons,
                         &out->blocking_reason_count,
                         "foundation_freeze_gate");
    }
    if (!out->acceptance_all_passed) {
        s_add_tag_unique(out->blocking_reasons,
                         &out->blocking_reason_count,
                         "acceptance_evaluation");
    }
    if (out->pending_promotion_capability_count <= 0) {
        s_add_tag_unique(out->blocking_reasons,
                         &out->blocking_reason_count,
                         "promotion_candidates");
    }
    if (out->missing_delivery_category_count > 0) {
        s_add_tag_unique(out->blocking_reasons,
                         &out->blocking_reason_count,
                         "delivery_checklist");
    }
    if (out->blocking_bridge_count > 0) {
        s_add_tag_unique(out->blocking_reasons,
                         &out->blocking_reason_count,
                         "blocking_bridges");
    }

    s_copy_text(out->status,
                sizeof(out->status),
                out->blocking_reason_count == 0 ? "ready" : "blocked");
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_foundation_manifest_format(
    const hala_control_classic_foundation_manifest_t* manifest,
    char* buffer,
    size_t buffer_size)
{
    hala_status_t status;
    size_t used = 0;

    if (!manifest || !buffer || buffer_size == 0) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic foundation manifest format received null pointer",
                      __FILE__, __LINE__, __func__);
    }
    status = hala_control_classic_foundation_manifest_validate(manifest);
    if (status != HALA_OK) {
        return status;
    }
    buffer[0] = '\0';
    status = s_append_buffer(
        buffer, buffer_size, &used,
        "FoundationPacket: %s\nStage: %s\nVersion: %s\nWorkspaceEntry: %s\nWorkspaceAsset: %s\nReady: %s\n",
        manifest->packet_id,
        manifest->stage_name,
        manifest->version_semantics,
        manifest->workspace_entry_id,
        manifest->workspace_entry_asset,
        manifest->foundation_ready ? "yes" : "no");
    if (status != HALA_OK) return status;
    status = s_append_buffer(
        buffer, buffer_size, &used,
        "FrozenObjects: %d\nPublicCapabilities: %d\nInternalValidationCapabilities: %d\nFormalObjects: %d\nFormalAssetPacks: %d\nRoutes: %d\nReferenceProfiles: %d\nBackflowTargets: %d\nWorkflowContracts: %d\nAcceptanceGates: %d (public=%d)\nAcceptanceCases: %d (public=%d)\nCapabilityCommitments: %d\nRelationshipContracts: %d\nDeliveryChecklist: %d\nUserRoleProfiles: %d\nReusePoints: %d\nTemplateAssets: %d\nPublicSamples: %d\nPerformanceBaselines: %d\nStageDeliverables: %d\nFrozenAssets: %d\n",
        manifest->frozen_object_count,
        manifest->public_capability_count,
        manifest->internal_validation_capability_count,
        manifest->formal_object_count,
        manifest->formal_asset_pack_count,
        manifest->route_count,
        manifest->reference_profile_count,
        manifest->foundation_backflow_target_count,
        manifest->workflow_contract_count,
        manifest->acceptance_gate_count,
        manifest->public_acceptance_gate_count,
        manifest->acceptance_case_count,
        manifest->public_acceptance_case_count,
        manifest->capability_commitment_count,
        manifest->relationship_contract_count,
        manifest->delivery_checklist_item_count,
        manifest->user_role_profile_count,
        manifest->shared_foundation_reuse_point_count,
        manifest->template_asset_count,
        manifest->public_sample_package_count,
        manifest->performance_baseline_case_count,
        manifest->stage_deliverable_count,
        manifest->frozen_asset_count);
    return status;
}

HALA_EXPORT hala_status_t hala_control_classic_acceptance_case_report_format(
    const hala_control_classic_acceptance_case_report_t* report,
    char* buffer,
    size_t buffer_size)
{
    hala_status_t status;
    int32_t gate_index;
    size_t used = 0;

    if (!report || !buffer || buffer_size == 0) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic acceptance case report format received null pointer",
                      __FILE__, __LINE__, __func__);
    }
    if (!report->case_record.case_id[0] || !report->baseline_case.case_id[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic acceptance case report format requires a populated case report",
                      __FILE__, __LINE__, __func__);
    }

    buffer[0] = '\0';
    status = s_append_buffer(
        buffer, buffer_size, &used,
        "AcceptanceCase: %s\nPackageKind: %s\nPackageId: %s\nPublic: %s\nPassed: %s\nFunctionalCompleteness: %.6f\nNumericStability: %.6f\nBuildTimeMs: %.6f\nWorkflowCoverage: %.6f\nPackageKindMatch: %.6f\nTemplateAssetReady: %s\nFrozenAssetReady: %s\nPublicSampleAlignment: %s\nFailingGates: %d\n",
        report->case_record.case_id,
        report->case_record.package_kind,
        report->baseline_case.package_id,
        report->case_record.public_case ? "yes" : "no",
        report->passed ? "yes" : "no",
        report->baseline_case.functional_completeness,
        report->baseline_case.numeric_stability,
        report->baseline_case.build_time_ms,
        report->workflow_coverage_ratio,
        report->package_kind_match_ratio,
        report->template_asset_ready ? "yes" : "no",
        report->frozen_asset_ready ? "yes" : "no",
        report->public_sample_alignment ? "yes" : "no",
        report->failing_gate_count);
    if (status != HALA_OK) return status;

    for (gate_index = 0; gate_index < report->failing_gate_count; ++gate_index) {
        status = s_append_buffer(buffer, buffer_size, &used,
                                 "FailingGate[%d]: %s\n",
                                 gate_index,
                                 report->failing_gate_ids[gate_index]);
        if (status != HALA_OK) return status;
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_write_acceptance_case_report_document(
    const hala_control_classic_acceptance_case_report_t* report,
    const char* output_path)
{
    char buffer[32768];
    hala_status_t status;

    memset(buffer, 0, sizeof(buffer));
    status = hala_control_classic_acceptance_case_report_format(
        report,
        buffer,
        sizeof(buffer));
    if (status != HALA_OK) {
        return s_fail(status, HALA_DOMAIN_CORE,
                      "classic acceptance case report document write could not format the report",
                      __FILE__, __LINE__, __func__);
    }
    status = s_write_text_file(output_path, buffer, strlen(buffer));
    if (status != HALA_OK) {
        return s_fail(status, HALA_DOMAIN_CORE,
                      "classic acceptance case report document write could not write the document",
                      __FILE__, __LINE__, __func__);
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_acceptance_evaluation_format(
    const hala_control_classic_acceptance_evaluation_t* evaluation,
    char* buffer,
    size_t buffer_size)
{
    hala_status_t status;
    int32_t gate_index;
    size_t used = 0;

    if (!evaluation || !buffer || buffer_size == 0) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic acceptance evaluation format received null pointer",
                      __FILE__, __LINE__, __func__);
    }
    if (evaluation->case_report_count <= 0) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic acceptance evaluation format requires a populated evaluation",
                      __FILE__, __LINE__, __func__);
    }

    buffer[0] = '\0';
    status = s_append_buffer(
        buffer, buffer_size, &used,
        "PublicOnly: %s\nCaseReports: %d\nPassed: %s\nMinFunctionalCompleteness: %.6f\nMinNumericStability: %.6f\nMaxBuildTimeMs: %.6f\nWorkflowCoverage: %.6f\nPackageKindCoverage: %.6f\nFrozenAssetReady: %.6f\nPublicCasePassRatio: %.6f\nFailingGates: %d\n",
        evaluation->public_only ? "yes" : "no",
        evaluation->case_report_count,
        evaluation->passed ? "yes" : "no",
        evaluation->minimum_functional_completeness,
        evaluation->minimum_numeric_stability,
        evaluation->maximum_build_time_ms,
        evaluation->workflow_coverage_ratio,
        evaluation->package_kind_coverage_ratio,
        evaluation->frozen_asset_ready_ratio,
        evaluation->public_case_pass_ratio,
        evaluation->failing_gate_count);
    if (status != HALA_OK) return status;

    for (gate_index = 0; gate_index < evaluation->failing_gate_count; ++gate_index) {
        status = s_append_buffer(buffer, buffer_size, &used,
                                 "FailingGate[%d]: %s\n",
                                 gate_index,
                                 evaluation->failing_gate_ids[gate_index]);
        if (status != HALA_OK) return status;
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_write_acceptance_evaluation_document(
    const hala_control_classic_acceptance_evaluation_t* evaluation,
    const char* output_path)
{
    char buffer[32768];
    hala_status_t status;

    memset(buffer, 0, sizeof(buffer));
    status = hala_control_classic_acceptance_evaluation_format(
        evaluation,
        buffer,
        sizeof(buffer));
    if (status != HALA_OK) {
        return s_fail(status, HALA_DOMAIN_CORE,
                      "classic acceptance evaluation document write could not format the evaluation",
                      __FILE__, __LINE__, __func__);
    }
    status = s_write_text_file(output_path, buffer, strlen(buffer));
    if (status != HALA_OK) {
        return s_fail(status, HALA_DOMAIN_CORE,
                      "classic acceptance evaluation document write could not write the document",
                      __FILE__, __LINE__, __func__);
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_first_usable_readiness_report_format(
    const hala_control_classic_first_usable_readiness_report_t* report,
    char* buffer,
    size_t buffer_size)
{
    hala_status_t status;
    int32_t index;
    size_t used = 0;

    if (!report || !buffer || buffer_size == 0) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic first usable readiness report format received null pointer",
                      __FILE__, __LINE__, __func__);
    }
    if (!report->packet_id[0] || !report->target_stage[0] || !report->status[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic first usable readiness report format requires a populated report",
                      __FILE__, __LINE__, __func__);
    }

    buffer[0] = '\0';
    status = s_append_buffer(
        buffer, buffer_size, &used,
        "PacketId: %s\nCurrentStage: %s\nTargetStage: %s\nTargetStageFocus: %s\nStatus: %s\nFoundationReady: %s\nAcceptanceAllPassed: %s\nWorkflowCoverage: %.6f\nPackageKindCoverage: %.6f\nFrozenAssetReady: %.6f\nPublicCasePassRatio: %.6f\nPublicCapabilities: %d\nInternalValidationCapabilities: %d\nDeliverables: %d\nExternalBridges: %d\nIntegrationTargets: %d\nReferenceProfiles: %d\nPendingPromotions: %d\nBlockingBridges: %d\nMissingDeliveryCategories: %d\nBlockingReasons: %d\n",
        report->packet_id,
        report->current_stage,
        report->target_stage,
        report->target_stage_focus,
        report->status,
        report->foundation_ready ? "yes" : "no",
        report->acceptance_all_passed ? "yes" : "no",
        report->workflow_coverage_ratio,
        report->package_kind_coverage_ratio,
        report->frozen_asset_ready_ratio,
        report->public_case_pass_ratio,
        report->public_capability_count,
        report->internal_validation_capability_count,
        report->deliverable_count,
        report->external_bridge_count,
        report->integration_target_count,
        report->reference_profile_count,
        report->pending_promotion_capability_count,
        report->blocking_bridge_count,
        report->missing_delivery_category_count,
        report->blocking_reason_count);
    if (status != HALA_OK) return status;

    for (index = 0; index < report->pending_promotion_capability_count; ++index) {
        status = s_append_buffer(buffer, buffer_size, &used,
                                 "PendingPromotion[%d]: %s\n",
                                 index,
                                 report->pending_promotion_capability_ids[index]);
        if (status != HALA_OK) return status;
    }
    for (index = 0; index < report->blocking_bridge_count; ++index) {
        status = s_append_buffer(buffer, buffer_size, &used,
                                 "BlockingBridge[%d]: %s\n",
                                 index,
                                 report->blocking_bridge_ids[index]);
        if (status != HALA_OK) return status;
    }
    for (index = 0; index < report->missing_delivery_category_count; ++index) {
        status = s_append_buffer(buffer, buffer_size, &used,
                                 "MissingDeliveryCategory[%d]: %s\n",
                                 index,
                                 report->missing_delivery_categories[index]);
        if (status != HALA_OK) return status;
    }
    for (index = 0; index < report->blocking_reason_count; ++index) {
        status = s_append_buffer(buffer, buffer_size, &used,
                                 "BlockingReason[%d]: %s\n",
                                 index,
                                 report->blocking_reasons[index]);
        if (status != HALA_OK) return status;
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_capability_promotion_status_format(
    const hala_control_classic_capability_promotion_status_t* promotion_status,
    char* buffer,
    size_t buffer_size)
{
    hala_status_t status;
    int32_t index;
    size_t used = 0;

    if (!promotion_status || !buffer || buffer_size == 0) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic capability promotion status format received null pointer",
                      __FILE__, __LINE__, __func__);
    }
    if (!promotion_status->capability_id[0] ||
        !promotion_status->target_stage[0] ||
        !promotion_status->status[0]) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic capability promotion status format requires a populated status",
                      __FILE__, __LINE__, __func__);
    }

    buffer[0] = '\0';
    status = s_append_buffer(
        buffer, buffer_size, &used,
        "CapabilityId: %s\nCurrentCommitment: %s\nTargetCommitment: %s\nTargetStage: %s\nStatus: %s\nBlockingReasons: %d\nBlockingBridges: %d\nCondition: %s\n",
        promotion_status->capability_id,
        promotion_status->current_commitment,
        promotion_status->target_commitment,
        promotion_status->target_stage,
        promotion_status->status,
        promotion_status->blocking_reason_count,
        promotion_status->blocking_bridge_count,
        promotion_status->condition);
    if (status != HALA_OK) return status;

    for (index = 0; index < promotion_status->blocking_reason_count; ++index) {
        status = s_append_buffer(buffer, buffer_size, &used,
                                 "BlockingReason[%d]: %s\n",
                                 index,
                                 promotion_status->blocking_reasons[index]);
        if (status != HALA_OK) return status;
    }
    for (index = 0; index < promotion_status->blocking_bridge_count; ++index) {
        status = s_append_buffer(buffer, buffer_size, &used,
                                 "BlockingBridge[%d]: %s\n",
                                 index,
                                 promotion_status->blocking_bridge_ids[index]);
        if (status != HALA_OK) return status;
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_foundation_freeze_gate_report_format(
    const hala_control_classic_foundation_freeze_gate_report_t* report,
    char* buffer,
    size_t buffer_size)
{
    hala_status_t status;
    int32_t index;
    int32_t passed_check_count = 0;
    size_t used = 0;

    if (!report || !buffer || buffer_size == 0) {
        return s_fail(HALA_ERR_NULL_PTR, HALA_DOMAIN_CORE,
                      "classic foundation freeze gate report format received null pointer",
                      __FILE__, __LINE__, __func__);
    }
    if (!report->packet_id[0] || !report->stage_name[0] || !report->status[0] ||
        report->check_count <= 0) {
        return s_fail(HALA_ERR_INVALID_ARG, HALA_DOMAIN_CORE,
                      "classic foundation freeze gate report format requires a populated report",
                      __FILE__, __LINE__, __func__);
    }

    for (index = 0; index < report->check_count; ++index) {
        if (report->checks[index].passed) {
            ++passed_check_count;
        }
    }

    buffer[0] = '\0';
    status = s_append_buffer(
        buffer, buffer_size, &used,
        "PacketId: %s\nStage: %s\nStatus: %s\nReady: %s\nChecks: %d\nPassedChecks: %d\nFailedChecks: %d\nWorkflowCoverage: %.6f\nPackageKindCoverage: %.6f\nFrozenAssetReady: %.6f\nDiagnosticContractRatio: %.6f\nPublicCasePassRatio: %.6f\nRouteContractReady: %.6f\nCheckedAssets: %d\nRouteContracts: %d\nDiagnostics: %d\n",
        report->packet_id,
        report->stage_name,
        report->status,
        report->ready ? "yes" : "no",
        report->check_count,
        passed_check_count,
        report->failed_check_count,
        report->workflow_coverage_ratio,
        report->package_kind_coverage_ratio,
        report->frozen_asset_ready_ratio,
        report->diagnostic_contract_ratio,
        report->public_case_pass_ratio,
        report->route_contract_ready_ratio,
        report->checked_asset_count,
        report->route_contract_count,
        report->diagnostic_count);
    if (status != HALA_OK) return status;

    for (index = 0; index < report->check_count; ++index) {
        status = s_append_buffer(buffer,
                                 buffer_size,
                                 &used,
                                 "Check[%d]: %s passed=%s\n",
                                 index,
                                 report->checks[index].check_id,
                                 report->checks[index].passed ? "yes" : "no");
        if (status != HALA_OK) return status;
    }
    for (index = 0; index < report->failed_check_count; ++index) {
        status = s_append_buffer(buffer,
                                 buffer_size,
                                 &used,
                                 "FailedCheck[%d]: %s\n",
                                 index,
                                 report->failed_check_ids[index]);
        if (status != HALA_OK) return status;
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_write_workspace_entry_document(
    const hala_control_classic_workspace_entry_t* entry,
    const char* output_path)
{
    char buffer[32768];
    hala_status_t status;

    memset(buffer, 0, sizeof(buffer));
    status = hala_control_classic_workspace_entry_format(entry, buffer, sizeof(buffer));
    if (status != HALA_OK) {
        return s_fail(status, HALA_DOMAIN_CORE,
                      "classic workspace entry document write could not format the workspace entry",
                      __FILE__, __LINE__, __func__);
    }
    status = s_write_text_file(output_path, buffer, strlen(buffer));
    if (status != HALA_OK) {
        return s_fail(status, HALA_DOMAIN_CORE,
                      "classic workspace entry document write could not write the document",
                      __FILE__, __LINE__, __func__);
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_control_classic_write_foundation_manifest_document(
    const hala_control_classic_foundation_manifest_t* manifest,
    const char* output_path)
{
    char buffer[32768];
    hala_status_t status;

    memset(buffer, 0, sizeof(buffer));
    status = hala_control_classic_foundation_manifest_format(
        manifest,
        buffer,
        sizeof(buffer));
    if (status != HALA_OK) {
        return s_fail(status, HALA_DOMAIN_CORE,
                      "classic foundation manifest document write could not format the manifest",
                      __FILE__, __LINE__, __func__);
    }
    status = s_write_text_file(output_path, buffer, strlen(buffer));
    if (status != HALA_OK) {
        return s_fail(status, HALA_DOMAIN_CORE,
                      "classic foundation manifest document write could not write the document",
                      __FILE__, __LINE__, __func__);
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t
hala_control_classic_write_first_usable_readiness_report_document(
    const hala_control_classic_first_usable_readiness_report_t* report,
    const char* output_path)
{
    char buffer[32768];
    hala_status_t status;

    memset(buffer, 0, sizeof(buffer));
    status = hala_control_classic_first_usable_readiness_report_format(
        report,
        buffer,
        sizeof(buffer));
    if (status != HALA_OK) {
        return s_fail(
            status,
            HALA_DOMAIN_CORE,
            "classic first usable readiness report document write could not format the report",
            __FILE__,
            __LINE__,
            __func__);
    }
    status = s_write_text_file(output_path, buffer, strlen(buffer));
    if (status != HALA_OK) {
        return s_fail(
            status,
            HALA_DOMAIN_CORE,
            "classic first usable readiness report document write could not write the document",
            __FILE__,
            __LINE__,
            __func__);
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t
hala_control_classic_write_foundation_freeze_gate_report_document(
    const hala_control_classic_foundation_freeze_gate_report_t* report,
    const char* output_path)
{
    char buffer[32768];
    hala_status_t status;

    memset(buffer, 0, sizeof(buffer));
    status = hala_control_classic_foundation_freeze_gate_report_format(
        report,
        buffer,
        sizeof(buffer));
    if (status != HALA_OK) {
        return s_fail(
            status,
            HALA_DOMAIN_CORE,
            "classic foundation freeze gate report document write could not format the report",
            __FILE__,
            __LINE__,
            __func__);
    }
    status = s_write_text_file(output_path, buffer, strlen(buffer));
    if (status != HALA_OK) {
        return s_fail(
            status,
            HALA_DOMAIN_CORE,
            "classic foundation freeze gate report document write could not write the document",
            __FILE__,
            __LINE__,
            __func__);
    }
    return HALA_OK;
}
