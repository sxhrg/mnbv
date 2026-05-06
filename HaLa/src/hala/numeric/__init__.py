"""
HaLa 数值计算模块

提供矩阵运算、线性代数、数值积分、优化、FFT 等功能。
可选 C 加速（插值、线性代数、统计、信号处理、优化等）。
"""

import ctypes as _ct
import importlib as _importlib
import math as _math
import operator as _operator

import numpy as _np

from hala.numeric.matrix import (
    Matrix, array, zeros, ones, eye, diag,
    linspace, arange, rand, randn
)
from hala.numeric.integrate import (
    quad, dblquad, tplquad,
    trapz, simps, cumtrapz,
    odeint, solve_ivp, solve_bvp,
    gradient, diff_numerical
)
from hala.numeric.optimize import (
    minimize, minimize_scalar, minimize_global,
    fsolve, root, brentq, newton, bisect,
    least_squares, curve_fit,
    linprog
)
from hala.numeric.fft import (
    fft, ifft, fft2, ifft2, fftn, ifftn,
    rfft, irfft, rfft2, irfft2,
    fftshift, ifftshift, fftfreq, rfftfreq,
    power_spectrum, spectrogram, hilbert
)
from hala.numeric.interpolate import (
    interp1d, interp2d, griddata,
    spline, pchip, akima,
    polyfit, polyval, polyder, polyint, roots_poly
)
from hala.numeric.special import (
    gamma, gammaln, factorial, factorial2, comb, perm,
    beta, betainc, digamma,
    erf, erfc, erfinv, erfcinv,
    jv, yv, iv, kv, j0, j1, y0, y1, jn_zeros,
    legendre, chebyshev_t, chebyshev_u, hermite, laguerre,
    ellipk, ellipe, zeta, airy, sinc
)
from hala.numeric.packet import (
    NumericDenseCorePacket,
    NumericDenseCoreSurfaceContract,
    NumericSimdMode,
    NumericSimdState,
    numeric_dense_core_packet,
    numeric_simd_state,
    set_numeric_simd_mode,
)
from hala.numeric.float_model import (
    ExceptionDetailRecord,
    ExceptionFlagRecord,
    ExceptionName,
    FloatModelAcceptanceCase,
    FloatModelAcceptanceGate,
    FloatModelAcceptanceReport,
    FloatModelAssetStatus,
    FloatModelAssetSyncReport,
    FloatModelBridgePlan,
    FloatModelCapabilityBoundary,
    FloatModelCommitmentLevel,
    FloatModelDiagnosticSnapshot,
    FloatModelDiagnosticCachePack,
    FloatModelDeliveryChecklistItem,
    FloatModelFormalObject,
    FloatModelFormalObjectEnvelope,
    FloatModelFoundationPacket,
    FloatModelGateDimension,
    FloatModelGateResult,
    FloatModelHardwarePath,
    FloatModelAlgorithmErrorBudgetingEntry,
    FloatModelInputUnitNormalizationEntry,
    FloatModelPrecisionPolicyConfirmationEntry,
    FloatModelNativeAlignment,
    FloatModelObjectSemantics,
    FloatModelRelationshipContract,
    FloatModelResultObjectPack,
    FloatModelScenarioSample,
    FloatModelStageCommitment,
    FloatModelStage,
    FloatModelTemplateAsset,
    FloatModelWarningLevel,
    FloatModelWarningSnapshot,
    FloatModelWorkspaceEntry,
    FloatModelWorkflowContract,
    NativeWidePrecisionDescriptor,
    PrecisionFamilyDeclaration,
    PrecisionFamilyName,
    ReferenceCompareBatch,
    ReferenceCompareBatchFormalContext,
    ReferenceCompareRequest,
    ReferenceComparisonArchive,
    RoundingMode,
    RoundingModeSnapshot,
    execute_reference_compare_batch,
    error_stability_repro_sample,
    error_stability_repro_sample_document,
    exception_flag_record,
    exception_flag_record_document,
    float_model_acceptance_cases_document,
    float_model_acceptance_cases,
    float_model_acceptance_gates_document,
    float_model_acceptance_gates,
    float_model_acceptance_metrics,
    float_model_acceptance_metrics_document,
    float_model_live_acceptance_metrics,
    float_model_live_acceptance_metrics_document,
    float_model_acceptance_report,
    float_model_live_acceptance_report,
    float_model_acceptance_report_document,
    float_model_live_acceptance_report_document,
    float_model_acceptance_thresholds_document,
    float_model_acceptance_thresholds,
    float_model_document,
    float_model_document_asset_path,
    float_model_document_asset_paths,
    float_model_document_read,
    float_model_document_status,
    float_model_write_foundation_document,
    float_model_write_foundation_documents,
    float_model_asset_document,
    float_model_asset_document_read,
    float_model_asset_documents,
    float_model_asset_paths,
    float_model_asset_status,
    float_model_asset_sync_report,
    float_model_asset_sync_report_document,
    float_model_bridge_plan_document,
    float_model_bridge_plans_document,
    float_model_bridge_plans,
    float_model_capability_boundaries,
    float_model_diagnostic_cache_pack_document,
    float_model_diagnostic_cache_pack,
    float_model_diagnostic_snapshot,
    float_model_diagnostic_snapshot_document,
    float_model_live_diagnostic_snapshot,
    float_model_live_diagnostic_snapshot_document,
    float_model_delivery_checklist_document,
    float_model_delivery_checklist,
    float_model_delivery_manifest_document,
    float_model_delivery_manifest,
    float_model_formal_object_catalog_document,
    float_model_external_reference_policy_document,
    float_model_foundation_backflow_targets_document,
    float_model_formal_objects,
    float_model_formal_object_envelope,
    float_model_formal_object_envelope_document,
    float_model_formal_object_envelopes,
    float_model_formal_object_envelopes_document,
    float_model_formal_object_semantics,
    float_model_foundation_asset_document,
    float_model_foundation_contract_document,
    float_model_foundation_packet,
    float_model_hardware_profile_document,
    float_model_hardware_paths_document,
    float_model_hardware_paths,
    float_model_algorithm_error_budgeting_entry_document,
    float_model_algorithm_error_budgeting_entry,
    float_model_live_algorithm_error_budgeting_entry_document,
    float_model_live_algorithm_error_budgeting_entry,
    float_model_precision_policy_confirmation_entry_document,
    float_model_precision_policy_confirmation_entry,
    float_model_live_precision_policy_confirmation_entry_document,
    float_model_live_precision_policy_confirmation_entry,
    float_model_exception_flag_record_batch_replay_document,
    float_model_exception_flag_record_batch_replay,
    float_model_live_exception_flag_record_batch_replay,
    float_model_live_exception_flag_record_batch_replay_document,
    float_model_input_unit_normalization_entry_document,
    float_model_input_unit_normalization_entry,
    float_model_live_input_unit_normalization_entry_document,
    float_model_live_input_unit_normalization_entry,
    float_model_input_unit_normalization_sample_document,
    float_model_live_alignment,
    float_model_live_alignment_document,
    float_model_native_alignment,
    float_model_native_alignment_document,
    float_model_capability_boundaries_document,
    float_model_public_samples_document,
    float_model_public_sample_catalog_document,
    float_model_formal_object_semantics_document,
    float_model_relationship_matrix_document,
    float_model_relationship_matrix,
    float_model_reference_compare_batch_validation_document,
    float_model_reference_compare_batch_validation,
    float_model_live_reference_compare_batch_validation,
    float_model_live_reference_compare_batch_validation_document,
    float_model_result_object_pack_document,
    float_model_result_object_pack,
    float_model_shared_foundation_dependencies_document,
    float_model_stage_commitments_document,
    float_model_stage_commitments,
    float_model_input_unit_normalization_sample,
    float_model_teaching_sample,
    float_model_teaching_sample_document,
    float_model_internal_validation_sample_catalog_document,
    float_model_template_asset_catalog_document,
    float_model_template_bundle_document,
    float_model_template_assets,
    float_model_warning_snapshot,
    float_model_warning_snapshot_document,
    float_model_live_warning_snapshot,
    float_model_live_warning_snapshot_document,
    float_model_whole_machine_routes_document,
    float_model_write_asset,
    float_model_write_foundation_asset_document,
    float_model_write_foundation_assets,
    float_model_workspace_entry_document,
    float_model_workspace_entry,
    float_model_workflow_contracts_document,
    float_model_workflow_contracts,
    native_wide_precision_descriptor,
    native_wide_precision_descriptors,
    native_wide_precision_descriptors_document,
    precision_family_declaration,
    precision_family_declaration_document,
    reference_compare_batch_document,
    reference_comparison_archive,
    reference_comparison_archive_document,
    reference_comparison_archive_f128_qd,
    reference_comparison_archive_f128_qd_document,
    reference_comparison_archive_f80_dd,
    reference_comparison_archive_f80_dd_document,
    rounding_mode_snapshot,
    rounding_mode_snapshot_document,
)
from hala.numeric.error_propagation import (
    AcceptanceDimension,
    ConditionAmplificationRecord,
    DistortionEvidence,
    DistortionEvidencePack,
    ErrorBudgetTable,
    ErrorPropagationAssetSyncReport,
    ErrorPropagationFoundationPacket,
    ErrorPropagationTrackerSnapshot,
    FoundationStage,
    StabilityDiagnosticCard,
    StabilityLevel,
    error_propagation_acceptance_cases,
    error_propagation_acceptance_gates,
    error_propagation_acceptance_report,
    error_propagation_acceptance_report_document,
    error_propagation_asset_documents,
    error_propagation_asset_paths,
    error_propagation_asset_sync_report,
    error_propagation_diagnostic_cache_pack_document,
    error_propagation_foundation_asset_document,
    error_propagation_foundation_contract_document,
    error_propagation_foundation_packet,
    error_propagation_native_alignment,
    error_propagation_public_samples_document,
    error_propagation_result_object_pack_document,
    error_propagation_route_contracts,
    error_propagation_template_assets,
    error_propagation_template_bundle_document,
    error_propagation_workspace_entry,
    error_propagation_workspace_entry_document,
    error_propagation_write_asset,
    error_propagation_write_foundation_assets,
)
from hala.numeric.multiprecision_foundation import (
    HALA_MULTIPRECISION_FOUNDATION_PACKET,
    MultiprecisionAcceptanceGate,
    MultiprecisionAcceptanceAxis,
    MultiprecisionAcceptanceReport,
    MultiprecisionFoundationPacket,
    MultiprecisionFormalObject,
    MultiprecisionObjectSemantics,
    MultiprecisionRouteContract,
    MultiprecisionGateDimension,
    MultiprecisionGateResult,
    MultiprecisionProjectEngineeringPackage,
    MultiprecisionResultObjectPack,
    MultiprecisionReportArchive,
    MultiprecisionScenarioSample,
    MultiprecisionSessionSummary,
    MultiprecisionStage,
    MultiprecisionTemplateAsset,
    MultiprecisionTransitionEvent,
    MultiprecisionWorkspaceEntry,
    PrecisionSwitchTraceArchive,
    PromotionDecisionExample,
    PromotionStrategyCardRecord,
    TrustedResultArchive,
    multiprecision_acceptance_gates,
    multiprecision_acceptance_axes,
    multiprecision_acceptance_report,
    multiprecision_acceptance_report_document,
    multiprecision_asset_documents,
    multiprecision_formal_objects,
    multiprecision_formal_object_semantics,
    multiprecision_foundation_asset_document,
    multiprecision_foundation_contract_document,
    multiprecision_foundation_manifest,
    multiprecision_foundation_packet,
    multiprecision_project_engineering_package,
    multiprecision_project_engineering_package_document,
    multiprecision_public_samples,
    multiprecision_public_samples_document,
    multiprecision_route_contracts,
    multiprecision_report_archive,
    multiprecision_report_archive_document,
    multiprecision_result_object_pack,
    multiprecision_result_object_pack_document,
    multiprecision_session_summary,
    multiprecision_template_assets,
    multiprecision_template_bundle_document,
    multiprecision_workspace_entry,
    multiprecision_workspace_entry_document,
    multiprecision_write_asset,
    multiprecision_write_foundation_assets,
    precision_switch_trace_archive,
    promotion_strategy_card_record,
    trusted_result_archive,
)
from hala.numeric.interval_foundation import (
    HALA_INTERVAL_FOUNDATION_PACKET,
    IntervalAcceptanceGate,
    IntervalAcceptanceReport,
    IntervalFoundationPacket,
    IntervalFormalObject,
    IntervalGateDimension,
    IntervalGateResult,
    IntervalResultObjectPack,
    IntervalScenarioSample,
    IntervalStage,
    IntervalWorkspaceEntry,
    interval_acceptance_gates,
    interval_acceptance_report,
    interval_acceptance_report_document,
    interval_asset_documents,
    interval_formal_objects,
    interval_foundation_asset_document,
    interval_foundation_contract_document,
    interval_foundation_manifest,
    interval_foundation_packet,
    interval_public_samples,
    interval_public_samples_document,
    interval_result_object_pack,
    interval_result_object_pack_document,
    interval_workspace_entry,
    interval_workspace_entry_document,
    interval_write_asset,
    interval_write_foundation_assets,
)
from hala.numeric.units_foundation import (
    HALA_UNITS_FOUNDATION_PACKET,
    UnitsAcceptanceAxis,
    UnitsAcceptanceGate,
    UnitsAcceptanceReport,
    UnitsFoundationPacket,
    UnitsFormalObject,
    UnitsGateDimension,
    UnitsGateResult,
    UnitsHelpTemplateBundle,
    UnitsObjectSemantics,
    UnitsOfflineDistributionManifest,
    UnitsResultObjectPack,
    UnitsRouteContract,
    UnitsScenarioSample,
    UnitsStage,
    UnitsTemplateAsset,
    UnitsWorkspaceEntry,
    units_acceptance_axes,
    units_acceptance_gates,
    units_acceptance_report,
    units_acceptance_report_document,
    units_asset_documents,
    units_formal_object_semantics,
    units_formal_objects,
    units_foundation_asset_document,
    units_foundation_contract_document,
    units_foundation_manifest,
    units_foundation_packet,
    units_help_template_bundle,
    units_help_template_bundle_document,
    units_offline_distribution_manifest,
    units_offline_distribution_manifest_document,
    units_public_samples,
    units_public_samples_document,
    units_result_object_pack,
    units_result_object_pack_document,
    units_route_contracts,
    units_template_assets,
    units_workspace_entry,
    units_workspace_entry_document,
    units_write_asset,
    units_write_foundation_assets,
)
from hala.numeric.rootfind_foundation import (
    HALA_ROOTFIND_FOUNDATION_PACKET,
    RootfindAcceptanceAxis,
    RootfindAcceptanceGate,
    RootfindAcceptanceReport,
    RootfindBenchmarkReferencePack,
    RootfindBenchmarkReferencePackage,
    RootfindFormalObject,
    RootfindFoundationPacket,
    RootfindGateDimension,
    RootfindGateResult,
    RootfindHelpTemplateBundle,
    RootfindObjectSemantics,
    RootfindResultObjectPack,
    RootfindScenarioSample,
    RootfindStage,
    RootfindTemplateAsset,
    RootfindWorkspaceEntry,
    rootfind_acceptance_axes,
    rootfind_acceptance_gates,
    rootfind_acceptance_report,
    rootfind_acceptance_report_document,
    rootfind_asset_documents,
    rootfind_benchmark_reference_pack,
    rootfind_benchmark_reference_pack_document,
    rootfind_benchmark_reference_package,
    rootfind_benchmark_reference_package_document,
    rootfind_formal_object_semantics,
    rootfind_formal_objects,
    rootfind_foundation_asset_document,
    rootfind_foundation_contract_document,
    rootfind_foundation_manifest,
    rootfind_foundation_packet,
    rootfind_help_template_bundle,
    rootfind_help_template_bundle_document,
    rootfind_parameter_scan_snapshot_document,
    rootfind_parameter_scan_replay_snapshot_document,
    rootfind_public_samples,
    rootfind_public_samples_document,
    rootfind_result_object_pack,
    rootfind_result_object_pack_document,
    rootfind_template_assets,
    rootfind_template_bundle_document,
    rootfind_workspace_entry,
    rootfind_workspace_entry_document,
    rootfind_write_asset,
    rootfind_write_foundation_assets,
)
from hala.numeric.quadrature_foundation import (
    HALA_QUADRATURE_FOUNDATION_PACKET,
    AdaptiveTraceEntryRecord,
    AdaptiveTraceRecord,
    ErrorAccumulationTableRecord,
    ErrorBucketRecord,
    QuadratureAcceptanceAxis,
    QuadratureAcceptanceGate,
    QuadratureAcceptanceReport,
    QuadratureDiagnosticCachePack,
    QuadratureDomainObject,
    QuadratureFormalObject,
    QuadratureFoundationPacket,
    QuadratureGateDimension,
    QuadratureGateResult,
    QuadratureObjectSemantics,
    QuadratureResultObjectPack,
    QuadratureScenarioSample,
    QuadratureStage,
    QuadratureSubintervalNode,
    QuadratureTemplateAsset,
    QuadratureWorkspaceEntry,
    SubintervalTreeRecord,
    quadrature_acceptance_axes,
    quadrature_acceptance_gates,
    quadrature_acceptance_report,
    quadrature_acceptance_report_document,
    quadrature_asset_documents,
    quadrature_diagnostic_cache_pack,
    quadrature_diagnostic_cache_pack_document,
    quadrature_formal_object_semantics,
    quadrature_formal_objects,
    quadrature_foundation_asset_document,
    quadrature_foundation_contract_document,
    quadrature_foundation_manifest,
    quadrature_foundation_packet,
    quadrature_public_samples,
    quadrature_public_samples_document,
    quadrature_result_object_pack,
    quadrature_result_object_pack_document,
    quadrature_template_assets,
    quadrature_template_bundle_document,
    quadrature_workspace_entry,
    quadrature_workspace_entry_document,
    quadrature_write_asset,
    quadrature_write_foundation_assets,
)
from hala.numeric.diff_foundation import (
    HALA_DIFF_FOUNDATION_PACKET,
    DifferenceTemplateArchive,
    DiffAcceptanceAxis,
    DiffAcceptanceGate,
    DiffAcceptanceReport,
    DiffDiagnosticCachePack,
    DiffFormalObject,
    DiffFoundationPacket,
    DiffGateDimension,
    DiffGateResult,
    DiffResultObjectPack,
    DiffScenarioSample,
    DiffStage,
    DiffTemplateAsset,
    DiffWorkspaceEntry,
    NoiseAmplificationDiagnostic,
    SensitivityResultPack,
    StepSizeSelectionRecord,
    diff_acceptance_axes,
    diff_acceptance_gates,
    diff_acceptance_report,
    diff_acceptance_report_document,
    diff_asset_documents,
    diff_diagnostic_cache_pack,
    diff_diagnostic_cache_pack_document,
    diff_formal_objects,
    diff_foundation_asset_document,
    diff_foundation_contract_document,
    diff_foundation_manifest,
    diff_foundation_packet,
    diff_public_samples,
    diff_public_samples_document,
    diff_result_object_pack,
    diff_result_object_pack_document,
    diff_template_assets,
    diff_template_bundle_document,
    diff_workspace_entry,
    diff_workspace_entry_document,
    diff_write_asset,
    diff_write_foundation_assets,
)
from hala.numeric.random_foundation import (
    HALA_RANDOM_FOUNDATION_PACKET,
    RandomAcceptanceGate,
    RandomAcceptanceReport,
    RandomFormalObject,
    RandomFoundationPacket,
    RandomGateDimension,
    RandomGateResult,
    RandomProjectEngineeringPackage,
    RandomReportArchive,
    RandomResultObjectPack,
    RandomScenarioSample,
    RandomStage,
    RandomStreamObject,
    RandomTemplateAsset,
    RandomWorkspaceEntry,
    ReproducibilityCredential,
    SamplingPlanTable,
    VarianceConvergenceCurve,
    random_acceptance_axes,
    random_acceptance_gates,
    random_acceptance_report,
    random_acceptance_report_document,
    random_asset_documents,
    random_formal_objects,
    random_foundation_asset_document,
    random_foundation_contract_document,
    random_foundation_manifest,
    random_foundation_packet,
    random_project_engineering_package,
    random_project_engineering_package_document,
    random_public_samples,
    random_public_samples_document,
    random_report_archive,
    random_report_archive_document,
    random_result_object_pack,
    random_result_object_pack_document,
    random_template_assets,
    random_template_bundle_document,
    random_workspace_entry,
    random_workspace_entry_document,
    random_write_asset,
    random_write_foundation_assets,
)
from hala.numeric.series_foundation import (
    HALA_SERIES_FOUNDATION_PACKET,
    HALA_SERIES_SCHEMA_VERSION,
    HALA_SERIES_VERSION_TAG,
    AccelerationStrategyRecord,
    ConvergenceCriterionCard,
    SeriesAcceptanceAxis,
    SeriesAcceptanceGate,
    SeriesAcceptanceReport,
    SeriesFormalObject,
    SeriesFoundationPacket,
    SeriesGateDimension,
    SeriesGateResult,
    SeriesParameterScanReplaySnapshot,
    SeriesParameterScanSnapshot,
    SeriesProjectEngineeringPackage,
    SeriesReportArchive,
    SeriesResultObjectPack,
    SeriesScenarioSample,
    SeriesStage,
    SeriesTemplateAsset,
    SeriesTermCache,
    SeriesTermCacheRecord,
    SeriesWorkspaceEntry,
    TruncationErrorDescription,
    series_acceptance_axes,
    series_acceptance_gates,
    series_acceptance_report,
    series_acceptance_report_document,
    series_asset_documents,
    series_formal_objects,
    series_foundation_asset_document,
    series_foundation_contract_document,
    series_foundation_manifest,
    series_foundation_packet,
    series_parameter_scan_snapshot,
    series_parameter_scan_snapshot_document,
    series_project_engineering_package,
    series_project_engineering_package_document,
    series_public_samples,
    series_public_samples_document,
    series_report_archive,
    series_report_archive_document,
    series_result_object_pack,
    series_result_object_pack_document,
    series_template_assets,
    series_template_bundle_document,
    series_workspace_entry,
    series_workspace_entry_document,
    series_write_asset,
    series_write_foundation_assets,
)
from hala.numeric.matfunc_foundation import (
    HALA_MATFUNC_FOUNDATION_PACKET,
    HALA_MATFUNC_SCHEMA_VERSION,
    HALA_MATFUNC_VERSION_TAG,
    ErrorEvidencePacket,
    MatfuncAcceptanceAxis,
    MatfuncAcceptanceGate,
    MatfuncAcceptanceReport,
    MatfuncBenchmarkReferencePack,
    MatfuncFormalObject,
    MatfuncFoundationPacket,
    MatfuncGateDimension,
    MatfuncGateResult,
    MatfuncHelpTemplateBundle,
    MatfuncParameterScanSnapshot,
    MatfuncProjectEngineeringPackage,
    MatfuncReportArchive,
    MatfuncScenarioSample,
    MatfuncStage,
    MatfuncTemplateAsset,
    MatfuncWorkspaceEntry,
    MatrixFunctionRequestRecord,
    OperatorApproximationLog,
    SpectralDecompositionCache,
    matfunc_acceptance_axes,
    matfunc_acceptance_gates,
    matfunc_acceptance_report,
    matfunc_acceptance_report_document,
    matfunc_asset_documents,
    matfunc_benchmark_reference_pack,
    matfunc_benchmark_reference_pack_document,
    matfunc_formal_objects,
    matfunc_foundation_asset_document,
    matfunc_foundation_contract_document,
    matfunc_foundation_manifest,
    matfunc_foundation_packet,
    matfunc_help_template_bundle,
    matfunc_help_template_bundle_document,
    matfunc_parameter_scan_snapshot,
    matfunc_parameter_scan_snapshot_document,
    matfunc_project_engineering_package,
    matfunc_project_engineering_package_document,
    matfunc_public_samples,
    matfunc_public_samples_document,
    matfunc_report_archive,
    matfunc_report_archive_document,
    matfunc_template_assets,
    matfunc_workspace_entry,
    matfunc_workspace_entry_document,
    matfunc_write_asset,
    matfunc_write_foundation_assets,
)
from hala.numeric import formatbridge
from hala.numeric.formatbridge import (
    FormatBridgeHeader,
    formatbridge_matrix_binary_size,
    formatbridge_native_available,
    formatbridge_parse_header,
    formatbridge_probe_csv_shape,
    formatbridge_probe_tsv_shape,
    formatbridge_read_binary_matrix,
    formatbridge_read_binary_vector,
    formatbridge_read_csv,
    formatbridge_read_tsv,
    formatbridge_vector_binary_size,
    formatbridge_write_binary_matrix,
    formatbridge_write_binary_vector,
    formatbridge_write_csv,
    formatbridge_write_header,
    formatbridge_write_tsv,
)
from hala.numeric._surface import PythonSurfaceBackendPacket, python_surface_backend_packet
from hala.numeric.native_foundations import (
    AutoSelectAlgorithmCandidate,
    AutoSelectProblemParams,
    AutoSelectProblemType,
    AutoSelectReport,
    AutoSelectSmoothnessClass,
    BSpline,
    BoundEvidence,
    BezierCurve,
    BoundaryCondition,
    ContractionLog,
    ContractionRecord,
    CubicSpline,
    CurvatureCard,
    Dimension,
    DoubleDouble,
    Interval,
    IntervalAssertion,
    IntervalAssertionType,
    IntervalClass,
    RootBracket,
    RootCandidate,
    RootConvergenceCard,
    RootFindOptions,
    RootHistoryEntry,
    RootMultiplicityReport,
    RootSet,
    RootSolverStatus,
    MonteCarloResult,
    multiprecision_backend_report,
    ParamAxis,
    ParameterGrid,
    PrecisionSession,
    PrecisionSwitchEvent,
    PrecisionSwitchTrace,
    PromotionCard,
    QualityBenchmarkCase,
    QualityBenchmarkReport,
    QualityBenchmarkResult,
    QuasiSequence,
    RandomStream,
    SimdDispatchRecord,
    SimdFallbackStatement,
    SimdNumericDrift,
    SimdVectorPathAsset,
    SweepPlan,
    SweepResult,
    TrustedResult,
    autoselect_best_algorithm,
    autoselect_default_params,
    autoselect_recommend,
    autoselect_report_text,
    autoselect_score_candidate,
    build_parameter_grid,
    halton_point,
    interval_newton_step,
    parameter_sweep,
    quality_regression_check,
    quality_run,
    rootfind_bisection,
    rootfind_bracket_find,
    rootfind_bracket_subdivide,
    rootfind_brent,
    rootfind_default_options,
    rootfind_detect_multiplicity,
    rootfind_estimate_convergence_rate,
    rootfind_halley,
    rootfind_illinois,
    rootfind_newton,
    rootfind_polynomial_roots,
    rootfind_ridder,
    rootfind_secant,
    simd_abs_sum,
    simd_axpy,
    simd_copy,
    simd_dispatch_record,
    simd_dot,
    simd_fallback_statement,
    simd_fill,
    simd_kahan_sum,
    simd_max,
    simd_min,
    simd_norm2,
    simd_numeric_drift,
    simd_scal,
    simd_sum,
    simd_vadd,
    simd_vector_path_assets,
    simd_vmul,
    Unit,
    UnitAutoConversionRecord,
    UnitConstraintCard,
    UnitViolationEvidence,
    unit_convert,
    unit_convert_record,
    unit_lookup,
    unit_violation_evidence,
)

_DENSE_LINALG_EXPORTS = (
    "det",
    "inv",
    "pinv",
    "eig",
    "eigh",
    "eigvals",
    "svd",
    "qr",
    "lu",
    "cholesky",
    "norm",
    "rank",
    "trace",
    "solve",
    "lstsq",
    "cond",
    "matrix_power",
    "matrix_function_backend_report",
    "expm",
    "powm",
    "logm",
    "sinm",
    "cosm",
    "sqrtm",
)


def _dense_linalg_module():
    return _importlib.import_module("hala.linalg")


def _sync_dense_linalg_aliases(module=None):
    module = _dense_linalg_module() if module is None else module
    for name in _DENSE_LINALG_EXPORTS:
        globals()[name] = getattr(module, name)
    return module


def _dense_linalg_proxy(name):
    def _wrapper(*args, **kwargs):
        module = _sync_dense_linalg_aliases()
        return getattr(module, name)(*args, **kwargs)

    _wrapper.__name__ = name
    _wrapper.__qualname__ = name
    _wrapper.__module__ = __name__
    _wrapper.__doc__ = f"Compatibility proxy for hala.linalg.{name}."
    return _wrapper


for _dense_name in _DENSE_LINALG_EXPORTS:
    globals()[_dense_name] = _dense_linalg_proxy(_dense_name)

__all__ = [
    # 矩阵创建
    "Matrix",
    "array",
    "zeros",
    "ones",
    "eye",
    "diag",
    "linspace",
    "arange",
    "rand",
    "randn",

    # 线性代数
    "det",
    "inv",
    "pinv",
    "eig",
    "eigh",
    "eigvals",
    "svd",
    "qr",
    "lu",
    "cholesky",
    "norm",
    "rank",
    "trace",
    "solve",
    "lstsq",
    "cond",
    "matrix_power",
    "matrix_function_backend_report",
    "expm",
    "powm",
    "logm",
    "sinm",
    "cosm",
    "sqrtm",

    # 数值积分
    "quad",
    "dblquad",
    "tplquad",
    "trapz",
    "simps",
    "cumtrapz",
    "odeint",
    "solve_ivp",
    "solve_bvp",
    "gradient",
    "diff_numerical",

    # 优化
    "minimize",
    "minimize_scalar",
    "minimize_global",
    "fsolve",
    "root",
    "brentq",
    "newton",
    "bisect",
    "least_squares",
    "curve_fit",
    "linprog",

    # FFT
    "fft",
    "ifft",
    "fft2",
    "ifft2",
    "fftn",
    "ifftn",
    "rfft",
    "irfft",
    "rfft2",
    "irfft2",
    "fftshift",
    "ifftshift",
    "fftfreq",
    "rfftfreq",
    "power_spectrum",
    "spectrogram",
    "hilbert",

    # 插值
    "interp1d",
    "interp2d",
    "griddata",
    "spline",
    "pchip",
    "akima",
    "polyfit",
    "polyval",
    "polyder",
    "polyint",
    "roots_poly",

    # 特殊函数
    "gamma",
    "gammaln",
    "factorial",
    "factorial2",
    "comb",
    "perm",
    "beta",
    "betainc",
    "digamma",
    "erf",
    "erfc",
    "erfinv",
    "erfcinv",
    "jv",
    "yv",
    "iv",
    "kv",
    "j0",
    "j1",
    "y0",
    "y1",
    "jn_zeros",
    "legendre",
    "chebyshev_t",
    "chebyshev_u",
    "hermite",
    "laguerre",
    "ellipk",
    "ellipe",
    "zeta",
    "airy",
    "sinc",
    "NumericDenseCoreSurfaceContract",
    "NumericDenseCorePacket",
    "NumericSimdMode",
    "NumericSimdState",
    "PrecisionFamilyDeclaration",
    "PrecisionFamilyName",
    "ReferenceCompareBatch",
    "ReferenceCompareBatchFormalContext",
    "ReferenceCompareRequest",
    "RoundingMode",
    "RoundingModeSnapshot",
    "ExceptionName",
    "ExceptionDetailRecord",
    "ExceptionFlagRecord",
    "ReferenceComparisonArchive",
    "FloatModelStage",
    "FloatModelCommitmentLevel",
    "FloatModelGateDimension",
    "FloatModelCapabilityBoundary",
    "FloatModelFormalObject",
    "FloatModelObjectSemantics",
    "FloatModelWorkflowContract",
    "FloatModelAcceptanceGate",
    "FloatModelGateResult",
    "FloatModelAcceptanceReport",
    "FloatModelAcceptanceCase",
    "FloatModelTemplateAsset",
    "FloatModelBridgePlan",
    "FloatModelDiagnosticSnapshot",
    "FloatModelDiagnosticCachePack",
    "FloatModelDeliveryChecklistItem",
    "FloatModelHardwarePath",
    "FloatModelFormalObjectEnvelope",
    "FloatModelInputUnitNormalizationEntry",
    "FloatModelPrecisionPolicyConfirmationEntry",
    "FloatModelNativeAlignment",
    "FloatModelResultObjectPack",
    "FloatModelRelationshipContract",
    "FloatModelScenarioSample",
    "FloatModelStageCommitment",
    "FloatModelFoundationPacket",
    "FloatModelWorkspaceEntry",
    "FloatModelWarningLevel",
    "FloatModelWarningSnapshot",
    "NativeWidePrecisionDescriptor",
    "PythonSurfaceBackendPacket",
    "dense_vector_sum",
    "dense_vector_asum",
    "dense_vector_nrm2",
    "dense_vector_dot",
    "dense_vector_copy",
    "dense_vector_fill",
    "dense_vector_scal",
    "dense_vector_axpy",
    "dense_vector_vadd",
    "dense_vector_vmul",
    "numeric_dense_core_packet",
    "precision_family_declaration",
    "precision_family_declaration_document",
    "rounding_mode_snapshot",
    "rounding_mode_snapshot_document",
    "exception_flag_record",
    "exception_flag_record_document",
    "reference_compare_batch_document",
    "reference_comparison_archive",
    "reference_comparison_archive_document",
    "reference_comparison_archive_f128_qd",
    "reference_comparison_archive_f128_qd_document",
    "reference_comparison_archive_f80_dd",
    "reference_comparison_archive_f80_dd_document",
    "execute_reference_compare_batch",
    "float_model_formal_object_catalog_document",
    "float_model_formal_object_envelope",
    "float_model_formal_object_envelope_document",
    "float_model_formal_object_envelopes",
    "float_model_formal_object_envelopes_document",
    "float_model_formal_objects",
    "float_model_formal_object_semantics_document",
    "float_model_workflow_contracts",
    "float_model_workflow_contracts_document",
    "float_model_acceptance_gates_document",
    "float_model_acceptance_gates",
    "float_model_acceptance_metrics",
    "float_model_acceptance_metrics_document",
    "float_model_live_acceptance_metrics",
    "float_model_live_acceptance_metrics_document",
    "float_model_acceptance_report",
    "float_model_live_acceptance_report",
    "float_model_acceptance_report_document",
    "float_model_live_acceptance_report_document",
    "float_model_acceptance_cases_document",
    "float_model_acceptance_cases",
    "float_model_acceptance_thresholds_document",
    "float_model_acceptance_thresholds",
    "float_model_document",
    "float_model_document_asset_path",
    "float_model_document_asset_paths",
    "float_model_document_read",
    "float_model_document_status",
    "float_model_write_foundation_document",
    "float_model_write_foundation_documents",
    "FloatModelAssetStatus",
    "FloatModelAssetSyncReport",
    "FloatModelAlgorithmErrorBudgetingEntry",
    "float_model_asset_documents",
    "float_model_asset_paths",
    "float_model_asset_sync_report",
    "float_model_asset_sync_report_document",
    "float_model_bridge_plan_document",
    "float_model_bridge_plans_document",
    "float_model_capability_boundaries",
    "float_model_capability_boundaries_document",
    "float_model_template_assets",
    "float_model_template_bundle_document",
    "float_model_bridge_plans",
    "float_model_diagnostic_snapshot",
    "float_model_diagnostic_snapshot_document",
    "float_model_live_diagnostic_snapshot",
    "float_model_live_diagnostic_snapshot_document",
    "float_model_delivery_checklist_document",
    "float_model_delivery_checklist",
    "float_model_delivery_manifest_document",
    "float_model_hardware_profile_document",
    "float_model_hardware_paths_document",
    "float_model_hardware_paths",
    "float_model_external_reference_policy_document",
    "float_model_foundation_backflow_targets_document",
    "float_model_algorithm_error_budgeting_entry_document",
    "float_model_algorithm_error_budgeting_entry",
    "float_model_live_algorithm_error_budgeting_entry_document",
    "float_model_live_algorithm_error_budgeting_entry",
    "float_model_precision_policy_confirmation_entry_document",
    "float_model_precision_policy_confirmation_entry",
    "float_model_live_precision_policy_confirmation_entry_document",
    "float_model_live_precision_policy_confirmation_entry",
    "float_model_input_unit_normalization_entry_document",
    "float_model_input_unit_normalization_entry",
    "float_model_live_input_unit_normalization_entry_document",
    "float_model_live_input_unit_normalization_entry",
    "float_model_input_unit_normalization_sample_document",
    "float_model_delivery_manifest",
    "float_model_foundation_contract_document",
    "float_model_foundation_asset_document",
    "float_model_asset_document",
    "float_model_asset_document_read",
    "float_model_result_object_pack",
    "float_model_result_object_pack_document",
    "float_model_diagnostic_cache_pack",
    "float_model_diagnostic_cache_pack_document",
    "float_model_workspace_entry",
    "float_model_workspace_entry_document",
    "float_model_asset_status",
    "float_model_live_alignment",
    "float_model_live_alignment_document",
    "float_model_native_alignment",
    "float_model_native_alignment_document",
    "float_model_formal_object_semantics",
    "float_model_relationship_matrix_document",
    "float_model_relationship_matrix",
    "float_model_stage_commitments",
    "float_model_stage_commitments_document",
    "float_model_input_unit_normalization_sample",
    "float_model_teaching_sample",
    "float_model_teaching_sample_document",
    "error_stability_repro_sample",
    "error_stability_repro_sample_document",
    "float_model_exception_flag_record_batch_replay_document",
    "float_model_exception_flag_record_batch_replay",
    "float_model_live_exception_flag_record_batch_replay",
    "float_model_live_exception_flag_record_batch_replay_document",
    "float_model_internal_validation_sample_catalog_document",
    "float_model_public_sample_catalog_document",
    "float_model_public_samples_document",
    "float_model_reference_compare_batch_validation_document",
    "float_model_reference_compare_batch_validation",
    "float_model_live_reference_compare_batch_validation",
    "float_model_live_reference_compare_batch_validation_document",
    "float_model_foundation_packet",
    "float_model_shared_foundation_dependencies_document",
    "float_model_warning_snapshot",
    "float_model_warning_snapshot_document",
    "float_model_live_warning_snapshot",
    "float_model_live_warning_snapshot_document",
    "float_model_whole_machine_routes_document",
    "float_model_write_asset",
    "float_model_write_foundation_asset_document",
    "float_model_write_foundation_assets",
    "float_model_template_asset_catalog_document",
    "AcceptanceDimension",
    "ConditionAmplificationRecord",
    "DistortionEvidence",
    "DistortionEvidencePack",
    "ErrorBudgetTable",
    "ErrorPropagationAssetSyncReport",
    "ErrorPropagationFoundationPacket",
    "ErrorPropagationTrackerSnapshot",
    "FoundationStage",
    "StabilityDiagnosticCard",
    "StabilityLevel",
    "error_propagation_acceptance_cases",
    "error_propagation_acceptance_gates",
    "error_propagation_acceptance_report",
    "error_propagation_acceptance_report_document",
    "error_propagation_asset_documents",
    "error_propagation_asset_paths",
    "error_propagation_asset_sync_report",
    "error_propagation_diagnostic_cache_pack_document",
    "error_propagation_foundation_asset_document",
    "error_propagation_foundation_contract_document",
    "error_propagation_foundation_packet",
    "error_propagation_native_alignment",
    "error_propagation_public_samples_document",
    "error_propagation_result_object_pack_document",
    "error_propagation_route_contracts",
    "error_propagation_template_assets",
    "error_propagation_template_bundle_document",
    "error_propagation_workspace_entry",
    "error_propagation_workspace_entry_document",
    "error_propagation_write_asset",
    "error_propagation_write_foundation_assets",
    "HALA_MULTIPRECISION_FOUNDATION_PACKET",
    "MultiprecisionAcceptanceGate",
    "MultiprecisionAcceptanceAxis",
    "MultiprecisionAcceptanceReport",
    "MultiprecisionFoundationPacket",
    "MultiprecisionFormalObject",
    "MultiprecisionObjectSemantics",
    "MultiprecisionRouteContract",
    "MultiprecisionGateDimension",
    "MultiprecisionGateResult",
    "MultiprecisionProjectEngineeringPackage",
    "MultiprecisionResultObjectPack",
    "MultiprecisionReportArchive",
    "MultiprecisionScenarioSample",
    "MultiprecisionSessionSummary",
    "MultiprecisionStage",
    "MultiprecisionTemplateAsset",
    "MultiprecisionTransitionEvent",
    "MultiprecisionWorkspaceEntry",
    "PrecisionSwitchTraceArchive",
    "PromotionDecisionExample",
    "PromotionStrategyCardRecord",
    "TrustedResultArchive",
    "multiprecision_acceptance_axes",
    "multiprecision_acceptance_gates",
    "multiprecision_acceptance_report",
    "multiprecision_acceptance_report_document",
    "multiprecision_asset_documents",
    "multiprecision_formal_objects",
    "multiprecision_formal_object_semantics",
    "multiprecision_foundation_asset_document",
    "multiprecision_foundation_contract_document",
    "multiprecision_foundation_manifest",
    "multiprecision_foundation_packet",
    "multiprecision_project_engineering_package",
    "multiprecision_project_engineering_package_document",
    "multiprecision_public_samples",
    "multiprecision_public_samples_document",
    "multiprecision_route_contracts",
    "multiprecision_report_archive",
    "multiprecision_report_archive_document",
    "multiprecision_result_object_pack",
    "multiprecision_result_object_pack_document",
    "multiprecision_session_summary",
    "multiprecision_template_assets",
    "multiprecision_template_bundle_document",
    "multiprecision_workspace_entry",
    "multiprecision_workspace_entry_document",
    "multiprecision_write_asset",
    "multiprecision_write_foundation_assets",
    "precision_switch_trace_archive",
    "promotion_strategy_card_record",
    "trusted_result_archive",
    "HALA_ROOTFIND_FOUNDATION_PACKET",
    "RootfindAcceptanceAxis",
    "RootfindAcceptanceGate",
    "RootfindAcceptanceReport",
    "RootfindBenchmarkReferencePackage",
    "RootfindBenchmarkReferencePack",
    "RootfindFormalObject",
    "RootfindFoundationPacket",
    "RootfindGateDimension",
    "RootfindGateResult",
    "RootfindObjectSemantics",
    "RootfindResultObjectPack",
    "RootfindScenarioSample",
    "RootfindStage",
    "RootfindTemplateAsset",
    "RootfindWorkspaceEntry",
    "rootfind_acceptance_axes",
    "rootfind_acceptance_gates",
    "rootfind_acceptance_report",
    "rootfind_acceptance_report_document",
    "rootfind_asset_documents",
    "rootfind_benchmark_reference_package",
    "rootfind_benchmark_reference_pack",
    "rootfind_benchmark_reference_package_document",
    "rootfind_benchmark_reference_pack_document",
    "rootfind_formal_object_semantics",
    "rootfind_formal_objects",
    "rootfind_foundation_asset_document",
    "rootfind_foundation_contract_document",
    "rootfind_foundation_manifest",
    "rootfind_foundation_packet",
    "rootfind_public_samples",
    "rootfind_public_samples_document",
    "rootfind_result_object_pack",
    "rootfind_result_object_pack_document",
    "rootfind_template_assets",
    "rootfind_template_bundle_document",
    "rootfind_workspace_entry",
    "rootfind_workspace_entry_document",
    "rootfind_write_asset",
    "rootfind_write_foundation_assets",
    "HALA_QUADRATURE_FOUNDATION_PACKET",
    "AdaptiveTraceEntry",
    "AdaptiveTraceRecord",
    "ErrorAccumulationTable",
    "ErrorBucket",
    "IntegrationDomainObject",
    "QuadratureAcceptanceAxis",
    "QuadratureAcceptanceGate",
    "QuadratureAcceptanceReport",
    "QuadratureDiagnosticCachePack",
    "QuadratureFormalObject",
    "QuadratureFoundationPacket",
    "QuadratureGateDimension",
    "QuadratureGateResult",
    "QuadratureResultObjectPack",
    "QuadratureScenarioSample",
    "QuadratureStage",
    "QuadratureSubintervalNode",
    "QuadratureTemplateAsset",
    "QuadratureWorkspaceEntry",
    "SubintervalTree",
    "quadrature_acceptance_axes",
    "quadrature_acceptance_gates",
    "quadrature_acceptance_report",
    "quadrature_acceptance_report_document",
    "quadrature_asset_documents",
    "quadrature_diagnostic_cache_pack",
    "quadrature_diagnostic_cache_pack_document",
    "quadrature_formal_objects",
    "quadrature_foundation_asset_document",
    "quadrature_foundation_contract_document",
    "quadrature_foundation_manifest",
    "quadrature_foundation_packet",
    "quadrature_public_samples",
    "quadrature_public_samples_document",
    "quadrature_result_object_pack",
    "quadrature_result_object_pack_document",
    "quadrature_template_assets",
    "quadrature_template_bundle_document",
    "quadrature_workspace_entry",
    "quadrature_workspace_entry_document",
    "quadrature_write_asset",
    "quadrature_write_foundation_assets",
    "HALA_DIFF_FOUNDATION_PACKET",
    "DifferenceTemplateArchive",
    "DiffAcceptanceAxis",
    "DiffAcceptanceGate",
    "DiffAcceptanceReport",
    "DiffDiagnosticCachePack",
    "DiffFormalObject",
    "DiffFoundationPacket",
    "DiffGateDimension",
    "DiffGateResult",
    "DiffResultObjectPack",
    "DiffScenarioSample",
    "DiffStage",
    "DiffTemplateAsset",
    "DiffWorkspaceEntry",
    "NoiseAmplificationDiagnostic",
    "SensitivityResultPack",
    "StepSizeSelectionRecord",
    "diff_acceptance_axes",
    "diff_acceptance_gates",
    "diff_acceptance_report",
    "diff_acceptance_report_document",
    "diff_asset_documents",
    "diff_diagnostic_cache_pack",
    "diff_diagnostic_cache_pack_document",
    "diff_formal_objects",
    "diff_foundation_asset_document",
    "diff_foundation_contract_document",
    "diff_foundation_manifest",
    "diff_foundation_packet",
    "diff_public_samples",
    "diff_public_samples_document",
    "diff_result_object_pack",
    "diff_result_object_pack_document",
    "diff_template_assets",
    "diff_template_bundle_document",
    "diff_workspace_entry",
    "diff_workspace_entry_document",
    "diff_write_asset",
    "diff_write_foundation_assets",
    "HALA_RANDOM_FOUNDATION_PACKET",
    "RandomAcceptanceGate",
    "RandomAcceptanceReport",
    "RandomFormalObject",
    "RandomFoundationPacket",
    "RandomGateDimension",
    "RandomGateResult",
    "RandomProjectEngineeringPackage",
    "RandomReportArchive",
    "RandomResultObjectPack",
    "RandomScenarioSample",
    "RandomStage",
    "RandomStreamObject",
    "RandomTemplateAsset",
    "RandomWorkspaceEntry",
    "ReproducibilityCredential",
    "SamplingPlanTable",
    "VarianceConvergenceCurve",
    "random_acceptance_axes",
    "random_acceptance_gates",
    "random_acceptance_report",
    "random_acceptance_report_document",
    "random_asset_documents",
    "random_formal_objects",
    "random_foundation_asset_document",
    "random_foundation_contract_document",
    "random_foundation_manifest",
    "random_foundation_packet",
    "random_project_engineering_package",
    "random_project_engineering_package_document",
    "random_public_samples",
    "random_public_samples_document",
    "random_report_archive",
    "random_report_archive_document",
    "random_result_object_pack",
    "random_result_object_pack_document",
    "random_template_assets",
    "random_template_bundle_document",
    "random_workspace_entry",
    "random_workspace_entry_document",
    "random_write_asset",
    "random_write_foundation_assets",
    "HALA_SERIES_FOUNDATION_PACKET",
    "HALA_SERIES_SCHEMA_VERSION",
    "HALA_SERIES_VERSION_TAG",
    "AccelerationStrategyRecord",
    "ConvergenceCriterionCard",
    "SeriesAcceptanceAxis",
    "SeriesAcceptanceGate",
    "SeriesAcceptanceReport",
    "SeriesFormalObject",
    "SeriesFoundationPacket",
    "SeriesGateDimension",
    "SeriesGateResult",
    "SeriesParameterScanReplaySnapshot",
    "SeriesParameterScanSnapshot",
    "SeriesProjectEngineeringPackage",
    "SeriesReportArchive",
    "SeriesResultObjectPack",
    "SeriesScenarioSample",
    "SeriesStage",
    "SeriesTemplateAsset",
    "SeriesTermCache",
    "SeriesTermCacheRecord",
    "SeriesWorkspaceEntry",
    "TruncationErrorDescription",
    "series_acceptance_axes",
    "series_acceptance_gates",
    "series_acceptance_report",
    "series_acceptance_report_document",
    "series_asset_documents",
    "series_formal_objects",
    "series_foundation_asset_document",
    "series_foundation_contract_document",
    "series_foundation_manifest",
    "series_foundation_packet",
    "series_parameter_scan_snapshot",
    "series_parameter_scan_snapshot_document",
    "series_project_engineering_package",
    "series_project_engineering_package_document",
    "series_public_samples",
    "series_public_samples_document",
    "series_report_archive",
    "series_report_archive_document",
    "series_result_object_pack",
    "series_result_object_pack_document",
    "series_template_assets",
    "series_template_bundle_document",
    "series_workspace_entry",
    "series_workspace_entry_document",
    "series_write_asset",
    "series_write_foundation_assets",
    "HALA_MATFUNC_FOUNDATION_PACKET",
    "HALA_MATFUNC_SCHEMA_VERSION",
    "HALA_MATFUNC_VERSION_TAG",
    "ErrorEvidencePacket",
    "MatfuncAcceptanceAxis",
    "MatfuncAcceptanceGate",
    "MatfuncAcceptanceReport",
    "MatfuncBenchmarkReferencePack",
    "MatfuncFormalObject",
    "MatfuncFoundationPacket",
    "MatfuncGateDimension",
    "MatfuncGateResult",
    "MatfuncHelpTemplateBundle",
    "MatfuncParameterScanSnapshot",
    "MatfuncProjectEngineeringPackage",
    "MatfuncReportArchive",
    "MatfuncScenarioSample",
    "MatfuncStage",
    "MatfuncTemplateAsset",
    "MatfuncWorkspaceEntry",
    "MatrixFunctionRequestRecord",
    "OperatorApproximationLog",
    "SpectralDecompositionCache",
    "matfunc_acceptance_axes",
    "matfunc_acceptance_gates",
    "matfunc_acceptance_report",
    "matfunc_acceptance_report_document",
    "matfunc_asset_documents",
    "matfunc_benchmark_reference_pack",
    "matfunc_benchmark_reference_pack_document",
    "matfunc_formal_objects",
    "matfunc_foundation_asset_document",
    "matfunc_foundation_contract_document",
    "matfunc_foundation_manifest",
    "matfunc_foundation_packet",
    "matfunc_help_template_bundle",
    "matfunc_help_template_bundle_document",
    "matfunc_parameter_scan_snapshot",
    "matfunc_parameter_scan_snapshot_document",
    "matfunc_project_engineering_package",
    "matfunc_project_engineering_package_document",
    "matfunc_public_samples",
    "matfunc_public_samples_document",
    "matfunc_report_archive",
    "matfunc_report_archive_document",
    "matfunc_template_assets",
    "matfunc_workspace_entry",
    "matfunc_workspace_entry_document",
    "matfunc_write_asset",
    "matfunc_write_foundation_assets",
    "RootfindHelpTemplateBundle",
    "rootfind_help_template_bundle",
    "rootfind_help_template_bundle_document",
    "rootfind_parameter_scan_snapshot_document",
    "rootfind_parameter_scan_replay_snapshot_document",
    "HALA_INTERVAL_FOUNDATION_PACKET",
    "IntervalAcceptanceGate",
    "IntervalAcceptanceReport",
    "IntervalFoundationPacket",
    "IntervalFormalObject",
    "IntervalGateDimension",
    "IntervalGateResult",
    "IntervalResultObjectPack",
    "IntervalScenarioSample",
    "IntervalStage",
    "IntervalWorkspaceEntry",
    "interval_acceptance_gates",
    "interval_acceptance_report",
    "interval_acceptance_report_document",
    "interval_asset_documents",
    "interval_formal_objects",
    "interval_foundation_asset_document",
    "interval_foundation_contract_document",
    "interval_foundation_manifest",
    "interval_foundation_packet",
    "interval_public_samples",
    "interval_public_samples_document",
    "interval_result_object_pack",
    "interval_result_object_pack_document",
    "interval_workspace_entry",
    "interval_workspace_entry_document",
    "interval_write_asset",
    "interval_write_foundation_assets",
    "HALA_UNITS_FOUNDATION_PACKET",
    "UnitsAcceptanceAxis",
    "UnitsAcceptanceGate",
    "UnitsAcceptanceReport",
    "UnitsFoundationPacket",
    "UnitsFormalObject",
    "UnitsGateDimension",
    "UnitsGateResult",
    "UnitsHelpTemplateBundle",
    "UnitsObjectSemantics",
    "UnitsOfflineDistributionManifest",
    "UnitsResultObjectPack",
    "UnitsRouteContract",
    "UnitsScenarioSample",
    "UnitsStage",
    "UnitsTemplateAsset",
    "UnitsWorkspaceEntry",
    "units_acceptance_axes",
    "units_acceptance_gates",
    "units_acceptance_report",
    "units_acceptance_report_document",
    "units_asset_documents",
    "units_formal_object_semantics",
    "units_formal_objects",
    "units_foundation_asset_document",
    "units_foundation_contract_document",
    "units_foundation_manifest",
    "units_foundation_packet",
    "units_help_template_bundle",
    "units_help_template_bundle_document",
    "units_offline_distribution_manifest",
    "units_offline_distribution_manifest_document",
    "units_public_samples",
    "units_public_samples_document",
    "units_result_object_pack",
    "units_result_object_pack_document",
    "units_route_contracts",
    "units_template_assets",
    "units_workspace_entry",
    "units_workspace_entry_document",
    "units_write_asset",
    "units_write_foundation_assets",
    "native_wide_precision_descriptor",
    "native_wide_precision_descriptors",
    "native_wide_precision_descriptors_document",
    "numeric_backend_report",
    "numeric_surface_packet",
    "numeric_simd_state",
    "set_numeric_simd_mode",
]

__all__.extend([
    "Dimension",
    "Unit",
    "UnitConstraintCard",
    "UnitAutoConversionRecord",
    "UnitViolationEvidence",
    "Interval",
    "IntervalClass",
    "BoundEvidence",
    "ContractionRecord",
    "ContractionLog",
    "IntervalAssertion",
    "IntervalAssertionType",
    "RootSolverStatus",
    "RootHistoryEntry",
    "RootConvergenceCard",
    "RootBracket",
    "RootCandidate",
    "RootMultiplicityReport",
    "RootFindOptions",
    "RootSet",
    "RandomStream",
    "QuasiSequence",
    "MonteCarloResult",
    "multiprecision_backend_report",
    "BoundaryCondition",
    "CurvatureCard",
    "CubicSpline",
    "BSpline",
    "BezierCurve",
    "DoubleDouble",
    "PrecisionSwitchEvent",
    "PrecisionSwitchTrace",
    "PromotionCard",
    "QualityBenchmarkCase",
    "QualityBenchmarkResult",
    "QualityBenchmarkReport",
    "TrustedResult",
    "PrecisionSession",
    "SimdVectorPathAsset",
    "SimdDispatchRecord",
    "SimdNumericDrift",
    "SimdFallbackStatement",
    "ParamAxis",
    "SweepPlan",
    "ParameterGrid",
    "SweepResult",
    "FormatBridgeHeader",
    "formatbridge_native_available",
    "formatbridge_matrix_binary_size",
    "formatbridge_vector_binary_size",
    "formatbridge_write_csv",
    "formatbridge_write_tsv",
    "formatbridge_write_header",
    "formatbridge_probe_csv_shape",
    "formatbridge_probe_tsv_shape",
    "formatbridge_read_csv",
    "formatbridge_read_tsv",
    "formatbridge_parse_header",
    "formatbridge_write_binary_matrix",
    "formatbridge_read_binary_matrix",
    "formatbridge_write_binary_vector",
    "formatbridge_read_binary_vector",
    "unit_lookup",
    "unit_convert",
    "unit_convert_record",
    "unit_violation_evidence",
    "halton_point",
    "interval_newton_step",
    "rootfind_default_options",
    "rootfind_bisection",
    "rootfind_brent",
    "rootfind_illinois",
    "rootfind_ridder",
    "rootfind_newton",
    "rootfind_secant",
    "rootfind_halley",
    "rootfind_bracket_find",
    "rootfind_bracket_subdivide",
    "rootfind_detect_multiplicity",
    "rootfind_polynomial_roots",
    "rootfind_estimate_convergence_rate",
    "quality_run",
    "quality_regression_check",
    "simd_fallback_statement",
    "simd_dispatch_record",
    "simd_vector_path_assets",
    "simd_numeric_drift",
    "simd_sum",
    "simd_dot",
    "simd_axpy",
    "simd_norm2",
    "simd_scal",
    "simd_copy",
    "simd_abs_sum",
    "simd_max",
    "simd_min",
    "simd_vmul",
    "simd_vadd",
    "simd_fill",
    "simd_kahan_sum",
    "build_parameter_grid",
    "parameter_sweep",
    "formatbridge_write_csv",
    "formatbridge_read_csv",
    "formatbridge_write_binary_matrix",
    "formatbridge_write_binary_vector",
])


def numeric_surface_packet() -> PythonSurfaceBackendPacket:
    """返回 numeric facade 的 backend/fallback 编排视图。"""
    return python_surface_backend_packet(
        "numeric",
        (
            "interpolation",
            "linalg",
            "integration",
            "statistics",
            "signal",
            "optimization",
            "formatbridge",
        ),
    )

# ── C-accelerated fast paths (transparent fallback to Python) ────

_NUMERIC_CTYPES_EXPORT_CANDIDATES = (
    "cubic_spline_interp",
    "lagrange_interp",
    "eigvals",
    "svd",
    "integrate_monte_carlo",
    "normal_pdf",
    "normal_cdf",
    "normal_quantile",
    "linear_regression",
    "multiple_regression",
    "ttest_1sample",
    "ttest_2sample",
    "bootstrap",
    "kde",
    "hilbert",
    "peak_detect",
    "resample",
    "optim_gradient_descent",
    "optim_lbfgs",
    "optim_nelder_mead",
    "optim_simulated_annealing",
    "optim_particle_swarm",
    "optim_differential_evolution",
    "formatbridge_write_csv",
    "formatbridge_write_tsv",
    "formatbridge_read_csv",
    "formatbridge_read_tsv",
    "formatbridge_write_binary_matrix",
    "formatbridge_read_binary_matrix",
    "formatbridge_write_binary_vector",
    "formatbridge_read_binary_vector",
)

_NUMERIC_DIRECT_NUMPY_LINALG_MODULES = (
    "hala.numeric.bvp",
    "hala.numeric.dae",
    "hala.numeric.optimize",
    "hala.numeric.pde_fem",
    "hala.numeric.spectral",
    "hala.numeric.pde.pde_core",
    "hala.numeric.polynomial",
)

_NUMERIC_BLAS1_COMPATIBILITY_ENTRYPOINTS = (
    "hala.numeric.dense_vector_copy",
    "hala.numeric.dense_vector_scal",
    "hala.numeric.dense_vector_axpy",
)

_NUMERIC_BLAS1_COMPATIBILITY_OVERLAP_CONTRACT = (
    "exact_alias_ok_partial_overlap_rejected"
)

def numeric_backend_report():
    """返回 numeric facade 当前的 native/export/fallback 边界。"""
    native_surfaces = {}
    pending_native_surfaces = {}
    for contract in numeric_dense_core_packet().surface_contracts:
        native_surfaces[contract.surface] = contract.to_dict()

        legacy_payload = {
            "connected": contract.connected,
            "python_entrypoints": contract.python_entrypoints,
            "native_lane": contract.native_lane,
            "native_library_loaded": contract.native_library_loaded,
            "native_bridge_ready": contract.native_bridge_ready,
            "native_exports": contract.native_exports,
            "missing_native_exports": contract.missing_native_exports,
            "simd_modes": contract.simd_modes,
        }
        if contract.bridge_contract:
            legacy_payload["bridge_contract"] = contract.bridge_contract
        if contract.overlap_contract is not None:
            legacy_payload["overlap_contract"] = contract.overlap_contract
        if contract.compatibility_entrypoints:
            legacy_payload["compatibility_entrypoints"] = contract.compatibility_entrypoints

        if contract.surface == "blas1":
            # Keep the legacy pending_* contract stable while native_surfaces
            # carries the expanded fill/vadd/vmul coverage.
            legacy_payload["python_entrypoints"] = _NUMERIC_BLAS1_COMPATIBILITY_ENTRYPOINTS
            legacy_payload["dense_vector_entrypoints"] = contract.python_entrypoints
            legacy_payload["overlap_contract"] = _NUMERIC_BLAS1_COMPATIBILITY_OVERLAP_CONTRACT

        if contract.surface == "reduction" and contract.compatibility_entrypoints:
            legacy_payload["python_entrypoints"] = contract.compatibility_entrypoints
            legacy_payload["dense_vector_entrypoints"] = contract.python_entrypoints

        pending_native_surfaces[contract.surface] = legacy_payload

    return {
        "surface_packet": numeric_surface_packet().to_dict(),
        "ctypes_exports": tuple(
            name for name in _NUMERIC_CTYPES_EXPORT_CANDIDATES if name in globals()
        ),
        "shared_dense_linalg_surface": "hala.linalg",
        "compatibility_dense_modules": ("hala.numeric.linalg",),
        "direct_numpy_linalg_modules": _NUMERIC_DIRECT_NUMPY_LINALG_MODULES,
        "native_surfaces": native_surfaces,
        "pending_native_surfaces": pending_native_surfaces,
    }


_py_spline = spline
_py_eigvals = eigvals
_py_svd = svd
_py_hilbert = hilbert


def _load_numeric_clib():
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


_clib = _load_numeric_clib()


_HALA_F64_DTYPE = 1


class _DenseVectorView(_ct.Structure):
    _fields_ = [
        ("data", _ct.POINTER(_ct.c_double)),
        ("length", _ct.c_int64),
        ("dtype", _ct.c_int),
    ]


class _DenseVectorViewMut(_ct.Structure):
    _fields_ = [
        ("data", _ct.POINTER(_ct.c_double)),
        ("length", _ct.c_int64),
        ("dtype", _ct.c_int),
    ]


def _dense_vector_native_available() -> bool:
    return bool(_clib is not None)


def _dense_vector_reduction_export_available(symbol: str) -> bool:
    return bool(_clib is not None and hasattr(_clib, symbol))


def _dense_vector_reduction_native_available() -> bool:
    return any(
        _dense_vector_reduction_export_available(symbol)
        for symbol in (
            "hala_dense_vector_sum",
            "hala_dense_vector_asum",
            "hala_dense_vector_nrm2",
            "hala_dense_vector_dot",
        )
    )


def _dense_vector_to_numpy(value, *, name: str, require_writeable: bool = False):
    array_value = value.data if isinstance(value, Matrix) else _np.asarray(value)
    if array_value.ndim != 1:
        raise ValueError(f"{name} must be a 1D dense vector")
    if require_writeable and not array_value.flags.writeable:
        array_value = array_value.copy()
    return array_value


def _dense_vector_input(value, *, name: str):
    return _np.ascontiguousarray(_dense_vector_to_numpy(value, name=name), dtype=_np.float64)


def _dense_vector_output(value, *, name: str, length: int):
    array_value = _dense_vector_to_numpy(value, name=name, require_writeable=True)
    if array_value.shape[0] != length:
        raise ValueError(f"{name} must have length {length}")
    if array_value.dtype != _np.float64:
        raise TypeError(f"{name} must use float64 dtype")
    if not array_value.flags.c_contiguous:
        raise ValueError(f"{name} must be a contiguous 1D float64 buffer")
    return array_value


def _dense_vector_has_partial_overlap(x: _np.ndarray, y: _np.ndarray) -> bool:
    if x.size == 0 or y.size == 0:
        return False
    if x.ctypes.data == y.ctypes.data and x.nbytes == y.nbytes:
        return False
    if not _np.may_share_memory(x, y):
        return False

    x_begin = int(x.ctypes.data)
    y_begin = int(y.ctypes.data)
    x_end = x_begin + int(x.nbytes)
    y_end = y_begin + int(y.nbytes)
    return x_begin < y_end and y_begin < x_end


def _dense_vector_length(value, *, name: str) -> int:
    try:
        length = _operator.index(value)
    except TypeError as exc:
        raise TypeError(f"{name} must be an integer") from exc
    if length < 0:
        raise ValueError(f"{name} must be non-negative")
    return int(length)


def _configure_dense_vector_native():
    if not _dense_vector_native_available():
        return None

    if hasattr(_clib, "hala_dense_vector_copy"):
        _clib.hala_dense_vector_copy.argtypes = (
            _ct.POINTER(_DenseVectorView),
            _ct.POINTER(_DenseVectorViewMut),
        )
        _clib.hala_dense_vector_copy.restype = _ct.c_int

    if hasattr(_clib, "hala_dense_vector_fill"):
        _clib.hala_dense_vector_fill.argtypes = (
            _ct.c_double,
            _ct.POINTER(_DenseVectorViewMut),
        )
        _clib.hala_dense_vector_fill.restype = _ct.c_int

    if hasattr(_clib, "hala_dense_vector_scal"):
        _clib.hala_dense_vector_scal.argtypes = (
            _ct.c_double,
            _ct.POINTER(_DenseVectorViewMut),
        )
        _clib.hala_dense_vector_scal.restype = _ct.c_int

    if hasattr(_clib, "hala_dense_vector_axpy"):
        _clib.hala_dense_vector_axpy.argtypes = (
            _ct.c_double,
            _ct.POINTER(_DenseVectorView),
            _ct.POINTER(_DenseVectorViewMut),
        )
        _clib.hala_dense_vector_axpy.restype = _ct.c_int

    if hasattr(_clib, "hala_dense_vector_vadd"):
        _clib.hala_dense_vector_vadd.argtypes = (
            _ct.POINTER(_DenseVectorView),
            _ct.POINTER(_DenseVectorView),
            _ct.POINTER(_DenseVectorViewMut),
        )
        _clib.hala_dense_vector_vadd.restype = _ct.c_int

    if hasattr(_clib, "hala_dense_vector_vmul"):
        _clib.hala_dense_vector_vmul.argtypes = (
            _ct.POINTER(_DenseVectorView),
            _ct.POINTER(_DenseVectorView),
            _ct.POINTER(_DenseVectorViewMut),
        )
        _clib.hala_dense_vector_vmul.restype = _ct.c_int
    return _clib


def _configure_dense_vector_reduction_native():
    if not _dense_vector_reduction_native_available():
        return None

    if hasattr(_clib, "hala_dense_vector_sum"):
        _clib.hala_dense_vector_sum.argtypes = (
            _ct.POINTER(_DenseVectorView),
            _ct.POINTER(_ct.c_double),
        )
        _clib.hala_dense_vector_sum.restype = _ct.c_int

    if hasattr(_clib, "hala_dense_vector_asum"):
        _clib.hala_dense_vector_asum.argtypes = (
            _ct.POINTER(_DenseVectorView),
            _ct.POINTER(_ct.c_double),
        )
        _clib.hala_dense_vector_asum.restype = _ct.c_int

    if hasattr(_clib, "hala_dense_vector_nrm2"):
        _clib.hala_dense_vector_nrm2.argtypes = (
            _ct.POINTER(_DenseVectorView),
            _ct.POINTER(_ct.c_double),
        )
        _clib.hala_dense_vector_nrm2.restype = _ct.c_int

    if hasattr(_clib, "hala_dense_vector_dot"):
        _clib.hala_dense_vector_dot.argtypes = (
            _ct.POINTER(_DenseVectorView),
            _ct.POINTER(_DenseVectorView),
            _ct.POINTER(_ct.c_double),
        )
        _clib.hala_dense_vector_dot.restype = _ct.c_int
    return _clib


def _dense_vector_view(value: _np.ndarray) -> _DenseVectorView:
    return _DenseVectorView(
        value.ctypes.data_as(_ct.POINTER(_ct.c_double)),
        int(value.shape[0]),
        _HALA_F64_DTYPE,
    )


def _dense_vector_view_mut(value: _np.ndarray) -> _DenseVectorViewMut:
    return _DenseVectorViewMut(
        value.ctypes.data_as(_ct.POINTER(_ct.c_double)),
        int(value.shape[0]),
        _HALA_F64_DTYPE,
    )


def _call_dense_vector_copy_native(source: _np.ndarray, target: _np.ndarray):
    lib = _configure_dense_vector_native()
    if lib is None or not hasattr(lib, "hala_dense_vector_copy"):
        return False
    status = lib.hala_dense_vector_copy(_ct.byref(_dense_vector_view(source)), _ct.byref(_dense_vector_view_mut(target)))
    if status != 0:
        raise RuntimeError(f"hala_dense_vector_copy failed with status {status}")
    return True


def _call_dense_vector_fill_native(value: float, target: _np.ndarray):
    lib = _configure_dense_vector_native()
    if lib is None or not hasattr(lib, "hala_dense_vector_fill"):
        return False
    status = lib.hala_dense_vector_fill(_ct.c_double(float(value)), _ct.byref(_dense_vector_view_mut(target)))
    if status != 0:
        raise RuntimeError(f"hala_dense_vector_fill failed with status {status}")
    return True


def _call_dense_vector_scal_native(alpha: float, target: _np.ndarray):
    lib = _configure_dense_vector_native()
    if lib is None or not hasattr(lib, "hala_dense_vector_scal"):
        return False
    status = lib.hala_dense_vector_scal(_ct.c_double(float(alpha)), _ct.byref(_dense_vector_view_mut(target)))
    if status != 0:
        raise RuntimeError(f"hala_dense_vector_scal failed with status {status}")
    return True


def _call_dense_vector_axpy_native(alpha: float, source: _np.ndarray, target: _np.ndarray):
    lib = _configure_dense_vector_native()
    if lib is None or not hasattr(lib, "hala_dense_vector_axpy"):
        return False
    status = lib.hala_dense_vector_axpy(
        _ct.c_double(float(alpha)),
        _ct.byref(_dense_vector_view(source)),
        _ct.byref(_dense_vector_view_mut(target)),
    )
    if status != 0:
        raise RuntimeError(f"hala_dense_vector_axpy failed with status {status}")
    return True


def _call_dense_vector_vadd_native(left: _np.ndarray, right: _np.ndarray, target: _np.ndarray):
    lib = _configure_dense_vector_native()
    if lib is None or not hasattr(lib, "hala_dense_vector_vadd"):
        return False
    status = lib.hala_dense_vector_vadd(
        _ct.byref(_dense_vector_view(left)),
        _ct.byref(_dense_vector_view(right)),
        _ct.byref(_dense_vector_view_mut(target)),
    )
    if status != 0:
        raise RuntimeError(f"hala_dense_vector_vadd failed with status {status}")
    return True


def _call_dense_vector_vmul_native(left: _np.ndarray, right: _np.ndarray, target: _np.ndarray):
    lib = _configure_dense_vector_native()
    if lib is None or not hasattr(lib, "hala_dense_vector_vmul"):
        return False
    status = lib.hala_dense_vector_vmul(
        _ct.byref(_dense_vector_view(left)),
        _ct.byref(_dense_vector_view(right)),
        _ct.byref(_dense_vector_view_mut(target)),
    )
    if status != 0:
        raise RuntimeError(f"hala_dense_vector_vmul failed with status {status}")
    return True


def _call_dense_vector_sum_native(source: _np.ndarray):
    lib = _configure_dense_vector_reduction_native()
    if lib is None or not hasattr(lib, "hala_dense_vector_sum"):
        return None

    out_value = _ct.c_double()
    status = lib.hala_dense_vector_sum(
        _ct.byref(_dense_vector_view(source)),
        _ct.byref(out_value),
    )
    if status != 0:
        raise RuntimeError(f"hala_dense_vector_sum failed with status {status}")
    return float(out_value.value)


def _call_dense_vector_asum_native(source: _np.ndarray):
    lib = _configure_dense_vector_reduction_native()
    if lib is None or not hasattr(lib, "hala_dense_vector_asum"):
        return None

    out_value = _ct.c_double()
    status = lib.hala_dense_vector_asum(
        _ct.byref(_dense_vector_view(source)),
        _ct.byref(out_value),
    )
    if status != 0:
        raise RuntimeError(f"hala_dense_vector_asum failed with status {status}")
    return float(out_value.value)


def _call_dense_vector_nrm2_native(source: _np.ndarray):
    lib = _configure_dense_vector_reduction_native()
    if lib is None or not hasattr(lib, "hala_dense_vector_nrm2"):
        return None

    out_value = _ct.c_double()
    status = lib.hala_dense_vector_nrm2(
        _ct.byref(_dense_vector_view(source)),
        _ct.byref(out_value),
    )
    if status != 0:
        raise RuntimeError(f"hala_dense_vector_nrm2 failed with status {status}")
    return float(out_value.value)


def _call_dense_vector_dot_native(left: _np.ndarray, right: _np.ndarray):
    lib = _configure_dense_vector_reduction_native()
    if lib is None or not hasattr(lib, "hala_dense_vector_dot"):
        return None

    out_value = _ct.c_double()
    status = lib.hala_dense_vector_dot(
        _ct.byref(_dense_vector_view(left)),
        _ct.byref(_dense_vector_view(right)),
        _ct.byref(out_value),
    )
    if status != 0:
        raise RuntimeError(f"hala_dense_vector_dot failed with status {status}")
    return float(out_value.value)


def _dense_vector_kahan_add(sum_value: float, compensation: float, value: float):
    next_value = sum_value + value
    if abs(sum_value) >= abs(value):
        compensation += (sum_value - next_value) + value
    else:
        compensation += (value - next_value) + sum_value
    return next_value, compensation


def _dense_vector_update_inf_state(value: float, state: str) -> str:
    if not _math.isinf(value):
        return state
    if value > 0.0:
        if state == "neg":
            return "mixed"
        if state == "none":
            return "pos"
        return state
    if state == "pos":
        return "mixed"
    if state == "none":
        return "neg"
    return state


def _dense_vector_finalize_inf_state(state: str, finite_value: float) -> float:
    if state == "pos":
        return float("inf")
    if state == "neg":
        return float("-inf")
    if state == "mixed":
        return float("nan")
    return finite_value


def _dense_vector_sum_fallback(source: _np.ndarray) -> float:
    inf_state = "none"
    sum_value = 0.0
    compensation = 0.0
    for value in source:
        scalar = float(value)
        if _math.isnan(scalar):
            return float("nan")
        if _math.isinf(scalar):
            inf_state = _dense_vector_update_inf_state(scalar, inf_state)
            continue
        sum_value, compensation = _dense_vector_kahan_add(sum_value, compensation, scalar)
    return _dense_vector_finalize_inf_state(inf_state, sum_value + compensation)


def _dense_vector_asum_fallback(source: _np.ndarray) -> float:
    sum_value = 0.0
    compensation = 0.0
    for value in source:
        scalar = float(value)
        if _math.isnan(scalar):
            return float("nan")
        if _math.isinf(scalar):
            return float("inf")
        sum_value, compensation = _dense_vector_kahan_add(sum_value, compensation, abs(scalar))
    return sum_value + compensation


def _dense_vector_nrm2_fallback(source: _np.ndarray) -> float:
    scale = 0.0
    sumsq = 1.0
    for value in source:
        scalar = float(value)
        if _math.isnan(scalar):
            return float("nan")
        if _math.isinf(scalar):
            return float("inf")

        abs_value = abs(scalar)
        if abs_value == 0.0:
            continue

        if scale < abs_value:
            ratio = 0.0 if scale == 0.0 else (scale / abs_value)
            sumsq = 1.0 + (sumsq * ratio * ratio)
            scale = abs_value
        else:
            ratio = abs_value / scale
            sumsq += ratio * ratio

    if scale == 0.0:
        return 0.0
    return scale * _math.sqrt(sumsq)


def _dense_vector_dot_fallback(left: _np.ndarray, right: _np.ndarray) -> float:
    inf_state = "none"
    sum_value = 0.0
    compensation = 0.0
    for left_value, right_value in zip(left, right):
        product = float(left_value) * float(right_value)
        if _math.isnan(product):
            return float("nan")
        if _math.isinf(product):
            inf_state = _dense_vector_update_inf_state(product, inf_state)
            continue
        sum_value, compensation = _dense_vector_kahan_add(sum_value, compensation, product)
    return _dense_vector_finalize_inf_state(inf_state, sum_value + compensation)


def _matrix_sum_via_shared_bridge(array_value: _np.ndarray, *, axis=None, keepdims: bool = False):
    """为一维 float64 contiguous Matrix.sum 暴露共享 reduction bridge。"""
    if array_value.ndim != 1:
        return None
    if axis not in (None, 0, -1):
        return None
    if array_value.dtype != _np.float64 or not array_value.flags.c_contiguous:
        return None

    total = _call_dense_vector_sum_native(array_value)
    if total is None:
        return None
    if keepdims:
        return Matrix(_np.asarray([total], dtype=_np.float64), copy=False)
    return total


def _matrix_mean_via_shared_bridge(array_value: _np.ndarray, *, axis=None, keepdims: bool = False):
    """为一维 float64 contiguous Matrix.mean 暴露共享 reduction bridge。"""
    if array_value.size == 0:
        return None

    total = _matrix_sum_via_shared_bridge(array_value, axis=axis, keepdims=False)
    if total is None:
        return None

    mean_value = float(total) / float(array_value.shape[0])
    if keepdims:
        return Matrix(_np.asarray([mean_value], dtype=_np.float64), copy=False)
    return mean_value


def dense_vector_sum(x):
    """Return the dense-vector sum through the shared reduction bridge when available."""
    source = _dense_vector_input(x, name="x")
    result = _call_dense_vector_sum_native(source)
    if result is None:
        result = _dense_vector_sum_fallback(source)
    return float(result)


def dense_vector_asum(x):
    """Return the dense-vector absolute sum through the shared reduction bridge when available."""
    source = _dense_vector_input(x, name="x")
    result = _call_dense_vector_asum_native(source)
    if result is None:
        result = _dense_vector_asum_fallback(source)
    return float(result)


def dense_vector_nrm2(x):
    """Return the dense-vector Euclidean norm through the shared reduction bridge when available."""
    source = _dense_vector_input(x, name="x")
    result = _call_dense_vector_nrm2_native(source)
    if result is None:
        result = _dense_vector_nrm2_fallback(source)
    return float(result)


def dense_vector_dot(x, y):
    """Return the dense-vector dot product through the shared reduction bridge when available."""
    left = _dense_vector_input(x, name="x")
    right = _dense_vector_input(y, name="y")
    if left.shape[0] != right.shape[0]:
        raise ValueError("x and y must have the same length")

    result = _call_dense_vector_dot_native(left, right)
    if result is None:
        result = _dense_vector_dot_fallback(left, right)
    return float(result)


def dense_vector_copy(x, out=None):
    """Return a float64 dense-vector copy through the shared native bridge when available."""
    source = _dense_vector_input(x, name="x")
    target = _np.empty_like(source) if out is None else _dense_vector_output(out, name="out", length=int(source.shape[0]))

    if _dense_vector_has_partial_overlap(source, target):
        raise ValueError("dense_vector_copy only allows exact alias; partial overlap is rejected")

    if not _call_dense_vector_copy_native(source, target):
        target[...] = source
    return Matrix(target, copy=False)


def dense_vector_fill(value, n=None, out=None):
    """Return a float64 dense vector filled with ``value`` through the shared native bridge when available."""
    if out is None:
        if n is None:
            raise ValueError("dense_vector_fill requires n when out is None")
        target = _np.empty(_dense_vector_length(n, name="n"), dtype=_np.float64)
    else:
        out_length = (
            _dense_vector_length(n, name="n")
            if n is not None
            else int(_dense_vector_to_numpy(out, name="out").shape[0])
        )
        target = _dense_vector_output(out, name="out", length=out_length)

    if not _call_dense_vector_fill_native(value, target):
        target.fill(float(value))
    return Matrix(target, copy=False)


def dense_vector_scal(alpha, x, out=None):
    """Return alpha * x through the shared native bridge when available."""
    source = _dense_vector_input(x, name="x")
    target = source.copy() if out is None else _dense_vector_output(out, name="out", length=int(source.shape[0]))

    if target.ctypes.data != source.ctypes.data:
        target[...] = source
    if not _call_dense_vector_scal_native(alpha, target):
        target *= float(alpha)
    return Matrix(target, copy=False)


def dense_vector_axpy(alpha, x, y, out=None):
    """Return y + alpha * x through the shared native bridge when available."""
    source = _dense_vector_input(x, name="x")
    base = _dense_vector_input(y, name="y")
    if source.shape[0] != base.shape[0]:
        raise ValueError("x and y must have the same length")

    target = base.copy() if out is None else _dense_vector_output(out, name="out", length=int(base.shape[0]))
    if _dense_vector_has_partial_overlap(source, target):
        raise ValueError("dense_vector_axpy only allows exact alias; partial overlap is rejected")

    if target.ctypes.data != base.ctypes.data:
        target[...] = base
    if not _call_dense_vector_axpy_native(alpha, source, target):
        target[...] = target + (float(alpha) * source)
    return Matrix(target, copy=False)


def dense_vector_vadd(x, y, out=None):
    """Return x + y through the shared native bridge when available."""
    left = _dense_vector_input(x, name="x")
    right = _dense_vector_input(y, name="y")
    if left.shape[0] != right.shape[0]:
        raise ValueError("x and y must have the same length")

    target = _np.empty_like(left) if out is None else _dense_vector_output(out, name="out", length=int(left.shape[0]))
    if _dense_vector_has_partial_overlap(left, target) or _dense_vector_has_partial_overlap(right, target):
        raise ValueError("dense_vector_vadd only allows exact alias; partial overlap is rejected")

    if not _call_dense_vector_vadd_native(left, right, target):
        target[...] = left + right
    return Matrix(target, copy=False)


def dense_vector_vmul(x, y, out=None):
    """Return x * y through the shared native bridge when available."""
    left = _dense_vector_input(x, name="x")
    right = _dense_vector_input(y, name="y")
    if left.shape[0] != right.shape[0]:
        raise ValueError("x and y must have the same length")

    target = _np.empty_like(left) if out is None else _dense_vector_output(out, name="out", length=int(left.shape[0]))
    if _dense_vector_has_partial_overlap(left, target) or _dense_vector_has_partial_overlap(right, target):
        raise ValueError("dense_vector_vmul only allows exact alias; partial overlap is rejected")

    if not _call_dense_vector_vmul_native(left, right, target):
        target[...] = left * right
    return Matrix(target, copy=False)


if _clib is not None:
    import ctypes as _ct

    _dp = _ct.POINTER(_ct.c_double)
    _ip = _ct.POINTER(_ct.c_int)

    # ----------------------------------------------------------------
    # Interpolation helpers
    # ----------------------------------------------------------------

    if hasattr(_clib, "hala_numeric_cubic_spline"):

        def cubic_spline_interp(x_known, y_known, x_eval):
            """Evaluate a natural cubic spline via the C library.

            This is a convenience function that wraps the C kernel directly.
            For the full spline *object* API, use ``spline()`` instead.

            Parameters
            ----------
            x_known, y_known : array-like
                Known data points (must be sorted by x).
            x_eval : array-like
                Points at which to evaluate the spline.

            Returns
            -------
            numpy.ndarray
                Interpolated y values at *x_eval*.
            """
            try:
                xk = _np.ascontiguousarray(x_known, dtype=_np.float64)
                yk = _np.ascontiguousarray(y_known, dtype=_np.float64)
                xe = _np.ascontiguousarray(x_eval, dtype=_np.float64)
                n_known = len(xk)
                n_eval = len(xe)
                y_out = _np.empty(n_eval, dtype=_np.float64)
                _clib.hala_numeric_cubic_spline(
                    xk.ctypes.data_as(_dp),
                    yk.ctypes.data_as(_dp),
                    n_known,
                    xe.ctypes.data_as(_dp),
                    y_out.ctypes.data_as(_dp),
                    n_eval,
                )
                return y_out
            except Exception:
                s = _py_spline(x_known, y_known, k=3)
                return _np.asarray([s(xi) for xi in x_eval])

        __all__.append("cubic_spline_interp")

    if hasattr(_clib, "hala_numeric_lagrange_interp"):

        def lagrange_interp(x_known, y_known, x_eval):
            """Lagrange polynomial interpolation via the C library."""
            try:
                xk = _np.ascontiguousarray(x_known, dtype=_np.float64)
                yk = _np.ascontiguousarray(y_known, dtype=_np.float64)
                xe = _np.ascontiguousarray(x_eval, dtype=_np.float64)
                n_known = len(xk)
                n_eval = len(xe)
                y_out = _np.empty(n_eval, dtype=_np.float64)
                _clib.hala_numeric_lagrange_interp(
                    xk.ctypes.data_as(_dp),
                    yk.ctypes.data_as(_dp),
                    n_known,
                    xe.ctypes.data_as(_dp),
                    y_out.ctypes.data_as(_dp),
                    n_eval,
                )
                return y_out
            except Exception:
                xk = _np.asarray(x_known, dtype=_np.float64)
                yk = _np.asarray(y_known, dtype=_np.float64)
                xe = _np.asarray(x_eval, dtype=_np.float64)
                result = _np.zeros_like(xe)
                n = len(xk)
                for i in range(n):
                    basis = _np.ones_like(xe)
                    for j in range(n):
                        if j != i:
                            basis *= (xe - xk[j]) / (xk[i] - xk[j])
                    result += yk[i] * basis
                return result

        __all__.append("lagrange_interp")

    # ----------------------------------------------------------------
    # Linear algebra overrides
    # ----------------------------------------------------------------

    if hasattr(_clib, "hala_numeric_eigenvalues_qr"):

        def eigvals(A, *args, **kwargs):
            """Eigenvalues via QR iteration with C acceleration."""
            try:
                A_arr = _np.ascontiguousarray(A, dtype=_np.float64)
                if A_arr.ndim != 2 or A_arr.shape[0] != A_arr.shape[1]:
                    raise ValueError("not square")
                n = A_arr.shape[0]
                eig_real = _np.empty(n, dtype=_np.float64)
                _clib.hala_numeric_eigenvalues_qr(
                    A_arr.ctypes.data_as(_dp),
                    eig_real.ctypes.data_as(_dp),
                    n,
                    300,
                )
                return eig_real
            except Exception:
                return _py_eigvals(A, *args, **kwargs)

    if hasattr(_clib, "hala_numeric_svd"):

        def svd(A, full_matrices=False, compute_uv=True, *args, **kwargs):
            """SVD with C acceleration."""
            try:
                A_arr = _np.ascontiguousarray(A, dtype=_np.float64)
                m, n = A_arr.shape
                k = min(m, n)
                U = _np.empty(m * m, dtype=_np.float64)
                S = _np.empty(k, dtype=_np.float64)
                Vh = _np.empty(n * n, dtype=_np.float64)
                _clib.hala_numeric_svd(
                    A_arr.ctypes.data_as(_dp),
                    U.ctypes.data_as(_dp),
                    S.ctypes.data_as(_dp),
                    Vh.ctypes.data_as(_dp),
                    m, n,
                )
                U = U.reshape(m, m)
                Vh = Vh.reshape(n, n)
                if not full_matrices:
                    U = U[:, :k]
                    Vh = Vh[:k, :]
                if compute_uv:
                    return U, S, Vh
                return S
            except Exception:
                return _py_svd(A, full_matrices=full_matrices,
                               compute_uv=compute_uv, *args, **kwargs)

    # ----------------------------------------------------------------
    # Monte Carlo integration
    # ----------------------------------------------------------------

    if hasattr(_clib, "hala_numeric_integrate_monte_carlo"):

        _MCFunc = _ct.CFUNCTYPE(_ct.c_double, _ct.POINTER(_ct.c_double), _ct.c_int)

        def integrate_monte_carlo(func, lower, upper, n_samples=100000):
            """Monte Carlo integration via the C library.

            Parameters
            ----------
            func : callable
                Function f(x) -> float where x is a 1-D array.
            lower, upper : array-like
                Integration bounds for each dimension.
            n_samples : int
                Number of random samples.

            Returns
            -------
            float
                Estimated integral value.
            """
            lo = _np.ascontiguousarray(lower, dtype=_np.float64)
            hi = _np.ascontiguousarray(upper, dtype=_np.float64)
            ndim = len(lo)

            @_MCFunc
            def _cfunc(ptr, dim):
                arr = _np.ctypeslib.as_array(ptr, shape=(dim,))
                return float(func(arr))

            try:
                result = _ct.c_double(0.0)
                _clib.hala_numeric_integrate_monte_carlo(
                    _cfunc,
                    lo.ctypes.data_as(_dp),
                    hi.ctypes.data_as(_dp),
                    ndim,
                    n_samples,
                    _ct.byref(result),
                )
                return result.value
            except Exception:
                vol = _np.prod(hi - lo)
                pts = _np.random.uniform(lo, hi, size=(n_samples, ndim))
                return vol * _np.mean([func(p) for p in pts])

        __all__.append("integrate_monte_carlo")

    # ----------------------------------------------------------------
    # Statistics helpers
    # ----------------------------------------------------------------

    if hasattr(_clib, "hala_stats_normal_pdf"):

        def normal_pdf(x, mu=0.0, sigma=1.0):
            """Normal PDF via C library (scalar)."""
            return _clib.hala_stats_normal_pdf(
                _ct.c_double(x), _ct.c_double(mu), _ct.c_double(sigma)
            )

        __all__.append("normal_pdf")

    if hasattr(_clib, "hala_stats_normal_cdf"):

        def normal_cdf(x, mu=0.0, sigma=1.0):
            """Normal CDF via C library (scalar)."""
            return _clib.hala_stats_normal_cdf(
                _ct.c_double(x), _ct.c_double(mu), _ct.c_double(sigma)
            )

        __all__.append("normal_cdf")

    if hasattr(_clib, "hala_stats_normal_quantile"):

        def normal_quantile(p, mu=0.0, sigma=1.0):
            """Normal quantile (inverse CDF) via C library."""
            return _clib.hala_stats_normal_quantile(
                _ct.c_double(p), _ct.c_double(mu), _ct.c_double(sigma)
            )

        __all__.append("normal_quantile")

    if hasattr(_clib, "hala_stats_linear_regression"):

        def linear_regression(x, y):
            """Simple linear regression via C library.

            Returns
            -------
            tuple of (slope, intercept, r_squared)
            """
            xa = _np.ascontiguousarray(x, dtype=_np.float64)
            ya = _np.ascontiguousarray(y, dtype=_np.float64)
            n = len(xa)
            slope = _ct.c_double()
            intercept = _ct.c_double()
            r_sq = _ct.c_double()
            _clib.hala_stats_linear_regression(
                xa.ctypes.data_as(_dp),
                ya.ctypes.data_as(_dp),
                n,
                _ct.byref(slope),
                _ct.byref(intercept),
                _ct.byref(r_sq),
            )
            return slope.value, intercept.value, r_sq.value

        __all__.append("linear_regression")

    if hasattr(_clib, "hala_stats_multiple_regression"):

        def multiple_regression(X, y):
            """Multiple linear regression via C library.

            Parameters
            ----------
            X : array-like, shape (n_samples, n_features)
            y : array-like, shape (n_samples,)

            Returns
            -------
            numpy.ndarray
                Coefficient vector of length n_features + 1 (intercept last).
            """
            Xa = _np.ascontiguousarray(X, dtype=_np.float64)
            ya = _np.ascontiguousarray(y, dtype=_np.float64)
            n, p = Xa.shape
            coeffs = _np.empty(p + 1, dtype=_np.float64)
            _clib.hala_stats_multiple_regression(
                Xa.ctypes.data_as(_dp),
                ya.ctypes.data_as(_dp),
                n, p,
                coeffs.ctypes.data_as(_dp),
            )
            return coeffs

        __all__.append("multiple_regression")

    if hasattr(_clib, "hala_stats_ttest_1sample"):

        def ttest_1sample(x, popmean):
            """One-sample t-test via C library.

            Returns
            -------
            tuple of (t_statistic, p_value)
            """
            xa = _np.ascontiguousarray(x, dtype=_np.float64)
            n = len(xa)
            t_stat = _ct.c_double()
            p_val = _ct.c_double()
            _clib.hala_stats_ttest_1sample(
                xa.ctypes.data_as(_dp), n,
                _ct.c_double(popmean),
                _ct.byref(t_stat), _ct.byref(p_val),
            )
            return t_stat.value, p_val.value

        __all__.append("ttest_1sample")

    if hasattr(_clib, "hala_stats_ttest_2sample"):

        def ttest_2sample(x, y):
            """Two-sample t-test via C library.

            Returns
            -------
            tuple of (t_statistic, p_value)
            """
            xa = _np.ascontiguousarray(x, dtype=_np.float64)
            ya = _np.ascontiguousarray(y, dtype=_np.float64)
            t_stat = _ct.c_double()
            p_val = _ct.c_double()
            _clib.hala_stats_ttest_2sample(
                xa.ctypes.data_as(_dp), len(xa),
                ya.ctypes.data_as(_dp), len(ya),
                _ct.byref(t_stat), _ct.byref(p_val),
            )
            return t_stat.value, p_val.value

        __all__.append("ttest_2sample")

    if hasattr(_clib, "hala_stats_bootstrap"):

        def bootstrap(x, stat_func_id=0, n_bootstrap=10000, confidence=0.95):
            """Bootstrap confidence interval via C library.

            Parameters
            ----------
            x : array-like
            stat_func_id : int
                0 = mean, 1 = median (mapped to C enum).
            n_bootstrap : int
            confidence : float

            Returns
            -------
            tuple of (lower, upper)
            """
            xa = _np.ascontiguousarray(x, dtype=_np.float64)
            lo = _ct.c_double()
            hi = _ct.c_double()
            _clib.hala_stats_bootstrap(
                xa.ctypes.data_as(_dp), len(xa),
                stat_func_id, n_bootstrap,
                _ct.c_double(confidence),
                _ct.byref(lo), _ct.byref(hi),
            )
            return lo.value, hi.value

        __all__.append("bootstrap")

    if hasattr(_clib, "hala_stats_kde"):

        def kde(x, x_eval, bandwidth=-1.0):
            """Kernel density estimation via C library.

            Parameters
            ----------
            x : array-like
                Sample data.
            x_eval : array-like
                Points at which to evaluate the density.
            bandwidth : float
                Bandwidth (negative = automatic Silverman rule).

            Returns
            -------
            numpy.ndarray
                Density values at *x_eval*.
            """
            xa = _np.ascontiguousarray(x, dtype=_np.float64)
            xe = _np.ascontiguousarray(x_eval, dtype=_np.float64)
            out = _np.empty(len(xe), dtype=_np.float64)
            _clib.hala_stats_kde(
                xa.ctypes.data_as(_dp), len(xa),
                xe.ctypes.data_as(_dp), len(xe),
                _ct.c_double(bandwidth),
                out.ctypes.data_as(_dp),
            )
            return out

        __all__.append("kde")

    # ----------------------------------------------------------------
    # Signal processing helpers
    # ----------------------------------------------------------------

    if hasattr(_clib, "hala_signal_hilbert"):

        def hilbert(x, N=None):
            """Analytic signal (Hilbert transform) with C acceleration."""
            try:
                xa = _np.ascontiguousarray(x, dtype=_np.float64)
                n = N if N is not None else len(xa)
                out_real = _np.empty(n, dtype=_np.float64)
                out_imag = _np.empty(n, dtype=_np.float64)
                _clib.hala_signal_hilbert(
                    xa.ctypes.data_as(_dp), len(xa),
                    out_real.ctypes.data_as(_dp),
                    out_imag.ctypes.data_as(_dp),
                    n,
                )
                from hala.numeric.matrix import Matrix
                return Matrix(out_real + 1j * out_imag)
            except Exception:
                return _py_hilbert(x, N=N)

    if hasattr(_clib, "hala_signal_peak_detect"):

        def peak_detect(x, threshold=0.0):
            """Detect peaks in a 1-D signal via C library.

            Parameters
            ----------
            x : array-like
            threshold : float
                Minimum prominence for a peak.

            Returns
            -------
            numpy.ndarray
                Indices of detected peaks.
            """
            xa = _np.ascontiguousarray(x, dtype=_np.float64)
            n = len(xa)
            indices = _np.empty(n, dtype=_np.int32)
            n_peaks = _ct.c_int(0)
            _clib.hala_signal_peak_detect(
                xa.ctypes.data_as(_dp), n,
                _ct.c_double(threshold),
                indices.ctypes.data_as(_ip),
                _ct.byref(n_peaks),
            )
            return indices[:n_peaks.value].copy()

        __all__.append("peak_detect")

    if hasattr(_clib, "hala_signal_resample"):

        def resample(x, new_length):
            """Resample a 1-D signal to *new_length* samples via C library."""
            xa = _np.ascontiguousarray(x, dtype=_np.float64)
            out = _np.empty(new_length, dtype=_np.float64)
            _clib.hala_signal_resample(
                xa.ctypes.data_as(_dp), len(xa),
                out.ctypes.data_as(_dp), new_length,
            )
            return out

        __all__.append("resample")

    # ----------------------------------------------------------------
    # Optimization helpers (C callback-based)
    # ----------------------------------------------------------------

    _ObjFunc = _ct.CFUNCTYPE(_ct.c_double, _ct.POINTER(_ct.c_double), _ct.c_int)
    _GradFunc = _ct.CFUNCTYPE(
        None, _ct.POINTER(_ct.c_double), _ct.c_int, _ct.POINTER(_ct.c_double)
    )

    if hasattr(_clib, "hala_optim_gradient_descent"):

        def optim_gradient_descent(func, grad, x0, lr=0.01, max_iter=10000,
                                    tol=1e-8):
            """Gradient descent via C library.

            Parameters
            ----------
            func : callable
                Objective f(x) -> float, x is 1-D array.
            grad : callable
                Gradient g(x) -> array-like, same shape as x.
            x0 : array-like
                Initial guess.
            lr : float
                Learning rate.
            max_iter : int
            tol : float

            Returns
            -------
            numpy.ndarray
                Optimized parameter vector.
            """
            x0a = _np.ascontiguousarray(x0, dtype=_np.float64)
            ndim = len(x0a)
            result = _np.empty(ndim, dtype=_np.float64)

            @_ObjFunc
            def _cf(ptr, dim):
                return float(func(_np.ctypeslib.as_array(ptr, shape=(dim,))))

            @_GradFunc
            def _cg(ptr, dim, out_ptr):
                g = _np.asarray(
                    grad(_np.ctypeslib.as_array(ptr, shape=(dim,))),
                    dtype=_np.float64,
                )
                _ct.memmove(out_ptr, g.ctypes.data, dim * 8)

            _clib.hala_optim_gradient_descent(
                _cf, _cg,
                x0a.ctypes.data_as(_dp),
                result.ctypes.data_as(_dp),
                ndim,
                _ct.c_double(lr), max_iter, _ct.c_double(tol),
            )
            return result

        __all__.append("optim_gradient_descent")

    if hasattr(_clib, "hala_optim_lbfgs"):

        def optim_lbfgs(func, grad, x0, m=10, max_iter=1000, tol=1e-8):
            """L-BFGS optimization via C library.

            Parameters
            ----------
            func : callable
                Objective f(x) -> float.
            grad : callable
                Gradient g(x) -> array-like.
            x0 : array-like
            m : int
                History size.
            max_iter, tol : convergence controls.

            Returns
            -------
            numpy.ndarray
            """
            x0a = _np.ascontiguousarray(x0, dtype=_np.float64)
            ndim = len(x0a)
            result = _np.empty(ndim, dtype=_np.float64)

            @_ObjFunc
            def _cf(ptr, dim):
                return float(func(_np.ctypeslib.as_array(ptr, shape=(dim,))))

            @_GradFunc
            def _cg(ptr, dim, out_ptr):
                g = _np.asarray(
                    grad(_np.ctypeslib.as_array(ptr, shape=(dim,))),
                    dtype=_np.float64,
                )
                _ct.memmove(out_ptr, g.ctypes.data, dim * 8)

            _clib.hala_optim_lbfgs(
                _cf, _cg,
                x0a.ctypes.data_as(_dp),
                result.ctypes.data_as(_dp),
                ndim, m, max_iter, _ct.c_double(tol),
            )
            return result

        __all__.append("optim_lbfgs")

    if hasattr(_clib, "hala_optim_nelder_mead"):

        def optim_nelder_mead(func, x0, max_iter=10000, tol=1e-8):
            """Nelder-Mead simplex optimization via C library."""
            x0a = _np.ascontiguousarray(x0, dtype=_np.float64)
            ndim = len(x0a)
            result = _np.empty(ndim, dtype=_np.float64)

            @_ObjFunc
            def _cf(ptr, dim):
                return float(func(_np.ctypeslib.as_array(ptr, shape=(dim,))))

            _clib.hala_optim_nelder_mead(
                _cf,
                x0a.ctypes.data_as(_dp),
                result.ctypes.data_as(_dp),
                ndim, max_iter, _ct.c_double(tol),
            )
            return result

        __all__.append("optim_nelder_mead")

    if hasattr(_clib, "hala_optim_simulated_annealing"):

        def optim_simulated_annealing(func, x0, temp=1.0, cooling=0.999,
                                       max_iter=100000):
            """Simulated annealing optimization via C library."""
            x0a = _np.ascontiguousarray(x0, dtype=_np.float64)
            ndim = len(x0a)
            result = _np.empty(ndim, dtype=_np.float64)

            @_ObjFunc
            def _cf(ptr, dim):
                return float(func(_np.ctypeslib.as_array(ptr, shape=(dim,))))

            _clib.hala_optim_simulated_annealing(
                _cf,
                x0a.ctypes.data_as(_dp),
                result.ctypes.data_as(_dp),
                ndim,
                _ct.c_double(temp), _ct.c_double(cooling), max_iter,
            )
            return result

        __all__.append("optim_simulated_annealing")

    if hasattr(_clib, "hala_optim_particle_swarm"):

        def optim_particle_swarm(func, lower, upper, n_particles=50,
                                  max_iter=1000):
            """Particle swarm optimization via C library.

            Parameters
            ----------
            func : callable
                Objective f(x) -> float.
            lower, upper : array-like
                Search bounds per dimension.
            n_particles : int
            max_iter : int

            Returns
            -------
            numpy.ndarray
                Best position found.
            """
            lo = _np.ascontiguousarray(lower, dtype=_np.float64)
            hi = _np.ascontiguousarray(upper, dtype=_np.float64)
            ndim = len(lo)
            result = _np.empty(ndim, dtype=_np.float64)

            @_ObjFunc
            def _cf(ptr, dim):
                return float(func(_np.ctypeslib.as_array(ptr, shape=(dim,))))

            _clib.hala_optim_particle_swarm(
                _cf,
                lo.ctypes.data_as(_dp),
                hi.ctypes.data_as(_dp),
                result.ctypes.data_as(_dp),
                ndim, n_particles, max_iter,
            )
            return result

        __all__.append("optim_particle_swarm")

    if hasattr(_clib, "hala_optim_differential_evolution"):

        def optim_differential_evolution(func, lower, upper, pop_size=50,
                                          max_iter=1000, F=0.8, CR=0.9):
            """Differential evolution optimization via C library."""
            lo = _np.ascontiguousarray(lower, dtype=_np.float64)
            hi = _np.ascontiguousarray(upper, dtype=_np.float64)
            ndim = len(lo)
            result = _np.empty(ndim, dtype=_np.float64)

            @_ObjFunc
            def _cf(ptr, dim):
                return float(func(_np.ctypeslib.as_array(ptr, shape=(dim,))))

            _clib.hala_optim_differential_evolution(
                _cf,
                lo.ctypes.data_as(_dp),
                hi.ctypes.data_as(_dp),
                result.ctypes.data_as(_dp),
                ndim, pop_size, max_iter,
                _ct.c_double(F), _ct.c_double(CR),
            )
            return result

        __all__.append("optim_differential_evolution")

if "formatbridge" not in __all__:
    __all__.append("formatbridge")
