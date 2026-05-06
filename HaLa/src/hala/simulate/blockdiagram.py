"""HaLa block-diagram modeling contracts and execution engine."""

from __future__ import annotations

import json
import time
from dataclasses import dataclass, field, fields, is_dataclass, replace
from pathlib import Path
from typing import Any, Callable, Dict, Iterable, List, Mapping, Optional, Set, Tuple

import numpy as np

from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
from hala.core.results import merge_diagnostics
from hala.simulate.core import Block, SimulationResult


BLOCK_DIAGRAM_OBJECT_VERSION = "HALA_BLOCK_DIAGRAM_OBJECT_V1"
CONNECTION_TOPOLOGY_VERSION = "HALA_CONNECTION_TOPOLOGY_TABLE_V1"
LAYOUT_RECORD_VERSION = "HALA_LAYOUT_RECORD_V1"
SEMANTIC_CARD_VERSION = "HALA_SEMANTIC_CARD_V1"
BLOCK_DIAGRAM_PACKAGE_VERSION = "HALA_BLOCK_DIAGRAM_PACKAGE_V1"
ACCEPTANCE_REPORT_VERSION = "HALA_BLOCK_DIAGRAM_ACCEPTANCE_V1"
BLOCK_DIAGRAM_SCHEMA_VERSION = "hala.simulate.blockdiagram.object.v1"
BLOCK_DIAGRAM_FOUNDATION_STAGE = "foundation_freeze"
BLOCK_DIAGRAM_WORKSPACE_ENTRY = "hala.workspace.blockdiagram"
BLOCK_DIAGRAM_SCHEDULER_ENTRY = "hala.scheduler.blockdiagram"
BLOCK_DIAGRAM_PROJECT_ENTRY = "hala.project.blockdiagram"
BLOCK_DIAGRAM_RESULT_PACKAGE = "model_and_simulation_result_object_package"
BLOCK_DIAGRAM_CACHE_PACKAGE = "component_and_solver_cache_package"
BLOCK_DIAGRAM_REGRESSION_PACKAGE = "industry_model_and_regression_sample_package"
BLOCK_DIAGRAM_PARAMETER_SCHEMA_VERSION = "hala.simulate.blockdiagram.parameters.v1"

REQUIRED_WORKFLOWS = (
    "model_object_modeling_and_system_boundary_confirmation",
    "asset_loading_and_component_configuration",
    "solver_strategy_and_experiment_configuration",
)
DEFAULT_ASSET_PATHS = (
    BLOCK_DIAGRAM_RESULT_PACKAGE,
    BLOCK_DIAGRAM_CACHE_PACKAGE,
    BLOCK_DIAGRAM_REGRESSION_PACKAGE,
)
DEFAULT_INTEGRATION_TARGETS = (
    "unified_desktop_shell_workspace",
    "unified_task_scheduler",
    "unified_project_engineering_space",
)
DEFAULT_REFERENCE_SYSTEMS = (
    "Simulink_workflow_reference",
    "OpenModelica_capability_threshold_reference",
    "Modelica_result_interpretation_reference",
)
REQUIRED_SEMANTIC_NOTES = (
    "aligned with hala_runtime error and diagnostic semantics",
    "aligned with hala_memory pool-backed object and cache allocation",
    "aligned with hala_container dense and sparse descriptor payloads",
    "aligned with shared numeric special-function core",
    "aligned with frozen parameter schema and boundary role semantics",
)
BLOCK_PARAMETER_METADATA_FIELDS = frozenset(
    {
        "block_kind",
        "boundary_role",
        "display_name",
        "parameter_schema_version",
        "parameter_units",
    }
)
VALID_BLOCK_BOUNDARY_ROLES = frozenset({"input", "output", "internal"})
FREEZE_CONTRACT_DIAGNOSTIC_CODES = frozenset(
    {
        "HALA_FREEZE_PACKAGE_VERSION_MISMATCH",
        "HALA_FREEZE_OBJECT_VERSION_MISMATCH",
        "HALA_FREEZE_SCHEMA_VERSION_MISMATCH",
        "HALA_FREEZE_DIAGRAM_NAME_MISMATCH",
        "HALA_FREEZE_WORKSPACE_ENTRY_MISMATCH",
        "HALA_FREEZE_SCHEDULER_ENTRY_MISMATCH",
        "HALA_FREEZE_PROJECT_ENTRY_MISMATCH",
        "HALA_FREEZE_PARAMETER_SCHEMA_MISMATCH",
        "HALA_FREEZE_BOUNDARY_INPUT_MISMATCH",
        "HALA_FREEZE_BOUNDARY_OUTPUT_MISMATCH",
        "HALA_FREEZE_ENTRY_BLOCKS_MISMATCH",
        "HALA_FREEZE_EXIT_BLOCKS_MISMATCH",
        "HALA_FREEZE_FAN_IN_MISMATCH",
        "HALA_FREEZE_FAN_OUT_MISMATCH",
        "HALA_FREEZE_LAYOUT_NODE_MISMATCH",
        "HALA_FREEZE_LAYOUT_WIRE_MISMATCH",
        "HALA_FREEZE_BOUNDARY_ROLE_INVALID",
        "HALA_FREEZE_BOUNDARY_ROLE_MISMATCH",
        "HALA_FREEZE_SEMANTIC_BOUNDARY_INPUT_MISMATCH",
        "HALA_FREEZE_SEMANTIC_BOUNDARY_OUTPUT_MISMATCH",
    }
)
ENTRY_BINDING_DIAGNOSTIC_FIELD_MAP = {
    "HALA_FREEZE_WORKSPACE_ENTRY_MISMATCH": "workspace_entry",
    "HALA_FREEZE_SCHEDULER_ENTRY_MISMATCH": "scheduler_entry",
    "HALA_FREEZE_PROJECT_ENTRY_MISMATCH": "project_entry",
}


def _plain_value(value: Any) -> Any:
    if isinstance(value, np.generic):
        return value.item()
    if isinstance(value, np.ndarray):
        return value.tolist()
    if isinstance(value, Path):
        return str(value)
    if isinstance(value, Mapping):
        return {str(key): _plain_value(val) for key, val in value.items()}
    if isinstance(value, (tuple, list)):
        return [_plain_value(item) for item in value]
    if is_dataclass(value):
        if hasattr(value, "to_dict"):
            return value.to_dict()
        return {info.name: _plain_value(getattr(value, info.name)) for info in fields(value)}
    return value


def _tuple_of_strings(values: Iterable[str]) -> Tuple[str, ...]:
    return tuple(str(value) for value in values)


def _diag(code: str, severity: DiagnosticSeverity, message: str, **context: Any) -> DiagnosticRecord:
    return DiagnosticRecord(
        code=code,
        severity=severity,
        message=message,
        context={key: _plain_value(value) for key, value in context.items()},
    )


def _diag_from_dict(payload: Mapping[str, Any]) -> DiagnosticRecord:
    return DiagnosticRecord(
        code=str(payload["code"]),
        severity=DiagnosticSeverity(str(payload["severity"])),
        message=str(payload["message"]),
        context=dict(payload.get("context", {})),
    )


def _diagnostics_from_payload(items: Iterable[Mapping[str, Any]]) -> Tuple[DiagnosticRecord, ...]:
    return tuple(_diag_from_dict(item) for item in items)


def _safe_ratio(numerator: float, denominator: float) -> float:
    if denominator <= 0.0:
        return 0.0
    return float(numerator / denominator)


def _ordered_unique(values: Iterable[str]) -> Tuple[str, ...]:
    seen: Set[str] = set()
    ordered: List[str] = []
    for value in values:
        text = str(value)
        if text not in seen:
            seen.add(text)
            ordered.append(text)
    return tuple(ordered)


def _duplicate_entries(values: Iterable[str]) -> Tuple[str, ...]:
    seen: Set[str] = set()
    duplicates: List[str] = []
    for value in values:
        text = str(value)
        if text in seen:
            if text not in duplicates:
                duplicates.append(text)
            continue
        seen.add(text)
    return tuple(duplicates)


def _semantic_card_duplicate_formal_declarations(
    card: "SemanticCard",
) -> Dict[str, Tuple[str, ...]]:
    duplicates: Dict[str, Tuple[str, ...]] = {}
    for field_name in (
        "public_capabilities",
        "internal_validation_capabilities",
        "notes",
        "workflow_bindings",
        "integration_targets",
        "asset_paths",
        "reference_systems",
        "promotion_path",
        "solver_profiles",
        "boundary_inputs",
        "boundary_outputs",
    ):
        repeated = _duplicate_entries(getattr(card, field_name))
        if repeated:
            duplicates[field_name] = repeated
    return duplicates


def _normalized_package_reference(reference: str | Path) -> str:
    return str(reference).replace("\\", "/").strip().lower()


def _resolve_frozen_package_reference(reference: str | Path) -> Optional["BlockDiagramAssetPackage"]:
    normalized_reference = _normalized_package_reference(reference)
    if not normalized_reference:
        return None

    try:
        import hala.simulate.foundation as simulate_foundation
    except Exception:
        simulate_foundation = None

    template_candidates = [normalized_reference]
    if normalized_reference.endswith(".json"):
        template_candidates.append(Path(normalized_reference).stem)
    for template_name in _ordered_unique(template_candidates):
        try:
            # Explicit package references may target internal validation samples even though
            # discovery helpers intentionally hide them from the public template list.
            return build_blockdiagram_template(template_name, include_internal=True).freeze()
        except ValueError:
            continue

    if simulate_foundation is None:
        return None

    foundation_asset_loader = getattr(simulate_foundation, "_foundation_asset", None)
    package_loader = getattr(simulate_foundation, "_load_package", None)
    if foundation_asset_loader is None or package_loader is None:
        return None

    try:
        template_assets = foundation_asset_loader().get("template_assets", ())
    except Exception:
        return None

    for item in template_assets:
        package_asset = str(item.get("package_asset", "")).strip()
        if not package_asset:
            continue
        candidate_keys = (
            str(item.get("template_id", "")).strip(),
            str(item.get("asset_path", "")).strip(),
            package_asset,
            Path(package_asset).name,
            Path(package_asset).stem,
        )
        if normalized_reference not in {
            _normalized_package_reference(candidate_key)
            for candidate_key in candidate_keys
            if candidate_key
        }:
            continue
        try:
            return package_loader(package_asset)
        except FileNotFoundError:
            continue
    return None


def _inline_package_payload(reference: Any) -> Optional[Dict[str, Any]]:
    if isinstance(reference, Mapping):
        return dict(reference)
    if isinstance(reference, (bytes, bytearray)):
        candidate = bytes(reference).decode("utf-8")
    elif isinstance(reference, str):
        candidate = reference
    else:
        return None

    stripped = candidate.lstrip("\ufeff").strip()
    if not stripped or stripped[0] not in "{[":
        return None

    payload = json.loads(stripped)
    if not isinstance(payload, Mapping):
        raise ValueError(
            "HALA_BLOCKDIAGRAM_PACKAGE_JSON_OBJECT_REQUIRED: "
            "inline block-diagram package payload must decode to a JSON object"
        )
    return dict(payload)


def _block_parameters(block: Block) -> Dict[str, Any]:
    params: Dict[str, Any] = {}
    has_frozen_parameter_payload = isinstance(getattr(block, "_frozen_parameters", None), Mapping)
    for name, value in vars(block).items():
        if (
            name.startswith("_")
            or name in {"state", "name", "n_inputs", "n_outputs", "direct_feedthrough"}
            or name in BLOCK_PARAMETER_METADATA_FIELDS
            or (name == "parameters" and has_frozen_parameter_payload)
        ):
            continue
        if callable(value):
            continue
        try:
            params[name] = _plain_value(value)
        except TypeError:
            params[name] = repr(value)
    return _finalize_parameter_payload(params)


def _ordered_parameter_payload(params: Mapping[str, Any]) -> Dict[str, Any]:
    if "initial" in params and "initial_value" not in params:
        params["initial_value"] = params.pop("initial")
    if "gain" in params and "K" in params and params["gain"] == params["K"]:
        params.pop("gain")

    ordered: Dict[str, Any] = {}
    preferred_order = (
        "value",
        "K",
        "weights",
        "step_time",
        "start_time",
        "initial_value",
        "final_value",
        "slope",
        "amplitude",
        "frequency",
        "phase",
        "bias",
        "period",
        "duty_cycle",
        "steps",
        "numerator",
        "denominator",
        "lower",
        "upper",
        "start",
        "end",
        "on_value",
        "off_value",
        "switch_on",
        "switch_off",
        "mean",
        "std",
        "initial_output",
    )
    for key in preferred_order:
        if key in params:
            ordered[key] = params[key]
    for key in params:
        if key not in ordered:
            ordered[key] = params[key]
    return ordered


def _finalize_parameter_payload(parameters: Mapping[str, Any]) -> Dict[str, Any]:
    params = {str(name): _plain_value(value) for name, value in dict(parameters).items()}
    return _ordered_parameter_payload(params)


def _serialized_block_parameters(block: Block) -> Dict[str, Any]:
    runtime_parameters = _block_parameters(block)
    frozen_parameters = getattr(block, "_frozen_parameters", None)
    if not isinstance(frozen_parameters, Mapping):
        return runtime_parameters
    merged_parameters = {
        str(name): _plain_value(value) for name, value in dict(frozen_parameters).items()
    }
    parameter_view = getattr(block, "parameters", None)
    if isinstance(parameter_view, Mapping):
        merged_parameters.update(
            {str(name): _plain_value(value) for name, value in dict(parameter_view).items()}
        )
    merged_parameters.update(runtime_parameters)
    return _finalize_parameter_payload(merged_parameters)


def _block_parameter_units(block: Block, parameters: Mapping[str, Any]) -> Dict[str, str]:
    inferred_units = _parameter_units_from_names(parameters)
    declared_units = getattr(block, "parameter_units", {})
    if not isinstance(declared_units, Mapping):
        return inferred_units
    return {
        str(parameter_name): str(declared_units.get(parameter_name, inferred_units.get(parameter_name, "")))
        for parameter_name in parameters
    }


def _parameter_units_from_names(parameters: Mapping[str, Any]) -> Dict[str, str]:
    units: Dict[str, str] = {}
    unit_map = {
        "step_time": "s",
        "start_time": "s",
        "period": "s",
        "phase": "rad",
        "frequency": "Hz",
        "steps": "samples",
    }
    for parameter_name in parameters:
        units[str(parameter_name)] = unit_map.get(str(parameter_name), "")
    return units


def _canonicalize_parameter_payload(
    block_kind: str,
    parameters: Mapping[str, Any],
    parameter_units: Optional[Mapping[str, Any]] = None,
) -> Tuple[Dict[str, Any], Dict[str, str]]:
    normalized_parameters = {
        str(key): _plain_value(value) for key, value in dict(parameters).items()
    }
    normalized_units = {
        str(key): str(value) for key, value in dict(parameter_units or {}).items()
    }
    if block_kind == "Sum" and "weights" not in normalized_parameters:
        weight_entries: List[Tuple[int, float]] = []
        weight_unit = ""
        for key in list(normalized_parameters):
            if not key.startswith("weight_"):
                continue
            suffix = key[len("weight_") :]
            if not suffix.isdigit():
                continue
            if not weight_unit:
                weight_unit = normalized_units.get(key, "")
            weight_entries.append((int(suffix), float(normalized_parameters.pop(key))))
            normalized_units.pop(key, None)
        if weight_entries:
            weight_entries.sort(key=lambda item: item[0])
            normalized_parameters["weights"] = [value for _, value in weight_entries]
            normalized_units.setdefault("weights", weight_unit)
    return normalized_parameters, normalized_units


def _normalized_block_parameters(block_kind: str, parameters: Mapping[str, Any]) -> Dict[str, Any]:
    normalized = {str(key): _plain_value(value) for key, value in dict(parameters).items()}
    normalized.pop("display_name", None)
    normalized.pop("boundary_role", None)
    normalized.pop("parameter_units", None)
    normalized.pop("parameter_schema_version", None)
    normalized, _ = _canonicalize_parameter_payload(block_kind, normalized)
    if "initial" in normalized and "initial_value" not in normalized:
        normalized["initial_value"] = normalized.pop("initial")
    normalized.pop("direct_feedthrough", None)
    return normalized


def _append_freeze_version_diagnostic(
    diagnostics: List[DiagnosticRecord],
    *,
    code: str,
    object_kind: str,
    diagram_name: str,
    expected: str,
    actual: str,
) -> None:
    if actual == expected:
        return
    diagnostics.append(
        _diag(
            code,
            DiagnosticSeverity.WARNING,
            "frozen object version is outside the foundation-freeze contract",
            object_kind=object_kind,
            diagram_name=diagram_name,
            expected_version=expected,
            actual_version=actual,
        )
    )


def _count_text_entries(values: Iterable[str]) -> Dict[str, int]:
    counts: Dict[str, int] = {}
    for value in values:
        text = str(value)
        counts[text] = counts.get(text, 0) + 1
    return counts


def _count_deltas(
    expected: Mapping[str, int],
    actual: Mapping[str, int],
) -> Tuple[Tuple[str, int], Tuple[str, int]]:
    missing = tuple(
        (key, expected_count - actual.get(key, 0))
        for key, expected_count in sorted(expected.items())
        if actual.get(key, 0) < expected_count
    )
    extra = tuple(
        (key, actual_count - expected.get(key, 0))
        for key, actual_count in sorted(actual.items())
        if expected.get(key, 0) < actual_count
    )
    return missing, extra


def _connection_edge_key(connection: "Connection") -> str:
    return f"{connection.source.key}->{connection.target.key}"


def _wire_edge_key(wire: "WireLayoutRecord") -> str:
    return f"{wire.source_key}->{wire.target_key}"


def _freeze_contract_diagnostics(package: "BlockDiagramAssetPackage") -> Tuple[DiagnosticRecord, ...]:
    diagnostics: List[DiagnosticRecord] = []
    diagram_name = package.block_diagram_object.diagram_name
    _append_freeze_version_diagnostic(
        diagnostics,
        code="HALA_FREEZE_PACKAGE_VERSION_MISMATCH",
        object_kind="block_diagram_package",
        diagram_name=diagram_name,
        expected=BLOCK_DIAGRAM_PACKAGE_VERSION,
        actual=package.version,
    )
    _append_freeze_version_diagnostic(
        diagnostics,
        code="HALA_FREEZE_OBJECT_VERSION_MISMATCH",
        object_kind="block_diagram_object",
        diagram_name=diagram_name,
        expected=BLOCK_DIAGRAM_OBJECT_VERSION,
        actual=package.block_diagram_object.version,
    )
    _append_freeze_version_diagnostic(
        diagnostics,
        code="HALA_FREEZE_OBJECT_VERSION_MISMATCH",
        object_kind="connection_topology_table",
        diagram_name=diagram_name,
        expected=CONNECTION_TOPOLOGY_VERSION,
        actual=package.connection_topology_table.version,
    )
    _append_freeze_version_diagnostic(
        diagnostics,
        code="HALA_FREEZE_OBJECT_VERSION_MISMATCH",
        object_kind="layout_record",
        diagram_name=diagram_name,
        expected=LAYOUT_RECORD_VERSION,
        actual=package.layout_record.version,
    )
    _append_freeze_version_diagnostic(
        diagnostics,
        code="HALA_FREEZE_OBJECT_VERSION_MISMATCH",
        object_kind="semantic_card",
        diagram_name=diagram_name,
        expected=SEMANTIC_CARD_VERSION,
        actual=package.semantic_card.version,
    )
    if package.block_diagram_object.schema_version != BLOCK_DIAGRAM_SCHEMA_VERSION:
        diagnostics.append(
            _diag(
                "HALA_FREEZE_SCHEMA_VERSION_MISMATCH",
                DiagnosticSeverity.WARNING,
                "block diagram object schema version is outside the foundation-freeze contract",
                diagram_name=diagram_name,
                expected_schema_version=BLOCK_DIAGRAM_SCHEMA_VERSION,
                actual_schema_version=package.block_diagram_object.schema_version,
            )
        )
    for object_kind, object_diagram_name in (
        ("connection_topology_table", package.connection_topology_table.diagram_name),
        ("layout_record", package.layout_record.diagram_name),
        ("semantic_card", package.semantic_card.diagram_name),
    ):
        if object_diagram_name == diagram_name:
            continue
        diagnostics.append(
            _diag(
                "HALA_FREEZE_DIAGRAM_NAME_MISMATCH",
                DiagnosticSeverity.WARNING,
                "frozen object diagram name is not aligned with the block diagram object",
                object_kind=object_kind,
                expected_diagram_name=diagram_name,
                actual_diagram_name=object_diagram_name,
            )
        )
    for field_name, code, expected_value in (
        ("workspace_entry", "HALA_FREEZE_WORKSPACE_ENTRY_MISMATCH", BLOCK_DIAGRAM_WORKSPACE_ENTRY),
        ("scheduler_entry", "HALA_FREEZE_SCHEDULER_ENTRY_MISMATCH", BLOCK_DIAGRAM_SCHEDULER_ENTRY),
        ("project_entry", "HALA_FREEZE_PROJECT_ENTRY_MISMATCH", BLOCK_DIAGRAM_PROJECT_ENTRY),
    ):
        actual_value = str(getattr(package.block_diagram_object, field_name))
        if actual_value == expected_value:
            continue
        diagnostics.append(
            _diag(
                code,
                DiagnosticSeverity.WARNING,
                "block diagram object whole-machine entry binding drifted from the foundation-freeze contract",
                diagram_name=diagram_name,
                entry_field=field_name,
                expected_entry=expected_value,
                actual_entry=actual_value,
            )
        )
    expected_entry_blocks, expected_exit_blocks, expected_fan_in, expected_fan_out = (
        _expected_connectivity_contract(package)
    )
    if package.block_diagram_object.entry_blocks != expected_entry_blocks:
        diagnostics.append(
            _diag(
                "HALA_FREEZE_ENTRY_BLOCKS_MISMATCH",
                DiagnosticSeverity.WARNING,
                "block diagram object entry blocks do not match the frozen topology-derived entry set",
                diagram_name=diagram_name,
                expected_entry_blocks=expected_entry_blocks,
                actual_entry_blocks=package.block_diagram_object.entry_blocks,
            )
        )
    if package.block_diagram_object.exit_blocks != expected_exit_blocks:
        diagnostics.append(
            _diag(
                "HALA_FREEZE_EXIT_BLOCKS_MISMATCH",
                DiagnosticSeverity.WARNING,
                "block diagram object exit blocks do not match the frozen topology-derived exit set",
                diagram_name=diagram_name,
                expected_exit_blocks=expected_exit_blocks,
                actual_exit_blocks=package.block_diagram_object.exit_blocks,
            )
        )
    actual_fan_in = {
        str(key): int(value) for key, value in dict(package.connection_topology_table.fan_in).items()
    }
    if actual_fan_in != expected_fan_in:
        diagnostics.append(
            _diag(
                "HALA_FREEZE_FAN_IN_MISMATCH",
                DiagnosticSeverity.WARNING,
                "connection topology table fan-in counters do not match the frozen connection-derived counters",
                diagram_name=diagram_name,
                expected_fan_in=expected_fan_in,
                actual_fan_in=actual_fan_in,
            )
        )
    actual_fan_out = {
        str(key): int(value) for key, value in dict(package.connection_topology_table.fan_out).items()
    }
    if actual_fan_out != expected_fan_out:
        diagnostics.append(
            _diag(
                "HALA_FREEZE_FAN_OUT_MISMATCH",
                DiagnosticSeverity.WARNING,
                "connection topology table fan-out counters do not match the frozen connection-derived counters",
                diagram_name=diagram_name,
                expected_fan_out=expected_fan_out,
                actual_fan_out=actual_fan_out,
            )
        )
    expected_layout_nodes = _count_text_entries(
        node.block_name for node in package.block_diagram_object.blocks
    )
    actual_layout_nodes = _count_text_entries(node.block_name for node in package.layout_record.nodes)
    missing_layout_nodes, extra_layout_nodes = _count_deltas(
        expected_layout_nodes,
        actual_layout_nodes,
    )
    if missing_layout_nodes or extra_layout_nodes:
        diagnostics.append(
            _diag(
                "HALA_FREEZE_LAYOUT_NODE_MISMATCH",
                DiagnosticSeverity.WARNING,
                "layout record nodes do not exactly cover the frozen block diagram object",
                diagram_name=diagram_name,
                missing_layout_nodes=missing_layout_nodes,
                extra_layout_nodes=extra_layout_nodes,
            )
        )
    expected_layout_wires = _count_text_entries(
        _connection_edge_key(connection)
        for connection in package.connection_topology_table.connections
    )
    actual_layout_wires = _count_text_entries(_wire_edge_key(wire) for wire in package.layout_record.wires)
    missing_layout_wires, extra_layout_wires = _count_deltas(
        expected_layout_wires,
        actual_layout_wires,
    )
    if missing_layout_wires or extra_layout_wires:
        diagnostics.append(
            _diag(
                "HALA_FREEZE_LAYOUT_WIRE_MISMATCH",
                DiagnosticSeverity.WARNING,
                "layout record wires do not exactly mirror the frozen connection topology table",
                diagram_name=diagram_name,
                missing_layout_wires=missing_layout_wires,
                extra_layout_wires=extra_layout_wires,
            )
        )
    expected_boundary_inputs, expected_boundary_outputs = _expected_boundary_ports(package)
    if package.block_diagram_object.boundary_inputs != expected_boundary_inputs:
        diagnostics.append(
            _diag(
                "HALA_FREEZE_BOUNDARY_INPUT_MISMATCH",
                DiagnosticSeverity.WARNING,
                "block diagram object boundary inputs do not match the frozen topology-derived interface",
                diagram_name=diagram_name,
                expected_boundary_inputs=expected_boundary_inputs,
                actual_boundary_inputs=package.block_diagram_object.boundary_inputs,
            )
        )
    if package.block_diagram_object.boundary_outputs != expected_boundary_outputs:
        diagnostics.append(
            _diag(
                "HALA_FREEZE_BOUNDARY_OUTPUT_MISMATCH",
                DiagnosticSeverity.WARNING,
                "block diagram object boundary outputs do not match the frozen topology-derived interface",
                diagram_name=diagram_name,
                expected_boundary_outputs=expected_boundary_outputs,
                actual_boundary_outputs=package.block_diagram_object.boundary_outputs,
            )
        )
    if package.semantic_card.boundary_inputs != package.block_diagram_object.boundary_inputs:
        diagnostics.append(
            _diag(
                "HALA_FREEZE_SEMANTIC_BOUNDARY_INPUT_MISMATCH",
                DiagnosticSeverity.WARNING,
                "semantic card boundary inputs do not match the frozen block diagram object",
                diagram_name=diagram_name,
                expected_boundary_inputs=package.block_diagram_object.boundary_inputs,
                actual_boundary_inputs=package.semantic_card.boundary_inputs,
            )
        )
    if package.semantic_card.boundary_outputs != package.block_diagram_object.boundary_outputs:
        diagnostics.append(
            _diag(
                "HALA_FREEZE_SEMANTIC_BOUNDARY_OUTPUT_MISMATCH",
                DiagnosticSeverity.WARNING,
                "semantic card boundary outputs do not match the frozen block diagram object",
                diagram_name=diagram_name,
                expected_boundary_outputs=package.block_diagram_object.boundary_outputs,
                actual_boundary_outputs=package.semantic_card.boundary_outputs,
            )
        )
    entry_blocks = expected_entry_blocks
    exit_blocks = expected_exit_blocks
    for node in package.block_diagram_object.blocks:
        if node.parameter_schema_version != BLOCK_DIAGRAM_PARAMETER_SCHEMA_VERSION:
            diagnostics.append(
                _diag(
                    "HALA_FREEZE_PARAMETER_SCHEMA_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "block parameter schema version is outside the foundation-freeze contract",
                    diagram_name=diagram_name,
                    block_name=node.block_name,
                    expected_parameter_schema_version=BLOCK_DIAGRAM_PARAMETER_SCHEMA_VERSION,
                    actual_parameter_schema_version=node.parameter_schema_version,
                )
            )
        if node.boundary_role not in VALID_BLOCK_BOUNDARY_ROLES:
            diagnostics.append(
                _diag(
                    "HALA_FREEZE_BOUNDARY_ROLE_INVALID",
                    DiagnosticSeverity.WARNING,
                    "block boundary role is outside the frozen role vocabulary",
                    diagram_name=diagram_name,
                    block_name=node.block_name,
                    boundary_role=node.boundary_role,
                    allowed_boundary_roles=sorted(VALID_BLOCK_BOUNDARY_ROLES),
                )
            )
            continue
        expected_boundary_role = _block_boundary_role(node.block_name, entry_blocks, exit_blocks)
        if node.boundary_role != expected_boundary_role:
            diagnostics.append(
                _diag(
                    "HALA_FREEZE_BOUNDARY_ROLE_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "block boundary role does not match the frozen topology role",
                    diagram_name=diagram_name,
                    block_name=node.block_name,
                    expected_boundary_role=expected_boundary_role,
                    actual_boundary_role=node.boundary_role,
                )
            )
    return tuple(diagnostics)


def _has_freeze_contract_failures(diagnostics: Iterable[DiagnosticRecord]) -> bool:
    return any(record.code in FREEZE_CONTRACT_DIAGNOSTIC_CODES for record in diagnostics)


def _expected_connectivity_contract(
    package: "BlockDiagramAssetPackage",
) -> Tuple[Tuple[str, ...], Tuple[str, ...], Dict[str, int], Dict[str, int]]:
    block_names = _ordered_unique(node.block_name for node in package.block_diagram_object.blocks)
    fan_in = {name: 0 for name in block_names}
    fan_out = {name: 0 for name in block_names}
    for connection in package.connection_topology_table.connections:
        if connection.target.block_name in fan_in:
            fan_in[connection.target.block_name] += 1
        if connection.source.block_name in fan_out:
            fan_out[connection.source.block_name] += 1
    entry_blocks = tuple(name for name in block_names if fan_in[name] == 0)
    exit_blocks = tuple(name for name in block_names if fan_out[name] == 0)
    return entry_blocks, exit_blocks, fan_in, fan_out


def _expected_boundary_ports(package: "BlockDiagramAssetPackage") -> Tuple[Tuple[str, ...], Tuple[str, ...]]:
    connected_inputs = {
        connection.target.key for connection in package.connection_topology_table.connections
    }
    connected_outputs = {
        connection.source.key for connection in package.connection_topology_table.connections
    }
    boundary_inputs: List[str] = []
    boundary_outputs: List[str] = []
    for node in package.block_diagram_object.blocks:
        for port_index in range(node.n_inputs):
            key = f"{node.block_name}.in[{port_index}]"
            if key not in connected_inputs:
                boundary_inputs.append(key)
        for port_index in range(node.n_outputs):
            key = f"{node.block_name}.out[{port_index}]"
            if key not in connected_outputs:
                boundary_outputs.append(key)
    return tuple(boundary_inputs), tuple(boundary_outputs)


def _block_boundary_role(
    block_name: str,
    entry_blocks: Iterable[str],
    exit_blocks: Iterable[str],
) -> str:
    is_entry = block_name in set(entry_blocks)
    is_exit = block_name in set(exit_blocks)
    if is_entry and not is_exit:
        return "input"
    if is_exit and not is_entry:
        return "output"
    return "internal"


def _restore_legacy_source_initial(parameters: Mapping[str, Any]) -> Dict[str, Any]:
    restored = dict(parameters)
    if "initial_value" in restored and "initial" not in restored:
        restored["initial"] = restored.pop("initial_value")
    return restored


def _factory_parameter_candidates(node: "BlockNodeRecord") -> Tuple[Dict[str, Any], ...]:
    candidates: List[Dict[str, Any]] = []

    def add_candidate(parameters: Mapping[str, Any]) -> None:
        candidate = dict(parameters)
        if any(existing == candidate for existing in candidates):
            return
        candidates.append(candidate)

    def add_variants(parameters: Mapping[str, Any]) -> None:
        add_candidate(parameters)
        port_aware_params = dict(parameters)
        if "n_inputs" not in port_aware_params and int(node.n_inputs) != 1:
            port_aware_params["n_inputs"] = int(node.n_inputs)
        if "n_outputs" not in port_aware_params and int(node.n_outputs) != 1:
            port_aware_params["n_outputs"] = int(node.n_outputs)
        add_candidate(port_aware_params)

    normalized_parameters = _normalized_block_parameters(node.block_kind, node.parameters)
    add_variants(normalized_parameters)
    legacy_source_parameters = _restore_legacy_source_initial(normalized_parameters)
    if legacy_source_parameters != normalized_parameters:
        add_variants(legacy_source_parameters)
    return tuple(candidates)


def _hydrate_restored_block(block: Block, node: "BlockNodeRecord") -> Block:
    block.display_name = node.display_name
    block.block_kind = node.block_kind
    block.boundary_role = node.boundary_role
    block.parameter_units = dict(node.parameter_units)
    block.parameter_schema_version = node.parameter_schema_version
    block._frozen_parameters = dict(node.parameters)
    block.direct_feedthrough = bool(node.direct_feedthrough)
    return block


def _restore_factory_block(block: Any, node: "BlockNodeRecord") -> Block:
    if not isinstance(block, Block):
        raise TypeError(
            "HALA_BLOCK_FACTORY_INVALID_RESULT: "
            f"factory for block '{node.block_name}' returned {type(block).__name__}, expected Block"
        )
    block.name = node.block_name
    if int(block.n_inputs) != int(node.n_inputs):
        raise ValueError(
            "HALA_BLOCK_FACTORY_PORT_MISMATCH: "
            f"factory for block '{node.block_name}' restored {block.n_inputs} inputs, "
            f"expected {node.n_inputs}"
        )
    if int(block.n_outputs) != int(node.n_outputs):
        raise ValueError(
            "HALA_BLOCK_FACTORY_PORT_MISMATCH: "
            f"factory for block '{node.block_name}' restored {block.n_outputs} outputs, "
            f"expected {node.n_outputs}"
        )
    return _hydrate_restored_block(block, node)


def _build_block_from_factory(
    factory: Callable[..., Block],
    node: "BlockNodeRecord",
) -> Block:
    last_type_error: Optional[TypeError] = None
    for params in _factory_parameter_candidates(node):
        try:
            return factory(node.block_name, **params)
        except TypeError as exc:
            last_type_error = exc
    if isinstance(factory, type):
        if last_type_error is not None:
            raise last_type_error
        raise TypeError(
            "HALA_BLOCK_FACTORY_INVALID_RESULT: "
            f"factory for block '{node.block_name}' could not be called with restored parameters"
        )
    return factory(node)


def hala_blockdiagram_default_block_factory(node: "BlockNodeRecord") -> Block:
    from hala.simulate.components import (
        Constant,
        ConstantSource,
        DeadZone,
        Delay,
        Derivative,
        Gain,
        Integrator,
        Memory,
        NoiseSource,
        Product,
        Pulse,
        PulseSource,
        Ramp,
        RampSource,
        Relay,
        Saturation,
        Sine,
        SineSource,
        Step,
        StepSource,
        Sum,
        TransferFcn,
    )

    params = _normalized_block_parameters(node.block_kind, node.parameters)
    if node.block_kind == "Step":
        return _hydrate_restored_block(Step(node.block_name, **params), node)
    if node.block_kind == "StepSource":
        return _hydrate_restored_block(
            StepSource(node.block_name, **_restore_legacy_source_initial(params)),
            node,
        )
    if node.block_kind == "Ramp":
        return _hydrate_restored_block(Ramp(node.block_name, **params), node)
    if node.block_kind == "RampSource":
        return _hydrate_restored_block(
            RampSource(node.block_name, **_restore_legacy_source_initial(params)),
            node,
        )
    if node.block_kind == "Sine":
        return _hydrate_restored_block(Sine(node.block_name, **params), node)
    if node.block_kind == "SineSource":
        return _hydrate_restored_block(SineSource(node.block_name, **params), node)
    if node.block_kind == "Pulse":
        return _hydrate_restored_block(Pulse(node.block_name, **params), node)
    if node.block_kind == "PulseSource":
        return _hydrate_restored_block(PulseSource(node.block_name, **params), node)
    if node.block_kind == "Constant":
        return _hydrate_restored_block(Constant(node.block_name, **params), node)
    if node.block_kind == "ConstantSource":
        return _hydrate_restored_block(ConstantSource(node.block_name, **params), node)
    if node.block_kind == "NoiseSource":
        return _hydrate_restored_block(NoiseSource(node.block_name, **params), node)
    if node.block_kind == "Gain":
        return _hydrate_restored_block(Gain(node.block_name, **params), node)
    if node.block_kind == "Delay":
        return _hydrate_restored_block(Delay(node.block_name, **params), node)
    if node.block_kind == "Memory":
        return _hydrate_restored_block(
            Memory(node.block_name, initial_value=float(params.get("initial_value", 0.0))),
            node,
        )
    if node.block_kind == "Integrator":
        return _hydrate_restored_block(Integrator(node.block_name, **params), node)
    if node.block_kind == "Derivative":
        return _hydrate_restored_block(Derivative(node.block_name, **params), node)
    if node.block_kind == "Sum":
        if "weights" not in params:
            params = {**params, "n_inputs": int(node.n_inputs)}
        return _hydrate_restored_block(Sum(node.block_name, **params), node)
    if node.block_kind == "Product":
        return _hydrate_restored_block(Product(node.block_name, n_inputs=int(node.n_inputs)), node)
    if node.block_kind == "TransferFcn":
        return _hydrate_restored_block(TransferFcn(node.block_name, **params), node)
    if node.block_kind == "Saturation":
        return _hydrate_restored_block(Saturation(node.block_name, **params), node)
    if node.block_kind == "DeadZone":
        return _hydrate_restored_block(DeadZone(node.block_name, **params), node)
    if node.block_kind == "Relay":
        return _hydrate_restored_block(Relay(node.block_name, **params), node)
    return FrozenBlock(node)


@dataclass(frozen=True)
class Port:
    block_name: str
    port_index: int
    direction: str
    label: str = ""
    unit: str = ""
    signal_kind: str = "scalar"

    @property
    def key(self) -> str:
        return f"{self.block_name}.{self.direction}[{self.port_index}]"

    def to_dict(self) -> Dict[str, Any]:
        return {
            "block_name": self.block_name,
            "port_index": int(self.port_index),
            "direction": self.direction,
            "label": self.label,
            "unit": self.unit,
            "signal_kind": self.signal_kind,
            "key": self.key,
        }

    @classmethod
    def from_dict(cls, payload: Mapping[str, Any]) -> "Port":
        return cls(
            block_name=str(payload["block_name"]),
            port_index=int(payload["port_index"]),
            direction=str(payload["direction"]),
            label=str(payload.get("label", "")),
            unit=str(payload.get("unit", "")),
            signal_kind=str(payload.get("signal_kind", "scalar")),
        )


@dataclass(frozen=True)
class Connection:
    source: Port
    target: Port
    gain: float = 1.0
    delay: float = 0.0
    label: str = ""
    metadata: Mapping[str, Any] = field(default_factory=dict)

    def to_dict(self) -> Dict[str, Any]:
        return {
            "source": self.source.to_dict(),
            "target": self.target.to_dict(),
            "gain": float(self.gain),
            "delay": float(self.delay),
            "label": self.label,
            "metadata": _plain_value(self.metadata),
        }

    @classmethod
    def from_dict(cls, payload: Mapping[str, Any]) -> "Connection":
        return cls(
            source=Port.from_dict(payload["source"]),
            target=Port.from_dict(payload["target"]),
            gain=float(payload.get("gain", 1.0)),
            delay=float(payload.get("delay", 0.0)),
            label=str(payload.get("label", "")),
            metadata=dict(payload.get("metadata", {})),
        )

    def __repr__(self) -> str:
        return f"Connection({self.source.key} -> {self.target.key})"


@dataclass(frozen=True)
class BlockNodeRecord:
    block_name: str
    display_name: str
    block_kind: str
    n_inputs: int
    n_outputs: int
    direct_feedthrough: bool
    parameters: Mapping[str, Any]
    parameter_units: Mapping[str, str] = field(default_factory=dict)
    parameter_schema_version: str = BLOCK_DIAGRAM_PARAMETER_SCHEMA_VERSION
    boundary_role: str = "internal"
    diagnostics: Tuple[DiagnosticRecord, ...] = ()

    def to_dict(self) -> Dict[str, Any]:
        parameters, parameter_units = _canonicalize_parameter_payload(
            self.block_kind,
            self.parameters,
            self.parameter_units,
        )
        return {
            "block_name": self.block_name,
            "display_name": self.display_name,
            "block_kind": self.block_kind,
            "n_inputs": int(self.n_inputs),
            "n_outputs": int(self.n_outputs),
            "direct_feedthrough": bool(self.direct_feedthrough),
            "parameters": _plain_value(parameters),
            "parameter_units": _plain_value(parameter_units),
            "parameter_schema_version": self.parameter_schema_version,
            "boundary_role": self.boundary_role,
            "diagnostics": [record.to_dict() for record in self.diagnostics],
        }

    @classmethod
    def from_dict(cls, payload: Mapping[str, Any]) -> "BlockNodeRecord":
        block_kind = str(payload["block_kind"])
        parameters, parameter_units = _canonicalize_parameter_payload(
            block_kind,
            dict(payload.get("parameters", {})),
            dict(payload.get("parameter_units", {})),
        )
        return cls(
            block_name=str(payload["block_name"]),
            display_name=str(payload.get("display_name", payload["block_name"])),
            block_kind=block_kind,
            n_inputs=int(payload["n_inputs"]),
            n_outputs=int(payload["n_outputs"]),
            direct_feedthrough=bool(
                payload.get("direct_feedthrough", parameters.get("direct_feedthrough", True))
            ),
            parameters=parameters,
            parameter_units=(
                {
                    str(key): str(value)
                    for key, value in parameter_units.items()
                }
                or _parameter_units_from_names(parameters)
            ),
            parameter_schema_version=str(
                payload.get("parameter_schema_version", BLOCK_DIAGRAM_PARAMETER_SCHEMA_VERSION)
            ),
            boundary_role=str(payload.get("boundary_role", "internal")),
            diagnostics=_diagnostics_from_payload(payload.get("diagnostics", ())),
        )


@dataclass(frozen=True)
class BlockDiagramObject:
    version: str
    object_id: str
    diagram_name: str
    display_name: str
    schema_version: str
    stage_name: str
    workspace_entry: str
    scheduler_entry: str
    project_entry: str
    result_package: str
    cache_package: str
    regression_package: str
    revision: int
    blocks: Tuple[BlockNodeRecord, ...]
    entry_blocks: Tuple[str, ...]
    exit_blocks: Tuple[str, ...]
    boundary_inputs: Tuple[str, ...]
    boundary_outputs: Tuple[str, ...]
    execution_order: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...] = ()

    def to_dict(self) -> Dict[str, Any]:
        return {
            "version": self.version,
            "object_id": self.object_id,
            "diagram_name": self.diagram_name,
            "display_name": self.display_name,
            "schema_version": self.schema_version,
            "stage_name": self.stage_name,
            "workspace_entry": self.workspace_entry,
            "scheduler_entry": self.scheduler_entry,
            "project_entry": self.project_entry,
            "result_package": self.result_package,
            "cache_package": self.cache_package,
            "regression_package": self.regression_package,
            "revision": int(self.revision),
            "blocks": [block.to_dict() for block in self.blocks],
            "entry_blocks": list(self.entry_blocks),
            "exit_blocks": list(self.exit_blocks),
            "boundary_inputs": list(self.boundary_inputs),
            "boundary_outputs": list(self.boundary_outputs),
            "execution_order": list(self.execution_order),
            "diagnostics": [record.to_dict() for record in self.diagnostics],
        }

    @classmethod
    def from_dict(cls, payload: Mapping[str, Any]) -> "BlockDiagramObject":
        return cls(
            version=str(payload["version"]),
            object_id=str(payload.get("object_id", payload.get("diagram_name", ""))),
            diagram_name=str(payload["diagram_name"]),
            display_name=str(payload.get("display_name", payload["diagram_name"])),
            schema_version=str(payload.get("schema_version", BLOCK_DIAGRAM_SCHEMA_VERSION)),
            stage_name=str(payload.get("stage_name", BLOCK_DIAGRAM_FOUNDATION_STAGE)),
            workspace_entry=str(payload.get("workspace_entry", BLOCK_DIAGRAM_WORKSPACE_ENTRY)),
            scheduler_entry=str(payload.get("scheduler_entry", BLOCK_DIAGRAM_SCHEDULER_ENTRY)),
            project_entry=str(payload.get("project_entry", BLOCK_DIAGRAM_PROJECT_ENTRY)),
            result_package=str(payload.get("result_package", BLOCK_DIAGRAM_RESULT_PACKAGE)),
            cache_package=str(payload.get("cache_package", BLOCK_DIAGRAM_CACHE_PACKAGE)),
            regression_package=str(
                payload.get("regression_package", BLOCK_DIAGRAM_REGRESSION_PACKAGE)
            ),
            revision=int(payload.get("revision", 1)),
            blocks=tuple(BlockNodeRecord.from_dict(item) for item in payload.get("blocks", ())),
            entry_blocks=_tuple_of_strings(payload.get("entry_blocks", ())),
            exit_blocks=_tuple_of_strings(payload.get("exit_blocks", ())),
            boundary_inputs=_tuple_of_strings(payload.get("boundary_inputs", ())),
            boundary_outputs=_tuple_of_strings(payload.get("boundary_outputs", ())),
            execution_order=_tuple_of_strings(payload.get("execution_order", ())),
            diagnostics=_diagnostics_from_payload(payload.get("diagnostics", ())),
        )


@dataclass(frozen=True)
class ConnectionTopologyTable:
    version: str
    topology_id: str
    diagram_name: str
    block_count: int
    connection_count: int
    connections: Tuple[Connection, ...]
    fan_in: Mapping[str, int]
    fan_out: Mapping[str, int]
    delayed_edges: int
    diagnostics: Tuple[DiagnosticRecord, ...] = ()

    def to_dict(self) -> Dict[str, Any]:
        return {
            "version": self.version,
            "topology_id": self.topology_id,
            "diagram_name": self.diagram_name,
            "block_count": int(self.block_count),
            "connection_count": int(self.connection_count),
            "connections": [connection.to_dict() for connection in self.connections],
            "fan_in": _plain_value(self.fan_in),
            "fan_out": _plain_value(self.fan_out),
            "delayed_edges": int(self.delayed_edges),
            "diagnostics": [record.to_dict() for record in self.diagnostics],
        }

    @classmethod
    def from_dict(cls, payload: Mapping[str, Any]) -> "ConnectionTopologyTable":
        connections = tuple(Connection.from_dict(item) for item in payload.get("connections", ()))
        return cls(
            version=str(payload["version"]),
            topology_id=str(payload.get("topology_id", payload.get("diagram_name", ""))),
            diagram_name=str(payload["diagram_name"]),
            block_count=int(payload.get("block_count", len(dict(payload.get("fan_in", {}))))),
            connection_count=int(payload.get("connection_count", len(connections))),
            connections=connections,
            fan_in={str(key): int(value) for key, value in dict(payload.get("fan_in", {})).items()},
            fan_out={str(key): int(value) for key, value in dict(payload.get("fan_out", {})).items()},
            delayed_edges=int(payload.get("delayed_edges", 0)),
            diagnostics=_diagnostics_from_payload(payload.get("diagnostics", ())),
        )


@dataclass(frozen=True)
class LayoutNodeRecord:
    block_name: str
    x: float
    y: float
    width: float = 180.0
    height: float = 88.0
    layer: int = 0

    def to_dict(self) -> Dict[str, Any]:
        return {
            "block_name": self.block_name,
            "x": float(self.x),
            "y": float(self.y),
            "width": float(self.width),
            "height": float(self.height),
            "layer": int(self.layer),
        }

    @classmethod
    def from_dict(cls, payload: Mapping[str, Any]) -> "LayoutNodeRecord":
        return cls(
            block_name=str(payload["block_name"]),
            x=float(payload["x"]),
            y=float(payload["y"]),
            width=float(payload.get("width", 180.0)),
            height=float(payload.get("height", 88.0)),
            layer=int(payload.get("layer", 0)),
        )


@dataclass(frozen=True)
class WireLayoutRecord:
    source_key: str
    target_key: str
    vertices: Tuple[Tuple[float, float], ...] = ()

    def to_dict(self) -> Dict[str, Any]:
        return {
            "source_key": self.source_key,
            "target_key": self.target_key,
            "vertices": [[float(x), float(y)] for x, y in self.vertices],
        }

    @classmethod
    def from_dict(cls, payload: Mapping[str, Any]) -> "WireLayoutRecord":
        return cls(
            source_key=str(payload["source_key"]),
            target_key=str(payload["target_key"]),
            vertices=tuple((float(item[0]), float(item[1])) for item in payload.get("vertices", ())),
        )


@dataclass(frozen=True)
class ViewportRecord:
    width: float
    height: float
    zoom: float = 1.0
    center_x: float = 0.0
    center_y: float = 0.0

    def to_dict(self) -> Dict[str, Any]:
        return {
            "width": float(self.width),
            "height": float(self.height),
            "zoom": float(self.zoom),
            "center_x": float(self.center_x),
            "center_y": float(self.center_y),
        }

    @classmethod
    def from_dict(cls, payload: Mapping[str, Any]) -> "ViewportRecord":
        return cls(
            width=float(payload.get("width", 1280.0)),
            height=float(payload.get("height", 720.0)),
            zoom=float(payload.get("zoom", 1.0)),
            center_x=float(payload.get("center_x", 0.0)),
            center_y=float(payload.get("center_y", 0.0)),
        )


@dataclass(frozen=True)
class LayoutRecord:
    version: str
    layout_id: str
    diagram_name: str
    canvas_name: str
    nodes: Tuple[LayoutNodeRecord, ...]
    wires: Tuple[WireLayoutRecord, ...]
    viewport: ViewportRecord
    diagnostics: Tuple[DiagnosticRecord, ...] = ()

    def to_dict(self) -> Dict[str, Any]:
        return {
            "version": self.version,
            "layout_id": self.layout_id,
            "diagram_name": self.diagram_name,
            "canvas_name": self.canvas_name,
            "nodes": [node.to_dict() for node in self.nodes],
            "wires": [wire.to_dict() for wire in self.wires],
            "viewport": self.viewport.to_dict(),
            "diagnostics": [record.to_dict() for record in self.diagnostics],
        }

    @classmethod
    def from_dict(cls, payload: Mapping[str, Any]) -> "LayoutRecord":
        return cls(
            version=str(payload["version"]),
            layout_id=str(payload.get("layout_id", payload.get("diagram_name", ""))),
            diagram_name=str(payload["diagram_name"]),
            canvas_name=str(payload.get("canvas_name", payload.get("diagram_name", ""))),
            nodes=tuple(LayoutNodeRecord.from_dict(item) for item in payload.get("nodes", ())),
            wires=tuple(WireLayoutRecord.from_dict(item) for item in payload.get("wires", ())),
            viewport=ViewportRecord.from_dict(payload.get("viewport", {})),
            diagnostics=_diagnostics_from_payload(payload.get("diagnostics", ())),
        )


@dataclass(frozen=True)
class AcceptanceThresholds:
    functional_completeness_min: float = 0.95
    numerical_stability_min: float = 0.999
    performance_ceiling_min: float = 1.0
    min_samples_per_second: float = 2500.0
    max_compile_seconds: float = 0.50
    max_simulation_seconds: float = 1.50
    max_nonfinite_signals: int = 0

    def to_dict(self) -> Dict[str, Any]:
        return {
            "functional_completeness_min": float(self.functional_completeness_min),
            "numerical_stability_min": float(self.numerical_stability_min),
            "performance_ceiling_min": float(self.performance_ceiling_min),
            "min_samples_per_second": float(self.min_samples_per_second),
            "max_compile_seconds": float(self.max_compile_seconds),
            "max_simulation_seconds": float(self.max_simulation_seconds),
            "max_nonfinite_signals": int(self.max_nonfinite_signals),
        }

    @classmethod
    def from_dict(cls, payload: Mapping[str, Any]) -> "AcceptanceThresholds":
        if not payload:
            return cls()
        return cls(
            functional_completeness_min=float(payload.get("functional_completeness_min", 0.95)),
            numerical_stability_min=float(payload.get("numerical_stability_min", 0.999)),
            performance_ceiling_min=float(payload.get("performance_ceiling_min", 1.0)),
            min_samples_per_second=float(payload.get("min_samples_per_second", 2500.0)),
            max_compile_seconds=float(payload.get("max_compile_seconds", 0.50)),
            max_simulation_seconds=float(payload.get("max_simulation_seconds", 1.50)),
            max_nonfinite_signals=int(payload.get("max_nonfinite_signals", 0)),
        )


@dataclass(frozen=True)
class SemanticCard:
    version: str
    card_id: str
    diagram_name: str
    title: str
    summary: str
    notes: Tuple[str, ...]
    workflow_bindings: Tuple[str, ...]
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]
    promotion_path: Tuple[str, ...]
    asset_paths: Tuple[str, ...]
    reference_systems: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    solver_profiles: Tuple[str, ...]
    boundary_inputs: Tuple[str, ...]
    boundary_outputs: Tuple[str, ...]
    external_bridge_scope: str = ""
    replacement_plan: str = ""
    exit_condition: str = ""
    acceptance_thresholds: AcceptanceThresholds = field(default_factory=AcceptanceThresholds)
    diagnostics: Tuple[DiagnosticRecord, ...] = ()

    def to_dict(self) -> Dict[str, Any]:
        return {
            "version": self.version,
            "card_id": self.card_id,
            "diagram_name": self.diagram_name,
            "title": self.title,
            "summary": self.summary,
            "notes": list(self.notes),
            "workflow_bindings": list(self.workflow_bindings),
            "public_capabilities": list(self.public_capabilities),
            "internal_validation_capabilities": list(self.internal_validation_capabilities),
            "promotion_path": list(self.promotion_path),
            "asset_paths": list(self.asset_paths),
            "reference_systems": list(self.reference_systems),
            "integration_targets": list(self.integration_targets),
            "solver_profiles": list(self.solver_profiles),
            "boundary_inputs": list(self.boundary_inputs),
            "boundary_outputs": list(self.boundary_outputs),
            "external_bridge_scope": self.external_bridge_scope,
            "replacement_plan": self.replacement_plan,
            "exit_condition": self.exit_condition,
            "acceptance_thresholds": self.acceptance_thresholds.to_dict(),
            "diagnostics": [record.to_dict() for record in self.diagnostics],
        }

    @classmethod
    def from_dict(cls, payload: Mapping[str, Any]) -> "SemanticCard":
        return cls(
            version=str(payload["version"]),
            card_id=str(payload.get("card_id", payload.get("diagram_name", ""))),
            diagram_name=str(payload["diagram_name"]),
            title=str(payload.get("title", payload["diagram_name"])),
            summary=str(payload.get("summary", "")),
            notes=_tuple_of_strings(payload.get("notes", REQUIRED_SEMANTIC_NOTES)),
            workflow_bindings=_tuple_of_strings(payload.get("workflow_bindings", REQUIRED_WORKFLOWS)),
            public_capabilities=_tuple_of_strings(payload.get("public_capabilities", ())),
            internal_validation_capabilities=_tuple_of_strings(
                payload.get("internal_validation_capabilities", ())
            ),
            promotion_path=_tuple_of_strings(payload.get("promotion_path", ())),
            asset_paths=_tuple_of_strings(payload.get("asset_paths", DEFAULT_ASSET_PATHS)),
            reference_systems=_tuple_of_strings(payload.get("reference_systems", DEFAULT_REFERENCE_SYSTEMS)),
            integration_targets=_tuple_of_strings(
                payload.get("integration_targets", DEFAULT_INTEGRATION_TARGETS)
            ),
            solver_profiles=_tuple_of_strings(
                payload.get("solver_profiles", ("fixed_step_euler", "fixed_step_rk4"))
            ),
            boundary_inputs=_tuple_of_strings(payload.get("boundary_inputs", ())),
            boundary_outputs=_tuple_of_strings(payload.get("boundary_outputs", ())),
            external_bridge_scope=str(payload.get("external_bridge_scope", "")),
            replacement_plan=str(payload.get("replacement_plan", "")),
            exit_condition=str(payload.get("exit_condition", "")),
            acceptance_thresholds=AcceptanceThresholds.from_dict(
                payload.get("acceptance_thresholds", {})
            ),
            diagnostics=_diagnostics_from_payload(payload.get("diagnostics", ())),
        )


@dataclass(frozen=True)
class BlockDiagramAssetPackage:
    version: str
    block_diagram_object: BlockDiagramObject
    connection_topology_table: ConnectionTopologyTable
    layout_record: LayoutRecord
    semantic_card: SemanticCard
    diagnostics: Tuple[DiagnosticRecord, ...] = ()

    def to_dict(self) -> Dict[str, Any]:
        return {
            "version": self.version,
            "block_diagram_object": self.block_diagram_object.to_dict(),
            "connection_topology_table": self.connection_topology_table.to_dict(),
            "layout_record": self.layout_record.to_dict(),
            "semantic_card": self.semantic_card.to_dict(),
            "diagnostics": [record.to_dict() for record in self.diagnostics],
        }

    @classmethod
    def from_dict(cls, payload: Mapping[str, Any]) -> "BlockDiagramAssetPackage":
        return cls(
            version=str(payload["version"]),
            block_diagram_object=BlockDiagramObject.from_dict(payload["block_diagram_object"]),
            connection_topology_table=ConnectionTopologyTable.from_dict(
                payload["connection_topology_table"]
            ),
            layout_record=LayoutRecord.from_dict(payload["layout_record"]),
            semantic_card=SemanticCard.from_dict(payload["semantic_card"]),
            diagnostics=_diagnostics_from_payload(payload.get("diagnostics", ())),
        )


@dataclass(frozen=True)
class BlockDiagramAcceptanceReport:
    version: str
    diagram_name: str
    functional_completeness: float
    numerical_stability: float
    performance_ceiling: float
    compile_seconds: float
    simulation_seconds: float
    samples_per_second: float
    nonfinite_signal_count: int
    passed: bool
    thresholds: AcceptanceThresholds
    diagnostics: Tuple[DiagnosticRecord, ...] = ()

    def to_dict(self) -> Dict[str, Any]:
        return {
            "version": self.version,
            "diagram_name": self.diagram_name,
            "functional_completeness": float(self.functional_completeness),
            "numerical_stability": float(self.numerical_stability),
            "performance_ceiling": float(self.performance_ceiling),
            "compile_seconds": float(self.compile_seconds),
            "simulation_seconds": float(self.simulation_seconds),
            "samples_per_second": float(self.samples_per_second),
            "nonfinite_signal_count": int(self.nonfinite_signal_count),
            "accepted": bool(self.accepted),
            "passed": bool(self.passed),
            "failure_count": int(self.failure_count),
            "messages": list(self.messages),
            "thresholds": self.thresholds.to_dict(),
            "diagnostics": [record.to_dict() for record in self.diagnostics],
        }

    @classmethod
    def from_dict(cls, payload: Mapping[str, Any]) -> "BlockDiagramAcceptanceReport":
        return cls(
            version=str(payload["version"]),
            diagram_name=str(payload["diagram_name"]),
            functional_completeness=float(payload["functional_completeness"]),
            numerical_stability=float(payload["numerical_stability"]),
            performance_ceiling=float(payload["performance_ceiling"]),
            compile_seconds=float(payload["compile_seconds"]),
            simulation_seconds=float(payload["simulation_seconds"]),
            samples_per_second=float(payload["samples_per_second"]),
            nonfinite_signal_count=int(payload.get("nonfinite_signal_count", 0)),
            passed=bool(payload.get("passed", payload.get("accepted", False))),
            thresholds=AcceptanceThresholds.from_dict(payload.get("thresholds", {})),
            diagnostics=_diagnostics_from_payload(payload.get("diagnostics", ())),
        )

    @property
    def accepted(self) -> bool:
        return bool(self.passed)

    @property
    def failure_count(self) -> int:
        warning_levels = {DiagnosticSeverity.WARNING}
        error_level = getattr(DiagnosticSeverity, "ERROR", None)
        if error_level is not None:
            warning_levels.add(error_level)
        return sum(
            1
            for record in self.diagnostics
            if record.severity in warning_levels
        )

    @property
    def messages(self) -> Tuple[str, ...]:
        return tuple(record.message for record in self.diagnostics)


class FrozenBlock(Block):
    def __init__(self, node: BlockNodeRecord):
        super().__init__(node.block_name, n_inputs=node.n_inputs, n_outputs=node.n_outputs)
        self.display_name = node.display_name
        self.block_kind = node.block_kind
        self.direct_feedthrough = bool(node.direct_feedthrough)
        self._frozen_parameters = dict(node.parameters)
        self.parameters = dict(self._frozen_parameters)
        self.parameter_units = dict(node.parameter_units)
        self.parameter_schema_version = node.parameter_schema_version
        self.boundary_role = node.boundary_role

    def update(self, t: float, inputs: np.ndarray) -> np.ndarray:
        return np.zeros(self.n_outputs, dtype=float)


def _executable_factory_gap_message(
    block_names: Iterable[str],
    *,
    source: str = "diagram",
) -> str:
    ordered_block_names = tuple(dict.fromkeys(str(name) for name in block_names if str(name)))
    joined_block_names = ", ".join(ordered_block_names or ("<unknown>",))
    return (
        "HALA_BLOCK_FACTORY_EXECUTABLE_GAP: "
        f"{source} contains frozen placeholder blocks without executable factories: "
        f"{joined_block_names}"
    )


class BlockDiagram:
    def __init__(
        self,
        name: str = "BlockDiagram",
        *,
        version: str = "1.0.0",
        semantic_card: Optional[SemanticCard] = None,
        layout_record: Optional[LayoutRecord] = None,
    ):
        self.name = name
        self.version = version
        self.blocks: Dict[str, Block] = {}
        self.connections: List[Connection] = []
        self._execution_order: Optional[List[str]] = None
        self._compiled = False
        self._diagnostics: Tuple[DiagnosticRecord, ...] = ()
        self._external_diagnostics: Tuple[DiagnosticRecord, ...] = ()
        self._layout_record = layout_record
        self._semantic_card = semantic_card

    def add_block(self, block: Block) -> "BlockDiagram":
        if not block.name:
            raise ValueError("HALA_BLOCK_NAME_EMPTY: block name must be non-empty")
        if block.name in self.blocks:
            raise ValueError(f"HALA_BLOCK_DUPLICATE: block '{block.name}' already exists")
        self.blocks[block.name] = block
        self._compiled = False
        return self

    def remove_block(self, name: str) -> "BlockDiagram":
        if name not in self.blocks:
            raise KeyError(f"HALA_BLOCK_NOT_FOUND: block '{name}' not found")
        del self.blocks[name]
        self.connections = [
            connection
            for connection in self.connections
            if connection.source.block_name != name and connection.target.block_name != name
        ]
        self._compiled = False
        return self

    def connect(
        self,
        src_block: str,
        src_port: int,
        dst_block: str,
        dst_port: int,
        gain: float = 1.0,
        delay: float = 0.0,
        label: str = "",
        metadata: Optional[Mapping[str, Any]] = None,
    ) -> "BlockDiagram":
        if src_block not in self.blocks:
            raise KeyError(f"HALA_SOURCE_BLOCK_NOT_FOUND: source block '{src_block}' not found")
        if dst_block not in self.blocks:
            raise KeyError(f"HALA_TARGET_BLOCK_NOT_FOUND: target block '{dst_block}' not found")
        self.connections.append(
            Connection(
                source=Port(src_block, int(src_port), "out"),
                target=Port(dst_block, int(dst_port), "in"),
                gain=float(gain),
                delay=float(delay),
                label=label,
                metadata=dict(metadata or {}),
            )
        )
        self._compiled = False
        return self

    def disconnect(self, src_block: str, src_port: int, dst_block: str, dst_port: int) -> "BlockDiagram":
        self.connections = [
            connection
            for connection in self.connections
            if not (
                connection.source.block_name == src_block
                and connection.source.port_index == src_port
                and connection.target.block_name == dst_block
                and connection.target.port_index == dst_port
            )
        ]
        self._compiled = False
        return self

    def set_layout(self, layout_record: LayoutRecord) -> "BlockDiagram":
        self._layout_record = layout_record
        return self

    def set_semantic_card(self, semantic_card: SemanticCard) -> "BlockDiagram":
        self._semantic_card = semantic_card
        return self

    def _frozen_placeholder_blocks(self) -> Tuple[str, ...]:
        return tuple(
            name for name, block in self.blocks.items() if isinstance(block, FrozenBlock)
        )

    def compile(self, *, strict: bool = True) -> Tuple[DiagnosticRecord, ...]:
        self.validate(strict=strict)
        self._execution_order = self._topological_sort()
        self._compiled = True
        if self._layout_record is None:
            self._layout_record = self.auto_layout()
        if self._semantic_card is None:
            self._semantic_card = self._build_default_semantic_card()
        else:
            self._semantic_card = self._refresh_semantic_card(self._semantic_card)
        self._diagnostics = merge_diagnostics(
            self.validate(strict=False),
            self._external_diagnostics,
        )
        return self._diagnostics

    def validate(self, *, strict: bool = True) -> Tuple[DiagnosticRecord, ...]:
        diagnostics: List[DiagnosticRecord] = []
        if not self.blocks:
            empty_diag = _diag(
                "HALA_BLOCK_DIAGRAM_EMPTY",
                DiagnosticSeverity.WARNING,
                "block diagram has no blocks",
                diagram_name=self.name,
            )
            diagnostics.append(empty_diag)
            if strict:
                raise ValueError(f"{empty_diag.code}: {empty_diag.message}")

        seen_targets: Dict[str, int] = {}
        seen_edges: Set[Tuple[str, int, str, int]] = set()
        for connection in self.connections:
            source = self.blocks.get(connection.source.block_name)
            target = self.blocks.get(connection.target.block_name)
            if source is None:
                raise ValueError(
                    f"HALA_SOURCE_BLOCK_NOT_FOUND: source block '{connection.source.block_name}' not found"
                )
            if target is None:
                raise ValueError(
                    f"HALA_TARGET_BLOCK_NOT_FOUND: target block '{connection.target.block_name}' not found"
                )
            if connection.source.port_index < 0 or connection.source.port_index >= source.n_outputs:
                raise ValueError(
                    f"HALA_SOURCE_PORT_OUT_OF_RANGE: port {connection.source.port_index} out of range for '{source.name}'"
                )
            if connection.target.port_index < 0 or connection.target.port_index >= target.n_inputs:
                raise ValueError(
                    f"HALA_TARGET_PORT_OUT_OF_RANGE: port {connection.target.port_index} out of range for '{target.name}'"
                )
            if connection.delay < 0.0:
                raise ValueError("HALA_NEGATIVE_DELAY: connection delay must be >= 0")

            edge_key = (
                connection.source.block_name,
                connection.source.port_index,
                connection.target.block_name,
                connection.target.port_index,
            )
            if edge_key in seen_edges:
                diagnostics.append(
                    _diag(
                        "HALA_DUPLICATE_EDGE",
                        DiagnosticSeverity.WARNING,
                        "duplicate connection edge detected",
                        source=connection.source.key,
                        target=connection.target.key,
                    )
                )
            seen_edges.add(edge_key)
            seen_targets[connection.target.key] = seen_targets.get(connection.target.key, 0) + 1

        for target_key, count in seen_targets.items():
            if count > 1:
                diagnostics.append(
                    _diag(
                        "HALA_MULTI_DRIVER_INPUT",
                        DiagnosticSeverity.INFO,
                        "input port receives multiple driver signals; values are summed",
                        target_port=target_key,
                        source_count=count,
                    )
                )

        diagnostics.extend(self._layout_diagnostics())
        diagnostics.extend(self._semantic_diagnostics())
        return tuple(diagnostics)

    def _layout_diagnostics(self) -> Tuple[DiagnosticRecord, ...]:
        if self._layout_record is None:
            return (
                _diag(
                    "HALA_LAYOUT_AUTO_GENERATED",
                    DiagnosticSeverity.INFO,
                    "layout record not provided; auto-layout will be generated during compile",
                    diagram_name=self.name,
                ),
            )
        node_names = {node.block_name for node in self._layout_record.nodes}
        missing = sorted(name for name in self.blocks if name not in node_names)
        if not missing:
            return ()
        return (
            _diag(
                "HALA_LAYOUT_MISSING_BLOCKS",
                DiagnosticSeverity.WARNING,
                "layout record is missing block placements",
                missing_blocks=missing,
            ),
        )

    def _semantic_diagnostics(self) -> Tuple[DiagnosticRecord, ...]:
        if self._semantic_card is None:
            return (
                _diag(
                    "HALA_SEMANTIC_CARD_AUTO_GENERATED",
                    DiagnosticSeverity.INFO,
                    "semantic card not provided; default semantic card will be generated during compile",
                    diagram_name=self.name,
                ),
            )
        diagnostics: List[DiagnosticRecord] = []
        missing = sorted(
            workflow for workflow in REQUIRED_WORKFLOWS if workflow not in set(self._semantic_card.workflow_bindings)
        )
        if missing:
            diagnostics.append(
                _diag(
                    "HALA_SEMANTIC_WORKFLOW_GAP",
                    DiagnosticSeverity.WARNING,
                    "semantic card does not cover all required workflows",
                    missing_workflows=missing,
                )
            )
        missing_targets = sorted(
            target
            for target in DEFAULT_INTEGRATION_TARGETS
            if target not in set(self._semantic_card.integration_targets)
        )
        if missing_targets:
            diagnostics.append(
                _diag(
                    "HALA_SEMANTIC_INTEGRATION_TARGET_GAP",
                    DiagnosticSeverity.WARNING,
                    "semantic card does not expose all required whole-machine integration targets",
                    missing_integration_targets=missing_targets,
                )
            )
        missing_references = sorted(
            profile
            for profile in DEFAULT_REFERENCE_SYSTEMS
            if profile not in set(self._semantic_card.reference_systems)
        )
        if missing_references:
            diagnostics.append(
                _diag(
                    "HALA_SEMANTIC_REFERENCE_PROFILE_GAP",
                    DiagnosticSeverity.WARNING,
                    "semantic card does not expose all required reference-system profiles",
                    missing_reference_systems=missing_references,
                )
            )
        missing_notes = sorted(
            note for note in REQUIRED_SEMANTIC_NOTES if note not in set(self._semantic_card.notes)
        )
        if missing_notes:
            diagnostics.append(
                _diag(
                    "HALA_SEMANTIC_NOTE_GAP",
                    DiagnosticSeverity.WARNING,
                    "semantic card does not preserve all required freeze-stage explanation notes",
                    missing_notes=missing_notes,
                )
            )
        if not self._semantic_card.public_capabilities:
            diagnostics.append(
                _diag(
                    "HALA_SEMANTIC_PUBLIC_CAPABILITY_GAP",
                    DiagnosticSeverity.WARNING,
                    "semantic card does not declare externally promised capabilities for foundation freeze",
                    diagram_name=self.name,
                )
            )
        if not self._semantic_card.internal_validation_capabilities:
            diagnostics.append(
                _diag(
                    "HALA_SEMANTIC_INTERNAL_VALIDATION_GAP",
                    DiagnosticSeverity.WARNING,
                    "semantic card does not declare internal-only validation capabilities for foundation freeze",
                    diagram_name=self.name,
                )
            )
        if not self._semantic_card.solver_profiles:
            diagnostics.append(
                _diag(
                    "HALA_SEMANTIC_SOLVER_PROFILE_GAP",
                    DiagnosticSeverity.WARNING,
                    "semantic card does not declare solver profiles for foundation freeze",
                    diagram_name=self.name,
                )
            )
        duplicate_formal_declarations = _semantic_card_duplicate_formal_declarations(
            self._semantic_card
        )
        if duplicate_formal_declarations:
            diagnostics.append(
                _diag(
                    "HALA_SEMANTIC_DUPLICATE_FORMAL_DECLARATIONS",
                    DiagnosticSeverity.WARNING,
                    "semantic card repeats formal declarations that must remain unique across foundation freeze",
                    duplicate_formal_declarations=duplicate_formal_declarations,
                    diagram_name=self.name,
                )
            )
        if not self._semantic_card.promotion_path:
            diagnostics.append(
                _diag(
                    "HALA_SEMANTIC_PROMOTION_PATH_GAP",
                    DiagnosticSeverity.WARNING,
                    "semantic card does not declare a capability promotion path beyond foundation freeze",
                    diagram_name=self.name,
                )
            )
        if self._semantic_card.external_bridge_scope and (
            not self._semantic_card.replacement_plan or not self._semantic_card.exit_condition
        ):
            diagnostics.append(
                _diag(
                    "HALA_SEMANTIC_BRIDGE_EXIT_GAP",
                    DiagnosticSeverity.WARNING,
                    "external bridge scope lacks a replacement plan or exit condition",
                    external_bridge_scope=self._semantic_card.external_bridge_scope,
                )
            )
        return tuple(diagnostics)

    def _zero_delay_graph(self) -> Tuple[Dict[str, Set[str]], Dict[str, int]]:
        adjacency: Dict[str, Set[str]] = {name: set() for name in self.blocks}
        in_degree: Dict[str, int] = {name: 0 for name in self.blocks}
        for connection in self.connections:
            if connection.delay > 0.0:
                continue
            source = connection.source.block_name
            target = connection.target.block_name
            target_block = self.blocks[target]
            if not bool(getattr(target_block, "direct_feedthrough", True)):
                continue
            if target not in adjacency[source]:
                adjacency[source].add(target)
                in_degree[target] += 1
        return adjacency, in_degree

    def _connection_graph(self) -> Tuple[Dict[str, Set[str]], Dict[str, int]]:
        adjacency: Dict[str, Set[str]] = {name: set() for name in self.blocks}
        in_degree: Dict[str, int] = {name: 0 for name in self.blocks}
        for connection in self.connections:
            source = connection.source.block_name
            target = connection.target.block_name
            if target not in adjacency[source]:
                adjacency[source].add(target)
                in_degree[target] += 1
        return adjacency, in_degree

    def _topological_order(
        self,
        adjacency: Mapping[str, Set[str]],
        in_degree: Mapping[str, int],
    ) -> Optional[List[str]]:
        pending = {name: int(degree) for name, degree in in_degree.items()}
        queue = [name for name, degree in pending.items() if degree == 0]
        order: List[str] = []
        cursor = 0
        while cursor < len(queue):
            node = queue[cursor]
            cursor += 1
            order.append(node)
            for neighbor in sorted(adjacency[node]):
                pending[neighbor] -= 1
                if pending[neighbor] == 0:
                    queue.append(neighbor)
        if len(order) != len(self.blocks):
            return None
        return order

    def _topological_sort(self) -> List[str]:
        adjacency, in_degree = self._zero_delay_graph()
        order = self._topological_order(adjacency, in_degree)
        if order is None:
            raise ValueError(
                "HALA_ALGEBRAIC_LOOP: algebraic loop detected; insert a delay or memory block "
                f"to break cycle(s): {self.detect_algebraic_loops()}"
            )
        return order

    def detect_algebraic_loops(self) -> List[List[str]]:
        adjacency, _ = self._zero_delay_graph()
        visited: Set[str] = set()
        stack: List[str] = []
        stack_set: Set[str] = set()
        loops: List[List[str]] = []

        def visit(node: str) -> None:
            visited.add(node)
            stack.append(node)
            stack_set.add(node)
            for neighbor in sorted(adjacency[node]):
                if neighbor not in visited:
                    visit(neighbor)
                elif neighbor in stack_set:
                    start = stack.index(neighbor)
                    loop = stack[start:] + [neighbor]
                    if loop not in loops:
                        loops.append(loop)
            stack.pop()
            stack_set.remove(node)

        for block_name in sorted(self.blocks):
            if block_name not in visited:
                visit(block_name)
        return loops

    def get_execution_order(self) -> List[str]:
        if not self._compiled:
            self.compile()
        return list(self._execution_order or [])

    def _port_connection_sets(self) -> Tuple[Set[str], Set[str]]:
        inputs: Set[str] = set()
        outputs: Set[str] = set()
        for connection in self.connections:
            inputs.add(connection.target.key)
            outputs.add(connection.source.key)
        return inputs, outputs

    def boundary_inputs(self) -> Tuple[str, ...]:
        connected_inputs, _ = self._port_connection_sets()
        boundary: List[str] = []
        for block in self.blocks.values():
            for port_index in range(block.n_inputs):
                key = Port(block.name, port_index, "in").key
                if key not in connected_inputs:
                    boundary.append(key)
        return tuple(boundary)

    def boundary_outputs(self) -> Tuple[str, ...]:
        _, connected_outputs = self._port_connection_sets()
        boundary: List[str] = []
        for block in self.blocks.values():
            for port_index in range(block.n_outputs):
                key = Port(block.name, port_index, "out").key
                if key not in connected_outputs:
                    boundary.append(key)
        return tuple(boundary)

    def auto_layout(self) -> LayoutRecord:
        if self.blocks and not self._compiled:
            self.compile()
        full_adjacency, full_in_degree = self._connection_graph()
        order = self._topological_order(full_adjacency, full_in_degree)
        adjacency = full_adjacency
        if order is None:
            adjacency, _ = self._zero_delay_graph()
            order = self._execution_order or list(self.blocks.keys())
        layer: Dict[str, int] = {name: 0 for name in self.blocks}
        for node in order:
            for neighbor in adjacency[node]:
                layer[neighbor] = max(layer[neighbor], layer[node] + 1)

        per_layer: Dict[int, List[str]] = {}
        for block_name in order:
            per_layer.setdefault(layer.get(block_name, 0), []).append(block_name)

        nodes: List[LayoutNodeRecord] = []
        positions: Dict[str, Tuple[float, float, float, float]] = {}
        for layer_index in sorted(per_layer):
            for row_index, block_name in enumerate(per_layer[layer_index]):
                x = 40.0 + layer_index * 240.0
                y = 40.0 + row_index * 140.0
                node = LayoutNodeRecord(block_name=block_name, x=x, y=y, width=180.0, height=88.0, layer=layer_index)
                nodes.append(node)
                positions[block_name] = (node.x, node.y, node.width, node.height)

        wires: List[WireLayoutRecord] = []
        for connection in self.connections:
            sx, sy, sw, sh = positions[connection.source.block_name]
            tx, ty, tw, th = positions[connection.target.block_name]
            start = (sx + sw, sy + sh / 2.0)
            end = (tx, ty + th / 2.0)
            mid_x = (start[0] + end[0]) / 2.0
            wires.append(
                WireLayoutRecord(
                    source_key=connection.source.key,
                    target_key=connection.target.key,
                    vertices=(start, (mid_x, start[1]), (mid_x, end[1]), end),
                )
            )

        max_x = max((node.x + node.width for node in nodes), default=1280.0)
        max_y = max((node.y + node.height for node in nodes), default=720.0)
        viewport = ViewportRecord(
            width=max(max_x + 80.0, 1280.0),
            height=max(max_y + 80.0, 720.0),
            zoom=1.0,
            center_x=max_x / 2.0 if nodes else 0.0,
            center_y=max_y / 2.0 if nodes else 0.0,
        )
        return LayoutRecord(
            version=LAYOUT_RECORD_VERSION,
            layout_id=f"{self.name}_layout",
            diagram_name=self.name,
            canvas_name=f"{self.name}_canvas",
            nodes=tuple(nodes),
            wires=tuple(wires),
            viewport=viewport,
            diagnostics=(),
        )

    def _refresh_semantic_card(self, semantic_card: SemanticCard) -> SemanticCard:
        return replace(
            semantic_card,
            card_id=semantic_card.card_id or f"{self.name}_semantic_card",
            title=semantic_card.title or self.name,
            boundary_inputs=_ordered_unique(self.boundary_inputs()),
            boundary_outputs=_ordered_unique(self.boundary_outputs()),
            notes=_ordered_unique(semantic_card.notes + REQUIRED_SEMANTIC_NOTES),
            workflow_bindings=_ordered_unique(semantic_card.workflow_bindings + REQUIRED_WORKFLOWS),
            public_capabilities=_ordered_unique(semantic_card.public_capabilities),
            internal_validation_capabilities=_ordered_unique(
                semantic_card.internal_validation_capabilities
            ),
            promotion_path=_ordered_unique(semantic_card.promotion_path),
            asset_paths=_ordered_unique(semantic_card.asset_paths + DEFAULT_ASSET_PATHS),
            integration_targets=_ordered_unique(
                semantic_card.integration_targets + DEFAULT_INTEGRATION_TARGETS
            ),
            reference_systems=_ordered_unique(
                semantic_card.reference_systems + DEFAULT_REFERENCE_SYSTEMS
            ),
            solver_profiles=_ordered_unique(semantic_card.solver_profiles),
        )

    def _build_default_semantic_card(self) -> SemanticCard:
        return SemanticCard(
            version=SEMANTIC_CARD_VERSION,
            card_id=f"{self.name}_semantic_card",
            diagram_name=self.name,
            title=self.name,
            summary=(
                "Formal block-diagram entry for model-object modeling, asset loading, "
                "and solver/experiment configuration."
            ),
            notes=REQUIRED_SEMANTIC_NOTES,
            workflow_bindings=REQUIRED_WORKFLOWS,
            public_capabilities=(
                "freeze_block_diagram_object",
                "freeze_connection_topology_table",
                "freeze_layout_record",
                "freeze_semantic_card",
                "serialize_asset_package",
                "run_acceptance_report",
            ),
            internal_validation_capabilities=(
                "hardware_path_benchmark_stub",
                "format_bridge_scope_review",
                "cross_module_integration_probing",
            ),
            promotion_path=(
                "freeze_object_semantics_and_acceptance_samples",
                "promote_first_public_capabilities",
                "resolve_cross_module_coupling",
                "close_performance_path",
            ),
            asset_paths=DEFAULT_ASSET_PATHS,
            reference_systems=DEFAULT_REFERENCE_SYSTEMS,
            integration_targets=DEFAULT_INTEGRATION_TARGETS,
            solver_profiles=("fixed_step_euler", "fixed_step_rk4"),
            boundary_inputs=self.boundary_inputs(),
            boundary_outputs=self.boundary_outputs(),
            acceptance_thresholds=AcceptanceThresholds(),
            diagnostics=(),
        )

    def _build_block_nodes(self) -> Tuple[BlockNodeRecord, ...]:
        nodes: List[BlockNodeRecord] = []
        _, in_degree = self._connection_graph()
        fan_out: Dict[str, int] = {name: 0 for name in self.blocks}
        for connection in self.connections:
            fan_out[connection.source.block_name] += 1
        entry_blocks = tuple(name for name, degree in in_degree.items() if degree == 0)
        exit_blocks = tuple(name for name, degree in fan_out.items() if degree == 0)
        for block_name in self._execution_order or list(self.blocks.keys()):
            block = self.blocks[block_name]
            parameters = _serialized_block_parameters(block)
            block_kind = str(getattr(block, "block_kind", block.__class__.__name__))
            parameter_schema_version = str(
                getattr(
                    block,
                    "parameter_schema_version",
                    BLOCK_DIAGRAM_PARAMETER_SCHEMA_VERSION,
                )
            )
            diagnostics: List[DiagnosticRecord] = []
            if block.n_inputs == 0 and block.n_outputs == 0:
                diagnostics.append(
                    _diag(
                        "HALA_BLOCK_NO_PORTS",
                        DiagnosticSeverity.WARNING,
                        "block declares neither input nor output ports",
                        block_name=block_name,
                    )
                )
            nodes.append(
                BlockNodeRecord(
                    block_name=block.name,
                    display_name=getattr(block, "display_name", block.name),
                    block_kind=block_kind,
                    n_inputs=int(block.n_inputs),
                    n_outputs=int(block.n_outputs),
                    direct_feedthrough=bool(getattr(block, "direct_feedthrough", True)),
                    parameters=parameters,
                    parameter_units=_block_parameter_units(block, parameters),
                    parameter_schema_version=parameter_schema_version,
                    boundary_role=_block_boundary_role(block.name, entry_blocks, exit_blocks),
                    diagnostics=tuple(diagnostics),
                )
            )
        return tuple(nodes)

    def freeze(self) -> BlockDiagramAssetPackage:
        if not self._compiled:
            self.compile()

        fan_in: Dict[str, int] = {name: 0 for name in self.blocks}
        fan_out: Dict[str, int] = {name: 0 for name in self.blocks}
        delayed_edges = 0
        for connection in self.connections:
            fan_in[connection.target.block_name] += 1
            fan_out[connection.source.block_name] += 1
            if connection.delay > 0.0:
                delayed_edges += 1

        _, in_degree = self._connection_graph()
        entry_blocks = tuple(name for name, degree in in_degree.items() if degree == 0)
        exit_blocks = tuple(name for name, degree in fan_out.items() if degree == 0)
        block_object = BlockDiagramObject(
            version=BLOCK_DIAGRAM_OBJECT_VERSION,
            object_id=f"{self.name}_object",
            diagram_name=self.name,
            display_name=self.name,
            schema_version=BLOCK_DIAGRAM_SCHEMA_VERSION,
            stage_name=BLOCK_DIAGRAM_FOUNDATION_STAGE,
            workspace_entry=BLOCK_DIAGRAM_WORKSPACE_ENTRY,
            scheduler_entry=BLOCK_DIAGRAM_SCHEDULER_ENTRY,
            project_entry=BLOCK_DIAGRAM_PROJECT_ENTRY,
            result_package=BLOCK_DIAGRAM_RESULT_PACKAGE,
            cache_package=BLOCK_DIAGRAM_CACHE_PACKAGE,
            regression_package=BLOCK_DIAGRAM_REGRESSION_PACKAGE,
            revision=1,
            blocks=self._build_block_nodes(),
            entry_blocks=entry_blocks,
            exit_blocks=exit_blocks,
            boundary_inputs=self.boundary_inputs(),
            boundary_outputs=self.boundary_outputs(),
            execution_order=tuple(self._execution_order or ()),
            diagnostics=self._diagnostics,
        )
        topology = ConnectionTopologyTable(
            version=CONNECTION_TOPOLOGY_VERSION,
            topology_id=f"{self.name}_topology",
            diagram_name=self.name,
            block_count=len(self.blocks),
            connection_count=len(self.connections),
            connections=tuple(self.connections),
            fan_in=fan_in,
            fan_out=fan_out,
            delayed_edges=delayed_edges,
            diagnostics=self._diagnostics,
        )
        layout = self._layout_record if self._layout_record is not None else self.auto_layout()
        semantic_card = (
            self._refresh_semantic_card(self._semantic_card)
            if self._semantic_card is not None
            else self._build_default_semantic_card()
        )
        self._layout_record = layout
        self._semantic_card = semantic_card
        package = BlockDiagramAssetPackage(
            version=BLOCK_DIAGRAM_PACKAGE_VERSION,
            block_diagram_object=block_object,
            connection_topology_table=topology,
            layout_record=layout,
            semantic_card=semantic_card,
            diagnostics=(),
        )
        return replace(
            package,
            diagnostics=merge_diagnostics(
                self._diagnostics,
                _freeze_contract_diagnostics(package),
                layout.diagnostics,
                semantic_card.diagnostics,
            ),
        )

    def to_package_dict(self) -> Dict[str, Any]:
        return self.freeze().to_dict()

    def to_json(self, *, indent: int = 2) -> str:
        return json.dumps(self.to_package_dict(), indent=indent, ensure_ascii=False)

    def save_package(self, path: str | Path) -> Path:
        destination = Path(path)
        destination.parent.mkdir(parents=True, exist_ok=True)
        destination.write_text(self.to_json(indent=2), encoding="utf-8")
        return destination

    @classmethod
    def from_package_dict(
        cls,
        payload: Mapping[str, Any],
        *,
        block_factory: Optional[Callable[[BlockNodeRecord], Block] | Mapping[str, Callable[..., Block]]] = None,
        require_executable_blocks: bool = False,
    ) -> "BlockDiagram":
        package = BlockDiagramAssetPackage.from_dict(payload)
        package_contract_diagnostics = _freeze_contract_diagnostics(package)
        imported_duplicate_formal_declarations = _semantic_card_duplicate_formal_declarations(
            package.semantic_card
        )
        diagram = cls(
            package.block_diagram_object.diagram_name,
            semantic_card=package.semantic_card,
            layout_record=package.layout_record,
        )

        def build_block(node: BlockNodeRecord) -> Block:
            if block_factory is None:
                return _restore_factory_block(hala_blockdiagram_default_block_factory(node), node)
            if callable(block_factory):
                return _restore_factory_block(block_factory(node), node)
            factory = block_factory.get(node.block_kind) or block_factory.get(node.block_name)
            if factory is None:
                return _restore_factory_block(hala_blockdiagram_default_block_factory(node), node)
            return _restore_factory_block(_build_block_from_factory(factory, node), node)

        load_diagnostics: List[DiagnosticRecord] = []
        frozen_placeholder_blocks: List[str] = []
        for node in package.block_diagram_object.blocks:
            block = build_block(node)
            if isinstance(block, FrozenBlock):
                frozen_placeholder_blocks.append(node.block_name)
                load_diagnostics.append(
                    _diag(
                        "HALA_BLOCK_FACTORY_FROZEN_FALLBACK",
                        DiagnosticSeverity.WARNING,
                        "package loader restored a block as a frozen placeholder because no executable factory is available",
                        block_name=node.block_name,
                        block_kind=node.block_kind,
                    )
                )
            diagram.add_block(block)
        if require_executable_blocks and frozen_placeholder_blocks:
            raise ValueError(
                _executable_factory_gap_message(
                    frozen_placeholder_blocks,
                    source="package restore",
                )
            )
        for connection in package.connection_topology_table.connections:
            diagram.connections.append(connection)
        imported_duplicate_diagnostics: Tuple[DiagnosticRecord, ...] = ()
        if imported_duplicate_formal_declarations:
            imported_duplicate_diagnostics = (
                _diag(
                    "HALA_SEMANTIC_DUPLICATE_FORMAL_DECLARATIONS",
                    DiagnosticSeverity.WARNING,
                    "semantic card repeats formal declarations that must remain unique across foundation freeze",
                    duplicate_formal_declarations=imported_duplicate_formal_declarations,
                    diagram_name=diagram.name,
                ),
                _diag(
                    "HALA_ACCEPTANCE_DUPLICATE_FORMAL_DECLARATIONS",
                    DiagnosticSeverity.WARNING,
                    "semantic card repeats formal declarations that must remain unique across foundation freeze",
                    duplicate_formal_declarations=imported_duplicate_formal_declarations,
                    diagram_name=diagram.name,
                ),
            )
        diagram._external_diagnostics = merge_diagnostics(
            package.diagnostics,
            package_contract_diagnostics,
            tuple(load_diagnostics),
            imported_duplicate_diagnostics,
        )
        diagram.compile()
        return diagram

    @classmethod
    def from_formal_objects(
        cls,
        block_diagram_object: BlockDiagramObject,
        connection_topology_table: ConnectionTopologyTable,
        *,
        layout_record: LayoutRecord,
        semantic_card: SemanticCard,
        diagnostics: Iterable[DiagnosticRecord] = (),
        block_factory: Optional[Callable[[BlockNodeRecord], Block] | Mapping[str, Callable[..., Block]]] = None,
        require_executable_blocks: bool = False,
    ) -> "BlockDiagram":
        package = BlockDiagramAssetPackage(
            version=BLOCK_DIAGRAM_PACKAGE_VERSION,
            block_diagram_object=block_diagram_object,
            connection_topology_table=connection_topology_table,
            layout_record=layout_record,
            semantic_card=semantic_card,
            diagnostics=tuple(diagnostics),
        )
        return cls.from_package_dict(
            package.to_dict(),
            block_factory=block_factory,
            require_executable_blocks=require_executable_blocks,
        )

    @classmethod
    def load_package(
        cls,
        path: str | Path | bytes | Mapping[str, Any],
        *,
        block_factory: Optional[Callable[[BlockNodeRecord], Block] | Mapping[str, Callable[..., Block]]] = None,
        require_executable_blocks: bool = False,
    ) -> "BlockDiagram":
        inline_payload = _inline_package_payload(path)
        if inline_payload is not None:
            return cls.from_package_dict(
                inline_payload,
                block_factory=block_factory,
                require_executable_blocks=require_executable_blocks,
            )

        package_path = Path(path)
        if package_path.exists():
            payload = json.loads(package_path.read_text(encoding="utf-8"))
            return cls.from_package_dict(
                payload,
                block_factory=block_factory,
                require_executable_blocks=require_executable_blocks,
            )

        package = _resolve_frozen_package_reference(path)
        if package is not None:
            return cls.from_package_dict(
                package.to_dict(),
                block_factory=block_factory,
                require_executable_blocks=require_executable_blocks,
            )

        raise FileNotFoundError(f"block-diagram package path is not available: {path}")

    def assess_acceptance(
        self,
        *,
        t_span: Tuple[float, float] = (0.0, 5.0),
        dt: float = 0.01,
        method: str = "euler",
        thresholds: Optional[AcceptanceThresholds] = None,
    ) -> BlockDiagramAcceptanceReport:
        thresholds = thresholds or (
            self._semantic_card.acceptance_thresholds
            if self._semantic_card is not None
            else AcceptanceThresholds()
        )
        compile_start = time.perf_counter()
        self.compile()
        compile_seconds = time.perf_counter() - compile_start
        package = self.freeze()
        diagnostics = list(package.diagnostics)
        frozen_placeholder_blocks = self._frozen_placeholder_blocks()
        block_count = max(len(package.block_diagram_object.blocks), 1)
        total_blocks = len(self.blocks)
        boundary_inputs = len(package.block_diagram_object.boundary_inputs)
        boundary_outputs = len(package.block_diagram_object.boundary_outputs)
        layout_coverage = _safe_ratio(len(package.layout_record.nodes), total_blocks)
        semantic_workflows = set(package.semantic_card.workflow_bindings)
        workflow_coverage = _safe_ratio(
            len(semantic_workflows.intersection(REQUIRED_WORKFLOWS)),
            len(REQUIRED_WORKFLOWS),
        )
        boundary_coverage = 1.0 if boundary_inputs + boundary_outputs > 0 or total_blocks == 0 else 0.8
        entry_alignment = {
            "workspace_entry": package.block_diagram_object.workspace_entry
            == BLOCK_DIAGRAM_WORKSPACE_ENTRY,
            "scheduler_entry": package.block_diagram_object.scheduler_entry
            == BLOCK_DIAGRAM_SCHEDULER_ENTRY,
            "project_entry": package.block_diagram_object.project_entry
            == BLOCK_DIAGRAM_PROJECT_ENTRY,
        }
        for diagnostic in diagnostics:
            field_name = ENTRY_BINDING_DIAGNOSTIC_FIELD_MAP.get(diagnostic.code)
            if field_name is not None:
                entry_alignment[field_name] = False
        entry_coverage = _safe_ratio(
            sum(1.0 for aligned in entry_alignment.values() if aligned),
            len(entry_alignment),
        )
        asset_path_coverage = _safe_ratio(
            len(set(package.semantic_card.asset_paths).intersection(DEFAULT_ASSET_PATHS)),
            len(DEFAULT_ASSET_PATHS),
        )
        integration_target_coverage = _safe_ratio(
            len(set(package.semantic_card.integration_targets).intersection(DEFAULT_INTEGRATION_TARGETS)),
            len(DEFAULT_INTEGRATION_TARGETS),
        )
        functionality_terms = [
            _safe_ratio(block_count, total_blocks if total_blocks > 0 else 1),
            layout_coverage,
            workflow_coverage,
            boundary_coverage,
            entry_coverage,
        ]
        functional_completeness = float(np.clip(np.mean(functionality_terms), 0.0, 1.0))
        if frozen_placeholder_blocks:
            simulation_seconds = 0.0
            total_samples = 0
            total_finite = 0
            nonfinite_signal_count = 0
            numerical_stability = 0.0
            samples_per_second = 0.0
            performance_ceiling = 0.0
            diagnostics.append(
                _diag(
                    "HALA_ACCEPTANCE_EXECUTABLE_BLOCK_FACTORY_GAP",
                    DiagnosticSeverity.WARNING,
                    "asset package restored one or more blocks as frozen placeholders and cannot satisfy the executable asset-loading workflow",
                    diagram_name=self.name,
                    frozen_placeholder_blocks=frozen_placeholder_blocks,
                )
            )
        else:
            simulation_start = time.perf_counter()
            result = self.simulate(t_span=t_span, dt=dt, method=method)
            simulation_seconds = time.perf_counter() - simulation_start
            total_samples = 0
            total_finite = 0
            nonfinite_signal_count = 0
            for signal in result.signals.values():
                array = np.asarray(signal.data, dtype=float)
                finite = np.isfinite(array)
                total_samples += int(array.size)
                total_finite += int(np.count_nonzero(finite))
                if array.size > 0 and not bool(np.all(finite)):
                    nonfinite_signal_count += 1
            numerical_stability = (
                1.0 if total_samples == 0 else _safe_ratio(total_finite, total_samples)
            )
            samples_per_second = max(total_samples, 1) / max(simulation_seconds, 1e-12)
            compile_score = min(
                thresholds.max_compile_seconds / max(compile_seconds, 1e-12),
                1.0,
            )
            simulation_score = min(
                thresholds.max_simulation_seconds / max(simulation_seconds, 1e-12),
                1.0,
            )
            throughput_score = min(
                samples_per_second / max(thresholds.min_samples_per_second, 1e-12),
                1.0,
            )
            performance_ceiling = float(
                np.clip(
                    np.mean(
                        (
                            compile_score,
                            simulation_score,
                            throughput_score,
                            asset_path_coverage,
                            integration_target_coverage,
                        )
                    ),
                    0.0,
                    1.0,
                )
            )
        if entry_coverage < 1.0:
            diagnostics.append(
                _diag(
                    "HALA_ACCEPTANCE_ENTRY_ALIGNMENT_FAIL",
                    DiagnosticSeverity.WARNING,
                    "block diagram object is missing unified workspace scheduler or project entries",
                    entry_coverage=entry_coverage,
                    entry_alignment=entry_alignment,
                )
            )
        if asset_path_coverage < 1.0:
            diagnostics.append(
                _diag(
                    "HALA_ACCEPTANCE_ASSET_PATH_GAP",
                    DiagnosticSeverity.WARNING,
                    "semantic card is missing required formal asset package paths",
                    asset_path_coverage=asset_path_coverage,
                )
            )
        if integration_target_coverage < 1.0:
            diagnostics.append(
                _diag(
                    "HALA_ACCEPTANCE_INTEGRATION_TARGET_GAP",
                    DiagnosticSeverity.WARNING,
                    "semantic card is missing required whole-machine integration targets",
                    integration_target_coverage=integration_target_coverage,
                )
            )
        missing_bridge_exit_plan = package.semantic_card.external_bridge_scope and (
            not package.semantic_card.replacement_plan or not package.semantic_card.exit_condition
        )
        if missing_bridge_exit_plan:
            diagnostics.append(
                _diag(
                    "HALA_ACCEPTANCE_BRIDGE_EXIT_GAP",
                    DiagnosticSeverity.WARNING,
                    "external bridge scope is declared without a replacement plan and exit condition",
                    external_bridge_scope=package.semantic_card.external_bridge_scope,
                )
            )
        if not set(REQUIRED_SEMANTIC_NOTES).issubset(set(package.semantic_card.notes)):
            diagnostics.append(
                _diag(
                    "HALA_ACCEPTANCE_SEMANTIC_NOTE_GAP",
                    DiagnosticSeverity.WARNING,
                    "semantic card is missing required freeze-stage explanation notes",
                    semantic_notes=package.semantic_card.notes,
                )
            )
        if not set(DEFAULT_REFERENCE_SYSTEMS).issubset(set(package.semantic_card.reference_systems)):
            diagnostics.append(
                _diag(
                    "HALA_ACCEPTANCE_REFERENCE_PROFILE_GAP",
                    DiagnosticSeverity.WARNING,
                    "semantic card is missing required reference-system profiles",
                    reference_systems=package.semantic_card.reference_systems,
                )
            )
        if not package.semantic_card.internal_validation_capabilities:
            diagnostics.append(
                _diag(
                    "HALA_ACCEPTANCE_INTERNAL_VALIDATION_GAP",
                    DiagnosticSeverity.WARNING,
                    "semantic card is missing internal-only validation capability declarations for foundation freeze",
                    internal_validation_capabilities=package.semantic_card.internal_validation_capabilities,
                )
            )
        missing_solver_profiles = not package.semantic_card.solver_profiles
        if missing_solver_profiles:
            diagnostics.append(
                _diag(
                    "HALA_ACCEPTANCE_SOLVER_PROFILE_GAP",
                    DiagnosticSeverity.WARNING,
                    "semantic card is missing solver profile declarations for foundation freeze",
                    solver_profiles=package.semantic_card.solver_profiles,
                )
            )
        duplicate_formal_declarations = _semantic_card_duplicate_formal_declarations(
            package.semantic_card
        )
        if duplicate_formal_declarations:
            diagnostics.append(
                _diag(
                    "HALA_ACCEPTANCE_DUPLICATE_FORMAL_DECLARATIONS",
                    DiagnosticSeverity.WARNING,
                    "semantic card repeats formal declarations that must remain unique across foundation freeze",
                    duplicate_formal_declarations=duplicate_formal_declarations,
                )
            )
        has_duplicate_formal_declarations = bool(duplicate_formal_declarations) or any(
            record.code == "HALA_ACCEPTANCE_DUPLICATE_FORMAL_DECLARATIONS"
            for record in diagnostics
        )
        if functional_completeness < thresholds.functional_completeness_min:
            diagnostics.append(
                _diag(
                    "HALA_ACCEPTANCE_FUNCTIONALITY_FAIL",
                    DiagnosticSeverity.WARNING,
                    "functional completeness is below the frozen threshold",
                    functional_completeness=functional_completeness,
                    threshold=thresholds.functional_completeness_min,
                )
            )
        if numerical_stability < thresholds.numerical_stability_min:
            diagnostics.append(
                _diag(
                    "HALA_ACCEPTANCE_STABILITY_FAIL",
                    DiagnosticSeverity.WARNING,
                    "numerical stability is below the frozen threshold",
                    numerical_stability=numerical_stability,
                    threshold=thresholds.numerical_stability_min,
                )
            )
        if performance_ceiling < thresholds.performance_ceiling_min:
            diagnostics.append(
                _diag(
                    "HALA_ACCEPTANCE_PERFORMANCE_FAIL",
                    DiagnosticSeverity.WARNING,
                    "performance ceiling is below the frozen threshold",
                    performance_ceiling=performance_ceiling,
                    threshold=thresholds.performance_ceiling_min,
                )
            )
        if nonfinite_signal_count > thresholds.max_nonfinite_signals:
            diagnostics.append(
                _diag(
                    "HALA_ACCEPTANCE_NONFINITE_SIGNALS",
                    DiagnosticSeverity.WARNING,
                    "simulation result contains too many non-finite signals",
                    nonfinite_signal_count=nonfinite_signal_count,
                    threshold=thresholds.max_nonfinite_signals,
                )
            )
        contract_failures = _has_freeze_contract_failures(diagnostics)
        executable_factory_gap = bool(frozen_placeholder_blocks)
        if contract_failures:
            diagnostics.append(
                _diag(
                    "HALA_ACCEPTANCE_FREEZE_CONTRACT_FAIL",
                    DiagnosticSeverity.WARNING,
                    "frozen package contract contains one or more version, naming, topology, or parameter-schema mismatches",
                    diagram_name=self.name,
                )
            )
        passed = (
            functional_completeness >= thresholds.functional_completeness_min
            and numerical_stability >= thresholds.numerical_stability_min
            and performance_ceiling >= thresholds.performance_ceiling_min
            and nonfinite_signal_count <= thresholds.max_nonfinite_signals
            and not contract_failures
            and not missing_bridge_exit_plan
            and not missing_solver_profiles
            and not has_duplicate_formal_declarations
            and not executable_factory_gap
        )
        return BlockDiagramAcceptanceReport(
            version=ACCEPTANCE_REPORT_VERSION,
            diagram_name=self.name,
            functional_completeness=functional_completeness,
            numerical_stability=numerical_stability,
            performance_ceiling=performance_ceiling,
            compile_seconds=compile_seconds,
            simulation_seconds=simulation_seconds,
            samples_per_second=samples_per_second,
            nonfinite_signal_count=nonfinite_signal_count,
            passed=passed,
            thresholds=thresholds,
            diagnostics=tuple(diagnostics),
        )

    def simulate(
        self,
        t_span: Tuple[float, float] = (0.0, 10.0),
        dt: float = 0.01,
        method: str = "euler",
    ) -> SimulationResult:
        del method
        if dt <= 0.0:
            raise ValueError("HALA_DT_INVALID: dt must be > 0")
        if not self._compiled:
            self.compile()
        frozen_placeholder_blocks = self._frozen_placeholder_blocks()
        if frozen_placeholder_blocks:
            raise ValueError(_executable_factory_gap_message(frozen_placeholder_blocks))

        t0, tf = t_span
        times = np.arange(t0, tf + 0.5 * dt, dt, dtype=float)
        outputs: Dict[str, np.ndarray] = {
            block.name: np.zeros((len(times), block.n_outputs), dtype=float)
            for block in self.blocks.values()
        }
        delay_buffer: Dict[str, List[Tuple[float, np.ndarray]]] = {}

        for block in self.blocks.values():
            if hasattr(block, "reset"):
                block.reset()
            if hasattr(block, "initialize"):
                block.initialize(dt)

        for step_index, current_time in enumerate(times):
            current_outputs: Dict[str, np.ndarray] = {}
            for block_name in self._execution_order or []:
                block = self.blocks[block_name]
                inputs = self._collect_inputs(current_outputs, delay_buffer, current_time, block_name)
                if hasattr(block, "evaluate_output"):
                    output = block.evaluate_output(current_time, inputs)
                else:
                    output = block.update(current_time, inputs)
                output_array = (
                    np.zeros(block.n_outputs, dtype=float)
                    if output is None
                    else np.asarray(output, dtype=float).ravel()
                )
                if output_array.size != block.n_outputs:
                    raise ValueError(
                        f"HALA_BLOCK_OUTPUT_SHAPE: block '{block_name}' returned {output_array.size} outputs "
                        f"but declares {block.n_outputs}"
                    )
                current_outputs[block_name] = output_array
                outputs[block_name][step_index, :] = output_array
                delay_buffer.setdefault(block_name, []).append((float(current_time), output_array.copy()))

            for block_name in self._execution_order or []:
                block = self.blocks[block_name]
                if hasattr(block, "commit_step"):
                    inputs = self._collect_inputs(current_outputs, delay_buffer, current_time, block_name)
                    block.commit_step(current_time, inputs, current_outputs[block_name])

        result = SimulationResult()
        result.time = times
        for block_name, data in outputs.items():
            for port_index in range(data.shape[1]):
                signal_name = f"{block_name}.out[{port_index}]"
                result.add_signal(signal_name, data[:, port_index], times)
        return result

    def _get_delayed_value(
        self,
        buffer: Mapping[str, List[Tuple[float, np.ndarray]]],
        block_name: str,
        port_index: int,
        t: float,
        delay: float,
    ) -> float:
        history = buffer.get(block_name, [])
        if not history:
            return 0.0
        delayed_time = t - delay
        history_times = [item[0] for item in history]
        history_values = [float(item[1][port_index]) for item in history]
        if delayed_time <= history_times[0]:
            return history_values[0]
        if delayed_time >= history_times[-1]:
            return history_values[-1]
        for index in range(len(history_times) - 1):
            left_time = history_times[index]
            right_time = history_times[index + 1]
            if left_time <= delayed_time <= right_time:
                span = max(right_time - left_time, 1e-12)
                alpha = (delayed_time - left_time) / span
                return history_values[index] * (1.0 - alpha) + history_values[index + 1] * alpha
        return history_values[-1]

    def _collect_inputs(
        self,
        current_outputs: Mapping[str, np.ndarray],
        delay_buffer: Mapping[str, List[Tuple[float, np.ndarray]]],
        current_time: float,
        block_name: str,
    ) -> np.ndarray:
        block = self.blocks[block_name]
        inputs = np.zeros(block.n_inputs, dtype=float)
        for connection in self.connections:
            if connection.target.block_name != block_name:
                continue
            value = 0.0
            if connection.delay > 0.0:
                value = self._get_delayed_value(
                    delay_buffer,
                    connection.source.block_name,
                    connection.source.port_index,
                    current_time,
                    connection.delay,
                )
            else:
                source_output = current_outputs.get(connection.source.block_name)
                if source_output is not None:
                    value = float(source_output[connection.source.port_index])
            inputs[connection.target.port_index] += value * connection.gain
        return inputs

    def add_subsystem(
        self,
        name: str,
        sub_diagram: "BlockDiagram",
        n_inputs: int = 1,
        n_outputs: int = 1,
    ) -> "BlockDiagram":
        return self.add_block(SubsystemBlock(name, sub_diagram, n_inputs=n_inputs, n_outputs=n_outputs))

    def __repr__(self) -> str:
        return f"BlockDiagram('{self.name}', blocks={len(self.blocks)}, connections={len(self.connections)})"


class SubsystemBlock(Block):
    def __init__(self, name: str, diagram: BlockDiagram, n_inputs: int = 1, n_outputs: int = 1):
        super().__init__(name, n_inputs=n_inputs, n_outputs=n_outputs)
        self.diagram = diagram
        self.diagram.compile()

    def update(self, t: float, inputs: np.ndarray) -> np.ndarray:
        if inputs.size >= self.n_outputs:
            return np.asarray(inputs[: self.n_outputs], dtype=float)
        output = np.zeros(self.n_outputs, dtype=float)
        output[: inputs.size] = np.asarray(inputs, dtype=float)
        return output


def series(*blocks: Block, name: str = "Series") -> BlockDiagram:
    diagram = BlockDiagram(name)
    for block in blocks:
        diagram.add_block(block)
    for index in range(len(blocks) - 1):
        diagram.connect(blocks[index].name, 0, blocks[index + 1].name, 0)
    diagram.compile()
    return diagram


def parallel(*blocks: Block, name: str = "Parallel") -> BlockDiagram:
    diagram = BlockDiagram(name)
    for block in blocks:
        diagram.add_block(block)
    diagram.compile()
    return diagram


def feedback(forward: Block, feedback_block: Optional[Block] = None, name: str = "Feedback", sign: float = -1.0) -> BlockDiagram:
    diagram = BlockDiagram(name)
    diagram.add_block(forward)
    if feedback_block is not None:
        diagram.add_block(feedback_block)
        diagram.connect(forward.name, 0, feedback_block.name, 0)
        diagram.connect(feedback_block.name, 0, forward.name, 0, gain=sign, delay=1e-10)
    else:
        diagram.connect(forward.name, 0, forward.name, 0, gain=sign, delay=1e-10)
    diagram.compile()
    return diagram


def teaching_blockdiagram_sample(name: str = "BlockDiagramTeachingSample") -> BlockDiagram:
    from hala.simulate.components import Gain, Integrator, Step

    diagram = BlockDiagram(name)
    diagram.add_block(Step("step", step_time=0.5, initial_value=0.0, final_value=1.0))
    diagram.add_block(Gain("gain", K=2.0))
    diagram.add_block(Integrator("integrator", initial_value=0.0))
    diagram.connect("step", 0, "gain", 0)
    diagram.connect("gain", 0, "integrator", 0)
    diagram.set_semantic_card(
        SemanticCard(
            version=SEMANTIC_CARD_VERSION,
            card_id=f"{name}_semantic_card",
            diagram_name=name,
            title=name,
            summary="Teaching sample for formal block-diagram modeling freeze.",
            notes=REQUIRED_SEMANTIC_NOTES,
            workflow_bindings=REQUIRED_WORKFLOWS,
            public_capabilities=(
                "teaching_sample_freeze",
                "builtin_block_package_loading",
                "public_asset_package_export",
                "acceptance_baseline_run",
            ),
            internal_validation_capabilities=("sim_reference_migration_check",),
            promotion_path=("freeze_semantics", "publish_sample", "reuse_in_courseware_and_regression"),
            asset_paths=DEFAULT_ASSET_PATHS,
            reference_systems=DEFAULT_REFERENCE_SYSTEMS,
            integration_targets=DEFAULT_INTEGRATION_TARGETS,
            solver_profiles=("fixed_step_euler",),
            boundary_inputs=(),
            boundary_outputs=(),
            acceptance_thresholds=AcceptanceThresholds(
                functional_completeness_min=0.95,
                numerical_stability_min=1.0,
                performance_ceiling_min=1.0,
                min_samples_per_second=1500.0,
                max_compile_seconds=0.50,
                max_simulation_seconds=1.00,
                max_nonfinite_signals=0,
            ),
        )
    )
    return diagram


def research_blockdiagram_sample(name: str = "MultiDomainResearchReproSample") -> BlockDiagram:
    from hala.simulate.components import Constant, Delay, Gain, Integrator, Sum

    diagram = BlockDiagram(name)
    diagram.add_block(Constant("reference", value=1.0))
    diagram.add_block(Constant("disturbance", value=0.1))
    diagram.add_block(Sum("error_sum", weights=(1.0, -1.0)))
    diagram.add_block(Gain("controller", K=0.8))
    diagram.add_block(Delay("transport", steps=1, initial_value=0.0))
    diagram.add_block(Sum("plant_input", weights=(1.0, 1.0)))
    diagram.add_block(Integrator("plant_state", initial_value=0.0))
    diagram.connect("reference", 0, "error_sum", 0)
    diagram.connect("plant_state", 0, "error_sum", 1)
    diagram.connect("error_sum", 0, "controller", 0)
    diagram.connect("controller", 0, "transport", 0)
    diagram.connect("transport", 0, "plant_input", 0)
    diagram.connect("disturbance", 0, "plant_input", 1)
    diagram.connect("plant_input", 0, "plant_state", 0)
    diagram.set_semantic_card(
        SemanticCard(
            version=SEMANTIC_CARD_VERSION,
            card_id=f"{name}_semantic_card",
            diagram_name=name,
            title=name,
            summary=(
                "Research reproduction sample for multi-domain component libraries and "
                "formal acceptance regression."
            ),
            notes=REQUIRED_SEMANTIC_NOTES,
            workflow_bindings=REQUIRED_WORKFLOWS,
            public_capabilities=(
                "research_sample_freeze",
                "builtin_block_package_loading",
                "topology_and_layout_export",
                "formal_acceptance_regression",
            ),
            internal_validation_capabilities=("hardware_path_roi_review", "format_bridge_exit_plan"),
            promotion_path=(
                "freeze_acceptance_sample",
                "promote_public_research_workflow",
                "close_cross_module_coupling",
                "promote_hardware_benchmarks_if_roi_positive",
            ),
            asset_paths=DEFAULT_ASSET_PATHS,
            reference_systems=DEFAULT_REFERENCE_SYSTEMS,
            integration_targets=DEFAULT_INTEGRATION_TARGETS,
            solver_profiles=("fixed_step_euler", "fixed_step_rk4"),
            boundary_inputs=(),
            boundary_outputs=(),
            external_bridge_scope="temporary_fmi_import_bridge_for_internal_validation",
            replacement_plan="replace bridge with native asset loading before first_usable_capability",
            exit_condition="no public workflow depends on external bridge after foundation_freeze",
            acceptance_thresholds=AcceptanceThresholds(
                functional_completeness_min=0.95,
                numerical_stability_min=1.0,
                performance_ceiling_min=1.0,
                min_samples_per_second=1500.0,
                max_compile_seconds=0.75,
                max_simulation_seconds=1.25,
                max_nonfinite_signals=0,
            ),
        )
    )
    return diagram


def hardware_promotion_blockdiagram_sample(
    name: str = "BlockDiagramHardwarePromotionEvaluation",
) -> BlockDiagram:
    from hala.simulate.components import Constant, Delay, Gain, Integrator, Step, Sum

    diagram = BlockDiagram(name)
    diagram.add_block(Step("realtime_reference", step_time=0.25, initial_value=0.0, final_value=1.0))
    diagram.add_block(Gain("avx2_realtime_lane", K=1.15))
    diagram.add_block(Constant("batch_reference", value=4.0))
    diagram.add_block(Delay("batch_window", steps=2, initial_value=4.0))
    diagram.add_block(Gain("avx512_batch_lane", K=0.35))
    diagram.add_block(Constant("scan_reference", value=2.0))
    diagram.add_block(Delay("scan_queue", steps=1, initial_value=2.0))
    diagram.add_block(Gain("cuda_scan_lane", K=0.55))
    diagram.add_block(Sum("hardware_roi_sum", weights=(1.0, 1.0, 1.0)))
    diagram.add_block(Integrator("roi_accumulator", initial_value=0.0))
    diagram.connect("realtime_reference", 0, "avx2_realtime_lane", 0)
    diagram.connect("avx2_realtime_lane", 0, "hardware_roi_sum", 0)
    diagram.connect("batch_reference", 0, "batch_window", 0)
    diagram.connect("batch_window", 0, "avx512_batch_lane", 0)
    diagram.connect("avx512_batch_lane", 0, "hardware_roi_sum", 1)
    diagram.connect("scan_reference", 0, "scan_queue", 0)
    diagram.connect("scan_queue", 0, "cuda_scan_lane", 0)
    diagram.connect("cuda_scan_lane", 0, "hardware_roi_sum", 2)
    diagram.connect("hardware_roi_sum", 0, "roi_accumulator", 0)
    diagram.set_semantic_card(
        SemanticCard(
            version=SEMANTIC_CARD_VERSION,
            card_id=f"{name}_semantic_card",
            diagram_name=name,
            title=name,
            summary=(
                "Internal hardware-promotion evaluation lane for staged AVX2, AVX-512, "
                "and CUDA ROI validation."
            ),
            notes=REQUIRED_SEMANTIC_NOTES,
            workflow_bindings=REQUIRED_WORKFLOWS,
            public_capabilities=(
                "hardware_promotion_lane_freeze",
                "performance_profile_export",
                "roi_regression_capture",
            ),
            internal_validation_capabilities=(
                "format_bridge_exit_plan",
                "avx2_realtime_component_evaluation",
                "avx512_batch_simulation_evaluation",
                "cuda_parameter_scan_evaluation",
            ),
            promotion_path=(
                "freeze_internal_performance_lane",
                "validate_realtime_component_roi",
                "validate_batch_simulation_roi",
                "validate_parameter_scan_roi",
                "promote_selected_hardware_path",
            ),
            asset_paths=DEFAULT_ASSET_PATHS,
            reference_systems=DEFAULT_REFERENCE_SYSTEMS,
            integration_targets=DEFAULT_INTEGRATION_TARGETS,
            solver_profiles=("fixed_step_euler", "fixed_step_rk4"),
            boundary_inputs=(),
            boundary_outputs=(),
            external_bridge_scope="temporary_fmi_import_bridge_for_internal_validation",
            replacement_plan="replace bridge with native asset loading before first_usable_capability",
            exit_condition="no public workflow depends on external bridge after foundation_freeze",
            acceptance_thresholds=AcceptanceThresholds(
                functional_completeness_min=0.95,
                numerical_stability_min=1.0,
                performance_ceiling_min=1.0,
                min_samples_per_second=1500.0,
                max_compile_seconds=0.75,
                max_simulation_seconds=1.25,
                max_nonfinite_signals=0,
            ),
        )
    )
    return diagram


def _blockdiagram_template_registry(
) -> Dict[str, Tuple[str, str, Optional[Callable[[str], BlockDiagram]], bool]]:
    teaching_description = "Formal teaching sample for block-diagram modeling workflows."
    research_description = "Formal research reproduction sample with closed-loop delay path."
    hardware_description = (
        "Internal hardware-promotion evaluation lane for AVX2, AVX-512, and CUDA ROI review."
    )
    return {
        "teaching_sample": (
            teaching_description,
            "BlockDiagramTeachingSample",
            teaching_blockdiagram_sample,
            True,
        ),
        "blockdiagram_teaching_sample": (
            teaching_description,
            "BlockDiagramTeachingSample",
            teaching_blockdiagram_sample,
            True,
        ),
        "research_sample": (
            research_description,
            "MultiDomainResearchReproSample",
            research_blockdiagram_sample,
            True,
        ),
        "blockdiagram_research_sample": (
            research_description,
            "MultiDomainResearchReproSample",
            research_blockdiagram_sample,
            True,
        ),
        "hardware_promotion_evaluation": (
            hardware_description,
            "BlockDiagramHardwarePromotionEvaluation",
            hardware_promotion_blockdiagram_sample,
            False,
        ),
        "blockdiagram_hardware_promotion_evaluation": (
            hardware_description,
            "BlockDiagramHardwarePromotionEvaluation",
            hardware_promotion_blockdiagram_sample,
            False,
        ),
    }


def available_blockdiagram_templates(*, include_internal: bool = False) -> Dict[str, str]:
    return {
        template_name: description
        for template_name, (description, _, _, is_public) in _blockdiagram_template_registry().items()
        if include_internal or is_public
    }


def build_blockdiagram_template(
    template_name: str,
    *,
    name: Optional[str] = None,
    include_internal: bool = False,
) -> BlockDiagram:
    key = str(template_name).strip().lower()
    registry = _blockdiagram_template_registry()
    if key in registry:
        _, default_name, builder, is_public = registry[key]
        if not is_public and not include_internal:
            raise ValueError(
                "HALA_BLOCKDIAGRAM_TEMPLATE_INTERNAL_ONLY: "
                f"template '{template_name}' is reserved for internal validation during foundation freeze; "
                "pass include_internal=True to acknowledge the internal-only contract"
            )
        if builder is None:
            raise ValueError(
                "HALA_BLOCKDIAGRAM_TEMPLATE_INTERNAL_ONLY: "
                f"template '{template_name}' is reserved for internal validation during foundation freeze"
            )
        return builder(name or default_name)
    raise ValueError(
        f"HALA_UNKNOWN_BLOCKDIAGRAM_TEMPLATE: unknown template '{template_name}'. "
        f"Available templates: {sorted(available_blockdiagram_templates(include_internal=include_internal))}"
    )


__all__ = [
    "ACCEPTANCE_REPORT_VERSION",
    "AcceptanceThresholds",
    "BLOCK_DIAGRAM_OBJECT_VERSION",
    "BLOCK_DIAGRAM_PACKAGE_VERSION",
    "BLOCK_DIAGRAM_PARAMETER_SCHEMA_VERSION",
    "BlockDiagram",
    "BlockDiagramAcceptanceReport",
    "BlockDiagramAssetPackage",
    "BlockDiagramObject",
    "BlockNodeRecord",
    "CONNECTION_TOPOLOGY_VERSION",
    "Connection",
    "ConnectionTopologyTable",
    "FrozenBlock",
    "LAYOUT_RECORD_VERSION",
    "LayoutNodeRecord",
    "LayoutRecord",
    "Port",
    "SEMANTIC_CARD_VERSION",
    "SemanticCard",
    "SubsystemBlock",
    "ViewportRecord",
    "WireLayoutRecord",
    "available_blockdiagram_templates",
    "build_blockdiagram_template",
    "feedback",
    "hardware_promotion_blockdiagram_sample",
    "hala_blockdiagram_default_block_factory",
    "parallel",
    "research_blockdiagram_sample",
    "series",
    "teaching_blockdiagram_sample",
]
