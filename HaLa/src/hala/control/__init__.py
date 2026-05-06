"""
HaLa 控制系统模块

提供传递函数、状态空间、频域分析、时域分析、控制器设计等功能。
基于 python-control 库封装，提供更友好的接口和中文支持。
可选 C 加速。
"""

import numpy as _np

from hala.control.core import (
    TransferFunction, tf,
    StateSpace, ss,
    zpk,
    tf2ss, ss2tf, tf2zpk, zpk2tf,
)
from hala.control.analysis import (
    poles, zeros, dcgain,
    is_stable, is_controllable, is_observable,
    controllability_matrix, observability_matrix,
    pole_zero_map,
)
from hala.control.timeresp import (
    TimeResponse,
    step_response, impulse_response, initial_response,
    forced_response, lsim,
)
from hala.control.freqresp import (
    bode, bode_plot,
    nyquist, nyquist_plot,
    nichols, nichols_plot,
    margin, stability_margins,
    freqresp,
)
from hala.control.rlocus import (
    root_locus, rlocus,
)
from hala.control.design import (
    place, acker,
    lqr, lqe, dlqr,
    pid, pid_design,
)
from hala.control.connect import (
    series, parallel, feedback, negate,
    append, connect,
)
from hala.control.robust import (
    solve_riccati, solve_dare,
    H_infinity_norm, hinf_controller,
    robust_stability_margin, mu_analysis,
    small_gain_theorem, uncertainty_model,
    mixed_sensitivity, loop_shaping, gap_metric,
)
from hala.control.adaptive import (
    RLSEstimator, rls_estimator,
    MRAC, STR, GainScheduling, AdaptivePID,
    extremum_seeking, iterative_learning,
)
from hala.control.mpc import (
    LinearMPC, mpc_tracking, economic_mpc, explicit_mpc_1d,
)
from hala.control.nonlinear import (
    feedback_linearization, sliding_mode, super_twisting,
    lyapunov_stability, backstepping_2nd, backstepping_3rd,
    phase_portrait, find_equilibria,
    describing_function, linearize,
    circle_criterion, popov_criterion,
)
from hala.control.formal import (
    WORKFLOW_MODEL_BOUNDARY,
    WORKFLOW_IDENTIFICATION_PREP,
    WORKFLOW_TUNING_CONFIG,
    RESULT_OBJECT_PACKAGE,
    TUNING_CACHE_PACKAGE,
    REGRESSION_SAMPLE_PACKAGE,
    CONTROL_OBJECT_KIND,
    FREQUENCY_RESPONSE_RECORD_KIND,
    STABILITY_MARGIN_ARCHIVE_KIND,
    EXPLANATION_REPORT_KIND,
    SHARED_FOUNDATION_DIAGNOSTIC_TAGS,
    ACCEPTANCE_NOTE_FREQUENCY_GRID_BELOW_MINIMUM_POINTS,
    ACCEPTANCE_NOTE_PHASE_MARGIN_BELOW_TARGET,
    ACCEPTANCE_NOTE_GAIN_MARGIN_BELOW_TARGET,
    ACCEPTANCE_NOTE_FORMAL_OBJECT_LINKAGE_INCOMPLETE,
    ACCEPTANCE_NOTE_NUMERIC_STABILITY_GATE_FAILED,
    ACCEPTANCE_NOTE_BUILD_TIME_EXCEEDS_BUDGET,
    FormalIdentity,
    ControlObject,
    FrequencyResponseRecord,
    StabilityMarginArchive,
    ClassicControlAcceptanceProfile,
    ClassicControlAcceptanceGate,
    ExplanationReport,
    ClassicControlAssetPackage,
    ClassicControlFormalObjectBundleValidation,
    evaluate_formal_object_bundle,
    validate_formal_object_bundle,
    validate_formal_asset_package,
    freeze_control_object,
    freeze_frequency_response_record,
    freeze_stability_margin_archive,
    freeze_explanation_report,
    evaluate_acceptance_gate,
    build_result_object_package,
    build_tuning_cache_package,
    build_regression_sample_package,
    save_formal_asset_package,
    load_formal_asset_package,
    load_acceptance_profile,
    list_formal_templates,
    load_formal_template,
    describe_acceptance_note,
    make_foundation_case_package,
    make_teaching_example_package,
    make_frequency_research_package,
    make_result_object_foundation_package,
    make_tuning_cache_foundation_package,
    hala_control_classic_evaluate_formal_object_bundle,
    hala_control_classic_validate_formal_object_bundle,
    hala_control_classic_validate_formal_asset_package,
    hala_control_classic_freeze_control_object,
    hala_control_classic_freeze_frequency_response_record,
    hala_control_classic_freeze_stability_margin_archive,
    hala_control_classic_freeze_explanation_report,
    hala_control_classic_evaluate_acceptance_gate,
    hala_control_classic_build_result_object_package,
    hala_control_classic_build_tuning_cache_package,
    hala_control_classic_build_regression_sample_package,
    hala_control_classic_save_formal_asset_package,
    hala_control_classic_load_formal_asset_package,
    hala_control_classic_load_acceptance_profile,
    hala_control_classic_list_formal_templates,
    hala_control_classic_load_formal_template,
    hala_control_classic_describe_acceptance_note,
    hala_control_classic_make_foundation_case_package,
    hala_control_classic_make_teaching_example_package,
    hala_control_classic_make_frequency_research_package,
    hala_control_classic_make_result_object_foundation_package,
    hala_control_classic_make_tuning_cache_foundation_package,
)
from hala.control.foundation import (
    CLASSIC_CONTROL_FOUNDATION_PACKET,
    CLASSIC_CONTROL_OBJECT_SCHEMA_VERSION,
    CLASSIC_CONTROL_OBJECT_VERSION_TAG,
    ClassicControlAcceptanceCase,
    ClassicControlAcceptanceCaseReport,
    ClassicControlAcceptanceEvaluation,
    ClassicControlAcceptanceGateSpec,
    ClassicControlAssetStatus,
    ClassicControlAssetSyncReport,
    ClassicControlCapabilityCommitment,
    ClassicControlCapabilityDisposition,
    ClassicControlCapabilityPromotionStatus,
    ClassicControlCommitmentLevel,
    ClassicControlDiagnosticContract,
    ClassicControlDiagnosticContractEvaluation,
    ClassicControlDiagnosticRoute,
    ClassicControlDeliveryCategory,
    ClassicControlDeliveryChecklistItem,
    ClassicControlExternalBridge,
    ClassicControlFoundationFreezeGateReport,
    ClassicControlFirstUsableReadinessReport,
    ClassicControlFormalAssetPack,
    ClassicControlFrozenAssetDescriptor,
    ClassicControlFormalObject,
    ClassicControlFoundationPacket,
    ClassicControlFoundationWorkspaceEntry,
    ClassicControlGateDimension,
    ClassicControlPerformanceBaselineCase,
    ClassicControlPerformanceProfile,
    ClassicControlPromotionRule,
    ClassicControlPublicAcceptanceSurface,
    ClassicControlPublicSamplePackage,
    ClassicControlRelationshipContract,
    ClassicControlRelationshipType,
    ClassicControlSharedFoundationReusePoint,
    ClassicControlStage,
    ClassicControlStageDeliverable,
    ClassicControlSurfacePacket,
    ClassicControlTemplateAsset,
    ClassicControlUserRoleProfile,
    ClassicControlWorkflowContract,
    ClassicControlWorkspaceEntryRoute,
    classic_control_acceptance_cases,
    classic_control_acceptance_case_find,
    classic_control_acceptance_case_report,
    classic_control_acceptance_case_reports,
    classic_control_acceptance_case_report_format,
    classic_control_acceptance_evaluation,
    classic_control_acceptance_evaluation_format,
    classic_control_acceptance_gates,
    classic_control_acceptance_gate_spec_find,
    classic_control_capability_commitments,
    classic_control_capability_commitment_find,
    classic_control_relationship_contracts,
    classic_control_relationship_contract_find,
    classic_control_delivery_checklist,
    classic_control_delivery_checklist_item_find,
    classic_control_diagnostic_contract,
    classic_control_diagnostic_contract_id,
    classic_control_diagnostic_contract_version,
    classic_control_diagnostic_acceptance_notes,
    classic_control_diagnostic_formal_object_tags,
    classic_control_diagnostic_shared_foundation_tags,
    classic_control_diagnostic_workspace_entry_tags,
    classic_control_diagnostic_workspace_route_tags,
    classic_control_diagnostic_whole_machine_entry_targets,
    classic_control_diagnostic_workspace_entry_routes,
    classic_control_validate_diagnostic_contract,
    classic_control_user_role_profiles,
    classic_control_user_role_profile_find,
    classic_control_external_bridges,
    classic_control_external_bridge_find,
    classic_control_external_bridge_policy,
    classic_control_performance_profile,
    classic_control_performance_profile_id,
    classic_control_performance_measurement_policy,
    classic_control_performance_baseline_cases,
    classic_control_performance_baseline_case,
    classic_control_performance_baseline_case_find,
    classic_control_foundation_backflow_targets,
    classic_control_foundation_freeze_gate_report,
    classic_control_foundation_freeze_gate_report_format,
    classic_control_write_foundation_freeze_gate_report_document,
    classic_control_foundation_freeze_ready,
    classic_control_first_usable_readiness_report,
    classic_control_first_usable_readiness_report_format,
    classic_control_write_first_usable_readiness_report_document,
    classic_control_write_acceptance_case_report_document,
    classic_control_write_acceptance_evaluation_document,
    classic_control_public_capabilities,
    classic_control_internal_validation_capabilities,
    classic_control_frozen_objects,
    classic_control_integration_targets,
    classic_control_foundation_asset_names,
    classic_control_asset_paths,
    classic_control_frozen_asset_descriptors,
    classic_control_frozen_asset_descriptor_find,
    classic_control_frozen_asset_text,
    classic_control_formal_asset_packs,
    classic_control_formal_asset_pack_find,
    classic_control_formal_objects,
    classic_control_formal_object_find,
    classic_control_foundation_manifest,
    classic_control_foundation_manifest_format,
    classic_control_foundation_asset_document,
    classic_control_foundation_asset_document_read,
    classic_control_foundation_asset_documents,
    classic_control_foundation_asset_status,
    classic_control_foundation_asset_sync_report_format,
    classic_control_foundation_packet,
    classic_control_workspace_entry_asset_path,
    classic_control_reference_alignment,
    classic_control_hardware_evaluation_lanes,
    classic_control_foundation_source_docs,
    classic_control_foundation_writeback_documents,
    classic_control_foundation_writeback_document,
    classic_control_foundation_workspace_entry,
    classic_control_foundation_workspace_entry_format,
    classic_control_verify_foundation_assets,
    classic_control_write_foundation_asset_sync_report_document,
    classic_control_write_foundation_asset_document,
    classic_control_write_foundation_writeback_document,
    classic_control_write_foundation_writeback_documents,
    classic_control_write_foundation_workspace_entry_document,
    classic_control_write_foundation_assets,
    classic_control_write_foundation_manifest_document,
    classic_control_surface_packet,
    classic_control_load_frozen_sample_package,
    classic_control_capability_promotion_statuses,
    classic_control_promotion_rules,
    classic_control_promotion_rule_find,
    classic_control_public_acceptance_surfaces,
    classic_control_public_acceptance_surface_find,
    classic_control_public_sample_packages,
    classic_control_public_sample_package,
    classic_control_public_sample_package_find,
    classic_control_reference_profiles,
    classic_control_shared_foundation_reuse_point_find,
    classic_control_shared_foundation_reuse_points,
    classic_control_stage_deliverable,
    classic_control_stage_deliverable_find,
    classic_control_workspace_entry_routes,
    classic_control_workspace_route_contracts,
    classic_control_workspace_route_contract_find,
    load_classic_control_frozen_sample_package,
    classic_control_stage_deliverables,
    classic_control_template_asset,
    classic_control_template_asset_find,
    classic_control_template_assets,
    classic_control_workflow_contracts,
    classic_control_workflow_contract_find,
    hala_control_classic_acceptance_cases,
    hala_control_classic_acceptance_case_find,
    hala_control_classic_acceptance_case_report,
    hala_control_classic_acceptance_case_reports,
    hala_control_classic_acceptance_case_report_format,
    hala_control_classic_acceptance_evaluation,
    hala_control_classic_acceptance_evaluation_format,
    hala_control_classic_acceptance_gates,
    hala_control_classic_acceptance_gate_spec_find,
    hala_control_classic_capability_commitments,
    hala_control_classic_capability_commitment_find,
    hala_control_classic_relationship_contracts,
    hala_control_classic_relationship_contract_find,
    hala_control_classic_delivery_checklist,
    hala_control_classic_delivery_checklist_item_find,
    hala_control_classic_diagnostic_contract,
    hala_control_classic_diagnostic_contract_id,
    hala_control_classic_diagnostic_contract_version,
    hala_control_classic_diagnostic_acceptance_notes,
    hala_control_classic_diagnostic_formal_object_tags,
    hala_control_classic_diagnostic_shared_foundation_tags,
    hala_control_classic_diagnostic_workspace_entry_tags,
    hala_control_classic_diagnostic_workspace_route_tags,
    hala_control_classic_diagnostic_whole_machine_entry_targets,
    hala_control_classic_diagnostic_workspace_entry_routes,
    hala_control_classic_validate_diagnostic_contract,
    hala_control_classic_user_role_profiles,
    hala_control_classic_user_role_profile_find,
    hala_control_classic_external_bridges,
    hala_control_classic_external_bridge_find,
    hala_control_classic_external_bridge_policy,
    hala_control_classic_performance_profile,
    hala_control_classic_performance_profile_id,
    hala_control_classic_performance_measurement_policy,
    hala_control_classic_performance_baseline_cases,
    hala_control_classic_performance_baseline_case,
    hala_control_classic_performance_baseline_case_find,
    hala_control_classic_foundation_backflow_targets,
    hala_control_classic_foundation_freeze_gate_report,
    hala_control_classic_foundation_freeze_gate_report_format,
    hala_control_classic_write_foundation_freeze_gate_report_document,
    hala_control_classic_foundation_freeze_ready,
    hala_control_classic_first_usable_readiness_report,
    hala_control_classic_first_usable_readiness_report_format,
    hala_control_classic_write_first_usable_readiness_report_document,
    hala_control_classic_write_acceptance_case_report_document,
    hala_control_classic_write_acceptance_evaluation_document,
    hala_control_classic_public_capabilities,
    hala_control_classic_internal_validation_capabilities,
    hala_control_classic_frozen_objects,
    hala_control_classic_integration_targets,
    hala_control_classic_foundation_asset_names,
    hala_control_classic_asset_paths,
    hala_control_classic_frozen_asset_descriptors,
    hala_control_classic_frozen_asset_descriptor_find,
    hala_control_classic_frozen_asset_text,
    hala_control_classic_formal_asset_packs,
    hala_control_classic_formal_asset_pack_find,
    hala_control_classic_formal_objects,
    hala_control_classic_formal_object_find,
    hala_control_classic_foundation_manifest,
    hala_control_classic_foundation_manifest_format,
    hala_control_classic_foundation_asset_document,
    hala_control_classic_foundation_asset_document_read,
    hala_control_classic_foundation_asset_documents,
    hala_control_classic_foundation_asset_status,
    hala_control_classic_foundation_asset_sync_report_format,
    hala_control_classic_write_foundation_asset_sync_report_document,
    hala_control_classic_foundation_packet,
    hala_control_classic_workspace_entry_asset_path,
    hala_control_classic_reference_alignment,
    hala_control_classic_hardware_evaluation_lanes,
    hala_control_classic_foundation_source_docs,
    hala_control_classic_foundation_writeback_documents,
    hala_control_classic_foundation_writeback_document,
    hala_control_classic_foundation_workspace_entry,
    hala_control_classic_workspace_entry_format,
    hala_control_classic_verify_foundation_assets,
    hala_control_classic_write_foundation_asset_document,
    hala_control_classic_write_foundation_writeback_document,
    hala_control_classic_write_foundation_writeback_documents,
    hala_control_classic_write_workspace_entry_document,
    hala_control_classic_write_foundation_assets,
    hala_control_classic_write_foundation_manifest_document,
    hala_control_classic_surface_packet,
    hala_control_classic_load_frozen_sample_package,
    hala_control_classic_capability_promotion_statuses,
    hala_control_classic_promotion_rules,
    hala_control_classic_promotion_rule_find,
    hala_control_classic_public_acceptance_surfaces,
    hala_control_classic_public_acceptance_surface_find,
    hala_control_classic_public_sample_packages,
    hala_control_classic_public_sample_package,
    hala_control_classic_public_sample_package_find,
    hala_control_classic_reference_profiles,
    hala_control_classic_shared_foundation_reuse_point_find,
    hala_control_classic_shared_foundation_reuse_points,
    hala_control_classic_stage_deliverable,
    hala_control_classic_stage_deliverable_find,
    hala_control_classic_stage_deliverables,
    hala_control_classic_template_asset,
    hala_control_classic_template_asset_find,
    hala_control_classic_template_assets,
    hala_control_classic_workflow_contracts,
    hala_control_classic_workflow_contract_find,
    hala_control_classic_workspace_entry_routes,
    hala_control_classic_workspace_route_contracts,
    hala_control_classic_workspace_route_contract_find,
)

__all__ = [
    # 系统创建
    "TransferFunction", "tf",
    "StateSpace", "ss",
    "zpk",
    "tf2ss", "ss2tf", "tf2zpk", "zpk2tf",

    # 系统分析
    "poles", "zeros", "dcgain",
    "is_stable", "is_controllable", "is_observable",
    "controllability_matrix", "observability_matrix",
    "pole_zero_map",

    # 时域响应
    "step_response", "impulse_response", "initial_response",
    "forced_response", "lsim",

    # 频域响应
    "bode", "bode_plot",
    "nyquist", "nyquist_plot",
    "nichols", "nichols_plot",
    "margin", "stability_margins",
    "freqresp",

    # 根轨迹
    "root_locus", "rlocus",

    # 控制器设计
    "place", "acker",
    "lqr", "lqe", "dlqr",
    "pid", "pid_design",

    # 系统连接
    "series", "parallel", "feedback", "negate",
    "append", "connect",

    # 鲁棒控制
    "solve_riccati", "solve_dare",
    "H_infinity_norm", "hinf_controller",
    "robust_stability_margin", "mu_analysis",
    "small_gain_theorem", "uncertainty_model",
    "mixed_sensitivity", "loop_shaping", "gap_metric",

    # 自适应控制
    "RLSEstimator", "rls_estimator",
    "MRAC", "STR", "GainScheduling", "AdaptivePID",
    "extremum_seeking", "iterative_learning",

    # 模型预测控制
    "LinearMPC", "mpc_tracking", "economic_mpc", "explicit_mpc_1d",

    # 非线性控制
    "feedback_linearization", "sliding_mode", "super_twisting",
    "lyapunov_stability", "backstepping_2nd", "backstepping_3rd",
    "phase_portrait", "find_equilibria",
    "describing_function", "linearize",
    "circle_criterion", "popov_criterion",

    # 经典控制正式对象
    "WORKFLOW_MODEL_BOUNDARY",
    "WORKFLOW_IDENTIFICATION_PREP",
    "WORKFLOW_TUNING_CONFIG",
    "RESULT_OBJECT_PACKAGE",
    "TUNING_CACHE_PACKAGE",
    "REGRESSION_SAMPLE_PACKAGE",
    "CONTROL_OBJECT_KIND",
    "FREQUENCY_RESPONSE_RECORD_KIND",
    "STABILITY_MARGIN_ARCHIVE_KIND",
    "EXPLANATION_REPORT_KIND",
    "SHARED_FOUNDATION_DIAGNOSTIC_TAGS",
    "ACCEPTANCE_NOTE_FREQUENCY_GRID_BELOW_MINIMUM_POINTS",
    "ACCEPTANCE_NOTE_PHASE_MARGIN_BELOW_TARGET",
    "ACCEPTANCE_NOTE_GAIN_MARGIN_BELOW_TARGET",
    "ACCEPTANCE_NOTE_FORMAL_OBJECT_LINKAGE_INCOMPLETE",
    "ACCEPTANCE_NOTE_NUMERIC_STABILITY_GATE_FAILED",
    "ACCEPTANCE_NOTE_BUILD_TIME_EXCEEDS_BUDGET",
    "FormalIdentity",
    "ControlObject",
    "FrequencyResponseRecord",
    "StabilityMarginArchive",
    "ClassicControlAcceptanceProfile",
    "ClassicControlAcceptanceGate",
    "ExplanationReport",
    "ClassicControlAssetPackage",
    "ClassicControlFormalObjectBundleValidation",
    "evaluate_formal_object_bundle",
    "validate_formal_object_bundle",
    "validate_formal_asset_package",
    "freeze_control_object",
    "freeze_frequency_response_record",
    "freeze_stability_margin_archive",
    "freeze_explanation_report",
    "evaluate_acceptance_gate",
    "build_result_object_package",
    "build_tuning_cache_package",
    "build_regression_sample_package",
    "save_formal_asset_package",
    "load_formal_asset_package",
    "load_acceptance_profile",
    "list_formal_templates",
    "load_formal_template",
    "describe_acceptance_note",
    "make_foundation_case_package",
    "make_teaching_example_package",
    "make_frequency_research_package",
    "make_result_object_foundation_package",
    "make_tuning_cache_foundation_package",
    "hala_control_classic_evaluate_formal_object_bundle",
    "hala_control_classic_validate_formal_object_bundle",
    "hala_control_classic_validate_formal_asset_package",
    "hala_control_classic_freeze_control_object",
    "hala_control_classic_freeze_frequency_response_record",
    "hala_control_classic_freeze_stability_margin_archive",
    "hala_control_classic_freeze_explanation_report",
    "hala_control_classic_evaluate_acceptance_gate",
    "hala_control_classic_build_result_object_package",
    "hala_control_classic_build_tuning_cache_package",
    "hala_control_classic_build_regression_sample_package",
    "hala_control_classic_save_formal_asset_package",
    "hala_control_classic_load_formal_asset_package",
    "hala_control_classic_load_acceptance_profile",
    "hala_control_classic_list_formal_templates",
    "hala_control_classic_load_formal_template",
    "hala_control_classic_describe_acceptance_note",
    "hala_control_classic_make_foundation_case_package",
    "hala_control_classic_make_teaching_example_package",
    "hala_control_classic_make_frequency_research_package",
    "hala_control_classic_make_result_object_foundation_package",
    "hala_control_classic_make_tuning_cache_foundation_package",
    "CLASSIC_CONTROL_FOUNDATION_PACKET",
    "CLASSIC_CONTROL_OBJECT_SCHEMA_VERSION",
    "CLASSIC_CONTROL_OBJECT_VERSION_TAG",
    "ClassicControlAcceptanceCase",
    "ClassicControlAcceptanceCaseReport",
    "ClassicControlAcceptanceEvaluation",
    "ClassicControlAcceptanceGateSpec",
    "ClassicControlAssetStatus",
    "ClassicControlAssetSyncReport",
    "ClassicControlCapabilityCommitment",
    "ClassicControlCapabilityDisposition",
    "ClassicControlCapabilityPromotionStatus",
    "ClassicControlCommitmentLevel",
    "ClassicControlDiagnosticContract",
    "ClassicControlDiagnosticContractEvaluation",
    "ClassicControlDiagnosticRoute",
    "ClassicControlDeliveryCategory",
    "ClassicControlDeliveryChecklistItem",
    "ClassicControlExternalBridge",
    "ClassicControlFoundationFreezeGateReport",
    "ClassicControlFirstUsableReadinessReport",
    "ClassicControlFormalAssetPack",
    "ClassicControlFrozenAssetDescriptor",
    "ClassicControlFormalObject",
    "ClassicControlFoundationPacket",
    "ClassicControlFoundationWorkspaceEntry",
    "ClassicControlGateDimension",
    "ClassicControlPerformanceBaselineCase",
    "ClassicControlPerformanceProfile",
    "ClassicControlPromotionRule",
    "ClassicControlPublicAcceptanceSurface",
    "ClassicControlPublicSamplePackage",
    "ClassicControlRelationshipContract",
    "ClassicControlRelationshipType",
    "ClassicControlSharedFoundationReusePoint",
    "ClassicControlStage",
    "ClassicControlStageDeliverable",
    "ClassicControlSurfacePacket",
    "ClassicControlTemplateAsset",
    "ClassicControlUserRoleProfile",
    "ClassicControlWorkflowContract",
    "ClassicControlWorkspaceEntryRoute",
    "classic_control_acceptance_cases",
    "classic_control_acceptance_case_find",
    "classic_control_acceptance_case_report",
    "classic_control_acceptance_case_reports",
    "classic_control_acceptance_case_report_format",
    "classic_control_acceptance_evaluation",
    "classic_control_acceptance_evaluation_format",
    "classic_control_acceptance_gates",
    "classic_control_acceptance_gate_spec_find",
    "classic_control_capability_commitments",
    "classic_control_capability_commitment_find",
    "classic_control_relationship_contracts",
    "classic_control_relationship_contract_find",
    "classic_control_delivery_checklist",
    "classic_control_delivery_checklist_item_find",
    "classic_control_diagnostic_contract",
    "classic_control_diagnostic_contract_id",
    "classic_control_diagnostic_contract_version",
    "classic_control_diagnostic_acceptance_notes",
    "classic_control_diagnostic_formal_object_tags",
    "classic_control_diagnostic_shared_foundation_tags",
    "classic_control_diagnostic_workspace_entry_tags",
    "classic_control_diagnostic_workspace_route_tags",
    "classic_control_diagnostic_whole_machine_entry_targets",
    "classic_control_diagnostic_workspace_entry_routes",
    "classic_control_validate_diagnostic_contract",
    "classic_control_user_role_profiles",
    "classic_control_user_role_profile_find",
    "classic_control_external_bridges",
    "classic_control_external_bridge_find",
    "classic_control_external_bridge_policy",
    "classic_control_performance_profile",
    "classic_control_performance_profile_id",
    "classic_control_performance_measurement_policy",
    "classic_control_performance_baseline_cases",
    "classic_control_performance_baseline_case",
    "classic_control_performance_baseline_case_find",
    "classic_control_foundation_backflow_targets",
    "classic_control_foundation_freeze_gate_report",
    "classic_control_foundation_freeze_gate_report_format",
    "classic_control_write_foundation_freeze_gate_report_document",
    "classic_control_foundation_freeze_ready",
    "classic_control_first_usable_readiness_report",
    "classic_control_first_usable_readiness_report_format",
    "classic_control_write_first_usable_readiness_report_document",
    "classic_control_write_acceptance_case_report_document",
    "classic_control_write_acceptance_evaluation_document",
    "classic_control_public_capabilities",
    "classic_control_internal_validation_capabilities",
    "classic_control_frozen_objects",
    "classic_control_integration_targets",
    "classic_control_foundation_asset_names",
    "classic_control_asset_paths",
    "classic_control_frozen_asset_descriptors",
    "classic_control_frozen_asset_descriptor_find",
    "classic_control_frozen_asset_text",
    "classic_control_formal_asset_packs",
    "classic_control_formal_asset_pack_find",
    "classic_control_formal_objects",
    "classic_control_formal_object_find",
    "classic_control_foundation_manifest",
    "classic_control_foundation_manifest_format",
    "classic_control_foundation_asset_document",
    "classic_control_foundation_asset_document_read",
    "classic_control_foundation_asset_documents",
    "classic_control_foundation_asset_status",
    "classic_control_foundation_asset_sync_report_format",
    "classic_control_foundation_packet",
    "classic_control_workspace_entry_asset_path",
    "classic_control_reference_alignment",
    "classic_control_hardware_evaluation_lanes",
    "classic_control_foundation_source_docs",
    "classic_control_foundation_writeback_documents",
    "classic_control_foundation_writeback_document",
    "classic_control_foundation_workspace_entry",
    "classic_control_foundation_workspace_entry_format",
    "classic_control_verify_foundation_assets",
    "classic_control_write_foundation_asset_sync_report_document",
    "classic_control_write_foundation_asset_document",
    "classic_control_write_foundation_writeback_document",
    "classic_control_write_foundation_writeback_documents",
    "classic_control_write_foundation_workspace_entry_document",
    "classic_control_write_foundation_assets",
    "classic_control_write_foundation_manifest_document",
    "classic_control_surface_packet",
    "classic_control_load_frozen_sample_package",
    "classic_control_capability_promotion_statuses",
    "classic_control_promotion_rules",
    "classic_control_promotion_rule_find",
    "classic_control_public_acceptance_surfaces",
    "classic_control_public_acceptance_surface_find",
    "classic_control_public_sample_packages",
    "classic_control_public_sample_package",
    "classic_control_public_sample_package_find",
    "classic_control_reference_profiles",
    "classic_control_shared_foundation_reuse_point_find",
    "classic_control_shared_foundation_reuse_points",
    "classic_control_stage_deliverable",
    "classic_control_stage_deliverable_find",
    "classic_control_workspace_entry_routes",
    "classic_control_workspace_route_contracts",
    "classic_control_workspace_route_contract_find",
    "load_classic_control_frozen_sample_package",
    "classic_control_stage_deliverables",
    "classic_control_template_asset",
    "classic_control_template_asset_find",
    "classic_control_template_assets",
    "classic_control_workflow_contracts",
    "classic_control_workflow_contract_find",
    "hala_control_classic_acceptance_cases",
    "hala_control_classic_acceptance_case_find",
    "hala_control_classic_acceptance_case_report",
    "hala_control_classic_acceptance_case_reports",
    "hala_control_classic_acceptance_case_report_format",
    "hala_control_classic_acceptance_evaluation",
    "hala_control_classic_acceptance_evaluation_format",
    "hala_control_classic_acceptance_gates",
    "hala_control_classic_acceptance_gate_spec_find",
    "hala_control_classic_capability_commitments",
    "hala_control_classic_capability_commitment_find",
    "hala_control_classic_relationship_contracts",
    "hala_control_classic_relationship_contract_find",
    "hala_control_classic_delivery_checklist",
    "hala_control_classic_delivery_checklist_item_find",
    "hala_control_classic_diagnostic_contract",
    "hala_control_classic_diagnostic_contract_id",
    "hala_control_classic_diagnostic_contract_version",
    "hala_control_classic_diagnostic_acceptance_notes",
    "hala_control_classic_diagnostic_formal_object_tags",
    "hala_control_classic_diagnostic_shared_foundation_tags",
    "hala_control_classic_diagnostic_workspace_entry_tags",
    "hala_control_classic_diagnostic_workspace_route_tags",
    "hala_control_classic_diagnostic_whole_machine_entry_targets",
    "hala_control_classic_diagnostic_workspace_entry_routes",
    "hala_control_classic_validate_diagnostic_contract",
    "hala_control_classic_user_role_profiles",
    "hala_control_classic_user_role_profile_find",
    "hala_control_classic_external_bridges",
    "hala_control_classic_external_bridge_find",
    "hala_control_classic_external_bridge_policy",
    "hala_control_classic_performance_profile",
    "hala_control_classic_performance_profile_id",
    "hala_control_classic_performance_measurement_policy",
    "hala_control_classic_performance_baseline_cases",
    "hala_control_classic_performance_baseline_case",
    "hala_control_classic_performance_baseline_case_find",
    "hala_control_classic_foundation_backflow_targets",
    "hala_control_classic_foundation_freeze_gate_report",
    "hala_control_classic_foundation_freeze_gate_report_format",
    "hala_control_classic_write_foundation_freeze_gate_report_document",
    "hala_control_classic_foundation_freeze_ready",
    "hala_control_classic_first_usable_readiness_report",
    "hala_control_classic_first_usable_readiness_report_format",
    "hala_control_classic_write_first_usable_readiness_report_document",
    "hala_control_classic_write_acceptance_case_report_document",
    "hala_control_classic_write_acceptance_evaluation_document",
    "hala_control_classic_public_capabilities",
    "hala_control_classic_internal_validation_capabilities",
    "hala_control_classic_frozen_objects",
    "hala_control_classic_integration_targets",
    "hala_control_classic_foundation_asset_names",
    "hala_control_classic_asset_paths",
    "hala_control_classic_frozen_asset_descriptors",
    "hala_control_classic_frozen_asset_descriptor_find",
    "hala_control_classic_frozen_asset_text",
    "hala_control_classic_formal_asset_packs",
    "hala_control_classic_formal_asset_pack_find",
    "hala_control_classic_formal_objects",
    "hala_control_classic_formal_object_find",
    "hala_control_classic_foundation_manifest",
    "hala_control_classic_foundation_manifest_format",
    "hala_control_classic_foundation_asset_document",
    "hala_control_classic_foundation_asset_document_read",
    "hala_control_classic_foundation_asset_documents",
    "hala_control_classic_foundation_asset_status",
    "hala_control_classic_foundation_asset_sync_report_format",
    "hala_control_classic_write_foundation_asset_sync_report_document",
    "hala_control_classic_foundation_packet",
    "hala_control_classic_workspace_entry_asset_path",
    "hala_control_classic_reference_alignment",
    "hala_control_classic_hardware_evaluation_lanes",
    "hala_control_classic_foundation_source_docs",
    "hala_control_classic_foundation_writeback_documents",
    "hala_control_classic_foundation_writeback_document",
    "hala_control_classic_foundation_workspace_entry",
    "hala_control_classic_workspace_entry_format",
    "hala_control_classic_verify_foundation_assets",
    "hala_control_classic_write_foundation_asset_document",
    "hala_control_classic_write_foundation_writeback_document",
    "hala_control_classic_write_foundation_writeback_documents",
    "hala_control_classic_write_workspace_entry_document",
    "hala_control_classic_write_foundation_assets",
    "hala_control_classic_write_foundation_manifest_document",
    "hala_control_classic_surface_packet",
    "hala_control_classic_load_frozen_sample_package",
    "hala_control_classic_capability_promotion_statuses",
    "hala_control_classic_promotion_rules",
    "hala_control_classic_promotion_rule_find",
    "hala_control_classic_public_acceptance_surfaces",
    "hala_control_classic_public_acceptance_surface_find",
    "hala_control_classic_public_sample_packages",
    "hala_control_classic_public_sample_package",
    "hala_control_classic_public_sample_package_find",
    "hala_control_classic_reference_profiles",
    "hala_control_classic_shared_foundation_reuse_point_find",
    "hala_control_classic_shared_foundation_reuse_points",
    "hala_control_classic_stage_deliverable",
    "hala_control_classic_stage_deliverable_find",
    "hala_control_classic_stage_deliverables",
    "hala_control_classic_template_asset",
    "hala_control_classic_template_asset_find",
    "hala_control_classic_template_assets",
    "hala_control_classic_workflow_contracts",
    "hala_control_classic_workflow_contract_find",
    "hala_control_classic_workspace_entry_routes",
    "hala_control_classic_workspace_route_contracts",
    "hala_control_classic_workspace_route_contract_find",
]

# ── C-accelerated fast paths (transparent fallback to Python) ────

_py_step_response = step_response
_py_pid = pid
_py_bode = bode


def _resolve_step_time_vector(T, n_points, dt):
    if T is None:
        count = int(n_points)
        if count <= 0:
            raise ValueError("n_points must be positive")
        step = float(dt)
        if step <= 0.0:
            raise ValueError("dt must be positive")
        return _np.linspace(0.0, step * (count - 1), count, dtype=_np.float64)

    if _np.isscalar(T):
        count = int(n_points)
        if count <= 0:
            raise ValueError("n_points must be positive")
        final_time = float(T)
        if final_time < 0.0:
            raise ValueError("T must be non-negative")
        return _np.linspace(0.0, final_time, count, dtype=_np.float64)

    return _np.asarray(T, dtype=_np.float64)


def _pid_setpoint_fallback(Kp, Ki, Kd, setpoint, dt):
    step = float(dt)
    if step <= 0.0:
        raise ValueError("dt must be positive")

    sp_arr = _np.asarray(setpoint, dtype=_np.float64).reshape(-1)
    out = _np.empty(sp_arr.size, dtype=_np.float64)
    integral = 0.0
    prev_error = 0.0

    for index, error in enumerate(sp_arr):
        integral += error * step
        derivative = (error - prev_error) / step
        out[index] = float(Kp) * error + float(Ki) * integral + float(Kd) * derivative
        prev_error = error

    return out


def _load_control_clib():
    try:
        from hala.backends._clib import get_lib
        return get_lib()
    except Exception:
        pass
    try:
        from hala._c_bridge import _get_lib
        return _get_lib()
    except Exception:
        return None


_clib = _load_control_clib()


if _clib is not None:
    import ctypes as _ct

    _dp = _ct.POINTER(_ct.c_double)
else:
    _ct = None
    _dp = None

def step_response(sys_or_num, den=None, T=None, n_points=500, dt=0.01,
                  *args, **kwargs):
    """Step response with C acceleration.

    When called with explicit (num, den) coefficient arrays and a
    time vector or n_points/dt, the C implementation is used.
    Falls back to the full Python version for TransferFunction /
    StateSpace objects or unsupported argument combinations.
    """
    try:
        if (
            den is not None
            and _clib is not None
            and hasattr(_clib, 'hala_control_step_response')
        ):
            num_arr = _np.ascontiguousarray(sys_or_num, dtype=_np.float64)
            den_arr = _np.ascontiguousarray(den, dtype=_np.float64)
            n_num = len(num_arr)
            n_den = len(den_arr)
            t_out = _np.empty(n_points, dtype=_np.float64)
            y_out = _np.empty(n_points, dtype=_np.float64)
            _clib.hala_control_step_response(
                num_arr.ctypes.data_as(_dp), n_num,
                den_arr.ctypes.data_as(_dp), n_den,
                t_out.ctypes.data_as(_dp),
                y_out.ctypes.data_as(_dp),
                n_points,
                _ct.c_double(float(dt)),
            )
            return TimeResponse(t_out, y_out)
    except Exception:
        pass

    if den is not None:
        tf_sys = TransferFunction(sys_or_num, den)
        return _py_step_response(
            tf_sys,
            T=_resolve_step_time_vector(T, n_points, dt),
            *args,
            **kwargs,
        )
    return _py_step_response(sys_or_num, T=T, *args, **kwargs)


def pid(Kp, Ki, Kd, setpoint=None, n_points=500, dt=0.01,
        *args, **kwargs):
    """PID simulation with C acceleration.

    When *setpoint* is a 1-D array the C kernel computes the
    controller output directly. Falls back to Python otherwise.
    """
    try:
        if (
            setpoint is not None
            and _clib is not None
            and hasattr(_clib, 'hala_control_pid')
        ):
            sp_arr = _np.ascontiguousarray(setpoint, dtype=_np.float64)
            n = len(sp_arr)
            out = _np.empty(n, dtype=_np.float64)
            _clib.hala_control_pid(
                _ct.c_double(float(Kp)),
                _ct.c_double(float(Ki)),
                _ct.c_double(float(Kd)),
                sp_arr.ctypes.data_as(_dp),
                out.ctypes.data_as(_dp),
                n,
                _ct.c_double(float(dt)),
            )
            return out
    except Exception:
        pass

    if setpoint is not None:
        return _pid_setpoint_fallback(Kp, Ki, Kd, setpoint, dt)
    return _py_pid(Kp, Ki, Kd, *args, **kwargs)


def bode(sys_or_num, den=None, omega=None, n_points=500,
         *args, **kwargs):
    """Bode magnitude/phase with C acceleration.

    Accelerated path is used when (num, den) coefficient arrays and an
    omega vector are provided.
    """
    try:
        if (
            den is not None
            and omega is not None
            and _clib is not None
            and hasattr(_clib, 'hala_control_bode')
        ):
            num_arr = _np.ascontiguousarray(sys_or_num, dtype=_np.float64)
            den_arr = _np.ascontiguousarray(den, dtype=_np.float64)
            omega_arr = _np.ascontiguousarray(omega, dtype=_np.float64)
            n_w = len(omega_arr)
            mag = _np.empty(n_w, dtype=_np.float64)
            phase = _np.empty(n_w, dtype=_np.float64)
            _clib.hala_control_bode(
                num_arr.ctypes.data_as(_dp), len(num_arr),
                den_arr.ctypes.data_as(_dp), len(den_arr),
                omega_arr.ctypes.data_as(_dp),
                mag.ctypes.data_as(_dp),
                phase.ctypes.data_as(_dp),
                n_w,
            )
            return omega_arr, mag, phase
    except Exception:
        pass

    if den is not None:
        tf_sys = TransferFunction(sys_or_num, den)
        return _py_bode(tf_sys, omega=omega, n_points=n_points, *args, **kwargs)
    return _py_bode(sys_or_num, omega=omega, *args, **kwargs)
