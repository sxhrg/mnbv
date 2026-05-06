"""Foundation-frozen contracts for the HaLa ODE IVP surface."""

from __future__ import annotations

import bisect
from dataclasses import dataclass, fields
from enum import Enum
import math
from typing import Any, Dict, Mapping, Sequence, Tuple

try:
    from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
except ModuleNotFoundError:
    class DiagnosticSeverity(str, Enum):
        INFO = "info"
        WARNING = "warning"
        ERROR = "error"


    @dataclass(frozen=True)
    class DiagnosticRecord:
        code: str
        severity: DiagnosticSeverity
        message: str
        context: Dict[str, Any]

        def to_dict(self) -> Dict[str, Any]:
            return {
                "code": self.code,
                "severity": self.severity.value,
                "message": self.message,
                "context": dict(self.context),
            }


try:
    from hala.numeric._surface import PythonSurfaceBackendPacket, python_surface_backend_packet
except ModuleNotFoundError:
    @dataclass(frozen=True)
    class PythonSurfaceBackendPacket:
        surface: str
        selected_backend: str
        fallback_backend: str
        native_library_loaded: bool
        available_backends: Dict[str, bool]
        operations: Tuple[str, ...]
        diagnostics: Tuple[DiagnosticRecord, ...]

        def to_dict(self) -> Dict[str, Any]:
            return {
                "surface": self.surface,
                "selected_backend": self.selected_backend,
                "fallback_backend": self.fallback_backend,
                "native_library_loaded": self.native_library_loaded,
                "available_backends": dict(self.available_backends),
                "operations": list(self.operations),
                "diagnostics": [item.to_dict() for item in self.diagnostics],
            }


    def python_surface_backend_packet(
        surface: str,
        operations: Sequence[str],
    ) -> PythonSurfaceBackendPacket:
        return PythonSurfaceBackendPacket(
            surface=str(surface),
            selected_backend="python",
            fallback_backend="python",
            native_library_loaded=False,
            available_backends={
                "c_ctypes": False,
                "c_pybind": False,
                "rust": False,
                "zig": False,
            },
            operations=tuple(str(item) for item in operations),
            diagnostics=(
                DiagnosticRecord(
                    code="HALA_ODE_PYTHON_ONLY_SURFACE",
                    severity=DiagnosticSeverity.WARNING,
                    message=(
                        "ode foundation contracts are available, but optional numeric backends "
                        "are not installed in this environment"
                    ),
                    context={"selected_backend": "python"},
                ),
            ),
        )


HALA_ODE_OBJECT_SCHEMA_VERSION = 1
HALA_ODE_OBJECT_VERSION_TAG = "hala.ode.foundation.v1"
HALA_ODE_FOUNDATION_PACKET = "P1-ODE-FOUNDATION-001"
HALA_ODE_WORKSPACE_ENTRY = "hala.workspace.ode_ivp"
HALA_ODE_SCHEDULER_ENTRY = "hala.scheduler.ode_ivp"
HALA_ODE_PROJECT_ENTRY = "hala.project.ode_ivp"
HALA_ODE_WORKSPACE_PACKET = "P1-ODE-WORKSPACE-001"
HALA_ODE_HARDWARE_EVALUATION_PACKET = "P1-ODE-HARDWARE-EVAL-001"
HALA_ODE_CPU_BASELINE_PACKET = "P1-ODE-CPU-BASELINE-001"
HALA_ODE_BACKFLOW_CONTRACT_PACKET = "P1-ODE-BACKFLOW-001"

_ODE_PUBLIC_OPERATIONS = (
    "system_definition",
    "initial_value_specification",
    "event_rule_loading",
    "solver_selection",
    "error_control_configuration",
    "step_trace_recording",
    "result_archive",
    "teaching_example_delivery",
    "shooting_method_reproduction",
    "acceptance_sample_pack",
    "workspace_entry",
)

_ODE_CORE_WORKFLOW_IDS = (
    "system_modeling_and_initial_value_confirmation",
    "event_rule_loading",
    "solver_selection_and_error_control",
)

_ODE_DELIVERY_WORKFLOW_IDS = (
    "teaching_example_delivery",
    "shooting_method_reproduction",
)

_ODE_WORKFLOW_IDS = _ODE_CORE_WORKFLOW_IDS + _ODE_DELIVERY_WORKFLOW_IDS

_ODE_PUBLIC_CAPABILITIES = (
    "formal_system_definition_object",
    "formal_initial_value_specification",
    "formal_step_trace_record",
    "formal_result_archive",
    "formal_dynamics_result_object_pack",
    "formal_time_advance_event_cache_pack",
    "formal_acceptance_sample_pack",
    "formal_industrial_operating_condition_regression_pack",
    "formal_ode_ivp_workspace_entry",
    "workflow_system_modeling_and_initial_value_confirmation",
    "workflow_event_rule_loading",
    "workflow_solver_selection_and_error_control",
    "workflow_teaching_example_delivery",
    "workflow_shooting_method_reproduction",
)

_ODE_INTERNAL_VALIDATION_CAPABILITIES = (
    "matlab_ode_suite_migration_reference",
    "simulink_solver_capability_baseline",
    "sundials_result_interpretation_baseline",
    "foundation_frozen_cpu_baseline_profile",
    "avx2_batch_stepping_evaluation",
    "avx512_jacobian_error_control_evaluation",
    "cuda_parameter_sweep_evaluation",
    "external_bridge_exit_plan",
)

_ODE_INTEGRATION_TARGETS = (
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space",
)

_ODE_RUNTIME_ALIGNMENT = (
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
)

_ODE_REFERENCE_PROFILES = (
    "matlab_ode_suite_workflow_reference",
    "simulink_solver_capability_threshold",
    "sundials_result_interpretation_threshold",
)

_ODE_DIAGNOSTIC_TAGS = (
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "ode.system_definition_object",
    "ode.initial_value_specification",
    "ode.step_trace_record",
    "ode.result_archive",
)

_ODE_FROZEN_OBJECTS = (
    "system_definition_object",
    "initial_value_specification",
    "step_trace_record",
    "result_archive",
)

_ODE_DYNAMICS_RESULT_OBJECT_PACK_ID = "dynamics_result_object_pack"
_ODE_DYNAMICS_RESULT_OBJECT_PACK_ASSET_PATH = "dynamics_result_object_pack"
_ODE_DYNAMICS_RESULT_OBJECT_PACK_CONTENTS = (
    "dynamics_result_object_pack/system_definition_object",
    "dynamics_result_object_pack/result_archive",
)
_ODE_TIME_ADVANCE_EVENT_CACHE_PACK_ID = "time_advance_event_cache_pack"
_ODE_TIME_ADVANCE_EVENT_CACHE_PACK_ASSET_PATH = "time_advance_event_cache_pack"
_ODE_TIME_ADVANCE_EVENT_CACHE_PACK_CONTENTS = (
    "time_advance_event_cache_pack/initial_value_specification",
    "time_advance_event_cache_pack/step_trace_record",
    "time_advance_event_cache_pack/event_audit_report",
)

_ODE_FOUNDATION_PACKET_ASSET = "foundation_packet.json"
_ODE_WORKSPACE_ENTRY_ASSET = "workspace_entry.json"
_ODE_ACCEPTANCE_REPORT_ASSET = "acceptance_report.json"
_ODE_WORKSPACE_BUNDLE_ASSET = "workspace_bundle.json"
_ODE_FOUNDATION_BACKFLOW_CONTRACT_ASSET = "documentation/foundation_backflow_contract.json"
_ODE_FOUNDATION_FROZEN_CPU_BASELINE_ASSET = "performance_profiles/foundation_frozen_cpu_baseline.json"
_ODE_HARDWARE_PROMOTION_EVALUATION_ASSET = "performance_profiles/hardware_promotion_evaluation.json"
_ODE_ACCEPTANCE_SAMPLE_ASSETS = (
    "teaching_samples/ivp_teaching_sample.json",
    "research_samples/bvp_shooting_method_reproduction.json",
    "regression_samples/industrial_operating_condition_regression_pack.json",
)
_ODE_FOUNDATION_BACKFLOW_TARGETS = (
    "document_02.shared_dynamics_object_contracts",
    "document_02.shared_runtime_diagnostic_contracts",
    "document_02.shared_workflow_templates",
    "document_02.shared_benchmark_profiles",
)
_ODE_FOUNDATION_BACKFLOW_TOPIC = "ode_initial_value_problem"
_ODE_BACKFLOW_WRITEBACK_RULE = (
    "Any reusable object, diagnostic, template, or benchmark repeatedly invoked by "
    "system modeling and initial-value confirmation, event-rule loading, or solver "
    "selection and error-control must be written back to document 02 instead of staying "
    "private to the ODE topic."
)
_ODE_BACKFLOW_SUPPORTING_ASSETS = (
    _ODE_FOUNDATION_PACKET_ASSET,
    _ODE_WORKSPACE_ENTRY_ASSET,
    "teaching_samples/ivp_teaching_sample.json",
    "research_samples/bvp_shooting_method_reproduction.json",
    "regression_samples/industrial_operating_condition_regression_pack.json",
    _ODE_FOUNDATION_FROZEN_CPU_BASELINE_ASSET,
)


class OdeStage(str, Enum):
    FOUNDATION_FROZEN = "foundation_frozen"
    FIRST_USABLE = "first_usable_capability"
    CROSS_MODULE = "cross_module_coordination"
    PERFORMANCE_CLOSURE = "performance_closure"


class OdeCommitmentLevel(str, Enum):
    PUBLIC_MAINLINE = "public_mainline"
    INTERNAL_VALIDATION = "internal_validation"


class OdeGateDimension(str, Enum):
    FUNCTIONAL_COMPLETENESS = "functional_completeness"
    NUMERICAL_STABILITY = "numerical_stability"
    PERFORMANCE_CEILING = "performance_ceiling"


_ODE_STATUS_LABEL_BY_CODE = {
    0: "success",
    1: "event_terminal",
    -1: "max_steps",
    -2: "stiff_detected",
    -3: "singular",
    -4: "event_terminal",
    -5: "diverged",
    -6: "invalid_input",
}

_ODE_STATUS_ALIAS_MAP = {
    "success": "success",
    "ok": "success",
    "complete": "success",
    "completed": "success",
    "finished": "success",
    "event": "event_terminal",
    "eventterminal": "event_terminal",
    "event_terminal": "event_terminal",
    "terminalevent": "event_terminal",
    "terminal_event": "event_terminal",
    "terminated": "event_terminal",
    "terminated_by_event": "event_terminal",
    "maxstep": "max_steps",
    "maxsteps": "max_steps",
    "max_step": "max_steps",
    "max_steps": "max_steps",
    "maxstepsexceeded": "max_steps",
    "max_steps_exceeded": "max_steps",
    "toomanysteps": "max_steps",
    "too_many_steps": "max_steps",
    "stiff": "stiff_detected",
    "stiffdetected": "stiff_detected",
    "stiff_detected": "stiff_detected",
    "stiffnessdetected": "stiff_detected",
    "stiffness_detected": "stiff_detected",
    "singular": "singular",
    "singularmatrix": "singular",
    "singular_matrix": "singular",
    "singularjacobian": "singular",
    "singular_jacobian": "singular",
    "diverged": "diverged",
    "divergence": "diverged",
    "invalid": "invalid_input",
    "invalidinput": "invalid_input",
    "invalid_input": "invalid_input",
    "failed": "failed",
    "failure": "failed",
    "error": "failed",
}

_ODE_STATUS_DEFAULT_MESSAGES = {
    "success": "integration completed",
    "event_terminal": "integration stopped by a terminal event",
    "max_steps": "integration stopped after reaching the configured step limit",
    "stiff_detected": "integration stopped after stiffness was detected",
    "singular": "integration stopped because the implicit system became singular",
    "diverged": "integration diverged before reaching the requested time horizon",
    "invalid_input": "integration input did not satisfy the frozen ODE IVP contract",
    "failed": "integration did not complete successfully",
}

_ODE_EVENT_DIRECTION_ALIASES = {
    "any": "any",
    "either": "any",
    "both": "any",
    "rising": "rising",
    "positive": "rising",
    "positive_crossing": "rising",
    "increasing": "rising",
    "falling": "falling",
    "negative": "falling",
    "negative_crossing": "falling",
    "decreasing": "falling",
}

_ODE_TOLERANCE_MODES = {
    "scalar",
    "vector",
}

_ODE_ERROR_NORM_KINDS = {
    "weighted_rms",
}

_ODE_SOLVER_PROFILE_HINTS = {
    "rk4": ("explicit_runge_kutta", "fixed_step", False, False),
    "dopri5": ("explicit_runge_kutta", "pid", True, True),
    "dopri853": ("explicit_runge_kutta", "pid", True, True),
    "verner65": ("explicit_runge_kutta", "pid", True, True),
    "adams": ("multistep_explicit", "predictor_corrector", True, True),
    "bdf": ("multistep_implicit", "gustafsson", True, False),
    "radau": ("implicit_runge_kutta", "newton_embedded", True, True),
    "sdirk": ("implicit_runge_kutta", "gustafsson", True, True),
    "rosenbrock": ("linearly_implicit", "gustafsson", True, True),
}


def _plain_value(value: Any) -> Any:
    if isinstance(value, Enum):
        return value.value
    if hasattr(value, "to_dict"):
        return value.to_dict()
    if isinstance(value, tuple):
        return [_plain_value(item) for item in value]
    if isinstance(value, list):
        return [_plain_value(item) for item in value]
    if isinstance(value, dict):
        return {key: _plain_value(item) for key, item in value.items()}
    return value


def _dataclass_to_dict(value: Any) -> Dict[str, Any]:
    return {field.name: _plain_value(getattr(value, field.name)) for field in fields(value)}


def _ode_diagnostic(
    code: str,
    severity: DiagnosticSeverity,
    message: str,
    context: Mapping[str, Any] | None = None,
) -> DiagnosticRecord:
    return DiagnosticRecord(
        code=code,
        severity=severity,
        message=message,
        context={} if context is None else dict(context),
    )


def _ode_frozen_surface_packet() -> PythonSurfaceBackendPacket:
    # Foundation-frozen assets must stay reproducible across environments.
    # Live backend discovery remains available via hala.ode.ode_surface_packet().
    return PythonSurfaceBackendPacket(
        surface="ode",
        selected_backend="c_ctypes",
        fallback_backend="python",
        native_library_loaded=True,
        available_backends={
            "c_ctypes": True,
            "c_pybind": True,
            "rust": False,
            "zig": False,
        },
        operations=_ODE_PUBLIC_OPERATIONS,
        diagnostics=(
            _ode_diagnostic(
                code="HALA_ODE_CTYPES_ACTIVE",
                severity=DiagnosticSeverity.INFO,
                message="ode surface is dispatching through the ctypes native bridge",
                context={"backend": "c_ctypes"},
            ),
        ),
    )


def _ode_require_nonempty_text(value: Any, field_name: str) -> str:
    text = str(value)
    if not text:
        raise ValueError(f"{field_name} must not be empty")
    return text


def _ode_validate_schema_version(schema_version: int, field_name: str = "schema_version") -> int:
    normalized = int(schema_version)
    if normalized != HALA_ODE_OBJECT_SCHEMA_VERSION:
        raise ValueError(
            f"{field_name} must equal {HALA_ODE_OBJECT_SCHEMA_VERSION}, got {normalized}"
        )
    return normalized


def _ode_validate_version_tag(version_tag: str, field_name: str = "version_tag") -> str:
    normalized = _ode_require_nonempty_text(version_tag, field_name)
    if normalized != HALA_ODE_OBJECT_VERSION_TAG:
        raise ValueError(
            f"{field_name} must equal {HALA_ODE_OBJECT_VERSION_TAG}, got {normalized}"
        )
    return normalized


def _ode_validate_integration_targets(
    values: Sequence[str],
    field_name: str,
    *,
    require_foundation_targets: bool = True,
) -> Tuple[str, ...]:
    normalized = _ode_text_items(values)
    if not normalized:
        raise ValueError(f"{field_name} must not be empty")
    if require_foundation_targets and not set(_ODE_INTEGRATION_TARGETS).issubset(set(normalized)):
        raise ValueError(f"{field_name} must include the frozen workspace integration targets")
    return normalized


def _ode_validate_frozen_object_binding(
    *,
    workspace_entry: str,
    scheduler_entry: str,
    project_entry: str,
    asset_path: str,
    expected_asset_path: str,
    field_prefix: str,
) -> None:
    if _ode_require_nonempty_text(workspace_entry, f"{field_prefix}.workspace_entry") != HALA_ODE_WORKSPACE_ENTRY:
        raise ValueError(
            f"{field_prefix}.workspace_entry must equal the frozen workspace entry {HALA_ODE_WORKSPACE_ENTRY}"
        )
    if _ode_require_nonempty_text(scheduler_entry, f"{field_prefix}.scheduler_entry") != HALA_ODE_SCHEDULER_ENTRY:
        raise ValueError(
            f"{field_prefix}.scheduler_entry must equal the frozen scheduler entry {HALA_ODE_SCHEDULER_ENTRY}"
        )
    if _ode_require_nonempty_text(project_entry, f"{field_prefix}.project_entry") != HALA_ODE_PROJECT_ENTRY:
        raise ValueError(
            f"{field_prefix}.project_entry must equal the frozen project entry {HALA_ODE_PROJECT_ENTRY}"
        )
    if _ode_require_nonempty_text(asset_path, f"{field_prefix}.asset_path") != expected_asset_path:
        raise ValueError(
            f"{field_prefix}.asset_path must equal the frozen asset path {expected_asset_path}"
        )


def _ode_archive_asset_from_asset_path(asset_path: str, field_name: str) -> str:
    normalized_asset_path = _ode_require_nonempty_text(asset_path, field_name)
    if normalized_asset_path.endswith(".json"):
        return normalized_asset_path
    return f"{normalized_asset_path}.json"


def _ode_acceptance_sample_archive_asset(sample_pack: "OdeAcceptanceSamplePack") -> str:
    return _ode_archive_asset_from_asset_path(sample_pack.asset_path, "sample_pack.asset_path")


def _ode_validate_workspace_entry_asset_reference(
    *,
    asset_reference: str,
    expected_asset_reference: str,
    referenced_asset_path: str,
    expected_asset_path: str,
    field_name: str,
    referenced_field_name: str,
) -> None:
    if _ode_require_nonempty_text(asset_reference, field_name) != expected_asset_reference:
        raise ValueError(f"{field_name} must equal the frozen asset reference {expected_asset_reference}")
    if _ode_require_nonempty_text(referenced_asset_path, referenced_field_name) != expected_asset_path:
        raise ValueError(f"{referenced_field_name} must equal the frozen asset path {expected_asset_path}")


def _ode_validate_workspace_entry_packet_reference(
    *,
    asset_reference: str,
    expected_asset_reference: str,
    referenced_packet_id: str,
    expected_packet_id: str,
    field_name: str,
    referenced_field_name: str,
) -> None:
    if _ode_require_nonempty_text(asset_reference, field_name) != expected_asset_reference:
        raise ValueError(f"{field_name} must equal the frozen asset reference {expected_asset_reference}")
    if _ode_require_nonempty_text(referenced_packet_id, referenced_field_name) != expected_packet_id:
        raise ValueError(f"{referenced_field_name} must equal the frozen packet id {expected_packet_id}")


def _ode_validate_workspace_entry_asset_sequence_binding(
    *,
    workspace_asset: Mapping[str, Any],
    field_name: str,
    field_value: Sequence[str],
) -> None:
    if field_name not in workspace_asset:
        raise ValueError(f"workspace asset must publish {field_name}")
    if tuple(_ode_text_items(field_value)) != tuple(_ode_text_items(workspace_asset[field_name])):
        raise ValueError(f"workspace_entry.{field_name} must match the frozen workspace asset")


def _ode_validate_workspace_entry_asset_integer_binding(
    *,
    workspace_asset: Mapping[str, Any],
    field_name: str,
    field_value: int,
) -> None:
    if field_name not in workspace_asset:
        raise ValueError(f"workspace asset must publish {field_name}")
    if int(field_value) != int(workspace_asset[field_name]):
        raise ValueError(f"workspace_entry.{field_name} must match the frozen workspace asset")


def _ode_validate_acceptance_sample_asset_bindings(
    acceptance_sample_assets: Sequence[str],
    acceptance_samples: Sequence["OdeAcceptanceSamplePack"],
) -> Tuple[str, ...]:
    normalized_assets = tuple(
        _ode_require_nonempty_text(value, "acceptance_sample_assets")
        for value in _ode_text_items(acceptance_sample_assets)
    )
    expected_assets = tuple(
        _ode_acceptance_sample_archive_asset(sample_pack)
        for sample_pack in acceptance_samples
    )

    if len(normalized_assets) != len(expected_assets):
        raise ValueError("acceptance_sample_assets must align with acceptance_samples")
    if len(set(normalized_assets)) != len(normalized_assets):
        raise ValueError("acceptance_sample_assets must not contain duplicate asset paths")
    if normalized_assets != expected_assets:
        raise ValueError(
            "acceptance_sample_assets must preserve acceptance_samples asset_path order and json archive names"
        )
    return normalized_assets


def _ode_validate_diagnostic_records(
    diagnostics: Sequence[DiagnosticRecord],
    field_name: str = "diagnostics",
) -> Tuple[DiagnosticRecord, ...]:
    normalized = tuple(diagnostics)
    for diagnostic in normalized:
        if not isinstance(diagnostic, DiagnosticRecord):
            raise ValueError(f"{field_name} must contain DiagnosticRecord entries")
        _ode_require_nonempty_text(diagnostic.code, "diagnostic.code")
        _ode_require_nonempty_text(diagnostic.message, "diagnostic.message")
    return normalized


def _ode_status_key(value: str) -> str:
    return value.strip().lower().replace("-", "_").replace(" ", "_")


def _ode_normalize_status_label(value: Any) -> str:
    if isinstance(value, Enum):
        value = value.value

    if isinstance(value, str):
        normalized = _ode_require_nonempty_text(value, "status")
        alias = _ODE_STATUS_ALIAS_MAP.get(_ode_status_key(normalized).replace("_", ""))
        if alias is None:
            alias = _ODE_STATUS_ALIAS_MAP.get(_ode_status_key(normalized))
        return normalized if alias is None else alias

    try:
        status_code = int(value)
    except (TypeError, ValueError) as exc:
        raise ValueError("status must be a non-empty string or integer code") from exc

    return _ODE_STATUS_LABEL_BY_CODE.get(status_code, "failed")


def _ode_default_status_message(status: str) -> str:
    return _ODE_STATUS_DEFAULT_MESSAGES.get(status, "")


def _ode_normalize_event_direction(value: Any) -> str:
    normalized = _ode_require_nonempty_text(value, "direction")
    key = _ode_status_key(normalized).replace("_", "")
    alias = _ODE_EVENT_DIRECTION_ALIASES.get(key)
    if alias is None:
        alias = _ODE_EVENT_DIRECTION_ALIASES.get(_ode_status_key(normalized))
    if alias is None:
        raise ValueError(f"unsupported event direction: {normalized}")
    return alias


def _ode_normalize_text_choice(value: Any, field_name: str, choices: set[str]) -> str:
    normalized = _ode_status_key(_ode_require_nonempty_text(value, field_name))
    if normalized not in choices:
        expected = ", ".join(sorted(choices))
        raise ValueError(f"{field_name} must be one of: {expected}")
    return normalized


def _ode_finite_float(value: Any, field_name: str) -> float:
    normalized = float(value)
    if not math.isfinite(normalized):
        raise ValueError(f"{field_name} must be finite")
    return normalized


def _ode_positive_float(value: Any, field_name: str) -> float:
    normalized = _ode_finite_float(value, field_name)
    if normalized <= 0.0:
        raise ValueError(f"{field_name} must be positive")
    return normalized


def _ode_nonnegative_finite_float(value: Any, field_name: str) -> float:
    normalized = _ode_finite_float(value, field_name)
    if normalized < 0.0:
        raise ValueError(f"{field_name} must be non-negative")
    return normalized


@dataclass(frozen=True)
class OdeParameterBinding:
    parameter_name: str
    parameter_value: float
    source_tag: str
    role: str = "model_parameter"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeEventRuleContract:
    rule_name: str
    direction: str
    terminal: bool
    enabled: bool
    source_tag: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeErrorControlProfile:
    solver_name: str
    method_family: str
    step_controller: str
    tolerance_mode: str
    error_norm_kind: str
    rtol: float
    atol: float
    max_steps: int
    initial_step: float
    min_step: float
    max_step: float
    adaptive: bool
    dense_output: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeSystemDefinition:
    system_id: str
    system_type: str
    n_vars: int
    parameter_names: Tuple[str, ...]
    event_rule_names: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    parameter_bindings: Tuple[OdeParameterBinding, ...] = ()
    event_rule_contracts: Tuple[OdeEventRuleContract, ...] = ()
    workspace_entry: str = HALA_ODE_WORKSPACE_ENTRY
    scheduler_entry: str = HALA_ODE_SCHEDULER_ENTRY
    project_entry: str = HALA_ODE_PROJECT_ENTRY
    schema_version: int = HALA_ODE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ODE_OBJECT_VERSION_TAG
    asset_path: str = "dynamics_result_object_pack/system_definition_object"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeInitialValueSpecification:
    system_id: str
    t0: float
    state_labels: Tuple[str, ...]
    y0: Tuple[float, ...]
    source_tag: str
    consistent: bool
    workspace_entry: str = HALA_ODE_WORKSPACE_ENTRY
    scheduler_entry: str = HALA_ODE_SCHEDULER_ENTRY
    project_entry: str = HALA_ODE_PROJECT_ENTRY
    schema_version: int = HALA_ODE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ODE_OBJECT_VERSION_TAG
    asset_path: str = "time_advance_event_cache_pack/initial_value_specification"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeStepTraceRecord:
    system_id: str
    solver_name: str
    accepted_steps: int
    rejected_steps: int
    event_hits: int
    time_grid: Tuple[float, ...]
    state_preview: Tuple[Tuple[float, ...], ...]
    error_control_profile: OdeErrorControlProfile | None = None
    workspace_entry: str = HALA_ODE_WORKSPACE_ENTRY
    scheduler_entry: str = HALA_ODE_SCHEDULER_ENTRY
    project_entry: str = HALA_ODE_PROJECT_ENTRY
    schema_version: int = HALA_ODE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ODE_OBJECT_VERSION_TAG
    asset_path: str = "time_advance_event_cache_pack/step_trace_record"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeEventObject:
    system_id: str
    rule_name: str
    event_index: int
    t_event: float
    state_snapshot: Tuple[float, ...]
    direction: str
    terminal: bool
    source_tag: str
    workspace_entry: str = HALA_ODE_WORKSPACE_ENTRY
    scheduler_entry: str = HALA_ODE_SCHEDULER_ENTRY
    project_entry: str = HALA_ODE_PROJECT_ENTRY
    schema_version: int = HALA_ODE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ODE_OBJECT_VERSION_TAG
    asset_path: str = "time_advance_event_cache_pack/event_object"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeRootLocationRecord:
    system_id: str
    rule_name: str
    event_index: int
    bracket_start_time: float
    bracket_end_time: float
    located_time: float
    location_method: str
    direction: str
    terminal: bool
    source_tag: str
    workspace_entry: str = HALA_ODE_WORKSPACE_ENTRY
    scheduler_entry: str = HALA_ODE_SCHEDULER_ENTRY
    project_entry: str = HALA_ODE_PROJECT_ENTRY
    schema_version: int = HALA_ODE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ODE_OBJECT_VERSION_TAG
    asset_path: str = "time_advance_event_cache_pack/root_location_record"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeJumpStatePack:
    system_id: str
    rule_name: str
    event_index: int
    t_event: float
    pre_event_time: float
    post_event_time: float
    pre_event_state: Tuple[float, ...]
    event_state: Tuple[float, ...]
    post_event_state: Tuple[float, ...]
    jump_applied: bool
    terminal: bool
    source_tag: str
    workspace_entry: str = HALA_ODE_WORKSPACE_ENTRY
    scheduler_entry: str = HALA_ODE_SCHEDULER_ENTRY
    project_entry: str = HALA_ODE_PROJECT_ENTRY
    schema_version: int = HALA_ODE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ODE_OBJECT_VERSION_TAG
    asset_path: str = "time_advance_event_cache_pack/jump_state_pack"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeEventAuditReport:
    system_id: str
    solver_name: str
    event_count: int
    terminal_event_count: int
    event_objects: Tuple[OdeEventObject, ...]
    root_location_records: Tuple[OdeRootLocationRecord, ...]
    jump_state_packs: Tuple[OdeJumpStatePack, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    workspace_entry: str = HALA_ODE_WORKSPACE_ENTRY
    scheduler_entry: str = HALA_ODE_SCHEDULER_ENTRY
    project_entry: str = HALA_ODE_PROJECT_ENTRY
    schema_version: int = HALA_ODE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ODE_OBJECT_VERSION_TAG
    asset_path: str = "time_advance_event_cache_pack/event_audit_report"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeResultArchive:
    system_definition: OdeSystemDefinition
    initial_values: OdeInitialValueSpecification
    step_trace: OdeStepTraceRecord
    status: str
    message: str
    workspace_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    workspace_entry: str = HALA_ODE_WORKSPACE_ENTRY
    scheduler_entry: str = HALA_ODE_SCHEDULER_ENTRY
    project_entry: str = HALA_ODE_PROJECT_ENTRY
    schema_version: int = HALA_ODE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ODE_OBJECT_VERSION_TAG
    asset_path: str = "dynamics_result_object_pack/result_archive"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeDynamicsResultObjectPack:
    system_definition: OdeSystemDefinition
    result_archive: OdeResultArchive
    integration_targets: Tuple[str, ...]
    contained_assets: Tuple[str, ...] = _ODE_DYNAMICS_RESULT_OBJECT_PACK_CONTENTS
    pack_id: str = _ODE_DYNAMICS_RESULT_OBJECT_PACK_ID
    workspace_entry: str = HALA_ODE_WORKSPACE_ENTRY
    scheduler_entry: str = HALA_ODE_SCHEDULER_ENTRY
    project_entry: str = HALA_ODE_PROJECT_ENTRY
    schema_version: int = HALA_ODE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ODE_OBJECT_VERSION_TAG
    asset_path: str = _ODE_DYNAMICS_RESULT_OBJECT_PACK_ASSET_PATH

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeTimeAdvanceEventCachePack:
    initial_values: OdeInitialValueSpecification
    step_trace: OdeStepTraceRecord
    event_audit_report: OdeEventAuditReport
    integration_targets: Tuple[str, ...]
    contained_assets: Tuple[str, ...] = _ODE_TIME_ADVANCE_EVENT_CACHE_PACK_CONTENTS
    pack_id: str = _ODE_TIME_ADVANCE_EVENT_CACHE_PACK_ID
    workspace_entry: str = HALA_ODE_WORKSPACE_ENTRY
    scheduler_entry: str = HALA_ODE_SCHEDULER_ENTRY
    project_entry: str = HALA_ODE_PROJECT_ENTRY
    schema_version: int = HALA_ODE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ODE_OBJECT_VERSION_TAG
    asset_path: str = _ODE_TIME_ADVANCE_EVENT_CACHE_PACK_ASSET_PATH

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeFormalObject:
    object_id: str
    display_name: str
    asset_path: str
    commitment: OdeCommitmentLevel
    required_by_workflows: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    schema_version: int = HALA_ODE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ODE_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeWorkflowContract:
    workflow_id: str
    display_name: str
    required_objects: Tuple[str, ...]
    outputs: Tuple[str, ...]
    commitment: OdeCommitmentLevel

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeCapabilityContract:
    capability_id: str
    commitment: OdeCommitmentLevel
    promotion_stage: OdeStage
    promotion_rule: str
    workflows: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeWorkflowServiceBinding:
    workflow_id: str
    commitment: OdeCommitmentLevel
    entrypoints: Tuple[str, ...]
    relation_notes: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeSharedFoundationAlignment:
    runtime_error_model: str
    diagnostic_tags: str
    allocator_and_object_pool: str
    array_tensor_sparse_container: str
    numeric_special_core: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeSharedFoundationReusePoint:
    reuse_id: str
    foundation_owner: str
    foundation_asset: str
    reuse_kind: str
    purpose: str
    required_objects: Tuple[str, ...]
    workflow_lanes: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]
    writeback_target: str
    commitment: OdeCommitmentLevel

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeAcceptanceGate:
    gate_id: str
    dimension: OdeGateDimension
    metric_id: str
    comparator: str
    threshold: float
    unit: str
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeTemplateAsset:
    template_id: str
    scenario: str
    workflow_id: str
    asset_path: str
    commitment: OdeCommitmentLevel
    reference_profile: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeFormalAssetPack:
    pack_id: str
    display_name: str
    asset_path: str
    contained_assets: Tuple[str, ...]
    reuse_workflows: Tuple[str, ...]
    commitment: OdeCommitmentLevel
    integration_targets: Tuple[str, ...]
    schema_version: int = HALA_ODE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ODE_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeStageDeliverable:
    deliverable_id: str
    category: str
    asset_path: str
    stage: OdeStage
    commitment: OdeCommitmentLevel
    audience: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeExternalBridge:
    bridge_id: str
    upstream: str
    scope: str
    commitment: OdeCommitmentLevel
    replacement_plan: str
    exit_condition: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeAcceptanceSamplePack:
    pack_id: str
    sample_id: str
    scenario: str
    workflow_id: str
    reference_profile: str
    public: bool
    required_gate_ids: Tuple[str, ...]
    expected_diagnostic_tags: Tuple[str, ...]
    system_definition: OdeSystemDefinition
    initial_values: OdeInitialValueSpecification
    step_trace: OdeStepTraceRecord
    result_archive: OdeResultArchive
    diagnostics: Tuple[DiagnosticRecord, ...]
    workspace_entry: str = HALA_ODE_WORKSPACE_ENTRY
    scheduler_entry: str = HALA_ODE_SCHEDULER_ENTRY
    project_entry: str = HALA_ODE_PROJECT_ENTRY
    schema_version: int = HALA_ODE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ODE_OBJECT_VERSION_TAG
    asset_path: str = "dynamics_regression_sample_pack"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdePerformanceMetric:
    metric_id: str
    value: float
    unit: str
    workflow_id: str
    solver_name: str
    device: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeFoundationFrozenCpuBaseline:
    packet: str
    stage: OdeStage
    asset_path: str
    reference_profile: str
    runtime_alignment: Tuple[str, ...]
    baseline_metrics: Tuple[OdePerformanceMetric, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdePromotionCandidate:
    lane: str
    baseline_metric_id: str
    baseline_value: float
    candidate_value: float
    promotion_condition: str
    user_visible_gain_required: bool
    user_workflow: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeHardwarePromotionEvaluation:
    packet: str
    stage: OdeStage
    asset_path: str
    exit_rule: str
    promotion_candidates: Tuple[OdePromotionCandidate, ...]
    runtime_alignment: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeFoundationBackflowContract:
    packet: str
    topic: str
    stage: OdeStage
    version_semantics: str
    asset_path: str
    foundation_freeze_ready: bool
    writeback_rule: str
    shared_foundation_reuse_points: Tuple[OdeSharedFoundationReusePoint, ...]
    foundation_backflow_targets: Tuple[str, ...]
    required_reuse_kinds: Tuple[str, ...]
    workflow_relationships: Tuple[OdeWorkflowContract, ...]
    integration_targets: Tuple[str, ...]
    shared_foundation_alignment: OdeSharedFoundationAlignment
    external_bridges: Tuple[OdeExternalBridge, ...]
    supporting_assets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeFoundationPacket:
    packet: str
    stage: OdeStage
    surface_packet: PythonSurfaceBackendPacket
    version_semantics: str
    frozen_objects: Tuple[str, ...]
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]
    internal_validation_only_capabilities: Tuple[str, ...]
    capability_contracts: Tuple[OdeCapabilityContract, ...]
    workflow_service_bindings: Tuple[OdeWorkflowServiceBinding, ...]
    shared_foundation_alignment: OdeSharedFoundationAlignment
    shared_foundation_reuse_points: Tuple[OdeSharedFoundationReusePoint, ...]
    foundation_backflow_targets: Tuple[str, ...]
    backflow_contract_asset: str
    formal_objects: Tuple[OdeFormalObject, ...]
    formal_asset_packs: Tuple[OdeFormalAssetPack, ...]
    workflows: Tuple[OdeWorkflowContract, ...]
    acceptance_gates: Tuple[OdeAcceptanceGate, ...]
    template_assets: Tuple[OdeTemplateAsset, ...]
    stage_deliverables: Tuple[OdeStageDeliverable, ...]
    external_bridges: Tuple[OdeExternalBridge, ...]
    runtime_alignment: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    reference_profiles: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeWorkspaceEntry:
    entry_id: str
    foundation_packet: OdeFoundationPacket
    acceptance_samples: Tuple[OdeAcceptanceSamplePack, ...]
    foundation_frozen_cpu_baseline: OdeFoundationFrozenCpuBaseline
    hardware_promotion_evaluation: OdeHardwarePromotionEvaluation
    workspace_entry: str
    scheduler_entry: str
    project_entry: str
    integration_targets: Tuple[str, ...]
    foundation_packet_asset: str
    acceptance_report_asset: str
    acceptance_sample_assets: Tuple[str, ...]
    foundation_backflow_contract_asset: str
    foundation_frozen_cpu_baseline_asset: str
    hardware_promotion_evaluation_asset: str
    frozen_objects: Tuple[str, ...]
    public_capabilities: Tuple[str, ...]
    internal_validation_only_capabilities: Tuple[str, ...]
    capability_contract_count: int
    diagnostics: Tuple[DiagnosticRecord, ...]
    packet: str = HALA_ODE_WORKSPACE_PACKET
    schema_version: int = HALA_ODE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ODE_OBJECT_VERSION_TAG
    asset_path: str = "desktop_shell.workspace/ode_ivp_workspace_entry"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeAcceptanceEvaluationResult:
    gate_id: str
    dimension: OdeGateDimension
    metric_id: str
    comparator: str
    threshold: float
    observed_value: float
    unit: str
    passed: bool
    evidence_assets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeBuiltinAcceptanceReport:
    report_id: str
    stage: OdeStage
    overall_passed: bool
    gate_results: Tuple[OdeAcceptanceEvaluationResult, ...]
    public_sample_ids: Tuple[str, ...]
    workspace_entry: str = HALA_ODE_WORKSPACE_ENTRY
    scheduler_entry: str = HALA_ODE_SCHEDULER_ENTRY
    project_entry: str = HALA_ODE_PROJECT_ENTRY
    schema_version: int = HALA_ODE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ODE_OBJECT_VERSION_TAG
    asset_path: str = "desktop_shell.workspace/ode_ivp_acceptance_report"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OdeBuiltinWorkspaceBundle:
    bundle_id: str
    records: Tuple[Dict[str, Any], ...]
    public_sample_ids: Tuple[str, ...]
    workspace_entry: str = HALA_ODE_WORKSPACE_ENTRY
    scheduler_entry: str = HALA_ODE_SCHEDULER_ENTRY
    project_entry: str = HALA_ODE_PROJECT_ENTRY
    schema_version: int = HALA_ODE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ODE_OBJECT_VERSION_TAG
    asset_path: str = "desktop_shell.workspace/ode_ivp_workspace_bundle"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


_ODE_RUNTIME_WORKSPACE_BUNDLE_ID = "ode_ivp_runtime_workspace_bundle"
_ODE_RUNTIME_WORKSPACE_BUNDLE_ASSET_PATH = "desktop_shell.workspace/ode_ivp_runtime_workspace_bundle"


@dataclass(frozen=True)
class OdeRuntimeWorkspaceBundle:
    dynamics_result_object_pack: OdeDynamicsResultObjectPack
    time_advance_event_cache_pack: OdeTimeAdvanceEventCachePack
    bundle_id: str = _ODE_RUNTIME_WORKSPACE_BUNDLE_ID
    workspace_entry: str = HALA_ODE_WORKSPACE_ENTRY
    scheduler_entry: str = HALA_ODE_SCHEDULER_ENTRY
    project_entry: str = HALA_ODE_PROJECT_ENTRY
    schema_version: int = HALA_ODE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ODE_OBJECT_VERSION_TAG
    asset_path: str = _ODE_RUNTIME_WORKSPACE_BUNDLE_ASSET_PATH

    @property
    def system_definition(self) -> OdeSystemDefinition:
        return self.dynamics_result_object_pack.system_definition

    @property
    def initial_values(self) -> OdeInitialValueSpecification:
        return self.time_advance_event_cache_pack.initial_values

    @property
    def step_trace(self) -> OdeStepTraceRecord:
        return self.time_advance_event_cache_pack.step_trace

    @property
    def event_audit_report(self) -> OdeEventAuditReport:
        return self.time_advance_event_cache_pack.event_audit_report

    @property
    def result_archive(self) -> OdeResultArchive:
        return self.dynamics_result_object_pack.result_archive

    @property
    def records(self) -> Tuple[Dict[str, Any], ...]:
        return tuple(
            record.to_dict()
            for record in (
                self.dynamics_result_object_pack,
                self.time_advance_event_cache_pack,
                self.system_definition,
                self.initial_values,
                self.step_trace,
                self.event_audit_report,
                self.result_archive,
            )
        )

    @property
    def workspace_records(self) -> Tuple[Dict[str, Any], ...]:
        return self.records

    def to_dict(self) -> Dict[str, Any]:
        return {
            "bundle_id": self.bundle_id,
            "workspace_entry": self.workspace_entry,
            "scheduler_entry": self.scheduler_entry,
            "project_entry": self.project_entry,
            "schema_version": self.schema_version,
            "version_tag": self.version_tag,
            "asset_path": self.asset_path,
            "dynamics_result_object_pack": self.dynamics_result_object_pack.to_dict(),
            "time_advance_event_cache_pack": self.time_advance_event_cache_pack.to_dict(),
            "workspace_records": [dict(record) for record in self.workspace_records],
        }


def hala_ode_formal_objects() -> Tuple[OdeFormalObject, ...]:
    return (
        OdeFormalObject(
            object_id="system_definition_object",
            display_name="System Definition Object",
            asset_path="dynamics_result_object_pack/system_definition_object",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=(
                "system_modeling_and_initial_value_confirmation",
                "event_rule_loading",
                "solver_selection_and_error_control",
            ),
            integration_targets=_ODE_INTEGRATION_TARGETS,
        ),
        OdeFormalObject(
            object_id="initial_value_specification",
            display_name="Initial Value Specification",
            asset_path="time_advance_event_cache_pack/initial_value_specification",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=(
                "system_modeling_and_initial_value_confirmation",
                "solver_selection_and_error_control",
            ),
            integration_targets=_ODE_INTEGRATION_TARGETS,
        ),
        OdeFormalObject(
            object_id="step_trace_record",
            display_name="Step Trace Record",
            asset_path="time_advance_event_cache_pack/step_trace_record",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=(
                "event_rule_loading",
                "solver_selection_and_error_control",
            ),
            integration_targets=_ODE_INTEGRATION_TARGETS,
        ),
        OdeFormalObject(
            object_id="result_archive",
            display_name="Result Archive",
            asset_path="dynamics_result_object_pack/result_archive",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=(
                "solver_selection_and_error_control",
                "teaching_example_delivery",
                "shooting_method_reproduction",
            ),
            integration_targets=_ODE_INTEGRATION_TARGETS,
        ),
    )


def hala_ode_workflow_contracts() -> Tuple[OdeWorkflowContract, ...]:
    return (
        OdeWorkflowContract(
            workflow_id="system_modeling_and_initial_value_confirmation",
            display_name="System Modeling And Initial Value Confirmation",
            required_objects=(
                "system_definition_object",
                "initial_value_specification",
            ),
            outputs=("system_definition_object", "initial_value_specification"),
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
        ),
        OdeWorkflowContract(
            workflow_id="event_rule_loading",
            display_name="Event Rule Loading",
            required_objects=(
                "system_definition_object",
                "initial_value_specification",
                "step_trace_record",
            ),
            outputs=("step_trace_record",),
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
        ),
        OdeWorkflowContract(
            workflow_id="solver_selection_and_error_control",
            display_name="Solver Selection And Error Control",
            required_objects=(
                "system_definition_object",
                "initial_value_specification",
                "step_trace_record",
                "result_archive",
            ),
            outputs=("result_archive",),
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
        ),
        OdeWorkflowContract(
            workflow_id="teaching_example_delivery",
            display_name="Teaching Example Delivery",
            required_objects=("result_archive",),
            outputs=("result_archive",),
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
        ),
        OdeWorkflowContract(
            workflow_id="shooting_method_reproduction",
            display_name="Shooting Method Reproduction",
            required_objects=("result_archive",),
            outputs=("result_archive",),
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
        ),
    )


def hala_ode_capability_contracts() -> Tuple[OdeCapabilityContract, ...]:
    return (
        OdeCapabilityContract(
            capability_id="formal_system_definition_object",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=OdeStage.FOUNDATION_FROZEN,
            promotion_rule="system_definition_object_schema_frozen_with_parameter_and_event_rule_contracts_and_runtime_aligned",
            workflows=(
                "system_modeling_and_initial_value_confirmation",
                "event_rule_loading",
                "solver_selection_and_error_control",
            ),
        ),
        OdeCapabilityContract(
            capability_id="formal_initial_value_specification",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=OdeStage.FOUNDATION_FROZEN,
            promotion_rule="initial_value_contract_uses_shared_error_model_and_formal_source_tags",
            workflows=(
                "system_modeling_and_initial_value_confirmation",
                "solver_selection_and_error_control",
            ),
        ),
        OdeCapabilityContract(
            capability_id="formal_step_trace_record",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=OdeStage.FOUNDATION_FROZEN,
            promotion_rule="step_trace_record_is_event_cache_ready_error_control_stable_and_workspace_stable",
            workflows=(
                "event_rule_loading",
                "solver_selection_and_error_control",
            ),
        ),
        OdeCapabilityContract(
            capability_id="formal_result_archive",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=OdeStage.FOUNDATION_FROZEN,
            promotion_rule="result_archive_enters_workspace_scheduler_and_project_space_without_bridge_scripts",
            workflows=(
                "solver_selection_and_error_control",
                "teaching_example_delivery",
                "shooting_method_reproduction",
            ),
        ),
        OdeCapabilityContract(
            capability_id="formal_dynamics_result_object_pack",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=OdeStage.FOUNDATION_FROZEN,
            promotion_rule="formal_objects_are_packaged_under_dynamics_result_object_pack",
            workflows=(
                "system_modeling_and_initial_value_confirmation",
                "solver_selection_and_error_control",
            ),
        ),
        OdeCapabilityContract(
            capability_id="formal_time_advance_event_cache_pack",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=OdeStage.FOUNDATION_FROZEN,
            promotion_rule=(
                "initial_values_step_traces_and_event_audit_reports_are_packaged_under_"
                "time_advance_event_cache_pack"
            ),
            workflows=("event_rule_loading", "solver_selection_and_error_control"),
        ),
        OdeCapabilityContract(
            capability_id="formal_acceptance_sample_pack",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=OdeStage.FOUNDATION_FROZEN,
            promotion_rule="teaching_research_and_regression_samples_pass_quantified_acceptance_gates",
            workflows=("event_rule_loading", "solver_selection_and_error_control"),
        ),
        OdeCapabilityContract(
            capability_id="formal_industrial_operating_condition_regression_pack",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=OdeStage.FOUNDATION_FROZEN,
            promotion_rule="industrial_regression_pack_is_part_of_long_horizon_foundation_regression",
            workflows=("event_rule_loading", "solver_selection_and_error_control"),
        ),
        OdeCapabilityContract(
            capability_id="formal_ode_ivp_workspace_entry",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=OdeStage.FOUNDATION_FROZEN,
            promotion_rule="workspace_scheduler_project_entry_is_registered_with_formal_assets",
            workflows=(
                "system_modeling_and_initial_value_confirmation",
                "event_rule_loading",
                "solver_selection_and_error_control",
            ),
        ),
        OdeCapabilityContract(
            capability_id="workflow_system_modeling_and_initial_value_confirmation",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=OdeStage.FOUNDATION_FROZEN,
            promotion_rule="system_definition_object_and_initial_value_specification_are_frozen",
            workflows=("system_modeling_and_initial_value_confirmation",),
        ),
        OdeCapabilityContract(
            capability_id="workflow_event_rule_loading",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=OdeStage.FOUNDATION_FROZEN,
            promotion_rule="event_rule_loading_uses_formal_step_trace_record_and_shared_diagnostic_tags",
            workflows=("event_rule_loading",),
        ),
        OdeCapabilityContract(
            capability_id="workflow_solver_selection_and_error_control",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=OdeStage.FOUNDATION_FROZEN,
            promotion_rule="solver_selection_error_control_and_result_archive_share_the_same_acceptance_gates",
            workflows=("solver_selection_and_error_control",),
        ),
        OdeCapabilityContract(
            capability_id="workflow_teaching_example_delivery",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=OdeStage.FOUNDATION_FROZEN,
            promotion_rule="teaching_example_delivery_reuses_the_frozen_result_archive_without_private_exports",
            workflows=("teaching_example_delivery",),
        ),
        OdeCapabilityContract(
            capability_id="workflow_shooting_method_reproduction",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=OdeStage.FOUNDATION_FROZEN,
            promotion_rule="shooting_method_reproduction_reads_the_same_result_archive_contract_as_mainline_delivery",
            workflows=("shooting_method_reproduction",),
        ),
        OdeCapabilityContract(
            capability_id="matlab_ode_suite_migration_reference",
            commitment=OdeCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=OdeStage.FIRST_USABLE,
            promotion_rule="matlab_reference_is_removed_from_public_workflows",
            workflows=("solver_selection_and_error_control",),
        ),
        OdeCapabilityContract(
            capability_id="simulink_solver_capability_baseline",
            commitment=OdeCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=OdeStage.FIRST_USABLE,
            promotion_rule="self_hosted_solver_capability_floor_matches_reference_thresholds",
            workflows=("event_rule_loading", "solver_selection_and_error_control"),
        ),
        OdeCapabilityContract(
            capability_id="sundials_result_interpretation_baseline",
            commitment=OdeCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=OdeStage.FIRST_USABLE,
            promotion_rule="result_archive_interpretation_is_stable_without_external_replay",
            workflows=("solver_selection_and_error_control",),
        ),
        OdeCapabilityContract(
            capability_id="foundation_frozen_cpu_baseline_profile",
            commitment=OdeCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=OdeStage.FIRST_USABLE,
            promotion_rule="cpu_baseline_is_linked_to_long_horizon_regression_and_workspace_reviews",
            workflows=("event_rule_loading", "solver_selection_and_error_control"),
        ),
        OdeCapabilityContract(
            capability_id="avx2_batch_stepping_evaluation",
            commitment=OdeCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=OdeStage.PERFORMANCE_CLOSURE,
            promotion_rule="avx2_lane_beats_frozen_baseline_in_user_visible_batched_ivp_runs",
            workflows=("solver_selection_and_error_control",),
        ),
        OdeCapabilityContract(
            capability_id="avx512_jacobian_error_control_evaluation",
            commitment=OdeCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=OdeStage.PERFORMANCE_CLOSURE,
            promotion_rule="avx512_lane_beats_frozen_baseline_for_stiff_jacobian_workloads",
            workflows=("event_rule_loading", "solver_selection_and_error_control"),
        ),
        OdeCapabilityContract(
            capability_id="cuda_parameter_sweep_evaluation",
            commitment=OdeCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=OdeStage.PERFORMANCE_CLOSURE,
            promotion_rule="cuda_lane_improves_parameter_scan_workflows_without_breaking_formal_object_paths",
            workflows=("solver_selection_and_error_control",),
        ),
        OdeCapabilityContract(
            capability_id="external_bridge_exit_plan",
            commitment=OdeCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=OdeStage.FIRST_USABLE,
            promotion_rule="all_public_assets_load_without_ad_hoc_external_bridges",
            workflows=("event_rule_loading", "solver_selection_and_error_control"),
        ),
    )


def hala_ode_workflow_service_bindings() -> Tuple[OdeWorkflowServiceBinding, ...]:
    return (
        OdeWorkflowServiceBinding(
            workflow_id="system_modeling_and_initial_value_confirmation",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            entrypoints=("system_definition_object", "initial_value_specification"),
            relation_notes=(
                "formal_system_definition_object_is_the_primary_modeling_entry",
                "initial_value_specification_carries_formal_source_and_consistency_semantics",
                "parameter_bindings_freeze_the_formal_parameter_scope_for_mainline_workflows",
            ),
        ),
        OdeWorkflowServiceBinding(
            workflow_id="event_rule_loading",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            entrypoints=("system_definition_object", "initial_value_specification", "step_trace_record"),
            relation_notes=(
                "event_rules_use_shared_runtime_diagnostic_tags",
                "terminal_and_nonterminal_events_flow_through_time_advance_event_cache_pack",
                "event_rule_contracts_freeze_direction_terminal_and_enablement_semantics",
            ),
        ),
        OdeWorkflowServiceBinding(
            workflow_id="solver_selection_and_error_control",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            entrypoints=(
                "system_definition_object",
                "initial_value_specification",
                "step_trace_record",
                "result_archive",
            ),
            relation_notes=(
                "matlab_ode_suite_only_informs_workflow_wording_and_migration_checks",
                "result_archive_interpretation_uses_runtime_error_model_and_reference_thresholds",
                "error_control_profile_freezes_tolerance_step_bound_and_controller_semantics",
            ),
        ),
        OdeWorkflowServiceBinding(
            workflow_id="teaching_example_delivery",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            entrypoints=("result_archive",),
            relation_notes=(
                "teaching_example_delivery_reads_the_same_result_archive_shape_emitted_by_mainline_solves",
                "workspace_records_emit_dynamics_result_object_pack_and_time_advance_event_cache_pack_without_private_repacking",
                "matlab_reference_wording_stays_attached_to_the_public_teaching_delivery_path",
            ),
        ),
        OdeWorkflowServiceBinding(
            workflow_id="shooting_method_reproduction",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            entrypoints=("result_archive",),
            relation_notes=(
                "shooting_method_reproduction_reuses_the_result_archive_contract_for_public_bvp_delivery",
                "workspace_records_emit_the_same_pack_boundary_for_research_reproduction_assets",
                "sundials_result_interpretation_threshold_stays_bound_to_the_reproduction_delivery_lane",
            ),
        ),
    )


def hala_ode_shared_foundation_alignment() -> OdeSharedFoundationAlignment:
    return OdeSharedFoundationAlignment(
        runtime_error_model="runtime.error_model",
        diagnostic_tags="runtime.diagnostic_tags",
        allocator_and_object_pool="memory.object_pool",
        array_tensor_sparse_container="array.tensor_sparse_container",
        numeric_special_core="numeric.special_function_core",
    )


def hala_ode_foundation_backflow_targets() -> Tuple[str, ...]:
    return _ODE_FOUNDATION_BACKFLOW_TARGETS


def hala_ode_shared_foundation_reuse_points() -> Tuple[OdeSharedFoundationReusePoint, ...]:
    return (
        OdeSharedFoundationReusePoint(
            reuse_id="shared_ode_system_definition_contract",
            foundation_owner="document_02.shared_object_register",
            foundation_asset="dynamics_result_object_pack/system_definition_object",
            reuse_kind="formal_object",
            purpose=(
                "Write back the frozen system-definition carrier so system modeling, event-rule "
                "loading, and solver-selection workflows reuse one official ODE IVP object "
                "contract."
            ),
            required_objects=("system_definition_object",),
            workflow_lanes=(
                "system_modeling_and_initial_value_confirmation",
                "event_rule_loading",
                "solver_selection_and_error_control",
            ),
            diagnostic_tags=("ode.system_definition_object",),
            writeback_target="document_02.shared_dynamics_object_contracts",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
        ),
        OdeSharedFoundationReusePoint(
            reuse_id="shared_ode_runtime_diagnostic_contract",
            foundation_owner="runtime.error_model",
            foundation_asset="runtime.diagnostic_tags",
            reuse_kind="diagnostic_contract",
            purpose=(
                "Write back the shared runtime diagnostic tags and error-model bindings so "
                "result interpretation, invalid-input handling, and workspace freeze signaling "
                "never fork into a private ODE exception model."
            ),
            required_objects=(
                "system_definition_object",
                "initial_value_specification",
                "step_trace_record",
                "result_archive",
            ),
            workflow_lanes=(
                "system_modeling_and_initial_value_confirmation",
                "event_rule_loading",
                "solver_selection_and_error_control",
            ),
            diagnostic_tags=_ODE_DIAGNOSTIC_TAGS,
            writeback_target="document_02.shared_runtime_diagnostic_contracts",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
        ),
        OdeSharedFoundationReusePoint(
            reuse_id="shared_ode_workflow_template_pack",
            foundation_owner="document_02.shared_template_register",
            foundation_asset="teaching_samples/ivp_teaching_sample",
            reuse_kind="workflow_template",
            purpose=(
                "Write back the frozen teaching, shooting-method, and industrial-event template "
                "family so repeated ODE IVP workflows start from one official asset path instead "
                "of ad hoc scripts."
            ),
            required_objects=(
                "initial_value_specification",
                "step_trace_record",
                "result_archive",
            ),
            workflow_lanes=("event_rule_loading", "solver_selection_and_error_control"),
            diagnostic_tags=(
                "runtime.diagnostic_tags",
                "ode.initial_value_specification",
                "ode.step_trace_record",
                "ode.result_archive",
            ),
            writeback_target="document_02.shared_workflow_templates",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
        ),
        OdeSharedFoundationReusePoint(
            reuse_id="shared_ode_foundation_baseline_profile",
            foundation_owner="document_02.shared_benchmark_register",
            foundation_asset="performance_profiles/foundation_frozen_cpu_baseline",
            reuse_kind="benchmark_profile",
            purpose=(
                "Write back the frozen throughput floor and hardware-promotion evidence so "
                "event-heavy and solver-selection workloads reuse one benchmark baseline before "
                "any AVX2, AVX-512, or CUDA lane is promoted."
            ),
            required_objects=("step_trace_record", "result_archive"),
            workflow_lanes=("event_rule_loading", "solver_selection_and_error_control"),
            diagnostic_tags=(
                "runtime.error_model",
                "ode.step_trace_record",
                "ode.result_archive",
            ),
            writeback_target="document_02.shared_benchmark_profiles",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
        ),
    )


def _ode_shared_foundation_backflow_coverage() -> Tuple[float, Tuple[OdeSharedFoundationReusePoint, ...]]:
    formal_object_ids = {item.object_id for item in hala_ode_formal_objects()}
    workflow_ids = {item.workflow_id for item in hala_ode_workflow_contracts()}
    diagnostic_tags = set(_ODE_DIAGNOSTIC_TAGS)
    backflow_targets = set(hala_ode_foundation_backflow_targets())
    reuse_points = hala_ode_shared_foundation_reuse_points()

    ready_points = tuple(
        point
        for point in reuse_points
        if set(point.required_objects).issubset(formal_object_ids)
        and set(point.workflow_lanes).issubset(workflow_ids)
        and set(point.diagnostic_tags).issubset(diagnostic_tags)
        and point.writeback_target in backflow_targets
    )
    if not reuse_points:
        return 0.0, ()
    return len(ready_points) / float(len(reuse_points)), ready_points


def hala_ode_acceptance_gates() -> Tuple[OdeAcceptanceGate, ...]:
    return (
        OdeAcceptanceGate(
            gate_id="functional_object_coverage",
            dimension=OdeGateDimension.FUNCTIONAL_COMPLETENESS,
            metric_id="formal_object_coverage_ratio",
            comparator=">=",
            threshold=1.0,
            unit="ratio",
            evidence_assets=(
                "dynamics_result_object_pack/system_definition_object",
                "time_advance_event_cache_pack/initial_value_specification",
                "time_advance_event_cache_pack/step_trace_record",
                "dynamics_result_object_pack/result_archive",
            ),
        ),
        OdeAcceptanceGate(
            gate_id="workflow_coverage",
            dimension=OdeGateDimension.FUNCTIONAL_COMPLETENESS,
            metric_id="required_workflow_coverage_ratio",
            comparator=">=",
            threshold=1.0,
            unit="ratio",
            evidence_assets=(
                "system_modeling_and_initial_value_confirmation",
                "event_rule_loading",
                "solver_selection_and_error_control",
            ),
        ),
        OdeAcceptanceGate(
            gate_id="shared_foundation_backflow_closure",
            dimension=OdeGateDimension.FUNCTIONAL_COMPLETENESS,
            metric_id="shared_reuse_backflow_coverage_ratio",
            comparator=">=",
            threshold=1.0,
            unit="ratio",
            evidence_assets=(
                _ODE_FOUNDATION_BACKFLOW_CONTRACT_ASSET.removesuffix(".json"),
                "foundation_packet.json",
            ),
        ),
        OdeAcceptanceGate(
            gate_id="teaching_and_reproduction_error",
            dimension=OdeGateDimension.NUMERICAL_STABILITY,
            metric_id="max_relative_error",
            comparator="<=",
            threshold=1.0e-6,
            unit="relative_error",
            evidence_assets=(
                "teaching_samples/ivp_teaching_sample",
                "research_samples/bvp_shooting_method_reproduction",
            ),
        ),
        OdeAcceptanceGate(
            gate_id="frozen_baseline_throughput",
            dimension=OdeGateDimension.PERFORMANCE_CEILING,
            metric_id="normalized_throughput_to_frozen_baseline",
            comparator=">=",
            threshold=1.0,
            unit="baseline_ratio",
            evidence_assets=(
                "regression_samples/industrial_operating_condition_regression_pack",
                "performance_profiles/foundation_frozen_cpu_baseline",
            ),
        ),
    )


def hala_ode_template_assets() -> Tuple[OdeTemplateAsset, ...]:
    return (
        OdeTemplateAsset(
            template_id="ivp_teaching_sample",
            scenario="ODE IVP teaching example",
            workflow_id="teaching_example_delivery",
            asset_path="teaching_samples/ivp_teaching_sample",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="matlab_ode_suite_workflow_reference",
        ),
        OdeTemplateAsset(
            template_id="shooting_method_reproduction",
            scenario="BVP and shooting method reproduction",
            workflow_id="shooting_method_reproduction",
            asset_path="research_samples/bvp_shooting_method_reproduction",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="sundials_result_interpretation_threshold",
        ),
        OdeTemplateAsset(
            template_id="industrial_regression_case_pack",
            scenario="Industrial operating condition regression pack",
            workflow_id="event_rule_loading",
            asset_path="regression_samples/industrial_operating_condition_regression_pack",
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="simulink_solver_capability_threshold",
        ),
        OdeTemplateAsset(
            template_id="hardware_promotion_evaluation",
            scenario="AVX2 AVX512 CUDA promotion evaluation",
            workflow_id="solver_selection_and_error_control",
            asset_path="performance_profiles/hardware_promotion_evaluation",
            commitment=OdeCommitmentLevel.INTERNAL_VALIDATION,
            reference_profile="simulink_solver_capability_threshold",
        ),
    )


def hala_ode_formal_asset_packs() -> Tuple[OdeFormalAssetPack, ...]:
    return (
        OdeFormalAssetPack(
            pack_id=_ODE_DYNAMICS_RESULT_OBJECT_PACK_ID,
            display_name="Dynamics Result Object Pack",
            asset_path=_ODE_DYNAMICS_RESULT_OBJECT_PACK_ASSET_PATH,
            contained_assets=_ODE_DYNAMICS_RESULT_OBJECT_PACK_CONTENTS,
            reuse_workflows=(
                "system_modeling_and_initial_value_confirmation",
                "solver_selection_and_error_control",
            ),
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            integration_targets=_ODE_INTEGRATION_TARGETS,
        ),
        OdeFormalAssetPack(
            pack_id=_ODE_TIME_ADVANCE_EVENT_CACHE_PACK_ID,
            display_name="Time Advance And Event Cache Pack",
            asset_path=_ODE_TIME_ADVANCE_EVENT_CACHE_PACK_ASSET_PATH,
            contained_assets=_ODE_TIME_ADVANCE_EVENT_CACHE_PACK_CONTENTS,
            reuse_workflows=(
                "event_rule_loading",
                "solver_selection_and_error_control",
            ),
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            integration_targets=_ODE_INTEGRATION_TARGETS,
        ),
        OdeFormalAssetPack(
            pack_id="industrial_operating_condition_regression_pack",
            display_name="Industrial Operating Condition And Regression Sample Pack",
            asset_path="regression_samples/industrial_operating_condition_regression_pack",
            contained_assets=(
                "regression_samples/industrial_operating_condition_regression_pack",
                "performance_profiles/foundation_frozen_cpu_baseline",
            ),
            reuse_workflows=(
                "event_rule_loading",
                "solver_selection_and_error_control",
            ),
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            integration_targets=_ODE_INTEGRATION_TARGETS,
        ),
    )


def hala_ode_stage_deliverables() -> Tuple[OdeStageDeliverable, ...]:
    return (
        OdeStageDeliverable(
            deliverable_id="foundation_function_contracts",
            category="function",
            asset_path="dynamics_result_object_pack",
            stage=OdeStage.FOUNDATION_FROZEN,
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            audience=("dynamics_algorithm_engineer", "dynamics_application_researcher"),
        ),
        OdeStageDeliverable(
            deliverable_id="foundation_performance_baseline",
            category="performance",
            asset_path="performance_profiles/foundation_frozen_cpu_baseline",
            stage=OdeStage.FOUNDATION_FROZEN,
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            audience=("dynamics_algorithm_engineer",),
        ),
        OdeStageDeliverable(
            deliverable_id="foundation_diagnostic_contracts",
            category="diagnostics",
            asset_path="runtime.error_model",
            stage=OdeStage.FOUNDATION_FROZEN,
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            audience=("dynamics_algorithm_engineer", "dynamics_application_researcher"),
        ),
        OdeStageDeliverable(
            deliverable_id="foundation_acceptance_report",
            category="diagnostics",
            asset_path="acceptance_report.json",
            stage=OdeStage.FOUNDATION_FROZEN,
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            audience=("dynamics_algorithm_engineer", "dynamics_application_researcher"),
        ),
        OdeStageDeliverable(
            deliverable_id="foundation_reference_documentation",
            category="documentation",
            asset_path="matlab_ode_suite_workflow_reference",
            stage=OdeStage.FOUNDATION_FROZEN,
            commitment=OdeCommitmentLevel.INTERNAL_VALIDATION,
            audience=("dynamics_algorithm_engineer",),
        ),
        OdeStageDeliverable(
            deliverable_id="foundation_packet_manifest",
            category="documentation",
            asset_path="foundation_packet.json",
            stage=OdeStage.FOUNDATION_FROZEN,
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            audience=("dynamics_algorithm_engineer", "dynamics_application_researcher"),
        ),
        OdeStageDeliverable(
            deliverable_id="shared_foundation_backflow_contract",
            category="documentation",
            asset_path=_ODE_FOUNDATION_BACKFLOW_CONTRACT_ASSET,
            stage=OdeStage.FOUNDATION_FROZEN,
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            audience=("dynamics_algorithm_engineer", "dynamics_application_researcher"),
        ),
        OdeStageDeliverable(
            deliverable_id="foundation_workspace_integration_entry",
            category="integration",
            asset_path="workspace_entry.json",
            stage=OdeStage.FOUNDATION_FROZEN,
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            audience=("dynamics_algorithm_engineer", "dynamics_application_researcher"),
        ),
        OdeStageDeliverable(
            deliverable_id="foundation_template_assets",
            category="templates",
            asset_path="teaching_samples/ivp_teaching_sample",
            stage=OdeStage.FOUNDATION_FROZEN,
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            audience=("dynamics_algorithm_engineer", "dynamics_application_researcher"),
        ),
        OdeStageDeliverable(
            deliverable_id="foundation_public_samples",
            category="public_samples",
            asset_path="research_samples/bvp_shooting_method_reproduction",
            stage=OdeStage.FOUNDATION_FROZEN,
            commitment=OdeCommitmentLevel.PUBLIC_MAINLINE,
            audience=("dynamics_algorithm_engineer", "dynamics_application_researcher"),
        ),
    )


def hala_ode_external_bridges() -> Tuple[OdeExternalBridge, ...]:
    return (
        OdeExternalBridge(
            bridge_id="matlab_workflow_reference_bridge",
            upstream="MATLAB ODE Suite",
            scope="workflow comparison, migration wording, and acceptance-sample alignment only",
            commitment=OdeCommitmentLevel.INTERNAL_VALIDATION,
            replacement_plan=(
                "replace reference-only comparisons with self-hosted regression assets under "
                "dynamics_result_object_pack and regression_samples/"
                "industrial_operating_condition_regression_pack before "
                "first_usable_capability"
            ),
            exit_condition=(
                "all public workflows pass frozen acceptance gates using hala-owned assets and "
                "runtime diagnostics without MATLAB replay"
            ),
        ),
        OdeExternalBridge(
            bridge_id="sundials_result_interpretation_bridge",
            upstream="SUNDIALS",
            scope="stiff-solver interpretation thresholds and diagnostic wording calibration",
            commitment=OdeCommitmentLevel.INTERNAL_VALIDATION,
            replacement_plan=(
                "retain numeric thresholds but migrate result packaging, event archives, and "
                "workspace integration to hala_ode during cross_module_coordination"
            ),
            exit_condition=(
                "result_archive and diagnostic tags explain stiff and evented runs without "
                "external solver replay"
            ),
        ),
        OdeExternalBridge(
            bridge_id="temporary_reference_format_bridge",
            upstream="reference_csv_json_import",
            scope="one-way ingestion of legacy teaching and regression baselines during foundation_frozen",
            commitment=OdeCommitmentLevel.INTERNAL_VALIDATION,
            replacement_plan=(
                "promote imported baselines into dynamics_result_object_pack and "
                "time_advance_event_cache_pack before first_usable_capability"
            ),
            exit_condition=(
                "formal object packs load all required teaching, regression, and research assets "
                "without ad-hoc bridge scripts"
            ),
        ),
    )


def _ode_find_by_text_field(
    records: Sequence[Any],
    *,
    field_name: str,
    expected: Any,
) -> Any | None:
    lookup = str(expected)
    for record in records:
        if getattr(record, field_name) == lookup:
            return record
    return None


def hala_ode_formal_object_find(object_id: str) -> OdeFormalObject | None:
    return _ode_find_by_text_field(
        hala_ode_formal_objects(),
        field_name="object_id",
        expected=object_id,
    )


def hala_ode_workflow_contract_find(workflow_id: str) -> OdeWorkflowContract | None:
    return _ode_find_by_text_field(
        hala_ode_workflow_contracts(),
        field_name="workflow_id",
        expected=workflow_id,
    )


def hala_ode_capability_contract_find(capability_id: str) -> OdeCapabilityContract | None:
    return _ode_find_by_text_field(
        hala_ode_capability_contracts(),
        field_name="capability_id",
        expected=capability_id,
    )


def hala_ode_workflow_service_binding_find(
    workflow_id: str,
) -> OdeWorkflowServiceBinding | None:
    return _ode_find_by_text_field(
        hala_ode_workflow_service_bindings(),
        field_name="workflow_id",
        expected=workflow_id,
    )


def hala_ode_acceptance_gate_find(gate_id: str) -> OdeAcceptanceGate | None:
    return _ode_find_by_text_field(
        hala_ode_acceptance_gates(),
        field_name="gate_id",
        expected=gate_id,
    )


def hala_ode_acceptance_sample_pack_find(sample_id: str) -> OdeAcceptanceSamplePack | None:
    return _ode_find_by_text_field(
        hala_ode_acceptance_sample_packs(),
        field_name="sample_id",
        expected=sample_id,
    )


def hala_ode_template_asset_find(template_id: str) -> OdeTemplateAsset | None:
    return _ode_find_by_text_field(
        hala_ode_template_assets(),
        field_name="template_id",
        expected=template_id,
    )


def hala_ode_formal_asset_pack_find(pack_id: str) -> OdeFormalAssetPack | None:
    return _ode_find_by_text_field(
        hala_ode_formal_asset_packs(),
        field_name="pack_id",
        expected=pack_id,
    )


def hala_ode_stage_deliverable_find(
    deliverable_id: str,
) -> OdeStageDeliverable | None:
    return _ode_find_by_text_field(
        hala_ode_stage_deliverables(),
        field_name="deliverable_id",
        expected=deliverable_id,
    )


def hala_ode_external_bridge_find(bridge_id: str) -> OdeExternalBridge | None:
    return _ode_find_by_text_field(
        hala_ode_external_bridges(),
        field_name="bridge_id",
        expected=bridge_id,
    )


def hala_ode_public_capabilities() -> Tuple[str, ...]:
    return _ODE_PUBLIC_CAPABILITIES


def hala_ode_internal_validation_capabilities() -> Tuple[str, ...]:
    return _ODE_INTERNAL_VALIDATION_CAPABILITIES


def hala_ode_public_capability_contracts() -> Tuple[OdeCapabilityContract, ...]:
    return tuple(
        contract
        for contract in hala_ode_capability_contracts()
        if contract.commitment == OdeCommitmentLevel.PUBLIC_MAINLINE
    )


def hala_ode_internal_validation_capability_contracts() -> Tuple[OdeCapabilityContract, ...]:
    return tuple(
        contract
        for contract in hala_ode_capability_contracts()
        if contract.commitment == OdeCommitmentLevel.INTERNAL_VALIDATION
    )


def _ode_solution_field(source: Any, field_name: str, default: Any = None) -> Any:
    if isinstance(source, Mapping):
        return source.get(field_name, default)
    return getattr(source, field_name, default)


def _ode_text_items(values: Sequence[Any]) -> Tuple[str, ...]:
    return tuple(str(value) for value in values)


def _ode_float_items(values: Sequence[Any], field_name: str) -> Tuple[float, ...]:
    normalized = tuple(float(value) for value in values)
    if any(not math.isfinite(value) for value in normalized):
        raise ValueError(f"{field_name} must contain only finite values")
    return normalized


def _ode_nonnegative_int(value: Any, field_name: str) -> int:
    normalized = int(value)
    if normalized < 0:
        raise ValueError(f"{field_name} must be non-negative")
    return normalized


def _ode_time_grid(values: Sequence[Any]) -> Tuple[float, ...]:
    time_grid = _ode_float_items(values, "time_grid")
    if not time_grid:
        raise ValueError("time_grid must not be empty")
    for left, right in zip(time_grid, time_grid[1:]):
        if right < left:
            raise ValueError("time_grid must be sorted in nondecreasing order")
    return time_grid


def _ode_state_preview_rows(
    state_preview: Any,
    n_times: int,
    expected_n_vars: int | None = None,
    expected_initial_state: Sequence[float] | None = None,
) -> Tuple[Tuple[float, ...], ...]:
    try:
        outer_len = len(state_preview)
    except TypeError as exc:
        raise ValueError("state_preview must be a sequence of samples") from exc

    def normalize_row(row: Any) -> Tuple[float, ...]:
        try:
            values = tuple(float(value) for value in row)
        except TypeError:
            values = (float(row),)
        if any(not math.isfinite(value) for value in values):
            raise ValueError("state_preview must contain only finite values")
        return values

    def from_columns() -> Tuple[Tuple[float, ...], ...]:
        columns = tuple(normalize_row(state_preview[index]) for index in range(outer_len))
        if any(len(column) != n_times for column in columns):
            raise ValueError("state_preview shape is incompatible with the time grid")
        return tuple(
            tuple(columns[column_index][time_index] for column_index in range(outer_len))
            for time_index in range(n_times)
        )

    row_candidate: Tuple[Tuple[float, ...], ...] | None = None
    column_candidate: Tuple[Tuple[float, ...], ...] | None = None

    if outer_len == n_times:
        row_candidate = tuple(normalize_row(state_preview[index]) for index in range(outer_len))

    if expected_n_vars is not None and outer_len == expected_n_vars:
        column_candidate = from_columns()
    elif row_candidate is None:
        column_candidate = from_columns()

    if row_candidate is not None and column_candidate is not None:
        if expected_initial_state is not None:
            initial_state = _ode_float_items(expected_initial_state, "expected_initial_state")
            if len(initial_state) != len(row_candidate[0]):
                raise ValueError("expected_initial_state does not match the state dimension")

            def candidate_error(candidate: Tuple[Tuple[float, ...], ...]) -> float:
                return sum(
                    abs(candidate[0][index] - initial_state[index])
                    for index in range(len(initial_state))
                )

            rows = row_candidate if candidate_error(row_candidate) <= candidate_error(column_candidate) else column_candidate
        else:
            rows = row_candidate
    elif row_candidate is not None:
        rows = row_candidate
    elif column_candidate is not None:
        rows = column_candidate
    else:
        raise ValueError("state_preview shape is incompatible with the time grid")

    if not rows:
        raise ValueError("state_preview must not be empty")

    row_width = expected_n_vars if expected_n_vars is not None else len(rows[0])
    if row_width <= 0:
        raise ValueError("state_preview must contain at least one state component")

    for row in rows:
        if len(row) != row_width:
            raise ValueError("state_preview rows must have a stable component count")

    return rows


def _ode_solution_stats_field(solution: Any, field_name: str, default: Any = None) -> Any:
    stats = _ode_solution_field(solution, "stats", None)
    if stats is None:
        return default
    return _ode_solution_field(stats, field_name, default)


def _ode_solution_event_hits(solution: Any) -> int:
    direct_hits = _ode_solution_field(solution, "n_events_found", None)
    if direct_hits is not None:
        return _ode_nonnegative_int(direct_hits, "event_hits")

    events = _ode_solution_field(solution, "events", None)
    if events is not None:
        try:
            return _ode_nonnegative_int(len(events), "event_hits")
        except TypeError:
            pass

    t_events = _ode_solution_field(solution, "t_events", None)
    if t_events is not None:
        try:
            return _ode_nonnegative_int(
                sum(len(event_bucket) for event_bucket in t_events),
                "event_hits",
            )
        except TypeError:
            pass

    return 0


def _ode_solution_status_label(solution: Any, status: Any | None) -> str:
    if status is not None:
        return _ode_normalize_status_label(status)

    raw_status = _ode_solution_field(solution, "status", None)
    if raw_status is not None:
        try:
            return _ode_normalize_status_label(raw_status)
        except ValueError:
            pass

    success = _ode_solution_field(solution, "success", None)
    if success is not None:
        return "success" if bool(success) else "failed"

    return "success"


def _ode_solution_message(solution: Any, message: Any | None, status: str) -> str:
    if message is not None:
        normalized = str(message)
        return normalized if normalized else _ode_default_status_message(status)

    raw_message = _ode_solution_field(solution, "message", "")
    if raw_message is not None:
        normalized = str(raw_message)
        if normalized:
            return normalized

    return _ode_default_status_message(status)


def _ode_solution_runtime_diagnostics(
    solution: Any,
    step_trace: OdeStepTraceRecord,
    status: str,
) -> Tuple[DiagnosticRecord, ...]:
    diagnostics = [
        _ode_diagnostic(
            code="HALA_ODE_RESULT_ARCHIVE_READY",
            severity=DiagnosticSeverity.INFO,
            message="live ODE solve output has been normalized into the frozen result-archive path",
            context={
                "status": status,
                "diagnostic_tags": list(_ODE_DIAGNOSTIC_TAGS),
                "workspace_targets": list(_ODE_INTEGRATION_TARGETS),
            },
        )
    ]

    if step_trace.event_hits > 0:
        diagnostics.append(
            _ode_diagnostic(
                code="HALA_ODE_EVENT_TRACE_RECORDED",
                severity=DiagnosticSeverity.INFO,
                message="evented solve output preserves event-hit semantics inside the frozen step-trace record",
                context={
                    "event_hits": step_trace.event_hits,
                    "solver_name": step_trace.solver_name,
                    "status": status,
                },
            )
        )

    if step_trace.rejected_steps > 0:
        diagnostics.append(
            _ode_diagnostic(
                code="HALA_ODE_ERROR_CONTROL_RECORDED",
                severity=DiagnosticSeverity.INFO,
                message="adaptive error-control activity has been summarized for the frozen step-trace record",
                context={
                    "accepted_steps": step_trace.accepted_steps,
                    "rejected_steps": step_trace.rejected_steps,
                },
            )
        )
    if step_trace.error_control_profile is not None:
        diagnostics.append(
            _ode_diagnostic(
                code="HALA_ODE_ERROR_CONTROL_PROFILE_FROZEN",
                severity=DiagnosticSeverity.INFO,
                message="solver-selection and error-control configuration has been attached to the frozen step-trace record",
                context={
                    "solver_name": step_trace.error_control_profile.solver_name,
                    "step_controller": step_trace.error_control_profile.step_controller,
                    "tolerance_mode": step_trace.error_control_profile.tolerance_mode,
                    "error_norm_kind": step_trace.error_control_profile.error_norm_kind,
                },
            )
        )

    wall_time_ms = _ode_solution_stats_field(solution, "wall_time_ms", None)
    peak_memory_bytes = _ode_solution_stats_field(solution, "peak_memory_bytes", None)
    n_rhs_eval = _ode_solution_stats_field(solution, "n_rhs_eval", None)
    n_jac_eval = _ode_solution_stats_field(solution, "n_jac_eval", None)
    n_newton_iter = _ode_solution_stats_field(solution, "n_newton_iter", None)
    if any(value is not None for value in (wall_time_ms, peak_memory_bytes, n_rhs_eval, n_jac_eval, n_newton_iter)):
        diagnostics.append(
            _ode_diagnostic(
                code="HALA_ODE_RUNTIME_SUMMARY_RECORDED",
                severity=DiagnosticSeverity.INFO,
                message="runtime performance and solver-iteration summary has been attached to the frozen result archive",
                context={
                    "wall_time_ms": wall_time_ms,
                    "peak_memory_bytes": peak_memory_bytes,
                    "n_rhs_eval": n_rhs_eval,
                    "n_jac_eval": n_jac_eval,
                    "n_newton_iter": n_newton_iter,
                },
            )
        )

    return tuple(diagnostics)


def hala_ode_parameter_binding(
    parameter_name: str,
    parameter_value: float,
    source_tag: str,
    *,
    role: str = "model_parameter",
) -> OdeParameterBinding:
    return hala_ode_validate_parameter_binding(
        OdeParameterBinding(
            parameter_name=str(parameter_name),
            parameter_value=float(parameter_value),
            source_tag=str(source_tag),
            role=str(role),
        )
    )


def hala_ode_validate_parameter_binding(
    binding: OdeParameterBinding,
) -> OdeParameterBinding:
    if not isinstance(binding, OdeParameterBinding):
        raise ValueError("binding must be an OdeParameterBinding")

    _ode_require_nonempty_text(binding.parameter_name, "parameter_name")
    _ode_finite_float(binding.parameter_value, "parameter_value")
    _ode_require_nonempty_text(binding.source_tag, "source_tag")
    _ode_require_nonempty_text(binding.role, "role")
    return binding


def hala_ode_event_rule_contract(
    rule_name: str,
    direction: str,
    terminal: bool,
    enabled: bool,
    source_tag: str,
) -> OdeEventRuleContract:
    return hala_ode_validate_event_rule_contract(
        OdeEventRuleContract(
            rule_name=str(rule_name),
            direction=str(direction),
            terminal=bool(terminal),
            enabled=bool(enabled),
            source_tag=str(source_tag),
        )
    )


def hala_ode_validate_event_rule_contract(
    contract: OdeEventRuleContract,
) -> OdeEventRuleContract:
    if not isinstance(contract, OdeEventRuleContract):
        raise ValueError("contract must be an OdeEventRuleContract")

    _ode_require_nonempty_text(contract.rule_name, "rule_name")
    _ode_normalize_event_direction(contract.direction)
    _ode_require_nonempty_text(contract.source_tag, "source_tag")
    return contract


def hala_ode_error_control_profile(
    solver_name: str,
    *,
    method_family: str,
    step_controller: str,
    tolerance_mode: str,
    error_norm_kind: str,
    rtol: float,
    atol: float,
    max_steps: int,
    initial_step: float,
    min_step: float,
    max_step: float,
    adaptive: bool,
    dense_output: bool,
) -> OdeErrorControlProfile:
    return hala_ode_validate_error_control_profile(
        OdeErrorControlProfile(
            solver_name=str(solver_name),
            method_family=str(method_family),
            step_controller=str(step_controller),
            tolerance_mode=str(tolerance_mode),
            error_norm_kind=str(error_norm_kind),
            rtol=float(rtol),
            atol=float(atol),
            max_steps=int(max_steps),
            initial_step=float(initial_step),
            min_step=float(min_step),
            max_step=float(max_step),
            adaptive=bool(adaptive),
            dense_output=bool(dense_output),
        )
    )


def hala_ode_validate_error_control_profile(
    profile: OdeErrorControlProfile,
) -> OdeErrorControlProfile:
    if not isinstance(profile, OdeErrorControlProfile):
        raise ValueError("profile must be an OdeErrorControlProfile")

    _ode_require_nonempty_text(profile.solver_name, "solver_name")
    _ode_require_nonempty_text(profile.method_family, "method_family")
    _ode_require_nonempty_text(profile.step_controller, "step_controller")
    _ode_normalize_text_choice(profile.tolerance_mode, "tolerance_mode", _ODE_TOLERANCE_MODES)
    _ode_normalize_text_choice(profile.error_norm_kind, "error_norm_kind", _ODE_ERROR_NORM_KINDS)
    _ode_positive_float(profile.rtol, "rtol")
    _ode_positive_float(profile.atol, "atol")
    _ode_nonnegative_int(profile.max_steps, "max_steps")
    if int(profile.max_steps) <= 0:
        raise ValueError("max_steps must be positive")
    _ode_nonnegative_finite_float(profile.initial_step, "initial_step")
    _ode_nonnegative_finite_float(profile.min_step, "min_step")
    _ode_positive_float(profile.max_step, "max_step")
    if float(profile.max_step) < float(profile.min_step):
        raise ValueError("max_step must be greater than or equal to min_step")
    return profile


def _ode_default_error_control_profile(
    solver_name: str,
    accepted_steps: int,
    time_grid: Sequence[float],
) -> OdeErrorControlProfile:
    solver_key = _ode_status_key(solver_name)
    method_family, step_controller, adaptive, dense_output = _ODE_SOLVER_PROFILE_HINTS.get(
        solver_key,
        ("general_purpose", "standard", True, False),
    )
    span = 0.0
    if time_grid:
        span = max(float(time_grid[-1]) - float(time_grid[0]), 0.0)
    average_step = span / float(max(accepted_steps, 1)) if span > 0.0 else 0.0
    max_step = span if span > 0.0 else 1.0
    return hala_ode_error_control_profile(
        solver_name,
        method_family=method_family,
        step_controller=step_controller,
        tolerance_mode="scalar",
        error_norm_kind="weighted_rms",
        rtol=1.0e-6,
        atol=1.0e-9,
        max_steps=max(max(accepted_steps, 1) * 8, 32),
        initial_step=average_step,
        min_step=0.0,
        max_step=max_step,
        adaptive=adaptive,
        dense_output=dense_output,
    )


def hala_ode_system_definition(
    system_id: str,
    system_type: str,
    n_vars: int,
    parameter_names: Sequence[str] = (),
    event_rule_names: Sequence[str] = (),
    parameter_bindings: Sequence[OdeParameterBinding] = (),
    event_rule_contracts: Sequence[OdeEventRuleContract] = (),
    integration_targets: Sequence[str] = _ODE_INTEGRATION_TARGETS,
) -> OdeSystemDefinition:
    if not str(system_id):
        raise ValueError("system_id must not be empty")
    if not str(system_type):
        raise ValueError("system_type must not be empty")
    if int(n_vars) <= 0:
        raise ValueError("n_vars must be positive")

    targets = _ode_text_items(integration_targets)
    if not targets:
        raise ValueError("integration_targets must not be empty")

    return hala_ode_validate_system_definition(
        OdeSystemDefinition(
            system_id=str(system_id),
            system_type=str(system_type),
            n_vars=int(n_vars),
            parameter_names=_ode_text_items(parameter_names),
            event_rule_names=_ode_text_items(event_rule_names),
            integration_targets=targets,
            parameter_bindings=tuple(parameter_bindings),
            event_rule_contracts=tuple(event_rule_contracts),
        )
    )


def hala_ode_validate_system_definition(
    system_definition: OdeSystemDefinition,
) -> OdeSystemDefinition:
    if not isinstance(system_definition, OdeSystemDefinition):
        raise ValueError("system_definition must be an OdeSystemDefinition")

    _ode_validate_schema_version(system_definition.schema_version)
    _ode_validate_version_tag(system_definition.version_tag)
    _ode_require_nonempty_text(system_definition.system_id, "system_id")
    _ode_require_nonempty_text(system_definition.system_type, "system_type")
    if int(system_definition.n_vars) <= 0:
        raise ValueError("n_vars must be positive")

    parameter_names = _ode_text_items(system_definition.parameter_names)
    event_rule_names = _ode_text_items(system_definition.event_rule_names)
    parameter_bindings = tuple(
        hala_ode_validate_parameter_binding(item)
        for item in system_definition.parameter_bindings
    )
    event_rule_contracts = tuple(
        hala_ode_validate_event_rule_contract(item)
        for item in system_definition.event_rule_contracts
    )
    _ode_validate_integration_targets(system_definition.integration_targets, "integration_targets")
    _ode_validate_frozen_object_binding(
        workspace_entry=system_definition.workspace_entry,
        scheduler_entry=system_definition.scheduler_entry,
        project_entry=system_definition.project_entry,
        asset_path=system_definition.asset_path,
        expected_asset_path="dynamics_result_object_pack/system_definition_object",
        field_prefix="system_definition",
    )

    if parameter_bindings:
        if len(parameter_bindings) != len(parameter_names):
            raise ValueError("parameter_bindings must cover parameter_names one-to-one")
        if tuple(item.parameter_name for item in parameter_bindings) != parameter_names:
            raise ValueError("parameter_bindings must preserve the formal parameter_names order")

    if event_rule_contracts:
        if len(event_rule_contracts) != len(event_rule_names):
            raise ValueError("event_rule_contracts must cover event_rule_names one-to-one")
        if tuple(item.rule_name for item in event_rule_contracts) != event_rule_names:
            raise ValueError("event_rule_contracts must preserve the formal event_rule_names order")

    return system_definition


def hala_ode_initial_value_specification(
    system_id: str,
    t0: float,
    state_labels: Sequence[str],
    y0: Sequence[float],
    source_tag: str,
    consistent: bool,
) -> OdeInitialValueSpecification:
    if not str(system_id):
        raise ValueError("system_id must not be empty")
    if not math.isfinite(float(t0)):
        raise ValueError("t0 must be finite")
    if not str(source_tag):
        raise ValueError("source_tag must not be empty")

    labels = _ode_text_items(state_labels)
    values = _ode_float_items(y0, "y0")
    if not labels:
        raise ValueError("state_labels must not be empty")
    if len(labels) != len(values):
        raise ValueError("state_labels and y0 must have the same length")

    return hala_ode_validate_initial_value_specification(
        OdeInitialValueSpecification(
            system_id=str(system_id),
            t0=float(t0),
            state_labels=labels,
            y0=values,
            source_tag=str(source_tag),
            consistent=bool(consistent),
        )
    )


def hala_ode_validate_initial_value_specification(
    initial_values: OdeInitialValueSpecification,
    *,
    system_definition: OdeSystemDefinition | None = None,
) -> OdeInitialValueSpecification:
    if not isinstance(initial_values, OdeInitialValueSpecification):
        raise ValueError("initial_values must be an OdeInitialValueSpecification")

    _ode_validate_schema_version(initial_values.schema_version)
    _ode_validate_version_tag(initial_values.version_tag)
    _ode_require_nonempty_text(initial_values.system_id, "system_id")
    if not math.isfinite(float(initial_values.t0)):
        raise ValueError("t0 must be finite")

    labels = _ode_text_items(initial_values.state_labels)
    values = _ode_float_items(initial_values.y0, "y0")
    if not labels:
        raise ValueError("state_labels must not be empty")
    if len(labels) != len(values):
        raise ValueError("state_labels and y0 must have the same length")

    _ode_require_nonempty_text(initial_values.source_tag, "source_tag")
    _ode_validate_frozen_object_binding(
        workspace_entry=initial_values.workspace_entry,
        scheduler_entry=initial_values.scheduler_entry,
        project_entry=initial_values.project_entry,
        asset_path=initial_values.asset_path,
        expected_asset_path="time_advance_event_cache_pack/initial_value_specification",
        field_prefix="initial_values",
    )

    if system_definition is not None:
        hala_ode_validate_system_definition(system_definition)
        if initial_values.system_id != system_definition.system_id:
            raise ValueError("initial_values.system_id must match system_definition.system_id")
        if len(values) != system_definition.n_vars:
            raise ValueError("initial_values dimension must match the system definition")

    return initial_values


def hala_ode_validate_step_trace_record(
    step_trace: OdeStepTraceRecord,
    *,
    system_definition: OdeSystemDefinition | None = None,
    initial_values: OdeInitialValueSpecification | None = None,
) -> OdeStepTraceRecord:
    if not isinstance(step_trace, OdeStepTraceRecord):
        raise ValueError("step_trace must be an OdeStepTraceRecord")

    _ode_validate_schema_version(step_trace.schema_version)
    _ode_validate_version_tag(step_trace.version_tag)
    _ode_require_nonempty_text(step_trace.system_id, "system_id")
    _ode_require_nonempty_text(step_trace.solver_name, "solver_name")
    _ode_validate_frozen_object_binding(
        workspace_entry=step_trace.workspace_entry,
        scheduler_entry=step_trace.scheduler_entry,
        project_entry=step_trace.project_entry,
        asset_path=step_trace.asset_path,
        expected_asset_path="time_advance_event_cache_pack/step_trace_record",
        field_prefix="step_trace",
    )

    accepted_steps = _ode_nonnegative_int(step_trace.accepted_steps, "accepted_steps")
    _ode_nonnegative_int(step_trace.rejected_steps, "rejected_steps")
    _ode_nonnegative_int(step_trace.event_hits, "event_hits")

    expected_n_vars = None
    expected_initial_state = None
    if system_definition is not None:
        hala_ode_validate_system_definition(system_definition)
        expected_n_vars = system_definition.n_vars
        if step_trace.system_id != system_definition.system_id:
            raise ValueError("step_trace.system_id must match system_definition.system_id")
    if initial_values is not None:
        hala_ode_validate_initial_value_specification(
            initial_values,
            system_definition=system_definition,
        )
        expected_n_vars = len(initial_values.y0)
        expected_initial_state = initial_values.y0
        if step_trace.system_id != initial_values.system_id:
            raise ValueError("step_trace.system_id must match initial_values.system_id")

    time_grid = _ode_time_grid(step_trace.time_grid)
    rows = _ode_state_preview_rows(
        step_trace.state_preview,
        len(time_grid),
        expected_n_vars=expected_n_vars,
        expected_initial_state=expected_initial_state,
    )
    if step_trace.error_control_profile is not None:
        profile = hala_ode_validate_error_control_profile(step_trace.error_control_profile)
        if profile.solver_name != step_trace.solver_name:
            raise ValueError("error_control_profile.solver_name must match step_trace.solver_name")
    if accepted_steps < max(len(time_grid) - 1, 0):
        raise ValueError("accepted_steps must cover the archived time-grid intervals")

    if initial_values is not None:
        tolerance = 1.0e-12 * max(1.0, abs(initial_values.t0))
        if not math.isclose(time_grid[0], initial_values.t0, rel_tol=0.0, abs_tol=tolerance):
            raise ValueError("step_trace must start at the initial time")
        for actual_component, expected_component in zip(rows[0], initial_values.y0):
            component_tol = 1.0e-12 * max(1.0, abs(expected_component))
            if not math.isclose(
                actual_component,
                expected_component,
                rel_tol=0.0,
                abs_tol=component_tol,
            ):
                raise ValueError("step_trace must start from the initial state")

    return step_trace


def _ode_event_state_tuple(
    values: Sequence[float],
    field_name: str,
    *,
    expected_n_vars: int | None = None,
) -> Tuple[float, ...]:
    normalized = _ode_float_items(values, field_name)
    if not normalized:
        raise ValueError(f"{field_name} must not be empty")
    if expected_n_vars is not None and len(normalized) != expected_n_vars:
        raise ValueError(f"{field_name} must contain {expected_n_vars} values")
    return normalized


def _ode_validate_event_binding(
    *,
    system_definition: OdeSystemDefinition | None,
    rule_name: str,
    event_index: int,
    field_name: str,
) -> None:
    if system_definition is None:
        return

    event_rule_names = tuple(system_definition.event_rule_names)
    if not event_rule_names:
        return

    if event_index >= len(event_rule_names):
        raise ValueError(
            f"{field_name}.event_index must point into system_definition.event_rule_names"
        )
    if event_rule_names[event_index] != rule_name:
        raise ValueError(
            f"{field_name}.rule_name must match system_definition.event_rule_names[event_index]"
        )


def _ode_event_rule_contract_for_binding(
    *,
    system_definition: OdeSystemDefinition | None,
    rule_name: str,
    event_index: int,
    field_name: str,
) -> OdeEventRuleContract | None:
    if system_definition is None:
        return None

    event_rule_contracts = tuple(system_definition.event_rule_contracts)
    if not event_rule_contracts:
        return None

    if event_index >= len(event_rule_contracts):
        raise ValueError(
            f"{field_name}.event_index must point into system_definition.event_rule_contracts"
        )
    contract = event_rule_contracts[event_index]
    if contract.rule_name != rule_name:
        raise ValueError(
            f"{field_name}.rule_name must match system_definition.event_rule_contracts[event_index]"
        )
    return contract


def _ode_validate_event_contract_hit(
    *,
    system_definition: OdeSystemDefinition | None,
    rule_name: str,
    event_index: int,
    terminal: bool,
    source_tag: str,
    field_name: str,
    direction: str | None = None,
) -> None:
    contract = _ode_event_rule_contract_for_binding(
        system_definition=system_definition,
        rule_name=rule_name,
        event_index=event_index,
        field_name=field_name,
    )
    if contract is None:
        return

    if not contract.enabled:
        raise ValueError(f"{field_name} must not record disabled event_rule_contracts")
    if bool(terminal) != bool(contract.terminal):
        raise ValueError(
            f"{field_name}.terminal must match frozen event_rule_contracts[event_index]"
        )
    if source_tag != contract.source_tag:
        raise ValueError(
            f"{field_name}.source_tag must match frozen event_rule_contracts[event_index]"
        )
    if direction is None:
        return

    contract_direction = _ode_normalize_event_direction(contract.direction)
    event_direction = _ode_normalize_event_direction(direction)
    if contract_direction != "any" and event_direction != contract_direction:
        raise ValueError(
            f"{field_name}.direction must satisfy frozen event_rule_contracts[event_index]"
        )


def _ode_float_sequence_matches(
    left: Sequence[float],
    right: Sequence[float],
) -> bool:
    if len(left) != len(right):
        return False
    for left_value, right_value in zip(left, right):
        tolerance = 1.0e-12 * max(1.0, abs(float(left_value)), abs(float(right_value)))
        if not math.isclose(
            float(left_value),
            float(right_value),
            rel_tol=0.0,
            abs_tol=tolerance,
        ):
            return False
    return True


def _ode_validate_event_audit_alignment(
    *,
    report_system_id: str,
    event_object: OdeEventObject,
    root_location: OdeRootLocationRecord,
    jump_state: OdeJumpStatePack,
) -> None:
    if event_object.system_id != report_system_id:
        raise ValueError("event_objects must match event_audit_report.system_id")
    if root_location.system_id != report_system_id:
        raise ValueError("root_location_records must match event_audit_report.system_id")
    if jump_state.system_id != report_system_id:
        raise ValueError("jump_state_packs must match event_audit_report.system_id")
    if _ode_normalize_event_direction(root_location.direction) != _ode_normalize_event_direction(
        event_object.direction
    ):
        raise ValueError("root_location_records must preserve event_object direction")
    if bool(root_location.terminal) != bool(event_object.terminal):
        raise ValueError("root_location_records must preserve event_object terminal")
    if root_location.source_tag != event_object.source_tag:
        raise ValueError("root_location_records must preserve event_object source_tag")
    if bool(jump_state.terminal) != bool(event_object.terminal):
        raise ValueError("jump_state_packs must preserve event_object terminal")
    if jump_state.source_tag != event_object.source_tag:
        raise ValueError("jump_state_packs must preserve event_object source_tag")
    bracket_tolerance = 1.0e-12 * max(
        1.0,
        abs(float(root_location.bracket_start_time)),
        abs(float(root_location.bracket_end_time)),
        abs(float(event_object.t_event)),
    )
    if not math.isclose(
        float(jump_state.pre_event_time),
        float(root_location.bracket_start_time),
        rel_tol=0.0,
        abs_tol=bracket_tolerance,
    ) or not math.isclose(
        float(jump_state.post_event_time),
        float(root_location.bracket_end_time),
        rel_tol=0.0,
        abs_tol=bracket_tolerance,
    ):
        raise ValueError("jump_state_packs must preserve root_location_records bracket times")
    if not _ode_float_sequence_matches(
        jump_state.event_state,
        event_object.state_snapshot,
    ):
        raise ValueError("jump_state_packs must preserve event_object.state_snapshot")


def hala_ode_validate_event_object(
    event_object: OdeEventObject,
    *,
    system_definition: OdeSystemDefinition | None = None,
) -> OdeEventObject:
    if not isinstance(event_object, OdeEventObject):
        raise ValueError("event_object must be an OdeEventObject")

    _ode_validate_schema_version(event_object.schema_version)
    _ode_validate_version_tag(event_object.version_tag)
    _ode_require_nonempty_text(event_object.system_id, "system_id")
    rule_name = _ode_require_nonempty_text(event_object.rule_name, "rule_name")
    event_index = _ode_nonnegative_int(event_object.event_index, "event_index")
    if not math.isfinite(float(event_object.t_event)):
        raise ValueError("t_event must be finite")
    _ode_normalize_event_direction(event_object.direction)
    _ode_require_nonempty_text(event_object.source_tag, "source_tag")
    _ode_validate_frozen_object_binding(
        workspace_entry=event_object.workspace_entry,
        scheduler_entry=event_object.scheduler_entry,
        project_entry=event_object.project_entry,
        asset_path=event_object.asset_path,
        expected_asset_path="time_advance_event_cache_pack/event_object",
        field_prefix="event_object",
    )

    expected_n_vars = None
    if system_definition is not None:
        hala_ode_validate_system_definition(system_definition)
        expected_n_vars = system_definition.n_vars
        if event_object.system_id != system_definition.system_id:
            raise ValueError("event_object.system_id must match system_definition.system_id")

    _ode_event_state_tuple(
        event_object.state_snapshot,
        "state_snapshot",
        expected_n_vars=expected_n_vars,
    )
    _ode_validate_event_binding(
        system_definition=system_definition,
        rule_name=rule_name,
        event_index=event_index,
        field_name="event_object",
    )
    _ode_validate_event_contract_hit(
        system_definition=system_definition,
        rule_name=rule_name,
        event_index=event_index,
        direction=event_object.direction,
        terminal=event_object.terminal,
        source_tag=event_object.source_tag,
        field_name="event_object",
    )
    return event_object


def hala_ode_validate_root_location_record(
    root_location: OdeRootLocationRecord,
    *,
    system_definition: OdeSystemDefinition | None = None,
) -> OdeRootLocationRecord:
    if not isinstance(root_location, OdeRootLocationRecord):
        raise ValueError("root_location must be an OdeRootLocationRecord")

    _ode_validate_schema_version(root_location.schema_version)
    _ode_validate_version_tag(root_location.version_tag)
    _ode_require_nonempty_text(root_location.system_id, "system_id")
    rule_name = _ode_require_nonempty_text(root_location.rule_name, "rule_name")
    event_index = _ode_nonnegative_int(root_location.event_index, "event_index")
    bracket_start = _ode_finite_float(root_location.bracket_start_time, "bracket_start_time")
    bracket_end = _ode_finite_float(root_location.bracket_end_time, "bracket_end_time")
    located_time = _ode_finite_float(root_location.located_time, "located_time")
    if bracket_end < bracket_start:
        raise ValueError("bracket_end_time must be greater than or equal to bracket_start_time")
    tol = 1.0e-12 * max(1.0, abs(located_time))
    if located_time < bracket_start - tol or located_time > bracket_end + tol:
        raise ValueError("located_time must lie inside the root-location bracket")
    _ode_require_nonempty_text(root_location.location_method, "location_method")
    _ode_normalize_event_direction(root_location.direction)
    _ode_require_nonempty_text(root_location.source_tag, "source_tag")
    _ode_validate_frozen_object_binding(
        workspace_entry=root_location.workspace_entry,
        scheduler_entry=root_location.scheduler_entry,
        project_entry=root_location.project_entry,
        asset_path=root_location.asset_path,
        expected_asset_path="time_advance_event_cache_pack/root_location_record",
        field_prefix="root_location",
    )

    if system_definition is not None:
        hala_ode_validate_system_definition(system_definition)
        if root_location.system_id != system_definition.system_id:
            raise ValueError("root_location.system_id must match system_definition.system_id")

    _ode_validate_event_binding(
        system_definition=system_definition,
        rule_name=rule_name,
        event_index=event_index,
        field_name="root_location",
    )
    _ode_validate_event_contract_hit(
        system_definition=system_definition,
        rule_name=rule_name,
        event_index=event_index,
        direction=root_location.direction,
        terminal=root_location.terminal,
        source_tag=root_location.source_tag,
        field_name="root_location",
    )
    return root_location


def hala_ode_validate_jump_state_pack(
    jump_state_pack: OdeJumpStatePack,
    *,
    system_definition: OdeSystemDefinition | None = None,
) -> OdeJumpStatePack:
    if not isinstance(jump_state_pack, OdeJumpStatePack):
        raise ValueError("jump_state_pack must be an OdeJumpStatePack")

    _ode_validate_schema_version(jump_state_pack.schema_version)
    _ode_validate_version_tag(jump_state_pack.version_tag)
    _ode_require_nonempty_text(jump_state_pack.system_id, "system_id")
    rule_name = _ode_require_nonempty_text(jump_state_pack.rule_name, "rule_name")
    event_index = _ode_nonnegative_int(jump_state_pack.event_index, "event_index")
    t_event = _ode_finite_float(jump_state_pack.t_event, "t_event")
    pre_event_time = _ode_finite_float(jump_state_pack.pre_event_time, "pre_event_time")
    post_event_time = _ode_finite_float(jump_state_pack.post_event_time, "post_event_time")
    if post_event_time < pre_event_time:
        raise ValueError("post_event_time must be greater than or equal to pre_event_time")
    tol = 1.0e-12 * max(1.0, abs(t_event))
    if t_event < pre_event_time - tol or t_event > post_event_time + tol:
        raise ValueError("t_event must lie inside the jump-state time bracket")
    _ode_require_nonempty_text(jump_state_pack.source_tag, "source_tag")
    _ode_validate_frozen_object_binding(
        workspace_entry=jump_state_pack.workspace_entry,
        scheduler_entry=jump_state_pack.scheduler_entry,
        project_entry=jump_state_pack.project_entry,
        asset_path=jump_state_pack.asset_path,
        expected_asset_path="time_advance_event_cache_pack/jump_state_pack",
        field_prefix="jump_state_pack",
    )

    expected_n_vars = None
    if system_definition is not None:
        hala_ode_validate_system_definition(system_definition)
        expected_n_vars = system_definition.n_vars
        if jump_state_pack.system_id != system_definition.system_id:
            raise ValueError("jump_state_pack.system_id must match system_definition.system_id")

    _ode_event_state_tuple(
        jump_state_pack.pre_event_state,
        "pre_event_state",
        expected_n_vars=expected_n_vars,
    )
    _ode_event_state_tuple(
        jump_state_pack.event_state,
        "event_state",
        expected_n_vars=expected_n_vars,
    )
    _ode_event_state_tuple(
        jump_state_pack.post_event_state,
        "post_event_state",
        expected_n_vars=expected_n_vars,
    )
    _ode_validate_event_binding(
        system_definition=system_definition,
        rule_name=rule_name,
        event_index=event_index,
        field_name="jump_state_pack",
    )
    _ode_validate_event_contract_hit(
        system_definition=system_definition,
        rule_name=rule_name,
        event_index=event_index,
        terminal=jump_state_pack.terminal,
        source_tag=jump_state_pack.source_tag,
        field_name="jump_state_pack",
    )
    return jump_state_pack


def hala_ode_validate_event_audit_report(
    event_audit_report: OdeEventAuditReport,
    *,
    system_definition: OdeSystemDefinition | None = None,
    step_trace: OdeStepTraceRecord | None = None,
) -> OdeEventAuditReport:
    if not isinstance(event_audit_report, OdeEventAuditReport):
        raise ValueError("event_audit_report must be an OdeEventAuditReport")

    _ode_validate_schema_version(event_audit_report.schema_version)
    _ode_validate_version_tag(event_audit_report.version_tag)
    _ode_require_nonempty_text(event_audit_report.system_id, "system_id")
    _ode_require_nonempty_text(event_audit_report.solver_name, "solver_name")
    event_count = _ode_nonnegative_int(event_audit_report.event_count, "event_count")
    terminal_event_count = _ode_nonnegative_int(
        event_audit_report.terminal_event_count,
        "terminal_event_count",
    )
    _ode_validate_frozen_object_binding(
        workspace_entry=event_audit_report.workspace_entry,
        scheduler_entry=event_audit_report.scheduler_entry,
        project_entry=event_audit_report.project_entry,
        asset_path=event_audit_report.asset_path,
        expected_asset_path="time_advance_event_cache_pack/event_audit_report",
        field_prefix="event_audit_report",
    )

    if system_definition is not None:
        hala_ode_validate_system_definition(system_definition)
        if event_audit_report.system_id != system_definition.system_id:
            raise ValueError(
                "event_audit_report.system_id must match system_definition.system_id"
            )
    if step_trace is not None:
        hala_ode_validate_step_trace_record(
            step_trace,
            system_definition=system_definition,
        )
        if event_audit_report.system_id != step_trace.system_id:
            raise ValueError("event_audit_report.system_id must match step_trace.system_id")
        if event_audit_report.solver_name != step_trace.solver_name:
            raise ValueError("event_audit_report.solver_name must match step_trace.solver_name")
        if event_count != step_trace.event_hits:
            raise ValueError("event_count must match step_trace.event_hits")

    event_objects = tuple(
        hala_ode_validate_event_object(item, system_definition=system_definition)
        for item in event_audit_report.event_objects
    )
    root_location_records = tuple(
        hala_ode_validate_root_location_record(item, system_definition=system_definition)
        for item in event_audit_report.root_location_records
    )
    jump_state_packs = tuple(
        hala_ode_validate_jump_state_pack(item, system_definition=system_definition)
        for item in event_audit_report.jump_state_packs
    )
    _ode_validate_diagnostic_records(event_audit_report.diagnostics)

    if event_count != len(event_objects):
        raise ValueError("event_count must match the number of event_objects")
    if len(root_location_records) != event_count:
        raise ValueError("root_location_records must align one-to-one with event_objects")
    if len(jump_state_packs) != event_count:
        raise ValueError("jump_state_packs must align one-to-one with event_objects")
    if terminal_event_count != sum(1 for item in event_objects if item.terminal):
        raise ValueError("terminal_event_count must match the terminal event_objects")
    if step_trace is not None and event_count != step_trace.event_hits:
        raise ValueError("event_count must match step_trace.event_hits")

    for event_object, root_location, jump_state in zip(
        event_objects,
        root_location_records,
        jump_state_packs,
    ):
        event_key = (event_object.rule_name, event_object.event_index, event_object.t_event)
        root_key = (root_location.rule_name, root_location.event_index, root_location.located_time)
        jump_key = (jump_state.rule_name, jump_state.event_index, jump_state.t_event)
        if root_key != event_key:
            raise ValueError("root_location_records must preserve event object ordering and keys")
        if jump_key != event_key:
            raise ValueError("jump_state_packs must preserve event object ordering and keys")
        _ode_validate_event_audit_alignment(
            report_system_id=event_audit_report.system_id,
            event_object=event_object,
            root_location=root_location,
            jump_state=jump_state,
        )

    return event_audit_report


def hala_ode_validate_result_archive(
    result_archive: OdeResultArchive,
) -> OdeResultArchive:
    if not isinstance(result_archive, OdeResultArchive):
        raise ValueError("result_archive must be an OdeResultArchive")

    _ode_validate_schema_version(result_archive.schema_version)
    _ode_validate_version_tag(result_archive.version_tag)
    system_definition = hala_ode_validate_system_definition(result_archive.system_definition)
    initial_values = hala_ode_validate_initial_value_specification(
        result_archive.initial_values,
        system_definition=system_definition,
    )
    hala_ode_validate_step_trace_record(
        result_archive.step_trace,
        system_definition=system_definition,
        initial_values=initial_values,
    )
    _ode_normalize_status_label(result_archive.status)
    _ode_validate_frozen_object_binding(
        workspace_entry=result_archive.workspace_entry,
        scheduler_entry=result_archive.scheduler_entry,
        project_entry=result_archive.project_entry,
        asset_path=result_archive.asset_path,
        expected_asset_path="dynamics_result_object_pack/result_archive",
        field_prefix="result_archive",
    )
    _ode_validate_integration_targets(
        result_archive.workspace_targets,
        "workspace_targets",
    )
    _ode_validate_diagnostic_records(result_archive.diagnostics)

    if result_archive.system_definition.system_id != result_archive.initial_values.system_id:
        raise ValueError("result_archive system and initial-value objects must share the same system_id")
    if result_archive.system_definition.system_id != result_archive.step_trace.system_id:
        raise ValueError("result_archive step_trace must share the archive system_id")
    if result_archive.workspace_targets != system_definition.integration_targets:
        raise ValueError(
            "result_archive.workspace_targets must match "
            "result_archive.system_definition.integration_targets"
        )

    return result_archive


def hala_ode_validate_dynamics_result_object_pack(
    pack: OdeDynamicsResultObjectPack,
) -> OdeDynamicsResultObjectPack:
    if not isinstance(pack, OdeDynamicsResultObjectPack):
        raise ValueError("pack must be an OdeDynamicsResultObjectPack")

    _ode_validate_schema_version(pack.schema_version)
    _ode_validate_version_tag(pack.version_tag)
    if _ode_require_nonempty_text(pack.pack_id, "pack.pack_id") != _ODE_DYNAMICS_RESULT_OBJECT_PACK_ID:
        raise ValueError(
            "pack.pack_id must equal the frozen dynamics result object pack id "
            f"{_ODE_DYNAMICS_RESULT_OBJECT_PACK_ID}"
        )
    _ode_validate_frozen_object_binding(
        workspace_entry=pack.workspace_entry,
        scheduler_entry=pack.scheduler_entry,
        project_entry=pack.project_entry,
        asset_path=pack.asset_path,
        expected_asset_path=_ODE_DYNAMICS_RESULT_OBJECT_PACK_ASSET_PATH,
        field_prefix="dynamics_result_object_pack",
    )
    system_definition = hala_ode_validate_system_definition(pack.system_definition)
    result_archive = hala_ode_validate_result_archive(pack.result_archive)
    integration_targets = _ode_validate_integration_targets(
        pack.integration_targets,
        "integration_targets",
    )
    contained_assets = _ode_text_items(pack.contained_assets)

    if result_archive.system_definition != system_definition:
        raise ValueError(
            "dynamics_result_object_pack.result_archive.system_definition must match "
            "dynamics_result_object_pack.system_definition"
        )
    if contained_assets != (
        system_definition.asset_path,
        result_archive.asset_path,
    ):
        raise ValueError(
            "dynamics_result_object_pack.contained_assets must preserve system_definition "
            "and result_archive asset order"
        )
    if contained_assets != _ODE_DYNAMICS_RESULT_OBJECT_PACK_CONTENTS:
        raise ValueError(
            "dynamics_result_object_pack.contained_assets must match the frozen dynamics "
            "result object pack contract"
        )
    if integration_targets != system_definition.integration_targets:
        raise ValueError(
            "dynamics_result_object_pack.integration_targets must match "
            "system_definition.integration_targets"
        )
    if integration_targets != result_archive.workspace_targets:
        raise ValueError(
            "dynamics_result_object_pack.integration_targets must match "
            "result_archive.workspace_targets"
        )

    return pack


def hala_ode_validate_time_advance_event_cache_pack(
    pack: OdeTimeAdvanceEventCachePack,
    *,
    system_definition: OdeSystemDefinition | None = None,
) -> OdeTimeAdvanceEventCachePack:
    if not isinstance(pack, OdeTimeAdvanceEventCachePack):
        raise ValueError("pack must be an OdeTimeAdvanceEventCachePack")

    expected_system_definition = None
    if system_definition is not None:
        expected_system_definition = hala_ode_validate_system_definition(system_definition)

    _ode_validate_schema_version(pack.schema_version)
    _ode_validate_version_tag(pack.version_tag)
    if _ode_require_nonempty_text(pack.pack_id, "pack.pack_id") != _ODE_TIME_ADVANCE_EVENT_CACHE_PACK_ID:
        raise ValueError(
            "pack.pack_id must equal the frozen time-advance event cache pack id "
            f"{_ODE_TIME_ADVANCE_EVENT_CACHE_PACK_ID}"
        )
    _ode_validate_frozen_object_binding(
        workspace_entry=pack.workspace_entry,
        scheduler_entry=pack.scheduler_entry,
        project_entry=pack.project_entry,
        asset_path=pack.asset_path,
        expected_asset_path=_ODE_TIME_ADVANCE_EVENT_CACHE_PACK_ASSET_PATH,
        field_prefix="time_advance_event_cache_pack",
    )
    initial_values = hala_ode_validate_initial_value_specification(
        pack.initial_values,
        system_definition=expected_system_definition,
    )
    step_trace = hala_ode_validate_step_trace_record(
        pack.step_trace,
        system_definition=expected_system_definition,
        initial_values=initial_values,
    )
    event_audit_report = hala_ode_validate_event_audit_report(
        pack.event_audit_report,
        system_definition=expected_system_definition,
        step_trace=step_trace,
    )
    _ode_validate_integration_targets(pack.integration_targets, "integration_targets")
    contained_assets = _ode_text_items(pack.contained_assets)

    if step_trace.system_id != initial_values.system_id:
        raise ValueError(
            "time_advance_event_cache_pack.step_trace.system_id must match "
            "time_advance_event_cache_pack.initial_values.system_id"
        )
    if event_audit_report.system_id != initial_values.system_id:
        raise ValueError(
            "time_advance_event_cache_pack.event_audit_report.system_id must match "
            "time_advance_event_cache_pack.initial_values.system_id"
        )
    if contained_assets != (
        initial_values.asset_path,
        step_trace.asset_path,
        event_audit_report.asset_path,
    ):
        raise ValueError(
            "time_advance_event_cache_pack.contained_assets must preserve initial_values, "
            "step_trace, and event_audit_report asset order"
        )
    if contained_assets != _ODE_TIME_ADVANCE_EVENT_CACHE_PACK_CONTENTS:
        raise ValueError(
            "time_advance_event_cache_pack.contained_assets must match the frozen time-advance "
            "event cache pack contract"
        )

    return pack


def hala_ode_validate_acceptance_sample_pack(
    sample_pack: OdeAcceptanceSamplePack,
) -> OdeAcceptanceSamplePack:
    if not isinstance(sample_pack, OdeAcceptanceSamplePack):
        raise ValueError("sample_pack must be an OdeAcceptanceSamplePack")

    _ode_validate_schema_version(sample_pack.schema_version)
    _ode_validate_version_tag(sample_pack.version_tag)
    _ode_require_nonempty_text(sample_pack.pack_id, "pack_id")
    _ode_require_nonempty_text(sample_pack.sample_id, "sample_id")
    _ode_require_nonempty_text(sample_pack.scenario, "scenario")
    _ode_require_nonempty_text(sample_pack.workflow_id, "workflow_id")
    _ode_require_nonempty_text(sample_pack.reference_profile, "reference_profile")
    _ode_require_nonempty_text(sample_pack.workspace_entry, "workspace_entry")
    _ode_require_nonempty_text(sample_pack.scheduler_entry, "scheduler_entry")
    _ode_require_nonempty_text(sample_pack.project_entry, "project_entry")
    _ode_require_nonempty_text(sample_pack.asset_path, "asset_path")
    if not sample_pack.required_gate_ids:
        raise ValueError("required_gate_ids must not be empty")
    if not set(sample_pack.required_gate_ids).issubset(
        {gate.gate_id for gate in hala_ode_acceptance_gates()}
    ):
        raise ValueError("required_gate_ids must refer to frozen ODE acceptance gates")
    if not set(_ODE_DIAGNOSTIC_TAGS).issubset(set(sample_pack.expected_diagnostic_tags)):
        raise ValueError("expected_diagnostic_tags must include the frozen ODE diagnostic tags")

    hala_ode_validate_result_archive(sample_pack.result_archive)
    if sample_pack.result_archive.system_definition != sample_pack.system_definition:
        raise ValueError("sample_pack result_archive.system_definition must match sample_pack.system_definition")
    if sample_pack.result_archive.initial_values != sample_pack.initial_values:
        raise ValueError("sample_pack result_archive.initial_values must match sample_pack.initial_values")
    if sample_pack.result_archive.step_trace != sample_pack.step_trace:
        raise ValueError("sample_pack result_archive.step_trace must match sample_pack.step_trace")
    if sample_pack.system_definition.parameter_names and not sample_pack.system_definition.parameter_bindings:
        raise ValueError("sample_pack system_definition must freeze parameter_bindings")
    if sample_pack.system_definition.event_rule_names and not sample_pack.system_definition.event_rule_contracts:
        raise ValueError("sample_pack system_definition must freeze event_rule_contracts")
    if sample_pack.step_trace.error_control_profile is None:
        raise ValueError("sample_pack step_trace must freeze an error_control_profile")
    _ode_validate_diagnostic_records(sample_pack.diagnostics)

    return sample_pack


def hala_ode_validate_performance_metric(
    metric: OdePerformanceMetric,
) -> OdePerformanceMetric:
    if not isinstance(metric, OdePerformanceMetric):
        raise ValueError("metric must be an OdePerformanceMetric")

    _ode_require_nonempty_text(metric.metric_id, "metric.metric_id")
    _ode_positive_float(metric.value, "metric.value")
    _ode_require_nonempty_text(metric.unit, "metric.unit")
    _ode_require_nonempty_text(metric.workflow_id, "metric.workflow_id")
    _ode_require_nonempty_text(metric.solver_name, "metric.solver_name")
    _ode_require_nonempty_text(metric.device, "metric.device")

    workflow_ids = {item.workflow_id for item in hala_ode_workflow_contracts()}
    if metric.workflow_id not in workflow_ids:
        raise ValueError("metric.workflow_id must match a frozen ODE workflow")
    return metric


def hala_ode_validate_foundation_frozen_cpu_baseline(
    baseline: OdeFoundationFrozenCpuBaseline,
) -> OdeFoundationFrozenCpuBaseline:
    if not isinstance(baseline, OdeFoundationFrozenCpuBaseline):
        raise ValueError("baseline must be an OdeFoundationFrozenCpuBaseline")

    if _ode_require_nonempty_text(baseline.packet, "baseline.packet") != HALA_ODE_CPU_BASELINE_PACKET:
        raise ValueError(
            f"baseline.packet must equal the frozen baseline packet {HALA_ODE_CPU_BASELINE_PACKET}"
        )
    if baseline.stage != OdeStage.FOUNDATION_FROZEN:
        raise ValueError("baseline.stage must stay at foundation_frozen")
    if (
        _ode_require_nonempty_text(baseline.asset_path, "baseline.asset_path")
        != "performance_profiles/foundation_frozen_cpu_baseline"
    ):
        raise ValueError(
            "baseline.asset_path must equal the frozen asset path "
            "performance_profiles/foundation_frozen_cpu_baseline"
        )
    if (
        _ode_require_nonempty_text(baseline.reference_profile, "baseline.reference_profile")
        != "simulink_solver_capability_threshold"
    ):
        raise ValueError(
            "baseline.reference_profile must remain simulink_solver_capability_threshold"
        )
    if tuple(_ode_text_items(baseline.runtime_alignment)) != _ODE_RUNTIME_ALIGNMENT:
        raise ValueError("baseline.runtime_alignment must match the frozen runtime alignment")
    if not baseline.baseline_metrics:
        raise ValueError("baseline.baseline_metrics must not be empty")

    metric_ids: list[str] = []
    for metric in baseline.baseline_metrics:
        hala_ode_validate_performance_metric(metric)
        metric_ids.append(metric.metric_id)

    if len(set(metric_ids)) != len(metric_ids):
        raise ValueError("baseline.baseline_metrics must use unique metric_id values")

    _ode_validate_diagnostic_records(baseline.diagnostics)
    return baseline


def hala_ode_validate_promotion_candidate(
    candidate: OdePromotionCandidate,
    *,
    baseline_metric_values: Mapping[str, float],
) -> OdePromotionCandidate:
    if not isinstance(candidate, OdePromotionCandidate):
        raise ValueError("candidate must be an OdePromotionCandidate")

    _ode_require_nonempty_text(candidate.lane, "candidate.lane")
    baseline_metric_id = _ode_require_nonempty_text(
        candidate.baseline_metric_id,
        "candidate.baseline_metric_id",
    )
    baseline_value = _ode_positive_float(candidate.baseline_value, "candidate.baseline_value")
    candidate_value = _ode_positive_float(candidate.candidate_value, "candidate.candidate_value")
    _ode_require_nonempty_text(candidate.promotion_condition, "candidate.promotion_condition")
    _ode_require_nonempty_text(candidate.user_workflow, "candidate.user_workflow")

    if baseline_metric_id not in baseline_metric_values:
        raise ValueError("candidate.baseline_metric_id must refer to a frozen baseline metric")
    if not math.isclose(
        baseline_value,
        baseline_metric_values[baseline_metric_id],
        rel_tol=0.0,
        abs_tol=0.0,
    ):
        raise ValueError(
            "candidate.baseline_value must match the referenced frozen baseline metric value"
        )
    if candidate_value <= baseline_value:
        raise ValueError("candidate.candidate_value must exceed candidate.baseline_value")

    workflow_ids = {item.workflow_id for item in hala_ode_workflow_contracts()}
    if candidate.user_workflow not in workflow_ids:
        raise ValueError("candidate.user_workflow must match a frozen ODE workflow")
    return candidate


def hala_ode_validate_hardware_promotion_evaluation(
    evaluation: OdeHardwarePromotionEvaluation,
    *,
    foundation_frozen_cpu_baseline: OdeFoundationFrozenCpuBaseline | None = None,
) -> OdeHardwarePromotionEvaluation:
    if not isinstance(evaluation, OdeHardwarePromotionEvaluation):
        raise ValueError("evaluation must be an OdeHardwarePromotionEvaluation")

    baseline = hala_ode_validate_foundation_frozen_cpu_baseline(
        hala_ode_foundation_frozen_cpu_baseline()
        if foundation_frozen_cpu_baseline is None
        else foundation_frozen_cpu_baseline
    )

    if _ode_require_nonempty_text(evaluation.packet, "evaluation.packet") != HALA_ODE_HARDWARE_EVALUATION_PACKET:
        raise ValueError(
            "evaluation.packet must equal the frozen hardware evaluation packet "
            f"{HALA_ODE_HARDWARE_EVALUATION_PACKET}"
        )
    if evaluation.stage != OdeStage.FOUNDATION_FROZEN:
        raise ValueError("evaluation.stage must stay at foundation_frozen")
    if (
        _ode_require_nonempty_text(evaluation.asset_path, "evaluation.asset_path")
        != "performance_profiles/hardware_promotion_evaluation"
    ):
        raise ValueError(
            "evaluation.asset_path must equal the frozen asset path "
            "performance_profiles/hardware_promotion_evaluation"
        )
    _ode_require_nonempty_text(evaluation.exit_rule, "evaluation.exit_rule")
    if tuple(_ode_text_items(evaluation.runtime_alignment)) != tuple(baseline.runtime_alignment):
        raise ValueError("evaluation.runtime_alignment must match the frozen runtime alignment")
    if not evaluation.promotion_candidates:
        raise ValueError("evaluation.promotion_candidates must not be empty")

    baseline_metric_values = {
        metric.metric_id: metric.value for metric in baseline.baseline_metrics
    }
    lanes: list[str] = []
    for candidate in evaluation.promotion_candidates:
        hala_ode_validate_promotion_candidate(
            candidate,
            baseline_metric_values=baseline_metric_values,
        )
        lanes.append(candidate.lane)

    if len(set(lanes)) != len(lanes):
        raise ValueError("evaluation.promotion_candidates must use unique lane values")
    return evaluation


def hala_ode_validate_foundation_backflow_contract(
    contract: OdeFoundationBackflowContract,
) -> OdeFoundationBackflowContract:
    if not isinstance(contract, OdeFoundationBackflowContract):
        raise ValueError("contract must be an OdeFoundationBackflowContract")

    coverage_ratio, _ = _ode_shared_foundation_backflow_coverage()
    if (
        _ode_require_nonempty_text(contract.packet, "foundation_backflow_contract.packet")
        != HALA_ODE_BACKFLOW_CONTRACT_PACKET
    ):
        raise ValueError(
            "foundation_backflow_contract.packet must equal the frozen backflow packet "
            f"{HALA_ODE_BACKFLOW_CONTRACT_PACKET}"
        )
    if (
        _ode_require_nonempty_text(contract.topic, "foundation_backflow_contract.topic")
        != _ODE_FOUNDATION_BACKFLOW_TOPIC
    ):
        raise ValueError(
            "foundation_backflow_contract.topic must equal the frozen topic "
            f"{_ODE_FOUNDATION_BACKFLOW_TOPIC}"
        )
    if contract.stage != OdeStage.FOUNDATION_FROZEN:
        raise ValueError("foundation_backflow_contract.stage must stay at foundation_frozen")
    if (
        _ode_require_nonempty_text(
            contract.version_semantics,
            "foundation_backflow_contract.version_semantics",
        )
        != HALA_ODE_OBJECT_VERSION_TAG
    ):
        raise ValueError(
            "foundation_backflow_contract.version_semantics must equal the frozen ODE version tag"
        )
    if (
        _ode_require_nonempty_text(
            contract.asset_path,
            "foundation_backflow_contract.asset_path",
        )
        != _ODE_FOUNDATION_BACKFLOW_CONTRACT_ASSET
    ):
        raise ValueError(
            "foundation_backflow_contract.asset_path must equal the frozen asset path "
            f"{_ODE_FOUNDATION_BACKFLOW_CONTRACT_ASSET}"
        )
    if contract.foundation_freeze_ready != math.isclose(
        coverage_ratio,
        1.0,
        rel_tol=0.0,
        abs_tol=0.0,
    ):
        raise ValueError(
            "foundation_backflow_contract.foundation_freeze_ready must match the shared "
            "foundation backflow closure"
        )
    if (
        _ode_require_nonempty_text(
            contract.writeback_rule,
            "foundation_backflow_contract.writeback_rule",
        )
        != _ODE_BACKFLOW_WRITEBACK_RULE
    ):
        raise ValueError(
            "foundation_backflow_contract.writeback_rule must equal the frozen writeback rule"
        )
    if tuple(contract.shared_foundation_reuse_points) != hala_ode_shared_foundation_reuse_points():
        raise ValueError(
            "foundation_backflow_contract.shared_foundation_reuse_points must match the "
            "frozen shared foundation reuse points"
        )
    if tuple(_ode_text_items(contract.foundation_backflow_targets)) != _ODE_FOUNDATION_BACKFLOW_TARGETS:
        raise ValueError(
            "foundation_backflow_contract.foundation_backflow_targets must match the frozen "
            "backflow targets"
        )
    if tuple(_ode_text_items(contract.required_reuse_kinds)) != tuple(
        sorted({point.reuse_kind for point in hala_ode_shared_foundation_reuse_points()})
    ):
        raise ValueError(
            "foundation_backflow_contract.required_reuse_kinds must match the shared foundation "
            "reuse kinds"
        )
    if tuple(contract.workflow_relationships) != hala_ode_workflow_contracts():
        raise ValueError(
            "foundation_backflow_contract.workflow_relationships must match the frozen "
            "workflow relationships"
        )
    _ode_validate_integration_targets(
        contract.integration_targets,
        "foundation_backflow_contract.integration_targets",
    )
    if tuple(_ode_text_items(contract.integration_targets)) != _ODE_INTEGRATION_TARGETS:
        raise ValueError(
            "foundation_backflow_contract.integration_targets must match the frozen "
            "integration targets"
        )
    if contract.shared_foundation_alignment != hala_ode_shared_foundation_alignment():
        raise ValueError(
            "foundation_backflow_contract.shared_foundation_alignment must match the frozen "
            "shared foundation alignment"
        )
    if tuple(contract.external_bridges) != hala_ode_external_bridges():
        raise ValueError(
            "foundation_backflow_contract.external_bridges must match the frozen external bridges"
        )
    if tuple(_ode_text_items(contract.supporting_assets)) != _ODE_BACKFLOW_SUPPORTING_ASSETS:
        raise ValueError(
            "foundation_backflow_contract.supporting_assets must match the frozen supporting assets"
        )

    _ode_validate_diagnostic_records(contract.diagnostics)
    return contract


def hala_ode_validate_foundation_packet(
    foundation_packet: OdeFoundationPacket,
) -> OdeFoundationPacket:
    if not isinstance(foundation_packet, OdeFoundationPacket):
        raise ValueError("foundation_packet must be an OdeFoundationPacket")

    if (
        _ode_require_nonempty_text(foundation_packet.packet, "foundation_packet.packet")
        != HALA_ODE_FOUNDATION_PACKET
    ):
        raise ValueError(
            "foundation_packet.packet must equal the frozen packet id "
            f"{HALA_ODE_FOUNDATION_PACKET}"
        )
    if foundation_packet.stage != OdeStage.FOUNDATION_FROZEN:
        raise ValueError("foundation_packet.stage must stay at foundation_frozen")
    if foundation_packet.surface_packet != _ode_frozen_surface_packet():
        raise ValueError(
            "foundation_packet.surface_packet must match the frozen ODE surface packet"
        )
    if (
        _ode_require_nonempty_text(
            foundation_packet.version_semantics,
            "foundation_packet.version_semantics",
        )
        != HALA_ODE_OBJECT_VERSION_TAG
    ):
        raise ValueError(
            "foundation_packet.version_semantics must equal the frozen ODE version tag"
        )
    if tuple(_ode_text_items(foundation_packet.frozen_objects)) != _ODE_FROZEN_OBJECTS:
        raise ValueError(
            "foundation_packet.frozen_objects must match the frozen object ledger"
        )
    if tuple(_ode_text_items(foundation_packet.public_capabilities)) != _ODE_PUBLIC_CAPABILITIES:
        raise ValueError(
            "foundation_packet.public_capabilities must match the frozen public capabilities"
        )
    if tuple(_ode_text_items(foundation_packet.internal_validation_capabilities)) != _ODE_INTERNAL_VALIDATION_CAPABILITIES:
        raise ValueError(
            "foundation_packet.internal_validation_capabilities must match the frozen internal "
            "validation capabilities"
        )
    if tuple(_ode_text_items(foundation_packet.internal_validation_only_capabilities)) != _ODE_INTERNAL_VALIDATION_CAPABILITIES:
        raise ValueError(
            "foundation_packet.internal_validation_only_capabilities must match the frozen "
            "internal validation capabilities"
        )
    if tuple(foundation_packet.capability_contracts) != hala_ode_capability_contracts():
        raise ValueError(
            "foundation_packet.capability_contracts must match the frozen capability contracts"
        )
    if tuple(foundation_packet.workflow_service_bindings) != hala_ode_workflow_service_bindings():
        raise ValueError(
            "foundation_packet.workflow_service_bindings must match the frozen workflow service "
            "bindings"
        )
    if foundation_packet.shared_foundation_alignment != hala_ode_shared_foundation_alignment():
        raise ValueError(
            "foundation_packet.shared_foundation_alignment must match the frozen shared "
            "foundation alignment"
        )
    if tuple(foundation_packet.shared_foundation_reuse_points) != hala_ode_shared_foundation_reuse_points():
        raise ValueError(
            "foundation_packet.shared_foundation_reuse_points must match the frozen shared "
            "foundation reuse points"
        )
    if tuple(_ode_text_items(foundation_packet.foundation_backflow_targets)) != _ODE_FOUNDATION_BACKFLOW_TARGETS:
        raise ValueError(
            "foundation_packet.foundation_backflow_targets must match the frozen backflow targets"
        )
    if (
        _ode_require_nonempty_text(
            foundation_packet.backflow_contract_asset,
            "foundation_packet.backflow_contract_asset",
        )
        != _ODE_FOUNDATION_BACKFLOW_CONTRACT_ASSET
    ):
        raise ValueError(
            "foundation_packet.backflow_contract_asset must equal the frozen asset reference "
            f"{_ODE_FOUNDATION_BACKFLOW_CONTRACT_ASSET}"
        )
    if tuple(foundation_packet.formal_objects) != hala_ode_formal_objects():
        raise ValueError("foundation_packet.formal_objects must match the frozen formal objects")
    if tuple(foundation_packet.formal_asset_packs) != hala_ode_formal_asset_packs():
        raise ValueError(
            "foundation_packet.formal_asset_packs must match the frozen formal asset packs"
        )
    if tuple(foundation_packet.workflows) != hala_ode_workflow_contracts():
        raise ValueError("foundation_packet.workflows must match the frozen workflows")
    if tuple(foundation_packet.acceptance_gates) != hala_ode_acceptance_gates():
        raise ValueError(
            "foundation_packet.acceptance_gates must match the frozen acceptance gates"
        )
    if tuple(foundation_packet.template_assets) != hala_ode_template_assets():
        raise ValueError(
            "foundation_packet.template_assets must match the frozen template assets"
        )
    if tuple(foundation_packet.stage_deliverables) != hala_ode_stage_deliverables():
        raise ValueError(
            "foundation_packet.stage_deliverables must match the frozen stage deliverables"
        )
    if tuple(foundation_packet.external_bridges) != hala_ode_external_bridges():
        raise ValueError(
            "foundation_packet.external_bridges must match the frozen external bridges"
        )
    if tuple(_ode_text_items(foundation_packet.runtime_alignment)) != _ODE_RUNTIME_ALIGNMENT:
        raise ValueError(
            "foundation_packet.runtime_alignment must match the frozen runtime alignment"
        )
    _ode_validate_integration_targets(
        foundation_packet.integration_targets,
        "foundation_packet.integration_targets",
    )
    if tuple(_ode_text_items(foundation_packet.integration_targets)) != _ODE_INTEGRATION_TARGETS:
        raise ValueError(
            "foundation_packet.integration_targets must match the frozen integration targets"
        )
    if tuple(_ode_text_items(foundation_packet.reference_profiles)) != _ODE_REFERENCE_PROFILES:
        raise ValueError(
            "foundation_packet.reference_profiles must match the frozen reference profiles"
        )
    if tuple(_ode_text_items(foundation_packet.diagnostic_tags)) != _ODE_DIAGNOSTIC_TAGS:
        raise ValueError(
            "foundation_packet.diagnostic_tags must match the frozen diagnostic tags"
        )

    _ode_validate_diagnostic_records(foundation_packet.diagnostics)
    return foundation_packet


def hala_ode_validate_workspace_entry(
    workspace_entry: OdeWorkspaceEntry,
) -> OdeWorkspaceEntry:
    if not isinstance(workspace_entry, OdeWorkspaceEntry):
        raise ValueError("workspace_entry must be an OdeWorkspaceEntry")

    if _ode_require_nonempty_text(workspace_entry.packet, "packet") != HALA_ODE_WORKSPACE_PACKET:
        raise ValueError(f"packet must equal the frozen workspace packet id {HALA_ODE_WORKSPACE_PACKET}")
    _ode_validate_schema_version(workspace_entry.schema_version)
    _ode_validate_version_tag(workspace_entry.version_tag)
    _ode_require_nonempty_text(workspace_entry.entry_id, "entry_id")
    _ode_require_nonempty_text(workspace_entry.foundation_packet_asset, "foundation_packet_asset")
    _ode_require_nonempty_text(workspace_entry.acceptance_report_asset, "acceptance_report_asset")
    _ode_require_nonempty_text(
        workspace_entry.foundation_backflow_contract_asset,
        "foundation_backflow_contract_asset",
    )
    _ode_require_nonempty_text(
        workspace_entry.foundation_frozen_cpu_baseline_asset,
        "foundation_frozen_cpu_baseline_asset",
    )
    _ode_require_nonempty_text(
        workspace_entry.hardware_promotion_evaluation_asset,
        "hardware_promotion_evaluation_asset",
    )
    _ode_validate_frozen_object_binding(
        workspace_entry=workspace_entry.workspace_entry,
        scheduler_entry=workspace_entry.scheduler_entry,
        project_entry=workspace_entry.project_entry,
        asset_path=workspace_entry.asset_path,
        expected_asset_path="desktop_shell.workspace/ode_ivp_workspace_entry",
        field_prefix="workspace_entry",
    )
    _ode_validate_integration_targets(workspace_entry.integration_targets, "integration_targets")
    if workspace_entry.capability_contract_count != len(workspace_entry.foundation_packet.capability_contracts):
        raise ValueError("capability_contract_count must match the frozen foundation packet")
    if not workspace_entry.foundation_packet.shared_foundation_reuse_points:
        raise ValueError("foundation_packet must expose shared_foundation_reuse_points")
    if not workspace_entry.foundation_packet.foundation_backflow_targets:
        raise ValueError("foundation_packet must expose foundation_backflow_targets")
    if tuple(workspace_entry.frozen_objects) != tuple(workspace_entry.foundation_packet.frozen_objects):
        raise ValueError("workspace_entry frozen_objects must match the foundation packet")
    if tuple(workspace_entry.public_capabilities) != tuple(workspace_entry.foundation_packet.public_capabilities):
        raise ValueError("workspace_entry public_capabilities must match the foundation packet")
    if tuple(workspace_entry.internal_validation_only_capabilities) != tuple(
        workspace_entry.foundation_packet.internal_validation_only_capabilities
    ):
        raise ValueError(
            "workspace_entry internal_validation_only_capabilities must match the foundation packet"
        )
    hala_ode_validate_foundation_frozen_cpu_baseline(workspace_entry.foundation_frozen_cpu_baseline)
    hala_ode_validate_hardware_promotion_evaluation(
        workspace_entry.hardware_promotion_evaluation,
        foundation_frozen_cpu_baseline=workspace_entry.foundation_frozen_cpu_baseline,
    )
    from .assets import hala_ode_asset

    foundation_packet_asset = hala_ode_asset("foundation_packet")
    workspace_asset = hala_ode_asset("workspace_entry")
    acceptance_report = hala_ode_validate_builtin_acceptance_report(
        hala_ode_builtin_acceptance_report()
    )
    foundation_backflow_contract = hala_ode_foundation_backflow_contract()

    _ode_validate_workspace_entry_packet_reference(
        asset_reference=workspace_entry.foundation_packet_asset,
        expected_asset_reference=_ODE_FOUNDATION_PACKET_ASSET,
        referenced_packet_id=workspace_entry.foundation_packet.packet,
        expected_packet_id=_ode_require_nonempty_text(
            foundation_packet_asset.get("packet", ""),
            "foundation_packet.packet",
        ),
        field_name="foundation_packet_asset",
        referenced_field_name="foundation_packet.packet",
    )
    _ode_validate_workspace_entry_asset_reference(
        asset_reference=workspace_entry.acceptance_report_asset,
        expected_asset_reference=_ODE_ACCEPTANCE_REPORT_ASSET,
        referenced_asset_path=acceptance_report.asset_path,
        expected_asset_path="desktop_shell.workspace/ode_ivp_acceptance_report",
        field_name="acceptance_report_asset",
        referenced_field_name="acceptance_report.asset_path",
    )
    _ode_validate_workspace_entry_asset_reference(
        asset_reference=workspace_entry.foundation_backflow_contract_asset,
        expected_asset_reference=_ode_archive_asset_from_asset_path(
            foundation_backflow_contract.asset_path,
            "foundation_backflow_contract.asset_path",
        ),
        referenced_asset_path=foundation_backflow_contract.asset_path,
        expected_asset_path=_ODE_FOUNDATION_BACKFLOW_CONTRACT_ASSET,
        field_name="foundation_backflow_contract_asset",
        referenced_field_name="foundation_backflow_contract.asset_path",
    )
    _ode_validate_workspace_entry_asset_reference(
        asset_reference=workspace_entry.foundation_frozen_cpu_baseline_asset,
        expected_asset_reference=_ode_archive_asset_from_asset_path(
            workspace_entry.foundation_frozen_cpu_baseline.asset_path,
            "foundation_frozen_cpu_baseline.asset_path",
        ),
        referenced_asset_path=workspace_entry.foundation_frozen_cpu_baseline.asset_path,
        expected_asset_path="performance_profiles/foundation_frozen_cpu_baseline",
        field_name="foundation_frozen_cpu_baseline_asset",
        referenced_field_name="foundation_frozen_cpu_baseline.asset_path",
    )
    _ode_validate_workspace_entry_asset_reference(
        asset_reference=workspace_entry.hardware_promotion_evaluation_asset,
        expected_asset_reference=_ode_archive_asset_from_asset_path(
            workspace_entry.hardware_promotion_evaluation.asset_path,
            "hardware_promotion_evaluation.asset_path",
        ),
        referenced_asset_path=workspace_entry.hardware_promotion_evaluation.asset_path,
        expected_asset_path="performance_profiles/hardware_promotion_evaluation",
        field_name="hardware_promotion_evaluation_asset",
        referenced_field_name="hardware_promotion_evaluation.asset_path",
    )
    if workspace_entry.foundation_backflow_contract_asset != workspace_entry.foundation_packet.backflow_contract_asset:
        raise ValueError(
            "workspace_entry foundation_backflow_contract_asset must match the foundation packet"
        )
    _ode_validate_workspace_entry_asset_sequence_binding(
        workspace_asset=workspace_asset,
        field_name="integration_targets",
        field_value=workspace_entry.integration_targets,
    )
    _ode_validate_workspace_entry_asset_sequence_binding(
        workspace_asset=workspace_asset,
        field_name="frozen_objects",
        field_value=workspace_entry.frozen_objects,
    )
    _ode_validate_workspace_entry_asset_sequence_binding(
        workspace_asset=workspace_asset,
        field_name="public_capabilities",
        field_value=workspace_entry.public_capabilities,
    )
    _ode_validate_workspace_entry_asset_sequence_binding(
        workspace_asset=workspace_asset,
        field_name="internal_validation_only_capabilities",
        field_value=workspace_entry.internal_validation_only_capabilities,
    )
    _ode_validate_workspace_entry_asset_integer_binding(
        workspace_asset=workspace_asset,
        field_name="capability_contract_count",
        field_value=workspace_entry.capability_contract_count,
    )

    for sample in workspace_entry.acceptance_samples:
        hala_ode_validate_acceptance_sample_pack(sample)
    _ode_validate_acceptance_sample_asset_bindings(
        workspace_entry.acceptance_sample_assets,
        workspace_entry.acceptance_samples,
    )
    if tuple(sample.sample_id for sample in workspace_entry.acceptance_samples if sample.public) != tuple(
        acceptance_report.public_sample_ids
    ):
        raise ValueError(
            "workspace_entry acceptance_samples public ordering must match acceptance_report.public_sample_ids"
        )

    _ode_validate_diagnostic_records(workspace_entry.diagnostics)
    return workspace_entry


def hala_ode_step_trace_record(
    system_id: str,
    solver_name: str,
    solution: Any,
    rejected_steps: int | None = None,
    event_hits: int | None = None,
    *,
    error_control_profile: OdeErrorControlProfile | None = None,
    n_vars: int | None = None,
    accepted_steps: int | None = None,
    initial_state: Sequence[float] | None = None,
) -> OdeStepTraceRecord:
    if not str(system_id):
        raise ValueError("system_id must not be empty")
    if not str(solver_name):
        raise ValueError("solver_name must not be empty")

    time_grid = _ode_time_grid(_ode_solution_field(solution, "t", ()))
    state_preview = _ode_state_preview_rows(
        _ode_solution_field(solution, "y", ()),
        len(time_grid),
        expected_n_vars=n_vars,
        expected_initial_state=initial_state,
    )

    if accepted_steps is None:
        accepted_steps = _ode_solution_stats_field(solution, "n_accepted", None)
    if accepted_steps is None:
        accepted_steps = max(len(time_grid) - 1, 0)

    if rejected_steps is None:
        rejected_steps = _ode_solution_stats_field(solution, "n_rejected", 0)
    if event_hits is None:
        event_hits = _ode_solution_event_hits(solution)
    if error_control_profile is None:
        error_control_profile = _ode_default_error_control_profile(
            str(solver_name),
            _ode_nonnegative_int(accepted_steps, "accepted_steps"),
            time_grid,
        )

    return hala_ode_validate_step_trace_record(
        OdeStepTraceRecord(
            system_id=str(system_id),
            solver_name=str(solver_name),
            accepted_steps=_ode_nonnegative_int(accepted_steps, "accepted_steps"),
            rejected_steps=_ode_nonnegative_int(rejected_steps, "rejected_steps"),
            event_hits=_ode_nonnegative_int(event_hits, "event_hits"),
            time_grid=time_grid,
            state_preview=state_preview,
            error_control_profile=error_control_profile,
        )
    )


def hala_ode_event_object(
    system_id: str,
    rule_name: str,
    event_index: int,
    t_event: float,
    state_snapshot: Sequence[float],
    direction: str,
    terminal: bool,
    *,
    source_tag: str = "",
    system_definition: OdeSystemDefinition | None = None,
) -> OdeEventObject:
    normalized_system_id = _ode_require_nonempty_text(system_id, "system_id")
    normalized_rule_name = _ode_require_nonempty_text(rule_name, "rule_name")
    normalized_source_tag = str(source_tag).strip() or f"event_rule::{rule_name}"
    return hala_ode_validate_event_object(
        OdeEventObject(
            system_id=normalized_system_id,
            rule_name=normalized_rule_name,
            event_index=_ode_nonnegative_int(event_index, "event_index"),
            t_event=float(t_event),
            state_snapshot=_ode_event_state_tuple(
                state_snapshot,
                "state_snapshot",
                expected_n_vars=(
                    system_definition.n_vars if system_definition is not None else None
                ),
            ),
            direction=_ode_normalize_event_direction(direction),
            terminal=bool(terminal),
            source_tag=normalized_source_tag,
        ),
        system_definition=system_definition,
    )


def hala_ode_root_location_record(
    system_id: str,
    rule_name: str,
    event_index: int,
    bracket_start_time: float,
    bracket_end_time: float,
    located_time: float,
    location_method: str,
    direction: str,
    terminal: bool,
    *,
    source_tag: str = "",
    system_definition: OdeSystemDefinition | None = None,
) -> OdeRootLocationRecord:
    normalized_system_id = _ode_require_nonempty_text(system_id, "system_id")
    normalized_rule_name = _ode_require_nonempty_text(rule_name, "rule_name")
    normalized_location_method = _ode_require_nonempty_text(
        location_method,
        "location_method",
    )
    normalized_source_tag = str(source_tag).strip() or f"event_rule::{rule_name}"
    return hala_ode_validate_root_location_record(
        OdeRootLocationRecord(
            system_id=normalized_system_id,
            rule_name=normalized_rule_name,
            event_index=_ode_nonnegative_int(event_index, "event_index"),
            bracket_start_time=float(bracket_start_time),
            bracket_end_time=float(bracket_end_time),
            located_time=float(located_time),
            location_method=normalized_location_method,
            direction=_ode_normalize_event_direction(direction),
            terminal=bool(terminal),
            source_tag=normalized_source_tag,
        ),
        system_definition=system_definition,
    )


def hala_ode_jump_state_pack(
    system_id: str,
    rule_name: str,
    event_index: int,
    t_event: float,
    pre_event_time: float,
    post_event_time: float,
    pre_event_state: Sequence[float],
    event_state: Sequence[float],
    post_event_state: Sequence[float],
    jump_applied: bool,
    terminal: bool,
    *,
    source_tag: str = "",
    system_definition: OdeSystemDefinition | None = None,
) -> OdeJumpStatePack:
    expected_n_vars = system_definition.n_vars if system_definition is not None else None
    normalized_system_id = _ode_require_nonempty_text(system_id, "system_id")
    normalized_rule_name = _ode_require_nonempty_text(rule_name, "rule_name")
    normalized_source_tag = str(source_tag).strip() or f"event_rule::{rule_name}"
    return hala_ode_validate_jump_state_pack(
        OdeJumpStatePack(
            system_id=normalized_system_id,
            rule_name=normalized_rule_name,
            event_index=_ode_nonnegative_int(event_index, "event_index"),
            t_event=float(t_event),
            pre_event_time=float(pre_event_time),
            post_event_time=float(post_event_time),
            pre_event_state=_ode_event_state_tuple(
                pre_event_state,
                "pre_event_state",
                expected_n_vars=expected_n_vars,
            ),
            event_state=_ode_event_state_tuple(
                event_state,
                "event_state",
                expected_n_vars=expected_n_vars,
            ),
            post_event_state=_ode_event_state_tuple(
                post_event_state,
                "post_event_state",
                expected_n_vars=expected_n_vars,
            ),
            jump_applied=bool(jump_applied),
            terminal=bool(terminal),
            source_tag=normalized_source_tag,
        ),
        system_definition=system_definition,
    )


def _ode_event_input_value(event: Any, field_name: str, default: Any = None) -> Any:
    if isinstance(event, Mapping):
        return event.get(field_name, default)
    return getattr(event, field_name, default)


def _ode_event_object_from_input(
    event: Any,
    *,
    system_definition: OdeSystemDefinition,
) -> OdeEventObject:
    if isinstance(event, OdeEventObject):
        return hala_ode_validate_event_object(
            event,
            system_definition=system_definition,
        )

    return hala_ode_event_object(
        system_definition.system_id,
        _ode_event_input_value(event, "rule_name"),
        _ode_event_input_value(event, "event_index"),
        _ode_event_input_value(event, "t_event"),
        _ode_event_input_value(event, "state_snapshot"),
        _ode_event_input_value(event, "direction", "any"),
        _ode_event_input_value(event, "terminal", False),
        source_tag=_ode_event_input_value(event, "source_tag", ""),
        system_definition=system_definition,
    )


def _ode_event_bracket_indices(
    time_grid: Sequence[float],
    t_event: float,
) -> Tuple[int, int]:
    if len(time_grid) <= 1:
        return (0, 0)

    index = bisect.bisect_left(time_grid, t_event)
    tolerance = 1.0e-12 * max(1.0, abs(t_event))

    if index < len(time_grid) and math.isclose(
        time_grid[index],
        t_event,
        rel_tol=0.0,
        abs_tol=tolerance,
    ):
        if index == 0:
            return (0, 1)
        return (index - 1, index)

    if index <= 0:
        return (0, 1)
    if index >= len(time_grid):
        return (len(time_grid) - 2, len(time_grid) - 1)
    return (index - 1, index)


def _ode_step_trace_state_at_time(
    time_grid: Sequence[float],
    state_rows: Sequence[Sequence[float]],
    time_value: float,
) -> Tuple[float, ...]:
    if len(time_grid) != len(state_rows):
        raise ValueError("time_grid and state_rows must have the same length")
    if not time_grid:
        raise ValueError("time_grid must not be empty")

    target_time = float(time_value)
    tolerance = 1.0e-12 * max(1.0, abs(target_time))
    index = bisect.bisect_left(time_grid, target_time)

    if index < len(time_grid) and math.isclose(
        time_grid[index],
        target_time,
        rel_tol=0.0,
        abs_tol=tolerance,
    ):
        return tuple(float(value) for value in state_rows[index])

    if index <= 0:
        return tuple(float(value) for value in state_rows[0])
    if index >= len(time_grid):
        return tuple(float(value) for value in state_rows[-1])

    left_index = index - 1
    right_index = index
    left_time = float(time_grid[left_index])
    right_time = float(time_grid[right_index])
    left_state = tuple(float(value) for value in state_rows[left_index])
    right_state = tuple(float(value) for value in state_rows[right_index])

    if math.isclose(left_time, right_time, rel_tol=0.0, abs_tol=tolerance):
        return right_state

    blend = (target_time - left_time) / (right_time - left_time)
    return tuple(
        left_component + blend * (right_component - left_component)
        for left_component, right_component in zip(left_state, right_state)
    )


def hala_ode_build_event_audit_report(
    system_definition: OdeSystemDefinition,
    step_trace: OdeStepTraceRecord,
    events: Sequence[Any],
    *,
    diagnostics: Sequence[DiagnosticRecord] = (),
) -> OdeEventAuditReport:
    hala_ode_validate_system_definition(system_definition)
    hala_ode_validate_step_trace_record(
        step_trace,
        system_definition=system_definition,
    )

    event_objects = tuple(
        _ode_event_object_from_input(
            event,
            system_definition=system_definition,
        )
        for event in events
    )
    time_grid = _ode_time_grid(step_trace.time_grid)
    state_preview_rows = _ode_state_preview_rows(
        step_trace.state_preview,
        len(time_grid),
        expected_n_vars=system_definition.n_vars,
    )
    root_location_records = []
    jump_state_packs = []

    for raw_event, event_object in zip(events, event_objects):
        pre_index, post_index = _ode_event_bracket_indices(
            time_grid,
            event_object.t_event,
        )
        pre_time = float(time_grid[pre_index])
        post_time = float(time_grid[post_index])
        bracket_start_time = _ode_event_input_value(raw_event, "bracket_start_time", None)
        bracket_end_time = _ode_event_input_value(raw_event, "bracket_end_time", None)
        location_method = str(
            _ode_event_input_value(raw_event, "location_method", "")
        ).strip()

        if bracket_start_time is not None:
            pre_time = float(bracket_start_time)
        if bracket_end_time is not None:
            post_time = float(bracket_end_time)
        if not location_method:
            location_method = "brent_root"
            tolerance = 1.0e-12 * max(1.0, abs(event_object.t_event))
            if math.isclose(event_object.t_event, pre_time, rel_tol=0.0, abs_tol=tolerance):
                location_method = "sample_hit"
            elif math.isclose(event_object.t_event, post_time, rel_tol=0.0, abs_tol=tolerance):
                location_method = "sample_hit"

        pre_state = _ode_step_trace_state_at_time(
            time_grid,
            state_preview_rows,
            pre_time,
        )
        post_state = _ode_step_trace_state_at_time(
            time_grid,
            state_preview_rows,
            post_time,
        )

        root_location_records.append(
            hala_ode_root_location_record(
                system_definition.system_id,
                event_object.rule_name,
                event_object.event_index,
                pre_time,
                post_time,
                event_object.t_event,
                location_method,
                event_object.direction,
                event_object.terminal,
                source_tag=event_object.source_tag,
                system_definition=system_definition,
            )
        )
        jump_state_packs.append(
            hala_ode_jump_state_pack(
                system_definition.system_id,
                event_object.rule_name,
                event_object.event_index,
                event_object.t_event,
                pre_time,
                post_time,
                pre_state,
                event_object.state_snapshot,
                post_state,
                False,
                event_object.terminal,
                source_tag=event_object.source_tag,
                system_definition=system_definition,
            )
        )

    terminal_event_count = sum(1 for item in event_objects if item.terminal)
    report_diagnostics = list(_ode_validate_diagnostic_records(diagnostics))
    if event_objects:
        report_diagnostics.extend(
            (
                _ode_diagnostic(
                    code="HALA_ODE_EVENT_OBJECTS_READY",
                    severity=DiagnosticSeverity.INFO,
                    message="event hits have been normalized into formal event objects",
                    context={
                        "event_count": len(event_objects),
                        "terminal_event_count": terminal_event_count,
                        "rule_names": [item.rule_name for item in event_objects],
                    },
                ),
                _ode_diagnostic(
                    code="HALA_ODE_ROOT_LOCATION_RECORDS_READY",
                    severity=DiagnosticSeverity.INFO,
                    message="root-location records preserve the event bracketing interval and location method",
                    context={
                        "location_methods": sorted(
                            {item.location_method for item in root_location_records}
                        ),
                    },
                ),
                _ode_diagnostic(
                    code="HALA_ODE_JUMP_STATE_PACKS_READY",
                    severity=DiagnosticSeverity.INFO,
                    message="jump-state packs preserve pre-event, event, and post-event snapshots",
                    context={
                        "jump_applied": any(item.jump_applied for item in jump_state_packs),
                    },
                ),
            )
        )
    else:
        report_diagnostics.append(
            _ode_diagnostic(
                code="HALA_ODE_EVENT_AUDIT_EMPTY",
                severity=DiagnosticSeverity.INFO,
                message="event audit report was emitted with zero event hits for this solve",
                context={
                    "solver_name": step_trace.solver_name,
                    "event_hits": step_trace.event_hits,
                },
            )
        )

    return hala_ode_validate_event_audit_report(
        OdeEventAuditReport(
            system_id=system_definition.system_id,
            solver_name=step_trace.solver_name,
            event_count=len(event_objects),
            terminal_event_count=terminal_event_count,
            event_objects=event_objects,
            root_location_records=tuple(root_location_records),
            jump_state_packs=tuple(jump_state_packs),
            diagnostics=tuple(report_diagnostics),
        ),
        system_definition=system_definition,
        step_trace=step_trace,
    )


def hala_ode_result_archive_from_solution(
    system_definition: OdeSystemDefinition,
    initial_values: OdeInitialValueSpecification,
    solver_name: str,
    solution: Any,
    rejected_steps: int | None = None,
    event_hits: int | None = None,
    *,
    error_control_profile: OdeErrorControlProfile | None = None,
    status: Any | None = None,
    message: str | None = None,
    diagnostics: Sequence[DiagnosticRecord] = (),
) -> OdeResultArchive:
    hala_ode_validate_system_definition(system_definition)
    hala_ode_validate_initial_value_specification(
        initial_values,
        system_definition=system_definition,
    )

    step_trace = hala_ode_step_trace_record(
        system_definition.system_id,
        solver_name,
        solution,
        rejected_steps=rejected_steps,
        event_hits=event_hits,
        error_control_profile=error_control_profile,
        n_vars=system_definition.n_vars,
        initial_state=initial_values.y0,
    )
    normalized_status = _ode_solution_status_label(solution, status)
    runtime_diagnostics = _ode_solution_runtime_diagnostics(
        solution,
        step_trace,
        normalized_status,
    )

    return hala_ode_build_result_archive(
        system_definition,
        initial_values,
        step_trace,
        status=normalized_status,
        message=_ode_solution_message(solution, message, normalized_status),
        diagnostics=tuple(diagnostics) + runtime_diagnostics,
    )


def hala_ode_dynamics_result_object_pack(
    system_definition: OdeSystemDefinition,
    result_archive: OdeResultArchive,
) -> OdeDynamicsResultObjectPack:
    hala_ode_validate_system_definition(system_definition)
    hala_ode_validate_result_archive(result_archive)

    return hala_ode_validate_dynamics_result_object_pack(
        OdeDynamicsResultObjectPack(
            system_definition=system_definition,
            result_archive=result_archive,
            integration_targets=system_definition.integration_targets,
        )
    )


def hala_ode_dynamics_result_object_pack_from_solution(
    system_definition: OdeSystemDefinition,
    initial_values: OdeInitialValueSpecification,
    solver_name: str,
    solution: Any,
    rejected_steps: int | None = None,
    event_hits: int | None = None,
    *,
    error_control_profile: OdeErrorControlProfile | None = None,
    status: Any | None = None,
    message: str | None = None,
    diagnostics: Sequence[DiagnosticRecord] = (),
) -> OdeDynamicsResultObjectPack:
    result_archive = hala_ode_result_archive_from_solution(
        system_definition,
        initial_values,
        solver_name,
        solution,
        rejected_steps=rejected_steps,
        event_hits=event_hits,
        error_control_profile=error_control_profile,
        status=status,
        message=message,
        diagnostics=diagnostics,
    )
    return hala_ode_dynamics_result_object_pack(system_definition, result_archive)


def hala_ode_time_advance_event_cache_pack(
    initial_values: OdeInitialValueSpecification,
    step_trace: OdeStepTraceRecord,
    event_audit_report: OdeEventAuditReport,
    *,
    integration_targets: Sequence[str] = _ODE_INTEGRATION_TARGETS,
    system_definition: OdeSystemDefinition | None = None,
) -> OdeTimeAdvanceEventCachePack:
    expected_system_definition = None
    if system_definition is not None:
        expected_system_definition = hala_ode_validate_system_definition(system_definition)

    hala_ode_validate_initial_value_specification(
        initial_values,
        system_definition=expected_system_definition,
    )
    hala_ode_validate_step_trace_record(
        step_trace,
        system_definition=expected_system_definition,
        initial_values=initial_values,
    )
    hala_ode_validate_event_audit_report(
        event_audit_report,
        system_definition=expected_system_definition,
        step_trace=step_trace,
    )

    return hala_ode_validate_time_advance_event_cache_pack(
        OdeTimeAdvanceEventCachePack(
            initial_values=initial_values,
            step_trace=step_trace,
            event_audit_report=event_audit_report,
            integration_targets=_ode_validate_integration_targets(
                integration_targets,
                "integration_targets",
            ),
        ),
        system_definition=expected_system_definition,
    )


def hala_ode_time_advance_event_cache_pack_from_solution(
    system_definition: OdeSystemDefinition,
    initial_values: OdeInitialValueSpecification,
    solver_name: str,
    solution: Any,
    rejected_steps: int | None = None,
    event_hits: int | None = None,
    *,
    error_control_profile: OdeErrorControlProfile | None = None,
    events: Sequence[Any] = (),
    diagnostics: Sequence[DiagnosticRecord] = (),
    integration_targets: Sequence[str] | None = None,
) -> OdeTimeAdvanceEventCachePack:
    hala_ode_validate_system_definition(system_definition)
    hala_ode_validate_initial_value_specification(
        initial_values,
        system_definition=system_definition,
    )
    step_trace = hala_ode_step_trace_record(
        system_definition.system_id,
        solver_name,
        solution,
        rejected_steps=rejected_steps,
        event_hits=event_hits,
        error_control_profile=error_control_profile,
        n_vars=system_definition.n_vars,
        initial_state=initial_values.y0,
    )
    event_audit_report = hala_ode_build_event_audit_report(
        system_definition,
        step_trace,
        events,
        diagnostics=diagnostics,
    )
    return hala_ode_time_advance_event_cache_pack(
        initial_values,
        step_trace,
        event_audit_report,
        integration_targets=(
            system_definition.integration_targets
            if integration_targets is None
            else integration_targets
        ),
        system_definition=system_definition,
    )


def hala_ode_workspace_records_from_solution(
    system_definition: OdeSystemDefinition,
    initial_values: OdeInitialValueSpecification,
    solver_name: str,
    solution: Any,
    rejected_steps: int | None = None,
    event_hits: int | None = None,
    *,
    error_control_profile: OdeErrorControlProfile | None = None,
    events: Sequence[Any] = (),
    status: Any | None = None,
    message: str | None = None,
    diagnostics: Sequence[DiagnosticRecord] = (),
) -> Tuple[Dict[str, Any], ...]:
    return hala_ode_workspace_bundle_from_solution(
        system_definition,
        initial_values,
        solver_name,
        solution,
        rejected_steps=rejected_steps,
        event_hits=event_hits,
        error_control_profile=error_control_profile,
        events=events,
        status=status,
        message=message,
        diagnostics=diagnostics,
    ).workspace_records


def hala_ode_validate_runtime_workspace_bundle(
    bundle: OdeRuntimeWorkspaceBundle,
) -> OdeRuntimeWorkspaceBundle:
    if not isinstance(bundle, OdeRuntimeWorkspaceBundle):
        raise ValueError("bundle must be an OdeRuntimeWorkspaceBundle")

    dynamics_pack = hala_ode_validate_dynamics_result_object_pack(bundle.dynamics_result_object_pack)
    time_pack = hala_ode_validate_time_advance_event_cache_pack(
        bundle.time_advance_event_cache_pack,
        system_definition=dynamics_pack.system_definition,
    )

    if time_pack.integration_targets != dynamics_pack.integration_targets:
        raise ValueError(
            "runtime_workspace_bundle.integration_targets must match across runtime packs"
        )
    if time_pack.initial_values.system_id != dynamics_pack.system_definition.system_id:
        raise ValueError(
            "runtime_workspace_bundle.initial_values.system_id must match "
            "dynamics_result_object_pack.system_definition.system_id"
        )
    if time_pack.step_trace != dynamics_pack.result_archive.step_trace:
        raise ValueError(
            "runtime_workspace_bundle.step_trace must match "
            "dynamics_result_object_pack.result_archive.step_trace"
        )
    if time_pack.initial_values != dynamics_pack.result_archive.initial_values:
        raise ValueError(
            "runtime_workspace_bundle.initial_values must match "
            "dynamics_result_object_pack.result_archive.initial_values"
        )
    if bundle.bundle_id != _ODE_RUNTIME_WORKSPACE_BUNDLE_ID:
        raise ValueError(
            "runtime_workspace_bundle.bundle_id must equal "
            f"{_ODE_RUNTIME_WORKSPACE_BUNDLE_ID}"
        )
    if bundle.workspace_entry != dynamics_pack.workspace_entry or bundle.workspace_entry != time_pack.workspace_entry:
        raise ValueError(
            "runtime_workspace_bundle.workspace_entry must match runtime pack workspace_entry"
        )
    if (
        bundle.scheduler_entry != dynamics_pack.scheduler_entry
        or bundle.scheduler_entry != time_pack.scheduler_entry
    ):
        raise ValueError(
            "runtime_workspace_bundle.scheduler_entry must match runtime pack scheduler_entry"
        )
    if bundle.project_entry != dynamics_pack.project_entry or bundle.project_entry != time_pack.project_entry:
        raise ValueError(
            "runtime_workspace_bundle.project_entry must match runtime pack project_entry"
        )
    if bundle.schema_version != HALA_ODE_OBJECT_SCHEMA_VERSION:
        raise ValueError(
            "runtime_workspace_bundle.schema_version must equal the frozen ODE object schema version"
        )
    if bundle.version_tag != HALA_ODE_OBJECT_VERSION_TAG:
        raise ValueError(
            "runtime_workspace_bundle.version_tag must equal the frozen ODE object version tag"
        )
    if bundle.asset_path != _ODE_RUNTIME_WORKSPACE_BUNDLE_ASSET_PATH:
        raise ValueError(
            "runtime_workspace_bundle.asset_path must equal the frozen asset path "
            f"{_ODE_RUNTIME_WORKSPACE_BUNDLE_ASSET_PATH}"
        )

    return bundle


def hala_ode_workspace_bundle_from_solution(
    system_definition: OdeSystemDefinition,
    initial_values: OdeInitialValueSpecification,
    solver_name: str,
    solution: Any,
    rejected_steps: int | None = None,
    event_hits: int | None = None,
    *,
    error_control_profile: OdeErrorControlProfile | None = None,
    events: Sequence[Any] = (),
    status: Any | None = None,
    message: str | None = None,
    diagnostics: Sequence[DiagnosticRecord] = (),
) -> OdeRuntimeWorkspaceBundle:
    result_archive = hala_ode_result_archive_from_solution(
        system_definition,
        initial_values,
        solver_name,
        solution,
        rejected_steps=rejected_steps,
        event_hits=event_hits,
        error_control_profile=error_control_profile,
        status=status,
        message=message,
        diagnostics=diagnostics,
    )
    event_audit_report = hala_ode_build_event_audit_report(
        system_definition,
        result_archive.step_trace,
        events,
        diagnostics=diagnostics,
    )
    dynamics_pack = hala_ode_dynamics_result_object_pack(system_definition, result_archive)
    time_advance_pack = hala_ode_time_advance_event_cache_pack(
        initial_values,
        result_archive.step_trace,
        event_audit_report,
        integration_targets=system_definition.integration_targets,
        system_definition=system_definition,
    )
    return hala_ode_validate_runtime_workspace_bundle(
        OdeRuntimeWorkspaceBundle(
            dynamics_result_object_pack=dynamics_pack,
            time_advance_event_cache_pack=time_advance_pack,
        )
    )


def _ode_formal_result_field(formal_result: Any, field_name: str) -> Any:
    value = _ode_solution_field(formal_result, field_name, None)
    if value is None:
        raise ValueError(f"formal_result must define {field_name}")
    return value


def _ode_validate_formal_result_components(
    formal_result: Any,
) -> Tuple[
    OdeSystemDefinition,
    OdeInitialValueSpecification,
    OdeStepTraceRecord,
    OdeEventAuditReport,
    OdeResultArchive,
]:
    system_definition = hala_ode_validate_system_definition(
        _ode_formal_result_field(formal_result, "system_definition")
    )
    initial_values = hala_ode_validate_initial_value_specification(
        _ode_formal_result_field(formal_result, "initial_values"),
        system_definition=system_definition,
    )
    step_trace = hala_ode_validate_step_trace_record(
        _ode_formal_result_field(formal_result, "step_trace"),
        system_definition=system_definition,
        initial_values=initial_values,
    )
    event_audit_report = hala_ode_validate_event_audit_report(
        _ode_formal_result_field(formal_result, "event_audit_report"),
        system_definition=system_definition,
        step_trace=step_trace,
    )
    result_archive = hala_ode_validate_result_archive(
        _ode_formal_result_field(formal_result, "result_archive")
    )
    if result_archive.step_trace != step_trace:
        raise ValueError("formal_result.result_archive.step_trace must match formal_result.step_trace")
    if result_archive.initial_values != initial_values:
        raise ValueError(
            "formal_result.result_archive.initial_values must match formal_result.initial_values"
        )
    if result_archive.system_definition != system_definition:
        raise ValueError(
            "formal_result.result_archive.system_definition must match formal_result.system_definition"
        )
    return (
        system_definition,
        initial_values,
        step_trace,
        event_audit_report,
        result_archive,
    )


def hala_ode_dynamics_result_object_pack_from_formal_result(
    formal_result: Any,
) -> OdeDynamicsResultObjectPack:
    (
        system_definition,
        _initial_values,
        _step_trace,
        _event_audit_report,
        result_archive,
    ) = _ode_validate_formal_result_components(formal_result)
    return hala_ode_dynamics_result_object_pack(system_definition, result_archive)


def hala_ode_time_advance_event_cache_pack_from_formal_result(
    formal_result: Any,
) -> OdeTimeAdvanceEventCachePack:
    (
        system_definition,
        initial_values,
        step_trace,
        event_audit_report,
        _result_archive,
    ) = _ode_validate_formal_result_components(formal_result)
    return hala_ode_time_advance_event_cache_pack(
        initial_values,
        step_trace,
        event_audit_report,
        integration_targets=system_definition.integration_targets,
        system_definition=system_definition,
    )


def hala_ode_workspace_bundle_from_formal_result(
    formal_result: Any,
) -> OdeRuntimeWorkspaceBundle:
    (
        system_definition,
        initial_values,
        step_trace,
        event_audit_report,
        result_archive,
    ) = _ode_validate_formal_result_components(formal_result)
    dynamics_pack = hala_ode_dynamics_result_object_pack(system_definition, result_archive)
    time_advance_pack = hala_ode_time_advance_event_cache_pack(
        initial_values,
        step_trace,
        event_audit_report,
        integration_targets=system_definition.integration_targets,
        system_definition=system_definition,
    )
    return hala_ode_validate_runtime_workspace_bundle(
        OdeRuntimeWorkspaceBundle(
            dynamics_result_object_pack=dynamics_pack,
            time_advance_event_cache_pack=time_advance_pack,
        )
    )


def hala_ode_workspace_records_from_formal_result(
    formal_result: Any,
) -> Tuple[Dict[str, Any], ...]:
    return hala_ode_workspace_bundle_from_formal_result(formal_result).workspace_records


def _ode_relative_error(actual: float, expected: float) -> float:
    return abs(actual - expected) / max(1.0, abs(expected))


def _ode_trace_max_error(
    trace: OdeStepTraceRecord,
    reference_fn,
) -> float:
    max_error = 0.0

    for time_value, state_value in zip(trace.time_grid, trace.state_preview):
        expected_state = reference_fn(time_value)
        for actual_component, expected_component in zip(state_value, expected_state):
            max_error = max(
                max_error,
                _ode_relative_error(actual_component, expected_component),
            )

    return max_error


def _ode_gate_passed(comparator: str, observed_value: float, threshold: float) -> bool:
    if comparator == ">=":
        return observed_value >= threshold
    if comparator == "<=":
        return observed_value <= threshold
    raise ValueError(f"unsupported comparator: {comparator}")


def _ode_acceptance_gate_result(
    gate: OdeAcceptanceGate,
    observed_value: float,
    diagnostics: Sequence[DiagnosticRecord],
) -> OdeAcceptanceEvaluationResult:
    return OdeAcceptanceEvaluationResult(
        gate_id=gate.gate_id,
        dimension=gate.dimension,
        metric_id=gate.metric_id,
        comparator=gate.comparator,
        threshold=gate.threshold,
        observed_value=observed_value,
        unit=gate.unit,
        passed=_ode_gate_passed(gate.comparator, observed_value, gate.threshold),
        evidence_assets=gate.evidence_assets,
        diagnostics=tuple(diagnostics),
    )


def hala_ode_validate_builtin_acceptance() -> Tuple[OdeAcceptanceEvaluationResult, ...]:
    formal_objects = hala_ode_formal_objects()
    workflows = hala_ode_workflow_contracts()
    gates = hala_ode_acceptance_gates()

    formal_object_ids = {item.object_id for item in formal_objects}
    workflow_ids = {item.workflow_id for item in workflows}
    frozen_object_count = len(_ODE_FROZEN_OBJECTS)
    workflow_count = len(_ODE_WORKFLOW_IDS)

    teaching_sample = hala_ode_acceptance_sample_pack_find("ivp_teaching_sample")
    shooting_sample = hala_ode_acceptance_sample_pack_find("bvp_shooting_method_reproduction")
    industrial_sample = hala_ode_acceptance_sample_pack_find("industrial_operating_condition_regression_pack")

    if teaching_sample is None or shooting_sample is None or industrial_sample is None:
        raise ValueError("built-in ode acceptance samples are incomplete")

    functional_object_coverage_ratio = (
        sum(1 for item in _ODE_FROZEN_OBJECTS if item in formal_object_ids) / float(frozen_object_count)
    )
    workflow_coverage_ratio = (
        sum(
            1
            for item in _ODE_WORKFLOW_IDS
            if item in workflow_ids
        )
        / float(workflow_count)
    )
    shared_backflow_ratio, ready_reuse_points = _ode_shared_foundation_backflow_coverage()
    teaching_error = _ode_trace_max_error(
        teaching_sample.step_trace,
        lambda time_value: (math.exp(-time_value),),
    )
    shooting_error = _ode_trace_max_error(
        shooting_sample.step_trace,
        lambda time_value: (math.sin(time_value), math.cos(time_value)),
    )
    max_relative_error = max(teaching_error, shooting_error)

    baseline_metrics = hala_ode_foundation_frozen_cpu_baseline().baseline_metrics
    baseline_metric_ids = {
        item.metric_id
        for item in baseline_metrics
        if item.value > 0.0
    }
    frozen_baseline_throughput_ratio = (
        1.0
        if {
            "state_steps_per_second",
            "stiff_step_updates_per_second",
            "parameter_scan_cases_per_second",
        }.issubset(baseline_metric_ids)
        else 0.0
    )

    gate_results = []
    for gate in gates:
        if gate.gate_id == "functional_object_coverage":
            gate_results.append(
                _ode_acceptance_gate_result(
                    gate,
                    functional_object_coverage_ratio,
                    diagnostics=(
                        _ode_diagnostic(
                            code="HALA_ODE_ACCEPTANCE_FUNCTIONAL_OBJECTS",
                            severity=DiagnosticSeverity.INFO,
                            message="formal frozen objects cover the full ODE IVP foundation object set",
                            context={
                                "covered_objects": sorted(formal_object_ids & set(_ODE_FROZEN_OBJECTS)),
                                "required_objects": list(_ODE_FROZEN_OBJECTS),
                                "parameter_binding_count": sum(
                                    len(sample.system_definition.parameter_bindings)
                                    for sample in (teaching_sample, shooting_sample, industrial_sample)
                                ),
                                "event_rule_contract_count": sum(
                                    len(sample.system_definition.event_rule_contracts)
                                    for sample in (teaching_sample, shooting_sample, industrial_sample)
                                ),
                                "error_control_profile_count": sum(
                                    1
                                    for sample in (teaching_sample, shooting_sample, industrial_sample)
                                    if sample.step_trace.error_control_profile is not None
                                ),
                            },
                        ),
                    ),
                )
            )
        elif gate.gate_id == "workflow_coverage":
            gate_results.append(
                _ode_acceptance_gate_result(
                    gate,
                    workflow_coverage_ratio,
                    diagnostics=(
                        _ode_diagnostic(
                            code="HALA_ODE_ACCEPTANCE_WORKFLOWS",
                            severity=DiagnosticSeverity.INFO,
                            message="system modeling, event loading, and solver selection workflows are all frozen",
                            context={
                                "workflow_ids": sorted(workflow_ids),
                                "solver_error_control_workflows": [
                                    sample.workflow_id
                                    for sample in (teaching_sample, shooting_sample, industrial_sample)
                                    if sample.step_trace.error_control_profile is not None
                                ],
                            },
                        ),
                    ),
                )
            )
        elif gate.gate_id == "shared_foundation_backflow_closure":
            gate_results.append(
                _ode_acceptance_gate_result(
                    gate,
                    shared_backflow_ratio,
                    diagnostics=(
                        _ode_diagnostic(
                            code="HALA_ODE_ACCEPTANCE_BACKFLOW",
                            severity=DiagnosticSeverity.INFO,
                            message=(
                                "shared reuse points and document-02 backflow targets are closed "
                                "for formal ODE objects, diagnostics, templates, and baselines"
                            ),
                            context={
                                "reuse_point_ids": [
                                    point.reuse_id
                                    for point in hala_ode_shared_foundation_reuse_points()
                                ],
                                "ready_reuse_point_ids": [
                                    point.reuse_id
                                    for point in ready_reuse_points
                                ],
                                "backflow_targets": list(hala_ode_foundation_backflow_targets()),
                                "backflow_contract_asset": _ODE_FOUNDATION_BACKFLOW_CONTRACT_ASSET,
                            },
                        ),
                    ),
                )
            )
        elif gate.gate_id == "teaching_and_reproduction_error":
            gate_results.append(
                _ode_acceptance_gate_result(
                    gate,
                    max_relative_error,
                    diagnostics=(
                        _ode_diagnostic(
                            code="HALA_ODE_ACCEPTANCE_NUMERICS",
                            severity=DiagnosticSeverity.INFO,
                            message="teaching and shooting-method samples satisfy the frozen numerical-stability threshold",
                            context={
                                "teaching_error": teaching_error,
                                "shooting_error": shooting_error,
                            },
                        ),
                    ),
                )
            )
        elif gate.gate_id == "frozen_baseline_throughput":
            gate_results.append(
                _ode_acceptance_gate_result(
                    gate,
                    frozen_baseline_throughput_ratio,
                    diagnostics=(
                        _ode_diagnostic(
                            code="HALA_ODE_ACCEPTANCE_PERFORMANCE",
                            severity=DiagnosticSeverity.INFO,
                            message="foundation-frozen cpu baseline metrics are present and ready for long-horizon regression",
                            context={"baseline_metric_ids": sorted(baseline_metric_ids)},
                        ),
                    ),
                )
            )

    return tuple(gate_results)


def hala_ode_validate_builtin_acceptance_report(
    report: OdeBuiltinAcceptanceReport,
) -> OdeBuiltinAcceptanceReport:
    if not isinstance(report, OdeBuiltinAcceptanceReport):
        raise ValueError("report must be an OdeBuiltinAcceptanceReport")

    if _ode_require_nonempty_text(report.report_id, "report_id") != "ode_ivp_foundation_acceptance_report":
        raise ValueError("report_id must equal the frozen ODE acceptance report id")
    if report.stage != OdeStage.FOUNDATION_FROZEN:
        raise ValueError("report.stage must stay at foundation_frozen")

    _ode_validate_schema_version(report.schema_version)
    _ode_validate_version_tag(report.version_tag)
    _ode_validate_frozen_object_binding(
        workspace_entry=report.workspace_entry,
        scheduler_entry=report.scheduler_entry,
        project_entry=report.project_entry,
        asset_path=report.asset_path,
        expected_asset_path="desktop_shell.workspace/ode_ivp_acceptance_report",
        field_prefix="acceptance_report",
    )

    if not report.gate_results:
        raise ValueError("report.gate_results must not be empty")

    frozen_gates = {gate.gate_id: gate for gate in hala_ode_acceptance_gates()}
    expected_gate_ids = tuple(gate.gate_id for gate in hala_ode_acceptance_gates())
    observed_gate_ids: list[str] = []

    for gate_result in report.gate_results:
        if not isinstance(gate_result, OdeAcceptanceEvaluationResult):
            raise ValueError("report.gate_results must contain OdeAcceptanceEvaluationResult entries")

        gate_id = _ode_require_nonempty_text(gate_result.gate_id, "gate_result.gate_id")
        observed_gate_ids.append(gate_id)

        if gate_id not in frozen_gates:
            raise ValueError("report.gate_results must only contain frozen ODE acceptance gates")

        gate = frozen_gates[gate_id]
        if gate_result.dimension != gate.dimension:
            raise ValueError(f"gate_result {gate_id} must match the frozen gate dimension")
        if gate_result.metric_id != gate.metric_id:
            raise ValueError(f"gate_result {gate_id} must match the frozen gate metric_id")
        if gate_result.comparator != gate.comparator:
            raise ValueError(f"gate_result {gate_id} must match the frozen gate comparator")
        if not math.isclose(gate_result.threshold, gate.threshold, rel_tol=0.0, abs_tol=0.0):
            raise ValueError(f"gate_result {gate_id} must match the frozen gate threshold")
        if _ode_require_nonempty_text(gate_result.unit, "gate_result.unit") != gate.unit:
            raise ValueError(f"gate_result {gate_id} must match the frozen gate unit")
        if tuple(_ode_text_items(gate_result.evidence_assets)) != tuple(gate.evidence_assets):
            raise ValueError(f"gate_result {gate_id} must preserve the frozen evidence_assets ordering")
        if (
            _ode_gate_passed(gate_result.comparator, gate_result.observed_value, gate_result.threshold)
            != gate_result.passed
        ):
            raise ValueError(f"gate_result {gate_id} passed must match comparator evaluation")

        _ode_validate_diagnostic_records(gate_result.diagnostics, "gate_result.diagnostics")

    if tuple(observed_gate_ids) != expected_gate_ids:
        raise ValueError("report.gate_results must preserve the frozen acceptance gate ordering")
    if len(set(observed_gate_ids)) != len(observed_gate_ids):
        raise ValueError("report.gate_results must not contain duplicate gate_id values")

    if report.overall_passed != all(item.passed for item in report.gate_results):
        raise ValueError("report.overall_passed must equal the conjunction of gate_results.passed")

    expected_public_sample_ids = tuple(
        sample.sample_id
        for sample in hala_ode_acceptance_sample_packs()
        if sample.public
    )
    if tuple(_ode_text_items(report.public_sample_ids)) != expected_public_sample_ids:
        raise ValueError("report.public_sample_ids must preserve the frozen public sample ordering")

    return report


def hala_ode_builtin_acceptance_report() -> OdeBuiltinAcceptanceReport:
    gate_results = hala_ode_validate_builtin_acceptance()
    samples = hala_ode_acceptance_sample_packs()

    return hala_ode_validate_builtin_acceptance_report(
        OdeBuiltinAcceptanceReport(
            report_id="ode_ivp_foundation_acceptance_report",
            stage=OdeStage.FOUNDATION_FROZEN,
            overall_passed=all(item.passed for item in gate_results),
            gate_results=gate_results,
            public_sample_ids=tuple(sample.sample_id for sample in samples if sample.public),
        )
    )


def hala_ode_validate_builtin_workspace_bundle(
    bundle: OdeBuiltinWorkspaceBundle,
) -> OdeBuiltinWorkspaceBundle:
    if not isinstance(bundle, OdeBuiltinWorkspaceBundle):
        raise ValueError("bundle must be an OdeBuiltinWorkspaceBundle")

    if _ode_require_nonempty_text(bundle.bundle_id, "bundle_id") != "ode_ivp_builtin_workspace_bundle":
        raise ValueError("bundle_id must equal the frozen ODE workspace bundle id")

    _ode_validate_schema_version(bundle.schema_version)
    _ode_validate_version_tag(bundle.version_tag)
    _ode_validate_frozen_object_binding(
        workspace_entry=bundle.workspace_entry,
        scheduler_entry=bundle.scheduler_entry,
        project_entry=bundle.project_entry,
        asset_path=bundle.asset_path,
        expected_asset_path="desktop_shell.workspace/ode_ivp_workspace_bundle",
        field_prefix="workspace_bundle",
    )

    # The workspace bundle must follow the published acceptance-report order
    # verbatim, even when tests patch that order to validate bundle propagation.
    acceptance_report = hala_ode_builtin_acceptance_report()
    workspace_entry = hala_ode_workspace_entry()
    public_samples = tuple(
        sample
        for sample in workspace_entry.acceptance_samples
        if sample.public
    )
    public_sample_by_id = {
        sample.sample_id: sample
        for sample in public_samples
    }

    if len(public_sample_by_id) != len(public_samples):
        raise ValueError("workspace records must not contain duplicate public sample ids")
    if tuple(_ode_text_items(bundle.public_sample_ids)) != acceptance_report.public_sample_ids:
        raise ValueError(
            "workspace_bundle.public_sample_ids must match acceptance_report.public_sample_ids"
        )
    if set(public_sample_by_id) != set(bundle.public_sample_ids):
        raise ValueError(
            "workspace records public sample ids must match acceptance_report.public_sample_ids"
        )

    expected_records = (
        workspace_entry.to_dict(),
        workspace_entry.foundation_packet.to_dict(),
        hala_ode_foundation_backflow_contract().to_dict(),
        workspace_entry.foundation_frozen_cpu_baseline.to_dict(),
        workspace_entry.hardware_promotion_evaluation.to_dict(),
        acceptance_report.to_dict(),
        *(public_sample_by_id[sample_id].to_dict() for sample_id in bundle.public_sample_ids),
    )
    if tuple(bundle.records) != expected_records:
        raise ValueError("workspace_bundle.records must preserve the frozen workspace bundle ordering")

    return bundle


def hala_ode_builtin_workspace_bundle() -> OdeBuiltinWorkspaceBundle:
    workspace_entry = hala_ode_workspace_entry()
    acceptance_report = hala_ode_builtin_acceptance_report()
    public_samples = tuple(
        sample
        for sample in workspace_entry.acceptance_samples
        if sample.public
    )
    public_sample_by_id = {
        sample.sample_id: sample
        for sample in public_samples
    }

    if len(public_sample_by_id) != len(public_samples):
        raise ValueError("workspace records must not contain duplicate public sample ids")
    if set(public_sample_by_id) != set(acceptance_report.public_sample_ids):
        raise ValueError(
            "workspace records public sample ids must match acceptance_report.public_sample_ids"
        )

    records = [
        workspace_entry.to_dict(),
        workspace_entry.foundation_packet.to_dict(),
        hala_ode_foundation_backflow_contract().to_dict(),
        workspace_entry.foundation_frozen_cpu_baseline.to_dict(),
        workspace_entry.hardware_promotion_evaluation.to_dict(),
        acceptance_report.to_dict(),
    ]

    for sample_id in acceptance_report.public_sample_ids:
        records.append(public_sample_by_id[sample_id].to_dict())

    return hala_ode_validate_builtin_workspace_bundle(
        OdeBuiltinWorkspaceBundle(
            bundle_id="ode_ivp_builtin_workspace_bundle",
            records=tuple(records),
            public_sample_ids=acceptance_report.public_sample_ids,
        )
    )


def hala_ode_builtin_workspace_records() -> Tuple[Dict[str, Any], ...]:
    return hala_ode_builtin_workspace_bundle().records


def hala_ode_build_result_archive(
    system_definition: OdeSystemDefinition,
    initial_values: OdeInitialValueSpecification,
    step_trace: OdeStepTraceRecord,
    *,
    status: Any,
    message: str = "",
    diagnostics: Sequence[DiagnosticRecord] = (),
) -> OdeResultArchive:
    hala_ode_validate_system_definition(system_definition)
    hala_ode_validate_initial_value_specification(
        initial_values,
        system_definition=system_definition,
    )
    hala_ode_validate_step_trace_record(
        step_trace,
        system_definition=system_definition,
        initial_values=initial_values,
    )
    normalized_status = _ode_normalize_status_label(status)
    normalized_message = (
        _ode_default_status_message(normalized_status)
        if message is None or str(message) == ""
        else str(message)
    )

    return hala_ode_validate_result_archive(
        OdeResultArchive(
            system_definition=system_definition,
            initial_values=initial_values,
            step_trace=step_trace,
            status=normalized_status,
            message=normalized_message,
            workspace_targets=system_definition.integration_targets,
            diagnostics=_ode_validate_diagnostic_records(diagnostics),
        )
    )


def hala_ode_foundation_backflow_contract() -> OdeFoundationBackflowContract:
    reuse_points = hala_ode_shared_foundation_reuse_points()
    coverage_ratio, _ = _ode_shared_foundation_backflow_coverage()
    diagnostics = (
        _ode_diagnostic(
            code="HALA_ODE_SHARED_BACKFLOW_RULE_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message=(
                "reusable ODE objects, diagnostics, templates, and benchmark baselines now have "
                "explicit document-02 writeback targets"
            ),
            context={
                "reuse_point_count": len(reuse_points),
                "backflow_target_count": len(_ODE_FOUNDATION_BACKFLOW_TARGETS),
                "coverage_ratio": coverage_ratio,
            },
        ),
    )

    return hala_ode_validate_foundation_backflow_contract(
        OdeFoundationBackflowContract(
            packet=HALA_ODE_BACKFLOW_CONTRACT_PACKET,
            topic=_ODE_FOUNDATION_BACKFLOW_TOPIC,
            stage=OdeStage.FOUNDATION_FROZEN,
            version_semantics=HALA_ODE_OBJECT_VERSION_TAG,
            asset_path=_ODE_FOUNDATION_BACKFLOW_CONTRACT_ASSET,
            foundation_freeze_ready=math.isclose(coverage_ratio, 1.0, rel_tol=0.0, abs_tol=0.0),
            writeback_rule=_ODE_BACKFLOW_WRITEBACK_RULE,
            shared_foundation_reuse_points=reuse_points,
            foundation_backflow_targets=hala_ode_foundation_backflow_targets(),
            required_reuse_kinds=tuple(sorted({point.reuse_kind for point in reuse_points})),
            workflow_relationships=hala_ode_workflow_contracts(),
            integration_targets=_ODE_INTEGRATION_TARGETS,
            shared_foundation_alignment=hala_ode_shared_foundation_alignment(),
            external_bridges=hala_ode_external_bridges(),
            supporting_assets=_ODE_BACKFLOW_SUPPORTING_ASSETS,
            diagnostics=diagnostics,
        )
    )


def hala_ode_foundation_frozen_cpu_baseline() -> OdeFoundationFrozenCpuBaseline:
    baseline_metrics = (
        OdePerformanceMetric(
            metric_id="state_steps_per_second",
            value=1_050_000.0,
            unit="steps_per_second",
            workflow_id="solver_selection_and_error_control",
            solver_name="dopri5",
            device="cpu.scalar",
        ),
        OdePerformanceMetric(
            metric_id="stiff_step_updates_per_second",
            value=420_000.0,
            unit="steps_per_second",
            workflow_id="event_rule_loading",
            solver_name="bdf",
            device="cpu.scalar",
        ),
        OdePerformanceMetric(
            metric_id="parameter_scan_cases_per_second",
            value=180.0,
            unit="cases_per_second",
            workflow_id="solver_selection_and_error_control",
            solver_name="multi_run_baseline",
            device="cpu.scalar",
        ),
    )

    return hala_ode_validate_foundation_frozen_cpu_baseline(
        OdeFoundationFrozenCpuBaseline(
            packet=HALA_ODE_CPU_BASELINE_PACKET,
            stage=OdeStage.FOUNDATION_FROZEN,
            asset_path="performance_profiles/foundation_frozen_cpu_baseline",
            reference_profile="simulink_solver_capability_threshold",
            runtime_alignment=_ODE_RUNTIME_ALIGNMENT,
            baseline_metrics=baseline_metrics,
            diagnostics=(
                _ode_diagnostic(
                    code="HALA_ODE_BASELINE_FROZEN",
                    severity=DiagnosticSeverity.INFO,
                    message=(
                        "foundation-frozen cpu baseline is ready for long-horizon regression and "
                        "promotion comparisons"
                    ),
                    context={"baseline_metric_count": len(baseline_metrics)},
                ),
            ),
        )
    )


def hala_ode_foundation_packet() -> OdeFoundationPacket:
    surface_packet = _ode_frozen_surface_packet()
    capability_contracts = hala_ode_capability_contracts()
    workflow_service_bindings = hala_ode_workflow_service_bindings()
    shared_alignment = hala_ode_shared_foundation_alignment()
    shared_reuse_points = hala_ode_shared_foundation_reuse_points()
    backflow_targets = hala_ode_foundation_backflow_targets()
    diagnostics = list(surface_packet.diagnostics)
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_ODE_FOUNDATION_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message="ode ivp foundation contracts are aligned with runtime, memory, and array baselines",
            context={"runtime_alignment": list(_ODE_RUNTIME_ALIGNMENT)},
        )
    )

    diagnostics.append(
        _ode_diagnostic(
            code="HALA_ODE_EXTERNAL_BRIDGE_SCOPED",
            severity=DiagnosticSeverity.INFO,
            message=(
                "matlab ode suite, simulink, and sundials are restricted to migration, threshold, "
                "and interpretation references during foundation frozen"
            ),
            context={"reference_profiles": list(_ODE_REFERENCE_PROFILES)},
        )
    )

    diagnostics.append(
        _ode_diagnostic(
            code="HALA_ODE_CAPABILITY_CONTRACTS_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message="public and internal-validation capabilities are frozen with explicit promotion stages",
            context={
                "public_capabilities": len(_ODE_PUBLIC_CAPABILITIES),
                "internal_validation_capabilities": len(_ODE_INTERNAL_VALIDATION_CAPABILITIES),
                "capability_contracts": len(capability_contracts),
            },
        )
    )

    diagnostics.append(
        _ode_diagnostic(
            code="HALA_ODE_WORKFLOW_RELATIONS_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message="system modeling, event loading, and solver-selection workflows are bound to formal ODE IVP objects",
            context={"workflow_bindings": len(workflow_service_bindings)},
        )
    )
    sample_packs = hala_ode_acceptance_sample_packs()
    diagnostics.append(
        _ode_diagnostic(
            code="HALA_ODE_OBJECT_SEMANTICS_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message="formal ODE objects now freeze parameter bindings, event-rule contracts, and error-control profiles inside the public sample assets",
            context={
                "parameter_bindings": sum(
                    len(sample.system_definition.parameter_bindings)
                    for sample in sample_packs
                ),
                "event_rule_contracts": sum(
                    len(sample.system_definition.event_rule_contracts)
                    for sample in sample_packs
                ),
                "error_control_profiles": sum(
                    1 for sample in sample_packs if sample.step_trace.error_control_profile is not None
                ),
            },
        )
    )
    diagnostics.append(
        _ode_diagnostic(
            code="HALA_ODE_SHARED_BACKFLOW_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message=(
                "shared reuse points and document-02 backflow targets are frozen for reusable "
                "ODE objects, diagnostics, templates, and baseline profiles"
            ),
            context={
                "shared_reuse_points": len(shared_reuse_points),
                "backflow_targets": len(backflow_targets),
                "backflow_contract_asset": _ODE_FOUNDATION_BACKFLOW_CONTRACT_ASSET,
            },
        )
    )

    return hala_ode_validate_foundation_packet(
        OdeFoundationPacket(
            packet=HALA_ODE_FOUNDATION_PACKET,
            stage=OdeStage.FOUNDATION_FROZEN,
            surface_packet=surface_packet,
            version_semantics=HALA_ODE_OBJECT_VERSION_TAG,
            frozen_objects=_ODE_FROZEN_OBJECTS,
            public_capabilities=_ODE_PUBLIC_CAPABILITIES,
            internal_validation_capabilities=_ODE_INTERNAL_VALIDATION_CAPABILITIES,
            internal_validation_only_capabilities=_ODE_INTERNAL_VALIDATION_CAPABILITIES,
            capability_contracts=capability_contracts,
            workflow_service_bindings=workflow_service_bindings,
            shared_foundation_alignment=shared_alignment,
            shared_foundation_reuse_points=shared_reuse_points,
            foundation_backflow_targets=backflow_targets,
            backflow_contract_asset=_ODE_FOUNDATION_BACKFLOW_CONTRACT_ASSET,
            formal_objects=hala_ode_formal_objects(),
            formal_asset_packs=hala_ode_formal_asset_packs(),
            workflows=hala_ode_workflow_contracts(),
            acceptance_gates=hala_ode_acceptance_gates(),
            template_assets=hala_ode_template_assets(),
            stage_deliverables=hala_ode_stage_deliverables(),
            external_bridges=hala_ode_external_bridges(),
            runtime_alignment=_ODE_RUNTIME_ALIGNMENT,
            integration_targets=_ODE_INTEGRATION_TARGETS,
            reference_profiles=_ODE_REFERENCE_PROFILES,
            diagnostic_tags=_ODE_DIAGNOSTIC_TAGS,
            diagnostics=tuple(diagnostics),
        )
    )


def hala_ode_acceptance_sample_packs() -> Tuple[OdeAcceptanceSamplePack, ...]:
    sample_tags = _ODE_DIAGNOSTIC_TAGS

    teaching_system = OdeSystemDefinition(
        system_id="teaching.ivp.exponential_decay",
        system_type="explicit_ode",
        n_vars=1,
        parameter_names=("decay_rate",),
        event_rule_names=("threshold_crossing",),
        integration_targets=_ODE_INTEGRATION_TARGETS,
        parameter_bindings=(
            hala_ode_parameter_binding("decay_rate", 1.0, "teaching_sample"),
        ),
        event_rule_contracts=(
            hala_ode_event_rule_contract(
                "threshold_crossing",
                "falling",
                False,
                True,
                "teaching_sample",
            ),
        ),
    )
    teaching_initial = OdeInitialValueSpecification(
        system_id=teaching_system.system_id,
        t0=0.0,
        state_labels=("y",),
        y0=(1.0,),
        source_tag="teaching_sample",
        consistent=True,
    )
    teaching_trace = OdeStepTraceRecord(
        system_id=teaching_system.system_id,
        solver_name="dopri5",
        accepted_steps=6,
        rejected_steps=0,
        event_hits=0,
        time_grid=(0.0, 0.5, 1.0, 1.5, 2.0, 2.5, 3.0),
        state_preview=(
            (1.0,),
            (0.6065306597,),
            (0.3678794412,),
            (0.2231301601,),
            (0.1353352832,),
            (0.0820849986,),
            (0.0497870684,),
        ),
        error_control_profile=hala_ode_error_control_profile(
            "dopri5",
            method_family="explicit_runge_kutta",
            step_controller="pid",
            tolerance_mode="scalar",
            error_norm_kind="weighted_rms",
            rtol=1.0e-6,
            atol=1.0e-9,
            max_steps=512,
            initial_step=0.1,
            min_step=0.0,
            max_step=0.5,
            adaptive=True,
            dense_output=True,
        ),
    )
    teaching_diagnostics = (
        _ode_diagnostic(
            code="HALA_ODE_SAMPLE_READY",
            severity=DiagnosticSeverity.INFO,
            message="ode ivp teaching sample assets are ready for frozen-stage validation",
            context={"sample_id": "ivp_teaching_sample"},
        ),
        _ode_diagnostic(
            code="HALA_ODE_DIAGNOSTIC_TAGS_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message="teaching sample uses the shared runtime diagnostic tags and error model",
            context={"diagnostic_tags": list(sample_tags)},
        ),
    )
    teaching_archive = hala_ode_build_result_archive(
        teaching_system,
        teaching_initial,
        teaching_trace,
        status="success",
        message=(
            "teaching sample freezes the official ivp object flow from system definition "
            "through result archive without ad hoc scripts"
        ),
        diagnostics=teaching_diagnostics,
    )

    shooting_system = OdeSystemDefinition(
        system_id="research.bvp.shooting_harmonic",
        system_type="shooting_ivp_proxy",
        n_vars=2,
        parameter_names=("initial_slope", "angular_frequency", "target_boundary",),
        event_rule_names=("target_mismatch_checkpoint",),
        integration_targets=_ODE_INTEGRATION_TARGETS,
        parameter_bindings=(
            hala_ode_parameter_binding("initial_slope", 1.0, "research_reproduction"),
            hala_ode_parameter_binding("angular_frequency", 1.0, "research_reproduction"),
            hala_ode_parameter_binding("target_boundary", 1.0, "research_reproduction"),
        ),
        event_rule_contracts=(
            hala_ode_event_rule_contract(
                "target_mismatch_checkpoint",
                "any",
                False,
                True,
                "research_reproduction",
            ),
        ),
    )
    shooting_initial = OdeInitialValueSpecification(
        system_id=shooting_system.system_id,
        t0=0.0,
        state_labels=("y", "dy_dt"),
        y0=(0.0, 1.0),
        source_tag="research_reproduction",
        consistent=True,
    )
    shooting_trace = OdeStepTraceRecord(
        system_id=shooting_system.system_id,
        solver_name="radau",
        accepted_steps=4,
        rejected_steps=1,
        event_hits=0,
        time_grid=(0.0, 0.3926990817, 0.7853981634, 1.1780972451, 1.5707963268),
        state_preview=(
            (0.0, 1.0),
            (0.3826834324, 0.9238795325),
            (0.7071067812, 0.7071067812),
            (0.9238795325, 0.3826834324),
            (1.0, 0.0),
        ),
        error_control_profile=hala_ode_error_control_profile(
            "radau",
            method_family="implicit_runge_kutta",
            step_controller="newton_embedded",
            tolerance_mode="scalar",
            error_norm_kind="weighted_rms",
            rtol=1.0e-7,
            atol=1.0e-9,
            max_steps=256,
            initial_step=0.05,
            min_step=0.0,
            max_step=0.5,
            adaptive=True,
            dense_output=True,
        ),
    )
    shooting_diagnostics = (
        _ode_diagnostic(
            code="HALA_ODE_SAMPLE_READY",
            severity=DiagnosticSeverity.INFO,
            message="bvp shooting-method reproduction assets are ready for frozen-stage validation",
            context={"sample_id": "bvp_shooting_method_reproduction"},
        ),
        _ode_diagnostic(
            code="HALA_ODE_REFERENCE_SCOPE",
            severity=DiagnosticSeverity.INFO,
            message="research reproduction uses sundials only as an interpretation threshold reference",
            context={"reference_profile": "sundials_result_interpretation_threshold"},
        ),
    )
    shooting_archive = hala_ode_build_result_archive(
        shooting_system,
        shooting_initial,
        shooting_trace,
        status="success",
        message=(
            "shooting-method reproduction keeps the ivp trace and result packaging in the "
            "self-hosted hala object path"
        ),
        diagnostics=shooting_diagnostics,
    )

    industrial_system = OdeSystemDefinition(
        system_id="industrial.evented.cstr_operating_window",
        system_type="stiff_evented_ode",
        n_vars=3,
        parameter_names=("feed_rate", "cooling_gain", "trip_temperature"),
        event_rule_names=("temperature_trip", "settling_window"),
        integration_targets=_ODE_INTEGRATION_TARGETS,
        parameter_bindings=(
            hala_ode_parameter_binding("feed_rate", 1.0, "industrial_regression_pack"),
            hala_ode_parameter_binding("cooling_gain", 0.85, "industrial_regression_pack"),
            hala_ode_parameter_binding("trip_temperature", 344.0, "industrial_regression_pack"),
        ),
        event_rule_contracts=(
            hala_ode_event_rule_contract(
                "temperature_trip",
                "rising",
                True,
                True,
                "industrial_regression_pack",
            ),
            hala_ode_event_rule_contract(
                "settling_window",
                "any",
                False,
                True,
                "industrial_regression_pack",
            ),
        ),
    )
    industrial_initial = OdeInitialValueSpecification(
        system_id=industrial_system.system_id,
        t0=0.0,
        state_labels=("reactant_fraction", "reactor_temperature", "cooling_duty"),
        y0=(0.92, 318.0, 0.35),
        source_tag="industrial_regression_pack",
        consistent=True,
    )
    industrial_trace = OdeStepTraceRecord(
        system_id=industrial_system.system_id,
        solver_name="bdf",
        accepted_steps=5,
        rejected_steps=1,
        event_hits=1,
        time_grid=(0.0, 0.2, 0.5, 1.0, 2.0, 2.7),
        state_preview=(
            (0.92, 318.0, 0.35),
            (0.88, 321.4, 0.39),
            (0.83, 326.1, 0.44),
            (0.77, 332.8, 0.52),
            (0.71, 340.6, 0.67),
            (0.69, 344.0, 0.81),
        ),
        error_control_profile=hala_ode_error_control_profile(
            "bdf",
            method_family="multistep_implicit",
            step_controller="gustafsson",
            tolerance_mode="scalar",
            error_norm_kind="weighted_rms",
            rtol=1.0e-6,
            atol=1.0e-8,
            max_steps=1024,
            initial_step=0.02,
            min_step=0.0,
            max_step=0.5,
            adaptive=True,
            dense_output=False,
        ),
    )
    industrial_diagnostics = (
        _ode_diagnostic(
            code="HALA_ODE_SAMPLE_READY",
            severity=DiagnosticSeverity.INFO,
            message="industrial operating-condition regression pack is ready for frozen-stage validation",
            context={"sample_id": "industrial_operating_condition_regression_pack"},
        ),
        _ode_diagnostic(
            code="HALA_ODE_EVENT_RULES_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message="industrial regression pack freezes event-rule loading and terminal event interpretation",
            context={"event_rule_names": list(industrial_system.event_rule_names)},
        ),
    )
    industrial_archive = hala_ode_build_result_archive(
        industrial_system,
        industrial_initial,
        industrial_trace,
        status="event_terminal",
        message=(
            "industrial regression pack captures the terminal protection event in the formal "
            "step trace and result archive path"
        ),
        diagnostics=industrial_diagnostics,
    )

    return tuple(
        hala_ode_validate_acceptance_sample_pack(sample_pack)
        for sample_pack in (
        OdeAcceptanceSamplePack(
            pack_id="ode_ivp_teaching_sample_pack",
            sample_id="ivp_teaching_sample",
            scenario="ODE IVP teaching example",
            workflow_id="teaching_example_delivery",
            reference_profile="matlab_ode_suite_workflow_reference",
            public=True,
            required_gate_ids=(
                "functional_object_coverage",
                "workflow_coverage",
                "teaching_and_reproduction_error",
            ),
            expected_diagnostic_tags=sample_tags,
            system_definition=teaching_system,
            initial_values=teaching_initial,
            step_trace=teaching_trace,
            result_archive=teaching_archive,
            diagnostics=teaching_diagnostics,
            asset_path="teaching_samples/ivp_teaching_sample",
        ),
        OdeAcceptanceSamplePack(
            pack_id="ode_shooting_method_research_pack",
            sample_id="bvp_shooting_method_reproduction",
            scenario="BVP and shooting method research reproduction",
            workflow_id="shooting_method_reproduction",
            reference_profile="sundials_result_interpretation_threshold",
            public=True,
            required_gate_ids=(
                "functional_object_coverage",
                "workflow_coverage",
                "teaching_and_reproduction_error",
            ),
            expected_diagnostic_tags=sample_tags,
            system_definition=shooting_system,
            initial_values=shooting_initial,
            step_trace=shooting_trace,
            result_archive=shooting_archive,
            diagnostics=shooting_diagnostics,
            asset_path="research_samples/bvp_shooting_method_reproduction",
        ),
        OdeAcceptanceSamplePack(
            pack_id="industrial_operating_condition_regression_pack",
            sample_id="industrial_operating_condition_regression_pack",
            scenario="Industrial operating-condition regression pack",
            workflow_id="event_rule_loading",
            reference_profile="simulink_solver_capability_threshold",
            public=True,
            required_gate_ids=(
                "functional_object_coverage",
                "workflow_coverage",
                "frozen_baseline_throughput",
            ),
            expected_diagnostic_tags=sample_tags,
            system_definition=industrial_system,
            initial_values=industrial_initial,
            step_trace=industrial_trace,
            result_archive=industrial_archive,
            diagnostics=industrial_diagnostics,
            asset_path="regression_samples/industrial_operating_condition_regression_pack",
        ),
        )
    )


def hala_ode_hardware_promotion_evaluation() -> OdeHardwarePromotionEvaluation:
    frozen_baseline = hala_ode_foundation_frozen_cpu_baseline()
    baseline_values = {
        metric.metric_id: metric.value
        for metric in frozen_baseline.baseline_metrics
    }

    return hala_ode_validate_hardware_promotion_evaluation(
        OdeHardwarePromotionEvaluation(
            packet=HALA_ODE_HARDWARE_EVALUATION_PACKET,
            stage=OdeStage.FOUNDATION_FROZEN,
            asset_path="performance_profiles/hardware_promotion_evaluation",
            exit_rule=(
                "promotion remains internal validation until throughput gains survive long-horizon "
                "regression, event-heavy workloads, and end-user workflow review"
            ),
            promotion_candidates=(
                OdePromotionCandidate(
                    lane="avx2_batch_stepping",
                    baseline_metric_id="state_steps_per_second",
                    baseline_value=baseline_values["state_steps_per_second"],
                    candidate_value=1_420_000.0,
                    promotion_condition="candidate_value >= 1.25 * baseline_value",
                    user_visible_gain_required=True,
                    user_workflow="solver_selection_and_error_control",
                ),
                OdePromotionCandidate(
                    lane="avx512_jacobian_error_control",
                    baseline_metric_id="stiff_step_updates_per_second",
                    baseline_value=baseline_values["stiff_step_updates_per_second"],
                    candidate_value=570_000.0,
                    promotion_condition="candidate_value >= 1.25 * baseline_value",
                    user_visible_gain_required=True,
                    user_workflow="event_rule_loading",
                ),
                OdePromotionCandidate(
                    lane="cuda_parameter_sweep",
                    baseline_metric_id="parameter_scan_cases_per_second",
                    baseline_value=baseline_values["parameter_scan_cases_per_second"],
                    candidate_value=840.0,
                    promotion_condition="candidate_value >= 3.00 * baseline_value",
                    user_visible_gain_required=True,
                    user_workflow="solver_selection_and_error_control",
                ),
            ),
            runtime_alignment=frozen_baseline.runtime_alignment,
        ),
        foundation_frozen_cpu_baseline=frozen_baseline,
    )


def hala_ode_workspace_entry() -> OdeWorkspaceEntry:
    foundation_packet = hala_ode_foundation_packet()
    acceptance_samples = hala_ode_acceptance_sample_packs()
    acceptance_report = hala_ode_builtin_acceptance_report()
    foundation_frozen_cpu_baseline = hala_ode_foundation_frozen_cpu_baseline()
    hardware_evaluation = hala_ode_hardware_promotion_evaluation()
    diagnostics = list(foundation_packet.diagnostics)

    for sample in acceptance_samples:
        diagnostics.extend(sample.diagnostics)

    diagnostics.extend(foundation_frozen_cpu_baseline.diagnostics)

    diagnostics.extend(
        diagnostic
        for gate_result in acceptance_report.gate_results
        for diagnostic in gate_result.diagnostics
    )
    diagnostics.extend(hala_ode_foundation_backflow_contract().diagnostics)

    diagnostics.append(
        _ode_diagnostic(
            code="HALA_ODE_SHARED_BACKFLOW_WORKSPACE_READY",
            severity=DiagnosticSeverity.INFO,
            message=(
                "ode ivp workspace entry carries the shared-reuse writeback contract alongside "
                "the frozen object and sample assets"
            ),
            context={
                "backflow_contract_asset": _ODE_FOUNDATION_BACKFLOW_CONTRACT_ASSET,
                "shared_reuse_points": len(foundation_packet.shared_foundation_reuse_points),
                "backflow_targets": len(foundation_packet.foundation_backflow_targets),
            },
        )
    )

    diagnostics.append(
        _ode_diagnostic(
            code="HALA_ODE_WORKSPACE_ENTRY_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message="ode ivp workspace entry freezes desktop, scheduler, and project-space integration",
            context={
                "workspace_entry": HALA_ODE_WORKSPACE_ENTRY,
                "scheduler_entry": HALA_ODE_SCHEDULER_ENTRY,
                "project_entry": HALA_ODE_PROJECT_ENTRY,
                "acceptance_sample_count": len(acceptance_samples),
                "acceptance_report_asset": _ODE_ACCEPTANCE_REPORT_ASSET,
                "foundation_frozen_cpu_baseline_asset": _ODE_FOUNDATION_FROZEN_CPU_BASELINE_ASSET,
            },
        )
    )

    return hala_ode_validate_workspace_entry(
        OdeWorkspaceEntry(
            entry_id="workspace_entry.ode_ivp",
            foundation_packet=foundation_packet,
            acceptance_samples=acceptance_samples,
            foundation_frozen_cpu_baseline=foundation_frozen_cpu_baseline,
            hardware_promotion_evaluation=hardware_evaluation,
            workspace_entry=HALA_ODE_WORKSPACE_ENTRY,
            scheduler_entry=HALA_ODE_SCHEDULER_ENTRY,
            project_entry=HALA_ODE_PROJECT_ENTRY,
            integration_targets=_ODE_INTEGRATION_TARGETS,
            foundation_packet_asset=_ODE_FOUNDATION_PACKET_ASSET,
            acceptance_report_asset=_ODE_ACCEPTANCE_REPORT_ASSET,
            acceptance_sample_assets=_ODE_ACCEPTANCE_SAMPLE_ASSETS,
            foundation_backflow_contract_asset=_ODE_FOUNDATION_BACKFLOW_CONTRACT_ASSET,
            foundation_frozen_cpu_baseline_asset=_ODE_FOUNDATION_FROZEN_CPU_BASELINE_ASSET,
            hardware_promotion_evaluation_asset=_ODE_HARDWARE_PROMOTION_EVALUATION_ASSET,
            frozen_objects=_ODE_FROZEN_OBJECTS,
            public_capabilities=_ODE_PUBLIC_CAPABILITIES,
            internal_validation_only_capabilities=_ODE_INTERNAL_VALIDATION_CAPABILITIES,
            capability_contract_count=len(foundation_packet.capability_contracts),
            diagnostics=tuple(diagnostics),
        )
    )


def hala_ode_generated_assets() -> Dict[str, Any]:
    generated_assets: Dict[str, Any] = {
        "foundation_packet": hala_ode_foundation_packet().to_dict(),
        "workspace_entry": hala_ode_workspace_entry().to_dict(),
        "acceptance_report": hala_ode_builtin_acceptance_report().to_dict(),
        "workspace_bundle": hala_ode_builtin_workspace_bundle().to_dict(),
        "foundation_backflow_contract": hala_ode_foundation_backflow_contract().to_dict(),
        "foundation_frozen_cpu_baseline": hala_ode_foundation_frozen_cpu_baseline().to_dict(),
        "hardware_promotion_evaluation": hala_ode_hardware_promotion_evaluation().to_dict(),
    }

    for sample in hala_ode_acceptance_sample_packs():
        generated_assets[sample.sample_id] = sample.to_dict()

    return generated_assets


def hala_ode_compare_generated_to_shipped_assets() -> Dict[str, Any]:
    from .assets import hala_ode_assets, hala_ode_compare_assets

    return hala_ode_compare_assets(hala_ode_assets(), hala_ode_generated_assets())


__all__ = [
    "OdeAcceptanceEvaluationResult",
    "OdeBuiltinAcceptanceReport",
    "OdeBuiltinWorkspaceBundle",
    "OdeRuntimeWorkspaceBundle",
    "HALA_ODE_BACKFLOW_CONTRACT_PACKET",
    "HALA_ODE_CPU_BASELINE_PACKET",
    "HALA_ODE_FOUNDATION_PACKET",
    "HALA_ODE_HARDWARE_EVALUATION_PACKET",
    "HALA_ODE_OBJECT_SCHEMA_VERSION",
    "HALA_ODE_OBJECT_VERSION_TAG",
    "HALA_ODE_PROJECT_ENTRY",
    "HALA_ODE_SCHEDULER_ENTRY",
    "HALA_ODE_WORKSPACE_ENTRY",
    "HALA_ODE_WORKSPACE_PACKET",
    "OdeAcceptanceGate",
    "OdeAcceptanceSamplePack",
    "OdeCapabilityContract",
    "OdeCommitmentLevel",
    "OdeDynamicsResultObjectPack",
    "OdeExternalBridge",
    "OdeErrorControlProfile",
    "OdeEventAuditReport",
    "OdeEventObject",
    "OdeEventRuleContract",
    "OdeFoundationBackflowContract",
    "OdeFoundationFrozenCpuBaseline",
    "OdeFormalAssetPack",
    "OdeFoundationPacket",
    "OdeFormalObject",
    "OdeGateDimension",
    "OdeHardwarePromotionEvaluation",
    "OdeInitialValueSpecification",
    "OdeJumpStatePack",
    "OdePerformanceMetric",
    "OdeParameterBinding",
    "OdePromotionCandidate",
    "OdeResultArchive",
    "OdeRootLocationRecord",
    "OdeSharedFoundationAlignment",
    "OdeSharedFoundationReusePoint",
    "OdeStage",
    "OdeStageDeliverable",
    "OdeStepTraceRecord",
    "OdeSystemDefinition",
    "OdeTemplateAsset",
    "OdeTimeAdvanceEventCachePack",
    "OdeWorkflowContract",
    "OdeWorkflowServiceBinding",
    "OdeWorkspaceEntry",
    "hala_ode_acceptance_gate_find",
    "hala_ode_acceptance_gates",
    "hala_ode_acceptance_sample_pack_find",
    "hala_ode_acceptance_sample_packs",
    "hala_ode_builtin_acceptance_report",
    "hala_ode_builtin_workspace_bundle",
    "hala_ode_builtin_workspace_records",
    "hala_ode_build_result_archive",
    "hala_ode_capability_contract_find",
    "hala_ode_capability_contracts",
    "hala_ode_compare_generated_to_shipped_assets",
    "hala_ode_dynamics_result_object_pack",
    "hala_ode_dynamics_result_object_pack_from_solution",
    "hala_ode_error_control_profile",
    "hala_ode_generated_assets",
    "hala_ode_build_event_audit_report",
    "hala_ode_event_object",
    "hala_ode_event_rule_contract",
    "hala_ode_external_bridge_find",
    "hala_ode_foundation_backflow_contract",
    "hala_ode_foundation_backflow_targets",
    "hala_ode_formal_asset_pack_find",
    "hala_ode_initial_value_specification",
    "hala_ode_jump_state_pack",
    "hala_ode_parameter_binding",
    "hala_ode_external_bridges",
    "hala_ode_formal_asset_packs",
    "hala_ode_formal_object_find",
    "hala_ode_formal_objects",
    "hala_ode_foundation_frozen_cpu_baseline",
    "hala_ode_foundation_packet",
    "hala_ode_internal_validation_capability_contracts",
    "hala_ode_internal_validation_capabilities",
    "hala_ode_public_capabilities",
    "hala_ode_public_capability_contracts",
    "hala_ode_dynamics_result_object_pack_from_formal_result",
    "hala_ode_result_archive_from_solution",
    "hala_ode_hardware_promotion_evaluation",
    "hala_ode_root_location_record",
    "hala_ode_shared_foundation_alignment",
    "hala_ode_shared_foundation_reuse_points",
    "hala_ode_stage_deliverable_find",
    "hala_ode_stage_deliverables",
    "hala_ode_step_trace_record",
    "hala_ode_system_definition",
    "hala_ode_template_asset_find",
    "hala_ode_template_assets",
    "hala_ode_time_advance_event_cache_pack_from_formal_result",
    "hala_ode_time_advance_event_cache_pack",
    "hala_ode_time_advance_event_cache_pack_from_solution",
    "hala_ode_validate_acceptance_sample_pack",
    "hala_ode_validate_builtin_acceptance",
    "hala_ode_validate_builtin_acceptance_report",
    "hala_ode_validate_builtin_workspace_bundle",
    "hala_ode_validate_dynamics_result_object_pack",
    "hala_ode_validate_foundation_backflow_contract",
    "hala_ode_validate_foundation_frozen_cpu_baseline",
    "hala_ode_validate_error_control_profile",
    "hala_ode_validate_event_audit_report",
    "hala_ode_validate_event_object",
    "hala_ode_validate_event_rule_contract",
    "hala_ode_validate_foundation_packet",
    "hala_ode_validate_hardware_promotion_evaluation",
    "hala_ode_validate_initial_value_specification",
    "hala_ode_validate_performance_metric",
    "hala_ode_validate_promotion_candidate",
    "hala_ode_validate_jump_state_pack",
    "hala_ode_validate_parameter_binding",
    "hala_ode_validate_result_archive",
    "hala_ode_validate_root_location_record",
    "hala_ode_validate_runtime_workspace_bundle",
    "hala_ode_validate_step_trace_record",
    "hala_ode_validate_system_definition",
    "hala_ode_validate_time_advance_event_cache_pack",
    "hala_ode_validate_workspace_entry",
    "hala_ode_workflow_contract_find",
    "hala_ode_workflow_contracts",
    "hala_ode_workflow_service_binding_find",
    "hala_ode_workflow_service_bindings",
    "hala_ode_workspace_bundle_from_formal_result",
    "hala_ode_workspace_bundle_from_solution",
    "hala_ode_workspace_records_from_formal_result",
    "hala_ode_workspace_records_from_solution",
    "hala_ode_workspace_entry",
]
