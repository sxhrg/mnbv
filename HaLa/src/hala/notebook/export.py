"""
HaLa Notebook - Export Utilities

Convert HaLa objects to LaTeX, HTML, and Markdown representations.
Build reports combining text, equations, figures, and tables.
"""

from collections.abc import Mapping as MappingABC
from dataclasses import fields, is_dataclass
from enum import Enum
import json
import numpy as np
from pathlib import Path
from typing import Any, Callable, Dict, List, Optional, Tuple, Type, Union
import warnings
import html as html_module
import time


# ===================================================================
# Type-specific converters
# ===================================================================

_LATEX_CONVERTERS: Dict[Type, Callable] = {}
_HTML_CONVERTERS: Dict[Type, Callable] = {}
_MARKDOWN_CONVERTERS: Dict[Type, Callable] = {}

_STRUCTURED_SEQUENCE_LIMIT = 8
_STRUCTURED_INLINE_SEQUENCE_LIMIT = 4


def register_converter(type_class: Type, latex_func: Optional[Callable] = None,
                       html_func: Optional[Callable] = None,
                       markdown_func: Optional[Callable] = None):
    """Register custom converters for a type across supported export formats."""
    if latex_func is not None:
        _LATEX_CONVERTERS[type_class] = latex_func
    if html_func is not None:
        _HTML_CONVERTERS[type_class] = html_func
    if markdown_func is not None:
        _MARKDOWN_CONVERTERS[type_class] = markdown_func


def _is_structured_object(obj: Any) -> bool:
    if isinstance(obj, np.ndarray):
        return False
    if is_dataclass(obj):
        return True
    if hasattr(obj, "to_dict") and callable(getattr(obj, "to_dict")):
        return True
    if isinstance(obj, MappingABC):
        return True
    if isinstance(obj, (list, tuple)) and not isinstance(obj, (str, bytes, bytearray)):
        return True
    return False


def _plain_export_value(value: Any) -> Any:
    """Normalize values into plain Python structures for rendering."""
    if isinstance(value, Enum):
        return value.value
    if isinstance(value, Path):
        return str(value)
    if isinstance(value, np.ndarray):
        return value.tolist()
    if isinstance(value, np.generic):
        return value.item()
    if is_dataclass(value):
        return {
            field.name: _plain_export_value(getattr(value, field.name))
            for field in fields(value)
        }
    if hasattr(value, "to_dict") and callable(getattr(value, "to_dict")):
        try:
            return _plain_export_value(value.to_dict())
        except Exception:
            pass
    if isinstance(value, MappingABC):
        return {str(key): _plain_export_value(item) for key, item in value.items()}
    if isinstance(value, (list, tuple)):
        return [_plain_export_value(item) for item in value]
    return value


def _is_inline_scalar(value: Any) -> bool:
    plain = _plain_export_value(value)
    return isinstance(plain, (str, int, float, bool)) or plain is None


def _format_inline_scalar(value: Any) -> str:
    plain = _plain_export_value(value)
    if plain is None:
        return "null"
    if isinstance(plain, bool):
        return "true" if plain else "false"
    if isinstance(plain, float):
        return f"{plain:.6g}"
    return str(plain)


def _format_inline_sequence(values: Union[List[Any], Tuple[Any, ...]]) -> str:
    items = list(values)
    shown = items[:_STRUCTURED_INLINE_SEQUENCE_LIMIT]
    rendered = ", ".join(_format_inline_scalar(item) for item in shown)
    if len(items) > _STRUCTURED_INLINE_SEQUENCE_LIMIT:
        rendered += f", ... ({len(items) - _STRUCTURED_INLINE_SEQUENCE_LIMIT} more)"
    return rendered


def _format_inline_mapping(mapping: MappingABC) -> str:
    size = len(mapping)
    if size == 0:
        return "0 fields"
    if size == 1:
        return "1 field"
    return f"{size} fields"


def _latex_escape_text(text: str) -> str:
    replacements = {
        "\\": r"\textbackslash{}",
        "&": r"\&",
        "%": r"\%",
        "$": r"\$",
        "#": r"\#",
        "_": r"\_",
        "{": r"\{",
        "}": r"\}",
        "~": r"\textasciitilde{}",
        "^": r"\textasciicircum{}",
    }
    return "".join(replacements.get(char, char) for char in text)


def _ndarray_brief(arr: np.ndarray) -> str:
    return f"ndarray shape={tuple(arr.shape)}, dtype={arr.dtype}"


def _ndarray_summary_text(arr: np.ndarray) -> str:
    return f"{_ndarray_brief(arr)}\n{np.array2string(arr, threshold=12, edgeitems=2)}"


def _prepare_ndarray_table(arr: np.ndarray, *, row_vector: bool) -> Tuple[Optional[np.ndarray], Optional[str]]:
    if arr.ndim == 0:
        return arr.reshape(1, 1), None
    if arr.ndim == 1:
        return (arr.reshape(1, -1) if row_vector else arr.reshape(-1, 1)), None
    if arr.ndim == 2:
        return arr, None
    return None, _ndarray_brief(arr)


def _notebook_summary(value: Any) -> Optional[Tuple[List[Tuple[str, Any]], List[Tuple[str, Any]]]]:
    """Return a concise summary/sections pair for key notebook foundation objects."""
    name = type(value).__name__

    if name == "NotebookSessionObject":
        rows = [
            ("session_id", value.session_id),
            ("notebook_path", value.notebook_path),
            ("kernel", f"{value.kernel_name} ({value.kernel_language})"),
            ("execution_profile_id", value.execution_profile_id),
            ("debug_profile_id", value.debug_profile_id),
            ("active_cell_id", value.active_cell_id),
            ("workspace_entry", value.workspace_entry),
        ]
        sections = [
            ("attached_documents", value.attached_documents),
            ("cell_order", value.cell_order),
            ("workspace_targets", value.workspace_targets),
            ("diagnostic_tags", value.diagnostic_tags),
        ]
        return rows, sections

    if name == "NotebookCellExecutionTrace":
        rows = [
            ("cell_id", value.cell_id),
            ("execution_index", value.execution_index),
            ("runtime_status", value.runtime_status),
            ("error_domain", value.error_domain),
            ("duration_ms", value.duration_ms),
            ("engine_profile", value.engine_profile),
            ("asset_path", value.asset_path),
        ]
        sections = [
            ("output_assets", value.output_assets),
            ("referenced_snapshot_ids", value.referenced_snapshot_ids),
            ("diagnostic_tags", value.diagnostic_tags),
        ]
        if value.input_summary:
            sections.insert(0, ("input_summary", value.input_summary))
        return rows, sections

    if name == "NotebookVariableSnapshot":
        shape = "x".join(str(dim) for dim in value.shape) if value.shape else "scalar"
        rows = [
            ("snapshot_id", value.snapshot_id),
            ("variable_name", value.variable_name),
            ("storage_kind", value.storage_kind),
            ("dtype", value.dtype),
            ("shape", shape),
            ("runtime_status", value.runtime_status),
            ("asset_path", value.asset_path),
        ]
        sections = [
            ("preview", value.preview),
            ("descriptor", value.descriptor),
            ("diagnostic_tags", value.diagnostic_tags),
        ]
        return rows, sections

    if name == "NotebookRecoveryRecord":
        rows = [
            ("record_id", value.record_id),
            ("session_id", value.session_id),
            ("trigger", value.trigger),
            ("resume_token", value.resume_token),
            ("clean_shutdown", value.clean_shutdown),
            ("cache_asset_path", value.cache_asset_path),
            ("asset_path", value.asset_path),
        ]
        sections = [
            ("restored_cell_ids", value.restored_cell_ids),
            ("snapshot_ids", value.snapshot_ids),
            ("diagnostic_tags", value.diagnostic_tags),
        ]
        return rows, sections

    if name == "NotebookWorkspaceSessionResultObjectPack":
        rows = [
            ("session_id", value.session_object.session_id),
            ("execution_trace_count", len(value.execution_traces)),
            ("variable_snapshot_count", len(value.variable_snapshots)),
            ("diagnostic_count", len(value.diagnostics)),
            ("asset_path", value.asset_path),
        ]
        sections = [
            ("session_object", value.session_object),
            ("workflow_outputs", value.workflow_outputs),
            ("execution_traces", value.execution_traces),
            ("variable_snapshots", value.variable_snapshots),
            ("diagnostics", value.diagnostics),
        ]
        return rows, sections

    if name == "NotebookExecutionRecoveryCachePack":
        rows = [
            ("session_id", value.session_id),
            ("debug_profile_id", value.debug_profile_id),
            ("execution_trace_count", len(value.execution_traces)),
            ("variable_snapshot_count", len(value.variable_snapshots)),
            ("diagnostic_count", len(value.diagnostics)),
            ("asset_path", value.asset_path),
        ]
        sections = [
            ("recovery_record", value.recovery_record),
            ("execution_traces", value.execution_traces),
            ("variable_snapshots", value.variable_snapshots),
            ("diagnostics", value.diagnostics),
        ]
        return rows, sections

    if name == "NotebookUsabilityInteractionRegressionSamplePack":
        rows = [
            ("sample_pack_id", value.sample_pack_id),
            ("scenario", value.scenario),
            ("workflow_id", value.workflow_id),
            ("reference_profile", value.reference_profile),
            ("required_gate_count", len(value.required_gate_ids)),
            ("expected_diagnostic_tag_count", len(value.expected_diagnostic_tags)),
            ("asset_path", value.asset_path),
        ]
        sections = [
            ("required_gate_ids", value.required_gate_ids),
            ("expected_diagnostic_tags", value.expected_diagnostic_tags),
            ("workspace_result_pack", value.workspace_result_pack),
            ("recovery_cache_pack", value.recovery_cache_pack),
        ]
        return rows, sections

    if name == "NotebookAcceptanceEvaluation":
        rows = [
            ("passed", value.passed),
            ("metric_count", len(value.metrics)),
            ("failing_gate_count", len(value.failing_gate_ids)),
            ("diagnostic_count", len(value.diagnostics)),
        ]
        sections = [
            ("metrics", value.metrics),
            ("failing_gate_ids", value.failing_gate_ids),
            ("diagnostics", value.diagnostics),
        ]
        return rows, sections

    if name == "NotebookValidationReport":
        rows = [
            ("validation_id", value.validation_id),
            ("valid", value.valid),
            ("diagnostic_count", len(value.diagnostics)),
        ]
        sections = [("diagnostics", value.diagnostics)]
        return rows, sections

    if name == "NotebookFormalObject":
        rows = [
            ("object_id", value.object_id),
            ("display_name", value.display_name),
            ("commitment", value.commitment),
            ("schema_version", value.schema_version),
            ("version_tag", value.version_tag),
            ("asset_path", value.asset_path),
        ]
        sections = [
            ("required_by_workflows", value.required_by_workflows),
            ("integration_targets", value.integration_targets),
        ]
        return rows, sections

    if name == "NotebookFormalAssetPack":
        rows = [
            ("pack_id", value.pack_id),
            ("display_name", value.display_name),
            ("commitment", value.commitment),
            ("schema_version", value.schema_version),
            ("version_tag", value.version_tag),
            ("asset_path", value.asset_path),
        ]
        sections = [
            ("included_objects", value.included_objects),
            ("integration_targets", value.integration_targets),
        ]
        return rows, sections

    if name == "NotebookWorkflowContract":
        rows = [
            ("workflow_id", value.workflow_id),
            ("display_name", value.display_name),
            ("commitment", value.commitment),
            ("required_object_count", len(value.required_objects)),
            ("produced_asset_count", len(value.produced_assets)),
        ]
        sections = [
            ("required_objects", value.required_objects),
            ("produced_assets", value.produced_assets),
        ]
        return rows, sections

    if name == "NotebookCapabilityContract":
        rows = [
            ("capability_id", value.capability_id),
            ("commitment", value.commitment),
            ("promotion_stage", value.promotion_stage),
            ("promotion_rule", value.promotion_rule),
            ("workflow_count", len(value.workflows)),
        ]
        sections = [("workflows", value.workflows)]
        return rows, sections

    if name == "NotebookWorkflowServiceBinding":
        rows = [
            ("workflow_id", value.workflow_id),
            ("commitment", value.commitment),
            ("entrypoint_count", len(value.entrypoints)),
            ("relation_note_count", len(value.relation_notes)),
        ]
        sections = [
            ("entrypoints", value.entrypoints),
            ("relation_notes", value.relation_notes),
        ]
        return rows, sections

    if name == "NotebookSharedFoundationAlignment":
        rows = [
            ("runtime_error_model", value.runtime_error_model),
            ("diagnostic_tags", value.diagnostic_tags),
            ("allocator_and_object_pool", value.allocator_and_object_pool),
            ("array_tensor_sparse_container", value.array_tensor_sparse_container),
            ("numeric_special_core", value.numeric_special_core),
        ]
        return rows, []

    if name == "NotebookAcceptanceGate":
        rows = [
            ("gate_id", value.gate_id),
            ("dimension", value.dimension),
            ("metric_id", value.metric_id),
            ("comparator", value.comparator),
            ("threshold", value.threshold),
            ("unit", value.unit),
            ("evidence_asset_count", len(value.evidence_assets)),
        ]
        sections = [("evidence_assets", value.evidence_assets)]
        return rows, sections

    if name == "NotebookTemplateAsset":
        rows = [
            ("template_id", value.template_id),
            ("scenario", value.scenario),
            ("workflow_id", value.workflow_id),
            ("commitment", value.commitment),
            ("reference_profile", value.reference_profile),
            ("asset_path", value.asset_path),
        ]
        return rows, []

    if name == "NotebookStageDeliverable":
        rows = [
            ("deliverable_id", value.deliverable_id),
            ("category", value.category),
            ("stage", value.stage),
            ("commitment", value.commitment),
            ("asset_path", value.asset_path),
            ("audience_count", len(value.audience)),
        ]
        sections = [("audience", value.audience)]
        return rows, sections

    if name == "NotebookExternalBridge":
        rows = [
            ("bridge_id", value.bridge_id),
            ("upstream", value.upstream),
            ("scope", value.scope),
            ("commitment", value.commitment),
        ]
        sections = [
            ("replacement_plan", value.replacement_plan),
            ("exit_condition", value.exit_condition),
        ]
        return rows, sections

    if name == "NotebookHardwarePromotionCandidate":
        rows = [
            ("lane", value.lane),
            ("baseline_metric_id", value.baseline_metric_id),
            ("baseline_value", value.baseline_value),
            ("candidate_value", value.candidate_value),
            ("promotion_condition", value.promotion_condition),
            ("user_visible_gain_required", value.user_visible_gain_required),
            ("user_workflow", value.user_workflow),
        ]
        return rows, []

    if name == "NotebookHardwarePromotionEvaluation":
        rows = [
            ("packet", value.packet),
            ("stage", value.stage),
            ("promotion_candidate_count", len(value.promotion_candidates)),
            ("runtime_alignment_count", len(value.runtime_alignment)),
            ("schema_version", value.schema_version),
            ("version_tag", value.version_tag),
            ("asset_path", value.asset_path),
        ]
        sections = [
            ("exit_rule", value.exit_rule),
            ("promotion_candidates", value.promotion_candidates),
            ("runtime_alignment", value.runtime_alignment),
        ]
        return rows, sections

    if name == "NotebookFoundationPacket":
        rows = [
            ("packet", value.packet),
            ("stage", value.stage),
            ("version_semantics", value.version_semantics),
            ("frozen_object_count", len(value.frozen_objects)),
            ("public_capability_count", len(value.public_capabilities)),
            (
                "internal_validation_capability_count",
                len(value.internal_validation_capabilities),
            ),
            ("workflow_contract_count", len(value.workflows)),
            ("acceptance_gate_count", len(value.acceptance_gates)),
            ("diagnostic_count", len(value.diagnostics)),
        ]
        sections = [
            ("surface_packet", value.surface_packet),
            ("frozen_objects", value.frozen_objects),
            ("public_capabilities", value.public_capabilities),
            (
                "internal_validation_capabilities",
                value.internal_validation_capabilities,
            ),
            (
                "internal_validation_only_capabilities",
                value.internal_validation_only_capabilities,
            ),
            ("capability_contracts", value.capability_contracts),
            ("workflow_service_bindings", value.workflow_service_bindings),
            ("shared_foundation_alignment", value.shared_foundation_alignment),
            ("formal_objects", value.formal_objects),
            ("formal_asset_packs", value.formal_asset_packs),
            ("workflows", value.workflows),
            ("acceptance_gates", value.acceptance_gates),
            ("template_assets", value.template_assets),
            ("stage_deliverables", value.stage_deliverables),
            ("external_bridges", value.external_bridges),
            ("runtime_alignment", value.runtime_alignment),
            ("integration_targets", value.integration_targets),
            ("reference_profiles", value.reference_profiles),
            ("diagnostic_tags", value.diagnostic_tags),
            ("diagnostics", value.diagnostics),
        ]
        return rows, sections

    if name == "NotebookFoundationFreezeReadinessReport":
        rows = [
            ("report_id", value.report_id),
            ("packet", value.packet),
            ("current_stage", value.current_stage),
            ("foundation_ready", value.foundation_ready),
            ("native_runtime_pending", value.native_runtime_pending),
            ("public_capability_count", len(value.public_capabilities)),
            (
                "internal_validation_only_capability_count",
                len(value.internal_validation_only_capabilities),
            ),
            ("first_usable_blocker_count", len(value.first_usable_blockers)),
            ("asset_path", value.asset_path),
        ]
        sections = [
            ("public_capabilities", value.public_capabilities),
            (
                "internal_validation_only_capabilities",
                value.internal_validation_only_capabilities,
            ),
            ("first_usable_blockers", value.first_usable_blockers),
            (
                "ipynb_import_export_bridge_exit_condition",
                value.ipynb_import_export_bridge_exit_condition,
            ),
            ("reference_threshold_semantics", value.reference_threshold_semantics),
            ("diagnostics", value.diagnostics),
        ]
        return rows, sections

    if name == "NotebookShellWorkspaceBridge":
        workspace_payload = value.workspace_session_payload
        active_context_payload = value.active_context_payload
        recovery_snapshot_payload = value.crash_recovery_snapshot_payload
        notebook_binding = workspace_payload.get("notebook_binding") or {}
        notebook_focus = active_context_payload.get("notebook_focus") or {}
        notebook_recovery_state = recovery_snapshot_payload.get(
            "notebook_recovery_state"
        ) or {}
        result_entries = value.result_dock_payload.get("entries", ())
        open_documents = recovery_snapshot_payload.get("open_documents", ())
        rows = [
            ("sample_pack_id", value.sample_pack_id),
            ("session_id", value.session_id),
            ("workspace_session_id", workspace_payload.get("session_id")),
            (
                "active_cell_id",
                notebook_focus.get("active_cell_id")
                or notebook_binding.get("active_cell_id"),
            ),
            (
                "recovery_record_id",
                notebook_recovery_state.get("record_id")
                or notebook_focus.get("recovery_record_id")
                or notebook_binding.get("recovery_record_id"),
            ),
            ("result_dock_id", value.result_dock_payload.get("dock_id")),
            ("packet", value.packet),
            ("schema_version", value.schema_version),
            ("version_tag", value.version_tag),
            ("result_entry_count", len(result_entries)),
            ("open_document_count", len(open_documents)),
            ("diagnostic_count", len(value.diagnostics)),
            ("asset_path", value.asset_path),
        ]
        sections = [
            ("notebook_binding", notebook_binding),
            ("notebook_focus", notebook_focus),
            ("notebook_recovery_state", notebook_recovery_state),
            ("workspace_session_payload", workspace_payload),
            ("active_context_payload", active_context_payload),
            ("layout_payload", value.layout_payload),
            ("result_dock_payload", value.result_dock_payload),
            ("crash_recovery_snapshot_payload", recovery_snapshot_payload),
            ("diagnostics", value.diagnostics),
        ]
        return rows, sections

    if name == "NotebookWorkspaceEntry":
        rows = [
            ("entry_id", value.entry_id),
            ("packet", value.packet),
            ("workspace_entry", value.workspace_entry),
            ("scheduler_entry", value.scheduler_entry),
            ("project_entry", value.project_entry),
            ("regression_sample_count", len(value.regression_samples)),
            ("integration_target_count", len(value.integration_targets)),
            ("diagnostic_count", len(value.diagnostics)),
            ("schema_version", value.schema_version),
            ("version_tag", value.version_tag),
            ("asset_path", value.asset_path),
        ]
        sections = [
            ("foundation_packet", value.foundation_packet),
            ("regression_samples", value.regression_samples),
            ("hardware_promotion_evaluation", value.hardware_promotion_evaluation),
            ("integration_targets", value.integration_targets),
            ("diagnostics", value.diagnostics),
        ]
        return rows, sections

    if name == "NotebookWorkspaceBundle":
        rows = [
            ("sample_pack_id", value.workspace_bundle.sample_pack_id),
            ("workspace_entry", value.workspace_entry.workspace_entry),
            ("route_count", value.workspace_route_catalog.route_count),
            ("workflow_contract_count", len(value.workflow_contracts)),
            ("formal_object_count", len(value.formal_objects)),
            ("formal_asset_pack_count", len(value.formal_asset_packs)),
            ("acceptance_gate_count", len(value.acceptance_gates)),
            ("template_asset_count", len(value.template_assets)),
            ("stage_deliverable_count", len(value.stage_deliverables)),
            ("external_bridge_count", len(value.external_bridges)),
            ("asset_manifest_count", len(value.asset_manifest)),
        ]
        sections = [
            ("foundation_packet", value.foundation_packet),
            ("workspace_route_catalog", value.workspace_route_catalog),
            ("asset_manifest", value.asset_manifest),
            ("formal_objects", value.formal_objects),
            ("formal_asset_packs", value.formal_asset_packs),
            ("workflow_contracts", value.workflow_contracts),
            ("acceptance_gates", value.acceptance_gates),
            ("template_assets", value.template_assets),
            ("stage_deliverables", value.stage_deliverables),
            ("external_bridges", value.external_bridges),
            ("hardware_promotion_evaluation", value.hardware_promotion_evaluation),
            ("sample_validation", value.sample_validation),
            ("sample_acceptance", value.sample_acceptance),
            ("shell_workspace_bridge", value.shell_workspace_bridge),
            ("workspace_bundle", value.workspace_bundle),
        ]
        return rows, sections

    if name == "NotebookFoundationBundle":
        rows = [
            ("packet", value.packet),
            ("formal_object_count", len(value.formal_objects)),
            ("formal_asset_pack_count", len(value.formal_asset_packs)),
            ("workflow_contract_count", len(value.workflow_contracts)),
            ("acceptance_gate_count", len(value.acceptance_gates)),
            ("template_asset_count", len(value.template_assets)),
            ("stage_deliverable_count", len(value.stage_deliverables)),
            ("external_bridge_count", len(value.external_bridges)),
            ("regression_sample_count", len(value.regression_samples)),
            ("shell_workspace_bridge_count", len(value.shell_workspace_bridges)),
            ("asset_manifest_count", len(value.asset_manifest)),
            ("asset_path", value.asset_path),
        ]
        sections = [
            ("foundation_packet", value.foundation_packet),
            (
                "foundation_freeze_readiness_report",
                value.foundation_freeze_readiness_report,
            ),
            ("validation", value.validation),
            ("workspace_entry", value.workspace_entry),
            ("asset_manifest", value.asset_manifest),
            ("formal_objects", value.formal_objects),
            ("formal_asset_packs", value.formal_asset_packs),
            ("workflow_contracts", value.workflow_contracts),
            ("acceptance_gates", value.acceptance_gates),
            ("template_assets", value.template_assets),
            ("stage_deliverables", value.stage_deliverables),
            ("external_bridges", value.external_bridges),
            ("hardware_promotion_evaluation", value.hardware_promotion_evaluation),
            ("sample_acceptance", value.sample_acceptance),
            ("regression_samples", value.regression_samples),
            ("shell_workspace_bridges", value.shell_workspace_bridges),
        ]
        return rows, sections

    if name == "DiagnosticRecord":
        severity = getattr(value.severity, "value", value.severity)
        rows = [
            ("code", value.code),
            ("severity", severity),
            ("message", value.message),
        ]
        sections = [("context", value.context)]
        return rows, sections

    if name == "PythonSurfaceBackendPacket":
        rows = [
            ("surface", value.surface),
            ("selected_backend", value.selected_backend),
            ("fallback_backend", value.fallback_backend),
            ("native_library_loaded", value.native_library_loaded),
        ]
        sections = [
            ("available_backends", value.available_backends),
            ("operations", value.operations),
            ("diagnostics", value.diagnostics),
        ]
        return rows, sections

    return None


def _structured_rows_and_sections(value: Any) -> Tuple[List[Tuple[str, Any]], List[Tuple[str, Any]]]:
    summary = _notebook_summary(value)
    if summary is not None:
        return summary

    plain = _plain_export_value(value)
    if isinstance(plain, MappingABC):
        rows: List[Tuple[str, Any]] = []
        sections: List[Tuple[str, Any]] = []
        for key, item in plain.items():
            if _is_inline_scalar(item):
                rows.append((str(key), item))
            elif isinstance(item, list) and all(_is_inline_scalar(subitem) for subitem in item):
                rows.append((str(key), item))
            else:
                sections.append((str(key), item))
        return rows, sections

    return [], [("value", plain)]


def _html_inline(value: Any) -> str:
    plain = _plain_export_value(value)
    if isinstance(plain, list):
        text = _format_inline_sequence(plain)
    elif isinstance(plain, MappingABC):
        text = _format_inline_mapping(plain)
    else:
        text = _format_inline_scalar(plain)
    return html_module.escape(text)


def _structured_object_to_html(value: Any, *, title: Optional[str] = None) -> str:
    object_title = title or type(value).__name__
    rows, sections = _structured_rows_and_sections(value)
    parts = [
        '<div style="margin: 12px 0; border: 1px solid #d8dde6; '
        'border-radius: 8px; overflow: hidden; background: #fff;">',
        '<div style="padding: 10px 14px; background: #f5f7fa; '
        'font-weight: 600; color: #243447;">'
        f'{html_module.escape(object_title)}</div>',
    ]

    if rows:
        parts.append('<table style="width: 100%; border-collapse: collapse;">')
        for key, item in rows:
            parts.append(
                '<tr>'
                '<th style="padding: 8px 12px; width: 220px; text-align: left; '
                'vertical-align: top; border-bottom: 1px solid #eef2f7; '
                'color: #57606a; background: #fbfcfe;">'
                f'{html_module.escape(str(key))}</th>'
                '<td style="padding: 8px 12px; border-bottom: 1px solid #eef2f7;">'
                f'{_html_inline(item)}</td>'
                '</tr>'
            )
        parts.append('</table>')

    for key, item in sections:
        parts.append(
            '<div style="padding: 10px 14px 4px; font-size: 0.95em; '
            'font-weight: 600; color: #243447;">'
            f'{html_module.escape(str(key).replace("_", " ").title())}</div>'
        )
        parts.append('<div style="padding: 0 14px 12px;">')
        parts.append(_structured_to_html(item))
        parts.append('</div>')

    parts.append('</div>')
    return "".join(parts)


def _sequence_to_html(values: Union[List[Any], Tuple[Any, ...]]) -> str:
    items = list(values)
    if not items:
        return '<div style="color: #888;">[]</div>'

    shown = items[:_STRUCTURED_SEQUENCE_LIMIT]
    if all(_is_inline_scalar(item) for item in shown):
        text = _format_inline_sequence(items)
        return f'<div><code>{html_module.escape(text)}</code></div>'

    parts = ['<ol style="margin: 0; padding-left: 1.25rem;">']
    for item in shown:
        parts.append('<li style="margin: 8px 0;">')
        if _is_structured_object(item):
            parts.append(_structured_object_to_html(item))
        else:
            parts.append(_structured_to_html(item))
        parts.append('</li>')
    parts.append('</ol>')
    if len(items) > _STRUCTURED_SEQUENCE_LIMIT:
        parts.append(
            '<div style="color: #666; font-size: 0.9em;">'
            f'... {len(items) - _STRUCTURED_SEQUENCE_LIMIT} more item(s)</div>'
        )
    return "".join(parts)


def _mapping_to_html(mapping: MappingABC, *, title: Optional[str] = None) -> str:
    return _structured_object_to_html(dict(mapping), title=title or "Mapping")


def _structured_to_html(value: Any) -> str:
    if isinstance(value, np.ndarray):
        return _ndarray_to_html(value)

    if is_dataclass(value) or (hasattr(value, "to_dict") and callable(getattr(value, "to_dict"))):
        return _structured_object_to_html(value)

    plain = _plain_export_value(value)
    if isinstance(plain, MappingABC):
        return _mapping_to_html(plain)
    if isinstance(plain, list):
        return _sequence_to_html(plain)

    return f"<pre>{html_module.escape(str(plain))}</pre>"


def _markdown_inline(value: Any) -> str:
    plain = _plain_export_value(value)
    if isinstance(plain, list):
        return _format_inline_sequence(plain).replace("|", "\\|")
    if isinstance(plain, MappingABC):
        return _format_inline_mapping(plain).replace("|", "\\|")
    return _format_inline_scalar(plain).replace("|", "\\|")


def _summary_line(value: Any) -> str:
    name = type(value).__name__
    if name == "NotebookFormalObject":
        return f"{value.object_id} -> {value.asset_path}"
    if name == "NotebookFormalAssetPack":
        return f"{value.pack_id} ({len(value.included_objects)} objects)"
    if name == "NotebookWorkflowContract":
        return f"{value.workflow_id} ({len(value.required_objects)} required)"
    if name == "NotebookCapabilityContract":
        return f"{value.capability_id} [{getattr(value.commitment, 'value', value.commitment)}]"
    if name == "NotebookWorkflowServiceBinding":
        return f"{value.workflow_id} ({len(value.entrypoints)} entrypoints)"
    if name == "NotebookSharedFoundationAlignment":
        return "runtime, diagnostics, memory, array, numeric alignment"
    if name == "NotebookAcceptanceGate":
        return (
            f"{value.gate_id}: {value.metric_id} "
            f"{value.comparator} {value.threshold:g} {value.unit}"
        )
    if name == "NotebookTemplateAsset":
        return f"{value.template_id} -> {value.asset_path}"
    if name == "NotebookStageDeliverable":
        return f"{value.deliverable_id} [{getattr(value.stage, 'value', value.stage)}]"
    if name == "NotebookExternalBridge":
        return f"{value.bridge_id} ({value.upstream})"
    if name == "NotebookHardwarePromotionCandidate":
        return f"{value.lane}: {value.baseline_value:g} -> {value.candidate_value:g}"
    if name == "NotebookHardwarePromotionEvaluation":
        return f"{value.packet} ({len(value.promotion_candidates)} candidates)"
    if name == "NotebookFoundationPacket":
        return f"{value.packet} [{getattr(value.stage, 'value', value.stage)}]"
    if name == "NotebookFoundationFreezeReadinessReport":
        return f"{value.report_id}: {'ready' if value.foundation_ready else 'blocked'}"
    if name == "NotebookSessionObject":
        return f"{value.session_id} ({Path(value.notebook_path).name})"
    if name == "NotebookCellExecutionTrace":
        return f"{value.cell_id} #{value.execution_index} [{value.runtime_status}] {value.duration_ms:.3f} ms"
    if name == "NotebookVariableSnapshot":
        shape = "x".join(str(dim) for dim in value.shape) if value.shape else "scalar"
        return f"{value.variable_name} ({value.dtype}, {shape})"
    if name == "NotebookRecoveryRecord":
        return f"{value.record_id} [{value.trigger}]"
    if name == "NotebookUsabilityInteractionRegressionSamplePack":
        return f"{value.sample_pack_id}: {value.scenario}"
    if name == "NotebookValidationReport":
        return f"{value.validation_id}: {'valid' if value.valid else 'invalid'}"
    if name == "NotebookShellWorkspaceBridge":
        return f"{value.sample_pack_id} bridge"
    if name == "NotebookWorkspaceEntry":
        return f"{value.entry_id} ({len(value.regression_samples)} samples)"
    if name == "NotebookWorkspaceBundle":
        return f"{value.workspace_bundle.sample_pack_id} workspace bundle"
    if name == "NotebookFoundationBundle":
        return f"{value.packet} ({len(value.regression_samples)} samples)"
    if name == "DiagnosticRecord":
        severity = getattr(value.severity, "value", value.severity)
        return f"{value.code} [{severity}] {value.message}"
    return _markdown_inline(value)


def _structured_object_to_markdown(value: Any, *, heading_level: int = 3, title: Optional[str] = None) -> str:
    object_title = title or type(value).__name__
    rows, sections = _structured_rows_and_sections(value)
    heading = "#" * min(max(heading_level, 1), 6)
    lines = [f"{heading} {object_title}", ""]

    if rows:
        lines.append("| Field | Value |")
        lines.append("| --- | --- |")
        for key, item in rows:
            lines.append(f"| {key} | {_markdown_inline(item)} |")

    for key, item in sections:
        lines.append("")
        lines.append(f"{'#' * min(heading_level + 1, 6)} {str(key).replace('_', ' ').title()}")
        lines.append("")
        lines.append(_structured_to_markdown(item, heading_level=heading_level + 2))

    return "\n".join(lines)


def _sequence_to_markdown(values: Union[List[Any], Tuple[Any, ...]], *, heading_level: int = 3) -> str:
    items = list(values)
    if not items:
        return "[]"
    if all(_is_inline_scalar(item) for item in items[:_STRUCTURED_SEQUENCE_LIMIT]):
        return ", ".join(_markdown_inline(item) for item in items[:_STRUCTURED_SEQUENCE_LIMIT]) + (
            f", ... ({len(items) - _STRUCTURED_SEQUENCE_LIMIT} more)"
            if len(items) > _STRUCTURED_SEQUENCE_LIMIT
            else ""
        )

    lines: List[str] = []
    for item in items[:_STRUCTURED_SEQUENCE_LIMIT]:
        lines.append(f"- {_summary_line(item)}")
    if len(items) > _STRUCTURED_SEQUENCE_LIMIT:
        lines.append(f"- ... ({len(items) - _STRUCTURED_SEQUENCE_LIMIT} more)")
    return "\n".join(lines)


def _mapping_to_markdown(mapping: MappingABC, *, heading_level: int = 3, title: Optional[str] = None) -> str:
    return _structured_object_to_markdown(dict(mapping), heading_level=heading_level, title=title or "Mapping")


def _structured_to_markdown(value: Any, *, heading_level: int = 3) -> str:
    if isinstance(value, np.ndarray):
        return _ndarray_to_markdown(value)

    if is_dataclass(value) or (hasattr(value, "to_dict") and callable(getattr(value, "to_dict"))):
        return _structured_object_to_markdown(value, heading_level=heading_level)

    plain = _plain_export_value(value)
    if isinstance(plain, MappingABC):
        return _mapping_to_markdown(plain, heading_level=heading_level)
    if isinstance(plain, list):
        return _sequence_to_markdown(plain, heading_level=heading_level)

    return f"`{_markdown_inline(plain)}`"


def _structured_to_latex(value: Any) -> str:
    plain = _plain_export_value(value)
    payload = json.dumps(plain, indent=2, sort_keys=True, ensure_ascii=False)
    return "\\begin{verbatim}\n" + payload + "\n\\end{verbatim}"


# ===================================================================
# to_latex - Convert objects to LaTeX strings
# ===================================================================

def to_latex(obj: Any, **kwargs) -> str:
    """
    Convert a HaLa object to a LaTeX string.

    Supports: numpy arrays, matrices, polynomials, transfer functions,
    and any type with a registered converter.
    """
    # Check registered converters first
    for type_class, converter in _LATEX_CONVERTERS.items():
        if isinstance(obj, type_class):
            return converter(obj, **kwargs)

    # numpy array -> matrix
    if isinstance(obj, np.ndarray):
        return _ndarray_to_latex(obj, **kwargs)

    if _is_structured_object(obj):
        return _structured_to_latex(obj)

    # Try sympy
    try:
        import sympy as sp
        if isinstance(obj, sp.Basic):
            return sp.latex(obj)
    except ImportError:
        pass

    # Check for _repr_latex_ method
    if hasattr(obj, '_repr_latex_'):
        return obj._repr_latex_()

    # Check for to_latex method
    if hasattr(obj, 'to_latex'):
        return obj.to_latex()

    # Fallback: string representation
    return str(obj)


def _ndarray_to_latex(arr: np.ndarray, fmt: str = ".4g",
                      env: str = "bmatrix", **kwargs) -> str:
    """Convert numpy array to LaTeX matrix."""
    arr, summary = _prepare_ndarray_table(arr, row_vector=False)
    if arr is None:
        return rf"\texttt{{{_latex_escape_text(summary or 'ndarray')}}}"

    rows, cols = arr.shape
    lines = [f"\\begin{{{env}}}"]
    for i in range(rows):
        row_strs = []
        for j in range(cols):
            val = arr[i, j]
            if isinstance(val, (complex, np.complexfloating)):
                re, im = val.real, val.imag
                if abs(im) < 1e-14:
                    row_strs.append(f"{re:{fmt}}")
                elif abs(re) < 1e-14:
                    row_strs.append(f"{im:{fmt}}i")
                else:
                    row_strs.append(f"{re:{fmt}} + {im:{fmt}}i")
            elif isinstance(val, (int, np.integer)):
                row_strs.append(str(int(val)))
            else:
                row_strs.append(f"{val:{fmt}}")
        line = " & ".join(row_strs)
        if i < rows - 1:
            line += " \\\\"
        lines.append(line)
    lines.append(f"\\end{{{env}}}")
    return "\n".join(lines)


def polynomial_to_latex(coeffs: np.ndarray, var: str = "x") -> str:
    """Convert polynomial coefficients to LaTeX (highest degree first)."""
    n = len(coeffs) - 1
    terms = []
    for i, c in enumerate(coeffs):
        power = n - i
        if abs(c) < 1e-14:
            continue
        if power == 0:
            terms.append(f"{c:.4g}")
        elif power == 1:
            if abs(c - 1.0) < 1e-14:
                terms.append(var)
            elif abs(c + 1.0) < 1e-14:
                terms.append(f"-{var}")
            else:
                terms.append(f"{c:.4g}{var}")
        else:
            if abs(c - 1.0) < 1e-14:
                terms.append(f"{var}^{{{power}}}")
            elif abs(c + 1.0) < 1e-14:
                terms.append(f"-{var}^{{{power}}}")
            else:
                terms.append(f"{c:.4g}{var}^{{{power}}}")

    if not terms:
        return "0"

    result = terms[0]
    for t in terms[1:]:
        if t.startswith('-'):
            result += f" - {t[1:]}"
        else:
            result += f" + {t}"
    return result


def transfer_function_to_latex(num: np.ndarray, den: np.ndarray,
                                var: str = "s") -> str:
    """Convert transfer function to LaTeX fraction."""
    num_latex = polynomial_to_latex(num, var)
    den_latex = polynomial_to_latex(den, var)
    return f"\\frac{{{num_latex}}}{{{den_latex}}}"


# ===================================================================
# to_html - Convert objects to HTML
# ===================================================================

def to_html(obj: Any, **kwargs) -> str:
    """Convert a HaLa object to HTML representation."""
    for type_class, converter in _HTML_CONVERTERS.items():
        if isinstance(obj, type_class):
            return converter(obj, **kwargs)

    if isinstance(obj, np.ndarray):
        return _ndarray_to_html(obj, **kwargs)

    if _is_structured_object(obj):
        return _structured_to_html(obj)

    if hasattr(obj, '_repr_html_'):
        return obj._repr_html_()

    return f"<pre>{html_module.escape(str(obj))}</pre>"


def _ndarray_to_html(arr: np.ndarray, fmt: str = ".4g",
                     max_rows: int = 20, max_cols: int = 10, **kwargs) -> str:
    """Convert numpy array to HTML table."""
    original = arr
    arr, _ = _prepare_ndarray_table(arr, row_vector=True)
    if arr is None:
        return f"<pre>{html_module.escape(_ndarray_summary_text(original))}</pre>"

    rows, cols = arr.shape
    show_rows = min(rows, max_rows)
    show_cols = min(cols, max_cols)
    truncated_column_cell = '<td style="padding: 3px 8px;">...</td>'
    truncated_row = (
        '<tr><td colspan="100%" style="text-align: center; padding: 3px;">...</td></tr>'
    )

    html = '<table style="border-collapse: collapse; font-family: monospace;">'
    for i in range(show_rows):
        html += '<tr>'
        for j in range(show_cols):
            val = arr[i, j]
            if isinstance(val, (int, np.integer)):
                cell = str(int(val))
            elif isinstance(val, (float, np.floating)):
                cell = f"{val:{fmt}}"
            else:
                cell = str(val)
            html += (f'<td style="padding: 3px 8px; text-align: right; '
                     f'border: 1px solid #ddd;">{html_module.escape(cell)}</td>')
        if cols > show_cols:
            html += truncated_column_cell
        html += '</tr>'

    if rows > show_rows:
        html += truncated_row

    html += '</table>'
    html += f'<span style="color: #888; font-size: 0.8em;">Shape: {rows}x{cols}</span>'
    return html


# ===================================================================
# to_markdown - Convert objects to Markdown
# ===================================================================

def to_markdown(obj: Any, **kwargs) -> str:
    """Convert a HaLa object to Markdown representation."""
    for type_class, converter in _MARKDOWN_CONVERTERS.items():
        if isinstance(obj, type_class):
            return converter(obj, **kwargs)

    if isinstance(obj, np.ndarray):
        return _ndarray_to_markdown(obj, **kwargs)

    if _is_structured_object(obj):
        return _structured_to_markdown(obj)

    if hasattr(obj, 'to_markdown'):
        return obj.to_markdown()

    return f"```\n{str(obj)}\n```"


def _ndarray_to_markdown(arr: np.ndarray, fmt: str = ".4g",
                         max_rows: int = 20, max_cols: int = 10, **kwargs) -> str:
    """Convert numpy array to Markdown table."""
    original = arr
    arr, summary = _prepare_ndarray_table(arr, row_vector=True)
    if arr is None:
        return f"```\n{_ndarray_summary_text(original)}\n```"

    rows, cols = arr.shape
    show_cols = min(cols, max_cols)
    lines = []

    # Header
    header = "| " + " | ".join(f"Col {j}" for j in range(show_cols)) + " |"
    sep = "| " + " | ".join("---:" for _ in range(show_cols)) + " |"
    if cols > show_cols:
        header = header[:-2] + " | ... |"
        sep = sep[:-2] + " | --- |"
    lines.append(header)
    lines.append(sep)

    for i in range(min(rows, max_rows)):
        row_strs = []
        for j in range(show_cols):
            val = arr[i, j]
            if isinstance(val, (int, np.integer)):
                row_strs.append(str(int(val)))
            else:
                row_strs.append(f"{val:{fmt}}")
        if cols > show_cols:
            row_strs.append("...")
        lines.append("| " + " | ".join(row_strs) + " |")

    if rows > max_rows:
        row_strs = [f"... ({rows - max_rows} more rows)"] + [""] * (show_cols - 1)
        if cols > show_cols:
            row_strs.append("")
        lines.append("| " + " | ".join(row_strs) + " |")

    return "\n".join(lines)


# ===================================================================
# ExportManager - Centralized export registry
# ===================================================================

class ExportManager:
    """Centralized manager for type-specific export functions."""

    def __init__(self):
        self._latex: Dict[Type, Callable] = {}
        self._html: Dict[Type, Callable] = {}
        self._markdown: Dict[Type, Callable] = {}

    def register_type(self, type_class: Type,
                      latex_func: Optional[Callable] = None,
                      html_func: Optional[Callable] = None,
                      markdown_func: Optional[Callable] = None):
        if latex_func:
            self._latex[type_class] = latex_func
        if html_func:
            self._html[type_class] = html_func
        if markdown_func:
            self._markdown[type_class] = markdown_func

    def export(self, obj: Any, format: str = 'latex', **kwargs) -> str:
        registry = {'latex': self._latex, 'html': self._html,
                     'markdown': self._markdown}
        converters = registry.get(format, {})
        for type_class, converter in converters.items():
            if isinstance(obj, type_class):
                return converter(obj, **kwargs)

        if format == 'latex':
            return to_latex(obj, **kwargs)
        elif format == 'html':
            return to_html(obj, **kwargs)
        elif format == 'markdown':
            return to_markdown(obj, **kwargs)
        return str(obj)


# Global export manager
_export_manager = ExportManager()


# ===================================================================
# ReportBuilder - Build structured reports
# ===================================================================


def _report_table_cell_text(value: Any) -> str:
    plain = _plain_export_value(value)
    if isinstance(plain, list):
        text = _format_inline_sequence(plain)
    elif isinstance(plain, MappingABC):
        text = _format_inline_mapping(plain)
    else:
        text = _format_inline_scalar(plain)
    return text.replace("\r", " ").replace("\n", " ")


def _normalize_report_table(data: Any, headers: Optional[List[str]] = None) -> Tuple[List[str], List[List[str]]]:
    if isinstance(data, np.ndarray):
        data = data.tolist()

    if isinstance(data, (list, tuple)):
        raw_rows = []
        for row in data:
            if isinstance(row, np.ndarray):
                row = row.tolist()
            if isinstance(row, (list, tuple)):
                raw_rows.append(list(row))
            else:
                raw_rows.append([row])
    else:
        raw_rows = [[data]]

    col_count = max((len(row) for row in raw_rows), default=0)
    if headers:
        col_count = max(col_count, len(headers))

    normalized_headers = list(headers or [])
    if normalized_headers and len(normalized_headers) < col_count:
        normalized_headers.extend(f"Col {index}" for index in range(len(normalized_headers), col_count))
    elif not normalized_headers and col_count > 0:
        normalized_headers = [f"Col {index}" for index in range(col_count)]

    normalized_rows: List[List[str]] = []
    for row in raw_rows:
        padded = list(row) + [""] * (col_count - len(row))
        normalized_rows.append([_report_table_cell_text(cell) for cell in padded])

    return normalized_headers, normalized_rows

class ReportBuilder:
    """
    Build structured reports combining text, equations, figures, and tables.

    Supports export to HTML, Markdown, and LaTeX formats.
    """

    def __init__(self, title: str = "HaLa Report", author: str = ""):
        self.title = title
        self.author = author
        self._sections: List[Dict] = []
        self._current_section: Optional[str] = None
        self._elements: List[Dict] = []

    def add_section(self, title: str):
        """Add a new section."""
        self._sections.append({
            'title': title,
            'elements': []
        })
        self._current_section = title

    def _get_current_elements(self) -> List[Dict]:
        if self._sections:
            return self._sections[-1]['elements']
        return self._elements

    def add_text(self, text: str):
        """Add a text paragraph."""
        self._get_current_elements().append({'type': 'text', 'content': text})

    def add_equation(self, expr: Any, label: Optional[str] = None):
        """Add a mathematical equation."""
        latex_str = to_latex(expr)
        self._get_current_elements().append({
            'type': 'equation', 'latex': latex_str, 'label': label
        })

    def add_figure(self, fig: Any, caption: Optional[str] = None,
                   filename: Optional[str] = None):
        """Add a matplotlib figure."""
        self._get_current_elements().append({
            'type': 'figure', 'fig': fig, 'caption': caption,
            'filename': filename
        })

    def add_table(self, data: Any, headers: Optional[List[str]] = None,
                  caption: Optional[str] = None):
        """Add a data table."""
        if isinstance(data, np.ndarray):
            data = data.tolist()
        self._get_current_elements().append({
            'type': 'table', 'data': data, 'headers': headers,
            'caption': caption
        })

    def add_code(self, code: str, language: str = 'python'):
        """Add a code block."""
        self._get_current_elements().append({
            'type': 'code', 'code': code, 'language': language
        })

    def to_markdown(self) -> str:
        """Generate a complete Markdown report."""
        parts = [f"# {self.title}", ""]

        if self.author:
            parts.append(f"_Author: {self.author}_")
            parts.append("")

        timestamp = time.strftime("%Y-%m-%d %H:%M")
        parts.append(f"_Generated: {timestamp}_")
        parts.append("")

        if self._sections:
            for section in self._sections:
                parts.append(f"## {section['title']}")
                parts.append("")
                for elem in section['elements']:
                    parts.append(self._element_to_markdown(elem))
                    parts.append("")
        else:
            for elem in self._elements:
                parts.append(self._element_to_markdown(elem))
                parts.append("")

        return "\n".join(parts).rstrip() + "\n"

    def to_html(self) -> str:
        """Generate a complete HTML report."""
        parts = [
            '<!DOCTYPE html>',
            '<html><head>',
            '<meta charset="utf-8">',
            f'<title>{html_module.escape(self.title)}</title>',
            '<style>',
            'body { font-family: Georgia, serif; max-width: 800px; '
            'margin: 40px auto; padding: 0 20px; line-height: 1.6; }',
            'h1 { border-bottom: 2px solid #333; padding-bottom: 10px; }',
            'h2 { color: #444; margin-top: 30px; }',
            'table { border-collapse: collapse; margin: 15px 0; }',
            'th, td { padding: 6px 12px; border: 1px solid #ddd; text-align: right; }',
            'th { background: #f5f5f5; }',
            'pre { background: #f8f8f8; padding: 12px; border-radius: 4px; '
            'overflow-x: auto; }',
            '.equation { text-align: center; margin: 15px 0; font-size: 1.1em; }',
            '.caption { text-align: center; color: #666; font-style: italic; '
            'margin: 5px 0 15px; }',
            '</style>',
            '<script src="https://polyfill.io/v3/polyfill.min.js?features=es6"></script>',
            '<script id="MathJax-script" async '
            'src="https://cdn.jsdelivr.net/npm/mathjax@3/es5/tex-mml-chtml.js"></script>',
            '</head><body>',
            f'<h1>{html_module.escape(self.title)}</h1>',
        ]

        if self.author:
            parts.append(f'<p style="color: #666;">{html_module.escape(self.author)}</p>')

        timestamp = time.strftime("%Y-%m-%d %H:%M")
        parts.append(f'<p style="color: #999; font-size: 0.9em;">{timestamp}</p>')

        # Render sections
        if self._sections:
            for section in self._sections:
                parts.append(f'<h2>{html_module.escape(section["title"])}</h2>')
                for elem in section['elements']:
                    parts.append(self._element_to_html(elem))
        else:
            for elem in self._elements:
                parts.append(self._element_to_html(elem))

        parts.extend(['</body>', '</html>'])
        return '\n'.join(parts)

    def _element_to_html(self, elem: Dict) -> str:
        etype = elem['type']

        if etype == 'text':
            return f'<p>{html_module.escape(elem["content"])}</p>'

        elif etype == 'equation':
            latex = elem['latex']
            label = elem.get('label', '')
            label_html = f' <span style="color: #888;">({label})</span>' if label else ''
            return f'<div class="equation">\\[{latex}\\]{label_html}</div>'

        elif etype == 'table':
            data = elem['data']
            headers = elem.get('headers')
            caption = elem.get('caption')
            headers, rows = _normalize_report_table(data, headers)
            html = '<table>'
            if headers:
                html += '<tr>' + ''.join(f'<th>{html_module.escape(header)}</th>' for header in headers) + '</tr>'
            for row in rows:
                html += '<tr>'
                for val in row:
                    html += f'<td>{html_module.escape(val)}</td>'
                html += '</tr>'
            html += '</table>'
            if caption:
                html += f'<div class="caption">{html_module.escape(caption)}</div>'
            return html

        elif etype == 'code':
            escaped = html_module.escape(elem['code'])
            return f'<pre><code class="language-{elem["language"]}">{escaped}</code></pre>'

        elif etype == 'figure':
            caption = elem.get('caption', '')
            cap_html = f'<div class="caption">{html_module.escape(caption)}</div>' if caption else ''
            return f'<div style="text-align: center;">[Figure]{cap_html}</div>'

        return ''

    def _element_to_markdown(self, elem: Dict) -> str:
        etype = elem['type']

        if etype == 'text':
            return elem['content']

        elif etype == 'equation':
            latex = elem['latex']
            label = elem.get('label')
            if label:
                return f"**Equation ({label})**\n\n$$\n{latex}\n$$"
            return f"$$\n{latex}\n$$"

        elif etype == 'table':
            headers, rows = _normalize_report_table(elem['data'], elem.get('headers'))
            caption = elem.get('caption')
            if not headers and not rows:
                return f"*{caption}*" if caption else ""

            lines: List[str] = []
            if headers:
                lines.append("| " + " | ".join(header.replace("|", "\\|") for header in headers) + " |")
                lines.append("| " + " | ".join("---" for _ in headers) + " |")
            for row in rows:
                lines.append("| " + " | ".join(value.replace("|", "\\|") for value in row) + " |")
            if caption:
                lines.extend(("", f"*{caption}*"))
            return "\n".join(lines)

        elif etype == 'code':
            language = elem.get('language', '')
            return f"```{language}\n{elem['code']}\n```"

        elif etype == 'figure':
            caption = elem.get('caption', '')
            filename = elem.get('filename')
            if filename:
                alt = caption or "Figure"
                return f"![{alt}]({filename})"
            if caption:
                return f"[Figure available in HTML/LaTeX output]\n\n*{caption}*"
            return "[Figure available in HTML/LaTeX output]"

        return ''

    def to_latex(self) -> str:
        """Generate a LaTeX document."""
        parts = [
            '\\documentclass[11pt]{article}',
            '\\usepackage[utf8]{inputenc}',
            '\\usepackage{amsmath, amssymb}',
            '\\usepackage{graphicx}',
            '\\usepackage{booktabs}',
            '\\usepackage{listings}',
            '\\usepackage[margin=1in]{geometry}',
            '',
            f'\\title{{{_latex_escape_text(self.title)}}}',
            f'\\author{{{_latex_escape_text(self.author)}}}' if self.author else '',
            '\\date{\\today}',
            '',
            '\\begin{document}',
            '\\maketitle',
            '',
        ]

        if self._sections:
            for section in self._sections:
                parts.append(f'\\section{{{_latex_escape_text(section["title"])}}}')
                for elem in section['elements']:
                    parts.append(self._element_to_latex(elem))
                parts.append('')
        else:
            for elem in self._elements:
                parts.append(self._element_to_latex(elem))

        parts.append('\\end{document}')
        return '\n'.join(parts)

    def _element_to_latex(self, elem: Dict) -> str:
        etype = elem['type']

        if etype == 'text':
            return _latex_escape_text(elem['content']) + '\n'

        elif etype == 'equation':
            latex = elem['latex']
            label = elem.get('label')
            if label:
                return f'\\begin{{equation}}\\label{{eq:{label}}}\n{latex}\n\\end{{equation}}'
            return f'\\[\n{latex}\n\\]'

        elif etype == 'table':
            headers, rows = _normalize_report_table(elem['data'], elem.get('headers'))
            caption = elem.get('caption')
            if not rows and not headers:
                return ''
            n_cols = len(headers) if headers else len(rows[0])
            col_spec = 'r' * n_cols

            lines = ['\\begin{table}[h]', '\\centering',
                      f'\\begin{{tabular}}{{{col_spec}}}', '\\toprule']
            if headers:
                lines.append(' & '.join(_latex_escape_text(str(h)) for h in headers) + ' \\\\')
                lines.append('\\midrule')
            for row in rows:
                lines.append(' & '.join(_latex_escape_text(val) for val in row) + ' \\\\')
            lines.append('\\bottomrule')
            lines.append('\\end{tabular}')
            if caption:
                lines.append(f'\\caption{{{_latex_escape_text(caption)}}}')
            lines.append('\\end{table}')
            return '\n'.join(lines)

        elif etype == 'code':
            return (f'\\begin{{lstlisting}}[language={elem["language"]}]\n'
                    f'{elem["code"]}\n\\end{{lstlisting}}')

        elif etype == 'figure':
            caption = elem.get('caption', '')
            filename = elem.get('filename', 'figure.pdf')
            return (f'\\begin{{figure}}[h]\n\\centering\n'
                    f'\\includegraphics[width=0.8\\textwidth]{{{filename}}}\n'
                    f'\\caption{{{_latex_escape_text(caption)}}}\n\\end{{figure}}')

        return ''

    def save(self, filepath: Union[str, Path]):
        """Save report to file. Format determined by extension."""
        path = Path(filepath)
        suffix = path.suffix.lower()
        if suffix in {'.html', '.htm'}:
            content = self.to_html()
        elif suffix == '.md':
            content = self.to_markdown()
        elif suffix == '.tex':
            content = self.to_latex()
        else:
            content = self.to_html()

        with open(path, 'w', encoding='utf-8') as f:
            f.write(content)
