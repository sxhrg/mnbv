"""
Frozen schematic-model objects for the HaLa circuit workflow.
"""

from __future__ import annotations

import json
from dataclasses import dataclass
from functools import lru_cache
from pathlib import Path
from typing import Any, Dict, List, Mapping, Optional, Sequence, Tuple

import numpy as np

from hala._paths import hala_resource_root
from hala.core.foundation import (
    DeviceKind,
    DiagnosticRecord,
    DiagnosticSeverity,
    describe_dense,
    describe_device_buffer,
)
from hala.core.results import merge_diagnostics
from hala.sparse.formats import CSRMatrix
from hala.sparse.graph import connected_components


HALA_CIRCUIT_SCHEMA_VERSION = "hala.circuit.schematic.v1"
HALA_CIRCUIT_STAGE_NAME = "foundation_frozen"
HALA_CIRCUIT_RESULT_OBJECT_PACKAGE = "circuit_result_object_package"
HALA_CIRCUIT_NETLIST_CACHE_PACKAGE = "netlist_solver_cache_package"
HALA_CIRCUIT_REGRESSION_SAMPLE_PACKAGE = "industry_case_regression_sample_package"
HALA_CIRCUIT_SCHEMATIC_OBJECT_ASSET = "circuit_result_object_package/schematic_object"
HALA_CIRCUIT_TOPOLOGY_TABLE_ASSET = "netlist_solver_cache_package/connection_topology_table"
HALA_CIRCUIT_LAYOUT_RECORD_ASSET = "circuit_result_object_package/layout_record"
HALA_CIRCUIT_EXPLANATION_CARD_ASSET = "circuit_result_object_package/explanation_card"
HALA_CIRCUIT_SOLVER_CONDITION_SNAPSHOT_ASSET = (
    "netlist_solver_cache_package/solver_condition_snapshot"
)
HALA_CIRCUIT_WORKSPACE_ENTRY = "hala.workspace.schematic"
HALA_CIRCUIT_SCHEDULER_ENTRY = "hala.scheduler.circuit"
HALA_CIRCUIT_PROJECT_ENTRY = "hala.project.circuit"

_HALA_CIRCUIT_COMPONENT_PREFIXES = {
    "resistor": "R",
    "capacitor": "C",
    "inductor": "L",
    "voltagesource": "V",
    "currentsource": "I",
    "diode": "D",
    "mosfet": "M",
    "opamp": "X",
}

_HALA_CIRCUIT_BOUNDARY_DIRECTIONS = frozenset(
    ("input", "output", "bidirectional", "power", "ground")
)
_HALA_CIRCUIT_NET_BOUNDARY_ROLES = frozenset(("boundary", "internal"))
_HALA_CIRCUIT_REQUIRED_PRIMARY_PARAMETERS = {
    "resistor": "resistance",
    "capacitor": "capacitance",
    "inductor": "inductance",
    "voltagesource": "voltage",
    "currentsource": "current",
}


def _hala_circuit_diagnostic(
    code: str,
    severity: DiagnosticSeverity,
    message: str,
    context: Optional[Mapping[str, Any]] = None,
) -> DiagnosticRecord:
    return DiagnosticRecord(
        code=code,
        severity=severity,
        message=message,
        context={} if context is None else dict(context),
    )


def _hala_circuit_plain(value: Any) -> Any:
    if isinstance(value, tuple):
        return [_hala_circuit_plain(item) for item in value]
    if isinstance(value, list):
        return [_hala_circuit_plain(item) for item in value]
    if isinstance(value, dict):
        return {key: _hala_circuit_plain(item) for key, item in value.items()}
    if isinstance(value, DiagnosticRecord):
        return value.to_dict()
    if hasattr(value, "to_dict"):
        return value.to_dict()
    return value


def _hala_circuit_canonical(value: Any) -> str:
    return json.dumps(_hala_circuit_plain(value), ensure_ascii=True, sort_keys=True)


def _hala_circuit_repo_root() -> Path:
    return hala_resource_root(__file__).parent


def _hala_circuit_builtin_asset_dir() -> Path:
    return hala_resource_root(__file__, "hala-circuit", "freeze-stage")


def _hala_circuit_foundation_asset_path() -> Path:
    return hala_resource_root(
        __file__,
        "hala-circuit",
        "assets",
        "schematic_modeling_foundation_freeze.json",
    )


@lru_cache(maxsize=1)
def _hala_circuit_expected_bridge_replacement_phase() -> str:
    asset_path = _hala_circuit_foundation_asset_path()
    if not asset_path.exists():
        return ""
    try:
        payload = json.loads(asset_path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return ""
    bridge_policy = payload.get("external_bridge_policy", {})
    return str(bridge_policy.get("replacement_phase", "")).strip()


@dataclass(frozen=True)
class HalaCircuitFrozenBoundaryPort:
    name: str
    net_name: str
    role: str
    direction: str

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_plain(self.__dict__)


@dataclass(frozen=True)
class HalaCircuitFrozenComponent:
    identifier: str
    kind: str
    model: str
    nodes: Tuple[str, ...]
    parameters: Mapping[str, float]
    notes: Tuple[str, ...] = ()

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_plain(self.__dict__)


@dataclass(frozen=True)
class HalaCircuitFrozenNet:
    name: str
    kind: str
    boundary_role: str

    def to_dict(self) -> Dict[str, Any]:
        return dict(self.__dict__)


@dataclass(frozen=True)
class HalaCircuitSchematicObject:
    object_id: str
    display_name: str
    schema_version: str
    stage_name: str
    source_format: str
    workspace_entry: str
    project_entry: str
    solver_entry: str
    components: Tuple[HalaCircuitFrozenComponent, ...]
    nets: Tuple[HalaCircuitFrozenNet, ...]
    boundary_ports: Tuple[HalaCircuitFrozenBoundaryPort, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_plain(self.__dict__)

    def component_parameter_matrix(self) -> np.ndarray:
        if not self.components:
            return np.zeros((0, 0), dtype=float)
        keys = sorted({key for component in self.components for key in component.parameters})
        matrix = np.zeros((len(self.components), len(keys)), dtype=float)
        for row, component in enumerate(self.components):
            for col, key in enumerate(keys):
                matrix[row, col] = float(component.parameters.get(key, 0.0))
        return matrix

    def describe_parameter_matrix(
        self,
        *,
        name: Optional[str] = None,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ):
        return describe_dense(
            self.component_parameter_matrix(),
            name=name or f"{self.object_id}_parameter_matrix",
            device_kind=device_kind,
            device_id=device_id,
        )

    def device_buffer(
        self,
        *,
        name: Optional[str] = None,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
        owner: str = "python",
    ):
        return describe_device_buffer(
            self.component_parameter_matrix(),
            name=name or f"{self.object_id}_parameter_matrix",
            device_kind=device_kind,
            device_id=device_id,
            owner=owner,
        )


@dataclass(frozen=True)
class HalaCircuitTopologyBranch:
    branch_id: str
    component_id: str
    source_node: str
    target_node: str
    nominal_weight: float

    def to_dict(self) -> Dict[str, Any]:
        return dict(self.__dict__)


@dataclass(frozen=True)
class HalaCircuitTopologyTable:
    schema_version: str
    node_names: Tuple[str, ...]
    branches: Tuple[HalaCircuitTopologyBranch, ...]
    adjacency: CSRMatrix
    incidence: CSRMatrix
    connected_group_count: int
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return {
            "schema_version": self.schema_version,
            "node_names": list(self.node_names),
            "branches": [branch.to_dict() for branch in self.branches],
            "adjacency": self.adjacency.toarray().tolist(),
            "incidence": self.incidence.toarray().tolist(),
            "connected_group_count": int(self.connected_group_count),
            "diagnostics": [item.to_dict() for item in self.diagnostics],
        }


@dataclass(frozen=True)
class HalaCircuitLayoutPlacement:
    refdes: str
    symbol_name: str
    x_mm: float
    y_mm: float
    rotation_deg: float = 0.0
    mirrored: bool = False
    sheet_name: str = "sheet-1"

    def to_dict(self) -> Dict[str, Any]:
        return dict(self.__dict__)


@dataclass(frozen=True)
class HalaCircuitLayoutWire:
    net_name: str
    x0_mm: float
    y0_mm: float
    x1_mm: float
    y1_mm: float
    sheet_name: str = "sheet-1"

    def to_dict(self) -> Dict[str, Any]:
        return dict(self.__dict__)


@dataclass(frozen=True)
class HalaCircuitLayoutAnnotation:
    label: str
    x_mm: float
    y_mm: float
    sheet_name: str = "sheet-1"

    def to_dict(self) -> Dict[str, Any]:
        return dict(self.__dict__)


@dataclass(frozen=True)
class HalaCircuitLayoutRecord:
    layout_id: str
    schema_version: str
    sheet_name: str
    sheet_size_mm: Tuple[float, float]
    grid_mm: Tuple[float, float]
    placements: Tuple[HalaCircuitLayoutPlacement, ...]
    wires: Tuple[HalaCircuitLayoutWire, ...]
    annotations: Tuple[HalaCircuitLayoutAnnotation, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_plain(self.__dict__)


@dataclass(frozen=True)
class HalaCircuitExplanationCard:
    card_id: str
    schema_version: str
    title: str
    summary: str
    public_promises: Tuple[str, ...]
    internal_only: Tuple[str, ...]
    notes: Tuple[str, ...]
    migration_reference: str
    benchmark_references: Tuple[str, ...]
    external_bridge_provider: str
    replacement_phase: str
    exit_condition: str
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_plain(self.__dict__)


@dataclass(frozen=True)
class HalaCircuitAcceptanceGate:
    functional_threshold: float
    numerical_threshold: float
    performance_threshold: float
    functional_score: float
    numerical_score: float
    performance_score: float
    accepted: bool
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_plain(self.__dict__)


@dataclass(frozen=True)
class HalaCircuitFrozenBundle:
    schematic: HalaCircuitSchematicObject
    topology: HalaCircuitTopologyTable
    layout: HalaCircuitLayoutRecord
    explanation: HalaCircuitExplanationCard
    acceptance: HalaCircuitAcceptanceGate
    result_object_package: str = HALA_CIRCUIT_RESULT_OBJECT_PACKAGE
    netlist_cache_package: str = HALA_CIRCUIT_NETLIST_CACHE_PACKAGE
    regression_sample_package: str = HALA_CIRCUIT_REGRESSION_SAMPLE_PACKAGE
    workspace_entry: str = HALA_CIRCUIT_WORKSPACE_ENTRY
    scheduler_entry: str = HALA_CIRCUIT_SCHEDULER_ENTRY
    project_entry: str = HALA_CIRCUIT_PROJECT_ENTRY
    diagnostics: Tuple[DiagnosticRecord, ...] = ()

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_plain(self.__dict__)

    def to_json(self, *, indent: int = 2) -> str:
        return json.dumps(self.to_dict(), ensure_ascii=True, indent=indent)


def _hala_circuit_component_kind(component: Any) -> str:
    return type(component).__name__.lower()


def _hala_circuit_component_prefix(kind: str) -> str:
    return _HALA_CIRCUIT_COMPONENT_PREFIXES.get(kind, "U")


def _hala_circuit_component_model(component: Any) -> str:
    return getattr(component, "model", "") or getattr(component, "waveform", "") or "builtin"


def _hala_circuit_numeric_parameter(value: Any) -> Optional[float]:
    if isinstance(value, (int, float, np.floating)) and np.isfinite(value):
        return float(value)
    return None


def _hala_circuit_store_parameter(
    parameters: Dict[str, float],
    key: str,
    value: Any,
    *,
    include_zero: bool = True,
) -> None:
    numeric = _hala_circuit_numeric_parameter(value)
    if numeric is None:
        return
    if not include_zero and numeric == 0.0:
        return
    parameters[key] = numeric


def _hala_circuit_component_parameters(component: Any) -> Dict[str, float]:
    kind = _hala_circuit_component_kind(component)
    parameters: Dict[str, float] = {}
    if kind == "resistor":
        _hala_circuit_store_parameter(parameters, "resistance", getattr(component, "resistance", None))
    elif kind == "capacitor":
        _hala_circuit_store_parameter(parameters, "capacitance", getattr(component, "capacitance", None))
        _hala_circuit_store_parameter(
            parameters, "initial_voltage", getattr(component, "initial_voltage", None), include_zero=False
        )
    elif kind == "inductor":
        _hala_circuit_store_parameter(parameters, "inductance", getattr(component, "inductance", None))
        _hala_circuit_store_parameter(
            parameters, "initial_current", getattr(component, "initial_current", None), include_zero=False
        )
    elif kind == "voltagesource":
        _hala_circuit_store_parameter(parameters, "voltage", getattr(component, "voltage", None))
        _hala_circuit_store_parameter(
            parameters, "ac_magnitude", getattr(component, "ac_magnitude", None), include_zero=False
        )
        _hala_circuit_store_parameter(
            parameters, "ac_phase", getattr(component, "ac_phase", None), include_zero=False
        )
        _hala_circuit_store_parameter(
            parameters, "frequency", getattr(component, "frequency", None), include_zero=False
        )
    elif kind == "currentsource":
        _hala_circuit_store_parameter(parameters, "current", getattr(component, "current", None))
        _hala_circuit_store_parameter(
            parameters, "ac_magnitude", getattr(component, "ac_magnitude", None), include_zero=False
        )
        _hala_circuit_store_parameter(
            parameters, "ac_phase", getattr(component, "ac_phase", None), include_zero=False
        )
    elif kind == "diode":
        _hala_circuit_store_parameter(parameters, "saturation_current", getattr(component, "Is", None))
        _hala_circuit_store_parameter(parameters, "thermal_voltage", getattr(component, "Vt", None))
        _hala_circuit_store_parameter(parameters, "ideality_factor", getattr(component, "n", None))
    elif kind == "mosfet":
        _hala_circuit_store_parameter(parameters, "transconductance", getattr(component, "Kn", None))
        _hala_circuit_store_parameter(parameters, "threshold_voltage", getattr(component, "Vth", None))
        _hala_circuit_store_parameter(
            parameters, "channel_length_modulation", getattr(component, "lambda_", None)
        )
    elif kind == "opamp":
        _hala_circuit_store_parameter(parameters, "gain", getattr(component, "gain", None))
        _hala_circuit_store_parameter(parameters, "bandwidth", getattr(component, "bandwidth", None))
        _hala_circuit_store_parameter(parameters, "slew_rate", getattr(component, "slew_rate", None))
    else:
        _hala_circuit_store_parameter(parameters, "value", getattr(component, "value", None))
    return parameters


def _hala_circuit_component_nodes(component: Any) -> Tuple[str, ...]:
    return tuple(str(node) for node in getattr(component, "nodes", ()))


def _hala_circuit_component_notes(component: Any) -> Tuple[str, ...]:
    raw_notes = getattr(component, "notes", ())
    if isinstance(raw_notes, str):
        return (raw_notes,)
    if isinstance(raw_notes, Sequence):
        return tuple(str(note) for note in raw_notes)
    return ()


def _hala_circuit_required_primary_parameter(kind: str) -> Optional[str]:
    return _HALA_CIRCUIT_REQUIRED_PRIMARY_PARAMETERS.get(str(kind).strip().lower())


def _hala_circuit_component_identifier(
    component: Any,
    index: int,
    used_identifiers: set[str],
) -> str:
    kind = _hala_circuit_component_kind(component)
    prefix = _hala_circuit_component_prefix(kind)
    raw_identifier = str(getattr(component, "name", "") or "").strip()
    if raw_identifier:
        candidate = raw_identifier
        if not candidate.upper().startswith(prefix.upper()):
            candidate = f"{prefix}{candidate}"
    else:
        candidate = f"{prefix}{index + 1}"
    if candidate not in used_identifiers:
        used_identifiers.add(candidate)
        return candidate
    suffix = 2
    while f"{candidate}_{suffix}" in used_identifiers:
        suffix += 1
    candidate = f"{candidate}_{suffix}"
    used_identifiers.add(candidate)
    return candidate


def _hala_circuit_component_diagnostics(
    components: Sequence[HalaCircuitFrozenComponent],
) -> Tuple[DiagnosticRecord, ...]:
    diagnostics: List[DiagnosticRecord] = []
    if not components:
        return (
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_SCHEMATIC_EMPTY",
                DiagnosticSeverity.WARNING,
                "schematic object contains no components",
            ),
        )
    seen = set()
    for component in components:
        if component.identifier in seen:
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_COMPONENT_DUPLICATE",
                    DiagnosticSeverity.WARNING,
                    "component identifiers must be unique",
                    {"identifier": component.identifier},
                )
            )
        seen.add(component.identifier)
        if not component.nodes:
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_COMPONENT_UNCONNECTED",
                    DiagnosticSeverity.WARNING,
                    "component has no formal node binding",
                    {"identifier": component.identifier},
                )
            )
        for key, value in component.parameters.items():
            if not np.isfinite(value):
                diagnostics.append(
                    _hala_circuit_diagnostic(
                        "HALA_CIRCUIT_PARAMETER_NONFINITE",
                        DiagnosticSeverity.WARNING,
                        "component parameter contains a non-finite value",
                        {"identifier": component.identifier, "parameter": key},
                    )
                )
    return tuple(diagnostics)


def _hala_circuit_validate_schematic_structure(
    schematic: HalaCircuitSchematicObject,
) -> Tuple[DiagnosticRecord, ...]:
    diagnostics: List[DiagnosticRecord] = []
    metadata_expectations = {
        "schema_version": HALA_CIRCUIT_SCHEMA_VERSION,
        "stage_name": HALA_CIRCUIT_STAGE_NAME,
        "workspace_entry": HALA_CIRCUIT_WORKSPACE_ENTRY,
        "project_entry": HALA_CIRCUIT_PROJECT_ENTRY,
        "solver_entry": "hala.circuit.solver.config",
    }
    for field, expected in metadata_expectations.items():
        actual = str(getattr(schematic, field, ""))
        if actual != expected:
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_SCHEMATIC_METADATA_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "frozen schematic metadata must stay aligned with the foundation-frozen contract",
                    {"field": field, "expected": expected, "actual": actual},
                )
            )
    if not str(schematic.object_id).strip():
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_SCHEMATIC_OBJECT_ID_MISSING",
                DiagnosticSeverity.WARNING,
                "schematic object must publish a stable object identifier",
            )
        )
    if not str(schematic.display_name).strip():
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_SCHEMATIC_DISPLAY_NAME_MISSING",
                DiagnosticSeverity.WARNING,
                "schematic object must publish a display name",
            )
        )
    if not str(schematic.source_format).strip():
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_SCHEMATIC_SOURCE_FORMAT_MISSING",
                DiagnosticSeverity.WARNING,
                "schematic object must record its formal source format",
            )
        )

    nets_by_name: Dict[str, HalaCircuitFrozenNet] = {}
    for net in schematic.nets:
        if not str(net.name).strip():
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_NET_NAME_MISSING",
                    DiagnosticSeverity.WARNING,
                    "every frozen net must have a stable name",
                )
            )
            continue
        if net.name in nets_by_name:
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_NET_DUPLICATE",
                    DiagnosticSeverity.WARNING,
                    "frozen schematic nets must be unique",
                    {"net_name": net.name},
                )
            )
            continue
        nets_by_name[net.name] = net
        if not str(net.kind).strip():
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_NET_KIND_MISSING",
                    DiagnosticSeverity.WARNING,
                    "every frozen net must publish a stable kind",
                    {"net_name": net.name},
                )
            )
        if net.boundary_role not in _HALA_CIRCUIT_NET_BOUNDARY_ROLES:
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_NET_BOUNDARY_ROLE_UNKNOWN",
                    DiagnosticSeverity.WARNING,
                    "frozen schematic nets must use the shared boundary-role vocabulary",
                    {"net_name": net.name, "boundary_role": net.boundary_role},
                )
            )
    ground_net = nets_by_name.get("0")
    if ground_net is not None and ground_net.kind != "ground":
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_GROUND_NET_KIND_MISMATCH",
                DiagnosticSeverity.WARNING,
                "net 0 must be published as a ground net in frozen schematic objects",
                {"kind": ground_net.kind},
            )
        )

    component_ids: set[str] = set()
    for component in schematic.components:
        if not str(component.identifier).strip():
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_COMPONENT_IDENTIFIER_MISSING",
                    DiagnosticSeverity.WARNING,
                    "every frozen component must have a stable identifier",
                )
            )
        elif component.identifier in component_ids:
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_COMPONENT_DUPLICATE",
                    DiagnosticSeverity.WARNING,
                    "component identifiers must be unique",
                    {"identifier": component.identifier},
                )
            )
        else:
            component_ids.add(component.identifier)
        if not str(component.kind).strip():
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_COMPONENT_KIND_MISSING",
                    DiagnosticSeverity.WARNING,
                    "every frozen component must publish a stable kind",
                    {"identifier": component.identifier},
                )
            )
        if not component.nodes:
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_COMPONENT_UNCONNECTED",
                    DiagnosticSeverity.WARNING,
                    "component has no formal node binding",
                    {"identifier": component.identifier},
                )
            )
        for node_name in component.nodes:
            if node_name not in nets_by_name:
                diagnostics.append(
                    _hala_circuit_diagnostic(
                        "HALA_CIRCUIT_COMPONENT_NODE_UNKNOWN",
                        DiagnosticSeverity.WARNING,
                        "component terminals must bind to frozen schematic nets",
                        {"identifier": component.identifier, "net_name": node_name},
                    )
                )
        for parameter_key, parameter_value in component.parameters.items():
            if not np.isfinite(parameter_value):
                diagnostics.append(
                    _hala_circuit_diagnostic(
                        "HALA_CIRCUIT_PARAMETER_NONFINITE",
                        DiagnosticSeverity.WARNING,
                        "component parameter contains a non-finite value",
                        {"identifier": component.identifier, "parameter": parameter_key},
                    )
                )
        required_parameter = _hala_circuit_required_primary_parameter(component.kind)
        if required_parameter is not None and required_parameter not in component.parameters:
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_PARAMETER_PRIMARY_KEY_MISSING",
                    DiagnosticSeverity.WARNING,
                    "component must publish its frozen primary parameter key instead of relying on generic bridge values",
                    {
                        "identifier": component.identifier,
                        "kind": component.kind,
                        "required_parameter": required_parameter,
                        "parameter_keys": tuple(sorted(component.parameters)),
                    },
                )
            )

    boundary_port_names: set[str] = set()
    if not schematic.boundary_ports:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_BOUNDARY_MISSING",
                DiagnosticSeverity.WARNING,
                "schematic object has no formal boundary ports",
            )
        )
    for port in schematic.boundary_ports:
        if not str(port.name).strip():
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_BOUNDARY_NAME_MISSING",
                    DiagnosticSeverity.WARNING,
                    "every frozen boundary port must have a stable name",
                )
            )
        elif port.name in boundary_port_names:
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_BOUNDARY_DUPLICATE",
                    DiagnosticSeverity.WARNING,
                    "boundary port names must be unique",
                    {"port_name": port.name},
                )
            )
        else:
            boundary_port_names.add(port.name)
        if port.net_name not in nets_by_name:
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_BOUNDARY_NET_UNKNOWN",
                    DiagnosticSeverity.WARNING,
                    "boundary ports must bind to existing frozen nets",
                    {"port_name": port.name, "net_name": port.net_name},
                )
            )
        else:
            net = nets_by_name[port.net_name]
            if net.boundary_role != "boundary":
                diagnostics.append(
                    _hala_circuit_diagnostic(
                        "HALA_CIRCUIT_BOUNDARY_NET_ROLE_MISMATCH",
                        DiagnosticSeverity.WARNING,
                        "boundary ports must bind to nets marked as boundary nets",
                        {
                            "port_name": port.name,
                            "net_name": port.net_name,
                            "boundary_role": net.boundary_role,
                        },
                    )
                )
        if port.direction not in _HALA_CIRCUIT_BOUNDARY_DIRECTIONS:
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_BOUNDARY_DIRECTION_UNKNOWN",
                    DiagnosticSeverity.WARNING,
                    "boundary ports must use the shared direction vocabulary",
                    {"port_name": port.name, "direction": port.direction},
                )
            )
        if port.direction == "ground" and port.net_name != "0":
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_BOUNDARY_GROUND_NET_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "ground boundary ports must bind to net 0 in frozen bundles",
                    {"port_name": port.name, "net_name": port.net_name},
                )
            )
        if not str(port.role).strip():
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_BOUNDARY_ROLE_MISSING",
                    DiagnosticSeverity.WARNING,
                    "boundary ports must publish a stable role",
                    {"port_name": port.name},
                )
            )

    return tuple(diagnostics)


def _hala_circuit_validate_topology_structure(
    schematic: HalaCircuitSchematicObject,
    topology: HalaCircuitTopologyTable,
) -> Tuple[DiagnosticRecord, ...]:
    diagnostics: List[DiagnosticRecord] = []
    if not str(topology.schema_version).strip():
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_TOPOLOGY_SCHEMA_VERSION_MISSING",
                DiagnosticSeverity.WARNING,
                "topology tables must publish a formal schema version during freeze",
            )
        )
    elif topology.schema_version != HALA_CIRCUIT_SCHEMA_VERSION:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_TOPOLOGY_SCHEMA_VERSION_MISMATCH",
                DiagnosticSeverity.WARNING,
                "topology tables must stay aligned with the frozen schematic schema version",
                {
                    "schema_version": topology.schema_version,
                    "expected_schema_version": HALA_CIRCUIT_SCHEMA_VERSION,
                },
            )
        )
    node_names = tuple(str(name) for name in topology.node_names)
    node_name_set = set(node_names)
    schematic_net_names = tuple(net.name for net in schematic.nets)
    schematic_net_name_set = set(schematic_net_names)
    if len(node_name_set) != len(node_names):
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_TOPOLOGY_NODE_DUPLICATE",
                DiagnosticSeverity.WARNING,
                "topology node names must be unique",
                {"node_names": node_names},
            )
        )
    if node_names != schematic_net_names:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_TOPOLOGY_NODE_ORDER_MISMATCH",
                DiagnosticSeverity.WARNING,
                "topology node ordering must stay aligned with the frozen schematic net ordering",
                {"topology_node_names": node_names, "schematic_net_names": schematic_net_names},
            )
        )
    if node_name_set != schematic_net_name_set:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_TOPOLOGY_NODE_SET_MISMATCH",
                DiagnosticSeverity.WARNING,
                "topology node names must match the frozen schematic net set",
                {
                    "topology_node_names": node_names,
                    "schematic_net_names": schematic_net_names,
                },
            )
        )

    component_ids = {component.identifier for component in schematic.components}
    branch_ids: set[str] = set()
    for branch in topology.branches:
        if not str(branch.branch_id).strip():
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_TOPOLOGY_BRANCH_ID_MISSING",
                    DiagnosticSeverity.WARNING,
                    "every topology branch must have a stable identifier",
                )
            )
        elif branch.branch_id in branch_ids:
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_TOPOLOGY_BRANCH_DUPLICATE",
                    DiagnosticSeverity.WARNING,
                    "topology branch identifiers must be unique",
                    {"branch_id": branch.branch_id},
                )
            )
        else:
            branch_ids.add(branch.branch_id)
        if branch.component_id not in component_ids:
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_TOPOLOGY_BRANCH_COMPONENT_UNKNOWN",
                    DiagnosticSeverity.WARNING,
                    "topology branches must reference frozen schematic components",
                    {"branch_id": branch.branch_id, "component_id": branch.component_id},
                )
            )
        if branch.source_node not in node_name_set or branch.target_node not in node_name_set:
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_TOPOLOGY_BRANCH_NODE_UNKNOWN",
                    DiagnosticSeverity.WARNING,
                    "topology branches must reference frozen topology nodes",
                    {
                        "branch_id": branch.branch_id,
                        "source_node": branch.source_node,
                        "target_node": branch.target_node,
                    },
                )
            )
        if not np.isfinite(branch.nominal_weight):
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_TOPOLOGY_BRANCH_WEIGHT_NONFINITE",
                    DiagnosticSeverity.WARNING,
                    "topology branches must carry a finite nominal weight",
                    {"branch_id": branch.branch_id},
                )
            )

    expected_node_count = len(node_names)
    expected_branch_count = len(topology.branches)
    if topology.adjacency.shape != (expected_node_count, expected_node_count):
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_TOPOLOGY_ADJACENCY_SHAPE_MISMATCH",
                DiagnosticSeverity.WARNING,
                "adjacency matrix shape must match the frozen topology node count",
                {
                    "shape": topology.adjacency.shape,
                    "expected_shape": (expected_node_count, expected_node_count),
                },
            )
        )
    if topology.incidence.shape != (expected_node_count, expected_branch_count):
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_TOPOLOGY_INCIDENCE_SHAPE_MISMATCH",
                DiagnosticSeverity.WARNING,
                "incidence matrix shape must match the frozen topology node and branch counts",
                {
                    "shape": topology.incidence.shape,
                    "expected_shape": (expected_node_count, expected_branch_count),
                },
            )
        )
    if topology.adjacency.shape[0] == topology.adjacency.shape[1]:
        expected_group_count, _ = connected_components(topology.adjacency)
        if int(expected_group_count) != int(topology.connected_group_count):
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_TOPOLOGY_CONNECTED_GROUP_STALE",
                    DiagnosticSeverity.WARNING,
                    "stored connected-group evidence is stale relative to the adjacency matrix",
                    {
                        "expected_connected_groups": int(expected_group_count),
                        "stored_connected_groups": int(topology.connected_group_count),
                    },
                )
            )

    return tuple(diagnostics)


def _hala_circuit_validate_layout_structure(
    schematic: HalaCircuitSchematicObject,
    layout: HalaCircuitLayoutRecord,
) -> Tuple[DiagnosticRecord, ...]:
    diagnostics: List[DiagnosticRecord] = []
    component_ids = {component.identifier for component in schematic.components}
    net_names = {net.name for net in schematic.nets}

    if not str(layout.schema_version).strip():
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_LAYOUT_SCHEMA_VERSION_MISSING",
                DiagnosticSeverity.WARNING,
                "layout records must publish a formal schema version during freeze",
            )
        )
    elif layout.schema_version != HALA_CIRCUIT_SCHEMA_VERSION:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_LAYOUT_SCHEMA_VERSION_MISMATCH",
                DiagnosticSeverity.WARNING,
                "layout records must stay aligned with the frozen schematic schema version",
                {
                    "schema_version": layout.schema_version,
                    "expected_schema_version": HALA_CIRCUIT_SCHEMA_VERSION,
                },
            )
        )
    if not str(layout.layout_id).strip():
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_LAYOUT_ID_MISSING",
                DiagnosticSeverity.WARNING,
                "layout record must publish a stable layout identifier",
            )
        )
    if not str(layout.sheet_name).strip():
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_LAYOUT_SHEET_NAME_MISSING",
                DiagnosticSeverity.WARNING,
                "layout record must publish a stable sheet name",
            )
        )
    for field, value in (
        ("sheet_width_mm", layout.sheet_size_mm[0] if len(layout.sheet_size_mm) >= 1 else np.nan),
        ("sheet_height_mm", layout.sheet_size_mm[1] if len(layout.sheet_size_mm) >= 2 else np.nan),
        ("grid_x_mm", layout.grid_mm[0] if len(layout.grid_mm) >= 1 else np.nan),
        ("grid_y_mm", layout.grid_mm[1] if len(layout.grid_mm) >= 2 else np.nan),
    ):
        if not np.isfinite(value) or float(value) <= 0.0:
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_LAYOUT_METRIC_INVALID",
                    DiagnosticSeverity.WARNING,
                    "layout sheet and grid metrics must stay finite and positive",
                    {"field": field, "value": value},
                )
            )

    placed_component_ids: set[str] = set()
    placement_ids: set[str] = set()
    for placement in layout.placements:
        if placement.refdes in placement_ids:
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_LAYOUT_PLACEMENT_DUPLICATE",
                    DiagnosticSeverity.WARNING,
                    "layout placements must be unique per component",
                    {"refdes": placement.refdes},
                )
            )
        else:
            placement_ids.add(placement.refdes)
        if placement.refdes not in component_ids:
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_LAYOUT_COMPONENT_UNKNOWN",
                    DiagnosticSeverity.WARNING,
                    "layout placements must reference frozen schematic components",
                    {"refdes": placement.refdes},
                )
            )
        else:
            placed_component_ids.add(placement.refdes)
        if placement.sheet_name != layout.sheet_name:
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_LAYOUT_SHEET_NAME_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "placement sheet names must align with the frozen layout sheet name",
                    {
                        "refdes": placement.refdes,
                        "placement_sheet_name": placement.sheet_name,
                        "layout_sheet_name": layout.sheet_name,
                    },
                )
            )
        for field, value in (
            ("x_mm", placement.x_mm),
            ("y_mm", placement.y_mm),
            ("rotation_deg", placement.rotation_deg),
        ):
            if not np.isfinite(value):
                diagnostics.append(
                    _hala_circuit_diagnostic(
                        "HALA_CIRCUIT_LAYOUT_PLACEMENT_VALUE_NONFINITE",
                        DiagnosticSeverity.WARNING,
                        "layout placements must carry finite coordinates and rotation",
                        {"refdes": placement.refdes, "field": field},
                    )
                )

    wired_net_names: set[str] = set()
    for wire in layout.wires:
        if wire.net_name not in net_names:
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_LAYOUT_WIRE_NET_UNKNOWN",
                    DiagnosticSeverity.WARNING,
                    "layout wires must reference frozen schematic nets",
                    {"net_name": wire.net_name},
                )
            )
        else:
            wired_net_names.add(wire.net_name)
        if wire.sheet_name != layout.sheet_name:
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_LAYOUT_WIRE_SHEET_NAME_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "wire sheet names must align with the frozen layout sheet name",
                    {
                        "net_name": wire.net_name,
                        "wire_sheet_name": wire.sheet_name,
                        "layout_sheet_name": layout.sheet_name,
                    },
                )
            )
        for field, value in (
            ("x0_mm", wire.x0_mm),
            ("y0_mm", wire.y0_mm),
            ("x1_mm", wire.x1_mm),
            ("y1_mm", wire.y1_mm),
        ):
            if not np.isfinite(value):
                diagnostics.append(
                    _hala_circuit_diagnostic(
                        "HALA_CIRCUIT_LAYOUT_WIRE_VALUE_NONFINITE",
                        DiagnosticSeverity.WARNING,
                        "layout wires must carry finite coordinates",
                        {"net_name": wire.net_name, "field": field},
                    )
                )

    for annotation in layout.annotations:
        if annotation.sheet_name != layout.sheet_name:
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_LAYOUT_ANNOTATION_SHEET_NAME_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "annotation sheet names must align with the frozen layout sheet name",
                    {
                        "label": annotation.label,
                        "annotation_sheet_name": annotation.sheet_name,
                        "layout_sheet_name": layout.sheet_name,
                    },
                )
            )
        if not str(annotation.label).strip():
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_LAYOUT_ANNOTATION_LABEL_MISSING",
                    DiagnosticSeverity.WARNING,
                    "layout annotations must publish a stable label",
                )
            )
        for field, value in (("x_mm", annotation.x_mm), ("y_mm", annotation.y_mm)):
            if not np.isfinite(value):
                diagnostics.append(
                    _hala_circuit_diagnostic(
                        "HALA_CIRCUIT_LAYOUT_ANNOTATION_VALUE_NONFINITE",
                        DiagnosticSeverity.WARNING,
                        "layout annotations must carry finite coordinates",
                        {"label": annotation.label, "field": field},
                    )
                )

    missing_placements = tuple(sorted(component_ids - placed_component_ids))
    if missing_placements:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_LAYOUT_PLACEMENT_MISSING",
                DiagnosticSeverity.WARNING,
                "layout record must cover every frozen schematic component",
                {"missing_components": missing_placements},
            )
        )
    missing_wires = tuple(sorted(net_names - wired_net_names))
    if missing_wires:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_LAYOUT_WIRE_MISSING",
                DiagnosticSeverity.WARNING,
                "layout record must cover every frozen schematic net",
                {"missing_nets": missing_wires},
            )
        )

    return tuple(diagnostics)


def _hala_circuit_validate_explanation_structure(
    explanation: HalaCircuitExplanationCard,
) -> Tuple[DiagnosticRecord, ...]:
    diagnostics: List[DiagnosticRecord] = []
    expected_bridge_phase = _hala_circuit_expected_bridge_replacement_phase()
    if not str(explanation.schema_version).strip():
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_EXPLANATION_SCHEMA_VERSION_MISSING",
                DiagnosticSeverity.WARNING,
                "explanation cards must publish a formal schema version during freeze",
            )
        )
    elif explanation.schema_version != HALA_CIRCUIT_SCHEMA_VERSION:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_EXPLANATION_SCHEMA_VERSION_MISMATCH",
                DiagnosticSeverity.WARNING,
                "explanation cards must stay aligned with the frozen schematic schema version",
                {
                    "schema_version": explanation.schema_version,
                    "expected_schema_version": HALA_CIRCUIT_SCHEMA_VERSION,
                },
            )
        )
    if not str(explanation.card_id).strip():
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_EXPLANATION_CARD_ID_MISSING",
                DiagnosticSeverity.WARNING,
                "explanation cards must publish a stable card identifier",
            )
        )
    if not str(explanation.title).strip():
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_EXPLANATION_TITLE_MISSING",
                DiagnosticSeverity.WARNING,
                "explanation cards must publish a title",
            )
        )
    if not str(explanation.summary).strip():
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_EXPLANATION_SUMMARY_MISSING",
                DiagnosticSeverity.WARNING,
                "explanation cards must publish a formal summary",
            )
        )
    if not explanation.public_promises:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_EXPLANATION_PUBLIC_PROMISES_MISSING",
                DiagnosticSeverity.WARNING,
                "explanation cards must separate public promises from internal notes",
            )
        )
    if not str(explanation.migration_reference).strip():
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_EXPLANATION_MIGRATION_REFERENCE_MISSING",
                DiagnosticSeverity.WARNING,
                "explanation cards must record the workflow migration reference",
            )
        )
    benchmark_reference_set = {str(item) for item in explanation.benchmark_references}
    missing_benchmark_references = tuple(
        sorted({"PSpice", "MATLAB Simscape Electrical"} - benchmark_reference_set)
    )
    if missing_benchmark_references:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_EXPLANATION_BENCHMARK_REFERENCE_MISSING",
                DiagnosticSeverity.WARNING,
                "explanation cards must keep PSpice and MATLAB Simscape Electrical as benchmark references during freeze",
                {"missing_references": missing_benchmark_references},
            )
        )
    if explanation.external_bridge_provider:
        if not str(explanation.replacement_phase).strip():
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_EXPLANATION_BRIDGE_PHASE_MISSING",
                    DiagnosticSeverity.WARNING,
                    "external bridge usage must record a replacement phase",
                    {"provider": explanation.external_bridge_provider},
                )
            )
        elif expected_bridge_phase and explanation.replacement_phase != expected_bridge_phase:
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_EXPLANATION_BRIDGE_PHASE_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "external bridge replacement stage must align with the frozen bridge-exit policy",
                    {
                        "provider": explanation.external_bridge_provider,
                        "replacement_phase": explanation.replacement_phase,
                        "expected_replacement_phase": expected_bridge_phase,
                    },
                )
            )
        if not str(explanation.exit_condition).strip():
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_EXPLANATION_BRIDGE_EXIT_MISSING",
                    DiagnosticSeverity.WARNING,
                    "external bridge usage must record an exit condition",
                    {"provider": explanation.external_bridge_provider},
                )
            )
    if not explanation.external_bridge_provider and (
        str(explanation.replacement_phase).strip() or str(explanation.exit_condition).strip()
    ):
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_EXPLANATION_BRIDGE_FIELDS_UNUSED",
                DiagnosticSeverity.WARNING,
                "bridge replacement data should stay empty when no external bridge is in use",
                {
                    "replacement_phase": explanation.replacement_phase,
                    "exit_condition": explanation.exit_condition,
                },
            )
        )
    return tuple(diagnostics)


def _hala_circuit_validate_acceptance_structure(
    acceptance: HalaCircuitAcceptanceGate,
) -> Tuple[DiagnosticRecord, ...]:
    diagnostics: List[DiagnosticRecord] = []
    for field, value in (
        ("functional_threshold", acceptance.functional_threshold),
        ("numerical_threshold", acceptance.numerical_threshold),
        ("performance_threshold", acceptance.performance_threshold),
        ("functional_score", acceptance.functional_score),
        ("numerical_score", acceptance.numerical_score),
        ("performance_score", acceptance.performance_score),
    ):
        if not np.isfinite(value):
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_ACCEPTANCE_VALUE_NONFINITE",
                    DiagnosticSeverity.WARNING,
                    "acceptance thresholds and scores must stay finite",
                    {"field": field},
                )
            )
            continue
        if value < 0.0 or value > 1.0:
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_ACCEPTANCE_VALUE_RANGE_INVALID",
                    DiagnosticSeverity.WARNING,
                    "acceptance thresholds and scores must stay within the normalized [0, 1] range",
                    {"field": field, "value": value},
                )
            )
    return tuple(diagnostics)


def _hala_circuit_required_nets(
    components: Sequence[HalaCircuitFrozenComponent],
    boundary_ports: Sequence[HalaCircuitFrozenBoundaryPort],
) -> Tuple[HalaCircuitFrozenNet, ...]:
    net_names: List[str] = ["0"]
    for component in components:
        for node in component.nodes:
            if node not in net_names:
                net_names.append(node)
    for port in boundary_ports:
        if port.net_name not in net_names:
            net_names.append(port.net_name)

    nets = []
    for name in net_names:
        if name == "0":
            nets.append(HalaCircuitFrozenNet(name=name, kind="ground", boundary_role="boundary"))
        elif any(port.net_name == name for port in boundary_ports):
            nets.append(HalaCircuitFrozenNet(name=name, kind="signal", boundary_role="boundary"))
        else:
            nets.append(HalaCircuitFrozenNet(name=name, kind="signal", boundary_role="internal"))
    return tuple(nets)


def hala_circuit_build_schematic_object(
    circuit: Any,
    *,
    object_id: Optional[str] = None,
    display_name: Optional[str] = None,
    boundary_ports: Optional[Sequence[Mapping[str, str]]] = None,
) -> HalaCircuitSchematicObject:
    used_identifiers: set[str] = set()
    components = tuple(
        HalaCircuitFrozenComponent(
            identifier=_hala_circuit_component_identifier(component, index, used_identifiers),
            kind=_hala_circuit_component_kind(component),
            model=_hala_circuit_component_model(component),
            nodes=_hala_circuit_component_nodes(component),
            parameters=_hala_circuit_component_parameters(component),
            notes=_hala_circuit_component_notes(component),
        )
        for index, component in enumerate(getattr(circuit, "components", ()))
    )

    if boundary_ports is None:
        boundary_port_items = []
        if components and components[0].nodes:
            boundary_port_items.append(
                {"name": "INPUT", "net_name": components[0].nodes[0], "role": "system_boundary", "direction": "input"}
            )
        boundary_port_items.append(
            {"name": "GROUND", "net_name": "0", "role": "system_boundary", "direction": "ground"}
        )
    else:
        boundary_port_items = list(boundary_ports)

    frozen_boundary_ports = tuple(
        HalaCircuitFrozenBoundaryPort(
            name=str(item["name"]),
            net_name=str(item["net_name"]),
            role=str(item.get("role", "system_boundary")),
            direction=str(item.get("direction", "bidirectional")),
        )
        for item in boundary_port_items
    )
    diagnostics = list(_hala_circuit_component_diagnostics(components))
    if not frozen_boundary_ports:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_BOUNDARY_MISSING",
                DiagnosticSeverity.WARNING,
                "schematic object has no formal boundary ports",
            )
        )

    return HalaCircuitSchematicObject(
        object_id=object_id or f"{getattr(circuit, 'name', 'circuit').lower().replace(' ', '_')}_schematic",
        display_name=display_name or getattr(circuit, "name", "Circuit"),
        schema_version=HALA_CIRCUIT_SCHEMA_VERSION,
        stage_name=HALA_CIRCUIT_STAGE_NAME,
        source_format="hala.circuit.Circuit",
        workspace_entry=HALA_CIRCUIT_WORKSPACE_ENTRY,
        project_entry=HALA_CIRCUIT_PROJECT_ENTRY,
        solver_entry="hala.circuit.solver.config",
        components=components,
        nets=_hala_circuit_required_nets(components, frozen_boundary_ports),
        boundary_ports=frozen_boundary_ports,
        diagnostics=tuple(diagnostics),
    )


def hala_circuit_build_topology_table(
    schematic: HalaCircuitSchematicObject,
) -> HalaCircuitTopologyTable:
    node_names = tuple(net.name for net in schematic.nets)
    node_index = {name: idx for idx, name in enumerate(node_names)}
    branches: List[HalaCircuitTopologyBranch] = []

    for component in schematic.components:
        if len(component.nodes) == 1:
            source = component.nodes[0]
            target_nodes = ("0",)
        else:
            source = component.nodes[0]
            target_nodes = component.nodes[1:]
        for offset, target in enumerate(target_nodes):
            branches.append(
                HalaCircuitTopologyBranch(
                    branch_id=f"{component.identifier}_{offset}",
                    component_id=component.identifier,
                    source_node=source,
                    target_node=target,
                    nominal_weight=float(next(iter(component.parameters.values()), 1.0)),
                )
            )

    adjacency_dense = np.zeros((len(node_names), len(node_names)), dtype=float)
    incidence_dense = np.zeros((len(node_names), len(branches)), dtype=float)
    for col, branch in enumerate(branches):
        source = node_index[branch.source_node]
        target = node_index[branch.target_node]
        adjacency_dense[source, target] += 1.0
        adjacency_dense[target, source] += 1.0
        incidence_dense[source, col] += 1.0
        incidence_dense[target, col] -= 1.0

    adjacency = CSRMatrix.from_dense(adjacency_dense)
    incidence = CSRMatrix.from_dense(incidence_dense)
    group_count, _ = connected_components(adjacency)
    diagnostics: List[DiagnosticRecord] = []
    if not branches:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_TOPOLOGY_EMPTY",
                DiagnosticSeverity.WARNING,
                "topology table contains no branches",
            )
        )
    if group_count > 1:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_TOPOLOGY_DISCONNECTED",
                DiagnosticSeverity.WARNING,
                "topology table contains disconnected net groups",
                {"connected_groups": int(group_count)},
            )
        )

    return HalaCircuitTopologyTable(
        schema_version=HALA_CIRCUIT_SCHEMA_VERSION,
        node_names=node_names,
        branches=tuple(branches),
        adjacency=adjacency,
        incidence=incidence,
        connected_group_count=int(group_count),
        diagnostics=tuple(diagnostics),
    )


def hala_circuit_build_layout_record(
    schematic: HalaCircuitSchematicObject,
    *,
    layout_id: Optional[str] = None,
    sheet_name: str = "sheet-1",
    sheet_size_mm: Tuple[float, float] = (210.0, 148.0),
    grid_mm: Tuple[float, float] = (2.5, 2.5),
) -> HalaCircuitLayoutRecord:
    placements = tuple(
        HalaCircuitLayoutPlacement(
            refdes=component.identifier,
            symbol_name=component.kind,
            x_mm=25.0 + 35.0 * index,
            y_mm=45.0 + 10.0 * (index % 2),
            sheet_name=sheet_name,
        )
        for index, component in enumerate(schematic.components)
    )
    wires = tuple(
        HalaCircuitLayoutWire(
            net_name=net.name,
            x0_mm=10.0,
            y0_mm=20.0 + 10.0 * index,
            x1_mm=25.0 + 20.0 * index,
            y1_mm=20.0 + 10.0 * index,
            sheet_name=sheet_name,
        )
        for index, net in enumerate(schematic.nets)
    )
    annotations = (
        HalaCircuitLayoutAnnotation(
            label=f"Frozen stage layout for {schematic.display_name}",
            x_mm=10.0,
            y_mm=10.0,
            sheet_name=sheet_name,
        ),
    )
    diagnostics: List[DiagnosticRecord] = []
    if len(placements) != len(schematic.components):
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_LAYOUT_MISSING_PLACEMENT",
                DiagnosticSeverity.WARNING,
                "layout record is missing component placements",
            )
        )

    return HalaCircuitLayoutRecord(
        layout_id=layout_id or f"{schematic.object_id}_layout",
        schema_version=HALA_CIRCUIT_SCHEMA_VERSION,
        sheet_name=sheet_name,
        sheet_size_mm=tuple(float(value) for value in sheet_size_mm),
        grid_mm=tuple(float(value) for value in grid_mm),
        placements=placements,
        wires=wires,
        annotations=annotations,
        diagnostics=tuple(diagnostics),
    )


def hala_circuit_build_explanation_card(
    schematic: HalaCircuitSchematicObject,
    topology: HalaCircuitTopologyTable,
    *,
    card_id: Optional[str] = None,
    title: Optional[str] = None,
    summary: Optional[str] = None,
    public_promises: Optional[Sequence[str]] = None,
    internal_only: Optional[Sequence[str]] = None,
    notes: Optional[Sequence[str]] = None,
    external_bridge_provider: str = "",
    replacement_phase: str = "",
    exit_condition: str = "",
) -> HalaCircuitExplanationCard:
    diagnostics: List[DiagnosticRecord] = []
    if topology.connected_group_count > 1:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_EXPLANATION_DISCONNECTED",
                DiagnosticSeverity.WARNING,
                "explanation card records a disconnected topology that needs boundary clarification",
                {"connected_groups": int(topology.connected_group_count)},
            )
        )
    return HalaCircuitExplanationCard(
        card_id=card_id or f"{schematic.object_id}_explanation",
        schema_version=HALA_CIRCUIT_SCHEMA_VERSION,
        title=title or schematic.display_name,
        summary=summary or (
            f"{schematic.display_name} is frozen as a formal schematic object with topology, "
            "layout and explanation contracts for modeling, asset loading and solver configuration."
        ),
        public_promises=tuple(public_promises or (
            "formal schematic object enters workspace and scheduler",
            "formal topology table serves netlist and solver configuration",
            "formal layout record stays stable for teaching and research samples",
        )),
        internal_only=tuple(internal_only or ()),
        notes=tuple(notes or (
            "workflow organization may absorb LTspice habits while keeping self-developed implementation",
            "PSpice and MATLAB Simscape Electrical are treated as acceptance thresholds, not default runtime",
        )),
        migration_reference="LTspice",
        benchmark_references=("PSpice", "MATLAB Simscape Electrical"),
        external_bridge_provider=external_bridge_provider,
        replacement_phase=replacement_phase,
        exit_condition=exit_condition,
        diagnostics=tuple(diagnostics),
    )


def hala_circuit_evaluate_acceptance_gate(
    schematic: HalaCircuitSchematicObject,
    topology: HalaCircuitTopologyTable,
    layout: HalaCircuitLayoutRecord,
    explanation: HalaCircuitExplanationCard,
    *,
    functional_threshold: float = 0.90,
    numerical_threshold: float = 0.99,
    performance_threshold: float = 0.60,
) -> HalaCircuitAcceptanceGate:
    diagnostics: List[DiagnosticRecord] = []
    functional_parts = [
        1.0 if schematic.components and schematic.boundary_ports else 0.0,
        1.0 if topology.branches else 0.0,
        1.0 if layout.placements and layout.wires else 0.0,
        1.0 if explanation.public_promises and explanation.summary else 0.0,
    ]
    functional_score = float(sum(functional_parts) / len(functional_parts))

    finite_components = [
        float(all(np.isfinite(value) for value in component.parameters.values()))
        for component in schematic.components
    ]
    numerical_score = 1.0 if not finite_components else float(sum(finite_components) / len(finite_components))
    if topology.connected_group_count <= 1:
        numerical_score = min(1.0, 0.5 * (numerical_score + 1.0))

    placement_ratio = 1.0 if not schematic.components else min(
        1.0,
        float(len(layout.placements) / len(schematic.components)),
    )
    wire_ratio = 1.0 if not schematic.nets else min(
        1.0,
        float(len(layout.wires) / len(schematic.nets)),
    )
    if len(topology.node_names) <= 1:
        sparsity_ratio = 1.0
    elif len(topology.node_names) <= 3:
        sparsity_ratio = 0.75
    else:
        dense_slots = len(topology.node_names) * max(len(topology.node_names) - 1, 1)
        sparsity_ratio = 1.0 - min(1.0, float(topology.adjacency.nnz) / float(dense_slots))
    performance_score = float(0.4 * placement_ratio + 0.3 * wire_ratio + 0.3 * sparsity_ratio)

    if functional_score < functional_threshold:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_ACCEPTANCE_FUNCTIONAL_LOW",
                DiagnosticSeverity.WARNING,
                "functional completeness is below the frozen-stage gate",
                {"score": functional_score, "threshold": functional_threshold},
            )
        )
    if numerical_score < numerical_threshold:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_ACCEPTANCE_NUMERICAL_LOW",
                DiagnosticSeverity.WARNING,
                "numerical stability is below the frozen-stage gate",
                {"score": numerical_score, "threshold": numerical_threshold},
            )
        )
    if performance_score < performance_threshold:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_ACCEPTANCE_PERFORMANCE_LOW",
                DiagnosticSeverity.WARNING,
                "performance ceiling evidence is below the frozen-stage gate",
                {"score": performance_score, "threshold": performance_threshold},
            )
        )

    return HalaCircuitAcceptanceGate(
        functional_threshold=float(functional_threshold),
        numerical_threshold=float(numerical_threshold),
        performance_threshold=float(performance_threshold),
        functional_score=float(functional_score),
        numerical_score=float(numerical_score),
        performance_score=float(performance_score),
        accepted=not diagnostics,
        diagnostics=tuple(diagnostics),
    )


def hala_circuit_freeze_bundle(
    circuit: Any,
    *,
    object_id: Optional[str] = None,
    display_name: Optional[str] = None,
    boundary_ports: Optional[Sequence[Mapping[str, str]]] = None,
    summary: Optional[str] = None,
    public_promises: Optional[Sequence[str]] = None,
    internal_only: Optional[Sequence[str]] = None,
    notes: Optional[Sequence[str]] = None,
    external_bridge_provider: str = "",
    replacement_phase: str = "",
    exit_condition: str = "",
) -> HalaCircuitFrozenBundle:
    schematic = hala_circuit_build_schematic_object(
        circuit,
        object_id=object_id,
        display_name=display_name,
        boundary_ports=boundary_ports,
    )
    topology = hala_circuit_build_topology_table(schematic)
    layout = hala_circuit_build_layout_record(schematic)
    explanation = hala_circuit_build_explanation_card(
        schematic,
        topology,
        summary=summary,
        public_promises=public_promises,
        internal_only=internal_only,
        notes=notes,
        external_bridge_provider=external_bridge_provider,
        replacement_phase=replacement_phase,
        exit_condition=exit_condition,
    )
    acceptance = hala_circuit_evaluate_acceptance_gate(schematic, topology, layout, explanation)
    diagnostics = merge_diagnostics(
        schematic.diagnostics,
        topology.diagnostics,
        layout.diagnostics,
        explanation.diagnostics,
        acceptance.diagnostics,
    )
    return HalaCircuitFrozenBundle(
        schematic=schematic,
        topology=topology,
        layout=layout,
        explanation=explanation,
        acceptance=acceptance,
        diagnostics=diagnostics,
    )


def hala_circuit_freeze_spice_netlist(
    netlist_text: str,
    **kwargs: Any,
) -> HalaCircuitFrozenBundle:
    from hala.circuit.netlist import parse_spice

    return hala_circuit_freeze_bundle(parse_spice(netlist_text), **kwargs)


def hala_circuit_bundle_to_circuit(bundle: HalaCircuitFrozenBundle):
    from hala.circuit.components import (
        Capacitor,
        CurrentSource,
        Diode,
        Inductor,
        MOSFET,
        OpAmp,
        Resistor,
        VoltageSource,
    )
    from hala.circuit.netlist import Circuit

    circuit = Circuit(bundle.schematic.display_name)
    kind_map = {
        "resistor": Resistor,
        "capacitor": Capacitor,
        "inductor": Inductor,
        "voltagesource": VoltageSource,
        "currentsource": CurrentSource,
        "diode": Diode,
        "mosfet": MOSFET,
        "opamp": OpAmp,
    }
    for component in bundle.schematic.components:
        component_type = kind_map.get(component.kind)
        if component_type is None:
            continue
        runtime_name = component.identifier
        prefix = _hala_circuit_component_prefix(component.kind)
        if runtime_name.upper().startswith(prefix.upper()) and len(runtime_name) > len(prefix):
            runtime_name = runtime_name[len(prefix):]
        kwargs: Dict[str, Any] = {"name": runtime_name, "nodes": tuple(component.nodes)}
        if component_type is Resistor and "resistance" in component.parameters:
            kwargs["value"] = component.parameters["resistance"]
        elif component_type is Capacitor and "capacitance" in component.parameters:
            kwargs["value"] = component.parameters["capacitance"]
            if "initial_voltage" in component.parameters:
                kwargs["initial_voltage"] = component.parameters["initial_voltage"]
        elif component_type is Inductor and "inductance" in component.parameters:
            kwargs["value"] = component.parameters["inductance"]
            if "initial_current" in component.parameters:
                kwargs["initial_current"] = component.parameters["initial_current"]
        elif component_type is VoltageSource and "voltage" in component.parameters:
            kwargs["value"] = component.parameters["voltage"]
            if "ac_magnitude" in component.parameters:
                kwargs["ac_magnitude"] = component.parameters["ac_magnitude"]
            if "ac_phase" in component.parameters:
                kwargs["ac_phase"] = component.parameters["ac_phase"]
            if "frequency" in component.parameters:
                kwargs["frequency"] = component.parameters["frequency"]
            if component.model and component.model != "builtin":
                kwargs["waveform"] = component.model
        elif component_type is CurrentSource and "current" in component.parameters:
            kwargs["value"] = component.parameters["current"]
            if "ac_magnitude" in component.parameters:
                kwargs["ac_magnitude"] = component.parameters["ac_magnitude"]
            if "ac_phase" in component.parameters:
                kwargs["ac_phase"] = component.parameters["ac_phase"]
        elif component_type is Diode:
            if "saturation_current" in component.parameters:
                kwargs["Is"] = component.parameters["saturation_current"]
            if "thermal_voltage" in component.parameters:
                kwargs["Vt"] = component.parameters["thermal_voltage"]
            if "ideality_factor" in component.parameters:
                kwargs["n"] = component.parameters["ideality_factor"]
        elif component_type is MOSFET:
            if "transconductance" in component.parameters:
                kwargs["Kn"] = component.parameters["transconductance"]
            if "threshold_voltage" in component.parameters:
                kwargs["Vth"] = component.parameters["threshold_voltage"]
            if "channel_length_modulation" in component.parameters:
                kwargs["lambda_"] = component.parameters["channel_length_modulation"]
        elif component_type is OpAmp:
            if "gain" in component.parameters:
                kwargs["gain"] = component.parameters["gain"]
            if "bandwidth" in component.parameters:
                kwargs["bandwidth"] = component.parameters["bandwidth"]
            if "slew_rate" in component.parameters:
                kwargs["slew_rate"] = component.parameters["slew_rate"]
        elif "value" in component.parameters:
            kwargs["value"] = component.parameters["value"]
        circuit.add_component(component_type(**kwargs))
    return circuit


def _hala_circuit_read_diagnostics(items: Sequence[Mapping[str, Any]]) -> Tuple[DiagnosticRecord, ...]:
    return tuple(
        DiagnosticRecord(
            code=str(item["code"]),
            severity=DiagnosticSeverity(str(item["severity"])),
            message=str(item["message"]),
            context=dict(item.get("context", {})),
        )
        for item in items
    )


def hala_circuit_validate_frozen_bundle(
    bundle: HalaCircuitFrozenBundle,
    *,
    verify_acceptance: bool = True,
) -> Tuple[DiagnosticRecord, ...]:
    diagnostics: List[DiagnosticRecord] = list(bundle.diagnostics)
    diagnostics.extend(_hala_circuit_validate_schematic_structure(bundle.schematic))
    diagnostics.extend(_hala_circuit_validate_topology_structure(bundle.schematic, bundle.topology))
    diagnostics.extend(_hala_circuit_validate_layout_structure(bundle.schematic, bundle.layout))
    diagnostics.extend(_hala_circuit_validate_explanation_structure(bundle.explanation))
    diagnostics.extend(_hala_circuit_validate_acceptance_structure(bundle.acceptance))
    package_entries = {
        "result_object_package": bundle.result_object_package,
        "netlist_cache_package": bundle.netlist_cache_package,
        "regression_sample_package": bundle.regression_sample_package,
        "workspace_entry": bundle.workspace_entry,
        "scheduler_entry": bundle.scheduler_entry,
        "project_entry": bundle.project_entry,
    }
    entry_expectations = {
        "result_object_package": HALA_CIRCUIT_RESULT_OBJECT_PACKAGE,
        "netlist_cache_package": HALA_CIRCUIT_NETLIST_CACHE_PACKAGE,
        "regression_sample_package": HALA_CIRCUIT_REGRESSION_SAMPLE_PACKAGE,
        "workspace_entry": HALA_CIRCUIT_WORKSPACE_ENTRY,
        "scheduler_entry": HALA_CIRCUIT_SCHEDULER_ENTRY,
        "project_entry": HALA_CIRCUIT_PROJECT_ENTRY,
    }

    for key, value in package_entries.items():
        if not str(value).strip():
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_BUNDLE_ENTRY_MISSING",
                    DiagnosticSeverity.WARNING,
                    "frozen bundle is missing a formal asset or integration entry",
                    {"entry": key},
                )
            )
            continue
        expected = entry_expectations[key]
        if str(value) != expected:
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_BUNDLE_ENTRY_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "frozen bundle must stay aligned with the foundation-frozen package and integration entry contract",
                    {"entry": key, "expected": expected, "actual": value},
                )
            )

    if bundle.schematic.workspace_entry != bundle.workspace_entry:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_WORKSPACE_ENTRY_MISMATCH",
                DiagnosticSeverity.WARNING,
                "schematic workspace entry must match the bundle workspace entry",
                {
                    "schematic_workspace_entry": bundle.schematic.workspace_entry,
                    "bundle_workspace_entry": bundle.workspace_entry,
                },
            )
        )
    if bundle.schematic.project_entry != bundle.project_entry:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_PROJECT_ENTRY_MISMATCH",
                DiagnosticSeverity.WARNING,
                "schematic project entry must match the bundle project entry",
                {
                    "schematic_project_entry": bundle.schematic.project_entry,
                    "bundle_project_entry": bundle.project_entry,
                },
            )
        )
    if bundle.topology.schema_version != bundle.schematic.schema_version:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_TOPOLOGY_SCHEMA_ALIGNMENT_MISMATCH",
                DiagnosticSeverity.WARNING,
                "topology schema version must stay aligned with the frozen schematic object",
                {
                    "topology_schema_version": bundle.topology.schema_version,
                    "schematic_schema_version": bundle.schematic.schema_version,
                },
            )
        )
    if bundle.layout.schema_version != bundle.schematic.schema_version:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_LAYOUT_SCHEMA_ALIGNMENT_MISMATCH",
                DiagnosticSeverity.WARNING,
                "layout schema version must stay aligned with the frozen schematic object",
                {
                    "layout_schema_version": bundle.layout.schema_version,
                    "schematic_schema_version": bundle.schematic.schema_version,
                },
            )
        )
    if bundle.explanation.schema_version != bundle.schematic.schema_version:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_EXPLANATION_SCHEMA_ALIGNMENT_MISMATCH",
                DiagnosticSeverity.WARNING,
                "explanation schema version must stay aligned with the frozen schematic object",
                {
                    "explanation_schema_version": bundle.explanation.schema_version,
                    "schematic_schema_version": bundle.schematic.schema_version,
                },
            )
        )
    if bundle.explanation.external_bridge_provider:
        if not bundle.explanation.replacement_phase:
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_BRIDGE_PHASE_MISSING",
                    DiagnosticSeverity.WARNING,
                    "external bridge usage must record a replacement phase",
                    {"provider": bundle.explanation.external_bridge_provider},
                )
            )
        if not bundle.explanation.exit_condition:
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_BRIDGE_EXIT_MISSING",
                    DiagnosticSeverity.WARNING,
                    "external bridge usage must record an exit condition",
                    {"provider": bundle.explanation.external_bridge_provider},
                )
            )
    if verify_acceptance:
        expected = hala_circuit_evaluate_acceptance_gate(
            bundle.schematic,
            bundle.topology,
            bundle.layout,
            bundle.explanation,
            functional_threshold=bundle.acceptance.functional_threshold,
            numerical_threshold=bundle.acceptance.numerical_threshold,
            performance_threshold=bundle.acceptance.performance_threshold,
        )
        if (
            abs(expected.functional_score - bundle.acceptance.functional_score) > 1.0e-12
            or abs(expected.numerical_score - bundle.acceptance.numerical_score) > 1.0e-12
            or abs(expected.performance_score - bundle.acceptance.performance_score) > 1.0e-12
            or expected.accepted != bundle.acceptance.accepted
        ):
            diagnostics.append(
                _hala_circuit_diagnostic(
                    "HALA_CIRCUIT_ACCEPTANCE_STALE",
                    DiagnosticSeverity.WARNING,
                    "stored acceptance evidence is stale relative to the frozen bundle payload",
                    {
                        "expected_functional_score": expected.functional_score,
                        "stored_functional_score": bundle.acceptance.functional_score,
                        "expected_numerical_score": expected.numerical_score,
                        "stored_numerical_score": bundle.acceptance.numerical_score,
                        "expected_performance_score": expected.performance_score,
                        "stored_performance_score": bundle.acceptance.performance_score,
                        "expected_accepted": expected.accepted,
                        "stored_accepted": bundle.acceptance.accepted,
                    },
                )
            )
    return tuple(diagnostics)


def hala_circuit_bundle_from_dict(payload: Mapping[str, Any]) -> HalaCircuitFrozenBundle:
    schematic_payload = payload["schematic"]
    topology_payload = payload["topology"]
    layout_payload = payload["layout"]
    explanation_payload = payload["explanation"]
    acceptance_payload = payload["acceptance"]

    schematic = HalaCircuitSchematicObject(
        object_id=str(schematic_payload["object_id"]),
        display_name=str(schematic_payload["display_name"]),
        schema_version=str(schematic_payload["schema_version"]),
        stage_name=str(schematic_payload["stage_name"]),
        source_format=str(schematic_payload["source_format"]),
        workspace_entry=str(schematic_payload["workspace_entry"]),
        project_entry=str(schematic_payload["project_entry"]),
        solver_entry=str(schematic_payload["solver_entry"]),
        components=tuple(
            HalaCircuitFrozenComponent(
                identifier=str(item["identifier"]),
                kind=str(item["kind"]),
                model=str(item.get("model", "")),
                nodes=tuple(str(node) for node in item["nodes"]),
                parameters={str(key): float(value) for key, value in item.get("parameters", {}).items()},
                notes=tuple(str(note) for note in item.get("notes", ())),
            )
            for item in schematic_payload["components"]
        ),
        nets=tuple(
            HalaCircuitFrozenNet(
                name=str(item["name"]),
                kind=str(item["kind"]),
                boundary_role=str(item["boundary_role"]),
            )
            for item in schematic_payload["nets"]
        ),
        boundary_ports=tuple(
            HalaCircuitFrozenBoundaryPort(
                name=str(item["name"]),
                net_name=str(item["net_name"]),
                role=str(item["role"]),
                direction=str(item["direction"]),
            )
            for item in schematic_payload["boundary_ports"]
        ),
        diagnostics=_hala_circuit_read_diagnostics(schematic_payload.get("diagnostics", ())),
    )
    topology = HalaCircuitTopologyTable(
        schema_version=str(topology_payload["schema_version"]),
        node_names=tuple(str(name) for name in topology_payload["node_names"]),
        branches=tuple(
            HalaCircuitTopologyBranch(
                branch_id=str(item["branch_id"]),
                component_id=str(item["component_id"]),
                source_node=str(item["source_node"]),
                target_node=str(item["target_node"]),
                nominal_weight=float(item["nominal_weight"]),
            )
            for item in topology_payload["branches"]
        ),
        adjacency=CSRMatrix.from_dense(np.asarray(topology_payload["adjacency"], dtype=float)),
        incidence=CSRMatrix.from_dense(np.asarray(topology_payload["incidence"], dtype=float)),
        connected_group_count=int(topology_payload["connected_group_count"]),
        diagnostics=_hala_circuit_read_diagnostics(topology_payload.get("diagnostics", ())),
    )
    layout = HalaCircuitLayoutRecord(
        layout_id=str(layout_payload["layout_id"]),
        schema_version=str(layout_payload["schema_version"]),
        sheet_name=str(layout_payload["sheet_name"]),
        sheet_size_mm=tuple(float(value) for value in layout_payload["sheet_size_mm"]),
        grid_mm=tuple(float(value) for value in layout_payload["grid_mm"]),
        placements=tuple(HalaCircuitLayoutPlacement(**item) for item in layout_payload["placements"]),
        wires=tuple(HalaCircuitLayoutWire(**item) for item in layout_payload["wires"]),
        annotations=tuple(HalaCircuitLayoutAnnotation(**item) for item in layout_payload["annotations"]),
        diagnostics=_hala_circuit_read_diagnostics(layout_payload.get("diagnostics", ())),
    )
    explanation = HalaCircuitExplanationCard(
        card_id=str(explanation_payload["card_id"]),
        schema_version=str(explanation_payload["schema_version"]),
        title=str(explanation_payload["title"]),
        summary=str(explanation_payload["summary"]),
        public_promises=tuple(str(item) for item in explanation_payload["public_promises"]),
        internal_only=tuple(str(item) for item in explanation_payload["internal_only"]),
        notes=tuple(str(item) for item in explanation_payload["notes"]),
        migration_reference=str(explanation_payload["migration_reference"]),
        benchmark_references=tuple(str(item) for item in explanation_payload["benchmark_references"]),
        external_bridge_provider=str(explanation_payload.get("external_bridge_provider", "")),
        replacement_phase=str(explanation_payload.get("replacement_phase", "")),
        exit_condition=str(explanation_payload.get("exit_condition", "")),
        diagnostics=_hala_circuit_read_diagnostics(explanation_payload.get("diagnostics", ())),
    )
    acceptance = HalaCircuitAcceptanceGate(
        functional_threshold=float(acceptance_payload["functional_threshold"]),
        numerical_threshold=float(acceptance_payload["numerical_threshold"]),
        performance_threshold=float(acceptance_payload["performance_threshold"]),
        functional_score=float(acceptance_payload["functional_score"]),
        numerical_score=float(acceptance_payload["numerical_score"]),
        performance_score=float(acceptance_payload["performance_score"]),
        accepted=bool(acceptance_payload["accepted"]),
        diagnostics=_hala_circuit_read_diagnostics(acceptance_payload.get("diagnostics", ())),
    )
    return HalaCircuitFrozenBundle(
        schematic=schematic,
        topology=topology,
        layout=layout,
        explanation=explanation,
        acceptance=acceptance,
        result_object_package=str(payload.get("result_object_package", HALA_CIRCUIT_RESULT_OBJECT_PACKAGE)),
        netlist_cache_package=str(payload.get("netlist_cache_package", HALA_CIRCUIT_NETLIST_CACHE_PACKAGE)),
        regression_sample_package=str(payload.get("regression_sample_package", HALA_CIRCUIT_REGRESSION_SAMPLE_PACKAGE)),
        workspace_entry=str(payload.get("workspace_entry", HALA_CIRCUIT_WORKSPACE_ENTRY)),
        scheduler_entry=str(payload.get("scheduler_entry", HALA_CIRCUIT_SCHEDULER_ENTRY)),
        project_entry=str(payload.get("project_entry", HALA_CIRCUIT_PROJECT_ENTRY)),
        diagnostics=_hala_circuit_read_diagnostics(payload.get("diagnostics", ())),
    )


def hala_circuit_regression_sample_asset_path(sample_name: str) -> str:
    name = str(sample_name).strip()
    if not name:
        raise ValueError("sample_name must not be empty")
    if name.endswith(".json"):
        name = name[:-5]
    return f"{HALA_CIRCUIT_REGRESSION_SAMPLE_PACKAGE}/{name}.json"


def _hala_circuit_default_regression_sample_name(
    bundle: HalaCircuitFrozenBundle,
) -> str:
    sample_name = str(bundle.schematic.object_id).strip()
    if sample_name.endswith("_schematic"):
        sample_name = sample_name[: -len("_schematic")]
    if not sample_name:
        raise ValueError("bundle schematic object_id must not be empty")
    return sample_name


def _hala_circuit_resolve_regression_sample_name(
    bundle: HalaCircuitFrozenBundle,
    regression_sample_name: Optional[str] = None,
) -> str:
    return regression_sample_name or _hala_circuit_default_regression_sample_name(bundle)


def hala_circuit_build_solver_condition_snapshot(
    bundle: HalaCircuitFrozenBundle,
) -> Dict[str, Any]:
    diagnostics = merge_diagnostics(
        bundle.topology.diagnostics,
        bundle.explanation.diagnostics,
        bundle.acceptance.diagnostics,
        hala_circuit_validate_frozen_bundle(bundle),
    )
    return {
        "snapshot_id": f"{bundle.schematic.object_id}_solver_condition_snapshot",
        "schema_version": bundle.schematic.schema_version,
        "stage_name": bundle.schematic.stage_name,
        "source_schematic_object": bundle.schematic.object_id,
        "workspace_entry": bundle.workspace_entry,
        "scheduler_entry": bundle.scheduler_entry,
        "project_entry": bundle.project_entry,
        "topology_asset": HALA_CIRCUIT_TOPOLOGY_TABLE_ASSET,
        "layout_asset": HALA_CIRCUIT_LAYOUT_RECORD_ASSET,
        "explanation_asset": HALA_CIRCUIT_EXPLANATION_CARD_ASSET,
        "component_count": len(bundle.schematic.components),
        "net_count": len(bundle.schematic.nets),
        "boundary_port_count": len(bundle.schematic.boundary_ports),
        "connected_group_count": int(bundle.topology.connected_group_count),
        "solver_ready": bool(
            bundle.acceptance.accepted and bundle.topology.connected_group_count <= 1
        ),
        "summary": bundle.explanation.summary,
        "benchmark_references": list(bundle.explanation.benchmark_references),
        "external_bridge_provider": bundle.explanation.external_bridge_provider,
        "replacement_phase": bundle.explanation.replacement_phase,
        "exit_condition": bundle.explanation.exit_condition,
        "acceptance": bundle.acceptance.to_dict(),
        "diagnostics": [item.to_dict() for item in diagnostics],
    }


def hala_circuit_formal_asset_documents(
    bundle: HalaCircuitFrozenBundle,
    *,
    regression_sample_name: Optional[str] = None,
) -> Mapping[str, Any]:
    from hala.circuit.foundation import HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET

    sample_name = _hala_circuit_resolve_regression_sample_name(
        bundle,
        regression_sample_name,
    )
    return {
        HALA_CIRCUIT_SCHEMATIC_OBJECT_ASSET: bundle.schematic.to_dict(),
        HALA_CIRCUIT_TOPOLOGY_TABLE_ASSET: bundle.topology.to_dict(),
        HALA_CIRCUIT_LAYOUT_RECORD_ASSET: bundle.layout.to_dict(),
        HALA_CIRCUIT_EXPLANATION_CARD_ASSET: bundle.explanation.to_dict(),
        HALA_CIRCUIT_SOLVER_CONDITION_SNAPSHOT_ASSET: (
            hala_circuit_build_solver_condition_snapshot(bundle)
        ),
        HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET: hala_circuit_build_workspace_entry(
            bundle
        ).to_dict(),
        hala_circuit_regression_sample_asset_path(sample_name): bundle.to_dict(),
    }


def hala_circuit_formal_asset_document(
    bundle: HalaCircuitFrozenBundle,
    asset_path: str,
    *,
    regression_sample_name: Optional[str] = None,
) -> Mapping[str, Any] | None:
    path = str(asset_path).strip()
    if not path:
        return None
    document = hala_circuit_formal_asset_documents(
        bundle,
        regression_sample_name=regression_sample_name,
    ).get(path)
    return None if document is None else _hala_circuit_plain(document)


def hala_circuit_formal_asset_documents_format_json(
    bundle: HalaCircuitFrozenBundle,
    *,
    regression_sample_name: Optional[str] = None,
    indent: int = 2,
) -> str:
    rendered = hala_circuit_formal_asset_documents(
        bundle,
        regression_sample_name=regression_sample_name,
    )
    return json.dumps(rendered, indent=indent, ensure_ascii=True) + "\n"


def hala_circuit_write_formal_asset_documents_json_document(
    output_path: str | Path,
    bundle: HalaCircuitFrozenBundle,
    *,
    regression_sample_name: Optional[str] = None,
    indent: int = 2,
) -> Path:
    rendered = hala_circuit_formal_asset_documents_format_json(
        bundle,
        regression_sample_name=regression_sample_name,
        indent=indent,
    )
    path = Path(output_path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(rendered, encoding="utf-8")
    return path


def hala_circuit_export_sample_formal_asset_documents_format_json(
    sample_name: str,
    *,
    regression_sample_name: Optional[str] = None,
    indent: int = 2,
) -> str:
    return hala_circuit_formal_asset_documents_format_json(
        hala_circuit_load_builtin_bundle(sample_name),
        regression_sample_name=regression_sample_name,
        indent=indent,
    )


def hala_circuit_export_sample_formal_asset_documents_json_document(
    output_path: str | Path,
    sample_name: str,
    *,
    regression_sample_name: Optional[str] = None,
    indent: int = 2,
) -> Path:
    rendered = hala_circuit_export_sample_formal_asset_documents_format_json(
        sample_name,
        regression_sample_name=regression_sample_name,
        indent=indent,
    )
    path = Path(output_path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(rendered, encoding="utf-8")
    return path


def hala_circuit_bundle_from_formal_asset_documents_json(
    payload: str | bytes | bytearray,
    *,
    regression_sample_name: Optional[str] = None,
) -> HalaCircuitFrozenBundle:
    documents = json.loads(payload)
    if not isinstance(documents, dict):
        raise ValueError(
            "formal asset documents JSON must decode to an object mapping asset paths to documents"
        )
    return hala_circuit_bundle_from_formal_asset_documents(
        documents,
        regression_sample_name=regression_sample_name,
    )


def _hala_circuit_is_formal_asset_document_path(
    asset_path: str,
    *,
    regression_sample_name: Optional[str] = None,
) -> bool:
    from hala.circuit.foundation import HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET

    path = str(asset_path).strip()
    if not path:
        return False
    if path in {
        HALA_CIRCUIT_SCHEMATIC_OBJECT_ASSET,
        HALA_CIRCUIT_TOPOLOGY_TABLE_ASSET,
        HALA_CIRCUIT_LAYOUT_RECORD_ASSET,
        HALA_CIRCUIT_EXPLANATION_CARD_ASSET,
        HALA_CIRCUIT_SOLVER_CONDITION_SNAPSHOT_ASSET,
        HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET,
    }:
        return True
    if regression_sample_name is not None:
        return path == hala_circuit_regression_sample_asset_path(regression_sample_name)
    return path.startswith(f"{HALA_CIRCUIT_REGRESSION_SAMPLE_PACKAGE}/") and path.endswith(
        ".json"
    )


def hala_circuit_formal_asset_document_read(
    root: str | Path,
    asset_path: str,
    *,
    regression_sample_name: Optional[str] = None,
) -> str:
    path = str(asset_path).strip()
    if not _hala_circuit_is_formal_asset_document_path(
        path,
        regression_sample_name=regression_sample_name,
    ):
        raise KeyError(f"unknown circuit formal asset document: {asset_path}")
    return (Path(root) / path).read_text(encoding="utf-8")


def hala_circuit_bundle_from_formal_asset_documents(
    documents: Mapping[str, Any],
    *,
    regression_sample_name: Optional[str] = None,
) -> HalaCircuitFrozenBundle:
    from hala.circuit.foundation import HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET

    normalized_documents = {str(path): payload for path, payload in documents.items()}
    sample_path = (
        hala_circuit_regression_sample_asset_path(regression_sample_name)
        if regression_sample_name is not None
        else ""
    )
    if not sample_path:
        sample_candidates = tuple(
            sorted(
                path
                for path in normalized_documents
                if path.startswith(f"{HALA_CIRCUIT_REGRESSION_SAMPLE_PACKAGE}/")
            )
        )
        if not sample_candidates:
            raise ValueError("formal asset documents are missing the regression sample bundle")
        if len(sample_candidates) != 1:
            raise ValueError(
                "formal asset documents must contain exactly one regression sample bundle when regression_sample_name is omitted"
            )
        sample_path = sample_candidates[0]

    required_paths = (
        HALA_CIRCUIT_SCHEMATIC_OBJECT_ASSET,
        HALA_CIRCUIT_TOPOLOGY_TABLE_ASSET,
        HALA_CIRCUIT_LAYOUT_RECORD_ASSET,
        HALA_CIRCUIT_EXPLANATION_CARD_ASSET,
        HALA_CIRCUIT_SOLVER_CONDITION_SNAPSHOT_ASSET,
        HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET,
        sample_path,
    )
    missing_paths = tuple(path for path in required_paths if path not in normalized_documents)
    if missing_paths:
        raise ValueError(
            f"formal asset documents are missing required assets: {', '.join(missing_paths)}"
        )

    bundle = hala_circuit_bundle_from_dict(normalized_documents[sample_path])
    expected_documents = hala_circuit_formal_asset_documents(
        bundle,
        regression_sample_name=sample_path.rsplit("/", 1)[-1],
    )
    drifted_paths = tuple(
        path
        for path in required_paths
        if _hala_circuit_canonical(normalized_documents[path])
        != _hala_circuit_canonical(expected_documents[path])
    )
    if drifted_paths:
        raise ValueError(
            f"formal asset documents do not describe the same frozen bundle: {', '.join(drifted_paths)}"
        )
    return bundle


def hala_circuit_write_formal_asset_documents(
    root: str | Path,
    bundle: HalaCircuitFrozenBundle,
    *,
    regression_sample_name: Optional[str] = None,
    indent: int = 2,
) -> Mapping[str, Path]:
    root_path = Path(root)
    written_paths: Dict[str, Path] = {}
    for asset_path, payload in hala_circuit_formal_asset_documents(
        bundle,
        regression_sample_name=regression_sample_name,
    ).items():
        target = root_path / asset_path
        hala_circuit_write_json_asset(target, payload, indent=indent)
        written_paths[asset_path] = target
    return written_paths


def hala_circuit_write_formal_asset_document(
    root: str | Path,
    bundle: HalaCircuitFrozenBundle,
    asset_path: str,
    *,
    regression_sample_name: Optional[str] = None,
    indent: int = 2,
) -> Path:
    path = str(asset_path).strip()
    document = hala_circuit_formal_asset_document(
        bundle,
        path,
        regression_sample_name=regression_sample_name,
    )
    if document is None:
        raise KeyError(f"unknown circuit formal asset document: {asset_path}")
    return hala_circuit_write_json_asset(Path(root) / path, document, indent=indent)


def hala_circuit_load_formal_asset_bundle(
    root: str | Path,
    *,
    regression_sample_name: Optional[str] = None,
) -> HalaCircuitFrozenBundle:
    from hala.circuit.foundation import HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET

    root_path = Path(root)
    document_paths = {
        HALA_CIRCUIT_SCHEMATIC_OBJECT_ASSET: root_path / HALA_CIRCUIT_SCHEMATIC_OBJECT_ASSET,
        HALA_CIRCUIT_TOPOLOGY_TABLE_ASSET: root_path / HALA_CIRCUIT_TOPOLOGY_TABLE_ASSET,
        HALA_CIRCUIT_LAYOUT_RECORD_ASSET: root_path / HALA_CIRCUIT_LAYOUT_RECORD_ASSET,
        HALA_CIRCUIT_EXPLANATION_CARD_ASSET: root_path / HALA_CIRCUIT_EXPLANATION_CARD_ASSET,
        HALA_CIRCUIT_SOLVER_CONDITION_SNAPSHOT_ASSET: root_path
        / HALA_CIRCUIT_SOLVER_CONDITION_SNAPSHOT_ASSET,
        HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET: root_path
        / HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET,
    }
    if regression_sample_name is not None:
        sample_path = hala_circuit_regression_sample_asset_path(regression_sample_name)
    else:
        sample_candidates = tuple(
            sorted(
                path.relative_to(root_path).as_posix()
                for path in (root_path / HALA_CIRCUIT_REGRESSION_SAMPLE_PACKAGE).glob("*.json")
            )
        )
        if not sample_candidates:
            raise ValueError(
                "formal asset directory is missing the regression sample bundle"
            )
        if len(sample_candidates) != 1:
            raise ValueError(
                "formal asset directory must contain exactly one regression sample bundle when regression_sample_name is omitted"
            )
        sample_path = sample_candidates[0]
    document_paths[sample_path] = root_path / sample_path
    documents = {
        asset_path: hala_circuit_read_json_asset(path)
        for asset_path, path in document_paths.items()
    }
    return hala_circuit_bundle_from_formal_asset_documents(
        documents,
        regression_sample_name=sample_path.rsplit("/", 1)[-1],
    )


def hala_circuit_load_formal_asset_bundle_json_document(
    path: str | Path,
    *,
    regression_sample_name: Optional[str] = None,
) -> HalaCircuitFrozenBundle:
    return hala_circuit_bundle_from_formal_asset_documents_json(
        Path(path).read_text(encoding="utf-8"),
        regression_sample_name=regression_sample_name,
    )


def hala_circuit_formal_asset_document_status(
    root: str | Path,
    bundle: HalaCircuitFrozenBundle,
    asset_path: str,
    *,
    regression_sample_name: Optional[str] = None,
) -> "HalaCircuitAssetStatus | None":
    path = str(asset_path).strip()
    if not path:
        return None
    for status in hala_circuit_verify_formal_asset_documents(
        root,
        bundle,
        regression_sample_name=regression_sample_name,
    ).asset_statuses:
        if status.asset_path == path:
            return status
    return None


def hala_circuit_verify_formal_asset_documents(
    root: str | Path,
    bundle: HalaCircuitFrozenBundle,
    *,
    regression_sample_name: Optional[str] = None,
) -> "HalaCircuitAssetSyncReport":
    from hala.circuit.foundation import HalaCircuitAssetStatus, HalaCircuitAssetSyncReport

    root_path = Path(root)
    sample_name = _hala_circuit_resolve_regression_sample_name(
        bundle,
        regression_sample_name,
    )
    expected_documents = hala_circuit_formal_asset_documents(
        bundle,
        regression_sample_name=sample_name,
    )
    asset_statuses = []
    diagnostics = []
    missing_assets = []
    drifted_assets = []

    for asset_path, expected_document in expected_documents.items():
        resolved_path = root_path / asset_path
        exists = resolved_path.exists()
        drift_fields = []
        in_sync = False

        if not exists:
            missing_assets.append(asset_path)
        else:
            try:
                on_disk_document = json.loads(resolved_path.read_text(encoding="utf-8"))
            except json.JSONDecodeError:
                drift_fields.append("json_invalid")
            else:
                if _hala_circuit_canonical(on_disk_document) != _hala_circuit_canonical(
                    expected_document
                ):
                    drift_fields.append("document")

            if not drift_fields:
                in_sync = True

        if not in_sync:
            drifted_assets.append(asset_path)

        asset_statuses.append(
            HalaCircuitAssetStatus(
                asset_path=asset_path,
                resolved_path=str(resolved_path),
                exists=exists,
                in_sync=in_sync,
                drift_fields=tuple(drift_fields),
            )
        )

    if missing_assets:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_FORMAL_ASSET_DOCUMENTS_MISSING",
                DiagnosticSeverity.WARNING,
                "one or more formal asset documents are missing from the exported frozen bundle",
                {
                    "missing_asset_paths": tuple(missing_assets),
                    "root_path": str(root_path),
                },
            )
        )
    if drifted_assets:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_FORMAL_ASSET_DOCUMENT_DRIFT",
                DiagnosticSeverity.WARNING,
                "one or more formal asset documents have drifted away from the frozen bundle export contract",
                {
                    "drifted_asset_paths": tuple(drifted_assets),
                    "root_path": str(root_path),
                },
            )
        )
    if not diagnostics:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_FORMAL_ASSET_DOCUMENTS_IN_SYNC",
                DiagnosticSeverity.INFO,
                "all formal asset documents match the frozen bundle export contract",
                {
                    "checked_assets": len(asset_statuses),
                    "root_path": str(root_path),
                },
            )
        )

    return HalaCircuitAssetSyncReport(
        root_path=str(root_path),
        checked_assets=len(asset_statuses),
        in_sync=not missing_assets and not drifted_assets,
        missing_assets=tuple(missing_assets),
        drifted_assets=tuple(drifted_assets),
        asset_statuses=tuple(asset_statuses),
        diagnostics=tuple(diagnostics),
    )


def _hala_circuit_resolve_formal_asset_sync_report(
    report: "HalaCircuitAssetSyncReport | None" = None,
    *,
    root: str | Path | None = None,
    bundle: HalaCircuitFrozenBundle | None = None,
    regression_sample_name: Optional[str] = None,
) -> "HalaCircuitAssetSyncReport":
    if report is not None:
        return report
    if root is None or bundle is None:
        raise ValueError(
            "root and bundle are required when formal asset sync report is not provided"
        )
    return hala_circuit_verify_formal_asset_documents(
        root,
        bundle,
        regression_sample_name=regression_sample_name,
    )


def hala_circuit_formal_asset_sync_report_format(
    report: "HalaCircuitAssetSyncReport | None" = None,
    *,
    root: str | Path | None = None,
    bundle: HalaCircuitFrozenBundle | None = None,
    regression_sample_name: Optional[str] = None,
) -> str:
    report = _hala_circuit_resolve_formal_asset_sync_report(
        report,
        root=root,
        bundle=bundle,
        regression_sample_name=regression_sample_name,
    )
    lines = [
        f"RootPath: {report.root_path}",
        f"CheckedAssets: {report.checked_assets}",
        f"InSync: {'yes' if report.in_sync else 'no'}",
        f"MissingAssets: {len(report.missing_assets)}",
        f"DriftedAssets: {len(report.drifted_assets)}",
        f"Diagnostics: {len(report.diagnostics)}",
    ]
    lines.extend(
        f"Missing[{index}]: {asset_path}"
        for index, asset_path in enumerate(report.missing_assets)
    )
    lines.extend(
        f"Drifted[{index}]: {asset_path}"
        for index, asset_path in enumerate(report.drifted_assets)
    )
    lines.extend(
        "AssetStatus[{index}]: {asset_path} exists={exists} in_sync={in_sync} drift={drift}".format(
            index=index,
            asset_path=status.asset_path,
            exists="yes" if status.exists else "no",
            in_sync="yes" if status.in_sync else "no",
            drift=",".join(status.drift_fields) if status.drift_fields else "-",
        )
        for index, status in enumerate(report.asset_statuses)
    )
    return "\n".join(lines) + "\n"


def hala_circuit_formal_asset_sync_report_format_json(
    report: "HalaCircuitAssetSyncReport | None" = None,
    *,
    root: str | Path | None = None,
    bundle: HalaCircuitFrozenBundle | None = None,
    regression_sample_name: Optional[str] = None,
    indent: int = 2,
) -> str:
    report = _hala_circuit_resolve_formal_asset_sync_report(
        report,
        root=root,
        bundle=bundle,
        regression_sample_name=regression_sample_name,
    )
    return json.dumps(report.to_dict(), indent=indent, ensure_ascii=True) + "\n"


def hala_circuit_write_formal_asset_sync_report_document(
    output_path: str | Path,
    report: "HalaCircuitAssetSyncReport | None" = None,
    *,
    root: str | Path | None = None,
    bundle: HalaCircuitFrozenBundle | None = None,
    regression_sample_name: Optional[str] = None,
) -> Path:
    rendered = hala_circuit_formal_asset_sync_report_format(
        report,
        root=root,
        bundle=bundle,
        regression_sample_name=regression_sample_name,
    )
    path = Path(output_path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(rendered, encoding="utf-8")
    return path


def hala_circuit_write_formal_asset_sync_report_json_document(
    output_path: str | Path,
    report: "HalaCircuitAssetSyncReport | None" = None,
    *,
    root: str | Path | None = None,
    bundle: HalaCircuitFrozenBundle | None = None,
    regression_sample_name: Optional[str] = None,
    indent: int = 2,
) -> Path:
    rendered = hala_circuit_formal_asset_sync_report_format_json(
        report,
        root=root,
        bundle=bundle,
        regression_sample_name=regression_sample_name,
        indent=indent,
    )
    path = Path(output_path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(rendered, encoding="utf-8")
    return path


def _hala_circuit_bundle_workspace_entry_missing_fields(
    bundle: HalaCircuitFrozenBundle,
) -> Tuple[str, ...]:
    entries = {
        "result_object_package": bundle.result_object_package,
        "netlist_cache_package": bundle.netlist_cache_package,
        "regression_sample_package": bundle.regression_sample_package,
        "workspace_entry": bundle.workspace_entry,
        "scheduler_entry": bundle.scheduler_entry,
        "project_entry": bundle.project_entry,
    }
    return tuple(
        name for name, value in entries.items() if not str(value).strip()
    )


def _hala_circuit_bundle_workspace_routes(
    bundle: HalaCircuitFrozenBundle,
) -> Tuple["HalaCircuitWorkspaceRoute", ...]:
    from hala.circuit.foundation import (
        HalaCircuitWorkspaceRoute,
        hala_circuit_workspace_routes,
    )

    target_to_entry = {
        "desktop_shell.workspace": bundle.workspace_entry,
        "task_scheduler": bundle.scheduler_entry,
        "project_space": bundle.project_entry,
    }
    target_to_package = {
        "desktop_shell.workspace": bundle.result_object_package,
        "task_scheduler": bundle.netlist_cache_package,
        "project_space": bundle.regression_sample_package,
    }
    routes = []
    for route in hala_circuit_workspace_routes():
        routes.append(
            HalaCircuitWorkspaceRoute(
                route_id=route.route_id,
                target=route.target,
                entry_target=str(target_to_entry.get(route.target, route.entry_target)),
                package_id=str(target_to_package.get(route.target, route.package_id)),
                required_objects=route.required_objects,
                diagnostic_tags=route.diagnostic_tags,
            )
        )
    return tuple(routes)


def _hala_circuit_workspace_entry_payload(entry: Any) -> Mapping[str, Any]:
    if hasattr(entry, "to_dict"):
        payload = entry.to_dict()
    elif isinstance(entry, Mapping):
        payload = dict(entry)
    else:
        raise TypeError("workspace entry must be a mapping or expose to_dict()")
    return dict(payload)


def hala_circuit_build_workspace_entry(
    bundle: HalaCircuitFrozenBundle,
) -> "HalaCircuitFoundationWorkspaceEntry":
    from hala.circuit.foundation import (
        HALA_CIRCUIT_FOUNDATION_PACKET_ASSET,
        HALA_CIRCUIT_WORKSPACE_ENTRY_ID,
        HalaCircuitFoundationWorkspaceEntry,
        hala_circuit_acceptance_evaluation,
        hala_circuit_public_sample_packages,
        hala_circuit_template_assets,
        hala_circuit_workspace_asset_inventory,
        hala_circuit_workspace_diagnostics,
        hala_circuit_workspace_entry_integration_targets,
        hala_circuit_workflow_reviews,
    )

    missing_fields = _hala_circuit_bundle_workspace_entry_missing_fields(bundle)
    if missing_fields:
        raise ValueError(
            "frozen bundle is missing required package or integration entries: "
            + ", ".join(missing_fields)
        )
    if bundle.schematic.workspace_entry != bundle.workspace_entry:
        raise ValueError(
            "schematic workspace entry must match the bundle workspace entry before projecting workspace routes"
        )
    if bundle.schematic.project_entry != bundle.project_entry:
        raise ValueError(
            "schematic project entry must match the bundle project entry before projecting workspace routes"
        )

    return HalaCircuitFoundationWorkspaceEntry(
        entry_id=HALA_CIRCUIT_WORKSPACE_ENTRY_ID,
        foundation_packet_asset=HALA_CIRCUIT_FOUNDATION_PACKET_ASSET,
        route_contracts=_hala_circuit_bundle_workspace_routes(bundle),
        public_sample_packages=hala_circuit_public_sample_packages(),
        template_assets=hala_circuit_template_assets(),
        acceptance_evaluation=hala_circuit_acceptance_evaluation(),
        workflow_reviews=hala_circuit_workflow_reviews(),
        asset_inventory=hala_circuit_workspace_asset_inventory(),
        integration_targets=hala_circuit_workspace_entry_integration_targets(),
        diagnostics=hala_circuit_workspace_diagnostics(),
    )


def hala_circuit_validate_workspace_entry(
    bundle: HalaCircuitFrozenBundle,
    entry: Any,
) -> Tuple[DiagnosticRecord, ...]:
    diagnostics: List[DiagnosticRecord] = []
    missing_fields = _hala_circuit_bundle_workspace_entry_missing_fields(bundle)

    if missing_fields:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_WORKSPACE_ENTRY_BUILD_INPUT_MISSING",
                DiagnosticSeverity.WARNING,
                "frozen bundle is missing required package or integration entries for workspace projection",
                {"missing_fields": missing_fields},
            )
        )
    if bundle.schematic.workspace_entry != bundle.workspace_entry:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_WORKSPACE_ENTRY_MISMATCH",
                DiagnosticSeverity.WARNING,
                "schematic workspace entry must match the bundle workspace entry",
                {
                    "schematic_workspace_entry": bundle.schematic.workspace_entry,
                    "bundle_workspace_entry": bundle.workspace_entry,
                },
            )
        )
    if bundle.schematic.project_entry != bundle.project_entry:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_PROJECT_ENTRY_MISMATCH",
                DiagnosticSeverity.WARNING,
                "schematic project entry must match the bundle project entry",
                {
                    "schematic_project_entry": bundle.schematic.project_entry,
                    "bundle_project_entry": bundle.project_entry,
                },
            )
        )
    if diagnostics:
        return tuple(diagnostics)

    expected_entry = hala_circuit_build_workspace_entry(bundle)
    expected_payload = expected_entry.to_dict()
    actual_payload = _hala_circuit_workspace_entry_payload(entry)
    missing_sections = tuple(
        key for key in expected_payload if key not in actual_payload
    )
    extra_sections = tuple(
        sorted(key for key in actual_payload if key not in expected_payload)
    )
    drifted_sections = tuple(
        key
        for key in expected_payload
        if key in actual_payload
        and _hala_circuit_canonical(actual_payload[key])
        != _hala_circuit_canonical(expected_payload[key])
    )

    if missing_sections or extra_sections or drifted_sections:
        diagnostics.append(
            _hala_circuit_diagnostic(
                "HALA_CIRCUIT_WORKSPACE_ENTRY_CONTRACT_DRIFT",
                DiagnosticSeverity.WARNING,
                "workspace entry has drifted away from the frozen bundle projection",
                {
                    "missing_sections": missing_sections,
                    "extra_sections": extra_sections,
                    "drifted_sections": drifted_sections,
                },
            )
        )
        return tuple(diagnostics)

    diagnostics.append(
        _hala_circuit_diagnostic(
            "HALA_CIRCUIT_WORKSPACE_ENTRY_READY",
            DiagnosticSeverity.INFO,
            "foundation-frozen schematic workspace entry is ready for frozen bundles and public samples",
            {
                "entry_id": expected_entry.entry_id,
                "route_count": len(expected_entry.route_contracts),
                "public_sample_count": len(expected_entry.public_sample_packages),
            },
        )
    )
    return tuple(diagnostics)


def hala_circuit_write_workspace_entry(
    path: str | Path,
    bundle: HalaCircuitFrozenBundle,
    *,
    indent: int = 2,
) -> Path:
    return hala_circuit_write_json_asset(
        path,
        hala_circuit_build_workspace_entry(bundle),
        indent=indent,
    )


def hala_circuit_write_json_asset(
    path: str | Path,
    asset: Any,
    *,
    indent: int = 2,
) -> Path:
    target = Path(path)
    payload = asset.to_dict() if hasattr(asset, "to_dict") else asset
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(
        json.dumps(_hala_circuit_plain(payload), ensure_ascii=True, indent=indent),
        encoding="utf-8",
    )
    return target


def hala_circuit_read_json_asset(path: str | Path) -> Any:
    return json.loads(Path(path).read_text(encoding="utf-8"))


def hala_circuit_write_frozen_bundle(
    path: str | Path,
    bundle: HalaCircuitFrozenBundle,
    *,
    indent: int = 2,
) -> Path:
    return hala_circuit_write_json_asset(path, bundle, indent=indent)


def hala_circuit_load_frozen_bundle(path: str | Path) -> HalaCircuitFrozenBundle:
    payload = hala_circuit_read_json_asset(path)
    return hala_circuit_bundle_from_dict(payload)


def hala_circuit_list_builtin_bundles() -> Tuple[str, ...]:
    asset_dir = _hala_circuit_builtin_asset_dir()
    if not asset_dir.exists():
        return ()
    return tuple(sorted(path.stem for path in asset_dir.glob("*.json")))


def hala_circuit_load_builtin_bundle(name: str) -> HalaCircuitFrozenBundle:
    return hala_circuit_load_frozen_bundle(_hala_circuit_builtin_asset_dir() / f"{name}.json")


__all__ = [
    "HALA_CIRCUIT_EXPLANATION_CARD_ASSET",
    "HALA_CIRCUIT_NETLIST_CACHE_PACKAGE",
    "HALA_CIRCUIT_PROJECT_ENTRY",
    "HALA_CIRCUIT_REGRESSION_SAMPLE_PACKAGE",
    "HALA_CIRCUIT_RESULT_OBJECT_PACKAGE",
    "HALA_CIRCUIT_SCHEMA_VERSION",
    "HALA_CIRCUIT_SCHEMATIC_OBJECT_ASSET",
    "HALA_CIRCUIT_SCHEDULER_ENTRY",
    "HALA_CIRCUIT_SOLVER_CONDITION_SNAPSHOT_ASSET",
    "HALA_CIRCUIT_STAGE_NAME",
    "HALA_CIRCUIT_TOPOLOGY_TABLE_ASSET",
    "HALA_CIRCUIT_LAYOUT_RECORD_ASSET",
    "HALA_CIRCUIT_WORKSPACE_ENTRY",
    "HalaCircuitAcceptanceGate",
    "HalaCircuitExplanationCard",
    "HalaCircuitFrozenBoundaryPort",
    "HalaCircuitFrozenBundle",
    "HalaCircuitFrozenComponent",
    "HalaCircuitFrozenNet",
    "HalaCircuitLayoutAnnotation",
    "HalaCircuitLayoutPlacement",
    "HalaCircuitLayoutRecord",
    "HalaCircuitLayoutWire",
    "HalaCircuitSchematicObject",
    "HalaCircuitTopologyBranch",
    "HalaCircuitTopologyTable",
    "hala_circuit_build_explanation_card",
    "hala_circuit_build_layout_record",
    "hala_circuit_build_schematic_object",
    "hala_circuit_build_solver_condition_snapshot",
    "hala_circuit_build_workspace_entry",
    "hala_circuit_build_topology_table",
    "hala_circuit_bundle_from_formal_asset_documents_json",
    "hala_circuit_bundle_from_formal_asset_documents",
    "hala_circuit_bundle_from_dict",
    "hala_circuit_bundle_to_circuit",
    "hala_circuit_evaluate_acceptance_gate",
    "hala_circuit_export_sample_formal_asset_documents_format_json",
    "hala_circuit_export_sample_formal_asset_documents_json_document",
    "hala_circuit_formal_asset_document",
    "hala_circuit_formal_asset_document_read",
    "hala_circuit_formal_asset_document_status",
    "hala_circuit_formal_asset_documents",
    "hala_circuit_formal_asset_documents_format_json",
    "hala_circuit_formal_asset_sync_report_format",
    "hala_circuit_formal_asset_sync_report_format_json",
    "hala_circuit_freeze_spice_netlist",
    "hala_circuit_freeze_bundle",
    "hala_circuit_list_builtin_bundles",
    "hala_circuit_load_builtin_bundle",
    "hala_circuit_load_formal_asset_bundle",
    "hala_circuit_load_formal_asset_bundle_json_document",
    "hala_circuit_load_frozen_bundle",
    "hala_circuit_read_json_asset",
    "hala_circuit_regression_sample_asset_path",
    "hala_circuit_validate_frozen_bundle",
    "hala_circuit_verify_formal_asset_documents",
    "hala_circuit_validate_workspace_entry",
    "hala_circuit_write_frozen_bundle",
    "hala_circuit_write_formal_asset_document",
    "hala_circuit_write_formal_asset_documents",
    "hala_circuit_write_formal_asset_documents_json_document",
    "hala_circuit_write_formal_asset_sync_report_document",
    "hala_circuit_write_formal_asset_sync_report_json_document",
    "hala_circuit_write_json_asset",
    "hala_circuit_write_workspace_entry",
]
