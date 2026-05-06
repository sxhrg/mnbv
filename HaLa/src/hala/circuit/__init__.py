"""
HaLa Circuit Module

Circuit components, analysis (DC/AC/transient), filter design,
and SPICE netlist handling.  Pure NumPy.
"""

from hala.circuit.components import (
    Component,
    Resistor, Capacitor, Inductor,
    VoltageSource, CurrentSource,
    Diode, MOSFET, OpAmp,
)
from hala.circuit.analysis import (
    AnalysisResult,
    dc_analysis,
    ac_analysis,
    transient_analysis,
    nodal_analysis,
    mesh_analysis,
)
from hala.circuit.filters import (
    TransferFunction,
    lowpass_rc, highpass_rc,
    bandpass_rlc, notch_filter,
    butterworth_filter, chebyshev_filter,
    sallen_key_lowpass,
    active_filter_design,
)
from hala.circuit.netlist import (
    Circuit, Node, Ground, GND,
    parse_spice, export_spice,
)
from hala.circuit.schematic import (
    HALA_CIRCUIT_EXPLANATION_CARD_ASSET,
    HALA_CIRCUIT_NETLIST_CACHE_PACKAGE,
    HALA_CIRCUIT_PROJECT_ENTRY,
    HALA_CIRCUIT_REGRESSION_SAMPLE_PACKAGE,
    HALA_CIRCUIT_RESULT_OBJECT_PACKAGE,
    HALA_CIRCUIT_SCHEMA_VERSION,
    HALA_CIRCUIT_SCHEMATIC_OBJECT_ASSET,
    HALA_CIRCUIT_SCHEDULER_ENTRY,
    HALA_CIRCUIT_SOLVER_CONDITION_SNAPSHOT_ASSET,
    HALA_CIRCUIT_STAGE_NAME,
    HALA_CIRCUIT_TOPOLOGY_TABLE_ASSET,
    HALA_CIRCUIT_LAYOUT_RECORD_ASSET,
    HALA_CIRCUIT_WORKSPACE_ENTRY,
    HalaCircuitAcceptanceGate,
    HalaCircuitExplanationCard,
    HalaCircuitFrozenBoundaryPort,
    HalaCircuitFrozenBundle,
    HalaCircuitFrozenComponent,
    HalaCircuitFrozenNet,
    HalaCircuitLayoutAnnotation,
    HalaCircuitLayoutPlacement,
    HalaCircuitLayoutRecord,
    HalaCircuitLayoutWire,
    HalaCircuitSchematicObject,
    HalaCircuitTopologyBranch,
    HalaCircuitTopologyTable,
    hala_circuit_build_explanation_card,
    hala_circuit_build_layout_record,
    hala_circuit_build_schematic_object,
    hala_circuit_build_solver_condition_snapshot,
    hala_circuit_build_workspace_entry,
    hala_circuit_bundle_from_formal_asset_documents_json,
    hala_circuit_build_topology_table,
    hala_circuit_bundle_from_formal_asset_documents,
    hala_circuit_bundle_from_dict,
    hala_circuit_bundle_to_circuit,
    hala_circuit_evaluate_acceptance_gate,
    hala_circuit_export_sample_formal_asset_documents_format_json,
    hala_circuit_export_sample_formal_asset_documents_json_document,
    hala_circuit_formal_asset_document,
    hala_circuit_formal_asset_document_read,
    hala_circuit_formal_asset_document_status,
    hala_circuit_formal_asset_documents,
    hala_circuit_formal_asset_documents_format_json,
    hala_circuit_formal_asset_sync_report_format,
    hala_circuit_formal_asset_sync_report_format_json,
    hala_circuit_freeze_spice_netlist,
    hala_circuit_freeze_bundle,
    hala_circuit_list_builtin_bundles,
    hala_circuit_load_builtin_bundle,
    hala_circuit_load_formal_asset_bundle,
    hala_circuit_load_formal_asset_bundle_json_document,
    hala_circuit_load_frozen_bundle,
    hala_circuit_read_json_asset,
    hala_circuit_regression_sample_asset_path,
    hala_circuit_validate_frozen_bundle,
    hala_circuit_verify_formal_asset_documents,
    hala_circuit_validate_workspace_entry,
    hala_circuit_write_frozen_bundle,
    hala_circuit_write_formal_asset_document,
    hala_circuit_write_formal_asset_documents,
    hala_circuit_write_formal_asset_documents_json_document,
    hala_circuit_write_formal_asset_sync_report_document,
    hala_circuit_write_formal_asset_sync_report_json_document,
    hala_circuit_write_json_asset,
    hala_circuit_write_workspace_entry,
)
from hala.circuit.foundation import (
    HALA_CIRCUIT_FOUNDATION_PACKET,
    HALA_CIRCUIT_FOUNDATION_PACKET_ASSET,
    HALA_CIRCUIT_OBJECT_SCHEMA_VERSION,
    HALA_CIRCUIT_OBJECT_VERSION_TAG,
    HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET,
    HALA_CIRCUIT_WORKSPACE_ENTRY_ID,
    HalaCircuitAcceptanceCase,
    HalaCircuitAcceptanceCaseReport,
    HalaCircuitAcceptanceEvaluation,
    HalaCircuitAcceptanceGateDefinition,
    HalaCircuitAssetStatus,
    HalaCircuitAssetSyncReport,
    HalaCircuitCapabilityCommitment,
    HalaCircuitCommitmentLevel,
    HalaCircuitExternalBridge,
    HalaCircuitExternalReferenceExitPlan,
    HalaCircuitFormalAssetPack,
    HalaCircuitFoundationFreezeGate,
    HalaCircuitFormalObject,
    HalaCircuitFormalObjectSemantic,
    HalaCircuitFoundationPacket,
    HalaCircuitFoundationWorkspaceEntry,
    HalaCircuitGateDimension,
    HalaCircuitHardwarePromotionBaseline,
    HalaCircuitHardwarePromotionEvaluation,
    HalaCircuitHardwarePromotionLane,
    HalaCircuitParameterSemantic,
    HalaCircuitPublicSamplePackage,
    HalaCircuitResultInterpretationRule,
    HalaCircuitSharedFoundationReusePoint,
    HalaCircuitStage,
    HalaCircuitStageDeliverable,
    HalaCircuitTemplateAsset,
    HalaCircuitWorkflowContract,
    HalaCircuitWorkflowReview,
    HalaCircuitWorkspaceRoute,
    hala_circuit_acceptance_case,
    hala_circuit_acceptance_case_report,
    hala_circuit_acceptance_case_reports,
    hala_circuit_acceptance_case_bundle,
    hala_circuit_acceptance_cases,
    hala_circuit_acceptance_evaluation_diagnostic,
    hala_circuit_acceptance_evaluation_diagnostics,
    hala_circuit_acceptance_evaluation_format,
    hala_circuit_acceptance_evaluation_format_json,
    hala_circuit_acceptance_evaluation,
    hala_circuit_acceptance_gate,
    hala_circuit_acceptance_metric,
    hala_circuit_acceptance_gates,
    hala_circuit_asset_inventory,
    hala_circuit_capability_commitment,
    hala_circuit_capability_commitments,
    hala_circuit_external_bridge,
    hala_circuit_external_bridges,
    hala_circuit_external_reference_exit_bridge,
    hala_circuit_external_reference_exit_bridges,
    hala_circuit_external_reference_exit_diagnostic,
    hala_circuit_external_reference_exit_diagnostics,
    hala_circuit_external_reference_exit_plan,
    hala_circuit_external_reference_exit_plan_id,
    hala_circuit_external_reference_exit_stage,
    hala_circuit_external_reference_exit_topic,
    hala_circuit_foundation_asset_document,
    hala_circuit_foundation_asset_document_read,
    hala_circuit_foundation_diagnostic,
    hala_circuit_foundation_diagnostics,
    hala_circuit_foundation_freeze_gate,
    hala_circuit_foundation_freeze_gate_diagnostic,
    hala_circuit_foundation_freeze_gate_diagnostics,
    hala_circuit_foundation_asset_documents,
    hala_circuit_foundation_asset_status,
    hala_circuit_foundation_asset_sync_report_format,
    hala_circuit_foundation_asset_sync_report_format_json,
    hala_circuit_formal_asset_pack,
    hala_circuit_formal_asset_packs,
    hala_circuit_formal_object,
    hala_circuit_formal_objects,
    hala_circuit_foundation_manifest,
    hala_circuit_hardware_promotion_baseline,
    hala_circuit_hardware_promotion_diagnostic,
    hala_circuit_hardware_promotion_diagnostics,
    hala_circuit_hardware_promotion_evidence_assets,
    hala_circuit_hardware_promotion_evaluation,
    hala_circuit_hardware_promotion_lane,
    hala_circuit_hardware_promotion_lanes,
    hala_circuit_hardware_promotion_profile_id,
    hala_circuit_hardware_promotion_stage,
    hala_circuit_hardware_promotion_topic,
    hala_circuit_internal_validation_capability_commitments,
    hala_circuit_internal_validation_capability_ids,
    hala_circuit_object_semantic,
    hala_circuit_object_semantics,
    hala_circuit_foundation_packet,
    hala_circuit_parameter_semantic,
    hala_circuit_parameter_semantics,
    hala_circuit_public_capability_commitments,
    hala_circuit_public_capability_ids,
    hala_circuit_public_sample_package,
    hala_circuit_public_sample_packages,
    hala_circuit_result_interpretation_rule,
    hala_circuit_result_interpretation_rules,
    hala_circuit_shared_foundation_reuse_point,
    hala_circuit_shared_foundation_reuse_points,
    hala_circuit_stage_deliverable,
    hala_circuit_stage_deliverables,
    hala_circuit_template_asset,
    hala_circuit_template_assets,
    hala_circuit_verify_foundation_assets,
    hala_circuit_workflow_contract,
    hala_circuit_workflow_contracts,
    hala_circuit_workflow_review_derived_output_deliverable,
    hala_circuit_workflow_review_derived_output_deliverables,
    hala_circuit_workflow_review,
    hala_circuit_workflow_reviews,
    hala_circuit_write_foundation_asset_document,
    hala_circuit_write_foundation_asset_sync_report_document,
    hala_circuit_write_foundation_asset_sync_report_json_document,
    hala_circuit_write_acceptance_evaluation_document,
    hala_circuit_write_acceptance_evaluation_json_document,
    hala_circuit_write_foundation_assets,
    hala_circuit_workspace_route,
    hala_circuit_workspace_asset_inventory,
    hala_circuit_workspace_asset_inventory_entry,
    hala_circuit_workspace_diagnostic,
    hala_circuit_workspace_diagnostics,
    hala_circuit_workspace_entry,
    hala_circuit_workspace_entry_acceptance_evaluation,
    hala_circuit_workspace_entry_foundation_packet_asset,
    hala_circuit_workspace_entry_id,
    hala_circuit_workspace_entry_integration_target,
    hala_circuit_workspace_entry_integration_targets,
    hala_circuit_workspace_entry_public_sample_package,
    hala_circuit_workspace_entry_public_sample_packages,
    hala_circuit_workspace_entry_route_contract,
    hala_circuit_workspace_entry_route_contracts,
    hala_circuit_workspace_entry_template_asset,
    hala_circuit_workspace_entry_template_assets,
    hala_circuit_workspace_entry_workflow_review_derived_output_deliverable,
    hala_circuit_workspace_entry_workflow_review_derived_output_deliverables,
    hala_circuit_workspace_entry_workflow_review,
    hala_circuit_workspace_entry_workflow_reviews,
    hala_circuit_workspace_routes,
)
from hala.circuit.assets import (
    CIRCUIT_DEVICE_LIBRARY_LOADING_CONTRACT,
    CIRCUIT_DEVICE_LIBRARY_RC_FILTER_REPRO,
    CIRCUIT_EXTERNAL_REFERENCE_EXIT,
    CIRCUIT_FOUNDATION_FREEZE_MANIFEST,
    CIRCUIT_FOUNDATION_PACKET,
    CIRCUIT_FOUNDATION_WORKSPACE_ENTRY,
    CIRCUIT_HARDWARE_PROMOTION_EVALUATION,
    hala_circuit_archive_asset,
    CIRCUIT_SCHEMATIC_BOUNDARY_CONFIRMATION_CONTRACT,
    CIRCUIT_SOLVER_CONDITION_LC_STARTUP,
    CIRCUIT_SOLVER_CONDITION_SETUP_CONTRACT,
    CIRCUIT_TEACHING_VOLTAGE_DIVIDER,
    hala_circuit_archive_assets,
    hala_circuit_archived_asset,
    hala_circuit_archived_asset_status,
    hala_circuit_archived_asset_text,
    hala_circuit_asset,
    hala_circuit_asset_digest,
    hala_circuit_asset_names,
    hala_circuit_asset_path,
    hala_circuit_asset_text,
    hala_circuit_assets,
    hala_circuit_compare_assets,
    hala_circuit_verify_archived_assets,
)

__all__ = [
    # components
    'Component',
    'Resistor', 'Capacitor', 'Inductor',
    'VoltageSource', 'CurrentSource',
    'Diode', 'MOSFET', 'OpAmp',
    # analysis
    'AnalysisResult',
    'dc_analysis', 'ac_analysis', 'transient_analysis',
    'nodal_analysis', 'mesh_analysis',
    # filters
    'TransferFunction',
    'lowpass_rc', 'highpass_rc',
    'bandpass_rlc', 'notch_filter',
    'butterworth_filter', 'chebyshev_filter',
    'sallen_key_lowpass', 'active_filter_design',
    # netlist
    'Circuit', 'Node', 'Ground', 'GND',
    'parse_spice', 'export_spice',
    # frozen schematic objects
    'HALA_CIRCUIT_EXPLANATION_CARD_ASSET',
    'HALA_CIRCUIT_NETLIST_CACHE_PACKAGE',
    'HALA_CIRCUIT_PROJECT_ENTRY',
    'HALA_CIRCUIT_REGRESSION_SAMPLE_PACKAGE',
    'HALA_CIRCUIT_RESULT_OBJECT_PACKAGE',
    'HALA_CIRCUIT_SCHEMA_VERSION',
    'HALA_CIRCUIT_SCHEMATIC_OBJECT_ASSET',
    'HALA_CIRCUIT_SCHEDULER_ENTRY',
    'HALA_CIRCUIT_SOLVER_CONDITION_SNAPSHOT_ASSET',
    'HALA_CIRCUIT_STAGE_NAME',
    'HALA_CIRCUIT_TOPOLOGY_TABLE_ASSET',
    'HALA_CIRCUIT_LAYOUT_RECORD_ASSET',
    'HALA_CIRCUIT_WORKSPACE_ENTRY',
    'HalaCircuitAcceptanceGate',
    'HalaCircuitExplanationCard',
    'HalaCircuitFrozenBoundaryPort',
    'HalaCircuitFrozenBundle',
    'HalaCircuitFrozenComponent',
    'HalaCircuitFrozenNet',
    'HalaCircuitLayoutAnnotation',
    'HalaCircuitLayoutPlacement',
    'HalaCircuitLayoutRecord',
    'HalaCircuitLayoutWire',
    'HalaCircuitSchematicObject',
    'HalaCircuitTopologyBranch',
    'HalaCircuitTopologyTable',
    'hala_circuit_build_explanation_card',
    'hala_circuit_build_layout_record',
    'hala_circuit_build_schematic_object',
    'hala_circuit_build_solver_condition_snapshot',
    'hala_circuit_build_workspace_entry',
    'hala_circuit_bundle_from_formal_asset_documents_json',
    'hala_circuit_build_topology_table',
    'hala_circuit_bundle_from_formal_asset_documents',
    'hala_circuit_bundle_from_dict',
    'hala_circuit_bundle_to_circuit',
    'hala_circuit_evaluate_acceptance_gate',
    'hala_circuit_export_sample_formal_asset_documents_format_json',
    'hala_circuit_export_sample_formal_asset_documents_json_document',
    'hala_circuit_formal_asset_document',
    'hala_circuit_formal_asset_document_read',
    'hala_circuit_formal_asset_document_status',
    'hala_circuit_formal_asset_documents',
    'hala_circuit_formal_asset_documents_format_json',
    'hala_circuit_formal_asset_sync_report_format',
    'hala_circuit_formal_asset_sync_report_format_json',
    'hala_circuit_freeze_spice_netlist',
    'hala_circuit_freeze_bundle',
    'hala_circuit_list_builtin_bundles',
    'hala_circuit_load_builtin_bundle',
    'hala_circuit_load_formal_asset_bundle',
    'hala_circuit_load_formal_asset_bundle_json_document',
    'hala_circuit_load_frozen_bundle',
    'hala_circuit_read_json_asset',
    'hala_circuit_regression_sample_asset_path',
    'hala_circuit_validate_frozen_bundle',
    'hala_circuit_verify_formal_asset_documents',
    'hala_circuit_validate_workspace_entry',
    'hala_circuit_write_frozen_bundle',
    'hala_circuit_write_formal_asset_document',
    'hala_circuit_write_formal_asset_documents',
    'hala_circuit_write_formal_asset_documents_json_document',
    'hala_circuit_write_formal_asset_sync_report_document',
    'hala_circuit_write_formal_asset_sync_report_json_document',
    'hala_circuit_write_json_asset',
    'hala_circuit_write_workspace_entry',
    # foundation packet
    'HALA_CIRCUIT_FOUNDATION_PACKET',
    'HALA_CIRCUIT_FOUNDATION_PACKET_ASSET',
    'HALA_CIRCUIT_OBJECT_SCHEMA_VERSION',
    'HALA_CIRCUIT_OBJECT_VERSION_TAG',
    'HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET',
    'HALA_CIRCUIT_WORKSPACE_ENTRY_ID',
    'HalaCircuitAcceptanceCase',
    'HalaCircuitAcceptanceCaseReport',
    'HalaCircuitAcceptanceEvaluation',
    'HalaCircuitAcceptanceGateDefinition',
    'HalaCircuitAssetStatus',
    'HalaCircuitAssetSyncReport',
    'HalaCircuitCapabilityCommitment',
    'HalaCircuitCommitmentLevel',
    'HalaCircuitExternalBridge',
    'HalaCircuitExternalReferenceExitPlan',
    'HalaCircuitFormalAssetPack',
    'HalaCircuitFoundationFreezeGate',
    'HalaCircuitFormalObject',
    'HalaCircuitFormalObjectSemantic',
    'HalaCircuitFoundationPacket',
    'HalaCircuitFoundationWorkspaceEntry',
    'HalaCircuitGateDimension',
    'HalaCircuitHardwarePromotionBaseline',
    'HalaCircuitHardwarePromotionEvaluation',
    'HalaCircuitHardwarePromotionLane',
    'HalaCircuitParameterSemantic',
    'HalaCircuitPublicSamplePackage',
    'HalaCircuitResultInterpretationRule',
    'HalaCircuitSharedFoundationReusePoint',
    'HalaCircuitStage',
    'HalaCircuitStageDeliverable',
    'HalaCircuitTemplateAsset',
    'HalaCircuitWorkflowContract',
    'HalaCircuitWorkflowReview',
    'HalaCircuitWorkspaceRoute',
    'hala_circuit_acceptance_case',
    'hala_circuit_acceptance_case_report',
    'hala_circuit_acceptance_case_reports',
    'hala_circuit_acceptance_case_bundle',
    'hala_circuit_acceptance_cases',
    'hala_circuit_acceptance_evaluation_diagnostic',
    'hala_circuit_acceptance_evaluation_diagnostics',
    'hala_circuit_acceptance_evaluation_format',
    'hala_circuit_acceptance_evaluation_format_json',
    'hala_circuit_acceptance_evaluation',
    'hala_circuit_acceptance_gate',
    'hala_circuit_acceptance_metric',
    'hala_circuit_acceptance_gates',
    'hala_circuit_asset_inventory',
    'hala_circuit_capability_commitment',
    'hala_circuit_capability_commitments',
    'hala_circuit_external_bridge',
    'hala_circuit_external_bridges',
    'hala_circuit_external_reference_exit_bridge',
    'hala_circuit_external_reference_exit_bridges',
    'hala_circuit_external_reference_exit_diagnostic',
    'hala_circuit_external_reference_exit_diagnostics',
    'hala_circuit_external_reference_exit_plan',
    'hala_circuit_external_reference_exit_plan_id',
    'hala_circuit_external_reference_exit_stage',
    'hala_circuit_external_reference_exit_topic',
    'hala_circuit_foundation_asset_document',
    'hala_circuit_foundation_asset_document_read',
    'hala_circuit_foundation_diagnostic',
    'hala_circuit_foundation_diagnostics',
    'hala_circuit_foundation_freeze_gate',
    'hala_circuit_foundation_freeze_gate_diagnostic',
    'hala_circuit_foundation_freeze_gate_diagnostics',
    'hala_circuit_foundation_asset_documents',
    'hala_circuit_foundation_asset_status',
    'hala_circuit_foundation_asset_sync_report_format',
    'hala_circuit_foundation_asset_sync_report_format_json',
    'hala_circuit_formal_asset_pack',
    'hala_circuit_formal_asset_packs',
    'hala_circuit_formal_object',
    'hala_circuit_formal_objects',
    'hala_circuit_foundation_manifest',
    'hala_circuit_hardware_promotion_baseline',
    'hala_circuit_hardware_promotion_diagnostic',
    'hala_circuit_hardware_promotion_diagnostics',
    'hala_circuit_hardware_promotion_evidence_assets',
    'hala_circuit_hardware_promotion_evaluation',
    'hala_circuit_hardware_promotion_lane',
    'hala_circuit_hardware_promotion_lanes',
    'hala_circuit_hardware_promotion_profile_id',
    'hala_circuit_hardware_promotion_stage',
    'hala_circuit_hardware_promotion_topic',
    'hala_circuit_internal_validation_capability_commitments',
    'hala_circuit_internal_validation_capability_ids',
    'hala_circuit_object_semantic',
    'hala_circuit_object_semantics',
    'hala_circuit_foundation_packet',
    'hala_circuit_parameter_semantic',
    'hala_circuit_parameter_semantics',
    'hala_circuit_public_capability_commitments',
    'hala_circuit_public_capability_ids',
    'hala_circuit_public_sample_package',
    'hala_circuit_public_sample_packages',
    'hala_circuit_result_interpretation_rule',
    'hala_circuit_result_interpretation_rules',
    'hala_circuit_shared_foundation_reuse_point',
    'hala_circuit_shared_foundation_reuse_points',
    'hala_circuit_stage_deliverable',
    'hala_circuit_stage_deliverables',
    'hala_circuit_template_asset',
    'hala_circuit_template_assets',
    'hala_circuit_verify_foundation_assets',
    'hala_circuit_workflow_contract',
    'hala_circuit_workflow_contracts',
    'hala_circuit_workflow_review_derived_output_deliverable',
    'hala_circuit_workflow_review_derived_output_deliverables',
    'hala_circuit_workflow_review',
    'hala_circuit_workflow_reviews',
    'hala_circuit_write_foundation_asset_document',
    'hala_circuit_write_foundation_asset_sync_report_document',
    'hala_circuit_write_foundation_asset_sync_report_json_document',
    'hala_circuit_write_acceptance_evaluation_document',
    'hala_circuit_write_acceptance_evaluation_json_document',
    'hala_circuit_write_foundation_assets',
    'hala_circuit_workspace_route',
    'hala_circuit_workspace_asset_inventory',
    'hala_circuit_workspace_asset_inventory_entry',
    'hala_circuit_workspace_diagnostic',
    'hala_circuit_workspace_diagnostics',
    'hala_circuit_workspace_entry',
    'hala_circuit_workspace_entry_acceptance_evaluation',
    'hala_circuit_workspace_entry_foundation_packet_asset',
    'hala_circuit_workspace_entry_id',
    'hala_circuit_workspace_entry_integration_target',
    'hala_circuit_workspace_entry_integration_targets',
    'hala_circuit_workspace_entry_public_sample_package',
    'hala_circuit_workspace_entry_public_sample_packages',
    'hala_circuit_workspace_entry_route_contract',
    'hala_circuit_workspace_entry_route_contracts',
    'hala_circuit_workspace_entry_template_asset',
    'hala_circuit_workspace_entry_template_assets',
    'hala_circuit_workspace_entry_workflow_review_derived_output_deliverable',
    'hala_circuit_workspace_entry_workflow_review_derived_output_deliverables',
    'hala_circuit_workspace_entry_workflow_review',
    'hala_circuit_workspace_entry_workflow_reviews',
    'hala_circuit_workspace_routes',
    # circuit assets
    'CIRCUIT_DEVICE_LIBRARY_LOADING_CONTRACT',
    'CIRCUIT_DEVICE_LIBRARY_RC_FILTER_REPRO',
    'CIRCUIT_EXTERNAL_REFERENCE_EXIT',
    'CIRCUIT_FOUNDATION_FREEZE_MANIFEST',
    'CIRCUIT_FOUNDATION_PACKET',
    'CIRCUIT_FOUNDATION_WORKSPACE_ENTRY',
    'CIRCUIT_HARDWARE_PROMOTION_EVALUATION',
    'CIRCUIT_SCHEMATIC_BOUNDARY_CONFIRMATION_CONTRACT',
    'CIRCUIT_SOLVER_CONDITION_LC_STARTUP',
    'CIRCUIT_SOLVER_CONDITION_SETUP_CONTRACT',
    'CIRCUIT_TEACHING_VOLTAGE_DIVIDER',
    'hala_circuit_archive_asset',
    'hala_circuit_archive_assets',
    'hala_circuit_archived_asset',
    'hala_circuit_archived_asset_status',
    'hala_circuit_archived_asset_text',
    'hala_circuit_asset',
    'hala_circuit_asset_digest',
    'hala_circuit_asset_names',
    'hala_circuit_asset_path',
    'hala_circuit_asset_text',
    'hala_circuit_assets',
    'hala_circuit_compare_assets',
    'hala_circuit_verify_archived_assets',
]

# ============================================================================
# C-acceleration wrappers
#
# Thin wrappers that attempt the C fast-path first and fall back to the pure
# Python implementation on any failure (library missing, wrong signature, etc.).
# ============================================================================

try:
    import ctypes as _ctypes
    import numpy as _np
    from hala._c_bridge import _get_lib

    def _get_c_lib():
        try:
            return _get_lib()
        except Exception:
            return None

    _c_double_p = _ctypes.POINTER(_ctypes.c_double)

    # ── C-accelerated: dc_analysis ─────────────────────────────────────────
    _py_dc_analysis = dc_analysis

    def _c_dc_analysis(circuit, **kwargs):
        """DC analysis with optional C fast-path via hala_circuit_dc_solve."""
        lib = _get_c_lib()
        if lib is not None:
            try:
                # Build a C-side circuit from the Python circuit object
                n_nodes = getattr(circuit, 'num_nodes', 0)
                components = getattr(circuit, '_components', [])
                if n_nodes > 0 and len(components) > 0:
                    max_n = n_nodes + 1
                    max_c = len(components) + 1
                    c_circ = lib.hala_circuit_create(
                        _ctypes.c_int(max_n), _ctypes.c_int(max_c))
                    if c_circ:
                        for comp in components:
                            ctype = getattr(comp, 'type', '')
                            n1 = getattr(comp, 'node_pos', 0)
                            n2 = getattr(comp, 'node_neg', 0)
                            val = getattr(comp, 'value', 0.0)
                            if ctype == 'resistor':
                                lib.hala_circuit_add_resistor(c_circ,
                                    _ctypes.c_int(n1), _ctypes.c_int(n2),
                                    _ctypes.c_double(val))
                            elif ctype == 'vsource':
                                lib.hala_circuit_add_vsource(c_circ,
                                    _ctypes.c_int(n1), _ctypes.c_int(n2),
                                    _ctypes.c_double(val))
                            elif ctype == 'isource':
                                lib.hala_circuit_add_isource(c_circ,
                                    _ctypes.c_int(n1), _ctypes.c_int(n2),
                                    _ctypes.c_double(val))
                            elif ctype == 'capacitor':
                                lib.hala_circuit_add_capacitor(c_circ,
                                    _ctypes.c_int(n1), _ctypes.c_int(n2),
                                    _ctypes.c_double(val))
                            elif ctype == 'inductor':
                                lib.hala_circuit_add_inductor(c_circ,
                                    _ctypes.c_int(n1), _ctypes.c_int(n2),
                                    _ctypes.c_double(val))
                        voltages = _np.zeros(max_n, dtype=_np.float64)
                        ret = lib.hala_circuit_dc_solve(c_circ,
                            voltages.ctypes.data_as(_c_double_p))
                        lib.hala_circuit_destroy(c_circ)
                        if ret == 0:
                            return voltages[:n_nodes + 1]
            except Exception:
                pass
        return _py_dc_analysis(circuit, **kwargs)

    dc_analysis = _c_dc_analysis

    # ── C-accelerated: transient_analysis ──────────────────────────────────
    _py_transient_analysis = transient_analysis

    def _c_transient_analysis(circuit, dt=1e-6, steps=1000, node=1, **kwargs):
        """Transient analysis with optional C fast-path."""
        lib = _get_c_lib()
        if lib is not None:
            try:
                n_nodes = getattr(circuit, 'num_nodes', 0)
                if n_nodes > 0:
                    output = _np.zeros(steps, dtype=_np.float64)
                    # Would need to build C circuit first - delegate to Python
                    # for complex circuit topologies
            except Exception:
                pass
        return _py_transient_analysis(circuit, dt=dt, steps=steps, node=node,
                                      **kwargs)

    transient_analysis = _c_transient_analysis

    # ── C-accelerated: ac_analysis ─────────────────────────────────────────
    _py_ac_analysis = ac_analysis

    def _c_ac_analysis(circuit, freq=1000.0, **kwargs):
        """AC analysis with optional C fast-path."""
        lib = _get_c_lib()
        if lib is not None:
            try:
                n_nodes = getattr(circuit, 'num_nodes', 0)
                if n_nodes > 0:
                    mag_out = _ctypes.c_double(0.0)
                    phase_out = _ctypes.c_double(0.0)
                    # Would need to build C circuit - delegate for now
            except Exception:
                pass
        return _py_ac_analysis(circuit, freq=freq, **kwargs)

    ac_analysis = _c_ac_analysis

except Exception:
    pass
